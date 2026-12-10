/*
===========================================================================
uik_draw.c - UIKit theme and drawing primitives

Everything goes through UI_OSPDrawPic, so the UIKit clip applies.
Text uses the OSP font system (font from be_newMenuFont).
===========================================================================
*/

#include "uik_private.h"

uikTheme_t uik_theme;

/*
Char width = height * UIK_CHAR_ASPECT for every size, so bitmap fonts keep
one shape at every size (atlas fonts - a51, TTF - scale by the height only).
*/
#define UIK_CHAR_ASPECT (2.0f / 3.0f)
#define UIK_SIZE(h)     { (h) * UIK_CHAR_ASPECT, (h) }

static const float uik_textSizes[][2] =
{
	UIK_SIZE(9.0f),    /* UIK_TEXT_SMALL */
	UIK_SIZE(11.0f),   /* UIK_TEXT_NORMAL */
	UIK_SIZE(12.0f),   /* UIK_TEXT_MEDIUM */
	UIK_SIZE(13.0f),   /* UIK_TEXT_LARGE */
	UIK_SIZE(20.0f),   /* UIK_TEXT_TITLE */
	UIK_SIZE(24.0f),   /* UIK_TEXT_MENU */
};

/* screens with dense rows (the SuperHUD editor) draw their text smaller, UIK_SetTextScale */
static float uik_textScale = 1.0f;
#define UIK_TEXT_MIN_H  8.0f

static float uik_CharH(uikTextSize_t size)
{
	float h = uik_textSizes[size][1];
	float k = h * uik_textScale;

	return (uik_textScale < 1.0f && k < UIK_TEXT_MIN_H) ? (h < UIK_TEXT_MIN_H ? h : UIK_TEXT_MIN_H) : k;
}

#define UIK_CH(size)  uik_CharH(size)
#define UIK_CW(size)  (uik_CharH(size) * UIK_CHAR_ASPECT)

void UIK_SetTextScale(float scale)
{
	uik_textScale = scale > 0.0f ? scale : 1.0f;
}

static qboolean uik_rowChanged;

void UIK_ThemeUpdate(void)
{
	const float* sel = uis.selectColor;
	const float* acc = uis.themeColor2;

	Vector4Copy(uis.textColor, uik_theme.text);
	Vector4Copy(sel, uik_theme.highlight);
	Vector4Copy(acc, uik_theme.accent);
	Vector4Copy(uis.themeColor, uik_theme.title);
	Vector4Copy(uis.themeColor, uik_theme.value);
	Vector4Set(uik_theme.changed, 1.0f, 0.71f, 0.24f, 1.0f);

	Vector4Set(uik_theme.textDim, 0.44f, 0.46f, 0.49f, 1.0f);   /* cool grey: Off, hints, secondary text */
	Vector4Set(uik_theme.panelBg, 0.0f, 0.0f, 0.0f, 0.55f);
	/* neutral surfaces: only buttons and controls carry the accent */
	Vector4Set(uik_theme.panelBorder, 1.0f, 1.0f, 1.0f, 0.14f);
	Vector4Set(uik_theme.rowHover, 1.0f, 1.0f, 1.0f, 0.06f);
	Vector4Set(uik_theme.accentBg, acc[0], acc[1], acc[2], 0.22f);
	Vector4Set(uik_theme.selectBg, 1.0f, 1.0f, 1.0f, 0.10f);
	Vector4Set(uik_theme.buttonBg, acc[0], acc[1], acc[2], 0.25f);
	Vector4Set(uik_theme.buttonHotBg, acc[0], acc[1], acc[2], 0.40f);
	Vector4Set(uik_theme.matchBg, acc[0], acc[1], acc[2], 0.45f);
	Vector4Set(uik_theme.fieldBg, 0.0f, 0.0f, 0.0f, 0.6f);
	Vector4Set(uik_theme.warning, 1.0f, 0.75f, 0.2f, 1.0f);
	Vector4Set(uik_theme.edgeOff, sel[0], sel[1], sel[2], 0.0f);
	uik_rowChanged = qfalse;
}

void UIK_RowChanged(qboolean changed)
{
	uik_rowChanged = changed;
}

qboolean UIK_IsRowChanged(void)
{
	return uik_rowChanged;
}

const float* UIK_ValueColor(const float* normal)
{
	return uik_rowChanged ? uik_theme.changed : normal;
}

