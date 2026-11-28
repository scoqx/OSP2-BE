/*
===========================================================================
beui_demos.c - demo browser of the new menu

  row 1: DEMOS  demos/sub/dir              [Time demo] [Reset position] [Up] [Play]
  row 2: [search........................................................  x]
  table (full width, small rows): folders first, then demos
  [BACK]                                              selected demo: size

Kept from the classic menu (ui_demo2.c):
  - folders, ".." and Backspace go up; the position in each folder level is
    remembered while going down and back up;
  - the last played demo (ui_lastDemo) is selected again on opening,
    "Reset position" forgets it;
  - sort none / name asc / name desc (ui_demoSort, header of the Name column
    cycles through them), name filter, timedemo.
Double click / Enter / Play: folder - open, demo - play. Ctrl+F or '/': search.

Card (ui_demoCard, right of the table): the selected demo is read in the
background (be_demoscan.c, ui_demoScan) a moment after the selection stops
moving: levelshot, map, mode, duration, server, players and scores. Read
cards are cached while the menu runs.
===========================================================================
*/

#include "../beui_local.h"
#include "../shared/be_demoscan.h"
#include "../shared/be_loadscreen.h"

#define BDM_ROW_H        12.0f
#define BDM_CTRL_H       16.0f
#define BDM_MAX_FILES    1024
#define BDM_NAMEBUF      65536
#define BDM_MAX_LEVELS   64

#define BDM_TYPE_DEMO    0
#define BDM_TYPE_DIR     1
#define BDM_TYPE_UP      2

int UI_cstricmp(const char* src, const char* dst);   /* ui_demo2.c */

typedef struct
{
	const char* name;      /* in bdm_names */
	int         len;
	int         type;      /* BDM_TYPE_* */
} beuiDemoEntry_t;

typedef struct
{
	uikTableState_t table;
	char            search[64];
	char            appliedSearch[64];
	int             numEntries;
	int             numShown;
	int             sort;              /* ui_demoSort: 0 none, 1 asc, 2 desc */
	int             sizeFor;           /* entry index the size below is for */
	int             size;              /* bytes, < 0 unknown */
} beuiDemosScreen_t;

static beuiDemosScreen_t bdm;

/* kept between openings, like the classic menu */
static char             bdm_dir[256] = "demos";
static int              bdm_level;
static int              bdm_levelPos[BDM_MAX_LEVELS][2];   /* selected, scroll row */

static char             bdm_names[BDM_NAMEBUF];
static beuiDemoEntry_t  bdm_entries[BDM_MAX_FILES];
static beuiDemoEntry_t* bdm_shown[BDM_MAX_FILES];

static const uikColumn_t bdm_columns[] =
{
	{ "",      14.0f, UIK_COL_NOSORT | UIK_COL_CENTER },
	{ "Name",   0.0f, 0 },
	{ "Type",  46.0f, UIK_COL_NOSORT | UIK_COL_RIGHT },
};

#define BDM_COL_NAME 1

/* --------------------------------------------------------------------- */
/* card                                                                  */
/* --------------------------------------------------------------------- */

#define BDM_CARD_CACHE   16
#define BDM_SCAN_DELAY   250     /* ms after the selection stops */
#define BDM_SCAN_BUDGET  4       /* ms of each frame */

typedef struct
{
	char      path[MAX_QPATH];
	int       size;
	bdsInfo_t info;
	int       used;              /* for replacing the oldest */
} bdmCard_t;

typedef struct
{
	char         path[MAX_QPATH];   /* selected demo, "" none */
	int          size;
	int          changedAt;         /* trap_Milliseconds of the selection change */
	const bdmCard_t* card;          /* cached result */
	qboolean     failed;
} bdmCardState_t;

static bdmCard_t      bdm_cards[BDM_CARD_CACHE];
static int            bdm_cardClock;
static bdmCardState_t bdm_card;

/* --------------------------------------------------------------------- */
/* reading, filter, sort                                                 */
/* --------------------------------------------------------------------- */

/* length of the name without ".dm_NN" */
static int BDM_BaseLen(const beuiDemoEntry_t* e)
{
	const char* dot;

	if (e->type != BDM_TYPE_DEMO)
	{
		return e->len;
	}
	dot = Q_strrchr(e->name, '.');
	if (dot && !Q_stricmpn(dot, ".dm_", 4))
	{
		return (int)(dot - e->name);
	}
	return e->len;
}

