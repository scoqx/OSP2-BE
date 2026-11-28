/*
===========================================================================
beui_serverinfo.c - settings of the current server (in-game menu)

Overview: what the server tells in serverinfo, systeminfo and the OSP /
OSP2-BE configstrings, read as cgame reads them (CG_OSPClientConfig_f,
CG_PredictInfoUpdate, CG_ParseHitboxConfigString). A setting the server does
not send has no row. All cvars: raw serverinfo and systeminfo with a search.

A window in the middle of the screen, the game is seen around it.
===========================================================================
*/

#include "../beui_local.h"

#define BSI_REFRESH_MS   500
#define BSI_MAX_ROWS     96
#define BSI_MOTD_LINES   9        /* g_motd + 8 lines of OSP */
#define BSI_MAX_PAIRS    192
/* window */
#define BSI_W            560.0f
#define BSI_H            384.0f
#define BSI_X            (320.0f - BSI_W * 0.5f)
#define BSI_Y            (240.0f - BSI_H * 0.5f)
#define BSI_PAD          10.0f
#define BSI_SIDE_W       176.0f
#define BSI_GAP          8.0f
#define BSI_TOP          (BSI_Y + 38.0f)
#define BSI_BOTTOM       (BSI_Y + BSI_H - 38.0f)
#define BSI_ROW_H        14.0f
#define BSI_GROUP_H      20.0f

typedef enum
{
	BSI_GROUP,
	BSI_TEXT,
	BSI_YES,
	BSI_NO,
	BSI_WARN
} bsiRowType_t;

typedef struct
{
	bsiRowType_t type;
	char         label[48];
	char         value[80];
} bsiRow_t;

/* key and value point into the split copy of the infostring; value NULL: title */
typedef struct
{
	const char* key;
	const char* value;
} bsiPair_t;

typedef struct
{
	int        nextRefresh;
	int        page;
	uikPanel_t panel;
	uikPanel_t rawPanel;
	uikPanel_t motdPanel;
	char       search[64];
	qhandle_t  unknownMap;
	qhandle_t  shot;
	char       shotMap[MAX_QPATH];

	char       host[MAX_INFO_VALUE];
	char       map[MAX_QPATH];
	char       mapTitle[128];
	char       game[128];
	char       addr[MAX_ADDRESSLENGTH_BEUI];
	int        gametype;
	int        freeze;
	int        players;
	int        maxPlayers;
	qboolean   local;
	qboolean   osp;
	qboolean   be;
	qboolean   pure;
	qboolean   cheats;

	char       motd[BSI_MOTD_LINES][128];
	int        numMotd;
	bsiRow_t   rows[BSI_MAX_ROWS];
	int        numRows;
	bsiPair_t  pairs[BSI_MAX_PAIRS];
	int        numPairs;
} beuiServerInfo_t;

static beuiServerInfo_t bsi;

/* too big for the QVM stack; *Raw are split in place for the raw list */
static char bsi_server[BIG_INFO_STRING];
static char bsi_system[BIG_INFO_STRING];
static char bsi_serverRaw[BIG_INFO_STRING];
static char bsi_systemRaw[BIG_INFO_STRING];

static const char* const bsi_pages[] = { "Overview", "All cvars" };

static const vec4_t bsi_green = { 0.45f, 1.0f, 0.45f, 1.0f };
static const vec4_t bsi_red   = { 1.0f, 0.45f, 0.4f, 1.0f };
static const vec4_t bsi_inner = { 0.0f, 0.0f, 0.0f, 0.25f };   /* panels inside the window */

typedef struct
{
	int         bit;
	const char* name;
} bsiFlag_t;

/* same names as CG_PrintDisabledFeatures (cgame/cg_be_util.c) */
static const bsiFlag_t bsi_features[] =
{
	{ CG_BE_TEAM_FOE_WH,     "Team wh / Player xray" },
	{ CG_BE_MODELSOUND,      "Model sound" },
	{ CG_BE_ALT_GRENADES,    "Alt grenades" },
	{ CG_BE_ENEMYLIGHTNING,  "Lightning color" },
	{ CG_BE_MARK_TEAMMATE,   "Mark teammate" },
	{ CG_BE_ALT_SHADOW,      "Alt shadow" },
	{ CG_BE_ALT_BLOOD,       "Alt blood" },
	{ CG_BE_PLASMAGUN_COLOR, "Plasma color" },
	{ CG_BE_OUTLINE,         "Outline" },
	{ CG_BE_TEAM_INDICATOR,  "Team indicator" },
	{ CG_BE_DAMAGEINFO,      "Damage count" },
	{ CG_BE_FULLBRIGHT,      "Fullbright" },
	{ CG_BE_TEAMTASKS,       "Team tasks" },
	{ CG_BE_NO_EXPLOSIONS,   "No explosions" },
	{ CG_BE_TEAM_FROZEN,     "Team frozen wh" },
	{ CG_BE_HUD_MARKERS,     "HUD markers" },
	{ CG_BE_METAL_FOOTSTEPS, "Metal footsteps" },
	{ CG_BE_AUTOJUMP,        "Autojump" },
	{ CG_BE_HITBOX,          "Hitbox" },
	{ CG_BE_KILLCAM,         "Killcam" },
};

