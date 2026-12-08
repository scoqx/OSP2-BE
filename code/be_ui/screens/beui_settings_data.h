/*
===========================================================================
beui_settings_data.h - table of settings shown by the settings screen

One flat array: categories, groups inside them and items inside groups.
The screen builds the category tree, the content and the search from it.

beui_settings_data.c is written by hand. After adding or removing cvars run
tools/menu_cvars/gen_menu_cvars.py --check: it finds cvars that are missing in
the menu, shown twice or gone.

Rows with BES_F_ADV are shown in the Advanced mode only (be_settingsAdvanced).
===========================================================================
*/

#ifndef BEUI_SETTINGS_DATA_H
#define BEUI_SETTINGS_DATA_H

#include "../shared/beui_traits.h"

typedef enum
{
	BES_CATEGORY,
	BES_GROUP,
	BES_CHECK,
	BES_SLIDER,
	BES_COMBO,
	BES_TEXT,
	BES_ACTION,
	BES_COLOR,       /* single color cvar, opens the picker */
	BES_PART,        /* one part of a composite color cvar */
	BES_FLAGS,       /* bitmask: checkbox and a list of options */
	BES_FONT,        /* font index */
	BES_XHAIR,       /* crosshair preview (beui_crosshair.c), tall row */
	BES_HITCOLORS,   /* cvar, cvar+"High", "Mid", "Low": hit color swatches in one row */
	BES_TEAMCOLORS,  /* "<header> <body> [<title>]" of a team on the scoreboard: three swatches in one row */
	BES_MODLIST,     /* installed mods, one row each, switch with confirmation */
	BES_RECT,        /* HUD window "x y w h" + SET: layout editor (beui_layout.c), cvar = element id */
	BES_SIZEPART,    /* one number (part 0 - W, 1 - H) of a "W H" size cvar, slider */
	BES_BIND,        /* key binding: cvar = command, bit = default key */
	BES_TTWHEEL,     /* cg_teamTaskWheelSet: icons of the set + SET, the wheel editor (beui_ttwheel.c) */
	BES_MACCEL,      /* mouse acceleration Off / Classic / Power: cl_mouseAccel + cl_mouseAccelStyle */
	BES_MACCELAMT,   /* cl_mouseAccel slider, its range follows cl_mouseAccelStyle */
	BES_BEINFO       /* color of beconfigs/beinfo.cfg (not a cvar): cvar = beinfo key, beinfo_colors.c */
} beuiSettingType_t;

/* flags of a row beside UIK_CVF_*: shown only when the engine draws TTF fonts */
#define BES_F_TTF         0x0100
#define BES_F_ADV         0x0200    /* Advanced mode only */
#define BES_F_SOUND       0x0800    /* BES_COMBO: play buttons in the list (BEUI_SettingSample) */
#define BES_F_PALETTE     0x0400    /* BES_COLOR: the cvar keeps one palette code */
#define BES_F_LIVE        0x1000    /* BES_COLOR: the picker writes the cvar while picking, Cancel restores it */
#define BES_F_ENGCVAR     0x2000    /* shown only when the engine has the cvar (quake3e / ioq3 ones) */

typedef struct
{
	beuiSettingType_t  type;
	const char*        label;
	const char*        cvar;
	const char*        offValue;    /* BES_CHECK */
	const char*        onValue;
	float              min;         /* BES_SLIDER */
	float              max;
	float              step;
	const char* const* values;      /* BES_COMBO */
	const char* const* names;
	int                count;
	int                flags;       /* UIK_CVF_* */
	void (*action)(void);           /* BES_ACTION */
	const char*        buttonText;
	int                maxLen;      /* BES_TEXT */
	int                parts;       /* BES_PART */
	int                part;
	int                bit;         /* BES_BIND: default key */
	const uikFlagSet_t* flagSet;    /* BES_FLAGS */
	const beuiSettingExtraTraits_t *traits;
} beuiSetting_t;

