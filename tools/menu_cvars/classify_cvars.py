"""Classify OSP2-BE cvars: control type, values, category. Writes a markdown catalog."""
import json
import os
import re
import sys
from collections import OrderedDict, defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "cvars.json")
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "catalog.md")

data = json.load(open(SRC, encoding="utf-8"))


def clean(s):
    """strip Q3 color codes"""
    return re.sub(r"\^[0-9a-zA-Z]", "", s)


NUM = r"-?\d+(?:\.\d+)?"


# --------------------------------------------------------------------------
# control type
# --------------------------------------------------------------------------

def parse_options(desc):
    """'^20^7 - off' style lines -> [(value, text)]"""
    opts = []
    for m in re.finditer(r"\^2(" + NUM + r")\^7\s*(?:[-\u2013\u2014:]|,)\s*(?!\^2" + NUM + r"\^7)([^\n]*)", desc):
        text = clean(m.group(2)).strip().rstrip(".")
        if text:
            opts.append((m.group(1), text))
    # "  0 - hidden" without color codes
    if not opts:
        for m in re.finditer(r"(?m)^\s+(" + NUM + r")\s*-\s*([^\n]+)", desc):
            opts.append((m.group(1), clean(m.group(2)).strip()))
    seen = OrderedDict()
    for v, t in opts:
        seen.setdefault(v, t)
    return list(seen.items())


def parse_range(desc):
    m = re.search(r"\^2(" + NUM + r")\^7\s*-\s*\^2(" + NUM + r")\^7", desc)
    if m:
        return m.group(1), m.group(2)
    m = re.search(r"(?<![\w.])(" + NUM + r")\s*-\s*(" + NUM + r")(?![\w.])", clean(desc))
    if m and "." in (m.group(1) + m.group(2)):
        return m.group(1), m.group(2)
    return None


def is_number(s):
    return re.fullmatch(NUM, s.strip() or "x") is not None


def range_type(default, lo, hi):
    """SLIDER, or SLIDER? when the default is outside the documented range"""
    try:
        v, a, b = float(default), float(lo), float(hi)
        if a > b:
            a, b = b, a
        if v < a or v > b:
            return "SLIDER?"
    except ValueError:
        return "SLIDER?"
    return "SLIDER"


