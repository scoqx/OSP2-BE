// Copyright (C) 1999-2000 Id Software, Inc.
//
#if defined(CGAME)
#include "../cgame/cg_local.h"
#elif defined(Q3UI) || defined(UI)
#include "../q3_ui/ui_local.h"
#else
#error beinfo_cfg.c requires CGAME or Q3UI/UI
#endif

#include "beinfo_cfg.h"
#include "beinfo_colors.h"

#define BEINFO_CFG_FILE               "beconfigs/beinfo.cfg"
#define BEINFO_CFG_READ_MAX           16384
#define BEINFO_CFG_STATUS_ADDR_MAX    64
#define BEINFO_TTF_FONTS_MAX          16

#define BEINFO_CFG_DEFAULT_STATUS_PRIMARY     "141.98.86.110:27888"
#define BEINFO_CFG_DEFAULT_STATUS_ALTERNATE   "83.69.233.52:27888"

#define BEINFO_CFG_KEY_STATUS_SERVER1   "be_statusServer1"
#define BEINFO_CFG_KEY_STATUS_SERVER2   "be_statusServer2"
#define BEINFO_CFG_KEY_BRIGHT_PREFIX    BEINFO_KEY_BRIGHT_PREFIX
#define BEINFO_CFG_KEY_FLASH_PREFIX     BEINFO_KEY_FLASH_PREFIX
#define BEINFO_CFG_KEY_KILLCAM_FONT     "interface_killcam_font"

static char     beinfo_statusServer1[BEINFO_CFG_STATUS_ADDR_MAX];
static char     beinfo_statusServer2[BEINFO_CFG_STATUS_ADDR_MAX];
static qboolean beinfo_hasStatusServer1;
static qboolean beinfo_hasStatusServer2;

#define BEINFO_TTF_SHADOW_OFF_MIN -0.25f
#define BEINFO_TTF_SHADOW_OFF_MAX  0.25f

typedef struct
{
	char     name[MAX_QPATH];
	float    scale;
	float    offset;
	float    shadowOffX;
	float    shadowOffY;
	qboolean hasShadowOffset;
} beinfoTtfFontTune_t;

static beinfoTtfFontTune_t beinfo_ttfFonts[BEINFO_TTF_FONTS_MAX];
static int                 beinfo_ttfFontCount;

/* interface_killcam_font: a font name or index, resolved by cgame after the fonts load */
static char                  beinfo_killcamFont[MAX_QPATH];
static beinfoBrightColorFn_t beinfo_brightColorHandler;
static beinfoBrightColorFn_t beinfo_flashColorHandler;

static qboolean BeinfoCfg_IsCommentHash(const char* p)
{
	if (!p)
	{
		return qfalse;
	}
	return (p[0] == '#') ? qtrue : qfalse;
}

static qboolean BeinfoCfg_IsHexDigit(char c);

static qboolean BeinfoCfg_IsHexColorLength(int len)
{
	return (len == 3 || len == 4 || len == 6 || len == 8) ? qtrue : qfalse;
}

/* p points at '#': "#RGB", "#RGBA", "#RRGGBB" or "#RRGGBBAA" followed by end/space/';' */
static qboolean BeinfoCfg_IsHashHexColor(const char* p)
{
	int n;

	if (!p || p[0] != '#')
	{
		return qfalse;
	}
	n = 0;
	while (BeinfoCfg_IsHexDigit(p[1 + n]))
	{
		n++;
	}
	if (!BeinfoCfg_IsHexColorLength(n))
	{
		return qfalse;
	}
	switch (p[1 + n])
	{
		case '\0':
		case ' ':
		case '\t':
		case '\r':
		case ';':
			return qtrue;
		default:
			return qfalse;
	}
}

static void BeinfoCfg_StripCommentLines(char* buf)
{
	char*       read;
	char*       write;
	char*       scan;
	char*       comment;
	char        lineBuf[512];
	int         lineLen;
	const char* eol;

	if (!buf)
	{
		return;
	}

	read = buf;
	write = buf;
	while (*read)
	{
		eol = strchr(read, '\n');
		if (eol)
		{
			lineLen = (int)(eol - read);
		}
		else
		{
			lineLen = (int)strlen(read);
		}

		if (lineLen >= (int)sizeof(lineBuf))
		{
			lineLen = (int)sizeof(lineBuf) - 1;
		}

		memcpy(lineBuf, read, lineLen);
		lineBuf[lineLen] = '\0';

		scan = lineBuf;
		while (*scan == ' ' || *scan == '\t')
		{
			scan++;
		}

		if (!BeinfoCfg_IsCommentHash(scan))
		{
			/* " #RRGGBB" mid-line is a hex color value, not a comment */
			comment = lineBuf;
			while ((comment = strchr(comment, '#')) != NULL)
			{
				if ((comment == lineBuf || comment[-1] == ' ' || comment[-1] == '\t') &&
				        !BeinfoCfg_IsHashHexColor(comment))
				{
					*comment = '\0';
					break;
				}
				comment++;
			}

			lineLen = (int)strlen(lineBuf);
			if (lineLen > 0)
			{
				memcpy(write, lineBuf, lineLen);
				write += lineLen;
				if (eol)
				{
					*write++ = '\n';
				}
			}
			else if (eol)
			{
				*write++ = '\n';
			}
		}

		if (!eol)
		{
			break;
		}
		read = (char*)eol + 1;
	}

	*write = '\0';
}

static void BeinfoCfg_TrimValue(char* s)
{
	int len;

	if (!s || !s[0])
	{
		return;
	}

	len = (int)strlen(s);
	while (len > 0 && (s[len - 1] == ';' || s[len - 1] == ' ' || s[len - 1] == '\t'))
	{
		s[len - 1] = '\0';
		len--;
	}
}

static qboolean BeinfoCfg_TokenLooksNumeric(const char* s)
{
	int     i;
	qboolean hasDigit;

	if (!s || !s[0])
	{
		return qfalse;
	}
	if (!strcmp(s, "{") || !strcmp(s, "}"))
	{
		return qfalse;
	}

	hasDigit = qfalse;
	for (i = 0; s[i]; i++)
	{
		if (s[i] >= '0' && s[i] <= '9')
		{
			hasDigit = qtrue;
		}
		else if (s[i] == '#')
		{
			return qfalse;
		}
		else if (s[i] != '.' && s[i] != '-' && s[i] != '+')
		{
			return qfalse;
		}
	}

	return hasDigit;
}

static qboolean BeinfoCfg_IsHexDigit(char c)
{
	if (c >= '0' && c <= '9')
	{
		return qtrue;
	}
	if (c >= 'a' && c <= 'f')
	{
		return qtrue;
	}
	if (c >= 'A' && c <= 'F')
	{
		return qtrue;
	}
	return qfalse;
}

