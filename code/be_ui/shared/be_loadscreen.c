/*
===========================================================================
be_loadscreen.c - panel of the connection / loading screen (ui + cgame)
===========================================================================
*/

#include "../../qcommon/q_shared.h"
#include "../../game/bg_public.h"
#include "be_loadscreen.h"

/* window, in the middle of the screen, the tip goes under it */
#define BEL_W           540.0f
#define BEL_H           278.0f
#define BEL_RAISE       14.0f
#define BEL_PAD         14.0f
#define BEL_HEAD_H      28.0f
#define BEL_TOP         44.0f     /* under the head */
#define BEL_SHOT_W      192.0f    /* 4:3 */
#define BEL_SHOT_H      144.0f
#define BEL_COL_X       (BEL_PAD + BEL_SHOT_W + 16.0f)
#define BEL_ROW_H       17.0f
#define BEL_TEAM_LINE_H 11.0f     /* rows and head as the team columns of the demo card */
#define BEL_TEAM_HEAD_H 13.0f
#define BEL_CHIP_H      14.0f
#define BEL_CHIP_PAD    6.0f
#define BEL_CHIP_GAP    4.0f
#define BEL_BAR_H       6.0f
#define BEL_BUTTON_H    20.0f
#define BEL_LINE_H      13.0f
#define BEL_MARGIN      12.0f     /* version, from the corner of the screen */
#define BEL_MSG_LINES   13
#define BEL_TIP_LINES   2

qhandle_t trap_R_RegisterShaderNoMip(const char* name);

static const vec4_t bel_white  = { 1.0f, 1.0f, 1.0f, 1.0f };
static const vec4_t bel_dim    = { 0.65f, 0.65f, 0.65f, 1.0f };
static const vec4_t bel_red    = { 1.0f, 0.4f, 0.35f, 1.0f };
static const vec4_t bel_warn   = { 1.0f, 0.75f, 0.2f, 1.0f };
static const vec4_t bel_green  = { 0.45f, 1.0f, 0.45f, 1.0f };
static const vec4_t bel_yellow = { 1.0f, 0.9f, 0.35f, 1.0f };

/* --------------------------------------------------------------------- */
/* data                                                                  */
/* --------------------------------------------------------------------- */

void BE_LoadInit(beLoadInfo_t* li)
{
	memset(li, 0, sizeof(*li));
	li->gametype = -1;
	li->timelimit = -1;
	li->fraglimit = -1;
	li->capturelimit = -1;
	li->players = -1;
	li->maxPlayers = -1;
	li->ping = -1;
	li->scoreRed = -1;
	li->scoreBlue = -1;
	li->progress = -1.0f;
	VectorSet(li->accent, 1.0f, 0.0f, 0.0f);
	VectorSet(li->title, 1.0f, 1.0f, 1.0f);
	VectorSet(li->text, 1.0f, 1.0f, 1.0f);
	VectorSet(li->teamRed, 1.0f, 0.0f, 0.0f);
	VectorSet(li->teamBlue, 0.0f, 0.0f, 1.0f);
}

void BE_TeamColorsFrom(const float* base, float bgAlpha, vec4_t text, vec4_t bg)
{
	float m;
	int   i;

	m = base[0] > base[1] ? base[0] : base[1];
	m = base[2] > m ? base[2] : m;
	if (m < 0.01f)
	{
		Vector4Set(text, 0.8f, 0.8f, 0.8f, 1.0f);
		Vector4Set(bg, 0.0f, 0.0f, 0.0f, 0.45f);
		return;
	}
	for (i = 0; i < 3; i++)
	{
		const float n = base[i] / m;   /* same hue, full brightness */

		text[i] = n + (1.0f - n) * 0.35f;
		bg[i]   = n * 0.6f;
	}
	text[3] = 1.0f;
	bg[3]   = bgAlpha;
}

