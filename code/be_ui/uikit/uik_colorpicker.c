/*
===========================================================================
uik_colorpicker.c - modal HSV color picker

Saturation/value square, hue bar, OSP color codes (0-9, a-z),
hex field, recent colors, old/new swatches, Cancel / Apply.
Double click on a palette code or a recent color applies it at once.
Everything is drawn with rects (no engine changes, no extra art).

Any UIKit screen may open it; uik_screen.c draws it on top after the
screen and routes keys to it. While it is open the screen gets no mouse.
===========================================================================
*/

#include "uik_private.h"

#define UCP_W           300.0f
#define UCP_H           262.0f    /* recent row ends at 223, buttons below it */
#define UCP_PAD         10.0f
#define UCP_SQ          140.0f    /* S/V square size */
#define UCP_SQ_CELLS    28
#define UCP_HUE_W       14.0f
#define UCP_HUE_CELLS   48
#define UCP_CODE_SIZE   13.0f
#define UCP_RECENT      8

typedef struct
{
	qboolean       active;
	char           title[64];
	float          h, s, v;           /* 0..1 */
	vec4_t         oldColor;
	char           hex[8];
	char           code;              /* picked OSP code, 0 if custom */
	uikColorDone_t done;
	void*          user;
	int            dragging;          /* 0 none, 1 square, 2 hue */
	float          rightEdge;         /* > 0: picker ends here, screen right of it not shaded */
	qboolean       justOpened;        /* the click that opened it is still pressed: not a click outside */
	int            palette;           /* UIK_CLR_PALETTE / UIK_CLR_OSP: the codes */
	qboolean       kbFocus;           /* opened from the keyboard: focus goes into the picker */
	uikColorDone_t   preview;         /* live mode: gets every new color */
	uikColorCancel_t cancel;          /* live mode: closed without Apply */
	char           liveHex[7];        /* last color sent to preview */
	char           liveCode;
} uikColorPicker_t;

static uikColorPicker_t ucp;
static char             ucp_recent[UCP_RECENT][7];
static int              ucp_numRecent;

/* --------------------------------------------------------------------- */
/* color math                                                            */
/* --------------------------------------------------------------------- */

void UIK_HsvToRgb(float h, float s, float v, vec4_t out)
{
	float f, p, q, t;
	int   i;

	h = h - (float)((int)h);
	if (h < 0.0f) h += 1.0f;
	h *= 6.0f;
	i = (int)h;
	f = h - (float)i;
	p = v * (1.0f - s);
	q = v * (1.0f - s * f);
	t = v * (1.0f - s * (1.0f - f));

	switch (i % 6)
	{
		case 0:  out[0] = v; out[1] = t; out[2] = p; break;
		case 1:  out[0] = q; out[1] = v; out[2] = p; break;
		case 2:  out[0] = p; out[1] = v; out[2] = t; break;
		case 3:  out[0] = p; out[1] = q; out[2] = v; break;
		case 4:  out[0] = t; out[1] = p; out[2] = v; break;
		default: out[0] = v; out[1] = p; out[2] = q; break;
	}
	out[3] = 1.0f;
}

void UIK_RgbToHsv(const vec4_t c, float* h, float* s, float* v)
{
	float mx, mn, d;

	mx = c[0];
	if (c[1] > mx) mx = c[1];
	if (c[2] > mx) mx = c[2];
	mn = c[0];
	if (c[1] < mn) mn = c[1];
	if (c[2] < mn) mn = c[2];
	d = mx - mn;

	*v = mx;
	*s = (mx > 0.0f) ? d / mx : 0.0f;
	if (d <= 0.0f)
	{
		/* grey: keep the current hue so the bar does not jump */
		return;
	}
	if (mx == c[0])
	{
		*h = (c[1] - c[2]) / d;
	}
	else if (mx == c[1])
	{
		*h = 2.0f + (c[2] - c[0]) / d;
	}
	else
	{
		*h = 4.0f + (c[0] - c[1]) / d;
	}
	*h /= 6.0f;
	if (*h < 0.0f) *h += 1.0f;
}