static int BeinfoCfg_HexNibble(char c)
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
	return 0;
}

static void BeinfoCfg_HexBytePairToFloat(const char* hex, float* out)
{
	int v;

	if (!hex || !out)
	{
		return;
	}
	v = BeinfoCfg_HexNibble(hex[0]) * 16 + BeinfoCfg_HexNibble(hex[1]);
	*out = (float)v / 255.0f;
}

static void BeinfoCfg_HexNibbleToFloat(char c, float* out)
{
	*out = (float)(BeinfoCfg_HexNibble(c) * 17) / 255.0f;
}

/*
 * Hex color: [#|0x]RGB, RGBA, RRGGBB or RRGGBBAA (no alpha: *a = -1).
 * *isBare is set when there is no '#'/'0x' prefix and all digits are decimal,
 * i.e. the token could also be a plain number (see BeinfoCfg_ParseHexColorArg).
 */
static qboolean BeinfoCfg_ParseHexColorToken(const char* token, float* r, float* g, float* b, float* a,
        qboolean* isBare)
{
	const char* p;
	int         len;
	int         i;
	qboolean    prefixed;
	qboolean    allDecimal;
	char        buf[MAX_TOKEN_CHARS];

	if (!token || !r || !g || !b || !a)
	{
		return qfalse;
	}

	Q_strncpyz(buf, token, sizeof(buf));
	BeinfoCfg_TrimValue(buf);
	p = buf;
	prefixed = qfalse;
	if (p[0] == '#')
	{
		p++;
		prefixed = qtrue;
	}
	else if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X'))
	{
		p += 2;
		prefixed = qtrue;
	}
	len = (int)strlen(p);
	if (!BeinfoCfg_IsHexColorLength(len))
	{
		return qfalse;
	}
	allDecimal = qtrue;
	for (i = 0; p[i]; i++)
	{
		if (!BeinfoCfg_IsHexDigit(p[i]))
		{
			return qfalse;
		}
		if (p[i] < '0' || p[i] > '9')
		{
			allDecimal = qfalse;
		}
	}

	if (len <= 4)
	{
		BeinfoCfg_HexNibbleToFloat(p[0], r);
		BeinfoCfg_HexNibbleToFloat(p[1], g);
		BeinfoCfg_HexNibbleToFloat(p[2], b);
		if (len == 4)
		{
			BeinfoCfg_HexNibbleToFloat(p[3], a);
		}
		else
		{
			*a = -1.0f;   /* not given */
		}
	}
	else
	{
		BeinfoCfg_HexBytePairToFloat(p + 0, r);
		BeinfoCfg_HexBytePairToFloat(p + 2, g);
		BeinfoCfg_HexBytePairToFloat(p + 4, b);
		if (len == 8)
		{
			BeinfoCfg_HexBytePairToFloat(p + 6, a);
		}
		else
		{
			*a = -1.0f;   /* not given */
		}
	}

	if (isBare)
	{
		*isBare = (!prefixed && allDecimal) ? qtrue : qfalse;
	}
	return qtrue;
}

/*
 * Parse token as a hex color. A bare all-decimal token ("100", "1000") that is
 * followed by another number on the same line is left for the "R G B A" form.
 * token must not point into COM_ParseExt's buffer (we peek the next token).
 */
static qboolean BeinfoCfg_ParseHexColorArg(const char* token, char** text, float* r, float* g, float* b, float* a)
{
	qboolean isBare;
	char*    save;
	char*    next;
	qboolean nextNumeric;

	if (!BeinfoCfg_ParseHexColorToken(token, r, g, b, a, &isBare))
	{
		return qfalse;
	}
	if (!isBare || !text || !*text)
	{
		return qtrue;
	}

	save = *text;
	next = COM_ParseExt(text, qfalse);
	nextNumeric = BeinfoCfg_TokenLooksNumeric(next);
	*text = save;
	return nextNumeric ? qfalse : qtrue;
}

static char beinfo_pendingToken[MAX_TOKEN_CHARS];

static void BeinfoCfg_PendingPush(const char* token)
{
	if (!token || !token[0])
	{
		return;
	}

	Q_strncpyz(beinfo_pendingToken, token, sizeof(beinfo_pendingToken));
}

/*
 * Skip value(s) for an unknown or unsupported key (no errors, no logging).
 */
static void BeinfoCfg_SkipKeyArguments(char** text)
{
	char*   token;
	char    tokenBuf[MAX_TOKEN_CHARS];
	float   skipR;
	float   skipG;
	float   skipB;
	float   skipA;

	if (!text || !*text)
	{
		return;
	}

	token = COM_ParseExt(text, qtrue);
	if (!token[0])
	{
		return;
	}
	if (!strcmp(token, "{") || !strcmp(token, "}"))
	{
		BeinfoCfg_PendingPush(token);
		return;
	}
	if (!strcmp(token, "="))
	{
		token = COM_ParseExt(text, qfalse);
		if (!token[0])
		{
			return;
		}
		if (!strcmp(token, "{") || !strcmp(token, "}"))
		{
			BeinfoCfg_PendingPush(token);
		}
		return;
	}

	Q_strncpyz(tokenBuf, token, sizeof(tokenBuf));
	if (BeinfoCfg_ParseHexColorArg(tokenBuf, text, &skipR, &skipG, &skipB, &skipA))
	{
		return;
	}

	if (!BeinfoCfg_TokenLooksNumeric(tokenBuf))
	{
		BeinfoCfg_PendingPush(tokenBuf);
		return;
	}

	while (1)
	{
		token = COM_ParseExt(text, qtrue);
		if (!token[0])
		{
			return;
		}
		if (!strcmp(token, "{") || !strcmp(token, "}"))
		{
			BeinfoCfg_PendingPush(token);
			return;
		}
		if (!BeinfoCfg_TokenLooksNumeric(token))
		{
			BeinfoCfg_PendingPush(token);
			return;
		}
	}
}

#if defined(Q3UI) || defined(UI)
static void BeinfoCfg_SetStatusServer(char* dest, int destSize, qboolean* hasFlag,
        const char* value)
{
	if (!dest || destSize <= 0 || !hasFlag || !value || !value[0])
	{
		return;
	}

	Q_strncpyz(dest, value, destSize);
	*hasFlag = qtrue;
}

static qboolean BeinfoCfg_UiKeyIsKnown(const char* key)
{
	if (!key || !key[0])
	{
		return qfalse;
	}

	if (!Q_stricmp(key, BEINFO_CFG_KEY_STATUS_SERVER1))
	{
		return qtrue;
	}
	if (!Q_stricmp(key, BEINFO_CFG_KEY_STATUS_SERVER2))
	{
		return qtrue;
	}

	return qfalse;
}
#endif

