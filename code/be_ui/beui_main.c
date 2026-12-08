/*
===========================================================================
beui_main.c - BE new menu: mode selection and vmMain dispatch

be_newMenu (CVAR_ARCHIVE | CVAR_LATCH) is read once after UI_Init.
While the new menu is active, vmMain asks BEUI_Dispatch first; whatever
it does not handle goes to the classic q3_ui code unchanged.
===========================================================================
*/

#include "beui_local.h"

static qboolean beui_active;

/*
description.txt in the mod folder: the name the mods list (classic menu,
Settings -> Mods, other mods) shows for this mod. Written when missing or
different, on every start of the UI, whatever the menu.
*/
#define BEUI_MOD_DESCRIPTION "^7OSP2 - Black Edition"

static void BEUI_CheckModDescription(void)
{
	fileHandle_t f;
	char         buf[128];
	int          len;
	int          want = (int)strlen(BEUI_MOD_DESCRIPTION);

	len = trap_FS_FOpenFile("description.txt", &f, FS_READ);
	if (f)
	{
		buf[0] = 0;
		if (len > 0 && len < (int)sizeof(buf))
		{
			trap_FS_Read(buf, len, f);
			buf[len] = 0;
		}
		trap_FS_FCloseFile(f);
		if (len == want && !strcmp(buf, BEUI_MOD_DESCRIPTION))
		{
			return;
		}
	}

	trap_FS_FOpenFile("description.txt", &f, FS_WRITE);
	if (f)
	{
		trap_FS_Write(BEUI_MOD_DESCRIPTION, want, f);
		trap_FS_FCloseFile(f);
	}
}

/*
Places of the screens (Settings, Player). The config is written by the engine
between frames only, nothing written on quit reaches it: the screens save while
open, a few times a second (Cvar_Set of the same value changes nothing).
*/
#define BEUI_POS_SAVE_MS 500

void BEUI_PosSave(const char* tempCvar, const char* archCvar, const char* value, const char* archValue)
{
	trap_Cvar_Register(NULL, tempCvar, "", CVAR_TEMP | CVAR_NOTABCOMPLETE);
	trap_Cvar_Set(tempCvar, value);
	if (trap_Cvar_VariableValue("be_menuRemember") == 0.0f)
	{
		archValue = "";
	}
	trap_Cvar_Register(NULL, archCvar, "", CVAR_ARCHIVE | CVAR_NOTABCOMPLETE);
	trap_Cvar_Set(archCvar, archValue);
	BEUI_OverridesStore(archCvar, archValue);   /* be_menuOverrides: autoexec.cfg may clear the cvars */
}

void BEUI_PosLoad(const char* tempCvar, const char* archCvar, char* buf, int size)
{
	trap_Cvar_VariableStringBuffer(tempCvar, buf, size);
	if (!buf[0] && trap_Cvar_VariableValue("be_menuRemember") != 0.0f)
	{
		BEUI_StoreGet(archCvar, buf, size);
	}
}

qboolean BEUI_PosSaveDue(int* last)
{
	if (uis.realtime - *last < BEUI_POS_SAVE_MS && uis.realtime >= *last)
	{
		return qfalse;
	}
	*last = uis.realtime;
	return qtrue;
}

/*
The engine registers model / headmodel "sarge" before the mod runs, so the
default of the mod does not reach them by itself. Once per config: a model
still at the engine default becomes DEFAULT_PLAYER_MODEL. The flag is also kept
in beconfigs/menu.cfg when autoexec.cfg exists, as autoexec.cfg may write a
q3config.cfg without it (and then a chosen sarge would turn into doom again).
*/
#define BEUI_DEFAULT_MODEL_SET "ui_defaultModelSet"

static void BEUI_DefaultPlayerModel(void)
{
	static const char* const cvars[] = { "model", "headmodel" };
	char        value[MAX_QPATH];
	const char* kept = BEUI_OverridesKept(BEUI_DEFAULT_MODEL_SET);
	int         i;

	trap_Cvar_Register(NULL, BEUI_DEFAULT_MODEL_SET, "0", CVAR_ARCHIVE);
	if (trap_Cvar_VariableValue(BEUI_DEFAULT_MODEL_SET) || (kept && atoi(kept)))
	{
		if (!kept)
		{
			BEUI_OverridesKeep(BEUI_DEFAULT_MODEL_SET, "1");   /* set before autoexec.cfg appeared */
		}
		trap_Cvar_Set(BEUI_DEFAULT_MODEL_SET, "1");
		return;
	}
	trap_Cvar_Set(BEUI_DEFAULT_MODEL_SET, "1");
	BEUI_OverridesKeep(BEUI_DEFAULT_MODEL_SET, "1");

	for (i = 0; i < (int)ARRAY_LEN(cvars); i++)
	{
		trap_Cvar_VariableStringBuffer(cvars[i], value, sizeof(value));
		if (!value[0] || !Q_stricmp(value, "sarge"))
		{
			trap_Cvar_Set(cvars[i], DEFAULT_PLAYER_MODEL);
		}
	}
}

void BEUI_Init(void)
{
	beui_active = be_newMenu.integer ? qtrue : qfalse;
	BEUI_CheckModDescription();
	BEUI_DefaultPlayerModel();
	UIK_SetLatchedHook(BEUI_CvarLatchedDefault);
	UIK_Shutdown();   /* clear the screen pool */
	if (beui_active)
	{
		/* after autoexec.cfg: settings changed in the menu win */
		BEUI_OverridesInit();

		/* settings show real defaults even before cgame ran once */
		BEUI_RegisterCgameDefaults();

		/* OSP fonts load all at once and take a while: do it now, while the game
		   starts, not on the first box drawn with them (exit confirmation) */
		if (!UI_FontLoaded(2))
		{
			UI_LoadFonts();
		}

		/* the cursor starts in the middle of the screen, not in the corner */
		uis.cursorx = 320.0f;
		uis.cursory = 240.0f;

		BEUI_ConnectInit();
	}
}

qboolean BEUI_Active(void)
{
	return beui_active;
}

qboolean BEUI_Dispatch(int command, int arg0, int arg1, int* result)
{
	switch (command)
	{
		case UI_KEY_EVENT:
			/* UIKit screens get presses and releases; classic menus only presses */
			if (UIK_ActiveScreen())
			{
				UIK_KeyEvent(arg0, arg1 ? qtrue : qfalse);
				*result = 0;
				return qtrue;
			}
			return qfalse;

		case UI_DRAW_CONNECT_SCREEN:
			BEUI_ConnectDraw(arg0 ? qtrue : qfalse);
			*result = 0;
			return qtrue;

		case UI_REFRESH:
			BEUI_OverridesFrame();
			BeinfoCfg_Frame();
			BEUI_InGameFadeFrame();
			if (BEUI_ConnectSkipRefresh())
			{
				*result = 0;
				return qtrue;
			}
			return qfalse;

		case UI_SHUTDOWN:
			BEUI_SettingsSaveState();
			BEUI_PlayerSavePos();
			BEUI_OverridesFlush();
			BeinfoCfg_Flush();
			UIK_Shutdown();
			UI_Shutdown();
			beui_active = qfalse;
			*result = 0;
			return qtrue;

		default:
			/*
			UI_MOUSE_EVENT, UI_SET_ACTIVE_MENU, UI_CONSOLE_COMMAND,
			UI_IS_FULLSCREEN: classic code.
			UI_SetActiveMenu reaches UI_MainMenu / UI_InGameMenu, which
			redirect to BEUI_OpenMainMenu / BEUI_OpenInGameMenu.
			*/
			return qfalse;
	}
}
