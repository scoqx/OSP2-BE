/*
===========================================================================
beui_bots.c - bots of the local game (in-game menu, ADD BOT) and the bot
picker of the create server screen (bbt_picks set: nothing goes to the game)

  BOTS  <map, gametype, players>      [search]  |  preview of the bot
  bots                                          |  skill, team, ADD BOT / RANDOM
  (icon tiles)                                  |  bots in the game, X removes one
  [BACK]

Click a tile to look at the bot, double click / Enter adds it.
Ctrl+F or '/': search.

The local game is paused under the menu, and a paused server sends nothing:
after adding or removing a bot it runs for a moment (BBT_Pulse), so the list
of bots follows at once. The bots themselves spawn one by one after the menu
is closed (addbot delay).
===========================================================================
*/

#include "../beui_local.h"

/* window in the middle of the screen, the game is seen around it */
#define BBT_W            580.0f
#define BBT_H            412.0f
#define BBT_X            (320.0f - BBT_W * 0.5f)
#define BBT_Y            (240.0f - BBT_H * 0.5f)
#define BBT_PAD          14.0f
#define BBT_SIDE_W       226.0f    /* right column */
#define BBT_SIDE_X       (BBT_X + BBT_W - BBT_PAD - BBT_SIDE_W)
#define BBT_GRID_X       (BBT_X + BBT_PAD)
#define BBT_GRID_W       (BBT_SIDE_X - 18.0f - BBT_GRID_X)
#define BBT_TOP          (BBT_Y + 54.0f)
#define BBT_BOTTOM       (BBT_Y + BBT_H - 44.0f)
#define BBT_TILE_W       60.0f     /* at least */
#define BBT_TILE_H       64.0f
#define BBT_PREVIEW_Y    (BBT_Y + 14.0f)
#define BBT_PREVIEW_H    128.0f
#define BBT_ROW_H        18.0f
#define BBT_REFRESH_MS   100
#define BBT_PULSE_MS     400
#define BBT_PULSE_FRAMES 20
#define BBT_DELAY_FIRST  1000      /* addbot delays, as in the classic menu */
#define BBT_DELAY_STEP   1500

typedef struct
{
	char      key[32];     /* "name" of bots.txt: what addbot takes */
	char      name[32];    /* name in the game, no color codes */
	char      model[MAX_QPATH];
	qhandle_t icon;
	qboolean  iconDone;
	int       inGame;      /* how many of them are in the game */
} bbtBot_t;

typedef struct
{
	int       clientNum;
	char      name[32];    /* with color codes */
	int       team;
	int       skill;
	qhandle_t icon;
} bbtPlayer_t;

typedef struct
{
	bbtBot_t      bots[MAX_BOTS];
	int           numBots;
	int           shown[MAX_BOTS];
	int           numShown;
	int           selected;      /* in bots[], -1 none */
	char          search[32];
	char          appliedSearch[32];

	bbtPlayer_t   players[MAX_CLIENTS];
	int           numPlayers;    /* bots in the game */
	int           numClients;
	int           maxClients;
	int           gametype;
	char          map[32];
	int           nextRefresh;

	int           teamCount[2];  /* red, blue: players at opening and bots added since */
	int           delay;
	int           pauseAt;       /* pause the game again at this time, 0 - not running */
	int           pauseFrames;

	uikPanel_t    gridPanel;
	uikPanel_t    listPanel;
	beuiPreview_t preview;
} beuiBots_t;

static beuiBots_t      bbt;
static beuiBotPicks_t* bbt_picks;   /* picker: the list being made, NULL - the running game */

/* kept between openings */
static int bbt_skill = -1;
static const vec4_t bbt_inner = { 0.0f, 0.0f, 0.0f, 0.25f };   /* panels inside the window */
static int bbt_team;

static const char* const bbt_skillNumbers[] = { "1", "2", "3", "4", "5" };
static const char* const bbt_skillNames[] = { "I Can Win", "Bring It On", "Hurt Me Plenty", "Hardcore", "Nightmare!" };
static const char* const bbt_teamNames[] = { "Auto", "Red", "Blue" };

/* --------------------------------------------------------------------- */
/* data                                                                  */
/* --------------------------------------------------------------------- */

