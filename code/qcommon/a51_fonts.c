/*
===========================================================================
a51_fonts.c - pre-baked "a51font" atlas fonts (cgame + ui)

File format (one directive per line):
  a51font 1                       header ("a51symbols 1" for a symbols file)
  page <n> <image> <w> <h>        atlas page; glyphs that follow use it
  symbols <cfg>                   fallback file for codes the font lacks
  gscale <s>                      glyph scale: the line cell is <LOD size> / s pixels (default 1)
  baseline <frac>                 baseline position as a fraction of that cell
  lod <size> ...                  starts a LOD; <size> is its line height in pixels
  g <code> <x> <y> <w> <h> <xoff> <yoff> <adv26.6> [...]
Other directives (vmetrics, vscale, tabdigits, mono, tabadv, kern,
foot, name) are skipped.

Every LOD is stored in the units of the largest LOD, so the draw code can
treat all of them alike; only the texture coordinates come from the LOD.
===========================================================================
*/

#include "q_shared.h"
#include "a51_fonts.h"

#define A51_FILE_MAX   32768
#define A51_PAGES_MAX  4

typedef struct
{
	short x, y, w, h;
	short xoff, yoff;
	int   adv; /* 26.6 */
	byte  page;
	byte  present;
} a51RawGlyph_t;

typedef struct
{
	int           size;
	a51RawGlyph_t g[GLYPHS_PER_FONT];
} a51RawLod_t;

typedef struct
{
	qhandle_t   pageShader[A51_PAGES_MAX];
	int         pageW[A51_PAGES_MAX];
	int         pageH[A51_PAGES_MAX];
	a51RawLod_t lods[A51_FONTS_LODS];
	int         lodCount;
	float       baseline;
	float       gscale;
	char        symbolsPath[MAX_QPATH];
} a51RawFile_t;

typedef struct
{
	fontAtlasInfo_t info;
	short           xoff[GLYPHS_PER_FONT];
	int             pixelSize;
} a51Lod_t;

typedef struct
{
	int      fontIndex;
	int      lodCount;
	a51Lod_t lods[A51_FONTS_LODS];
} a51Font_t;

static A51Fonts_Hooks a51_hooks;
static qboolean       a51_hooksSet;
static a51Font_t      a51_fonts[A51_FONTS_MAX];
static int            a51_count;
static int            a51_serial;

/* Parse scratch: one font file and one symbols file at a time. */
static char           a51_buf[A51_FILE_MAX];
static a51RawFile_t   a51_rawFont;
static a51RawFile_t   a51_rawSymbols;
static char           a51_rawSymbolsPath[MAX_QPATH];
static qboolean       a51_rawSymbolsValid;

static void A51_Print(const char* msg)
{
	if (a51_hooks.print)
	{
		a51_hooks.print(msg);
	}
}

void A51Fonts_SetHooks(const A51Fonts_Hooks* hooks)
{
	if (!hooks)
	{
		Com_Memset(&a51_hooks, 0, sizeof(a51_hooks));
		a51_hooksSet = qfalse;
		return;
	}
	a51_hooks = *hooks;
	a51_hooksSet = qtrue;
}

void A51Fonts_Reset(void)
{
	a51_count = 0;
	a51_serial++;
	a51_rawSymbolsValid = qfalse;
	a51_rawSymbolsPath[0] = '\0';
}

static int A51_Round(float v)
{
	return (int)(v >= 0.0f ? v + 0.5f : v - 0.5f);
}

static int A51_NextInt(char** text)
{
	return atoi(COM_ParseExt(text, qfalse));
}