static qboolean BeinfoCfg_ReadStringValue(char** text, char* value, int valueSize)
{
	char* token;

	if (!text || !value || valueSize <= 0)
	{
		return qfalse;
	}

	value[0] = '\0';

	token = COM_ParseExt(text, qtrue);
	if (!token[0])
	{
		return qfalse;
	}
	if (!strcmp(token, "{") || !strcmp(token, "}"))
	{
		BeinfoCfg_PendingPush(token);
		return qfalse;
	}
	if (token[0] == '=')
	{
		token = COM_ParseExt(text, qfalse);
		if (!token[0])
		{
			return qfalse;
		}
		if (!strcmp(token, "{") || !strcmp(token, "}"))
		{
			BeinfoCfg_PendingPush(token);
			return qfalse;
		}
	}

	Q_strncpyz(value, token, valueSize);
	BeinfoCfg_TrimValue(value);
	return qtrue;
}

#if defined(Q3UI) || defined(UI)
static void BeinfoCfg_ApplyUiPair(const char* key, const char* value)
{
	if (!key || !key[0] || !value || !value[0])
	{
		return;
	}

	if (!Q_stricmp(key, BEINFO_CFG_KEY_STATUS_SERVER1))
	{
		BeinfoCfg_SetStatusServer(beinfo_statusServer1,
		        sizeof(beinfo_statusServer1), &beinfo_hasStatusServer1, value);
	}
	else if (!Q_stricmp(key, BEINFO_CFG_KEY_STATUS_SERVER2))
	{
		BeinfoCfg_SetStatusServer(beinfo_statusServer2,
		        sizeof(beinfo_statusServer2), &beinfo_hasStatusServer2, value);
	}
}
#endif

static void BeinfoCfg_SkipBracedBlock(char** text)
{
	char*   token;
	int     depth;

	if (!text || !*text)
	{
		return;
	}

	token = COM_ParseExt(text, qtrue);
	if (!token[0] || strcmp(token, "{"))
	{
		return;
	}

	depth = 1;
	while (depth > 0)
	{
		token = COM_ParseExt(text, qtrue);
		if (!token[0])
		{
			break;
		}
		if (!strcmp(token, "{"))
		{
			depth++;
		}
		else if (!strcmp(token, "}"))
		{
			depth--;
		}
	}
}

static void BeinfoCfg_ParseTtfFontEntry(char** text, const char* fontName)
{
	char*                token;
	char                 tokenBuf[MAX_TOKEN_CHARS];
	beinfoTtfFontTune_t* slot;
	float                scale;
	float                offset;
	float                shadowOffX;
	float                shadowOffY;
	qboolean             hasShadowOffset;

	if (!text || !*text || !fontName || !fontName[0])
	{
		return;
	}

	token = COM_ParseExt(text, qtrue);
	if (!token[0] || strcmp(token, "{"))
	{
		return;
	}

	if (beinfo_ttfFontCount >= BEINFO_TTF_FONTS_MAX)
	{
		/* Consume body; keep existing entries. */
		int depth = 1;
		while (depth > 0)
		{
			token = COM_ParseExt(text, qtrue);
			if (!token[0])
			{
				break;
			}
			if (!strcmp(token, "{"))
			{
				depth++;
			}
			else if (!strcmp(token, "}"))
			{
				depth--;
			}
		}
		return;
	}

	scale = 1.0f;
	offset = 0.0f;
	shadowOffX = 0.1f;
	shadowOffY = 0.1f;
	hasShadowOffset = qfalse;

	while (1)
	{
		if (beinfo_pendingToken[0])
		{
			Q_strncpyz(tokenBuf, beinfo_pendingToken, sizeof(tokenBuf));
			beinfo_pendingToken[0] = '\0';
			token = tokenBuf;
		}
		else
		{
			token = COM_ParseExt(text, qtrue);
			if (!token[0])
			{
				break;
			}
		}
		if (!strcmp(token, "}"))
		{
			break;
		}

		if (!Q_stricmp(token, "scale"))
		{
			token = COM_ParseExt(text, qtrue);
			if (!token[0] || !strcmp(token, "}") || !strcmp(token, "{"))
			{
				if (token[0] && (!strcmp(token, "}") || !strcmp(token, "{")))
				{
					BeinfoCfg_PendingPush(token);
				}
				break;
			}
			scale = (float)atof(token);
		}
		else if (!Q_stricmp(token, "offset"))
		{
			token = COM_ParseExt(text, qtrue);
			if (!token[0] || !strcmp(token, "}") || !strcmp(token, "{"))
			{
				if (token[0] && (!strcmp(token, "}") || !strcmp(token, "{")))
				{
					BeinfoCfg_PendingPush(token);
				}
				break;
			}
			offset = (float)atof(token);
		}
		else if (!Q_stricmp(token, "shadowOffset"))
		{
			token = COM_ParseExt(text, qtrue);
			if (!token[0] || !strcmp(token, "}") || !strcmp(token, "{"))
			{
				if (token[0] && (!strcmp(token, "}") || !strcmp(token, "{")))
				{
					BeinfoCfg_PendingPush(token);
				}
				break;
			}
			if (!BeinfoCfg_TokenLooksNumeric(token))
			{
				BeinfoCfg_PendingPush(token);
				continue;
			}
			shadowOffX = Com_Clamp(BEINFO_TTF_SHADOW_OFF_MIN, BEINFO_TTF_SHADOW_OFF_MAX,
			        (float)atof(token));
			shadowOffY = shadowOffX;
			token = COM_ParseExt(text, qtrue);
			if (token[0] && BeinfoCfg_TokenLooksNumeric(token))
			{
				shadowOffY = Com_Clamp(BEINFO_TTF_SHADOW_OFF_MIN, BEINFO_TTF_SHADOW_OFF_MAX,
				        (float)atof(token));
			}
			else if (token[0])
			{
				BeinfoCfg_PendingPush(token);
			}
			hasShadowOffset = qtrue;
		}
		else
		{
			/* Unknown key: skip one argument if present. */
			BeinfoCfg_SkipKeyArguments(text);
		}
	}

	slot = &beinfo_ttfFonts[beinfo_ttfFontCount];
	Q_strncpyz(slot->name, fontName, sizeof(slot->name));
	slot->scale = scale;
	slot->offset = offset;
	slot->shadowOffX = shadowOffX;
	slot->shadowOffY = shadowOffY;
	slot->hasShadowOffset = hasShadowOffset;
	beinfo_ttfFontCount++;
}

