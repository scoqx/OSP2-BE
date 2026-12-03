"""Cvar descriptions of the new menu and checks of its settings table.

    python tools/menu_cvars/gen_menu_cvars.py           # write
    python tools/menu_cvars/gen_menu_cvars.py --check   # only check the table

Steps:
  1. extract_cvars.py  - cvar tables of cgame/ui + descriptions + usage -> cvars.json
  2. classify_cvars.py - control type, hidden ones, categories (overrides.py)
                         and the catalog docs/new-menu-cvars.md
  3. this script       - code/be_ui/screens/beui_cvar_desc.c (tooltips, cgame defaults)
                         and the check of code/be_ui/screens/beui_settings_data.c

The settings table itself is written by hand. The check finds cvars of the
catalog that are neither in the settings nor on the player screen, cvars shown
twice, cvars that are gone, long or non-ASCII labels, and bitmask options that
differ from the description of the cvar.
"""
import os
import re
import runpy
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
SCREENS = os.path.join(REPO, "code", "be_ui", "screens")
DOC = os.path.join(REPO, "docs", "new-menu-cvars.md")
CHECK = "--check" in sys.argv[1:]

sys.dont_write_bytecode = True
runpy.run_path(os.path.join(HERE, "extract_cvars.py"), run_name="__main__")
tmp_doc = os.path.join(tempfile.mkdtemp(), "catalog.md") if CHECK else None
sys.argv = [sys.argv[0], tmp_doc or DOC]
sys.path.insert(0, HERE)
M = runpy.run_path(os.path.join(HERE, "classify_cvars.py"), run_name="__main__")

clean = M["clean"]
parse_options = M["parse_options"]
shown = M["shown"]
data = M["data"]

NUM = r"-?\d+(?:\.\d+)?"

# --------------------------------------------------------------------------
# texts that differ from the cvar descriptions
# --------------------------------------------------------------------------

# rows with the opposite meaning of their cvar (BES_INV)
TOOLTIP_OVERRIDES = {
    "cg_noTaunt": "Gesture animation and sound.",
    "cg_noExplosions": "Explosions of projectiles and weapon impacts.",
    "cg_noProjectileTrail": "Trails of rockets, grenades and old plasma.",
    "cg_lightningHide": "Draw the lightning gun beam.",
    "cg_lightningSilent": "Hit sound of the lightning gun.",
    "cg_noChatBeep": "Beep when a chat message comes.",
    "cg_noTeamChatBeep": "Beep when a team chat message comes.",
    "cg_noVoteBeep": "Beep when a vote starts.",
    "cg_noLeadSounds": "Announcer tells who leads in non-team modes.",
    "cg_noItemUseSound": "Sound when there is no item to use.",
    "cg_nopredict": "Your movement is shown at once, without waiting for the server.",
    "cg_NoMOTDDisplayDuringDemo": "Show the message of the day when watching demos.",
    "r_fastsky": "Draw the sky (off: a flat color).",
}

