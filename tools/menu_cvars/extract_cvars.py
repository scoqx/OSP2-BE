"""Extract cvars of OSP2-BE cgame and ui: defaults, flags, descriptions and
where the mod code uses them. Writes cvars.json next to this script (not tracked).
Part of tools/menu_cvars, run through gen_menu_cvars.py."""
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", "code"))
OUT = os.path.join(HERE, "cvars.json")

C_STR = r'"((?:[^"\\]|\\.)*)"'


def unescape(s):
    return (s.replace(r"\"", '"').replace(r"\n", "\n").replace(r"\t", "\t")
             .replace("\\\\", "\\"))


def strip_comments(src):
    src = re.sub(r"/\*.*?\*/", "", src, flags=re.S)
    return re.sub(r"//[^\n]*", "", src)


def table_body(src, start_pat):
    m = re.search(start_pat, src)
    if not m:
        return ""
    i = src.index("{", m.end() - 1)
    depth = 0
    for j in range(i, len(src)):
        if src[j] == "{":
            depth += 1
        elif src[j] == "}":
            depth -= 1
            if depth == 0:
                return src[i + 1:j]
    return ""


def read(path):
    return open(os.path.join(ROOT, path), encoding="utf-8", errors="replace").read()


cvars = {}

# cgame: { &vmCvar, "name", "default", FLAGS, callback },
cg = strip_comments(read(r"cgame\cg_main.c"))
for body_pat in (r"cvarTable_t\s+cvarTable\s*\[\]\s*=", r"cvarTable_t\s+cvarTable_temp\s*\[\]\s*="):
    body = table_body(cg, body_pat)
    for m in re.finditer(r"\{\s*&\s*(\w+)\s*,\s*" + C_STR + r"\s*,\s*" + C_STR + r"\s*,\s*([^,}]*)(?:,\s*(\w+))?", body):
        name = unescape(m.group(2))
        cvars.setdefault(name.lower(), {
            "name": name, "module": "cgame", "vm": m.group(1), "default": unescape(m.group(3)),
            "flags": m.group(4).strip(), "desc": "", "callback": m.group(5) or "",
        })

# ui: UI_CVAR(vm, "name", "default", FLAGS)
ui = strip_comments(read(r"q3_ui\ui_cvar.h"))
for m in re.finditer(r"UI_CVAR\(\s*(\w+)\s*,\s*" + C_STR + r"\s*,\s*" + C_STR + r"\s*,\s*([^)]*)\)", ui):
    name = unescape(m.group(2))
    cvars.setdefault(name.lower(), {
        "name": name, "module": "ui", "vm": m.group(1), "default": unescape(m.group(3)),
        "flags": m.group(4).strip(), "desc": "",
    })

# descriptions (active entries only: comments stripped)
for path in (r"cgame\cg_cvardescriptions.c", r"q3_ui\ui_cvardescriptions.c"):
    src = strip_comments(read(path))
    for m in re.finditer(r"\{\s*" + C_STR + r"\s*,\s*((?:" + C_STR + r"\s*)+)\}", src):
        name = unescape(m.group(1)).lower()
        parts = re.findall(C_STR, m.group(2))
        desc = unescape("".join(parts))
        if name in cvars and not cvars[name]["desc"]:
            cvars[name]["desc"] = desc

# where each cvar is used: its vmCvar_t variable or its quoted name,
# outside the files that only define or describe it
DEFINING = {"cgame/cg_main.c", "cgame/cg_cvardescriptions.c",
            "q3_ui/ui_cvar.h", "q3_ui/ui_cvardescriptions.c", "q3_ui/ui_main.c"}
# per file: identifiers and quoted strings (lowercased), for O(1) lookups
idents = {}
quoted = {}
for base, _, files in os.walk(ROOT):
    for f in files:
        if f.endswith((".c", ".h")):
            rel = os.path.relpath(os.path.join(base, f), ROOT).replace(os.sep, "/")
            if rel.startswith(("tests/", "tools/", "be_ui/")) or rel in DEFINING:  # be_ui only shows cvars
                continue
            text = strip_comments(open(os.path.join(base, f), encoding="utf-8", errors="replace").read())
            # extern declarations are not uses; macros in headers are
            text = "\n".join(l for l in text.split("\n") if not re.match(r"\s*extern\s+vmCvar_t", l))
            idents[rel] = set(re.findall(r"[A-Za-z_]\w*", text))
            quoted[rel] = set(s.lower() for s in re.findall(r'"([^"\\\n]*)"', text))

for c in cvars.values():
    vm = c["vm"]
    lname = c["name"].lower()
    # a change callback reads the value (cvart->string) even when the variable is never named
    cb = c.get("callback", "")
    cb = cb if cb and cb != "NULL" else None
    c["used"] = sorted(rel for rel in idents
                       if vm in idents[rel] or lname in quoted[rel] or (cb and cb in idents[rel]))

data = sorted(cvars.values(), key=lambda c: (c["module"], c["name"].lower()))
json.dump(data, open(OUT, "w", encoding="utf-8"), ensure_ascii=False, indent=1)

n_desc = sum(1 for c in data if c["desc"].strip())
print("cvars:", len(data), "cgame:", sum(c["module"] == "cgame" for c in data),
      "ui:", sum(c["module"] == "ui" for c in data), "with desc:", n_desc)
print("written", OUT)