/* no sign that could end the field or the cvar */
static void BEL_Clean(const char* in, char* out, int size)
{
	int i;

	for (i = 0; in[i] && i < size - 1; i++)
	{
		out[i] = (in[i] < ' ' || in[i] == '"') ? ' ' : in[i];
	}
	out[i] = 0;
}

static void BEL_PackStr(char* buf, int size, const char* s)
{
	char clean[128];

	BEL_Clean(s, clean, sizeof(clean));
	Q_strcat(buf, size, clean);
	Q_strcat(buf, size, "\t");
}

void BE_LoadPack(const beLoadInfo_t* li, char* buf, int size)
{
	buf[0] = 0;
	BEL_PackStr(buf, size, li->addr);
	BEL_PackStr(buf, size, li->host);
	BEL_PackStr(buf, size, li->map);
	BEL_PackStr(buf, size, li->mapTitle);
	BEL_PackStr(buf, size, li->mod);
	BEL_PackStr(buf, size, va("%d", li->gametype));
	BEL_PackStr(buf, size, va("%d", li->timelimit));
	BEL_PackStr(buf, size, va("%d", li->fraglimit));
	BEL_PackStr(buf, size, va("%d", li->capturelimit));
	BEL_PackStr(buf, size, va("%d", li->players));
	BEL_PackStr(buf, size, va("%d", li->maxPlayers));
	BEL_PackStr(buf, size, va("%d", li->ping));
	BEL_PackStr(buf, size, va("%d", li->needPass ? 1 : 0));
	BEL_PackStr(buf, size, va("%d", li->startTime));
	BEL_PackStr(buf, size, va("%d", li->teams ? 1 : 0));
	BEL_PackStr(buf, size, va("%d", li->scoreRed));
	BEL_PackStr(buf, size, va("%d", li->scoreBlue));
}

static const char* BEL_Field(const char* s, char* out, int size)
{
	int i = 0;

	while (*s && *s != '\t')
	{
		if (i < size - 1)
		{
			out[i++] = *s;
		}
		s++;
	}
	out[i] = 0;
	return *s ? s + 1 : s;
}

static const char* BEL_FieldInt(const char* s, int* out)
{
	char num[16];

	s = BEL_Field(s, num, sizeof(num));
	if (num[0])
	{
		*out = atoi(num);
	}
	return s;
}

void BE_LoadUnpack(beLoadInfo_t* li, const char* s)
{
	int pass = 0;

	s = BEL_Field(s, li->addr, sizeof(li->addr));
	s = BEL_Field(s, li->host, sizeof(li->host));
	s = BEL_Field(s, li->map, sizeof(li->map));
	s = BEL_Field(s, li->mapTitle, sizeof(li->mapTitle));
	s = BEL_Field(s, li->mod, sizeof(li->mod));
	s = BEL_FieldInt(s, &li->gametype);
	s = BEL_FieldInt(s, &li->timelimit);
	s = BEL_FieldInt(s, &li->fraglimit);
	s = BEL_FieldInt(s, &li->capturelimit);
	s = BEL_FieldInt(s, &li->players);
	s = BEL_FieldInt(s, &li->maxPlayers);
	s = BEL_FieldInt(s, &li->ping);
	s = BEL_FieldInt(s, &pass);
	li->needPass = pass ? qtrue : qfalse;
	s = BEL_FieldInt(s, &li->startTime);
	pass = 0;
	s = BEL_FieldInt(s, &pass);
	li->teams = pass ? qtrue : qfalse;
	s = BEL_FieldInt(s, &li->scoreRed);
	BEL_FieldInt(s, &li->scoreBlue);
}

static int BEL_HexDigit(int c)
{
	if (c >= '0' && c <= '9')
	{
		return c - '0';
	}
	if (c >= 'a' && c <= 'f')
	{
		return c - 'a' + 10;
	}
	if (c >= 'A' && c <= 'F')
	{
		return c - 'A' + 10;
	}
	return -1;
}