void UIK_ColorToHex(const vec4_t c, char out[7])
{
	static const char digits[] = "0123456789abcdef";
	int i;

	for (i = 0; i < 3; i++)
	{
		int x = (int)(c[i] * 255.0f + 0.5f);
		if (x < 0) x = 0;
		if (x > 255) x = 255;
		out[i * 2] = digits[(x >> 4) & 15];
		out[i * 2 + 1] = digits[x & 15];
	}
	out[6] = '\0';
}

static qboolean ucp_FromHex(const char* hex, vec4_t out)
{
	int i;
	int len = strlen(hex);

	if (len != 6 && len != 3)
	{
		return qfalse;
	}
	for (i = 0; i < len; i++)
	{
		char ch = hex[i];
		if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F')))
		{
			return qfalse;
		}
	}
	return UI_ParseColorStr(hex, out);
}

static void ucp_Current(vec4_t out)
{
	UIK_HsvToRgb(ucp.h, ucp.s, ucp.v, out);
}

static void ucp_SyncHex(void)
{
	vec4_t c;

	ucp_Current(c);
	UIK_ColorToHex(c, ucp.hex);
}

static void ucp_SetRgb(const vec4_t c)
{
	UIK_RgbToHsv(c, &ucp.h, &ucp.s, &ucp.v);
}

static void ucp_AddRecent(const char* hex)
{
	int i;
	int j;

	for (i = 0; i < ucp_numRecent; i++)
	{
		if (!Q_stricmp(ucp_recent[i], hex))
		{
			break;
		}
	}
	if (i == ucp_numRecent && ucp_numRecent < UCP_RECENT)
	{
		ucp_numRecent++;
	}
	if (i >= UCP_RECENT)
	{
		i = UCP_RECENT - 1;
	}
	for (j = i; j > 0; j--)
	{
		Q_strncpyz(ucp_recent[j], ucp_recent[j - 1], sizeof(ucp_recent[j]));
	}
	Q_strncpyz(ucp_recent[0], hex, sizeof(ucp_recent[0]));
}

/* --------------------------------------------------------------------- */
/* api                                                                   */
/* --------------------------------------------------------------------- */

void UIK_ColorPickerOpen(const char* title, const vec4_t initial, uikColorDone_t done, void* user)
{
	memset(&ucp, 0, sizeof(ucp));
	ucp.active = qtrue;
	ucp.justOpened = qtrue;
	Q_strncpyz(ucp.title, title ? title : "Color", sizeof(ucp.title));
	ucp.done = done;
	ucp.user = user;
	Vector4Copy(initial, ucp.oldColor);
	ucp.oldColor[3] = 1.0f;
	ucp_SetRgb(ucp.oldColor);
	ucp_SyncHex();
	UIK_SetFocus(0);
	ucp.kbFocus = UIK_NavActive();
}

void UIK_ColorPickerOpenAt(const char* title, const vec4_t initial, uikColorDone_t done, void* user, float rightEdge)
{
	UIK_ColorPickerOpen(title, initial, done, user);
	ucp.rightEdge = rightEdge;
}

void UIK_ColorPickerSetPalette(int flags)
{
	ucp.palette = flags;
}

void UIK_ColorPickerSetLive(uikColorDone_t preview, uikColorCancel_t cancel)
{
	vec4_t c;

	ucp.preview = preview;
	ucp.cancel = cancel;
	/* the opening color is what the caller has already: nothing to send */
	ucp_Current(c);
	UIK_ColorToHex(c, ucp.liveHex);
	ucp.liveCode = ucp.code;
}

/* live mode: send the color when it changed */
static void ucp_Preview(void)
{
	char   hex[7];
	vec4_t c;

	if (!ucp.preview)
	{
		return;
	}
	ucp_Current(c);
	UIK_ColorToHex(c, hex);
	if (ucp.liveCode == ucp.code && !Q_stricmp(hex, ucp.liveHex))
	{
		return;
	}
	Q_strncpyz(ucp.liveHex, hex, sizeof(ucp.liveHex));
	ucp.liveCode = ucp.code;
	ucp.preview(hex, ucp.code, ucp.user);
}

qboolean UIK_ColorPickerActive(void)
{
	return ucp.active;
}

qboolean UIK_ColorPickerCurrent(vec4_t out)
{
	if (!ucp.active)
	{
		return qfalse;
	}
	ucp_Current(out);
	out[3] = 1.0f;
	return qtrue;
}