/*
================
A51_ReadFile

Returns qfalse if the file is missing or does not start with header.
================
*/
static qboolean A51_ReadFile(const char* path, const char* header, char** textOut)
{
	fileHandle_t f;
	int          len;
	char*        text;
	char*        token;

	if (!a51_hooksSet || !a51_hooks.fsOpen || !a51_hooks.fsRead || !a51_hooks.fsClose)
	{
		return qfalse;
	}

	len = a51_hooks.fsOpen(path, &f, FS_READ);
	if (f == FS_INVALID_HANDLE)
	{
		return qfalse;
	}
	if (len >= A51_FILE_MAX)
	{
		A51_Print(va(S_COLOR_YELLOW "A51Fonts: %s is too long (%i), truncated\n", path, len));
		len = A51_FILE_MAX - 1;
	}
	a51_hooks.fsRead(a51_buf, len, f);
	a51_hooks.fsClose(f);
	a51_buf[len] = '\0';

	text = a51_buf;
	COM_BeginParseSession(path);
	token = COM_ParseExt(&text, qtrue);
	if (Q_stricmp(token, header) != 0)
	{
		return qfalse;
	}
	SkipRestOfLine(&text);
	*textOut = text;
	return qtrue;
}

static qboolean A51_ParseFile(const char* path, const char* header, a51RawFile_t* out)
{
	char*        text;
	char*        token;
	a51RawLod_t* lod;
	int          page;
	int          code;
	a51RawGlyph_t* g;

	if (!A51_ReadFile(path, header, &text))
	{
		return qfalse;
	}

	Com_Memset(out, 0, sizeof(*out));
	out->baseline = 0.75f;
	out->gscale = 1.0f;
	lod = NULL;
	page = 0;

	while (1)
	{
		token = COM_ParseExt(&text, qtrue);
		if (!token[0])
		{
			break;
		}

		if (!Q_stricmp(token, "g"))
		{
			if (lod)
			{
				code = A51_NextInt(&text);
				if (code >= 0 && code < GLYPHS_PER_FONT)
				{
					g = &lod->g[code];
					g->x = (short)A51_NextInt(&text);
					g->y = (short)A51_NextInt(&text);
					g->w = (short)A51_NextInt(&text);
					g->h = (short)A51_NextInt(&text);
					g->xoff = (short)A51_NextInt(&text);
					g->yoff = (short)A51_NextInt(&text);
					g->adv = A51_NextInt(&text);
					g->page = (byte)page;
					g->present = 1;
				}
			}
		}
		else if (!Q_stricmp(token, "lod"))
		{
			if (out->lodCount < A51_FONTS_LODS)
			{
				lod = &out->lods[out->lodCount++];
				lod->size = A51_NextInt(&text);
				if (lod->size < 1)
				{
					lod->size = 1;
				}
			}
			else
			{
				lod = NULL;
				A51_Print(va(S_COLOR_YELLOW "A51Fonts: %s has more than %d LODs, ignoring the rest\n", path, A51_FONTS_LODS));
			}
		}
		else if (!Q_stricmp(token, "page"))
		{
			page = A51_NextInt(&text);
			if (page < 0 || page >= A51_PAGES_MAX)
			{
				A51_Print(va(S_COLOR_YELLOW "A51Fonts: %s bad page index %d\n", path, page));
				page = 0;
			}
			token = COM_ParseExt(&text, qfalse);
			out->pageShader[page] = a51_hooks.registerShader ? a51_hooks.registerShader(token) : 0;
			out->pageW[page] = A51_NextInt(&text);
			out->pageH[page] = A51_NextInt(&text);
		}
		else if (!Q_stricmp(token, "symbols"))
		{
			Q_strncpyz(out->symbolsPath, COM_ParseExt(&text, qfalse), sizeof(out->symbolsPath));
		}
		else if (!Q_stricmp(token, "baseline"))
		{
			out->baseline = atof(COM_ParseExt(&text, qfalse));
		}
		else if (!Q_stricmp(token, "gscale"))
		{
			out->gscale = atof(COM_ParseExt(&text, qfalse));
			if (out->gscale < 0.1f)
			{
				out->gscale = 1.0f;
			}
		}
		SkipRestOfLine(&text);
	}

	return out->lodCount > 0 ? qtrue : qfalse;
}

/* Symbols LOD with the size closest to size. */
static const a51RawLod_t* A51_SymbolsLod(int size)
{
	const a51RawLod_t* best;
	int                bestDiff;
	int                diff;
	int                i;

	best = NULL;
	bestDiff = 0x7fffffff;
	for (i = 0; i < a51_rawSymbols.lodCount; i++)
	{
		diff = a51_rawSymbols.lods[i].size - size;
		if (diff < 0)
		{
			diff = -diff;
		}
		if (diff < bestDiff)
		{
			bestDiff = diff;
			best = &a51_rawSymbols.lods[i];
		}
	}
	return best;
}