static const char* BEL_HexColor(const char* s, vec3_t out)
{
	vec3_t c;
	int    i;

	for (i = 0; i < 3; i++)
	{
		int hi = BEL_HexDigit(s[0]);
		int lo = hi >= 0 ? BEL_HexDigit(s[1]) : -1;

		if (lo < 0)
		{
			return s;
		}
		c[i] = (float)(hi * 16 + lo) / 255.0f;
		s += 2;
	}
	VectorCopy(c, out);
	return *s == ' ' ? s + 1 : s;
}

const char* BE_ParseHexColor(const char* str, vec3_t out)
{
	return BEL_HexColor(str, out);
}

void BE_LoadTheme(beLoadInfo_t* li, const char* str)
{
	str = BEL_HexColor(str, li->accent);
	str = BEL_HexColor(str, li->title);
	BEL_HexColor(str, li->text);
}

void BE_LoadAddName(beLoadInfo_t* li, const char* name, char team)
{
	char clean[64];
	char mark[2];

	BEL_Clean(name, clean, sizeof(clean));
	if (!clean[0] || (int)(strlen(li->names) + strlen(clean)) + 3 > (int)sizeof(li->names))
	{
		return;
	}
	mark[0] = team;
	mark[1] = 0;
	Q_strcat(li->names, sizeof(li->names), mark);
	Q_strcat(li->names, sizeof(li->names), clean);
	Q_strcat(li->names, sizeof(li->names), "\t");
}

const char* BE_LoadGametype(int gametype)
{
	switch (gametype)
	{
		case GT_FFA:
			return "Free For All";
		case GT_TOURNAMENT:
			return "Tournament";
		case GT_SINGLE_PLAYER:
			return "Single Player";
		case GT_TEAM:
			return "Team Deathmatch";
		case GT_CTF:
			return "Capture The Flag";
		case GT_CA:
			return "Clan Arena";
		default:
			break;
	}
	return "";
}

/* --------------------------------------------------------------------- */
/* drawing                                                               */
/* --------------------------------------------------------------------- */

static float bel_alpha;

static void BEL_TextA(float x, float y, const char* text, belSize_t size, const float* color, int flags)
{
	vec4_t c;

	if (!text || !text[0])
	{
		return;
	}
	c[0] = color[0];
	c[1] = color[1];
	c[2] = color[2];
	c[3] = bel_alpha;
	BEL_Text(x, y, text, size, c, flags);
}

/* text cut to maxW, ".." at the end; shared buffer */
static const char* BEL_Fit(const char* text, belSize_t size, float maxW)
{
	static char buf[160];
	int         len;

	if (BEL_TextWidth(text, size) <= maxW)
	{
		return text;
	}
	Q_strncpyz(buf, text, sizeof(buf) - 2);
	len = strlen(buf);
	while (len > 0)
	{
		len--;
		/* a color code is not torn */
		if (len > 0 && buf[len - 1] == '^')
		{
			len--;
		}
		buf[len] = 0;
		Q_strcat(buf, sizeof(buf), "..");
		if (BEL_TextWidth(buf, size) <= maxW)
		{
			break;
		}
	}
	return buf;
}