qhandle_t BEUI_ModelIcon(const char* modelAndSkin)
{
	char        model[MAX_QPATH];
	const char* skin = "default";
	char*       slash;
	qhandle_t   icon;

	Q_strncpyz(model, modelAndSkin, sizeof(model));
	slash = strchr(model, '/');
	if (slash)
	{
		*slash = 0;
		skin = slash + 1;
	}
	icon = trap_R_RegisterShaderNoMip(va("models/players/%s/icon_%s", model, skin));
	if (!icon && Q_stricmp(skin, "default"))
	{
		icon = trap_R_RegisterShaderNoMip(va("models/players/%s/icon_default", model));
	}
	return icon;
}

static int QDECL BBT_Compare(const void* a, const void* b)
{
	return Q_stricmp(((const bbtBot_t*)a)->name, ((const bbtBot_t*)b)->name);
}

static void BBT_LoadBots(void)
{
	const char* info;
	bbtBot_t*   b;
	int         n;
	int         i;

	bbt.numBots = 0;
	n = UI_GetNumBots();
	for (i = 0; i < n && bbt.numBots < MAX_BOTS; i++)
	{
		info = UI_GetBotInfoByNumber(i);
		if (!info)
		{
			continue;
		}
		b = &bbt.bots[bbt.numBots];
		Q_strncpyz(b->key, Info_ValueForKey(info, "name"), sizeof(b->key));
		if (!b->key[0])
		{
			continue;
		}
		Q_strncpyz(b->name, Info_ValueForKey(info, "funname"), sizeof(b->name));
		Q_CleanStr(b->name);
		if (!b->name[0])
		{
			Q_strncpyz(b->name, b->key, sizeof(b->name));
			Q_CleanStr(b->name);
		}
		Q_strncpyz(b->model, Info_ValueForKey(info, "model"), sizeof(b->model));
		if (!b->model[0])
		{
			Q_strncpyz(b->model, "visor/default", sizeof(b->model));
		}
		b->icon = 0;
		b->iconDone = qfalse;
		b->inGame = 0;
		bbt.numBots++;
	}
	if (bbt.numBots > 1)
	{
		qsort(bbt.bots, bbt.numBots, sizeof(bbt.bots[0]), BBT_Compare);
	}
}

static void BBT_FillShown(void)
{
	qboolean selShown = qfalse;
	int      i;

	bbt.numShown = 0;
	for (i = 0; i < bbt.numBots; i++)
	{
		if (bbt.search[0] && !Q_stristr(bbt.bots[i].name, bbt.search) && !Q_stristr(bbt.bots[i].key, bbt.search))
		{
			continue;
		}
		if (i == bbt.selected)
		{
			selShown = qtrue;
		}
		bbt.shown[bbt.numShown++] = i;
	}
	if (!selShown)
	{
		bbt.selected = bbt.numShown ? bbt.shown[0] : -1;
	}
	Q_strncpyz(bbt.appliedSearch, bbt.search, sizeof(bbt.appliedSearch));
}

/* picker: the chosen bots instead of the players of the game */
static void BBT_RefreshPicks(void)
{
	bbtPlayer_t* p;
	int          i;
	int          j;

	for (i = 0; i < bbt.numBots; i++)
	{
		bbt.bots[i].inGame = 0;
	}
	bbt.gametype = bbt_picks->teams ? GT_TEAM : GT_FFA;
	bbt.maxClients = bbt_picks->max;
	bbt.numClients = bbt_picks->count;
	bbt.numPlayers = bbt_picks->count;
	for (i = 0; i < bbt_picks->count; i++)
	{
		const beuiBotPick_t* k = &bbt_picks->bots[i];

		p = &bbt.players[i];
		p->clientNum = i;
		p->skill = k->skill;
		p->team = k->team == 1 ? TEAM_RED : (k->team == 2 ? TEAM_BLUE : TEAM_FREE);
		p->icon = BEUI_ModelIcon(k->model);
		Q_strncpyz(p->name, k->name, sizeof(p->name));
		for (j = 0; j < bbt.numBots; j++)
		{
			if (!Q_stricmp(bbt.bots[j].key, k->key))
			{
				bbt.bots[j].inGame++;
				break;
			}
		}
	}
	bbt.nextRefresh = uis.realtime + BBT_REFRESH_MS;
}

