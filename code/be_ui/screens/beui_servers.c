/*
===========================================================================
beui_servers.c - server browser of the new menu

  row 1: title                                [Create] [Specify] [Refresh]
  row 2: [search..........................  x] [Internet|LAN|Favourites]
  row 3: gametype chips, Empty, Full, max ping            shown / total
  (Specify open: address field with Connect and favourite)
  table (full width, small rows)       | selected server: levelshot,
                                       | info, players, [*] [ FIGHT ]
  [BACK]                                                  refresh status

Double click / Enter / FIGHT connect. F5 refresh, Ctrl+F search.
Data: beui_serverlist.c (engine-cached lists).
===========================================================================
*/

#include "../beui_local.h"
#include "../shared/be_loadscreen.h"

#define BSV_ROW_H        12.0f
#define BSV_SIDE_MIN_W   220.0f   /* the right part: as the demo card, 40% of the width */
#define BSV_SIDE_MAX_W   300.0f
#define BSV_GAP          8.0f
#define BSV_CTRL_H       16.0f
#define BSV_STATUS_DELAY 200      /* the keyboard stopped on a row: ask for its players */
#define BSV_STATUS_TIME  3000

/* long name of the selected server: stays, goes left to its end, stays, comes back */
#define BSV_NAME_HOLD    2000
#define BSV_NAME_SPEED   40.0f    /* units per second */
#define BSV_NAME_END     1000
#define BSV_NAME_BACK    300
#define BSV_MAX_PLAYERS  32

typedef struct
{
	char name[40];
	int  score;
	int  ping;
	int  team;     /* BSV_TEAM_* (team modes) */
} beuiStatusPlayer_t;

#define BSV_TEAM_NONE  0   /* spectator / free */
#define BSV_TEAM_RED   1
#define BSV_TEAM_BLUE  2

typedef struct
{
	uikTableState_t table;
	char            search[64];
	char            selAddr[MAX_ADDRESSLENGTH_BEUI];

	char            dragAddr[MAX_ADDRESSLENGTH_BEUI];   /* favourite held by the grip */

	qboolean        specifyOpen;
	char            specifyAddr[MAX_ADDRESSLENGTH_BEUI];

	/* selected server details */
	char            shotMap[32];
	qhandle_t       shot;
	qhandle_t       unknownMap;
	char            nameAddr[MAX_ADDRESSLENGTH_BEUI];   /* server whose name is shown, and since when */
	int             nameStart;
	char            statusAddr[MAX_ADDRESSLENGTH_BEUI];
	int             statusAt;          /* request after this time */
	int             statusDeadline;
	int             keyAt;             /* row chosen with the keyboard: request at this time, 0 - none */
	qboolean        statusDone;
	qboolean        statusFailed;
	qboolean        statusEmpty;   /* asked while the server had nobody (or had not answered yet) */
	beuiStatusPlayer_t players[BSV_MAX_PLAYERS];
	int             numPlayers;
	qboolean        teamMode;          /* players grouped RED / BLUE */
	int             teamScore[3];      /* by BSV_TEAM_*; -1 unknown */
	int             timelimit;         /* of the status answer */
	int             fraglimit;
	int             capturelimit;
} beuiServersScreen_t;

static beuiServersScreen_t bsv;

static const char* const bsv_sources[] = { "Internet", "LAN", "Favourites" };

/* filters: 0 - all, else the chosen ones */
static const uikFlag_t bsv_gametypes[] =
{
	{ 0, "All modes", 0 },
	{ 1 << GT_FFA, "FFA", 0 },
	{ 1 << GT_TOURNAMENT, "1v1", 0 },
	{ 1 << GT_TEAM, "TDM", 0 },
	{ 1 << GT_CTF, "CTF", 0 },
	{ 1 << GT_CA, "CA", 0 },
};
static const uikFlagSet_t bsv_gametypeSet = { bsv_gametypes, ARRAY_LEN(bsv_gametypes), 0, 0, 0, 0, 0, 0 };

static const uikFlag_t bsv_mods[] =
{
	{ 0, "All mods", 0 },
	{ 1 << BEUI_MOD_BASEQ3, "baseq3", 0 },
	{ 1 << BEUI_MOD_OSP, "OSP", 0 },
	{ 1 << BEUI_MOD_CPMA, "CPMA", 0 },
	{ 1 << BEUI_MOD_OTHER, "Other", 0 },
};
static const uikFlagSet_t bsv_modSet = { bsv_mods, ARRAY_LEN(bsv_mods), 0, 0, 0, 0, 0, 0 };

#define BSV_FILTER_W 130.0f

static const uikColumn_t bsv_columns[] =
{
	{ "",        14.0f, UIK_COL_CENTER | UIK_COL_DESC_FIRST },
	{ "Name",     0.0f, 0 },
	{ "Map",     84.0f, 0 },
	{ "Mode",    36.0f, UIK_COL_CENTER },
	{ "Mod",     44.0f, 0 },
	{ "Players", 46.0f, UIK_COL_RIGHT | UIK_COL_DESC_FIRST },
	{ "Ping",    34.0f, UIK_COL_RIGHT },
	{ "",        14.0f, UIK_COL_CENTER | UIK_COL_NOSORT },   /* grip (Favourites) */
};

/* Favourites tab: same places, the first column is the order 1, 2, 3.. */
static const uikColumn_t bsv_columnsFav[] =
{
	{ "#",       14.0f, UIK_COL_CENTER },
	{ "Name",     0.0f, 0 },
	{ "Map",     84.0f, 0 },
	{ "Mode",    36.0f, UIK_COL_CENTER },
	{ "Mod",     44.0f, 0 },
	{ "Players", 46.0f, UIK_COL_RIGHT | UIK_COL_DESC_FIRST },
	{ "Ping",    34.0f, UIK_COL_RIGHT },
	{ "",        14.0f, UIK_COL_CENTER | UIK_COL_NOSORT },
};

/* table columns */
#define BSV_COL_FAV      0
#define BSV_COL_NAME     1
#define BSV_COL_MAP      2
#define BSV_COL_MODE     3
#define BSV_COL_MOD      4
#define BSV_COL_PLAYERS  5
#define BSV_COL_PING     6
#define BSV_COL_GRIP     7   /* drawn in Favourites with the order sort only */
#define BSV_FAV_FRAMED   3   /* first favourites shown as main menu cards */

/* column -> BEUI_SORT_* (be_browserSort keeps its old numbers) */
static const int bsv_colSort[] =
{
	BEUI_SORT_FAVOURITE, BEUI_SORT_NAME, BEUI_SORT_MAP, BEUI_SORT_GAMETYPE,
	BEUI_SORT_MOD, BEUI_SORT_PLAYERS, BEUI_SORT_PING
};

static int BSV_SortToCol(int key)
{
	int i;

	for (i = 0; i < (int)ARRAY_LEN(bsv_colSort); i++)
	{
		if (bsv_colSort[i] == key)
		{
			return i;
		}
	}
	return BSV_COL_PING;
}