def control_of(c):
    name = c["name"].lower()
    desc = c["desc"]
    d = clean(desc).lower()
    default = c["default"]

    if re.fullmatch(r"cg_drawcrosshair(gauntlet|machinegun|shotgun|grenadelauncher|rocketlauncher|lightning|railgun|plasmagun|bfg)?", name):
        return "CROSSHAIR", "crosshair picker: -1 general, 0 none, 1..N", ""
    if re.fullmatch(r"\d+(\.\d+)? \d+(\.\d+)?", default) and "size" in d:
        return "SIZE WxH", "\"w h\" or one number, e.g. " + default, ""
    if name in ("cg_teamcolors", "cg_enemycolors"):
        return "COLOR x4", "rail / head / body / legs (old combined form; *ModelColors and *RailColors override it)", ""
    if name == "cg_markteam":
        return "TEXT", "player IDs separated by spaces, -1 off", ""
    if re.search(r"modelcolors$", name):
        return "COLOR x3", "head / body / legs: 3 color codes or 18 hex", ""
    if re.search(r"railcolors$", name):
        return "COLOR x2", "core / rings: 2 color codes or 12 hex", ""
    if "color name" in d or "\"color\"" in d or re.search(r"(color|colour)$", name) and not is_number(default):
        te = " + T/E" if re.search(r"\bt or e\b|team/enemy", d) else ""
        return "COLOR", "name, digit, letter, hex" + te, ""
    if "font index" in d or name.endswith("font") and is_number(default):
        return "FONT", "font index (/fonts)", ""
    if re.search(r"width\^?7?x\^?2?h|widthxheight|width x height", d) or re.fullmatch(r"\d+x\d+", default):
        return "SIZE WxH", "e.g. " + (default or "8x12"), ""
    if "bitmask" in d or "bit mask" in d or "flags:" in d:
        opts = parse_options(desc)
        return "FLAGS", ", ".join("%s=%s" % (v, t) for v, t in opts) or "bit mask", ""
    if name.startswith("cg_exec") and name not in ("cg_exec_gametypes", "cg_exec_weapons", "cg_exec_shud"):
        return "COMMANDS", "console commands, separated by ;", ""
    if re.search(r"filename|file into", d):
        return "FILE", "file name", ""

    # one color code: "0-9 or a-z - Q3A colors"
    if re.search(r"q3a colou?rs?|0-9 or a-z", d):
        return "COLOR", "color code 0-9, a-z", ""

    opts = parse_options(desc)
    vals = [v for v, _ in opts]
    rng = parse_range(desc)
    explicit_rng = re.search(r"\^2(" + NUM + r")\^7\s*-\s*\^2(" + NUM + r")\^7", desc)

    # "0" is often given only as "Set 0 to disable/hide"
    if opts and "0" not in vals and re.search(r"set \^?2?0\^?7? to (disable|hide)", d):
        opts.insert(0, ("0", "off"))
        vals.insert(0, "0")

    # a real range ("^250^7 - ^21000^7 - time") beats a couple of stray labels
    numeric_labels = [t for _, t in opts if re.match(r"^" + NUM, t)]
    if explicit_rng and (len(opts) < 3 or numeric_labels):
        lo, hi = explicit_rng.group(1), explicit_rng.group(2)
        if lo == "1" and re.search(r"set \^?2?0\^?7? to (disable|hide)", d):
            return range_type(default, "0", hi), "0 off, 1 .. %s" % hi, ""
        return range_type(default, lo, hi), "%s .. %s" % (lo, hi), ""

    if opts and len(opts) >= 2 and not (rng and all("." in v for v in vals)):
        if set(vals) <= {"0", "1"}:
            return "TOGGLE", " / ".join("%s %s" % (v, t) for v, t in opts), ""
        powers = [v for v in vals if v in ("1", "2", "4", "8", "16", "32", "64", "128")]
        if len(powers) >= 3 and set(vals) <= {"0", "1", "2", "4", "8", "16", "32", "64", "128"} and "4" in vals:
            return "FLAGS", ", ".join("%s=%s" % (v, t) for v, t in opts), ""
        return "SWITCH", " | ".join("%s %s" % (v, t) for v, t in opts), ""

    if rng:
        return range_type(default, rng[0], rng[1]), "%s .. %s" % rng, ""

    if re.search(r"set \^?2?0\^?7? to (disable|hide|use|draw|print|show|enable|make)|set 0 to disable|enable|disable", d) and default in ("0", "1"):
        return "TOGGLE", "0 off / 1 on", ""

    if default in ("0", "1") and not desc.strip():
        return "TOGGLE?", "0 / 1 (no description)", ""
    if is_number(default):
        return "NUMBER" if "." not in default else "SLIDER?", "range unknown", ""
    if default == "" and not desc.strip():
        return "TEXT?", "", ""
    return "TEXT", "", ""


# --------------------------------------------------------------------------
# category
# --------------------------------------------------------------------------

HIDDEN_NAMES = re.compile(
    r"^(server\d+|ui_mappage|g_sp|g_arenasfile|g_botsfile|uc_|cl_paused|com_buildscript|osp_|be_features"
    r"|cl_reconnectargs|ui_pallete_type|be_browser|ui_cdkeychecked|compilation|teamoverlay2?$|ui_(ffa|tourney|team|ctf)_"
    r"|ui_spselection|ui_browser|ui_server\d|cg_debug|r_show|snaps$|g_synchronousclients|g_snapvectors"
    r"|cg_belasttellsender|cg_showmiss|cg_stereoseparation|cg_hitboxcolor)")


# cvars removed from the menu for good (excluded_cvars.txt)
EXCLUDED = []
for _line in open(os.path.join(HERE, "excluded_cvars.txt"), encoding="utf-8"):
    _line = _line.split("#", 1)[0].strip()
    if _line:
        _parts = _line.split(None, 1)
        EXCLUDED.append((_parts[0].lower(), _parts[1].strip() if len(_parts) > 1 else ""))


def excluded_reason(name):
    for pat, why in EXCLUDED:
        if (pat.endswith("*") and name.startswith(pat[:-1])) or name == pat:
            return "Исключено навсегда (excluded_cvars.txt)"
    return None