# engine settings: not in the cvar tables of the mod
ENGINE_DESC = {
    "sensitivity": "Mouse sensitivity.",
    "m_filter": "Smooth mouse input by averaging the last two mouse movements.",
    # the Acceleration combo of the menu shows cl_mouseAccelStyle and cl_mouseAccel as one choice
    "cl_mouseAccelStyle": "Mouse acceleration: the faster you move the mouse, the higher the sensitivity. "
                          "^3Classic^7 - the original Q3 one: sensitivity grows with the mouse speed in a line. "
                          "^3Power^7 - ioq3 / Quake3e curve: almost no change on slow moves, grows faster on fast ones.",
    "cl_mouseAccel": "Strength of the mouse acceleration, ^20^7 - off. Classic: added to the sensitivity per unit of "
                     "mouse speed; the higher the mouse DPI, the smaller the value you need. Power: the exponent of "
                     "the curve, ^22^7 - in a line. ^3cl_showMouseRate 1^7 prints the speed of your moves.",
    "cl_mouseAccelOffset": "Power acceleration only: mouse speed (counts per ms) where the acceleration doubles the "
                           "movement at 1000 fps; at lower fps it does less. Smaller values - stronger acceleration.",
    "cl_freelook": "Look up and down with the mouse.",
    "cl_run": "Run by default; hold the walk key to walk.",
    "cl_autoRecordDemo": "Record a demo of every game you start or join.",
    "in_joystick": "Enable joystick input.",
    "joy_threshold": "Dead zone of the joystick axes.",
    "r_gamma": "Overall brightness (gamma).",
    "r_mode": "Video mode. ^3Desktop^7 uses the desktop resolution. Applies after ^3vid_restart^7.",
    "r_fullscreen": "Fullscreen or window. Applies after ^3vid_restart^7.",
    "r_swapinterval": "Wait for the monitor refresh (vertical sync).",
    "r_colorbits": "Color depth of the frame buffer. Applies after ^3vid_restart^7.",
    "r_picmip": "Texture detail: lower values give sharper textures. Applies after ^3vid_restart^7.",
    "r_texturebits": "Texture color depth. Applies after ^3vid_restart^7.",
    "r_texturemode": "Texture filtering.",
    "r_lodbias": "Detail of curved surfaces and models at a distance. Applies after ^3vid_restart^7.",
    "r_vertexlight": "Use vertex lighting instead of lightmaps. Applies after ^3vid_restart^7.",
    "r_dynamiclight": "Dynamic lights from rockets, plasma and other effects.",
    "r_fastsky": "Draw the sky as a flat color (off = high quality sky).",
    "s_musicvolume": "Music volume.",
    "s_khz": "Sound mixing rate. Applies after ^3snd_restart^7.",
    "rate": "Maximum bytes per second the server may send to you.",
    "cl_allowdownload": "Download missing maps and models from servers.",
}

# --------------------------------------------------------------------------
# helpers
# --------------------------------------------------------------------------

def ascii(s):
    s = s.replace("—", "-").replace("–", "-").replace("’", "'").replace(" ", " ")
    return "".join(ch for ch in s if 32 <= ord(ch) < 127)


def cstr(s):
    s = ascii(s)
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def tooltip_text(desc):
    """description without value lists / argument formats"""
    keep = []
    for line in desc.split("\n"):
        raw = line
        t = clean(line).strip()
        if not t:
            continue
        # value lines: "  ^20^7 - off", "  1 - ...", '"color" - ...', '<color> ...'
        if re.match(r"^\s*(\^2)?" + NUM + r"(\^7)?(\s*[-,]|\s*$)", raw) or re.match(r'^\s*"', raw) \
                or re.match(r"^\s*<", raw) or re.match(r"^\s*\^2-?\d", raw):
            continue
        # inline argument hints
        line = re.sub(r"\s*Set \^20\^7 to [^.\n]*\.?", "", line)
        line = re.sub(r"\s*Set 0 to [^.\n]*\.?", "", line)
        line = re.sub(r"\s*Bitmask:?", "", line)
        line = re.sub(r"\s*\^2" + NUM + r"\^7\s*-\s*\^2" + NUM + r"\^7.*$", "", line)
        line = re.sub(r"\s*-\s*" + NUM + r"\s*-\s*" + NUM + r"\s*$", "", line)
        line = line.strip().rstrip(":").strip()
        if clean(line).strip():
            keep.append(line)
    text = " ".join(keep)
    text = re.sub(r"\s+", " ", text).strip()
    return ascii(text)


# --------------------------------------------------------------------------
# descriptions
# --------------------------------------------------------------------------

descs = {}
for c in data:
    t = tooltip_text(c["desc"])
    if t:
        descs[c["name"].lower()] = (c["name"], t)
for k, v in ENGINE_DESC.items():
    descs.setdefault(k, (k, v))
for k, v in TOOLTIP_OVERRIDES.items():
    descs[k.lower()] = (k, v)

entries = "\n".join("\t{ %s, %s }," % (cstr(n), cstr(t)) for _, (n, t) in sorted(descs.items()))

