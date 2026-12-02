/*
===========================================================================
beui_mainmenu.c - new main menu

Banner on top, items on the left, our player model on the right.
Items lead to the classic q3_ui screens until they are ported.
===========================================================================
*/

#include "../beui_local.h"

/* dark theme-tinted panel behind the items (1024x414 = 480x194, tools/gen_rounded_tga.py) */
#define BEUI_MAIN_BG_SHADER  "gfx/2d/hudres/rounded/menubg"
#define BEUI_MAIN_BG_X       26.0f    /* from the left edge */
#define BEUI_MAIN_BG_Y       151.0f
#define BEUI_MAIN_BG_W       480.0f
#define BEUI_MAIN_BG_H       194.0f
#define BEUI_MAIN_BG_TINT    0.06f    /* theme color * this: almost black */
#define BEUI_MAIN_BG_ALPHA   0.5f
/* no favourites: the box covers only the items (narrow / wide font) */
#define BEUI_MAIN_BG_S_SHADER "gfx/2d/hudres/rounded/menubg_s"
#define BEUI_MAIN_BG_M_SHADER "gfx/2d/hudres/rounded/menubg_m"
#define BEUI_MAIN_BG_S_W     140.0f   /* 299x414 */
#define BEUI_MAIN_BG_M_W     190.0f   /* 405x414 */
#define BEUI_MAIN_BG_TEXTPAD 12.0f    /* right of the widest item */
#define BEUI_MAIN_CARDS_X    170.0f   /* favourite cards: from the panel left */
#define BEUI_MAIN_CARDS_PAD  8.0f
#define BEUI_MAIN_RELOAD_SHADER "gfx/be_ui/reload"
#define BEUI_MAIN_RELOAD_RING   "gfx/be_ui/reload_ring"   /* thin outline: the kit knob border is 1.5 px at this size */
#define BEUI_MAIN_RELOAD_SIZE 9.0f    /* icon, on a round button over the top left corner of the first card */
#define BEUI_MAIN_RELOAD_BTN  15.0f
#define BEUI_MAIN_RELOAD_OUT  5.0f    /* how far the button stands out of the card */
#define BEUI_MAIN_RELOAD_CD   2000    /* ms after a click: gray, no hover, clicks ignored */

static qhandle_t beui_mainBg;
static qhandle_t beui_mainBgS;
static qhandle_t beui_mainBgM;
static qhandle_t beui_mainReload;
static qhandle_t beui_mainReloadRing;
static int       beui_mainReloadTime = -BEUI_MAIN_RELOAD_CD;   /* last click */
static const vec4_t beui_mainReloadGray = { 0.45f, 0.45f, 0.45f, 1.0f };

static void BEUI_Main_Play(void)
{
	BEUI_FavCards_Close();   /* not open again on the way back */
	BEUI_OpenServers();
}

/* single player against bots: Campaign / Skirmish */
static void BEUI_Main_Solo(void)
{
	BEUI_FavCards_Close();   /* not open again on the way back */
	BEUI_OpenSolo();
}

static void BEUI_Main_Demos(void)
{
	BEUI_FavCards_Close();   /* not open again on the way back */
	BEUI_OpenDemos();
}

static void BEUI_Main_Settings(void)
{
	BEUI_FavCards_Close();   /* not open again on the way back */
	BEUI_OpenSettings();
}

static void BEUI_Main_Player(void)
{
	BEUI_FavCards_Close();   /* not open again on the way back */
	BEUI_OpenPlayer();
}


static void BEUI_Main_QuitAction(qboolean result)
{
	if (!result)
	{
		return;
	}
	trap_Cmd_ExecuteText(EXEC_APPEND, "quit\n");
}

static void BEUI_Main_Quit(void)
{
	UIK_ConfirmOpen("EXIT GAME?", BEUI_Main_QuitAction);
}