static void BeinfoCfg_ParseTtfFontsBlock(char** text)
{
	char* token;
	char  fontName[MAX_QPATH];

	if (!text || !*text)
	{
		return;
	}

	token = COM_ParseExt(text, qtrue);
	if (!token[0] || strcmp(token, "{"))
	{
		return;
	}

	while (1)
	{
		token = COM_ParseExt(text, qtrue);
		if (!token[0])
		{
			break;
		}
		if (!strcmp(token, "}"))
		{
			break;
		}

		Q_strncpyz(fontName, token, sizeof(fontName));
		BeinfoCfg_ParseTtfFontEntry(text, fontName);
	}
}

#if defined(Q3UI) || defined(UI)
static void BeinfoCfg_ParseUiBlock(char** text)
{
	char*       token;
	char        key[MAX_TOKEN_CHARS];
	char        value[MAX_TOKEN_CHARS];

	if (!text || !*text)
	{
		return;
	}

	beinfo_pendingToken[0] = '\0';

	token = COM_ParseExt(text, qtrue);
	if (!token[0] || strcmp(token, "{"))
	{
		return;
	}

	while (1)
	{
		if (beinfo_pendingToken[0])
		{
			Q_strncpyz(key, beinfo_pendingToken, sizeof(key));
			beinfo_pendingToken[0] = '\0';
		}
		else
		{
			token = COM_ParseExt(text, qtrue);
			if (!token[0])
			{
				break;
			}
			if (!strcmp(token, "}"))
			{
				break;
			}

			Q_strncpyz(key, token, sizeof(key));
		}

		if (BeinfoCfg_UiKeyIsKnown(key))
		{
			if (BeinfoCfg_ReadStringValue(text, value, sizeof(value)))
			{
				BeinfoCfg_ApplyUiPair(key, value);
			}
		}
		else
		{
			BeinfoCfg_SkipKeyArguments(text);
		}
	}
}
#endif

static qboolean BeinfoCfg_ParseFloatToken(char** text, float* out)
{
	char* token;

	if (!text || !out)
	{
		return qfalse;
	}

	token = COM_ParseExt(text, qtrue);
	if (!token[0])
	{
		return qfalse;
	}
	if (!strcmp(token, "{") || !strcmp(token, "}"))
	{
		BeinfoCfg_PendingPush(token);
		return qfalse;
	}

	BeinfoCfg_TrimValue(token);
	if (!BeinfoCfg_TokenLooksNumeric(token))
	{
		BeinfoCfg_PendingPush(token);
		return qfalse;
	}

	*out = (float)atof(token);
	return qtrue;
}

static qboolean BeinfoCfg_ParseBrightColorValues(char** text, float* r, float* g, float* b, float* a)
{
	char* token;
	char  tokenBuf[MAX_TOKEN_CHARS];

	if (!text || !r || !g || !b || !a)
	{
		return qfalse;
	}

	token = COM_ParseExt(text, qtrue);
	if (!token[0])
	{
		return qfalse;
	}
	if (!strcmp(token, "{") || !strcmp(token, "}"))
	{
		BeinfoCfg_PendingPush(token);
		return qfalse;
	}

	Q_strncpyz(tokenBuf, token, sizeof(tokenBuf));
	BeinfoCfg_TrimValue(tokenBuf);
	if (BeinfoCfg_ParseHexColorArg(tokenBuf, text, r, g, b, a))
	{
		return qtrue;
	}

	if (!BeinfoCfg_TokenLooksNumeric(tokenBuf))
	{
		BeinfoCfg_PendingPush(tokenBuf);
		return qfalse;
	}

	*r = (float)atof(tokenBuf);
	if (!BeinfoCfg_ParseFloatToken(text, g) || !BeinfoCfg_ParseFloatToken(text, b))
	{
		return qfalse;
	}
	if (BeinfoCfg_ParseFloatToken(text, a))
	{
		return qtrue;
	}
	*a = -1.0f;   /* not given: the opacity cvar applies */
	return qtrue;
}

static void BeinfoCfg_HandleColorKey(const char* key, int prefixLen, beinfoBrightColorFn_t handler, char** text)
{
	const char* classname;
	float       r;
	float       g;
	float       b;
	float       a;

	classname = key + prefixLen;

	if (!BeinfoCfg_ParseBrightColorValues(text, &r, &g, &b, &a))
	{
		return;
	}

	if (!classname[0])
	{
		return;
	}

	if (handler)
	{
		handler(classname, r, g, b, a);
	}
}

static void BeinfoCfg_ParseCgameEntry(const char* key, char** text)
{
	int prefixLen;

	if (!key || !key[0] || !text)
	{
		return;
	}

	prefixLen = (int)strlen(BEINFO_CFG_KEY_BRIGHT_PREFIX);
	if (!Q_stricmpn(key, BEINFO_CFG_KEY_BRIGHT_PREFIX, prefixLen))
	{
		BeinfoCfg_HandleColorKey(key, prefixLen, beinfo_brightColorHandler, text);
		return;
	}

	prefixLen = (int)strlen(BEINFO_CFG_KEY_FLASH_PREFIX);
	if (!Q_stricmpn(key, BEINFO_CFG_KEY_FLASH_PREFIX, prefixLen))
	{
		BeinfoCfg_HandleColorKey(key, prefixLen, beinfo_flashColorHandler, text);
		return;
	}

	if (!Q_stricmp(key, BEINFO_CFG_KEY_KILLCAM_FONT))
	{
		BeinfoCfg_ReadStringValue(text, beinfo_killcamFont, sizeof(beinfo_killcamFont));
		return;
	}

	BeinfoCfg_SkipKeyArguments(text);
}

static void BeinfoCfg_ParseCgameBlock(char** text)
{
	char*       token;
	char        key[MAX_TOKEN_CHARS];

	if (!text || !*text)
	{
		return;
	}

	beinfo_pendingToken[0] = '\0';

	token = COM_ParseExt(text, qtrue);
	if (!token[0] || strcmp(token, "{"))
	{
		return;
	}

	while (1)
	{
		if (beinfo_pendingToken[0])
		{
			Q_strncpyz(key, beinfo_pendingToken, sizeof(key));
			beinfo_pendingToken[0] = '\0';
		}
		else
		{
			token = COM_ParseExt(text, qtrue);
			if (!token[0])
			{
				break;
			}
			if (!strcmp(token, "}"))
			{
				break;
			}

			Q_strncpyz(key, token, sizeof(key));
		}

		BeinfoCfg_ParseCgameEntry(key, text);
	}
}