/* word wrapped text, y: center of the first line; color NULL: only counts the lines */
static int BEL_Wrap(float x, float y, float maxW, const char* text, belSize_t size, float lineH, int maxLines,
                    const float* color)
{
	char line[256];
	char word[96];
	int  lines = 0;
	int  len;
	int  old;

	line[0] = 0;
	while (*text && lines < maxLines)
	{
		while (*text == ' ' || *text == '\r' || *text == '\t')
		{
			text++;
		}
		len = 0;
		while (*text && *text != ' ' && *text != '\n' && *text != '\r' && *text != '\t' && len < (int)sizeof(word) - 1)
		{
			word[len++] = *text++;
		}
		word[len] = 0;

		if (len)
		{
			old = strlen(line);
			if (old && old + len + 2 > (int)sizeof(line))
			{
				len = -1;   /* no room: as too wide */
			}
			else
			{
				if (old)
				{
					Q_strcat(line, sizeof(line), " ");
				}
				Q_strcat(line, sizeof(line), word);
			}
			if (old && (len < 0 || BEL_TextWidth(line, size) > maxW))
			{
				line[old] = 0;
				if (color)
				{
					BEL_TextA(x, y + lines * lineH, line, size, color, BEL_LEFT);
				}
				lines++;
				Q_strncpyz(line, word, sizeof(line));
			}
		}
		if (*text == '\n' || !*text)
		{
			if (line[0] && lines < maxLines)
			{
				if (color)
				{
					BEL_TextA(x, y + lines * lineH, line, size, color, BEL_LEFT);
				}
				lines++;
			}
			line[0] = 0;
			if (*text)
			{
				text++;
			}
		}
	}
	return lines;
}

void BE_LoadPanelRect(beLoadRect_t* r)
{
	r->w = BEL_W;
	r->h = BEL_H;
	r->x = 320.0f - BEL_W * 0.5f;
	r->y = 240.0f - BEL_H * 0.5f - BEL_RAISE;
}

/* buttons of an error: bottom of the column with the text */
void BE_LoadButtonsRect(const beLoadInfo_t* li, beLoadRect_t* r)
{
	beLoadRect_t p;

	BE_LoadPanelRect(&p);
	r->x = p.x + (li->map[0] ? BEL_COL_X : BEL_PAD);
	r->w = p.x + p.w - BEL_PAD - r->x;
	r->h = BEL_BUTTON_H;
	r->y = p.y + p.h - BEL_PAD - r->h;
}

static void BEL_FillA(float x, float y, float w, float h, const float* color, float a)
{
	vec4_t c;

	c[0] = color[0];
	c[1] = color[1];
	c[2] = color[2];
	c[3] = a * bel_alpha;
	BEL_Fill(x, y, w, h, c);
}

static void BEL_PillA(float x, float y, float w, float h, const float* color, float a)
{
	vec4_t c;

	c[0] = color[0];
	c[1] = color[1];
	c[2] = color[2];
	c[3] = a * bel_alpha;
	BEL_Pill(x, y, w, h, c);
}

/* picture of the map in a thin frame, the name under it */
static void BEL_DrawMap(const beLoadInfo_t* li, float x, float y)
{
	static char      shotMap[64];
	static qhandle_t shot;
	const char*      name = li->mapTitle[0] ? li->mapTitle : li->map;
	vec4_t           white;

	if (!shot || Q_stricmp(shotMap, li->map))
	{
		Q_strncpyz(shotMap, li->map, sizeof(shotMap));
		shot = shotMap[0] ? trap_R_RegisterShaderNoMip(va("levelshots/%s", shotMap)) : 0;
		if (!shot)
		{
			shot = trap_R_RegisterShaderNoMip("menu/art/unknownmap");
		}
	}
	Vector4Set(white, 1.0f, 1.0f, 1.0f, bel_alpha);
	BEL_Image(shot, x, y, BEL_SHOT_W, BEL_SHOT_H, white);
	BEL_FillA(x, y, BEL_SHOT_W, 1.0f, li->accent, 0.35f);
	BEL_FillA(x, y + BEL_SHOT_H - 1.0f, BEL_SHOT_W, 1.0f, li->accent, 0.35f);
	BEL_FillA(x, y + 1.0f, 1.0f, BEL_SHOT_H - 2.0f, li->accent, 0.35f);
	BEL_FillA(x + BEL_SHOT_W - 1.0f, y + 1.0f, 1.0f, BEL_SHOT_H - 2.0f, li->accent, 0.35f);

	BEL_TextA(x, y + BEL_SHOT_H + 12.0f, BEL_Fit(name, BEL_NORMAL, BEL_SHOT_W), BEL_NORMAL, li->title, BEL_LEFT);
	if (Q_stricmp(name, li->map))
	{
		BEL_TextA(x, y + BEL_SHOT_H + 25.0f, BEL_Fit(li->map, BEL_SMALL, BEL_SHOT_W), BEL_SMALL, bel_dim, BEL_LEFT);
	}
}

