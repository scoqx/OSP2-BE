/*
===========================================================================
superhud_edit.c - cgame side of the SuperHUD editor (be_ui/screens/beui_shud_edit.c)

The editor is a screen of the ui. It writes the config being edited to
hud/be_edit.dat; here it is loaded in place of ch_file, while the editor is open:

  shudedit begin            the editor is open, load the draft
  shudedit load             the draft has changed
  shudedit rect n x y w h   the n-th element (as the loader counts) is being moved
  shudedit samples 0|1      show everything, with sample data
  shudedit end              the editor is closed, load ch_file again
  shudedit                  typed by the player: open the editor
===========================================================================
*/

#include "../cg_local.h"
#include "../../qcommon/qcommon.h"
#include "superhud.h"
#include "superhud_private.h"

#define SHE_DRAFT        "hud/be_edit.dat"
#define SHE_ERROR_CVAR   "ui_shudEditError"
#define SHE_NO_MENU_MS   300      /* the menu is gone for so long: the editor did not say goodbye */

qboolean shudEditActive;
qboolean shudEditShowAll;

static int      she_noMenuSince;
static qboolean she_saved;         /* she_* below hold what the samples replaced */

/* what the samples replace */
static superhudGlobalContext_t she_ctx;
static int                     she_itemPickup;
static int                     she_itemPickupTime;
static int                     she_attackerTime;
static int                     she_crosshairClientTime;
static int                     she_rewardStack;
static int                     she_rewardTime;
static int                     she_rewardCount;
static qhandle_t               she_rewardShader;
static int                     she_lowAmmoWarning;

/* --------------------------------------------------------------------- */
/* samples                                                               */
/* --------------------------------------------------------------------- */

static const char* const she_chat[] =
{
	"^2Player^7: nice shot", "^1Red^7: gg", "^4Blue^7: wait", "^3Spec^7: one more?",
	"^2Player^7: rail", "^5Bot^7: defending", "^1Red^7: mid", "^4Blue^7: incoming"
};

static const int she_mods[SHUD_MAX_OBITUARIES_LINES] =
{
	MOD_RAILGUN, MOD_ROCKET, MOD_LIGHTNING, MOD_SHOTGUN, MOD_MACHINEGUN, MOD_PLASMA, MOD_GRENADE, MOD_GAUNTLET
};

static const int she_tasks[SHUD_MAX_TEAMTASKS_LINES] =
{
	TEAMTASK_YES, TEAMTASK_NO, TEAMTASK_MEDIC, TEAMTASK_TARGET, TEAMTASK_OFFENSE, TEAMTASK_DEFENCE, TEAMTASK_WATCH,
	TEAMTASK_LOCATION
};

/* names and widths in the lines depend on the element: made again after every load */
static void CG_SHUDEditResetLines(void)
{
	superhudGlobalContext_t* ctx = &superhudGlobalContext;
	int                      i;

	for (i = 0; i < SHUD_MAX_OBITUARIES_LINES; i++)
	{
		ctx->obituaries.line[i].runtime.isInitialized = qfalse;
	}
	for (i = 0; i < SHUD_MAX_TEAMTASKS_LINES; i++)
	{
		ctx->teamTasks.line[i].runtime.isInitialized = qfalse;
	}
}

static void CG_SHUDEditSamplesOn(void)
{
	superhudGlobalContext_t* ctx = &superhudGlobalContext;
	int                      i;

	if (she_saved)
	{
		return;
	}
	she_saved = qtrue;
	she_ctx = *ctx;
	she_itemPickup = cg.itemPickup;
	she_itemPickupTime = cg.itemPickupTime;
	she_attackerTime = cg.attackerTime;
	she_crosshairClientTime = cg.crosshairClientTime;
	she_rewardStack = cg.rewardStack;
	she_rewardTime = cg.rewardTime;
	she_rewardCount = cg.rewardCount[0];
	she_rewardShader = cg.rewardShader[0];
	she_lowAmmoWarning = cg.lowAmmoWarning;

	for (i = 0; i < SHUD_MAX_CHAT_LINES; i++)
	{
		Q_strncpyz(ctx->chat.line[i].message, she_chat[i % ARRAY_LEN(she_chat)], sizeof(ctx->chat.line[i].message));
		ctx->chat.line[i].senderClientNum = -1;
	}
	for (i = 0; i < SHUD_MAX_OBITUARIES_LINES; i++)
	{
		superhudObituariesEntry_t* o = &ctx->obituaries.line[i];

		memset(o, 0, sizeof(*o));
		o->attacker = cg.clientNum;
		o->target = cg.clientNum;
		o->mod = she_mods[i];
		o->attackerTeam = TEAM_RED;
		o->targetTeam = TEAM_BLUE;
	}
	ctx->obituaries.index = SHUD_MAX_OBITUARIES_LINES;
	for (i = 0; i < SHUD_MAX_TEAMTASKS_LINES; i++)
	{
		superhudTeamTasksEntry_t* t = &ctx->teamTasks.line[i];

		memset(t, 0, sizeof(*t));
		t->sender = cg.clientNum;
		t->taskType = she_tasks[i];
		t->repeatCount = 1;
		t->gameTime = cg.time - cgs.levelStartTime;
	}
	ctx->teamTasks.index = SHUD_MAX_TEAMTASKS_LINES;
	ctx->teamTasks.hasActive = qtrue;
	Q_strncpyz(ctx->fragmessage.message, "You fragged Player", sizeof(ctx->fragmessage.message));
	Q_strncpyz(ctx->rankmessage.message, "1st place with 15", sizeof(ctx->rankmessage.message));
	Q_strncpyz(ctx->killconfirm.message, "Kill confirmed", sizeof(ctx->killconfirm.message));
	ctx->tempAcc.weapon[WP_LIGHTNING].tempAccuracy = 45.5f;

	for (i = 1; i < bg_numItems; i++)
	{
		if (bg_itemlist[i].giType == IT_ARMOR && bg_itemlist[i].quantity == 100)
		{
			CG_RegisterItemVisuals(i);
			cg.itemPickup = i;
			break;
		}
	}
	cg.rewardShader[0] = cgs.media.medalExcellent;
	cg.rewardCount[0] = 3;
	cg.rewardStack = 0;
}

