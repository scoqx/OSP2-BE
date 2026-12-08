/*
===========================================================================
beui_createserver.c - create server, all on one screen

  CREATE SERVER
  [search] [All maps]  Game mode [ FFA v ]   Maps |  levelshot, name, mode
  maps                                            |  settings of the mode (scrolls)
  (levelshot tiles)                               |
                                                  |  bots     [ADD BOT] [RANDOM]
  [BACK]                         [DEFAULTS]             [START]

Click a map to choose it, double click / Enter starts. Ctrl+F or '/': search.
Right click on a setting: the standard value of the mode.

The controls write shadow cvars (ui_cs_<cvar>), the game cvars are set on
START only: nothing changes on a server that is running now. START sets every
cvar of the tables below, so nothing is left from the mode played before
(clan arena weapons in FFA and so on).

Mode values are the ones OSP itself uses (osp_modeSettings of its
g_osp_config.c). mode_start is not used: OSP would restart the map and put its
own values over the ones chosen here.

Kept between openings: be_createServer "<mode> <players> <pure> <map>",
be_createServer0..6 - settings of the mode that differ from its standard
("<id>=<value> ..."), be_createServerBots "<key>,<skill>,<team>;...".
===========================================================================
*/

#include "../beui_local.h"

#define BCS_GRID_X       BEUI_X0()
#define BCS_GRID_W       (BEUI_ModelX() - 20.0f - BCS_GRID_X)
#define BCS_HEAD_Y       36.0f     /* game mode, maps header */
#define BCS_HEAD_ROW     20.0f
#define BCS_WIDE         480.0f    /* grid this wide: search, game mode and maps count in one row */
#define BCS_SEARCH_W     110.0f
#define BCS_TOP          (BCS_GRID_W >= BCS_WIDE ? 60.0f : 60.0f + BCS_HEAD_ROW)
#define BCS_RIGHT_TOP    40.0f
#define BCS_BOTTOM       432.0f
#define BCS_TILE_W       96.0f     /* at least */
#define BCS_TILE_TEXT_H  16.0f
#define BCS_SHOT_H       78.0f
#define BCS_SHOT_W       104.0f
#define BCS_ROWS_H       190.0f
#define BCS_ROW_H        19.0f
#define BCS_GROUP_H      20.0f
#define BCS_BOT_H        18.0f
#define BCS_MAX_MAPS     1536
#define BCS_SHOTS_FRAME  2         /* levelshots loaded per frame */
#define BCS_DELAY_FIRST  1000      /* addbot delays */
#define BCS_DELAY_STEP   1500

/* --------------------------------------------------------------------- */
/* modes                                                                 */
/* --------------------------------------------------------------------- */

#define BCS_FFA      0
#define BCS_1V1      1
#define BCS_TDM      2
#define BCS_CTF      3
#define BCS_CA       4
#define BCS_FREEZE   5
#define BCS_VANILLA  6
#define BCS_MODES    7

#define M(mode)      (1 << (mode))
#define M_ALL        ((1 << BCS_MODES) - 1)
#define M_FREEZE     (M(BCS_FREEZE) | M(BCS_VANILLA))
#define M_TEAMS      (M(BCS_TDM) | M(BCS_CTF) | M(BCS_CA) | M_FREEZE)

/* map types of .arena files */
#define BCS_MAP_FFA      1
#define BCS_MAP_TOURNEY  2
#define BCS_MAP_TEAM     4
#define BCS_MAP_CTF      8

typedef struct
{
	const char* name;
	int         gametype;
	int         ospMode;     /* index in OSP's mode list */
	int         mapTypes;
} bcsMode_t;

static const bcsMode_t bcs_modes[BCS_MODES] =
{
	{ "Free For All", GT_FFA,        0, BCS_MAP_FFA },
	{ "Tournament 1v1", GT_TOURNAMENT, 1, BCS_MAP_TOURNEY },
	{ "Team Deathmatch", GT_TEAM,       3, BCS_MAP_TEAM | BCS_MAP_FFA },
	{ "Capture The Flag", GT_CTF,        4, BCS_MAP_CTF },
	{ "Clan Arena", GT_CA,         5, BCS_MAP_TEAM | BCS_MAP_FFA },
	{ "Freeze Tag", GT_TEAM,       6, BCS_MAP_TEAM | BCS_MAP_FFA },
	{ "Freeze Tag Vanilla", GT_TEAM,      7, BCS_MAP_TEAM | BCS_MAP_FFA },
};

static const char* bcs_modeNames[BCS_MODES];
/* map chosen when there is none (first start, RESET); missing - the first one of the list */
static const char* const bcs_defaultMaps[BCS_MODES] = { "q3dm17", "q3tourney2", "q3dm6", "q3ctf4", "q3dm6", "q3dm6", "q3dm6" };
#define BCS_HOSTNAME_DEF "noname"   /* engine default of sv_hostname */
static const char* const bcs_modeNumbers[BCS_MODES] = { "0", "1", "2", "3", "4", "5", "6" };

/* values of a mode that differ from the general default */
typedef struct
{
	int         modes;
	const char* cvar;
	const char* value;
} bcsModeValue_t;

static const bcsModeValue_t bcs_modeValues[] =
{
	{ M(BCS_FFA),                                 "fraglimit", "30" },
	{ M(BCS_1V1) | M(BCS_TDM) | M(BCS_CTF) | M_FREEZE, "fraglimit", "0" },
	{ M(BCS_CA),                                  "fraglimit", "7" },
	{ M(BCS_CTF),                                 "capturelimit", "0" },
	{ M(BCS_CA),                                  "roundlimit", "7" },
	{ M(BCS_FFA) | M(BCS_TDM) | M(BCS_CTF) | M_FREEZE, "timelimit", "20" },
	{ M(BCS_1V1),                                 "timelimit", "15" },
	{ M(BCS_CTF) | M(BCS_CA) | M(BCS_VANILLA),    "g_friendlyFire", "0" },
	{ M(BCS_1V1),                                 "g_forcerespawn", "10" },
	{ M_FREEZE,                                   "g_forcerespawn", "1" },
	{ M(BCS_TDM),                                 "g_weaponrespawn", "30" },
	{ M(BCS_FREEZE),                              "g_weaponrespawn", "10" },
	{ M(BCS_1V1) | M(BCS_TDM) | M_FREEZE,         "item_disable", "4" },
	{ M(BCS_CA),                                  "item_disable", "1023" },
	{ M(BCS_FFA),                                 "powerup_disable", "64" },
	{ M(BCS_1V1) | M(BCS_CA),                     "powerup_disable", "255" },
	{ M(BCS_CTF),                                 "powerup_disable", "16" },
	{ M(BCS_VANILLA),                             "match_dropitems", "1" },
	{ M(BCS_CA),                                  "dmflags", "8" },
	{ M(BCS_CA),                                  "start_armor", "200" },
	/* not on the screen */
	{ M(BCS_CA),                                  "weapon_deaddrop", "0" },
	{ M(BCS_FFA),                                 "match_latejoin", "1" },
	{ M(BCS_FREEZE),                              "server_freezetag", "1" },
	{ M(BCS_VANILLA),                             "server_freezetag", "2" },
	{ M(BCS_FREEZE),                              "freezetag_respawn", "7.0" },
	/* start weapons */
	{ M(BCS_TDM) | M_FREEZE,                      "start_bullets", "50" },
	{ M(BCS_CA),                                  "start_bullets", "25" },
	{ M(BCS_CA),                                  "start_shells", "20" },
	{ M(BCS_CA),                                  "start_rockets", "80" },
	{ M(BCS_CA),                                  "start_grenades", "15" },
	{ M(BCS_CA),                                  "start_lightning", "150" },
	{ M(BCS_CA),                                  "start_slugs", "15" },
	{ M(BCS_CA),                                  "start_cells", "100" },
	{ M(BCS_CA),                                  "weapon_have", "127" },
	{ M(BCS_CA),                                  "weapon_start", "8" },
};

/* set on START, not on the screen: general defaults */
static const bcsModeValue_t bcs_hidden[] =
{
	{ 0, "match_latejoin", "0" },
	{ 0, "server_freezetag", "0" },
	{ 0, "freezetag_respawn", "8.0" },
	{ 0, "weapon_deaddrop", "1" },
	{ 0, "team_armordamage", "0" },
};

/* --------------------------------------------------------------------- */
/* settings                                                              */
/* --------------------------------------------------------------------- */

typedef enum
{
	BCR_GROUP,
	BCR_SLIDER,
	BCR_CHECK,
	BCR_FLAGS,
	BCR_WEAPON,     /* one weapon: bcs_handValues */
	BCR_HOSTNAME
} bcsRowType_t;