/* --------------------------------------------------------------------- */
/* helpers                                                               */
/* --------------------------------------------------------------------- */

/* favourite: gold solid star; not (yet): outline, gold while hovered */
static const vec4_t bsv_starGold = { 1.0f, 0.78f, 0.22f, 1.0f };

static void BSV_Star(float cx, float cy, float size, qboolean solid, const vec4_t color)
{
	static qhandle_t star;
	static qhandle_t starSolid;

	if (!star)
	{
		star = trap_R_RegisterShaderNoMip("gfx/be_ui/star");
		starSolid = trap_R_RegisterShaderNoMip("gfx/be_ui/star_solid");
	}
	UIK_Image(solid ? starSolid : star, cx - size * 0.5f, cy - size * 0.5f, size, size, color);
}

static void BSV_Connect(const char* addr)
{
	if (addr && addr[0])
	{
		trap_Cmd_ExecuteText(EXEC_APPEND, va("connect %s\n", addr));
	}
}

/* --------------------------------------------------------------------- */
/* serverstatus of the selected server                                   */
/* --------------------------------------------------------------------- */

/*
Asked when a row is clicked or chosen with the keyboard (after a pause, not for
every row passed), and only when the server has players.
The engine's status slots start unused and trap_LAN_ServerStatus alone never
sends anything for them; the "serverstatus" command takes a slot and sends
getstatus (as the classic favourite server panel does), the trap then
returns the answer.
*/
static void BSV_StatusRequest(const beuiServer_t* s)
{
	Q_strncpyz(bsv.statusAddr, s->addr, sizeof(bsv.statusAddr));
	bsv.keyAt = 0;
	bsv.numPlayers = 0;
	bsv.teamMode = qfalse;
	bsv.statusFailed = qfalse;

	if (s->clients <= 0)
	{
		/* nobody there: nothing to ask; asked again once players show up */
		bsv.statusDone = qtrue;
		bsv.statusEmpty = qtrue;
		return;
	}
	bsv.statusEmpty = qfalse;
	bsv.statusDone = qfalse;
	bsv.statusAt = uis.realtime;
	bsv.statusDeadline = uis.realtime + BSV_STATUS_TIME;
	trap_Cmd_ExecuteText(EXEC_NOW, va("serverstatus %s\n", s->addr));
}

/* team lists of the infostring (OSP / CPMA style servers) */
static char bsv_teamIds[3][128];

/*
Players_Red / Players_Blue: space separated numbers of the players in the
order of the player list of this same answer, counted from 1.
Score_Red / Score_Blue: team scores.
*/
static void BSV_ParseTeams(const char* status, int infoLen)
{
	static char info[BIG_INFO_STRING];
	const char* v;

	if (infoLen >= (int)sizeof(info))
	{
		infoLen = sizeof(info) - 1;
	}
	memcpy(info, status, infoLen);
	info[infoLen] = 0;

	bsv.teamMode = qfalse;
	bsv.teamScore[BSV_TEAM_RED] = bsv.teamScore[BSV_TEAM_BLUE] = -1;
	bsv_teamIds[BSV_TEAM_RED][0] = bsv_teamIds[BSV_TEAM_BLUE][0] = 0;
	bsv.timelimit = atoi(Info_ValueForKey(info, "timelimit"));
	bsv.fraglimit = atoi(Info_ValueForKey(info, "fraglimit"));
	bsv.capturelimit = atoi(Info_ValueForKey(info, "capturelimit"));

	if (atoi(Info_ValueForKey(info, "g_gametype")) < GT_TEAM)
	{
		return;
	}
	Q_strncpyz(bsv_teamIds[BSV_TEAM_RED], Info_ValueForKey(info, "Players_Red"), sizeof(bsv_teamIds[0]));
	Q_strncpyz(bsv_teamIds[BSV_TEAM_BLUE], Info_ValueForKey(info, "Players_Blue"), sizeof(bsv_teamIds[0]));
	v = Info_ValueForKey(info, "Score_Red");
	if (v[0])
	{
		bsv.teamScore[BSV_TEAM_RED] = atoi(v);
	}
	v = Info_ValueForKey(info, "Score_Blue");
	if (v[0])
	{
		bsv.teamScore[BSV_TEAM_BLUE] = atoi(v);
	}
	bsv.teamMode = (bsv_teamIds[BSV_TEAM_RED][0] || bsv_teamIds[BSV_TEAM_BLUE][0]) ? qtrue : qfalse;
}

static void BSV_AssignTeams(void)
{
	int team;
	int i;

	for (i = 0; i < bsv.numPlayers; i++)
	{
		bsv.players[i].team = BSV_TEAM_NONE;
	}
	if (!bsv.teamMode)
	{
		return;
	}
	for (team = BSV_TEAM_RED; team <= BSV_TEAM_BLUE; team++)
	{
		const char* p = bsv_teamIds[team];

		while (*p)
		{
			int n;

			while (*p == ' ')
			{
				p++;
			}
			if (!*p)
			{
				break;
			}
			n = atoi(p) - 1;
			if (n >= 0 && n < bsv.numPlayers)
			{
				bsv.players[n].team = team;
			}
			while (*p && *p != ' ')
			{
				p++;
			}
		}
	}
}

/*
The engine (CL_ServerStatusResponse) puts everything on one line:
  \key\value...\key\value  +  "\"  +  "\<score> <ping> "<name>"" per player
The infostring is walked pair by pair (a value may be empty, so a plain
search for a double backslash is not enough); the players start where a
key is empty. Names can not hold a backslash (the engine strips it).
*/
static void BSV_ParseStatus(const char* status)
{
	const char* p = status;

	bsv.numPlayers = 0;

	/* skip key/value pairs */
	while (*p == '\\')
	{
		if (p[1] == '\\' || !p[1])
		{
			break;      /* empty key: end of the infostring */
		}
		p = strchr(p + 1, '\\');          /* end of the key */
		if (!p)
		{
			return;
		}
		p = strchr(p + 1, '\\');          /* end of the value */
		if (!p)
		{
			return;     /* no players */
		}
	}
	if (p[0] != '\\' || p[1] != '\\')
	{
		return;
	}
	BSV_ParseTeams(status, (int)(p - status));
	p += 2;
	while (*p && bsv.numPlayers < BSV_MAX_PLAYERS)
	{
		beuiStatusPlayer_t* pl = &bsv.players[bsv.numPlayers];
		const char* end = strchr(p, '\\');
		const char* q;
		int         i;

		if (!end)
		{
			end = p + strlen(p);
		}

		pl->score = atoi(p);
		q = p;
		while (q < end && *q != ' ')
		{
			q++;
		}
		pl->ping = (q < end) ? atoi(q + 1) : 0;

		pl->name[0] = 0;
		q = strchr(p, '"');
		if (q && q < end)
		{
			q++;
			for (i = 0; q + i < end && q[i] != '"' && i < (int)sizeof(pl->name) - 1; i++)
			{
				pl->name[i] = q[i];
			}
			pl->name[i] = 0;
			bsv.numPlayers++;
		}

		if (!*end)
		{
			break;
		}
		p = end + 1;
	}
	BSV_AssignTeams();
}