void UIK_FillRect(float x, float y, float w, float h, const vec4_t color)
{
	if (w <= 0.0f || h <= 0.0f)
	{
		return;
	}
	UI_AdjustFrom640(&x, &y, &w, &h);
	trap_R_SetColor(color);
	UI_OSPDrawPic(x, y, w, h, 0, 0, 0, 0, uis.whiteShader);
	trap_R_SetColor(NULL);
}

void UIK_SelectRow(float x, float y, float w, float h)
{
	UIK_RoundRect(UIK_RR_ROW, x, y, w, h, NULL, uik_theme.highlight);
}

void UIK_DrawFrame(float x, float y, float w, float h, float t, const vec4_t color)
{
	UIK_FillRect(x, y, w, t, color);
	UIK_FillRect(x, y + h - t, w, t, color);
	UIK_FillRect(x, y + t, t, h - 2 * t, color);
	UIK_FillRect(x + w - t, y + t, t, h - 2 * t, color);
}

static int uik_fontOverride = -1;

void UIK_SetFont(int fontIndex)
{
	uik_fontOverride = fontIndex;
}

static void uik_SelectFont(void)
{
	int fontIndex;

	/* OSP fonts are loaded lazily by whoever draws text first */
	if (!UI_FontLoaded(2))
	{
		UI_LoadFonts();
	}

	fontIndex = UI_FontIndexFromCvar(&be_newMenuFont);
	if (uik_fontOverride >= 0 && uik_fontOverride < UI_GetFontCount() && UI_FontLoaded(uik_fontOverride))
	{
		fontIndex = uik_fontOverride;
	}
	if (!UI_FontAvailable(fontIndex) || !UI_FontLoaded(fontIndex))
	{
		fontIndex = 2;
	}
	UI_FontSelect(fontIndex);
}

float UIK_TextHeight(uikTextSize_t size)
{
	return UIK_CH(size);
}

float UIK_TextWidth(const char* text, uikTextSize_t size)
{
	float w;

	if (!text)
	{
		return 0.0f;
	}

	uik_SelectFont();
	w = 0.0f;
	while (*text)
	{
		if (Q_IsColorString(text))
		{
			text += 2;
			continue;
		}
		w += UI_OSPCharWidth640(*text, UIK_CW(size), UIK_CH(size), 1);
		text++;
	}
	return w;
}

static int uik_NameEffectsMask(void)
{
	char buf[16];

	trap_Cvar_VariableStringBuffer("cg_disableTextEffects", buf, sizeof(buf));
	return atoi(buf);
}

float UIK_NameWidth(const char* name, uikTextSize_t size)
{
	float w;

	ui_textEffectsMask = uik_NameEffectsMask();
	ui_textMeasureStable = qtrue;
	w = UIK_TextWidthDrawn(name, size);
	ui_textMeasureStable = qfalse;
	ui_textEffectsMask = 0;
	return w;
}

float UIK_TextWidthDrawn(const char* text, uikTextSize_t size)
{
	if (!text || !*text)
	{
		return 0.0f;
	}
	uik_SelectFont();
	return UI_OSPTextWidth640(text, UIK_CW(size), UIK_CH(size));
}

/* --------------------------------------------------------------------- */
/* search match highlight                                                */
/* --------------------------------------------------------------------- */

static char uik_match[64];

void UIK_SetMatch(const char* pattern)
{
	if (pattern)
	{
		Q_strncpyz(uik_match, pattern, sizeof(uik_match));
	}
	else
	{
		uik_match[0] = 0;
	}
}

static int uik_Lower(int c)
{
	return (c >= 'A' && c <= 'Z') ? c + ('a' - 'A') : c;
}

/* length in raw chars of the match of uik_match at text (color codes skipped), 0 if none */
static int uik_MatchAt(const char* text)
{
	const char* p = uik_match;
	const char* t = text;

	while (*p)
	{
		while (Q_IsColorString(t))
		{
			t += 2;
		}
		if (!*t || uik_Lower(*t) != uik_Lower(*p))
		{
			return 0;
		}
		t++;
		p++;
	}
	return (int)(t - text);
}

