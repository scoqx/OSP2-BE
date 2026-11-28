// Copyright (C) 1999-2000 Id Software, Inc.
//
/*
=======================================================================

CREDITS

=======================================================================
*/


#include "ui_local.h"


typedef struct
{
	menuframework_s menu;
} creditsmenu_t;

static creditsmenu_t    s_credits;


/*
=================
UI_CreditMenu_Key
=================
*/
static sfxHandle_t UI_CreditMenu_Key(int key)
{
	if (key & K_CHAR_FLAG)
	{
		return 0;
	}

	UI_PopMenu();
	return 0;
}


/*
===============
UI_CreditMenu_Draw

Text uses the menu font (be_newMenuFont).
===============
*/
/* char aspect 2:3, as the new menu text */
#define CREDITS_CHAR_W   (16.0f * 2.0f / 3.0f)
#define CREDITS_CHAR_H   16.0f
#define CREDITS_FOOT_W   (11.0f * 2.0f / 3.0f)
#define CREDITS_FOOT_H   11.0f
#define CREDITS_LINE     (PROP_HEIGHT * PROP_SMALL_SIZE_SCALE)

static void UI_CreditMenu_Line(float y, const char* text)
{
	UI_OSPDrawStringNew(320.0f, y, text, color_white, color_black, CREDITS_CHAR_W, CREDITS_CHAR_H,
	                    SCREEN_WIDTH, DS_PROPORTIONAL | DS_HCENTER | DS_SHADOW, NULL, NULL, NULL);
}

static void UI_CreditMenu_Footer(float y, const char* text)
{
	UI_OSPDrawStringNew(320.0f, y, text, uis.themeColor, color_black, CREDITS_FOOT_W, CREDITS_FOOT_H,
	                    SCREEN_WIDTH, DS_PROPORTIONAL | DS_HCENTER | DS_SHADOW, NULL, NULL, NULL);
}

static void UI_CreditMenu_Draw(void)
{
	static const char* const lines[] =
	{
		"Programming", "John Carmack, Robert A. Duffy, Jim Dose'", NULL,
		"Art", "Adrian Carmack, Kevin Cloud,", "Kenneth Scott, Seneca Menard, Fred Nilsson", NULL,
		"Game Designer", "Graeme Devine", NULL,
		"Level Design", "Tim Willits, Christian Antkow, Paul Jaquays", NULL,
		"CEO", "Todd Hollenshead", NULL,
		"Director of Business Development", "Marty Stratton", NULL,
		"Biz Assist and id Mom", "Donna Jackson", NULL,
		"Development Assistance", "Eric Webb", NULL,
	};
	float   y;
	int     i;
	int     fontIndex;

	if (!UI_FontLoaded(2))
	{
		UI_LoadFonts();
	}
	fontIndex = UI_FontIndexFromCvar(&be_newMenuFont);
	if (!UI_FontAvailable(fontIndex) || !UI_FontLoaded(fontIndex))
	{
		fontIndex = 2;
	}
	UI_FontSelect(fontIndex);

	y = 12;
	UI_CreditMenu_Line(y, "id Software is:");

	/* each block starts 1.42 lines below the previous one */
	y += 1.42f * CREDITS_LINE;
	for (i = 0; i < (int)(sizeof(lines) / sizeof(lines[0])); i++)
	{
		if (!lines[i])
		{
			y += 0.42f * CREDITS_LINE;
			continue;
		}
		UI_CreditMenu_Line(y, lines[i]);
		y += CREDITS_LINE;
	}

	y += (1.35f - 1.42f) * CREDITS_LINE;
	UI_CreditMenu_Footer(y, "To order: 1-800-idgames     www.quake3arena.com     www.idsoftware.com");
	y += SMALLCHAR_HEIGHT;
	UI_CreditMenu_Footer(y, "Quake III Arena(c) 1999-2000, Id Software, Inc.  All Rights Reserved");
}


/*
===============
UI_CreditMenu
===============
*/
void UI_CreditMenu(void)
{
	memset(&s_credits, 0, sizeof(s_credits));

	s_credits.menu.draw = UI_CreditMenu_Draw;
	s_credits.menu.key = UI_CreditMenu_Key;
	s_credits.menu.fullscreen = qtrue;
	UI_PushMenu(&s_credits.menu);
}