/* f: UIK_CVF_* | BES_F_* */
#define BES_CAT(l)                            { BES_CATEGORY, l, NULL, NULL, NULL, 0, 0, 0, NULL, NULL, 0, 0, NULL, NULL, 0, 0, 0, 0, NULL, NULL }
#define BES_GRP(l)                            { BES_GROUP, l, NULL, NULL, NULL, 0, 0, 0, NULL, NULL, 0, 0, NULL, NULL, 0, 0, 0, 0, NULL, NULL }
#define BES_CHK(l, c, f)                      { BES_CHECK, l, c, "0", "1", 0, 0, 0, NULL, NULL, 0, f, NULL, NULL, 0, 0, 0, 0, NULL, NULL }
#define BES_CHKV(l, c, off, on, f)            { BES_CHECK, l, c, off, on, 0, 0, 0, NULL, NULL, 0, f, NULL, NULL, 0, 0, 0, 0, NULL, NULL }
/* the cvar means the opposite of the label: checked = 0 */
#define BES_INV(l, c, f)                      { BES_CHECK, l, c, "1", "0", 0, 0, 0, NULL, NULL, 0, f, NULL, NULL, 0, 0, 0, 0, NULL, NULL }
#define BES_SLD(l, c, mn, mx, st, f)          { BES_SLIDER, l, c, NULL, NULL, mn, mx, st, NULL, NULL, 0, f, NULL, NULL, 0, 0, 0, 0, NULL, NULL }
#define BES_SLD_EX(l, c, mn, mx, st, f, t)    { BES_SLIDER, l, c, NULL, NULL, mn, mx, st, NULL, NULL, 0, f, NULL, NULL, 0, 0, 0, 0, NULL, t }
#define BES_SZP(l, c, p, mn, mx, st, f)       { BES_SIZEPART, l, c, NULL, NULL, mn, mx, st, NULL, NULL, 0, f, NULL, NULL, 0, 0, p, 0, NULL, NULL }
#define BES_KEY(l, cmd, k, f)                 { BES_BIND, l, cmd, NULL, NULL, 0, 0, 0, NULL, NULL, 0, f, NULL, NULL, 0, 0, 0, k, NULL, NULL }
#define BES_CMB(l, c, v, n, f)                { BES_COMBO, l, c, NULL, NULL, 0, 0, 0, v, n, ARRAY_LEN(v), f, NULL, NULL, 0, 0, 0, 0, NULL, NULL }
#define BES_TXT(l, c, len, f)                 { BES_TEXT, l, c, NULL, NULL, 0, 0, 0, NULL, NULL, 0, f, NULL, NULL, len, 0, 0, 0, NULL, NULL }
#define BES_ACT(l, btn, fn, f)                { BES_ACTION, l, NULL, NULL, NULL, 0, 0, 0, NULL, NULL, 0, f, fn, btn, 0, 0, 0, 0, NULL, NULL }
#define BES_BIC(l, k, f)                      { BES_BEINFO, l, k, NULL, NULL, 0, 0, 0, NULL, NULL, 0, f, NULL, NULL, 0, 0, 0, 0, NULL, NULL }
#define BES_CLR(l, c, f)                      { BES_COLOR, l, c, NULL, NULL, 0, 0, 0, NULL, NULL, 0, f, NULL, NULL, 0, 0, 0, 0, NULL, NULL }
#define BES_PRT(l, c, n, i, f)                { BES_PART, l, c, NULL, NULL, 0, 0, 0, NULL, NULL, 0, f, NULL, NULL, 0, n, i, 0, NULL, NULL }
#define BES_FLG(l, c, fs, f)                  { BES_FLAGS, l, c, NULL, NULL, 0, 0, 0, NULL, NULL, 0, f, NULL, NULL, 0, 0, 0, 0, fs, NULL }
#define BES_FNT(l, c, f)                      { BES_FONT, l, c, NULL, NULL, 0, 0, 0, NULL, NULL, 0, f, NULL, NULL, 0, 0, 0, 0, NULL, NULL }
#define BES_TCL(l, c, f)                      { BES_TEAMCOLORS, l, c, NULL, NULL, 0, 0, 0, NULL, NULL, 0, f, NULL, NULL, 0, 0, 0, 0, NULL, NULL }
#define BES_HCL(l, c, f)                      { BES_HITCOLORS, l, c, NULL, NULL, 0, 0, 0, NULL, NULL, 0, f, NULL, NULL, 0, 0, 0, 0, NULL, NULL }
#define BES_MODS(l)                           { BES_MODLIST, l, NULL, NULL, NULL, 0, 0, 0, NULL, NULL, 0, 0, NULL, NULL, 0, 0, 0, 0, NULL, NULL }
#define BES_RCT(l, id, f)                     { BES_RECT, l, id, NULL, NULL, 0, 0, 0, NULL, NULL, 0, f, NULL, NULL, 0, 0, 0, 0, NULL, NULL }
#define BES_TTW(l, c, f)                      { BES_TTWHEEL, l, c, NULL, NULL, 0, 0, 0, NULL, NULL, 0, f, NULL, NULL, 0, 0, 0, 0, NULL, NULL }
#define BES_MAC(l, c, f)                      { BES_MACCEL, l, c, NULL, NULL, 0, 0, 0, NULL, NULL, 0, f, NULL, NULL, 0, 0, 0, 0, NULL, NULL }
#define BES_MAA(l, c, f)                      { BES_MACCELAMT, l, c, NULL, NULL, 0, 0, 0, NULL, NULL, 0, f, NULL, NULL, 0, 0, 0, 0, NULL, NULL }
#define BES_XPV(l)                          { BES_XHAIR, l, NULL, NULL, NULL, 0, 0, 0, NULL, NULL, 0, 0, NULL, NULL, 0, 0, 0, 0, NULL, NULL }

extern const beuiSetting_t beui_settings[];
extern const int           beui_numSettings;

/* beui_cvar_desc.c (generated): long description of a cvar, no value list */
const char* BEUI_CvarDescription(const char* cvar);

#endif
