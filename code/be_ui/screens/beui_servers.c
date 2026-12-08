/*
===========================================================================
beui_servers.c - server browser of the new menu

  row 1: title                                [Create] [Specify] [Refresh]
  row 2: [search..........................  x] [Internet|LAN|Favourites]
  row 3: gametype chips, Empty, Full, max ping            shown / total
  (Specify open: address field with Connect and favourite)
  table (full width, small rows)       | selected server: levelshot,
                                       | info, players, [*] [ FIGHT ]
  [BACK]                                                  refresh status

Double click / Enter / FIGHT connect. F5 refresh, Ctrl+F search.
Copies of one server (same name, mode, map) are one row with an "xN" badge;
the badge (or Right) opens the list of their pings: a copy makes it the row,
its star adds that copy to Favourites (be_browserGroup).
Data: beui_serverlist.c (engine-cached lists).
===========================================================================
*/

#include "../beui_local.h"
#include "../shared/be_loadscreen.h"

#define BSV_ROW_H        12.0f
#define BSV_SIDE_MIN_W   220.0f   /* the right part: as the demo card, 40% of the width */
#define BSV_SIDE_MAX_W   300.0f
#define BSV_GAP          8.0f
#define BSV_CTRL_H       16.0f
#define BSV_STATUS_DELAY 200      /* the keyboard stopped on a row: ask for its players */
#define BSV_STATUS_TIME  3000

/* long name of the selected server: stays, goes left to its end, stays, comes back */
#define BSV_NAME_HOLD    2000
#define BSV_NAME_SPEED   40.0f    /* units per second */
#define BSV_NAME_END     1000
#define BSV_NAME_BACK    300
typedef struct
{
	uikTableState_t table;
	char            search[64];
	char            selAddr[MAX_ADDRESSLENGTH_BEUI];

	char            dragAddr[MAX_ADDRESSLENGTH_BEUI];   /* favourite held by the grip */

	/* copies of one server: list of their pings opened by the badge of the row */
	char            popAddr[MAX_ADDRESSLENGTH_BEUI];    /* the row whose list is open, "" - none */
	uikId_t         popId;             /* focus of the open list */
	int             popRow;            /* its list row this frame, -1 - none */
	int             popKb;             /* copy chosen with the keyboard */
	qboolean        popKbShow;
	qboolean        popJust;           /* opened this frame: no input yet */
	qboolean        popWait;           /* the button that opened it is still down: no clicks yet */
	float           popMx;
	float           popMy;
	float           nameX;             /* Name column of this frame */
	float           nameW;

	qboolean        specifyOpen;
	char            specifyAddr[MAX_ADDRESSLENGTH_BEUI];

	/* selected server details */
	char            shotMap[32];
	qhandle_t       shot;
	qhandle_t       unknownMap;
	char            nameAddr[MAX_ADDRESSLENGTH_BEUI];   /* server whose name is shown, and since when */
	int             nameStart;
	char            statusAddr[MAX_ADDRESSLENGTH_BEUI];
	int             statusAt;          /* request after this time */
	int             statusDeadline;
	int             keyAt;             /* row chosen with the keyboard: request at this time, 0 - none */
	qboolean        statusDone;
	qboolean        statusFailed;
	qboolean        statusEmpty;   /* asked while the server had nobody (or had not answered yet) */
	beuiSrvStatus_t status;            /* players of the status answer */
} beuiServersScreen_t;

static beuiServersScreen_t bsv;

/* History last: without it (be_browserHistory 0) the first three are shown */
static const char* const bsv_sources[] = { "Internet", "LAN", "Favourites", "History" };

/* filters: 0 - all, else the chosen ones */
static const uikFlag_t bsv_gametypes[] =
{
	{ 0, "All modes", 0 },
	{ 1 << GT_FFA, "FFA", 0 },
	{ 1 << GT_TOURNAMENT, "1v1", 0 },
	{ 1 << GT_TEAM, "TDM", 0 },
	{ 1 << GT_CTF, "CTF", 0 },
	{ 1 << GT_CA, "CA", 0 },
};
static const uikFlagSet_t bsv_gametypeSet = { bsv_gametypes, ARRAY_LEN(bsv_gametypes), 0, 0, 0, 0, 0, 0 };

static const uikFlag_t bsv_mods[] =
{
	{ 0, "All mods", 0 },
	{ 1 << BEUI_MOD_BASEQ3, "baseq3", 0 },
	{ 1 << BEUI_MOD_OSP, "OSP", 0 },
	{ 1 << BEUI_MOD_CPMA, "CPMA", 0 },
	{ 1 << BEUI_MOD_OTHER, "Other", 0 },
};
static const uikFlagSet_t bsv_modSet = { bsv_mods, ARRAY_LEN(bsv_mods), 0, 0, 0, 0, 0, 0 };

#define BSV_FILTER_W 130.0f

static const uikColumn_t bsv_columns[] =
{
	{ "",        14.0f, UIK_COL_CENTER | UIK_COL_DESC_FIRST },
	{ "Name",     0.0f, 0 },
	{ "Map",     84.0f, 0 },
	{ "Mode",    36.0f, UIK_COL_CENTER },
	{ "Mod",     44.0f, 0 },
	{ "Players", 46.0f, UIK_COL_RIGHT | UIK_COL_DESC_FIRST },
	{ "Ping",    34.0f, UIK_COL_RIGHT },
	{ "",        14.0f, UIK_COL_CENTER | UIK_COL_NOSORT },   /* grip (Favourites) */
};

/* Favourites tab: same places, the first column is the order 1, 2, 3.. */
static const uikColumn_t bsv_columnsFav[] =
{
	{ "#",       14.0f, UIK_COL_CENTER },
	{ "Name",     0.0f, 0 },
	{ "Map",     84.0f, 0 },
	{ "Mode",    36.0f, UIK_COL_CENTER },
	{ "Mod",     44.0f, 0 },
	{ "Players", 46.0f, UIK_COL_RIGHT | UIK_COL_DESC_FIRST },
	{ "Ping",    34.0f, UIK_COL_RIGHT },
	{ "",        14.0f, UIK_COL_CENTER | UIK_COL_NOSORT },
};

/* table columns */
#define BSV_COL_FAV      0
#define BSV_COL_NAME     1
#define BSV_COL_MAP      2
#define BSV_COL_MODE     3
#define BSV_COL_MOD      4
#define BSV_COL_PLAYERS  5
#define BSV_COL_PING     6
#define BSV_COL_GRIP     7   /* drawn in Favourites with the order sort only */
#define BSV_FAV_FRAMED   3   /* first favourites shown as main menu cards */

/* column -> BEUI_SORT_* (be_browserSort keeps its old numbers) */
static const int bsv_colSort[] =
{
	BEUI_SORT_FAVOURITE, BEUI_SORT_NAME, BEUI_SORT_MAP, BEUI_SORT_GAMETYPE,
	BEUI_SORT_MOD, BEUI_SORT_PLAYERS, BEUI_SORT_PING
};

static int BSV_SortToCol(int key)
{
	int i;

	for (i = 0; i < (int)ARRAY_LEN(bsv_colSort); i++)
	{
		if (bsv_colSort[i] == key)
		{
			return i;
		}
	}
	return BSV_COL_PING;
}

/* --------------------------------------------------------------------- */
/* helpers                                                               */
/* --------------------------------------------------------------------- */

/* favourite: gold solid star; not (yet): outline, gold while hovered */
static const vec4_t bsv_starGold = { 1.0f, 0.78f, 0.22f, 1.0f };

static void BSV_Star(float cx, float cy, float size, qboolean solid, const vec4_t color)
{
	static qhandle_t star;
	static qhandle_t starSolid;

	if (!star)
	{
		star = trap_R_RegisterShaderNoMip("gfx/be_ui/star");
		starSolid = trap_R_RegisterShaderNoMip("gfx/be_ui/star_solid");
	}
	UIK_Image(solid ? starSolid : star, cx - size * 0.5f, cy - size * 0.5f, size, size, color);
}

static void BSV_Connect(const char* addr)
{
	if (addr && addr[0])
	{
		trap_Cmd_ExecuteText(EXEC_APPEND, va("connect %s\n", addr));
	}
}

/* --------------------------------------------------------------------- */
/* serverstatus of the selected server                                   */
/* --------------------------------------------------------------------- */

