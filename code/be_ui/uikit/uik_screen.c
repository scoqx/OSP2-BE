/*
===========================================================================
uik_screen.c - UIKit screens on top of the q3_ui menu stack

Each screen is wrapped into a menuframework_s with no items ("shim").
The shim is pushed with the regular UI_PushMenu, so classic menus and
UIKit screens share one stack, background drawing and cursor.
A menu is a UIKit screen if its address belongs to uik_shims[].
===========================================================================
*/

#include "uik_private.h"

typedef struct
{
	menuframework_s    menu;   /* must stay first */
	const uikScreen_t* screen;
} uikShim_t;

static uikShim_t uik_shims[MAX_MENUDEPTH];

/* a window of a screen drawn over it (UIK_ModalOpen): the screen stays visible, gets no input */
static void (*uik_modalDraw)(void);
static qboolean (*uik_modalKey)(int key, qboolean down);

void UIK_ModalOpen(void (*draw)(void), qboolean (*key)(int key, qboolean down))
{
	uik_modalDraw = draw;
	uik_modalKey = key;
	UIK_SetFocus(0);
}

void UIK_ModalClose(void)
{
	uik_modalDraw = NULL;
	uik_modalKey = NULL;
}

qboolean UIK_ModalActive(void)
{
	return uik_modalDraw ? qtrue : qfalse;
}

static uikShim_t* uik_ShimFor(const menuframework_s* menu)
{
	int i;

	if (!menu)
	{
		return NULL;
	}

	for (i = 0; i < MAX_MENUDEPTH; i++)
	{
		if (menu == &uik_shims[i].menu)
		{
			return &uik_shims[i];
		}
	}
	return NULL;
}

static qboolean uik_OnStack(const menuframework_s* menu)
{
	int i;

	for (i = 0; i < uis.menusp; i++)
	{
		if (uis.stack[i] == menu)
		{
			return qtrue;
		}
	}
	return qfalse;
}

static void uik_ShimDraw(void)
{
	uikShim_t* shim;

	shim = uik_ShimFor(uis.activemenu);
	if (shim && shim->screen && shim->screen->draw)
	{
		UIK_BeginFrame();
		UIK_SetInputBlocked(UIK_ModalActive() || UIK_ColorPickerActive() || UIK_ConfirmActive() || UIK_DropdownActive());
		/* an open dropdown takes the wheel only over its list; elsewhere the page scrolls */
		UIK_SetWheelBlocked(UIK_ModalActive() || UIK_ColorPickerActive() || UIK_ConfirmActive() || UIK_DropdownMouseIn());
		shim->screen->draw();
		if (uik_ShimFor(uis.activemenu) == shim)
		{
			if (uik_modalDraw)
			{
				/* the modal draws its own input state (UIK_SetInputBlocked) */
				uik_modalDraw();
			}
			UIK_DropdownDraw();
			UIK_ColorPickerDraw();
			UIK_ConfirmDraw();
		}
		UIK_EndFrame();
	}
}

/* active UIKit screen wants the live game sharp (UIK_SCR_NOBLUR) */
qboolean BEUI_ActiveScreenNoBlur(void)
{
	uikShim_t* shim = uik_ShimFor(uis.activemenu);

	return (shim && shim->screen && (shim->screen->flags & UIK_SCR_NOBLUR)) ? qtrue : qfalse;
}

static sfxHandle_t uik_ShimKey(int key)
{
	/* keys of UIKit screens are routed by BEUI_Dispatch, not here */
	(void)key;
	return menu_null_sound;
}