#define BCS_COMMON  0x01   /* the same in all modes */
#define BCS_VQ3     0x02   /* promode has its own: hidden with it */
#define BCS_NOINSTA 0x04   /* instagib has its own: hidden with it */

typedef struct
{
	bcsRowType_t        type;
	const char*         label;
	const char*         id;        /* in the saved string */
	const char*         cvar;
	const char*         shadow;
	const char*         def;       /* general default */
	int                 modes;     /* shown in */
	int                 flags;     /* BCS_* */
	float               min;
	float               max;
	float               step;
	const char*         offValue;  /* BCR_CHECK */
	const char*         onValue;
	const uikFlagSet_t* set;       /* BCR_FLAGS */
	const char*         tip;
	int                 weapon;    /* ammo: shown when this weapon is given */
} bcsRow_t;

#define BC_GRP(l, m)                          { BCR_GROUP, l, NULL, NULL, NULL, NULL, m, 0, 0, 0, 0, NULL, NULL, NULL, NULL }
#define BC_SLD(l, id, c, d, m, f, mn, mx, st, t) { BCR_SLIDER, l, id, c, "ui_cs_" c, d, m, f, mn, mx, st, NULL, NULL, NULL, t }
#define BC_CHK(l, id, c, d, m, f, t)          { BCR_CHECK, l, id, c, "ui_cs_" c, d, m, f, 0, 0, 0, "0", "1", NULL, t }
#define BC_CHKV(l, id, c, d, off, on, m, f, t) { BCR_CHECK, l, id, c, "ui_cs_" c, d, m, f, 0, 0, 0, off, on, NULL, t }
#define BC_FLG(l, id, c, d, m, f, s, t)       { BCR_FLAGS, l, id, c, "ui_cs_" c, d, m, f, 0, 0, 0, NULL, NULL, s, t }
#define BC_WPN(l, id, c, d, m, f, t)          { BCR_WEAPON, l, id, c, "ui_cs_" c, d, m, f, 0, 0, 0, NULL, NULL, NULL, t }
#define BC_AMMO(l, id, c, d, w)               { BCR_SLIDER, l, id, c, "ui_cs_" c, d, M_ALL, BCS_NOINSTA, 0, 200, 5, NULL, NULL, NULL, "Ammo of a spawning player.", w }
#define BC_HOST(l, t)                         { BCR_HOSTNAME, l, NULL, NULL, NULL, NULL, M_ALL, 0, 0, 0, 0, NULL, NULL, NULL, t }

/* bits as in OSP_ItemAllowed */
static const uikFlag_t bcs_itemFlags[] =
{
	{ 1, "Armor", 0 },
	{ 2, "Health", 0 },
	{ 8, "Machinegun", 0 },
	{ 16, "Shotgun", 0 },
	{ 32, "Grenade launcher", 0 },
	{ 64, "Rocket launcher", 0 },
	{ 128, "Lightning gun", 0 },
	{ 512, "Railgun", 0 },
	{ 256, "Plasma gun", 0 },
	{ 4, "BFG", 0 },
};
static const uikFlagSet_t bcs_itemSet = { bcs_itemFlags, ARRAY_LEN(bcs_itemFlags), 0, 0, 0, 4, 0, 0 };

static const uikFlag_t bcs_powerupFlags[] =
{
	{ 1, "Quad", 0 },
	{ 2, "Battle suit", 0 },
	{ 4, "Haste", 0 },
	{ 8, "Regeneration", 0 },
	{ 16, "Invisibility", 0 },
	{ 32, "Flight", 0 },
	{ 64, "Teleporter", 0 },
	{ 128, "Medkit", 0 },
};
static const uikFlagSet_t bcs_powerupSet = { bcs_powerupFlags, ARRAY_LEN(bcs_powerupFlags), 0, 0, 0, 255, 0, 0 };

/* weapon_have / weapon_start bits, OSP_SetSpawnWeapons; the gauntlet (256) is always there */
static const uikFlag_t bcs_weaponFlags[] =
{
	{ 1, "Machinegun", 0 },
	{ 2, "Shotgun", 0 },
	{ 4, "Grenade launcher", 0 },
	{ 8, "Rocket launcher", 0 },
	{ 16, "Lightning gun", 0 },
	{ 32, "Railgun", 0 },
	{ 64, "Plasma gun", 0 },
	{ 128, "BFG", 0 },
};
static const uikFlagSet_t bcs_weaponSet = { bcs_weaponFlags, ARRAY_LEN(bcs_weaponFlags), 0, 0, 255, 1, 0, 0 };

static const char* const bcs_handValues[] = { "256", "1", "2", "4", "8", "16", "32", "64", "128" };
static const char* const bcs_handNames[]  = { "Gauntlet", "Machinegun", "Shotgun", "Grenade launcher", "Rocket launcher",
                                              "Lightning gun", "Railgun", "Plasma gun", "BFG"
                                            };

/* ammo a weapon chosen by the player gets when its standard is none, bits as above */
typedef struct
{
	int         weapon;
	const char* shadow;
	const char* ammo;
} bcsAmmo_t;

static const bcsAmmo_t bcs_ammo[] =
{
	{ 1, "ui_cs_start_bullets", "100" },
	{ 2, "ui_cs_start_shells", "10" },
	{ 4, "ui_cs_start_grenades", "10" },
	{ 8, "ui_cs_start_rockets", "10" },
	{ 16, "ui_cs_start_lightning", "100" },
	{ 32, "ui_cs_start_slugs", "10" },
	{ 64, "ui_cs_start_cells", "50" },
	{ 128, "ui_cs_start_bfg", "20" },
};

#define M_ITEMS  (M_ALL & ~M(BCS_CA))

static const bcsRow_t bcs_rows[] =
{
	BC_GRP("Match", M_ALL),
	BC_SLD("Frag limit", "fl", "fraglimit", "20", M_ALL & ~(M(BCS_CTF) | M(BCS_CA)), 0, 0, 200, 5, "The match ends at this score. 0 - no limit."),
	BC_SLD("Capture limit", "cl", "capturelimit", "8", M(BCS_CTF), 0, 0, 50, 1, "The match ends after this many captures. 0 - no limit."),
	BC_SLD("Round limit", "rl", "roundlimit", "5", M(BCS_CA), 0, 1, 50, 1, "Rounds a team needs to win."),
	BC_SLD("Time limit", "tl", "timelimit", "0", M_ALL, 0, 0, 60, 1, "Minutes. 0 - no limit."),
	BC_CHK("Friendly fire", "ff", "g_friendlyFire", "1", M_TEAMS, 0, "Teammates can hurt each other."),
	BC_SLD("Max players", "mc", "sv_maxclients", "8", M_ALL, BCS_COMMON, 2, 32, 1, "Slots for players and bots, you included."),
	BC_HOST("Server name", "Name other players see in the server browser."),
	BC_CHK("Pure", "pu", "sv_pure", "1", M_ALL, BCS_COMMON, "Players can use only the game files the server has."),

	BC_GRP("Gameplay", M_ALL),
	BC_CHK("Instagib", "ig", "match_instagib", "0", M_ITEMS, 0, "Railgun only, one hit kills, no items on the map."),
	BC_CHK("Promode (CPM)", "pm", "server_promode", "0", M_ALL, 0, "CPM movement and weapons. Respawn times are the ones of CPM."),
	BC_CHKV("Accurate physics", "pa", "pmove_accurate", "2", "2", "0", M_ALL, 0, "Movement feels like 125 FPS at any frame rate (pmove_accurate 2). Off - vanilla, depends on FPS."),
	BC_CHK("Overbounce", "ob", "g_overbounce", "1", M_ALL, 0, "Landing on a slope or an edge can bounce you up (vanilla). Off - no overbounces (g_overbounce 0)."),
	BC_SLD("Weapon respawn", "wr", "g_weaponrespawn", "5", M_ITEMS, BCS_VQ3, 1, 60, 1, "Seconds until a taken weapon is back."),
	BC_SLD("Force respawn", "fr", "g_forcerespawn", "20", M_ITEMS, BCS_VQ3, 0, 60, 1, "Seconds until a dead player respawns by himself. 0 - never."),
	BC_SLD("Start health", "sh", "start_health", "125", M_ALL, 0, 5, 300, 5, "Health of a spawning player."),
	BC_SLD("Start armor", "sa", "start_armor", "0", M_ALL, 0, 0, 200, 5, "Armor of a spawning player."),
	BC_SLD("Gravity", "gr", "g_gravity", "800", M_ALL, 0, 100, 1500, 50, "800 - normal."),
	BC_SLD("Speed", "sp", "g_speed", "320", M_ALL, 0, 100, 800, 10, "Running speed of the players. 320 - normal."),
	BC_SLD("Knockback", "kb", "g_knockback", "1000", M_ALL, 0, 0, 3000, 100, "How far hits throw the players. 1000 - normal."),
	BC_SLD("Quad factor", "qf", "g_quadfactor", "3", M_ITEMS & ~M(BCS_1V1), 0, 1, 10, 1, "Quad Damage multiplies damage by this."),
	BC_CHKV("Falling damage", "fd", "dmflags", "0", "8", "0", M_ALL, 0, "Falling from a height hurts."),
	BC_CHK("Self damage", "sd", "match_hurtself", "1", M_ALL, 0, "Your own rockets and grenades hurt you."),
	BC_CHK("Grappling hook", "hk", "hook_enable", "0", M_ALL, 0, "Players have the grappling hook."),
	BC_CHK("Drop items", "di", "match_dropitems", "0", M_ITEMS, 0, "Players can drop weapons and ammo (/drop)."),
	BC_FLG("Disabled items", "it", "item_disable", "0", M_ITEMS, 0, &bcs_itemSet, "These items do not appear on the map."),
	BC_FLG("Disabled powerups", "pd", "powerup_disable", "0", M_ITEMS, 0, &bcs_powerupSet, "These powerups and holdables do not appear on the map."),

	{ BCR_GROUP, "Start weapons", NULL, NULL, NULL, NULL, M_ALL, BCS_NOINSTA, 0, 0, 0, NULL, NULL, NULL, NULL },
	BC_FLG("Weapons", "wh", "weapon_have", "257", M_ALL, BCS_NOINSTA, &bcs_weaponSet, "Weapons of a spawning player. Off: only the gauntlet and the weapon in hands."),
	BC_WPN("In hands", "ws", "weapon_start", "1", M_ALL, BCS_NOINSTA, "Weapon a player spawns with in his hands, he always has it."),
	BC_AMMO("Machinegun ammo", "a1", "start_bullets", "100", 1),
	BC_AMMO("Shotgun ammo", "a2", "start_shells", "0", 2),
	BC_AMMO("Grenades", "a3", "start_grenades", "0", 4),
	BC_AMMO("Rockets", "a4", "start_rockets", "0", 8),
	BC_AMMO("Lightning ammo", "a5", "start_lightning", "0", 16),
	BC_AMMO("Railgun ammo", "a6", "start_slugs", "0", 32),
	BC_AMMO("Plasma ammo", "a7", "start_cells", "0", 64),
	BC_AMMO("BFG ammo", "a8", "start_bfg", "0", 128),
};

