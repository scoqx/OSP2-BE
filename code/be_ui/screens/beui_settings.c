/*
===========================================================================
beui_settings.c - settings screen

Left: search field and the category tree; a click scrolls the page
to that category or group.
Right: one scrolling page with every category, group and setting. While searching, the page shows only the
matching settings under their "Category / Group" headers.
Basic / Advanced (be_settingsAdvanced): rows with BES_F_ADV are drawn in the
Advanced mode only, groups and categories without rows are left out. The search
looks through all rows in both modes; a row of the other mode is marked "adv".
The crosshair preview can be pinned: scrolled past, it stays at the top of
the page. It unpins itself when the page leaves the Crosshair category,
on a search and when the screen is opened again.
===========================================================================
*/

#include "../beui_local.h"
#include "beui_settings_data.h"
#include "../../qcommon/beinfo_colors.h"

#define BES_TITLE_Y         18.0f
/* full screen width: tree on the left, content takes the rest */
#define BES_SIDE_X          BEUI_X0()
#define BES_SIDE_W          176.0f
#define BES_CONTENT_X       (BEUI_X0() + 190.0f)
#define BES_CONTENT_Y       56.0f
#define BES_CONTENT_W       (BEUI_X1() - BES_CONTENT_X)
#define BES_CONTENT_H       376.0f
#define BES_SEARCH_H        16.0f

#define BES_ROW_CATEGORY    28.0f
#define BES_ROW_GROUP       20.0f
#define BES_ROW_ITEM        19.0f
#define BES_ROW_XHAIR       BEUI_XHAIR_PREVIEW_H
#define BES_GROUP_GAP       8.0f
#define BES_TREE_CAT_H      16.0f
#define BES_TREE_GRP_H      13.0f

#define BES_MAX_SETTINGS    1024
#define BES_MAX_CATEGORIES  32      /* kept in the state cvar */

/* categories / groups */
#define BES_SHOWN_NEVER     0    /* no rows */
#define BES_SHOWN_ALWAYS    1
#define BES_SHOWN_ADV       2    /* rows of the Advanced mode only */

#define BES_UNFOLD_MS       220

typedef struct
{
	uikPanel_t panel;
	char       search[64];
	float      entryY[BES_MAX_SETTINGS];   /* content y of categories/groups */
	int        pendingJump;                /* tree entry to scroll to, -1 none */
	int        current;                    /* category/group at the top of the view */
	int        jumpTo;                     /* entry chosen in the tree, -1 none */
	float      jumpTargetY;                /* scroll target of that jump */
	signed char expand[BES_MAX_SETTINGS];  /* categories: 0 auto, 1 opened, -1 closed */
	qboolean   xhairPinned;                /* crosshair preview pinned to the page top */
	int        xhairCategory;              /* category of the pinned preview */
	int        xhairIndex;                 /* settings index of the preview row, -1 none */
	float      xhairY;                     /* content y of the preview row, -1 not laid out yet */
	int        lastCategory;               /* category at the view top last frame, -1 none */
	int        matchFirst[BES_MAX_SETTINGS]; /* searching: first matching row under a category/group, -1 none */
	int        pendingItem;                /* row to bring into view with the jump, -1 none */
	int        flashItem;                  /* row that gets the focus and flashes, -1 none */
	int        flashStart;                 /* 0: not shown yet */
	int        flashHead;                  /* category/group chosen in the tree: its title flashes, -1 none */
	int        flashHeadStart;             /* 0: the page has not got there yet */
	qboolean   advanced;                  /* be_settingsAdvanced */
	qboolean   ttf;                        /* rows of TTF fonts are shown */
	signed char shown[BES_MAX_SETTINGS];   /* categories/groups: BES_SHOWN_* */
	float      frac;                       /* how far the Advanced rows are unfolded, 0..1 */
	float      fracFrom;                   /* the unfolding: from here to 0 / 1 */
	int        fracStart;                  /* since then, 0 - it is over */
	int        anchor;                     /* entry that stays in place meanwhile, -1 none */
	float      anchorOfs;                  /* its y under the page top */
} beuiSettingsScreen_t;

static beuiSettingsScreen_t bes;

/* --------------------------------------------------------------------- */

static qboolean BES_Contains(const char* text, const char* pattern)
{
	int i;
	int j;

	if (!text || !*pattern)
	{
		return text != NULL;
	}

	for (i = 0; text[i]; i++)
	{
		for (j = 0; pattern[j]; j++)
		{
			char a = text[i + j];
			char b = pattern[j];

			if (!a)
			{
				return qfalse;
			}
			if (a >= 'A' && a <= 'Z') a += 'a' - 'A';
			if (b >= 'A' && b <= 'Z') b += 'a' - 'A';
			if (a != b)
			{
				break;
			}
		}
		if (!pattern[j])
		{
			return qtrue;
		}
	}
	return qfalse;
}

static qboolean BES_IsItem(const beuiSetting_t* s)
{
	return (s->type != BES_CATEGORY && s->type != BES_GROUP) ? qtrue : qfalse;
}

/* the engine registered this cvar (an unknown one reads as an empty string) */
static qboolean BES_EngineHasCvar(const char* cvar)
{
	char buf[4];

	trap_Cvar_VariableStringBuffer(cvar, buf, sizeof(buf));
	return buf[0] ? qtrue : qfalse;
}

/* rows that make no sense with this engine are not shown in any mode */
static qboolean BES_Unavailable(const beuiSetting_t* s)
{
	if ((s->flags & BES_F_TTF) && !uis.engineFontAtlas)
	{
		return qtrue;
	}
	return ((s->flags & BES_F_ENGCVAR) && !BES_EngineHasCvar(s->cvar)) ? qtrue : qfalse;
}

/* not on the page now */
static qboolean BES_Hidden(const beuiSetting_t* s)
{
	return (BES_Unavailable(s) || ((s->flags & BES_F_ADV) && !bes.advanced)) ? qtrue : qfalse;
}

static int BES_Count(void)
{
	return beui_numSettings < BES_MAX_SETTINGS ? beui_numSettings : BES_MAX_SETTINGS;
}

/* which categories / groups have rows: on opening and when fonts change */
static void BES_UpdateShown(void)
{
	int count = BES_Count();
	int cat = -1;
	int grp = -1;
	int i;

	bes.ttf = uis.engineFontAtlas ? qtrue : qfalse;
	for (i = 0; i < count; i++)
	{
		const beuiSetting_t* s = &beui_settings[i];

		bes.shown[i] = BES_SHOWN_NEVER;
		if (s->type == BES_CATEGORY)
		{
			cat = i;
			grp = -1;
		}
		else if (s->type == BES_GROUP)
		{
			grp = i;
		}
		else if (!BES_Unavailable(s))
		{
			int k = (s->flags & BES_F_ADV) ? BES_SHOWN_ADV : BES_SHOWN_ALWAYS;

			if (cat >= 0 && bes.shown[cat] != BES_SHOWN_ALWAYS) bes.shown[cat] = k;
			if (grp >= 0 && bes.shown[grp] != BES_SHOWN_ALWAYS) bes.shown[grp] = k;
		}
	}
}

/* how much of row / header i is on the page now, 0..1 */
static float BES_RowFrac(int i)
{
	const beuiSetting_t* s = &beui_settings[i];

	if (!BES_IsItem(s))
	{
		return bes.shown[i] == BES_SHOWN_ALWAYS ? 1.0f : (bes.shown[i] == BES_SHOWN_ADV ? bes.frac : 0.0f);
	}
	if (BES_Unavailable(s))
	{
		return 0.0f;
	}
	return (s->flags & BES_F_ADV) ? bes.frac : 1.0f;
}

/* full height of row / header i (BES_MODLIST: its rows are counted by BES_DrawMods) */
static float BES_RowHeight(const beuiSetting_t* s)
{
	switch (s->type)
	{
		case BES_CATEGORY:
			return BES_ROW_CATEGORY;
		case BES_GROUP:
			return BES_ROW_GROUP;
		case BES_XHAIR:
			return BES_ROW_XHAIR;
		case BES_MODLIST:
			return 0.0f;
		default:
			return BES_ROW_ITEM;
	}
}

/* content y of entry i as it is laid out with the current bes.frac; i = count: all of it */
static float BES_LayoutY(int index)
{
	float y = 0.0f;
	int   i;

	for (i = 0; i < index; i++)
	{
		float f = BES_RowFrac(i);

		if (beui_settings[i].type == BES_CATEGORY && i > 0)
		{
			y += BES_GROUP_GAP * f;
		}
		y += BES_RowHeight(&beui_settings[i]) * f;
	}
	return y;
}

/* starts unfolding / folding the rows; what is on the screen stays in place */
static void BES_SetMode(qboolean advanced, qboolean animate)
{
	int count = BES_Count();
	int i;

	if ((trap_Cvar_VariableValue("be_settingsAdvanced") != 0.0f) != (advanced != 0))
	{
		trap_Cvar_Set("be_settingsAdvanced", advanced ? "1" : "0");
	}
	bes.advanced = advanced;
	if (!animate)
	{
		bes.frac = advanced ? 1.0f : 0.0f;
		bes.fracStart = 0;
		bes.anchor = -1;
		return;
	}

	bes.fracFrom = bes.frac;
	bes.fracStart = uis.realtime ? uis.realtime : 1;

	/* anchor: the first row of both modes in view, else the last one above */
	bes.anchor = -1;
	for (i = 0; i < count; i++)
	{
		float y;

		if (BES_RowFrac(i) < 1.0f || (beui_settings[i].flags & BES_F_ADV) || bes.shown[i] == BES_SHOWN_ADV)
		{
			continue;
		}
		y = bes.entryY[i];
		if (bes.anchor >= 0 && y > bes.panel.scroll + bes.panel.rect.h)
		{
			break;   /* below the view: the one above is better */
		}
		bes.anchor = i;
		if (y >= bes.panel.scroll)
		{
			break;
		}
	}
	if (bes.anchor >= 0)
	{
		bes.anchorOfs = bes.entryY[bes.anchor] - bes.panel.scroll;
	}
}