static void BDM_ReadDir(void)
{
	char  ext[32];
	char* s;
	int   i;
	int   n;
	int   m;
	int   len;
	int   room;

	bdm.numEntries = 0;
	if (bdm_level > 0)
	{
		bdm_entries[0].name = "..";
		bdm_entries[0].len = 2;
		bdm_entries[0].type = BDM_TYPE_UP;
		bdm.numEntries = 1;
	}

	/* folders */
	n = trap_FS_GetFileList(bdm_dir, "/", bdm_names, sizeof(bdm_names));
	s = bdm_names;
	for (i = 0; i < n && bdm.numEntries < BDM_MAX_FILES; i++)
	{
		len = (int)strlen(s);
		if (s[0] && strcmp(s, ".") && strcmp(s, ".."))
		{
			bdm_entries[bdm.numEntries].name = s;
			bdm_entries[bdm.numEntries].len = len;
			bdm_entries[bdm.numEntries].type = BDM_TYPE_DIR;
			bdm.numEntries++;
		}
		s += len + 1;
	}

	/* demos: any dm_NN, else the current protocol */
	room = (int)(sizeof(bdm_names) - (s - bdm_names)) - 1;
	if (room > 2 && bdm.numEntries < BDM_MAX_FILES)
	{
		m = trap_FS_GetFileList(bdm_dir, "dm_??", s, room);
		if (!m)
		{
			Com_sprintf(ext, sizeof(ext), "dm_%d", (int)trap_Cvar_VariableValue("protocol"));
			m = trap_FS_GetFileList(bdm_dir, ext, s, room);
		}
		for (i = 0; i < m && bdm.numEntries < BDM_MAX_FILES; i++)
		{
			len = (int)strlen(s);
			if (s[0])
			{
				bdm_entries[bdm.numEntries].name = s;
				bdm_entries[bdm.numEntries].len = len;
				bdm_entries[bdm.numEntries].type = BDM_TYPE_DEMO;
				bdm.numEntries++;
			}
			s += len + 1;
		}
	}
}

static int QDECL BDM_Compare(const void* a, const void* b)
{
	const beuiDemoEntry_t* ea = *(const beuiDemoEntry_t* const*)a;
	const beuiDemoEntry_t* eb = *(const beuiDemoEntry_t* const*)b;
	int r;

	/* "..", then folders, then demos */
	r = eb->type - ea->type;
	if (r)
	{
		return r;
	}
	r = UI_cstricmp(ea->name, eb->name);
	return bdm.sort == 2 ? -r : r;
}

static void BDM_FillList(void)
{
	char clean[256];
	int  i;

	bdm.numShown = 0;
	for (i = 0; i < bdm.numEntries; i++)
	{
		beuiDemoEntry_t* e = &bdm_entries[i];

		if (bdm.search[0] && e->type != BDM_TYPE_UP)
		{
			Q_strncpyz(clean, e->name, sizeof(clean));
			if (BDM_BaseLen(e) < (int)sizeof(clean))
			{
				clean[BDM_BaseLen(e)] = 0;
			}
			BG_StripColor(clean);
			if (!Q_stristr(clean, bdm.search))
			{
				continue;
			}
		}
		bdm_shown[bdm.numShown++] = e;
	}

	if (bdm.sort && bdm.numShown > 1)
	{
		qsort(bdm_shown, bdm.numShown, sizeof(bdm_shown[0]), BDM_Compare);
	}
	Q_strncpyz(bdm.appliedSearch, bdm.search, sizeof(bdm.appliedSearch));
	bdm.sizeFor = -1;
}

/* --------------------------------------------------------------------- */
/* position                                                              */
/* --------------------------------------------------------------------- */

static void BDM_Select(int row)
{
	float view = 446.0f - 60.0f - 14.0f;   /* about the table body */
	float y;

	if (row < 0 || row >= bdm.numShown)
	{
		row = 0;
	}
	bdm.table.selected = row;

	/* keep the row in view, a bit below the top */
	y = row * BDM_ROW_H - view * 0.3f;
	if (y < 0.0f)
	{
		y = 0.0f;
	}
	bdm.table.scroll = bdm.table.target = y;
}

static void BDM_SaveLevel(void)
{
	if (bdm_level < BDM_MAX_LEVELS)
	{
		bdm_levelPos[bdm_level][0] = bdm.table.selected;
		bdm_levelPos[bdm_level][1] = (int)bdm.table.target;
	}
}

static void BDM_RestoreLevel(void)
{
	if (bdm_level < BDM_MAX_LEVELS)
	{
		bdm.table.selected = bdm_levelPos[bdm_level][0];
		bdm.table.scroll = bdm.table.target = (float)bdm_levelPos[bdm_level][1];
		if (bdm.table.selected >= bdm.numShown)
		{
			bdm.table.selected = 0;
		}
	}
}

/* folder part of bdm_dir under "demos", "" at the root */
static const char* BDM_SubDir(void)
{
	const char* s = strchr(bdm_dir, '/');
	return s ? s + 1 : "";
}

/* selects ui_lastDemo when it is in the current folder */
static void BDM_RestoreLastDemo(void)
{
	char        last[256];
	const char* file;
	char*       slash;
	int         i;

	trap_Cvar_VariableStringBuffer("ui_lastDemo", last, sizeof(last));
	if (!last[0])
	{
		return;
	}
	slash = Q_strrchr(last, '/');
	if (slash)
	{
		*slash = 0;
		file = slash + 1;
		if (Q_stricmp(last, BDM_SubDir()))
		{
			return;
		}
	}
	else
	{
		file = last;
		if (BDM_SubDir()[0])
		{
			return;
		}
	}

	for (i = 0; i < bdm.numShown; i++)
	{
		if (bdm_shown[i]->type == BDM_TYPE_DEMO && !Q_stricmp(bdm_shown[i]->name, file))
		{
			BDM_Select(i);
			return;
		}
	}
}