static const beuiListItem_t beui_mainItems[] =
{
	{ "PLAY",     BEUI_Main_Play },
	{ "PLAYER",   BEUI_Main_Player },
	{ "DEMOS",    BEUI_Main_Demos },
	{ "SETTINGS", BEUI_Main_Settings },
	{ "QUIT",     BEUI_Main_Quit },
};

/* be_mainMenuSolo 1: SOLO under PLAY */
static const beuiListItem_t beui_mainItemsSolo[] =
{
	{ "PLAY",     BEUI_Main_Play },
	{ "SOLO",     BEUI_Main_Solo },
	{ "PLAYER",   BEUI_Main_Player },
	{ "DEMOS",    BEUI_Main_Demos },
	{ "SETTINGS", BEUI_Main_Settings },
	{ "QUIT",     BEUI_Main_Quit },
};

/* 5 items fill the panel at the default spacing (PROP_HEIGHT + 10); 6 go a little
   closer and the panel grows by the rest, so the rounded art is hardly stretched */
#define BEUI_MAIN_SPACING_6  33

static beuiList_t beui_mainList =
{
	NULL, beui_mainItems, ARRAY_LEN(beui_mainItems)
};

/* follows be_mainMenuSolo, also when it is changed in Settings while the menu is open */
static void BEUI_Main_UpdateItems(void)
{
	qboolean solo = be_mainMenuSolo.integer ? qtrue : qfalse;

	if (solo == (beui_mainList.items == beui_mainItemsSolo))
	{
		return;
	}
	beui_mainList.items   = solo ? beui_mainItemsSolo : beui_mainItems;
	beui_mainList.count   = solo ? ARRAY_LEN(beui_mainItemsSolo) : ARRAY_LEN(beui_mainItems);
	beui_mainList.spacing = solo ? BEUI_MAIN_SPACING_6 : 0;
	if (beui_mainList.cursor >= beui_mainList.count)
	{
		beui_mainList.cursor = 0;
	}
}

/* panel height: grows with the items over the 5 it was drawn for */
static float BEUI_Main_BgH(void)
{
	int spacing = beui_mainList.spacing > 0 ? beui_mainList.spacing : PROP_HEIGHT + 10;
	int extra = beui_mainList.count * spacing - (int)ARRAY_LEN(beui_mainItems) * (PROP_HEIGHT + 10);

	return extra > 0 ? BEUI_MAIN_BG_H + (float)extra : BEUI_MAIN_BG_H;
}

static void BEUI_Main_Init(void)
{
	beui_mainList.x = 56;
	beui_mainList.top = 160;
	beui_mainList.alignLeft = qtrue;
	BEUI_Main_UpdateItems();
	BEUI_ListReset(&beui_mainList);
	BEUI_BannerCache();
	BEUI_PlayerPreviewReset();
	beui_mainBg = trap_R_RegisterShaderNoMip(BEUI_MAIN_BG_SHADER);
	beui_mainBgS = trap_R_RegisterShaderNoMip(BEUI_MAIN_BG_S_SHADER);
	beui_mainBgM = trap_R_RegisterShaderNoMip(BEUI_MAIN_BG_M_SHADER);
	beui_mainReload = trap_R_RegisterShaderNoMip(BEUI_MAIN_RELOAD_SHADER);
	beui_mainReloadRing = trap_R_RegisterShaderNoMip(BEUI_MAIN_RELOAD_RING);
	BEUI_FavCards_Close();
	BEUI_FavCards_Open();
}

/* reload button: ping the favourites again. On the top left corner of the first card, a little out of it.
   The click is taken before the cards (the first widget pressed wins), the button is drawn after them. */
static void BEUI_Main_ReloadRect(float cardX, float cardY, uikRect_t* r)
{
	r->w = r->h = BEUI_MAIN_RELOAD_BTN;
	r->x = cardX - BEUI_MAIN_RELOAD_OUT;
	r->y = cardY - BEUI_MAIN_RELOAD_OUT;
}