/* before the page is drawn: moves the unfolding on, keeps the anchor in place */
static void BES_Unfold(void)
{
	float k;
	float to = bes.advanced ? 1.0f : 0.0f;

	if (!bes.fracStart)
	{
		return;
	}
	k = (float)(uis.realtime - bes.fracStart) / BES_UNFOLD_MS;
	if (k >= 1.0f || k < 0.0f)
	{
		k = 1.0f;
		bes.fracStart = 0;
	}
	k = k * k * (3.0f - 2.0f * k);
	bes.frac = bes.fracFrom + (to - bes.fracFrom) * k;

	if (bes.anchor >= 0 && !bes.search[0] && !bes.panel.dragging)
	{
		float y = BES_LayoutY(bes.anchor) - bes.anchorOfs;

		if (y < 0.0f)
		{
			y = 0.0f;
		}
		/* the panel clamps by the height of the last frame: give it room */
		if (bes.panel.contentH < y + bes.panel.rect.h)
		{
			bes.panel.contentH = y + bes.panel.rect.h;
		}
		bes.panel.scroll = bes.panel.target = y;
		bes.jumpTo = -1;
	}
	if (!bes.fracStart)
	{
		bes.anchor = -1;
	}
}

/* cvar of a row, NULL none (a key binding has a command instead) */
static const char* BES_CvarOf(const beuiSetting_t* s)
{
	if (s->type == BES_BIND || !s->cvar)
	{
		return NULL;
	}
	return s->type == BES_RECT ? BEUI_LayoutMainCvar(s->cvar) : s->cvar;
}

/* Advanced: found by the cvar name, also when the label does not match */
static qboolean BES_MatchesCvar(const beuiSetting_t* s, const char* pattern)
{
	return (bes.advanced && BES_Contains(BES_CvarOf(s), pattern)) ? qtrue : qfalse;
}

static qboolean BES_Matches(const beuiSetting_t* s, const char* pattern)
{
	int i;

	if (!BES_IsItem(s) || s->type == BES_XHAIR || s->type == BES_MODLIST || BES_Unavailable(s))
	{
		return qfalse;
	}
	/* by the shown names, in Advanced by cvar names too */
	if (BES_Contains(s->label, pattern) || BES_MatchesCvar(s, pattern))
	{
		return qtrue;
	}
	/* bitmask: its options too */
	if (s->type == BES_FLAGS)
	{
		for (i = 0; i < s->flagSet->count; i++)
		{
			if (BES_Contains(s->flagSet->flags[i].name, pattern))
			{
				return qtrue;
			}
		}
	}
	return qfalse;
}

/* --------------------------------------------------------------------- */
/* one setting row                                                       */
/* --------------------------------------------------------------------- */

static void BES_PickerDone(const char* hexColor, char code, void* userData)
{
	const beuiSetting_t* s = (const beuiSetting_t*)userData;

	if (!s || !hexColor || !hexColor[0])
	{
		return;
	}
	if (s->type == BES_PART)
	{
		BEUI_ColorPartSet(s->cvar, s->parts, s->part, hexColor, code);
		return;
	}
	if ((s->flags & BES_F_PALETTE) && !code)
	{
		vec4_t c;

		/* the game reads one code: the closest one */
		if (!UI_ParseColorStr(hexColor, c))
		{
			return;
		}
		code = UIK_NearestPaletteCode(c);
	}
	BEUI_ColorSet(s->cvar, hexColor, code);
}

/* BES_F_LIVE: the cvar value before the picker opened, Cancel puts it back */
static char bes_liveOld[MAX_CVAR_VALUE_STRING];

static void BES_PickerCancel(void* userData)
{
	const beuiSetting_t* s = (const beuiSetting_t*)userData;

	if (s && s->cvar)
	{
		UIK_CvarSet(s->cvar, bes_liveOld);
	}
}

static void BES_DrawColor(const beuiSetting_t* s, const uikRect_t* r)
{
	vec4_t   color;
	char     text[64];
	uikColorPick_t pick;
	qboolean has;
	int      click;

	if (s->type == BES_PART)
	{
		has = BEUI_ColorPartGet(s->cvar, s->parts, s->part, color, text, sizeof(text));
	}
	else
	{
		has = BEUI_ColorGet(s->cvar, color, text, sizeof(text));
	}

	click = UIK_ColorRow(s->label, has ? color : NULL, text, (s->flags & BES_F_PALETTE) ? UIK_CLR_PALETTE : 0, &pick, r);
	if (click == UIK_CLR_PICKED)
	{
		if (s->type == BES_PART)
		{
			BEUI_ColorPartSet(s->cvar, s->parts, s->part, pick.hex, pick.code);
		}
		else
		{
			BEUI_ColorSet(s->cvar, pick.hex, pick.code);
		}
	}
	else if (click == UIK_CLR_OPEN)
	{
		if (!has)
		{
			Vector4Set(color, 1.0f, 1.0f, 1.0f, 1.0f);
		}
		UIK_ColorPickerOpen(s->label, color, BES_PickerDone, (void*)s);
		if (s->flags & BES_F_PALETTE)
		{
			UIK_ColorPickerSetPalette(UIK_CLR_PALETTE);
		}
		else if (s->type == BES_PART || BEUI_ColorFormat(s->cvar) == BEUI_CLR_OSP)
		{
			UIK_ColorPickerSetPalette(UIK_CLR_OSP);
		}
		if ((s->flags & BES_F_LIVE) && s->type == BES_COLOR)
		{
			trap_Cvar_VariableStringBuffer(s->cvar, bes_liveOld, sizeof(bes_liveOld));
			UIK_ColorPickerSetLive(BES_PickerDone, BES_PickerCancel);
		}
	}
	else if (click == UIK_CLR_RESET)
	{
		UIK_CvarReset(s->cvar);
	}
}

/* BES_BEINFO: a color of beconfigs/beinfo.cfg, not a cvar */
static void BES_BeinfoPickerDone(const char* hexColor, char code, void* userData)
{
	const beuiSetting_t* s = (const beuiSetting_t*)userData;
	vec4_t               c;

	(void)code;
	if (s && hexColor && hexColor[0] && UI_ParseColorStr(hexColor, c))
	{
		BeinfoCfg_SetColor(s->cvar, c);
	}
}

/*
BES_BEINFO interface_killcam_font: the font row works on a cvar, so it gets a
stand-in one (not archived, kept out of beconfigs/menu.cfg); its changes go
to the file as the font name, reset (-1) removes the key: font 0, the default.
*/
#define BES_KILLCAM_FONT_KEY  "interface_killcam_font"
#define BES_KILLCAM_FONT_CVAR "ui_beKillcamFont"

static int BES_BeinfoFontIndex(void)
{
	const char* v = BeinfoCfg_GetKillcamFont();
	int         i;

	if (!v || !v[0])
	{
		return 0;
	}
	if ((v[0] >= '0' && v[0] <= '9') || v[0] == '-')
	{
		i = atoi(v);
	}
	else
	{
		i = UI_FontIndexFromName(v);
	}
	return (i < 0 || i >= UI_GetFontCount()) ? 0 : i;
}

static void BES_DrawBeinfoFont(const beuiSetting_t* s, const uikRect_t* r)
{
	static qboolean registered;
	static int      shown = -1;   /* what the stand-in cvar was last set to */
	int             cur;
	int             file;

	if (!registered)
	{
		trap_Cvar_Register(NULL, BES_KILLCAM_FONT_CVAR, "-1", CVAR_TEMP);
		registered = qtrue;
	}

	cur = (int)trap_Cvar_VariableValue(BES_KILLCAM_FONT_CVAR);
	if (shown >= 0 && cur != shown)
	{
		/* changed in the row: arrows, the list or reset */
		if (cur < 0)
		{
			BeinfoCfg_SetKillcamFont(NULL);
			cur = 0;
		}
		else
		{
			BeinfoCfg_SetKillcamFont(UI_GetFontName(cur));
		}
		trap_Cvar_Set(BES_KILLCAM_FONT_CVAR, va("%i", cur));
		shown = cur;
	}
	else
	{
		file = BES_BeinfoFontIndex();
		if (file != shown || cur != shown)
		{
			trap_Cvar_Set(BES_KILLCAM_FONT_CVAR, va("%i", file));
			shown = file;
		}
	}

	UIK_CvarFont(s->label, BES_KILLCAM_FONT_CVAR, r);
}

/* tooltip of a BES_BEINFO row */
static const char* BES_BeinfoDesc(char* buf, int size, const char* fmt, const char* file)
{
	Com_sprintf(buf, size, fmt, file);
	return buf;
}

static const char* BES_BeinfoDescription(const char* key)
{
	const beinfoColorKey_t* k = BeinfoColors_FindKey(key);
	static char             desc[512];
	const char*             file = "Kept in ^3beconfigs/beinfo.cfg^7 (made when missing). Right click - default.";

	if (!Q_stricmp(key, BES_KILLCAM_FONT_KEY))
	{
		return BES_BeinfoDesc(desc, sizeof(desc), "Font of the REPLAY title in the killcam. %s", file);
	}
	if (!k)
	{
		return NULL;
	}
	if (k->group == BEINFO_CLR_WEAPON)
	{
		return BES_BeinfoDesc(desc, sizeof(desc), "Color of the bright weapon, ^3cg_drawBrightWeapons^7. Opacity: ^3cg_brightWeaponsOpaque^7. %s", file);
	}
	if (k->group == BEINFO_CLR_FLASH)
	{
		return BES_BeinfoDesc(desc, sizeof(desc), "Muzzle flash color when the weapon has no own color (^3cg_dlight*^7; lightning gun: ^3cg_*LightningColor^7;"
		          " plasma gun: ^3cg_*PlasmaColor^7). Default - the stock flash. %s", file);
	}
	if (!Q_stricmp(key, "brightcolor_item_quad"))
	{
		return BES_BeinfoDesc(desc, sizeof(desc), "Color of the bright item, ^3cg_drawBrightItems^7. Not used while ^3cg_quadDamageColor^7 is set. %s", file);
	}
	if (!Q_stricmp(key, "brightcolor_item_enviro"))
	{
		return BES_BeinfoDesc(desc, sizeof(desc), "Color of the bright item, ^3cg_drawBrightItems^7. Not used while ^3cg_battleSuitColor^7 is set. %s", file);
	}
	if (!Q_stricmpn(key, "brightcolor_team_CTF_", 21))
	{
		return BES_BeinfoDesc(desc, sizeof(desc), "Color of the bright flag, ^3cg_drawBrightItems^7. Classic flags only (^3cg_oldFlags^7 1 or 3), else team colors. %s", file);
	}
	return BES_BeinfoDesc(desc, sizeof(desc), "Color of the bright item, ^3cg_drawBrightItems^7. Opacity: ^3cg_brightItemsOpaque^7. %s", file);
}