static void A51_BakeGlyph(a51Lod_t* lod, int code, const a51RawGlyph_t* g, const a51RawFile_t* file, float k)
{
	fontAtlasGlyph_t* out;
	float             pw;
	float             ph;
	int               v;

	out = &lod->info.glyphs[code];
	out->xSkip = A51_Round((float)g->adv * (1.0f / 64.0f) * k);
	out->imageWidth = A51_Round((float)g->w * k);
	out->imageHeight = A51_Round((float)g->h * k);
	out->height = out->imageHeight;
	out->top = A51_Round((float)-g->yoff * k);
	v = A51_Round((float)g->xoff * k);
	lod->xoff[code] = (short)v;

	pw = (float)file->pageW[g->page];
	ph = (float)file->pageH[g->page];
	if (g->w <= 0 || g->h <= 0 || pw <= 0.0f || ph <= 0.0f || !file->pageShader[g->page])
	{
		out->glyph = 0; /* advance only (space) */
		return;
	}
	out->s = (float)g->x / pw;
	out->t = (float)g->y / ph;
	out->s2 = (float)(g->x + g->w) / pw;
	out->t2 = (float)(g->y + g->h) / ph;
	out->glyph = file->pageShader[g->page];
}

qboolean A51Fonts_Load(int fontIndex, const char* cfgPath)
{
	a51Font_t*         font;
	a51Lod_t*          lod;
	const a51RawLod_t* raw;
	const a51RawLod_t* sym;
	float              refSize;
	float              cell;
	float              k;
	int                i;
	int                c;
	int                j;

	if (!cfgPath || !cfgPath[0] || fontIndex < 0)
	{
		return qfalse;
	}
	if (a51_count >= A51_FONTS_MAX)
	{
		A51_Print(va(S_COLOR_YELLOW "A51Fonts: too many fonts (%d), skipping %s\n", A51_FONTS_MAX, cfgPath));
		return qfalse;
	}
	if (!A51_ParseFile(cfgPath, "a51font", &a51_rawFont))
	{
		return qfalse;
	}

	if (a51_rawFont.symbolsPath[0] && Q_stricmp(a51_rawFont.symbolsPath, a51_rawSymbolsPath) != 0)
	{
		Q_strncpyz(a51_rawSymbolsPath, a51_rawFont.symbolsPath, sizeof(a51_rawSymbolsPath));
		a51_rawSymbolsValid = A51_ParseFile(a51_rawSymbolsPath, "a51symbols", &a51_rawSymbols);
		if (!a51_rawSymbolsValid)
		{
			A51_Print(va(S_COLOR_YELLOW "A51Fonts: symbols file %s not loaded\n", a51_rawSymbolsPath));
		}
	}

	/* LODs sorted by size, smallest first. */
	for (i = 1; i < a51_rawFont.lodCount; i++)
	{
		for (j = i; j > 0 && a51_rawFont.lods[j - 1].size > a51_rawFont.lods[j].size; j--)
		{
			a51RawLod_t tmp;

			tmp = a51_rawFont.lods[j];
			a51_rawFont.lods[j] = a51_rawFont.lods[j - 1];
			a51_rawFont.lods[j - 1] = tmp;
		}
	}

	font = &a51_fonts[a51_count];
	Com_Memset(font, 0, sizeof(*font));
	font->fontIndex = fontIndex;
	font->lodCount = a51_rawFont.lodCount;
	refSize = (float)a51_rawFont.lods[a51_rawFont.lodCount - 1].size;
	cell = refSize / a51_rawFont.gscale; /* line cell in largest-LOD units */

	for (i = 0; i < font->lodCount; i++)
	{
		raw = &a51_rawFont.lods[i];
		lod = &font->lods[i];
		k = refSize / (float)raw->size;
		lod->pixelSize = A51_Round((float)raw->size / a51_rawFont.gscale);
		lod->info.lineHeight = cell;
		lod->info.ascender = a51_rawFont.baseline * cell;
		lod->info.descender = cell - lod->info.ascender;
		lod->info.pointSize = raw->size;
		lod->info.atlasCount = 0;
		for (j = 0; j < A51_PAGES_MAX && lod->info.atlasCount < FONT_ATLAS_MAX_PAGES; j++)
		{
			if (a51_rawFont.pageShader[j])
			{
				lod->info.atlases[lod->info.atlasCount++] = a51_rawFont.pageShader[j];
			}
		}
		Q_strncpyz(lod->info.name, cfgPath, sizeof(lod->info.name));

		sym = (a51_rawFont.symbolsPath[0] && a51_rawSymbolsValid) ? A51_SymbolsLod(raw->size) : NULL;
		for (c = 0; c < GLYPHS_PER_FONT; c++)
		{
			if (raw->g[c].present)
			{
				A51_BakeGlyph(lod, c, &raw->g[c], &a51_rawFont, k);
			}
			else if (sym && sym->g[c].present)
			{
				A51_BakeGlyph(lod, c, &sym->g[c], &a51_rawSymbols, refSize / (float)sym->size);
			}
		}
	}

	a51_count++;
	a51_serial++;
	return qtrue;
}