/*
Background under every match of the current search in text (drawn
before the text). Same widths as UIK_TextWidth, so it follows alignment.
*/
static void uik_DrawMatches(float x, float y, const char* text, uikTextSize_t size, int flags)
{
	const char* s;
	float       cw = UIK_CW(size);
	float       ch = UIK_CH(size);
	float       pos;
	float       top;

	if (flags & UIK_ALIGN_CENTER)
	{
		x -= UIK_TextWidth(text, size) * 0.5f;
	}
	else if (flags & UIK_ALIGN_RIGHT)
	{
		x -= UIK_TextWidth(text, size);
	}
	top = (flags & UIK_VCENTER) ? y - ch * 0.5f : y;

	pos = 0.0f;
	s = text;
	while (*s)
	{
		int len;

		if (Q_IsColorString(s))
		{
			s += 2;
			continue;
		}
		len = uik_MatchAt(s);
		if (len > 0)
		{
			float w = 0.0f;
			int   i;

			for (i = 0; i < len; i++)
			{
				if (Q_IsColorString(s + i))
				{
					i++;
					continue;
				}
				w += UI_OSPCharWidth640(s[i], cw, ch, 1);
			}
			UIK_FillRect(x + pos - 0.5f, top - 0.5f, w + 1.0f, ch + 1.0f, uik_theme.matchBg);
			pos += w;
			s += len;
			continue;
		}
		pos += UI_OSPCharWidth640(*s, cw, ch, 1);
		s++;
	}
}

void UIK_Text(float x, float y, const char* text, uikTextSize_t size, const vec4_t color, int flags)
{
	int    dsFlags;
	vec4_t c;

	if (!text || !*text)
	{
		return;
	}

	uik_SelectFont();

	if ((flags & UIK_MATCH) && uik_match[0])
	{
		uik_DrawMatches(x, y, text, size, flags);
	}

	dsFlags = DS_PROPORTIONAL;
	if (flags & UIK_ALIGN_CENTER)
	{
		dsFlags |= DS_HCENTER;
	}
	else if (flags & UIK_ALIGN_RIGHT)
	{
		dsFlags |= DS_HRIGHT;
	}
	if (flags & UIK_VCENTER)
	{
		dsFlags |= DS_VCENTER;
	}
	if (flags & UIK_SHADOW)
	{
		dsFlags |= DS_SHADOW;
	}

	Vector4Copy(color, c);
	if (flags & UIK_NAME)
	{
		ui_textEffectsMask = uik_NameEffectsMask();
	}
	UI_OSPDrawStringNew(x, y, text, c, colorBlack,
	                    UIK_CW(size), UIK_CH(size),
	                    SCREEN_WIDTH * 2, dsFlags, NULL, NULL, NULL);
	ui_textEffectsMask = 0;
}

float UIK_TextWidthRaw(const char* text, uikTextSize_t size)
{
	float w = 0.0f;

	if (!text)
	{
		return 0.0f;
	}
	uik_SelectFont();
	while (*text)
	{
		w += UI_OSPCharWidth640(*text, UIK_CW(size), UIK_CH(size), 1);
		text++;
	}
	return w;
}

/* left aligned only; one character at a time, so no code is interpreted */
void UIK_TextRaw(float x, float y, const char* text, uikTextSize_t size, const vec4_t color, int flags)
{
	char one[2];

	if (!text)
	{
		return;
	}
	one[1] = 0;
	while (*text)
	{
		one[0] = *text;
		UIK_Text(x, y, one, size, color, flags & (UIK_VCENTER | UIK_SHADOW));
		x += UI_OSPCharWidth640(*text, UIK_CW(size), UIK_CH(size), 1);
		text++;
	}
}

/* part of a picture (s/t 0..1) with the UIKit clip */
void UIK_ImageST(qhandle_t shader, float x, float y, float w, float h, float s1, float t1, float s2, float t2)
{
	if (!shader || w <= 0.0f || h <= 0.0f)
	{
		return;
	}
	UI_AdjustFrom640(&x, &y, &w, &h);
	trap_R_SetColor(NULL);
	UI_OSPDrawPic(x, y, w, h, s1, t1, s2, t2, shader);
}

/* picture with the UIKit clip; color NULL = white */
void UIK_Image(qhandle_t shader, float x, float y, float w, float h, const float* color)
{
	if (!shader || w <= 0.0f || h <= 0.0f)
	{
		return;
	}
	UI_AdjustFrom640(&x, &y, &w, &h);
	trap_R_SetColor(color);
	UI_OSPDrawPic(x, y, w, h, 0, 0, 1, 1, shader);
	trap_R_SetColor(NULL);
}

/* --------------------------------------------------------------------- */
/* rounded kit                                                           */
/* --------------------------------------------------------------------- */

#define UIK_RR_PATH  "gfx/2d/hudres/rounded/ui/"
#define UIK_RR_SRC   8.0f  /* source pixels per virtual pixel */

enum { UIK_RRT_3H, UIK_RRT_3V, UIK_RRT_9, UIK_RRT_ONE };

typedef struct
{
	const char* name;
	int         type;
	float       cap;   /* corner piece size in source pixels */
	float       srcH;  /* 3H: picture height, 3V: picture width, in source pixels */
} uikRoundKit_t;

