/*
===========================================================================
beui_demos.c - demo browser of the new menu

  row 1: DEMOS [Up] demos/sub/dir                       [Reset position] [Options]
  row 2: [search........................................................  x]
  row 3: (All) (Today) (Yesterday) (7 days) (30 days) (Range)      Sort [....v]
  table: folders first, then demos; Date | Name (map, server) | Type
  [BACK]  N of M demos                                                  [PLAY]

Dates come from the demo name only, as XQ3E writes it (cl_autoRecordDemo
and record without a name):
  Dec-01-2026_20.08.02-92.38.139.65.27977-oxodm68.dm_68
  demo-Dec-02-2026_16.46.30.dm_68
A demo with another name has no date: it is last when sorted by date and
hidden while a date filter is on.

Sort (ui_demoSort): 0 none, 1 name A-Z, 2 name Z-A, 3 newest first, 4 oldest
first. By date the demos are split by day, a click on the day row shows only
that day. Filter (ui_demoDateFilter): 0 all, 1 today, 2 yesterday, 3 last 7
days, 4 last 30 days; a range picked in the calendar (Range) is kept only
while the game runs.

Servers (ui_demoSource): bits of the hidden ones, 0 all; 1 hides internet
demos (no "localhost" in the name), 2 hides localhost ones. The server is taken
from the demo name too:
  Dec-02-2026_16.22.37-localhost-bloodister.dm_68

Kept from the classic menu (ui_demo2.c):
  - folders, ".." and Backspace go up; the position in each folder level is
    remembered while going down and back up;
  - the last played demo (ui_lastDemo) is selected again on opening,
    "Reset position" forgets it;
  - sort (ui_demoSort, also by the Date and Name column headers), name filter.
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

#define BDM_TABLE_Y      76.0f   /* top of the table and the card */
#define BDM_TABLE_BOTTOM 446.0f

#define BDM_TYPE_DEMO    0
#define BDM_TYPE_DIR     1
#define BDM_TYPE_UP      2
#define BDM_TYPE_DAY     3       /* day row of the date sort: day, len = demos in it */

/* ui_demoSort */
#define BDM_SORT_NONE      0
#define BDM_SORT_NAME      1
#define BDM_SORT_NAME_DESC 2
#define BDM_SORT_NEW       3
#define BDM_SORT_OLD       4
#define BDM_SORT_DEFAULT   BDM_SORT_NEW

/* ui_demoDateFilter, BDM_FILTER_RANGE only in bdm_filter */
#define BDM_FILTER_ALL     0
#define BDM_FILTER_TODAY   1
#define BDM_FILTER_YEST    2
#define BDM_FILTER_7       3
#define BDM_FILTER_30      4
#define BDM_FILTER_RANGE   5
#define BDM_FILTER_PRESETS 5

/* ui_demoSource: bits of the hidden servers, 0 all shown */
#define BDM_SOURCE_NET     1
#define BDM_SOURCE_LOCAL   2
#define BDM_SOURCE_BITS    (BDM_SOURCE_NET | BDM_SOURCE_LOCAL)

#define BDM_NO_DAY         (-1)

int UI_cstricmp(const char* src, const char* dst);   /* ui_demo2.c */

typedef struct
{
	const char* name;      /* in bdm_names */
	int         len;
	int         type;      /* BDM_TYPE_* */
	int         day;       /* days since 1970-01-01 from the name, BDM_NO_DAY none */
	int         secs;      /* time of the day, s */
	int         rest;      /* name after the date (server-map), offset in name */
} beuiDemoEntry_t;

typedef struct
{
	uikTableState_t table;
	char            search[64];
	char            appliedSearch[64];
	int             numEntries;
	int             numShown;
	int             numDemos;          /* demos in the folder */
	int             numDemosShown;
	int             sort;              /* BDM_SORT_* */
	int             source;            /* hidden BDM_SOURCE_* bits, 0 all shown */
	int             today;             /* day number of today */
	qboolean        dateColDirty;      /* list changed: measure the Date column again */
	int             sizeFor;           /* entry index the size below is for */
	int             size;              /* bytes, < 0 unknown */
} beuiDemosScreen_t;

static beuiDemosScreen_t bdm;

/* kept between openings, like the classic menu */
static char             bdm_dir[256] = "demos";
static int              bdm_level;
static int              bdm_levelPos[BDM_MAX_LEVELS][2];   /* selected, scroll row */
static int              bdm_filter = -1;                    /* BDM_FILTER_*, -1 not read yet */
static int              bdm_rangeFrom;                      /* BDM_FILTER_RANGE: days, both included */
static int              bdm_rangeTo;

static char             bdm_names[BDM_NAMEBUF];
static beuiDemoEntry_t  bdm_entries[BDM_MAX_FILES];
static beuiDemoEntry_t  bdm_days[BDM_MAX_FILES];
static beuiDemoEntry_t* bdm_shown[BDM_MAX_FILES * 2];

/* the width of Date follows its text (BDM_DateColumnWidth) */
static uikColumn_t bdm_columns[] =
{
	{ "Date",  40.0f, UIK_COL_DESC_FIRST },
	{ "Name",   0.0f, 0 },
	{ "Type",  46.0f, UIK_COL_NOSORT | UIK_COL_RIGHT },
};

#define BDM_COL_DATE 0
#define BDM_COL_NAME 1
#define BDM_COL_TYPE 2
#define BDM_CELL_PAD 4.0f    /* text inset of a table cell (UIK_TableCellText) */

static const char* const bdm_monthNames[12] =
{
	"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
};
static const char* const bdm_monthFull[12] =
{
	"January", "February", "March", "April", "May", "June",
	"July", "August", "September", "October", "November", "December"
};
static const char* const bdm_weekdays[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };

/* --------------------------------------------------------------------- */
/* card                                                                  */
/* --------------------------------------------------------------------- */

#define BDM_CARD_CACHE   16
#define BDM_SCAN_DELAY   250     /* ms after the selection stops */
#define BDM_SCAN_BUDGET  4       /* ms of each frame */

typedef struct
{
	char      path[BDS_MAX_PATH];
	int       size;
	bdsInfo_t info;
	int       used;              /* for replacing the oldest */
} bdmCard_t;