def hidden_reason(c):
    name = c["name"].lower()
    excl = excluded_reason(name)
    if excl:
        return excl
    flags = c["flags"]
    d = clean(c["desc"]).lower()
    used = c.get("used", [])
    if name.startswith("cf_"):
        return "Шрифты старого OSP HUD (cf_)"
    if used == ["cgame/cg_osphud.c"]:
        return "Старый OSP HUD (используется только в cg_osphud.c)"
    if not used and name in getattr(OV, "FORCE_USED", ()):
        used = ["be_ui"]
    if not used and not name.startswith(("server", "ui_mappage")):
        if re.match(r"^(r_|cl_|com_|s_|m_|timescale$|snaps$)", name):
            return "Движковый cvar (мод его не читает)"
        return "Не используется в коде мода"
    if re.match(r"\W*(probably useless|useless|not working)", d):  # only when the description starts so
        return "Не работает или бесполезен (по описанию)"
    if "CVAR_CHEAT" in flags or "cheat protected" in d:
        return "Чит-защищённый или отладка"
    if "CVAR_ROM" in flags or "CVAR_INIT" in flags:
        return "Только чтение (ROM/INIT)"
    if "CVAR_SYSTEMINFO" in flags or "set by server" in d:
        return "Задаёт сервер"
    if HIDDEN_NAMES.search(name) or "debug" in name:
        if name.startswith("be_browser") or name in ("ui_pallete_type",) or name.startswith("server"):
            return "Внутреннее состояние меню"
        if name.startswith("ui_") and re.search(r"_(fraglimit|timelimit|friendly|capturelimit)$", name):
            return "Создание сервера (экран Create)"
        return "Служебное"
    return None


# (category, subcategory, regex on lowercased name) - first match wins
RULES = [
    ("Игрок", "Игрок", r"^handicap$|^cg_respawnweapon|^cg_autoswitch|^cg_ammocheck|^cg_autohop|^cg_notaunt"),
    ("Автоматизация", "Команды по событиям", r"^cg_exec|^cg_clientlog|^cg_clearonlevelload"),
    ("Прицел", "Выбор и размер", r"^cg_drawcrosshair$|^cg_drawcrosshairbfg|^cg_crosshairsize|^cg_crosshair(x|y)$|^ch_crosshair45|^ch_crosshairautoscale|^cg_crosshairaspect"),
    ("Прицел", "Цвет и прозрачность", r"^ch_crosshair(color|opaque)$|^cg_crosshairhealth"),
    ("Прицел", "Декор", r"^ch_crosshairdecor(?!action)"),
    ("Прицел", "Реакция на попадание", r"^ch_crosshair(decor)?action|^cg_crosshairpulse"),
    ("Прицел", "Цель под прицелом", r"crosshairnames|crosshairteaminfo|teamcrosshairhealth|^cg_drawcrosshairnames"),
    ("Прицел", "По оружию", r"crosshair"),

    ("HUD", "SuperHUD", r"^cg_shud|^ch_file$|^cg_hud"),
    ("HUD", "OSP HUD", r"^cg_enableosphud|^ch_(statusbar|graphs|drawhealthmeters|3wavefont|teambackground|drawflagnames|weaponswitch|weaponlist|drawspeed|pickupitem|drawpickup|fragmessage|recordmessage)"),
    ("HUD", "Шрифты OSP HUD", r"^cf_"),
    ("HUD", "Team overlay", r"teamoverlay"),
    ("HUD", "Здоровье и броня", r"^cg_health"),
    ("HUD", "Элементы экрана", r"^cg_draw|lagometer|^cg_fps|^cg_timer|^cg_(attacker|ammowarning|lowammo|rewards|icons|status)|^cg_2d|^cg_centertime|^cg_hide|^cg_countdowntimer|^cg_numbersset|^cg_nomip|^cg_oldfloatsprites|^cg_disabletexteffects"),

    ("HUD", "Окно чата", r"chatwindow|^cg_chatbox|emoji"),
    ("Чат и сообщения", "Чат", r"chat|teamchat|^ch_inverseteamchat|^ch_teamchatonly|chatfilter"),
    ("Чат и сообщения", "Сообщения и килфид", r"obituar|message|centerprint|^cg_print|notify|^ch_colorlocations|^ch_filterlocations|location"),

    ("Звук", "Звуки", r"sound|announcer|hitbeep|killbeep|beep|footstep|^s_|^cg_hitsound|music|^cg_nochatbeep|^cg_mutemyjump"),

    ("Оружие и эффекты", "Railgun", r"rail"),
    ("Оружие и эффекты", "Lightning gun", r"lightning|^cg_lg"),
    ("Оружие и эффекты", "Plasma и гранаты", r"plasma|grenade"),
    ("Оружие и эффекты", "Ракеты и снаряды", r"rocket|projectile|missile|smoke|trail"),
    ("Оружие и эффекты", "Модель оружия", r"^cg_(drawgun|gun|weaponbob|fovgun|weaponcolor|weaponmodel)|^cg_(railcolors)"),
    ("Оружие и эффекты", "Попадания и эффекты", r"muzzle|flash|brass|marks|explosion|impact|blood|gib|^com_blood|damage|kick|shell|dlight|light|fragEffect|frageffect|tracer|battlesuit|breath"),

    ("Модели игроков", "Свои", r"^cg_player(model|frozen|outline)|^cg_my|^cg_ownmodel"),
    ("Модели игроков", "Противники", r"^cg_enemy"),
    ("Модели игроков", "Союзники", r"^cg_team(model|frozen|colors|outline|skin)"),
    ("Модели игроков", "Цвета команд", r"^cg_(red|blue)teamcolor|^cg_uniquecolortable|^cg_markteam"),
    ("Модели игроков", "Имена игроков", r"^cg_givename|^cg_playersx?id"),
    ("Модели игроков", "Общее", r"model|skin|bright|outline|frozen|dye|deadbod|forcemodel|playercolor|^cg_swingspeed|^cg_animspeed|corpse|ghost|xray|lean"),

    ("Предметы и мир", "Предметы", r"item|pickup|powerup"),
    ("Предметы и мир", "Мир и графика", r"worldflag|flag|fog|sky|^r_|^cg_simple|maploc|customloc|mapbundle|shadow|wall|teleport|portal"),

    ("Камера и вид", "Камера", r"fov|zoom|thirdperson|^cg_bob|viewsize|^cg_run(roll|pitch)|killcam|^com_cameramode|^cg_view|^cg_cameraorbit"),
    ("Камера и вид", "Мышь", r"^m_|sensitivity|^cg_(sens|zoomsens)|oversamplemouse"),

    ("Сеть и предсказание", "Сеть", r"predict|unlag|delag|^cl_|timenudge|smooth|pmove|^phy_|^com_maxfps|packet|ping|^cg_optimize|nudge|lerp|interpolat|overpolate|errordecay"),

    ("Табло и статистика", "Табло", r"scoreboard|^cg_score|teamtasks?_draw"),
    ("Табло и статистика", "Статистика и медали", r"stats|accuracy|award|medal|reward|^cg_be_stats|roundstat"),

    ("Метки в мире", "Командные задачи и метки", r"teamtask|marker|friend|selwheel|^cg_tasks?"),
    ("Метки в мире", "Kill confirm", r"^cg_kc|killconfirm"),
    ("Метки в мире", "Индикатор союзников", r"^cg_teamindicator|^cg_teamhealthbar"),
    ("Метки в мире", "Freeze Tag", r"freeze|thaw|frozen"),
    ("Метки в мире", "Прочее", r"^cg_team"),

    ("Наблюдение и демо", "Наблюдение", r"follow|spectat|freecam|^cg_spec|^cg_autofollow"),
    ("Наблюдение и демо", "Демо и запись", r"demo|record|autoaction|screenshot|jpeg|timescale|^cg_autoscreenshot"),

    ("Меню и интерфейс", "Новое меню (be_ui)", r"^be_newmenu|^be_browser"),
    ("Меню и интерфейс", "Шрифты и тени", r"^be_(font|ttf|info)|font"),
    ("Меню и интерфейс", "Меню", r"^ui_|^be_"),
]