static void BES_DrawBeinfoColor(const beuiSetting_t* s, const uikRect_t* r)
{
	const beinfoColorKey_t* k = BeinfoColors_FindKey(s->cvar);
	vec4_t                  color;
	char                    text[16];
	uikColorPick_t          pick;
	qboolean                has;
	int                     click;

	if (BeinfoCfg_GetColor(s->cvar, color))
	{
		has = qtrue;
		color[3] = 1.0f;
		BeinfoCfg_ColorToHex(color, -1.0f, text);
	}
	else if (k && k->r >= 0.0f)
	{
		/* not in the file: the built-in color */
		has = qtrue;
		Vector4Set(color, k->r, k->g, k->b, 1.0f);
		Q_strncpyz(text, "default", sizeof(text));
	}
	else
	{
		has = qfalse;
		Q_strncpyz(text, "default", sizeof(text));
	}

	click = UIK_ColorRow(s->label, has ? color : NULL, text, 0, &pick, r);
	if (click == UIK_CLR_PICKED)
	{
		BES_BeinfoPickerDone(pick.hex, pick.code, (void*)s);
	}
	else if (click == UIK_CLR_OPEN)
	{
		if (!has)
		{
			Vector4Set(color, 1.0f, 1.0f, 1.0f, 1.0f);
		}
		UIK_ColorPickerOpen(s->label, color, BES_BeinfoPickerDone, (void*)s);
	}
	else if (click == UIK_CLR_RESET)
	{
		BeinfoCfg_SetColor(s->cvar, NULL);
	}
}

/* category that owns settings entry i */
static int BES_CategoryOf(int i)
{
	for (; i > 0; i--)
	{
		if (beui_settings[i].type == BES_CATEGORY)
		{
			break;
		}
	}
	return i;
}

/* the picker of the hit color row edits this cvar */
static char bes_hitPickCvar[64];

static void BES_HitPickerDone(const char* hexColor, char code, void* userData)
{
	if (hexColor && hexColor[0] && bes_hitPickCvar[0])
	{
		BEUI_ColorSet(bes_hitPickCvar, hexColor, code);
	}
}

/* HIT HIGH MID LOW: cvar, cvar + "High" / "Mid" / "Low" in one row */
static void BES_DrawHitColors(const beuiSetting_t* s, const uikRect_t* r)
{
	static const char* const names[4] = { "HIT", "HIGH", "MID", "LOW" };
	static const char* const suffix[4] = { "", "High", "Mid", "Low" };
	vec4_t color;
	char   cvar[64];
	char   text[64];
	float  x;
	float  w;
	int    i;

	UIK_Text(r->x + 8.0f, r->y + r->h * 0.5f, s->label, UIK_TEXT_NORMAL, uik_theme.text, UIK_VCENTER | UIK_MATCH);

	x = r->x + r->w * UIK_LABEL_FRAC;
	for (i = 0; i < 4; i++)
	{
		qboolean has;
		int      click;

		Com_sprintf(cvar, sizeof(cvar), "%s%s", s->cvar, suffix[i]);
		has = BEUI_ColorGet(cvar, color, text, sizeof(text));
		click = UIK_Swatch(cvar, names[i], has ? color : NULL, x, r->y + (r->h - 14.0f) * 0.5f, &w);
		if (click == 1)
		{
			if (!has)
			{
				Vector4Set(color, 1.0f, 1.0f, 1.0f, 1.0f);
			}
			Q_strncpyz(bes_hitPickCvar, cvar, sizeof(bes_hitPickCvar));
			UIK_ColorPickerOpen(va("%s: %s", s->label, names[i]), color, BES_HitPickerDone, NULL);
		}
		else if (click == 2)
		{
			UIK_CvarReset(cvar);
		}
		x += w + 8.0f;
	}
}

/*
HEADER BODY TITLE of a team on the scoreboard: "<color> <color> [<color>]".
As in cgame a missing title is drawn with the body color, and less than two
colors mean the team color (cg_redTeamColor / cg_blueTeamColor).
Setting one swatch writes all three.
*/
#define BES_TEAM_PARTS 3

static char bes_teamPickCvar[64];
static int  bes_teamPickPart;

static int BES_TeamColorTokens(const char* cvar, char tokens[BES_TEAM_PARTS][32])
{
	char        value[MAX_CVAR_VALUE_STRING];
	const char* p;
	int         n = 0;

	trap_Cvar_VariableStringBuffer(cvar, value, sizeof(value));
	p = value;
	while (n < BES_TEAM_PARTS)
	{
		int len = 0;

		while (*p == ' ' || *p == '	')
		{
			p++;
		}
		if (!*p)
		{
			break;
		}
		while (p[len] && p[len] != ' ' && p[len] != '	')
		{
			len++;
		}
		Q_strncpyz(tokens[n], p, (len + 1) < 32 ? (len + 1) : 32);
		p += len;
		n++;
	}
	return n < 2 ? 0 : n;   /* cgame ignores a single color */
}

static void BES_TeamBaseColor(const char* cvar, vec4_t out)
{
	qboolean blue = Q_stricmp(cvar, "cg_scoreboardBtColors") ? qfalse : qtrue;
	char     text[MAX_CVAR_VALUE_STRING];

	if (!BEUI_ColorGet(blue ? "cg_blueTeamColor" : "cg_redTeamColor", out, text, sizeof(text)))
	{
		Vector4Set(out, blue ? 0.0f : 1.0f, 0.0f, blue ? 1.0f : 0.0f, 1.0f);
	}
}

static void BES_TeamPickerDone(const char* hexColor, char code, void* userData)
{
	char tokens[BES_TEAM_PARTS][32];
	char value[MAX_CVAR_VALUE_STRING];
	int  n;
	int  i;

	if (!hexColor || !hexColor[0] || !bes_teamPickCvar[0])
	{
		return;
	}
	n = BES_TeamColorTokens(bes_teamPickCvar, tokens);
	if (code)
	{
		Com_sprintf(tokens[bes_teamPickPart], sizeof(tokens[0]), "%c", code);
	}
	else
	{
		Com_sprintf(tokens[bes_teamPickPart], sizeof(tokens[0]), "#%s", hexColor);
		Q_strlwr(tokens[bes_teamPickPart]);
	}
	/* the first color set: the others follow it; a missing title is the body */
	for (i = 0; i < BES_TEAM_PARTS; i++)
	{
		if (i != bes_teamPickPart && i >= n)
		{
			Q_strncpyz(tokens[i], n == 0 ? tokens[bes_teamPickPart] : tokens[1], sizeof(tokens[0]));
		}
	}
	Com_sprintf(value, sizeof(value), "%s %s %s", tokens[0], tokens[1], tokens[2]);
	UIK_CvarSet(bes_teamPickCvar, value);
}

static void BES_DrawTeamColors(const beuiSetting_t* s, const uikRect_t* r)
{
	static const char* const names[BES_TEAM_PARTS] = { "HEADER", "BODY", "TITLE" };
	char   tokens[BES_TEAM_PARTS][32];
	vec4_t colors[BES_TEAM_PARTS];
	char   id[80];
	float  x;
	float  w;
	int    n;
	int    i;

	UIK_Text(r->x + 8.0f, r->y + r->h * 0.5f, s->label, UIK_TEXT_NORMAL, uik_theme.text, UIK_VCENTER | UIK_MATCH);

	n = BES_TeamColorTokens(s->cvar, tokens);
	if (n == 0 || !BEUI_ParseColor(tokens[0], colors[0]))
	{
		BES_TeamBaseColor(s->cvar, colors[0]);
		n = 0;
	}
	for (i = 1; i < BES_TEAM_PARTS; i++)
	{
		if (i >= n || !BEUI_ParseColor(tokens[i], colors[i]))
		{
			Vector4Copy(colors[i - 1], colors[i]);
		}
	}

	x = r->x + r->w * UIK_LABEL_FRAC;
	for (i = 0; i < BES_TEAM_PARTS; i++)
	{
		int click;

		Com_sprintf(id, sizeof(id), "%s%d", s->cvar, i);
		click = UIK_Swatch(id, names[i], colors[i], x, r->y + (r->h - 14.0f) * 0.5f, &w);
		if (click == 1)
		{
			Q_strncpyz(bes_teamPickCvar, s->cvar, sizeof(bes_teamPickCvar));
			bes_teamPickPart = i;
			UIK_ColorPickerOpen(va("%s: %s", s->label, names[i]), colors[i], BES_TeamPickerDone, NULL);
		}
		else if (click == 2)
		{
			UIK_CvarReset(s->cvar);
		}
		x += w + 8.0f;
	}
	if (n == 0)
	{
		UIK_Text(x + 4.0f, r->y + r->h * 0.5f, "Team Color", UIK_TEXT_NORMAL, uik_theme.textDim, UIK_VCENTER);
	}
}

/* --------------------------------------------------------------------- */
/* sounds of the lists: the files cgame plays (cg_main.c, cg_playerstate.c) */
/* --------------------------------------------------------------------- */

#define BES_SAMPLE_MS 220    /* between the sounds of a row of them */

static const char* bes_sampleNext[4];    /* waiting sounds */
static int         bes_sampleCount;
static int         bes_sampleTime;

static void BES_PlayFile(const char* path)
{
	/* no check for 0: it is a valid handle, the engine registers hit.wav first */
	trap_S_StartLocalSound(trap_S_RegisterSound(path, qfalse), CHAN_LOCAL_SOUND);
}