/*
Asked when a row is clicked or chosen with the keyboard (after a pause, not for
every row passed), and only when the server has players.
The engine's status slots start unused and trap_LAN_ServerStatus alone never
sends anything for them; the "serverstatus" command takes a slot and sends
getstatus (as the classic favourite server panel does), the trap then
returns the answer.
*/
static void BSV_StatusRequest(const beuiServer_t* s)
{
	Q_strncpyz(bsv.statusAddr, s->addr, sizeof(bsv.statusAddr));
	bsv.keyAt = 0;
	bsv.status.numPlayers = 0;
	bsv.status.teamMode = qfalse;
	bsv.statusFailed = qfalse;

	if (s->clients <= 0)
	{
		/* nobody there: nothing to ask; asked again once players show up */
		bsv.statusDone = qtrue;
		bsv.statusEmpty = qtrue;
		return;
	}
	bsv.statusEmpty = qfalse;
	bsv.statusDone = qfalse;
	bsv.statusAt = uis.realtime;
	bsv.statusDeadline = uis.realtime + BSV_STATUS_TIME;
	trap_Cmd_ExecuteText(EXEC_NOW, va("serverstatus %s\n", s->addr));
}

static void BSV_StatusFrame(void)
{
	/* full answer: infostring + players; static, too big for the QVM stack */
	static char status[BIG_INFO_STRING];

	if (!bsv.statusAddr[0] || bsv.statusDone || uis.realtime < bsv.statusAt)
	{
		return;
	}
	if (uis.realtime > bsv.statusDeadline)
	{
		/* the engine slot is reused by the next request */
		bsv.statusDone = qtrue;
		bsv.statusFailed = qtrue;
		return;
	}
	if (trap_LAN_ServerStatus(bsv.statusAddr, status, sizeof(status)))
	{
		BEUI_Status_Parse(&bsv.status, status);
		bsv.statusDone = qtrue;
	}
}

/* --------------------------------------------------------------------- */
/* table cells                                                           */
/* --------------------------------------------------------------------- */

/* table header follows the sort of the current tab */
static void BSV_SyncSort(void)
{
	int      gm, maxPing, sortKey;
	qboolean e, f, desc;

	BEUI_SL_GetFilters(&gm, &e, &f, &maxPing, &sortKey, &desc);
	bsv.table.sortColumn = BSV_SortToCol(sortKey);
	bsv.table.sortDesc = desc;
}

/* Favourites sorted by their order (ascending): rows can be dragged */
static qboolean BSV_OrderSort(void)
{
	return (BEUI_SL_Source() == BEUI_SRC_FAVOURITES && bsv.table.sortColumn == BSV_COL_FAV &&
	        !bsv.table.sortDesc) ? qtrue : qfalse;
}

/* --------------------------------------------------------------------- */
/* copies of one server                                                  */
/* --------------------------------------------------------------------- */

/*
A row with copies has a badge "v 3" at the right end of its Name cell. The
badge (or Right) opens the list of the copies under it: their pings, by ping,
32 in a column, 64 at most. A copy: it becomes the row (Connect goes there);
its star: that copy in Favourites. Esc or a click outside closes the list.
While it is open the rest of the screen takes no input.

Open is bsv.popAddr, not the keyboard focus: UIK_EndFrame drops the focus on
any click whose hot widget is not the focused one, the click that opened the
list too (it would close at once). The focus is only taken back every frame
so the table leaves the arrows alone; Esc: BSV_Key / BSV_DrawPopup.
*/

#define BSV_BADGE_H      10.0f
#define BSV_POP_ROW_H    12.0f
#define BSV_POP_COL_W    64.0f
#define BSV_POP_PER_COL  32
#define BSV_POP_MAX      64
#define BSV_POP_STAR     13.0f    /* star zone at the right end of a copy */

static qboolean BSV_MouseIn(const uikRect_t* r)
{
	return (UIK_MouseX() >= r->x && UIK_MouseX() < r->x + r->w &&
	        UIK_MouseY() >= r->y && UIK_MouseY() < r->y + r->h) ? qtrue : qfalse;
}

/* badge of a row with n copies; rowY: top of the row */
static void BSV_BadgeRect(int n, float rowY, uikRect_t* b)
{
	float digits = UIK_TextWidth(va("%d", n), UIK_TEXT_SMALL);
	float two = UIK_TextWidth("88", UIK_TEXT_SMALL);   /* arrow + two digits: the same width for 4 and 14 */

	b->w = 11.0f + (digits > two ? digits : two) + 5.0f;
	b->h = BSV_BADGE_H;
	b->x = bsv.nameX + bsv.nameW - 3.0f - b->w;
	b->y = rowY + (BSV_ROW_H - BSV_BADGE_H) * 0.5f;
}

static void BSV_DrawBadge(const uikRect_t* cell, int n, qboolean open)
{
	uikRect_t    b;
	qboolean     hot;
	vec4_t       bg;
	const float* fg;

	BSV_BadgeRect(n, cell->y, &b);
	hot = (!bsv.popAddr[0] && BSV_MouseIn(&b)) ? qtrue : qfalse;
	fg = (open || hot) ? uik_theme.text : uik_theme.textDim;
	if (open)
	{
		Vector4Copy(uik_theme.accent, bg);
		bg[3] = 0.35f;
	}
	else
	{
		Vector4Copy(hot ? uik_theme.buttonHotBg : uik_theme.fieldBg, bg);
	}
	UIK_RoundRect(UIK_RR_ROW, b.x, b.y, b.w, b.h, bg, (open || hot) ? uik_theme.accent : NULL);
	UIK_Icon(open ? UIK_ICON_CHEVRON_UP : UIK_ICON_CHEVRON_DOWN, b.x + 2.0f, b.y + 1.0f, 8.0f, 8.0f, fg);
	/* the number centered in its slot */
	UIK_Text(b.x + 11.0f + (b.w - 16.0f) * 0.5f, cell->y + cell->h * 0.5f, va("%d", n), UIK_TEXT_SMALL, fg,
	         UIK_ALIGN_CENTER | UIK_VCENTER);
}

static void BSV_PopupClose(void)
{
	if (bsv.popAddr[0] && UIK_HasFocus(bsv.popId))
	{
		UIK_SetFocus(0);
	}
	bsv.popAddr[0] = 0;
	bsv.popRow = -1;
}

/* the list of the copies of list row `row` */
static void BSV_PopupOpen(int row)
{
	const beuiServer_t* s = BEUI_SL_Get(row);

	if (!s || BEUI_SL_GroupSize(row) < 2)
	{
		return;
	}
	Q_strncpyz(bsv.popAddr, s->addr, sizeof(bsv.popAddr));
	bsv.popId = UIK_Id("copies");
	UIK_SetFocus(bsv.popId);   /* the table leaves the keys alone (taken back every frame) */
	bsv.popRow = row;
	bsv.popKb = -1;
	bsv.popKbShow = qfalse;
	bsv.popJust = qtrue;
	bsv.popWait = qtrue;
	bsv.popMx = UIK_MouseX();
	bsv.popMy = UIK_MouseY();
	trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
}

/* row of the open list; closes it when the server is gone or its row left
   the view. table: the table rect */
static void BSV_PopupSync(const uikRect_t* table)
{
	float rowY;
	int   row;

	bsv.popRow = -1;
	if (!bsv.popAddr[0])
	{
		return;
	}
	row = BEUI_SL_Find(bsv.popAddr);
	if (row < 0 || BEUI_SL_GroupSize(row) < 2)
	{
		BSV_PopupClose();
		return;
	}
	rowY = table->y + UIK_TABLE_HEADER_H + row * BSV_ROW_H - bsv.table.scroll;
	if (rowY < table->y + UIK_TABLE_HEADER_H - 1.0f || rowY + BSV_ROW_H > table->y + table->h + 1.0f)
	{
		BSV_PopupClose();
		return;
	}
	bsv.popRow = row;
}

static void BSV_Pick(int row, const char* addr)
{
	char a[MAX_ADDRESSLENGTH_BEUI];

	Q_strncpyz(a, addr, sizeof(a));
	BEUI_SL_PickInGroup(row, a);
	Q_strncpyz(bsv.selAddr, a, sizeof(bsv.selAddr));
	bsv.keyAt = uis.realtime + BSV_STATUS_DELAY;   /* players of that copy */
}

