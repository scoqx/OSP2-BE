/*
===========================================================================
beui_team.c - join a team / spectate (in-game menu, TEAM)

A window in the middle of the screen, the game is seen around it.

  team games          other games
  RED    | BLUE       players
  names  | names      names
  [JOIN] | [JOIN]     [JOIN GAME]
  spectators, [SPECTATE]
  [BACK]  [AUTO JOIN]

Names come from the player configstrings. Joining closes the menu, as in the
classic one.
===========================================================================
*/

#include "../beui_local.h"

#define BTM_W           440.0f
#define BTM_H           316.0f
#define BTM_X           (320.0f - BTM_W * 0.5f)
#define BTM_Y           (240.0f - BTM_H * 0.5f)
#define BTM_PAD         14.0f
#define BTM_TOP         (BTM_Y + 50.0f)
#define BTM_COL_H       168.0f     /* title, names, button */
#define BTM_TITLE_H     20.0f
#define BTM_BUTTON_H    22.0f
#define BTM_ROW_H       17.0f
#define BTM_REFRESH_MS  200

typedef struct
{
	char      name[40];       /* with color codes */
	int       clientNum;
	int       team;
	qboolean  bot;
	qhandle_t icon;
} btmPlayer_t;

typedef struct
{
	btmPlayer_t players[MAX_CLIENTS];
	int         numPlayers;
	int         count[TEAM_NUM_TEAMS];
	int         gametype;
	int         freeze;
	char        map[MAX_QPATH];
	int         clientNum;      /* we */
	int         team;           /* ours */
	int         nextRefresh;
	qboolean    focusFirst;     /* the first button drawn takes the keyboard focus */
	qboolean    autoOpened;     /* opened on join (ui_teammenu): SPECTATING stays clickable */
	uikPanel_t  panels[TEAM_NUM_TEAMS];
} beuiTeam_t;

static beuiTeam_t btm;

static const vec4_t btm_inner = { 0.0f, 0.0f, 0.0f, 0.25f };   /* panels inside the window */

/* --------------------------------------------------------------------- */

static void BTM_Refresh(void)
{
	char            info[MAX_INFO_STRING];
	uiClientState_t cs;
	btmPlayer_t*    p;
	int             maxClients;
	int             i;

	btm.nextRefresh = uis.realtime + BTM_REFRESH_MS;
	trap_GetClientState(&cs);
	btm.clientNum = cs.clientNum;   /* the followed player while spectating */
	{
		char own[16];

		trap_Cvar_VariableStringBuffer("cg_ownClientNum", own, sizeof(own));
		if (own[0] && atoi(own) >= 0 && atoi(own) < MAX_CLIENTS)
		{
			btm.clientNum = atoi(own);
		}
	}

	trap_GetConfigString(CS_SERVERINFO, info, sizeof(info));
	btm.gametype = atoi(Info_ValueForKey(info, "g_gametype"));
	Q_strncpyz(btm.map, Info_ValueForKey(info, "mapname"), sizeof(btm.map));
	maxClients = atoi(Info_ValueForKey(info, "sv_maxclients"));
	if (maxClients < 1 || maxClients > MAX_CLIENTS)
	{
		maxClients = MAX_CLIENTS;
	}
	info[0] = 0;
	trap_GetConfigString(CS_OSP_FREEZE_GAME_TYPE, info, sizeof(info));
	btm.freeze = atoi(info);

	btm.numPlayers = 0;
	btm.team = -1;
	memset(btm.count, 0, sizeof(btm.count));
	for (i = 0; i < maxClients; i++)
	{
		info[0] = 0;
		trap_GetConfigString(CS_PLAYERS + i, info, sizeof(info));
		if (!info[0])
		{
			continue;
		}
		p = &btm.players[btm.numPlayers++];
		p->clientNum = i;
		p->bot = atoi(Info_ValueForKey(info, "skill")) ? qtrue : qfalse;
		p->team = atoi(Info_ValueForKey(info, "t"));
		if (p->team < 0 || p->team >= TEAM_NUM_TEAMS)
		{
			p->team = TEAM_SPECTATOR;
		}
		/* Clan Arena: the dead are sent as spectators, their real team is in "rt" */
		if (btm.gametype >= GT_CA && p->team == TEAM_SPECTATOR)
		{
			const int rt = atoi(Info_ValueForKey(info, "rt"));

			if (rt == TEAM_RED || rt == TEAM_BLUE)
			{
				p->team = rt;
			}
		}
		p->icon = BEUI_ModelIcon(Info_ValueForKey(info, "model"));
		Q_strncpyz(p->name, Info_ValueForKey(info, "n"), sizeof(p->name));
		btm.count[p->team]++;
		if (i == btm.clientNum)
		{
			btm.team = p->team;
		}
	}
}