static void BSV_StatusFrame(void)
{
	/* full answer: infostring + players; static, too big for the QVM stack */
	static char status[BIG_INFO_STRING];

	if (!bsv.statusAddr[0] || bsv.statusDone || uis.realtime < bsv.statusAt)
	{
		return;
	}
	if (uis.realtime > bsv.statusDeadline)
	{
		/* the engine slot is reused by the next request */
		bsv.statusDone = qtrue;
		bsv.statusFailed = qtrue;
		return;
	}
	if (trap_LAN_ServerStatus(bsv.statusAddr, status, sizeof(status)))
	{
		BSV_ParseStatus(status);
		bsv.statusDone = qtrue;
	}
}

/* --------------------------------------------------------------------- */
/* table cells                                                           */
/* --------------------------------------------------------------------- */

/* table header follows the sort of the current tab */
static void BSV_SyncSort(void)
{
	int      gm, maxPing, sortKey;
	qboolean e, f, desc;

	BEUI_SL_GetFilters(&gm, &e, &f, &maxPing, &sortKey, &desc);
	bsv.table.sortColumn = BSV_SortToCol(sortKey);
	bsv.table.sortDesc = desc;
}

/* Favourites sorted by their order (ascending): rows can be dragged */
static qboolean BSV_OrderSort(void)
{
	return (BEUI_SL_Source() == BEUI_SRC_FAVOURITES && bsv.table.sortColumn == BSV_COL_FAV &&
	        !bsv.table.sortDesc) ? qtrue : qfalse;
}

static void BSV_Cell(int row, int col, const uikRect_t* cell, qboolean selected, void* user)
{
	const beuiServer_t* s = BEUI_SL_Get(row);
	char   text[32];
	vec4_t c;
	qboolean dim;

	(void)user;
	if (!s)
	{
		return;
	}

	dim = (s->clients == 0 || s->ping <= 0) ? qtrue : qfalse;
	Vector4Copy(dim && !selected ? uik_theme.textDim : uik_theme.text, c);

	switch (col)
	{
		case BSV_COL_FAV:
			if (BEUI_SL_Source() == BEUI_SRC_FAVOURITES)
			{
				/* order in server1..; the first ones are the main menu cards */
				int fi = BEUI_SL_FavouriteIndex(s->addr);

				if (fi >= 0)
				{
					UIK_TableCellText(cell, va("%d", fi + 1),
					                  fi < BSV_FAV_FRAMED ? uik_theme.accent : uik_theme.textDim, UIK_COL_CENTER);
				}
			}
			else if (s->favourite)
			{
				BSV_Star(cell->x + cell->w * 0.5f, cell->y + cell->h * 0.5f, 10.0f, qtrue, bsv_starGold);
			}
			else if (selected)
			{
				/* hint: the star column is clickable */
				BSV_Star(cell->x + cell->w * 0.5f, cell->y + cell->h * 0.5f, 10.0f, qfalse, uik_theme.textDim);
			}
			break;

		case 1:
			UIK_TableCellText(cell, dim && !selected ? s->nameClean : s->name, c, UIK_COL_MATCH);
			break;

		case BSV_COL_MOD:
			UIK_TableCellText(cell, s->game, selected ? uik_theme.text : uik_theme.textDim, UIK_COL_MATCH);
			break;

		case BSV_COL_MAP:
			UIK_TableCellText(cell, s->map, c, UIK_COL_MATCH);
			break;

		case BSV_COL_MODE:
			UIK_TableCellText(cell, BEUI_GametypeName(s->gametype), c, UIK_COL_CENTER);
			break;

		case BSV_COL_PLAYERS:
			Com_sprintf(text, sizeof(text), "%d/%d", s->clients, s->maxClients);
			UIK_TableCellText(cell, text, c, UIK_COL_RIGHT);
			break;

		case BSV_COL_PING:
			BEUI_PingColor(s->ping, c);
			UIK_TableCellText(cell, s->ping > 0 ? va("%d", s->ping) : "---", c, UIK_COL_RIGHT);
			break;

		case BSV_COL_GRIP:
		if (BSV_OrderSort())
		{
			/* three bars: grab and drag to reorder */
			qboolean held = (bsv.dragAddr[0] && !Q_stricmp(bsv.dragAddr, s->addr)) ? qtrue : qfalse;
			qboolean over = (UIK_MouseX() >= cell->x && UIK_MouseX() < cell->x + cell->w &&
			                 UIK_MouseY() >= cell->y && UIK_MouseY() < cell->y + cell->h) ? qtrue : qfalse;
			const float* gc = (held || over) ? uik_theme.highlight : uik_theme.textDim;
			float gx = cell->x + cell->w * 0.5f - 4.0f;
			float gy = cell->y + cell->h * 0.5f;

			UIK_FillRect(gx, gy - 3.0f, 8.0f, 1.0f, gc);
			UIK_FillRect(gx, gy - 0.5f, 8.0f, 1.0f, gc);
			UIK_FillRect(gx, gy + 2.0f, 8.0f, 1.0f, gc);
			break;
		}
	}
}

/* Favourites tab: frame around the first favourites (the main menu cards),
   grip drag to reorder them; r is the table rect */