static void BES_SampleFrame(void)
{
	int i;

	if (!bes_sampleCount || uis.realtime - bes_sampleTime < BES_SAMPLE_MS)
	{
		return;
	}
	BES_PlayFile(bes_sampleNext[0]);
	bes_sampleTime = uis.realtime;
	bes_sampleCount--;
	for (i = 0; i < bes_sampleCount; i++)
	{
		bes_sampleNext[i] = bes_sampleNext[i + 1];
	}
}

/* does the value have a sound; play: start it */
static qboolean BES_Sample(const char* cvar, const char* value, qboolean play)
{
	static const char* const hits[2][4] =
	{
		{ "sound/feedback/hit25.wav", "sound/feedback/hit50.wav", "sound/feedback/hit75.wav", "sound/feedback/hit100.wav" },
		{ "sound/feedback/hit25QC.wav", "sound/feedback/hit50QC.wav", "sound/feedback/hit75QC.wav", "sound/feedback/hit100QC.wav" },
	};
	static const char* const hit[2] = { "sound/feedback/hit.wav", "sound/feedback/hitQC.wav" };
	int v = atoi(value);
	int i;

	if (!Q_stricmp(cvar, "cg_fragSound"))
	{
		char         path[MAX_QPATH];
		fileHandle_t f;

		if (v < 1)
		{
			return qfalse;
		}
		Com_sprintf(path, sizeof(path), "sound/feedback/fragSound%i.wav", v);
		if (!play)
		{
			return qtrue;
		}
		/* as in the game: no such file - the built-in one */
		f = 0;
		if (trap_FS_FOpenFile(path, &f, FS_READ) <= 0)
		{
			Q_strncpyz(path, "sound/feedback/fragSound1.wav", sizeof(path));
		}
		if (f)
		{
			trap_FS_FCloseFile(f);
		}
		bes_sampleCount = 0;
		BES_PlayFile(path);
		return qtrue;
	}

	if (!Q_stricmp(cvar, "cg_hitSoundsQC"))
	{
		if (play)
		{
			bes_sampleCount = 0;
			BES_PlayFile(hit[v ? 1 : 0]);
		}
		return qtrue;
	}

	if (!Q_stricmp(cvar, "cg_hitSounds"))
	{
		int qc = trap_Cvar_VariableValue("cg_hitSoundsQC") != 0.0f ? 1 : 0;

		if (v < 0)
		{
			return qfalse;
		}
		if (play)
		{
			bes_sampleCount = 0;
			if (v == 0)
			{
				BES_PlayFile(hit[qc]);
			}
			else
			{
				/* from small to big damage */
				for (i = 0; i < 4; i++)
				{
					bes_sampleNext[i] = hits[qc][v > 1 ? 3 - i : i];
				}
				bes_sampleCount = 4;
				bes_sampleTime = uis.realtime - BES_SAMPLE_MS;
			}
		}
		return qtrue;
	}
	return qfalse;
}

/*
Mouse acceleration (engine: CL_MouseMove). cl_mouseAccel 0 is off; the style
picks what a non-zero value means: style 0 (Classic, Q3 1.32) adds
rate * accel to the sensitivity, style 1 (Power, ioq3 / quake3e only) uses
it as the exponent of a curve. The combo shows both cvars as one choice
through a temporary helper cvar (the list writes a cvar); a new style
gets its default amount, the value of the other style makes no sense in it.
*/
#define BES_MACCEL_MODE      "ui_mouseAccelMode"
#define BES_MACCEL_CLASSIC   "0.05"
#define BES_MACCEL_POWER     "2"

static int BES_MouseAccelMode(qboolean hasStyle)
{
	if (trap_Cvar_VariableValue("cl_mouseAccel") == 0.0f)
	{
		return 0;
	}
	return (hasStyle && trap_Cvar_VariableValue("cl_mouseAccelStyle") != 0.0f) ? 2 : 1;
}

static void BES_MouseAccelApply(int mode, qboolean hasStyle)
{
	if (mode == 1)
	{
		if (hasStyle)
		{
			UIK_CvarSet("cl_mouseAccelStyle", "0");
		}
		UIK_CvarSet("cl_mouseAccel", BES_MACCEL_CLASSIC);
	}
	else if (mode == 2 && hasStyle)
	{
		UIK_CvarSet("cl_mouseAccelStyle", "1");
		UIK_CvarSet("cl_mouseAccel", BES_MACCEL_POWER);
	}
	else
	{
		UIK_CvarSet("cl_mouseAccel", "0");
	}
}

static void BES_DrawMouseAccel(const beuiSetting_t* s, const uikRect_t* r)
{
	static const char* const values[] = { "0", "1", "2" };
	static const char* const names[] = { "Off", "Classic (Q3)", "Power (ioq3)" };
	static int lastMode = -1;
	qboolean hasStyle = BES_EngineHasCvar("cl_mouseAccelStyle");
	int      mode;

	if (lastMode < 0)
	{
		vmCvar_t dummy;

		trap_Cvar_Register(&dummy, BES_MACCEL_MODE, "0", CVAR_TEMP);
	}

	/* a pick from the list (written last frame) or a change from the console */
	mode = (int)trap_Cvar_VariableValue(BES_MACCEL_MODE);
	if (lastMode >= 0 && mode != lastMode)
	{
		BES_MouseAccelApply(mode, hasStyle);
	}
	else if (mode != BES_MouseAccelMode(hasStyle))
	{
		mode = BES_MouseAccelMode(hasStyle);
		trap_Cvar_Set(BES_MACCEL_MODE, values[mode]);
	}

	UIK_CvarCombo(s->label, BES_MACCEL_MODE, values, names, hasStyle ? 3 : 2, s->flags, r);

	lastMode = (int)trap_Cvar_VariableValue(BES_MACCEL_MODE);
	if (lastMode != mode)
	{
		BES_MouseAccelApply(lastMode, hasStyle);
	}
}

/* Classic: a coefficient (good values depend on the mouse DPI), 0 - off;
   Power: the exponent, 1 is a constant boost and below 1 slow moves blow up */
static void BES_DrawMouseAccelAmount(const beuiSetting_t* s, const uikRect_t* r)
{
	if (BES_EngineHasCvar("cl_mouseAccelStyle") && trap_Cvar_VariableValue("cl_mouseAccelStyle") != 0.0f)
	{
		UIK_CvarSlider(s->label, s->cvar, 1.05f, 3.0f, 0.05f, s->flags, r, s->traits);
	}
	else
	{
		UIK_CvarSlider(s->label, s->cvar, 0.0f, 0.5f, 0.005f, s->flags, r, s->traits);
	}
}

/* --------------------------------------------------------------------- */
/* changed from the default: a dot left of the value                     */
/* --------------------------------------------------------------------- */

#define BES_DOT_D       4.0f    /* dot diameter */
#define BES_DOT_GAP     7.0f    /* dot center: this far left of the control */
#define BES_TAG_GAP     (BES_DOT_GAP + BES_DOT_D + 5.0f)   /* "adv" / cvar name end: left of the dot */

/* defaults of the rows, looked up once: 0 not yet, 1 known, -1 none */
static const char* bes_default[BES_MAX_SETTINGS];
static signed char bes_defaultState[BES_MAX_SETTINGS];

/* cvar whose default the dot shows, NULL - the row has no dot */
static const char* BES_DotCvar(const beuiSetting_t* s)
{
	switch (s->type)
	{
		case BES_CHECK:
		case BES_SLIDER:
		case BES_COMBO:
		case BES_SIZEPART:
		case BES_TEXT:
		case BES_COLOR:
		case BES_PART:
		case BES_FLAGS:
		case BES_FONT:
		case BES_HITCOLORS:
		case BES_TEAMCOLORS:
		case BES_TTWHEEL:
		case BES_MACCELAMT:
			return s->cvar;
		case BES_MACCEL:
			return "cl_mouseAccel";   /* the mode is kept in cl_mouseAccel (and its style) */
		default:
			return NULL;
	}
}

static const char* BES_Default(int index, const char* cvar)
{
	if (index < 0 || index >= BES_MAX_SETTINGS)
	{
		return NULL;
	}
	if (!bes_defaultState[index])
	{
		bes_default[index] = BEUI_CvarDefault(cvar);
		bes_defaultState[index] = bes_default[index] ? 1 : -1;
	}
	return bes_defaultState[index] > 0 ? bes_default[index] : NULL;
}

/* one word of a value: up to a space, *p moved past it and the spaces after */
static void BES_NextWord(const char** p, char* out, int size)
{
	int n = 0;

	while (**p && **p != ' ' && **p != '\t')
	{
		if (n < size - 1)
		{
			out[n++] = **p;
		}
		(*p)++;
	}
	out[n] = 0;
	while (**p == ' ' || **p == '\t')
	{
		(*p)++;
	}
}

/* "-1", "0.25", ".5" */
static qboolean BES_IsNumber(const char* s)
{
	qboolean digits = qfalse;
	qboolean dot = qfalse;

	if (*s == '-' || *s == '+')
	{
		s++;
	}
	for (; *s; s++)
	{
		if (*s >= '0' && *s <= '9')
		{
			digits = qtrue;
		}
		else if (*s == '.' && !dot)
		{
			dot = qtrue;
		}
		else
		{
			return qfalse;
		}
	}
	return digits;
}

/* the same value: word by word, numbers by value ("5" = "5.0"), the rest case-insensitive */
static qboolean BES_SameValue(const char* a, const char* b)
{
	char wa[MAX_CVAR_VALUE_STRING];
	char wb[MAX_CVAR_VALUE_STRING];

	while (*a == ' ' || *a == '\t')
	{
		a++;
	}
	while (*b == ' ' || *b == '\t')
	{
		b++;
	}
	while (*a || *b)
	{
		BES_NextWord(&a, wa, sizeof(wa));
		BES_NextWord(&b, wb, sizeof(wb));
		if (BES_IsNumber(wa) && BES_IsNumber(wb))
		{
			float d = (float)(atof(wa) - atof(wb));

			if (d > 0.0001f || d < -0.0001f)
			{
				return qfalse;
			}
		}
		else if (Q_stricmp(wa, wb))
		{
			return qfalse;
		}
	}
	return qtrue;
}