/* drawn last, over everything; table: the table rect */
static void BSV_DrawPopup(const uikRect_t* table)
{
	static vec4_t shade = { 0.0f, 0.0f, 0.0f, 0.92f };
	const int     row = bsv.popRow;
	const beuiServer_t* head = BEUI_SL_Get(row);
	int           total = BEUI_SL_GroupSize(row);
	int           n = total < BSV_POP_MAX ? total : BSV_POP_MAX;
	int           rows = n < BSV_POP_PER_COL ? n : BSV_POP_PER_COL;
	int           cols = (n + BSV_POP_PER_COL - 1) / BSV_POP_PER_COL;
	float         rowY = table->y + UIK_TABLE_HEADER_H + row * BSV_ROW_H - bsv.table.scroll;
	qboolean      input;
	int           at = 0;
	int           hit = -1;
	qboolean      hitStar = qfalse;
	int           k;
	uikRect_t     b;
	uikRect_t     list;

	/* no clicks until the button that opened the list is up (its press may be seen again) */
	if (bsv.popWait && !UIK_MouseDown(0) && !UIK_MouseDown(1) && !bsv.popJust)
	{
		bsv.popWait = qfalse;
	}
	input = (!bsv.popJust && !bsv.popWait) ? qtrue : qfalse;
	bsv.popJust = qfalse;
	if (!head || n < 2)
	{
		BSV_PopupClose();
		return;
	}
	for (k = 0; k < n; k++)
	{
		if (!Q_stricmp(BEUI_SL_GroupMember(row, k)->addr, head->addr))
		{
			at = k;
		}
	}

	/* under the badge, right edges lined up; above the row when there is no room below */
	BSV_BadgeRect(total, rowY, &b);
	list.w = cols * BSV_POP_COL_W + 4.0f;
	list.h = rows * BSV_POP_ROW_H + 4.0f;
	list.x = b.x + b.w - list.w;
	if (list.x < 4.0f)
	{
		list.x = 4.0f;
	}
	list.y = rowY + BSV_ROW_H;
	if (list.y + list.h > 476.0f)
	{
		list.y = rowY - list.h;
		if (list.y < 4.0f)
		{
			list.y = 4.0f;
		}
	}

	/* keyboard: starts on the copy of the row; the mouse moving takes over */
	if (bsv.popKb < 0 || bsv.popKb >= n)
	{
		bsv.popKb = at;
	}
	if (UIK_MouseX() != bsv.popMx || UIK_MouseY() != bsv.popMy)
	{
		bsv.popKbShow = qfalse;
		bsv.popMx = UIK_MouseX();
		bsv.popMy = UIK_MouseY();
	}
	if (UIK_KeyPressed(K_ESCAPE))
	{
		BSV_PopupClose();
		return;
	}
	if (input)
	{
		int kb = bsv.popKb;

		if (UIK_KeyPressed(K_DOWNARROW) || UIK_KeyPressed(K_KP_DOWNARROW)) kb++;
		if (UIK_KeyPressed(K_UPARROW) || UIK_KeyPressed(K_KP_UPARROW)) kb--;
		if ((UIK_KeyPressed(K_RIGHTARROW) || UIK_KeyPressed(K_KP_RIGHTARROW)) && kb + BSV_POP_PER_COL < n) kb += BSV_POP_PER_COL;
		if ((UIK_KeyPressed(K_LEFTARROW) || UIK_KeyPressed(K_KP_LEFTARROW)) && kb >= BSV_POP_PER_COL) kb -= BSV_POP_PER_COL;
		if (UIK_KeyPressed(K_HOME) || UIK_KeyPressed(K_KP_HOME)) kb = 0;
		if (UIK_KeyPressed(K_END) || UIK_KeyPressed(K_KP_END)) kb = n - 1;
		if (kb < 0) kb = 0;
		if (kb > n - 1) kb = n - 1;
		if (kb != bsv.popKb)
		{
			bsv.popKb = kb;
			bsv.popKbShow = qtrue;
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		}
		if (UIK_KeyPressed(K_ENTER) || UIK_KeyPressed(K_KP_ENTER))
		{
			BSV_Pick(row, BEUI_SL_GroupMember(row, bsv.popKb)->addr);
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
			BSV_PopupClose();
			return;
		}
	}

	UIK_SetInputBlocked(qfalse);   /* tooltips */
	UIK_RoundRect(UIK_RR_LIST, list.x - 1.0f, list.y - 1.0f, list.w + 2.0f, list.h + 2.0f, shade, uik_theme.panelBorder);
	for (k = 0; k < n; k++)
	{
		const beuiServer_t* s = BEUI_SL_GroupMember(row, k);
		uikRect_t it;
		qboolean  over;
		qboolean  starHot;
		float     cy;
		vec4_t    pc;

		it.x = list.x + 2.0f + (k / BSV_POP_PER_COL) * BSV_POP_COL_W;
		it.y = list.y + 2.0f + (k % BSV_POP_PER_COL) * BSV_POP_ROW_H;
		it.w = BSV_POP_COL_W;
		it.h = BSV_POP_ROW_H;
		cy = it.y + it.h * 0.5f;

		over = BSV_MouseIn(&it);
		starHot = (over && UIK_MouseX() >= it.x + it.w - BSV_POP_STAR) ? qtrue : qfalse;
		if (over)
		{
			hit = k;
			hitStar = starHot;
			if (!bsv.popKbShow)
			{
				bsv.popKb = k;
			}
		}
		if (bsv.popKbShow)
		{
			over = (k == bsv.popKb) ? qtrue : qfalse;
		}

		if (k == at)
		{
			UIK_SelectRow(it.x, it.y, it.w, it.h);
		}
		if (over)
		{
			UIK_RoundRect(UIK_RR_DDROW, it.x, it.y, it.w, it.h, uik_theme.rowHover, NULL);
		}

		BEUI_PingColor(s->ping, pc);
		UIK_RoundRect(UIK_RR_KNOB, it.x + 6.0f, cy - 2.0f, 4.0f, 4.0f, pc, NULL);
		UIK_Text(it.x + 14.0f, cy, s->ping > 0 ? va("%d ms", s->ping) : "---", UIK_TEXT_SMALL,
		         (k == at || over) ? uik_theme.text : pc, UIK_VCENTER);

		/* favourite: always; else an outline star while the copy is under the mouse */
		if (s->favourite)
		{
			BSV_Star(it.x + it.w - 7.0f, cy, 9.0f, qtrue, bsv_starGold);
		}
		else if (over)
		{
			BSV_Star(it.x + it.w - 7.0f, cy, 9.0f, qfalse, starHot ? bsv_starGold : uik_theme.textDim);
		}
		if (BSV_MouseIn(&it))
		{
			UIK_TooltipArea(&it, starHot
			                ? (s->favourite ? "Remove this copy from Favourites." : "Add this copy to Favourites.")
			                : s->addr);
		}
	}
	UIK_SetInputBlocked(qtrue);

	if (!input || !(UIK_MousePressed(0) || UIK_MousePressed(1)))
	{
		return;
	}
	if (hit >= 0 && UIK_MousePressed(0))
	{
		const beuiServer_t* s = BEUI_SL_GroupMember(row, hit);

		trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		if (hitStar)
		{
			BEUI_SL_ToggleFavourite(s->addr);   /* the list stays */
			return;
		}
		BSV_Pick(row, s->addr);
	}
	else if (BSV_MouseIn(&list))
	{
		return;   /* the frame of the list */
	}
	BSV_PopupClose();
}

