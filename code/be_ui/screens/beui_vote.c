/*
===========================================================================
beui_vote.c - CALL VOTE (in-game menu, VOTE)

A window in the middle of the screen, the game is seen around it.

  home     maps that suit the mode, players (kick), settings of the match,
           tiles of the sections
  maps     all maps with a search
  section  its votes, see beui_vote_data.c

A click chooses, the strip at the bottom shows what is going to be voted for,
CALL VOTE / Enter / double click sends it. A kick asks first. While a vote is
running the strip shows it with YES and NO.

What a server understands is told by its kind (BVO_Detect): ruthless has
"voteflags" in the serverinfo, qalive "g_voteFlags", OSP is seen by its
configstrings, anything else is taken for baseq3. OSP does not tell what it
allows: it answers in the console.
===========================================================================
*/

#include "../beui_local.h"
#include "beui_vote.h"

#define BVO_W            600.0f
#define BVO_H            440.0f
#define BVO_X            (320.0f - BVO_W * 0.5f)
#define BVO_Y            (240.0f - BVO_H * 0.5f)
#define BVO_PAD          14.0f
#define BVO_IN_X         (BVO_X + BVO_PAD)
#define BVO_IN_W         (BVO_W - 2.0f * BVO_PAD)
#define BVO_TOP          (BVO_Y + 44.0f)
#define BVO_FOOT_Y       (BVO_Y + BVO_H - 52.0f)
#define BVO_BOTTOM       (BVO_FOOT_Y - 8.0f)
#define BVO_TITLE_H      18.0f
#define BVO_ROW_H        24.0f
#define BVO_PLAYER_H     18.0f
#define BVO_HOME_MAPS    4
#define BVO_REFRESH_MS   200
#define BVO_PAGE_MS      3000      /* no answer to getmappage */
#define BVO_SERVER_MAPS  1024
#define BVO_MAX_VOTES    160

#define BVO_PAGE_HOME    -1
#define BVO_PAGE_MAPS    -2

/* bits for map / kick, they are not in the table */
#define BVO_QL_NOMAP     0x0001
#define BVO_QL_NOKICK    0x0010

typedef struct
{
	char      name[40];
	char      clean[40];
	int       clientNum;
	qboolean  bot;
	qhandle_t icon;
} bvoPlayer_t;

typedef struct
{
	char        cmd[128];         /* after "callvote ", empty - nothing chosen */
	char        title[96];
	char        from[48];
	char        to[48];
	char        map[32];          /* picture in the strip */
	char        kick[40];         /* name: ask first */
} bvoChoice_t;

typedef struct
{
	int         page;
	int         profile;
	int         bits;             /* voteflags / g_voteFlags */
	int         gametype;
	int         freeze;
	qboolean    local;
	qboolean    warmup;
	qboolean    forbidden;        /* g_allowVote 0 */
	char        map[32];
	char        gametypes[128];   /* g_voteGametypes */
	char        custom[256];      /* customvotes */

	bvoPlayer_t players[MAX_CLIENTS];
	int         numPlayers;
	int         clientNum;

	/* vote that is running */
	qboolean    running;
	char        voteString[MAX_INFO_STRING];
	int         yes;
	int         no;

	bvoChoice_t choice;
	int         numbers[BVO_MAX_VOTES];   /* BVT_NUMBER: value, BVT_PLAYER: player */
	qboolean    numberSet[BVO_MAX_VOTES];
	qboolean    setNext;                  /* ruthless: the map becomes the next one */
	qboolean    allMaps;
	char        search[32];
	char        appliedSearch[32];
	int         shown[1536];
	int         numShown;
	qboolean    fillShown;
	qboolean    listOpen;
	int         nextRefresh;

	uikPanel_t  mapPanel;
	uikPanel_t  playerPanel;
	uikPanel_t  rowsPanel;
} beuiVote_t;

static beuiVote_t bvo;
static char       bvo_info[BIG_INFO_STRING];   /* too big for the QVM stack */

static const vec4_t bvo_inner = { 0.0f, 0.0f, 0.0f, 0.25f };   /* panels inside the window */

/* maps of a ruthless server (getmappage); kept until the UI is restarted */
static char     bvo_serverMaps[BVO_SERVER_MAPS][32];
static int      bvo_numServerMaps;
static qboolean bvo_serverMapsDone;
static qboolean bvo_serverMapsWait;    /* a page was asked for */
static int      bvo_serverMapsPage;
static int      bvo_serverMapsTime;

/* --------------------------------------------------------------------- */
/* server                                                                */
/* --------------------------------------------------------------------- */

static const char* BVO_CS(int index)
{
	static char buf[MAX_INFO_STRING];

	buf[0] = 0;
	trap_GetConfigString(index, buf, sizeof(buf));
	return buf;
}

static void BVO_Detect(void)
{
	const char* v;

	v = Info_ValueForKey(bvo_info, "voteflags");
	if (v[0])
	{
		bvo.profile = BVP_RUTHLESS;
		bvo.bits = atoi(v);
		return;
	}
	v = Info_ValueForKey(bvo_info, "g_voteFlags");
	if (v[0])
	{
		bvo.profile = BVP_QL;
		bvo.bits = atoi(v);
		return;
	}
	bvo.bits = 0;
	if (BVO_CS(CS_OSP_SERVER_MODE)[0] || Q_stristr(Info_ValueForKey(bvo_info, "gameversion"), "OSP"))
	{
		bvo.profile = BVP_OSP;
		return;
	}
	bvo.profile = BVP_BASEQ3;
}

static void BVO_RefreshPlayers(void)
{
	char         info[MAX_INFO_STRING];
	bvoPlayer_t* p;
	int          i;

	bvo.numPlayers = 0;
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		info[0] = 0;
		trap_GetConfigString(CS_PLAYERS + i, info, sizeof(info));
		if (!info[0])
		{
			continue;
		}
		p = &bvo.players[bvo.numPlayers++];
		p->clientNum = i;
		p->bot = atoi(Info_ValueForKey(info, "skill")) ? qtrue : qfalse;
		p->icon = BEUI_ModelIcon(Info_ValueForKey(info, "model"));
		Q_strncpyz(p->name, Info_ValueForKey(info, "n"), sizeof(p->name));
		Q_strncpyz(p->clean, p->name, sizeof(p->clean));
		Q_CleanStr(p->clean);
	}
}