desc_c = r'''/*
===========================================================================
beui_cvar_desc.c - long descriptions of cvars for tooltips

GENERATED by tools/menu_cvars/gen_menu_cvars.py - do not edit by hand.
Text comes from cg_cvardescriptions.c / ui_cvardescriptions.c without the
value lists (those are shown by the controls themselves).
Sorted by lowercased name for a binary search.
===========================================================================
*/

#include "../beui_local.h"
#include "beui_settings_data.h"

typedef struct
{
	const char* name;
	const char* desc;
} beuiCvarDesc_t;

static const beuiCvarDesc_t beui_cvarDescs[] =
{
''' + entries + r'''
};

const char* BEUI_CvarDescription(const char* cvar)
{
	int lo = 0;
	int hi = ARRAY_LEN(beui_cvarDescs) - 1;

	if (!cvar || !cvar[0])
	{
		return NULL;
	}
	while (lo <= hi)
	{
		int mid = (lo + hi) / 2;
		int cmp = Q_stricmp(cvar, beui_cvarDescs[mid].name);

		if (!cmp)
		{
			return beui_cvarDescs[mid].desc;
		}
		if (cmp < 0)
		{
			hi = mid - 1;
		}
		else
		{
			lo = mid + 1;
		}
	}
	return NULL;
}
'''

# --------------------------------------------------------------------------
# cgame defaults: registered by the new menu at start, so a cvar that is not
# in the player's config shows its default before cgame ever ran
# --------------------------------------------------------------------------

FLAG_VALUES = {"CVAR_ARCHIVE": 1, "CVAR_USERINFO": 2, "CVAR_LATCH": 32, "CVAR_TEMP": 256,
               "CVAR_NORESTART": 1024, "CVAR_NEW": 2048, "CVAR_NODEFAULT": 0x4000,
               "CVAR_ARCHIVE_ND": 0x4001, "CVAR_NOTABCOMPLETE": 0x20000, "CVAR_NOTABCOMPL": 0x20000, "0": 0}
UNSAFE = ("CVAR_ROM", "CVAR_INIT", "CVAR_SYSTEMINFO", "CVAR_SERVERINFO", "CVAR_CHEAT")

# cgame cvars Quake3e registers itself (CL_Init) before the mod runs: the
# default of cg_main.c never reaches them, the engine one does
ENGINE_FIRST = {"cg_autoswitch": "1", "cl_maxpackets": "125", "cg_predictitems": "1", "cg_viewsize": "100"}

defaults = []
latched = []
for c in data:
    if c["module"] != "cgame":
        continue
    toks = [t.strip() for t in re.split(r"\|", c["flags"]) if t.strip()]
    if any(t in UNSAFE for t in toks):
        continue
    value = 0
    ok = True
    for t in toks:
        if t not in FLAG_VALUES:
            ok = False
            break
        value |= FLAG_VALUES[t]
    if not ok:
        continue
    default = c["default"]
    engine = ENGINE_FIRST.get(c["name"].lower())
    if engine is not None and engine != default:
        # the engine registers it first: its default is the real one (trap_Cvar_Reset gives it)
        print("WARNING: %s - cg_main.c default %r, the engine registers %r first" % (c["name"], default, engine))
        default = engine
    defaults.append("\t{ %s, %s, 0x%x }," % (cstr(c["name"]), cstr(default), value))
    if value & FLAG_VALUES["CVAR_LATCH"]:
        latched.append(c["name"])

# engine cvars of the settings rows: Quake3e defaults (client, renderer,
# renderervk; Windows / Linux), for the "changed" mark of the settings screen
ENGINE_DEFAULTS = [
    ("cl_allowDownload", "1"), ("cl_freelook", "1"), ("cl_mouseAccel", "0"),
    ("cl_mouseAccelOffset", "5"), ("cl_mouseAccelStyle", "0"), ("cl_run", "1"), ("cl_autoRecordDemo", "0"),
    ("in_joystick", "0"), ("joy_threshold", "0.15"), ("m_filter", "0"),
    ("r_colorbits", "0"), ("r_dynamiclight", "1"), ("r_fastsky", "0"),
    ("r_fullscreen", "1"), ("r_gamma", "1"), ("r_lodBias", "-2"), ("r_mode", "-2"),
    ("r_picmip", "0"), ("r_swapInterval", "0"), ("r_textureMode", "GL_LINEAR_MIPMAP_NEAREST"),
    ("r_texturebits", "0"), ("r_vertexLight", "0"), ("rate", "25000"), ("s_khz", "22"),
    ("s_musicVolume", "0.25"), ("sensitivity", "5"),
]
engine_defaults = ["\t{ %s, %s, 0 }," % (cstr(n), cstr(v)) for n, v in ENGINE_DEFAULTS]