static void BES_ResetRow(const beuiSetting_t* s, const char* cvar)
{
	UIK_CvarReset(cvar);
	if (s->type == BES_MACCEL && BES_EngineHasCvar("cl_mouseAccelStyle"))
	{
		UIK_CvarReset("cl_mouseAccelStyle");
	}
}

/* ui_themeColor2 dot between the label and the value when the cvar is not at its default;
   hover - what it means, right click - back to the default */
static void BES_DrawChangedDot(const beuiSetting_t* s, const uikRect_t* r, int index)
{
	static char tip[MAX_CVAR_VALUE_STRING + 96];
	char        value[MAX_CVAR_VALUE_STRING];
	const char* cvar = BES_DotCvar(s);
	const char* def;
	uikRect_t   area;
	qboolean    over;
	float       cx;
	float       cy;

	if (!cvar || BES_Unavailable(s))
	{
		return;
	}
	def = BES_Default(index, cvar);
	if (!def)
	{
		return;
	}
	trap_Cvar_VariableStringBuffer(cvar, value, sizeof(value));
	if (BES_SameValue(value, def))
	{
		return;
	}

	cx = r->x + r->w * UIK_LABEL_FRAC - BES_DOT_GAP;
	cy = r->y + r->h * 0.5f;
	area.x = cx - 5.0f;
	area.y = r->y;
	area.w = 10.0f;
	area.h = r->h;

	over = (UIK_MouseIn(&area) && !UIK_DropdownActive() && !UIK_ColorPickerActive() && !UIK_ConfirmActive()) ? qtrue : qfalse;
	UIK_Icon(UIK_ICON_DOT, cx - BES_DOT_D * 0.5f, cy - BES_DOT_D * 0.5f, BES_DOT_D, BES_DOT_D, uik_theme.accent);

	if (!over)
	{
		return;
	}
	if (UIK_MousePressed(1))
	{
		BES_ResetRow(s, cvar);
		return;
	}
	Com_sprintf(tip, sizeof(tip), "Changed from the default ^3%s^7\nRight click - reset to the default",
	            def[0] ? def : "(empty)");
	UIK_TooltipArea(&area, tip);
}

static void BES_DrawItem(const beuiSetting_t* s, const uikRect_t* r, int index)
{
	UIK_PushIdInt(index);

	switch (s->type)
	{
		case BES_CHECK:
			UIK_CvarCheckbox(s->label, s->cvar, s->offValue, s->onValue, s->flags, r);
			break;

		case BES_SLIDER:
			UIK_CvarSlider(s->label, s->cvar, s->min, s->max, s->step, s->flags, r, s->traits);
			break;

		case BES_MACCEL:
			BES_DrawMouseAccel(s, r);
			break;

		case BES_MACCELAMT:
			BES_DrawMouseAccelAmount(s, r);
			break;

		case BES_COMBO:
			UIK_CvarComboSample(s->label, s->cvar, s->values, s->names, s->count, s->flags,
			                    (s->flags & BES_F_SOUND) ? BES_Sample : NULL, r);
			break;

		case BES_SIZEPART:
			UIK_CvarSizeSlider(s->label, s->cvar, s->part, s->min, s->max, s->step, s->flags, r);
			break;

		case BES_BIND:
			UIK_BindRow(s->label, s->cvar, s->bit, r);
			break;

		case BES_TEXT:
			UIK_CvarText(s->label, s->cvar, s->maxLen, s->flags, r);
			break;

		case BES_ACTION:
			if (UIK_ActionRow(s->label, s->buttonText, r) && s->action)
			{
				s->action();
			}
			break;

		case BES_COLOR:
		case BES_PART:
			BES_DrawColor(s, r);
			break;

		case BES_BEINFO:
			if (!Q_stricmp(s->cvar, BES_KILLCAM_FONT_KEY))
			{
				BES_DrawBeinfoFont(s, r);
			}
			else
			{
				BES_DrawBeinfoColor(s, r);
			}
			break;

		case BES_FLAGS:
			UIK_CvarFlags(s->label, s->cvar, s->flagSet, s->flags, r);
			break;

		case BES_FONT:
			UIK_CvarFont(s->label, s->cvar, r);
			break;

		case BES_XHAIR:
			if (BEUI_DrawCrosshairPreview(r, bes.xhairPinned))
			{
				bes.xhairPinned = !bes.xhairPinned;
				bes.xhairCategory = BES_CategoryOf(index);
			}
			break;

		case BES_HITCOLORS:
			BES_DrawHitColors(s, r);
			break;

		case BES_TEAMCOLORS:
			BES_DrawTeamColors(s, r);
			break;

		case BES_RECT:
			if (UIK_ValueActionRow(s->label, BEUI_LayoutRectText(s->cvar), "SET", r))
			{
				BEUI_OpenLayoutEditor(s->cvar);
			}
			break;

		case BES_TTWHEEL:
			BEUI_DrawTeamTaskWheelIcons(r);
			if (UIK_ValueActionRow(s->label, NULL, "SET", r))
			{
				BEUI_OpenTeamTaskWheel();
			}
			break;

		default:
			break;
	}

	UIK_PopId();

	/* hover a second: the long description, in Advanced with the cvar name */
	if (s->type == BES_RECT)
	{
		const char* cvar = BEUI_LayoutMainCvar(s->cvar);

		UIK_TooltipAreaNamed(r, bes.advanced ? cvar : NULL, BEUI_CvarDescription(cvar));
	}
	else if (s->type == BES_BEINFO)
	{
		UIK_TooltipAreaNamed(r, bes.advanced ? s->cvar : NULL, BES_BeinfoDescription(s->cvar));
	}
	else if (s->cvar && s->type != BES_BIND)
	{
		UIK_TooltipAreaNamed(r, bes.advanced ? s->cvar : NULL, BEUI_CvarDescription(s->cvar));
	}

	/* after the row: its tooltip gives way to the dot's */
	BES_DrawChangedDot(s, r, index);
}

static void BES_DrawCategoryHeader(const char* label, const uikRect_t* r)
{
	vec4_t bg;

	/* neutral band with the accent mark, as a selected row */
	Vector4Set(bg, 1.0f, 1.0f, 1.0f, 0.05f);
	UIK_RoundRect(UIK_RR_ROW, r->x + 2.0f, r->y + 4.0f, r->w - 4.0f, r->h - 4.0f, bg, NULL);
	UIK_FillRect(r->x + 2.0f, r->y + 6.0f, 2.0f, r->h - 8.0f, uik_theme.accent);
	UIK_Text(r->x + 8.0f, r->y + r->h * 0.5f + 2.0f, label, UIK_TEXT_LARGE, uik_theme.title, UIK_SHADOW | UIK_VCENTER);
}

/* group title: a theme color mark, then the title (ui_themeColor) */
void BEUI_DrawGroupTitle(const char* label, const uikRect_t* r)
{
	vec4_t c;

	UIK_FillRect(r->x + 6.0f, r->y + r->h * 0.5f - 4.0f, 2.0f, 9.0f, uik_theme.accent);
	BEUI_GroupTitleColor(c);
	UIK_Text(r->x + 13.0f, r->y + r->h * 0.5f + 1.0f, label, UIK_TEXT_MEDIUM, c, UIK_VCENTER | UIK_SHADOW);
}

/* titles of groups: ui_themeColor */
void BEUI_GroupTitleColor(vec4_t out)
{
	Vector4Copy(uik_theme.title, out);
}

static void BES_DrawGroupHeader(const char* label, const uikRect_t* r)
{
	BEUI_DrawGroupTitle(label, r);
}

/* the row found from the tree: takes the keyboard focus and flashes for a second */
static void BES_FlashRow(int index, const uikRect_t* r)
{
	vec4_t c;
	float  k;

	if (index != bes.flashItem)
	{
		return;
	}
	if (!bes.flashStart)
	{
		bes.flashStart = uis.realtime;
	}
	k = 1.0f - (uis.realtime - bes.flashStart) / 1000.0f;
	if (k <= 0.0f)
	{
		bes.flashItem = -1;
		return;
	}
	Vector4Set(c, uik_theme.highlight[0], uik_theme.highlight[1], uik_theme.highlight[2], 0.35f * k);
	UIK_RoundRect(UIK_RR_ROW, r->x, r->y, r->w, r->h, c, NULL);
}

/* the category/group chosen in the tree: its title flashes once the page has scrolled there */
static void BES_FlashHead(int index, const uikRect_t* r)
{
	vec4_t c;
	float  k;

	if (index != bes.flashHead)
	{
		return;
	}
	if (!bes.flashHeadStart)
	{
		float d = bes.panel.scroll - bes.panel.target;

		if (d > 1.0f || d < -1.0f)
		{
			return;
		}
		bes.flashHeadStart = uis.realtime;
	}
	k = 1.0f - (uis.realtime - bes.flashHeadStart) / 1000.0f;
	if (k <= 0.0f)
	{
		bes.flashHead = -1;
		return;
	}
	Vector4Set(c, uik_theme.highlight[0], uik_theme.highlight[1], uik_theme.highlight[2], 0.35f * k);
	if (beui_settings[index].type == BES_CATEGORY)
	{
		UIK_RoundRect(UIK_RR_ROW, r->x + 2.0f, r->y + 4.0f, r->w - 4.0f, r->h - 4.0f, c, NULL);
	}
	else
	{
		UIK_RoundRect(UIK_RR_ROW, r->x, r->y, r->w, r->h, c, NULL);
	}
}

/* --------------------------------------------------------------------- */
/* content                                                               */
/* --------------------------------------------------------------------- */

/* the pinned preview is scrolled past its place: it is drawn at the page top */
/* --------------------------------------------------------------------- */
/* mods (last category)                                                  */
/* --------------------------------------------------------------------- */

#define BES_MAX_MODS 64

static char bes_modDir[BES_MAX_MODS][32];
static char bes_modName[BES_MAX_MODS][64];
static int  bes_numMods = -1;          /* -1: not read yet */
static char bes_modSwitchTo[32];

