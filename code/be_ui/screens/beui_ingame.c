/*
===========================================================================
beui_ingame.c - new in-game menu (stage 0)

Items lead to the classic q3_ui screens until they are ported.
===========================================================================
*/

#include "../beui_local.h"

#define BEUI_INGAME_SPACING  29   /* many items: closer than in the main menu */

static void BEUI_InGame_Team(void)
{
	BEUI_OpenTeam();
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
		beui_ingameShown[count++] = src[i];
	}
	beui_ingameList.items = beui_ingameShown;
	beui_ingameList.count = count;
	beui_ingameList.panel = qtrue;
	beui_ingameList.spacing = BEUI_INGAME_SPACING;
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
	UIK_PushScreen(&beui_ingameScreen, qtrue);
}