/* order: UIK_RR_* then the two extra button heights; must match tools/gen_ui_kit.py */
enum { UIK_RRK_BTN14 = UIK_RR_COUNT, UIK_RRK_BTN22, UIK_RRK_COUNT };

static const uikRoundKit_t uik_roundKits[UIK_RRK_COUNT] =
{
	{ "btn18", UIK_RRT_3H, 32.0f, 144.0f },
	{ "field", UIK_RRT_3H, 32.0f, 128.0f },
	{ "row",   UIK_RRT_3H, 24.0f, 128.0f },
	{ "ddrow", UIK_RRT_3H, 16.0f, 112.0f },
	{ "tgl",   UIK_RRT_3H, 48.0f, 96.0f },
	{ "dd",    UIK_RRT_9,  32.0f, 0.0f },
	{ "panel", UIK_RRT_9,  64.0f, 0.0f },
	{ "chk",   UIK_RRT_ONE, 0.0f, 0.0f },
	{ "knob",  UIK_RRT_ONE, 0.0f, 0.0f },
	{ "vpill", UIK_RRT_3V, 24.0f, 48.0f },
	{ "btn14", UIK_RRT_3H, 32.0f, 112.0f },
	{ "btn22", UIK_RRT_3H, 32.0f, 176.0f },
};

static const char* const uik_parts3[3] = { "l", "c", "r" };
static const char* const uik_parts3v[3] = { "t", "m", "b" };
static const char* const uik_parts9[9] = { "tl", "t", "tr", "l", "c", "r", "bl", "b", "br" };
static const char* const uik_iconNames[UIK_ICON_COUNT] = {
	"check", "chevron_down", "chevron_up", "search", "play", "chevron_right", "dot", "chevron_left", "close"
};

/* [kit][0 fill / 1 border][part] */
static qhandle_t uik_roundShaders[UIK_RRK_COUNT][2][9];
static qboolean  uik_roundLoaded[UIK_RRK_COUNT];
static qhandle_t uik_iconShaders[UIK_ICON_COUNT];

static void uik_RoundLoad(int k)
{
	const uikRoundKit_t* kit = &uik_roundKits[k];
	int b;
	int i;

	uik_roundLoaded[k] = qtrue;
	for (b = 0; b < 2; b++)
	{
		const char* sfx = b ? "_b" : "";
		if (kit->type == UIK_RRT_ONE)
		{
			uik_roundShaders[k][b][0] = trap_R_RegisterShaderNoMip(va(UIK_RR_PATH "%s%s", kit->name, sfx));
			continue;
		}
		for (i = 0; i < (kit->type == UIK_RRT_9 ? 9 : 3); i++)
		{
			const char* part = kit->type == UIK_RRT_9 ? uik_parts9[i] : (kit->type == UIK_RRT_3V ? uik_parts3v[i] : uik_parts3[i]);
			uik_roundShaders[k][b][i] = trap_R_RegisterShaderNoMip(va(UIK_RR_PATH "%s%s_%s", kit->name, sfx, part));
		}
	}
}

/* blur mode for the round-rect slices: 0 = normal picture, > 0 = blur radius (screen pixels) */
static float uik_roundBlurRadius;

/* one round-rect slice: tinted picture, or blur masked by the slice picture */
static void uik_RoundPiece(qhandle_t shader, float x, float y, float w, float h, const float* col)
{
	if (uik_roundBlurRadius <= 0.0f)
	{
		UIK_Image(shader, x, y, w, h, col);
		return;
	}
	if (!shader || w <= 0.0f || h <= 0.0f)
	{
		return;
	}
	UI_AdjustFrom640(&x, &y, &w, &h);
	UI_DrawBlur(x, y, w, h, 0.0f, 0.0f, 1.0f, 1.0f, shader, uik_roundBlurRadius, col ? col[3] : 1.0f);
}

static void uik_Round3H(const qhandle_t* s, float x, float y, float w, float h, float cap, const float* col)
{
	if (cap * 2.0f > w)
	{
		cap = w * 0.5f;
	}
	uik_RoundPiece(s[0], x, y, cap, h, col);
	uik_RoundPiece(s[1], x + cap, y, w - 2.0f * cap, h, col);
	uik_RoundPiece(s[2], x + w - cap, y, cap, h, col);
}

static void uik_Round3V(const qhandle_t* s, float x, float y, float w, float h, float cap, const float* col)
{
	if (cap * 2.0f > h)
	{
		cap = h * 0.5f;
	}
	uik_RoundPiece(s[0], x, y, w, cap, col);
	uik_RoundPiece(s[1], x, y + cap, w, h - 2.0f * cap, col);
	uik_RoundPiece(s[2], x, y + h - cap, w, cap, col);
}