static void BES_ReadMods(void)
{
	static char list[4096];
	char*       p;
	int         n;
	int         i;

	/* the game itself first, as the classic mods menu does */
	Q_strncpyz(bes_modDir[0], "", sizeof(bes_modDir[0]));
	Q_strncpyz(bes_modName[0], "Quake III Arena (baseq3)", sizeof(bes_modName[0]));
	bes_numMods = 1;

	n = trap_FS_GetFileList("$modlist", "", list, sizeof(list));
	p = list;
	for (i = 0; i < n && bes_numMods < BES_MAX_MODS; i++)
	{
		const char* dir = p;
		const char* desc = p + strlen(p) + 1;

		Q_strncpyz(bes_modDir[bes_numMods], dir, sizeof(bes_modDir[0]));
		Q_strncpyz(bes_modName[bes_numMods], desc[0] ? desc : dir, sizeof(bes_modName[0]));
		bes_numMods++;
		p = (char*)desc + strlen(desc) + 1;
	}
}

static void BES_ModSwitchAction(qboolean result)
{
	if (!result)
	{
		return;
	}
	trap_Cvar_Set("fs_game", bes_modSwitchTo);
	trap_Cmd_ExecuteText(EXEC_APPEND, "vid_restart\n");
}

static qboolean BES_ModIsCurrent(const char* dir)
{
	char game[64];

	trap_Cvar_VariableStringBuffer("fs_game", game, sizeof(game));
	if (!dir[0])
	{
		return (!game[0] || !Q_stricmp(game, "baseq3")) ? qtrue : qfalse;
	}
	return Q_stricmp(game, dir) ? qfalse : qtrue;
}

/* one row per mod: name, folder, "current" or a SWITCH button */
static void BES_DrawMods(void)
{
	int i;

	if (bes_numMods < 0)
	{
		BES_ReadMods();
	}
	UIK_PushId("mods");
	for (i = 0; i < bes_numMods; i++)
	{
		uikRect_t r = UIK_PanelRow(&bes.panel, BES_ROW_ITEM + 3.0f);
		uikRect_t b;
		qboolean  current = BES_ModIsCurrent(bes_modDir[i]);

		if (!UIK_PanelRowVisible(&bes.panel, &r))
		{
			continue;
		}
		if (current)
		{
			UIK_SelectRow(r.x, r.y, r.w, r.h);
		}
		UIK_Text(r.x + 8.0f, r.y + r.h * 0.5f, bes_modName[i], UIK_TEXT_NORMAL,
		         UIK_HOT(current, uik_theme.text), UIK_VCENTER | UIK_SHADOW);
		UIK_Text(r.x + r.w * 0.55f, r.y + r.h * 0.5f, bes_modDir[i][0] ? bes_modDir[i] : "baseq3",
		         UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);

		b.w = 70.0f;
		b.h = r.h - 4.0f;
		b.x = r.x + r.w - b.w - 6.0f;
		b.y = r.y + 2.0f;
		if (current)
		{
			UIK_Text(b.x + b.w * 0.5f, r.y + r.h * 0.5f, "current", UIK_TEXT_NORMAL, uik_theme.value,
			         UIK_ALIGN_CENTER | UIK_VCENTER);
			continue;
		}
		UIK_PushIdInt(i);
		if (UIK_Button("SWITCH", &b, UIK_TEXT_NORMAL))
		{
			Q_strncpyz(bes_modSwitchTo, bes_modDir[i], sizeof(bes_modSwitchTo));
			UIK_ConfirmOpen(va("SWITCH TO %s?", bes_modDir[i][0] ? bes_modDir[i] : "BASEQ3"), BES_ModSwitchAction);
		}
		UIK_PopId();
	}
	UIK_PopId();
}

static qboolean BES_XhairStuck(void)
{
	return (bes.xhairPinned && !bes.search[0] && bes.xhairY >= 0.0f && bes.xhairY < bes.panel.scroll) ? qtrue : qfalse;
}

static void BES_DrawAll(void)
{
	uikRect_t r;
	int       i;
	int       count;
	qboolean  stuck;
	float     top;

	count = BES_Count();
	bes.current = 0;

	/* rows scroll under the pinned preview: clipped, no hover or clicks there */
	stuck = BES_XhairStuck();
	top = stuck ? BES_ROW_XHAIR : 0.0f;
	if (stuck)
	{
		UIK_PushClip(bes.panel.rect.x, bes.panel.rect.y + top, bes.panel.rect.w, bes.panel.rect.h - top);
	}

	for (i = 0; i < count; i++)
	{
		const beuiSetting_t* s = &beui_settings[i];
		float                f = BES_RowFrac(i);
		float                h = BES_RowHeight(s);
		qboolean             clipped;

		if (s->type == BES_CATEGORY && i > 0 && f > 0.0f)
		{
			UIK_PanelRow(&bes.panel, BES_GROUP_GAP * f);
		}
		bes.entryY[i] = UIK_PanelCursor(&bes.panel);
		if (f <= 0.0f)
		{
			continue;
		}
		if (s->type == BES_MODLIST)
		{
			BES_DrawMods();
			continue;
		}
		if (s->type == BES_XHAIR)
		{
			bes.xhairIndex = i;
			bes.xhairY = bes.entryY[i];
		}

		r = UIK_PanelRow(&bes.panel, h * f);
		if (UIK_PanelRowVisible(&bes.panel, &r) && !(s->type == BES_XHAIR && stuck))
		{
			/* a row being unfolded: its top part */
			clipped = f < 1.0f ? qtrue : qfalse;
			if (clipped)
			{
				UIK_PushClip(r.x, r.y, r.w, r.h);
			}
			r.h = h;
			if (s->type == BES_CATEGORY)
			{
				BES_DrawCategoryHeader(s->label, &r);
				BES_FlashHead(i, &r);
			}
			else if (s->type == BES_GROUP)
			{
				BES_DrawGroupHeader(s->label, &r);
				BES_FlashHead(i, &r);
			}
			else
			{
				if (i == bes.flashItem && !bes.flashStart)
				{
					UIK_NavFocusNext();
				}
				BES_DrawItem(s, &r, i);
				BES_FlashRow(i, &r);
			}
			if (clipped)
			{
				UIK_PopClip();
			}
		}

		/* scroll spy: the last entry that starts above the middle of the view (below the pinned preview) */
		if ((s->type == BES_CATEGORY || s->type == BES_GROUP) &&
		        bes.entryY[i] <= bes.panel.scroll + top + (bes.panel.rect.h - top) * 0.5f)
		{
			bes.current = i;
		}
	}

	if (stuck)
	{
		UIK_PopClip();
		r = UIK_PanelRow(&bes.panel, 0.0f);
		r.y = bes.panel.rect.y;
		r.h = BES_ROW_XHAIR;
		BES_DrawItem(&beui_settings[bes.xhairIndex], &r, bes.xhairIndex);
		UIK_FillRect(r.x, r.y + r.h - 1.0f, r.w, 1.0f, uik_theme.panelBorder);
	}

	/* let the last category scroll to the top */
	if (UIK_PanelCursor(&bes.panel) < bes.panel.rect.h)
	{
		UIK_PanelRow(&bes.panel, 0.0f);
	}
	else
	{
		float tail = 0.0f;
		for (i = count - 1; i >= 0; i--)
		{
			if (beui_settings[i].type == BES_CATEGORY && BES_RowFrac(i) > 0.0f)
			{
				tail = UIK_PanelCursor(&bes.panel) - bes.entryY[i];
				break;
			}
		}
		if (tail < bes.panel.rect.h)
		{
			UIK_PanelRow(&bes.panel, bes.panel.rect.h - tail);
		}
	}
}

static void BES_PickFound(int head, int item);

static void BES_DrawSearchResults(void)
{
	uikRect_t   r;
	const char* category;
	const char* group;
	qboolean    headerShown;
	int         found;
	int         i;
	int         count;
	int         catIndex;
	int         groupIndex;
	int         pickHead;
	int         pickItem;

	count = BES_Count();
	category = "";
	group = NULL;
	catIndex = groupIndex = -1;
	pickHead = pickItem = -1;
	headerShown = qfalse;
	found = 0;

	for (i = 0; i < count; i++)
	{
		const beuiSetting_t* s = &beui_settings[i];

		if (s->type == BES_CATEGORY)
		{
			category = s->label;
			catIndex = i;
			group = NULL;
			groupIndex = -1;
			headerShown = qfalse;
			continue;
		}
		if (s->type == BES_GROUP)
		{
			group = s->label;
			groupIndex = i;
			headerShown = qfalse;
			continue;
		}
		if (!BES_Matches(s, bes.search))
		{
			continue;
		}
		if (!headerShown)
		{
			r = UIK_PanelRow(&bes.panel, BES_ROW_GROUP);
			if (UIK_PanelRowVisible(&bes.panel, &r))
			{
				/* a click: to that group on the page, as from the tree */
				uikId_t id = UIK_Id(va("bes_found_%i", i));

				if (UIK_Click(id, &r))
				{
					pickHead = groupIndex >= 0 ? groupIndex : catIndex;
					pickItem = i;
				}
				if (UIK_IsHot(id) || UIK_IsActive(id))
				{
					UIK_RoundRect(UIK_RR_ROW, r.x, r.y, r.w, r.h, uik_theme.rowHover, NULL);
				}
				BES_DrawGroupHeader(group ? va("%s / %s", category, group) : category, &r);
			}
			headerShown = qtrue;
		}

		r = UIK_PanelRow(&bes.panel, BES_ROW_ITEM);
		if (UIK_PanelRowVisible(&bes.panel, &r))
		{
			UIK_SetMatch(bes.search);
			BES_DrawItem(s, &r, i);
			if (BES_MatchesCvar(s, bes.search))
			{
				/* found by the cvar: its name, left of "adv" when there is one */
				float tagEnd = BES_TAG_GAP + (BES_Hidden(s) ? UIK_TextWidth("adv", UIK_TEXT_SMALL) + 6.0f : 0.0f);

				UIK_Text(r.x + r.w * UIK_LABEL_FRAC - tagEnd, r.y + r.h * 0.5f, BES_CvarOf(s), UIK_TEXT_SMALL,
				         uik_theme.textDim, UIK_ALIGN_RIGHT | UIK_VCENTER | UIK_MATCH);
			}
			UIK_SetMatch(NULL);
			if (BES_Hidden(s))
			{
				/* a row of the Advanced mode */
				UIK_Text(r.x + r.w * UIK_LABEL_FRAC - BES_TAG_GAP, r.y + r.h * 0.5f, "adv", UIK_TEXT_SMALL,
				         uik_theme.textDim, UIK_ALIGN_RIGHT | UIK_VCENTER);
			}
		}
		found++;
	}

	if (!found)
	{
		r = UIK_PanelRow(&bes.panel, BES_ROW_CATEGORY);
		UIK_Text(r.x + 8.0f, r.y + r.h * 0.5f, va("Nothing found for \"%s\"", bes.search),
		         UIK_TEXT_NORMAL, uik_theme.textDim, UIK_VCENTER);
	}

	/* after the list: the pick ends the search */
	if (pickHead >= 0)
	{
		BES_PickFound(pickHead, pickItem);
	}
}