static const bsiFlag_t bsi_dmflags[] =
{
	{ DF_NO_FALLING,            "No falling damage" },
	{ DF_FIXED_FOV,             "Fixed FOV" },
	{ DF_NO_FOOTSTEPS,          "No footsteps" },
	{ DF_INSTANT_WEAPON_CHANGE, "Instant weapon change" },
	{ DF_NO_BUNNY,              "No bunny hopping" },
};

/* --------------------------------------------------------------------- */
/* collecting                                                            */
/* --------------------------------------------------------------------- */

static void BSI_Add(bsiRowType_t type, const char* label, const char* value)
{
	bsiRow_t* row;

	if (bsi.numRows >= BSI_MAX_ROWS)
	{
		return;
	}
	row = &bsi.rows[bsi.numRows++];
	row->type = type;
	Q_strncpyz(row->label, label, sizeof(row->label));
	Q_strncpyz(row->value, value, sizeof(row->value));
}

static void BSI_AddBool(const char* label, qboolean on)
{
	BSI_Add(on ? BSI_YES : BSI_NO, label, on ? "Yes" : "No");
}

/* the group stays only if rows follow it */
static int BSI_GroupBegin(const char* label)
{
	BSI_Add(BSI_GROUP, label, "");
	return bsi.numRows;
}

static void BSI_GroupEnd(int first)
{
	if (bsi.numRows == first && first > 0)
	{
		bsi.numRows--;
	}
}

/* shared buffer: valid until the next call */
static const char* BSI_CS(int index)
{
	static char buf[MAX_INFO_STRING];

	buf[0] = 0;
	trap_GetConfigString(index, buf, sizeof(buf));
	return buf;
}

static qboolean BSI_HasCS(int index)
{
	return BSI_CS(index)[0] ? qtrue : qfalse;
}

static void BSI_AddServer(const char* label, const char* key)
{
	const char* v = Info_ValueForKey(bsi_server, key);

	if (v[0])
	{
		BSI_Add(BSI_TEXT, label, v);
	}
}

static void BSI_AddSystem(const char* label, const char* key)
{
	const char* v = Info_ValueForKey(bsi_system, key);

	if (v[0])
	{
		BSI_Add(BSI_TEXT, label, v);
	}
}

static void BSI_AddLimit(const char* label, const char* key, const char* unit)
{
	const char* v = Info_ValueForKey(bsi_server, key);
	int         n;

	if (!v[0])
	{
		return;
	}
	n = atoi(v);
	BSI_Add(BSI_TEXT, label, n ? va("%d%s", n, unit) : "none");
}

/* as cgame: 0 is "no limit" */
static void BSI_AddCSNumber(const char* label, int index)
{
	int n = atoi(BSI_CS(index));

	if (n)
	{
		BSI_Add(BSI_TEXT, label, va("%d", n));
	}
}

/* CG_AdminNameEqualsRateX7 */
static qboolean BSI_IsRateX7(const char* s)
{
	const char* n = "RateX7";

	for (; *n; n++, s++)
	{
		while (Q_IsColorString(s))
		{
			s += 2;
		}
		if (*s != *n)
		{
			return qfalse;
		}
	}
	return qtrue;
}

static qboolean BSI_IsQ3msk(void)
{
	const char* admin = strstr(bsi_server, ".Admin\\");

	return (strstr(bsi_server, ".Admin\\X") || (admin && BSI_IsRateX7(admin + 7))) ? qtrue : qfalse;
}

/* order of CG_OSPClientConfig_f, QL movement first */
static const char* BSI_Physics(void)
{
	const char* v;
	int         mode;

	if (BSI_HasCS(CS_OSP2BE_QL_PMOVEINFO))
	{
		return "Quake Live";
	}
	v = Info_ValueForKey(bsi_system, "phy_movetype");
	if (v[0] && atoi(v) >= 0)
	{
		return atoi(v) == 0 ? "OSDF CPMA" : atoi(v) == 3 ? "OSDF VQ3" : "OSDF";
	}
	if (BSI_IsQ3msk())
	{
		return "Q3MSK VQ3";
	}
	if (Info_ValueForKey(bsi_server, "g_altFlags")[0])
	{
		return "BASEQ3A";
	}
	mode = atoi(BSI_CS(CS_OSP_SERVER_MODE));
	if (mode & OSP_SERVER_MODE_CPMA)
	{
		return "CPMA Promode";
	}
	if (mode & OSP_SERVER_MODE_PROMODE)
	{
		return "OSP Promode";
	}
	if (mode & OSP_SERVER_MODE_CQ3)
	{
		return "CQ3";
	}
	return "VQ3";
}