def category_of(c):
    name = c["name"].lower()
    for cat, sub, rx in RULES:
        if re.search(rx, name):
            return cat, sub
    return "Прочее", "Без категории"


# --------------------------------------------------------------------------
# output
# --------------------------------------------------------------------------

def requirements(desc):
    """'Requires ^3cvar^7 ^2val^7' -> 'cvar=val'; vid_restart / snd_restart -> restart marks"""
    out = []
    for m in re.finditer(r"[Rr]equires?\s+\^3(\w+)\^7(?:\s*\^2([^\^]+)\^7)?", desc):
        cv, val = m.group(1), (m.group(2) or "").strip()
        if cv.lower() in ("vid_restart", "snd_restart"):
            out.append(cv)
        else:
            out.append("%s=%s" % (cv, val) if val else cv)
    if re.search(r"vid_restart", desc) and "vid_restart" not in out:
        out.append("vid_restart")
    seen = []
    for x in out:
        if x not in seen:
            seen.append(x)
    return ", ".join(seen)


def short(desc, limit=140):
    s = clean(desc).strip().split("\n")[0].strip()
    return (s[: limit - 1] + "\u2026") if len(s) > limit else s


def md_escape(s):
    return s.replace("|", "\\|").replace("\n", " ")


sys.path.insert(0, HERE)
import overrides as OV  # noqa: E402