typedef struct
{
	float x, y, w;
} belTable_t;

/* name on the left, value on the right, a hairline under them; nothing without a value */
static void BEL_Row(belTable_t* t, const char* label, const char* value, const float* color)
{
	float labelW;

	if (!value[0])
	{
		return;
	}
	labelW = BEL_TextWidth(label, BEL_SMALL);
	BEL_TextA(t->x, t->y + BEL_ROW_H * 0.5f, label, BEL_SMALL, bel_dim, BEL_LEFT);
	BEL_TextA(t->x + t->w, t->y + BEL_ROW_H * 0.5f, BEL_Fit(value, BEL_NORMAL, t->w - labelW - 12.0f), BEL_NORMAL, color,
	          BEL_RIGHT);
	BEL_FillA(t->x, t->y + BEL_ROW_H - 0.5f, t->w, 0.5f, bel_white, 0.1f);
	t->y += BEL_ROW_H;
}

static const float* BEL_PingColor(int ping)
{
	return ping < 60 ? bel_green : ping < 120 ? bel_yellow : bel_red;
}

/* names in pills, as many lines as fit above bottom */
static void BEL_DrawNames(const beLoadInfo_t* li, float x, float y, float w, float bottom)
{
	const char* s;
	float       x0 = x;
	float       end = x + w;
	char        mark[66];
	const char* name;
	int         left = 0;

	for (s = li->names; *s; s++)
	{
		if (*s == '\t')
		{
			left++;
		}
	}
	s = li->names;
	while (*s && y + BEL_CHIP_H <= bottom)
	{
		qboolean lastLine = (y + BEL_CHIP_H + BEL_CHIP_GAP + BEL_CHIP_H > bottom) ? qtrue : qfalse;
		float    chipW;

		s = BEL_Field(s, mark, sizeof(mark));
		name = mark + 1;
		chipW = BEL_TextWidth(name, BEL_SMALL) + BEL_CHIP_PAD * 2.0f;
		/* the last one needs no room for "+n" */
		if (x + chipW > end - (lastLine && left > 1 ? 28.0f : 0.0f) && (x > x0 || lastLine))
		{
			if (lastLine)
			{
				BEL_TextA(x + 2.0f, y + BEL_CHIP_H * 0.5f, va("+%d", left), BEL_SMALL, bel_dim, BEL_LEFT);
				return;
			}
			x = x0;
			y += BEL_CHIP_H + BEL_CHIP_GAP;
			lastLine = (y + BEL_CHIP_H + BEL_CHIP_GAP + BEL_CHIP_H > bottom) ? qtrue : qfalse;
			if (lastLine && left > 1 && x + chipW > end - 28.0f)
			{
				BEL_TextA(x + 2.0f, y + BEL_CHIP_H * 0.5f, va("+%d", left), BEL_SMALL, bel_dim, BEL_LEFT);
				return;
			}
		}
		BEL_PillA(x, y, chipW, BEL_CHIP_H, bel_white, 0.08f);
		BEL_TextA(x + BEL_CHIP_PAD, y + BEL_CHIP_H * 0.5f, name, BEL_SMALL, bel_white, BEL_LEFT);
		x += chipW + BEL_CHIP_GAP;
		left--;
	}
}

static int BEL_TeamCount(const beLoadInfo_t* li, char team)
{
	const char* s = li->names;
	int         n = 0;

	while (*s)
	{
		if (*s == team)
		{
			n++;
		}
		while (*s && *s != '\t')
		{
			s++;
		}
		if (*s)
		{
			s++;
		}
	}
	return n;
}