static void BeinfoCfg_ParseAddVarBlock(char** text)
{
	char*       token;

	if (!text || !*text)
	{
		return;
	}

	token = COM_ParseExt(text, qtrue);
	if (!token[0] || strcmp(token, "{"))
	{
		return;
	}

	while (1)
	{
		token = COM_ParseExt(text, qtrue);
		if (!token[0])
		{
			break;
		}
		if (!strcmp(token, "}"))
		{
			break;
		}

		if (!Q_stricmp(token, "ui"))
		{
#if defined(Q3UI) || defined(UI)
			BeinfoCfg_ParseUiBlock(text);
#else
			BeinfoCfg_SkipBracedBlock(text);
#endif
		}
		else if (!Q_stricmp(token, "cgame"))
		{
			/* ui: the colors the menu shows (BeinfoCfg_GetColor) */
			BeinfoCfg_ParseCgameBlock(text);
		}
		else if (!Q_stricmp(token, "ttfFonts"))
		{
			BeinfoCfg_ParseTtfFontsBlock(text);
		}
		else
		{
			BeinfoCfg_SkipBracedBlock(text);
		}
	}
}

static void BeinfoCfg_ParseBuffer(char* buf)
{
	char*       text;
	char*       token;

	if (!buf)
	{
		return;
	}

	text = buf;
	while (1)
	{
		token = COM_ParseExt(&text, qtrue);
		if (!token[0])
		{
			break;
		}
		if (!Q_stricmp(token, "AddVar"))
		{
			BeinfoCfg_ParseAddVarBlock(&text);
		}
	}
}

#if defined(CGAME)
void BeinfoCfg_SetBrightColorHandler(beinfoBrightColorFn_t fn)
{
	beinfo_brightColorHandler = fn;
}

void BeinfoCfg_SetFlashColorHandler(beinfoBrightColorFn_t fn)
{
	beinfo_flashColorHandler = fn;
}

#endif

const char* BeinfoCfg_GetKillcamFont(void)
{
	return beinfo_killcamFont;
}

#if defined(Q3UI) || defined(UI)
/*
===========================================================================
Menu side: the colors of the cgame block, and writing them back.

The menu reads brightcolor_* / flashcolor_* of beinfo_colorKeys into a cache
(the same parser cgame uses) and edits the file as text, so comments, other
keys and blocks stay as they are. No file: a small one is made.
===========================================================================
*/

#define BEINFO_UI_KEYS_MAX 64

static vec4_t   beinfo_uiColor[BEINFO_UI_KEYS_MAX];   /* [3] < 0 - no alpha in the file */
static qboolean beinfo_uiHas[BEINFO_UI_KEYS_MAX];

static void BeinfoCfg_UiCacheColor(const char* prefix, const char* classname, float r, float g, float b, float a)
{
	const beinfoColorKey_t* k;
	int                     i;

	k = BeinfoColors_FindKey(va("%s%s", prefix, classname));
	if (!k)
	{
		return;
	}
	i = (int)(k - beinfo_colorKeys);
	if (i < 0 || i >= BEINFO_UI_KEYS_MAX)
	{
		return;
	}
	beinfo_uiColor[i][0] = r;
	beinfo_uiColor[i][1] = g;
	beinfo_uiColor[i][2] = b;
	beinfo_uiColor[i][3] = a;
	beinfo_uiHas[i] = qtrue;
}

static void BeinfoCfg_UiBrightColor(const char* classname, float r, float g, float b, float a)
{
	BeinfoCfg_UiCacheColor(BEINFO_KEY_BRIGHT_PREFIX, classname, r, g, b, a);
}

static void BeinfoCfg_UiFlashColor(const char* classname, float r, float g, float b, float a)
{
	BeinfoCfg_UiCacheColor(BEINFO_KEY_FLASH_PREFIX, classname, r, g, b, a);
}

qboolean BeinfoCfg_GetColor(const char* key, vec4_t out)
{
	const beinfoColorKey_t* k;
	int                     i;

	k = BeinfoColors_FindKey(key);
	if (!k || !out)
	{
		return qfalse;
	}
	i = (int)(k - beinfo_colorKeys);
	if (i < 0 || i >= BEINFO_UI_KEYS_MAX || !beinfo_uiHas[i])
	{
		return qfalse;
	}
	Vector4Copy(beinfo_uiColor[i], out);
	return qtrue;
}

/* ---- text editing ---- */

static char beinfo_editBuf[BEINFO_CFG_READ_MAX];

static const char beinfo_header[] =
    "# =============================================================================\n"
    "# beconfigs/beinfo.cfg - OSP2-BE settings that are not cvars\n"
    "# The menu (Settings) edits the colors and the killcam font here; editing by hand is fine too.\n"
    "#\n"
    "#   ttfFonts - per-font scale / offset / shadowOffset (override be_ttf*)\n"
    "#   cgame    - interface_killcam_font <name|index>   font of REPLAY in the killcam\n"
    "#            - brightcolor_<classname> #RRGGBB[AA]   bright items / weapons\n"
    "#            - flashcolor_weapon_<name> #RRGGBB[AA]  muzzle flash\n"
    "#   Colors also as R G B [A] (0..1). No alpha: cg_brightWeaponsOpaque /\n"
    "#   cg_brightItemsOpaque apply. All keys with examples: beinfo.cfg.example\n"
    "# =============================================================================\n";

/* a line of the example's header ("remove .example from the name"): the file is a copy of it */
#define BEINFO_EXAMPLE_MARK "\xD0\xA3\xD0\xB1\xD0\xB5\xD1\x80\xD0\xB8\xD1\x82\xD0\xB5"

static const char beinfo_newBody[] =
    "\n"
    "AddVar\n"
    "{\n"
    "\tcgame\n"
    "\t{\n"
    "\t}\n"
    "}\n";

static qboolean BeinfoCfg_IsSpace(char c)
{
	return (c == ' ' || c == '\t' || c == '\r' || c == '\n') ? qtrue : qfalse;
}

static qboolean BeinfoCfg_IsWordChar(char c)
{
	return (c && !BeinfoCfg_IsSpace(c) && c != '{' && c != '}' && c != ';' && c != '=') ? qtrue : qfalse;
}

/* replace len chars at pos with ins; qfalse if it does not fit */
static qboolean BeinfoCfg_Splice(char* buf, int bufSize, int pos, int len, const char* ins)
{
	int total = (int)strlen(buf);
	int insLen = (int)strlen(ins);

	if (total - len + insLen >= bufSize)
	{
		return qfalse;
	}
	memmove(buf + pos + insLen, buf + pos + len, total - pos - len + 1);
	memcpy(buf + pos, ins, insLen);
	return qtrue;
}

/*
Walk the text the way the parser reads it (comments skipped) and find:
the statements of key inside AddVar { cgame { } } (start, end incl. ';'),
the '}' closing cgame and the '}' closing AddVar. -1 if absent.
*/
#define BEINFO_EDIT_HITS_MAX 8

typedef struct
{
	int hitStart[BEINFO_EDIT_HITS_MAX];
	int hitEnd[BEINFO_EDIT_HITS_MAX];
	int hits;
	int cgameClose;
	int addVarClose;
} beinfoEditScan_t;

