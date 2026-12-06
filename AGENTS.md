# AGENTS.md

## What this repo is

- UEMM 0.7.0 distribution/fork: a Python/Tk launcher plus prebuilt co-op DLLs. It is not the full multiplayer source.
- Core binaries `gui/coop_launcher.dll`, `gui/game-files/exanima_coop.dll`, and `gui/game-files/winmm.dll` are shipped artifacts. Do not try to rebuild or patch them here.
- `coop_launcher.dll` contains the game version/hash gate. Do not attempt a wrapper-exe approach; the heal mod uses late injection instead.
- Launcher source is `gui/exanima_coop_gui`. The bundled Python/Tk files under `gui/` are vendored runtime, not app code.
- Launch flow: `Exanima Co-op.exe` -> `Exanima Co-op._pth` -> `gui/sitecustomize.py` -> `exanima_coop_gui.app.main`.
- `ExanimaHealMod/` is a separate C++ DLL + watcher. It must not modify `Exanima.exe` or UEMM files.

## Build the heal mod

- Requires Windows x64, CMake 3.20+, Ninja, and Visual Studio with the C++ toolchain. `cl` is not on PATH by default.
- From the repo root, in a VS x64 developer shell:

```bat
cmake -S ExanimaHealMod -B ExanimaHealMod/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build ExanimaHealMod/build
```

- VS 18 path used here:
  `C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat`
- `ExanimaHealMod/VERSION` holds the heal mod's own semantic version. CMake embeds it in `heal_spell.dll` and the release mirror uses it for the release tag, so keep it valid (`0.1.0` style).
- Outputs: `ExanimaHealMod/bin/heal_spell.dll` and `ExanimaHealMod/bin/heal_watcher.exe`.
- The build uses the static MSVC runtime (`MultiThreaded`). Keep it static so release packages do not need `msvcp140.dll` or `vcruntime140_1.dll`.
- `config.json` is copied to `bin/` only when `heal_spell` relinks. If you edit config alone, copy it to `ExanimaHealMod/bin/config.json` manually; the DLL reads that copy.
- `ExanimaHealMod/build/` is ignored. Do not commit it.
- Restart the game after rebuilding the DLL or changing config; both are loaded once per process.
- `heal_watcher` ignores an already-running `Exanima.exe`, so start it before the game. Root `Play UEMM + Heal.cmd` does this and waits for `exanima_coop.dll`.
- Logs: `%APPDATA%\ExanimaHealMod\watcher.log` and `%APPDATA%\ExanimaHealMod\heal_spell.log`.

## Verified game memory and renderer facts

- Target: Exanima `V 0.9.5.2g`, Steam build `25803178`, UEMM `0.7.0`.
- Player global slot: `0x1004F0830`.
- Current layout: red `+0xD5C`, Focus `+0xD74`, Focus cap `+0xD78`, max health `+0x103C`; scanner match field `+0xD70` (yellow/display `+0xD58`).
- Do not use the public `0xE80/0xE6C/0xE84` offsets. They are for `0.9.5.2c` and are absent from `0.9.5.2g`; the scanner keeps them only as a `0.9.5.2c` fallback layout.
- Shipped defaults: F8 or a button click heals `0.05` red for `0.25` Focus. Dead/full-red casts are rejected. `partial_cast` (default on) scales a below-cost cast instead of refusing: all remaining Focus is spent and the heal is reduced by the same fraction; only zero Focus is rejected.
- Light: `light_mode` defaults to `screen`. F9 or the lantern button toggles a screen brightening that costs no Focus, is refused by nothing, and is remembered in `%APPDATA%\ExanimaHealMod\light_state.txt`. It is a screen effect, not a game light: it casts no shadows and writes no game memory.
- The scanner can log `player pointer did not match a known layout` at the main menu. That is normal until a save is loaded.
- The game renders through **OpenGL** (`opengl32.dll` loaded dynamically; the exe has no Direct3D imports). Do not assume D3D hooks.
- The overlay hooks `wglSwapBuffers` with vendored MinHook (`ExanimaHealMod/third_party/minhook`), draws GLSL 330 quads per frame, saves/restores GL state, and captures clicks with a `WH_MOUSE_LL` hook. On any hook/GL failure it logs and falls back to hotkey-only.
- `exanima_coop.dll` also hooks the GL path (Detours strings); the hooks chain. Do not rebuild or patch it.

## Release mirror

- `.github/workflows/mirror-upstream-release.yml` runs on push to `main`, daily on a schedule, and by manual dispatch.
- It mirrors the newest stable upstream GitHub release only. Tags without a published release (such as `v0.7.0-proto.5`) are ignored.
- It creates `heal-v<mod-version>` (from `ExanimaHealMod/VERSION`) with `UEMM-<co-op version>-Heal-<mod-version>.zip`, containing the upstream asset plus `ExanimaHealMod/` and `Play UEMM + Heal.cmd`.
- `ExanimaHealMod/README.md` is the canonical usage/config doc; the mirror copies it to `HEAL-MOD.txt`, appends it to the release README, and links to it from the release notes instead of embedding it.
- Release notes are a changelog: a fork notice, "What's changed in heal mod <version>" (commits since the previous `heal-v*` release with merges excluded, plus the bundled upstream version change), then a "More information" section linking to `ExanimaHealMod/README.md` and the upstream releases. They never copy the upstream release body.
- `ExanimaHealMod/CHANGELOG.md` is optional. If it exists, the `## <version>` section matching `ExanimaHealMod/VERSION` is published as "Highlights" above the commit list; if it is missing or has no matching section, the notes fall back to the commit list alone.
- It does not update `main`, and it skips when a release for that mod version already exists. Bump `ExanimaHealMod/VERSION` to cut a new release.
- Test the packaging step locally with (PowerShell):
  ```powershell
  $env:GITHUB_TOKEN = (gh auth token)
  $env:GITHUB_REPOSITORY = "joshk418/UnofficialExanimaMPMod"
  python .github/scripts/mirror_upstream_release.py
  ```

## Verification

- This repo has no tests or lint. The only workflow is the release mirror.
- Building is the only static check for `ExanimaHealMod`; behavior must be verified in a live game process.
- Success: `watcher.log` reports `READY`, then `heal_spell.log` reports `player located` and a `cast` with the expected red/Focus values.
- For co-op testing, verify `exanima_coop.dll` is loaded before injection; the watcher's `--coop` flag enforces this.

## Repo quirks

- `MANIFEST.txt` is a release manifest of sizes and SHA-256 values, not runtime config. Only update it when deliberately cutting a release.
- `dist/` is generated by the release mirror and ignored. Do not commit it.
- `LICENSE.txt` is not a permissive OSS licence; it restricts use as a rival multiplayer mod and re-uploading. Preserve it and `THIRD-PARTY-NOTICES.txt`.
- Do not add generated build output or unrelated game binaries to the release tree.