static void BVO_Refresh(void)
{
	uiClientState_t cs;
	const char*     v;

	bvo.nextRefresh = uis.realtime + BVO_REFRESH_MS;
	trap_GetClientState(&cs);
	bvo.clientNum = cs.clientNum;

	bvo_info[0] = 0;
	trap_GetConfigString(CS_SERVERINFO, bvo_info, sizeof(bvo_info));
	BVO_Detect();
	bvo.gametype = atoi(Info_ValueForKey(bvo_info, "g_gametype"));
	bvo.freeze = atoi(BVO_CS(CS_OSP_FREEZE_GAME_TYPE));
	Q_strncpyz(bvo.map, Info_ValueForKey(bvo_info, "mapname"), sizeof(bvo.map));
	Q_strncpyz(bvo.gametypes, Info_ValueForKey(bvo_info, "g_voteGametypes"), sizeof(bvo.gametypes));
	Q_strncpyz(bvo.custom, Info_ValueForKey(bvo_info, "customvotes"), sizeof(bvo.custom));
	v = Info_ValueForKey(bvo_info, "g_allowVote");
	bvo.forbidden = (v[0] && !atoi(v)) ? qtrue : qfalse;
	bvo.local = trap_Cvar_VariableValue("sv_running") ? qtrue : qfalse;
	bvo.warmup = atoi(BVO_CS(CS_WARMUP)) ? qtrue : qfalse;

	bvo.running = atoi(BVO_CS(CS_VOTE_TIME)) ? qtrue : qfalse;
	Q_strncpyz(bvo.voteString, BVO_CS(CS_VOTE_STRING), sizeof(bvo.voteString));
	bvo.yes = atoi(BVO_CS(CS_VOTE_YES));
	bvo.no = atoi(BVO_CS(CS_VOTE_NO));
	BVO_RefreshPlayers();
}

static qboolean BVO_MapAllowed(void)
{
	if (bvo.profile == BVP_RUTHLESS)
	{
		return (bvo.bits & (VF_map | VF_setnextmap)) ? qtrue : qfalse;
	}
	return (bvo.profile == BVP_QL && (bvo.bits & BVO_QL_NOMAP)) ? qfalse : qtrue;
}

static qboolean BVO_KickAllowed(void)
{
	if (bvo.profile == BVP_RUTHLESS)
	{
		return (bvo.bits & VF_clientkick) ? qtrue : qfalse;
	}
	return (bvo.profile == BVP_QL && (bvo.bits & BVO_QL_NOKICK)) ? qfalse : qtrue;
}

static qboolean BVO_Available(const bvoVote_t* v)
{
	char token[16];
	char list[16];

	if (!(v->profiles & bvo.profile))
	{
		return qfalse;
	}
	if (v->modes && !(v->modes & (1 << bvo.gametype)))
	{
		return qfalse;
	}
	if (v->bit)
	{
		if (bvo.profile == BVP_RUTHLESS && !(bvo.bits & v->bit))
		{
			return qfalse;
		}
		if (bvo.profile == BVP_QL && (bvo.bits & v->bit))
		{
			return qfalse;
		}
	}
	if (bvo.profile == BVP_RUTHLESS && !Q_stricmpn(v->cmd, "g_gametype ", 11) && strcmp(bvo.gametypes, "*"))
	{
		Com_sprintf(token, sizeof(token), "/%s/", v->cmd + 11);
		if (!strstr(bvo.gametypes, token))
		{
			return qfalse;
		}
	}
	if (v->type == BVT_CVARLIST)
	{
		trap_Cvar_VariableStringBuffer(v->cvar, list, sizeof(list));
		if (!list[0])
		{
			return qfalse;
		}
	}
	return qtrue;
}

/* value now, as the server tells it (or its cvar when it is ours); qfalse: not known */
static qboolean BVO_Current(const bvoVote_t* v, char* out, int size)
{
	out[0] = 0;
	if (v->key)
	{
		Q_strncpyz(out, Info_ValueForKey(bvo_info, v->key), size);
	}
	if (!out[0] && v->cvar && v->type != BVT_CVARLIST && (bvo.local || !Q_stricmpn(v->cvar, "ui_vote", 7)))
	{
		trap_Cvar_VariableStringBuffer(v->cvar, out, size);
	}
	return out[0] ? qtrue : qfalse;
}

/* the same as words */
static qboolean BVO_CurrentText(const bvoVote_t* v, char* out, int size)
{
	char value[64];
	int  i;

	if (!BVO_Current(v, value, sizeof(value)))
	{
		out[0] = 0;
		return qfalse;
	}
	Q_strncpyz(out, value, size);
	if (v->type == BVT_TOGGLE)
	{
		Q_strncpyz(out, atoi(value) ? "On" : "Off", size);
	}
	else if (v->type == BVT_LIST)
	{
		for (i = 0; i < v->count; i++)
		{
			if (!Q_stricmp(v->values[i], value))
			{
				Q_strncpyz(out, v->names[i], size);
			}
		}
	}
	else if (v->key && !atoi(value))
	{
		Q_strncpyz(out, "none", size);
	}
	return qtrue;
}

static int BVO_SectionCount(int section)
{
	char  list[256];
	char* p;
	int   n = 0;
	int   i;

	if (section == BVS_CUSTOM)
	{
		if (bvo.profile != BVP_RUTHLESS || !(bvo.bits & VF_custom))
		{
			return 0;
		}
		Q_strncpyz(list, bvo.custom, sizeof(list));
		p = list;
		while (COM_ParseExt(&p, qfalse)[0])
		{
			n++;
		}
		return n;
	}
	for (i = 0; i < bvo_numVotes; i++)
	{
		if (bvo_votes[i].section == section && BVO_Available(&bvo_votes[i]))
		{
			n++;
		}
	}
	return n;
}

/* --------------------------------------------------------------------- */
/* choice                                                                */
/* --------------------------------------------------------------------- */

/* goes to the console: no quotes, ; or new lines */
static void BVO_Clean(char* s)
{
	char* d = s;

	for (; *s; s++)
	{
		if (*s != '"' && *s != ';' && *s != '\n' && *s != '\r' && *s != '\\')
		{
			*d++ = *s;
		}
	}
	*d = 0;
}

static qboolean BVO_MapNameOk(const char* name)
{
	if (!name[0])
	{
		return qfalse;
	}
	for (; *name; name++)
	{
		if (!((*name >= 'a' && *name <= 'z') || (*name >= 'A' && *name <= 'Z') || (*name >= '0' && *name <= '9') ||
		        *name == '-' || *name == '_' || *name == '+' || *name == '.'))
		{
			return qfalse;
		}
	}
	return qtrue;
}

static void BVO_ClearChoice(void)
{
	memset(&bvo.choice, 0, sizeof(bvo.choice));
}

static void BVO_Choose(const bvoVote_t* v, const char* arg, const char* argName)
{
	bvoChoice_t* c = &bvo.choice;

	BVO_ClearChoice();
	if (arg)
	{
		Com_sprintf(c->cmd, sizeof(c->cmd), "%s %s", v->cmd, arg);
		Q_strncpyz(c->title, v->label, sizeof(c->title));
		BVO_CurrentText(v, c->from, sizeof(c->from));
		Q_strncpyz(c->to, argName, sizeof(c->to));
	}
	else
	{
		Q_strncpyz(c->cmd, v->cmd, sizeof(c->cmd));
		if (v->section == BVS_MODE)
		{
			Com_sprintf(c->title, sizeof(c->title), "Change mode to %s", v->label);
			if (v->flags & BVF_OSPMAP)
			{
				/* OSP wants a map in the warmup and waits for the next one without it */
				Q_strcat(c->cmd, sizeof(c->cmd), va(" %s", bvo.map));
				Q_strncpyz(c->map, bvo.map, sizeof(c->map));
			}
		}
		else
		{
			Q_strncpyz(c->title, v->label, sizeof(c->title));
			if (!Q_stricmp(v->cmd, "map_restart"))
			{
				Com_sprintf(c->title, sizeof(c->title), "Restart %s", bvo.map);
				Q_strncpyz(c->map, bvo.map, sizeof(c->map));
			}
		}
	}
	BVO_Clean(c->cmd);
}