static void uik_Round9(const qhandle_t* s, float x, float y, float w, float h, float c, const float* col)
{
	float cw = c;
	float ch = c;
	float mw;
	float mh;

	if (cw * 2.0f > w)
	{
		cw = w * 0.5f;
	}
	if (ch * 2.0f > h)
	{
		ch = h * 0.5f;
	}
	mw = w - 2.0f * cw;
	mh = h - 2.0f * ch;
	uik_RoundPiece(s[0], x, y, cw, ch, col);
	uik_RoundPiece(s[1], x + cw, y, mw, ch, col);
	uik_RoundPiece(s[2], x + w - cw, y, cw, ch, col);
	uik_RoundPiece(s[3], x, y + ch, cw, mh, col);
	uik_RoundPiece(s[4], x + cw, y + ch, mw, mh, col);
	uik_RoundPiece(s[5], x + w - cw, y + ch, cw, mh, col);
	uik_RoundPiece(s[6], x, y + h - ch, cw, ch, col);
	uik_RoundPiece(s[7], x + cw, y + h - ch, mw, ch, col);
	uik_RoundPiece(s[8], x + w - cw, y + h - ch, cw, ch, col);
}

void UIK_RoundRect(uikRound_t kind, float x, float y, float w, float h, const float* fill, const float* border)
{
	const uikRoundKit_t* kit;
	const float*         col;
	int                  k = kind;
	int                  b;

	if (w <= 0.0f || h <= 0.0f || (unsigned)kind >= UIK_RR_COUNT)
	{
		return;
	}
	if (kind == UIK_RR_BUTTON)
	{
		k = h < 16.0f ? UIK_RRK_BTN14 : (h < 20.0f ? UIK_RR_BUTTON : UIK_RRK_BTN22);
	}
	if (!uik_roundLoaded[k])
	{
		uik_RoundLoad(k);
	}
	kit = &uik_roundKits[k];

	for (b = 0; b < 2; b++)
	{
		col = b ? border : fill;
		if (!col)
		{
			continue;
		}
		switch (kit->type)
		{
		case UIK_RRT_3H:
			uik_Round3H(uik_roundShaders[k][b], x, y, w, h, h * kit->cap / kit->srcH, col);
			break;
		case UIK_RRT_3V:
			uik_Round3V(uik_roundShaders[k][b], x, y, w, h, w * kit->cap / kit->srcH, col);
			break;
		case UIK_RRT_9:
			uik_Round9(uik_roundShaders[k][b], x, y, w, h, kit->cap / UIK_RR_SRC, col);
			break;
		default:
			UIK_Image(uik_roundShaders[k][b][0], x, y, w, h, col);
			break;
		}
	}
}

/*
UIK_RoundBlur: blurred game/background behind a round-rect shape (same geometry as
UIK_RoundRect, the fill slices are the blur mask). radius in screen pixels, alpha 0..1.
Needs Quake3e with trap_R_DrawBlurPic_Q3E, otherwise draws nothing.
*/
void UIK_RoundBlur(uikRound_t kind, float x, float y, float w, float h, float radius, float alpha)
{
	vec4_t col;

	if (radius <= 0.0f || alpha <= 0.0f)
	{
		return;
	}
	Vector4Set(col, 1.0f, 1.0f, 1.0f, alpha);
	uik_roundBlurRadius = radius;
	UIK_RoundRect(kind, x, y, w, h, col, NULL);
	uik_roundBlurRadius = 0.0f;
}

void UIK_Window(float x, float y, float w, float h)
{
	static vec4_t tint = { 0.0f, 0.0f, 0.0f, 0.6f };

	UIK_RoundBlur(UIK_RR_PANEL, x, y, w, h, ui_menuBlur.value * 2.0f, 1.0f);
	UIK_RoundRect(UIK_RR_PANEL, x, y, w, h, tint, uik_theme.panelBorder);
}

void UIK_Icon(uikIcon_t icon, float x, float y, float w, float h, const float* color)
{
	if ((unsigned)icon >= UIK_ICON_COUNT)
	{
		return;
	}
	if (!uik_iconShaders[icon])
	{
		uik_iconShaders[icon] = trap_R_RegisterShaderNoMip(va(UIK_RR_PATH "%s", uik_iconNames[icon]));
	}
	UIK_Image(uik_iconShaders[icon], x, y, w, h, color);
}