static void BSI_CollectMatch(void)
{
	const char* v;
	int         first = BSI_GroupBegin("Match");
	int         flags;
	int         i;

	BSI_AddLimit("Time limit", "timelimit", " min");
	if (bsi.gametype == GT_CTF)
	{
		BSI_AddLimit("Capture limit", "capturelimit", "");
	}
	else
	{
		BSI_AddLimit("Frag limit", "fraglimit", "");
	}
	if (atoi(BSI_CS(CS_WARMUP)))
	{
		BSI_Add(BSI_WARN, "Warmup", "Yes");
	}
	v = Info_ValueForKey(bsi_server, "g_needpass");
	if (v[0])
	{
		BSI_AddBool("Password", atoi(v) ? qtrue : qfalse);
	}
	if (bsi.gametype >= GT_TEAM)
	{
		BSI_AddServer("Red team", "g_redTeam");
		BSI_AddServer("Blue team", "g_blueTeam");
	}
	if (atoi(Info_ValueForKey(bsi_server, "g_killConfirm")))
	{
		BSI_AddBool("Kill confirm", qtrue);
	}
	flags = atoi(Info_ValueForKey(bsi_server, "dmflags"));
	for (i = 0; i < ARRAY_LEN(bsi_dmflags); i++)
	{
		if (flags & bsi_dmflags[i].bit)
		{
			BSI_AddBool(bsi_dmflags[i].name, qtrue);
		}
	}
	BSI_GroupEnd(first);
}

static void BSI_CollectPhysics(void)
{
	const char* v;
	int         first = BSI_GroupBegin("Physics & network");

	BSI_Add(BSI_TEXT, "Physics", BSI_Physics());
	BSI_AddSystem("Server fps (sv_fps)", "sv_fps");
	v = Info_ValueForKey(bsi_system, "pmove_fixed");
	if (v[0])
	{
		BSI_AddBool("Fixed pmove", atoi(v) ? qtrue : qfalse);
	}
	BSI_AddSystem("Pmove msec", "pmove_msec");
	BSI_AddSystem("pmove_float", "pmove_float");
	BSI_AddSystem("pmove_accurate", "pmove_accurate");
	v = BSI_CS(CS_OSP2BE_MOVEMENT_LOCK);
	if (v[0])
	{
		BSI_Add(BSI_TEXT, "Movement lock", atoi(v) ? va("%d fps", atoi(v)) : "off");
	}
	BSI_AddSystem("Gravity", "g_gravity");
	BSI_GroupEnd(first);
}

static void BSI_CollectOsp(void)
{
	const char* v;
	int         first;

	bsi.osp = (BSI_HasCS(CS_OSP_SERVER_MODE) || BSI_HasCS(CS_OSP_CUSTOM_CLIENT) || BSI_HasCS(CS_OSP_ALLOW_PMOVE) ||
	           BSI_HasCS(CS_OSP_MAXPACKETS_MIN) || BSI_HasCS(CS_OSP_MAXPACKETS_MAX) ||
	           BSI_HasCS(CS_OSP_TIMENUDGE_MIN) || BSI_HasCS(CS_OSP_TIMENUDGE_MAX) ||
	           BSI_HasCS(CS_OSP_VERSION_STR) || BSI_HasCS(CS_OSP_FREEZE_GAME_TYPE) ||
	           BSI_HasCS(CS_OSP_CUSTOM_CLIENT2)) ? qtrue : qfalse;
	if (!bsi.osp)
	{
		return;
	}

	first = BSI_GroupBegin("OSP");
	v = BSI_CS(CS_OSP_VERSION_STR);
	if (v[0])
	{
		BSI_Add(BSI_TEXT, "Version", v);
	}
	v = BSI_CS(CS_OSP_ALLOW_PMOVE);
	if (v[0])
	{
		BSI_AddBool("Pmove allowed", atoi(v) ? qtrue : qfalse);
	}
	BSI_AddCSNumber("Maxpackets minimum", CS_OSP_MAXPACKETS_MIN);
	BSI_AddCSNumber("Maxpackets maximum", CS_OSP_MAXPACKETS_MAX);
	BSI_AddCSNumber("Timenudge minimum", CS_OSP_TIMENUDGE_MIN);
	BSI_AddCSNumber("Timenudge maximum", CS_OSP_TIMENUDGE_MAX);
	v = BSI_CS(CS_OSP_CUSTOM_CLIENT);
	if (v[0])
	{
		int flags = atoi(v);

		BSI_AddBool("Alternative weapons", (flags & OSP_CUSTOM_CLIENT_ALT_WEAPON_FLAG) ? qtrue : qfalse);
		/* CG_OSPEnforceCustomClientSettings turns cg_drawTimer off */
		if (flags & OSP_CUSTOM_CLIENT_TIMER_FLAG)
		{
			BSI_Add(BSI_WARN, "Timer (cg_drawTimer)", "Forbidden");
		}
	}
	v = BSI_CS(CS_OSP_CUSTOM_CLIENT2);
	if (v[0])
	{
		BSI_AddBool("Damage info", (atoi(v) & OSP_CUSTOM_CLIENT_2_ENABLE_DMG_INFO) ? qtrue : qfalse);
	}
	BSI_GroupEnd(first);
}