/* --------------------------------------------------------------------- */

typedef struct
{
	char      name[32];
	int       types;       /* BCS_MAP_*, 0 - unknown (shown in all modes) */
	int       arena;       /* index of its arena info, -1 none */
	qhandle_t shot;
	qboolean  shotDone;
} bcsMap_t;

typedef struct
{
	bcsMap_t       maps[BCS_MAX_MAPS];
	int            numMaps;
	int            shown[BCS_MAX_MAPS];
	int            numShown;
	int            selected;        /* in maps[], -1 none */
	char           search[32];
	char           appliedSearch[32];
	qboolean       scrollToSelected;
	int            mode;
	char           hostname[64];
	qhandle_t      unknownMap;
	int            startTime;       /* START pressed, 0 - not yet */
	beuiBotPicks_t picks;
	int            weapons;         /* given weapons on the last frame, BCS_WeaponAmmo */
	uikPanel_t     gridPanel;
	uikPanel_t     rowsPanel;
	uikPanel_t     botsPanel;
} beuiCreateServer_t;

static beuiCreateServer_t bcs;
static qboolean           bcs_allMaps;   /* kept in be_createServer */
static int                bcs_lastSave;
static void               BCS_ResetAllAnswer(qboolean yes);
static int                bcs_shotsLeft;
static qboolean           bcs_listOpen;  /* a dropdown was open on the last frame: its Enter is not START */
/* Skirmish tab of SOLO (beui_solo.c): the same screen inside it, no title,
   no server name and no pure (a game for one, nobody else joins) */
static qboolean           bcs_solo;

static qboolean BCS_Teams(void)
{
	return bcs_modes[bcs.mode].gametype >= GT_TEAM ? qtrue : qfalse;
}

/* --------------------------------------------------------------------- */
/* values                                                                */
/* --------------------------------------------------------------------- */

static qboolean BCS_Promode(void)
{
	return trap_Cvar_VariableValue("ui_cs_server_promode") != 0.0f ? qtrue : qfalse;
}

static qboolean BCS_Instagib(void)
{
	return (bcs.mode != BCS_CA && trap_Cvar_VariableValue("ui_cs_match_instagib") != 0.0f) ? qtrue : qfalse;
}

/* weapons of a spawning player, bits of weapon_have */
static int BCS_Weapons(void)
{
	return (int)trap_Cvar_VariableValue("ui_cs_weapon_have") | (int)trap_Cvar_VariableValue("ui_cs_weapon_start");
}

/* a weapon just chosen comes with ammo */
static void BCS_WeaponAmmo(void)
{
	int weapons = BCS_Weapons();
	int added = weapons & ~bcs.weapons;
	int i;

	bcs.weapons = weapons;
	for (i = 0; added && i < ARRAY_LEN(bcs_ammo); i++)
	{
		if ((added & bcs_ammo[i].weapon) && trap_Cvar_VariableValue(bcs_ammo[i].shadow) == 0.0f)
		{
			trap_Cvar_Set(bcs_ammo[i].shadow, bcs_ammo[i].ammo);
		}
	}
}

/* standard value of cvar in the mode; def: the general default */
static const char* BCS_ModeValue(const char* cvar, const char* def, int mode)
{
	int i;

	for (i = 0; i < ARRAY_LEN(bcs_modeValues); i++)
	{
		if ((bcs_modeValues[i].modes & M(mode)) && !Q_stricmp(bcs_modeValues[i].cvar, cvar))
		{
			return bcs_modeValues[i].value;
		}
	}
	return def;
}

static const char* BCS_RowDefault(const bcsRow_t* row, qboolean promode)
{
	/* promode: 100 health, as OSP itself registers it */
	if (promode && !Q_stricmp(row->cvar, "start_health"))
	{
		return "100";
	}
	return BCS_ModeValue(row->cvar, row->def, bcs.mode);
}

/* "20" and "20.0" are the same */
static qboolean BCS_IsDefault(const bcsRow_t* row)
{
	return trap_Cvar_VariableValue(row->shadow) == (float)atof(BCS_RowDefault(row, BCS_Promode())) ? qtrue : qfalse;
}

static qboolean BCS_RowShown(const bcsRow_t* row)
{
	if (!(row->modes & M(bcs.mode)))
	{
		return qfalse;
	}
	if (bcs_solo && (row->type == BCR_HOSTNAME || (row->cvar && !Q_stricmp(row->cvar, "sv_pure"))))
	{
		return qfalse;
	}
	if (row->weapon && !(BCS_Weapons() & row->weapon))
	{
		return qfalse;
	}
	if ((row->flags & BCS_NOINSTA) && BCS_Instagib())
	{
		return qfalse;
	}
	return ((row->flags & BCS_VQ3) && BCS_Promode()) ? qfalse : qtrue;
}

static void BCS_SetDefaults(void)
{
	int i;

	for (i = 0; i < ARRAY_LEN(bcs_rows); i++)
	{
		if (bcs_rows[i].shadow && !(bcs_rows[i].flags & BCS_COMMON))
		{
			trap_Cvar_Set(bcs_rows[i].shadow, BCS_RowDefault(&bcs_rows[i], qfalse));
		}
	}
	bcs.weapons = BCS_Weapons();
}

/* rows of the mode shown with the dot, not the common ones (DEFAULTS leaves them) */
static int BCS_ChangedRows(void)
{
	int i;
	int n = 0;

	for (i = 0; i < ARRAY_LEN(bcs_rows); i++)
	{
		const bcsRow_t* row = &bcs_rows[i];

		if (row->shadow && !(row->flags & BCS_COMMON) && BCS_RowShown(row) && !BCS_IsDefault(row))
		{
			n++;
		}
	}
	return n;
}

/* --------------------------------------------------------------------- */
/* saved values                                                          */
/* --------------------------------------------------------------------- */

static void BCS_StoreSet(const char* name, const char* value)
{
	trap_Cvar_Register(NULL, name, "", CVAR_ARCHIVE);
	trap_Cvar_Set(name, value);
	BEUI_OverridesStore(name, value);   /* autoexec.cfg may clear the cvars */
}