static void BSV_Cell(int row, int col, const uikRect_t* cell, qboolean selected, void* user)
{
	const beuiServer_t* s = BEUI_SL_Get(row);
	char   text[32];
	vec4_t c;
	qboolean dim;
	int    copies;

	(void)user;
	if (col == BSV_COL_NAME)
	{
		bsv.nameX = cell->x;
		bsv.nameW = cell->w;
	}
	if (!s)
	{
		return;
	}
	copies = BEUI_SL_GroupSize(row);

	dim = (s->clients == 0 || s->ping <= 0) ? qtrue : qfalse;
	Vector4Copy(dim && !selected ? uik_theme.textDim : uik_theme.text, c);

	switch (col)
	{
		case BSV_COL_FAV:
			if (BEUI_SL_Source() == BEUI_SRC_FAVOURITES)
			{
				/* order in server1..; the first ones are the main menu cards */
				int fi = BEUI_SL_FavouriteIndex(s->addr);

				if (fi >= 0)
				{
					UIK_TableCellText(cell, va("%d", fi + 1),
					                  fi < BSV_FAV_FRAMED ? uik_theme.accent : uik_theme.textDim, UIK_COL_CENTER);
				}
			}
			else if (BEUI_SL_Source() == BEUI_SRC_HISTORY)
			{
				/* place in beconfigs/history.txt, 1 the oldest; the newest one in the accent color */
				int hi = BEUI_SL_HistoryIndex(s->addr);

				if (hi >= 0)
				{
					UIK_TableCellText(cell, va("%d", hi + 1),
					                  hi == BEUI_SL_NumHistory() - 1 ? uik_theme.accent : uik_theme.textDim, UIK_COL_CENTER);
				}
			}
			else if (s->favourite)
			{
				BSV_Star(cell->x + cell->w * 0.5f, cell->y + cell->h * 0.5f, 10.0f, qtrue, bsv_starGold);
			}
			else if (copies > 1 && BEUI_SL_GroupHasFavourite(row))
			{
				/* another copy of this server is a favourite */
				BSV_Star(cell->x + cell->w * 0.5f, cell->y + cell->h * 0.5f, 10.0f, qfalse, bsv_starGold);
			}
			else if (selected)
			{
				/* hint: the star column is clickable */
				BSV_Star(cell->x + cell->w * 0.5f, cell->y + cell->h * 0.5f, 10.0f, qfalse, uik_theme.textDim);
			}
			break;

		case BSV_COL_NAME:
			if (copies > 1)
			{
				uikRect_t nc = *cell;
				uikRect_t b;

				BSV_DrawBadge(cell, copies, row == bsv.popRow);
				BSV_BadgeRect(copies, cell->y, &b);
				nc.w = b.x - 2.0f - nc.x;
				UIK_PushClip(nc.x, nc.y, nc.w, nc.h);
				UIK_TableCellText(&nc, dim && !selected ? s->nameClean : s->name, c, UIK_COL_MATCH);
				UIK_PopClip();
				break;
			}
			UIK_TableCellText(cell, dim && !selected ? s->nameClean : s->name, c, UIK_COL_MATCH);
			break;

		case BSV_COL_MOD:
			UIK_TableCellText(cell, s->game, selected ? uik_theme.text : uik_theme.textDim, UIK_COL_MATCH);
			break;

		case BSV_COL_MAP:
			UIK_TableCellText(cell, s->map, c, UIK_COL_MATCH);
			break;

		case BSV_COL_MODE:
			UIK_TableCellText(cell, BEUI_GametypeName(s->gametype), c, UIK_COL_CENTER);
			break;

		case BSV_COL_PLAYERS:
			Com_sprintf(text, sizeof(text), "%d/%d", s->clients, s->maxClients);
			UIK_TableCellText(cell, text, c, UIK_COL_RIGHT);
			break;

		case BSV_COL_PING:
			BEUI_PingColor(s->ping, c);
			UIK_TableCellText(cell, s->ping > 0 ? va("%d", s->ping) : "---", c, UIK_COL_RIGHT);
			break;

		case BSV_COL_GRIP:
		if (BSV_OrderSort())
		{
			/* three bars: grab and drag to reorder */
			qboolean held = (bsv.dragAddr[0] && !Q_stricmp(bsv.dragAddr, s->addr)) ? qtrue : qfalse;
			qboolean over = (UIK_MouseX() >= cell->x && UIK_MouseX() < cell->x + cell->w &&
			                 UIK_MouseY() >= cell->y && UIK_MouseY() < cell->y + cell->h) ? qtrue : qfalse;
			const float* gc = (held || over) ? uik_theme.highlight : uik_theme.textDim;
			float gx = cell->x + cell->w * 0.5f - 4.0f;
			float gy = cell->y + cell->h * 0.5f;

			UIK_FillRect(gx, gy - 3.0f, 8.0f, 1.0f, gc);
			UIK_FillRect(gx, gy - 0.5f, 8.0f, 1.0f, gc);
			UIK_FillRect(gx, gy + 2.0f, 8.0f, 1.0f, gc);
			break;
		}
	}
}

/* Favourites tab: frame around the first favourites (the main menu cards),
   grip drag to reorder them; r is the table rect */
/* History: the Clear button asked "sure?" */
static void BSV_ClearHistoryAnswer(qboolean yes)
{
	if (yes)
	{
		BEUI_SL_ClearHistory();
		bsv.table.selected = 0;
		bsv.table.scroll = bsv.table.target = 0.0f;
		bsv.selAddr[0] = 0;
	}
}

static void BSV_FavDrag(const uikRect_t* r)
{
	uikRect_t body;
	int       rows = BEUI_SL_NumShown();
	int       framed = 0;
	int       i;

	body.x = r->x;
	body.y = r->y + UIK_TABLE_HEADER_H;
	body.w = r->w - UIK_SCROLLBAR_SPACE;
	body.h = r->h - UIK_TABLE_HEADER_H;

	if (!BSV_OrderSort())
	{
		bsv.dragAddr[0] = 0;
		return;
	}

	UIK_PushClip(body.x, body.y, body.w, body.h);

	/* the top rows are favourites #1..#3 (the tab is in server1.. order) */
	for (i = 0; i < rows && i < BSV_FAV_FRAMED; i++)
	{
		const beuiServer_t* s = BEUI_SL_Get(i);

		if (!s || BEUI_SL_FavouriteIndex(s->addr) >= BSV_FAV_FRAMED)
		{
			break;
		}
		framed++;
	}
	if (framed > 0)
	{
		vec4_t fc;

		Vector4Copy(uik_theme.accent, fc);
		fc[3] *= 0.5f;
		UIK_DrawFrame(body.x, body.y - bsv.table.scroll, body.w, framed * BSV_ROW_H, 0.5f, fc);
	}

	/* grab */
	if (bsv.table.clickedCol == BSV_COL_GRIP && bsv.table.clickedRow >= 0)
	{
		const beuiServer_t* s = BEUI_SL_Get(bsv.table.clickedRow);

		if (s)
		{
			Q_strncpyz(bsv.dragAddr, s->addr, sizeof(bsv.dragAddr));
		}
	}

	if (bsv.dragAddr[0])
	{
		float my = UIK_MouseY();
		float pos = (my - body.y + bsv.table.scroll) / BSV_ROW_H;
		int   slot = (int)(pos + 0.5f);   /* drop before row `slot` */
		qboolean inside = (UIK_MouseX() >= r->x && UIK_MouseX() < r->x + r->w &&
		                   my >= r->y && my < r->y + r->h + BSV_ROW_H) ? qtrue : qfalse;

		if (slot < 0) slot = 0;
		if (slot > rows) slot = rows;

		/* near the edges: scroll */
		if (my < body.y + BSV_ROW_H)
		{
			bsv.table.target -= BSV_ROW_H * 0.5f;
		}
		else if (my > body.y + body.h - BSV_ROW_H)
		{
			bsv.table.target += BSV_ROW_H * 0.5f;
		}

		if (UIK_KeyPressed(K_ESCAPE))
		{
			bsv.dragAddr[0] = 0;
		}
		else if (UIK_MouseDown(0))
		{
			UIK_FillRect(body.x, body.y + slot * BSV_ROW_H - bsv.table.scroll - 0.25f, body.w, 0.5f, uik_theme.accent);
		}
		else
		{
			/* released: move before row `slot` (or after the last one) */
			if (inside && rows > 0)
			{
				const beuiServer_t* t = BEUI_SL_Get(slot < rows ? slot : rows - 1);

				if (t && Q_stricmp(t->addr, bsv.dragAddr))
				{
					BEUI_SL_MoveFavourite(bsv.dragAddr, t->addr, slot >= rows ? qtrue : qfalse);
					trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
				}
			}
			Q_strncpyz(bsv.selAddr, bsv.dragAddr, sizeof(bsv.selAddr));
			bsv.dragAddr[0] = 0;
		}
	}
	UIK_PopClip();
}

/*
Team colors as the game shows them (cg_redTeamColor / cg_blueTeamColor), see
BE_TeamColorsFrom (the same in cgame). Spectators: gray.
*/
void BEUI_TeamBase(int team, vec3_t out)
{
	vec4_t c;
	char   dummy[64];

	if (BEUI_ColorGet(team == BEUI_TEAM_RED ? "cg_redTeamColor" : "cg_blueTeamColor", c, dummy, sizeof(dummy)))
	{
		VectorCopy(c, out);
	}
	else if (team == BEUI_TEAM_RED)
	{
		VectorSet(out, 1.0f, 0.0f, 0.0f);
	}
	else
	{
		VectorSet(out, 0.0f, 0.0f, 1.0f);
	}
}