/* --------------------------------------------------------------------- */
/* actions                                                               */
/* --------------------------------------------------------------------- */

static void BDM_Reload(void)
{
	BDM_ReadDir();
	BDM_FillList();
}

/* folder depth under "demos", from the path itself */
static int BDM_Depth(void)
{
	const char* s;
	int         n = 0;

	for (s = bdm_dir; *s; s++)
	{
		if (*s == '/' && s[1])
		{
			n++;
		}
	}
	return n;
}

static void BDM_GoUp(void)
{
	char* s;

	s = Q_strrchr(bdm_dir, '/');
	if (!s || s == bdm_dir)
	{
		bdm_level = 0;
		return;
	}
	*s = 0;
	bdm_level = BDM_Depth();
	bdm.search[0] = 0;
	BDM_Reload();
	BDM_RestoreLevel();
	trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
}

static void BDM_Enter(const beuiDemoEntry_t* e)
{
	BDM_SaveLevel();
	Q_strcat(bdm_dir, sizeof(bdm_dir), "/");
	Q_strcat(bdm_dir, sizeof(bdm_dir), e->name);
	bdm_level = BDM_Depth();
	bdm.search[0] = 0;
	BDM_Reload();
	BDM_Select(0);
	trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
}

static char bdm_playPath[256];

static void BDM_PlayPath(void)
{
	char cmd[300];

	BDS_Stop();
	trap_Cvar_Set("ui_lastDemo", bdm_playPath);
	/* cgame: the demo to restart when seeking back, theme of the demo panel */
	trap_Cvar_Set("ui_beDemo", bdm_playPath);
	BEUI_PublishTheme();
	Com_sprintf(cmd, sizeof(cmd), "demo \"%s\"\n", bdm_playPath);
	/* no UI_ForceMenuOff here: called while drawing, it leaves a frame with no
	   menu while still disconnected and the engine draws the console full screen.
	   "demo" closes the menu itself (CL_Disconnect -> UIMENU_NONE). */
	trap_Cmd_ExecuteText(EXEC_APPEND, cmd);
}

static void BDM_PlayAnyway(qboolean yes)
{
	if (yes)
	{
		BDM_PlayPath();
	}
}

static const bdsInfo_t* BDM_CardInfo(void);

static void BDM_Play(const beuiDemoEntry_t* e)
{
	const char*      sub = BDM_SubDir();
	const bdsInfo_t* info;

	BDM_SaveLevel();
	Q_strncpyz(bdm_playPath, sub[0] ? va("%s/%s", sub, e->name) : e->name, sizeof(bdm_playPath));

	info = BDM_CardInfo();
	if (info && info->map[0] && BEUI_Maps_Find(info->map) < 0 && BEUI_Maps_Count() > 0)
	{
		UIK_ConfirmOpen(va("Map %s is not installed. Play the demo anyway?", info->map), BDM_PlayAnyway);
		return;
	}
	BDM_PlayPath();
}

static void BDM_Activate(int row)
{
	const beuiDemoEntry_t* e;

	if (row < 0 || row >= bdm.numShown)
	{
		return;
	}
	e = bdm_shown[row];
	if (e->type == BDM_TYPE_UP)
	{
		BDM_GoUp();
	}
	else if (e->type == BDM_TYPE_DIR)
	{
		BDM_Enter(e);
	}
	else
	{
		BDM_Play(e);
	}
}

/* size of the selected demo, read once per selection */
static void BDM_UpdateSize(void)
{
	const beuiDemoEntry_t* e;
	fileHandle_t f;

	if (bdm.sizeFor == bdm.table.selected)
	{
		return;
	}
	bdm.sizeFor = bdm.table.selected;
	bdm.size = -1;
	if (bdm.table.selected < 0 || bdm.table.selected >= bdm.numShown)
	{
		return;
	}
	e = bdm_shown[bdm.table.selected];
	if (e->type != BDM_TYPE_DEMO)
	{
		return;
	}
	bdm.size = trap_FS_FOpenFile(va("%s/%s", bdm_dir, e->name), &f, FS_READ);
	if (f)
	{
		trap_FS_FCloseFile(f);
	}
}

/* --------------------------------------------------------------------- */
/* card: scan and cache                                                  */
/* --------------------------------------------------------------------- */

static const bdmCard_t* BDM_CardFind(const char* path, int size)
{
	int i;

	for (i = 0; i < BDM_CARD_CACHE; i++)
	{
		if (bdm_cards[i].path[0] && bdm_cards[i].size == size && !Q_stricmp(bdm_cards[i].path, path))
		{
			bdm_cards[i].used = ++bdm_cardClock;
			return &bdm_cards[i];
		}
	}
	return NULL;
}