static void BeinfoCfg_ScanText(const char* buf, const char* key, beinfoEditScan_t* sc)
{
	const char* p = buf;
	char        word[MAX_TOKEN_CHARS];
	char        last[MAX_TOKEN_CHARS];
	int         depth = 0;
	int         addVarDepth = -1;   /* depth inside AddVar's braces */
	int         cgameDepth = -1;
	qboolean    lineStart = qtrue;

	Com_Memset(sc, 0, sizeof(*sc));
	sc->cgameClose = -1;
	sc->addVarClose = -1;
	last[0] = '\0';

	while (*p)
	{
		if (*p == '\n')
		{
			lineStart = qtrue;
			p++;
			continue;
		}
		if (BeinfoCfg_IsSpace(*p))
		{
			p++;
			continue;
		}
		/* comments: as BeinfoCfg_StripCommentLines and COM_ParseExt */
		if ((*p == '#' && (lineStart || (p > buf && BeinfoCfg_IsSpace(p[-1])))
		        && (lineStart || !BeinfoCfg_IsHashHexColor(p))) ||
		        (p[0] == '/' && p[1] == '/'))
		{
			while (*p && *p != '\n')
			{
				p++;
			}
			continue;
		}
		if (p[0] == '/' && p[1] == '*')
		{
			p += 2;
			while (*p && !(p[0] == '*' && p[1] == '/'))
			{
				p++;
			}
			if (*p)
			{
				p += 2;
			}
			continue;
		}
		lineStart = qfalse;

		if (*p == '{')
		{
			depth++;
			if (addVarDepth < 0 && !Q_stricmp(last, "AddVar"))
			{
				addVarDepth = depth;
			}
			else if (cgameDepth < 0 && addVarDepth > 0 && depth == addVarDepth + 1 && !Q_stricmp(last, "cgame"))
			{
				cgameDepth = depth;
			}
			last[0] = '\0';
			p++;
			continue;
		}
		if (*p == '}')
		{
			if (depth == cgameDepth && sc->cgameClose < 0)
			{
				sc->cgameClose = (int)(p - buf);
			}
			else if (depth == addVarDepth && sc->addVarClose < 0)
			{
				sc->addVarClose = (int)(p - buf);
			}
			depth--;
			last[0] = '\0';
			p++;
			continue;
		}
		if (*p == ';' || *p == '=')
		{
			p++;
			continue;
		}

		/* a word */
		{
			const char* start = p;
			int         n = 0;

			while (BeinfoCfg_IsWordChar(*p))
			{
				if (n < (int)sizeof(word) - 1)
				{
					word[n++] = *p;
				}
				p++;
			}
			word[n] = '\0';

			if (cgameDepth > 0 && depth == cgameDepth && sc->cgameClose < 0 && !Q_stricmp(word, key) &&
			        (start == buf || BeinfoCfg_IsSpace(start[-1]) || start[-1] == ';' || start[-1] == '{'))
			{
				/* the statement: up to ';' or the end of the line */
				const char* e = p;

				while (*e && *e != ';' && *e != '\n' && *e != '}')
				{
					e++;
				}
				if (*e == ';')
				{
					e++;
				}
				if (sc->hits < BEINFO_EDIT_HITS_MAX)
				{
					sc->hitStart[sc->hits] = (int)(start - buf);
					sc->hitEnd[sc->hits] = (int)(e - buf);
					sc->hits++;
				}
				p = e;
				last[0] = '\0';
				continue;
			}
			Q_strncpyz(last, word, sizeof(last));
		}
	}
}

/* remove [start, end); the whole line when nothing else is on it */
static void BeinfoCfg_RemoveStatement(char* buf, int start, int end)
{
	int ls = start;
	int le = end;

	while (ls > 0 && (buf[ls - 1] == ' ' || buf[ls - 1] == '\t'))
	{
		ls--;
	}
	while (buf[le] == ' ' || buf[le] == '\t' || buf[le] == '\r')
	{
		le++;
	}
	/* a comment after the statement goes with it when the line holds nothing else */
	if ((ls == 0 || buf[ls - 1] == '\n') && (buf[le] == '#' || (buf[le] == '/' && buf[le + 1] == '/')))
	{
		while (buf[le] && buf[le] != '\n')
		{
			le++;
		}
	}
	if ((ls == 0 || buf[ls - 1] == '\n') && (buf[le] == '\n' || !buf[le]))
	{
		if (buf[le] == '\n')
		{
			le++;
		}
		BeinfoCfg_Splice(buf, sizeof(beinfo_editBuf), ls, le - ls, "");
		return;
	}
	BeinfoCfg_Splice(buf, sizeof(beinfo_editBuf), start, end - start, "");
}

/* insert a line before the '}' at pos, indented one step deeper than the brace */
static qboolean BeinfoCfg_InsertBefore(char* buf, int pos, const char* text)
{
	char indent[32];
	int  ls = pos;
	int  n = 0;

	while (ls > 0 && (buf[ls - 1] == ' ' || buf[ls - 1] == '\t'))
	{
		ls--;
	}
	if (ls == 0 || buf[ls - 1] == '\n')
	{
		/* the brace is alone at the line start: a new line above it */
		while (ls + n < pos && n < (int)sizeof(indent) - 1)
		{
			indent[n] = buf[ls + n];
			n++;
		}
		indent[n] = '\0';
		return BeinfoCfg_Splice(buf, sizeof(beinfo_editBuf), ls, 0, va("%s\t%s\n", indent, text));
	}
	return BeinfoCfg_Splice(buf, sizeof(beinfo_editBuf), pos, 0, va("\n\t%s\n", text));
}

static qboolean BeinfoCfg_ReadEditBuf(void)
{
	fileHandle_t f;
	int          len;

	len = trap_FS_FOpenFile(BEINFO_CFG_FILE, &f, FS_READ);
	if (len <= 0)
	{
		if (f)
		{
			trap_FS_FCloseFile(f);
		}
		Q_strncpyz(beinfo_editBuf, beinfo_header, sizeof(beinfo_editBuf));
		Q_strcat(beinfo_editBuf, sizeof(beinfo_editBuf), beinfo_newBody);
		return qtrue;
	}
	if (len >= (int)sizeof(beinfo_editBuf))
	{
		trap_FS_FCloseFile(f);
		Com_Printf("^3beinfo.cfg is too big to edit from the menu (%i bytes)\n", len);
		return qfalse;
	}
	trap_FS_Read(beinfo_editBuf, len, f);
	trap_FS_FCloseFile(f);
	beinfo_editBuf[len] = '\0';
	return qtrue;
}