/* --------------------------------------------------------------------- */
/* sidebar                                                               */
/* --------------------------------------------------------------------- */

static qboolean BES_CategoryHasGroups(int cat, int count)
{
	int i;

	for (i = cat + 1; i < count && beui_settings[i].type != BES_CATEGORY; i++)
	{
		if (beui_settings[i].type == BES_GROUP && (BES_RowFrac(i) > 0.0f || bes.search[0]))
		{
			return qtrue;
		}
	}
	return qfalse;
}

/* groups of a category are shown when it is current or opened by hand */
static qboolean BES_CategoryOpen(int cat, int currentCategory, qboolean searching)
{
	if (bes.expand[cat] > 0)
	{
		return qtrue;
	}
	if (bes.expand[cat] < 0)
	{
		return qfalse;
	}
	return (!searching && cat == currentCategory) ? qtrue : qfalse;
}

/* small chevron, as the combos': right when closed, down when open */
static void BES_DrawChevron(float cx, float cy, qboolean open, const vec4_t color)
{
	UIK_Icon(open ? UIK_ICON_CHEVRON_DOWN : UIK_ICON_CHEVRON_RIGHT, cx - 4.0f, cy - 4.0f, 8.0f, 8.0f, color);
}

/* a tree entry chosen (click, Enter): the page scrolls to it */
static void BES_TreePick(int i, qboolean searching)
{
	if (searching)
	{
		/* to the first row found there, focused and flashing */
		bes.pendingItem = bes.flashItem = bes.matchFirst[i];
		bes.flashStart = 0;
		bes.search[0] = '\0';
		UIK_SetFocus(0);
		if (bes.flashItem >= 0 && BES_Hidden(&beui_settings[bes.flashItem]))
		{
			BES_SetMode(qtrue, qfalse);   /* found in the Advanced mode: go there */
		}
	}
	if (beui_settings[i].type == BES_CATEGORY)
	{
		bes.expand[i] = 0;    /* back to auto: opens as the current one */
	}
	bes.pendingJump = i;
	bes.flashHead = i;
	bes.flashHeadStart = 0;
	trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
}

/* a group header of the search results: to that group, its first found row focused */
static void BES_PickFound(int head, int item)
{
	BES_TreePick(head, qtrue);
	bes.pendingItem = bes.flashItem = item;
	bes.flashStart = 0;
	if (item >= 0 && BES_Hidden(&beui_settings[item]))
	{
		BES_SetMode(qtrue, qfalse);
	}
}

static void BES_DrawTree(float y)
{
	uikRect_t r;
	uikRect_t icon;
	uikId_t   id;
	uikId_t   iconId;
	qboolean  searching;
	qboolean  catOpen;
	float     catK;      /* unfolding of the groups of the last category, 0..1 */
	int       i;
	int       count;
	int       currentCategory;

	searching = bes.search[0] ? qtrue : qfalse;
	count = BES_Count();

	/* searching: only categories / groups with found rows, all of them open */
	if (searching)
	{
		int cat = -1;
		int grp = -1;

		for (i = 0; i < count; i++)
		{
			const beuiSetting_t* s = &beui_settings[i];

			if (s->type == BES_CATEGORY)
			{
				cat = i;
				grp = -1;
				bes.matchFirst[i] = -1;
			}
			else if (s->type == BES_GROUP)
			{
				grp = i;
				bes.matchFirst[i] = -1;
			}
			else if (BES_Matches(s, bes.search))
			{
				if (cat >= 0 && bes.matchFirst[cat] < 0)
				{
					bes.matchFirst[cat] = i;
				}
				if (grp >= 0 && bes.matchFirst[grp] < 0)
				{
					bes.matchFirst[grp] = i;
				}
			}
		}
	}

	/* category that owns the current entry */
	currentCategory = 0;
	for (i = 0; i <= bes.current && i < count; i++)
	{
		if (beui_settings[i].type == BES_CATEGORY)
		{
			currentCategory = i;
		}
	}

	catOpen = qfalse;
	catK = 0.0f;
	UIK_PushId("tree");
	for (i = 0; i < count; i++)
	{
		const beuiSetting_t* s = &beui_settings[i];
		qboolean selected;
		qboolean hot;
		float    frac;

		if (s->type == BES_GROUP && catK <= 0.0f)
		{
			continue;
		}
		if (s->type != BES_CATEGORY && s->type != BES_GROUP)
		{
			continue;
		}
		frac = searching ? 1.0f : BES_RowFrac(i);
		if (s->type == BES_GROUP)
		{
			/* the groups of a category unfold / fold */
			frac *= catK;
		}
		if (searching ? (bes.matchFirst[i] < 0) : (frac <= 0.0f))
		{
			continue;
		}

		r.x = BES_SIDE_X;
		r.w = BES_SIDE_W;
		r.y = y;
		r.h = (s->type == BES_CATEGORY) ? BES_TREE_CAT_H : BES_TREE_GRP_H;
		y += r.h * frac;
		if (frac < 1.0f)
		{
			UIK_PushClip(r.x, r.y, r.w, r.h * frac);
		}

		if (s->type == BES_CATEGORY)
		{
			qboolean hasGroups;
			qboolean iconHot;

			hasGroups = BES_CategoryHasGroups(i, count);
			catOpen = hasGroups && (searching || BES_CategoryOpen(i, currentCategory, searching));

			/* the right part of the button opens / closes the list */
			icon.x = r.x + r.w - 18.0f;
			icon.y = r.y;
			icon.w = 18.0f;
			icon.h = r.h;
			iconId = UIK_Id(va("icon%i", i));
			iconHot = qfalse;
			if (hasGroups)
			{
				if (UIK_Click(iconId, &icon))
				{
					bes.expand[i] = catOpen ? -1 : 1;
					catOpen = !catOpen;
					trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
				}
				iconHot = UIK_IsHot(iconId);
			}

			r.w -= hasGroups ? icon.w : 0.0f;
			id = UIK_Id(va("%i", i));
			if (UIK_Click(id, &r))
			{
				BES_TreePick(i, searching);
			}
			hot = UIK_IsHot(id);
			r.w = BES_SIDE_W;

			/* keyboard: Enter / Space go there, Right / Left open / close the groups */
			if (UIK_NavItem(id, &r))
			{
				int delta = UIK_NavDelta(id);

				hot = qtrue;
				if (UIK_NavActivate(id))
				{
					BES_TreePick(i, searching);
				}
				if (hasGroups && !searching && delta && (delta > 0) != (catOpen ? 1 : 0))
				{
					bes.expand[i] = delta > 0 ? 1 : -1;
					catOpen = delta > 0 ? qtrue : qfalse;
					trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
				}
			}

			selected = (!searching && i == currentCategory) ? qtrue : qfalse;
			if (selected)
			{
				UIK_SelectRow(r.x, r.y, r.w, r.h);
			}
			else if (hot || iconHot)
			{
				UIK_RoundRect(UIK_RR_ROW, r.x, r.y, r.w, r.h, uik_theme.rowHover, NULL);
			}
			UIK_Text(r.x + 6.0f, r.y + r.h * 0.5f, s->label, UIK_TEXT_NORMAL,
			         UIK_HOT(selected || hot, uik_theme.text), UIK_VCENTER | UIK_SHADOW);

			if (hasGroups)
			{
				BES_DrawChevron(icon.x + icon.w * 0.5f, icon.y + icon.h * 0.5f, catOpen,
				                UIK_HOT(iconHot, uik_theme.textDim));
			}

			/* searching shows the found groups at once */
			catK = UIK_Anim(UIK_Id(va("open%i", i)), catOpen);
			if (searching)
			{
				catK = catOpen ? 1.0f : 0.0f;
			}
			catK = catK * catK * (3.0f - 2.0f * catK);
		}
		else
		{
			id = UIK_Id(va("%i", i));
			if (UIK_Click(id, &r))
			{
				BES_TreePick(i, searching);
			}
			hot = UIK_IsHot(id);
			if (UIK_NavItem(id, &r))
			{
				hot = qtrue;
				if (UIK_NavActivate(id))
				{
					BES_TreePick(i, searching);
				}
			}

			selected = (!searching && i == bes.current) ? qtrue : qfalse;
			if (hot)
			{
				UIK_RoundRect(UIK_RR_ROW, r.x, r.y, r.w, r.h, uik_theme.rowHover, NULL);
			}
			if (selected)
			{
				UIK_RoundRect(UIK_RR_PILL, r.x + 4.0f, r.y + 2.0f, 2.0f, r.h - 4.0f, uik_theme.highlight, NULL);
			}
			UIK_Text(r.x + 10.0f, r.y + r.h * 0.5f, s->label, UIK_TEXT_SMALL,
			         UIK_HOT(selected || hot, uik_theme.textDim), UIK_VCENTER);
		}
		if (frac < 1.0f)
		{
			UIK_PopClip();
		}
	}
	UIK_PopId();
}

/* --------------------------------------------------------------------- */
/* screen                                                                */
/* --------------------------------------------------------------------- */

/*
The screen opens as it was left: the search, the place on the page, opened
categories, the pinned preview. While the ui VM lives it is all in bes; over
a restart of the VM (map change, connect, vid_restart) it is kept in a cvar,
not archived: "scroll jumpTo pinned categories search".
*/
#define BES_STATE_CVAR  "be_settingsState"