static void BTM_Join(const char* team)
{
	trap_Cmd_ExecuteText(EXEC_APPEND, va("cmd team %s\n", team));
	UI_ForceMenuOff();
}

/* the smaller team; we are not counted in our own */
static const char* BTM_AutoTeam(void)
{
	int red = btm.count[TEAM_RED] - (btm.team == TEAM_RED ? 1 : 0);
	int blue = btm.count[TEAM_BLUE] - (btm.team == TEAM_BLUE ? 1 : 0);

	if (red == blue)
	{
		/* no need to move out of a team that is not bigger */
		if (btm.team == TEAM_RED || btm.team == TEAM_BLUE)
		{
			return btm.team == TEAM_RED ? "red" : "blue";
		}
		return (uis.realtime & 64) ? "red" : "blue";
	}
	return red < blue ? "red" : "blue";
}

/* --------------------------------------------------------------------- */

/* rounded outline around our name in the spectator line: x is where the name starts, w its width */
static void BTM_OwnFrame(float x, float cy, float w)
{
	float fx = (float)(int)(x - 3.0f);
	float fy = (float)(int)(cy - 7.0f);
	float fw = (float)(int)(w + 7.0f);

	UIK_RoundRect(UIK_RR_BUTTON, fx, fy, fw, 14.0f, NULL, uik_theme.highlight);
}