static void CG_SHUDEditSamplesOff(void)
{
	superhudGlobalContext_t* ctx = &superhudGlobalContext;

	if (!she_saved)
	{
		return;
	}
	she_saved = qfalse;
	ctx->fragmessage = she_ctx.fragmessage;
	ctx->killconfirm = she_ctx.killconfirm;
	ctx->rankmessage = she_ctx.rankmessage;
	ctx->chat = she_ctx.chat;
	ctx->obituaries = she_ctx.obituaries;
	ctx->teamTasks = she_ctx.teamTasks;
	ctx->tempAcc = she_ctx.tempAcc;
	cg.itemPickup = she_itemPickup;
	cg.itemPickupTime = she_itemPickupTime;
	cg.attackerTime = she_attackerTime;
	cg.crosshairClientTime = she_crosshairClientTime;
	cg.rewardStack = she_rewardStack;
	cg.rewardTime = she_rewardTime;
	cg.rewardCount[0] = she_rewardCount;
	cg.rewardShader[0] = she_rewardShader;
	cg.lowAmmoWarning = she_lowAmmoWarning;
	CG_SHUDEditResetLines();
}

/* nothing of the samples gets old */
static void CG_SHUDEditSamplesFrame(void)
{
	superhudGlobalContext_t* ctx = &superhudGlobalContext;
	int                      i;

	for (i = 0; i < SHUD_MAX_CHAT_LINES; i++)
	{
		ctx->chat.line[i].time = cg.time;
	}
	for (i = 0; i < SHUD_MAX_OBITUARIES_LINES; i++)
	{
		ctx->obituaries.line[i].time = cg.time;
	}
	for (i = 0; i < SHUD_MAX_TEAMTASKS_LINES; i++)
	{
		ctx->teamTasks.line[i].time = cg.time;
	}
	ctx->fragmessage.time = cg.time;
	ctx->rankmessage.time = cg.time;
	ctx->killconfirm.time = cg.time;
	cg.itemPickupTime = cg.time;
	cg.attackerTime = cg.time;
	cg.crosshairClientTime = cg.time;
	cg.rewardTime = cg.time;
	cg.lowAmmoWarning = 1;
}

/* --------------------------------------------------------------------- */
/* editing                                                               */
/* --------------------------------------------------------------------- */

static void CG_SHUDEditLoad(void)
{
	qboolean ok = CG_SHUDLoadConfigPath(SHE_DRAFT, qtrue);

	/* on an error the HUD before it goes on */
	trap_Cvar_Set(SHE_ERROR_CVAR, ok ? "" : "The HUD can not be read, see the console");
	CG_SHUDEditResetLines();
}

static void CG_SHUDEditSetSamples(qboolean on)
{
	shudEditShowAll = on;
	if (on)
	{
		CG_SHUDEditSamplesOn();
	}
	else
	{
		CG_SHUDEditSamplesOff();
	}
	CG_SHUDInvalidateVisibility();
}

static void CG_SHUDEditEnd(void)
{
	if (!shudEditActive)
	{
		return;
	}
	CG_SHUDEditSetSamples(qfalse);
	shudEditActive = qfalse;
	CG_SHUDLoadConfig(qtrue);
	CG_SHUDInvalidateVisibility();
}

/* every frame of an open editor */
void CG_SHUDEditFrame(void)
{
	if (!(trap_Key_GetCatcher() & KEYCATCH_UI))
	{
		const int now = trap_Milliseconds();

		if (!she_noMenuSince)
		{
			she_noMenuSince = now;
		}
		if (now - she_noMenuSince > SHE_NO_MENU_MS)
		{
			CG_SHUDEditEnd();
			return;
		}
	}
	else
	{
		she_noMenuSince = 0;
	}
	if (shudEditShowAll)
	{
		CG_SHUDEditSamplesFrame();
	}
}

void CG_SHUDEdit_f(void)
{
	char   cmd[32];
	vec4_t rect;
	int    i;

	Q_strncpyz(cmd, CG_Argv(1), sizeof(cmd));
	if (!cmd[0])
	{
		/* a command of the ui */
		trap_SendConsoleCommand("ui_shudedit\n");
		return;
	}
	if (!Q_stricmp(cmd, "begin"))
	{
		shudEditActive = qtrue;
		she_noMenuSince = 0;
		CG_SHUDEditSetSamples(atoi(CG_Argv(2)) ? qtrue : qfalse);
		CG_SHUDEditLoad();
		return;
	}
	if (!shudEditActive)
	{
		return;
	}
	if (!Q_stricmp(cmd, "load"))
	{
		CG_SHUDEditLoad();
	}
	else if (!Q_stricmp(cmd, "rect"))
	{
		for (i = 0; i < 4; i++)
		{
			rect[i] = atof(CG_Argv(3 + i));
		}
		CG_SHUDSetElementRect(atoi(CG_Argv(2)), rect);
	}
	else if (!Q_stricmp(cmd, "samples"))
	{
		CG_SHUDEditSetSamples(atoi(CG_Argv(2)) ? qtrue : qfalse);
		/* elements of other game types are dropped when loaded, unless everything is shown */
		CG_SHUDEditLoad();
	}
	else if (!Q_stricmp(cmd, "end"))
	{
		CG_SHUDEditEnd();
	}
}