static qboolean bes_opened;    /* bes holds the state */

void BEUI_SettingsSaveState(void)
{
	char expand[BES_MAX_CATEGORIES + 1];
	int  count = BES_Count();
	int  n = 0;
	int  i;

	if (!bes_opened)
	{
		return;
	}

	for (i = 0; i < count && n < BES_MAX_CATEGORIES; i++)
	{
		if (beui_settings[i].type == BES_CATEGORY)
		{
			expand[n++] = bes.expand[i] > 0 ? 'o' : (bes.expand[i] < 0 ? 'c' : 'a');
		}
	}
	expand[n] = '\0';

	trap_Cvar_Create(BES_STATE_CVAR, "", CVAR_TEMP | CVAR_NOTABCOMPLETE);
	trap_Cvar_Set(BES_STATE_CVAR, va("%i %i %i %s %s", (int)bes.panel.target, bes.jumpTo,
	                                 bes.xhairPinned ? 1 : 0, expand, bes.search));
}

/* after a restart of the VM; bes is cleared */
static void BES_RestoreState(void)
{
	char        text[MAX_CVAR_VALUE_STRING];
	char*       p;
	const char* token;
	int         count = BES_Count();
	int         i;

	trap_Cvar_VariableStringBuffer(BES_STATE_CVAR, text, sizeof(text));
	if (!text[0])
	{
		return;
	}

	p = text;
	bes.panel.target = atoi(COM_Parse(&p));
	if (bes.panel.target < 0.0f)
	{
		bes.panel.target = 0.0f;
	}
	bes.panel.scroll = bes.panel.target;
	/* the panel clamps by the height of the last frame: there was none */
	bes.panel.contentH = bes.panel.target + BES_CONTENT_H;

	i = atoi(COM_Parse(&p));
	if (i >= 0 && i < count && !BES_IsItem(&beui_settings[i]))
	{
		bes.jumpTo = i;
		bes.jumpTargetY = bes.panel.target;
	}

	if (atoi(COM_Parse(&p)))
	{
		for (i = 0; i < count; i++)
		{
			if (beui_settings[i].type == BES_XHAIR)
			{
				bes.xhairPinned = qtrue;
				bes.xhairCategory = BES_CategoryOf(i);
				/* already stuck on the first frame */
				bes.xhairIndex = i;
				bes.xhairY = BES_LayoutY(i);
				break;
			}
		}
	}

	token = COM_Parse(&p);
	for (i = 0; i < count && *token; i++)
	{
		if (beui_settings[i].type == BES_CATEGORY)
		{
			bes.expand[i] = *token == 'o' ? 1 : (*token == 'c' ? -1 : 0);
			token++;
		}
	}

	/* the rest of the line, spaces and quotes included */
	if (p && *p == ' ')
	{
		Q_strncpyz(bes.search, p + 1, sizeof(bes.search));
	}
}

static void BES_Init(void)
{
	if (bes_opened)
	{
		/* as it was left, without what was going on at that moment
		   (BES_Draw ends the unfolding and follows the changed mode) */
		bes.panel.scroll = bes.panel.target;
		bes.panel.dragging = qfalse;
		bes.pendingJump = -1;
		bes.pendingItem = -1;
		bes.flashItem = -1;
		bes.flashHead = -1;
		BES_UpdateShown();
		return;
	}

	memset(&bes, 0, sizeof(bes));
	bes.pendingJump = -1;
	bes.jumpTo = -1;
	bes.xhairIndex = -1;
	bes.xhairY = -1.0f;
	bes.lastCategory = -1;
	bes.pendingItem = -1;
	bes.flashItem = -1;
	bes.flashHead = -1;
	bes.anchor = -1;
	BES_UpdateShown();
	BES_SetMode(trap_Cvar_VariableValue("be_settingsAdvanced") != 0.0f ? qtrue : qfalse, qfalse);
	BES_RestoreState();
	bes_opened = qtrue;
}

static void BES_Draw(void)
{
	uikRect_t r;
	char      prevSearch[64];
	qboolean  laidOut;

	/* the mode may also change from the console, fonts may load later */
	if ((uis.engineFontAtlas != 0) != (bes.ttf != 0))
	{
		BES_UpdateShown();
	}
	if ((trap_Cvar_VariableValue("be_settingsAdvanced") != 0.0f) != (bes.advanced != 0))
	{
		BES_SetMode(bes.advanced ? qfalse : qtrue, bes.search[0] ? qfalse : qtrue);
	}
	BES_Unfold();
	BES_SampleFrame();

	UIK_Text(BES_SIDE_X, BES_TITLE_Y, "SETTINGS", UIK_TEXT_TITLE, uik_theme.title, UIK_SHADOW);
	BEUI_DrawVersion();

	/* the rows of the other mode unfold / fold in place */
	if (UIK_CornerCheckbox("Advanced", bes.advanced, BES_CONTENT_X + BES_CONTENT_W + 4.0f, BES_CONTENT_Y - 26.0f, 16.0f))
	{
		BES_SetMode(bes.advanced ? qfalse : qtrue, bes.search[0] ? qfalse : qtrue);
	}

	/* panels */
	UIK_RoundRect(UIK_RR_PANEL, BES_CONTENT_X - 4.0f, BES_CONTENT_Y - 4.0f, BES_CONTENT_W + 8.0f, BES_CONTENT_H + 8.0f,
	              uik_theme.panelBg, NULL);

	/* search */
	Q_strncpyz(prevSearch, bes.search, sizeof(prevSearch));
	r.x = BES_SIDE_X;
	r.y = BES_CONTENT_Y;
	r.w = BES_SIDE_W;
	r.h = BES_SEARCH_H;
	UIK_SearchField("search", bes.search, sizeof(bes.search), &r, "Search settings...");
	if (strcmp(prevSearch, bes.search))
	{
		/* results start from the top */
		bes.panel.target = 0.0f;
		bes.panel.scroll = 0.0f;
	}

	/* content */
	UIK_BeginPanel(&bes.panel, "content", BES_CONTENT_X, BES_CONTENT_Y, BES_CONTENT_W, BES_CONTENT_H);
	laidOut = bes.search[0] ? qfalse : qtrue;
	if (!laidOut)
	{
		BES_DrawSearchResults();
	}
	else
	{
		BES_DrawAll();
	}
	UIK_EndPanel(&bes.panel);

	/* entryY comes from BES_DrawAll: a pick from the search results waits a frame for it */
	if (bes.pendingJump >= 0 && laidOut)
	{
		float y = bes.entryY[bes.pendingJump];

		/* a row found from the search: keep it in view, its title above if it fits */
		if (bes.pendingItem >= 0)
		{
			float iy = bes.entryY[bes.pendingItem];

			if (iy - y > BES_CONTENT_H - 3.0f * BES_ROW_ITEM)
			{
				y = iy - 2.0f * BES_ROW_ITEM;
			}
			bes.pendingItem = -1;
		}

		/* a group under the pinned preview: stop below it */
		if (bes.xhairPinned && bes.xhairIndex >= 0 && bes.pendingJump > bes.xhairIndex &&
		        BES_CategoryOf(bes.pendingJump) == bes.xhairCategory)
		{
			y -= BES_ROW_XHAIR;
		}
		UIK_PanelScrollTo(&bes.panel, y);
		bes.jumpTo = bes.pendingJump;
		bes.jumpTargetY = bes.panel.target;
		bes.pendingJump = -1;
	}

	/*
	While the page scrolls to an entry chosen in the tree (and after it got
	there), that entry is the current one: the tree does not open and close
	every category passed on the way. Scrolling by hand (wheel, scrollbar,
	keys) or searching ends it.
	*/
	if (bes.jumpTo >= 0)
	{
		if (bes.search[0] || bes.panel.target != bes.jumpTargetY)
		{
			bes.jumpTo = -1;
			if (!bes.flashHeadStart)
			{
				bes.flashHead = -1;   /* left before getting there: no flash */
			}
		}
		else
		{
			bes.current = bes.jumpTo;
		}
	}

	/*
	The pinned preview belongs to its category: moving from it to another one
	(scrolling or the tree) or searching unpins. Only the move counts: pinning
	while the view top is still in the category above keeps the pin.
	*/
	{
		int cat = BES_CategoryOf(bes.current);

		if (bes.xhairPinned &&
		        (bes.search[0] || (cat != bes.xhairCategory && bes.lastCategory == bes.xhairCategory)))
		{
			bes.xhairPinned = qfalse;
		}
		bes.lastCategory = cat;
	}

	/* tree: a Tab stop of its own, as the footer */
	UIK_NavZone("tree");
	BES_DrawTree(BES_CONTENT_Y + BES_SEARCH_H + 8.0f);
	UIK_NavZone("footer");

	/* footer */
	r.x = BES_SIDE_X - 4.0f;
	r.y = 448.0f;
	r.w = 80.0f;
	r.h = 20.0f;
	if (UIK_Button("BACK", &r, UIK_TEXT_LARGE))
	{
		UIK_PopScreen();
		return;
	}

	UIK_Text(BES_CONTENT_X + BES_CONTENT_W + 4.0f, 458.0f, "* applies after a restart", UIK_TEXT_SMALL,
	         uik_theme.warning, UIK_ALIGN_RIGHT | UIK_VCENTER);
}

static const uikScreen_t beui_settingsScreen =
{
	"settings",
	BES_Init,
	BES_Draw,
	NULL,
	NULL,
	UIK_SCR_FULLSCREEN
};

void BEUI_OpenSettings(void)
{
	UIK_PushScreen(&beui_settingsScreen, qfalse);
}

/* opens the settings scrolled to a group (its label) */
void BEUI_OpenSettingsAt(const char* group)
{
	int i;

	UIK_PushScreen(&beui_settingsScreen, qfalse);
	for (i = 0; i < beui_numSettings; i++)
	{
		if (beui_settings[i].type == BES_GROUP && !Q_stricmp(beui_settings[i].label, group))
		{
			bes.search[0] = '\0';
			BES_TreePick(i, qfalse);
			return;
		}
	}
}