static void BVO_ChooseMap(const char* name)
{
	bvoChoice_t* c = &bvo.choice;
	qboolean     next;

	if (!BVO_MapNameOk(name))
	{
		return;
	}
	next = bvo.setNext;
	if (bvo.profile != BVP_RUTHLESS || !(bvo.bits & VF_setnextmap))
	{
		next = qfalse;
	}
	else if (!(bvo.bits & VF_map))
	{
		next = qtrue;
	}
	BVO_ClearChoice();
	Com_sprintf(c->cmd, sizeof(c->cmd), "%s %s", next ? "setnextmap" : "map", name);
	Com_sprintf(c->title, sizeof(c->title), next ? "Next map %s" : "Change map to %s", name);
	if (!next)
	{
		Q_strncpyz(c->from, bvo.map, sizeof(c->from));
		Q_strncpyz(c->to, name, sizeof(c->to));
	}
	Q_strncpyz(c->map, name, sizeof(c->map));
}

static void BVO_ChooseKick(const bvoPlayer_t* p)
{
	bvoChoice_t* c = &bvo.choice;

	BVO_ClearChoice();
	Com_sprintf(c->cmd, sizeof(c->cmd), "%s %d", bvo.profile == BVP_OSP ? "kick" : "clientkick", p->clientNum);
	Com_sprintf(c->title, sizeof(c->title), "Kick %s", p->name);
	Q_strncpyz(c->kick, p->clean, sizeof(c->kick));
}

static qboolean BVO_IsChosen(const char* cmd)
{
	return (bvo.choice.cmd[0] && !Q_stricmp(bvo.choice.cmd, cmd)) ? qtrue : qfalse;
}

static qboolean BVO_CanSend(void)
{
	return (bvo.choice.cmd[0] && !bvo.running && !bvo.forbidden) ? qtrue : qfalse;
}

/* the menu closes: a paused local server would not take the command */
static void BVO_SendNow(void)
{
	trap_Cmd_ExecuteText(EXEC_APPEND, va("callvote %s\n", bvo.choice.cmd));
	UI_ForceMenuOff();
}

static void BVO_KickAnswer(qboolean yes)
{
	if (yes && BVO_CanSend())
	{
		BVO_SendNow();
	}
}

static void BVO_Send(void)
{
	if (!BVO_CanSend())
	{
		return;
	}
	trap_S_StartLocalSound(menu_in_sound, CHAN_LOCAL_SOUND);
	if (bvo.choice.kick[0])
	{
		UIK_ConfirmOpen(va("KICK %s?", bvo.choice.kick), BVO_KickAnswer);
		return;
	}
	BVO_SendNow();
}

/* --------------------------------------------------------------------- */
/* maps of a ruthless server                                             */
/* --------------------------------------------------------------------- */

static void BVO_MapsToList(void)
{
	int i;

	if (!bvo_numServerMaps)
	{
		BEUI_Maps_LoadLocal();
	}
	else
	{
		BEUI_Maps_Clear();
		for (i = 0; i < bvo_numServerMaps; i++)
		{
			BEUI_Maps_Add(bvo_serverMaps[i]);
		}
		BEUI_Maps_Finish();
	}
	bvo.fillShown = qtrue;
}

static void BVO_AskMapPage(void)
{
	bvo_serverMapsWait = qtrue;
	bvo_serverMapsTime = uis.realtime;
	trap_Cmd_ExecuteText(EXEC_APPEND, va("cmd getmappage %d\n", bvo_serverMapsPage));
}

static void BVO_MapsDone(void)
{
	bvo_serverMapsDone = qtrue;
	bvo_serverMapsWait = qfalse;
	BVO_MapsToList();
}

/* cgame put a page into ui_mappage_* ("ui_mappage_update") */
void BEUI_Vote_MapPage(void)
{
	char        list[MAX_CVAR_VALUE_STRING];
	char*       p;
	const char* token;
	int         perPage;
	int         page;
	int         got = 0;
	int         i;

	if (!bvo_serverMapsWait)
	{
		return;
	}

	perPage = (int)trap_Cvar_VariableValue("ui_mappage_nmaps");
	if (perPage != 30)
	{
		perPage = 10;
	}
	page = (int)trap_Cvar_VariableValue("ui_mappage_pagenum");
	if (page > 0 && page != bvo_serverMapsPage)
	{
		return;   /* a late answer to an earlier opening */
	}
	bvo_serverMapsWait = qfalse;
	/* no maps, or back at the first page: that was all */
	if (page < 0 || (page == 0 && bvo_serverMapsPage > 0))
	{
		BVO_MapsDone();
		return;
	}

	for (i = 0; i * 7 < perPage; i++)
	{
		trap_Cvar_VariableStringBuffer(va("ui_mappage_page%i", i), list, sizeof(list));
		p = list;
		while (1)
		{
			token = COM_ParseExt(&p, qfalse);
			if (!token[0])
			{
				break;
			}
			if (token[0] == '-' || bvo_numServerMaps >= BVO_SERVER_MAPS)
			{
				continue;
			}
			Q_strncpyz(bvo_serverMaps[bvo_numServerMaps++], token, sizeof(bvo_serverMaps[0]));
			got++;
		}
	}
	if (got < perPage || bvo_numServerMaps >= BVO_SERVER_MAPS)
	{
		BVO_MapsDone();
		return;
	}
	bvo_serverMapsPage++;
	BVO_AskMapPage();
}

static void BVO_MapsInit(void)
{
	if (bvo.profile == BVP_RUTHLESS && BVO_MapAllowed() && !bvo.local)
	{
		if (bvo_serverMapsDone)
		{
			BVO_MapsToList();
			return;
		}
		BEUI_Maps_Clear();
		bvo_numServerMaps = 0;
		bvo_serverMapsPage = 0;
		BVO_AskMapPage();
		return;
	}
	BEUI_Maps_LoadLocal();
	bvo.fillShown = qtrue;
}

static void BVO_MapsFrame(void)
{
	if (bvo_serverMapsWait && uis.realtime - bvo_serverMapsTime > BVO_PAGE_MS)
	{
		BVO_MapsDone();
	}
}

static void BVO_FillShown(void)
{
	int types = BEUI_Maps_TypesFor(bvo.gametype);
	int n = BEUI_Maps_Count();
	int i;

	bvo.numShown = 0;
	for (i = 0; i < n && bvo.numShown < ARRAY_LEN(bvo.shown); i++)
	{
		const beuiMap_t* m = BEUI_Maps_Get(i);

		if (!bvo.allMaps && m->types && !(m->types & types))
		{
			continue;
		}
		if (bvo.search[0] && !Q_stristr(m->name, bvo.search))
		{
			continue;
		}
		bvo.shown[bvo.numShown++] = i;
	}
	bvo.fillShown = qfalse;
	Q_strncpyz(bvo.appliedSearch, bvo.search, sizeof(bvo.appliedSearch));
}