void BEUI_TeamColors(int team, vec4_t text, vec4_t bg)
{
	vec3_t base;

	if (team == BEUI_TEAM_NONE)
	{
		Vector4Set(text, 0.75f, 0.75f, 0.75f, 1.0f);
		Vector4Set(bg, 0.5f, 0.5f, 0.5f, 0.22f);
		return;
	}
	BEUI_TeamBase(team, base);
	BE_TeamColorsFrom(base, 0.32f, text, bg);
}

/* "RED ........ score" over a team column (demo card, server browser) */
void BEUI_TeamHeader(int team, int score, float x, float y, float w)
{
	vec4_t fg, bg;

	BEUI_TeamColors(team, fg, bg);
	UIK_RoundRect(UIK_RR_ROW, x, y, w, BEUI_TEAM_HEAD_H, bg, NULL);
	UIK_Text(x + 5.0f, y + BEUI_TEAM_HEAD_H * 0.5f, team == BEUI_TEAM_RED ? "RED" : "BLUE", UIK_TEXT_SMALL, fg, UIK_VCENTER);
	if (score >= 0)
	{
		UIK_Text(x + w - 5.0f, y + BEUI_TEAM_HEAD_H * 0.5f, va("%d", score), UIK_TEXT_NORMAL, fg, UIK_ALIGN_RIGHT | UIK_VCENTER);
	}
}

/* alpha of the rows drawn by BEUI_TeamRow (rows appearing one by one), 1 normally */
static float beui_teamRowAlpha = 1.0f;

void BEUI_TeamRowAlpha(float alpha)
{
	beui_teamRowAlpha = alpha;
}

static const float* BEUI_RowColor(const float* c, vec4_t out)
{
	if (beui_teamRowAlpha >= 1.0f)
	{
		return c;
	}
	Vector4Copy(c, out);
	out[3] *= beui_teamRowAlpha;
	return out;
}

/* icon 0: no place for it; extra (ping) goes after the score, at the right edge; may be NULL */
void BEUI_TeamRow(float x, float y, float w, qhandle_t icon, const char* name, const char* score, qboolean scored,
                  const char* extra, const float* extraColor, qboolean own)
{
	const float h  = BEUI_TEAM_ROW_H;
	const float sw = UIK_TextWidth(score, UIK_TEXT_SMALL);
	const float nx = icon ? x + 13.0f : x + 4.0f;
	float       ew = 0.0f;
	vec4_t      ce, cn, cs;

	if (own)
	{
		UIK_SelectRow(x, y, w, h);
	}
	if (icon)
	{
		UIK_Image(icon, x + 1.0f, y + 1.0f, 9.0f, 9.0f, NULL);
	}
	if (extra && extra[0])
	{
		ew = UIK_TextWidth("999", UIK_TEXT_SMALL) + 6.0f;   /* 3 digits: the score does not move with the ping */
		UIK_Text(x + w - 2.0f, y + h * 0.5f, extra, UIK_TEXT_SMALL,
		         BEUI_RowColor(extraColor ? extraColor : uik_theme.textDim, ce), UIK_ALIGN_RIGHT | UIK_VCENTER);
	}
	UIK_PushClip(nx, y, x + w - 4.0f - sw - ew - nx, h);
	UIK_Text(nx, y + h * 0.5f, name, UIK_TEXT_SMALL, BEUI_RowColor(uik_theme.text, cn), UIK_VCENTER);
	UIK_PopClip();
	UIK_Text(x + w - 2.0f - ew, y + h * 0.5f, score, UIK_TEXT_SMALL,
	         BEUI_RowColor(scored ? uik_theme.value : uik_theme.textDim, cs), UIK_ALIGN_RIGHT | UIK_VCENTER);
}

/* --------------------------------------------------------------------- */
/* card: picture and three lines, three tiles (demo card, server card)   */
/* --------------------------------------------------------------------- */