/* button; off: the state we are in already */
static qboolean BTM_Button(const char* label, const uikRect_t* r, uikTextSize_t size, qboolean enabled)
{
	if (enabled)
	{
		if (btm.focusFirst)
		{
			btm.focusFirst = qfalse;
			UIK_NavFocusNext();
		}
		return UIK_Button(label, r, size);
	}
	UIK_RoundRect(UIK_RR_BUTTON, r->x, r->y, r->w, r->h, uik_theme.fieldBg, NULL);
	UIK_Text(r->x + r->w * 0.5f, r->y + r->h * 0.5f, label, size, uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
	return qfalse;
}

static void BTM_DrawNames(int team, float x, float y, float w, float h, const float* color)
{
	uikRect_t r;
	int       i;

	if (!btm.count[team])
	{
		UIK_Text(x + w * 0.5f, y + 14.0f, "empty", UIK_TEXT_SMALL, uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
		return;
	}
	UIK_BeginPanel(&btm.panels[team], va("team%d", team), x, y, w, h);
	for (i = 0; i < btm.numPlayers; i++)
	{
		const btmPlayer_t* p = &btm.players[i];
		float              cy;

		if (p->team != team)
		{
			continue;
		}
		r = UIK_PanelRow(&btm.panels[team], BTM_ROW_H);
		if (!UIK_PanelRowVisible(&btm.panels[team], &r))
		{
			continue;
		}
		r.h -= 1.0f;
		cy = r.y + r.h * 0.5f;
		if (p->clientNum == btm.clientNum)
		{
			UIK_SelectRow(r.x, r.y, r.w, r.h);
			UIK_RoundRect(UIK_RR_ROW, r.x, r.y, r.w, r.h, NULL, uik_theme.highlight);
		}
		UIK_Image(p->icon, r.x + 2.0f, r.y + 1.0f, 14.0f, 14.0f, NULL);
		UIK_PushClip(r.x + 18.0f, r.y, r.w - 18.0f - (p->bot ? 20.0f : 0.0f), r.h);
		UIK_Text(r.x + 20.0f, cy, p->name, UIK_TEXT_NORMAL, color, UIK_VCENTER | UIK_NAME);
		UIK_PopClip();
		if (p->bot)
		{
			UIK_Text(r.x + r.w - 3.0f, cy, "bot", UIK_TEXT_SMALL, uik_theme.textDim, UIK_ALIGN_RIGHT | UIK_VCENTER);
		}
	}
	UIK_EndPanel(&btm.panels[team]);
}

/* one team: colored title, names, button; qtrue when the menu was closed */
static qboolean BTM_DrawTeam(int team, const char* title, const char* label, const char* ownLabel, const char* arg,
                             float x, float y, float w)
{
	uikRect_t r;
	vec4_t    text;
	vec4_t    bg;
	float     cy;

	if (team == TEAM_RED || team == TEAM_BLUE)
	{
		BEUI_TeamColors(team, text, bg);
	}
	else
	{
		Vector4Copy(uik_theme.title, text);
		Vector4Copy(uik_theme.rowHover, bg);
	}

	UIK_RoundRect(UIK_RR_PANEL, x, y, w, BTM_COL_H, btm_inner, btm.team == team ? uik_theme.highlight : NULL);
	UIK_RoundRect(UIK_RR_ROW, x + 3.0f, y + 3.0f, w - 6.0f, BTM_TITLE_H, bg, NULL);
	cy = y + 3.0f + BTM_TITLE_H * 0.5f;
	UIK_Text(x + 11.0f, cy, title, UIK_TEXT_LARGE, text, UIK_VCENTER | UIK_SHADOW);
	UIK_Text(x + w - 11.0f, cy, va("%d", btm.count[team]), UIK_TEXT_LARGE, text, UIK_ALIGN_RIGHT | UIK_VCENTER | UIK_SHADOW);

	y += BTM_TITLE_H + 6.0f;
	BTM_DrawNames(team, x + 4.0f, y, w - 6.0f, BTM_COL_H - BTM_TITLE_H - BTM_BUTTON_H - 16.0f, uik_theme.text);

	r.x = x + 5.0f;
	r.w = w - 10.0f;
	r.h = BTM_BUTTON_H;
	r.y = y - BTM_TITLE_H - 6.0f + BTM_COL_H - BTM_BUTTON_H - 5.0f;
	if (BTM_Button(btm.team == team ? ownLabel : label, &r, UIK_TEXT_LARGE, btm.team != team ? qtrue : qfalse))
	{
		BTM_Join(arg);
		return qtrue;
	}
	return qfalse;
}

/* spectators: names in one line, a button; qtrue when the menu was closed.
   Each name is drawn on its own: its effects (^F, ^B...) do not reach the next one. */
static qboolean BTM_DrawSpectators(float x, float y, float w)
{
	uikRect_t r;
	float     textX;
	float     clipW;
	float     nx;
	float     cy;
	qboolean  any;
	int       i;

	UIK_RoundRect(UIK_RR_PANEL, x, y, w, 34.0f, btm_inner, btm.team == TEAM_SPECTATOR ? uik_theme.highlight : NULL);
	r.w = 110.0f;
	r.h = BTM_BUTTON_H;
	r.x = x + w - r.w - 6.0f;
	r.y = y + 6.0f;
	if (BTM_Button(btm.team == TEAM_SPECTATOR ? "SPECTATING" : "SPECTATE", &r, UIK_TEXT_LARGE,
	               (btm.team != TEAM_SPECTATOR || btm.autoOpened) ? qtrue : qfalse))
	{
		if (btm.team == TEAM_SPECTATOR)
		{
			UI_ForceMenuOff();   /* stay a spectator, just close the menu */
			return qtrue;
		}
		BTM_Join("spectator");
		return qtrue;
	}

	textX = x + 10.0f;
	clipW = r.x - 8.0f - textX;
	cy = y + 24.0f;
	/* 4px more on the left: the frame of the first name */
	UIK_PushClip(textX - 4.0f, y, clipW + 4.0f, 34.0f);
	UIK_Text(textX, y + 11.0f, va("Spectators  %d", btm.count[TEAM_SPECTATOR]), UIK_TEXT_NORMAL, uik_theme.title, UIK_VCENTER);

	nx = textX;
	any = qfalse;
	for (i = 0; i < btm.numPlayers && nx < textX + clipW; i++)
	{
		const btmPlayer_t* p = &btm.players[i];
		float              nw;

		if (p->team != TEAM_SPECTATOR)
		{
			continue;
		}
		if (any)
		{
			UIK_Text(nx, cy, ", ", UIK_TEXT_SMALL, uik_theme.text, UIK_VCENTER);
			nx += UIK_TextWidthDrawn(", ", UIK_TEXT_SMALL);
		}
		any = qtrue;
		nw = UIK_NameWidth(p->name, UIK_TEXT_SMALL);
		if (p->clientNum == btm.clientNum)
		{
			BTM_OwnFrame(nx, cy, nw);
		}
		UIK_Text(nx, cy, p->name, UIK_TEXT_SMALL, uik_theme.text, UIK_VCENTER | UIK_NAME);
		nx += nw;
	}
	if (!any)
	{
		UIK_Text(textX, cy, "nobody", UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	}
	UIK_PopClip();
	return qfalse;
}

static void BTM_Draw(void)
{
	uikRect_t   r;
	const char* mode;
	float       x0 = BTM_X + BTM_PAD;
	float       w = BTM_W - 2.0f * BTM_PAD;
	float       colW;
	float       y;
	qboolean    teams;

	if (uis.realtime >= btm.nextRefresh)
	{
		BTM_Refresh();
	}
	teams = (btm.gametype >= GT_TEAM) ? qtrue : qfalse;

	UIK_Window(BTM_X, BTM_Y, BTM_W, BTM_H);
	UIK_Text(x0, BTM_Y + 24.0f, "TEAM", UIK_TEXT_TITLE, uik_theme.title, UIK_SHADOW | UIK_VCENTER);
	mode = BEUI_GametypeNameFreeze(btm.gametype, btm.freeze);
	UIK_Text(x0 + w, BTM_Y + 24.0f, va("%s   %s", btm.map, mode), UIK_TEXT_SMALL, uik_theme.textDim,
	         UIK_ALIGN_RIGHT | UIK_VCENTER);

	y = BTM_TOP;
	if (teams)
	{
		colW = (w - 10.0f) * 0.5f;
		if (BTM_DrawTeam(TEAM_RED, "RED", "JOIN RED", "YOUR TEAM", "red", x0, y, colW) ||
		        BTM_DrawTeam(TEAM_BLUE, "BLUE", "JOIN BLUE", "YOUR TEAM", "blue", x0 + colW + 10.0f, y, colW))
		{
			return;
		}
	}
	else if (BTM_DrawTeam(TEAM_FREE, "PLAYERS", "JOIN GAME", "YOU ARE IN THE GAME", "free", x0, y, w))
	{
		return;
	}
	y += BTM_COL_H + 10.0f;
	if (BTM_DrawSpectators(x0, y, w))
	{
		return;
	}

	/* footer */
	r.x = x0;
	r.y = BTM_Y + BTM_H - 34.0f;
	r.w = 80.0f;
	r.h = 20.0f;
	if (UIK_Button("BACK", &r, UIK_TEXT_LARGE))
	{
		UIK_PopScreen();
		return;
	}
	if (teams)
	{
		const char* autoTeam = BTM_AutoTeam();
		qboolean    own = ((btm.team == TEAM_RED && !strcmp(autoTeam, "red")) ||
		                   (btm.team == TEAM_BLUE && !strcmp(autoTeam, "blue"))) ? qtrue : qfalse;

		r.w = 110.0f;
		r.x = x0 + w - r.w - 6.0f;
		if (BTM_Button("AUTO JOIN", &r, UIK_TEXT_LARGE, own ? qfalse : qtrue))
		{
			BTM_Join(autoTeam);
			return;
		}
		UIK_TooltipArea(&r, "Joins the team with fewer players.");
	}
}

static void BTM_Init(void)
{
	memset(&btm, 0, sizeof(btm));
	btm.focusFirst = qtrue;
	BTM_Refresh();
}

static const uikScreen_t beui_teamScreen =
{
	"team",
	BTM_Init,
	BTM_Draw,
	NULL,
	NULL,
	0
};

void BEUI_OpenTeam(void)
{
	UIK_PushScreen(&beui_teamScreen, qfalse);
}

/* opened on join while still a spectator: the menu can be closed with SPECTATING */
void BEUI_OpenTeamAuto(void)
{
	UIK_PushScreen(&beui_teamScreen, qfalse);
	btm.autoOpened = qtrue;
}