/* --------------------------------------------------------------------- */
/* drawing                                                               */
/* --------------------------------------------------------------------- */

/* "MAP ------" */
static void BVO_Title(float y, const char* label, float rightW)
{
	float x = BVO_IN_X + UIK_TextWidth(label, UIK_TEXT_MEDIUM) + 10.0f;
	float x1 = BVO_IN_X + BVO_IN_W - rightW;

	UIK_Text(BVO_IN_X + 2.0f, y + BVO_TITLE_H * 0.5f, label, UIK_TEXT_MEDIUM, uik_theme.title, UIK_VCENTER);
	if (x1 > x)
	{
		UIK_FillRect(x, y + BVO_TITLE_H * 0.5f, x1 - x, 1.0f, uik_theme.rowHover);
	}
}

/* clickable tile; chosen: framed. qtrue when clicked; *again: it was chosen already (double click, Enter) */
static qboolean BVO_Tile(const char* idStr, const uikRect_t* r, qboolean chosen, qboolean* again)
{
	uikId_t  id = UIK_Id(idStr);
	qboolean clicked = UIK_ClickNav(id, r);
	qboolean hot = UIK_IsHotNav(id);

	if (again)
	{
		*again = (clicked && chosen && (UIK_NavActivate(id) || UIK_LastClickDouble())) ? qtrue : qfalse;
	}
	UIK_RoundRect(UIK_RR_LIST, r->x, r->y, r->w, r->h,
	              chosen ? uik_theme.accentBg : (UIK_FADE(hot, uik_theme.fieldBg, uik_theme.rowHover)), NULL);
	if (chosen || hot)
	{
		UIK_RoundRect(UIK_RR_LIST, r->x, r->y, r->w, r->h, NULL, uik_theme.highlight);
	}
	if (UIK_NavFocused(id))
	{
		UIK_RoundRect(UIK_RR_LIST, r->x + 2.0f, r->y + 2.0f, r->w - 4.0f, r->h - 4.0f, NULL, uik_theme.highlight);
	}
	if (clicked)
	{
		trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
	}
	return clicked;
}

static void BVO_MapTile(int map, const uikRect_t* r)
{
	const beuiMap_t* m = BEUI_Maps_Get(map);
	float            imgH = r->h - 18.0f;
	qboolean         chosen;
	qboolean         again;

	if (!m)
	{
		return;
	}
	chosen = (bvo.choice.map[0] && !Q_stricmp(bvo.choice.map, m->name) && !Q_stricmp(bvo.choice.cmd, va("map %s", m->name))) ||
	         (bvo.choice.cmd[0] && !Q_stricmp(bvo.choice.cmd, va("setnextmap %s", m->name))) ? qtrue : qfalse;
	if (BVO_Tile(m->name, r, chosen, &again))
	{
		BVO_ChooseMap(m->name);
	}
	UIK_Image(BEUI_Maps_Shot(map), r->x + 3.0f, r->y + 3.0f, r->w - 6.0f, imgH - 3.0f, NULL);
	UIK_PushClip(r->x + 1.0f, r->y, r->w - 2.0f, r->h);
	UIK_Text(r->x + r->w * 0.5f, r->y + r->h - 8.0f, m->name, UIK_TEXT_SMALL, uik_theme.text,
	         UIK_ALIGN_CENTER | UIK_VCENTER | UIK_MATCH);
	UIK_PopClip();
	if (again)
	{
		BVO_Send();
	}
}

/* buttons of the map section, right aligned at x1; returns their width */
static float BVO_MapButtons(float x1, float y)
{
	uikRect_t r;
	float     x = x1;
	int       i;

	r.y = y + 1.0f;
	r.h = 16.0f;
	for (i = bvo_numVotes - 1; i >= 0; i--)
	{
		const bvoVote_t* v = &bvo_votes[i];

		if (v->section != BVS_MAP || !BVO_Available(v))
		{
			continue;
		}
		r.w = 70.0f;
		r.x = x - r.w;
		if (UIK_Button(v->label, &r, UIK_TEXT_SMALL))
		{
			BVO_Choose(v, NULL, NULL);
		}
		UIK_TooltipArea(&r, v->tip);
		x -= r.w + 4.0f;
	}
	return x1 - x;
}