typedef struct
{
	char         path[BDS_MAX_PATH];   /* selected demo, "" none */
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

/* --------------------------------------------------------------------- */
/* dates                                                                 */
/* --------------------------------------------------------------------- */

/* days since 1970-01-01 of a date (month 1..12), proleptic Gregorian */
static int BDM_DayNum(int y, int m, int d)
{
	int era, yoe, doy, doe;

	y -= m <= 2;
	era = (y >= 0 ? y : y - 399) / 400;
	yoe = y - era * 400;
	doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
	doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
	return era * 146097 + doe - 719468;
}

/* date of a day number (month 1..12) */
static void BDM_DayDate(int z, int* y, int* m, int* d)
{
	int era, doe, yoe, doy, mp;

	z += 719468;
	era = (z >= 0 ? z : z - 146096) / 146097;
	doe = z - era * 146097;
	yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	mp = (5 * doy + 2) / 153;
	*d = doy - (153 * mp + 2) / 5 + 1;
	*m = mp < 10 ? mp + 3 : mp - 9;
	*y = yoe + era * 400 + (*m <= 2);
}

/* 0 Sunday .. 6 Saturday */
static int BDM_WeekDay(int day)
{
	int w = (day + 4) % 7;   /* 1970-01-01 was a Thursday */
	return w < 0 ? w + 7 : w;
}

static int BDM_Today(void)
{
	qtime_t qt;

	trap_RealTime(&qt);
	return BDM_DayNum(qt.tm_year + 1900, qt.tm_mon + 1, qt.tm_mday);
}

static qboolean BDM_Digits(const char* s, int n, int* out)
{
	int v = 0;

	while (n--)
	{
		if (*s < '0' || *s > '9')
		{
			return qfalse;
		}
		v = v * 10 + (*s++ - '0');
	}
	*out = v;
	return qtrue;
}

/*
Date of an XQ3E demo name: "[demo-]Mmm-DD-YYYY_HH.MM.SS[-server-map].dm_NN".
Sets day, secs and rest of e; day BDM_NO_DAY when the name is another.
*/
static void BDM_ParseDate(beuiDemoEntry_t* e)
{
	const char* s = e->name;
	int         mon, d, y, hh, mm, ss;

	e->day = BDM_NO_DAY;
	e->secs = 0;
	e->rest = 0;
	if (!Q_stricmpn(s, "demo-", 5))
	{
		s += 5;
	}
	for (mon = 0; mon < 12; mon++)
	{
		if (!Q_stricmpn(s, bdm_monthNames[mon], 3))
		{
			break;
		}
	}
	if (mon == 12 || s[3] != '-' || s[6] != '-' || s[11] != '_' || s[14] != '.' || s[17] != '.' ||
	        !BDM_Digits(s + 4, 2, &d) || !BDM_Digits(s + 7, 4, &y) || !BDM_Digits(s + 12, 2, &hh) ||
	        !BDM_Digits(s + 15, 2, &mm) || !BDM_Digits(s + 18, 2, &ss))
	{
		return;
	}
	if (d < 1 || d > 31 || hh > 23 || mm > 59 || ss > 60 || (s[20] && s[20] != '-' && s[20] != '.'))
	{
		return;
	}
	e->day = BDM_DayNum(y, mon + 1, d);
	e->secs = hh * 3600 + mm * 60 + ss;
	e->rest = (int)(s + 20 - e->name) + (s[20] == '-' ? 1 : 0);
}

/* "Today", "Yesterday", "Mon 30 Nov", "Mon 30 Nov 2025" (another year) */
static const char* BDM_DayLabel(int day)
{
	int y, m, d, ty, tm, td;

	if (day == bdm.today)
	{
		return "Today";
	}
	if (day == bdm.today - 1)
	{
		return "Yesterday";
	}
	BDM_DayDate(day, &y, &m, &d);
	BDM_DayDate(bdm.today, &ty, &tm, &td);
	if (y != ty)
	{
		return va("%s %d %s %d", bdm_weekdays[BDM_WeekDay(day)], d, bdm_monthNames[m - 1], y);
	}
	return va("%s %d %s", bdm_weekdays[BDM_WeekDay(day)], d, bdm_monthNames[m - 1]);
}

/* "30 Nov", "30 Nov 2025" (another year) */
static const char* BDM_ShortDay(int day)
{
	int y, m, d, ty, tm, td;

	BDM_DayDate(day, &y, &m, &d);
	BDM_DayDate(bdm.today, &ty, &tm, &td);
	if (y != ty)
	{
		return va("%d %s %d", d, bdm_monthNames[m - 1], y);
	}
	return va("%d %s", d, bdm_monthNames[m - 1]);
}

/* days of the current filter (both included); qfalse - all demos */
static qboolean BDM_FilterDays(int* from, int* to)
{
	switch (bdm_filter)
	{
		case BDM_FILTER_TODAY:
			*from = *to = bdm.today;
			return qtrue;
		case BDM_FILTER_YEST:
			*from = *to = bdm.today - 1;
			return qtrue;
		case BDM_FILTER_7:
			*from = bdm.today - 6;
			*to = bdm.today;
			return qtrue;
		case BDM_FILTER_30:
			*from = bdm.today - 29;
			*to = bdm.today;
			return qtrue;
		case BDM_FILTER_RANGE:
			*from = bdm_rangeFrom;
			*to = bdm_rangeTo;
			return qtrue;
		default:
			return qfalse;
	}
}

static qboolean BDM_SortByDate(void)
{
	return bdm.sort == BDM_SORT_NEW || bdm.sort == BDM_SORT_OLD;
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
		bdm_entries[0].day = BDM_NO_DAY;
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
			bdm_entries[bdm.numEntries].day = BDM_NO_DAY;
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
				BDM_ParseDate(&bdm_entries[bdm.numEntries]);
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
	if (BDM_SortByDate() && ea->type == BDM_TYPE_DEMO)
	{
		/* demos without a date last, both ways */
		if ((ea->day == BDM_NO_DAY) != (eb->day == BDM_NO_DAY))
		{
			return ea->day == BDM_NO_DAY ? 1 : -1;
		}
		r = ea->day != eb->day ? ea->day - eb->day : ea->secs - eb->secs;
		if (r)
		{
			return bdm.sort == BDM_SORT_NEW ? -r : r;
		}
	}
	r = UI_cstricmp(ea->name, eb->name);
	return bdm.sort == BDM_SORT_NAME_DESC ? -r : r;
}

/* date sort: a day row before the demos of each day */
static void BDM_AddDayRows(void)
{
	static beuiDemoEntry_t* list[BDM_MAX_FILES];
	beuiDemoEntry_t*        day = NULL;
	int                     n = bdm.numShown;
	int                     numDays = 0;
	int                     i;

	memcpy(list, bdm_shown, n * sizeof(list[0]));
	bdm.numShown = 0;
	for (i = 0; i < n; i++)
	{
		beuiDemoEntry_t* e = list[i];

		if (e->type == BDM_TYPE_DEMO && (!day || day->day != e->day))
		{
			day = &bdm_days[numDays++];
			day->name = "";
			day->len = 0;
			day->type = BDM_TYPE_DAY;
			day->day = e->day;
			day->secs = 0;
			day->rest = 0;
			bdm_shown[bdm.numShown++] = day;
		}
		if (e->type == BDM_TYPE_DEMO)
		{
			day->len++;
		}
		bdm_shown[bdm.numShown++] = e;
	}
}

/* "localhost" as a whole part of the name: "-localhost-", "localhost-", "-localhost." */
static qboolean BDM_IsLocal(const beuiDemoEntry_t* e)
{
	const char* s = e->name;

	while ((s = Q_stristr(s, "localhost")) != NULL)
	{
		if ((s == e->name || s[-1] == '-' || s[-1] == '_') && (s[9] == '-' || s[9] == '_' || s[9] == '.'))
		{
			return qtrue;
		}
		s += 9;
	}
	return qfalse;
}

static void BDM_FillList(void)
{
	char     clean[256];
	int      i;
	int      from = 0;
	int      to = 0;
	qboolean byDays;

	bdm.today = BDM_Today();
	byDays = BDM_FilterDays(&from, &to);
	bdm.numShown = 0;
	bdm.numDemos = 0;
	bdm.numDemosShown = 0;
	for (i = 0; i < bdm.numEntries; i++)
	{
		beuiDemoEntry_t* e = &bdm_entries[i];

		if (e->type == BDM_TYPE_DEMO)
		{
			bdm.numDemos++;
			if (byDays && (e->day == BDM_NO_DAY || e->day < from || e->day > to))
			{
				continue;
			}
			if (bdm.source & (BDM_IsLocal(e) ? BDM_SOURCE_LOCAL : BDM_SOURCE_NET))
			{
				continue;
			}
		}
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
		if (e->type == BDM_TYPE_DEMO)
		{
			bdm.numDemosShown++;
		}
		bdm_shown[bdm.numShown++] = e;
	}

	if (bdm.sort && bdm.numShown > 1)
	{
		qsort(bdm_shown, bdm.numShown, sizeof(bdm_shown[0]), BDM_Compare);
	}
	if (BDM_SortByDate())
	{
		BDM_AddDayRows();
	}
	bdm.dateColDirty = qtrue;
	Q_strncpyz(bdm.appliedSearch, bdm.search, sizeof(bdm.appliedSearch));
	bdm.sizeFor = -1;
}

/* --------------------------------------------------------------------- */
/* position                                                              */
/* --------------------------------------------------------------------- */

static void BDM_Select(int row)
{
	float view = BDM_TABLE_BOTTOM - BDM_TABLE_Y - UIK_TABLE_HEADER_H;   /* the table body */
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
	/* UIK_CvarSet: with be_menuOverrides it is kept in beconfigs/menu.cfg too */
	UIK_CvarSet("ui_lastDemo", bdm_playPath);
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

/* selects the first demo of the list (after "..", folders, day row) */
static void BDM_SelectFirstDemo(void)
{
	int i;

	for (i = 0; i < bdm.numShown; i++)
	{
		if (bdm_shown[i]->type == BDM_TYPE_DEMO)
		{
			BDM_Select(i);
			return;
		}
	}
	BDM_Select(0);
}

/* date filter: preset (saved) or the range from .. to (BDM_FILTER_RANGE) */
static void BDM_SetFilter(int filter, int from, int to)
{
	bdm_filter = filter;
	if (filter == BDM_FILTER_RANGE)
	{
		bdm_rangeFrom = from < to ? from : to;
		bdm_rangeTo = from < to ? to : from;
	}
	else
	{
		UIK_CvarSet("ui_demoDateFilter", va("%i", filter));
	}
	BDM_FillList();
	BDM_SelectFirstDemo();
}

static void BDM_Activate(int row)
{
	const beuiDemoEntry_t* e;

	if (row < 0 || row >= bdm.numShown)
	{
		return;
	}
	e = bdm_shown[row];
	if (e->type == BDM_TYPE_DAY)
	{
		/* only this day */
		if (e->day != BDM_NO_DAY)
		{
			BDM_SetFilter(BDM_FILTER_RANGE, e->day, e->day);
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		}
	}
	else if (e->type == BDM_TYPE_UP)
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
	char                   path[BDS_MAX_PATH];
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
	char             base[BDS_MAX_PATH];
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
	if (e && e->type == BDM_TYPE_DAY)
	{
		const float cx = r->x + r->w * 0.5f;
		const float cy = r->y + r->h * 0.5f;

		UIK_Text(cx, cy - 16.0f, e->day == BDM_NO_DAY ? "No date in the name" : BDM_DayLabel(e->day),
		         UIK_TEXT_LARGE, uik_theme.title, UIK_ALIGN_CENTER | UIK_VCENTER);
		UIK_Text(cx, cy, va("%d demo%s", e->len, e->len == 1 ? "" : "s"), UIK_TEXT_NORMAL, uik_theme.text,
		         UIK_ALIGN_CENTER | UIK_VCENTER);
		if (e->day != BDM_NO_DAY)
		{
			UIK_Text(cx, cy + 16.0f, "Click the day to show only it", UIK_TEXT_SMALL, uik_theme.textDim,
			         UIK_ALIGN_CENTER | UIK_VCENTER);
		}
		return;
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

/* text of the Date cell of a demo: "16:46" by day rows, else "30 Nov 16:46"; "" no date */
static void BDM_DateText(const beuiDemoEntry_t* e, char* buf, int size)
{
	buf[0] = 0;
	if (e->type != BDM_TYPE_DEMO || e->day == BDM_NO_DAY)
	{
		return;
	}
	if (!BDM_SortByDate())
	{
		/* no day rows: the day too (own buffer: va has only two) */
		Q_strncpyz(buf, e->day == bdm.today ? "Today" : e->day == bdm.today - 1 ? "Yest." : BDM_ShortDay(e->day), size);
		Q_strcat(buf, size, " ");
	}
	Q_strcat(buf, size, va("%02d:%02d", e->secs / 3600, (e->secs / 60) % 60));
}

/* Date column: as wide as its widest text and the header (title + sort arrow) */
static void BDM_DateColumnWidth(void)
{
	char  text[48];
	float w = UIK_TextWidth("Date", UIK_TEXT_SMALL) + 14.0f;
	float tw;
	int   i;

	if (!bdm.dateColDirty)
	{
		return;
	}
	bdm.dateColDirty = qfalse;

	for (i = 0; i < bdm.numShown; i++)
	{
		BDM_DateText(bdm_shown[i], text, sizeof(text));
		if (text[0])
		{
			tw = UIK_TextWidth(text, UIK_TEXT_SMALL);
			if (tw > w)
			{
				w = tw;
			}
		}
	}
	/* the inset on the left, a small gap before Name, the clip of the cell */
	bdm_columns[BDM_COL_DATE].width = (float)(int)(w + BDM_CELL_PAD * 2.0f + 2.0f + 0.99f);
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
	/* day rows, folders, "..": over the whole row, BDM_DrawWideRows */
	if (e->type != BDM_TYPE_DEMO)
	{
		return;
	}
	Vector4Copy(uik_theme.text, c);

	switch (col)
	{
		case BDM_COL_DATE:
			BDM_DateText(e, name, sizeof(name));
			UIK_TableCellText(cell, name, selected ? uik_theme.text : uik_theme.textDim, 0);
			break;

		case BDM_COL_NAME:
			if (e->day != BDM_NO_DAY)
			{
				/* "server-map": the map, then the server dimmed */
				char  server[128];
				char* dash;
				int   restLen = BDM_BaseLen(e) - e->rest;

				Q_strncpyz(name, e->name + e->rest, sizeof(name));
				if (restLen < 0)
				{
					restLen = 0;
				}
				if (restLen < (int)sizeof(name))
				{
					name[restLen] = 0;
				}
				if (!name[0])
				{
					/* "demo-<date>": record without a name */
					UIK_TableCellText(cell, "record", uik_theme.textDim, 0);
					break;
				}
				/* the server has no '-', the map may have: split at the first one */
				server[0] = 0;
				dash = strchr(name, '-');
				if (dash && dash[1])
				{
					*dash = 0;
					Q_strncpyz(server, name, sizeof(server));
					memmove(name, dash + 1, strlen(dash + 1) + 1);
				}
				UIK_TableCellText(cell, name, c, UIK_COL_MATCH);
				if (server[0])
				{
					UIK_Text(cell->x + BDM_CELL_PAD + UIK_TextWidth(name, UIK_TEXT_SMALL) + 8.0f, cell->y + cell->h * 0.5f,
					         server, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER | UIK_MATCH);
				}
				break;
			}
			Q_strncpyz(name, e->name, sizeof(name));
			if (BDM_BaseLen(e) < (int)sizeof(name))
			{
				name[BDM_BaseLen(e)] = 0;
			}
			UIK_TableCellText(cell, name, c, UIK_COL_MATCH);
			break;

		case BDM_COL_TYPE:
			if (BDM_BaseLen(e) < e->len)
			{
				UIK_TableCellText(cell, e->name + BDM_BaseLen(e) + 1, uik_theme.textDim, UIK_COL_RIGHT);
			}
			break;
	}
}

/*
Rows that are not demos, drawn over the table after it (its cells clip to
their column, these rows do not fit one):
  day:     "Yesterday                                                   16"
  folder:  [] name/                                              folder
The geometry is the one of UIK_Table: header, then rows of BDM_ROW_H.
*/
static void BDM_DrawWideRows(const uikRect_t* r)
{
	const float left = r->x + BDM_CELL_PAD;
	const float right = r->x + r->w - UIK_SCROLLBAR_SPACE;           /* end of the Type column */
	const float typeX = right - bdm_columns[BDM_COL_TYPE].width;
	const float top = r->y + UIK_TABLE_HEADER_H;
	char        name[256];
	int         first;
	int         last;
	int         i;

	first = (int)(bdm.table.scroll / BDM_ROW_H);
	last = (int)((bdm.table.scroll + r->h - UIK_TABLE_HEADER_H) / BDM_ROW_H) + 1;
	if (first < 0)
	{
		first = 0;
	}
	if (last > bdm.numShown)
	{
		last = bdm.numShown;
	}

	UIK_PushClip(r->x, top, right - r->x, r->h - UIK_TABLE_HEADER_H);
	for (i = first; i < last; i++)
	{
		const beuiDemoEntry_t* e = bdm_shown[i];
		const qboolean         selected = (i == bdm.table.selected) ? qtrue : qfalse;
		const float            cy = top + i * BDM_ROW_H - bdm.table.scroll + BDM_ROW_H * 0.5f;

		if (e->type == BDM_TYPE_DAY)
		{
			const char* label = e->day == BDM_NO_DAY ? "No date" : BDM_DayLabel(e->day);
			const char* count = va("%d", e->len);

			UIK_Text(left, cy, label, UIK_TEXT_SMALL, UIK_HOT(selected, uik_theme.title), UIK_VCENTER);
			UIK_Text(right - BDM_CELL_PAD, cy, count, UIK_TEXT_SMALL, uik_theme.textDim, UIK_ALIGN_RIGHT | UIK_VCENTER);
		}
		else if (e->type == BDM_TYPE_DIR || e->type == BDM_TYPE_UP)
		{
			const float* color = UIK_HOT(selected, uik_theme.accent);

			BDM_Folder(left + 4.0f, cy, UIK_HOT(selected, uik_theme.textDim));
			Q_strncpyz(name, e->name, sizeof(name));
			Q_strcat(name, sizeof(name), "^7/");
			UIK_PushClip(left, top, typeX - left - 4.0f, r->h - UIK_TABLE_HEADER_H);
			UIK_Text(left + 12.0f, cy, name, UIK_TEXT_SMALL, color, UIK_VCENTER | UIK_MATCH);
			UIK_PopClip();
			if (e->type == BDM_TYPE_DIR)
			{
				UIK_Text(right - BDM_CELL_PAD, cy, "folder", UIK_TEXT_SMALL, uik_theme.textDim, UIK_ALIGN_RIGHT | UIK_VCENTER);
			}
		}
	}
	UIK_PopClip();
}

/* --------------------------------------------------------------------- */
/* screen                                                                */
/* --------------------------------------------------------------------- */

/* --------------------------------------------------------------------- */
/* calendar: the Range chip                                              */
/* --------------------------------------------------------------------- */

#define BDC_CELL_W  26.0f
#define BDC_CELL_H  20.0f
#define BDC_PAD     8.0f
#define BDC_W       (BDC_CELL_W * 7.0f + BDC_PAD * 2.0f)
#define BDC_H       (BDC_PAD + 18.0f + 6.0f + 12.0f + BDC_CELL_H * 6.0f + 6.0f + 14.0f + 6.0f + 18.0f + BDC_PAD)

typedef struct
{
	int   year;
	int   month;        /* 1..12 */
	int   first;        /* day number of the 1st */
	int   numDays;
	int   counts[31];   /* demos of each day of the month */
	int   pickA;        /* first picked day, BDM_NO_DAY none */
	int   pickB;
	int   openTime;
	float x;
	float y;
} bdmCalendar_t;

static bdmCalendar_t bdc;

static void BDC_SetMonth(int year, int month)
{
	int i;

	if (month < 1)
	{
		month = 12;
		year--;
	}
	else if (month > 12)
	{
		month = 1;
		year++;
	}
	bdc.year = year;
	bdc.month = month;
	bdc.first = BDM_DayNum(year, month, 1);
	bdc.numDays = (month == 12 ? BDM_DayNum(year + 1, 1, 1) : BDM_DayNum(year, month + 1, 1)) - bdc.first;
	memset(bdc.counts, 0, sizeof(bdc.counts));
	for (i = 0; i < bdm.numEntries; i++)
	{
		const int d = bdm_entries[i].day - bdc.first;
		if (bdm_entries[i].type == BDM_TYPE_DEMO && bdm_entries[i].day != BDM_NO_DAY && d >= 0 && d < bdc.numDays)
		{
			bdc.counts[d]++;
		}
	}
}

/* demos of the folder from .. to */
static int BDC_Count(int from, int to)
{
	int i, n = 0;

	for (i = 0; i < bdm.numEntries; i++)
	{
		const beuiDemoEntry_t* e = &bdm_entries[i];
		if (e->type == BDM_TYPE_DEMO && e->day != BDM_NO_DAY && e->day >= from && e->day <= to)
		{
			n++;
		}
	}
	return n;
}

static void BDC_Apply(void)
{
	if (bdc.pickA != BDM_NO_DAY)
	{
		BDM_SetFilter(BDM_FILTER_RANGE, bdc.pickA, bdc.pickB != BDM_NO_DAY ? bdc.pickB : bdc.pickA);
	}
	UIK_ModalClose();
	trap_S_StartLocalSound(menu_in_sound, CHAN_LOCAL_SOUND);
}

static void BDC_Close(void)
{
	UIK_ModalClose();
	trap_S_StartLocalSound(menu_out_sound, CHAN_LOCAL_SOUND);
}

static void BDC_Draw(void)
{
	static const vec4_t bg = { 0.02f, 0.02f, 0.03f, 0.92f };
	vec4_t      dim;
	vec4_t      edge;
	uikRect_t   r;
	const float x = bdc.x;
	const float y = bdc.y;
	float       gy;
	int         hover = BDM_NO_DAY;
	int         lo;
	int         hi;
	int         ty, tm, td;
	int         k;
	char        info[96];

	UIK_NavModalBegin();
	UIK_SetInputBlocked(qfalse);
	UIK_PushId("dcal");

	if (UI_BlurAvailable())
	{
		UIK_RoundBlur(UIK_RR_PANEL, x, y, BDC_W, BDC_H, ui_menuBlur.value * 2.0f, 1.0f);
	}
	UIK_RoundRect(UIK_RR_PANEL, x, y, BDC_W, BDC_H, bg, uik_theme.panelBorder);

	/* month: < December 2026 >; no months after the current one */
	BDM_DayDate(bdm.today, &ty, &tm, &td);
	r.x = x + BDC_PAD;
	r.y = y + BDC_PAD;
	r.w = 20.0f;
	r.h = 18.0f;
	if (UIK_Button("<", &r, UIK_TEXT_NORMAL))
	{
		BDC_SetMonth(bdc.year, bdc.month - 1);
	}
	r.x = x + BDC_W - BDC_PAD - r.w;
	if (bdc.year * 12 + bdc.month < ty * 12 + tm)
	{
		if (UIK_Button(">", &r, UIK_TEXT_NORMAL))
		{
			BDC_SetMonth(bdc.year, bdc.month + 1);
		}
	}
	UIK_Text(x + BDC_W * 0.5f, r.y + r.h * 0.5f, va("%s %d", bdm_monthFull[bdc.month - 1], bdc.year), UIK_TEXT_NORMAL,
	         uik_theme.title, UIK_ALIGN_CENTER | UIK_VCENTER);

	/* week days, Monday first */
	gy = y + BDC_PAD + 18.0f + 6.0f;
	for (k = 0; k < 7; k++)
	{
		UIK_Text(x + BDC_PAD + BDC_CELL_W * (k + 0.5f), gy + 6.0f, bdm_weekdays[(k + 1) % 7], UIK_TEXT_SMALL,
		         k >= 5 ? uik_theme.title : uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
	}
	gy += 12.0f;

	/* the day under the mouse shows the range before the second click */
	for (k = 0; k < bdc.numDays; k++)
	{
		const int cell = (BDM_WeekDay(bdc.first) + 6) % 7 + k;
		r.x = x + BDC_PAD + BDC_CELL_W * (cell % 7);
		r.y = gy + BDC_CELL_H * (cell / 7);
		r.w = BDC_CELL_W;
		r.h = BDC_CELL_H;
		if (bdc.first + k <= bdm.today && UIK_Hover(UIK_Id(va("d%i", k)), &r))
		{
			hover = bdc.first + k;
		}
	}
	lo = bdc.pickA;
	hi = bdc.pickB != BDM_NO_DAY ? bdc.pickB : (hover != BDM_NO_DAY && lo != BDM_NO_DAY ? hover : lo);
	if (lo > hi)
	{
		k = lo;
		lo = hi;
		hi = k;
	}

	Vector4Set(dim, uik_theme.textDim[0], uik_theme.textDim[1], uik_theme.textDim[2], uik_theme.textDim[3] * 0.4f);
	Vector4Set(edge, uik_theme.accent[0], uik_theme.accent[1], uik_theme.accent[2], 0.55f);
	for (k = 0; k < bdc.numDays; k++)
	{
		const int      day = bdc.first + k;
		const int      cell = (BDM_WeekDay(bdc.first) + 6) % 7 + k;
		const qboolean future = day > bdm.today ? qtrue : qfalse;
		const qboolean inRange = (lo != BDM_NO_DAY && day >= lo && day <= hi) ? qtrue : qfalse;
		const qboolean isEdge = (inRange && (day == lo || day == hi)) ? qtrue : qfalse;
		const uikId_t  id = UIK_Id(va("d%i", k));
		const float*   color;

		r.x = x + BDC_PAD + BDC_CELL_W * (cell % 7);
		r.y = gy + BDC_CELL_H * (cell / 7);
		r.w = BDC_CELL_W;
		r.h = BDC_CELL_H;

		if (inRange && !isEdge)
		{
			UIK_FillRect(r.x, r.y + 1.0f, r.w, r.h - 2.0f, uik_theme.accentBg);
		}
		else if (isEdge)
		{
			UIK_RoundRect(UIK_RR_FIELD, r.x + 1.0f, r.y + 1.0f, r.w - 2.0f, r.h - 2.0f, edge, uik_theme.highlight);
		}
		else if (day == hover)
		{
			UIK_RoundRect(UIK_RR_FIELD, r.x + 1.0f, r.y + 1.0f, r.w - 2.0f, r.h - 2.0f, uik_theme.rowHover, NULL);
		}
		if (day == bdm.today && !isEdge)
		{
			UIK_RoundRect(UIK_RR_FIELD, r.x + 1.0f, r.y + 1.0f, r.w - 2.0f, r.h - 2.0f, NULL, uik_theme.textDim);
		}

		color = future ? dim : (isEdge || day == hover) ? uik_theme.highlight :
		        bdc.counts[k] ? uik_theme.text : uik_theme.textDim;
		UIK_Text(r.x + r.w * 0.5f, r.y + r.h * 0.5f - (bdc.counts[k] ? 2.0f : 0.0f), va("%d", k + 1), UIK_TEXT_SMALL, color,
		         UIK_ALIGN_CENTER | UIK_VCENTER);
		if (bdc.counts[k])
		{
			/* a dot: the day has demos */
			UIK_RoundRect(UIK_RR_KNOB, r.x + r.w * 0.5f - 1.5f, r.y + r.h - 6.0f, 3.0f, 3.0f,
			              isEdge ? uik_theme.highlight : uik_theme.accent, NULL);
			UIK_TooltipArea(&r, va("%d demo%s", bdc.counts[k], bdc.counts[k] == 1 ? "" : "s"));
		}

		if (!future && UIK_Click(id, &r))
		{
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
			if (UIK_LastClickDouble())
			{
				/* double click: only this day */
				bdc.pickA = bdc.pickB = day;
				BDC_Apply();
				UIK_PopId();
				return;
			}
			if (bdc.pickA == BDM_NO_DAY || bdc.pickB != BDM_NO_DAY)
			{
				bdc.pickA = day;
				bdc.pickB = BDM_NO_DAY;
			}
			else
			{
				bdc.pickB = day;
			}
		}
	}

	/* what is picked */
	gy += BDC_CELL_H * 6.0f + 6.0f;
	if (lo == BDM_NO_DAY)
	{
		Q_strncpyz(info, "Pick the first day, then the last", sizeof(info));
	}
	else
	{
		char from[32];
		int  n = BDC_Count(lo, hi);

		Q_strncpyz(from, BDM_ShortDay(lo), sizeof(from));
		if (lo == hi)
		{
			Com_sprintf(info, sizeof(info), "%s:  %d demo%s", from, n, n == 1 ? "" : "s");
		}
		else
		{
			Com_sprintf(info, sizeof(info), "%s - %s:  %d demo%s", from, BDM_ShortDay(hi), n, n == 1 ? "" : "s");
		}
	}
	UIK_Text(x + BDC_W * 0.5f, gy + 7.0f, info, UIK_TEXT_SMALL, lo == BDM_NO_DAY ? uik_theme.textDim : uik_theme.text,
	         UIK_ALIGN_CENTER | UIK_VCENTER);

	/* Clear: all demos; Apply: the range */
	r.y = y + BDC_H - BDC_PAD - 18.0f;
	r.h = 18.0f;
	r.w = (BDC_W - BDC_PAD * 2.0f - 6.0f) * 0.5f;
	r.x = x + BDC_PAD;
	if (UIK_Button("Clear", &r, UIK_TEXT_NORMAL))
	{
		BDM_SetFilter(BDM_FILTER_ALL, 0, 0);
		BDC_Close();
		UIK_PopId();
		return;
	}
	UIK_TooltipArea(&r, "All demos again.");
	r.x += r.w + 6.0f;
	if (UIK_Button("Apply", &r, UIK_TEXT_NORMAL))
	{
		BDC_Apply();
		UIK_PopId();
		return;
	}

	/* a click outside: close (not the click that opened it) */
	if (UIK_MousePressed(0) && uis.realtime - bdc.openTime > 100 &&
	        (UIK_MouseX() < x || UIK_MouseX() > x + BDC_W || UIK_MouseY() < y || UIK_MouseY() > y + BDC_H))
	{
		UIK_ModalClose();
	}
	UIK_PopId();
}

static qboolean BDC_Key(int key, qboolean down)
{
	if (down)
	{
		if (key == K_ESCAPE)
		{
			BDC_Close();
		}
		else if (key == K_ENTER || key == K_KP_ENTER)
		{
			BDC_Apply();
		}
	}
	return qtrue;
}

/* opens under the chip r: the month of the range, else the current one */
static void BDC_Open(const uikRect_t* chip, float x1)
{
	int y, m, d;

	BDM_DayDate(bdm_filter == BDM_FILTER_RANGE ? bdm_rangeTo : bdm.today, &y, &m, &d);
	BDC_SetMonth(y, m);
	if (bdm_filter == BDM_FILTER_RANGE)
	{
		bdc.pickA = bdm_rangeFrom;
		bdc.pickB = bdm_rangeTo;
	}
	else
	{
		bdc.pickA = bdc.pickB = BDM_NO_DAY;
	}
	bdc.openTime = uis.realtime;
	bdc.x = chip->x;
	if (bdc.x + BDC_W > x1)
	{
		bdc.x = x1 - BDC_W;
	}
	bdc.y = chip->y + chip->h + 4.0f;
	UIK_ModalOpen(BDC_Draw, BDC_Key);
	trap_S_StartLocalSound(menu_in_sound, CHAN_LOCAL_SOUND);
}

/* --------------------------------------------------------------------- */
/* screen                                                                */
/* --------------------------------------------------------------------- */

static void BDM_SortToTable(void)
{
	switch (bdm.sort)
	{
		case BDM_SORT_NAME:
		case BDM_SORT_NAME_DESC:
			bdm.table.sortColumn = BDM_COL_NAME;
			break;
		case BDM_SORT_NEW:
		case BDM_SORT_OLD:
			bdm.table.sortColumn = BDM_COL_DATE;
			break;
		default:
			bdm.table.sortColumn = -1;
			break;
	}
	bdm.table.sortDesc = (bdm.sort == BDM_SORT_NAME_DESC || bdm.sort == BDM_SORT_NEW) ? qtrue : qfalse;
}

static int BDM_CvarSort(void)
{
	int s = (int)trap_Cvar_VariableValue("ui_demoSort");
	return (s < BDM_SORT_NONE || s > BDM_SORT_OLD) ? BDM_SORT_DEFAULT : s;
}

static int BDM_CvarFilter(void)
{
	int f = (int)trap_Cvar_VariableValue("ui_demoDateFilter");
	return (f < BDM_FILTER_ALL || f >= BDM_FILTER_PRESETS) ? BDM_FILTER_ALL : f;
}

static int BDM_CvarSource(void)
{
	return (int)trap_Cvar_VariableValue("ui_demoSource") & BDM_SOURCE_BITS;
}

/* the sort, the filter preset or the servers were changed outside (dropdown, settings): list again */
static void BDM_SyncCvars(void)
{
	const int s = BDM_CvarSort();
	const int f = BDM_CvarFilter();
	const int src = BDM_CvarSource();

	if (s != bdm.sort || src != bdm.source || (bdm_filter != BDM_FILTER_RANGE && f != bdm_filter))
	{
		bdm.sort = s;
		bdm.source = src;
		if (bdm_filter != BDM_FILTER_RANGE)
		{
			bdm_filter = f;
		}
		BDM_SortToTable();
		BDM_FillList();
		BDM_SelectFirstDemo();
	}
}

static void BDM_Init(void)
{
	memset(&bdm, 0, sizeof(bdm));
	bdm.sort = BDM_CvarSort();
	bdm.source = BDM_CvarSource();
	if (bdm_filter < 0)
	{
		char  last[256];
		char* slash;

		/* first opening since the game started: the folder of the last demo
		   (ui_lastDemo is archived), BDM_RestoreLastDemo selects it below */
		bdm_filter = BDM_CvarFilter();
		trap_Cvar_VariableStringBuffer("ui_lastDemo", last, sizeof(last));
		slash = Q_strrchr(last, '/');
		if (slash && slash != last)
		{
			*slash = 0;
			Com_sprintf(bdm_dir, sizeof(bdm_dir), "demos/%s", last);
		}
	}
	bdm.today = BDM_Today();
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

/*
Row under the search: date chips on the left, servers and sort on the right.
Returns qtrue when the calendar was opened (the rest of the frame is skipped).
*/
static const uikFlag_t bdm_sources[] =
{
	{ BDM_SOURCE_NET, "Internet", 0 },
	{ BDM_SOURCE_LOCAL, "Localhost", 0 },
};
/* inverted: a set bit hides those demos, both checked by default */
static const uikFlagSet_t bdm_sourceSet =
{
	bdm_sources, ARRAY_LEN(bdm_sources), 0, 0, 0, 0, 0, 0, qtrue, NULL, "All servers"
};

static qboolean BDM_DrawFilterRow(float x0, float x1, float y)
{
	static const char* const presets[BDM_FILTER_PRESETS] = { "All", "Today", "Yesterday", "7 days", "30 days" };
	static const char* const tips[BDM_FILTER_PRESETS] =
	{
		"All demos.",
		"Demos recorded today.",
		"Demos recorded yesterday.",
		"Demos of the last 7 days, today included.",
		"Demos of the last 30 days, today included."
	};
	static const char* const sortValues[] = { "3", "4", "1", "2", "0" };
	static const char* const sortNames[] = { "Newest first", "Oldest first", "Name A-Z", "Name Z-A", "Unsorted" };
	char      range[48];
	uikRect_t r;
	float     x = x0;
	float     w;
	int       i;

	UIK_PushId("dfilter");
	for (i = 0; i < BDM_FILTER_PRESETS; i++)
	{
		if (UIK_ChipEx(presets[i], bdm_filter == i ? qtrue : qfalse, x, y, 34.0f, &w))
		{
			BDM_SetFilter(i, 0, 0);
		}
		r.x = x;
		r.y = y;
		r.w = w;
		r.h = 14.0f;
		UIK_TooltipArea(&r, tips[i]);
		x += w + 4.0f;
	}

	/* Range: the picked days on it */
	if (bdm_filter == BDM_FILTER_RANGE)
	{
		Q_strncpyz(range, BDM_ShortDay(bdm_rangeFrom), sizeof(range));
		if (bdm_rangeTo != bdm_rangeFrom)
		{
			Q_strcat(range, sizeof(range), " - ");
			Q_strcat(range, sizeof(range), BDM_ShortDay(bdm_rangeTo));
		}
	}
	else
	{
		Q_strncpyz(range, "Range...", sizeof(range));
	}
	x += 4.0f;
	UIK_PushId("range");
	r.x = x;
	r.y = y;
	r.h = 14.0f;
	if (UIK_ChipEx(range, bdm_filter == BDM_FILTER_RANGE ? qtrue : qfalse, x, y, 60.0f, &w))
	{
		r.w = w;
		UIK_PopId();
		UIK_PopId();
		BDC_Open(&r, x1);
		return qtrue;
	}
	r.w = w;
	UIK_PopId();
	UIK_TooltipArea(&r, "Pick days in the calendar. A double click picks one day.");

	/* sort, at the right edge */
	r.w = 92.0f;
	r.h = 14.0f;
	r.x = x1 - r.w;
	r.y = y;
	if (r.x > x + w + 40.0f)
	{
		UIK_Text(r.x - 6.0f, y + 7.0f, "Sort", UIK_TEXT_SMALL, uik_theme.textDim, UIK_ALIGN_RIGHT | UIK_VCENTER);
		UIK_CvarDropdown("ui_demoSort", sortValues, sortNames, ARRAY_LEN(sortValues), &r);

		/* servers filter, left of Sort */
		r.w = 100.0f;
		r.x -= UIK_TextWidth("Sort", UIK_TEXT_SMALL) + 12.0f + r.w;
		if (r.x > x + w + 12.0f)
		{
			UIK_CvarFlagsDropdown("ui_demoSource", &bdm_sourceSet, &r);
			UIK_TooltipArea(&r, "Demos of internet servers and of the local game (localhost). Right click: all servers.");
		}
	}
	UIK_PopId();
	return qfalse;
}

static void BDM_Draw(void)
{
	uikRect_t r;
	float     x0;
	float     x1;
	float     y;
	qboolean  canPlay;
	qboolean  slashFocus = qfalse;

	x0 = BEUI_X0();
	x1 = BEUI_X1();
	BDM_SyncCvars();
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
		UIK_CvarSet("ui_lastDemo", "");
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

	/* row 3: date filter, sort */
	if (BDM_DrawFilterRow(x0, x1, y))
	{
		return;
	}

	/* table */
	y = BDM_TABLE_Y;
	r.x = x0;
	r.y = y;
	r.w = x1 - x0;
	r.h = BDM_TABLE_BOTTOM - y;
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
	BDM_DateColumnWidth();
	UIK_Table("demos", &r, bdm_columns, ARRAY_LEN(bdm_columns), bdm.numShown, BDM_ROW_H,
	          BDM_Cell, NULL, &bdm.table);
	BDM_DrawWideRows(&r);
	UIK_SetMatch(NULL);
	if (!bdm.numDemosShown && bdm.numShown <= (bdm_level > 0 ? 1 : 0))
	{
		UIK_Text((r.x + r.x + r.w) * 0.5f, r.y + 40.0f,
		         bdm.search[0] ? "No demos matching your search" :
		         bdm_filter != BDM_FILTER_ALL && bdm.numDemos ? "No demos in this period" :
		         bdm.source == BDM_SOURCE_NET && bdm.numDemos ? "No localhost demos" :
		         bdm.source == BDM_SOURCE_LOCAL && bdm.numDemos ? "No internet demos" :
		         bdm.source && bdm.numDemos ? "All servers are filtered out" : "No demos found",
		         UIK_TEXT_NORMAL, uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
	}

	if (bdm.table.sortChanged)
	{
		/* Date header: newest first <-> oldest first; Name header: A-Z <-> Z-A */
		if (bdm.table.sortColumn == BDM_COL_DATE)
		{
			bdm.sort = bdm.table.sortDesc ? BDM_SORT_NEW : BDM_SORT_OLD;
		}
		else
		{
			bdm.sort = bdm.table.sortDesc ? BDM_SORT_NAME_DESC : BDM_SORT_NAME;
		}
		UIK_CvarSet("ui_demoSort", va("%i", bdm.sort));
		BDM_SortToTable();
		BDM_FillList();
		BDM_SelectFirstDemo();
	}
	else if (bdm.table.activated >= 0)
	{
		BDM_Activate(bdm.table.activated);
		return;
	}
	else if (bdm.table.clickedRow >= 0 && bdm.table.clickedRow < bdm.numShown &&
	         bdm_shown[bdm.table.clickedRow]->type == BDM_TYPE_DAY)
	{
		/* one click on a day row: only that day */
		BDM_Activate(bdm.table.clickedRow);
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
	if (bdm.numDemos)
	{
		UIK_Text(r.x + r.w + 10.0f, r.y + r.h * 0.5f,
		         bdm.numDemosShown == bdm.numDemos ? va("%d demo%s", bdm.numDemos, bdm.numDemos == 1 ? "" : "s") :
		         va("%d of %d demos", bdm.numDemosShown, bdm.numDemos),
		         UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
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
	if (UIK_Button(!canPlay ? "PLAY" : bdm_shown[bdm.table.selected]->type == BDM_TYPE_DAY ? "SHOW DAY" :
	               bdm_shown[bdm.table.selected]->type != BDM_TYPE_DEMO ? "OPEN" : "PLAY", &r, UIK_TEXT_LARGE)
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