static qboolean BEUI_Main_ReloadCooldown(void)
{
	/* uis.realtime starts from 0 again when the UI is reloaded */
	if (beui_mainReloadTime > uis.realtime)
	{
		beui_mainReloadTime = -BEUI_MAIN_RELOAD_CD;
	}
	return (uis.realtime - beui_mainReloadTime < BEUI_MAIN_RELOAD_CD) ? qtrue : qfalse;
}

/* works while a ping is running too (starts it again); in the cooldown the
   click is still taken, so it does not fall through to the card (connect) */
static void BEUI_Main_ReloadClick(const uikRect_t* r)
{
	if (UIK_Click(UIK_Id("favreload"), r) && !BEUI_Main_ReloadCooldown())
	{
		beui_mainReloadTime = uis.realtime;
		trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		BEUI_FavCards_Refresh(qtrue);
	}
}

static void BEUI_Main_DrawReload(const uikRect_t* r)
{
	uikId_t  id = UIK_Id("favreload");
	qboolean hot;
	float    pad = (r->w - BEUI_MAIN_RELOAD_SIZE) * 0.5f;

	/* hovered again after the cards: the button under the mouse, not the card */
	UIK_Hover(id, r);
	if (BEUI_Main_ReloadCooldown())
	{
		UIK_RoundRect(UIK_RR_KNOB, r->x, r->y, r->w, r->h, uik_theme.fieldBg, NULL);
		UIK_Image(beui_mainReloadRing, r->x, r->y, r->w, r->h, uik_theme.panelBorder);
		UIK_Image(beui_mainReload, r->x + pad, r->y + pad, BEUI_MAIN_RELOAD_SIZE, BEUI_MAIN_RELOAD_SIZE,
		          beui_mainReloadGray);
		return;
	}
	hot = UIK_IsHot(id) || UIK_IsActive(id);
	UIK_RoundRect(UIK_RR_KNOB, r->x, r->y, r->w, r->h, uik_theme.fieldBg, NULL);
	UIK_Image(beui_mainReloadRing, r->x, r->y, r->w, r->h, hot ? uik_theme.highlight : uik_theme.panelBorder);
	UIK_Image(beui_mainReload, r->x + pad, r->y + pad, BEUI_MAIN_RELOAD_SIZE, BEUI_MAIN_RELOAD_SIZE,
	          UIK_HOT(hot, uik_theme.accent));
	UIK_TooltipArea(r, "Refresh favourite servers");
}

/* footer as in the classic menu: click opens the credits */
static qboolean BEUI_Main_FooterLine(const char* id, float y, const char* text, const vec4_t color)
{
	uikRect_t r;
	float     w;
	float     h;

	w = UIK_TextWidth(text, UIK_TEXT_SMALL);
	h = UIK_TextHeight(UIK_TEXT_SMALL);
	r.x = 320.0f - w * 0.5f - 4.0f;
	r.y = y - 2.0f;
	r.w = w + 8.0f;
	r.h = h + 4.0f;
	UIK_Text(320.0f, y, text, UIK_TEXT_SMALL, color, UIK_ALIGN_CENTER);
	return UIK_Click(UIK_Id(id), &r);
}

static void BEUI_Main_DrawFooter(void)
{
	static const vec4_t colorBE = { 0.25f, 0.25f, 0.25f, 1.0f };
	float  q3Y = uis.demoversion ? 413.0f : 448.0f;
	float  beY = q3Y - UIK_TextHeight(UIK_TEXT_SMALL) - 4.0f;

	if (BEUI_Main_FooterLine("credits_be", beY, UI_FOOTER_BE_LABEL, colorBE))
	{
		trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		UI_CreditMenu2();
		return;
	}
	if (BEUI_Main_FooterLine("credits_q3", q3Y, UI_FOOTER_Q3_LABEL, uis.themeColor2))
	{
		trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		UI_CreditMenu();
	}
}