/* names of a team in a column under its name and score */
static void BEL_DrawTeam(const beLoadInfo_t* li, char team, float x, float y, float w, float bottom)
{
	const char*  s = li->names;
	int          score = team == BEL_TEAM_RED ? li->scoreRed : li->scoreBlue;
	int          left = BEL_TeamCount(li, team);
	char         mark[66];
	vec4_t       text, bg;

	BE_TeamColorsFrom(team == BEL_TEAM_RED ? li->teamRed : li->teamBlue, 0.32f, text, bg);
	BEL_PillA(x, y, w, BEL_TEAM_HEAD_H, bg, bg[3]);
	BEL_TextA(x + 5.0f, y + BEL_TEAM_HEAD_H * 0.5f, team == BEL_TEAM_RED ? "RED" : "BLUE", BEL_SMALL, text, BEL_LEFT);
	if (score >= 0)
	{
		BEL_TextA(x + w - 5.0f, y + BEL_TEAM_HEAD_H * 0.5f, va("%d", score), BEL_NORMAL, text, BEL_RIGHT);
	}
	y += BEL_TEAM_HEAD_H + 2.0f;
	while (*s)
	{
		s = BEL_Field(s, mark, sizeof(mark));
		if (mark[0] != team)
		{
			continue;
		}
		/* the last line that fits says how many are not shown */
		if (y + BEL_TEAM_LINE_H * 2.0f > bottom && left > 1)
		{
			BEL_TextA(x + 5.0f, y + BEL_TEAM_LINE_H * 0.5f, va("+%d more", left), BEL_SMALL, bel_dim, BEL_LEFT);
			return;
		}
		BEL_TextA(x + 5.0f, y + BEL_TEAM_LINE_H * 0.5f, BEL_Fit(mark + 1, BEL_SMALL, w - 10.0f), BEL_SMALL, li->text,
		          BEL_LEFT);
		y += BEL_TEAM_LINE_H;
		left--;
	}
}

/* the ones in no team: a count under the columns, as the demo card */
static void BEL_DrawNoTeam(const beLoadInfo_t* li, float x, float y)
{
	const int n = BEL_TeamCount(li, BEL_TEAM_NONE);

	if (n)
	{
		BEL_TextA(x, y, va("%d spectator%s", n, n > 1 ? "s" : ""), BEL_SMALL, bel_dim, BEL_LEFT);
	}
}

static void BEL_DrawServer(const beLoadInfo_t* li, float x, float y, float w, float bottom)
{
	belTable_t t;

	t.x = x;
	t.y = y;
	t.w = w;
	if (li->host[0])
	{
		BEL_Row(&t, "Address", li->addr, li->text);
	}
	BEL_Row(&t, "Mode", BE_LoadGametype(li->gametype), li->text);
	if (li->timelimit > 0)
	{
		BEL_Row(&t, "Time limit", va("%d min", li->timelimit), li->text);
	}
	if (li->gametype == GT_CTF && li->capturelimit > 0)
	{
		BEL_Row(&t, "Capture limit", va("%d", li->capturelimit), li->text);
	}
	else if (li->gametype < GT_CTF && li->fraglimit > 0)
	{
		BEL_Row(&t, "Frag limit", va("%d", li->fraglimit), li->text);
	}
	BEL_Row(&t, "Mod", li->mod, li->text);
	if (li->needPass)
	{
		BEL_Row(&t, "Password", "Yes", bel_warn);
	}
	if (li->players >= 0)
	{
		BEL_Row(&t, "Players", li->maxPlayers > 0 ? va("%d / %d", li->players, li->maxPlayers) : va("%d", li->players),
		        li->text);
	}
	if (li->cheatsEnabled)
	{
		BEL_TextA(x, t.y + BEL_ROW_H * 0.5f, "CHEATS ARE ENABLED", BEL_LARGE, bel_warn, BEL_LEFT);
		t.y += BEL_ROW_H;
	}
	if (li->teams && li->gametype >= GT_TEAM)
	{
		float half = (w - 6.0f) * 0.5f;
		float end = BEL_TeamCount(li, BEL_TEAM_NONE) ? bottom - 12.0f : bottom;

		BEL_DrawTeam(li, BEL_TEAM_RED, x, t.y + 6.0f, half, end);
		BEL_DrawTeam(li, BEL_TEAM_BLUE, x + half + 6.0f, t.y + 6.0f, half, end);
		BEL_DrawNoTeam(li, x, bottom - 4.0f);
		return;
	}
	BEL_DrawNames(li, x, t.y + 7.0f, w, bottom);
}