/* players and server settings from the configstrings */
static void BBT_Refresh(void)
{
	char         info[MAX_INFO_STRING];
	char         clean[32];
	bbtPlayer_t* p;
	int          skill;
	int          i;
	int          j;

	if (bbt_picks)
	{
		BBT_RefreshPicks();
		return;
	}

	trap_GetConfigString(CS_SERVERINFO, info, sizeof(info));
	bbt.maxClients = atoi(Info_ValueForKey(info, "sv_maxclients"));
	if (bbt.maxClients > MAX_CLIENTS)
	{
		bbt.maxClients = MAX_CLIENTS;
	}
	bbt.gametype = atoi(Info_ValueForKey(info, "g_gametype"));
	Q_strncpyz(bbt.map, Info_ValueForKey(info, "mapname"), sizeof(bbt.map));

	for (i = 0; i < bbt.numBots; i++)
	{
		bbt.bots[i].inGame = 0;
	}
	bbt.numPlayers = 0;
	bbt.numClients = 0;
	for (i = 0; i < bbt.maxClients; i++)
	{
		trap_GetConfigString(CS_PLAYERS + i, info, sizeof(info));
		if (!info[0])
		{
			continue;
		}
		bbt.numClients++;
		/* only bots have it */
		skill = atoi(Info_ValueForKey(info, "skill"));
		if (!skill)
		{
			continue;
		}
		p = &bbt.players[bbt.numPlayers++];
		p->clientNum = i;
		p->skill = skill;
		p->team = atoi(Info_ValueForKey(info, "t"));
		p->icon = BEUI_ModelIcon(Info_ValueForKey(info, "model"));
		Q_strncpyz(p->name, Info_ValueForKey(info, "n"), sizeof(p->name));

		Q_strncpyz(clean, p->name, sizeof(clean));
		Q_CleanStr(clean);
		for (j = 0; j < bbt.numBots; j++)
		{
			if (!Q_stricmp(bbt.bots[j].name, clean))
			{
				bbt.bots[j].inGame++;
				break;
			}
		}
	}
	bbt.nextRefresh = uis.realtime + BBT_REFRESH_MS;
}

/* --------------------------------------------------------------------- */
/* actions                                                               */
/* --------------------------------------------------------------------- */

/* lets the paused game run for a moment: it takes the command and tells us the result */
static void BBT_Pulse(void)
{
	trap_Cvar_Set("cl_paused", "0");
	bbt.pauseAt = uis.realtime + BBT_PULSE_MS;
	/* loading the bot can take longer than the pulse: some frames too */
	bbt.pauseFrames = BBT_PULSE_FRAMES;
}

static void BBT_PulseFrame(void)
{
	if (!bbt.pauseAt)
	{
		return;
	}
	if (bbt.pauseFrames > 0)
	{
		bbt.pauseFrames--;
	}
	if (!bbt.pauseFrames && uis.realtime >= bbt.pauseAt)
	{
		bbt.pauseAt = 0;
		trap_Cvar_Set("cl_paused", "1");
	}
}

/* NULL: bots can be added, else why not */
static const char* BBT_CannotAdd(void)
{
	if (bbt_picks)
	{
		return bbt_picks->count >= bbt_picks->max || bbt_picks->count >= BEUI_MAX_BOTPICKS
		       ? "No free slots (Max players)" : NULL;
	}
	if (!trap_Cvar_VariableValue("sv_running"))
	{
		return "Bots can be added only in a local game";
	}
	if (!trap_Cvar_VariableValue("bot_enable"))
	{
		return "Bots are off: set bot_enable 1 and restart the map";
	}
	if (bbt.gametype == GT_SINGLE_PLAYER)
	{
		return "Not in the single player game";
	}
	if (bbt.maxClients > 0 && bbt.numClients >= bbt.maxClients)
	{
		return "The server is full (sv_maxclients)";
	}
	return NULL;
}

/* bot of bbt.bots to the end of the list, with the skill and team set on the screen */
static void BBT_AddPick(beuiBotPicks_t* picks, int bot)
{
	beuiBotPick_t* k;

	if (picks->count >= picks->max || picks->count >= BEUI_MAX_BOTPICKS)
	{
		return;
	}
	k = &picks->bots[picks->count++];
	Q_strncpyz(k->key, bbt.bots[bot].key, sizeof(k->key));
	Q_strncpyz(k->name, bbt.bots[bot].name, sizeof(k->name));
	Q_strncpyz(k->model, bbt.bots[bot].model, sizeof(k->model));
	k->skill = bbt_skill + 1;
	k->team = bbt_team;
}

static void BBT_Add(int bot)
{
	const char* team = "free";

	if (bot < 0 || bot >= bbt.numBots || BBT_CannotAdd())
	{
		return;
	}
	if (bbt_picks)
	{
		BBT_AddPick(bbt_picks, bot);
		BBT_Refresh();
		return;
	}
	if (bbt.gametype >= GT_TEAM)
	{
		/* auto: the game would put all bots added in the menu into one team
		   (they join later, it does not count them yet) */
		int t = bbt_team ? bbt_team - 1 : (bbt.teamCount[1] < bbt.teamCount[0] ? 1 : 0);

		bbt.teamCount[t]++;
		team = t ? "blue" : "red";
	}
	trap_Cmd_ExecuteText(EXEC_APPEND, va("addbot \"%s\" %i %s %i\n", bbt.bots[bot].key, bbt_skill + 1, team, bbt.delay));
	bbt.delay += BBT_DELAY_STEP;
	BBT_Pulse();
}

