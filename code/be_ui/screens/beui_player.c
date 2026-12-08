/*
===========================================================================
beui_player.c - player screen

  PLAYER  [ All players | You | Team | Enemy ]
  -----------------------------------------------------------------------
  settings of the tab (All players:       |   model of the side with its
  shadows, freeze, team colors; a side:   |   colors and outline
  model colors, outline, effects,         |
  weapon colors, sounds)                  |
  [ BACK ]                                    [ CHOOSE MODEL ]

The list and the model have the height of the settings panel (52..436), the
model buttons stand under the model in line with BACK. All players shows the
model of the side opened last.

Colors open the UIKit HSV picker; right click resets a cvar to default.
===========================================================================
*/

#include "../beui_local.h"

#define BEP_X           BEUI_X0()
#define BEP_TITLE_Y     18.0f
#define BEP_TABS_W      320.0f
#define BEP_LIST_Y      56.0f    /* as BES_CONTENT_Y */
#define BEP_LIST_W      (BEP_MODEL_X - 20.0f - BEP_X)
#define BEP_LIST_H      376.0f   /* as BES_CONTENT_H */
/* box of the model: the same as the panel of the list (it has 4 around) */
#define BEP_MODEL_X     BEUI_ModelX()
#define BEP_MODEL_Y     (BEP_LIST_Y - 4.0f)
#define BEP_MODEL_W     BEUI_ModelW()
#define BEP_MODEL_H     (BEP_LIST_H + 8.0f)
#define BEP_BUTTONS_Y   448.0f   /* under the model, in line with BACK */

#define BEP_ROW_GROUP   20.0f
#define BEP_ROW_ITEM    19.0f   /* as BES_ROW_ITEM */

#define BEP_SIDE_YOU    0
#define BEP_SIDE_TEAM   1
#define BEP_SIDE_ENEMY  2
#define BEP_SIDES       3
#define BEP_TAB_ALL     3        /* tab of the settings for all players */
#define BEP_TABS        4

/* --------------------------------------------------------------------- */
/* rows                                                                  */
/* --------------------------------------------------------------------- */

typedef enum
{
	BPR_GROUP,
	BPR_TEXT,
	BPR_COMBO,
	BPR_CHECK,
	BPR_COLOR,      /* single color cvar */
	BPR_PART,       /* one part of a composite color cvar */
	BPR_BITS,       /* chips toggling bits 1, 2, 4, ... */
	BPR_SOUND,      /* sound set: model name picked with the model picker */
	BPR_FLAGS,      /* bitmask: checkbox and a list of options */
	BPR_BIT,        /* Off / On switch for one bit of a cvar (part = bit) */
	BPR_NONE        /* placeholder: the other tabs have this row, this one does not */
} bepRowType_t;

typedef struct
{
	bepRowType_t       type;
	const char*        label;
	const char*        cvar;
	int                parts;
	int                part;
	const char* const* values;
	const char* const* names;
	int                count;
	int                flags;
	int                maxLen;
	const char*        note;     /* BPR_NONE: text in the value column */
	const uikFlagSet_t* flagSet; /* BPR_FLAGS */
} bepRow_t;

#define BP_GRP(l)              { BPR_GROUP, l, NULL, 0, 0, NULL, NULL, 0, 0, 0, NULL, NULL }
#define BP_TXT(l, c, n)        { BPR_TEXT, l, c, 0, 0, NULL, NULL, 0, 0, n, NULL, NULL }
#define BP_CMB(l, c, v, nm, f) { BPR_COMBO, l, c, 0, 0, v, nm, ARRAY_LEN(v), f, 0, NULL, NULL }
#define BP_CHK(l, c)           { BPR_CHECK, l, c, 0, 0, NULL, NULL, 0, 0, 0, NULL, NULL }
#define BP_CLR(l, c, f)        { BPR_COLOR, l, c, 0, 0, NULL, NULL, 0, f, 0, NULL, NULL }
#define BP_PART(l, c, n, i)    { BPR_PART, l, c, n, i, NULL, NULL, 0, 0, 0, NULL, NULL }
#define BP_BITS(l, c, nm)      { BPR_BITS, l, c, 0, 0, NULL, nm, ARRAY_LEN(nm), 0, 0, NULL, NULL }
#define BP_SND(l, c)           { BPR_SOUND, l, c, 0, 0, NULL, NULL, 0, 0, 0, NULL, NULL }
#define BP_BIT(l, c, b)        { BPR_BIT, l, c, 0, b, NULL, NULL, 0, 0, 0, NULL, NULL }
#define BP_NONE(l, t)          { BPR_NONE, l, NULL, 0, 0, NULL, NULL, 0, 0, 0, t, NULL }
#define BP_FLG(l, c, s)        { BPR_FLAGS, l, c, 0, 0, NULL, NULL, 0, 0, 0, NULL, s }

static const char* const bep_handicapValues[] = { "100", "95", "90", "85", "80", "75", "70", "65", "60", "55", "50", "45", "40", "35", "30", "25", "20", "15", "10", "5" };
static const char* const bep_handicapNames[]  = { "None", "95", "90", "85", "80", "75", "70", "65", "60", "55", "50", "45", "40", "35", "30", "25", "20", "15", "10", "5" };