/* under the window: one line in the middle, or a block of two */
static void BEL_DrawTip(const beLoadInfo_t* li, const beLoadRect_t* r)
{
	float maxW = r->w;
	float tipW = BEL_TextWidth("TIP", BEL_NORMAL) + 10.0f;
	float textW = BEL_TextWidth(li->tip, BEL_NORMAL);
	float x;
	float y = r->y + r->h + 20.0f;

	if (textW > maxW - tipW)
	{
		textW = maxW - tipW;
	}
	x = r->x + (r->w - tipW - textW) * 0.5f;
	BEL_TextA(x, y, "TIP", BEL_NORMAL, li->accent, BEL_LEFT | BEL_SHADOW);
	BEL_Wrap(x + tipW, y, textW + 0.5f, li->tip, BEL_NORMAL, BEL_LINE_H + 1.0f, BEL_TIP_LINES, li->text);
}

static void BEL_AddPart(char* buf, int size, const char* part)
{
	if (!part[0])
	{
		return;
	}
	if (buf[0])
	{
		Q_strcat(buf, size, "   ");
	}
	Q_strcat(buf, size, part);
}

static void BEL_DrawProgress(const beLoadInfo_t* li, float x, float bottom, float w)
{
	char  buf[64];
	float y = bottom - BEL_BAR_H - 10.0f;
	float p;

	if (li->right)
	{
		BEL_TextA(x + w, y, li->right, BEL_SMALL, bel_dim, BEL_RIGHT);
	}
	else if (li->progress >= 0.0f)
	{
		buf[0] = 0;
		if (li->startTime)
		{
			int t = BEL_Milliseconds() - li->startTime;

			if (t >= 0 && t < 3600000)
			{
				BEL_AddPart(buf, sizeof(buf), va("%d.%d s", t / 1000, (t % 1000) / 100));
			}
		}
		BEL_AddPart(buf, sizeof(buf), va("%d%%", (int)(Com_Clamp(0.0f, 1.0f, li->progress) * 100.0f + 0.5f)));
		BEL_TextA(x + w, y, buf, BEL_SMALL, bel_dim, BEL_RIGHT);
	}
	if (li->step)
	{
		/* a download has much to tell on the right */
		BEL_TextA(x, y, BEL_Fit(li->step, BEL_SMALL, w - 10.0f - (li->right ? BEL_TextWidth(li->right, BEL_SMALL) : 70.0f)),
		          BEL_SMALL, li->text, BEL_LEFT);
	}
	if (li->progress < 0.0f)
	{
		return;
	}
	p = Com_Clamp(0.0f, 1.0f, li->progress);
	BEL_PillA(x, bottom - BEL_BAR_H, w, BEL_BAR_H, li->accent, 0.25f);
	if (p > 0.0f)
	{
		/* at least round */
		BEL_PillA(x, bottom - BEL_BAR_H, w * p < BEL_BAR_H ? BEL_BAR_H : w * p, BEL_BAR_H, li->accent, 1.0f);
	}
}

