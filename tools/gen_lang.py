#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-only
# Builds assets/lang/<code>.json from sakura-ryoko/minihud's translation
# (LGPL-3.0), mapping its translation keys to the keys this port uses, and
# malilib's (LGPL-3.0) for the malilib.* keys.
#
#   python tools/gen_lang.py ja_JP <sakura minihud> <malilib>
#
# (the repository roots; the files are src/main/resources/assets/<mod>/lang/<code>.json)
#
# Keys without a translation are left out (the English text is used).
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LANG = ROOT / "assets" / "lang"

ours = {}
for f in ("en_US.json", "en_US.port.json"):
    ours.update(json.loads((LANG / f).read_text(encoding="utf-8")))
CODE = sys.argv[1]
def source(root, mod, code=None):
    f = Path(root) / "src/main/resources/assets" / mod / "lang" / ((code or CODE).lower() + ".json")
    return json.loads(f.read_text(encoding="utf-8")) if f.exists() else {}
ja = source(sys.argv[2], "minihud")
en_src = source(sys.argv[2], "minihud", "en_us")
if len(sys.argv) > 3:
    for k, v in source(sys.argv[3], "malilib").items():
        ja.setdefault(k, v)
    for k, v in source(sys.argv[3], "malilib", "en_us").items():
        en_src.setdefault(k, v)
# The same English text under another key (the keys differ between
# maruohon's master and sakura's 1.21 branch).
by_english = {}
for k, v in en_src.items():
    if k in ja:
        by_english.setdefault(v.strip().lower(), k)
# Text in the target script (kana / kanji / hangul): sakura's files still
# have English texts in places.
NATIVE = re.compile(r"[\u3040-\u30ff\u4e00-\u9fff\uac00-\ud7af]")

# The port's renderer names (maruohon master) -> sakura's renderer names.
RENDERER_ALIASES = {
    "beaconrange": "overlaybeaconrange",
    "blockgrid": "overlayblockgrid",
    "lightlevel": "overlaylightlevel",
    "randomticksfixed": "overlayrandomticksfixed",
    "randomticksplayer": "overlayrandomticksplayer",
    "regionfile": "overlayregionfile",
    "slimechunks": "overlayslimechunks",
    "spawnablecolumnheights": "overlayspawnablecolumnheights",
    "structuremaintoggle": "overlaystructuremaintoggle",
    "debugblockcollisionboxes": "debugcollisionboxenabled",
    "debugheightmap": "debugheightmapenabled",
    "debugwater": "debugwaterenabled",
}

# lower-cased index of sakura's keys: (group, field, name) -> value
index = {}
for k, v in ja.items():
    parts = k.split(".")
    if len(parts) < 4 or parts[0] != "minihud" or parts[1] != "config":
        continue
    group, name = parts[2], parts[-1].lower()
    field = ".".join(parts[3:-1])
    index[(group, field, name)] = v


def look(group, fields, name):
    for field in fields:
        v = index.get((group, field, name))
        if v:
            return v
    return None


def placeholders(s):
    return len(re.findall(r"%(?!%)[0-9.$]*[a-zA-Z]", s))


out = {}
for key, en in ours.items():
    parts = key.split(".")
    v = None
    if key in ja:
        v = ja[key]
        # Info line texts etc.: only when the arguments line up.
        if placeholders(v) != placeholders(en):
            v = None
    elif len(parts) == 4 and parts[1] in ("config", "hotkey") and parts[2] in ("name", "comment"):
        groups = ("generic", "colors") if parts[1] == "config" else ("hotkey",)
        fields = ("prettyName", "name") if parts[2] == "name" else ("comment",)
        for g in groups:
            v = v or look(g, fields, parts[3])
    elif len(parts) == 4 and parts[1] == "info_line" and parts[2] in ("name", "comment"):
        v = look("info_toggle", ("prettyName", "name") if parts[2] == "name" else ("comment",), parts[3])
    elif len(parts) == 4 and parts[1] == "renderer_toggle" and parts[2] in ("name", "comment"):
        name = RENDERER_ALIASES.get(parts[3], parts[3])
        v = look("render_toggle", ("prettyName", "name") if parts[2] == "name" else ("comment",), name)
    elif len(parts) == 4 and parts[1] == "structure_toggle" and parts[2] in ("name", "comment"):
        v = look("structure_toggle", ("prettyName", "name") if parts[2] == "name" else ("comment",), parts[3])
    elif len(parts) == 5 and parts[1] == "structure_toggle" and parts[2] == "color":
        field = "full_box" if parts[3] == "main" else "components"
        v = look("structure_toggle", (field + ".prettyName", field + ".name"), parts[4])
    if not v and en.strip().lower() in by_english:
        v = ja[by_english[en.strip().lower()]]
        if placeholders(v) != placeholders(en):
            v = None
    # sakura's file still has English texts in places; keep ours for those.
    if not v or v == en or not NATIVE.search(v):
        continue
    # Keep the port's notes about the Bedrock behaviour (in English).
    note = en.find("§6Port:")
    if note >= 0 and "§6Port:" not in v:
        v = v.rstrip() + "\n\n" + en[note:]
    out[key] = v

(LANG / (CODE + ".json")).write_text(json.dumps(dict(sorted(out.items())), ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
print(f"{len(out)} of {len(ours)} keys translated")

# The port's own translations for languages without a hand-kept
# <code>.port.json (tools/lang_port_cjk.tsv).
COLUMNS = {"zh_CN": 1, "zh_TW": 2, "ko_KR": 3}
if CODE in COLUMNS:
    port = {}
    for line in (ROOT / "tools" / "lang_port_cjk.tsv").read_text(encoding="utf-8").splitlines():
        if not line or line.startswith("#"):
            continue
        cols = line.split("\t")
        key, v = cols[0], cols[COLUMNS[CODE]]
        if v == "-" or key not in ours:
            continue
        v = v.replace("\\n", "\n")
        if placeholders(v) != placeholders(ours[key]):
            print(f"placeholder mismatch: {key}")
            continue
        port[key] = v
    (LANG / (CODE + ".port.json")).write_text(json.dumps(port, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"{len(port)} port strings")
