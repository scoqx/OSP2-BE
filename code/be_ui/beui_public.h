/*
===========================================================================
beui_public.h - entry points of the BE new menu (be_ui) used by q3_ui.

The new menu lives in the same ui.qvm as the classic q3_ui menu.
Which one is used is decided once at UI_INIT by the latched cvar
be_newMenu (0 - classic, 1 - new); see docs/ui-kit-spec.md.
===========================================================================
*/

#ifndef BEUI_PUBLIC_H
#define BEUI_PUBLIC_H

/* Read be_newMenu once; call right after UI_Init(). */
void     BEUI_Init(void);

/* qtrue if the new menu was selected for this VM lifetime. */
qboolean BEUI_Active(void);

/*
Handle a vmMain command for the new menu.
Returns qtrue and fills *result if handled, qfalse to fall back to q3_ui.
Only called while BEUI_Active().
*/
qboolean BEUI_Dispatch(int command, int arg0, int arg1, int* result);

/* Top-level screens; replace UI_MainMenu / UI_InGameMenu when active. */
void     BEUI_OpenMainMenu(void);
void     BEUI_OpenInGameMenu(void);
float    BEUI_InGameFade(void);
void     BEUI_InGameFadeFrame(void);   /* once per UI_REFRESH: advances the fade */   /* 0..1: fade-in of the in-game menu after ESC */
void     BEUI_OpenTeamAuto(void);   /* "ui_teammenu": team selection on join */

/* "levelselect" after a single player match: main menu with SOLO (Campaign) over it */
void     BEUI_OpenSoloLevelSelect(void);

/* cgame received a page of the map list of the server (ui_mappage_*) */
void     BEUI_Vote_MapPage(void);
void     BEUI_ShudEditCommand(void);             /* ui_shudedit, from cgame */
void     BEUI_OpenError(const char* message);   /* com_errorMessage */

/* qtrue while a UIKit editor wants the live game sharp (no menu blur). */
qboolean BEUI_ActiveScreenNoBlur(void);

#endif