/* maps that suit the mode, ours is not among them; returns the new y */
static float BVO_HomeMaps(float y)
{
	uikRect_t r;
	float     w;
	float     h = 78.0f;
	int       types = BEUI_Maps_TypesFor(bvo.gametype);
	int       n = BEUI_Maps_Count();
	int       pass;
	int       i;
	int       k = 0;

	BVO_Title(y, "Map", BVO_MapButtons(BVO_IN_X + BVO_IN_W, y) + 4.0f);
	y += BVO_TITLE_H + 2.0f;
	if (!BVO_MapAllowed())
	{
		return y + 4.0f;
	}

	w = (BVO_IN_W - BVO_HOME_MAPS * 6.0f) / (BVO_HOME_MAPS + 1);
	r.y = y;
	r.w = w;
	r.h = h;
	/* first the maps known to suit the mode, then the ones nothing is known about */
	for (pass = 0; pass < 2 && k < BVO_HOME_MAPS; pass++)
	{
		for (i = 0; i < n && k < BVO_HOME_MAPS; i++)
		{
			const beuiMap_t* m = BEUI_Maps_Get(i);

			if (!Q_stricmp(m->name, bvo.map) || (pass ? m->types != 0 : !(m->types & types)))
			{
				continue;
			}
			r.x = BVO_IN_X + k * (w + 6.0f);
			UIK_PushId("home");
			BVO_MapTile(i, &r);
			UIK_PopId();
			k++;
		}
	}
	if (!k)
	{
		UIK_Text(BVO_IN_X + 8.0f, y + h * 0.5f, bvo_serverMapsWait ? va("Loading maps... %d", bvo_numServerMaps) : "No maps found",
		         UIK_TEXT_NORMAL, uik_theme.textDim, UIK_VCENTER);
	}

	r.x = BVO_IN_X + BVO_HOME_MAPS * (w + 6.0f);
	if (BVO_Tile("allmaps", &r, qfalse, NULL))
	{
		bvo.page = BVO_PAGE_MAPS;
		bvo.fillShown = qtrue;
	}
	UIK_Text(r.x + r.w * 0.5f, r.y + r.h * 0.5f - 7.0f, "All maps", UIK_TEXT_NORMAL, uik_theme.text, UIK_ALIGN_CENTER | UIK_VCENTER);
	UIK_Text(r.x + r.w * 0.5f, r.y + r.h * 0.5f + 7.0f, va("%d to pick", n), UIK_TEXT_SMALL, uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
	return y + h + 8.0f;
}

/* players, a click chooses a kick; returns the new y */
static float BVO_HomePlayers(float y, float h)
{
	uikRect_t row;
	uikRect_t r;
	float     w;
	int       cols = 4;
	int       i;

	BVO_Title(y, va("Kick a player  %d", bvo.numPlayers), 0.0f);
	y += BVO_TITLE_H + 2.0f;

	UIK_RoundRect(UIK_RR_PANEL, BVO_IN_X, y, BVO_IN_W, h, bvo_inner, NULL);
	UIK_BeginPanel(&bvo.playerPanel, "players", BVO_IN_X + 4.0f, y + 4.0f, BVO_IN_W - 6.0f, h - 8.0f);
	UIK_PushId("players");
	memset(&row, 0, sizeof(row));
	for (i = 0; i < bvo.numPlayers; i++)
	{
		const bvoPlayer_t* p = &bvo.players[i];
		qboolean           chosen = (bvo.choice.kick[0] && atoi(strchr(bvo.choice.cmd, ' ') + 1) == p->clientNum) ? qtrue : qfalse;
		qboolean           self = (p->clientNum == bvo.clientNum) ? qtrue : qfalse;
		qboolean           again = qfalse;

		if (i % cols == 0)
		{
			row = UIK_PanelRow(&bvo.playerPanel, BVO_PLAYER_H);
		}
		w = row.w / cols;
		r.x = row.x + (i % cols) * w;
		r.y = row.y;
		r.w = w - 4.0f;
		r.h = row.h - 2.0f;
		if (!UIK_PanelRowVisible(&bvo.playerPanel, &r))
		{
			continue;
		}
		UIK_PushIdInt(p->clientNum);
		if (!self && BVO_Tile("p", &r, chosen, &again))
		{
			BVO_ChooseKick(p);
		}
		UIK_PopId();
		UIK_Image(p->icon, r.x + 2.0f, r.y + 1.0f, 14.0f, 14.0f, NULL);
		UIK_PushClip(r.x + 18.0f, r.y, r.w - 20.0f, r.h);
		UIK_Text(r.x + 20.0f, r.y + r.h * 0.5f, p->name, UIK_TEXT_SMALL, self ? uik_theme.textDim : uik_theme.text, UIK_VCENTER);
		UIK_PopClip();
		if (self || p->bot)
		{
			UIK_Text(r.x + r.w - 4.0f, r.y + r.h * 0.5f, self ? "you" : "bot", UIK_TEXT_SMALL, uik_theme.textDim,
			         UIK_ALIGN_RIGHT | UIK_VCENTER);
		}
		if (again)
		{
			BVO_Send();
		}
	}
	UIK_PopId();
	UIK_EndPanel(&bvo.playerPanel);
	return y + h + 8.0f;
}

/* cards with the current values, a click opens the section; returns the new y */
static float BVO_HomeMatch(float y)
{
	const bvoVote_t* cards[6];
	char             value[48];
	uikRect_t        r;
	float            w;
	int              n = 0;
	int              i;

	for (i = 0; i < bvo_numVotes && n < ARRAY_LEN(cards); i++)
	{
		if ((bvo_votes[i].flags & BVF_QUICK) && BVO_Available(&bvo_votes[i]))
		{
			cards[n++] = &bvo_votes[i];
		}
	}
	if (!n)
	{
		return y;
	}
	BVO_Title(y, "This match", 0.0f);
	y += BVO_TITLE_H + 2.0f;
	w = (BVO_IN_W - (n - 1) * 6.0f) / n;
	if (w > 140.0f)
	{
		w = 140.0f;
	}
	r.y = y;
	r.w = w;
	r.h = 36.0f;
	UIK_PushId("cards");
	for (i = 0; i < n; i++)
	{
		r.x = BVO_IN_X + i * (w + 6.0f);
		if (BVO_Tile(cards[i]->label, &r, qfalse, NULL))
		{
			bvo.page = cards[i]->section;
			bvo.rowsPanel.scroll = bvo.rowsPanel.target = 0.0f;
		}
		UIK_PushClip(r.x + 2.0f, r.y, r.w - 4.0f, r.h);
		UIK_Text(r.x + 8.0f, r.y + 11.0f, cards[i]->label, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
		UIK_Text(r.x + 8.0f, r.y + 25.0f, BVO_CurrentText(cards[i], value, sizeof(value)) ? value : "change",
		         UIK_TEXT_NORMAL, uik_theme.value, UIK_VCENTER);
		UIK_PopClip();
	}
	UIK_PopId();
	return y + r.h + 8.0f;
}

static void BVO_HomeSections(float y)
{
	uikRect_t r;
	float     w;
	int       counts[BVS_COUNT];
	int       n = 0;
	int       k = 0;
	int       i;

	for (i = BVS_MATCH; i < BVS_COUNT; i++)
	{
		counts[i] = BVO_SectionCount(i);
		n += counts[i] ? 1 : 0;
	}
	if (!n)
	{
		return;
	}
	BVO_Title(y, "Every vote", 0.0f);
	y += BVO_TITLE_H + 2.0f;
	w = (BVO_IN_W - (n - 1) * 6.0f) / n;
	if (w > 140.0f)
	{
		w = 140.0f;
	}
	r.y = y;
	r.w = w;
	r.h = 28.0f;
	UIK_PushId("sections");
	for (i = BVS_MATCH; i < BVS_COUNT; i++)
	{
		if (!counts[i])
		{
			continue;
		}
		r.x = BVO_IN_X + k * (w + 6.0f);
		k++;
		if (BVO_Tile(bvo_sectionNames[i], &r, qfalse, NULL))
		{
			bvo.page = i;
			bvo.rowsPanel.scroll = bvo.rowsPanel.target = 0.0f;
		}
		UIK_PushClip(r.x + 2.0f, r.y, r.w - 4.0f, r.h);
		UIK_Text(r.x + r.w * 0.5f, r.y + r.h * 0.5f, va("%s  %d", bvo_sectionNames[i], counts[i]), UIK_TEXT_SMALL,
		         uik_theme.text, UIK_ALIGN_CENTER | UIK_VCENTER);
		UIK_PopClip();
	}
	UIK_PopId();
}

static void BVO_DrawHome(void)
{
	float y = BVO_TOP;

	y = BVO_HomeMaps(y);
	if (BVO_KickAllowed())
	{
		/* what the other blocks leave */
		y = BVO_HomePlayers(y, BVO_BOTTOM - y - (BVO_TITLE_H + 2.0f) * 3.0f - 36.0f - 28.0f - 8.0f * 2.0f - 2.0f);
	}
	y = BVO_HomeMatch(y);
	BVO_HomeSections(y);
}

/* Home and the name of the page; returns the y below */
static float BVO_PageHeader(const char* name)
{
	uikRect_t r;

	r.x = BVO_IN_X;
	r.y = BVO_TOP;
	r.w = 60.0f;
	r.h = 18.0f;
	if (UIK_Button("HOME", &r, UIK_TEXT_NORMAL))
	{
		bvo.page = BVO_PAGE_HOME;
	}
	UIK_Text(r.x + r.w + 12.0f, r.y + r.h * 0.5f, name, UIK_TEXT_LARGE, uik_theme.title, UIK_VCENTER | UIK_SHADOW);
	return r.y + r.h + 8.0f;
}

static void BVO_DrawMaps(void)
{
	uikRect_t r;
	uikRect_t row;
	float     y;
	float     h;
	float     w;
	float     chipW;
	float     tileH;
	float     x;
	int       cols;
	int       i;
	qboolean  slash = qfalse;

	if (UIK_HasFocus(0) && UIK_KeyPressed('/'))
	{
		UIK_SetFocus(UIK_Id("mapsearch"));
		slash = qtrue;
	}
	if (UIK_CtrlDown() && (UIK_KeyPressed('f') || UIK_KeyPressed('F')))
	{
		UIK_SetFocus(UIK_Id("mapsearch"));
	}

	y = BVO_PageHeader("Change map");

	r.x = BVO_IN_X;
	r.y = y;
	r.w = 190.0f;
	r.h = 16.0f;
	UIK_SearchField("mapsearch", bvo.search, sizeof(bvo.search), &r, "Map name   (Ctrl+F or /)");
	if (slash && bvo.search[0] && bvo.search[strlen(bvo.search) - 1] == '/')
	{
		bvo.search[strlen(bvo.search) - 1] = 0;
	}
	x = r.x + r.w + 8.0f;
	if (UIK_Chip("All maps", bvo.allMaps, x, y + 1.0f, &chipW))
	{
		bvo.allMaps = !bvo.allMaps;
		bvo.fillShown = qtrue;
	}
	x += chipW + 6.0f;
	if (bvo.profile == BVP_RUTHLESS && (bvo.bits & VF_setnextmap) && (bvo.bits & VF_map))
	{
		if (UIK_Chip("As the next map", bvo.setNext, x, y + 1.0f, &chipW))
		{
			bvo.setNext = !bvo.setNext;
			if (bvo.choice.map[0])
			{
				char name[32];

				Q_strncpyz(name, bvo.choice.map, sizeof(name));
				BVO_ChooseMap(name);
			}
		}
		x += chipW + 6.0f;
	}
	if (bvo.fillShown || strcmp(bvo.search, bvo.appliedSearch))
	{
		BVO_FillShown();
		bvo.mapPanel.scroll = bvo.mapPanel.target = 0.0f;
	}

	/* a map we do not have: the server may */
	if (bvo.search[0] && BVO_MapNameOk(bvo.search) && BEUI_Maps_Find(bvo.search) < 0)
	{
		r.w = 150.0f;
		r.x = BVO_IN_X + BVO_IN_W - r.w;
		UIK_PushId("typed");
		if (UIK_Button(va("Use %s", bvo.search), &r, UIK_TEXT_SMALL))
		{
			BVO_ChooseMap(bvo.search);
		}
		UIK_PopId();
		UIK_TooltipArea(&r, "Votes for this name: the server may have a map that is not in the list.");
	}
	else
	{
		UIK_Text(BVO_IN_X + BVO_IN_W - 2.0f, y + 8.0f,
		         bvo_serverMapsWait ? va("loading... %d", bvo_numServerMaps) : va("%d maps", bvo.numShown),
		         UIK_TEXT_SMALL, uik_theme.textDim, UIK_ALIGN_RIGHT | UIK_VCENTER);
	}
	y += 22.0f;

	h = BVO_BOTTOM - y;
	UIK_RoundRect(UIK_RR_PANEL, BVO_IN_X, y, BVO_IN_W, h, bvo_inner, NULL);
	if (!bvo.numShown)
	{
		UIK_Text(BVO_IN_X + BVO_IN_W * 0.5f, y + 40.0f, bvo_serverMapsWait ? "Loading maps..." : "No maps found",
		         UIK_TEXT_NORMAL, uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
	}
	UIK_SetMatch(bvo.search);
	UIK_BeginPanel(&bvo.mapPanel, "maps", BVO_IN_X + 4.0f, y + 4.0f, BVO_IN_W - 6.0f, h - 8.0f);
	UIK_PushId("maps");
	cols = 5;
	memset(&row, 0, sizeof(row));
	w = (BVO_IN_W - 6.0f - UIK_SCROLLBAR_SPACE - 2.0f) / cols;
	tileH = (float)(int)((w - 10.0f) * 0.7f + 20.0f);
	for (i = 0; i < bvo.numShown; i++)
	{
		if (i % cols == 0)
		{
			row = UIK_PanelRow(&bvo.mapPanel, tileH);
		}
		r.x = row.x + (i % cols) * w;
		r.y = row.y;
		r.w = w - 4.0f;
		r.h = tileH - 4.0f;
		if (UIK_PanelRowVisible(&bvo.mapPanel, &r))
		{
			BVO_MapTile(bvo.shown[i], &r);
		}
	}
	UIK_PopId();
	UIK_EndPanel(&bvo.mapPanel);
	UIK_SetMatch(NULL);
}

/* numbers of a "/10/20/30/" cvar */
static int BVO_ParseList(const char* cvar, char names[][8], int max)
{
	char        buf[MAX_CVAR_VALUE_STRING];
	const char* p;
	int         n = 0;
	int         len;

	trap_Cvar_VariableStringBuffer(cvar, buf, sizeof(buf));
	p = buf;
	while (*p && n < max)
	{
		while (*p && (*p < '0' || *p > '9'))
		{
			p++;
		}
		len = 0;
		while (*p >= '0' && *p <= '9')
		{
			if (len < 7)
			{
				names[n][len++] = *p;
			}
			p++;
		}
		names[n][len] = 0;
		if (len)
		{
			n++;
		}
	}
	return n;
}

/* one of the values; names shown, values sent */
static void BVO_RowValues(const bvoVote_t* v, const char* const* values, const char* const* names, int count, const uikRect_t* r)
{
	int index = -1;
	int i;

	for (i = 0; i < count; i++)
	{
		if (BVO_IsChosen(va("%s %s", v->cmd, values[i])))
		{
			index = i;
		}
	}
	if (UIK_Segmented("values", names, count, &index, r))
	{
		BVO_Choose(v, values[index], names[index]);
	}
}

static void BVO_DrawRow(const bvoVote_t* v, int n)
{
	static const char* const offOnValues[] = { "0", "1" };
	static const char* const offOnNames[] = { "Off", "On" };
	char        list[8][8];
	const char* listPtr[8];
	char        value[48];
	uikRect_t   r = UIK_PanelRow(&bvo.rowsPanel, BVO_ROW_H);
	uikRect_t   c;
	int         count;
	int         delta;
	int         i;

	if (!UIK_PanelRowVisible(&bvo.rowsPanel, &r))
	{
		return;
	}
	UIK_FillRect(r.x + 4.0f, r.y + r.h - 0.5f, r.w - 8.0f, 0.5f, uik_theme.rowHover);
	UIK_Text(r.x + 8.0f, r.y + r.h * 0.5f, v->label, UIK_TEXT_NORMAL, uik_theme.text, UIK_VCENTER);
	if (BVO_CurrentText(v, value, sizeof(value)))
	{
		UIK_Text(r.x + r.w * 0.34f, r.y + r.h * 0.5f, va("now: %s", value), UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	}

	c.h = 18.0f;
	c.y = r.y + (r.h - c.h) * 0.5f;
	c.w = r.w * 0.48f;
	c.x = r.x + r.w - c.w - 4.0f;
	UIK_PushIdInt(n);
	switch (v->type)
	{
		case BVT_TOGGLE:
			c.x += c.w - 120.0f;
			c.w = 120.0f;
			BVO_RowValues(v, offOnValues, offOnNames, 2, &c);
			break;

		case BVT_LIST:
			BVO_RowValues(v, v->values, v->names, v->count, &c);
			break;

		case BVT_CVARLIST:
			count = BVO_ParseList(v->cvar, list, ARRAY_LEN(list));
			for (i = 0; i < count; i++)
			{
				listPtr[i] = list[i];
			}
			BVO_RowValues(v, listPtr, listPtr, count, &c);
			break;

		case BVT_NUMBER:
			if (!bvo.numberSet[n])
			{
				bvo.numberSet[n] = qtrue;
				bvo.numbers[n] = BVO_Current(v, value, sizeof(value)) ? (int)Com_Clamp(v->min, v->max, atoi(value)) : v->def;
			}
			c.x += c.w - 200.0f;
			c.w = 124.0f;
			delta = UIK_Stepper("number", va("%d", bvo.numbers[n]), &c);
			if (delta)
			{
				bvo.numbers[n] = (int)Com_Clamp(v->min, v->max, bvo.numbers[n] + delta * v->step);
			}
			c.x += c.w + 6.0f;
			c.w = 70.0f;
			if (UIK_Button("Choose", &c, UIK_TEXT_SMALL) || delta)
			{
				BVO_Choose(v, va("%d", bvo.numbers[n]), va("%d", bvo.numbers[n]));
			}
			break;

		case BVT_PLAYER:
			if (bvo.numPlayers <= 0)
			{
				break;
			}
			c.x += c.w - 230.0f;
			c.w = 154.0f;
			if (bvo.numbers[n] >= bvo.numPlayers)
			{
				bvo.numbers[n] = 0;
			}
			delta = UIK_Stepper("player", bvo.players[bvo.numbers[n]].clean, &c);
			if (delta)
			{
				bvo.numbers[n] = (bvo.numbers[n] + delta + bvo.numPlayers) % bvo.numPlayers;
			}
			c.x += c.w + 6.0f;
			c.w = 70.0f;
			if (UIK_Button("Choose", &c, UIK_TEXT_SMALL) || delta)
			{
				const bvoPlayer_t* p = &bvo.players[bvo.numbers[n]];

				BVO_Choose(v, va("%d", p->clientNum), p->clean);
			}
			break;

		default:
			break;
	}
	UIK_PopId();
	if (v->tip)
	{
		UIK_TooltipArea(&r, v->tip);
	}
}

/* buttons, three in a row */
static void BVO_ActionTile(int k, const char* label, qboolean chosen, uikRect_t* row, uikRect_t* r, qboolean* clicked, qboolean* again)
{
	int cols = 3;

	*clicked = qfalse;
	*again = qfalse;
	if (k % cols == 0)
	{
		*row = UIK_PanelRow(&bvo.rowsPanel, 32.0f);
	}
	r->w = row->w / cols - 4.0f;
	r->x = row->x + (k % cols) * (row->w / cols);
	r->y = row->y + 2.0f;
	r->h = 28.0f;
	if (!UIK_PanelRowVisible(&bvo.rowsPanel, r))
	{
		return;
	}
	UIK_PushIdInt(k);
	*clicked = BVO_Tile(label, r, chosen, again);
	UIK_PopId();
	UIK_PushClip(r->x + 2.0f, r->y, r->w - 4.0f, r->h);
	UIK_Text(r->x + r->w * 0.5f, r->y + r->h * 0.5f, label, UIK_TEXT_NORMAL, uik_theme.text, UIK_ALIGN_CENTER | UIK_VCENTER);
	UIK_PopClip();
}

static void BVO_DrawSection(int section)
{
	uikRect_t row;
	uikRect_t r;
	char      cmd[128];
	char      list[256];
	char*     p;
	float     y = BVO_PageHeader(bvo_sectionNames[section]);
	qboolean  clicked;
	qboolean  again;
	int       k = 0;
	int       i;

	UIK_RoundRect(UIK_RR_PANEL, BVO_IN_X, y, BVO_IN_W, BVO_BOTTOM - y, bvo_inner, NULL);
	UIK_BeginPanel(&bvo.rowsPanel, "rows", BVO_IN_X + 4.0f, y + 4.0f, BVO_IN_W - 6.0f, BVO_BOTTOM - y - 8.0f);
	memset(&row, 0, sizeof(row));

	if (section == BVS_CUSTOM)
	{
		Q_strncpyz(list, bvo.custom, sizeof(list));
		p = list;
		while (1)
		{
			char name[64];

			Q_strncpyz(name, COM_ParseExt(&p, qfalse), sizeof(name));
			if (!name[0])
			{
				break;
			}
			Com_sprintf(cmd, sizeof(cmd), "custom %s", name);
			BVO_Clean(cmd);
			BVO_ActionTile(k++, name, BVO_IsChosen(cmd), &row, &r, &clicked, &again);
			if (clicked)
			{
				BVO_ClearChoice();
				Q_strncpyz(bvo.choice.cmd, cmd, sizeof(bvo.choice.cmd));
				Q_strncpyz(bvo.choice.title, name, sizeof(bvo.choice.title));
			}
			if (again)
			{
				BVO_Send();
			}
		}
	}

	for (i = 0; i < bvo_numVotes; i++)
	{
		const bvoVote_t* v = &bvo_votes[i];

		if (v->section != section || v->type != BVT_ACTION || !BVO_Available(v))
		{
			continue;
		}
		Com_sprintf(cmd, sizeof(cmd), (v->flags & BVF_OSPMAP) ? "%s %s" : "%s", v->cmd, bvo.map);
		BVO_ActionTile(k++, v->label, BVO_IsChosen(cmd), &row, &r, &clicked, &again);
		if (v->tip)
		{
			UIK_TooltipArea(&r, v->tip);
		}
		if (clicked)
		{
			BVO_Choose(v, NULL, NULL);
		}
		if (again)
		{
			BVO_Send();
		}
	}
	for (i = 0; i < bvo_numVotes && i < BVO_MAX_VOTES; i++)
	{
		const bvoVote_t* v = &bvo_votes[i];

		if (v->section == section && v->type != BVT_ACTION && BVO_Available(v))
		{
			BVO_DrawRow(v, i);
		}
	}
	UIK_EndPanel(&bvo.rowsPanel);
}

/* button that can be off */
static qboolean BVO_Button(const char* label, const uikRect_t* r, qboolean enabled)
{
	if (enabled)
	{
		return UIK_Button(label, r, UIK_TEXT_LARGE);
	}
	UIK_RoundRect(UIK_RR_BUTTON, r->x, r->y, r->w, r->h, uik_theme.fieldBg, NULL);
	UIK_Text(r->x + r->w * 0.5f, r->y + r->h * 0.5f, label, UIK_TEXT_LARGE, uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
	return qfalse;
}

/* vote that is running: text, count, YES / NO */
static void BVO_FooterRunning(void)
{
	uikRect_t r;
	float     tx = BVO_IN_X + 2.0f;
	int       left = ((int)trap_Cvar_VariableValue("ui_voteEnd") - trap_Milliseconds() + 999) / 1000;

	r.w = 70.0f;
	r.h = 22.0f;
	r.y = BVO_FOOT_Y + 15.0f;
	r.x = BVO_IN_X + BVO_IN_W - r.w;
	if (UIK_Button("NO", &r, UIK_TEXT_LARGE))
	{
		trap_Cmd_ExecuteText(EXEC_APPEND, "cmd vote no\n");
		UI_ForceMenuOff();
		return;
	}
	r.x -= r.w + 6.0f;
	if (UIK_Button("YES", &r, UIK_TEXT_LARGE))
	{
		trap_Cmd_ExecuteText(EXEC_APPEND, "cmd vote yes\n");
		UI_ForceMenuOff();
		return;
	}
	r.x -= 80.0f + 6.0f;
	r.w = 80.0f;
	if (UIK_Button("BACK", &r, UIK_TEXT_LARGE))
	{
		UIK_PopScreen();
		return;
	}
	UIK_PushClip(tx, BVO_FOOT_Y, r.x - 10.0f - tx, 52.0f);
	UIK_Text(tx, BVO_FOOT_Y + 18.0f, va("Vote: %s", bvo.voteString), UIK_TEXT_LARGE, uik_theme.title, UIK_VCENTER);
	UIK_Text(tx, BVO_FOOT_Y + 35.0f,
	         va(left > 0 && left <= 30 ? "yes %d   no %d   %d s left" : "yes %d   no %d", bvo.yes, bvo.no, left),
	         UIK_TEXT_NORMAL, uik_theme.value, UIK_VCENTER);
	UIK_PopClip();
}

static void BVO_Footer(void)
{
	const bvoChoice_t* c = &bvo.choice;
	uikRect_t          r;
	float              tx = BVO_IN_X + 2.0f;

	UIK_FillRect(BVO_IN_X, BVO_FOOT_Y, BVO_IN_W, 1.0f, uik_theme.panelBorder);
	if (bvo.running)
	{
		BVO_FooterRunning();
		return;
	}

	r.w = 120.0f;
	r.h = 22.0f;
	r.y = BVO_FOOT_Y + 15.0f;
	r.x = BVO_IN_X + BVO_IN_W - r.w;
	if (BVO_Button("CALL VOTE", &r, BVO_CanSend()))
	{
		BVO_Send();
		return;
	}
	r.x -= 80.0f + 6.0f;
	r.w = 80.0f;
	if (UIK_Button("BACK", &r, UIK_TEXT_LARGE))
	{
		UIK_PopScreen();
		return;
	}

	if (c->map[0])
	{
		UIK_Image(BEUI_Maps_Shot(BEUI_Maps_Find(c->map)), tx, BVO_FOOT_Y + 8.0f, 48.0f, 36.0f, NULL);
		tx += 58.0f;
	}
	UIK_PushClip(tx, BVO_FOOT_Y, r.x - 10.0f - tx, 52.0f);
	if (bvo.forbidden)
	{
		UIK_Text(tx, BVO_FOOT_Y + 26.0f, "Voting is not allowed on this server", UIK_TEXT_NORMAL, uik_theme.warning, UIK_VCENTER);
	}
	else if (!c->cmd[0])
	{
		UIK_Text(tx, BVO_FOOT_Y + 26.0f, "Choose what to vote for", UIK_TEXT_NORMAL, uik_theme.textDim, UIK_VCENTER);
	}
	else
	{
		UIK_Text(tx, BVO_FOOT_Y + (c->to[0] ? 18.0f : 26.0f), c->title, UIK_TEXT_LARGE, uik_theme.text, UIK_VCENTER);
		if (c->to[0])
		{
			UIK_Text(tx, BVO_FOOT_Y + 35.0f, c->from[0] ? va("%s  ->  %s", c->from, c->to) : c->to, UIK_TEXT_NORMAL,
			         uik_theme.value, UIK_VCENTER);
		}
	}
	UIK_PopClip();
}

static void BVO_Draw(void)
{
	const char* mode;
	qboolean    enter;

	if (uis.realtime >= bvo.nextRefresh)
	{
		BVO_Refresh();
	}
	BVO_MapsFrame();
	BEUI_Maps_Frame();

	/* Enter that no control takes sends the vote */
	enter = (UIK_HasFocus(0) && !UIK_NavActive() && !UIK_ConfirmActive() &&
	         (UIK_KeyPressed(K_ENTER) || UIK_KeyPressed(K_KP_ENTER))) ? qtrue : qfalse;

	UIK_Window(BVO_X, BVO_Y, BVO_W, BVO_H);
	UIK_Text(BVO_IN_X + 2.0f, BVO_Y + 22.0f, "CALL VOTE", UIK_TEXT_TITLE, uik_theme.title, UIK_SHADOW | UIK_VCENTER);
	mode = BEUI_GametypeNameFreeze(bvo.gametype, bvo.freeze);
	UIK_Text(BVO_IN_X + BVO_IN_W - 2.0f, BVO_Y + 22.0f, va("%s on %s%s", mode, bvo.map, bvo.warmup ? "   warmup" : ""),
	         UIK_TEXT_SMALL, uik_theme.textDim, UIK_ALIGN_RIGHT | UIK_VCENTER);

	if (bvo.page == BVO_PAGE_MAPS)
	{
		BVO_DrawMaps();
	}
	else if (bvo.page >= 0)
	{
		BVO_DrawSection(bvo.page);
	}
	else
	{
		BVO_DrawHome();
	}
	if (!uis.activemenu)
	{
		return;   /* a vote was sent, the menu is closed */
	}
	BVO_Footer();
	if (enter && uis.activemenu)
	{
		BVO_Send();
	}
}

/* ESC on a page: back to the home page */
static qboolean BVO_Key(int key, qboolean down)
{
	if (down && key == K_ESCAPE && bvo.page != BVO_PAGE_HOME)
	{
		bvo.page = BVO_PAGE_HOME;
		UIK_SetFocus(0);
		trap_S_StartLocalSound(menu_out_sound, CHAN_LOCAL_SOUND);
		return qtrue;
	}
	return qfalse;
}

static void BVO_Init(void)
{
	memset(&bvo, 0, sizeof(bvo));
	bvo.page = BVO_PAGE_HOME;
	BVO_Refresh();
	BVO_MapsInit();
}

static const uikScreen_t beui_voteScreen =
{
	"vote",
	BVO_Init,
	BVO_Draw,
	NULL,
	BVO_Key,
	0
};

/* only ruthless servers (voteflags in the serverinfo) get the window */
qboolean BEUI_VoteSupported(void)
{
	bvo_info[0] = 0;
	trap_GetConfigString(CS_SERVERINFO, bvo_info, sizeof(bvo_info));
	return Info_ValueForKey(bvo_info, "voteflags")[0] ? qtrue : qfalse;
}

void BEUI_OpenVote(void)
{
	if (!BEUI_VoteSupported())
	{
		return;
	}
	UIK_PushScreen(&beui_voteScreen, qfalse);
}