static void BSV_FavDrag(const uikRect_t* r)
{
	uikRect_t body;
	int       rows = BEUI_SL_NumShown();
	int       framed = 0;
	int       i;

	body.x = r->x;
	body.y = r->y + UIK_TABLE_HEADER_H;
	body.w = r->w - UIK_SCROLLBAR_SPACE;
	body.h = r->h - UIK_TABLE_HEADER_H;

	if (!BSV_OrderSort())
	{
		bsv.dragAddr[0] = 0;
		return;
	}

	UIK_PushClip(body.x, body.y, body.w, body.h);

	/* the top rows are favourites #1..#3 (the tab is in server1.. order) */
	for (i = 0; i < rows && i < BSV_FAV_FRAMED; i++)
	{
		const beuiServer_t* s = BEUI_SL_Get(i);

		if (!s || BEUI_SL_FavouriteIndex(s->addr) >= BSV_FAV_FRAMED)
		{
			break;
		}
		framed++;
	}
	if (framed > 0)
	{
		vec4_t fc;

		Vector4Copy(uik_theme.accent, fc);
		fc[3] *= 0.5f;
		UIK_DrawFrame(body.x, body.y - bsv.table.scroll, body.w, framed * BSV_ROW_H, 0.5f, fc);
	}

	/* grab */
	if (bsv.table.clickedCol == BSV_COL_GRIP && bsv.table.clickedRow >= 0)
	{
		const beuiServer_t* s = BEUI_SL_Get(bsv.table.clickedRow);

		if (s)
		{
			Q_strncpyz(bsv.dragAddr, s->addr, sizeof(bsv.dragAddr));
		}
	}

	if (bsv.dragAddr[0])
	{
		float my = UIK_MouseY();
		float pos = (my - body.y + bsv.table.scroll) / BSV_ROW_H;
		int   slot = (int)(pos + 0.5f);   /* drop before row `slot` */
		qboolean inside = (UIK_MouseX() >= r->x && UIK_MouseX() < r->x + r->w &&
		                   my >= r->y && my < r->y + r->h + BSV_ROW_H) ? qtrue : qfalse;

		if (slot < 0) slot = 0;
		if (slot > rows) slot = rows;

		/* near the edges: scroll */
		if (my < body.y + BSV_ROW_H)
		{
			bsv.table.target -= BSV_ROW_H * 0.5f;
		}
		else if (my > body.y + body.h - BSV_ROW_H)
		{
			bsv.table.target += BSV_ROW_H * 0.5f;
		}

		if (UIK_KeyPressed(K_ESCAPE))
		{
			bsv.dragAddr[0] = 0;
		}
		else if (UIK_MouseDown(0))
		{
			UIK_FillRect(body.x, body.y + slot * BSV_ROW_H - bsv.table.scroll - 0.25f, body.w, 0.5f, uik_theme.accent);
		}
		else
		{
			/* released: move before row `slot` (or after the last one) */
			if (inside && rows > 0)
			{
				const beuiServer_t* t = BEUI_SL_Get(slot < rows ? slot : rows - 1);

				if (t && Q_stricmp(t->addr, bsv.dragAddr))
				{
					BEUI_SL_MoveFavourite(bsv.dragAddr, t->addr, slot >= rows ? qtrue : qfalse);
					trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
				}
			}
			Q_strncpyz(bsv.selAddr, bsv.dragAddr, sizeof(bsv.selAddr));
			bsv.dragAddr[0] = 0;
		}
	}
	UIK_PopClip();
}

/*
Team colors as the game shows them (cg_redTeamColor / cg_blueTeamColor), see
BE_TeamColorsFrom (the same in cgame). Spectators: gray.
*/
void BEUI_TeamBase(int team, vec3_t out)
{
	vec4_t c;
	char   dummy[64];

	if (BEUI_ColorGet(team == BSV_TEAM_RED ? "cg_redTeamColor" : "cg_blueTeamColor", c, dummy, sizeof(dummy)))
	{
		VectorCopy(c, out);
	}
	else if (team == BSV_TEAM_RED)
	{
		VectorSet(out, 1.0f, 0.0f, 0.0f);
	}
	else
	{
		VectorSet(out, 0.0f, 0.0f, 1.0f);
	}
}

void BEUI_TeamColors(int team, vec4_t text, vec4_t bg)
{
	vec3_t base;

	if (team == BSV_TEAM_NONE)
	{
		Vector4Set(text, 0.75f, 0.75f, 0.75f, 1.0f);
		Vector4Set(bg, 0.5f, 0.5f, 0.5f, 0.22f);
		return;
	}
	BEUI_TeamBase(team, base);
	BE_TeamColorsFrom(base, 0.32f, text, bg);
}

/* "RED ........ score" over a team column (demo card, server browser) */
void BEUI_TeamHeader(int team, int score, float x, float y, float w)
{
	vec4_t fg, bg;

	BEUI_TeamColors(team, fg, bg);
	UIK_RoundRect(UIK_RR_ROW, x, y, w, BEUI_TEAM_HEAD_H, bg, NULL);
	UIK_Text(x + 5.0f, y + BEUI_TEAM_HEAD_H * 0.5f, team == BSV_TEAM_RED ? "RED" : "BLUE", UIK_TEXT_SMALL, fg, UIK_VCENTER);
	if (score >= 0)
	{
		UIK_Text(x + w - 5.0f, y + BEUI_TEAM_HEAD_H * 0.5f, va("%d", score), UIK_TEXT_NORMAL, fg, UIK_ALIGN_RIGHT | UIK_VCENTER);
	}
}

/* icon 0: no place for it; extra (ping) goes after the score, at the right edge; may be NULL */
void BEUI_TeamRow(float x, float y, float w, qhandle_t icon, const char* name, const char* score, qboolean scored,
                  const char* extra, const float* extraColor, qboolean own)
{
	const float h  = BEUI_TEAM_ROW_H;
	const float sw = UIK_TextWidth(score, UIK_TEXT_SMALL);
	const float nx = icon ? x + 13.0f : x + 4.0f;
	float       ew = 0.0f;

	if (own)
	{
		UIK_SelectRow(x, y, w, h);
	}
	if (icon)
	{
		UIK_Image(icon, x + 1.0f, y + 1.0f, 9.0f, 9.0f, NULL);
	}
	if (extra && extra[0])
	{
		ew = UIK_TextWidth("999", UIK_TEXT_SMALL) + 6.0f;   /* 3 digits: the score does not move with the ping */
		UIK_Text(x + w - 2.0f, y + h * 0.5f, extra, UIK_TEXT_SMALL,
		         extraColor ? extraColor : uik_theme.textDim, UIK_ALIGN_RIGHT | UIK_VCENTER);
	}
	UIK_PushClip(nx, y, x + w - 4.0f - sw - ew - nx, h);
	UIK_Text(nx, y + h * 0.5f, name, UIK_TEXT_SMALL, uik_theme.text, UIK_VCENTER);
	UIK_PopClip();
	UIK_Text(x + w - 2.0f - ew, y + h * 0.5f, score, UIK_TEXT_SMALL, scored ? uik_theme.value : uik_theme.textDim,
	         UIK_ALIGN_RIGHT | UIK_VCENTER);
}

/* --------------------------------------------------------------------- */
/* card: picture and three lines, three tiles (demo card, server card)   */
/* --------------------------------------------------------------------- */