static const bdmCard_t* BDM_CardStore(const char* path, int size)
{
	bdmCard_t* c = &bdm_cards[0];
	int        i;

	for (i = 1; i < BDM_CARD_CACHE; i++)
	{
		if (bdm_cards[i].used < c->used)
		{
			c = &bdm_cards[i];
		}
	}
	Q_strncpyz(c->path, path, sizeof(c->path));
	c->size = size;
	c->info = *BDS_Info();
	c->used = ++bdm_cardClock;
	return c;
}

static qboolean BDM_CardOn(void)
{
	return trap_Cvar_VariableValue("ui_demoCard") != 0.0f;
}

/* follows the selection, starts and runs the scan; once a frame */
static void BDM_CardFrame(void)
{
	const beuiDemoEntry_t* e = NULL;
	char                   path[MAX_QPATH];
	const int              now = trap_Milliseconds();

	if (bdm.table.selected >= 0 && bdm.table.selected < bdm.numShown)
	{
		e = bdm_shown[bdm.table.selected];
	}
	if (e && e->type == BDM_TYPE_DEMO)
	{
		Com_sprintf(path, sizeof(path), "%s/%s", bdm_dir, e->name);
	}
	else
	{
		path[0] = 0;
	}

	if (Q_stricmp(path, bdm_card.path) || bdm_card.size != bdm.size)
	{
		Q_strncpyz(bdm_card.path, path, sizeof(bdm_card.path));
		bdm_card.size      = bdm.size;
		bdm_card.changedAt = now;
		bdm_card.failed    = qfalse;
		bdm_card.card      = path[0] ? BDM_CardFind(path, bdm.size) : NULL;
		if (BDS_State() == BDS_RUNNING && Q_stricmp(BDS_Path(), path))
		{
			BDS_Stop();
		}
	}

	if (!bdm_card.path[0] || bdm_card.card || bdm_card.failed || !BDM_CardOn() ||
	        trap_Cvar_VariableValue("ui_demoScan") == 0.0f)
	{
		return;
	}

	if (Q_stricmp(BDS_Path(), bdm_card.path))
	{
		if (now - bdm_card.changedAt < BDM_SCAN_DELAY)
		{
			return;
		}
		if (!BDS_Begin(bdm_card.path, BDS_INFO))
		{
			bdm_card.failed = qtrue;
			BDS_Stop();
			return;
		}
	}

	switch (BDS_Tick(BDM_SCAN_BUDGET))
	{
		case BDS_DONE:
			bdm_card.card = BDM_CardStore(bdm_card.path, bdm_card.size);
			BDS_Stop();
			break;
		case BDS_ERROR:
			bdm_card.failed = qtrue;
			BDS_Stop();
			break;
		default:
			break;
	}
}

/* what is known about the selected demo: cached, or read so far; NULL none */
static const bdsInfo_t* BDM_CardInfo(void)
{
	if (bdm_card.card)
	{
		return &bdm_card.card->info;
	}
	if (bdm_card.path[0] && BDS_State() == BDS_RUNNING && !Q_stricmp(BDS_Path(), bdm_card.path))
	{
		return BDS_Info();
	}
	return NULL;
}

/* --------------------------------------------------------------------- */
/* card: drawing                                                         */
/* --------------------------------------------------------------------- */

static qhandle_t bdm_icons[MAX_CLIENTS];
static char      bdm_iconModel[MAX_CLIENTS][BDS_MODEL_LEN];

static qhandle_t BDM_Icon(int client, const char* model)
{
	if (Q_stricmp(bdm_iconModel[client], model))
	{
		Q_strncpyz(bdm_iconModel[client], model, sizeof(bdm_iconModel[client]));
		bdm_icons[client] = model[0] ? BEUI_ModelIcon(model) : 0;
		if (!bdm_icons[client])
		{
			bdm_icons[client] = BEUI_ModelIcon("sarge");
		}
	}
	return bdm_icons[client];
}

static const char* BDM_Duration(int ms)
{
	int s = ms / 1000;

	if (s >= 3600)
	{
		return va("%d:%02d:%02d", s / 3600, (s / 60) % 60, s % 60);
	}
	return va("%d:%02d", s / 60, s % 60);
}

