/*
===========================================================================
beui_superhud.c - SuperHUD config picker of the new in-game menu

Same job as the classic ui_superhudconfig.c: lists the .cfg files in hud/, picking one
sets ch_file and cg_shud 1 (their change callbacks reload the HUD), RESTORE
goes back to the config that was active when the screen opened.
Not fullscreen: the game stays visible, so the HUD change is seen at once.
Click / Enter / double click apply. Ctrl+F or '/': search.
Letters go to the config that starts with them, as in a Windows list.
===========================================================================
*/

#include "../beui_local.h"

#define BSH_MAX_FILES  256
#define BSH_NAMEBUF    16384
#define BSH_ROW_H      14.0f
#define BSH_W          300.0f
#define BSH_Y          60.0f
#define BSH_H          360.0f
#define BSH_VIEW_H     (BSH_H - 28.0f - 44.0f - UIK_TABLE_HEADER_H)   /* rows of the table */
#define BSH_EDGE_ROWS  3     /* keys: the list scrolls when the selection is this close to its edge */
#define BSH_TYPE_MS    1000  /* letters typed within this time make one word */

typedef struct
{
	uikTableState_t table;
	char            error[160];           /* why the editor did not open */
	char            search[64];
	char            type[32];             /* letters typed to find a config */
	int             typeLen;
	int             typeTime;             /* of the last letter */
	char            appliedSearch[64];
	char            lastCurrent[MAX_QPATH];
	char            initial[MAX_QPATH];   /* ch_file on opening (RESTORE) */
	qboolean        inGame;               /* the editor needs a HUD to show */
	int             numFiles;
	int             numShown;
	char            names[BSH_MAX_FILES][MAX_QPATH];
	int             shown[BSH_MAX_FILES];
	char            styleFile[MAX_QPATH]; /* config whose styles are in styleMask */
	int             styleMask;            /* bit n-1: the config has visflags styleN */
	int             styleClick;           /* style button pressed this frame, 0 none */
} beuiSuperHud_t;

#define BSH_STYLES     4
#define BSH_STYLE_BOX  10.0f   /* in a 14 px row: 2 px from the edges of the row highlight */
#define BSH_FILEBUF    65536

static beuiSuperHud_t bsh;

static const uikColumn_t bsh_columns[] =
{
	{ "",     14.0f, UIK_COL_NOSORT | UIK_COL_CENTER },
	{ "Config", 0.0f, UIK_COL_NOSORT },
};

static void BSH_CurrentFile(char* out, int size)
{
	trap_Cvar_VariableStringBuffer("ch_file", out, size);
	if (!out[0])
	{
		Q_strncpyz(out, "roamer", size);
	}
}

static int QDECL BSH_Compare(const void* a, const void* b)
{
	return Q_stricmp((const char*)a, (const char*)b);
}

/*
The engine lists the files of a pk3 in lower case. hud/be_builtin.lst (made by the build,
one name a line) has the names of the HUDs of the mod as their files are: their case
is taken from it. Files of the player (on disk) are listed as they are.
*/
static void BSH_FixCase(void)
{
	static char  list[8192];
	fileHandle_t f;
	char*        s;
	int          len;
	int          i;

	len = trap_FS_FOpenFile("hud/be_builtin.lst", &f, FS_READ);
	if (!f)
	{
		return;
	}
	if (len > (int)sizeof(list) - 1)
	{
		len = sizeof(list) - 1;
	}
	trap_FS_Read(list, len, f);
	trap_FS_FCloseFile(f);
	list[len] = 0;

	s = list;
	while (*s)
	{
		char* end = s;

		while (*end && *end != '\n' && *end != '\r')
		{
			end++;
		}
		if (*end)
		{
			*end++ = 0;
		}
		for (i = 0; s[0] && i < bsh.numFiles; i++)
		{
			if (!Q_stricmp(bsh.names[i], s) && strlen(s) < MAX_QPATH)
			{
				Q_strncpyz(bsh.names[i], s, MAX_QPATH);
				break;
			}
		}
		while (*end == '\n' || *end == '\r')
		{
			end++;
		}
		s = end;
	}
}

