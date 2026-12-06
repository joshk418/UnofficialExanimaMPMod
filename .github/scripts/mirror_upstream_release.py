#!/usr/bin/env python3
import hashlib
import json
import os
import re
import shutil
import sys
import tempfile
import urllib.error
import urllib.request
import zipfile
from pathlib import Path

UPSTREAM = "Veliathon/UnofficialExanimaMPMod"
REPO = os.environ.get("GITHUB_REPOSITORY", "joshk418/UnofficialExanimaMPMod")
TOKEN = os.environ.get("GITHUB_TOKEN") or os.environ.get("GH_TOKEN")
ROOT = Path(os.environ.get("GITHUB_WORKSPACE") or Path(__file__).resolve().parents[2])
DIST = ROOT / "dist"
API = "https://api.github.com"
HEAL_TAG_PREFIX = "heal-v"
MAX_CHANGELOG_ENTRIES = 50


def fail(message):
    print(f"error: {message}", file=sys.stderr)
    raise SystemExit(1)


def set_output(key, value):
    line = f"{key}={value}"
    output = os.environ.get("GITHUB_OUTPUT")
    if output:
        with open(output, "a", encoding="utf-8") as handle:
            handle.write(line + "\n")
    print(line)


def request_url(url, accept, raw=False):
    headers = {
        "Accept": accept,
        "User-Agent": "ueMM-release-mirror",
        "X-GitHub-Api-Version": "2022-11-28",
    }
    if TOKEN:
        headers["Authorization"] = f"Bearer {TOKEN}"
    request = urllib.request.Request(url, headers=headers)
    with urllib.request.urlopen(request, timeout=120) as response:
        body = response.read()
    return body if raw else json.loads(body.decode("utf-8"))


def api(path, raw=False, accept="application/vnd.github+json"):
    return request_url(API + path, accept, raw=raw)


def version_key(tag):
    match = re.search(r"(\d+(?:\.\d+)*)", tag or "")
    return tuple(int(part) for part in match.group(1).split(".")) if match else ()


def mod_version():
    path = ROOT / "ExanimaHealMod" / "VERSION"
    if not path.is_file():
        fail(f"missing heal-mod version file: {path}")
    value = path.read_text(encoding="utf-8").strip()
    if not re.fullmatch(r"\d+\.\d+\.\d+", value):
        fail(f"heal-mod version must look like 0.1.0, got {value!r}")
    return value


def latest_stable_release():
    releases = api(f"/repos/{UPSTREAM}/releases?per_page=100")
    stable = [release for release in releases if not release.get("draft") and not release.get("prerelease")]
    if not stable:
        return None
    return max(stable, key=lambda release: (version_key(release.get("tag_name")), release.get("published_at") or ""))


def fork_releases():
    return api(f"/repos/{REPO}/releases?per_page=100")


def existing_release(releases, tag):
    return next((release for release in releases if release.get("tag_name") == tag), None)


def previous_heal_release(releases, current_tag):
    candidates = [
        release
        for release in releases
        if not release.get("draft")
        and (release.get("tag_name") or "").startswith(HEAL_TAG_PREFIX)
        and release.get("tag_name") != current_tag
    ]
    if not candidates:
        return None
    return max(candidates, key=lambda release: (version_key(release.get("tag_name")), release.get("published_at") or ""))


def sha256(path):
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def archive_root(names):
    roots = set()
    for name in names:
        normalized = name.replace("\\", "/")
        if not normalized or normalized.startswith("__MACOSX/"):
            continue
        roots.add(normalized.split("/", 1)[0])
    if len(roots) == 1:
        root = next(iter(roots))
        if all(name == root or name.startswith(root + "/") for name in names if name.strip("/")):
            return root + "/"
    return ""


def skip_upstream_file(name):
    if not name or name.endswith("/"):
        return True
    if name.startswith(".github/") or name.startswith("__MACOSX/"):
        return True
    if name in {".gitignore", ".gitattributes", "AGENTS.md", "Play UEMM + Heal.cmd"}:
        return True
    if name.startswith("ExanimaHealMod/"):
        return True
    return False