/* the file is a copy of beinfo.cfg.example: its leading comments become the usual header */
static void BeinfoCfg_FixHeader(void)
{
	char* p = beinfo_editBuf;
	char* eol;
	char  save;
	int   end;

	/* the leading block: comment and empty lines */
	while (*p)
	{
		char* s = p;

		while (*s == ' ' || *s == '\t' || *s == '\r')
		{
			s++;
		}
		if (*s != '#' && *s != '\n' && *s)
		{
			break;
		}
		eol = strchr(p, '\n');
		p = eol ? eol + 1 : p + strlen(p);
	}
	/* keep the empty lines after the comments */
	while (p > beinfo_editBuf && (p[-1] == '\n' || p[-1] == '\r'))
	{
		p--;
	}
	end = (int)(p - beinfo_editBuf);
	if (end <= 0)
	{
		return;
	}

	save = beinfo_editBuf[end];
	beinfo_editBuf[end] = '\0';
	if (!strstr(beinfo_editBuf, BEINFO_EXAMPLE_MARK))
	{
		beinfo_editBuf[end] = save;
		return;
	}
	beinfo_editBuf[end] = save;

	/* beinfo_header ends with '\n', the block here does not */
	{
		char header[sizeof(beinfo_header)];
		int  len;

		Q_strncpyz(header, beinfo_header, sizeof(header));
		len = (int)strlen(header);
		if (len > 0 && header[len - 1] == '\n')
		{
			header[len - 1] = '\0';
		}
		BeinfoCfg_Splice(beinfo_editBuf, sizeof(beinfo_editBuf), 0, end, header);
	}
}

static void BeinfoCfg_WriteEditBuf(void)
{
	fileHandle_t f;
	uiClientState_t cs;
	const char*  p;
	const char*  nl;

	trap_FS_FOpenFile(BEINFO_CFG_FILE, &f, FS_WRITE);
	if (!f)
	{
		Com_Printf("^3Can't write " BEINFO_CFG_FILE "\n");
		return;
	}
	if (strstr(beinfo_editBuf, "\r\n"))
	{
		/* a CRLF file stays CRLF: the lines the menu added get '\r' too */
		p = beinfo_editBuf;
		while ((nl = strchr(p, '\n')) != NULL)
		{
			if (nl > p && nl[-1] == '\r')
			{
				trap_FS_Write(p, (int)(nl - p) + 1, f);
			}
			else
			{
				trap_FS_Write(p, (int)(nl - p), f);
				trap_FS_Write("\r\n", 2, f);
			}
			p = nl + 1;
		}
		if (*p)
		{
			trap_FS_Write(p, (int)strlen(p), f);
		}
	}
	else
	{
		trap_FS_Write(beinfo_editBuf, (int)strlen(beinfo_editBuf), f);
	}
	trap_FS_FCloseFile(f);

	BeinfoCfg_Load();

	/* the game is running: cgame reads the colors again */
	trap_GetClientState(&cs);
	if (cs.connState == CA_ACTIVE)
	{
		trap_Cmd_ExecuteText(EXEC_APPEND, "be_reloadBeinfo\n");
	}
}

static int BeinfoCfg_FloatToByte(float v)
{
	int b = (int)(v * 255.0f + 0.5f);

	return b < 0 ? 0 : (b > 255 ? 255 : b);
}

/* "RRGGBB", or "RRGGBBAA" when a >= 0. The QVM printf has no %X. */
void BeinfoCfg_ColorToHex(const float* rgb, float a, char out[9])
{
	static const char digits[] = "0123456789ABCDEF";
	int               i;
	int               n;
	int               v;

	n = a >= 0.0f ? 4 : 3;
	for (i = 0; i < n; i++)
	{
		v = BeinfoCfg_FloatToByte(i < 3 ? rgb[i] : a);
		out[i * 2] = digits[(v >> 4) & 15];
		out[i * 2 + 1] = digits[v & 15];
	}
	out[n * 2] = '\0';
}

/* "key value;" into beinfo_editBuf; value NULL removes the key */
static qboolean BeinfoCfg_EditKey(const char* key, const char* value)
{
	beinfoEditScan_t sc;
	char             stmt[MAX_QPATH + 64];
	int              i;

	BeinfoCfg_ScanText(beinfo_editBuf, key, &sc);

	if (!value)
	{
		/* reset: drop every statement of the key, last first */
		for (i = sc.hits - 1; i >= 0; i--)
		{
			BeinfoCfg_RemoveStatement(beinfo_editBuf, sc.hitStart[i], sc.hitEnd[i]);
		}
		return qtrue;
	}

	Com_sprintf(stmt, sizeof(stmt), "%s %s;", key, value);

	if (sc.hits)
	{
		/* the last one is what the parser keeps: replace it, drop the others */
		i = sc.hits - 1;
		if (!BeinfoCfg_Splice(beinfo_editBuf, sizeof(beinfo_editBuf), sc.hitStart[i], sc.hitEnd[i] - sc.hitStart[i], stmt))
		{
			return qfalse;
		}
		for (i = sc.hits - 2; i >= 0; i--)
		{
			BeinfoCfg_RemoveStatement(beinfo_editBuf, sc.hitStart[i], sc.hitEnd[i]);
		}
		return qtrue;
	}
	if (sc.cgameClose >= 0)
	{
		return BeinfoCfg_InsertBefore(beinfo_editBuf, sc.cgameClose, stmt);
	}
	if (sc.addVarClose >= 0)
	{
		return BeinfoCfg_InsertBefore(beinfo_editBuf, sc.addVarClose, va("cgame\n\t{\n\t\t%s\n\t}", stmt));
	}
	i = (int)strlen(beinfo_editBuf);
	return BeinfoCfg_Splice(beinfo_editBuf, sizeof(beinfo_editBuf), i, 0,
	                        va("%sAddVar\n{\n\tcgame\n\t{\n\t\t%s\n\t}\n}\n",
	                           (i && beinfo_editBuf[i - 1] != '\n') ? "\n" : "", stmt));
}

/*
The strip of a color row picks every frame while dragged: the file is written
a moment after the last change (BeinfoCfg_Frame), the cache shows it at once.
*/
#define BEINFO_PENDING_NONE   0
#define BEINFO_PENDING_SET    1
#define BEINFO_PENDING_REMOVE 2
#define BEINFO_FLUSH_DELAY    400

static int      beinfo_pending[BEINFO_UI_KEYS_MAX];
static int      beinfo_killcamPending;
static qboolean beinfo_dirty;
static int      beinfo_changeTime;

qboolean BeinfoCfg_SetKillcamFont(const char* font)
{
	if (font && font[0])
	{
		Q_strncpyz(beinfo_killcamFont, font, sizeof(beinfo_killcamFont));
		beinfo_killcamPending = BEINFO_PENDING_SET;
	}
	else
	{
		beinfo_killcamFont[0] = '\0';
		beinfo_killcamPending = BEINFO_PENDING_REMOVE;
	}
	beinfo_dirty = qtrue;
	beinfo_changeTime = trap_Milliseconds();
	return qtrue;
}