static const char* const bep_lgValues[] = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15" };
static const char* const bep_lgNames[]  = { "Default", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15" };
static const char* const bep_lgSideValues[] = { "", "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15" };
static const char* const bep_lgSideNames[]  = { "As yours", "Default", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15" };

static const char* const bep_stepsValues[] = { "-1", "0", "1", "2", "3", "4" };
static const char* const bep_stepsNames[]  = { "From model", "Normal", "Boot", "Flesh", "Mech", "Energy" };

static const char* const bep_outlineSizeValues[] = { "0", "1", "2" };
static const char* const bep_outlineSizeNames[]  = { "Off", "Thin", "Medium" };

static const char* const bep_uniqueTableValues[] = { "1", "2" };
static const char* const bep_uniqueTableNames[]  = { "Default", "Bright" };

static const char* const bep_uniqueBits[] = { "Head", "Torso", "Legs" };

/* cg_teamModelFilter: 1 on, then the models to hide, unchecked in the list (order of cg_stockModels in cg_players.c) */
static const uikFlag_t bep_modelFilterFlags[] =
{
	{ 2, "Anarki", 0 },
	{ 4, "Biker", 0 },
	{ 8, "Bitterman", 0 },
	{ 16, "Bones", 0 },
	{ 32, "Crash", 0 },
	{ 64, "Doom", 0 },
	{ 128, "Grunt", 0 },
	{ 256, "Hunter", 0 },
	{ 512, "Keel", 0 },
	{ 1024, "Klesk", 0 },
	{ 2048, "Lucy", 0 },
	{ 4096, "Major", 0 },
	{ 8192, "Mynx", 0 },
	{ 16384, "Orbb", 0 },
	{ 32768, "Ranger", 0 },
	{ 65536, "Razor", 0 },
	{ 131072, "Sarge", 0 },
	{ 262144, "Slash", 0 },
	{ 524288, "Sorlag", 0 },
	{ 1048576, "Tankjr", 0 },
	{ 2097152, "Uriel", 0 },
	{ 4194304, "Visor", 0 },
	{ 8388608, "Xaero", 0 },
};
static qboolean BEP_NoTeamModel(void);
static const uikFlagSet_t bep_modelFilterSet = { bep_modelFilterFlags, ARRAY_LEN(bep_modelFilterFlags), 1, 0, 1, 1, 0, 0, qtrue, BEP_NoTeamModel };

static const char* const bep_hitBoxValues[] = { "0", "1", "2", "3" };
static const char* const bep_hitBoxNames[]  = { "Off", "Bounding edges", "Solid color++", "Solid color" };

static const char* const bep_myTeamValues[] = { "0", "1", "2" };
static const char* const bep_myTeamNames[]  = { "Off", "Red", "Blue" };

/*
The three tabs share one layout: the same groups and rows in the same places,
so a setting does not move when the tab changes. A row the tab has no cvar for
stays as a placeholder (BP_NONE). Rows only one tab has go to the end of the
last common group or to a group of their own at the bottom.

	Model colors  Head, Body, Legs, Unique colors, Unique palette
	Outline       Draw outline, Color, Unique outline color, Thickness
	Effects       Shadow, Frozen, Quad, Battle suit
	Weapons       Rail core, Rail trail, Lightning beam, Lightning color, Plasma, Grenades
	Sounds        Sound model, Footsteps (+ You: Mute own jump)
	X-ray         Draw x-ray (Team bit 1, Enemy bit 16), Model colors, Bright weapons, Spectator
	You: Name first, Team: Own models first, above the groups (no group: the rows below stay level).
	own group     You: Player (handicap); Team: Marked teammates; Enemy: Hit box
*/
static const bepRow_t bep_rowsYou[] =
{
	BP_TXT("Name", "name", 32),

	BP_GRP("Model colors"),
	BP_PART("Head", "cg_playerModelColors", 3, 0),
	BP_PART("Body", "cg_playerModelColors", 3, 1),
	BP_PART("Legs", "cg_playerModelColors", 3, 2),
	BP_NONE("Unique colors", "enemies only"),
	BP_NONE("Unique palette", "enemies only"),

	BP_GRP("Outline"),
	BP_NONE("Draw outline", "not drawn on you"),
	BP_NONE("Color", "not drawn on you"),
	BP_NONE("Unique outline color", "enemies only"),
	BP_NONE("Thickness", "not drawn on you"),

	BP_GRP("Effects"),
	BP_CLR("Shadow (you and team)", "cg_altShadowColor", 0),
	BP_CLR("Frozen", "cg_playerFrozenColor", 0),
	BP_CLR("Quad (you and team)", "cg_quadDamageColor", UIK_CVF_LATCH),
	BP_CLR("Battle suit (you and team)", "cg_battleSuitColor", UIK_CVF_LATCH),

	BP_GRP("Weapons"),
	BP_PART("Rail core", "cg_playerRailColors", 2, 0),
	BP_PART("Rail trail", "cg_playerRailColors", 2, 1),
	BP_CMB("Lightning beam", "cg_altLightning", bep_lgValues, bep_lgNames, 0),
	BP_CLR("Lightning color", "cg_altLightningColor", 0),
	BP_CLR("Plasma (you and team)", "cg_plasmaColor", 0),
	BP_CLR("Grenades (you and team)", "cg_altGrenadesColor", 0),

	BP_GRP("Sounds"),
	BP_SND("Sound model", "cg_mySound"),
	BP_CMB("Footsteps", "cg_myFootsteps", bep_stepsValues, bep_stepsNames, 0),
	BP_CHK("Mute own jump", "cg_muteMyJump"),

	BP_GRP("X-ray"),
	BP_NONE("Draw x-ray", "not drawn on you"),
	BP_BIT("Model colors (all)", "cg_playerXray", 2),
	BP_BIT("Bright weapons (all)", "cg_playerXray", 4),
	BP_BIT("Spectator: everyone (all)", "cg_playerXray", 8),

	BP_GRP("Player"),
	BP_CMB("Handicap", "handicap", bep_handicapValues, bep_handicapNames, 0),
};

static const bepRow_t bep_rowsTeam[] =
{
	BP_FLG("Own models", "cg_teamModelFilter", &bep_modelFilterSet),

	BP_GRP("Model colors"),
	BP_PART("Head", "cg_teamModelColors", 3, 0),
	BP_PART("Body", "cg_teamModelColors", 3, 1),
	BP_PART("Legs", "cg_teamModelColors", 3, 2),
	BP_NONE("Unique colors", "enemies only"),
	BP_NONE("Unique palette", "enemies only"),

	BP_GRP("Outline"),
	BP_BIT("Draw outline", "cg_drawOutline", 2),
	BP_CLR("Color", "cg_teamOutlineColor", 0),
	BP_NONE("Unique outline color", "enemies only"),
	BP_CMB("Thickness", "cg_teamOutlineSize", bep_outlineSizeValues, bep_outlineSizeNames, UIK_CVF_LATCH),

	BP_GRP("Effects"),
	BP_CLR("Shadow (you and team)", "cg_altShadowColor", 0),
	BP_CLR("Frozen", "cg_teamFrozenColor", 0),
	BP_CLR("Quad (you and team)", "cg_quadDamageColor", UIK_CVF_LATCH),
	BP_CLR("Battle suit (you and team)", "cg_battleSuitColor", UIK_CVF_LATCH),

	BP_GRP("Weapons"),
	BP_PART("Rail core", "cg_teamRailColors", 2, 0),
	BP_PART("Rail trail", "cg_teamRailColors", 2, 1),
	BP_CMB("Lightning beam", "cg_teamAltLightning", bep_lgSideValues, bep_lgSideNames, 0),
	BP_CLR("Lightning color", "cg_teamLightningColor", 0),
	BP_CLR("Plasma (you and team)", "cg_plasmaColor", 0),
	BP_CLR("Grenades (you and team)", "cg_altGrenadesColor", 0),

	BP_GRP("Sounds"),
	BP_SND("Sound model", "cg_teamSound"),
	BP_CMB("Footsteps", "cg_teamFootsteps", bep_stepsValues, bep_stepsNames, 0),

	BP_GRP("X-ray"),
	BP_BIT("Draw x-ray", "cg_playerXray", 1),
	BP_BIT("Model colors (all)", "cg_playerXray", 2),
	BP_BIT("Bright weapons (all)", "cg_playerXray", 4),
	BP_BIT("Spectator: everyone (all)", "cg_playerXray", 8),

	BP_GRP("Marked teammates"),
	BP_TXT("Player IDs (-1 off)", "cg_markTeam", 64),
	BP_CLR("Mark color", "cg_markTeamColor", 0),
};

static const bepRow_t bep_rowsEnemy[] =
{
	BP_GRP("Model colors"),
	BP_PART("Head", "cg_enemyModelColors", 3, 0),
	BP_PART("Body", "cg_enemyModelColors", 3, 1),
	BP_PART("Legs", "cg_enemyModelColors", 3, 2),
	BP_BITS("Unique colors", "cg_enemyModelColorsUnique", bep_uniqueBits),
	BP_CMB("Unique palette", "cg_uniqueColorTable", bep_uniqueTableValues, bep_uniqueTableNames, 0),

	BP_GRP("Outline"),
	BP_BIT("Draw outline", "cg_drawOutline", 1),
	BP_CLR("Color", "cg_enemyOutlineColor", 0),
	BP_CHK("Unique outline color", "cg_enemyOutlineColorUnique"),
	BP_CMB("Thickness", "cg_enemyOutlineSize", bep_outlineSizeValues, bep_outlineSizeNames, UIK_CVF_LATCH),

	BP_GRP("Effects"),
	BP_CLR("Shadow", "cg_enemyAltShadowColor", 0),
	BP_CLR("Frozen", "cg_enemyFrozenColor", 0),
	BP_CLR("Quad", "cg_enemyQuadDamageColor", 0),
	BP_CLR("Battle suit", "cg_enemyBattleSuitColor", 0),

	BP_GRP("Weapons"),
	BP_PART("Rail core", "cg_enemyRailColors", 2, 0),
	BP_PART("Rail trail", "cg_enemyRailColors", 2, 1),
	BP_CMB("Lightning beam", "cg_enemyAltLightning", bep_lgSideValues, bep_lgSideNames, 0),
	BP_CLR("Lightning color", "cg_enemyLightningColor", 0),
	BP_CLR("Plasma", "cg_enemyPlasmaColor", 0),
	BP_CLR("Grenades", "cg_enemyGrenadesColor", 0),

	BP_GRP("Sounds"),
	BP_SND("Sound model", "cg_enemySound"),
	BP_CMB("Footsteps", "cg_enemyFootsteps", bep_stepsValues, bep_stepsNames, 0),

	BP_GRP("X-ray"),
	BP_BIT("Draw x-ray", "cg_playerXray", 16),
	BP_BIT("Model colors (all)", "cg_playerXray", 2),
	BP_BIT("Bright weapons (all)", "cg_playerXray", 4),
	BP_BIT("Spectator: everyone (all)", "cg_playerXray", 8),

	BP_GRP("Hit box"),
	BP_CMB("Hit box", "cg_drawHitBox", bep_hitBoxValues, bep_hitBoxNames, 0),
	BP_CLR("Hit box color", "cg_hitBoxColor", 0),
};

typedef struct
{
	const char*     name;
	const bepRow_t* rows;
	int             numRows;
	const char*     modelCvar;
	const char*     headCvar;
	const char*     colorsCvar;
	const char*     outlineColorCvar;
	const char*     outlineSizeCvar;
	int             outlineModeBit;  /* cg_drawOutline: 1 enemies, 2 team */
	const char*     frozenColorCvar;
} bepSide_t;

static const bepSide_t bep_sides[BEP_SIDES] =
{
	{ "You",   bep_rowsYou,   ARRAY_LEN(bep_rowsYou),   "model",         "headmodel", "cg_playerModelColors", NULL, NULL, 0, "cg_playerFrozenColor" },
	{ "Team",  bep_rowsTeam,  ARRAY_LEN(bep_rowsTeam),  "cg_teamModel",  NULL, "cg_teamModelColors",  "cg_teamOutlineColor",  "cg_teamOutlineSize",  2, "cg_teamFrozenColor" },
	{ "Enemy", bep_rowsEnemy, ARRAY_LEN(bep_rowsEnemy), "cg_enemyModel", NULL, "cg_enemyModelColors", "cg_enemyOutlineColor", "cg_enemyOutlineSize", 1, "cg_enemyFrozenColor" },
};

/* tabs in the order shown; bep_tabOrder: index of the tab (side or BEP_TAB_ALL) */
static const char* const bep_tabNames[BEP_TABS] = { "All players", "You", "Team", "Enemy" };
static const int         bep_tabOrder[BEP_TABS] = { BEP_TAB_ALL, BEP_SIDE_YOU, BEP_SIDE_TEAM, BEP_SIDE_ENEMY };

/* All players value lists */
static const char* const bep_shadowValues[]  = { "0", "-1", "1" };
static const char* const bep_shadowNames[]   = { "Off", "Static", "On" };
static const char* const bep_altShadowValues[] = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16" };
static const char* const bep_altShadowNames[]  = { "Off", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16" };
static const char* const bep_freezeValues[] = { "1", "2", "3" };
static const char* const bep_freezeNames[]  = { "Standard", "BE", "HoneyBunny" };

/* settings for all players (they were the header above the tabs) */
static const bepRow_t bep_rowsAll[] =
{
	BP_GRP("Shadows"),
	BP_CMB("Shadows", "cg_shadows", bep_shadowValues, bep_shadowNames, 0),
	BP_CMB("Alt shadow", "cg_altShadow", bep_altShadowValues, bep_altShadowNames, 0),

	BP_GRP("Frozen"),
	BP_CMB("Freeze shader", "cg_freezeShader", bep_freezeValues, bep_freezeNames, 0),   /* + frozen preview */

	BP_GRP("Teams"),
	BP_CMB("My team", "cg_myTeam", bep_myTeamValues, bep_myTeamNames, 0),
	BP_CLR("Red team color", "cg_redTeamColor", 0),
	BP_CLR("Blue team color", "cg_blueTeamColor", 0),
	BP_CHK("Swap skins", "cg_swapSkins"),
	BP_CHK("Team rails", "cg_teamRails"),
};

typedef struct
{
	uikPanel_t    panels[BEP_TABS];
	beuiPreview_t previews[BEP_SIDES];
} beuiPlayerScreen_t;

static beuiPlayerScreen_t bep;
static int                bep_tab;      /* side or BEP_TAB_ALL; kept between openings */
static int                bep_side;     /* side whose model is shown: bep_tab, or the last side for All players */

/*
Place in the list of each tab, kept between openings: scroll (in bep.panels) and
the row with the keyboard focus. be_playerState keeps it over a restart of the
UI (connecting, leaving a server), ui_playerPos over a restart of the game
(be_menuRemember); saved while the screen is open (BEUI_PosSave). A press on a
tab goes back to its beginning.
*/
#define BEP_STATE_CVAR    "be_playerState"   /* tab, side, 4 scrolls, 4 focused rows */
#define BEP_POS_CVAR      "ui_playerPos"
static int                bep_lastSave;
static int                bep_focusRow[BEP_TABS] = { -1, -1, -1, -1 };
static float              bep_scrollWanted[BEP_TABS];    /* set when the height of the list is known; < 0 - nothing */
static qboolean           bep_posLoaded;
static qboolean           bep_focusRestore;              /* opened or back from another screen */
static int                bep_lastDraw;
static qboolean           bep_previewFrozen;   /* show the models frozen (preview only) */
static qboolean           bep_clearShown;      /* CLEAR of the preview effects, drawn last */
static uikRect_t          bep_clearRect;
static uikId_t            bep_clearId;

/*
Effect colors (frozen, quad, battle suit): the side whose effect color was
picked last shows that effect (live while the picker is open) until another
color is picked.
*/
#define BEP_FX_NONE     0
#define BEP_FX_FROZEN   1
#define BEP_FX_QUAD     2
#define BEP_FX_BS       3
static int                bep_fxKind;
static int                bep_fxSide;
/* weapon effect (BEUI_FX_*) shown in first person instead of the model, on bep_wpnSide */
static int                bep_wpnKind;
static int                bep_wpnSide;
static qboolean           bep_fxPicking;       /* the picker is open for that color */
/* x-ray row used on bep_xraySide: the preview shows the silhouette instead of the model */
static qboolean           bep_xrayShown;
static int                bep_xraySide;

/*
Live colors: while the picker is open its color is written to the cvar every
time it changes, so the model and everything else show it at once. Apply
keeps it (with the picked OSP code); Cancel, Escape or a click outside put
back the value the cvar had when the picker opened.
*/
static const bepRow_t*    bep_pickRow;         /* row the open picker edits, NULL none */
static char               bep_pickOld[MAX_CVAR_VALUE_STRING];
static qboolean           bep_pickApplied;
static qboolean           bep_pickFresh;       /* first frame: take the picker color as is */
static byte               bep_pickLast[3];

/* --------------------------------------------------------------------- */
/* colors                                                                */
/* --------------------------------------------------------------------- */

static void BEP_SetRowColor(const bepRow_t* row, const char* hexColor, char code)
{
	if (row->type == BPR_PART && Q_stristr(row->cvar, "RailColors"))
	{
		/* rail colors: always hex; an unset part keeps what the game shows for it
		   (your color1 / color2, white for the others, as FX_RailColors) */
		vec4_t fallbacks[2];

		Vector4Set(fallbacks[0], 1.0f, 1.0f, 1.0f, 1.0f);
		Vector4Set(fallbacks[1], 1.0f, 1.0f, 1.0f, 1.0f);
		if (!Q_stricmp(row->cvar, "cg_playerRailColors"))
		{
			BEUI_OwnRailColors(fallbacks[0], fallbacks[1]);
		}
		(void)code;
		BEUI_ColorPartSetHex(row->cvar, row->parts, row->part, hexColor, fallbacks);
	}
	else if (row->type == BPR_PART)
	{
		BEUI_ColorPartSet(row->cvar, row->parts, row->part, hexColor, code);
	}
	else
	{
		BEUI_ColorSet(row->cvar, hexColor, code);
	}
}

static void BEP_PickerDone(const char* hexColor, char code, void* userData)
{
	const bepRow_t* row = (const bepRow_t*)userData;

	if (!row || !hexColor || !hexColor[0])
	{
		return;
	}
	BEP_SetRowColor(row, hexColor, code);
	if (row == bep_pickRow)
	{
		bep_pickApplied = qtrue;
	}
}

/* once a frame: write the picker color while it changes, restore on cancel */
static void BEP_LivePick(void)
{
	vec4_t c;
	byte   b[3];
	int    i;

	if (!bep_pickRow)
	{
		return;
	}
	if (!UIK_ColorPickerCurrent(c))
	{
		/* closed: Apply already set the final value; anything else puts the old one back */
		if (!bep_pickApplied)
		{
			UIK_CvarSet(bep_pickRow->cvar, bep_pickOld);
		}
		bep_pickRow = NULL;
		return;
	}

	for (i = 0; i < 3; i++)
	{
		float v = c[i] < 0.0f ? 0.0f : (c[i] > 1.0f ? 1.0f : c[i]);
		b[i] = (byte)(v * 255.0f + 0.5f);
	}
	if (bep_pickFresh)
	{
		/* the color the picker opened with: nothing changed yet */
		bep_pickFresh = qfalse;
		memcpy(bep_pickLast, b, sizeof(bep_pickLast));
		return;
	}
	if (b[0] != bep_pickLast[0] || b[1] != bep_pickLast[1] || b[2] != bep_pickLast[2])
	{
		char hex[7];

		memcpy(bep_pickLast, b, sizeof(bep_pickLast));
		/* no "%02x": the QVM printf does not do it (garbage instead of hex) */
		BEUI_HexFromVec(c, hex);
		BEP_SetRowColor(bep_pickRow, hex, 0);
	}
}

static qboolean BEP_RowColor(const bepRow_t* row, vec4_t color, char* text, int textSize)
{
	if (row->type == BPR_PART)
	{
		return BEUI_ColorPartGet(row->cvar, row->parts, row->part, color, text, textSize);
	}
	/* empty enemy shadow color: enemies use cg_altShadowColor */
	if (!Q_stricmp(row->cvar, "cg_enemyAltShadowColor"))
	{
		char value[MAX_CVAR_VALUE_STRING];
		char dummy[64];

		trap_Cvar_VariableStringBuffer(row->cvar, value, sizeof(value));
		if (!value[0])
		{
			Q_strncpyz(text, "Same as all players", textSize);
			return BEUI_ColorGet("cg_altShadowColor", color, dummy, sizeof(dummy));
		}
	}
	return BEUI_ColorGet(row->cvar, color, text, textSize);
}

static int BEP_EffectOf(const char* cvar)
{
	if (!cvar)
		return BEP_FX_NONE;
	if (Q_stristr(cvar, "FrozenColor"))
		return BEP_FX_FROZEN;
	if (Q_stristr(cvar, "QuadDamageColor"))
		return BEP_FX_QUAD;
	if (Q_stristr(cvar, "BattleSuitColor"))
		return BEP_FX_BS;
	return BEP_FX_NONE;
}

static int BEP_WeaponOf(const char* cvar)
{
	if (!cvar)
		return BEUI_FX_NONE;
	if (Q_stristr(cvar, "RailColors"))
		return BEUI_FX_RAIL;
	if (Q_stristr(cvar, "Lightning"))
		return BEUI_FX_LG;
	if (Q_stristr(cvar, "Plasma"))
		return BEUI_FX_PLASMA;
	if (Q_stristr(cvar, "Grenades"))
		return BEUI_FX_GRENADE;
	return BEUI_FX_NONE;
}

/* a weapon row was used on side: its effect shows in the preview (other rows give the model back) */
static void BEP_ShowWeapon(const char* cvar, int side)
{
	bep_wpnKind = side >= 0 ? BEP_WeaponOf(cvar) : BEUI_FX_NONE;
	bep_wpnSide = side;
	bep_xrayShown = qfalse;
}

/* grenade colors work only with BE grenades (cg_altGrenades 2 or 3) */
static qboolean BEP_ColorUnused(const char* cvar)
{
	int alt;

	if (!cvar || BEP_WeaponOf(cvar) != BEUI_FX_GRENADE)
		return qfalse;
	alt = (int)trap_Cvar_VariableValue("cg_altGrenades");
	return (trap_Cvar_VariableValue("be_enabled") == 0.0f || (alt != 2 && alt != 3)) ? qtrue : qfalse;
}

/* a color row is being edited (picker or strip): the preview shows what the color is for -
   frozen / quad / battle suit, a weapon, or the plain model; side: -1 All players */
static void BEP_ShowColorRow(const bepRow_t* row, int side)
{
	bep_fxKind = side >= 0 ? BEP_EffectOf(row->cvar) : BEP_FX_NONE;
	bep_fxSide = side;
	bep_fxPicking = qfalse;
	BEP_ShowWeapon(row->cvar, side);
	/* a frozen color shows the models frozen; any other color turns it off,
	   so quad / battle suit (and plain colors) show */
	bep_previewFrozen = (bep_fxKind == BEP_FX_FROZEN) ? qtrue : qfalse;
}

/* side: tab the row is on, -1 All players */
static void BEP_OpenPicker(const bepRow_t* row, const char* title, int side)
{
	vec4_t color;
	char   text[64];

	if (!BEP_RowColor(row, color, text, sizeof(text)))
	{
		Vector4Set(color, 1.0f, 1.0f, 1.0f, 1.0f);
	}
	BEP_ShowColorRow(row, side);
	bep_fxPicking = bep_fxKind != BEP_FX_NONE ? qtrue : qfalse;
	/* live colors: remember the value to put back on cancel */
	trap_Cvar_VariableStringBuffer(row->cvar, bep_pickOld, sizeof(bep_pickOld));
	bep_pickRow = row;
	bep_pickApplied = qfalse;
	bep_pickFresh = qtrue;

	/* left of the model box, so the model shows the color live */
	UIK_ColorPickerOpenAt(title, color, BEP_PickerDone, (void*)row, BEUI_ModelX() - 8.0f);
	if (row->type == BPR_PART || BEUI_ColorFormat(row->cvar) == BEUI_CLR_OSP)
	{
		UIK_ColorPickerSetPalette(UIK_CLR_OSP);
	}
}

/* --------------------------------------------------------------------- */
/* own models of teammates                                               */
/* --------------------------------------------------------------------- */

/*
Teammates have their own models when cg_teamModelFilter is on or cg_teamModel
has no model in it (empty, /pm, /fb), as in cgame: the row is on in both cases.
The last model is kept, so turning the row off has something to go back to.
*/
#define BEP_FILTER       "cg_teamModelFilter"
#define BEP_FILTER_SAVED "ui_bef_cg_teamModelFilter"   /* as UIK_CvarFlags keeps it */
#define BEP_LAST_MODEL   "ui_teamModelLast"

static qboolean BEP_NoTeamModel(void)
{
	char model[MAX_QPATH];

	trap_Cvar_VariableStringBuffer("cg_teamModel", model, sizeof(model));
	return (!model[0] || model[0] == '/') ? qtrue : qfalse;
}

static qboolean BEP_OwnTeamModels(void)
{
	return (((int)trap_Cvar_VariableValue(BEP_FILTER) & 1) || BEP_NoTeamModel()) ? qtrue : qfalse;
}

static void BEP_RememberTeamModel(void)
{
	char model[MAX_QPATH];

	if (BEP_NoTeamModel())
	{
		return;
	}
	trap_Cvar_VariableStringBuffer("cg_teamModel", model, sizeof(model));
	trap_Cvar_Register(NULL, BEP_LAST_MODEL, "", CVAR_ARCHIVE);
	trap_Cvar_Set(BEP_LAST_MODEL, model);
}

/* a model was chosen for teammates: no own models, the hidden ones are kept for the next time */
void BEUI_TeamModelChosen(void)
{
	int v = (int)trap_Cvar_VariableValue(BEP_FILTER);

	BEP_RememberTeamModel();
	if (v & 1)
	{
		trap_Cvar_Register(NULL, BEP_FILTER_SAVED, "", CVAR_ARCHIVE);
		trap_Cvar_Set(BEP_FILTER_SAVED, v > 1 ? va("%i", v) : "");
		trap_Cvar_Set(BEP_FILTER, "0");
	}
}

/* OWN MODELS button */
static void BEP_TeamOwnModels(void)
{
	int saved = (int)trap_Cvar_VariableValue(BEP_FILTER_SAVED);

	BEP_RememberTeamModel();
	UIK_CvarSet("cg_teamModel", "");
	if (saved > 1 && !((int)trap_Cvar_VariableValue(BEP_FILTER) & 1))
	{
		trap_Cvar_Set(BEP_FILTER, va("%i", saved));
		trap_Cvar_Set(BEP_FILTER_SAVED, "");
	}
}

/* the row was turned off: the last team model, or the picker when there was none */
static void BEP_TeamOwnModelsOff(void)
{
	char model[MAX_QPATH];

	if (!BEP_NoTeamModel())
	{
		return;
	}
	trap_Cvar_VariableStringBuffer(BEP_LAST_MODEL, model, sizeof(model));
	if (model[0])
	{
		UIK_CvarSet("cg_teamModel", model);
		return;
	}
	BEUI_OpenModelPicker("Model of teammates", "cg_teamModel", NULL, "cg_teamModelColors", qfalse);
	BEUI_ModelPickerOutline("cg_teamOutlineColor", "cg_teamOutlineSize", 2);
}

/*
OWN MODELS of teammates / enemies: players keep their models with their own
skins, PM skins (/pm) or fullbright skins (/fb), as cgame takes the model cvar.
*/
#define BEP_OWN_SKIN "ui_bepOwnSkin"   /* the list of the OWN MODELS arrow */

static const char* const bep_ownSkinValues[] = { "0", "1", "2" };
static const char* const bep_ownSkinNames[]  = { "Own skins", "Promode (PM) skins", "Fullbright" };
static const char* const bep_ownSkinSuffix[] = { "", "/pm", "/fb" };

/* skin of own models of the side (index of bep_ownSkinValues), -1 a model is set */
static int BEP_OwnSkin(int side)
{
	char model[MAX_QPATH];

	if (side == BEP_SIDE_YOU || (side == BEP_SIDE_TEAM && !BEP_OwnTeamModels()))
	{
		return -1;
	}
	trap_Cvar_VariableStringBuffer(bep_sides[side].modelCvar, model, sizeof(model));
	if (!Q_stricmp(model, "/pm"))
	{
		return 1;
	}
	if (!Q_stricmp(model, "/fb"))
	{
		return 2;
	}
	return (side == BEP_SIDE_TEAM || !model[0]) ? 0 : -1;
}

static void BEP_SetOwnSkin(int side, int skin)
{
	if (skin < 0 || skin >= (int)ARRAY_LEN(bep_ownSkinSuffix))
	{
		skin = 0;
	}
	if (side == BEP_SIDE_TEAM)
	{
		BEP_TeamOwnModels();
	}
	UIK_CvarSet(bep_sides[side].modelCvar, bep_ownSkinSuffix[skin]);
}

/* --------------------------------------------------------------------- */
/* list rows                                                             */
/* --------------------------------------------------------------------- */

static void BEP_DrawBitsRow(const bepRow_t* row, const uikRect_t* r)
{
	float x;
	float w;
	int   i;

	UIK_Text(r->x + 8.0f, r->y + r->h * 0.5f, row->label, UIK_TEXT_NORMAL, uik_theme.text, UIK_VCENTER);
	x = r->x + r->w * UIK_LABEL_FRAC;
	for (i = 0; i < row->count; i++)
	{
		UIK_CvarChip(row->names[i], row->cvar, 1 << i, x, r->y + (r->h - 14.0f) * 0.5f, &w);
		x += w + 3.0f;
	}
}

/* "Sound model   keel   [Choose]": value from the model picker; right click: the model's own sounds */
static void BEP_DrawSoundRow(const bepRow_t* row, int side, const uikRect_t* r)
{
	char      value[MAX_CVAR_VALUE_STRING];
	uikRect_t b;
	uikId_t   id;
	qboolean  hot;

	trap_Cvar_VariableStringBuffer(row->cvar, value, sizeof(value));
	id = UIK_Id(row->cvar);
	UIK_Hover(id, r);
	hot = UIK_NavItem(id, r) || UIK_IsHot(id);
	if (UIK_NavActivate(id))
	{
		BEUI_OpenModelPicker(va("%s sound set", bep_sides[side].name), row->cvar, NULL, NULL, qtrue);
	}
	if (hot)
	{
		UIK_RoundRect(UIK_RR_ROW, r->x, r->y, r->w, r->h, uik_theme.rowHover, NULL);
	}
	if (hot && UIK_MousePressed(1))
	{
		UIK_CvarSet(row->cvar, "");
	}

	UIK_Text(r->x + 8.0f, r->y + r->h * 0.5f, row->label, UIK_TEXT_NORMAL,
	         UIK_HOT(hot, uik_theme.text), UIK_VCENTER);
	UIK_Text(r->x + r->w * UIK_LABEL_FRAC, r->y + r->h * 0.5f, value[0] ? value : "from model",
	         UIK_TEXT_NORMAL, value[0] ? uik_theme.value : uik_theme.textDim, UIK_VCENTER);

	b.w = 58.0f;
	b.h = r->h - 2.0f;
	b.x = r->x + r->w - b.w - 4.0f;
	b.y = r->y + 1.0f;
	UIK_PushId(row->cvar);
	if (UIK_Button("Choose", &b, UIK_TEXT_SMALL))
	{
		BEUI_OpenModelPicker(va("%s sound set", bep_sides[side].name), row->cvar, NULL, NULL, qtrue);
	}
	UIK_PopId();
}

/* id the widget of the row uses, 0 - it has several */
static uikId_t BEP_RowId(const bepRow_t* row)
{
	uikId_t id;

	switch (row->type)
	{
		case BPR_TEXT:
		case BPR_COMBO:
		case BPR_CHECK:
		case BPR_SOUND:
		case BPR_FLAGS:
			return UIK_Id(row->cvar);
		case BPR_COLOR:
		case BPR_PART:
			return UIK_Id(row->label);
		case BPR_BIT:
			UIK_PushIdInt(row->part);
			id = UIK_Id(row->cvar);
			UIK_PopId();
			return id;
		default:
			return 0;
	}
}

/* keyboard focus of the list: remembered, and given back after another screen */
static void BEP_RowFocus(const bepRow_t* row, int tab, int index)
{
	uikId_t id = BEP_RowId(row);

	if (!id)
	{
		return;
	}
	if (bep_focusRestore && bep_focusRow[tab] == index && bep_scrollWanted[tab] < 0.0f)
	{
		bep_focusRestore = qfalse;
		UIK_NavSetFocus(id);
	}
	if (UIK_NavFocused(id))
	{
		bep_focusRow[tab] = index;
	}
}

#define BEP_EMPTY_NAME "UNDEFINED"

/* a player name with nothing visible: color codes, spaces and control characters only */
static qboolean BEP_NameEmpty(const char* s)
{
	while (*s)
	{
		if (Q_IsColorString(s))
		{
			s += 2;
			continue;
		}
		if (*(const unsigned char*)s > ' ')
		{
			return qfalse;
		}
		s++;
	}
	return qtrue;
}

/* tab: side or BEP_TAB_ALL (its rows are for no side: side -1) */
static void BEP_DrawRow(const bepRow_t* row, int tab, int index)
{
	uikRect_t r;
	int       side = (tab == BEP_TAB_ALL) ? -1 : tab;

	r = UIK_PanelRow(&bep.panels[tab], row->type == BPR_GROUP ? BEP_ROW_GROUP : BEP_ROW_ITEM);
	if (!UIK_PanelRowVisible(&bep.panels[tab], &r))
	{
		return;
	}
	BEP_RowFocus(row, tab, index);

	switch (row->type)
	{
		case BPR_GROUP:
		{
			/* as the group titles of the settings */
			BEUI_DrawGroupTitle(row->label, &r);
			break;
		}

		case BPR_TEXT:
			if (UIK_CvarText(row->label, row->cvar, row->maxLen, row->flags, &r) &&
			    !Q_stricmp(row->cvar, "name"))
			{
				char v[MAX_CVAR_VALUE_STRING];

				/* an empty name gets the player dropped by the server ("Failed filter check") */
				trap_Cvar_VariableStringBuffer("name", v, sizeof(v));
				if (BEP_NameEmpty(v))
				{
					UIK_CvarSet("name", BEP_EMPTY_NAME);
				}
			}
			break;

		case BPR_COMBO:
			if (UIK_CvarCombo(row->label, row->cvar, row->values, row->names, row->count, row->flags, &r))
			{
				if (BEP_WeaponOf(row->cvar) != BEUI_FX_NONE)
				{
					BEP_ShowWeapon(row->cvar, side);
				}
				else if (!Q_stricmp(row->cvar, "cg_freezeShader"))
				{
					/* the models frozen, to show the shader (CLEAR puts them back) */
					bep_previewFrozen = qtrue;
					bep_wpnKind = BEUI_FX_NONE;
					bep_xrayShown = qfalse;
				}
			}
			break;

		case BPR_CHECK:
			UIK_CvarCheckbox(row->label, row->cvar, "0", "1", row->flags, &r);
			break;

		case BPR_BITS:
			BEP_DrawBitsRow(row, &r);
			break;

		case BPR_SOUND:
			BEP_DrawSoundRow(row, side, &r);
			break;

		case BPR_FLAGS:
		{
			qboolean own = BEP_OwnTeamModels();

			if (UIK_CvarFlags(row->label, row->cvar, row->flagSet, row->flags, &r) && own && !Q_stricmp(row->cvar, BEP_FILTER))
			{
				BEP_TeamOwnModelsOff();
			}
			break;
		}

		case BPR_BIT:
			if (UIK_CvarBitSwitch(row->label, row->cvar, row->part, 0, &r)
			        && !Q_stricmp(row->cvar, "cg_playerXray"))
			{
				qboolean draw = (row->part == 1 || row->part == 16) ? qtrue : qfalse;

				if (draw && !((int)trap_Cvar_VariableValue(row->cvar) & row->part))
				{
					/* Draw x-ray turned off: nothing to show */
					if (bep_xraySide == side)
					{
						bep_xrayShown = qfalse;
					}
				}
				else
				{
					/* x-ray in the preview of this side (You: as teammates see you) */
					bep_wpnKind = BEUI_FX_NONE;
					bep_xrayShown = qtrue;
					bep_xraySide = side;
				}
			}
			break;

		case BPR_NONE:
			UIK_Text(r.x + 8.0f, r.y + r.h * 0.5f, row->label, UIK_TEXT_NORMAL, uik_theme.textDim, UIK_VCENTER);
			UIK_Text(r.x + r.w * UIK_LABEL_FRAC, r.y + r.h * 0.5f, row->note ? row->note : "-",
			         UIK_TEXT_NORMAL, uik_theme.textDim, UIK_VCENTER);
			break;

		case BPR_COLOR:
		case BPR_PART:
		{
			vec4_t   color;
			char     text[64];
			qboolean has = BEP_RowColor(row, color, text, sizeof(text));
			uikColorPick_t pick;
			int      click = UIK_ColorRow(row->label, has ? color : NULL, text, 0, &pick, &r);

			if (click == UIK_CLR_PICKED)
			{
				BEP_SetRowColor(row, pick.hex, pick.code);
				BEP_ShowColorRow(row, side);
			}
			else if (click == UIK_CLR_TOUCHED)
			{
				BEP_ShowColorRow(row, side);
			}
			else if (click == UIK_CLR_OPEN)
			{
				BEP_OpenPicker(row, side >= 0 ? va("%s: %s", bep_sides[side].name, row->label) : row->label, side);
			}
			else if (click == UIK_CLR_RESET)
			{
				UIK_CvarReset(row->cvar);
				if (BEP_WeaponOf(row->cvar) != BEUI_FX_NONE)
				{
					BEP_ShowWeapon(row->cvar, side);
				}
			}
			/* red star: this color is not used with the current settings */
			if (BEP_ColorUnused(row->cvar))
			{
				float sx = r.x + 8.0f + UIK_TextWidth(row->label, UIK_TEXT_NORMAL) + 2.0f;

				UIK_Text(sx, r.y + r.h * 0.5f, "*", UIK_TEXT_NORMAL, colorRed, UIK_VCENTER);
			}
			break;
		}
	}

	if (row->cvar)
	{
		UIK_TooltipArea(&r, BEP_ColorUnused(row->cvar)
		                ? va("^1Not colored now: needs cg_altGrenades 2 or 3 (BE).^7\n%s",BEUI_CvarDescription(row->cvar))
		                : BEUI_CvarDescription(row->cvar));
	}
}

/* --------------------------------------------------------------------- */
/* model of the side                                                     */
/* --------------------------------------------------------------------- */

/* own models: your model with the /pm or /fb skin of the side's model cvar, as cgame */
static void BEP_OwnModelSpec(const char* sideCvar, char* out, int outSize)
{
	char  team[MAX_QPATH];
	char* slash;
	char* ownSlash;

	trap_Cvar_VariableStringBuffer("model", out, outSize);
	trap_Cvar_VariableStringBuffer(sideCvar, team, sizeof(team));
	slash = strchr(team, '/');
	if (!slash || (Q_stricmp(slash, "/pm") && Q_stricmp(slash, "/fb")))
	{
		return;
	}
	ownSlash = strchr(out, '/');
	if (ownSlash)
	{
		*ownSlash = 0;
	}
	Q_strcat(out, outSize, slash);
}

static void BEP_DrawModel(int side)
{
	const bepSide_t*  s = &bep_sides[side];
	beuiPreviewSpec_t spec;
	uikRect_t         r;
	char              model[MAX_QPATH];
	char              ownModel[MAX_QPATH];
	int               teamFilter;
	qboolean          own;
	int               mode;
	qboolean          outline;
	uikRect_t         clearRect;
	uikId_t           clearId;
	qboolean          clearShown;

	memset(&spec, 0, sizeof(spec));
	spec.modelCvar = s->modelCvar;
	/* own models of teammates: yours stands for them */
	teamFilter = (side == BEP_SIDE_TEAM) ? (int)trap_Cvar_VariableValue("cg_teamModelFilter") : 0;
	own = (side == BEP_SIDE_TEAM && BEP_OwnTeamModels()) ? qtrue : qfalse;
	if (own || (side == BEP_SIDE_ENEMY && BEP_OwnSkin(side) > 0))
	{
		BEP_OwnModelSpec(s->modelCvar, ownModel, sizeof(ownModel));
		spec.modelName = ownModel;
	}
	spec.colorsCvar = s->colorsCvar;
	/* cg_swapSkins: cgame paints teammates with the enemy colors and back */
	if (side != BEP_SIDE_YOU && trap_Cvar_VariableValue("cg_swapSkins") != 0.0f)
	{
		spec.colorsCvar = bep_sides[side == BEP_SIDE_TEAM ? BEP_SIDE_ENEMY : BEP_SIDE_TEAM].colorsCvar;
	}
	spec.shadow = qtrue;
	spec.shadowColorCvar = (side == BEP_SIDE_ENEMY) ? "cg_enemyAltShadowColor" : NULL;
	spec.frozenColorCvar = s->frozenColorCvar;
	spec.frozen = bep_previewFrozen;
	spec.platform = qtrue;

	/* the effect whose color was picked last on this side, live while picking */
	if (bep_fxKind != BEP_FX_NONE && bep_fxSide == side)
	{
		vec4_t   live;
		qboolean hasLive = qfalse;

		if (bep_fxPicking)
		{
			hasLive = UIK_ColorPickerCurrent(live);
			if (!hasLive)
			{
				bep_fxPicking = qfalse;
			}
		}

		if (bep_fxKind == BEP_FX_FROZEN)
		{
			spec.frozen = qtrue;
			if (hasLive)
			{
				Vector4Copy(live, spec.frozenColor);
				spec.frozenColorSet = qtrue;
			}
		}
		else
		{
			spec.shell = (bep_fxKind == BEP_FX_QUAD) ? BEUI_SHELL_QUAD : BEUI_SHELL_BATTLESUIT;
			if (hasLive)
			{
				Vector4Copy(live, spec.shellColor);
				spec.shellColorSet = qtrue;
			}
			else
			{
				/* as cgame: enemies take the enemy color, else the general one, else stock */
				const char* general = (bep_fxKind == BEP_FX_QUAD) ? "cg_quadDamageColor" : "cg_battleSuitColor";
				const char* enemy = (bep_fxKind == BEP_FX_QUAD) ? "cg_enemyQuadDamageColor" : "cg_enemyBattleSuitColor";

				if (side == BEP_SIDE_ENEMY && BEUI_PreviewColorCvar(enemy, spec.shellColor))
				{
					spec.shellColorSet = qtrue;
				}
				else if (BEUI_PreviewColorCvar(general, spec.shellColor))
				{
					spec.shellColorSet = qtrue;
				}
			}
		}
	}

	/* enemies: hit box as cg_drawHitBox draws it (a BE feature) */
	if (side == BEP_SIDE_ENEMY && trap_Cvar_VariableValue("be_enabled") != 0.0f)
	{
		spec.hitBox = (int)trap_Cvar_VariableValue("cg_drawHitBox");
		spec.hitBoxColorCvar = "cg_hitBoxColor";
	}

	/* x-ray: silhouette as cgame draws it through walls (You: in your team's color) */
	if (bep_xrayShown && bep_xraySide == side)
	{
		int xr = (int)trap_Cvar_VariableValue("cg_playerXray");

		spec.xray = qtrue;
		BEUI_TeamCodeColor(side == BEP_SIDE_ENEMY ? 'E' : 'T', spec.xrayColor);
		spec.xrayModelColors = (xr & 2) ? qtrue : qfalse;
		spec.xrayBrightWeapon = (xr & 4) ? qtrue : qfalse;
	}

	/* frozen bodies have no outline (like the dead) */
	mode = (int)trap_Cvar_VariableValue("cg_drawOutline");
	outline = (s->outlineModeBit && (mode & s->outlineModeBit) && !spec.frozen) ? qtrue : qfalse;
	if (outline)
	{
		spec.outlineColorCvar = s->outlineColorCvar;
		spec.outlineSize = (int)trap_Cvar_VariableValue(s->outlineSizeCvar);
	}

	/* CLEAR: drops the previewed effects (frozen, quad, battle suit); drawn before the
	   model, so its click wins over grabbing the model */
	clearShown = (bep_previewFrozen || bep_fxKind != BEP_FX_NONE || spec.xray
	              || (bep_wpnKind != BEUI_FX_NONE && bep_wpnSide == side)) ? qtrue : qfalse;
	clearRect.x = BEP_MODEL_X + BEP_MODEL_W - 60.0f;   /* under the state label */
	clearRect.y = BEP_MODEL_Y + 16.0f;
	clearRect.w = 54.0f;
	clearRect.h = 18.0f;
	clearId = UIK_Id("fxclear");
	if (clearShown && UIK_ClickNav(clearId, &clearRect))
	{
		bep_previewFrozen = qfalse;
		bep_fxKind = BEP_FX_NONE;
		bep_fxPicking = qfalse;
		bep_wpnKind = BEUI_FX_NONE;
		bep_xrayShown = qfalse;
		spec.xray = qfalse;
		spec.frozen = qfalse;
		spec.shell = BEUI_SHELL_NONE;
		clearShown = qfalse;
		trap_S_StartLocalSound(menu_in_sound, CHAN_LOCAL_SOUND);
	}

	/* a weapon row in use: its effect in first person instead of the model */
	if (bep_wpnKind != BEUI_FX_NONE && bep_wpnSide == side)
	{
		vec4_t live;

		/* the color being picked, straight from the picker (as quad / battle suit) */
		if (bep_pickRow && BEP_WeaponOf(bep_pickRow->cvar) != BEUI_FX_NONE && UIK_ColorPickerCurrent(live))
		{
			BEUI_FxPreviewLive(bep_pickRow->cvar, bep_pickRow->type == BPR_PART ? bep_pickRow->part : -1, live);
		}
		else
		{
			BEUI_FxPreviewLive(NULL, 0, NULL);
		}
		BEUI_FxPreviewSet(bep_wpnKind, side);
		BEUI_FxPreviewDraw(BEP_MODEL_X, BEP_MODEL_Y, BEP_MODEL_W, BEP_MODEL_H);
	}
	else
	{
		BEUI_FxPreviewSet(BEUI_FX_NONE, side);
		BEUI_PreviewDraw(&bep.previews[side], &spec, BEP_MODEL_X, BEP_MODEL_Y, BEP_MODEL_W, BEP_MODEL_H);
	}

	/* drawn at the end of the screen (BEP_DrawClear), over everything */
	bep_clearShown = clearShown;
	bep_clearRect = clearRect;
	bep_clearId = clearId;
	if (0)
	{
		qboolean hot = UIK_IsHotNav(clearId) || UIK_IsActive(clearId);

		UIK_RoundRect(UIK_RR_BUTTON, clearRect.x, clearRect.y, clearRect.w, clearRect.h,
		              UIK_FADE(hot, uik_theme.buttonBg, uik_theme.buttonHotBg), UIK_HOT(hot, uik_theme.accent));
		UIK_Text(clearRect.x + clearRect.w * 0.5f, clearRect.y + clearRect.h * 0.5f, "CLEAR", UIK_TEXT_NORMAL,
		         UIK_HOT(hot, uik_theme.text), UIK_ALIGN_CENTER | UIK_VCENTER);
		UIK_TooltipArea(&clearRect, "Preview: back to the model, without the frozen, quad, battle suit, x-ray or weapon look (settings stay).");
	}

	/* model name; empty team/enemy model = players keep their own */
	trap_Cvar_VariableStringBuffer(s->modelCvar, model, sizeof(model));
	{
		static const char* const skins[] = { "", ", PM skins", ", fullbright" };
		int skin = BEP_OwnSkin(side);

		UIK_Text(BEP_MODEL_X + 6.0f, BEP_MODEL_Y + 6.0f,
		         skin >= 0 ? va("own models%s%s", teamFilter > 1 ? ", filtered" : "", skins[skin]) : model,
		         UIK_TEXT_SMALL, uik_theme.text, UIK_VCENTER);
	}
	/* state shown by the preview */
	{
		static const char* const weapons[] = { "", "Lightning gun", "Railgun", "Plasma gun", "Grenades" };
		qboolean    wpn = (bep_wpnKind != BEUI_FX_NONE && bep_wpnSide == side) ? qtrue : qfalse;
		int         xr = (int)trap_Cvar_VariableValue("cg_playerXray");
		qboolean    xrOn = (side == BEP_SIDE_ENEMY) ? (xr & 16) != 0 : (side == BEP_SIDE_TEAM) ? (xr & 1) != 0 : qtrue;
		const char* state = wpn ? weapons[bep_wpnKind] :
		                    spec.xray ? (xrOn ? "X-ray" : "X-ray (off)") :
		                    spec.frozen ? "Frozen" :
		                    spec.shell == BEUI_SHELL_QUAD ? "Quad Damage" :
		                    spec.shell == BEUI_SHELL_BATTLESUIT ? "Battle Suit" : "Alive";

		UIK_Text(BEP_MODEL_X + BEP_MODEL_W - 6.0f, BEP_MODEL_Y + 6.0f, state, UIK_TEXT_SMALL,
		         UIK_HOT(wpn || spec.frozen || spec.shell || (spec.xray && xrOn), uik_theme.textDim), UIK_ALIGN_RIGHT | UIK_VCENTER);
	}

	/* model buttons under the preview, as BACK */
	r.y = BEP_BUTTONS_Y;
	r.h = 20.0f;
	r.x = BEP_MODEL_X;
	if (side == BEP_SIDE_YOU)
	{
		r.w = BEP_MODEL_W;
		if (UIK_Button("CHOOSE MODEL", &r, UIK_TEXT_NORMAL))
		{
			BEUI_OpenModelPicker("Your model", "model", "headmodel", s->colorsCvar, qfalse);
		}
		return;
	}

	r.w = 160.0f;
	if (UIK_Button(side == BEP_SIDE_TEAM ? "CHOOSE TEAM MODEL" : "CHOOSE ENEMY MODEL", &r, UIK_TEXT_NORMAL))
	{
		BEUI_OpenModelPicker(side == BEP_SIDE_TEAM ? "Model of teammates" : "Model of enemies",
		                     s->modelCvar, s->headCvar, s->colorsCvar, qfalse);
		BEUI_ModelPickerOutline(s->outlineColorCvar, s->outlineSizeCvar, s->outlineModeBit);
		return;
	}
	r.x += r.w + 6.0f;
	r.w = BEP_MODEL_X + BEP_MODEL_W - r.x;
	{
		int skin;

		trap_Cvar_Register(NULL, BEP_OWN_SKIN, "", 0);
		switch (UIK_SplitButton("OWN MODELS", BEP_OWN_SKIN, bep_ownSkinValues, bep_ownSkinNames,
		                        ARRAY_LEN(bep_ownSkinValues), &r, UIK_TEXT_NORMAL))
		{
		case 1:
			BEP_SetOwnSkin(side, 0);
			break;
		case 2:
			BEP_SetOwnSkin(side, (int)trap_Cvar_VariableValue(BEP_OWN_SKIN));
			break;
		default:
			/* the list shows what is on now */
			if (!UIK_DropdownActive())
			{
				skin = BEP_OwnSkin(side);
				trap_Cvar_Set(BEP_OWN_SKIN, skin >= 0 ? bep_ownSkinValues[skin] : "");
			}
			break;
		}
	}
}

/* --------------------------------------------------------------------- */
/* screen                                                                */
/* --------------------------------------------------------------------- */

static void BEP_LoadPos(void)
{
	char        buf[MAX_CVAR_VALUE_STRING];
	char*       p;
	const char* token;
	int         i;

	BEUI_PosLoad(BEP_STATE_CVAR, BEP_POS_CVAR, buf, sizeof(buf));
	p = buf;
	token = COM_ParseExt(&p, qfalse);
	if (!token[0])
	{
		return;
	}
	bep_tab = atoi(token);
	bep_side = atoi(COM_ParseExt(&p, qfalse));
	for (i = 0; i < BEP_TABS; i++)
	{
		bep_scrollWanted[i] = (float)atoi(COM_ParseExt(&p, qfalse));
	}
	for (i = 0; i < BEP_TABS; i++)
	{
		token = COM_ParseExt(&p, qfalse);
		bep_focusRow[i] = token[0] ? atoi(token) : -1;
	}
}

static void BEP_SavePos(void)
{
	float       scroll[BEP_TABS];
	const char* pos;
	int         i;

	for (i = 0; i < BEP_TABS; i++)
	{
		/* a tab not opened yet still waits for its place */
		scroll[i] = bep_scrollWanted[i] >= 0.0f ? bep_scrollWanted[i] : bep.panels[i].target;
	}
	pos = va("%d %d %d %d %d %d %d %d %d %d", bep_tab, bep_side,
	         (int)scroll[0], (int)scroll[1], (int)scroll[2], (int)scroll[3],
	         bep_focusRow[0], bep_focusRow[1], bep_focusRow[2], bep_focusRow[3]);
	BEUI_PosSave(BEP_STATE_CVAR, BEP_POS_CVAR, pos, pos);
}

void BEUI_PlayerSavePos(void)
{
	if (bep_posLoaded)
	{
		BEP_SavePos();
	}
}

/* a tab was pressed: to the beginning of its list */
static void BEP_ResetPos(int tab, qboolean smooth)
{
	bep_scrollWanted[tab] = -1.0f;
	bep_focusRow[tab] = -1;
	bep_focusRestore = qfalse;
	bep.panels[tab].target = 0.0f;
	if (!smooth)
	{
		bep.panels[tab].scroll = 0.0f;
	}
}

static void BEP_Init(void)
{
	uikPanel_t old[BEP_TABS];
	int        i;

	memcpy(old, bep.panels, sizeof(old));
	memset(&bep, 0, sizeof(bep));
	for (i = 0; i < BEP_SIDES; i++)
	{
		BEUI_PreviewReset(&bep.previews[i]);
	}
	for (i = 0; i < BEP_TABS; i++)
	{
		bep.panels[i].scroll = bep.panels[i].target = old[i].target;
		bep.panels[i].contentH = old[i].contentH;
	}
	if (!bep_posLoaded)
	{
		bep_posLoaded = qtrue;
		for (i = 0; i < BEP_TABS; i++)
		{
			bep_scrollWanted[i] = -1.0f;
		}
		BEP_LoadPos();
	}
	if (bep_tab < 0 || bep_tab >= BEP_TABS)
	{
		bep_tab = BEP_SIDE_YOU;
	}
	if (bep_side < 0 || bep_side >= BEP_SIDES)
	{
		bep_side = BEP_SIDE_YOU;
	}
	if (bep_tab != BEP_TAB_ALL)
	{
		bep_side = bep_tab;
	}
	bep_focusRestore = qtrue;
	bep_lastDraw = uis.realtime;
	BEP_RememberTeamModel();
}

static void BEP_Shutdown(void)
{
	BEP_SavePos();
}

/* tabs right of the title, up to the right edge of the list */
static void BEP_DrawTabs(void)
{
	uikRect_t r;
	uikId_t   tabId;
	int       shown;
	int       i;

	r.x = BEP_X + UIK_TextWidth("PLAYER", UIK_TEXT_TITLE) + 16.0f;
	r.w = BEP_X + BEP_LIST_W - r.x;
	if (r.w > BEP_TABS_W)
	{
		r.w = BEP_TABS_W;
	}
	r.h = 16.0f;
	r.y = BEP_TITLE_Y - r.h * 0.5f;

	shown = 0;
	for (i = 0; i < BEP_TABS; i++)
	{
		if (bep_tabOrder[i] == bep_tab)
		{
			shown = i;
		}
	}
	if (UIK_Segmented("side", bep_tabNames, BEP_TABS, &shown, &r))
	{
		bep_tab = bep_tabOrder[shown];
		if (bep_tab != BEP_TAB_ALL)
		{
			bep_side = bep_tab;
		}
		BEP_ResetPos(bep_tab, qfalse);
		return;
	}
	/* a press on the current tab goes to the beginning of its list */
	UIK_PushId("side");
	tabId = UIK_Id(bep_tabNames[shown]);
	UIK_PopId();
	if ((UIK_IsActive(tabId) && UIK_MousePressed(0)) || UIK_NavActivate(tabId))
	{
		BEP_ResetPos(bep_tab, qtrue);
		trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
	}
}

/* tip right of BACK: the stars as the list draws them (yellow - latched, red - unused color) */
static void BEP_DrawFooterTip(float x, float y)
{
	static const struct
	{
		const char* text;
		int         color;   /* 0 dim, 1 warning, 2 red */
	} parts[] =
	{
		{ "Right click: default.   ", 0 },
		{ "*", 1 },
		{ " after vid_restart   ", 0 },
		{ "*", 2 },
		{ " color not used now", 0 },
	};
	float x0 = x;
	float w = 0.0f;
	qboolean twoLines;
	int i;

	for (i = 0; i < (int)ARRAY_LEN(parts); i++)
	{
		w += UIK_TextWidth(parts[i].text, UIK_TEXT_SMALL);
	}
	/* narrow screen (4:3): the stars go to a second line, not under the model buttons */
	twoLines = (x + w > BEP_MODEL_X - 12.0f) ? qtrue : qfalse;

	for (i = 0; i < (int)ARRAY_LEN(parts); i++)
	{
		const float* color = parts[i].color == 1 ? uik_theme.warning : parts[i].color == 2 ? colorRed : uik_theme.textDim;
		float        ly = y;

		if (twoLines)
		{
			ly = (i == 0) ? y - 5.0f : y + 5.0f;
			if (i == 1)
			{
				x = x0;
			}
		}
		UIK_Text(x, ly, parts[i].text, UIK_TEXT_SMALL, color, UIK_VCENTER);
		x += UIK_TextWidth(parts[i].text, UIK_TEXT_SMALL);
	}
}

static void BEP_Draw(void)
{
	const bepRow_t* rows;
	int             numRows;
	uikRect_t       r;
	int             i;

	if (BEUI_PosSaveDue(&bep_lastSave))
	{
		BEP_SavePos();
	}

	/* frames were missed: back from the model picker, which cleared the focus */
	if (uis.realtime - bep_lastDraw > uis.frametime)
	{
		bep_focusRestore = qtrue;
	}
	bep_lastDraw = uis.realtime;

	BEP_LivePick();

	UIK_Text(BEP_X, BEP_TITLE_Y, "PLAYER", UIK_TEXT_TITLE, uik_theme.title, UIK_SHADOW | UIK_VCENTER);
	BEUI_DrawVersion();
	BEP_DrawTabs();

	if (bep_tab == BEP_TAB_ALL)
	{
		rows = bep_rowsAll;
		numRows = ARRAY_LEN(bep_rowsAll);
	}
	else
	{
		rows = bep_sides[bep_tab].rows;
		numRows = bep_sides[bep_tab].numRows;
	}

	/* settings of the tab */
	UIK_RoundRect(UIK_RR_PANEL, BEP_X - 4.0f, BEP_LIST_Y - 4.0f, BEP_LIST_W + 8.0f, BEP_LIST_H + 8.0f, uik_theme.panelBg, NULL);
	UIK_BeginPanel(&bep.panels[bep_tab], va("side%d", bep_tab), BEP_X, BEP_LIST_Y, BEP_LIST_W, BEP_LIST_H);
	UIK_PushIdInt(bep_tab);
	for (i = 0; i < numRows; i++)
	{
		UIK_PushIdInt(i);
		BEP_DrawRow(&rows[i], bep_tab, i);
		UIK_PopId();
	}
	UIK_PopId();
	UIK_EndPanel(&bep.panels[bep_tab]);
	/* the place from before the UI was restarted: the height of the list is known now */
	if (bep_scrollWanted[bep_tab] >= 0.0f)
	{
		bep.panels[bep_tab].scroll = bep.panels[bep_tab].target = bep_scrollWanted[bep_tab];
		bep_scrollWanted[bep_tab] = -1.0f;
	}
	else
	{
		/* one frame is enough to give the focus back; the mouse ends it */
		bep_focusRestore = qfalse;
		if (!UIK_NavActive())
		{
			bep_focusRow[bep_tab] = -1;
		}
	}

	/* model: of the side (All players: the side opened last) */
	bep_clearShown = qfalse;
	BEP_DrawModel(bep_side);

	/* back */
	r.x = BEP_X - 4.0f;
	r.y = 448.0f;
	r.w = 80.0f;
	r.h = 20.0f;
	if (UIK_Button("BACK", &r, UIK_TEXT_LARGE))
	{
		UIK_PopScreen();
		return;
	}
	BEP_DrawFooterTip(r.x + r.w + 12.0f, r.y + r.h * 0.5f);
	/* CLEAR on top of everything (model, floor, wall) */
	if (bep_clearShown)
	{
		const uikRect_t* c = &bep_clearRect;
		qboolean hot = UIK_IsHotNav(bep_clearId) || UIK_IsActive(bep_clearId);

		UIK_RoundRect(UIK_RR_BUTTON, c->x, c->y, c->w, c->h,
		              UIK_FADE(hot, uik_theme.buttonBg, uik_theme.buttonHotBg), UIK_HOT(hot, uik_theme.accent));
		UIK_Text(c->x + c->w * 0.5f, c->y + c->h * 0.5f, "CLEAR", UIK_TEXT_NORMAL,
		         UIK_HOT(hot, uik_theme.text), UIK_ALIGN_CENTER | UIK_VCENTER | UIK_SHADOW);
		UIK_TooltipArea(c, "Preview: back to the model, without the frozen, quad, battle suit, x-ray or weapon look (settings stay).");
	}
}

static const uikScreen_t beui_playerScreen =
{
	"player",
	BEP_Init,
	BEP_Draw,
	BEP_Shutdown,
	NULL,
	UIK_SCR_FULLSCREEN
};

void BEUI_OpenPlayer(void)
{
	UIK_PushScreen(&beui_playerScreen, qfalse);
}