static const bcsRow_t* BCS_RowById(const char* id)
{
	int i;

	for (i = 0; i < ARRAY_LEN(bcs_rows); i++)
	{
		if (bcs_rows[i].id && !(bcs_rows[i].flags & BCS_COMMON) && !Q_stricmp(bcs_rows[i].id, id))
		{
			return &bcs_rows[i];
		}
	}
	return NULL;
}

/* settings of the mode: differences from its standard */
static void BCS_SaveMode(void)
{
	char name[32];
	char buf[MAX_CVAR_VALUE_STRING];
	char value[32];
	int  i;

	buf[0] = 0;
	for (i = 0; i < ARRAY_LEN(bcs_rows); i++)
	{
		const bcsRow_t* row = &bcs_rows[i];

		if (!row->shadow || (row->flags & BCS_COMMON) || BCS_IsDefault(row))
		{
			continue;
		}
		trap_Cvar_VariableStringBuffer(row->shadow, value, sizeof(value));
		if (strlen(buf) + strlen(value) + 5 < sizeof(buf))
		{
			Q_strcat(buf, sizeof(buf), va("%s=%s ", row->id, value));
		}
	}
	Com_sprintf(name, sizeof(name), "be_createServer%d", bcs.mode);
	BCS_StoreSet(name, buf);
}

static void BCS_LoadMode(void)
{
	char            name[32];
	char            buf[MAX_CVAR_VALUE_STRING];
	char            token[40];
	const bcsRow_t* row;
	char*           eq;
	const char*     p;
	int             n;

	BCS_SetDefaults();
	Com_sprintf(name, sizeof(name), "be_createServer%d", bcs.mode);
	BEUI_StoreGet(name, buf, sizeof(buf));

	p = buf;
	if (strstr(buf, "pm=1"))
	{
		/* the standard health depends on it */
		trap_Cvar_Set("ui_cs_server_promode", "1");
		row = BCS_RowById("sh");
		if (row)
		{
			trap_Cvar_Set(row->shadow, BCS_RowDefault(row, qtrue));
		}
	}
	while (*p)
	{
		while (*p == ' ')
		{
			p++;
		}
		n = 0;
		while (*p && *p != ' ')
		{
			if (n < (int)sizeof(token) - 1)
			{
				token[n++] = *p;
			}
			p++;
		}
		token[n] = 0;
		eq = strchr(token, '=');
		if (!eq)
		{
			continue;
		}
		*eq = 0;
		row = BCS_RowById(token);
		if (row)
		{
			/* numbers only */
			trap_Cvar_Set(row->shadow, va("%i", atoi(eq + 1)));
		}
	}
	bcs.weapons = BCS_Weapons();
}

static void BCS_SaveBots(void)
{
	char buf[MAX_CVAR_VALUE_STRING];
	int  i;

	buf[0] = 0;
	for (i = 0; i < bcs.picks.count; i++)
	{
		const beuiBotPick_t* k = &bcs.picks.bots[i];
		const char*          s = va("%s,%d,%d;", k->key, k->skill, k->team);

		if (strlen(buf) + strlen(s) >= sizeof(buf))
		{
			break;
		}
		Q_strcat(buf, sizeof(buf), s);
	}
	BCS_StoreSet("be_createServerBots", buf);
}

static void BCS_LoadBots(void)
{
	char           buf[MAX_CVAR_VALUE_STRING];
	char*          s;
	char*          next;
	char*          c1;
	char*          c2;
	beuiBotPick_t* k;

	BEUI_BotListLoad();
	bcs.picks.count = 0;
	BEUI_StoreGet("be_createServerBots", buf, sizeof(buf));
	for (s = buf; s && *s && bcs.picks.count < BEUI_MAX_BOTPICKS; s = next)
	{
		next = strchr(s, ';');
		if (next)
		{
			*next++ = 0;
		}
		c1 = strchr(s, ',');
		c2 = c1 ? strchr(c1 + 1, ',') : NULL;
		if (!c2)
		{
			continue;
		}
		*c1 = 0;
		k = &bcs.picks.bots[bcs.picks.count];
		Q_strncpyz(k->key, s, sizeof(k->key));
		k->skill = (int)Com_Clamp(1, 5, atoi(c1 + 1));
		k->team = (int)Com_Clamp(0, 2, atoi(c2 + 1));
		if (BEUI_BotPickFill(k))
		{
			bcs.picks.count++;
		}
	}
}

static int BCS_MaxPlayers(void)
{
	return (int)Com_Clamp(2, 32, trap_Cvar_VariableValue("ui_cs_sv_maxclients"));
}

static void BCS_Save(void)
{
	BCS_SaveMode();
	BCS_SaveBots();
	/* "mode players pure map allMaps hostname": map "-" none, the hostname to the end
	   (spaces in it); no quotes, beconfigs/menu.cfg turns them into '. The older ones
	   end with the map */
	BCS_StoreSet("be_createServer", va("%d %d %d %s %d %s", bcs.mode, BCS_MaxPlayers(),
	                                   trap_Cvar_VariableValue("ui_cs_sv_pure") != 0.0f ? 1 : 0,
	                                   bcs.selected >= 0 ? bcs.maps[bcs.selected].name : "-", bcs_allMaps ? 1 : 0,
	                                   bcs.hostname));
}

/* --------------------------------------------------------------------- */
/* maps                                                                  */
/* --------------------------------------------------------------------- */

static int QDECL BCS_CompareMaps(const void* a, const void* b)
{
	return Q_stricmp(((const bcsMap_t*)a)->name, ((const bcsMap_t*)b)->name);
}