def extract_asset(asset_path, staging):
    with zipfile.ZipFile(asset_path) as archive:
        root = archive_root(archive.namelist())
        for info in archive.infolist():
            if info.is_dir():
                continue
            name = info.filename.replace("\\", "/")
            if root and name.startswith(root):
                name = name[len(root):]
            name = name.lstrip("/")
            if skip_upstream_file(name) or ".." in Path(name).parts:
                continue
            target = staging / name
            target.parent.mkdir(parents=True, exist_ok=True)
            with archive.open(info) as source, open(target, "wb") as destination:
                shutil.copyfileobj(source, destination)


def copy_heal_mod(staging):
    source = ROOT / "ExanimaHealMod"
    required = [
        source / "bin" / "heal_spell.dll",
        source / "bin" / "heal_watcher.exe",
        source / "bin" / "config.json",
        ROOT / "Play UEMM + Heal.cmd",
    ]
    missing = [str(path) for path in required if not path.is_file()]
    if missing:
        fail("missing heal-mod files: " + ", ".join(missing))

    shutil.copytree(
        source,
        staging / "ExanimaHealMod",
        dirs_exist_ok=True,
        ignore=shutil.ignore_patterns("build", "__pycache__", "*.log", ".gitignore"),
    )
    shutil.copy2(ROOT / "Play UEMM + Heal.cmd", staging / "Play UEMM + Heal.cmd")

    for command in staging.rglob("*.cmd"):
        data = command.read_bytes().replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
        command.write_bytes(data)


def heal_readme_text():
    path = ROOT / "ExanimaHealMod" / "README.md"
    if not path.is_file():
        fail(f"missing heal-mod readme: {path}")
    return path.read_text(encoding="utf-8").strip() + "\n"


def without_h1(text):
    lines = text.splitlines()
    if lines and lines[0].startswith("# "):
        lines = lines[1:]
        while lines and not lines[0].strip():
            lines.pop(0)
    return "\n".join(lines).strip() + "\n"


def head_ref():
    return os.environ.get("GITHUB_SHA") or "main"


def commit_bullets(commits):
    bullets = []
    for commit in commits:
        if len(commit.get("parents", [])) > 1:
            continue
        message = (commit.get("commit", {}).get("message") or "").splitlines()
        subject = message[0].strip() if message else ""
        if not subject:
            continue
        sha = (commit.get("sha") or "")[:7]
        url = commit.get("html_url") or ""
        bullets.append(f"- {subject} ([`{sha}`]({url}))" if sha and url else f"- {subject}")
    return bullets


def limited(bullets, at_least=False):
    if len(bullets) <= MAX_CHANGELOG_ENTRIES:
        return bullets
    omitted = len(bullets) - MAX_CHANGELOG_ENTRIES
    kept = bullets[-MAX_CHANGELOG_ENTRIES:]
    prefix = "at least " if at_least else ""
    return kept + [f"- …and {prefix}{omitted} earlier commit{'s' if omitted != 1 else ''}."]


def commits_since(base, head):
    try:
        compare = api(f"/repos/{REPO}/compare/{base}...{head}")
    except (urllib.error.HTTPError, urllib.error.URLError) as error:
        print(f"warning: could not compare {base}...{head}: {error}", file=sys.stderr)
        return None, 0
    return compare.get("commits", []), compare.get("total_commits", 0)


def heal_mod_commits(head):
    try:
        commits = api(f"/repos/{REPO}/commits?path=ExanimaHealMod&sha={head}&per_page={MAX_CHANGELOG_ENTRIES + 1}")
    except (urllib.error.HTTPError, urllib.error.URLError) as error:
        print(f"warning: could not list heal-mod commits: {error}", file=sys.stderr)
        return None
    return list(reversed(commits))