CAT_ORDER = OV.CAT_ORDER + ["Прочее"]

shown = defaultdict(lambda: defaultdict(list))
hidden = defaultdict(list)
types = defaultdict(int)
by_rule = []

for c in data:
    ctl, values, _ = control_of(c)
    c["control"] = ctl
    c["values"] = values
    lname = c["name"].lower()
    reason = OV.HIDE_EXTRA.get(lname) or hidden_reason(c)
    if reason:
        hidden[reason].append(c)
        continue
    if lname in OV.OVERRIDES:
        cat, sub = OV.OVERRIDES[lname]
    else:
        cat, sub = category_of(c)
        cat = getattr(OV, "CAT_MERGE", {}).get(cat, cat)
        by_rule.append((c["name"], cat, sub))
        if cat not in CAT_ORDER:
            cat, sub = "Прочее", "Категория из правил: " + cat
    shown[cat][sub].append(c)
    types[ctl] += 1

# subcategory order: explicit where given, else first appearance in OVERRIDES
_sub_rank = {}
for i, (cat, sub) in enumerate(OV.OVERRIDES.values()):
    _sub_rank.setdefault((cat, sub), i)
for cat, order in OV.SUB_ORDER.items():
    for i, sub in enumerate(order):
        _sub_rank[(cat, sub)] = -1000 + i
for cat in list(shown):
    subs = shown[cat]
    shown[cat] = OrderedDict(sorted(subs.items(), key=lambda kv: _sub_rank.get((cat, kv[0]), 10 ** 6)))

if os.environ.get("SHOW_RULES"):
    for n, cat, sub in by_rule:
        print("RULE", n, "->", cat, "/", sub)

lines = []
w = lines.append

n_shown = sum(len(v) for s in shown.values() for v in s.values())
n_hidden = sum(len(v) for v in hidden.values())

w("# Каталог cvar OSP2-BE для нового меню")
w("")
w("Все cvar из `code/cgame/cg_main.c` (таблицы `cvarTable` и `cvarTable_temp`) и `code/q3_ui/ui_cvar.h`.")
w("Тип контрола и значения выведены из описаний (`cg_cvardescriptions.c`, `ui_cvardescriptions.c`)")
w("и значений по умолчанию. Категории разложены вручную по смыслу (что настраивает cvar),")
w("серии вроде `ch_crosshair*`, `cg_chatWindow*`, `cg_exec_*` — по имени.")
w("")
w("Players: «Все игроки» — общий режим (обводка, тени, xray…), «Свои / Союзники / Противники» —")
w("цвет, толщина, модель, звуки для каждой стороны. Цвета следов оружия по сторонам (рельса, LG,")
w("плазма, гранаты) лежат в «Оружие и эффекты» у своего оружия.")
w("")
w("Документ — черновик для экрана настроек: строки с `?` в типе требуют ручной проверки.")
w("")
w("Всего: **%d** (cgame %d, ui %d). В меню: **%d**. Скрыто: **%d**." % (
    len(data), sum(c["module"] == "cgame" for c in data), sum(c["module"] == "ui" for c in data), n_shown, n_hidden))
w("")
w("## Типы контролов")
w("")
w("| Тип | Контрол в меню | Пример | В `beui_settings_data.c` | Сколько |")
w("|---|---|---|---|---|")
TYPE_DOC = [
    ("TOGGLE", "Переключатель вкл/выкл", "`cg_simpleItems`: 0 выкл, 1 вкл", "`BES_CHK` / `BES_CHKV` / `BES_INV`"),
    ("SWITCH", "Переключатель с позициями (combo), каждая позиция подписана", "`ch_Obituaries`: 0 off, 1 …, 2 …", "`BES_CMB`"),
    ("FLAGS", "Набор галочек, значение = сумма битов", "`ch_crosshairAction`: 1 pulse, 2 …, 4 color", "`BES_FLG`"),
    ("SLIDER", "Слайдер с диапазоном из описания", "`ch_crosshairOpaque` 0.0 .. 1.0", "`BES_SLD`"),
    ("NUMBER", "Целое число: слайдер или stepper, диапазон уточнить", "`ch_crosshairDecorSize`", "`BES_SLD` + `UIK_CVF_INT`"),
    ("COLOR", "Строка цвета, открывает HSV-пикер; часть поддерживает T/E", "`ch_crosshairColor`", "`BES_CLR`"),
    ("COLOR x2 / x3 / x4", "Несколько образцов цвета в одной cvar", "`cg_playerModelColors`, `cg_playerRailColors`", "`BES_PRT`"),
    ("FONT", "Выбор шрифта из списка с превью", "`be_newMenuFont`", "`BES_FNT`"),
    ("SIZE WxH", "Два числа «ширина x высота»", "`cg_teamIndicatorFontSize` 8 10", "`BES_SZP`"),
    ("FILE", "Выбор файла из каталога", "`ch_file` (hud/*.cfg)", "`BES_TXT`"),
    ("COMMANDS", "Поле для консольных команд через `;`", "`cg_exec_rl`", "`BES_TXT`"),
    ("CROSSHAIR", "Выбор прицела по картинкам; -1 = как общий", "`cg_drawCrosshairRailgun`", "`BES_SLD`"),
    ("TEXT", "Текстовое поле (формат описан в cvar)", "`ch_Teamoverlay`", "`BES_TXT`"),
]
for t, ctl, ex, macro in TYPE_DOC:
    cnt = sum(v for k, v in types.items() if k.rstrip("?") == t or (t.startswith("COLOR x") and k.startswith("COLOR x")))
    w("| %s | %s | %s | %s | %d |" % (t, ctl, ex, macro, cnt))