# engine cvars of the settings rows that Quake3e registers with CVAR_LATCH
ENGINE_LATCHED = ["in_joystick", "r_colorbits", "r_fullscreen", "r_mode", "r_picmip",
                  "r_swapInterval", "r_texturebits", "r_vertexLight", "s_khz"]
latched_names = ["\t%s," % cstr(n) for n in sorted(set(latched) | set(ENGINE_LATCHED), key=str.lower)]

desc_c += r'''
/*
cgame cvars with their defaults and flags (unsafe flags - ROM, INIT,
SYSTEMINFO, SERVERINFO, CHEAT - are left to cgame). Registering keeps
values that already exist (config, command line); missing ones get the
same default cgame would give them.
*/
typedef struct
{
	const char* name;
	const char* value;
	int         flags;
} beuiCvarDefault_t;

static const beuiCvarDefault_t beui_cgameDefaults[] =
{
''' + "\n".join(defaults) + r'''
};

void BEUI_RegisterCgameDefaults(void)
{
	static vmCvar_t dummy;
	int i;

	for (i = 0; i < (int)ARRAY_LEN(beui_cgameDefaults); i++)
	{
		trap_Cvar_Register(&dummy, beui_cgameDefaults[i].name, beui_cgameDefaults[i].value, beui_cgameDefaults[i].flags);
	}
}

/* engine cvars of the settings rows with their Quake3e defaults */
static const beuiCvarDefault_t beui_engineDefaults[] =
{
''' + "\n".join(engine_defaults) + r'''
};

const char* BEUI_CvarDefault(const char* cvar)
{
	int i;

	for (i = 0; i < (int)ARRAY_LEN(beui_cgameDefaults); i++)
	{
		if (!Q_stricmp(beui_cgameDefaults[i].name, cvar))
		{
			return beui_cgameDefaults[i].value;
		}
	}
	for (i = 0; i < (int)ARRAY_LEN(beui_engineDefaults); i++)
	{
		if (!Q_stricmp(beui_engineDefaults[i].name, cvar))
		{
			return beui_engineDefaults[i].value;
		}
	}
	return UI_CvarDefault(cvar);
}

/* latched cvars: CVAR_LATCH of cgame and of the engine settings rows */
static const char* const beui_latchedCvars[] =
{
''' + "\n".join(latched_names) + r'''
};

/* UIK latched hook: the default of a latched cvar, NULL for the others */
const char* BEUI_CvarLatchedDefault(const char* cvar)
{
	const char* def;
	int         i;

	for (i = 0; i < (int)ARRAY_LEN(beui_latchedCvars); i++)
	{
		if (!Q_stricmp(beui_latchedCvars[i], cvar))
		{
			def = BEUI_CvarDefault(cvar);
			return def ? def : "";
		}
	}
	return NULL;
}
'''


# --------------------------------------------------------------------------
# check of the settings table
# --------------------------------------------------------------------------

LABEL_MAX = 34
ENGINE_CVARS = set(n.lower() for n in ENGINE_DESC) | {"m_pitch", "com_blood", "s_volume", "s_ambient"}
RECT_CVARS = {"bestats": ["cg_bestats_pos"], "chat": ["cg_chatWindowPos", "cg_chatWindowSize"]}


