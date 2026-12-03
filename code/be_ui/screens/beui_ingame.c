/*
===========================================================================
beui_ingame.c - new in-game menu (stage 0)

Items lead to the classic q3_ui screens until they are ported.
===========================================================================
*/

#include "../beui_local.h"

#define BEUI_INGAME_SPACING  29   /* many items: closer than in the main menu */
#define BEUI_INGAME_FADE_MS  250  /* ESC: the menu and the shade under it fade in */
#define BEUI_INGAME_FADE_DT  33   /* most one frame may advance the fade */

/*
The fade runs on real time, frame by frame: on a local server ESC pauses the
game and the first frames hitch (the engine clamps them to 200 ms), which
would eat the whole fade in one step. A long frame gives the fade at most
BEUI_INGAME_FADE_DT, so it always plays through.
*/
static qboolean beui_ingameFading;
static int      beui_ingameFadeMs;
static int      beui_ingameFadeLast;   /* trap_Milliseconds of the last frame; -1 - none yet */

void BEUI_InGameFadeFrame(void)
{
	int now;
	int dt;

	if (!beui_ingameFading)
	{
		return;
	}
	now = trap_Milliseconds();
	if (beui_ingameFadeLast >= 0)
	{
		dt = now - beui_ingameFadeLast;
		if (dt < 0)
		{
			dt = 0;
		}
		else if (dt > BEUI_INGAME_FADE_DT)
		{
			dt = BEUI_INGAME_FADE_DT;
		}
		beui_ingameFadeMs += dt;
		if (beui_ingameFadeMs >= BEUI_INGAME_FADE_MS)
		{
			beui_ingameFading = qfalse;
		}
	}
	beui_ingameFadeLast = now;
}

float BEUI_InGameFade(void)
{
	if (!beui_ingameFading)
	{
		return 1.0f;
	}
	return (float)beui_ingameFadeMs / BEUI_INGAME_FADE_MS;
}

static void BEUI_InGame_Team(void)
{
	BEUI_OpenTeam();
}

/* non-team modes: no window, the TEAM item joins or leaves the match directly */
static void BEUI_InGame_JoinMatch(void)
{
	trap_Cmd_ExecuteText(EXEC_APPEND, "cmd team free\n");
	UI_ForceMenuOff();
}

static void BEUI_InGame_SpectateAction(qboolean result)
{
	if (!result)
	{
		return;
	}
	trap_Cmd_ExecuteText(EXEC_APPEND, "cmd team spectator\n");
	UI_ForceMenuOff();
}

static void BEUI_InGame_Spectate(void)
{
	UIK_ConfirmOpen("GO TO SPECTATORS?", BEUI_InGame_SpectateAction);
}

/* gametype from the serverinfo; *team gets our team (spectator if unknown) */
static int BEUI_InGame_GameState(int* team)
{
	char            info[MAX_INFO_STRING];
	char            own[16];
	uiClientState_t cs;
	int             gametype;
	int             clientNum;

	trap_GetConfigString(CS_SERVERINFO, info, sizeof(info));
	gametype = atoi(Info_ValueForKey(info, "g_gametype"));

	trap_GetClientState(&cs);
	clientNum = cs.clientNum;
	trap_Cvar_VariableStringBuffer("cg_ownClientNum", own, sizeof(own));
	if (own[0] && atoi(own) >= 0 && atoi(own) < MAX_CLIENTS)
	{
		clientNum = atoi(own);
	}

	*team = TEAM_SPECTATOR;
	if (clientNum >= 0 && clientNum < MAX_CLIENTS)
	{
		info[0] = 0;
		trap_GetConfigString(CS_PLAYERS + clientNum, info, sizeof(info));
		if (info[0])
		{
			*team = atoi(Info_ValueForKey(info, "t"));
		}
	}
	return gametype;
}

static void BEUI_InGame_Bots(void)
{
	BEUI_OpenBots();
}

static void BEUI_InGame_Vote(void)
{
	BEUI_OpenVote();
}

static void BEUI_InGame_Servers(void)
{
	BEUI_OpenServers();
}

static void BEUI_InGame_ServerInfo(void)
{
	BEUI_OpenServerInfo();
}

static void BEUI_InGame_Player(void)
{
	BEUI_OpenPlayer();
}

static void BEUI_InGame_Settings(void)
{
	BEUI_OpenSettings();
}

static void BEUI_InGame_SuperHud(void)
{
	BEUI_OpenSuperHud();
}

static void BEUI_InGame_Disconnect(void)
{
	trap_Cmd_ExecuteText(EXEC_APPEND, "disconnect\n");
}