def curated_highlights(heal_version):
    path = ROOT / "ExanimaHealMod" / "CHANGELOG.md"
    if not path.is_file():
        return ""
    heading = re.compile(r"^##\s+\[?v?" + re.escape(heal_version) + r"\]?(?:\s|$)")
    collected = []
    capturing = False
    for line in path.read_text(encoding="utf-8").splitlines():
        if line.startswith("## "):
            if capturing:
                break
            capturing = bool(heading.match(line))
            continue
        if capturing:
            collected.append(line)
    return "\n".join(collected).strip()


def bundled_upstream_version(release):
    for asset in release.get("assets", []) or []:
        match = re.match(r"^UEMM-(.+)-Heal-\d+(?:\.\d+)*\.zip$", asset.get("name", ""), re.IGNORECASE)
        if match:
            return match.group(1)
    return None


def upstream_bullet(previous, tag, version, upstream_release_url):
    previous_version = bundled_upstream_version(previous) if previous else None
    if previous_version and previous_version != version:
        return f"- Updated the bundled upstream mod from `{previous_version}` to [`{tag}`]({upstream_release_url})."
    if previous_version:
        return f"- The bundled upstream mod is unchanged at [`{tag}`]({upstream_release_url})."
    return f"- Bundles upstream [`{tag}`]({upstream_release_url})."


def changelog_blocks(heal_version, previous, head, tag, version, upstream_release_url):
    blocks = []

    highlights = curated_highlights(heal_version)
    if highlights:
        blocks.append("### Highlights\n\n" + highlights)

    if previous:
        previous_tag = previous.get("tag_name", "")
        commits, total = commits_since(previous_tag, head)
        if commits is None:
            blocks.append(f"### Commits since {previous_tag}\n\nChanges since `{previous_tag}` could not be determined.")
        else:
            bullets = limited(commit_bullets(commits))
            if total > len(commits):
                bullets.append("- …and earlier commits omitted by the GitHub compare API.")
            body = "\n".join(bullets) if bullets else f"No commits since `{previous_tag}`."
            blocks.append(f"### Commits since {previous_tag}\n\n{body}")
    else:
        commits = heal_mod_commits(head)
        if commits is None:
            blocks.append("### Commits\n\nThe commit list could not be determined.")
        else:
            bullets = limited(commit_bullets(commits), at_least=True)
            body = "\n".join(bullets) if bullets else "No commits touch `ExanimaHealMod/`."
            blocks.append(f"### Commits\n\nFirst heal mod release. Commits touching `ExanimaHealMod/`:\n\n{body}")

    blocks.append("### Upstream\n\n" + upstream_bullet(previous, tag, version, upstream_release_url))
    return blocks


def release_body(heal_version, mirror_tag, tag, version, zip_name, mirror_sha, previous, head, upstream_release_url, upstream_releases):
    readme_url = f"https://github.com/{REPO}/blob/{mirror_tag}/ExanimaHealMod/README.md"
    blocks = [
        f"> [!IMPORTANT]\n"
        f"> This is a fork release, not an official upstream release. It bundles upstream [`{tag}`]({upstream_release_url}) with heal mod {heal_version}.\n"
        f"> Download `{zip_name}` and start `Play UEMM + Heal.cmd`.",
        f"## What's changed in heal mod {heal_version}",
        *changelog_blocks(heal_version, previous, head, tag, version, upstream_release_url),
        "## More information\n\n"
        f"- Heal mod usage, configuration, and build notes: [`ExanimaHealMod/README.md`]({readme_url}), also shipped in the zip as `HEAL-MOD.txt`\n"
        f"- Upstream release notes and downloads: [all releases]({upstream_releases})",
        f"---\n\nHeal mod version: `{heal_version}`\nFork asset SHA-256: `{mirror_sha}`",
    ]
    return "\n\n".join(block.strip() for block in blocks if block.strip()) + "\n"


def write_heal_readme(staging, text, heal_version, tag):
    header = f"Heal mod {heal_version} (bundles upstream {tag}).\n\n"
    (staging / "HEAL-MOD.txt").write_text(header + text, encoding="utf-8", newline="\r\n")