static void BSH_LoadFiles(void)
{
	static char list[BSH_NAMEBUF];
	char*       s;
	char*       dot;
	int         n;
	int         i;
	int         len;

	bsh.numFiles = 0;
	n = trap_FS_GetFileList("hud", ".cfg", list, sizeof(list));
	s = list;
	for (i = 0; i < n && bsh.numFiles < BSH_MAX_FILES; i++)
	{
		len = (int)strlen(s);
		if (len > 0 && len < MAX_QPATH)
		{
			Q_strncpyz(bsh.names[bsh.numFiles], s, MAX_QPATH);
			dot = Q_strrchr(bsh.names[bsh.numFiles], '.');
			if (dot && !Q_stricmp(dot, ".cfg"))
			{
				*dot = 0;
				bsh.numFiles++;
			}
		}
		s += len + 1;
	}
	BSH_FixCase();
	if (bsh.numFiles > 1)
	{
		qsort(bsh.names, bsh.numFiles, sizeof(bsh.names[0]), BSH_Compare);
	}
}

static void BSH_FillList(void)
{
	char clean[MAX_QPATH];
	int  i;

	bsh.numShown = 0;
	for (i = 0; i < bsh.numFiles; i++)
	{
		if (bsh.search[0])
		{
			Q_strncpyz(clean, bsh.names[i], sizeof(clean));
			BG_StripColor(clean);
			if (!Q_stristr(clean, bsh.search))
			{
				continue;
			}
		}
		bsh.shown[bsh.numShown++] = i;
	}
	Q_strncpyz(bsh.appliedSearch, bsh.search, sizeof(bsh.appliedSearch));
}

/* scrolls no more than it takes to have the selected row in view, edge rows from its edges */
static void BSH_ShowSelected(int edge)
{
	float top;
	float bottom;
	float max = bsh.numShown * BSH_ROW_H - BSH_VIEW_H;

	if (bsh.table.selected < 0)
	{
		return;
	}
	top = (bsh.table.selected - edge) * BSH_ROW_H;
	bottom = (bsh.table.selected + 1 + edge) * BSH_ROW_H - BSH_VIEW_H;
	if (bsh.table.target > top)
	{
		bsh.table.target = top;
	}
	if (bsh.table.target < bottom)
	{
		bsh.table.target = bottom;
	}
	bsh.table.target = Com_Clamp(0.0f, max > 0.0f ? max : 0.0f, bsh.table.target);
}

static qboolean BSH_Shown(const char* name)
{
	int i;

	for (i = 0; i < bsh.numShown; i++)
	{
		if (!Q_stricmp(bsh.names[bsh.shown[i]], name))
		{
			return qtrue;
		}
	}
	return qfalse;
}

/* selects the config by name (if shown); the list moves only if it is not in view */
static void BSH_SelectName(const char* name)
{
	int i;

	bsh.table.selected = bsh.numShown ? 0 : -1;
	for (i = 0; i < bsh.numShown; i++)
	{
		if (!Q_stricmp(bsh.names[bsh.shown[i]], name))
		{
			bsh.table.selected = i;
			break;
		}
	}
	BSH_ShowSelected(0);
}

static int BSH_Lower(int c)
{
	return (c >= 'A' && c <= 'Z') ? c + ('a' - 'A') : c;
}

/* the name starts with the first len typed letters (color codes skipped) */
static qboolean BSH_Starts(const char* name, int len)
{
	int i;

	for (i = 0; i < len; i++, name++)
	{
		while (Q_IsColorString(name))
		{
			name += 2;
		}
		if (!*name || BSH_Lower(*name) != BSH_Lower(bsh.type[i]))
		{
			return qfalse;
		}
	}
	return qtrue;
}

/* shown row that starts with len typed letters, going round from row start; -1 none */
static int BSH_Find(int start, int len)
{
	int i;

	for (i = 0; i < bsh.numShown; i++)
	{
		int k = (start + i) % bsh.numShown;

		if (BSH_Starts(bsh.names[bsh.shown[k]], len))
		{
			return k;
		}
	}
	return -1;
}