static void BEUI_Main_Draw(void)
{
	uikRect_t reload;
	qboolean  cardsShown = qfalse;

	/* items follow the left edge, the model the right one (wide screens) */
	beui_mainList.x = (int)(BEUI_X0() + 36.0f);
	BEUI_Main_UpdateItems();
	BEUI_DrawBanner();
	{
		qboolean  cards = (be_mainMenuFavs.integer && BEUI_FavCards_Count() > 0) ? qtrue : qfalse;
		float     bgX = BEUI_X0() + BEUI_MAIN_BG_X;
		float     bgW = BEUI_MAIN_BG_W;
		float     bgH = BEUI_Main_BgH();
		qhandle_t bg = beui_mainBg;
		vec4_t    c;

		if (!cards)
		{
			float need = (float)beui_mainList.x - bgX + (float)BEUI_ListMaxWidth(&beui_mainList) + BEUI_MAIN_BG_TEXTPAD;

			bgW = need <= BEUI_MAIN_BG_S_W ? BEUI_MAIN_BG_S_W : BEUI_MAIN_BG_M_W;
			bg = need <= BEUI_MAIN_BG_S_W ? beui_mainBgS : beui_mainBgM;
		}
		if (bg)
		{
			c[0] = uis.themeColor2[0] * BEUI_MAIN_BG_TINT;
			c[1] = uis.themeColor2[1] * BEUI_MAIN_BG_TINT;
			c[2] = uis.themeColor2[2] * BEUI_MAIN_BG_TINT;
			c[3] = BEUI_MAIN_BG_ALPHA;
			UIK_Image(bg, bgX, BEUI_MAIN_BG_Y, bgW, bgH, c);
		}
		if (cards)
		{
			const float cardX = bgX + BEUI_MAIN_CARDS_X;
			const float cardY = BEUI_MAIN_BG_Y + BEUI_MAIN_CARDS_PAD;

			BEUI_Main_ReloadRect(cardX, cardY, &reload);
			BEUI_Main_ReloadClick(&reload);
			BEUI_FavCards_Draw(cardX, cardY,
			                   BEUI_MAIN_BG_W - BEUI_MAIN_CARDS_X - BEUI_MAIN_CARDS_PAD - 2.0f,
			                   bgH - BEUI_MAIN_CARDS_PAD * 2.0f);
			cardsShown = qtrue;   /* the reload button is drawn last: over an open card */
		}
	}
	/* before the model: on 4:3 its grab area reaches the lines, the first one takes the click */
	BEUI_Main_DrawFooter();
	BEUI_DrawPlayerPreview(BEUI_ModelX(), BEUI_MODEL_Y, BEUI_ModelW(), BEUI_MODEL_H);
	BEUI_FavCards_HoverArrows();   /* the model drag area reaches the card arrows */
	BEUI_ListDraw(&beui_mainList);
	/* a favourite card opened down with its players: over the items, the model and the footer */
	BEUI_FavCards_DrawOpen();
	if (cardsShown)
	{
		BEUI_Main_DrawReload(&reload);
	}
}

static qboolean BEUI_Main_Key(int key, qboolean down)
{
	/* ESC on the root screen: no pop (that would reopen the whole menu,
	   reset the model and play the out sound); the servers are refreshed by the reload icon */
	if (key == K_ESCAPE)
	{
		if (down)
		{
			BEUI_FavCards_Fold(qtrue);   /* an open favourite card folds */
		}
		return qtrue;
	}
	return BEUI_ListKey(&beui_mainList, key, down);
}

static const uikScreen_t beui_mainScreen =
{
	"main",
	BEUI_Main_Init,
	BEUI_Main_Draw,
	NULL,
	BEUI_Main_Key,
	UIK_SCR_FULLSCREEN | UIK_SCR_SHOWLOGO
};

void BEUI_OpenMainMenu(void)
{
	BEUI_ConnectClear();
	/* the demo panel of cgame must not take it for a demo started from the console */
	trap_Cvar_Set("ui_beDemo", "");
	trap_Key_SetCatcher(KEYCATCH_UI);
	UIK_PushScreen(&beui_mainScreen, qtrue);
	BEUI_OverridesHint();
}
