/*
===========================================================================
beui_layout.c - HUD layout editor and preview

Every HUD window that can be placed (BE Stats, chat window...) is shown as
a frame with a title bar at its place on the screen:
  - drag the title bar to move the window,
  - drag the bottom-right corner to resize it.
The frame being edited is highlighted and has the corner grip; a click on
the title of another frame switches to it.

The square button with three bars (top right) opens the list of all
windows: show / hide each one in the preview, EDIT to switch to it.
Hidden windows are kept in ui_layoutHidden (bit per element).

Coordinates: the HUD (cgame) stretches its 640x480 over the whole screen,
the menu keeps the aspect (uis.scale, uis.biasX/Y). Elements keep their
rects in HUD units, the frames are converted to menu units to be drawn.

In a game the editor is drawn over the live game, in the main menu over
the dimmed menu background.
===========================================================================
*/

#include "../beui_local.h"

#define BEL_TITLE_H     12.0f
#define BEL_GRIP        10.0f
#define BEL_MENU_BTN    16.0f
#define BEL_MENU_W      190.0f
#define BEL_MENU_ROW    18.0f
#define BEL_BAR_H       22.0f
#define BEL_TOGGLE_BOX  8.0f

#define BEL_MOVE        1
#define BEL_RESIZE      2

typedef struct
{
	const char* id;          /* BES_RCT rows refer to it */
	const char* title;
	const char* cvars;       /* written cvars, for the settings search */
	const char* mainCvar;    /* its description is the tooltip of the settings row */
	void (*get)(uikRect_t* r);                                  /* HUD 640x480 units */
	void (*setPos)(float x, float y);
	/* corner dragged: start = rect when the drag began, w / h wanted now */
	void (*setSize)(const uikRect_t* start, float w, float h);
	void (*resizeBegin)(void);                                  /* optional: a corner drag starts */
	/* optional: sample content drawn in the frame body (menu units) */
	void (*drawContent)(const uikRect_t* body);
	/* optional "[x] label" in the title bar: cvar is onValue when checked */
	const char* toggleLabel;
	const char* toggleCvar;
	const char* toggleOff;
	const char* toggleOn;
} beuiLayoutElem_t;

/* --------------------------------------------------------------------- */
/* helpers                                                               */
/* --------------------------------------------------------------------- */

/* up to n numbers from a cvar; returns how many were read */
static int BEL_CvarFloats(const char* cvar, float* out, int n)
{
	char  value[MAX_CVAR_VALUE_STRING];
	char* p;
	char* tok;
	int   i;

	trap_Cvar_VariableStringBuffer(cvar, value, sizeof(value));
	p = value;
	for (i = 0; i < n; i++)
	{
		tok = COM_Parse(&p);
		if (!tok[0])
		{
			break;
		}
		out[i] = atof(tok);
	}
	return i;
}

/* "6" or "6.5" */
static void BEL_Num(float v, char* out, int size)
{
	int half = (int)(v * 2.0f + 0.5f);

	if (half & 1)
	{
		Com_sprintf(out, size, "%d.5", half / 2);
	}
	else
	{
		Com_sprintf(out, size, "%d", half / 2);
	}
}