/* title NULL: the caller draws it at BEUI_CardTitlePos; returns the y under the head */
float BEUI_CardHead(qhandle_t shot, const char* title, const char* line2, const char* line3, const char* line4,
                    float x, float y, float w)
{
	const float tx = x + BEUI_CARD_SHOT_W + 7.0f;
	const float tw = x + w - tx;

	UIK_FillRect(x, y, BEUI_CARD_SHOT_W, BEUI_CARD_SHOT_H, uik_theme.fieldBg);
	UIK_Image(shot, x, y, BEUI_CARD_SHOT_W, BEUI_CARD_SHOT_H, NULL);
	UIK_DrawFrame(x, y, BEUI_CARD_SHOT_W, BEUI_CARD_SHOT_H, 1.0f, uik_theme.panelBorder);
	if (title)
	{
		UIK_PushClip(tx, y, tw, 20.0f);
		UIK_Text(tx, y + 8.0f, title, UIK_TEXT_LARGE, uik_theme.title, UIK_SHADOW | UIK_VCENTER);
		UIK_PopClip();
	}
	UIK_PushClip(tx, y + 18.0f, tw, 42.0f);
	if (line2)
	{
		UIK_Text(tx, y + 25.0f, line2, UIK_TEXT_SMALL, uik_theme.value, UIK_VCENTER);
	}
	if (line3)
	{
		UIK_Text(tx, y + 37.0f, line3, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	}
	if (line4)
	{
		UIK_Text(tx, y + 49.0f, line4, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	}
	UIK_PopClip();
	return y + BEUI_CARD_SHOT_H + 6.0f;
}

void BEUI_CardTitlePos(float x, float y, float w, float* tx, float* ty, float* tw)
{
	*tx = x + BEUI_CARD_SHOT_W + 7.0f;
	*ty = y + 8.0f;
	*tw = x + w - *tx;
}

/* tiles side by side: small label over the value; returns the y under them */
float BEUI_CardTiles(const beuiCardTile_t* tiles, int n, float x, float y, float w)
{
	const float gap = 4.0f;
	const float tw  = (w - gap * (n - 1)) / n;
	int         i;

	for (i = 0; i < n; i++)
	{
		const float tx = x + i * (tw + gap);

		UIK_RoundRect(UIK_RR_ROW, tx, y, tw, BEUI_CARD_TILE_H, uik_theme.fieldBg, NULL);
		UIK_PushClip(tx + 2.0f, y, tw - 4.0f, BEUI_CARD_TILE_H);
		UIK_Text(tx + 6.0f, y + 7.0f, tiles[i].label, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
		UIK_Text(tx + 6.0f, y + 18.0f, tiles[i].value, UIK_TEXT_NORMAL,
		         tiles[i].color ? tiles[i].color : uik_theme.value, UIK_VCENTER);
		UIK_PopClip();
	}
	return y + BEUI_CARD_TILE_H + 6.0f;
}

/* players of a team (or all: team < 0), by score, while they fit above bottom */
static int bsv_order[BSV_MAX_PLAYERS];

static int QDECL BSV_ScoreCompare(const void* a, const void* b)
{
	const int ia = *(const int*)a;
	const int ib = *(const int*)b;

	if (bsv.players[ia].score != bsv.players[ib].score)
	{
		return bsv.players[ib].score - bsv.players[ia].score;
	}
	return ia - ib;
}

static float BSV_PlayerRows(int team, float x, float y, float w, float bottom, int* hidden)
{
	int i, n = 0;

	for (i = 0; i < bsv.numPlayers; i++)
	{
		if (team < 0 || bsv.players[i].team == team)
		{
			bsv_order[n++] = i;
		}
	}
	qsort(bsv_order, n, sizeof(bsv_order[0]), BSV_ScoreCompare);
	for (i = 0; i < n; i++)
	{
		const beuiStatusPlayer_t* pl = &bsv.players[bsv_order[i]];
		char   score[16];
		char   ping[16];
		vec4_t pc;

		if (y + BEUI_TEAM_ROW_H > bottom)
		{
			*hidden += n - i;
			break;
		}
		Com_sprintf(score, sizeof(score), "%d", pl->score);
		if (pl->ping)
		{
			Com_sprintf(ping, sizeof(ping), "%d", pl->ping);
		}
		else
		{
			Q_strncpyz(ping, "bot", sizeof(ping));
		}
		BEUI_PingColor(pl->ping, pc);
		pc[3] *= 0.75f;
		BEUI_TeamRow(x, y, w, 0, pl->name, score, qtrue, ping, pc, qfalse);
		y += BEUI_TEAM_ROW_H;
	}
	return y;
}

/* --------------------------------------------------------------------- */
/* side panel                                                            */
/* --------------------------------------------------------------------- */

/* name in the width w, see BSV_NAME_* */
static void BSV_DrawName(float x, float cy, float w, const beuiServer_t* s)
{
	char  text[sizeof(s->name)];
	float extra;
	float shift = 0.0f;
	int   len;
	int   move;
	int   t;

	if (Q_stricmp(bsv.nameAddr, s->addr))
	{
		Q_strncpyz(bsv.nameAddr, s->addr, sizeof(bsv.nameAddr));
		bsv.nameStart = uis.realtime;
	}
	/* spaces at the end are not worth scrolling to */
	Q_strncpyz(text, s->name, sizeof(text));
	for (len = strlen(text); len > 0 && text[len - 1] == ' '; len--)
	{
		text[len - 1] = 0;
	}
	/* the shadow and the last letter go a little over the width */
	extra = UIK_TextWidthDrawn(text, UIK_TEXT_NORMAL) + 2.0f - w;
	if (extra > 0.0f)
	{
		move = (int)(extra / BSV_NAME_SPEED * 1000.0f) + 1;
		t = (uis.realtime - bsv.nameStart) % (BSV_NAME_HOLD + move + BSV_NAME_END + BSV_NAME_BACK);
		if (t < BSV_NAME_HOLD)
		{
			shift = 0.0f;
		}
		else if ((t -= BSV_NAME_HOLD) < move)
		{
			shift = extra * t / move;
		}
		else if ((t -= move) < BSV_NAME_END)
		{
			shift = extra;
		}
		else
		{
			t -= BSV_NAME_END;
			shift = extra * (BSV_NAME_BACK - t) / BSV_NAME_BACK;
		}
	}
	UIK_PushClip(x, cy - 8.0f, w, 16.0f);
	UIK_Text(x - shift, cy, text, UIK_TEXT_NORMAL, colorWhite, UIK_VCENTER | UIK_SHADOW);
	UIK_PopClip();
}

static void BSV_DrawSide(float x, float y, float w, float h)
{
	const beuiServer_t* s;
	uikRect_t r;
	float     cy;
	int       i;

	UIK_RoundRect(UIK_RR_PANEL, x, y, w, h, uik_theme.panelBg, NULL);

	s = BEUI_SL_Get(bsv.table.selected);
	if (!s)
	{
		UIK_Text(x + w * 0.5f, y + 60.0f, "Select a server", UIK_TEXT_NORMAL, uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
		return;
	}

	/* head: map picture, name, map, mode / mod / address */
	if (Q_stricmp(bsv.shotMap, s->map))
	{
		Q_strncpyz(bsv.shotMap, s->map, sizeof(bsv.shotMap));
		bsv.shot = trap_R_RegisterShaderNoMip(va("levelshots/%s", s->map));
	}
	{
		const float    cx = x + 8.0f;
		const float    cw = w - 16.0f;
		const qboolean known = (bsv.statusDone && !bsv.statusFailed && !Q_stricmp(bsv.statusAddr, s->addr)) ? qtrue : qfalse;
		char           line3[64];
		char           line4[96];
		char           players[16];
		char           ping[16];
		char           limit[24];
		vec4_t         pingColor;
		beuiCardTile_t tiles[3];
		float          tx, ty, tw;

		/* map; mode and mod; address */
		Com_sprintf(line3, sizeof(line3), "%s  %s", BEUI_GametypeName(s->gametype), s->game);
		Com_sprintf(line4, sizeof(line4), "%s%s", s->addr, s->needPass ? "  password" : "");
		cy = BEUI_CardHead(bsv.shot ? bsv.shot : bsv.unknownMap, NULL, s->map, line3, line4, cx, y + 8.0f, cw);
		BEUI_CardTitlePos(cx, y + 8.0f, cw, &tx, &ty, &tw);
		BSV_DrawName(tx, ty, tw, s);

		/* players, ping, limit (the limit comes with the players) */
		Com_sprintf(players, sizeof(players), "%d / %d", s->clients, s->maxClients);
		if (s->ping > 0)
		{
			Com_sprintf(ping, sizeof(ping), "%d ms", s->ping);
		}
		else
		{
			Q_strncpyz(ping, "---", sizeof(ping));
		}
		BEUI_PingColor(s->ping, pingColor);
		if (!known)
		{
			Q_strncpyz(limit, "-", sizeof(limit));
		}
		else if (bsv.timelimit > 0)
		{
			Com_sprintf(limit, sizeof(limit), "%d min", bsv.timelimit);
		}
		else if (s->gametype >= GT_CTF && bsv.capturelimit > 0)
		{
			Com_sprintf(limit, sizeof(limit), "%d caps", bsv.capturelimit);
		}
		else if (bsv.fraglimit > 0)
		{
			Com_sprintf(limit, sizeof(limit), "%d frags", bsv.fraglimit);
		}
		else
		{
			Q_strncpyz(limit, "none", sizeof(limit));
		}
		tiles[0].label = "players";
		tiles[0].value = players;
		tiles[0].color = NULL;
		tiles[1].label = "ping";
		tiles[1].value = ping;
		tiles[1].color = s->ping > 0 ? pingColor : uik_theme.textDim;
		tiles[2].label = "limit";
		tiles[2].value = limit;
		tiles[2].color = NULL;
		cy = BEUI_CardTiles(tiles, 3, cx, cy, cw);
	}

	/* players: as the team columns of the demo card */
	{
		const float px = x + 8.0f;
		const float pw = w - 16.0f;
		const float bottom = y + h - 28.0f - 11.0f;   /* above the buttons, room for "+N more" */
		const char* msg = NULL;
		int         hidden = 0;
		int         spectators = 0;

		if (Q_stricmp(bsv.statusAddr, s->addr))
		{
			/* not asked for this server (yet) */
			msg = s->clients <= 0 ? "empty" : (bsv.keyAt ? "..." : "click the server to see players");
		}
		else if (!bsv.statusDone)
		{
			msg = "...";
		}
		else if (bsv.statusFailed)
		{
			msg = "no answer";
		}
		else if (!bsv.numPlayers)
		{
			msg = "empty";
		}

		if (msg)
		{
			UIK_Text(px, cy + 5.0f, msg, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
		}
		else if (bsv.teamMode)
		{
			const float cw = (pw - 6.0f) * 0.5f;
			float       yr, yb;

			BEUI_TeamHeader(BSV_TEAM_RED, bsv.teamScore[BSV_TEAM_RED], px, cy, cw);
			BEUI_TeamHeader(BSV_TEAM_BLUE, bsv.teamScore[BSV_TEAM_BLUE], px + cw + 6.0f, cy, cw);
			yr = BSV_PlayerRows(BSV_TEAM_RED, px, cy + BEUI_TEAM_HEAD_H + 2.0f, cw, bottom, &hidden);
			yb = BSV_PlayerRows(BSV_TEAM_BLUE, px + cw + 6.0f, cy + BEUI_TEAM_HEAD_H + 2.0f, cw, bottom, &hidden);
			cy = yr > yb ? yr : yb;
			for (i = 0; i < bsv.numPlayers; i++)
			{
				if (bsv.players[i].team == BSV_TEAM_NONE)
				{
					spectators++;
				}
			}
		}
		else
		{
			uikRect_t tr;

			tr.x = px;
			tr.y = cy;
			tr.w = pw;
			tr.h = 12.0f;
			BEUI_DrawGroupTitle("PLAYERS", &tr);
			cy = BSV_PlayerRows(-1, px, cy + 14.0f, pw, bottom, &hidden);
		}
		if (hidden || spectators)
		{
			char more[64];

			more[0] = 0;
			if (hidden)
			{
				Q_strcat(more, sizeof(more), va("+%d more   ", hidden));
			}
			if (spectators)
			{
				Q_strcat(more, sizeof(more), va("%d spectator%s", spectators, spectators > 1 ? "s" : ""));
			}
			UIK_Text(px, cy + 6.0f, more, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
		}
	}

	/* favourite + FIGHT: at the bottom of the panel, on the line of BACK */
	r.x = x + 4.0f;
	r.y = y + h - 24.0f;
	r.w = 24.0f;
	r.h = 20.0f;
	{
		uikId_t starId = UIK_Id("sidefav");
		qboolean clicked = UIK_ClickNav(starId, &r);
		qboolean hot = UIK_IsHotNav(starId);

		UIK_RoundRect(UIK_RR_BUTTON, r.x, r.y, r.w, r.h, UIK_FADE(hot, uik_theme.buttonBg, uik_theme.buttonHotBg),
		              UIK_HOT(hot, uik_theme.accent));
		BSV_Star(r.x + r.w * 0.5f, r.y + r.h * 0.5f, 16.0f, s->favourite,
		         (s->favourite || hot) ? bsv_starGold : uik_theme.textDim);
		UIK_TooltipArea(&r, s->favourite
		                ? "Favourite server. Click to remove it from Favourites."
		                : "Add this server to Favourites (the Favourites tab, also seen by the classic menu).");
		if (clicked)
		{
			BEUI_SL_ToggleFavourite(s->addr);
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		}
	}
	r.x += r.w + 4.0f;
	r.w = x + w - 4.0f - r.x;
	if (UIK_Button("FIGHT", &r, UIK_TEXT_LARGE))
	{
		BSV_Connect(s->addr);
	}
}

/* --------------------------------------------------------------------- */
/* screen                                                                */
/* --------------------------------------------------------------------- */

static void BSV_Init(void)
{
	memset(&bsv, 0, sizeof(bsv));
	bsv.unknownMap = trap_R_RegisterShaderNoMip("menu/art/unknownmap");
	bsv.table.selected = 0;
	BEUI_SL_Open();
	BSV_SyncSort();
}

static void BSV_DrawFilters(float x0, float x1, float y)
{
	int      gm;
	int      maxPing;
	int      sortKey;
	int      delta;
	qboolean showEmpty;
	qboolean showFull;
	qboolean sortDesc;
	float    x;
	float    w;
	uikRect_t r;

	BEUI_SL_GetFilters(&gm, &showEmpty, &showFull, &maxPing, &sortKey, &sortDesc);

	/* the lists write the cvars */
	x = x0;
	UIK_InlineCvarFilter("be_browserGametypes", &bsv_gametypeSet, x, y, BSV_FILTER_W);
	gm = (int)trap_Cvar_VariableValue("be_browserGametypes");
	x += BSV_FILTER_W + 6.0f;
	UIK_InlineCvarFilter("be_browserMods", &bsv_modSet, x, y, BSV_FILTER_W);
	BEUI_SL_SetModFilter((int)trap_Cvar_VariableValue("be_browserMods"));
	x += BSV_FILTER_W + 3.0f;

	x += 8.0f;
	if (UIK_Chip("Empty", showEmpty, x, y, &w))
	{
		showEmpty = !showEmpty;
	}
	x += w + 3.0f;
	if (UIK_Chip("Full", showFull, x, y, &w))
	{
		showFull = !showFull;
	}
	x += w + 11.0f;

	UIK_Text(x, y + 7.0f, "Max ping", UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	x += UIK_TextWidth("Max ping", UIK_TEXT_SMALL) + 4.0f;
	r.x = x;
	r.y = y;
	r.w = 56.0f;
	r.h = 14.0f;
	delta = UIK_Stepper("maxping", va("%d", maxPing), &r);
	if (delta)
	{
		maxPing += delta * 50;
		if (maxPing < 50) maxPing = 50;
		if (maxPing > 999) maxPing = 999;
	}

	BEUI_SL_SetFilters(gm, showEmpty, showFull, maxPing);

	UIK_Text(x1, y + 7.0f, va("%d / %d", BEUI_SL_NumShown(), BEUI_SL_NumTotal()), UIK_TEXT_SMALL,
	         uik_theme.textDim, UIK_ALIGN_RIGHT | UIK_VCENTER);
}

static void BSV_Draw(void)
{
	const beuiServer_t* sel;
	uikRect_t r;
	float     x0;
	float     x1;
	float     y;
	float     tableX1;
	float     sideW;
	int       source;
	char      prevSearch[64];

	BEUI_SL_Frame();
	BSV_StatusFrame();

	/* same edges as the other screens; the table takes what the side panel leaves */
	x0 = BEUI_X0();
	x1 = BEUI_X1();

	/* hotkeys */
	if (UIK_KeyPressed(K_F5))
	{
		BEUI_SL_Refresh();
	}
	if (UIK_CtrlDown() && (UIK_KeyPressed('f') || UIK_KeyPressed('F')))
	{
		UIK_SetFocus(UIK_Id("search"));
	}

	/* row 1: title + actions */
	UIK_Text(x0, 18.0f, "SERVERS", UIK_TEXT_TITLE, uik_theme.title, UIK_SHADOW | UIK_VCENTER);
	r.w = 70.0f;
	r.h = 18.0f;
	r.y = 9.0f;
	r.x = x1 - r.w;
	if (UIK_Button(BEUI_SL_Refreshing() ? "Stop" : "Refresh", &r, UIK_TEXT_NORMAL))
	{
		if (BEUI_SL_Refreshing())
		{
			/* stopping keeps what answered so far */
			BEUI_SL_Stop();
		}
		else
		{
			BEUI_SL_Refresh();
		}
	}
	r.x -= r.w + 4.0f;
	if (UIK_Button("Specify", &r, UIK_TEXT_NORMAL))
	{
		bsv.specifyOpen = !bsv.specifyOpen;
		if (bsv.specifyOpen)
		{
			UIK_SetFocus(UIK_Id("specify"));
		}
	}
	r.x -= r.w + 4.0f;
	if (UIK_Button("Create", &r, UIK_TEXT_NORMAL))
	{
		BEUI_OpenCreateServer();
		return;
	}

	/* Favourites: [x] Show * in Menu (be_mainMenuFavs, also in Settings) */
	if (BEUI_SL_Source() == BEUI_SRC_FAVOURITES)
	{
		uikRect_t cb;
		uikId_t   cbId = UIK_Id("showInMenu");
		qboolean  on = be_mainMenuFavs.integer ? qtrue : qfalse;
		qboolean  hot;
		float     wShow = UIK_TextWidth("Show", UIK_TEXT_NORMAL);
		float     wIn = UIK_TextWidth("in Menu", UIK_TEXT_NORMAL);
		float     cy = r.y + r.h * 0.5f;
		float     tx;

		cb.w = 10.0f + 6.0f + wShow + 4.0f + 12.0f + 4.0f + wIn;
		cb.h = r.h;
		cb.x = r.x - 12.0f - cb.w;
		cb.y = r.y;
		if (UIK_ClickNav(cbId, &cb))
		{
			on = !on;
			UIK_CvarSetValue("be_mainMenuFavs", on ? 1.0f : 0.0f);
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		}
		hot = UIK_IsHotNav(cbId);
		UIK_TooltipArea(&cb, "Show the first 3 favourites as cards in the main menu (be_mainMenuFavs).");
		UIK_CheckBoxMark(cbId, cb.x, cy, on, hot);
		tx = cb.x + 16.0f;
		UIK_Text(tx, cy, "Show", UIK_TEXT_NORMAL, UIK_HOT(hot, uik_theme.text), UIK_VCENTER);
		tx += wShow + 4.0f;
		BSV_Star(tx + 6.0f, cy, 12.0f, qtrue, bsv_starGold);
		tx += 12.0f + 4.0f;
		UIK_Text(tx, cy, "in Menu", UIK_TEXT_NORMAL, UIK_HOT(hot, uik_theme.text), UIK_VCENTER);
	}

	/* row 2: search + source */
	y = 34.0f;
	source = BEUI_SL_Source();
	r.w = 210.0f;
	r.x = x1 - r.w;
	r.y = y;
	r.h = BSV_CTRL_H;
	if (UIK_Segmented("source", bsv_sources, BEUI_SRC_COUNT, &source, &r))
	{
		BEUI_SL_SetSource(source);
		BSV_SyncSort();
		bsv.keyAt = 0;
		bsv.table.selected = 0;
		bsv.table.scroll = bsv.table.target = 0.0f;
	}
	Q_strncpyz(prevSearch, bsv.search, sizeof(prevSearch));
	r.w = r.x - 8.0f - x0;
	r.x = x0;
	UIK_SearchField("search", bsv.search, sizeof(bsv.search), &r, "Search name, map, address, mod   (Ctrl+F)");
	if (strcmp(prevSearch, bsv.search))
	{
		BEUI_SL_SetSearch(bsv.search);
		bsv.table.scroll = bsv.table.target = 0.0f;
	}

	/* row 3: filters */
	y += BSV_CTRL_H + 6.0f;
	BSV_DrawFilters(x0, x1, y);
	y += 14.0f + 6.0f;

	/* specify */
	if (bsv.specifyOpen)
	{
		UIK_Text(x0, y + 8.0f, "Address", UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
		r.x = x0 + 44.0f;
		r.y = y;
		r.w = 220.0f;
		r.h = BSV_CTRL_H;
		UIK_TextField("specify", bsv.specifyAddr, sizeof(bsv.specifyAddr), &r, "ip:port");
		r.x += r.w + 4.0f;
		r.w = 70.0f;
		if (UIK_Button("Connect", &r, UIK_TEXT_NORMAL))
		{
			BSV_Connect(bsv.specifyAddr);
		}
		r.x += r.w + 4.0f;
		r.w = 22.0f;
		{
			/* star toggle, same as next to FIGHT */
			uikId_t  favId = UIK_Id("specifyfav");
			qboolean fav = BEUI_SL_IsFavourite(bsv.specifyAddr);
			qboolean hot;

			if (UIK_ClickNav(favId, &r) && bsv.specifyAddr[0])
			{
				BEUI_SL_ToggleFavourite(bsv.specifyAddr);
				fav = !fav;
				trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
			}
			hot = UIK_IsHotNav(favId);
			UIK_RoundRect(UIK_RR_BUTTON, r.x, r.y, r.w, r.h, UIK_FADE(hot, uik_theme.buttonBg, uik_theme.buttonHotBg),
			              UIK_HOT(hot, uik_theme.accent));
			BSV_Star(r.x + r.w * 0.5f, r.y + r.h * 0.5f, 12.0f, fav, (fav || hot) ? bsv_starGold : uik_theme.textDim);
			UIK_TooltipArea(&r, fav ? "Favourite server. Click to remove it from Favourites."
			                : "Add this address to Favourites.");
		}
		y += BSV_CTRL_H + 6.0f;
	}

	/* table */
	sideW = (x1 - x0) * 0.4f;
	sideW = sideW < BSV_SIDE_MIN_W ? BSV_SIDE_MIN_W : sideW > BSV_SIDE_MAX_W ? BSV_SIDE_MAX_W : sideW;
	tableX1 = x1 - sideW - BSV_GAP;
	bsv.table.selected = bsv.selAddr[0] ? BEUI_SL_Find(bsv.selAddr) : bsv.table.selected;
	if (bsv.table.selected < 0)
	{
		bsv.table.selected = 0;
	}

	r.x = x0;
	r.y = y;
	r.w = tableX1 - x0;
	r.h = 446.0f - y;
	UIK_RoundRect(UIK_RR_PANEL, r.x, r.y, r.w, r.h, uik_theme.panelBg, NULL);
	{
		qboolean favTab = (source == BEUI_SRC_FAVOURITES) ? qtrue : qfalse;
		int      before = bsv.table.selected;

		UIK_SetMatch(bsv.search);
		if (favTab)
		{
			UIK_Table("servers", &r, bsv_columnsFav, ARRAY_LEN(bsv_columnsFav), BEUI_SL_NumShown(), BSV_ROW_H,
			          BSV_Cell, NULL, &bsv.table);
			BSV_FavDrag(&r);
		}
		else
		{
			bsv.dragAddr[0] = 0;
			UIK_Table("servers", &r, bsv_columns, ARRAY_LEN(bsv_columns), BEUI_SL_NumShown(), BSV_ROW_H,
			          BSV_Cell, NULL, &bsv.table);
		}
		UIK_SetMatch(NULL);
		/* arrows, PgUp / PgDn, Home / End (not a list that became shorter) */
		if (bsv.table.selected != before && bsv.table.clickedRow < 0 && before < BEUI_SL_NumShown())
		{
			bsv.keyAt = uis.realtime + BSV_STATUS_DELAY;
		}
	}

	if (bsv.table.sortChanged)
	{
		BEUI_SL_SetSort(bsv_colSort[bsv.table.sortColumn], bsv.table.sortDesc);
	}

	sel = BEUI_SL_Get(bsv.table.selected);
	if (sel)
	{
		Q_strncpyz(bsv.selAddr, sel->addr, sizeof(bsv.selAddr));
		if (bsv.table.clickedRow >= 0 && bsv.table.clickedRow == bsv.table.selected &&
		        bsv.table.clickedCol != BSV_COL_FAV && bsv.table.clickedCol != BSV_COL_GRIP)
		{
			/* every click asks again (fresh scores) */
			BSV_StatusRequest(sel);
		}
		else if (bsv.keyAt && uis.realtime >= bsv.keyAt)
		{
			bsv.keyAt = 0;
			if (Q_stricmp(bsv.statusAddr, sel->addr) || (bsv.statusEmpty && sel->clients > 0))
			{
				BSV_StatusRequest(sel);
			}
		}
		else if (!bsv.keyAt && sel->ping > 0 &&
		         (Q_stricmp(bsv.statusAddr, sel->addr) || (bsv.statusEmpty && sel->clients > 0)))
		{
			/* the focus is on a server whose players were not asked (another tab, a new
			   list, the first answer came only now): ask after the usual pause, no click needed */
			bsv.keyAt = uis.realtime + BSV_STATUS_DELAY;
		}

		if (bsv.table.clickedCol == BSV_COL_FAV && bsv.table.clickedRow == bsv.table.selected &&
		        source != BEUI_SRC_FAVOURITES)
		{
			BEUI_SL_ToggleFavourite(sel->addr);
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		}
		else if (bsv.table.activated >= 0 && bsv.table.clickedCol != BSV_COL_GRIP && !bsv.dragAddr[0])
		{
			BSV_Connect(sel->addr);
		}
	}

	/* side panel */
	/* down to the bottom of BACK: the buttons in it are on that line */
	BSV_DrawSide(tableX1 + BSV_GAP, y, sideW, 476.0f - y);

	/* footer */
	r.x = x0;
	r.y = 452.0f;
	r.w = 80.0f;
	r.h = 20.0f;
	if (UIK_Button("BACK", &r, UIK_TEXT_LARGE))
	{
		UIK_PopScreen();
		return;
	}

	if (BEUI_SL_Refreshing())
	{
		int dots = (uis.realtime / 300) % 4;
		UIK_Text(x0 + 90.0f, 462.0f, va("Refreshing%s  %d / %d", &"..."[3 - dots], BEUI_SL_NumResponded(), BEUI_SL_NumTotal()),
		         UIK_TEXT_SMALL, uik_theme.warning, UIK_VCENTER);
	}
	else
	{
		/* FIGHT and the star are on the right of this line */
		UIK_Text(x0 + 90.0f, 462.0f, va("%d servers", BEUI_SL_NumResponded()), UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	}
}

static const uikScreen_t beui_serversScreen =
{
	"servers",
	BSV_Init,
	BSV_Draw,
	NULL,
	NULL,
	UIK_SCR_FULLSCREEN
};

void BEUI_OpenServers(void)
{
	UIK_PushScreen(&beui_serversScreen, qfalse);
}