static float BDM_InfoLine(float x, float y, float w, const char* label, const char* value)
{
	UIK_Text(x, y, label, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	UIK_PushClip(x + 64.0f, y - 6.0f, w - 64.0f, 12.0f);
	UIK_Text(x + 64.0f, y, value, UIK_TEXT_SMALL, uik_theme.text, UIK_VCENTER);
	UIK_PopClip();
	return y + 11.0f;
}

/* players sorted by score, the known scores first */
static int bdm_order[MAX_CLIENTS];
static const bdsInfo_t* bdm_sortInfo;

static int QDECL BDM_ScoreCompare(const void* a, const void* b)
{
	const bdsPlayer_t* pa = &bdm_sortInfo->players[*(const int*)a];
	const bdsPlayer_t* pb = &bdm_sortInfo->players[*(const int*)b];

	if (pa->scored != pb->scored)
	{
		return pb->scored - pa->scored;
	}
	if (pa->score != pb->score)
	{
		return pb->score - pa->score;
	}
	return *(const int*)a - *(const int*)b;
}

/* rows of one team (or of everybody: team < 0); returns the y below */
static float BDM_PlayerRows(const bdsInfo_t* info, int team, float x, float y, float w, float bottom, int* hidden)
{
	int i, n = 0;
	const float rowH = BEUI_TEAM_ROW_H;

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		const bdsPlayer_t* p = &info->players[i];
		if (p->valid && p->team != TEAM_SPECTATOR && (team < 0 || p->team == team))
		{
			bdm_order[n++] = i;
		}
	}
	bdm_sortInfo = info;
	qsort(bdm_order, n, sizeof(bdm_order[0]), BDM_ScoreCompare);

	for (i = 0; i < n; i++)
	{
		const int          client = bdm_order[i];
		const bdsPlayer_t* p      = &info->players[client];
		const char*        score  = p->scored ? va("%d", p->score) : "-";

		if (y + rowH > bottom)
		{
			*hidden += n - i;
			break;
		}
		BEUI_TeamRow(x, y, w, BDM_Icon(client, p->model), p->name, score, p->scored ? qtrue : qfalse, NULL, NULL,
		             client == info->clientNum ? qtrue : qfalse);
		y += rowH;
	}
	return y;
}