def check_table():
    problems = []
    src = open(os.path.join(SCREENS, "beui_settings_data.c"), encoding="utf-8").read()
    table = src[src.index("beui_settings[] ="):]
    player_src = open(os.path.join(SCREENS, "beui_player.c"), encoding="utf-8").read()
    # rows of the player screen, not every cvar its code only reads
    on_player = set(n.lower() for n in re.findall(r'B[PH]P?C?_\w+\("[^"]*", "(\w+)"', player_src))
    on_player |= {"handicap", "name", "model", "headmodel", "cg_teammodel", "cg_enemymodel"}

    in_menu = {}
    n_adv = n_basic = n_keys = 0
    group = ""
    for m in re.finditer(r'BES_(\w+)\("([^"]*)"(?:, "([^"]*)")?([^\n]*)', table):
        kind, label, cvar, rest = m.groups()
        if any(not 32 <= ord(ch) < 127 for ch in label):
            problems.append("label is not ASCII: %r" % label)
        if len(label) > LABEL_MAX:
            problems.append("label is too long: %s" % label)
        if kind in ("CAT", "GRP"):
            group = label
            continue
        if kind == "KEY":
            n_keys += 1
            continue
        if "BES_F_ADV" in rest:
            n_adv += 1
        else:
            n_basic += 1
        if kind in ("ACT", "MODS", "XPV"):
            continue
        names = [cvar]
        if kind == "RCT":
            names = RECT_CVARS.get(cvar, [])
            if not names:
                problems.append("unknown layout element: %s" % cvar)
        elif kind == "HCL":
            names = [cvar] + [cvar + p for p in ("High", "Mid", "Low")]
        for n in names:
            part = re.match(r", (\d)", rest).group(1) if kind == "SZP" else ""
            if n.lower() + part in in_menu:
                problems.append("%s: shown twice (%s, %s)" % (n, in_menu[n.lower() + part], group))
            in_menu[n.lower() + part] = group
    menu_names = set(re.sub(r"(size|offset)[01]$", r"\1", n) for n in in_menu)

    known = dict((c["name"].lower(), c) for c in data)
    for n in sorted(menu_names):
        if n not in known and n not in ENGINE_CVARS:
            problems.append("%s: no such cvar" % n)
        if n in on_player:
            problems.append("%s: also on the player screen" % n)
    for subs in shown.values():
        for items in subs.values():
            for c in items:
                n = c["name"].lower()
                if n not in menu_names and n not in on_player:
                    problems.append("%s: not in the menu" % c["name"])

    # bitmasks against the descriptions
    sets = dict((m.group(1), m.group(2)) for m in re.finditer(r"uikFlag_t b_(\w+)\[\] =\s*\{(.*?)\};", src, re.S))
    bases = dict((m.group(1), int(m.group(2))) for m in
                 re.finditer(r"uikFlagSet_t f_(\w+) = \{ \w+, ARRAY_LEN\(\w+\), (\d+),", src))
    for m in re.finditer(r'BES_FLG\("[^"]*", "(\w+)", &f_(\w+)', table):
        name, sid = m.groups()
        if sid not in sets or name.lower() not in known:
            problems.append("%s: no options" % name)
            continue
        bits = set(int(b) for b in re.findall(r"\{\s*(\d+),", sets[sid]))
        bits |= {bases[sid]} - {0}
        # "^21^7 - text" lines and "^21^7 text" lines
        desc = known[name.lower()]["desc"]
        want = set(int(v) for v in re.findall(r"(?:^|\n)\s*(?:\^2)?(\d+)(?:\^7)?\s*(?:-\s)?\s*\S", desc))
        want = set(v for v in want if v > 0 and not v & (v - 1))
        if name.lower() == "cg_teamtaskwheel":
            want.add(1)      # any value turns it on, bit 1 is free
        if want and bits != want:
            problems.append("%s: options %s, description %s" % (name, sorted(bits), sorted(want)))

    print("settings: basic %d, advanced only %d, keys %d" % (n_basic, n_adv, n_keys))
    for p in problems:
        print("CHECK:", p)
    print("check: %d problem(s)" % len(problems))
    return 1 if problems else 0


if not CHECK:
    open(os.path.join(SCREENS, "beui_cvar_desc.c"), "w", encoding="utf-8", newline="\n").write(desc_c)
    print("cgame defaults:", len(defaults), "descriptions:", len(descs))
sys.exit(check_table())