/* any of the shown bots, one that is not in the game if there is such */
static void BBT_AddRandom(void)
{
	int start;
	int i;
	int b;
	int bot;

	if (!bbt.numShown)
	{
		return;
	}
	start = (int)(random() * bbt.numShown) % bbt.numShown;
	bot = bbt.shown[start];
	for (i = 0; i < bbt.numShown; i++)
	{
		b = bbt.shown[(start + i) % bbt.numShown];
		if (!bbt.bots[b].inGame)
		{
			bot = b;
			break;
		}
	}
	bbt.selected = bot;
	BBT_Add(bot);
}

static void BBT_Remove(int clientNum)
{
	if (bbt_picks)
	{
		int i;

		for (i = clientNum; i < bbt_picks->count - 1; i++)
		{
			bbt_picks->bots[i] = bbt_picks->bots[i + 1];
		}
		if (clientNum >= 0 && clientNum < bbt_picks->count)
		{
			bbt_picks->count--;
		}
		BBT_Refresh();
		return;
	}
	trap_Cmd_ExecuteText(EXEC_APPEND, va("clientkick %i\n", clientNum));
	BBT_Pulse();
}

static void BBT_RemoveAll(qboolean yes)
{
	int i;

	if (!yes)
	{
		return;
	}
	if (bbt_picks)
	{
		bbt_picks->count = 0;
		BBT_Refresh();
		return;
	}
	for (i = 0; i < bbt.numPlayers; i++)
	{
		BBT_Remove(bbt.players[i].clientNum);
	}
	bbt.delay = BBT_DELAY_FIRST;
}

/* --------------------------------------------------------------------- */
/* drawing                                                               */
/* --------------------------------------------------------------------- */