static void BDM_CardDraw(const uikRect_t* r)
{
	const float      pad = 8.0f;
	const float      x = r->x + pad;
	const float      w = r->w - pad * 2.0f;
	const float      bottom = r->y + r->h - 28.0f;   /* PLAY under it (BDM_Draw) */
	const bdsInfo_t* info;
	const beuiDemoEntry_t* e = NULL;
	char             base[MAX_QPATH];
	const char*      title;
	int              mapIndex;
	float            y = r->y + pad;
	int              hidden = 0;
	int              spectators = 0;
	int              i;
	qboolean         scanning;

	UIK_RoundRect(UIK_RR_PANEL, r->x, r->y, r->w, r->h, uik_theme.panelBg, NULL);

	if (bdm.table.selected >= 0 && bdm.table.selected < bdm.numShown)
	{
		e = bdm_shown[bdm.table.selected];
	}
	if (!e || e->type != BDM_TYPE_DEMO)
	{
		UIK_Text(r->x + r->w * 0.5f, r->y + r->h * 0.5f, e ? "Folder" : "Select a demo", UIK_TEXT_NORMAL,
		         uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
		return;
	}

	Q_strncpyz(base, e->name, sizeof(base));
	if (BDM_BaseLen(e) < (int)sizeof(base))
	{
		base[BDM_BaseLen(e)] = 0;
	}

	info     = BDM_CardInfo();
	scanning = (!bdm_card.card && !bdm_card.failed && trap_Cvar_VariableValue("ui_demoScan") != 0.0f);
	if (info && !info->map[0])
	{
		info = NULL;   /* the gamestate is not read yet */
	}

	/* head: map picture, map title, map and file, mode / limits / size */
	title    = info ? (info->message[0] ? info->message : info->map) : base;
	mapIndex = info ? BEUI_Maps_Find(info->map) : -1;
	{
		char line2[128];
		char line3[96];

		if (info)
		{
			Com_sprintf(line2, sizeof(line2), "%s   ^7%s", info->map, base);
			Q_strncpyz(line3, BEUI_GametypeNameFreeze(info->gametype, info->freeze), sizeof(line3));
			if (info->timelimit)
			{
				Q_strcat(line3, sizeof(line3), va("  %d min", info->timelimit));
			}
			if (info->gametype >= GT_CTF && info->capturelimit)
			{
				Q_strcat(line3, sizeof(line3), va("  %d caps", info->capturelimit));
			}
			else if (info->fraglimit)
			{
				Q_strcat(line3, sizeof(line3), va("  %d frags", info->fraglimit));
			}
		}
		else
		{
			Q_strncpyz(line2, base, sizeof(line2));
			line3[0] = 0;
		}
		if (bdm.size >= 0)
		{
			Q_strcat(line3, sizeof(line3), va("%s%.1f MB", line3[0] ? "  " : "", bdm.size / (1024.0f * 1024.0f)));
		}
		y = BEUI_CardHead(BEUI_Maps_Shot(mapIndex), title, line2, line3, NULL, x, y, w);
	}
	if (scanning)
	{
		const float p = BDS_State() == BDS_RUNNING ? BDS_Progress() : 0.0f;
		UIK_FillRect(x, y - 8.0f, BEUI_CARD_SHOT_W * p, 2.0f, uik_theme.accent);
	}

	if (!info)
	{
		const char* msg = bdm_card.failed ? "Could not read the demo" :
		                  scanning ? "Reading the demo..." : "";
		UIK_Text(x, y + 4.0f, msg, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
		return;
	}

	/* time, score (team) or the best (free), players */
	{
		char           time[24];
		char           score[24];
		char           count[16];
		beuiCardTile_t tiles[3];
		int            n = 0;
		int            best = -99999;

		for (i = 0; i < MAX_CLIENTS; i++)
		{
			const bdsPlayer_t* p = &info->players[i];
			if (p->valid && p->team != TEAM_SPECTATOR)
			{
				n++;
				if (p->scored && p->score > best)
				{
					best = p->score;
				}
			}
		}
		if (info->lastTime > info->firstTime)
		{
			Com_sprintf(time, sizeof(time), "%s%s", BDM_Duration(info->lastTime - info->firstTime), scanning ? " .." : "");
		}
		else
		{
			Q_strncpyz(time, "...", sizeof(time));
		}
		if (info->gametype >= GT_TEAM)
		{
			if (info->teamScore[0] >= 0 && info->teamScore[1] >= 0)
			{
				Com_sprintf(score, sizeof(score), "%d : %d", info->teamScore[0], info->teamScore[1]);
			}
			else
			{
				Q_strncpyz(score, "-", sizeof(score));
			}
		}
		else if (best > -99999)
		{
			Com_sprintf(score, sizeof(score), "%d", best);
		}
		else
		{
			Q_strncpyz(score, "-", sizeof(score));
		}
		Com_sprintf(count, sizeof(count), "%d", n);
		tiles[0].label = "time";
		tiles[0].value = time;
		tiles[0].color = NULL;
		tiles[1].label = info->gametype >= GT_TEAM ? "score" : "best";
		tiles[1].value = score;
		tiles[1].color = NULL;
		tiles[2].label = "players";
		tiles[2].value = count;
		tiles[2].color = NULL;
		y = BEUI_CardTiles(tiles, 3, x, y, w);
	}

	/* server and who recorded */
	if (info->hostname[0])
	{
		y = BDM_InfoLine(x, y + 5.0f, w, "Server", info->hostname) - 5.0f;
	}
	if (info->clientNum >= 0 && info->clientNum < MAX_CLIENTS && info->players[info->clientNum].valid)
	{
		y = BDM_InfoLine(x, y + 5.0f, w, "Recorded by", info->players[info->clientNum].name) - 5.0f;
	}
	if (mapIndex < 0 && BEUI_Maps_Count() > 0)
	{
		UIK_Text(x, y + 5.0f, "Map is not installed", UIK_TEXT_SMALL, uik_theme.warning, UIK_VCENTER);
		y += 11.0f;
	}

	/* players */
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		if (info->players[i].valid && info->players[i].team == TEAM_SPECTATOR)
		{
			spectators++;
		}
	}
	y += 6.0f;
	if (info->gametype >= GT_TEAM)
	{
		const float cw = (w - 6.0f) * 0.5f;
		float       yr, yb;

		BEUI_TeamHeader(1, info->teamScore[0], x, y, cw);
		BEUI_TeamHeader(2, info->teamScore[1], x + cw + 6.0f, y, cw);
		yr = BDM_PlayerRows(info, TEAM_RED, x, y + 15.0f, cw, bottom - 11.0f, &hidden);
		yb = BDM_PlayerRows(info, TEAM_BLUE, x + cw + 6.0f, y + 15.0f, cw, bottom - 11.0f, &hidden);
		y = yr > yb ? yr : yb;
	}
	else
	{
		uikRect_t tr;

		tr.x = x;
		tr.y = y;
		tr.w = w;
		tr.h = 12.0f;
		BEUI_DrawGroupTitle("PLAYERS", &tr);
		y = BDM_PlayerRows(info, -1, x, y + 14.0f, w, bottom - 11.0f, &hidden);
	}

	if (hidden || spectators)
	{
		char more[64];
		more[0] = 0;
		if (hidden)
		{
			Q_strcat(more, sizeof(more), va("+%d more   ", hidden));
		}
		if (spectators)
		{
			Q_strcat(more, sizeof(more), va("%d spectator%s", spectators, spectators > 1 ? "s" : ""));
		}
		UIK_Text(x, y + 6.0f, more, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	}
}

/* --------------------------------------------------------------------- */
/* table                                                                 */
/* --------------------------------------------------------------------- */

static void BDM_Folder(float cx, float cy, const vec4_t color)
{
	/* small folder from rects */
	UIK_FillRect(cx - 4.0f, cy - 3.0f, 3.0f, 1.0f, color);
	UIK_FillRect(cx - 4.0f, cy - 2.0f, 8.0f, 5.0f, color);
}

static void BDM_Cell(int row, int col, const uikRect_t* cell, qboolean selected, void* user)
{
	const beuiDemoEntry_t* e;
	char   name[256];
	vec4_t c;

	(void)user;
	if (row < 0 || row >= bdm.numShown)
	{
		return;
	}
	e = bdm_shown[row];
	Vector4Copy(e->type == BDM_TYPE_DEMO || selected ? uik_theme.text : uik_theme.accent, c);

	switch (col)
	{
		case 0:
			if (e->type != BDM_TYPE_DEMO)
			{
				/* a little to the right: the accent mark of the selected row is at the left edge */
				BDM_Folder(cell->x + cell->w * 0.5f + 2.0f, cell->y + cell->h * 0.5f,
				           UIK_HOT(selected, uik_theme.textDim));
			}
			break;

		case BDM_COL_NAME:
			Q_strncpyz(name, e->name, sizeof(name));
			if (BDM_BaseLen(e) < (int)sizeof(name))
			{
				name[BDM_BaseLen(e)] = 0;
			}
			if (e->type != BDM_TYPE_DEMO)
			{
				Q_strcat(name, sizeof(name), "^7/");
			}
			UIK_TableCellText(cell, name, c, UIK_COL_MATCH);
			break;

		case 2:
			if (e->type == BDM_TYPE_DEMO && BDM_BaseLen(e) < e->len)
			{
				UIK_TableCellText(cell, e->name + BDM_BaseLen(e) + 1, uik_theme.textDim, UIK_COL_RIGHT);
			}
			else if (e->type == BDM_TYPE_DIR)
			{
				UIK_TableCellText(cell, "folder", uik_theme.textDim, UIK_COL_RIGHT);
			}
			break;
	}
}

/* --------------------------------------------------------------------- */
/* screen                                                                */
/* --------------------------------------------------------------------- */

static void BDM_SortToTable(void)
{
	bdm.table.sortColumn = bdm.sort ? BDM_COL_NAME : -1;
	bdm.table.sortDesc = (bdm.sort == 2) ? qtrue : qfalse;
}

static void BDM_Init(void)
{
	memset(&bdm, 0, sizeof(bdm));
	bdm.sort = (int)trap_Cvar_VariableValue("ui_demoSort");
	if (bdm.sort < 0 || bdm.sort > 2)
	{
		bdm.sort = 0;
	}
	BDM_SortToTable();
	bdm.sizeFor = -1;

	bdm_level = BDM_Depth();
	bdm_card.path[0] = 0;
	bdm_card.card = NULL;
	BEUI_Maps_LoadLocal();
	BDM_Reload();
	if (bdm_level == 0 || !bdm.numEntries)
	{
		if (!bdm.numEntries && bdm_level > 0)
		{
			/* the folder went away: back to the root */
			Q_strncpyz(bdm_dir, "demos", sizeof(bdm_dir));
			bdm_level = 0;
			BDM_Reload();
		}
		BDM_Select(0);
	}
	else
	{
		BDM_RestoreLevel();
	}
	BDM_RestoreLastDemo();
}

static void BDM_Shutdown(void)
{
	BDS_Stop();
}

static void BDM_Draw(void)
{
	uikRect_t r;
	float     x0;
	float     x1;
	float     y;
	int       prevSortCol;
	qboolean  prevSortDesc;
	qboolean  canPlay;
	qboolean  slashFocus = qfalse;

	x0 = BEUI_X0();
	x1 = BEUI_X1();
	BEUI_Maps_Frame();
	BDM_UpdateSize();
	BDM_CardFrame();

	/* hotkeys */
	if (UIK_CtrlDown() && (UIK_KeyPressed('f') || UIK_KeyPressed('F')))
	{
		UIK_SetFocus(UIK_Id("search"));
	}
	if (UIK_HasFocus(0))
	{
		if (UIK_KeyPressed(K_BACKSPACE))
		{
			BDM_GoUp();
		}
		else if (UIK_KeyPressed('/'))
		{
			UIK_SetFocus(UIK_Id("search"));
			slashFocus = qtrue;
		}
	}

	/* row 1: title, Up and the folder; settings in the corner */
	UIK_Text(x0, 18.0f, "DEMOS", UIK_TEXT_TITLE, uik_theme.title, UIK_SHADOW | UIK_VCENTER);

	canPlay = (bdm.table.selected >= 0 && bdm.table.selected < bdm.numShown);
	r.w = 40.0f;
	r.h = 18.0f;
	r.y = 9.0f;
	r.x = x0 + UIK_TextWidth("DEMOS", UIK_TEXT_TITLE) + 12.0f;
	if (BDM_Depth() > 0)
	{
		if (UIK_Button("Up", &r, UIK_TEXT_NORMAL))
		{
			BDM_GoUp();
			return;
		}
	}
	else
	{
		/* at the root: nothing above */
		UIK_RoundRect(UIK_RR_FIELD, r.x, r.y, r.w, r.h, uik_theme.fieldBg, NULL);
		UIK_Text(r.x + r.w * 0.5f, r.y + r.h * 0.5f, "Up", UIK_TEXT_NORMAL, uik_theme.textDim,
		         UIK_ALIGN_CENTER | UIK_VCENTER);
	}
	UIK_PushClip(r.x + r.w + 8.0f, 0.0f, x1 - 190.0f - (r.x + r.w + 8.0f), 30.0f);
	UIK_Text(r.x + r.w + 8.0f, 19.0f, bdm_dir, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	UIK_PopClip();

	r.w = 70.0f;
	r.x = x1 - r.w;
	if (UIK_Button("Options", &r, UIK_TEXT_NORMAL))
	{
		BEUI_OpenSettingsAt("Demo playback");
		return;
	}
	r.w = 100.0f;
	r.x -= r.w + 4.0f;
	if (UIK_Button("Reset position", &r, UIK_TEXT_NORMAL))
	{
		trap_Cvar_Set("ui_lastDemo", "");
		BDM_Select(0);
	}

	/* row 2: search */
	y = 34.0f;
	r.x = x0;
	r.y = y;
	r.w = x1 - x0;
	r.h = BDM_CTRL_H;
	UIK_SearchField("search", bdm.search, sizeof(bdm.search), &r, "Search demo name   (Ctrl+F or /)");
	if (slashFocus && bdm.search[0] && bdm.search[strlen(bdm.search) - 1] == '/')
	{
		/* the '/' that moved the focus is not part of the search */
		bdm.search[strlen(bdm.search) - 1] = 0;
	}
	if (strcmp(bdm.search, bdm.appliedSearch))
	{
		BDM_FillList();
		BDM_Select(0);
	}
	y += BDM_CTRL_H + 6.0f;

	/* table */
	prevSortCol = bdm.table.sortColumn;
	prevSortDesc = bdm.table.sortDesc;
	r.x = x0;
	r.y = y;
	r.w = x1 - x0;
	r.h = 446.0f - y;
	if (BDM_CardOn())
	{
		uikRect_t card;

		card.w = (x1 - x0) * 0.4f;
		if (card.w < 220.0f)
		{
			card.w = 220.0f;
		}
		if (card.w > 300.0f)
		{
			card.w = 300.0f;
		}
		card.x = x1 - card.w;
		card.y = r.y;
		card.h = 476.0f - r.y;   /* down to the bottom of BACK: PLAY is on that line */
		r.w -= card.w + 6.0f;
		BDM_CardDraw(&card);
	}
	UIK_RoundRect(UIK_RR_PANEL, r.x, r.y, r.w, r.h, uik_theme.panelBg, NULL);
	UIK_SetMatch(bdm.appliedSearch);
	UIK_Table("demos", &r, bdm_columns, ARRAY_LEN(bdm_columns), bdm.numShown, BDM_ROW_H,
	          BDM_Cell, NULL, &bdm.table);
	UIK_SetMatch(NULL);
	if (!bdm.numShown)
	{
		UIK_Text((r.x + r.x + r.w) * 0.5f, r.y + 40.0f,
		         bdm.search[0] ? "No demos matching your search" : "No demos found",
		         UIK_TEXT_NORMAL, uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
	}

	if (bdm.table.sortChanged)
	{
		/* Name header: none -> A-Z -> Z-A -> none */
		if (prevSortCol == BDM_COL_NAME && prevSortDesc)
		{
			bdm.sort = 0;
		}
		else if (prevSortCol == BDM_COL_NAME)
		{
			bdm.sort = 2;
		}
		else
		{
			bdm.sort = 1;
		}
		trap_Cvar_Set("ui_demoSort", va("%i", bdm.sort));
		BDM_SortToTable();
		BDM_FillList();
		BDM_Select(0);
	}
	else if (bdm.table.activated >= 0)
	{
		BDM_Activate(bdm.table.activated);
		return;
	}

	/* footer */
	r.x = x0;
	r.y = 452.0f;
	r.w = 80.0f;
	r.h = 20.0f;
	if (UIK_Button("BACK", &r, UIK_TEXT_LARGE))
	{
		BDM_SaveLevel();
		UIK_PopScreen();
		return;
	}

	/* PLAY / OPEN: at the bottom of the card, on the line of BACK (the corner without the card) */
	r.y = 452.0f;
	r.h = 20.0f;
	if (BDM_CardOn())
	{
		float cw = (x1 - x0) * 0.4f;

		cw = cw < 220.0f ? 220.0f : cw > 300.0f ? 300.0f : cw;
		r.x = x1 - cw + 4.0f;
		r.w = cw - 8.0f;
	}
	else
	{
		r.w = 100.0f;
		r.x = x1 - r.w;
	}
	if (UIK_Button(canPlay && bdm_shown[bdm.table.selected]->type != BDM_TYPE_DEMO ? "OPEN" : "PLAY", &r, UIK_TEXT_LARGE)
	        && canPlay)
	{
		BDM_Activate(bdm.table.selected);
		return;
	}
}

static const uikScreen_t beui_demosScreen =
{
	"demos",
	BDM_Init,
	BDM_Draw,
	BDM_Shutdown,
	NULL,
	UIK_SCR_FULLSCREEN
};

void BEUI_OpenDemos(void)
{
	UIK_PushScreen(&beui_demosScreen, qfalse);
}