static void BEUI_InGame_QuitAction(qboolean result)
{
	if (!result)
	{
		return;
	}
	trap_Cmd_ExecuteText(EXEC_APPEND, "quit\n");
}

static void BEUI_InGame_Quit(void)
{
	UIK_ConfirmOpen("EXIT GAME?", BEUI_InGame_QuitAction);
}

static const beuiListItem_t beui_ingameItems[] =
{
	{ "TEAM",       BEUI_InGame_Team },
	{ "VOTE",       BEUI_InGame_Vote },
	{ "SERVERS",    BEUI_InGame_Servers },
	{ "SERVER INFO", BEUI_InGame_ServerInfo },
	{ "PLAYER",     BEUI_InGame_Player },
	{ "SETTINGS",   BEUI_InGame_Settings },
	{ "SUPERHUD",   BEUI_InGame_SuperHud },
	{ "DISCONNECT", BEUI_InGame_Disconnect },
	{ "QUIT",       BEUI_InGame_Quit },
};

/* on a local server the game is paused under the menu, so the server browser does not work;
   bots can be added only there */
static const beuiListItem_t beui_ingameLocalItems[] =
{
	{ "TEAM",       BEUI_InGame_Team },
	{ "ADD BOT",    BEUI_InGame_Bots },
	{ "VOTE",       BEUI_InGame_Vote },
	{ "SERVER INFO", BEUI_InGame_ServerInfo },
	{ "PLAYER",     BEUI_InGame_Player },
	{ "SETTINGS",   BEUI_InGame_Settings },
	{ "SUPERHUD",   BEUI_InGame_SuperHud },
	{ "DISCONNECT", BEUI_InGame_Disconnect },
	{ "QUIT",       BEUI_InGame_Quit },
};

static beuiList_t beui_ingameList =
{
	NULL, beui_ingameItems, ARRAY_LEN(beui_ingameItems)
};

/* the items shown: VOTE is left out where the server does not support it */
static beuiListItem_t beui_ingameShown[ARRAY_LEN(beui_ingameLocalItems)];

static void BEUI_InGame_Init(void)
{
	const beuiListItem_t* src;
	int                   n;
	int                   i;
	int                   count;
	qboolean              vote;
	int                   team;
	qboolean              noTeams;

	noTeams = (BEUI_InGame_GameState(&team) < GT_TEAM) ? qtrue : qfalse;
	if (trap_Cvar_VariableValue("sv_running"))
	{
		src = beui_ingameLocalItems;
		n = ARRAY_LEN(beui_ingameLocalItems);
	}
	else
	{
		src = beui_ingameItems;
		n = ARRAY_LEN(beui_ingameItems);
	}
	vote = BEUI_VoteSupported();
	count = 0;
	for (i = 0; i < n; i++)
	{
		if (src[i].action == BEUI_InGame_Vote && !vote)
		{
			continue;
		}
		beui_ingameShown[count] = src[i];
		if (src[i].action == BEUI_InGame_Team && noTeams)
		{
			if (team == TEAM_SPECTATOR)
			{
				beui_ingameShown[count].label = "JOIN MATCH";
				beui_ingameShown[count].action = BEUI_InGame_JoinMatch;
			}
			else
			{
				beui_ingameShown[count].label = "SPECTATE";
				beui_ingameShown[count].action = BEUI_InGame_Spectate;
			}
		}
		count++;
	}
	beui_ingameList.items = beui_ingameShown;
	beui_ingameList.count = count;
	beui_ingameList.panel = qtrue;
	beui_ingameList.spacing = BEUI_INGAME_SPACING;
	beui_ingameList.fadeIn = qtrue;
	BEUI_ListReset(&beui_ingameList);
}

static void BEUI_InGame_Draw(void)
{
	/* EXIT GAME? box replaces the menu while it is open */
	if (UIK_ConfirmActive())
	{
		return;
	}
	BEUI_ListDraw(&beui_ingameList);
}

static qboolean BEUI_InGame_Key(int key, qboolean down)
{
	return BEUI_ListKey(&beui_ingameList, key, down);
}

static const uikScreen_t beui_ingameScreen =
{
	"ingame",
	BEUI_InGame_Init,
	BEUI_InGame_Draw,
	NULL,
	BEUI_InGame_Key,
	0
};

void BEUI_OpenInGameMenu(void)
{
	/* same cursor placement as the classic in-game menu */
	uis.cursorx = 319.0f;
	uis.cursory = 80.0f;
	beui_ingameFading = qtrue;
	beui_ingameFadeMs = 0;
	beui_ingameFadeLast = -1;
	UIK_PushScreen(&beui_ingameScreen, qtrue);
}