/* UIK_Button that can be off */
static qboolean BBT_Button(const char* label, const uikRect_t* r, uikTextSize_t size, qboolean enabled)
{
	if (enabled)
	{
		return UIK_Button(label, r, size);
	}
	UIK_RoundRect(UIK_RR_BUTTON, r->x, r->y, r->w, r->h, uik_theme.fieldBg, NULL);
	UIK_Text(r->x + r->w * 0.5f, r->y + r->h * 0.5f, label, size, uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
	return qfalse;
}

static void BBT_DrawTile(bbtBot_t* b, const uikRect_t* tile, uikId_t id, qboolean sel)
{
	static vec4_t badgeBg = { 0.0f, 0.0f, 0.0f, 0.8f };
	qboolean      hot = UIK_IsHotNav(id);

	if (!b->iconDone)
	{
		b->iconDone = qtrue;
		b->icon = BEUI_ModelIcon(b->model);
	}

	UIK_RoundRect(UIK_RR_LIST, tile->x, tile->y, tile->w, tile->h,
	              sel ? uik_theme.accentBg : (UIK_FADE(hot, uik_theme.fieldBg, uik_theme.rowHover)), NULL);
	if (sel || hot)
	{
		UIK_RoundRect(UIK_RR_LIST, tile->x, tile->y, tile->w, tile->h, NULL, uik_theme.highlight);
	}
	if (UIK_NavFocused(id))
	{
		/* keyboard focus: a second frame inside */
		UIK_RoundRect(UIK_RR_LIST, tile->x + 2.0f, tile->y + 2.0f, tile->w - 4.0f, tile->h - 4.0f, NULL, uik_theme.highlight);
	}
	UIK_Image(b->icon, tile->x + (tile->w - 44.0f) * 0.5f, tile->y + 4.0f, 44.0f, 44.0f, NULL);

	UIK_PushClip(tile->x + 1.0f, tile->y, tile->w - 2.0f, tile->h);
	UIK_Text(tile->x + tile->w * 0.5f, tile->y + tile->h - 7.0f, b->name, UIK_TEXT_SMALL,
	         UIK_HOT(sel || hot, uik_theme.text), UIK_ALIGN_CENTER | UIK_VCENTER);
	UIK_PopClip();

	/* already in the game */
	if (b->inGame)
	{
		UIK_RoundRect(UIK_RR_FIELD, tile->x + tile->w - 17.0f, tile->y + 3.0f, 14.0f, 11.0f, badgeBg, uik_theme.accent);
		UIK_Text(tile->x + tile->w - 10.0f, tile->y + 8.5f, va("%d", b->inGame), UIK_TEXT_SMALL, uik_theme.accent,
		         UIK_ALIGN_CENTER | UIK_VCENTER);
	}
}

static void BBT_DrawGrid(void)
{
	uikRect_t row;
	uikRect_t tile;
	uikId_t   id;
	float     tileW;
	int       cols;
	int       i;

	UIK_RoundRect(UIK_RR_PANEL, BBT_GRID_X - 4.0f, BBT_TOP - 4.0f, BBT_GRID_W + 8.0f, BBT_BOTTOM - BBT_TOP + 8.0f,
	              bbt_inner, NULL);
	if (!bbt.numShown)
	{
		UIK_Text(BBT_GRID_X + BBT_GRID_W * 0.5f, BBT_TOP + 60.0f,
		         bbt.search[0] ? "No bots matching your search" : "No bots found",
		         UIK_TEXT_NORMAL, uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
	}

	cols = (int)((BBT_GRID_W - UIK_SCROLLBAR_SPACE - 2.0f) / BBT_TILE_W);
	if (cols < 1)
	{
		cols = 1;
	}

	UIK_BeginPanel(&bbt.gridPanel, "bots", BBT_GRID_X, BBT_TOP, BBT_GRID_W, BBT_BOTTOM - BBT_TOP);
	UIK_PushId("bots");
	memset(&row, 0, sizeof(row));
	for (i = 0; i < bbt.numShown; i++)
	{
		int      bot = bbt.shown[i];
		qboolean sel = (bot == bbt.selected) ? qtrue : qfalse;

		if (i % cols == 0)
		{
			row = UIK_PanelRow(&bbt.gridPanel, BBT_TILE_H);
		}
		tileW = row.w / cols;
		tile.x = row.x + (i % cols) * tileW;
		tile.y = row.y;
		tile.w = tileW - 2.0f;
		tile.h = BBT_TILE_H - 2.0f;
		if (!UIK_PanelRowVisible(&bbt.gridPanel, &tile))
		{
			continue;
		}

		UIK_PushIdInt(bot);
		id = UIK_Id("tile");
		if (UIK_ClickNav(id, &tile))
		{
			qboolean add = (UIK_NavActivate(id) || UIK_LastClickDouble()) ? qtrue : qfalse;

			bbt.selected = bot;
			sel = qtrue;
			trap_S_StartLocalSound(add ? menu_in_sound : menu_move_sound, CHAN_LOCAL_SOUND);
			if (add)
			{
				BBT_Add(bot);
			}
		}
		else if (UIK_NavFocused(id) && !sel)
		{
			/* the tile the keyboard moves to is selected */
			bbt.selected = bot;
			sel = qtrue;
		}
		if (sel)
		{
			UIK_NavSelected(id);
		}
		BBT_DrawTile(&bbt.bots[bot], &tile, id, sel);
		UIK_PopId();
	}
	UIK_PopId();
	UIK_EndPanel(&bbt.gridPanel);
}

/* skill, team, buttons; returns the y below the panel */
static float BBT_DrawOptions(float x, float y, float w)
{
	const char* why = BBT_CannotAdd();
	qboolean    teams = (bbt.gametype >= GT_TEAM) ? qtrue : qfalse;
	qboolean    enabled = (!why && bbt.selected >= 0) ? qtrue : qfalse;
	uikRect_t   r;
	float       top = y;
	float       h = teams ? 96.0f : 64.0f;

	UIK_RoundRect(UIK_RR_PANEL, x - 4.0f, y, w + 8.0f, h, bbt_inner, NULL);
	y += 6.0f;

	UIK_Text(x + 2.0f, y + 5.0f, "Skill", UIK_TEXT_SMALL, uik_theme.text, UIK_VCENTER);
	UIK_Text(x + w - 2.0f, y + 5.0f, bbt_skillNames[bbt_skill], UIK_TEXT_SMALL, uik_theme.value, UIK_ALIGN_RIGHT | UIK_VCENTER);
	y += 11.0f;
	r.x = x;
	r.y = y;
	r.w = w;
	r.h = 16.0f;
	UIK_Segmented("skill", bbt_skillNumbers, ARRAY_LEN(bbt_skillNumbers), &bbt_skill, &r);
	y += 21.0f;

	if (teams)
	{
		UIK_Text(x + 2.0f, y + 5.0f, "Team", UIK_TEXT_SMALL, uik_theme.text, UIK_VCENTER);
		y += 11.0f;
		r.y = y;
		UIK_Segmented("team", bbt_teamNames, ARRAY_LEN(bbt_teamNames), &bbt_team, &r);
		y += 21.0f;
	}

	r.y = y;
	r.h = 20.0f;
	r.w = w * 0.62f - 3.0f;
	if (BBT_Button("ADD BOT", &r, UIK_TEXT_LARGE, enabled))
	{
		BBT_Add(bbt.selected);
	}
	if (why)
	{
		UIK_TooltipArea(&r, why);
	}
	r.x += r.w + 6.0f;
	r.w = x + w - r.x;
	if (BBT_Button("RANDOM", &r, UIK_TEXT_LARGE, enabled))
	{
		BBT_AddRandom();
	}
	UIK_TooltipArea(&r, why ? why : "Adds one of the bots shown in the list");
	return top + h;
}

static void BBT_DrawCross(float cx, float cy, const float* color)
{
	int k;

	for (k = -3; k <= 3; k++)
	{
		UIK_FillRect(cx + k - 0.5f, cy + k - 0.5f, 1.0f, 1.0f, color);
		UIK_FillRect(cx + k - 0.5f, cy - k - 0.5f, 1.0f, 1.0f, color);
	}
}

/* bots in the game */
static void BBT_DrawPlayers(float x, float y, float w)
{
	uikRect_t r;
	uikRect_t b;
	uikId_t   id;
	qboolean  teams = (bbt.gametype >= GT_TEAM) ? qtrue : qfalse;
	int       i;

	UIK_RoundRect(UIK_RR_PANEL, x - 4.0f, y, w + 8.0f, BBT_BOTTOM + 4.0f - y, bbt_inner, NULL);
	UIK_Text(x + 2.0f, y + 12.0f, va(bbt_picks ? "Chosen: %d" : "In game: %d", bbt.numPlayers), UIK_TEXT_MEDIUM, uik_theme.title, UIK_VCENTER);
	if (bbt.numPlayers)
	{
		b.w = 76.0f;
		b.h = 14.0f;
		b.x = x + w - b.w;
		b.y = y + 5.0f;
		if (UIK_Button("REMOVE ALL", &b, UIK_TEXT_SMALL))
		{
			UIK_ConfirmOpen("REMOVE ALL BOTS?", BBT_RemoveAll);
		}
	}
	y += 23.0f;

	if (!bbt.numPlayers)
	{
		UIK_Text(x + w * 0.5f, y + 16.0f, "No bots yet", UIK_TEXT_SMALL, uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
		return;
	}

	UIK_BeginPanel(&bbt.listPanel, "ingame", x, y, w, BBT_BOTTOM - y);
	UIK_PushId("ingame");
	for (i = 0; i < bbt.numPlayers; i++)
	{
		const bbtPlayer_t* p = &bbt.players[i];
		const char*        status;
		const float*       nameColor = uik_theme.text;
		vec4_t             teamText;
		vec4_t             teamBg;
		qboolean           hot;
		float              cy;

		r = UIK_PanelRow(&bbt.listPanel, BBT_ROW_H);
		if (!UIK_PanelRowVisible(&bbt.listPanel, &r))
		{
			continue;
		}
		r.h -= 1.0f;
		cy = r.y + r.h * 0.5f;

		UIK_PushIdInt(p->clientNum);
		b.w = 18.0f;
		b.h = r.h;
		b.x = r.x + r.w - b.w;
		b.y = r.y;
		id = UIK_Id("remove");
		if (UIK_ClickNav(id, &b))
		{
			trap_S_StartLocalSound(menu_out_sound, CHAN_LOCAL_SOUND);
			BBT_Remove(p->clientNum);
		}
		hot = UIK_IsHotNav(id);

		status = va("skill %d", p->skill);
		if (teams && (p->team == TEAM_RED || p->team == TEAM_BLUE))
		{
			BEUI_TeamColors(p->team, teamText, teamBg);
			UIK_RoundRect(UIK_RR_ROW, r.x, r.y, r.w, r.h, teamBg, NULL);
			nameColor = teamText;
		}
		else
		{
			UIK_RoundRect(UIK_RR_ROW, r.x, r.y, r.w, r.h, uik_theme.fieldBg, NULL);
		}
		if (p->team == TEAM_SPECTATOR)
		{
			/* waits for its turn to spawn */
			status = "joining";
		}
		if (hot)
		{
			UIK_RoundRect(UIK_RR_ROW, r.x, r.y, r.w, r.h, NULL, uik_theme.highlight);
		}

		UIK_Image(p->icon, r.x + 2.0f, r.y + 1.0f, 15.0f, 15.0f, NULL);
		UIK_PushClip(r.x + 20.0f, r.y, b.x - 50.0f - r.x - 20.0f, r.h);
		UIK_Text(r.x + 22.0f, cy, p->name, UIK_TEXT_NORMAL, nameColor, UIK_VCENTER);
		UIK_PopClip();
		UIK_Text(b.x - 2.0f, cy, status, UIK_TEXT_SMALL, uik_theme.textDim, UIK_ALIGN_RIGHT | UIK_VCENTER);
		BBT_DrawCross(b.x + b.w * 0.5f, cy, UIK_HOT(hot, uik_theme.textDim));
		UIK_PopId();
	}
	UIK_PopId();
	UIK_EndPanel(&bbt.listPanel);
}

static void BBT_Draw(void)
{
	beuiPreviewSpec_t spec;
	uikRect_t         r;
	const char*       why;
	float             x;
	float             w;
	float             y;
	qboolean          slashFocus = qfalse;
	qboolean          enter;

	BBT_PulseFrame();
	if (uis.realtime >= bbt.nextRefresh)
	{
		BBT_Refresh();
	}

	/* Enter that no control takes adds the selected bot */
	enter = (UIK_HasFocus(0) && !UIK_NavActive() && !UIK_ConfirmActive() &&
	         (UIK_KeyPressed(K_ENTER) || UIK_KeyPressed(K_KP_ENTER))) ? qtrue : qfalse;

	if (UIK_CtrlDown() && (UIK_KeyPressed('f') || UIK_KeyPressed('F')))
	{
		UIK_SetFocus(UIK_Id("search"));
	}
	if (UIK_HasFocus(0) && UIK_KeyPressed('/'))
	{
		UIK_SetFocus(UIK_Id("search"));
		slashFocus = qtrue;
	}

	UIK_Window(BBT_X, BBT_Y, BBT_W, BBT_H);
	UIK_Text(BBT_GRID_X, BBT_Y + 18.0f, "BOTS", UIK_TEXT_TITLE, uik_theme.title, UIK_SHADOW | UIK_VCENTER);
	why = BBT_CannotAdd();
	UIK_Text(BBT_GRID_X + 4.0f, BBT_Y + 38.0f,
	         why ? why : (bbt_picks ? va("for the new server   %d of %d slots", bbt.numClients, bbt.maxClients)
	                      : va("%s   %s   players %d/%d", bbt.map, BEUI_GametypeName(bbt.gametype), bbt.numClients, bbt.maxClients)),
	         UIK_TEXT_SMALL, why ? uik_theme.warning : uik_theme.textDim, UIK_VCENTER);

	/* search */
	r.w = 150.0f;
	r.h = 16.0f;
	r.x = BBT_GRID_X + BBT_GRID_W + 4.0f - r.w;
	r.y = BBT_Y + 10.0f;
	UIK_SearchField("search", bbt.search, sizeof(bbt.search), &r, "Search   (Ctrl+F or /)");
	if (slashFocus && bbt.search[0] && bbt.search[strlen(bbt.search) - 1] == '/')
	{
		bbt.search[strlen(bbt.search) - 1] = 0;
	}
	if (strcmp(bbt.search, bbt.appliedSearch))
	{
		BBT_FillShown();
		bbt.gridPanel.scroll = bbt.gridPanel.target = 0.0f;
	}

	BBT_DrawGrid();

	/* right column */
	x = BBT_SIDE_X;
	w = BBT_SIDE_W;
	if (bbt.selected >= 0)
	{
		const bbtBot_t* b = &bbt.bots[bbt.selected];

		memset(&spec, 0, sizeof(spec));
		spec.modelName = b->model;
		spec.colorsCvar = "";   /* no colors: not our own ones */
		UIK_RoundRect(UIK_RR_PANEL, x - 4.0f, BBT_PREVIEW_Y - 2.0f, w + 8.0f, BBT_PREVIEW_H + 18.0f, bbt_inner, NULL);
		/* square: the camera distance follows the width, a wide box would show only the legs */
		BEUI_PreviewDraw(&bbt.preview, &spec, x + (w - BBT_PREVIEW_H) * 0.5f, BBT_PREVIEW_Y, BBT_PREVIEW_H, BBT_PREVIEW_H);
		UIK_Text(x + w * 0.5f, BBT_PREVIEW_Y + BBT_PREVIEW_H + 7.0f, b->name, UIK_TEXT_LARGE, uik_theme.title,
		         UIK_ALIGN_CENTER | UIK_VCENTER | UIK_SHADOW);
	}
	y = BBT_DrawOptions(x, BBT_PREVIEW_Y + BBT_PREVIEW_H + 22.0f, w);
	BBT_DrawPlayers(x, y + 6.0f, w);

	if (enter)
	{
		trap_S_StartLocalSound(menu_in_sound, CHAN_LOCAL_SOUND);
		BBT_Add(bbt.selected);
	}

	r.x = BBT_GRID_X - 4.0f;
	r.y = BBT_Y + BBT_H - 31.0f;
	r.w = 80.0f;
	r.h = 20.0f;
	if (UIK_Button("BACK", &r, UIK_TEXT_LARGE))
	{
		UIK_PopScreen();
	}
}

/* players already in the teams, for the auto team of the bots added here */
static void BBT_CountTeams(void)
{
	char info[MAX_INFO_STRING];
	int  team;
	int  i;

	for (i = 0; i < bbt.maxClients; i++)
	{
		trap_GetConfigString(CS_PLAYERS + i, info, sizeof(info));
		team = info[0] ? atoi(Info_ValueForKey(info, "t")) : TEAM_FREE;
		if (team == TEAM_RED || team == TEAM_BLUE)
		{
			bbt.teamCount[team - TEAM_RED]++;
		}
	}
}

static void BBT_InitSkill(void)
{
	if (bbt_skill < 0)
	{
		bbt_skill = (int)Com_Clamp(0, 4, (int)trap_Cvar_VariableValue("g_spSkill") - 1);
	}
}

static void BBT_Init(void)
{
	memset(&bbt, 0, sizeof(bbt));
	bbt.selected = -1;
	bbt.delay = BBT_DELAY_FIRST;
	BBT_InitSkill();
	BEUI_PreviewReset(&bbt.preview);
	BBT_LoadBots();
	BBT_FillShown();
	BBT_Refresh();
	if (!bbt_picks)
	{
		BBT_CountTeams();
	}
}

/* back to the in-game menu: the game is paused under it */
static void BBT_Shutdown(void)
{
	if (bbt.pauseAt)
	{
		bbt.pauseAt = 0;
		trap_Cvar_Set("cl_paused", "1");
	}
}

static const uikScreen_t beui_botsScreen =
{
	"bots",
	BBT_Init,
	BBT_Draw,
	BBT_Shutdown,
	NULL,
	UIK_SCR_FULLSCREEN
};

void BEUI_OpenBots(void)
{
	bbt_picks = NULL;
	UIK_PushScreen(&beui_botsScreen, qfalse);
}

/* --------------------------------------------------------------------- */
/* bots of the create server screen                                      */
/* --------------------------------------------------------------------- */

void BEUI_OpenBotPicker(beuiBotPicks_t* picks)
{
	bbt_picks = picks;
	UIK_PushScreen(&beui_botsScreen, qfalse);
}

void BEUI_BotListLoad(void)
{
	BBT_InitSkill();
	BBT_LoadBots();
}

qboolean BEUI_BotPickFill(beuiBotPick_t* pick)
{
	int i;

	for (i = 0; i < bbt.numBots; i++)
	{
		if (!Q_stricmp(bbt.bots[i].key, pick->key))
		{
			Q_strncpyz(pick->name, bbt.bots[i].name, sizeof(pick->name));
			Q_strncpyz(pick->model, bbt.bots[i].model, sizeof(pick->model));
			return qtrue;
		}
	}
	return qfalse;
}

/* any bot, one that is not chosen yet if there is such */
qboolean BEUI_BotPickRandom(beuiBotPicks_t* picks)
{
	int start;
	int bot;
	int i;
	int j;
	int b;

	if (!bbt.numBots || picks->count >= picks->max || picks->count >= BEUI_MAX_BOTPICKS)
	{
		return qfalse;
	}
	start = (int)(random() * bbt.numBots) % bbt.numBots;
	bot = start;
	for (i = 0; i < bbt.numBots; i++)
	{
		b = (start + i) % bbt.numBots;
		for (j = 0; j < picks->count; j++)
		{
			if (!Q_stricmp(picks->bots[j].key, bbt.bots[b].key))
			{
				break;
			}
		}
		if (j == picks->count)
		{
			bot = b;
			break;
		}
	}
	BBT_AddPick(picks, bot);
	return qtrue;
}