/*
Typed letters (as in the dropdown lists): "q" goes to the next config on q (again: to
the one after it), "q4" to q4_marine. After BSH_TYPE_MS without a letter the search
starts anew. Key codes, not chars: the same on any keyboard layout.
*/
static void BSH_TypeFind(void)
{
	qboolean same = qtrue;
	qboolean typed = qfalse;
	int      sel = bsh.table.selected < 0 ? 0 : bsh.table.selected;
	int      k = -1;
	int      c;
	int      i;

	if (!bsh.numShown || !UIK_HasFocus(0) || UIK_CtrlDown() || trap_Key_IsDown(K_ALT))
	{
		return;
	}
	for (c = K_SPACE + 1; c < 127; c++)
	{
		if (c == '/' || c == '`' || c == '~' || !UIK_KeyPressed(c))
		{
			continue;
		}
		if (uis.realtime - bsh.typeTime >= BSH_TYPE_MS)
		{
			bsh.typeLen = 0;   /* too late to go on: a new search */
		}
		bsh.typeTime = uis.realtime;
		if (bsh.typeLen < (int)sizeof(bsh.type) - 1)
		{
			bsh.type[bsh.typeLen++] = c;
			typed = qtrue;
		}
	}
	if (!typed)
	{
		return;
	}
	for (i = 1; i < bsh.typeLen; i++)
	{
		if (BSH_Lower(bsh.type[i]) != BSH_Lower(bsh.type[0]))
		{
			same = qfalse;
		}
	}
	if (bsh.typeLen > 1)
	{
		k = BSH_Find(sel, bsh.typeLen);
	}
	if (k < 0 && same)
	{
		k = BSH_Find(bsh.table.selected + 1, 1);
	}
	if (k >= 0 && k != bsh.table.selected)
	{
		bsh.table.selected = k;
		trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
	}
}

static void BSH_ApplyName(const char* name)
{
	UIK_CvarSet("ch_file", name);
	UIK_CvarSet("cg_shud", "1");
	/* ch_file / cg_shud change callbacks reload the HUD */
}

static void BSH_Apply(int row)
{
	if (row < 0 || row >= bsh.numShown)
	{
		return;
	}
	BSH_ApplyName(bsh.names[bsh.shown[row]]);
	trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
}

static qboolean BSH_WordChar(char c)
{
	return ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_') ? qtrue : qfalse;
}

/* the cg_shudStyle values the config uses: visflags style1..style4 in it (1 too, when any) */
static int BSH_StyleMask(const char* name)
{
	static char  buf[BSH_FILEBUF];
	fileHandle_t f;
	int          len;
	int          mask = 0;
	int          i;

	if (!Q_stricmp(bsh.styleFile, name))
	{
		return bsh.styleMask;
	}
	Q_strncpyz(bsh.styleFile, name, sizeof(bsh.styleFile));

	len = trap_FS_FOpenFile(va("hud/%s.cfg", name), &f, FS_READ);
	if (f)
	{
		if (len > BSH_FILEBUF - 1)
		{
			len = BSH_FILEBUF - 1;
		}
		trap_FS_Read(buf, len, f);
		trap_FS_FCloseFile(f);
		buf[len] = 0;
		for (i = 0; i + 6 <= len; i++)
		{
			/* a whole word: not inside another name */
			if (Q_stricmpn(buf + i, "style", 5) || buf[i + 5] < '1' || buf[i + 5] > '0' + BSH_STYLES)
			{
				continue;
			}
			if ((i > 0 && (BSH_WordChar(buf[i - 1]))) ||
			    BSH_WordChar(buf[i + 6]))
			{
				continue;
			}
			mask |= 1 << (buf[i + 5] - '1');
		}
	}
	if (mask)
	{
		mask |= 1;
	}
	bsh.styleMask = mask;
	return mask;
}

/* the style buttons of the active config, right aligned in the cell; returns their width */
static float BSH_DrawStyles(const char* name, const uikRect_t* cell)
{
	static vec4_t dark = { 0.04f, 0.06f, 0.10f, 1.0f };
	int    mask = BSH_StyleMask(name);
	int    cur = (int)trap_Cvar_VariableValue("cg_shudStyle");
	float  x = cell->x + cell->w - 6.0f;
	float  y = cell->y + (cell->h - BSH_STYLE_BOX) * 0.5f;
	float  w = 0.0f;
	vec4_t frame;
	int    s;

	if (!mask)
	{
		return 0.0f;
	}
	/* as CG_SHUDStyleVisSkip: out of range works as the nearest style */
	cur = cur < 1 ? 1 : (cur > BSH_STYLES ? BSH_STYLES : cur);
	Vector4Copy(uik_theme.text, frame);
	frame[3] *= 0.35f;
	for (s = BSH_STYLES; s >= 1; s--)
	{
		uikRect_t b;
		qboolean  on;
		qboolean  over;

		if (!(mask & (1 << (s - 1))))
		{
			continue;
		}
		x -= BSH_STYLE_BOX;
		b.x = x;
		b.y = y;
		b.w = BSH_STYLE_BOX;
		b.h = BSH_STYLE_BOX;
		on = (s == cur) ? qtrue : qfalse;
		over = (UIK_MouseX() >= b.x && UIK_MouseX() < b.x + b.w &&
		        UIK_MouseY() >= b.y && UIK_MouseY() < b.y + b.h) ? qtrue : qfalse;
		UIK_RoundRect(UIK_RR_BOX, b.x, b.y, b.w, b.h, on ? uik_theme.accent : NULL,
		              on ? NULL : (over ? uik_theme.accent : frame));
		/* centered by the width as drawn (UIK_ALIGN_CENTER goes by the 640 metric, off for one digit) */
		{
			const char* digit = va("%i", s);

			UIK_Text(b.x + (b.w - UIK_TextWidthDrawn(digit, UIK_TEXT_SMALL)) * 0.5f, b.y + b.h * 0.5f, digit,
			         UIK_TEXT_SMALL, on ? dark : UIK_HOT(over, uik_theme.textDim), UIK_VCENTER);
		}
		if (over && UIK_MousePressed(0))
		{
			bsh.styleClick = s;
		}
		x -= 3.0f;
	}
	w = cell->x + cell->w - x;
	return w;
}