/* place of a map among the first num ones (sorted), -1 none */
static int BCS_FindMap(const char* name, int num)
{
	int lo = 0;
	int hi = num - 1;

	while (lo <= hi)
	{
		int mid = (lo + hi) / 2;
		int cmp = Q_stricmp(name, bcs.maps[mid].name);

		if (!cmp)
		{
			return mid;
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
	return -1;
}

static bcsMap_t* BCS_AddMap(const char* name)
{
	bcsMap_t* m;

	if (!name[0] || strlen(name) >= sizeof(bcs.maps[0].name) || bcs.numMaps >= BCS_MAX_MAPS)
	{
		return NULL;
	}
	m = &bcs.maps[bcs.numMaps++];
	Q_strncpyz(m->name, name, sizeof(m->name));
	m->types = 0;
	m->arena = -1;
	return m;
}

static int BCS_ArenaTypes(const char* type)
{
	int types = 0;

	/* no type: an ffa map */
	if (!type[0] || strstr(type, "ffa"))
	{
		types |= BCS_MAP_FFA;
	}
	if (strstr(type, "tourney"))
	{
		types |= BCS_MAP_TOURNEY;
	}
	if (strstr(type, "team"))
	{
		types |= BCS_MAP_TEAM;
	}
	if (strstr(type, "ctf"))
	{
		types |= BCS_MAP_CTF;
	}
	return types;
}

/* removes the equal neighbours of the sorted list */
static void BCS_Unique(void)
{
	int i;
	int n = 0;

	for (i = 0; i < bcs.numMaps; i++)
	{
		if (n && !Q_stricmp(bcs.maps[n - 1].name, bcs.maps[i].name))
		{
			continue;
		}
		if (n != i)
		{
			bcs.maps[n] = bcs.maps[i];
		}
		n++;
	}
	bcs.numMaps = n;
}

/* bsp files of maps/, with the types of the .arena files */
static void BCS_LoadMaps(void)
{
	static char     list[32768];
	uiClientState_t cs;
	char            name[MAX_QPATH];
	char*           s;
	const char*     info;
	const char*     map;
	qboolean        addArenas;
	int             numFiles;
	int             numBsp;
	int             n;
	int             i;
	int             m;
	int             len;

	bcs.numMaps = 0;
	numFiles = trap_FS_GetFileList("maps", ".bsp", list, sizeof(list));
	s = list;
	for (i = 0; i < numFiles; i++, s += len + 1)
	{
		len = (int)strlen(s);
		COM_StripExtension(s, name, sizeof(name));
		BCS_AddMap(name);
	}

	/* on a server only its own files may be listed, or the list was cut: maps of the
	   .arena files are added too; otherwise an arena without a map cannot be started */
	trap_GetClientState(&cs);
	addArenas = (!numFiles || cs.connState >= CA_CONNECTED || s - list > (int)sizeof(list) - 2 * MAX_QPATH) ? qtrue : qfalse;
	n = UI_GetNumArenas();
	if (addArenas)
	{
		for (i = 0; i < n; i++)
		{
			info = UI_GetArenaInfoByIndex(i);
			if (info)
			{
				BCS_AddMap(Info_ValueForKey(info, "map"));
			}
		}
	}
	if (bcs.numMaps > 1)
	{
		qsort(bcs.maps, bcs.numMaps, sizeof(bcs.maps[0]), BCS_CompareMaps);
	}
	BCS_Unique();

	numBsp = bcs.numMaps;
	for (i = 0; i < n; i++)
	{
		info = UI_GetArenaInfoByIndex(i);
		if (!info)
		{
			continue;
		}
		map = Info_ValueForKey(info, "map");
		m = BCS_FindMap(map, numBsp);
		if (m >= 0)
		{
			bcs.maps[m].types |= BCS_ArenaTypes(Info_ValueForKey(info, "type"));
			bcs.maps[m].arena = i;
		}
	}
}

static void BCS_FillShown(void)
{
	qboolean selShown = qfalse;
	int      i;

	bcs.numShown = 0;
	for (i = 0; i < bcs.numMaps; i++)
	{
		const bcsMap_t* m = &bcs.maps[i];

		if (!bcs_allMaps && m->types && !(m->types & bcs_modes[bcs.mode].mapTypes))
		{
			continue;
		}
		if (bcs.search[0] && !Q_stristr(m->name, bcs.search))
		{
			continue;
		}
		if (i == bcs.selected)
		{
			selShown = qtrue;
		}
		bcs.shown[bcs.numShown++] = i;
	}
	if (!selShown)
	{
		bcs.selected = bcs.numShown ? bcs.shown[0] : -1;
	}
	bcs.scrollToSelected = qtrue;
	Q_strncpyz(bcs.appliedSearch, bcs.search, sizeof(bcs.appliedSearch));
}

/* levelshot; now: do not wait for its turn (a few are loaded per frame) */
static qhandle_t BCS_Shot(int map, qboolean now)
{
	bcsMap_t* m = &bcs.maps[map];

	if (!m->shotDone && (now || bcs_shotsLeft > 0))
	{
		bcs_shotsLeft--;
		m->shotDone = qtrue;
		m->shot = trap_R_RegisterShaderNoMip(va("levelshots/%s", m->name));
	}
	return m->shot ? m->shot : bcs.unknownMap;
}

/* --------------------------------------------------------------------- */
/* start                                                                 */
/* --------------------------------------------------------------------- */

static void BCS_SetCvar(const char* cvar, const char* value)
{
	/* through the console: a trap would write latched cvars (sv_maxclients, sv_pure,
	   g_gametype) of a running server at once */
	trap_Cmd_ExecuteText(EXEC_APPEND, va("set %s \"%s\"\n", cvar, value));
}

static void BCS_Start(void)
{
	char value[MAX_CVAR_VALUE_STRING];
	char host[64];
	int  bots;
	int  red = 0;
	int  blue = 0;
	int  i;
	int  n;

	if (bcs.selected < 0 || (bcs.startTime && uis.realtime - bcs.startTime < 3000))
	{
		return;
	}
	bcs.startTime = uis.realtime;
	BCS_Save();
	trap_S_StartLocalSound(menu_in_sound, CHAN_LOCAL_SOUND);

	/* quotes and ; would end the name; SOLO has no name field and keeps the one there is */
	if (!bcs_solo)
	{
		n = 0;
		for (i = 0; bcs.hostname[i] && n < (int)sizeof(host) - 1; i++)
		{
			if (bcs.hostname[i] != '"' && bcs.hostname[i] != ';' && bcs.hostname[i] != '\\')
			{
				host[n++] = bcs.hostname[i];
			}
		}
		host[n] = 0;
		trap_Cvar_Set("sv_hostname", host[0] ? host : "noname");
	}

	BCS_SetCvar("g_gametype", va("%d", bcs_modes[bcs.mode].gametype));
	BCS_SetCvar("mode_start", "-1");
	BCS_SetCvar("z_m_default", "-1");
	BCS_SetCvar("z_m_current", va("%d", bcs_modes[bcs.mode].ospMode));

	for (i = 0; i < ARRAY_LEN(bcs_hidden); i++)
	{
		BCS_SetCvar(bcs_hidden[i].cvar, BCS_ModeValue(bcs_hidden[i].cvar, bcs_hidden[i].value, bcs.mode));
	}
	for (i = 0; i < ARRAY_LEN(bcs_rows); i++)
	{
		const bcsRow_t* row = &bcs_rows[i];

		if (!row->shadow)
		{
			continue;
		}
		/* not shown: the standard of the mode */
		if (BCS_RowShown(row))
		{
			trap_Cvar_VariableStringBuffer(row->shadow, value, sizeof(value));
		}
		else
		{
			Q_strncpyz(value, BCS_RowDefault(row, BCS_Promode()), sizeof(value));
		}
		BCS_SetCvar(row->cvar, value);
		if (!Q_stricmp(row->cvar, "g_weaponrespawn"))
		{
			/* team deathmatch has its own cvar */
			BCS_SetCvar("g_weaponteamrespawn", value);
		}
	}

	bots = bcs.picks.count;
	if (bots > BCS_MaxPlayers() - 1)
	{
		bots = BCS_MaxPlayers() - 1;
	}
	if (bots > 0)
	{
		BCS_SetCvar("bot_enable", "1");
	}

	trap_Cmd_ExecuteText(EXEC_APPEND, va("map %s\n",bcs.maps[bcs.selected].name));
	if (bots <= 0)
	{
		return;
	}

	/* auto teams: the game does not count bots that join later, so even them out here */
	for (i = 0; i < bots; i++)
	{
		red += bcs.picks.bots[i].team == 1 ? 1 : 0;
		blue += bcs.picks.bots[i].team == 2 ? 1 : 0;
	}
	trap_Cmd_ExecuteText(EXEC_APPEND, "wait 3\n");
	for (i = 0; i < bots; i++)
	{
		const beuiBotPick_t* k = &bcs.picks.bots[i];
		const char*          team = "free";

		if (BCS_Teams())
		{
			if (k->team)
			{
				team = k->team == 2 ? "blue" : "red";
			}
			else if (blue < red)
			{
				team = "blue";
				blue++;
			}
			else
			{
				team = "red";
				red++;
			}
		}
		trap_Cmd_ExecuteText(EXEC_APPEND, va("addbot \"%s\" %i %s %i\n", k->key, k->skill, team,
		                                     BCS_DELAY_FIRST + i * BCS_DELAY_STEP));
	}
}

/* --------------------------------------------------------------------- */
/* drawing                                                               */
/* --------------------------------------------------------------------- */

static void BCS_DrawGrid(void)
{
	uikRect_t row;
	uikRect_t tile;
	uikId_t   id;
	float     tileW;
	float     tileH;
	int       cols;
	int       i;
	qboolean  start = qfalse;

	UIK_RoundRect(UIK_RR_PANEL, BCS_GRID_X - 4.0f, BCS_TOP - 4.0f, BCS_GRID_W + 8.0f, BCS_BOTTOM - BCS_TOP + 8.0f,
	              uik_theme.panelBg, NULL);
	if (!bcs.numShown)
	{
		UIK_Text(BCS_GRID_X + BCS_GRID_W * 0.5f, BCS_TOP + 60.0f,
		         bcs.search[0] ? "No maps matching your search" : "No maps for this mode",
		         UIK_TEXT_NORMAL, uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
	}

	cols = (int)((BCS_GRID_W - UIK_SCROLLBAR_SPACE - 2.0f) / BCS_TILE_W);
	if (cols < 1)
	{
		cols = 1;
	}
	tileW = (BCS_GRID_W - UIK_SCROLLBAR_SPACE - 2.0f) / cols;
	tileH = (float)(int)((tileW - 8.0f) * 0.75f + BCS_TILE_TEXT_H + 5.0f);

	UIK_BeginPanel(&bcs.gridPanel, "maps", BCS_GRID_X, BCS_TOP, BCS_GRID_W, BCS_BOTTOM - BCS_TOP);
	UIK_PushId("maps");
	memset(&row, 0, sizeof(row));
	for (i = 0; i < bcs.numShown; i++)
	{
		int      map = bcs.shown[i];
		qboolean sel = (map == bcs.selected) ? qtrue : qfalse;
		qboolean hot;

		if (i % cols == 0)
		{
			row = UIK_PanelRow(&bcs.gridPanel, tileH);
		}
		if (sel && bcs.scrollToSelected)
		{
			float y = (i / cols) * tileH - (BCS_BOTTOM - BCS_TOP) * 0.35f;

			bcs.gridPanel.target = y > 0.0f ? y : 0.0f;
		}
		tile.x = row.x + (i % cols) * tileW;
		tile.y = row.y;
		tile.w = tileW - 2.0f;
		tile.h = tileH - 2.0f;
		if (!UIK_PanelRowVisible(&bcs.gridPanel, &tile))
		{
			continue;
		}

		UIK_PushIdInt(map);
		id = UIK_Id("tile");
		if (UIK_ClickNav(id, &tile))
		{
			bcs.selected = map;
			sel = qtrue;
			if (UIK_NavActivate(id) || UIK_LastClickDouble())
			{
				start = qtrue;
			}
			else
			{
				trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
			}
		}
		else if (UIK_NavFocused(id) && !sel)
		{
			/* the tile the keyboard moves to is selected */
			bcs.selected = map;
			sel = qtrue;
		}
		if (sel)
		{
			UIK_NavSelected(id);
		}
		hot = UIK_IsHotNav(id);

		UIK_RoundRect(UIK_RR_LIST, tile.x, tile.y, tile.w, tile.h,
		              UIK_FADE(hot, uik_theme.fieldBg, uik_theme.rowHover), NULL);
		UIK_Image(BCS_Shot(map, qfalse), tile.x + 3.0f, tile.y + 3.0f, tile.w - 6.0f, (tile.w - 6.0f) * 0.75f, NULL);
		if (sel || hot)
		{
			UIK_RoundRect(UIK_RR_LIST, tile.x, tile.y, tile.w, tile.h, NULL, uik_theme.highlight);
		}
		if (UIK_NavFocused(id))
		{
			/* keyboard focus: a second frame inside */
			UIK_RoundRect(UIK_RR_LIST, tile.x + 2.0f, tile.y + 2.0f, tile.w - 4.0f, tile.h - 4.0f, NULL, uik_theme.highlight);
		}
		UIK_PushClip(tile.x + 1.0f, tile.y, tile.w - 2.0f, tile.h);
		UIK_Text(tile.x + tile.w * 0.5f, tile.y + tile.h - 8.0f, bcs.maps[map].name, UIK_TEXT_SMALL,
		         UIK_HOT(sel || hot, uik_theme.text), UIK_ALIGN_CENTER | UIK_VCENTER | UIK_MATCH);
		UIK_PopClip();
		UIK_PopId();
	}
	UIK_PopId();
	UIK_EndPanel(&bcs.gridPanel);

	/* the height of the content is known from the second frame on */
	if (bcs.gridPanel.contentH > 0.0f)
	{
		bcs.scrollToSelected = qfalse;
	}
	if (start)
	{
		BCS_Start();
	}
}

static void BCS_DrawMap(float x, float y, float w)
{
	const bcsMap_t* m;
	const char*     info;
	float           tx = x + BCS_SHOT_W + 10.0f;

	UIK_RoundRect(UIK_RR_PANEL, x - 4.0f, y - 4.0f, w + 8.0f, BCS_SHOT_H + 8.0f, uik_theme.panelBg, NULL);
	if (bcs.selected < 0)
	{
		UIK_Text(x + w * 0.5f, y + BCS_SHOT_H * 0.5f, "Select a map", UIK_TEXT_NORMAL, uik_theme.textDim,
		         UIK_ALIGN_CENTER | UIK_VCENTER);
		return;
	}
	m = &bcs.maps[bcs.selected];
	UIK_Image(BCS_Shot(bcs.selected, qtrue), x, y, BCS_SHOT_W, BCS_SHOT_H, NULL);
	UIK_DrawFrame(x, y, BCS_SHOT_W, BCS_SHOT_H, 1.0f, uik_theme.panelBorder);

	UIK_PushClip(tx, y, x + w - tx, BCS_SHOT_H);
	UIK_Text(tx, y + 12.0f, m->name, UIK_TEXT_LARGE, uik_theme.title, UIK_VCENTER | UIK_SHADOW);
	info = m->arena >= 0 ? UI_GetArenaInfoByIndex(m->arena) : NULL;
	if (info)
	{
		UIK_Text(tx, y + 28.0f, Info_ValueForKey(info, "longname"), UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	}
	UIK_Text(tx, y + BCS_SHOT_H - 10.0f, bcs_modes[bcs.mode].name, UIK_TEXT_NORMAL, uik_theme.value, UIK_VCENTER);
	UIK_PopClip();
}

static void BCS_DrawRow(const bcsRow_t* row)
{
	uikRect_t r;
	uikRect_t f;
	qboolean  reset = qfalse;
	qboolean  wasPromode = qfalse;

	r = UIK_PanelRow(&bcs.rowsPanel, row->type == BCR_GROUP ? BCS_GROUP_H : BCS_ROW_H);
	if (!UIK_PanelRowVisible(&bcs.rowsPanel, &r))
	{
		return;
	}
	if (row->type == BCR_GROUP)
	{
		BEUI_DrawGroupTitle(row->label, &r);
		return;
	}
	if (row->type == BCR_HOSTNAME)
	{
		/* not bound to a cvar: what is typed counts at once, without Enter */
		UIK_Text(r.x + 8.0f, r.y + r.h * 0.5f, row->label, UIK_TEXT_NORMAL, uik_theme.text, UIK_VCENTER);
		f.x = r.x + r.w * UIK_LABEL_FRAC;
		f.y = r.y + 1.0f;
		f.w = r.x + r.w - f.x - 4.0f;
		f.h = r.h - 2.0f;
		UIK_TextField("hostname", bcs.hostname, sizeof(bcs.hostname), &f, BCS_HOSTNAME_DEF);
		UIK_TooltipArea(&r, row->tip);
		if (bcs.hostname[0] && strcmp(bcs.hostname, BCS_HOSTNAME_DEF) &&
		        UIK_ChangedDot(f.x - UIK_DOT_GAP, r.y, r.h, BCS_HOSTNAME_DEF))
		{
			Q_strncpyz(bcs.hostname, BCS_HOSTNAME_DEF, sizeof(bcs.hostname));
		}
		return;
	}

	/* right click: the standard of the mode (the widgets know only the cvar reset value) */
	if (UIK_MousePressed(1) && UIK_PointInClip(UIK_MouseX(), UIK_MouseY()) && UIK_Hover(UIK_Id(row->shadow), &r))
	{
		reset = qtrue;
	}

	switch (row->type)
	{
		case BCR_SLIDER:
			UIK_CvarSlider(row->label, row->shadow, row->min, row->max, row->step, UIK_CVF_INT, &r, NULL);
			break;
		case BCR_CHECK:
			wasPromode = BCS_Promode();
			UIK_CvarCheckbox(row->label, row->shadow, row->offValue, row->onValue, 0, &r);
			break;
		case BCR_FLAGS:
			UIK_CvarFlags(row->label, row->shadow, row->set, 0, &r);
			break;
		case BCR_WEAPON:
			UIK_CvarCombo(row->label, row->shadow, bcs_handValues, bcs_handNames, ARRAY_LEN(bcs_handValues), 0, &r);
			break;
		default:
			break;
	}
	/* not the standard of the mode: the dot of the settings, right click on it or on the row resets */
	if (!BCS_IsDefault(row) &&
	        UIK_ChangedDot(r.x + r.w * UIK_LABEL_FRAC - UIK_DOT_GAP, r.y, r.h, BCS_RowDefault(row, BCS_Promode())))
	{
		reset = qtrue;
	}
	if (reset)
	{
		trap_Cvar_Set(row->shadow, row->flags & BCS_COMMON ? row->def : BCS_RowDefault(row, BCS_Promode()));
		trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
	}

	/* promode switched: the standard health follows, unless the player chose his own */
	if (!Q_stricmp(row->cvar, "server_promode") && wasPromode != BCS_Promode())
	{
		const bcsRow_t* health = BCS_RowById("sh");

		if (health && trap_Cvar_VariableValue(health->shadow) == (float)atof(BCS_RowDefault(health, wasPromode)))
		{
			trap_Cvar_Set(health->shadow, BCS_RowDefault(health, BCS_Promode()));
		}
	}

	UIK_TooltipArea(&r, row->tip);
}

static void BCS_DrawRows(float x, float y, float w)
{
	int i;

	UIK_RoundRect(UIK_RR_PANEL, x - 4.0f, y - 4.0f, w + 8.0f, BCS_ROWS_H + 8.0f, uik_theme.panelBg, NULL);
	UIK_BeginPanel(&bcs.rowsPanel, "rows", x, y, w, BCS_ROWS_H);
	UIK_PushIdInt(bcs.mode);
	for (i = 0; i < ARRAY_LEN(bcs_rows); i++)
	{
		if (BCS_RowShown(&bcs_rows[i]))
		{
			BCS_DrawRow(&bcs_rows[i]);
		}
	}
	UIK_PopId();
	UIK_EndPanel(&bcs.rowsPanel);
}

static void BCS_DrawCross(float cx, float cy, const float* color)
{
	int k;

	for (k = -3; k <= 3; k++)
	{
		UIK_FillRect(cx + k - 0.5f, cy + k - 0.5f, 1.0f, 1.0f, color);
		UIK_FillRect(cx + k - 0.5f, cy - k - 0.5f, 1.0f, 1.0f, color);
	}
}

/* returns qtrue when another screen was opened */
static qboolean BCS_DrawBots(float x, float y, float w)
{
	static const char* const teamNames[] = { "auto", "red", "blue" };
	uikRect_t r;
	uikRect_t b;
	uikId_t   id;
	qboolean  teams = BCS_Teams();
	qboolean  over;
	int       removed = -1;
	int       i;

	bcs.picks.max = BCS_MaxPlayers() - 1;
	if (bcs.picks.max > BEUI_MAX_BOTPICKS)
	{
		bcs.picks.max = BEUI_MAX_BOTPICKS;
	}
	bcs.picks.teams = teams;
	over = bcs.picks.count > bcs.picks.max ? qtrue : qfalse;

	UIK_RoundRect(UIK_RR_PANEL, x - 4.0f, y - 4.0f, w + 8.0f, BCS_BOTTOM - y + 8.0f, uik_theme.panelBg, NULL);
	UIK_Text(x + 2.0f, y + 9.0f, va("Bots %d/%d", bcs.picks.count, bcs.picks.max), UIK_TEXT_MEDIUM,
	         over ? uik_theme.warning : uik_theme.title, UIK_VCENTER);
	if (over)
	{
		b.x = x;
		b.y = y;
		b.w = 70.0f;
		b.h = 18.0f;
		UIK_TooltipArea(&b, "More bots than free slots: the last ones are not added. Raise Max players.");
	}

	b.h = 16.0f;
	b.y = y + 1.0f;
	b.w = 60.0f;
	b.x = x + w - b.w;
	if (UIK_Button("RANDOM", &b, UIK_TEXT_SMALL))
	{
		BEUI_BotPickRandom(&bcs.picks);
	}
	UIK_TooltipArea(&b, "Adds a bot that is not in the list yet.");
	b.x -= b.w + 4.0f;
	if (UIK_Button("ADD BOT", &b, UIK_TEXT_SMALL))
	{
		BEUI_OpenBotPicker(&bcs.picks);
		return qtrue;
	}
	UIK_TooltipArea(&b, "Choose bots, their skill and team.");
	y += 22.0f;

	if (!bcs.picks.count)
	{
		UIK_Text(x + w * 0.5f, y + 14.0f, "No bots", UIK_TEXT_SMALL, uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
		return qfalse;
	}

	UIK_BeginPanel(&bcs.botsPanel, "botlist", x, y, w, BCS_BOTTOM - y);
	UIK_PushId("botlist");
	for (i = 0; i < bcs.picks.count; i++)
	{
		beuiBotPick_t* k = &bcs.picks.bots[i];
		uikRect_t      c;
		const float*   nameColor = uik_theme.text;
		vec4_t         teamText;
		vec4_t         teamBg;
		float          cy;
		float          right;

		r = UIK_PanelRow(&bcs.botsPanel, BCS_BOT_H);
		if (!UIK_PanelRowVisible(&bcs.botsPanel, &r))
		{
			continue;
		}
		r.h -= 1.0f;
		cy = r.y + r.h * 0.5f;

		if (teams && k->team)
		{
			BEUI_TeamColors(k->team, teamText, teamBg);
			UIK_RoundRect(UIK_RR_ROW, r.x, r.y, r.w, r.h, teamBg, NULL);
			nameColor = teamText;
		}
		else
		{
			UIK_RoundRect(UIK_RR_ROW, r.x, r.y, r.w, r.h, uik_theme.fieldBg, NULL);
		}
		if (i >= bcs.picks.max)
		{
			nameColor = uik_theme.textDim;
		}

		UIK_PushIdInt(i);
		/* remove */
		c.w = 18.0f;
		c.h = r.h;
		c.x = r.x + r.w - c.w;
		c.y = r.y;
		id = UIK_Id("remove");
		if (UIK_ClickNav(id, &c))
		{
			removed = i;
			trap_S_StartLocalSound(menu_out_sound, CHAN_LOCAL_SOUND);
		}
		BCS_DrawCross(c.x + c.w * 0.5f, cy, UIK_HOT(UIK_IsHotNav(id), uik_theme.textDim));

		/* team: click changes it */
		if (teams)
		{
			c.w = 32.0f;
			c.x -= c.w;
			id = UIK_Id("team");
			if (UIK_ClickNav(id, &c))
			{
				k->team = (k->team + 1) % 3;
				trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
			}
			UIK_Text(c.x + c.w * 0.5f, cy, teamNames[k->team], UIK_TEXT_SMALL,
			         UIK_HOT(UIK_IsHotNav(id), uik_theme.value), UIK_ALIGN_CENTER | UIK_VCENTER);
			UIK_TooltipArea(&c, "Click: auto, red, blue.");
		}

		/* skill: click changes it */
		c.w = 42.0f;
		c.x -= c.w;
		id = UIK_Id("skill");
		if (UIK_ClickNav(id, &c))
		{
			k->skill = k->skill % 5 + 1;
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		}
		UIK_Text(c.x + c.w * 0.5f, cy, va("skill %d", k->skill), UIK_TEXT_SMALL,
		         UIK_HOT(UIK_IsHotNav(id), uik_theme.value), UIK_ALIGN_CENTER | UIK_VCENTER);
		UIK_TooltipArea(&c, "Click: next skill, 1 to 5.");
		right = c.x;
		UIK_PopId();

		UIK_Image(BEUI_ModelIcon(k->model), r.x + 2.0f, r.y + 1.0f, 15.0f, 15.0f, NULL);
		UIK_PushClip(r.x + 20.0f, r.y, right - r.x - 22.0f, r.h);
		UIK_Text(r.x + 22.0f, cy, k->name, UIK_TEXT_NORMAL, nameColor, UIK_VCENTER);
		UIK_PopClip();
	}
	UIK_PopId();
	UIK_EndPanel(&bcs.botsPanel);

	if (removed >= 0)
	{
		for (i = removed; i < bcs.picks.count - 1; i++)
		{
			bcs.picks.bots[i] = bcs.picks.bots[i + 1];
		}
		bcs.picks.count--;
	}
	return qfalse;
}

static void BCS_Draw(void)
{
	uikRect_t r;
	float     x;
	float     w;
	float     y;
	float     chipW;
	qboolean  slashFocus = qfalse;
	qboolean  enter;
	int       mode;
	int       changed;
	const char* label;

	bcs_shotsLeft = BCS_SHOTS_FRAME;
	/* the engine writes the config between frames only: a quit right from here keeps it all */
	if (BEUI_PosSaveDue(&bcs_lastSave))
	{
		BCS_Save();
	}

	/* Enter that no control takes starts the game */
	enter = (UIK_HasFocus(0) && !UIK_NavActive() && !UIK_DropdownActive() && !bcs_listOpen &&
	         (UIK_KeyPressed(K_ENTER) || UIK_KeyPressed(K_KP_ENTER))) ? qtrue : qfalse;
	bcs_listOpen = UIK_DropdownActive();
	if (UIK_CtrlDown() && (UIK_KeyPressed('f') || UIK_KeyPressed('F')))
	{
		UIK_SetFocus(UIK_Id("search"));
	}
	if (UIK_HasFocus(0) && UIK_KeyPressed('/'))
	{
		UIK_SetFocus(UIK_Id("search"));
		slashFocus = qtrue;
	}

	if (!bcs_solo)
	{
		UIK_Text(BCS_GRID_X, 18.0f, "CREATE SERVER", UIK_TEXT_TITLE, uik_theme.title, UIK_SHADOW | UIK_VCENTER);
	}

	/* header over the maps: [search] [All maps]  Game mode [v]  ...  Maps (N);
	   game mode gets its own row when the grid is narrow */
	chipW = UIK_TextWidth("All maps", UIK_TEXT_SMALL) + 12.0f;
	if (BCS_GRID_W >= BCS_WIDE)
	{
		x = BCS_GRID_X + BCS_SEARCH_W + 6.0f + chipW + 16.0f;
		y = BCS_HEAD_Y;
	}
	else
	{
		x = BCS_GRID_X;
		y = BCS_HEAD_Y + BCS_HEAD_ROW;
	}
	w = UIK_TextWidth("Game mode", UIK_TEXT_NORMAL);
	UIK_Text(x, y + 8.0f, "Game mode", UIK_TEXT_NORMAL, uik_theme.text, UIK_VCENTER);
	r.x = x + w + 6.0f;
	r.y = y;
	r.w = 124.0f;
	r.h = 16.0f;
	if (UIK_CvarDropdown("ui_cs_mode", bcs_modeNumbers, bcs_modeNames, BCS_MODES, &r))
	{
		mode = (int)Com_Clamp(0, BCS_MODES - 1, trap_Cvar_VariableValue("ui_cs_mode"));
		if (mode != bcs.mode)
		{
			BCS_SaveMode();
			bcs.mode = mode;
			BCS_LoadMode();
			BCS_FillShown();
		}
	}

	/* search: the left edge of the first row, the chip after it */
	y = BCS_HEAD_Y;
	r.x = BCS_GRID_X;
	r.y = y;
	r.w = BCS_SEARCH_W;
	r.h = 16.0f;
	UIK_SearchField("search", bcs.search, sizeof(bcs.search), &r, "Search maps");
	UIK_TooltipArea(&r, "Ctrl+F or /");
	if (slashFocus && bcs.search[0] && bcs.search[strlen(bcs.search) - 1] == '/')
	{
		bcs.search[strlen(bcs.search) - 1] = 0;
	}
	x = r.x + r.w + 6.0f;
	if (UIK_ChipEx("All maps", bcs_allMaps, x, y + 1.0f, chipW, &chipW))
	{
		bcs_allMaps = !bcs_allMaps;
		BCS_FillShown();
	}
	r.x = x;
	r.y = y + 1.0f;
	r.w = chipW;
	r.h = 14.0f;
	UIK_TooltipArea(&r, "Show all maps, not only the ones made for this mode.");
	if (strcmp(bcs.search, bcs.appliedSearch))
	{
		BCS_FillShown();
	}
	UIK_Text(BCS_GRID_X + BCS_GRID_W + 4.0f, y + 8.0f, va("Maps (%d)", bcs.numShown), UIK_TEXT_MEDIUM,
	         uik_theme.title, UIK_ALIGN_RIGHT | UIK_VCENTER);
	BCS_WeaponAmmo();

	UIK_SetMatch(bcs.search);
	BCS_DrawGrid();
	UIK_SetMatch(NULL);

	/* right column */
	x = BEUI_ModelX();
	w = BEUI_ModelW();
	y = BCS_RIGHT_TOP;
	BCS_DrawMap(x, y, w);
	y += BCS_SHOT_H + 14.0f;
	BCS_DrawRows(x, y, w);
	y += BCS_ROWS_H + 14.0f;
	if (BCS_DrawBots(x, y, w))
	{
		return;
	}

	/* footer */
	r.y = 448.0f;
	r.h = 20.0f;
	r.w = 80.0f;
	r.x = BCS_GRID_X - 4.0f;
	if (UIK_Button("BACK", &r, UIK_TEXT_LARGE))
	{
		UIK_PopScreen();
		return;
	}
	r.x += r.w + 8.0f;
	if (UIK_Button("RESET", &r, UIK_TEXT_LARGE))
	{
		UIK_ConfirmOpen("RESET ALL GAME SETTINGS?", BCS_ResetAllAnswer);
	}
	UIK_TooltipArea(&r, "Everything back to the start: mode, map, settings of every mode, players, pure, server name and bots.");
	changed = BCS_ChangedRows();
	label = changed ? va("DEFAULTS (%d)", changed) : "DEFAULTS";
	r.x = x - 4.0f;
	r.w = UIK_TextWidth(label, UIK_TEXT_LARGE) + 24.0f;
	if (r.w < 90.0f)
	{
		r.w = 90.0f;
	}
	if (UIK_Button(label, &r, UIK_TEXT_LARGE))
	{
		BCS_SetDefaults();
	}
	UIK_TooltipArea(&r, "Settings of this mode back to the standard ones. Players, name, pure and bots stay. RESET clears everything.");
	r.w = 120.0f;
	r.x = x + w + 4.0f - r.w;
	if (UIK_Button("START", &r, UIK_TEXT_LARGE) || enter)
	{
		BCS_Start();
	}
}

/* the saved values (be_createServer*), the standard ones where none; map: the saved map */
static void BCS_LoadSaved(char* map, int size)
{
	char        buf[MAX_CVAR_VALUE_STRING];
	char*       p;
	const char* token;
	int         players = 8;
	int         pure = 1;

	map[0] = 0;
	bcs.mode = 0;
	bcs_allMaps = qfalse;
	trap_Cvar_VariableStringBuffer("sv_hostname", bcs.hostname, sizeof(bcs.hostname));
	BEUI_StoreGet("be_createServer", buf, sizeof(buf));
	if (buf[0])
	{
		p = buf;
		token = COM_ParseExt(&p, qfalse);
		bcs.mode = (int)Com_Clamp(0, BCS_MODES - 1, atoi(token));
		token = COM_ParseExt(&p, qfalse);
		players = (int)Com_Clamp(2, 32, atoi(token));
		token = COM_ParseExt(&p, qfalse);
		pure = atoi(token) ? 1 : 0;
		token = COM_ParseExt(&p, qfalse);
		Q_strncpyz(map, strcmp(token, "-") ? token : "", size);
		token = COM_ParseExt(&p, qfalse);
		bcs_allMaps = atoi(token) ? qtrue : qfalse;
		/* the rest: the hostname (sv_hostname may have been cleared by autoexec.cfg) */
		while (p && *p == ' ')
		{
			p++;
		}
		if (p && *p)
		{
			Q_strncpyz(bcs.hostname, p, sizeof(bcs.hostname));
		}
	}
	trap_Cvar_Set("ui_cs_mode", va("%d", bcs.mode));
	trap_Cvar_Set("ui_cs_sv_maxclients", va("%d", players));
	trap_Cvar_Set("ui_cs_sv_pure", va("%d", pure));
	BCS_LoadMode();
	BCS_LoadBots();
}

/* map: by name; none or missing - the standard one of the mode, then the first one shown */
static void BCS_SelectMap(const char* map)
{
	bcs.selected = map[0] ? BCS_FindMap(map, bcs.numMaps) : -1;
	if (bcs.selected < 0)
	{
		bcs.selected = BCS_FindMap(bcs_defaultMaps[bcs.mode], bcs.numMaps);
	}
	BCS_FillShown();
}

static void BCS_Init(void)
{
	char map[MAX_QPATH];
	int  i;

	memset(&bcs, 0, sizeof(bcs));
	for (i = 0; i < BCS_MODES; i++)
	{
		bcs_modeNames[i] = bcs_modes[i].name;
	}
	bcs.unknownMap = trap_R_RegisterShaderNoMip("menu/art/unknownmap");

	BCS_LoadSaved(map, sizeof(map));
	BCS_LoadMaps();
	BCS_SelectMap(map);
}

/* RESET: everything as on the first start, all the modes included */
static void BCS_ResetAllAnswer(qboolean yes)
{
	char map[MAX_QPATH];
	int  i;

	if (!yes)
	{
		return;
	}
	BCS_StoreSet("be_createServer", "");
	BCS_StoreSet("be_createServerBots", "");
	for (i = 0; i < BCS_MODES; i++)
	{
		BCS_StoreSet(va("be_createServer%d", i), "");
	}
	trap_Cvar_Set("sv_hostname", BCS_HOSTNAME_DEF);

	BCS_LoadSaved(map, sizeof(map));
	bcs.search[0] = 0;
	bcs.gridPanel.scroll = bcs.gridPanel.target = 0.0f;
	bcs.rowsPanel.scroll = bcs.rowsPanel.target = 0.0f;
	bcs.botsPanel.scroll = bcs.botsPanel.target = 0.0f;
	BCS_SelectMap(map);
	BCS_Save();
}

static void BCS_Shutdown(void)
{
	BCS_Save();
}

static const uikScreen_t beui_createServerScreen =
{
	"createserver",
	BCS_Init,
	BCS_Draw,
	BCS_Shutdown,
	NULL,
	UIK_SCR_FULLSCREEN
};

void BEUI_OpenCreateServer(void)
{
	bcs_solo = qfalse;
	UIK_PushScreen(&beui_createServerScreen, qfalse);
}

/* Skirmish tab of SOLO: the screen draws the title and the tabs, this the rest */
void BEUI_CreateServerSoloInit(void)
{
	bcs_solo = qtrue;
	BCS_Init();
}

void BEUI_CreateServerSoloDraw(void)
{
	bcs_solo = qtrue;
	BCS_Draw();
}

void BEUI_CreateServerSoloShutdown(void)
{
	BCS_Save();
	bcs_solo = qfalse;
}