static const a51Font_t* A51_Find(int fontIndex)
{
	int i;

	for (i = 0; i < a51_count; i++)
	{
		if (a51_fonts[i].fontIndex == fontIndex)
		{
			return &a51_fonts[i];
		}
	}
	return NULL;
}

qboolean A51Fonts_Has(int fontIndex)
{
	return A51_Find(fontIndex) ? qtrue : qfalse;
}

qboolean A51Fonts_Any(void)
{
	return a51_count > 0 ? qtrue : qfalse;
}

const fontAtlasInfo_t* A51Fonts_Info(int fontIndex, float charHeight)
{
	static int                    memoFontIndex = -1;
	static int                    memoSerial = -1;
	static const a51Font_t*       memoFont;
	const a51Font_t*              font;
	int                           i;

	if (a51_count <= 0)
	{
		return NULL;
	}
	if (fontIndex == memoFontIndex && memoSerial == a51_serial)
	{
		font = memoFont;
	}
	else
	{
		font = A51_Find(fontIndex);
		memoFontIndex = fontIndex;
		memoSerial = a51_serial;
		memoFont = font;
	}
	if (!font || font->lodCount <= 0)
	{
		return NULL;
	}

	for (i = 0; i < font->lodCount - 1; i++)
	{
		if ((float)font->lods[i].pixelSize >= charHeight)
		{
			break;
		}
	}
	return &font->lods[i].info;
}

const fontAtlasInfo_t* A51Fonts_InfoNearest(int fontIndex, float charHeight)
{
	const a51Font_t* font;
	float            bestCost;
	int              best;
	int              i;

	if (!A51Fonts_Info(fontIndex, charHeight))
	{
		return NULL;
	}
	font = A51_Find(fontIndex);
	best = font->lodCount - 1;
	bestCost = 1.0e9f;
	for (i = 0; i < font->lodCount; i++)
	{
		float r;
		float cost;

		if (font->lods[i].pixelSize <= 0)
		{
			continue;
		}
		r = charHeight / (float)font->lods[i].pixelSize;   /* draw scale */
		/* stretching up blurs 2x faster than shrinking thins: up to ~1.25x up is taken */
		cost = (r >= 1.0f) ? (r - 1.0f) * 2.0f : (1.0f / r - 1.0f);
		if (cost < bestCost)
		{
			bestCost = cost;
			best = i;
		}
	}
	return &font->lods[best].info;
}

const short* A51Fonts_XOffsets(const fontAtlasInfo_t* info)
{
	const byte* p;
	const byte* lo;
	const byte* hi;

	if (!info || a51_count <= 0)
	{
		return NULL;
	}
	/* info is the first member of a51Lod_t */
	p = (const byte*)info;
	lo = (const byte*)&a51_fonts[0];
	hi = (const byte*)&a51_fonts[a51_count];
	if (p < lo || p >= hi)
	{
		return NULL;
	}
	return ((const a51Lod_t*)info)->xoff;
}