static void BSI_AddPredict(void)
{
	static char cs[MAX_INFO_STRING];
	int         pr = 0;

	Q_strncpyz(cs, BSI_CS(CS_OSP2BE_PREDICT), sizeof(cs));
	if (!cs[0])
	{
		return;
	}
	if (cs[0] == '\\')
	{
		pr = atoi(Info_ValueForKey(cs, "pr"));
	}
	else if (atoi(cs))
	{
		/* old form "1 <prestep> <rl> <pg> <bfg>": missiles only, five fields at least */
		const char* p = cs;
		int         fields = 0;

		while (*p)
		{
			while (*p == ' ')
			{
				p++;
			}
			if (*p)
			{
				fields++;
			}
			while (*p && *p != ' ')
			{
				p++;
			}
		}
		pr = fields >= 5 ? 1 : 0;
	}
	BSI_AddBool("Missile prediction", (pr & 1) ? qtrue : qfalse);
	BSI_AddBool("Hitscan prediction", (pr & 2) ? qtrue : qfalse);
}

/* CG_ParseHitboxConfigString */
static void BSI_AddHitbox(void)
{
	static char cs[MAX_INFO_STRING];
	const char* a1;
	const char* a2;
	int         mode;

	Q_strncpyz(cs, BSI_CS(CS_OSP2BE_HITBOX), sizeof(cs));
	if (!cs[0])
	{
		return;
	}
	mode = atoi(cs);
	a1 = strchr(cs, ' ');
	a1 = a1 ? a1 + 1 : "";
	a2 = strchr(a1, ' ');
	a2 = a2 ? a2 + 1 : "";

	if ((mode == 1 || mode == 2) && a1[0] && a2[0])
	{
		BSI_Add(BSI_TEXT, "Hitbox", va("cylinder %.1f x %.1f", atof(a1), atof(a2)));
	}
	else if (mode == 4)
	{
		float scale = atof(a1);

		BSI_Add(BSI_TEXT, "Hitbox", va("Quake Live x%.2f", scale > 0.0f ? scale : 1.1f));
	}
	else if (!a1[0] && atof(cs) > 0.0f)
	{
		BSI_Add(BSI_TEXT, "Hitbox", va("cylinder x%.2f", atof(cs)));
	}
	else
	{
		BSI_Add(BSI_TEXT, "Hitbox", "standard");
	}
}

static void BSI_CollectBe(void)
{
	const char* v;
	int         first;
	int         flags;
	int         i;

	bsi.be = qfalse;
	if (!BSI_HasCS(CS_OSP2BE_SUPPORTED) && !BSI_HasCS(CS_OSP2BE_DISABLED_FEATURES) &&
	        !BSI_HasCS(CS_OSP2BE_TOURNEY_RESTRICTIONS) && !BSI_HasCS(CS_OSP2BE_PREDICT) &&
	        !BSI_HasCS(CS_OSP2BE_HITBOX) && !BSI_HasCS(CS_OSP2BE_MOVEMENT_LOCK))
	{
		return;
	}

	/* CG_OSPSupportedBEServer */
	v = Info_ValueForKey(bsi_server, "gamename");
	if (!Q_stricmp(v, "baseq3") || !Q_stricmp(v, "osp"))
	{
		bsi.be = atoi(BSI_CS(CS_OSP2BE_SUPPORTED)) ? qtrue : qfalse;
	}

	first = BSI_GroupBegin("OSP2-BE");
	BSI_AddBool("Supported server", bsi.be);
	v = BSI_CS(CS_OSP2BE_TOURNEY_RESTRICTIONS);
	if (v[0])
	{
		if (atoi(v) & OSP2BE_TOURNEY_MODE_FPS_LOCK)
		{
			BSI_Add(BSI_WARN, "FPS restriction", "125 / 250");
		}
		else
		{
			BSI_AddBool("FPS restriction", qfalse);
		}
	}
	BSI_AddPredict();
	BSI_AddHitbox();

	v = BSI_CS(CS_OSP2BE_DISABLED_FEATURES);
	flags = atoi(v);
	if (flags)
	{
		for (i = 0; i < ARRAY_LEN(bsi_features); i++)
		{
			if (flags & bsi_features[i].bit)
			{
				BSI_Add(BSI_WARN, bsi_features[i].name, "Disabled");
			}
		}
	}
	else if (v[0] || bsi.be)
	{
		BSI_Add(BSI_YES, "BE features", "All enabled");
	}
	BSI_GroupEnd(first);
}