w("")
w("`?` после типа (`TOGGLE?`, `SLIDER?`, `TEXT?`) — у cvar нет описания, тип угадан по значению по умолчанию.")
w("")
w("## Сводка по категориям")
w("")
w("| Категория | Подкатегории | Cvar |")
w("|---|---|---|")
for cat in CAT_ORDER:
    if cat in shown:
        subs = shown[cat]
        w("| %s | %s | %d |" % (cat, ", ".join("%s (%d)" % (s, len(v)) for s, v in subs.items()),
                                 sum(len(v) for v in subs.values())))
w("")

for cat in CAT_ORDER:
    if cat not in shown:
        continue
    w("## %s" % cat)
    w("")
    for sub, items in shown[cat].items():
        w("### %s" % sub)
        w("")
        w("| Cvar | Тип | Значения | По умолч. | Условие | Описание |")
        w("|---|---|---|---|---|---|")
        for c in sorted(items, key=lambda x: x["name"].lower()):
            w("| `%s` | %s | %s | `%s` | %s | %s |" % (
                c["name"], c["control"], md_escape(c["values"]), md_escape(c["default"]) or " ",
                md_escape(requirements(c["desc"])) or " ", md_escape(short(c["desc"])) or "—"))
        w("")

# cvars that touch the old OSP HUD but are not hidden: decide together
osp_linked = []
for cat in CAT_ORDER:
    for sub, items in shown.get(cat, {}).items():
        for c in items:
            u = c.get("used", [])
            if "cgame/cg_osphud.c" in u or re.search(r"cg_enableosphud", clean(c["desc"]).lower()):
                osp_linked.append((c, cat, sub))

w("## Обсудить: связаны со старым OSP HUD")
w("")
w("Эти cvar оставлены в меню, но завязаны на старый OSP HUD: используются в `cg_osphud.c`")
w("и ещё где-то, или в описании требуют `cg_enableOSPhud 1`. Колонка «Ещё используется» —")
w("файлы кроме `cg_osphud.c`; если там только `cg_draw.c`, это, скорее всего, обычный HUD Q3.")
w("")
w("| Cvar | Категория | Ещё используется | Описание |")
w("|---|---|---|---|")
for c, cat, sub in sorted(osp_linked, key=lambda x: x[0]["name"].lower()):
    other = [x for x in c.get("used", []) if x != "cgame/cg_osphud.c"]
    w("| `%s` | %s / %s | %s | %s |" % (c["name"], cat, sub, ", ".join("`%s`" % x for x in other) or "—",
                                     md_escape(short(c["desc"], 100)) or "—"))
w("")

w("## Не показывать в меню")
w("")
for reason, items in sorted(hidden.items()):
    w("### %s (%d)" % (reason, len(items)))
    w("")
    w(", ".join("`%s`" % c["name"] for c in sorted(items, key=lambda x: x["name"].lower())))
    w("")

open(OUT, "w", encoding="utf-8", newline="\n").write("\n".join(lines))
print("shown", n_shown, "hidden", n_hidden)
for cat in CAT_ORDER:
    if cat in shown:
        print(" ", cat, {s: len(v) for s, v in shown[cat].items()})
print("types", dict(types))
print("written", OUT)