static void BSH_Cell(int row, int col, const uikRect_t* cell, qboolean selected, void* user)
{
	char        cur[MAX_QPATH];
	const char* name;
	qboolean    active;
	uikRect_t   text;

	(void)user;
	if (row < 0 || row >= bsh.numShown)
	{
		return;
	}
	name = bsh.names[bsh.shown[row]];
	BSH_CurrentFile(cur, sizeof(cur));
	active = !Q_stricmp(cur, name) && trap_Cvar_VariableValue("cg_shud") != 0.0f;

	if (col == 0)
	{
		if (active)
		{
			UIK_FillRect(cell->x + cell->w * 0.5f - 2.0f, cell->y + cell->h * 0.5f - 2.0f, 4.0f, 4.0f,
			             uik_theme.accent);
		}
		return;
	}
	/* the active config: its cg_shudStyle variants on the right */
	text = *cell;
	if (active)
	{
		text.w -= BSH_DrawStyles(name, cell);
	}
	UIK_TableCellText(&text, name, (selected || active) ? uik_theme.highlight : uik_theme.text, 0);
}

static void BSH_Init(void)
{
	uiClientState_t cs;

	memset(&bsh, 0, sizeof(bsh));
	trap_GetClientState(&cs);
	bsh.inGame = cs.connState == CA_ACTIVE ? qtrue : qfalse;
	BSH_CurrentFile(bsh.initial, sizeof(bsh.initial));
	Q_strncpyz(bsh.lastCurrent, bsh.initial, sizeof(bsh.lastCurrent));
	bsh.table.sortColumn = -1;
	BSH_LoadFiles();
	BSH_FillList();
	BSH_SelectName(bsh.initial);
	/* opened: at once and not at the very edge */
	BSH_ShowSelected(BSH_EDGE_ROWS);
	bsh.table.scroll = bsh.table.target;
}