static void BSI_CollectFlags(void)
{
	const char* v = Info_ValueForKey(bsi_server, "g_altFlags");
	int         flags;
	int         first;

	if (!v[0])
	{
		return;
	}
	flags = atoi(v);
	first = BSI_GroupBegin("Server flags");
	BSI_AddBool("Overbounce", (flags & RAT_NOOVERBOUNCE) ? qfalse : qtrue);
	BSI_AddBool("Pass-through walls", (flags & RAT_NOINVISWALLS) ? qtrue : qfalse);
	BSI_AddBool("Pass-through enemies", (flags & RAT_PASSENEMIES) ? qtrue : qfalse);
	BSI_AddBool("Pass-through allies", (flags & RAT_PASSALLIES) ? qtrue : qfalse);
	BSI_GroupEnd(first);
}

static void BSI_AddMotd(const char* text)
{
	if (text[0] && bsi.numMotd < BSI_MOTD_LINES)
	{
		Q_strncpyz(bsi.motd[bsi.numMotd++], text, sizeof(bsi.motd[0]));
	}
}

static void BSI_AddPair(const char* key, const char* value)
{
	if (bsi.numPairs < BSI_MAX_PAIRS)
	{
		bsi.pairs[bsi.numPairs].key = key;
		bsi.pairs[bsi.numPairs].value = value;
		bsi.numPairs++;
	}
}

/* splits \key\value\... in place */
static void BSI_Split(const char* title, char* s)
{
	char* key;
	char* value;

	BSI_AddPair(title, NULL);
	if (*s == '\\')
	{
		s++;
	}
	while (*s)
	{
		key = s;
		while (*s && *s != '\\')
		{
			s++;
		}
		if (!*s)
		{
			return;
		}
		*s++ = 0;
		value = s;
		while (*s && *s != '\\')
		{
			s++;
		}
		if (*s)
		{
			*s++ = 0;
		}
		BSI_AddPair(key, value);
	}
}

static void BSI_Refresh(void)
{
	const char* v;
	int         i;

	bsi.nextRefresh = uis.realtime + BSI_REFRESH_MS;
	bsi.numRows = 0;
	bsi.numMotd = 0;
	bsi.numPairs = 0;

	bsi_server[0] = 0;
	bsi_system[0] = 0;
	trap_GetConfigString(CS_SERVERINFO, bsi_server, sizeof(bsi_server));
	trap_GetConfigString(CS_SYSTEMINFO, bsi_system, sizeof(bsi_system));
	Q_strncpyz(bsi_serverRaw, bsi_server, sizeof(bsi_serverRaw));
	Q_strncpyz(bsi_systemRaw, bsi_system, sizeof(bsi_systemRaw));
	BSI_Split("serverinfo", bsi_serverRaw);
	BSI_Split("systeminfo", bsi_systemRaw);

	bsi.local = trap_Cvar_VariableValue("sv_running") ? qtrue : qfalse;
	trap_Cvar_VariableStringBuffer("cl_currentServerAddress", bsi.addr, sizeof(bsi.addr));
	Q_strncpyz(bsi.host, Info_ValueForKey(bsi_server, "sv_hostname"), sizeof(bsi.host));
	Q_strncpyz(bsi.map, Info_ValueForKey(bsi_server, "mapname"), sizeof(bsi.map));
	Q_strncpyz(bsi.mapTitle, BSI_CS(CS_MESSAGE), sizeof(bsi.mapTitle));
	v = Info_ValueForKey(bsi_server, "gameversion");
	Q_strncpyz(bsi.game, v[0] ? v : Info_ValueForKey(bsi_server, "gamename"), sizeof(bsi.game));
	bsi.gametype = atoi(Info_ValueForKey(bsi_server, "g_gametype"));
	bsi.freeze = atoi(BSI_CS(CS_OSP_FREEZE_GAME_TYPE));
	bsi.maxPlayers = atoi(Info_ValueForKey(bsi_server, "sv_maxclients"));
	bsi.pure = atoi(Info_ValueForKey(bsi_system, "sv_pure")) ? qtrue : qfalse;
	bsi.cheats = atoi(Info_ValueForKey(bsi_system, "sv_cheats")) ? qtrue : qfalse;

	bsi.players = 0;
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		if (BSI_HasCS(CS_PLAYERS + i))
		{
			bsi.players++;
		}
	}

	BSI_AddMotd(BSI_CS(CS_MOTD));
	for (i = 0; i < 8; i++)
	{
		v = BSI_CS(CS_OSP_MOTD0 + i);
		if (!v[0])
		{
			break;
		}
		BSI_AddMotd(v);
	}

	BSI_CollectMatch();
	BSI_CollectPhysics();
	BSI_CollectOsp();
	BSI_CollectBe();
	BSI_CollectFlags();
}