void BE_LoadScreenDraw(const beLoadInfo_t* li, float alpha)
{
	const char*  version;
	beLoadRect_t r;
	vec4_t       c;
	vec4_t       border;
	float        x0;
	float        x1;
	float        cx;
	float        top;
	float        bottom;
	float        w;
	int          lines;

	bel_alpha = alpha;
	version = XSTRINGIFY(OSP_VERSION);
	if (!Q_strncmp(version, "be-", 3))
	{
		version += 3;
	}
	BEL_TextA(BEL_XMax() - BEL_MARGIN, BEL_YMin() + BEL_MARGIN, va("OSP2-BE(%s)", version), BEL_SMALL, bel_dim,
	          BEL_RIGHT | BEL_SHADOW);

	BE_LoadPanelRect(&r);
	x0 = r.x + BEL_PAD;
	x1 = r.x + r.w - BEL_PAD;
	top = r.y + BEL_TOP;
	bottom = r.y + r.h - BEL_PAD;

	/* almost black, a little of the theme color, as the main menu panel */
	VectorScale(li->accent, 0.06f, c);
	c[3] = 0.72f * alpha;
	VectorCopy(li->accent, border);
	border[3] = 0.35f * alpha;
	BEL_Panel(r.x, r.y, r.w, r.h, c, border);
	VectorCopy(li->accent, c);
	c[3] = 0.15f * alpha;
	BEL_Panel(r.x + 3.0f, r.y + 3.0f, r.w - 6.0f, BEL_HEAD_H, c, NULL);

	/* head: an error and the server; else the server and the ping (the step line says what goes on) */
	if (li->message)
	{
		w = li->stage ? BEL_TextWidth(li->stage, BEL_LARGE) : 0.0f;
		if (li->stage)
		{
			BEL_TextA(x0, r.y + 3.0f + BEL_HEAD_H * 0.5f, li->stage, BEL_LARGE, bel_red, BEL_LEFT);
		}
		BEL_TextA(x1, r.y + 3.0f + BEL_HEAD_H * 0.5f,
		          BEL_Fit(li->host[0] ? li->host : li->addr, BEL_LARGE, x1 - x0 - w - 20.0f), BEL_LARGE, bel_white,
		          BEL_RIGHT);
	}
	else
	{
		w = li->ping > 0 ? BEL_TextWidth(va("%d ms", li->ping), BEL_NORMAL) + 16.0f : 0.0f;
		if (li->ping > 0)
		{
			BEL_TextA(x1, r.y + 3.0f + BEL_HEAD_H * 0.5f, va("%d ms", li->ping), BEL_NORMAL, BEL_PingColor(li->ping),
			          BEL_RIGHT);
		}
		BEL_TextA(x0, r.y + 3.0f + BEL_HEAD_H * 0.5f,
		          BEL_Fit(li->host[0] ? li->host : li->addr, BEL_LARGE, x1 - x0 - w), BEL_LARGE, bel_white, BEL_LEFT);
	}

	if (li->message)
	{
		cx = li->map[0] ? r.x + BEL_COL_X : x0;
		if (li->map[0])
		{
			BEL_DrawMap(li, x0, top);
		}
		lines = BEL_Wrap(cx, top + 12.0f, x1 - cx, li->message, BEL_NORMAL, BEL_LINE_H, BEL_MSG_LINES, li->text);
		if (li->step)
		{
			BEL_TextA(cx, top + 18.0f + lines * BEL_LINE_H, li->step, BEL_SMALL, bel_dim, BEL_LEFT);
		}
		return;
	}

	cx = r.x + BEL_COL_X;
	BEL_DrawMap(li, x0, top);
	BEL_DrawServer(li, cx, top - 2.0f, x1 - cx, bottom - BEL_BAR_H - 20.0f);
	BEL_DrawProgress(li, x0, bottom, x1 - x0);
	if (li->tip[0])
	{
		BEL_DrawTip(li, &r);
	}
}