void UIK_ColorPickerReset(void)
{
	/* dropped without Apply: a live preview goes back */
	if (ucp.active && ucp.cancel)
	{
		ucp.cancel(ucp.user);
	}
	ucp.active = qfalse;
	ucp.preview = NULL;
	ucp.cancel = NULL;
}

static void ucp_Close(qboolean apply)
{
	if (apply && ucp.done)
	{
		char hex[7];
		vec4_t c;

		ucp_Current(c);
		UIK_ColorToHex(c, hex);
		ucp_AddRecent(hex);
		ucp.done(hex, ucp.code, ucp.user);
	}
	else if (!apply && ucp.cancel)
	{
		ucp.cancel(ucp.user);
	}
	ucp.active = qfalse;
	ucp.preview = NULL;
	ucp.cancel = NULL;
	UIK_SetFocus(0);
	trap_S_StartLocalSound(apply ? menu_in_sound : menu_out_sound, CHAN_LOCAL_SOUND);
}

qboolean UIK_ColorPickerKey(int key, qboolean down)
{
	if (!ucp.active)
	{
		return qfalse;
	}
	if (down && key == K_ESCAPE)
	{
		ucp_Close(qfalse);
	}
	/* modal: the screen's own key hook gets nothing while it is open */
	return qtrue;
}

/* --------------------------------------------------------------------- */
/* drawing                                                               */
/* --------------------------------------------------------------------- */

static void ucp_DrawSquare(float x, float y)
{
	float  cell = UCP_SQ / UCP_SQ_CELLS;
	vec4_t c;
	int    i;
	int    j;

	for (j = 0; j < UCP_SQ_CELLS; j++)
	{
		for (i = 0; i < UCP_SQ_CELLS; i++)
		{
			UIK_HsvToRgb(ucp.h, (i + 0.5f) / UCP_SQ_CELLS, 1.0f - (j + 0.5f) / UCP_SQ_CELLS, c);
			UIK_FillRect(x + i * cell, y + j * cell, cell + 0.5f, cell + 0.5f, c);
		}
	}

	/* marker */
	{
		float mx = x + ucp.s * UCP_SQ;
		float my = y + (1.0f - ucp.v) * UCP_SQ;
		UIK_DrawFrame(mx - 4.0f, my - 4.0f, 8.0f, 8.0f, 1.0f, colorBlack);
		UIK_DrawFrame(mx - 3.0f, my - 3.0f, 6.0f, 6.0f, 1.0f, colorWhite);
	}
}

static void ucp_DrawHue(float x, float y)
{
	float  cell = UCP_SQ / UCP_HUE_CELLS;
	vec4_t c;
	int    j;
	float  my;

	for (j = 0; j < UCP_HUE_CELLS; j++)
	{
		UIK_HsvToRgb((j + 0.5f) / UCP_HUE_CELLS, 1.0f, 1.0f, c);
		UIK_FillRect(x, y + j * cell, UCP_HUE_W, cell + 0.5f, c);
	}

	my = y + ucp.h * UCP_SQ;
	UIK_FillRect(x - 2.0f, my - 1.5f, UCP_HUE_W + 4.0f, 3.0f, colorBlack);
	UIK_FillRect(x - 2.0f, my - 0.5f, UCP_HUE_W + 4.0f, 1.0f, colorWhite);
}