/* --------------------------------------------------------------------- */
/* drawing                                                               */
/* --------------------------------------------------------------------- */

static void BSI_Badge(float* x, float y, const char* text, const float* color)
{
	float w = UIK_TextWidth(text, UIK_TEXT_SMALL) + 8.0f;

	UIK_RoundRect(UIK_RR_ROW, *x, y, w, 12.0f, uik_theme.fieldBg, color);
	UIK_Text(*x + w * 0.5f, y + 6.0f, text, UIK_TEXT_SMALL, color, UIK_ALIGN_CENTER | UIK_VCENTER);
	*x += w + 4.0f;
}

static void BSI_DrawSide(float x, float y, float w, float h)
{
	uikRect_t   r;
	const char* mode;
	float       cy;
	float       bx;
	int         i;

	UIK_RoundRect(UIK_RR_PANEL, x, y, w, h, bsi_inner, NULL);

	if (Q_stricmp(bsi.shotMap, bsi.map))
	{
		Q_strncpyz(bsi.shotMap, bsi.map, sizeof(bsi.shotMap));
		bsi.shot = trap_R_RegisterShaderNoMip(va("levelshots/%s", bsi.map));
	}
	r.x = x + 6.0f;
	r.y = y + 6.0f;
	r.w = w - 12.0f;
	r.h = r.w * 0.75f;
	UIK_Image(bsi.shot ? bsi.shot : bsi.unknownMap, r.x, r.y, r.w, r.h, NULL);
	UIK_DrawFrame(r.x, r.y, r.w, r.h, 1.0f, uik_theme.panelBorder);

	UIK_PushClip(x + 6.0f, y, w - 12.0f, h);
	cy = r.y + r.h + 11.0f;
	UIK_Text(x + 8.0f, cy, bsi.host, UIK_TEXT_NORMAL, colorWhite, UIK_VCENTER | UIK_SHADOW);
	cy += 13.0f;
	UIK_Text(x + 8.0f, cy, bsi.map, UIK_TEXT_NORMAL, uik_theme.value, UIK_VCENTER);
	cy += 12.0f;
	if (bsi.mapTitle[0] && Q_stricmp(bsi.mapTitle, bsi.map))
	{
		UIK_Text(x + 8.0f, cy, bsi.mapTitle, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
		cy += 11.0f;
	}
	mode = BEUI_GametypeNameFreeze(bsi.gametype, bsi.freeze);
	UIK_Text(x + 8.0f, cy, va("%s   players %d/%d", mode, bsi.players, bsi.maxPlayers), UIK_TEXT_SMALL,
	         uik_theme.text, UIK_VCENTER);
	cy += 11.0f;
	if (bsi.game[0])
	{
		UIK_Text(x + 8.0f, cy, bsi.game, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
		cy += 11.0f;
	}
	UIK_Text(x + 8.0f, cy, bsi.local ? "local server" : bsi.addr, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	cy += 9.0f;

	if (bsi.be || bsi.osp || bsi.pure || bsi.cheats)
	{
		bx = x + 8.0f;
		if (bsi.be)
		{
			BSI_Badge(&bx, cy, "OSP2-BE", bsi_green);
		}
		if (bsi.osp)
		{
			BSI_Badge(&bx, cy, "OSP", uik_theme.accent);
		}
		if (bsi.pure)
		{
			BSI_Badge(&bx, cy, "PURE", uik_theme.textDim);
		}
		if (bsi.cheats)
		{
			BSI_Badge(&bx, cy, "CHEATS", uik_theme.warning);
		}
		cy += 18.0f;
	}
	UIK_PopClip();

	if (bsi.numMotd && y + h - 6.0f - cy > 30.0f)
	{
		UIK_FillRect(x + 6.0f, cy, w - 12.0f, 1.0f, uik_theme.panelBorder);
		UIK_Text(x + 8.0f, cy + 10.0f, "Message of the day", UIK_TEXT_SMALL, uik_theme.title, UIK_VCENTER);
		cy += 18.0f;
		UIK_BeginPanel(&bsi.motdPanel, "motd", x + 6.0f, cy, w - 8.0f, y + h - 6.0f - cy);
		for (i = 0; i < bsi.numMotd; i++)
		{
			r = UIK_PanelRow(&bsi.motdPanel, 11.0f);
			if (UIK_PanelRowVisible(&bsi.motdPanel, &r))
			{
				UIK_Text(r.x + 2.0f, r.y + r.h * 0.5f, bsi.motd[i], UIK_TEXT_SMALL, uik_theme.text, UIK_VCENTER);
			}
		}
		UIK_EndPanel(&bsi.motdPanel);
	}
}

static void BSI_DrawOverview(float x, float y, float w, float h)
{
	int i;

	UIK_BeginPanel(&bsi.panel, "overview", x, y, w, h);
	for (i = 0; i < bsi.numRows; i++)
	{
		const bsiRow_t* row = &bsi.rows[i];
		const float*    color = uik_theme.value;
		uikRect_t       r = UIK_PanelRow(&bsi.panel, row->type == BSI_GROUP ? BSI_GROUP_H : BSI_ROW_H);

		if (!UIK_PanelRowVisible(&bsi.panel, &r))
		{
			continue;
		}
		if (row->type == BSI_GROUP)
		{
			BEUI_DrawGroupTitle(row->label, &r);
			continue;
		}
		if (row->type == BSI_YES)
		{
			color = bsi_green;
		}
		else if (row->type == BSI_NO)
		{
			color = bsi_red;
		}
		else if (row->type == BSI_WARN)
		{
			color = uik_theme.warning;
		}
		UIK_FillRect(r.x + 6.0f, r.y + r.h - 0.5f, r.w - 12.0f, 0.5f, uik_theme.rowHover);
		UIK_Text(r.x + 13.0f, r.y + r.h * 0.5f, row->label, UIK_TEXT_NORMAL, uik_theme.text, UIK_VCENTER);
		UIK_PushClip(r.x + r.w * 0.5f, r.y, r.w * 0.5f, r.h);
		UIK_Text(r.x + r.w * 0.5f + 4.0f, r.y + r.h * 0.5f, row->value, UIK_TEXT_NORMAL, color, UIK_VCENTER);
		UIK_PopClip();
	}
	UIK_EndPanel(&bsi.panel);
}

/* a long value (pak lists) goes on over several rows; codes are shown as they are */
static void BSI_DrawPair(const bsiPair_t* pair, float charW)
{
	char        part[160];
	const char* v = pair->value;
	qboolean    first = qtrue;
	int         n;

	do
	{
		uikRect_t r = UIK_PanelRow(&bsi.rawPanel, first ? BSI_ROW_H : 11.0f);

		/* by the widest letter: measuring every character each frame is too slow */
		n = (int)((r.w * 0.6f - 10.0f) / charW);
		n = (int)Com_Clamp(1, sizeof(part) - 1, n);
		Q_strncpyz(part, v, n + 1);
		v += strlen(part);
		if (UIK_PanelRowVisible(&bsi.rawPanel, &r))
		{
			float cy = r.y + r.h * 0.5f;

			if (first)
			{
				UIK_FillRect(r.x + 6.0f, r.y, r.w - 12.0f, 0.5f, uik_theme.rowHover);
				UIK_PushClip(r.x, r.y, r.w * 0.4f - 4.0f, r.h);
				UIK_Text(r.x + 8.0f, cy, pair->key, UIK_TEXT_SMALL, uik_theme.text, UIK_VCENTER | UIK_MATCH);
				UIK_PopClip();
			}
			UIK_TextRaw(r.x + r.w * 0.4f, cy, part, UIK_TEXT_SMALL, uik_theme.value, UIK_VCENTER);
		}
		first = qfalse;
	}
	while (*v);
}

static void BSI_DrawRaw(float x, float y, float w, float h)
{
	int      i;
	qboolean any = qfalse;
	float    charW = UIK_TextWidthRaw("W", UIK_TEXT_SMALL);

	if (charW < 1.0f)
	{
		charW = 1.0f;
	}

	UIK_SetMatch(bsi.search);
	UIK_BeginPanel(&bsi.rawPanel, "raw", x, y, w, h);
	for (i = 0; i < bsi.numPairs; i++)
	{
		const bsiPair_t* pair = &bsi.pairs[i];

		if (!pair->value)
		{
			uikRect_t r = UIK_PanelRow(&bsi.rawPanel, BSI_GROUP_H);

			if (UIK_PanelRowVisible(&bsi.rawPanel, &r))
			{
				BEUI_DrawGroupTitle(pair->key, &r);
			}
			continue;
		}
		if (bsi.search[0] && !Q_stristr(pair->key, bsi.search) && !Q_stristr(pair->value, bsi.search))
		{
			continue;
		}
		any = qtrue;
		BSI_DrawPair(pair, charW);
	}
	if (!any)
	{
		uikRect_t r = UIK_PanelRow(&bsi.rawPanel, BSI_ROW_H * 2.0f);

		UIK_Text(r.x + r.w * 0.5f, r.y + r.h * 0.5f, "Nothing found", UIK_TEXT_NORMAL, uik_theme.textDim,
		         UIK_ALIGN_CENTER | UIK_VCENTER);
	}
	UIK_EndPanel(&bsi.rawPanel);
	UIK_SetMatch(NULL);
}

static void BSI_Init(void)
{
	memset(&bsi, 0, sizeof(bsi));
	bsi.unknownMap = trap_R_RegisterShaderNoMip("menu/art/unknownmap");
	BEUI_SL_LoadFavourites();
	BSI_Refresh();
}

static void BSI_Draw(void)
{
	char      prev[64];
	uikRect_t r;
	float     x0 = BSI_X + BSI_PAD;
	float     x1 = BSI_X + BSI_W - BSI_PAD;
	float     cx = x0 + BSI_SIDE_W + BSI_GAP;
	float     y;

	if (uis.realtime >= bsi.nextRefresh)
	{
		BSI_Refresh();
	}
	if (UIK_CtrlDown() && (UIK_KeyPressed('f') || UIK_KeyPressed('F')))
	{
		bsi.page = 1;
		UIK_SetFocus(UIK_Id("search"));
	}

	UIK_Window(BSI_X, BSI_Y, BSI_W, BSI_H);
	UIK_Text(x0 + 2.0f, BSI_Y + 20.0f, "SERVER INFO", UIK_TEXT_TITLE, uik_theme.title, UIK_SHADOW | UIK_VCENTER);
	r.w = 160.0f;
	r.h = 18.0f;
	r.x = x1 - r.w;
	r.y = BSI_Y + 11.0f;
	UIK_Segmented("page", bsi_pages, ARRAY_LEN(bsi_pages), &bsi.page, &r);

	BSI_DrawSide(x0, BSI_TOP, BSI_SIDE_W, BSI_BOTTOM - BSI_TOP);

	UIK_RoundRect(UIK_RR_PANEL, cx, BSI_TOP, x1 - cx, BSI_BOTTOM - BSI_TOP, bsi_inner, NULL);
	y = BSI_TOP + 6.0f;
	if (bsi.page == 1)
	{
		r.x = cx + 6.0f;
		r.y = y;
		r.w = x1 - cx - 12.0f;
		r.h = 16.0f;
		Q_strncpyz(prev, bsi.search, sizeof(prev));
		UIK_SearchField("search", bsi.search, sizeof(bsi.search), &r, "Search name or value   (Ctrl+F)");
		if (strcmp(prev, bsi.search))
		{
			bsi.rawPanel.scroll = bsi.rawPanel.target = 0.0f;
		}
		y += 22.0f;
		BSI_DrawRaw(cx + 2.0f, y, x1 - cx - 4.0f, BSI_BOTTOM - 6.0f - y);
	}
	else
	{
		BSI_DrawOverview(cx + 2.0f, y, x1 - cx - 4.0f, BSI_BOTTOM - 6.0f - y);
	}

	/* footer */
	r.x = x0;
	r.y = BSI_Y + BSI_H - 29.0f;
	r.w = 80.0f;
	r.h = 20.0f;
	if (UIK_Button("BACK", &r, UIK_TEXT_LARGE))
	{
		UIK_PopScreen();
		return;
	}
	if (!bsi.local && bsi.addr[0])
	{
		r.w = 170.0f;
		r.x = x1 - r.w;
		if (UIK_Button(BEUI_SL_IsFavourite(bsi.addr) ? "REMOVE FAVOURITE" : "ADD TO FAVOURITES", &r, UIK_TEXT_NORMAL))
		{
			BEUI_SL_ToggleFavourite(bsi.addr);
		}
	}
}

static const uikScreen_t beui_serverInfoScreen =
{
	"serverinfo",
	BSI_Init,
	BSI_Draw,
	NULL,
	NULL,
	0
};

void BEUI_OpenServerInfo(void)
{
	UIK_PushScreen(&beui_serverInfoScreen, qfalse);
}