def append_heal_readme(staging, text, zip_name, heal_version):
    readme = staging / "README.md"
    if not readme.is_file():
        return
    section = (
        "\n\n---\n\n"
        "## Heal mod (fork addition)\n\n"
        f"This fork release asset is `{zip_name}`. Heal mod version {heal_version}. "
        "Start `Play UEMM + Heal.cmd` for the heal mod.\n\n"
        + without_h1(text)
    )
    readme.write_text(readme.read_text(encoding="utf-8").rstrip() + section, encoding="utf-8")


def build_zip(staging, destination):
    with zipfile.ZipFile(destination, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for path in sorted(staging.rglob("*")):
            if path.is_file():
                archive.write(path, path.relative_to(staging).as_posix())


def main():
    release = latest_stable_release()
    if not release:
        print("No stable upstream release found.")
        set_output("skip", "true")
        return

    heal_version = mod_version()
    tag = release["tag_name"]
    mirror_tag = f"{HEAL_TAG_PREFIX}{heal_version}"
    releases = fork_releases()
    existing = existing_release(releases, mirror_tag)
    if existing:
        print(f"Heal mod {heal_version} is already released as {mirror_tag}.")
        set_output("skip", "true")
        return

    zips = [asset for asset in release.get("assets", []) if asset.get("name", "").lower().endswith(".zip")]
    if not zips:
        fail(f"upstream release {tag} has no zip asset")

    version = tag[1:] if tag.startswith("v") else tag
    expected_name = f"uemm-{version}.zip".lower()
    asset = next((item for item in zips if item.get("name", "").lower() == expected_name), zips[0])

    DIST.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="ueMM-mirror-") as temporary:
        temporary_path = Path(temporary)
        asset_path = temporary_path / asset.get("name", "upstream.zip")
        download_url = asset.get("url") or asset["browser_download_url"]
        asset_path.write_bytes(request_url(download_url, "application/octet-stream", raw=True))

        upstream_sha = sha256(asset_path)
        digest = asset.get("digest", "")
        if digest.startswith("sha256:") and upstream_sha != digest[7:]:
            fail(f"upstream asset digest mismatch for {asset['name']}")

        staging = temporary_path / "staging"
        staging.mkdir()
        extract_asset(asset_path, staging)

        for relative in ["Exanima Co-op.exe", "Exanima Co-op._pth", "gui/coop_launcher.dll", "README.md", "LICENSE.txt"]:
            if not (staging / relative).is_file():
                fail(f"upstream release is missing {relative}")

        copy_heal_mod(staging)
        heal_text = heal_readme_text()
        zip_name = f"UEMM-{version}-Heal-{heal_version}.zip"
        write_heal_readme(staging, heal_text, heal_version, tag)
        append_heal_readme(staging, heal_text, zip_name, heal_version)

        zip_path = DIST / zip_name
        build_zip(staging, zip_path)

    mirror_sha = sha256(zip_path)

    upstream_release = release.get("html_url", "")
    upstream_releases = f"https://github.com/{UPSTREAM}/releases"
    body = release_body(
        heal_version,
        mirror_tag,
        tag,
        version,
        zip_name,
        mirror_sha,
        previous_heal_release(releases, mirror_tag),
        head_ref(),
        upstream_release,
        upstream_releases,
    )
    body = body.replace("\r\n", "\n").replace("\r", "\n")
    body_path = DIST / "release-body.md"
    body_path.write_text(body, encoding="utf-8", newline="\n")

    set_output("skip", "false")
    set_output("tag", mirror_tag)
    set_output("title", f"{release.get('name') or f'Unofficial Exanima Multiplayer Mod {version}'} + Heal Mod {heal_version}")
    set_output("asset", zip_path.as_posix())
    set_output("body", body_path.as_posix())
    print(f"Prepared {zip_path} ({mirror_sha}).")


if __name__ == "__main__":
    main()