qboolean BeinfoCfg_SetColor(const char* key, const float* rgb)
{
	const beinfoColorKey_t* k;
	int                     i;

	k = BeinfoColors_FindKey(key);
	if (!k)
	{
		return qfalse;
	}
	i = (int)(k - beinfo_colorKeys);
	if (i < 0 || i >= BEINFO_UI_KEYS_MAX)
	{
		return qfalse;
	}

	if (rgb)
	{
		if (!beinfo_uiHas[i])
		{
			beinfo_uiColor[i][3] = -1.0f;   /* new key: no alpha, the opacity cvar applies */
		}
		VectorCopy(rgb, beinfo_uiColor[i]);
		beinfo_uiHas[i] = qtrue;
		beinfo_pending[i] = BEINFO_PENDING_SET;
	}
	else
	{
		beinfo_uiHas[i] = qfalse;
		beinfo_pending[i] = BEINFO_PENDING_REMOVE;
	}
	beinfo_dirty = qtrue;
	beinfo_changeTime = trap_Milliseconds();
	return qtrue;
}

void BeinfoCfg_Flush(void)
{
	int      i;
	qboolean ok;

	if (!beinfo_dirty)
	{
		return;
	}
	beinfo_dirty = qfalse;

	if (!BeinfoCfg_ReadEditBuf())
	{
		Com_Memset(beinfo_pending, 0, sizeof(beinfo_pending));
		return;
	}

	ok = qtrue;
	for (i = 0; i < beinfo_colorKeyCount && i < BEINFO_UI_KEYS_MAX; i++)
	{
		if (beinfo_pending[i] == BEINFO_PENDING_SET)
		{
			char hex[10];

			/* an alpha the file already had stays */
			hex[0] = '#';
			BeinfoCfg_ColorToHex(beinfo_uiColor[i], beinfo_uiColor[i][3], hex + 1);
			if (!BeinfoCfg_EditKey(beinfo_colorKeys[i].key, hex))
			{
				ok = qfalse;
			}
		}
		else if (beinfo_pending[i] == BEINFO_PENDING_REMOVE)
		{
			if (!BeinfoCfg_EditKey(beinfo_colorKeys[i].key, NULL))
			{
				ok = qfalse;
			}
		}
	}
	Com_Memset(beinfo_pending, 0, sizeof(beinfo_pending));

	if (beinfo_killcamPending != BEINFO_PENDING_NONE)
	{
		if (!BeinfoCfg_EditKey(BEINFO_CFG_KEY_KILLCAM_FONT,
		                       beinfo_killcamPending == BEINFO_PENDING_SET ? beinfo_killcamFont : NULL))
		{
			ok = qfalse;
		}
		beinfo_killcamPending = BEINFO_PENDING_NONE;
	}

	BeinfoCfg_FixHeader();

	if (!ok)
	{
		Com_Printf("^3beinfo.cfg: no room to write the changes\n");
		BeinfoCfg_Load();
		return;
	}
	BeinfoCfg_WriteEditBuf();
}

void BeinfoCfg_Frame(void)
{
	if (beinfo_dirty && trap_Milliseconds() - beinfo_changeTime >= BEINFO_FLUSH_DELAY)
	{
		BeinfoCfg_Flush();
	}
}
#endif

void BeinfoCfg_Load(void)
{
	fileHandle_t    f;
	int             len;
	static char     fileBuf[BEINFO_CFG_READ_MAX];

	beinfo_hasStatusServer1 = qfalse;
	beinfo_hasStatusServer2 = qfalse;
	beinfo_statusServer1[0] = '\0';
	beinfo_statusServer2[0] = '\0';
	beinfo_ttfFontCount = 0;
	Com_Memset(beinfo_ttfFonts, 0, sizeof(beinfo_ttfFonts));
	beinfo_killcamFont[0] = '\0';
#if defined(Q3UI) || defined(UI)
	Com_Memset(beinfo_uiHas, 0, sizeof(beinfo_uiHas));
	beinfo_brightColorHandler = BeinfoCfg_UiBrightColor;
	beinfo_flashColorHandler = BeinfoCfg_UiFlashColor;
#endif

	len = trap_FS_FOpenFile(BEINFO_CFG_FILE, &f, FS_READ);
	if (len <= 0)
	{
		if (f)
		{
			trap_FS_FCloseFile(f);
		}
		return;
	}

	if (len >= (int)sizeof(fileBuf))
	{
		len = sizeof(fileBuf) - 1;
	}

	trap_FS_Read(fileBuf, len, f);
	trap_FS_FCloseFile(f);
	fileBuf[len] = '\0';

	BeinfoCfg_StripCommentLines(fileBuf);
	BeinfoCfg_ParseBuffer(fileBuf);
}

const char* BeinfoCfg_GetStatusServerPrimary(void)
{
	if (beinfo_hasStatusServer1)
	{
		return beinfo_statusServer1;
	}
	return BEINFO_CFG_DEFAULT_STATUS_PRIMARY;
}

const char* BeinfoCfg_GetStatusServerAlternate(void)
{
	if (beinfo_hasStatusServer2)
	{
		return beinfo_statusServer2;
	}
	return BEINFO_CFG_DEFAULT_STATUS_ALTERNATE;
}

qboolean BeinfoCfg_GetTtfFontTune(const char* name, float* scale, float* offset)
{
	int i;

	if (scale)
	{
		*scale = 1.0f;
	}
	if (offset)
	{
		*offset = 0.0f;
	}
	if (!name || !name[0] || !scale || !offset)
	{
		return qfalse;
	}

	for (i = 0; i < beinfo_ttfFontCount; i++)
	{
		if (!Q_stricmp(beinfo_ttfFonts[i].name, name))
		{
			*scale = beinfo_ttfFonts[i].scale;
			*offset = beinfo_ttfFonts[i].offset;
			return qtrue;
		}
	}
	return qfalse;
}

qboolean BeinfoCfg_GetTtfFontShadow(const char* name, float* offX, float* offY)
{
	int i;

	if (!name || !name[0] || !offX || !offY)
	{
		return qfalse;
	}

	for (i = 0; i < beinfo_ttfFontCount; i++)
	{
		if (!Q_stricmp(beinfo_ttfFonts[i].name, name))
		{
			if (!beinfo_ttfFonts[i].hasShadowOffset)
			{
				return qfalse;
			}
			*offX = beinfo_ttfFonts[i].shadowOffX;
			*offY = beinfo_ttfFonts[i].shadowOffY;
			return qtrue;
		}
	}
	return qfalse;
}
