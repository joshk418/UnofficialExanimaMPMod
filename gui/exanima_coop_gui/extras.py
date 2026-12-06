""












import json
import os

PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), "extras.json")
APPLIES = ("host", "own")
FIELDS = ("key", "switch", "label", "tooltip", "default", "applies")
PREFIX = "EXANIMA_COOP_"


def load(path=PATH):
    ""

    with open(path, encoding="utf-8") as fh:
        rows = json.load(fh).get("extras") or []
    out = []
    for r in rows:
        if (isinstance(r, dict) and all(isinstance(r.get(k), str) and r.get(k) for k in ("key", "switch", "label", "tooltip"))
                and r["switch"].startswith(PREFIX) and isinstance(r.get("default"), bool) and r.get("applies") in APPLIES):
            out.append({k: r[k] for k in FIELDS})
    return out


def value_of(settings, key, rows=None):
    ""

    rows = load() if rows is None else rows
    row = next((r for r in rows if r["key"] == key), None)
    if row is None:
        return None
    v = ((settings or {}).get("extras") or {}).get(key)
    return v if isinstance(v, bool) else row["default"]


def launch_values(settings, role, rows=None):
    ""

    rows = load() if rows is None else rows
    return {r["key"]: value_of(settings, r["key"], rows) for r in rows if role == "host" or r["applies"] == "own"}


def with_choice(settings, key, on):
    ""
    ex = dict((settings or {}).get("extras") or {})
    ex[key] = bool(on)
    return ex