static void BSH_Draw(void)
{
	char      cur[MAX_QPATH];
	uikRect_t r;
	float     x0;
	float     x1;
	float     y;
	qboolean  slashFocus = qfalse;
	int       selected;

	x0 = 320.0f - BSH_W * 0.5f;
	x1 = x0 + BSH_W;

	/* every frame while this screen is drawn: the HUD ignores visflags "menu" (cgame clears it) */
	trap_Cvar_Set("ui_shudPicker", "1");

	if (UIK_CtrlDown() && (UIK_KeyPressed('f') || UIK_KeyPressed('F')))
	{
		UIK_SetFocus(UIK_Id("search"));
	}
	if (UIK_HasFocus(0) && UIK_KeyPressed('/'))
	{
		UIK_SetFocus(UIK_Id("search"));
		slashFocus = qtrue;
	}

	/* panel */
	UIK_RoundRect(UIK_RR_PANEL, x0 - 10.0f, BSH_Y - 10.0f, BSH_W + 20.0f, BSH_H + 20.0f, uik_theme.panelBg, NULL);

	UIK_Text(x0, BSH_Y + 8.0f, "SUPERHUD", UIK_TEXT_LARGE, uik_theme.title, UIK_SHADOW | UIK_VCENTER);
	BSH_CurrentFile(cur, sizeof(cur));
	UIK_Text(x1, BSH_Y + 8.0f, trap_Cvar_VariableValue("cg_shud") != 0.0f ? cur : "off",
	         UIK_TEXT_SMALL, uik_theme.textDim, UIK_ALIGN_RIGHT | UIK_VCENTER);

	/* search */
	y = BSH_Y + 22.0f;
	r.x = x0;
	r.y = y;
	r.w = BSH_W;
	r.h = 16.0f;
	UIK_SearchField("search", bsh.search, sizeof(bsh.search), &r, "Search   (Ctrl+F or /)");
	if (slashFocus && bsh.search[0] && bsh.search[strlen(bsh.search) - 1] == '/')
	{
		bsh.search[strlen(bsh.search) - 1] = 0;
	}
	/* saved in the editor under a new name: the list is of before */
	if (Q_stricmp(cur, bsh.lastCurrent))
	{
		Q_strncpyz(bsh.lastCurrent, cur, sizeof(bsh.lastCurrent));
		if (!BSH_Shown(cur))
		{
			BSH_LoadFiles();
			BSH_FillList();
			BSH_SelectName(cur);
		}
	}
	if (strcmp(bsh.search, bsh.appliedSearch))
	{
		BSH_FillList();
		BSH_SelectName(cur);
	}
	y += 22.0f;

	/* table */
	r.x = x0;
	r.y = y;
	r.w = BSH_W;
	r.h = BSH_Y + BSH_H - 28.0f - y;
	selected = bsh.table.selected;
	BSH_TypeFind();
	bsh.styleClick = 0;
	UIK_Table("shud", &r, bsh_columns, ARRAY_LEN(bsh_columns), bsh.numShown, BSH_ROW_H,
	          BSH_Cell, NULL, &bsh.table);
	/* keys look ahead; a click leaves the list where it is under the mouse */
	if (bsh.table.selected != selected)
	{
		BSH_ShowSelected(bsh.table.clickedRow >= 0 ? 0 : BSH_EDGE_ROWS);
	}
	if (!bsh.numShown)
	{
		UIK_Text(320.0f, r.y + 40.0f, bsh.search[0] ? "No configs matching your search" : "No configs found",
		         UIK_TEXT_NORMAL, uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
	}
	if (bsh.styleClick)
	{
		/* a style of the active config: not a click on the row (that would reload it again) */
		int style = (int)trap_Cvar_VariableValue("cg_shudStyle");

		if ((style < 1 ? 1 : style) != bsh.styleClick)
		{
			UIK_CvarSet("cg_shudStyle", va("%i", bsh.styleClick));   /* its callback reloads the HUD */
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		}
	}
	else if (bsh.table.activated >= 0)
	{
		BSH_Apply(bsh.table.activated);
	}
	else if (bsh.table.clickedRow >= 0)
	{
		BSH_Apply(bsh.table.clickedRow);
	}

	/* footer */
	r.y = BSH_Y + BSH_H - 20.0f;
	r.h = 20.0f;
	r.w = 80.0f;
	r.x = x0;
	if (UIK_Button("BACK", &r, UIK_TEXT_LARGE))
	{
		UIK_PopScreen();
		return;
	}
	r.w = 80.0f;
	r.x = 320.0f - r.w * 0.5f;
	if (bsh.inGame && UIK_Button("EDIT", &r, UIK_TEXT_LARGE))
	{
		const char* error = BEUI_OpenShudEdit();

		if (!error)
		{
			return;
		}
		Q_strncpyz(bsh.error, error, sizeof(bsh.error));
	}
	if (bsh.error[0])
	{
		UIK_Text(320.0f, BSH_Y + BSH_H + 22.0f, bsh.error, UIK_TEXT_SMALL, uik_theme.warning,
		         UIK_ALIGN_CENTER | UIK_VCENTER | UIK_SHADOW);
	}
	r.w = 90.0f;
	r.x = x1 - r.w;
	if (UIK_Button("RESTORE", &r, UIK_TEXT_LARGE))
	{
		BSH_ApplyName(bsh.initial);
		BSH_SelectName(bsh.initial);
	}
}

static const uikScreen_t beui_superhudScreen =
{
	"superhud",
	BSH_Init,
	BSH_Draw,
	NULL,
	NULL,
	UIK_SCR_NOBLUR
};

/* not in a game there is nothing to show behind the list */
static const uikScreen_t beui_superhudMenuScreen =
{
	"superhud_menu",
	BSH_Init,
	BSH_Draw,
	NULL,
	NULL,
	UIK_SCR_FULLSCREEN
};

void BEUI_OpenSuperHud(void)
{
	uiClientState_t cs;

	trap_GetClientState(&cs);
	UIK_PushScreen(cs.connState == CA_ACTIVE ? &beui_superhudScreen : &beui_superhudMenuScreen, qfalse);
}
