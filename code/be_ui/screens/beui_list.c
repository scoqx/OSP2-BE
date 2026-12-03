/*
===========================================================================
beui_list.c - vertical list of big text items (main menu, in-game menu)

Colors: ui_themeColor for items and the title, ui_selectionColor for the selected
(hovered) one, ui_themeColor2 for the panel frame.
===========================================================================
*/

#include "../beui_local.h"

#define BEUI_LIST_SPACING   (PROP_HEIGHT + 10)
#define BEUI_LIST_PAD       16

/* items use their own font (be_mainMenuFont), the rest of UIKit be_newMenuFont */
static void BEUI_ListFontBegin(void)
{
	UIK_SetFont(UI_FontIndexFromCvar(&be_mainMenuFont));
}

static void BEUI_ListFontEnd(void)
{
	UIK_SetFont(-1);
}

static int BEUI_ListLabelWidth(const char* label)
{
	int w;

	BEUI_ListFontBegin();
	w = (int)UIK_TextWidth(label, UIK_TEXT_MENU);
	BEUI_ListFontEnd();
	return w;
}

int BEUI_ListMaxWidth(const beuiList_t* list)
{
	int best = 0;
	int i;

	for (i = 0; i < list->count; i++)
	{
		int w = BEUI_ListLabelWidth(list->items[i].label);
		if (w > best)
		{
			best = w;
		}
	}
	return best;
}

static int BEUI_ListSpacing(const beuiList_t* list)
{
	return list->spacing > 0 ? list->spacing : BEUI_LIST_SPACING;
}

static int BEUI_ListTop(const beuiList_t* list)
{
	if (list->top > 0)
	{
		return list->top;
	}
	return 240 - (list->count * BEUI_ListSpacing(list)) / 2;
}

static void BEUI_ListItemSpan(const beuiList_t* list, int index, int* x0, int* x1)
{
	int w = BEUI_ListLabelWidth(list->items[index].label);

	if (list->alignLeft)
	{
		*x0 = list->x - 8;
		*x1 = list->x + w + 8;
	}
	else
	{
		*x0 = list->x - w / 2 - 8;
		*x1 = list->x + w / 2 + 8;
	}
}

static int BEUI_ListItemAt(const beuiList_t* list, float mx, float my)
{
	int i;
	int y;
	int x0;
	int x1;
	/* the areas of neighbours do not overlap */
	int pad = (BEUI_ListSpacing(list) - PROP_HEIGHT) / 2;

	if (pad > 4)
	{
		pad = 4;
	}

	y = BEUI_ListTop(list);
	for (i = 0; i < list->count; i++, y += BEUI_ListSpacing(list))
	{
		BEUI_ListItemSpan(list, i, &x0, &x1);
		if (mx >= x0 && mx <= x1 && my >= y - pad && my < y + PROP_HEIGHT + pad)
		{
			return i;
		}
	}
	return -1;
}

void BEUI_ListReset(beuiList_t* list)
{
	list->cursor = 0;
	list->lastMouseX = uis.cursorx;
	list->lastMouseY = uis.cursory;
	if (!list->x)
	{
		list->x = 320;
	}
}

void BEUI_ListDraw(beuiList_t* list)
{
	vec4_t panelColor = { 0.0f, 0.0f, 0.0f, 0.6f };
	vec4_t border;
	float  fade = list->fadeIn ? BEUI_InGameFade() : 1.0f;
	int  i;
	int  y;
	int  hit;
	int  style;

	/* follow the mouse only when it moves, so it does not fight the keyboard */
	if (uis.cursorx != list->lastMouseX || uis.cursory != list->lastMouseY)
	{
		list->lastMouseX = uis.cursorx;
		list->lastMouseY = uis.cursory;
		hit = BEUI_ListItemAt(list, uis.cursorx, uis.cursory);
		if (hit >= 0 && hit != list->cursor)
		{
			list->cursor = hit;
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		}
	}

	y = BEUI_ListTop(list);

	if (list->panel)
	{
		int h = list->count * BEUI_ListSpacing(list) + BEUI_LIST_PAD * 2;
		int top = y - BEUI_LIST_PAD;
		int w = BEUI_ListMaxWidth(list) + BEUI_LIST_PAD * 4; /* panel hugs the widest item */

		if (list->title)
		{
			h += PROP_HEIGHT + BEUI_LIST_PAD;
			top -= PROP_HEIGHT + BEUI_LIST_PAD;
		}
		/* rounded glass: stronger blur only inside the panel shape (ui_menuBlur * 2) */
		Vector4Copy(uik_theme.panelBorder, border);
		panelColor[3] *= fade;
		border[3] *= fade;
		UIK_RoundBlur(UIK_RR_PANEL, list->x - w / 2, top, w, h, ui_menuBlur.value * 2.0f, fade);
		UIK_RoundRect(UIK_RR_PANEL, list->x - w / 2, top, w, h, panelColor, border);
	}

	if (list->title)
	{
		UI_DrawProportionalString(list->x, y - PROP_HEIGHT - BEUI_LIST_PAD, list->title,
		                          (list->alignLeft ? UI_LEFT : UI_CENTER) | UI_SMALLFONT, uik_theme.title);
	}

	BEUI_ListFontBegin();
	style = (list->alignLeft ? UIK_ALIGN_LEFT : UIK_ALIGN_CENTER) | UIK_SHADOW | UIK_VCENTER;
	for (i = 0; i < list->count; i++, y += BEUI_ListSpacing(list))
	{
		vec4_t c;

		UIK_FadeColor(UIK_Id(list->items[i].label), i == list->cursor, uik_theme.title, uik_theme.highlight, c);
		c[3] *= fade;
		UIK_Text((float)list->x, y + PROP_HEIGHT * 0.5f, list->items[i].label, UIK_TEXT_MENU, c, style);
	}
	BEUI_ListFontEnd();
}

static void BEUI_ListMove(beuiList_t* list, int dir)
{
	if (list->count <= 0)
	{
		return;
	}
	list->cursor = (list->cursor + dir + list->count) % list->count;
	trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
}

static void BEUI_ListActivate(beuiList_t* list, int index)
{
	if (index < 0 || index >= list->count || !list->items[index].action)
	{
		return;
	}
	list->cursor = index;
	trap_S_StartLocalSound(menu_in_sound, CHAN_LOCAL_SOUND);
	list->items[index].action();
}

qboolean BEUI_ListKey(beuiList_t* list, int key, qboolean down)
{
	if (!down || (key & K_CHAR_FLAG))
	{
		return qfalse;
	}

	switch (key)
	{
		case K_UPARROW:
		case K_KP_UPARROW:
		case K_MWHEELUP:
			BEUI_ListMove(list, -1);
			return qtrue;

		case K_DOWNARROW:
		case K_KP_DOWNARROW:
		case K_MWHEELDOWN:
		case K_TAB:
			BEUI_ListMove(list, 1);
			return qtrue;

		case K_ENTER:
		case K_KP_ENTER:
			BEUI_ListActivate(list, list->cursor);
			return qtrue;

		case K_MOUSE1:
			BEUI_ListActivate(list, BEUI_ListItemAt(list, uis.cursorx, uis.cursory));
			return qtrue;
	}

	return qfalse;
}