/* title NULL: the caller draws it at BEUI_CardTitlePos; returns the y under the head */
float BEUI_CardHead(qhandle_t shot, const char* title, const char* line2, const char* line3, const char* line4,
                    float x, float y, float w)
{
	const float tx = x + BEUI_CARD_SHOT_W + 7.0f;
	const float tw = x + w - tx;

	UIK_FillRect(x, y, BEUI_CARD_SHOT_W, BEUI_CARD_SHOT_H, uik_theme.fieldBg);
	UIK_Image(shot, x, y, BEUI_CARD_SHOT_W, BEUI_CARD_SHOT_H, NULL);
	UIK_DrawFrame(x, y, BEUI_CARD_SHOT_W, BEUI_CARD_SHOT_H, 1.0f, uik_theme.panelBorder);
	if (title)
	{
		UIK_PushClip(tx, y, tw, 20.0f);
		UIK_Text(tx, y + 8.0f, title, UIK_TEXT_LARGE, uik_theme.title, UIK_SHADOW | UIK_VCENTER);
		UIK_PopClip();
	}
	UIK_PushClip(tx, y + 18.0f, tw, 42.0f);
	if (line2)
	{
		UIK_Text(tx, y + 25.0f, line2, UIK_TEXT_SMALL, uik_theme.value, UIK_VCENTER);
	}
	if (line3)
	{
		UIK_Text(tx, y + 37.0f, line3, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	}
	if (line4)
	{
		UIK_Text(tx, y + 49.0f, line4, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	}
	UIK_PopClip();
	return y + BEUI_CARD_SHOT_H + 6.0f;
}

void BEUI_CardTitlePos(float x, float y, float w, float* tx, float* ty, float* tw)
{
	*tx = x + BEUI_CARD_SHOT_W + 7.0f;
	*ty = y + 8.0f;
	*tw = x + w - *tx;
}

/* tiles side by side: small label over the value; returns the y under them */
float BEUI_CardTiles(const beuiCardTile_t* tiles, int n, float x, float y, float w)
{
	const float gap = 4.0f;
	const float tw  = (w - gap * (n - 1)) / n;
	int         i;

	for (i = 0; i < n; i++)
	{
		const float tx = x + i * (tw + gap);

		UIK_RoundRect(UIK_RR_ROW, tx, y, tw, BEUI_CARD_TILE_H, uik_theme.fieldBg, NULL);
		UIK_PushClip(tx + 2.0f, y, tw - 4.0f, BEUI_CARD_TILE_H);
		UIK_Text(tx + 6.0f, y + 7.0f, tiles[i].label, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
		UIK_Text(tx + 6.0f, y + 18.0f, tiles[i].value, UIK_TEXT_NORMAL,
		         tiles[i].color ? tiles[i].color : uik_theme.value, UIK_VCENTER);
		UIK_PopClip();
	}
	return y + BEUI_CARD_TILE_H + 6.0f;
}

/* --------------------------------------------------------------------- */
/* side panel                                                            */
/* --------------------------------------------------------------------- */

/* name in the width w, see BSV_NAME_* */
static void BSV_DrawName(float x, float cy, float w, const beuiServer_t* s)
{
	char  text[sizeof(s->name)];
	float extra;
	float shift = 0.0f;
	int   len;
	int   move;
	int   t;

	if (Q_stricmp(bsv.nameAddr, s->addr))
	{
		Q_strncpyz(bsv.nameAddr, s->addr, sizeof(bsv.nameAddr));
		bsv.nameStart = uis.realtime;
	}
	/* spaces at the end are not worth scrolling to */
	Q_strncpyz(text, s->name, sizeof(text));
	for (len = strlen(text); len > 0 && text[len - 1] == ' '; len--)
	{
		text[len - 1] = 0;
	}
	/* the shadow and the last letter go a little over the width */
	extra = UIK_TextWidthDrawn(text, UIK_TEXT_NORMAL) + 2.0f - w;
	if (extra > 0.0f)
	{
		move = (int)(extra / BSV_NAME_SPEED * 1000.0f) + 1;
		t = (uis.realtime - bsv.nameStart) % (BSV_NAME_HOLD + move + BSV_NAME_END + BSV_NAME_BACK);
		if (t < BSV_NAME_HOLD)
		{
			shift = 0.0f;
		}
		else if ((t -= BSV_NAME_HOLD) < move)
		{
			shift = extra * t / move;
		}
		else if ((t -= move) < BSV_NAME_END)
		{
			shift = extra;
		}
		else
		{
			t -= BSV_NAME_END;
			shift = extra * (BSV_NAME_BACK - t) / BSV_NAME_BACK;
		}
	}
	UIK_PushClip(x, cy - 8.0f, w, 16.0f);
	UIK_Text(x - shift, cy, text, UIK_TEXT_NORMAL, colorWhite, UIK_VCENTER | UIK_SHADOW);
	UIK_PopClip();
}

static void BSV_DrawSide(float x, float y, float w, float h)
{
	const beuiServer_t* s;
	uikRect_t r;
	float     cy;

	UIK_RoundRect(UIK_RR_PANEL, x, y, w, h, uik_theme.panelBg, NULL);

	s = BEUI_SL_Get(bsv.table.selected);
	if (!s)
	{
		UIK_Text(x + w * 0.5f, y + 60.0f, "Select a server", UIK_TEXT_NORMAL, uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
		return;
	}

	/* head: map picture, name, map, mode / mod / address */
	if (Q_stricmp(bsv.shotMap, s->map))
	{
		Q_strncpyz(bsv.shotMap, s->map, sizeof(bsv.shotMap));
		bsv.shot = trap_R_RegisterShaderNoMip(va("levelshots/%s", s->map));
	}
	{
		const float    cx = x + 8.0f;
		const float    cw = w - 16.0f;
		const qboolean known = (bsv.statusDone && !bsv.statusFailed && !Q_stricmp(bsv.statusAddr, s->addr)) ? qtrue : qfalse;
		char           line3[64];
		char           line4[96];
		char           players[16];
		char           ping[16];
		char           limit[24];
		vec4_t         pingColor;
		beuiCardTile_t tiles[3];
		float          tx, ty, tw;

		/* map; mode and mod; address */
		Com_sprintf(line3, sizeof(line3), "%s  %s", BEUI_GametypeName(s->gametype), s->game);
		Com_sprintf(line4, sizeof(line4), "%s%s", s->addr, s->needPass ? "  password" : "");
		cy = BEUI_CardHead(bsv.shot ? bsv.shot : bsv.unknownMap, NULL, s->map, line3, line4, cx, y + 8.0f, cw);
		BEUI_CardTitlePos(cx, y + 8.0f, cw, &tx, &ty, &tw);
		BSV_DrawName(tx, ty, tw, s);

		/* players, ping, limit (the limit comes with the players) */
		Com_sprintf(players, sizeof(players), "%d / %d", s->clients, s->maxClients);
		if (s->ping > 0)
		{
			Com_sprintf(ping, sizeof(ping), "%d ms", s->ping);
		}
		else
		{
			Q_strncpyz(ping, "---", sizeof(ping));
		}
		BEUI_PingColor(s->ping, pingColor);
		if (!known)
		{
			Q_strncpyz(limit, "-", sizeof(limit));
		}
		else
		{
			BEUI_Status_Limit(&bsv.status, s->gametype, limit, sizeof(limit));
		}
		tiles[0].label = "players";
		tiles[0].value = players;
		tiles[0].color = NULL;
		tiles[1].label = "ping";
		tiles[1].value = ping;
		tiles[1].color = s->ping > 0 ? pingColor : uik_theme.textDim;
		tiles[2].label = "limit";
		tiles[2].value = limit;
		tiles[2].color = NULL;
		cy = BEUI_CardTiles(tiles, 3, cx, cy, cw);
	}

	/* players: as the team columns of the demo card */
	{
		const float px = x + 8.0f;
		const float pw = w - 16.0f;
		const float bottom = y + h - 28.0f - 11.0f;   /* above the buttons, room for "+N more" */
		const char* msg = NULL;

		if (Q_stricmp(bsv.statusAddr, s->addr))
		{
			/* not asked for this server (yet) */
			msg = s->clients <= 0 ? "empty" : (bsv.keyAt ? "..." : "click the server to see players");
		}
		else if (!bsv.statusDone)
		{
			msg = "...";
		}
		else if (bsv.statusFailed)
		{
			msg = "no answer";
		}
		else if (!bsv.status.numPlayers)
		{
			msg = "empty";
		}

		if (msg)
		{
			UIK_Text(px, cy + 5.0f, msg, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
		}
		else
		{
			BEUI_Status_DrawPlayers(&bsv.status, px, cy, pw, bottom, 0.0f);
		}
	}

	/* favourite + FIGHT: at the bottom of the panel, on the line of BACK */
	r.x = x + 4.0f;
	r.y = y + h - 24.0f;
	r.w = 24.0f;
	r.h = 20.0f;
	{
		uikId_t starId = UIK_Id("sidefav");
		qboolean clicked = UIK_ClickNav(starId, &r);
		qboolean hot = UIK_IsHotNav(starId);

		UIK_RoundRect(UIK_RR_BUTTON, r.x, r.y, r.w, r.h, UIK_FADE(hot, uik_theme.buttonBg, uik_theme.buttonHotBg),
		              UIK_HOT(hot, uik_theme.accent));
		BSV_Star(r.x + r.w * 0.5f, r.y + r.h * 0.5f, 16.0f, s->favourite,
		         (s->favourite || hot) ? bsv_starGold : uik_theme.textDim);
		UIK_TooltipArea(&r, s->favourite
		                ? "Favourite server. Click to remove it from Favourites."
		                : "Add this server to Favourites (the Favourites tab, also seen by the classic menu).");
		if (clicked)
		{
			BEUI_SL_ToggleFavourite(s->addr);
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		}
	}
	r.x += r.w + 4.0f;
	r.w = x + w - 4.0f - r.x;
	if (UIK_Button("FIGHT", &r, UIK_TEXT_LARGE))
	{
		BSV_Connect(s->addr);
	}
}

/* --------------------------------------------------------------------- */
/* screen                                                                */
/* --------------------------------------------------------------------- */

static void BSV_Init(void)
{
	memset(&bsv, 0, sizeof(bsv));
	bsv.unknownMap = trap_R_RegisterShaderNoMip("menu/art/unknownmap");
	bsv.table.selected = 0;
	bsv.popRow = -1;
	BEUI_SL_Open();
	BSV_SyncSort();
}

/* standard value of a filter cvar (ui_cvar.h) */
static int BSV_FilterDefault(const char* cvar, int fallback)
{
	const char* def = BEUI_CvarDefault(cvar);

	return def ? atoi(def) : fallback;
}

static void BSV_DrawFilters(float x0, float x1, float y)
{
	const int defGm = BSV_FilterDefault("be_browserGametypes", 0);
	const int defMods = BSV_FilterDefault("be_browserMods", 0);
	const int defEmpty = BSV_FilterDefault("be_browserEmpty", 1);
	const int defFull = BSV_FilterDefault("be_browserFull", 1);
	const int defPing = BSV_FilterDefault("be_browserMaxPing", 800);
	int      mods;
	qboolean changed;
	const char* count;
	float    countW;
	int      gm;
	int      maxPing;
	int      sortKey;
	int      delta;
	qboolean showEmpty;
	qboolean showFull;
	qboolean sortDesc;
	float    x;
	float    w;
	uikRect_t r;

	BEUI_SL_GetFilters(&gm, &showEmpty, &showFull, &maxPing, &sortKey, &sortDesc);

	/* the lists write the cvars */
	x = x0;
	UIK_InlineCvarFilter("be_browserGametypes", &bsv_gametypeSet, x, y, BSV_FILTER_W);
	gm = (int)trap_Cvar_VariableValue("be_browserGametypes");
	x += BSV_FILTER_W + 10.0f;
	UIK_InlineCvarFilter("be_browserMods", &bsv_modSet, x, y, BSV_FILTER_W);
	mods = (int)trap_Cvar_VariableValue("be_browserMods");
	BEUI_SL_SetModFilter(mods);
	x += BSV_FILTER_W + 3.0f;

	x += 10.0f;
	if (UIK_Chip("Empty", showEmpty, x, y, &w))
	{
		showEmpty = !showEmpty;
	}
	x += w + 10.0f;
	if (UIK_Chip("Full", showFull, x, y, &w))
	{
		showFull = !showFull;
	}
	x += w + 13.0f;

	UIK_Text(x, y + 7.0f, "Max ping", UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	x += UIK_TextWidth("Max ping", UIK_TEXT_SMALL) + 4.0f;
	r.x = x;
	r.y = y;
	r.w = 56.0f;
	r.h = 14.0f;
	delta = UIK_Stepper("maxping", va("%d", maxPing), &r);
	if (delta)
	{
		maxPing += delta * 50;
		if (maxPing < 50) maxPing = 50;
		if (maxPing > 999) maxPing = 999;
	}

	/* the count: highlighted while the filters hide servers; Reset filters before it */
	changed = (gm != defGm || mods != defMods || showEmpty != (defEmpty != 0) || showFull != (defFull != 0) ||
	           maxPing != defPing) ? qtrue : qfalse;
	count = va("%d / %d", BEUI_SL_NumShown(), BEUI_SL_NumTotal());
	countW = UIK_TextWidth(count, UIK_TEXT_SMALL);
	UIK_Text(x1, y + 7.0f, count, UIK_TEXT_SMALL,
	         (changed && BEUI_SL_NumShown() < BEUI_SL_NumTotal()) ? uik_theme.accent : uik_theme.textDim,
	         UIK_ALIGN_RIGHT | UIK_VCENTER);
	if ((changed || bsv.search[0]) &&
	        UIK_TextButton("Reset filters", x1 - countW - 12.0f, y + 1.0f, UIK_TEXT_SMALL, UIK_ALIGN_RIGHT, qfalse))
	{
		gm = defGm;
		UIK_CvarSetValue("be_browserGametypes", (float)gm);
		showEmpty = defEmpty ? qtrue : qfalse;
		showFull = defFull ? qtrue : qfalse;
		maxPing = defPing;
		UIK_CvarSetValue("be_browserMods", (float)defMods);
		BEUI_SL_SetModFilter(defMods);
		bsv.search[0] = 0;
		BEUI_SL_SetSearch(bsv.search);
	}

	BEUI_SL_SetFilters(gm, showEmpty, showFull, maxPing);
}

static void BSV_Draw(void)
{
	const beuiServer_t* sel;
	uikRect_t r;
	float     x0;
	float     x1;
	float     y;
	float     tableX1;
	float     sideW;
	int       source;
	int       numSources;
	int       activated;
	qboolean  clickedSel;
	uikRect_t tableR;
	char      prevSearch[64];

	BEUI_SL_Frame();
	BSV_StatusFrame();

	/* the list of copies is open: the screen under it takes no input (it draws it last);
	   the focus again, a click drops it in UIK_EndFrame (see BSV_PopupOpen) */
	if (bsv.popAddr[0])
	{
		UIK_SetFocus(bsv.popId);
		UIK_SetInputBlocked(qtrue);
	}

	/* same edges as the other screens; the table takes what the side panel leaves */
	x0 = BEUI_X0();
	x1 = BEUI_X1();

	/* hotkeys */
	if (UIK_KeyPressed(K_F5) && !bsv.popAddr[0])
	{
		BEUI_SL_Refresh();
	}
	if (!bsv.popAddr[0] && UIK_CtrlDown() && (UIK_KeyPressed('f') || UIK_KeyPressed('F')))
	{
		UIK_SetFocus(UIK_Id("search"));
	}

	/* row 1: title + actions */
	UIK_Text(x0, 18.0f, "SERVERS", UIK_TEXT_TITLE, uik_theme.title, UIK_SHADOW | UIK_VCENTER);
	r.w = 70.0f;
	r.h = 18.0f;
	r.y = 9.0f;
	r.x = x1 - r.w;
	if (UIK_Button(BEUI_SL_Refreshing() ? "Stop" : "Refresh", &r, UIK_TEXT_NORMAL))
	{
		if (BEUI_SL_Refreshing())
		{
			/* stopping keeps what answered so far */
			BEUI_SL_Stop();
		}
		else
		{
			BEUI_SL_Refresh();
		}
	}
	r.x -= r.w + 4.0f;
	if (UIK_Button("Specify", &r, UIK_TEXT_NORMAL))
	{
		bsv.specifyOpen = !bsv.specifyOpen;
		if (bsv.specifyOpen)
		{
			UIK_SetFocus(UIK_Id("specify"));
		}
	}
	r.x -= r.w + 4.0f;
	if (UIK_Button("Create", &r, UIK_TEXT_NORMAL))
	{
		BEUI_OpenCreateServer();
		return;
	}

	/* Favourites: [x] Show * in Menu (be_mainMenuFavs, also in Settings) */
	if (BEUI_SL_Source() == BEUI_SRC_FAVOURITES)
	{
		uikRect_t cb;
		uikId_t   cbId = UIK_Id("showInMenu");
		qboolean  on = be_mainMenuFavs.integer ? qtrue : qfalse;
		qboolean  hot;
		float     wShow = UIK_TextWidth("Show", UIK_TEXT_NORMAL);
		float     wIn = UIK_TextWidth("in Menu", UIK_TEXT_NORMAL);
		float     cy = r.y + r.h * 0.5f;
		float     tx;

		cb.w = 10.0f + 6.0f + wShow + 4.0f + 12.0f + 4.0f + wIn;
		cb.h = r.h;
		cb.x = r.x - 12.0f - cb.w;
		cb.y = r.y;
		if (UIK_ClickNav(cbId, &cb))
		{
			on = !on;
			UIK_CvarSetValue("be_mainMenuFavs", on ? 1.0f : 0.0f);
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		}
		hot = UIK_IsHotNav(cbId);
		UIK_TooltipArea(&cb, "Show the first 3 favourites as cards in the main menu (be_mainMenuFavs).");
		UIK_CheckBoxMark(cbId, cb.x, cy, on, hot);
		tx = cb.x + 16.0f;
		UIK_Text(tx, cy, "Show", UIK_TEXT_NORMAL, UIK_HOT(hot, uik_theme.text), UIK_VCENTER);
		tx += wShow + 4.0f;
		BSV_Star(tx + 6.0f, cy, 12.0f, qtrue, bsv_starGold);
		tx += 12.0f + 4.0f;
		UIK_Text(tx, cy, "in Menu", UIK_TEXT_NORMAL, UIK_HOT(hot, uik_theme.text), UIK_VCENTER);
	}

	/* History: Clear (asks first) */
	if (BEUI_SL_Source() == BEUI_SRC_HISTORY && BEUI_SL_NumHistory() > 0)
	{
		uikRect_t cl = r;

		cl.x = r.x - 12.0f - cl.w;
		if (UIK_Button("Clear", &cl, UIK_TEXT_NORMAL) && !UIK_ConfirmActive())
		{
			UIK_ConfirmOpen(va("Clear the server history?\n%d servers will be forgotten.", BEUI_SL_NumHistory()),
			                BSV_ClearHistoryAnswer);
		}
		UIK_TooltipArea(&cl, "Forget the servers you connected to (beconfigs/history.txt).");
	}

	/* row 2: search + source */
	y = 34.0f;
	numSources = BEUI_SL_NumSources();
	if (BEUI_SL_Source() >= numSources)
	{
		/* History was turned off in the settings */
		BEUI_SL_SetSource(BEUI_SRC_INTERNET);
		BSV_SyncSort();
	}
	source = BEUI_SL_Source();
	r.w = numSources > BEUI_SRC_HISTORY ? 270.0f : 210.0f;
	r.x = x1 - r.w;
	r.y = y;
	r.h = BSV_CTRL_H;
	if (UIK_Segmented("source", bsv_sources, numSources, &source, &r))
	{
		BEUI_SL_SetSource(source);
		BSV_SyncSort();
		bsv.keyAt = 0;
		BSV_PopupClose();
		bsv.table.selected = 0;
		bsv.table.scroll = bsv.table.target = 0.0f;
	}
	Q_strncpyz(prevSearch, bsv.search, sizeof(prevSearch));
	r.w = r.x - 8.0f - x0;
	r.x = x0;
	UIK_SearchField("search", bsv.search, sizeof(bsv.search), &r, "Search name, map, address, mod   (Ctrl+F)");
	if (strcmp(prevSearch, bsv.search))
	{
		BEUI_SL_SetSearch(bsv.search);
		bsv.table.scroll = bsv.table.target = 0.0f;
	}

	/* row 3: filters */
	y += BSV_CTRL_H + 6.0f;
	BSV_DrawFilters(x0, x1, y);
	y += 14.0f + 6.0f;

	/* specify */
	if (bsv.specifyOpen)
	{
		UIK_Text(x0, y + 8.0f, "Address", UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
		r.x = x0 + 44.0f;
		r.y = y;
		r.w = 220.0f;
		r.h = BSV_CTRL_H;
		UIK_TextField("specify", bsv.specifyAddr, sizeof(bsv.specifyAddr), &r, "ip:port");
		r.x += r.w + 4.0f;
		r.w = 70.0f;
		if (UIK_Button("Connect", &r, UIK_TEXT_NORMAL))
		{
			BSV_Connect(bsv.specifyAddr);
		}
		r.x += r.w + 4.0f;
		r.w = 22.0f;
		{
			/* star toggle, same as next to FIGHT */
			uikId_t  favId = UIK_Id("specifyfav");
			qboolean fav = BEUI_SL_IsFavourite(bsv.specifyAddr);
			qboolean hot;

			if (UIK_ClickNav(favId, &r) && bsv.specifyAddr[0])
			{
				BEUI_SL_ToggleFavourite(bsv.specifyAddr);
				fav = !fav;
				trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
			}
			hot = UIK_IsHotNav(favId);
			UIK_RoundRect(UIK_RR_BUTTON, r.x, r.y, r.w, r.h, UIK_FADE(hot, uik_theme.buttonBg, uik_theme.buttonHotBg),
			              UIK_HOT(hot, uik_theme.accent));
			BSV_Star(r.x + r.w * 0.5f, r.y + r.h * 0.5f, 12.0f, fav, (fav || hot) ? bsv_starGold : uik_theme.textDim);
			UIK_TooltipArea(&r, fav ? "Favourite server. Click to remove it from Favourites."
			                : "Add this address to Favourites.");
		}
		y += BSV_CTRL_H + 6.0f;
	}

	/* table */
	sideW = (x1 - x0) * 0.4f;
	sideW = sideW < BSV_SIDE_MIN_W ? BSV_SIDE_MIN_W : sideW > BSV_SIDE_MAX_W ? BSV_SIDE_MAX_W : sideW;
	tableX1 = x1 - sideW - BSV_GAP;
	bsv.table.selected = bsv.selAddr[0] ? BEUI_SL_Find(bsv.selAddr) : bsv.table.selected;
	if (bsv.table.selected < 0)
	{
		bsv.table.selected = 0;
	}

	r.x = x0;
	r.y = y;
	r.w = tableX1 - x0;
	r.h = 446.0f - y;
	UIK_RoundRect(UIK_RR_PANEL, r.x, r.y, r.w, r.h, uik_theme.panelBg, NULL);
	tableR = r;
	BSV_PopupSync(&tableR);
	{
		/* Favourites and History: the first column is the order */
		qboolean favTab = (source == BEUI_SRC_FAVOURITES || source == BEUI_SRC_HISTORY) ? qtrue : qfalse;
		int      before = bsv.table.selected;

		UIK_SetMatch(bsv.search);
		if (favTab)
		{
			UIK_Table("servers", &r, bsv_columnsFav, ARRAY_LEN(bsv_columnsFav), BEUI_SL_NumShown(), BSV_ROW_H,
			          BSV_Cell, NULL, &bsv.table);
			if (source == BEUI_SRC_FAVOURITES)
			{
				BSV_FavDrag(&r);
			}
			else
			{
				bsv.dragAddr[0] = 0;   /* History keeps the order of the connections */
			}
		}
		else
		{
			bsv.dragAddr[0] = 0;
			UIK_Table("servers", &r, bsv_columns, ARRAY_LEN(bsv_columns), BEUI_SL_NumShown(), BSV_ROW_H,
			          BSV_Cell, NULL, &bsv.table);
		}
		UIK_SetMatch(NULL);
		/* arrows, PgUp / PgDn, Home / End (not a list that became shorter) */
		if (bsv.table.selected != before && bsv.table.clickedRow < 0 && before < BEUI_SL_NumShown())
		{
			bsv.keyAt = uis.realtime + BSV_STATUS_DELAY;
		}

		clickedSel = (bsv.table.clickedRow >= 0 && bsv.table.clickedRow == bsv.table.selected) ? qtrue : qfalse;
		activated = bsv.table.activated;

		/* badge: the list of the copies */
		if (bsv.table.clickedRow >= 0 && bsv.table.clickedCol == BSV_COL_NAME &&
		        BEUI_SL_GroupSize(bsv.table.clickedRow) > 1)
		{
			uikRect_t b;

			BSV_BadgeRect(BEUI_SL_GroupSize(bsv.table.clickedRow),
			              r.y + UIK_TABLE_HEADER_H + bsv.table.clickedRow * BSV_ROW_H - bsv.table.scroll, &b);
			if (BSV_MouseIn(&b))
			{
				BSV_PopupOpen(bsv.table.clickedRow);
				clickedSel = qfalse;
				activated = -1;
			}
		}
		/* Right on a row with copies: the same */
		if (!bsv.popAddr[0] && BEUI_SL_GroupSize(bsv.table.selected) > 1 &&
		        UIK_HasFocus(0) && UIK_NavOwnsKeys(UIK_Id("servers")) &&
		        (UIK_KeyPressed(K_RIGHTARROW) || UIK_KeyPressed(K_KP_RIGHTARROW)))
		{
			BSV_PopupOpen(bsv.table.selected);
		}
		BSV_PopupSync(&r);
	}

	if (bsv.table.sortChanged)
	{
		BEUI_SL_SetSort(bsv_colSort[bsv.table.sortColumn], bsv.table.sortDesc);
	}

	sel = BEUI_SL_Get(bsv.table.selected);
	if (sel)
	{
		Q_strncpyz(bsv.selAddr, sel->addr, sizeof(bsv.selAddr));
		/* the star column toggles the favourite, in History it is the order and clicks as the row */
		if (clickedSel && (bsv.table.clickedCol != BSV_COL_FAV || source == BEUI_SRC_HISTORY) &&
		        bsv.table.clickedCol != BSV_COL_GRIP)
		{
			/* every click asks again (fresh scores) */
			BSV_StatusRequest(sel);
		}
		else if (bsv.keyAt && uis.realtime >= bsv.keyAt)
		{
			bsv.keyAt = 0;
			if (Q_stricmp(bsv.statusAddr, sel->addr) || (bsv.statusEmpty && sel->clients > 0))
			{
				BSV_StatusRequest(sel);
			}
		}
		else if (!bsv.keyAt && sel->ping > 0 &&
		         (Q_stricmp(bsv.statusAddr, sel->addr) || (bsv.statusEmpty && sel->clients > 0)))
		{
			/* the focus is on a server whose players were not asked (another tab, a new
			   list, the first answer came only now): ask after the usual pause, no click needed */
			bsv.keyAt = uis.realtime + BSV_STATUS_DELAY;
		}

		if (bsv.table.clickedCol == BSV_COL_FAV && clickedSel && source != BEUI_SRC_FAVOURITES &&
		        source != BEUI_SRC_HISTORY)
		{
			BEUI_SL_ToggleFavourite(sel->addr);
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		}
		else if (activated >= 0 && bsv.table.clickedCol != BSV_COL_GRIP && !bsv.dragAddr[0])
		{
			BSV_Connect(sel->addr);
		}
	}

	/* side panel */
	/* down to the bottom of BACK: the buttons in it are on that line */
	BSV_DrawSide(tableX1 + BSV_GAP, y, sideW, 476.0f - y);

	/* footer */
	r.x = x0;
	r.y = 452.0f;
	r.w = 80.0f;
	r.h = 20.0f;
	if (UIK_Button("BACK", &r, UIK_TEXT_LARGE))
	{
		UIK_PopScreen();
		return;
	}

	if (BEUI_SL_Refreshing())
	{
		int dots = (uis.realtime / 300) % 4;
		UIK_Text(x0 + 90.0f, 462.0f, va("Refreshing%s  %d / %d", &"..."[3 - dots], BEUI_SL_NumResponded(), BEUI_SL_NumTotal()),
		         UIK_TEXT_SMALL, uik_theme.warning, UIK_VCENTER);
	}
	else
	{
		/* FIGHT and the star are on the right of this line */
		UIK_Text(x0 + 90.0f, 462.0f, va("%d servers", BEUI_SL_NumResponded()), UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	}

	if (bsv.popRow >= 0)
	{
		BSV_DrawPopup(&tableR);
	}
}

/* Esc closes the list of copies, not the screen (the list keeps no focus after a click) */
static qboolean BSV_Key(int key, qboolean down)
{
	if (bsv.popAddr[0] && key == K_ESCAPE)
	{
		if (down)
		{
			BSV_PopupClose();
		}
		return qtrue;
	}
	return qfalse;
}

static const uikScreen_t beui_serversScreen =
{
	"servers",
	BSV_Init,
	BSV_Draw,
	NULL,
	BSV_Key,
	UIK_SCR_FULLSCREEN
};

void BEUI_OpenServers(void)
{
	UIK_PushScreen(&beui_serversScreen, qfalse);
}