static float ucp_Clamp01(float v)
{
	return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

void UIK_ColorPickerDraw(void)
{
	static vec4_t shade = { 0.0f, 0.0f, 0.0f, 0.55f };
	static vec4_t shadeLive = { 0.0f, 0.0f, 0.0f, 0.15f };
	static vec4_t bg = { 0.06f, 0.06f, 0.07f, 0.97f };
	qboolean  justOpened;
	uikRect_t r;
	uikRect_t sq;
	uikRect_t hue;
	uikId_t   sqId;
	uikId_t   hueId;
	vec4_t    cur;
	float     px;
	float     py;
	float     x;
	float     y;
	int       i;
	char      prevHex[8];
	const char* codes;

	if (!ucp.active)
	{
		return;
	}

	UIK_SetInputBlocked(qfalse);
	justOpened = ucp.justOpened;
	ucp.justOpened = qfalse;
	UIK_PushId("colorpicker");

	px = 320.0f - UCP_W * 0.5f;
	py = 240.0f - UCP_H * 0.5f;
	if (ucp.rightEdge > 0.0f)
	{
		px = ucp.rightEdge - UCP_W;
		if (px < uis.screenXmin + 4.0f)
		{
			px = uis.screenXmin + 4.0f;
		}
		/* what is right of the picker (a live preview) stays unshaded */
		UIK_FillRect(uis.screenXmin, 0.0f, px + UCP_W - uis.screenXmin, 480.0f, shade);
	}
	else
	{
		/* live: the screen behind shows the color, keep it readable */
		UIK_FillRect(uis.screenXmin, 0.0f, uis.screenXmax - uis.screenXmin, 480.0f, ucp.preview ? shadeLive : shade);
	}
	UIK_RoundRect(UIK_RR_PANEL, px, py, UCP_W, UCP_H, bg, uik_theme.panelBorder);
	UIK_Text(px + UCP_PAD, py + UCP_PAD + 5.0f, ucp.title, UIK_TEXT_LARGE, uik_theme.title, UIK_VCENTER | UIK_SHADOW);

	/* square + hue */
	sq.x = px + UCP_PAD;
	sq.y = py + UCP_PAD + 18.0f;
	sq.w = UCP_SQ;
	sq.h = UCP_SQ;
	hue.x = sq.x + UCP_SQ + 8.0f;
	hue.y = sq.y;
	hue.w = UCP_HUE_W;
	hue.h = UCP_SQ;

	sqId = UIK_Id("sq");
	hueId = UIK_Id("hue");

	/*
	Keyboard: Tab goes square -> hue -> palette -> hex -> buttons. In the square
	the arrows move the marker (Left/Right saturation, Up/Down brightness), on the
	hue bar Up/Down change the hue; Ctrl: bigger steps. Enter there applies.
	On a palette / recent color Enter picks it, Enter again applies.
	*/
	UIK_NavModalBegin();
	UIK_NavZone("ucp");
	if (ucp.kbFocus)
	{
		ucp.kbFocus = qfalse;
		UIK_NavSetFocus(sqId);
	}
	UIK_NavItemArrows(sqId, &sq);
	UIK_NavItemKeys(hueId, &hue);
	if (UIK_NavFocused(sqId) || UIK_NavFocused(hueId))
	{
		float step = UIK_CtrlDown() ? 0.1f : 0.02f;
		int   dx = 0;
		int   dy = 0;

		if (UIK_KeyPressed(K_LEFTARROW) || UIK_KeyPressed(K_KP_LEFTARROW)) dx = -1;
		if (UIK_KeyPressed(K_RIGHTARROW) || UIK_KeyPressed(K_KP_RIGHTARROW)) dx = 1;
		if (UIK_KeyPressed(K_UPARROW) || UIK_KeyPressed(K_KP_UPARROW)) dy = -1;
		if (UIK_KeyPressed(K_DOWNARROW) || UIK_KeyPressed(K_KP_DOWNARROW)) dy = 1;
		if (UIK_KeyPressed(K_PGUP) || UIK_KeyPressed(K_KP_PGUP))
		{
			dy = -1;
			step = 0.1f;
		}
		if (UIK_KeyPressed(K_PGDN) || UIK_KeyPressed(K_KP_PGDN))
		{
			dy = 1;
			step = 0.1f;
		}

		if (UIK_NavFocused(sqId) && (dx || dy))
		{
			ucp.s = ucp_Clamp01(ucp.s + dx * step);
			ucp.v = ucp_Clamp01(ucp.v - dy * step);
			ucp.code = 0;
			ucp_SyncHex();
		}
		else if (UIK_NavFocused(hueId) && dy)
		{
			ucp.h = ucp_Clamp01(ucp.h + dy * (UIK_CtrlDown() || step > 0.05f ? 0.1f : 1.0f / UCP_HUE_CELLS));
			if (ucp.h >= 1.0f) ucp.h = 0.9999f;
			ucp.code = 0;
			ucp_SyncHex();
		}
		if (UIK_NavActivate(sqId) || UIK_NavActivate(hueId))
		{
			UIK_PopId();
			ucp_Close(qtrue);
			return;
		}
	}

	if (UIK_Press(sqId, &sq, 0))
	{
		ucp.dragging = 1;
	}
	if (UIK_Press(hueId, &hue, 0))
	{
		ucp.dragging = 2;
	}
	if (ucp.dragging && !UIK_MouseDown(0))
	{
		ucp.dragging = 0;
	}
	if (ucp.dragging == 1)
	{
		ucp.s = ucp_Clamp01((UIK_MouseX() - sq.x) / sq.w);
		ucp.v = 1.0f - ucp_Clamp01((UIK_MouseY() - sq.y) / sq.h);
		ucp.code = 0;
		ucp_SyncHex();
	}
	else if (ucp.dragging == 2)
	{
		ucp.h = ucp_Clamp01((UIK_MouseY() - hue.y) / hue.h);
		if (ucp.h >= 1.0f) ucp.h = 0.9999f;
		ucp.code = 0;
		ucp_SyncHex();
	}

	ucp_DrawSquare(sq.x, sq.y);
	ucp_DrawHue(hue.x, hue.y);
	if (UIK_NavFocused(sqId))
	{
		UIK_DrawFrame(sq.x - 2.0f, sq.y - 2.0f, sq.w + 4.0f, sq.h + 4.0f, 1.0f, uik_theme.highlight);
	}
	if (UIK_NavFocused(hueId))
	{
		UIK_DrawFrame(hue.x - 3.0f, hue.y - 2.0f, hue.w + 6.0f, hue.h + 4.0f, 1.0f, uik_theme.highlight);
	}

	/* old / new */
	x = hue.x + UCP_HUE_W + 14.0f;
	y = sq.y;
	ucp_Current(cur);
	UIK_Text(x, y + 4.0f, "new", UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	UIK_FillRect(x, y + 10.0f, 90.0f, 34.0f, cur);
	UIK_FillRect(x, y + 44.0f, 90.0f, 34.0f, ucp.oldColor);
	UIK_Text(x, y + 86.0f, "old", UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	r.x = x;
	r.y = y + 10.0f;
	r.w = 90.0f;
	r.h = 68.0f;
	UIK_DrawFrame(r.x, r.y, r.w, r.h, 1.0f, uik_theme.panelBorder);
	/* click on "old" restores it */
	r.y = y + 44.0f;
	r.h = 34.0f;
	UIK_NavZone("ucp_pal");
	if (UIK_ClickNav(UIK_Id("old"), &r))
	{
		ucp_SetRgb(ucp.oldColor);
		ucp.code = 0;
		ucp_SyncHex();
	}
	if (UIK_NavFocused(UIK_Id("old")))
	{
		UIK_DrawFrame(r.x - 1.0f, r.y - 1.0f, r.w + 2.0f, r.h + 2.0f, 1.0f, uik_theme.highlight);
	}

	/* hex */
	UIK_Text(x, y + 104.0f, "hex", UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	r.x = x;
	r.y = y + 112.0f;
	r.w = 90.0f;
	r.h = 16.0f;
	Q_strncpyz(prevHex, ucp.hex, sizeof(prevHex));
	if (UIK_TextField("hex", ucp.hex, 7, &r, NULL))
	{
		vec4_t c;
		if (ucp_FromHex(ucp.hex, c))
		{
			ucp_SetRgb(c);
			ucp.code = 0;
		}
	}
	if (!UIK_HasFocus(UIK_Id("hex")) && strcmp(prevHex, ucp.hex) == 0)
	{
		ucp_SyncHex();
	}

	/* OSP codes */
	y = sq.y + UCP_SQ + 8.0f;
	x = px + UCP_PAD;
	codes = (ucp.palette & UIK_CLR_PALETTE) ? UIK_CHAT_CODES : UIK_PALETTE_CODES;
	for (i = 0; codes[i]; i++)
	{
		char   code[2];
		vec4_t c;

		code[0] = codes[i];
		code[1] = '\0';
		if (!((ucp.palette & UIK_CLR_OSP) ? Osp2Be_ColorFromChar(code[0], c) : UI_ParseColorStr(code, c)))
		{
			continue;
		}
		r.x = x + (i % 18) * (UCP_CODE_SIZE + 2.0f);
		r.y = y + (i / 18) * (UCP_CODE_SIZE + 2.0f);
		r.w = UCP_CODE_SIZE;
		r.h = UCP_CODE_SIZE;
		c[3] = 1.0f;
		UIK_FillRect(r.x, r.y, r.w, r.h, c);
		{
			uikId_t  cid = UIK_Id(code);
			qboolean wasPicked = (ucp.code == codes[i]) ? qtrue : qfalse;
			qboolean byKey = UIK_NavActivate(cid);

			if (UIK_ClickNav(cid, &r))
			{
				ucp_SetRgb(c);
				ucp.code = codes[i];
				ucp_SyncHex();
				/* double click (Enter on the picked one) on a ready color: take it */
				if (byKey ? wasPicked : UIK_LastClickDouble())
				{
					UIK_PopId();
					ucp_Close(qtrue);
					return;
				}
			}
			if (UIK_NavFocused(cid))
			{
				UIK_DrawFrame(r.x - 2.0f, r.y - 2.0f, r.w + 4.0f, r.h + 4.0f, 1.0f, uik_theme.highlight);
			}
		}
		if (UIK_IsHotNav(UIK_Id(code)) || ucp.code == codes[i])
		{
			UIK_DrawFrame(r.x - 1.0f, r.y - 1.0f, r.w + 2.0f, r.h + 2.0f, 1.0f, colorWhite);
			if (UIK_IsHotNav(UIK_Id(code)))
			{
				UIK_Text(px + UCP_W - UCP_PAD, py + UCP_PAD + 5.0f, va("code %s", code), UIK_TEXT_SMALL,
				         uik_theme.textDim, UIK_ALIGN_RIGHT | UIK_VCENTER);
			}
		}
	}

	/* recent */
	y += 2.0f * (UCP_CODE_SIZE + 2.0f) + 4.0f;
	UIK_Text(x, y + UCP_CODE_SIZE * 0.5f, "recent", UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	for (i = 0; i < ucp_numRecent; i++)
	{
		vec4_t c;

		if (!ucp_FromHex(ucp_recent[i], c))
		{
			continue;
		}
		r.x = x + 40.0f + i * (UCP_CODE_SIZE + 4.0f);
		r.y = y;
		r.w = UCP_CODE_SIZE;
		r.h = UCP_CODE_SIZE;
		c[3] = 1.0f;
		UIK_FillRect(r.x, r.y, r.w, r.h, c);
		UIK_PushIdInt(i);
		{
			uikId_t  rid = UIK_Id("recent");
			char     curHex[8];
			qboolean byKey = UIK_NavActivate(rid);
			qboolean wasPicked;

			Q_strncpyz(curHex, ucp.hex, sizeof(curHex));
			wasPicked = (!ucp.code && !Q_stricmp(curHex, ucp_recent[i])) ? qtrue : qfalse;
			if (UIK_ClickNav(rid, &r))
			{
				ucp_SetRgb(c);
				ucp.code = 0;
				ucp_SyncHex();
				if (byKey ? wasPicked : UIK_LastClickDouble())
				{
					UIK_PopId();   /* recent index */
					UIK_PopId();   /* colorpicker */
					ucp_Close(qtrue);
					return;
				}
			}
			if (UIK_IsHotNav(rid))
			{
				UIK_DrawFrame(r.x - 1.0f, r.y - 1.0f, r.w + 2.0f, r.h + 2.0f, 1.0f,
				              UIK_NavFocused(rid) ? uik_theme.highlight : colorWhite);
			}
		}
		UIK_PopId();
	}

	/* live: what was picked this frame goes to the caller */
	ucp_Preview();

	/* buttons */
	UIK_NavZone("ucp_btn");
	r.w = 70.0f;
	r.h = 18.0f;
	r.y = py + UCP_H - UCP_PAD - r.h;
	r.x = px + UCP_W - UCP_PAD - r.w;
	if (UIK_Button("Apply", &r, UIK_TEXT_NORMAL))
	{
		UIK_PopId();
		ucp_Close(qtrue);
		return;
	}
	r.x -= r.w + 8.0f;
	if (UIK_Button("Cancel", &r, UIK_TEXT_NORMAL))
	{
		UIK_PopId();
		ucp_Close(qfalse);
		return;
	}

	UIK_PopId();

	/* click outside the panel cancels */
	if (UIK_MousePressed(0) && !justOpened && !ucp.dragging &&
	        (UIK_MouseX() < px || UIK_MouseX() >= px + UCP_W || UIK_MouseY() < py || UIK_MouseY() >= py + UCP_H))
	{
		ucp_Close(qfalse);
	}
}