static float BEL_Clamp(float v, float lo, float hi)
{
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

/* HUD units -> menu units and back */
void BEUI_HudToUi(const uikRect_t* in, uikRect_t* out)
{
	float sx = uis.glconfig.vidWidth / 640.0f;
	float sy = uis.glconfig.vidHeight / 480.0f;

	out->x = (in->x * sx - uis.biasX) / uis.scale;
	out->y = (in->y * sy - uis.biasY) / uis.scale;
	out->w = in->w * sx / uis.scale;
	out->h = in->h * sy / uis.scale;
}

void BEUI_UiToHud(float x, float y, float* outX, float* outY)
{
	float sx = uis.glconfig.vidWidth / 640.0f;
	float sy = uis.glconfig.vidHeight / 480.0f;

	*outX = (x * uis.scale + uis.biasX) / sx;
	*outY = (y * uis.scale + uis.biasY) / sy;
}

/* --------------------------------------------------------------------- */
/* BE Stats: position in cg_bestats_pos, size follows cg_bestats_textSize */
/* --------------------------------------------------------------------- */

#define BEL_BESTATS_TEXT_MIN  3.0f
#define BEL_BESTATS_TEXT_MAX  24.0f

static void BEL_BeStatsText(float* tw, float* th)
{
	float t[2];

	if (BEL_CvarFloats("cg_bestats_textSize", t, 2) < 2 || t[0] <= 0.0f || t[1] <= 0.0f)
	{
		t[0] = 6.0f;
		t[1] = 8.0f;
	}
	*tw = t[0];
	*th = t[1];
}

/*
Sample table drawn in the frame: the rows CG_BEStatsShowStatsInfo builds
(FFA layout) with made-up numbers, for both styles. Widths, spacing and
padding as CG_BEStatsInitSettings / CG_BEStatsDrawWindow, so the frame is
the size the window has with this content.
*/
#define BEL_BS_COLS  7

typedef struct
{
	const char* text;      /* "#hr" separator, "#icon N" weapon icon, NULL - empty */
	/* int, not char: q3asm puts every 1-byte value into the lit segment and every
	   4-byte one into data, so a char in an initialized table splits the table
	   between the two segments (garbage rows, "read out of data segment") */
	int         color;     /* 'w' 'y' 'g' 'r' */
	float       width;     /* x colSpacing; 0 - base column (textWidth * 5) */
	float       offset;    /* x colSpacing */
	qboolean    center;
} belToken_t;

typedef struct
{
	belToken_t t[BEL_BS_COLS];
} belRow_t;

#define T(txt, c)           { txt, c, 0.0f, 0.0f, qfalse }
#define TW(txt, c, w)       { txt, c, w, 0.0f, qfalse }
#define TH(txt, c)          { txt, c, 8.0f, 4.0f, qtrue }   /* Hits/Atts column */
#define TE                  { NULL, 'w', 0.0f, 0.0f, qfalse }

static const belRow_t bel_bsRowsFull[] =
{
	{ { T("Score", 'y'), T("Klls", 'g'), T("Dths", 'r'), T("Sui", 'r'), T("K/D", 'y'), T("Effncy", 'y') } },
	{ { T("24", 'w'), T("26", 'w'), T("11", 'w'), T("1", 'w'), T("2.4", 'w'), T("70.3", 'w') } },
	{ { TE } },
	{ { TW("Weapon", 'w', 10.0f), T("Accrcy", 'y'), TH("Hits/Atts", 'w'), T("Kills", 'g'), T("Dths", 'r'), T("PkUp", 'g'), T("Drop", 'r') } },
	{ { T("#hr", 'w') } },
	{ { TW("MachineGun", 'w', 10.0f), T("34.2", 'y'), TH("61/178", 'w'), T("4", 'g'), T("2", 'r'), T("0", 'g'), T("0", 'r') } },
	{ { TW("Shotgun", 'w', 10.0f), T("41.7", 'y'), TH("92/220", 'w'), T("5", 'g'), T("3", 'r'), T("2", 'g'), T("1", 'r') } },
	{ { TW("R.Launcher", 'w', 10.0f), T("22.5", 'y'), TH("27/120", 'w'), T("9", 'g'), T("4", 'r'), T("6", 'g'), T("2", 'r') } },
	{ { TW("LightningGun", 'w', 10.0f), T("31.0", 'y'), TH("186/600", 'w'), T("6", 'g'), T("2", 'r'), T("3", 'g'), T("1", 'r') } },
	{ { TW("Railgun", 'w', 10.0f), T("48.1", 'y'), TH("13/27", 'w'), T("2", 'g'), T("0", 'r'), T("1", 'g'), T("0", 'r') } },
	{ { T(" ", 'w') } },
	{ { T("Damage Given:", 'y'), TE, T("4210", 'w'), T("Armor:", 'g'), T("185", 'w'), T("(2 ^3YA^7 1 ^1RA^7)", 'w') } },
	{ { T("Damage Recvd:", 'y'), TE, T("2875", 'w'), T("Health:", 'g'), T("120", 'w'), T("(1 ^5MH^7)", 'w') } },
	{ { T("Damage Ratio:", 'y'), TE, T("1.46", 'w'), TE, TE, TE, TE } },
};

static const belRow_t bel_bsRowsMin[] =
{
	{ { T("Score", 'y'), T("Klls", 'g') } },
	{ { T("24", 'w'), T("26", 'w') } },
	{ { T("K/D", 'y'), T("Dths", 'r'), T("Sui", 'r') } },
	{ { T("2.4", 'w'), T("11", 'w'), T("1", 'w') } },
	{ { T("#hr", 'w') } },
	{ { TW("#icon 0", 'w', 1.4f), TW("34.2", 'y', 3.0f), TH("61/178", 'w'), T("4", 'g') } },
	{ { TW("#icon 1", 'w', 1.4f), TW("41.7", 'y', 3.0f), TH("92/220", 'w'), T("5", 'g') } },
	{ { TW("#icon 2", 'w', 1.4f), TW("22.5", 'y', 3.0f), TH("27/120", 'w'), T("9", 'g') } },
	{ { TW("#icon 3", 'w', 1.4f), TW("31.0", 'y', 3.0f), TH("186/600", 'w'), T("6", 'g') } },
	{ { TW("#icon 4", 'w', 1.4f), TW("48.1", 'y', 3.0f), TH("13/27", 'w'), T("2", 'g') } },
	{ { T(" ", 'w') } },
	{ { T("^24210^7/^12875", 'w'), TE, T("1.46", 'y'), TE, TE, TE, TE } },
};

#undef T
#undef TW
#undef TH
#undef TE

/* metrics of the window in HUD units */
typedef struct
{
	float           tw, th;
	float           padding;
	float           colSpacing;
	float           baseCol;
	float           w, h;
	const belRow_t* rows;
	int             numRows;
} belBeStatsLayout_t;

static int BEL_RowLast(const belRow_t* row)
{
	int j;
	int last = -1;

	for (j = 0; j < BEL_BS_COLS; j++)
	{
		if (row->t[j].text && row->t[j].text[0])
		{
			last = j;
		}
	}
	return last;
}

static float BEL_ColWidth(const belBeStatsLayout_t* L, const belToken_t* t)
{
	return t->width > 0.0f ? L->colSpacing * t->width : L->baseCol;
}

static void BEL_BeStatsLayout(belBeStatsLayout_t* L)
{
	float maxW = 0.0f;
	int   i;
	int   j;

	BEL_BeStatsText(&L->tw, &L->th);
	L->padding = (L->th + L->tw) / 8.0f;
	L->colSpacing = L->tw * trap_Cvar_VariableValue("cg_bestats_spacingAdjust");
	L->baseCol = L->tw * 5.0f;

	if ((int)trap_Cvar_VariableValue("cg_bestats_style") == 2)
	{
		L->rows = bel_bsRowsMin;
		L->numRows = ARRAY_LEN(bel_bsRowsMin);
	}
	else
	{
		L->rows = bel_bsRowsFull;
		L->numRows = ARRAY_LEN(bel_bsRowsFull);
	}

	for (i = 0; i < L->numRows; i++)
	{
		int   last = BEL_RowLast(&L->rows[i]);
		float w = 0.0f;

		for (j = 0; j <= last; j++)
		{
			w += BEL_ColWidth(L, &L->rows[i].t[j]);
			if (j < last)
			{
				w += L->colSpacing;
			}
		}
		if (w > maxW)
		{
			maxW = w;
		}
	}

	maxW -= L->tw * trap_Cvar_VariableValue("cg_bestats_widthCutoff");
	if (maxW < 0.0f)
	{
		maxW = 0.0f;
	}
	L->w = maxW + L->padding * 2.0f;
	L->h = L->numRows * L->th + L->padding * 2.0f;
}

static void BEL_BeStatsGet(uikRect_t* r)
{
	belBeStatsLayout_t L;
	float              pos[2];

	if (BEL_CvarFloats("cg_bestats_pos", pos, 2) < 2)
	{
		pos[0] = 4.0f;
		pos[1] = 320.0f;
	}
	BEL_BeStatsLayout(&L);

	r->x = pos[0];
	r->y = pos[1];
	r->w = L.w;
	r->h = L.h;
}

static void BEL_BeStatsSetPos(float x, float y)
{
	UIK_CvarSet("cg_bestats_pos", va("%d %d", (int)(x + 0.5f), (int)(y + 0.5f)));
}

/* text size when the corner drag started */
static float bel_beStatsStartTw;
static float bel_beStatsStartTh;

static void BEL_BeStatsResizeBegin(void)
{
	BEL_BeStatsText(&bel_beStatsStartTw, &bel_beStatsStartTh);
}

static void BEL_BeStatsSetSize(const uikRect_t* start, float w, float h)
{
	float startTw = bel_beStatsStartTw;
	float startTh = bel_beStatsStartTh;
	float k;
	float tw;
	float th;

	if (start->w <= 0.0f || start->h <= 0.0f || startTh <= 0.0f)
	{
		return;
	}

	/* the table keeps its proportions: scale by the mean of both axes */
	k = (w / start->w + h / start->h) * 0.5f;
	th = BEL_Clamp(startTh * k, BEL_BESTATS_TEXT_MIN, BEL_BESTATS_TEXT_MAX);
	k = th / startTh;
	tw = BEL_Clamp(startTw * k, BEL_BESTATS_TEXT_MIN, BEL_BESTATS_TEXT_MAX);

	{
		char sw[16];
		char sh[16];

		BEL_Num(tw, sw, sizeof(sw));
		BEL_Num(th, sh, sizeof(sh));
		UIK_CvarSet("cg_bestats_textSize", va("%s %s", sw, sh));
	}
}

/* --------------------------------------------------------------------- */
/* chat window: cg_chatWindowPos + cg_chatWindowSize                     */
/* --------------------------------------------------------------------- */

/* as be_chatwindow.h; cgame also keeps the height above one text line + input */
#define BEL_CHAT_DEF_X   220.0f
#define BEL_CHAT_DEF_Y   240.0f
#define BEL_CHAT_DEF_W   200.0f
#define BEL_CHAT_DEF_H   120.0f
#define BEL_CHAT_MIN_W   80.0f
#define BEL_CHAT_MIN_H   32.0f

static void BEL_ChatGet(uikRect_t* r)
{
	float v[2];

	if (BEL_CvarFloats("cg_chatWindowPos", v, 2) < 2)
	{
		v[0] = BEL_CHAT_DEF_X;
		v[1] = BEL_CHAT_DEF_Y;
	}
	r->x = v[0];
	r->y = v[1];

	if (BEL_CvarFloats("cg_chatWindowSize", v, 2) < 2)
	{
		v[0] = BEL_CHAT_DEF_W;
		v[1] = BEL_CHAT_DEF_H;
	}
	r->w = v[0] < BEL_CHAT_MIN_W ? BEL_CHAT_MIN_W : v[0];
	r->h = v[1] < BEL_CHAT_MIN_H ? BEL_CHAT_MIN_H : v[1];
}

static void BEL_ChatSetPos(float x, float y)
{
	UIK_CvarSet("cg_chatWindowPos", va("%d %d", (int)(x + 0.5f), (int)(y + 0.5f)));
}

static void BEL_ChatSetSize(const uikRect_t* start, float w, float h)
{
	(void)start;
	if (w < BEL_CHAT_MIN_W) w = BEL_CHAT_MIN_W;
	if (h < BEL_CHAT_MIN_H) h = BEL_CHAT_MIN_H;
	UIK_CvarSet("cg_chatWindowSize", va("%d %d", (int)(w + 0.5f), (int)(h + 0.5f)));
}

/* --------------------------------------------------------------------- */
/* team task sent mark: cg_teamTaskSentPos (center), size from scale      */
/* --------------------------------------------------------------------- */

/* as CG_DrawTeamTaskSentMark: icon 30 x 40 times cg_teamTaskScale, around the point */
static void BEL_SentMarkSize(float* w, float* h)
{
	float s = trap_Cvar_VariableValue("cg_teamTaskScale");

	if (s <= 0.0f)
	{
		s = 1.0f;
	}
	*w = 30.0f * s;
	*h = 40.0f * s;
}

static void BEL_SentMarkGet(uikRect_t* r)
{
	char  buf[64];
	char* p = buf;
	char* tok;
	float cx = 320.0f;
	float cy = 20.0f;

	/* "X" or "X Y", as cgame reads it */
	trap_Cvar_VariableStringBuffer("cg_teamTaskSentPos", buf, sizeof(buf));
	tok = COM_Parse(&p);
	if (tok[0])
	{
		cx = (float)atoi(tok);
		tok = COM_Parse(&p);
		if (tok[0])
		{
			cy = (float)atoi(tok);
		}
	}
	BEL_SentMarkSize(&r->w, &r->h);
	r->x = cx - r->w * 0.5f;
	r->y = cy - r->h * 0.5f;
}

static void BEL_SentMarkSetPos(float x, float y)
{
	float w, h;

	BEL_SentMarkSize(&w, &h);
	UIK_CvarSet("cg_teamTaskSentPos", va("%d %d", (int)(x + w * 0.5f + 0.5f), (int)(y + h * 0.5f + 0.5f)));
}

static void BEL_SentMarkContent(const uikRect_t* body)
{
	static qhandle_t icon;

	if (!icon)
	{
		icon = trap_R_RegisterShaderNoMip("sprites/teamTasks/location");
	}
	UIK_Image(icon, body->x, body->y, body->w, body->h, NULL);
}

/* --------------------------------------------------------------------- */
/* registry                                                              */
/* --------------------------------------------------------------------- */

static const beuiLayoutElem_t bel_elems[] =
{
	{
		"bestats", "BE Stats", "cg_bestats_pos cg_bestats_textSize", "cg_bestats_pos",
		BEL_BeStatsGet, BEL_BeStatsSetPos, BEL_BeStatsSetSize, BEL_BeStatsResizeBegin,
		NULL, "min", "cg_bestats_style", "1", "2"
	},
	{
		"chat", "Chat window", "cg_chatWindowPos cg_chatWindowSize", "cg_chatWindowPos",
		BEL_ChatGet, BEL_ChatSetPos, BEL_ChatSetSize, NULL,
		NULL, NULL, NULL, NULL, NULL
	},
	{
		/* moved only: its size is cg_teamTaskScale */
		"sentmark", "Sent mark", "cg_teamTaskSentPos", "cg_teamTaskSentPos",
		BEL_SentMarkGet, BEL_SentMarkSetPos, NULL, NULL,
		BEL_SentMarkContent, NULL, NULL, NULL, NULL
	},
};

#define BEL_NUM_ELEMS ((int)ARRAY_LEN(bel_elems))

static int BEL_Find(const char* id)
{
	int i;

	if (!id)
	{
		return -1;
	}
	for (i = 0; i < BEL_NUM_ELEMS; i++)
	{
		if (!Q_stricmp(bel_elems[i].id, id))
		{
			return i;
		}
	}
	return -1;
}

const char* BEUI_LayoutRectText(const char* elemId)
{
	static char text[64];
	uikRect_t   r;
	int         i = BEL_Find(elemId);

	if (i < 0)
	{
		return "";
	}
	bel_elems[i].get(&r);
	if (!bel_elems[i].setSize)
	{
		/* moved only: the point its cvar holds (the center) */
		Com_sprintf(text, sizeof(text), "%d %d", (int)(r.x + r.w * 0.5f + 0.5f), (int)(r.y + r.h * 0.5f + 0.5f));
		return text;
	}
	Com_sprintf(text, sizeof(text), "%d %d %d %d", (int)(r.x + 0.5f), (int)(r.y + 0.5f), (int)(r.w + 0.5f), (int)(r.h + 0.5f));
	return text;
}

const char* BEUI_LayoutCvars(const char* elemId)
{
	int i = BEL_Find(elemId);

	return i < 0 ? "" : bel_elems[i].cvars;
}

const char* BEUI_LayoutMainCvar(const char* elemId)
{
	int i = BEL_Find(elemId);

	return i < 0 ? "" : bel_elems[i].mainCvar;
}

/* --------------------------------------------------------------------- */
/* editor screen                                                         */
/* --------------------------------------------------------------------- */

typedef struct
{
	int       edit;        /* element being edited, -1 none */
	int       drag;        /* 0, BEL_MOVE, BEL_RESIZE */
	int       dragElem;
	float     grabX;       /* move: cursor - window origin, HUD units */
	float     grabY;
	float     startMX;     /* resize: cursor at the start, HUD units */
	float     startMY;
	uikRect_t start;       /* rect at the start of the drag, HUD units */
	qboolean  menuOpen;
	qboolean  inGame;
} beuiLayoutScreen_t;

static beuiLayoutScreen_t bel;
static int                bel_openWith = -1;

static qboolean BEL_Hidden(int i)
{
	return ((int)trap_Cvar_VariableValue("ui_layoutHidden") & (1 << i)) ? qtrue : qfalse;
}

static void BEL_SetHidden(int i, qboolean hidden)
{
	int mask = (int)trap_Cvar_VariableValue("ui_layoutHidden");

	mask = hidden ? (mask | (1 << i)) : (mask & ~(1 << i));
	trap_Cvar_Set("ui_layoutHidden", va("%d", mask));
}

/* the edited window is always shown */
static qboolean BEL_Visible(int i)
{
	return (i == bel.edit || !BEL_Hidden(i)) ? qtrue : qfalse;
}

/* --------------------------------------------------------------------- */
/* RESET: the values the windows had when the editor was opened          */
/* --------------------------------------------------------------------- */

#define BEL_SAVED_CVARS 3    /* of one element: cvars and toggleCvar */

static char bel_saved[ARRAY_LEN(bel_elems)][BEL_SAVED_CVARS][64];

/* n-th cvar of an element, qfalse when there is none */
static qboolean BEL_ElemCvar(int elem, int n, char* out, int size)
{
	char  list[MAX_CVAR_VALUE_STRING];
	char* p;
	char* tok;

	Q_strncpyz(list, bel_elems[elem].cvars, sizeof(list));
	p = list;
	for (;;)
	{
		tok = COM_Parse(&p);
		if (!tok[0])
		{
			break;
		}
		if (n-- == 0)
		{
			Q_strncpyz(out, tok, size);
			return qtrue;
		}
	}
	if (n == 0 && bel_elems[elem].toggleCvar)
	{
		Q_strncpyz(out, bel_elems[elem].toggleCvar, size);
		return qtrue;
	}
	return qfalse;
}

static void BEL_SaveAll(void)
{
	char name[64];
	int  i;
	int  n;

	for (i = 0; i < BEL_NUM_ELEMS; i++)
	{
		for (n = 0; n < BEL_SAVED_CVARS && BEL_ElemCvar(i, n, name, sizeof(name)); n++)
		{
			trap_Cvar_VariableStringBuffer(name, bel_saved[i][n], sizeof(bel_saved[i][n]));
		}
	}
}

static void BEL_Restore(int elem)
{
	char name[64];
	int  n;

	for (n = 0; n < BEL_SAVED_CVARS && BEL_ElemCvar(elem, n, name, sizeof(name)); n++)
	{
		UIK_CvarSet(name, bel_saved[elem][n]);
	}
}

static void BEL_SetDefault(int elem)
{
	char name[64];
	int  n;

	for (n = 0; n < BEL_SAVED_CVARS && BEL_ElemCvar(elem, n, name, sizeof(name)); n++)
	{
		UIK_CvarReset(name);
	}
}

static void BEL_Init(void)
{
	memset(&bel, 0, sizeof(bel));
	BEL_SaveAll();
	bel.edit = bel_openWith;
	bel.dragElem = -1;
}

/* menu-unit rects of a frame: body (the real window), title bar, corner grip,
   title toggle (w 0 when the element has none) */
static void BEL_FrameRects(int i, uikRect_t* body, uikRect_t* title, uikRect_t* grip, uikRect_t* toggle)
{
	uikRect_t hud;

	bel_elems[i].get(&hud);
	BEUI_HudToUi(&hud, body);

	title->x = body->x;
	title->w = body->w < 60.0f ? 60.0f : body->w;
	title->h = BEL_TITLE_H;
	/* above the window; inside it when there is no room above */
	title->y = body->y - BEL_TITLE_H;
	if (title->y < 0.0f)
	{
		title->y = body->y;
	}

	grip->w = BEL_GRIP;
	grip->h = BEL_GRIP;
	grip->x = body->x + body->w - BEL_GRIP;
	grip->y = body->y + body->h - BEL_GRIP;

	/* "[x] label" right after the title text */
	toggle->x = title->x + 4.0f + UIK_TextWidth(bel_elems[i].title, UIK_TEXT_SMALL) + 8.0f;
	toggle->y = title->y;
	toggle->h = title->h;
	toggle->w = bel_elems[i].toggleLabel ?
	            BEL_TOGGLE_BOX + 3.0f + UIK_TextWidth(bel_elems[i].toggleLabel, UIK_TEXT_SMALL) + 2.0f : 0.0f;
}

static qboolean BEL_ToggleOn(int i)
{
	char value[MAX_CVAR_VALUE_STRING];

	trap_Cvar_VariableStringBuffer(bel_elems[i].toggleCvar, value, sizeof(value));
	return Q_stricmp(value, bel_elems[i].toggleOn) ? qfalse : qtrue;
}

static qboolean BEL_PointIn(const uikRect_t* r, float x, float y)
{
	return (x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h) ? qtrue : qfalse;
}

static void BEL_DrawFrame(int i)
{
	uikRect_t body;
	uikRect_t title;
	uikRect_t grip;
	uikRect_t toggle;
	vec4_t    bg;
	vec4_t    bar;
	qboolean  edited = (i == bel.edit) ? qtrue : qfalse;
	qboolean  hot;
	float     textEnd;
	int       k;

	BEL_FrameRects(i, &body, &title, &grip, &toggle);
	hot = (UIK_IsHot(UIK_Id(va("title%d", i))) || (bel.drag && bel.dragElem == i)) ? qtrue : qfalse;

	/* body: the area the window takes in the game */
	Vector4Set(bg, uik_theme.panelBg[0], uik_theme.panelBg[1], uik_theme.panelBg[2], edited ? 0.55f : 0.35f);
	if (bel_elems[i].drawContent)
	{
		/* the window looks as in the game: its own background and border, the editor
		   outline goes outside them */
		float o = uis.glconfig.vidHeight / 480.0f / uis.scale + 1.0f;

		bel_elems[i].drawContent(&body);
		if (edited || hot)
		{
			UIK_DrawFrame(body.x - o - 1.0f, body.y - o - 1.0f, body.w + (o + 1.0f) * 2.0f, body.h + (o + 1.0f) * 2.0f, 1.0f,
			              uik_theme.highlight);
		}
	}
	else
	{
		UIK_FillRect(body.x, body.y, body.w, body.h, bg);
		UIK_DrawFrame(body.x, body.y, body.w, body.h, 1.0f, UIK_HOT(edited, uik_theme.panelBorder));
	}

	/* title bar: name and the rect in HUD units */
	if (edited)
	{
		Vector4Copy(uik_theme.accentBg, bar);
		bar[3] = 0.95f;
	}
	else
	{
		Vector4Copy(uik_theme.fieldBg, bar);
		bar[3] = 0.9f;
	}
	UIK_FillRect(title.x, title.y, title.w, title.h, bar);
	UIK_DrawFrame(title.x, title.y, title.w, title.h, 1.0f, UIK_HOT(edited || hot, uik_theme.panelBorder));
	UIK_PushClip(title.x, title.y, title.w, title.h);
	UIK_Text(title.x + 4.0f, title.y + title.h * 0.5f, bel_elems[i].title, UIK_TEXT_SMALL,
	         UIK_HOT(edited || hot, uik_theme.text), UIK_VCENTER | UIK_SHADOW);
	textEnd = title.x + 4.0f + UIK_TextWidth(bel_elems[i].title, UIK_TEXT_SMALL);
	if (toggle.w > 0.0f)
	{
		uikId_t  tid = UIK_Id(va("toggle%d", i));
		qboolean thot = UIK_IsHot(tid);
		qboolean on = BEL_ToggleOn(i);
		float    by = toggle.y + (toggle.h - BEL_TOGGLE_BOX) * 0.5f;

		UIK_FillRect(toggle.x, by, BEL_TOGGLE_BOX, BEL_TOGGLE_BOX, uik_theme.fieldBg);
		UIK_DrawFrame(toggle.x, by, BEL_TOGGLE_BOX, BEL_TOGGLE_BOX, 1.0f, UIK_HOT(thot, uik_theme.accent));
		if (on)
		{
			UIK_FillRect(toggle.x + 2.0f, by + 2.0f, BEL_TOGGLE_BOX - 4.0f, BEL_TOGGLE_BOX - 4.0f, uik_theme.accent);
		}
		UIK_Text(toggle.x + BEL_TOGGLE_BOX + 3.0f, toggle.y + toggle.h * 0.5f, bel_elems[i].toggleLabel, UIK_TEXT_SMALL,
		         UIK_HOT(thot || on, uik_theme.text), UIK_VCENTER | UIK_SHADOW);
		textEnd = toggle.x + toggle.w;
	}
	if (title.x + title.w - 4.0f - UIK_TextWidth(BEUI_LayoutRectText(bel_elems[i].id), UIK_TEXT_SMALL) > textEnd + 8.0f)
	{
		UIK_Text(title.x + title.w - 4.0f, title.y + title.h * 0.5f, BEUI_LayoutRectText(bel_elems[i].id),
		         UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER | UIK_ALIGN_RIGHT);
	}
	UIK_PopClip();

	/* corner grip: three diagonal strokes (not on what can only be moved) */
	if (edited && bel_elems[i].setSize)
	{
		const float* c = (UIK_IsHot(UIK_Id(va("grip%d", i))) || (bel.drag == BEL_RESIZE)) ?
		                 uik_theme.highlight : uik_theme.text;

		for (k = 0; k < 3; k++)
		{
			float off = 2.0f + k * 3.0f;
			int   d;

			for (d = 0; d <= (int)off; d++)
			{
				UIK_FillRect(grip.x + grip.w - 1.0f - d, grip.y + grip.h - 1.0f - off + d, 1.0f, 1.0f, c);
			}
		}
	}
}

/* presses on frames; the top bar and the open list take the mouse first */
static void BEL_FrameInput(const uikRect_t* menuArea)
{
	uikRect_t body;
	uikRect_t title;
	uikRect_t grip;
	uikRect_t toggle;
	float     hx;
	float     hy;
	int       i;
	int       n;

	BEUI_UiToHud(UIK_MouseX(), UIK_MouseY(), &hx, &hy);

	/* drag in progress */
	if (bel.drag)
	{
		if (!UIK_MouseDown(0))
		{
			bel.drag = 0;
			bel.dragElem = -1;
			return;
		}
		if (bel.drag == BEL_MOVE)
		{
			float x = hx - bel.grabX;
			float y = hy - bel.grabY;

			if (UIK_CtrlDown())
			{
				x = (float)((int)(x / 4.0f + 0.5f) * 4);
				y = (float)((int)(y / 4.0f + 0.5f) * 4);
			}
			x = BEL_Clamp(x, 0.0f, 640.0f - (bel.start.w < 640.0f ? bel.start.w : 0.0f));
			y = BEL_Clamp(y, 0.0f, 480.0f - (bel.start.h < 480.0f ? bel.start.h : 0.0f));
			bel_elems[bel.dragElem].setPos(x, y);
		}
		else
		{
			float w = bel.start.w + hx - bel.startMX;
			float h = bel.start.h + hy - bel.startMY;

			if (UIK_CtrlDown())
			{
				w = (float)((int)(w / 4.0f + 0.5f) * 4);
				h = (float)((int)(h / 4.0f + 0.5f) * 4);
			}
			w = BEL_Clamp(w, 8.0f, 640.0f - bel.start.x);
			h = BEL_Clamp(h, 8.0f, 480.0f - bel.start.y);
			bel_elems[bel.dragElem].setSize(&bel.start, w, h);
		}
		return;
	}

	if (menuArea && BEL_PointIn(menuArea, UIK_MouseX(), UIK_MouseY()))
	{
		return;
	}

	/* the edited frame is on top: its grip and title first, then the others (last drawn first) */
	for (n = -1; n < BEL_NUM_ELEMS; n++)
	{
		i = (n < 0) ? bel.edit : (BEL_NUM_ELEMS - 1 - n);
		if (i < 0 || (n >= 0 && i == bel.edit) || !BEL_Visible(i))
		{
			continue;
		}
		BEL_FrameRects(i, &body, &title, &grip, &toggle);

		/* title toggle: before the title, its press must not start a drag */
		if (toggle.w > 0.0f)
		{
			if (UIK_Click(UIK_Id(va("toggle%d", i)), &toggle))
			{
				UIK_CvarSet(bel_elems[i].toggleCvar, BEL_ToggleOn(i) ? bel_elems[i].toggleOff : bel_elems[i].toggleOn);
				trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
				return;
			}
			if (UIK_IsActive(UIK_Id(va("toggle%d", i))))
			{
				return;
			}
		}

		if (i == bel.edit && bel_elems[i].setSize && UIK_Press(UIK_Id(va("grip%d", i)), &grip, 0))
		{
			bel.drag = BEL_RESIZE;
			bel.dragElem = i;
			bel_elems[i].get(&bel.start);
			if (bel_elems[i].resizeBegin)
			{
				bel_elems[i].resizeBegin();
			}
			bel.startMX = hx;
			bel.startMY = hy;
			return;
		}
		if (UIK_Press(UIK_Id(va("title%d", i)), &title, 0))
		{
			if (bel.edit != i)
			{
				trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
			}
			bel.edit = i;
			bel.drag = BEL_MOVE;
			bel.dragElem = i;
			bel_elems[i].get(&bel.start);
			bel.grabX = hx - bel.start.x;
			bel.grabY = hy - bel.start.y;
			return;
		}
	}
}

/* square button with three bars */
static qboolean BEL_MenuButton(const uikRect_t* r)
{
	uikId_t  id = UIK_Id("layoutMenu");
	qboolean clicked = UIK_ClickNav(id, r);
	qboolean hot = (UIK_IsHotNav(id) || bel.menuOpen) ? qtrue : qfalse;
	int      k;

	UIK_FillRect(r->x, r->y, r->w, r->h, UIK_FADE(hot, uik_theme.buttonBg, uik_theme.buttonHotBg));
	UIK_DrawFrame(r->x, r->y, r->w, r->h, 1.0f, UIK_HOT(hot, uik_theme.accent));
	for (k = 0; k < 3; k++)
	{
		UIK_FillRect(r->x + 4.0f, r->y + 4.0f + k * 3.5f, r->w - 8.0f, 2.0f, UIK_HOT(hot, uik_theme.text));
	}
	if (clicked)
	{
		trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
	}
	return clicked;
}

static void BEL_MenuArea(uikRect_t* r)
{
	r->w = BEL_MENU_W;
	r->h = 18.0f + BEL_NUM_ELEMS * BEL_MENU_ROW + 6.0f;
	r->x = uis.screenXmax - 8.0f - r->w;
	r->y = 8.0f + BEL_MENU_BTN + 2.0f;
}

/* list of all windows: [x] shown, title, EDIT */
static void BEL_DrawMenu(const uikRect_t* area)
{
	vec4_t bg;
	int    i;

	Vector4Copy(uik_theme.panelBg, bg);
	bg[3] = 0.95f;
	UIK_FillRect(area->x, area->y, area->w, area->h, bg);
	UIK_DrawFrame(area->x, area->y, area->w, area->h, 1.0f, uik_theme.panelBorder);
	UIK_Text(area->x + 6.0f, area->y + 9.0f, "HUD WINDOWS", UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);

	UIK_PushId("layoutList");
	for (i = 0; i < BEL_NUM_ELEMS; i++)
	{
		uikRect_t row;
		uikRect_t box;
		uikRect_t btn;
		uikId_t   id;
		qboolean  shown = BEL_Visible(i);
		qboolean  edited = (i == bel.edit) ? qtrue : qfalse;

		row.x = area->x + 2.0f;
		row.y = area->y + 18.0f + i * BEL_MENU_ROW;
		row.w = area->w - 4.0f;
		row.h = BEL_MENU_ROW;
		if (edited)
		{
			UIK_SelectRow(row.x, row.y, row.w, row.h);
		}

		UIK_PushIdInt(i);

		/* show / hide in the preview */
		box.x = row.x + 4.0f;
		box.y = row.y + (row.h - 10.0f) * 0.5f;
		box.w = 10.0f;
		box.h = 10.0f;
		id = UIK_Id("show");
		if (UIK_ClickNav(id, &box))
		{
			BEL_SetHidden(i, shown);
			if (shown && edited)
			{
				bel.edit = -1;
			}
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
			shown = !shown;
		}
		UIK_FillRect(box.x, box.y, box.w, box.h, uik_theme.fieldBg);
		UIK_DrawFrame(box.x, box.y, box.w, box.h, 1.0f, UIK_HOT(UIK_IsHotNav(id), uik_theme.accent));
		if (shown)
		{
			UIK_FillRect(box.x + 2.0f, box.y + 2.0f, box.w - 4.0f, box.h - 4.0f, uik_theme.accent);
		}

		UIK_Text(box.x + box.w + 6.0f, row.y + row.h * 0.5f, bel_elems[i].title, UIK_TEXT_NORMAL,
		         UIK_HOT(edited, shown ? uik_theme.text : uik_theme.textDim), UIK_VCENTER);

		/* switch to editing it */
		btn.w = 40.0f;
		btn.h = row.h - 4.0f;
		btn.x = row.x + row.w - btn.w - 2.0f;
		btn.y = row.y + 2.0f;
		if (UIK_Button(edited ? "DONE" : "EDIT", &btn, UIK_TEXT_SMALL))
		{
			bel.edit = edited ? -1 : i;
			if (!edited)
			{
				BEL_SetHidden(i, qfalse);
			}
		}

		UIK_PopId();
	}
	UIK_PopId();
}

/* bottom strip: hint, SET TO DEFAULT and RESET (as it was on opening) of the edited window, DONE */
static void BEL_DrawBar(uikRect_t* barOut)
{
	uikRect_t bar;
	uikRect_t b;
	vec4_t    bg;

	bar.w = 510.0f;
	bar.h = BEL_BAR_H;
	bar.x = 320.0f - bar.w * 0.5f;
	bar.y = 480.0f - bar.h - 6.0f;
	*barOut = bar;

	Vector4Copy(uik_theme.panelBg, bg);
	bg[3] = 0.9f;
	UIK_FillRect(bar.x, bar.y, bar.w, bar.h, bg);
	UIK_DrawFrame(bar.x, bar.y, bar.w, bar.h, 1.0f, uik_theme.panelBorder);

	UIK_Text(bar.x + 8.0f, bar.y + bar.h * 0.5f,
	         bel.edit >= 0 ? "Drag the title to move, the corner to resize. Ctrl: snap"
	                       : "Click a window title to edit it",
	         UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);

	b.w = 50.0f;
	b.h = bar.h - 6.0f;
	b.y = bar.y + 3.0f;
	b.x = bar.x + bar.w - b.w - 3.0f;
	if (UIK_Button("DONE", &b, UIK_TEXT_NORMAL))
	{
		UIK_PopScreen();
		return;
	}
	if (bel.edit >= 0)
	{
		b.x -= b.w + 4.0f;
		if (UIK_Button("RESET", &b, UIK_TEXT_NORMAL))
		{
			BEL_Restore(bel.edit);
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		}
		b.w = 100.0f;
		b.x -= b.w + 4.0f;
		if (UIK_Button("SET TO DEFAULT", &b, UIK_TEXT_NORMAL))
		{
			BEL_SetDefault(bel.edit);
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		}
	}
}

static void BEL_Draw(void)
{
	uikRect_t menuBtn;
	uikRect_t menuArea;
	uikRect_t bar;
	uikRect_t block;
	vec4_t    dim;
	int       i;

	/* dim the game / menu background */
	Vector4Set(dim, 0.0f, 0.0f, 0.0f, bel.inGame ? 0.35f : 0.6f);
	UIK_FillRect(uis.screenXmin, 0.0f, uis.screenXmax - uis.screenXmin, 480.0f, dim);

	menuBtn.w = BEL_MENU_BTN;
	menuBtn.h = BEL_MENU_BTN;
	menuBtn.x = uis.screenXmax - 8.0f - menuBtn.w;
	menuBtn.y = 8.0f;
	BEL_MenuArea(&menuArea);

	/* the controls drawn last take the mouse before the frames under them */
	block = bel.menuOpen ? menuArea : menuBtn;
	if (bel.menuOpen)
	{
		block.y = menuBtn.y;
		block.h += menuArea.y - menuBtn.y;
	}
	bar.w = 510.0f;
	bar.h = BEL_BAR_H;
	bar.x = 320.0f - bar.w * 0.5f;
	bar.y = 480.0f - bar.h - 6.0f;
	if (BEL_PointIn(&bar, UIK_MouseX(), UIK_MouseY()) && !bel.drag)
	{
		block = bar;
	}
	BEL_FrameInput(&block);

	/* frames: others first, the edited one on top */
	for (i = 0; i < BEL_NUM_ELEMS; i++)
	{
		if (i != bel.edit && BEL_Visible(i))
		{
			BEL_DrawFrame(i);
		}
	}
	if (bel.edit >= 0)
	{
		BEL_DrawFrame(bel.edit);
	}

	UIK_Text(uis.screenXmin + 10.0f, 16.0f, "HUD LAYOUT", UIK_TEXT_LARGE, uik_theme.title, UIK_SHADOW | UIK_VCENTER);

	if (BEL_MenuButton(&menuBtn))
	{
		bel.menuOpen = !bel.menuOpen;
	}
	if (bel.menuOpen)
	{
		BEL_DrawMenu(&menuArea);
		/* a click outside the list closes it */
		if (UIK_MousePressed(0) && !BEL_PointIn(&menuArea, UIK_MouseX(), UIK_MouseY()) &&
		        !BEL_PointIn(&menuBtn, UIK_MouseX(), UIK_MouseY()))
		{
			bel.menuOpen = qfalse;
		}
	}

	BEL_DrawBar(&bar);
}

static qboolean BEL_Key(int key, qboolean down)
{
	/* ESC closes the list first, then the editor */
	if (down && key == K_ESCAPE && bel.menuOpen)
	{
		bel.menuOpen = qfalse;
		return qtrue;
	}
	return qfalse;
}

/* in a game the live game stays visible under the frames */
static const uikScreen_t beui_layoutScreenGame =
{
	"layout",
	BEL_Init,
	BEL_Draw,
	NULL,
	BEL_Key,
	UIK_SCR_NOBLUR
};

static const uikScreen_t beui_layoutScreenMenu =
{
	"layout",
	BEL_Init,
	BEL_Draw,
	NULL,
	BEL_Key,
	UIK_SCR_FULLSCREEN
};

void BEUI_OpenLayoutEditor(const char* elemId)
{
	uiClientState_t cs;
	qboolean        inGame;

	trap_GetClientState(&cs);
	inGame = (cs.connState == CA_ACTIVE) ? qtrue : qfalse;

	bel_openWith = BEL_Find(elemId);
	UIK_PushScreen(inGame ? &beui_layoutScreenGame : &beui_layoutScreenMenu, qfalse);
	bel.inGame = inGame;
}