void UIK_PushScreen(const uikScreen_t* screen, qboolean root)
{
	uikShim_t* shim;
	int        i;

	if (!screen || !screen->draw)
	{
		Com_Printf("^1UIK_PushScreen: invalid screen\n");
		return;
	}

	if (root)
	{
		uis.menusp = 0;
	}

	/* same screen already on the stack: UI_PushMenu unwinds to it */
	shim = NULL;
	for (i = 0; i < MAX_MENUDEPTH; i++)
	{
		if (uik_shims[i].screen == screen && uik_OnStack(&uik_shims[i].menu))
		{
			shim = &uik_shims[i];
			break;
		}
	}

	if (!shim)
	{
		for (i = 0; i < MAX_MENUDEPTH; i++)
		{
			if (!uik_OnStack(&uik_shims[i].menu))
			{
				shim = &uik_shims[i];
				break;
			}
		}
	}

	if (!shim)
	{
		/* cannot happen: the pool is as deep as the menu stack */
		trap_Error("UIK_PushScreen: no free screen slot");
		return;
	}

	memset(&shim->menu, 0, sizeof(shim->menu));
	shim->screen          = screen;
	shim->menu.draw       = uik_ShimDraw;
	shim->menu.key        = uik_ShimKey;
	shim->menu.wrapAround = qtrue;
	shim->menu.fullscreen = (screen->flags & UIK_SCR_FULLSCREEN) ? qtrue : qfalse;
	if (shim->menu.fullscreen && !(screen->flags & UIK_SCR_SHOWLOGO))
	{
		uiClientState_t cs;

		/* opened from the in-game menu: the game, blurred or shaded (UI_Refresh), instead
		   of the menu background */
		trap_GetClientState(&cs);
		if (cs.connState == CA_ACTIVE)
		{
			shim->menu.fullscreen = qfalse;
		}
	}
	shim->menu.showlogo   = (screen->flags & UIK_SCR_SHOWLOGO) ? qtrue : qfalse;

	UIK_CoreReset();
	UIK_ColorPickerReset();
	UIK_ConfirmReset();
	UIK_DropdownReset();
	UIK_ModalClose();

	if (screen->init)
	{
		screen->init();
	}

	UI_PushMenu(&shim->menu);
}

void UIK_PopScreen(void)
{
	uikShim_t* shim;

	shim = uik_ShimFor(uis.activemenu);
	if (!shim)
	{
		return;
	}

	if (shim->screen && shim->screen->shutdown)
	{
		shim->screen->shutdown();
	}

	UIK_CoreReset();
	UIK_ColorPickerReset();
	UIK_ConfirmReset();
	UIK_DropdownReset();
	UIK_ModalClose();
	UI_PopMenu();
}

const uikScreen_t* UIK_ActiveScreen(void)
{
	uikShim_t* shim;

	shim = uik_ShimFor(uis.activemenu);
	return shim ? shim->screen : NULL;
}

qboolean UIK_KeyEvent(int key, qboolean down)
{
	const uikScreen_t* screen;

	screen = UIK_ActiveScreen();
	if (!screen)
	{
		return qfalse;
	}

	UIK_CoreKey(key, down);

	if (UIK_CoreWantsKey(key, down))
	{
		return qtrue;
	}

	if (UIK_ConfirmKey(key, down))
	{
		return qtrue;
	}

	if (UIK_ColorPickerKey(key, down))
	{
		return qtrue;
	}

	if (UIK_DropdownKey(key, down))
	{
		return qtrue;
	}

	if (uik_modalDraw)
	{
		if (uik_modalKey)
		{
			uik_modalKey(key, down);
		}
		else if (down && key == K_ESCAPE)
		{
			UIK_ModalClose();
		}
		return qtrue;   /* modal: nothing reaches the screen below */
	}

	if (screen->key && screen->key(key, down))
	{
		return qtrue;
	}

	if (down && key == K_ESCAPE)
	{
		UIK_PopScreen();   /* UI_PopMenu plays menu_out_sound */
	}

	/* a UIKit screen owns all input while it is on top */
	return qtrue;
}

void UIK_Shutdown(void)
{
	memset(uik_shims, 0, sizeof(uik_shims));
	UIK_CoreReset();
	UIK_ColorPickerReset();
	UIK_ConfirmReset();
	UIK_DropdownReset();
	UIK_ModalClose();
}
