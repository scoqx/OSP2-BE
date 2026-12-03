/*
===========================================================================
uik_textedit.c - single-line text editor for every UIKit text field

Cursor, selection (mouse drag, Shift+arrows, double click, Ctrl+A),
Home/End, Ctrl+Left/Right by words, Backspace/Delete (Ctrl: word).

Clipboard:
  The ui VM can read the system clipboard (trap_GetClipboardData) but
  cannot write to it. So Ctrl+C / Ctrl+X fill an internal buffer.
  Ctrl+V pastes the system clipboard (text copied in a browser etc.),
  unless it has not changed since the last internal Ctrl+C: then the
  internal buffer is pasted. Pasted text keeps printable ASCII only
  (tabs become spaces; the engine already cuts it at the first line
  break).

Both the key event ('v' with Ctrl held) and the control char (^V) are
accepted, whichever the platform sends; one paste per keystroke.
===========================================================================
*/

#include "uik_private.h"

#define UIK_EDIT_MAX     1024
#define UIK_CLIP_MAX     1024

typedef struct
{
	uikId_t id;         /* field being edited, 0 none */
	int     cursor;
	int     anchor;     /* selection is [min(anchor,cursor), max) */
	float   scroll;     /* horizontal scroll, virtual units */
	qboolean dragging;
} uikEditState_t;

static uikEditState_t uik_edit;
static char           uik_clip[UIK_CLIP_MAX];
static char           uik_clipSystem[UIK_CLIP_MAX];   /* system clipboard at our last copy */

/* --------------------------------------------------------------------- */
/* text helpers                                                          */
/* --------------------------------------------------------------------- */

static float uik_PrefixWidth(const char* buf, int n)
{
	char tmp[UIK_EDIT_MAX];

	if (n <= 0)
	{
		return 0.0f;
	}
	if (n >= (int)sizeof(tmp))
	{
		n = sizeof(tmp) - 1;
	}
	memcpy(tmp, buf, n);
	tmp[n] = 0;
	return UIK_TextWidthRaw(tmp, UIK_TEXT_NORMAL);
}

static int uik_IndexAt(const char* buf, float x)
{
	int   len = strlen(buf);
	int   i;
	float prev = 0.0f;

	for (i = 1; i <= len; i++)
	{
		float w = uik_PrefixWidth(buf, i);
		if (x < (prev + w) * 0.5f)
		{
			return i - 1;
		}
		prev = w;
	}
	return len;
}

static qboolean uik_IsWordChar(char c)
{
	return (c != ' ' && c != '\t') ? qtrue : qfalse;
}

static int uik_WordLeft(const char* buf, int pos)
{
	while (pos > 0 && !uik_IsWordChar(buf[pos - 1])) pos--;
	while (pos > 0 && uik_IsWordChar(buf[pos - 1])) pos--;
	return pos;
}

static int uik_WordRight(const char* buf, int pos)
{
	int len = strlen(buf);

	while (pos < len && uik_IsWordChar(buf[pos])) pos++;
	while (pos < len && !uik_IsWordChar(buf[pos])) pos++;
	return pos;
}

static qboolean uik_HasSelection(void)
{
	return uik_edit.anchor != uik_edit.cursor;
}

static void uik_SelRange(int* a, int* b)
{
	*a = uik_edit.anchor < uik_edit.cursor ? uik_edit.anchor : uik_edit.cursor;
	*b = uik_edit.anchor < uik_edit.cursor ? uik_edit.cursor : uik_edit.anchor;
}

static void uik_DeleteRange(char* buf, int a, int b)
{
	int len = strlen(buf);

	if (a < 0) a = 0;
	if (b > len) b = len;
	if (a >= b)
	{
		return;
	}
	memmove(buf + a, buf + b, len - b + 1);
	uik_edit.cursor = uik_edit.anchor = a;
}

static qboolean uik_DeleteSelection(char* buf)
{
	int a, b;

	if (!uik_HasSelection())
	{
		return qfalse;
	}
	uik_SelRange(&a, &b);
	uik_DeleteRange(buf, a, b);
	return qtrue;
}

/* inserts printable ASCII from text at the cursor; returns qtrue if anything went in */
static qboolean uik_Insert(char* buf, int size, const char* text)
{
	int      len;
	qboolean changed = qfalse;

	if (uik_DeleteSelection(buf))
	{
		changed = qtrue;
	}

	len = strlen(buf);
	for (; *text && len < size - 1; text++)
	{
		char c = *text;

		if (c == '\t')
		{
			c = ' ';
		}
		if ((unsigned char)c < 32 || (unsigned char)c >= 127)
		{
			continue;
		}
		memmove(buf + uik_edit.cursor + 1, buf + uik_edit.cursor, len - uik_edit.cursor + 1);
		buf[uik_edit.cursor] = c;
		uik_edit.cursor++;
		len++;
		changed = qtrue;
	}
	uik_edit.anchor = uik_edit.cursor;
	return changed;
}

static void uik_Copy(const char* buf)
{
	int a, b;

	if (uik_HasSelection())
	{
		uik_SelRange(&a, &b);
	}
	else
	{
		/* nothing selected: copy the whole field */
		a = 0;
		b = strlen(buf);
	}
	if (b - a >= (int)sizeof(uik_clip))
	{
		b = a + sizeof(uik_clip) - 1;
	}
	memcpy(uik_clip, buf + a, b - a);
	uik_clip[b - a] = 0;

	trap_GetClipboardData(uik_clipSystem, sizeof(uik_clipSystem));
}

static qboolean uik_Paste(char* buf, int size)
{
	char sys[UIK_CLIP_MAX];

	trap_GetClipboardData(sys, sizeof(sys));

	/* our own copy wins while nothing new was copied outside the game */
	if (uik_clip[0] && !strcmp(sys, uik_clipSystem))
	{
		return uik_Insert(buf, size, uik_clip);
	}
	return uik_Insert(buf, size, sys);
}

/* --------------------------------------------------------------------- */
/* keyboard                                                              */
/* --------------------------------------------------------------------- */

typedef enum
{
	UIK_ACT_NONE,
	UIK_ACT_SELECT_ALL,
	UIK_ACT_COPY,
	UIK_ACT_CUT,
	UIK_ACT_PASTE
} uikEditAction_t;

static uikEditAction_t uik_CtrlAction(int letter)
{
	switch (letter)
	{
		case 'a': case 'A': return UIK_ACT_SELECT_ALL;
		case 'c': case 'C': return UIK_ACT_COPY;
		case 'x': case 'X': return UIK_ACT_CUT;
		case 'v': case 'V': return UIK_ACT_PASTE;
	}
	return UIK_ACT_NONE;
}

static uikEditAction_t uik_CtrlCharAction(int ch)
{
	switch (ch)
	{
		case 1:  return UIK_ACT_SELECT_ALL;   /* ^A */
		case 3:  return UIK_ACT_COPY;         /* ^C */
		case 24: return UIK_ACT_CUT;          /* ^X */
		case 22: return UIK_ACT_PASTE;        /* ^V */
	}
	return UIK_ACT_NONE;
}

static int uik_DoAction(uikEditAction_t act, char* buf, int size)
{
	switch (act)
	{
		case UIK_ACT_SELECT_ALL:
			uik_edit.anchor = 0;
			uik_edit.cursor = strlen(buf);
			return 0;

		case UIK_ACT_COPY:
			uik_Copy(buf);
			return 0;

		case UIK_ACT_CUT:
			uik_Copy(buf);
			if (!uik_HasSelection())
			{
				uik_edit.anchor = 0;
				uik_edit.cursor = strlen(buf);
			}
			return uik_DeleteSelection(buf) ? UIK_EDIT_CHANGED : 0;

		case UIK_ACT_PASTE:
			return uik_Paste(buf, size) ? UIK_EDIT_CHANGED : 0;

		default:
			return 0;
	}
}

static void uik_MoveCursor(int pos, qboolean select)
{
	uik_edit.cursor = pos;
	if (!select)
	{
		uik_edit.anchor = pos;
	}
}

static int uik_HandleKeys(char* buf, int size)
{
	const uikEvent_t* ev;
	qboolean          ctrlKeys;
	int               n;
	int               i;
	int               result = 0;

	n = UIK_CoreEvents(&ev);

	/* Ctrl+letter may come as a key event, a control char or both: use one */
	ctrlKeys = qfalse;
	for (i = 0; i < n; i++)
	{
		if (ev[i].key && ev[i].ctrl && uik_CtrlAction(ev[i].key) != UIK_ACT_NONE)
		{
			ctrlKeys = qtrue;
		}
	}

	for (i = 0; i < n; i++)
	{
		const uikEvent_t* e = &ev[i];
		int len = strlen(buf);

		if (e->ch)
		{
			uikEditAction_t act = uik_CtrlCharAction(e->ch);

			if (act != UIK_ACT_NONE)
			{
				if (!ctrlKeys)
				{
					result |= uik_DoAction(act, buf, size);
				}
				continue;
			}
			if (e->ch >= 32 && e->ch < 127 && !e->ctrl)
			{
				char s[2];
				s[0] = (char)e->ch;
				s[1] = 0;
				if (uik_Insert(buf, size, s))
				{
					result |= UIK_EDIT_CHANGED;
				}
			}
			continue;
		}

		if (e->ctrl && uik_CtrlAction(e->key) != UIK_ACT_NONE)
		{
			result |= uik_DoAction(uik_CtrlAction(e->key), buf, size);
			continue;
		}

		/* keypad keys are not edit keys: with NumLock they also send a digit
		   (7 = Home sent the cursor to the start), so only the digit counts */
		switch (e->key)
		{
			case K_LEFTARROW:
				if (uik_HasSelection() && !e->shift)
				{
					int a, b;
					uik_SelRange(&a, &b);
					uik_MoveCursor(a, qfalse);
				}
				else if (uik_edit.cursor > 0)
				{
					uik_MoveCursor(e->ctrl ? uik_WordLeft(buf, uik_edit.cursor) : uik_edit.cursor - 1, e->shift);
				}
				break;

			case K_RIGHTARROW:
				if (uik_HasSelection() && !e->shift)
				{
					int a, b;
					uik_SelRange(&a, &b);
					uik_MoveCursor(b, qfalse);
				}
				else if (uik_edit.cursor < len)
				{
					uik_MoveCursor(e->ctrl ? uik_WordRight(buf, uik_edit.cursor) : uik_edit.cursor + 1, e->shift);
				}
				break;

			case K_HOME:
				uik_MoveCursor(0, e->shift);
				break;

			case K_END:
				uik_MoveCursor(len, e->shift);
				break;

			case K_BACKSPACE:
				if (uik_DeleteSelection(buf))
				{
					result |= UIK_EDIT_CHANGED;
				}
				else if (uik_edit.cursor > 0)
				{
					int from = e->ctrl ? uik_WordLeft(buf, uik_edit.cursor) : uik_edit.cursor - 1;
					uik_DeleteRange(buf, from, uik_edit.cursor);
					result |= UIK_EDIT_CHANGED;
				}
				break;

			case K_DEL:
				if (uik_DeleteSelection(buf))
				{
					result |= UIK_EDIT_CHANGED;
				}
				else if (uik_edit.cursor < len)
				{
					int to = e->ctrl ? uik_WordRight(buf, uik_edit.cursor) : uik_edit.cursor + 1;
					uik_DeleteRange(buf, uik_edit.cursor, to);
					result |= UIK_EDIT_CHANGED;
				}
				break;

			case K_INS:
				if (e->shift)
				{
					result |= uik_DoAction(UIK_ACT_PASTE, buf, size);
				}
				else if (e->ctrl)
				{
					uik_DoAction(UIK_ACT_COPY, buf, size);
				}
				break;

			case K_ENTER:
			case K_KP_ENTER:
				result |= UIK_EDIT_ENTER;
				break;

			default:
				break;
		}
	}

	return result;
}

/* --------------------------------------------------------------------- */
/* field                                                                 */
/* --------------------------------------------------------------------- */

static int uik_HexDigit(char c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	return -1;
}

/* ^XRRGGBB at s: qtrue and the color in rgb */
static qboolean uik_HexColor(const char* s, vec3_t rgb)
{
	int i;

	for (i = 2; i < 8; i++)
	{
		if (uik_HexDigit(s[i]) < 0)
		{
			return qfalse;
		}
	}
	for (i = 0; i < 3; i++)
	{
		rgb[i] = (uik_HexDigit(s[2 + i * 2]) * 16 + uik_HexDigit(s[3 + i * 2])) / 255.0f;
	}
	return qtrue;
}

/*
A visible character of the text is drawn in a color too dark for the field
background. Same rules as UI_CompileText: ^0..^9 set the text color, ^XRRGGBB
the shadow color only; ^N gives the text the ^X color when no digit code was set.
*/
static qboolean uik_HasDarkText(const char* s)
{
	vec3_t   cur = { 1.0f, 1.0f, 1.0f };
	vec3_t   back;
	qboolean topSet = qfalse;
	qboolean backSet = qfalse;

	while (*s)
	{
		if (Q_IsColorString(s))
		{
			char c = s[1];

			if (c == 'x' || c == 'X')
			{
				if (uik_HexColor(s, back))
				{
					backSet = qtrue;
					s += 8;
					continue;
				}
			}
			else if (c == 'n' || c == 'N')
			{
				if (!topSet && backSet)
				{
					VectorCopy(back, cur);
				}
				else if (topSet && !backSet)
				{
					VectorSet(cur, 1.0f, 1.0f, 1.0f);
				}
			}
			else if (c >= '0' && c <= '9')
			{
				VectorCopy(g_color_table[c - '0'], cur);
				topSet = qtrue;
			}
			s += 2;
			continue;
		}
		if (*(const unsigned char*)s > ' ' &&
		    0.299f * cur[0] + 0.587f * cur[1] + 0.114f * cur[2] < 0.2f)
		{
			return qtrue;
		}
		s++;
	}
	return qfalse;
}

int UIK_EditText(uikId_t id, char* buf, int size, const uikRect_t* r, const char* placeholder)
{
	return UIK_EditTextPad(id, buf, size, r, placeholder, 0.0f, 0.0f);
}

int UIK_EditTextPad(uikId_t id, char* buf, int size, const uikRect_t* r, const char* placeholder, float padL, float padR)
{
	qboolean focused;
	qboolean hot;
	float    avail;
	float    tx;
	float    ty;
	float    curX;
	float    total;
	int      result = 0;
	int      len;

	/* mouse: focus, place the cursor, drag to select, double click = all */
	if (UIK_Press(id, r, 0))
	{
		qboolean wasFocused = UIK_HasFocus(id) && uik_edit.id == id;
		qboolean dbl = UIK_PressDouble(id);
		int      pos;

		UIK_SetFocus(id);
		if (!wasFocused)
		{
			uik_edit.id = id;
			uik_edit.scroll = 0.0f;
		}
		pos = uik_IndexAt(buf, UIK_MouseX() - (r->x + 4.0f + padL) + uik_edit.scroll);
		if (dbl)
		{
			uik_edit.anchor = 0;
			uik_edit.cursor = strlen(buf);
			uik_edit.dragging = qfalse;
		}
		else
		{
			uik_MoveCursor(pos, wasFocused && trap_Key_IsDown(K_SHIFT));
			uik_edit.dragging = qtrue;
		}
	}

	focused = UIK_HasFocus(id);
	if (focused && uik_edit.id != id)
	{
		/* focused from outside (e.g. Tab later): cursor at the end */
		uik_edit.id = id;
		uik_edit.cursor = uik_edit.anchor = strlen(buf);
		uik_edit.scroll = 0.0f;
	}
	if (!focused && uik_edit.id == id)
	{
		uik_edit.id = 0;
	}

	len = strlen(buf);
	if (focused)
	{
		if (uik_edit.cursor > len) uik_edit.cursor = len;
		if (uik_edit.anchor > len) uik_edit.anchor = len;

		if (uik_edit.dragging)
		{
			if (UIK_IsActive(id) && UIK_MouseDown(0))
			{
				uik_edit.cursor = uik_IndexAt(buf, UIK_MouseX() - (r->x + 4.0f + padL) + uik_edit.scroll);
			}
			else
			{
				uik_edit.dragging = qfalse;
			}
		}

		result = uik_HandleKeys(buf, size);
		len = strlen(buf);
	}

	/* draw */
	hot = UIK_IsHot(id);
	if (!focused && uik_HasDarkText(buf))
	{
		/* dark colors (^0, dark ^X) would vanish on the field: a lighter gray backdrop */
		static const vec4_t darkTextBg = { 0.24f, 0.25f, 0.27f, 1.0f };
		UIK_RoundRect(UIK_RR_FIELD, r->x, r->y, r->w, r->h, darkTextBg, UIK_EDGE(hot));
	}
	else
	{
		UIK_RoundRect(UIK_RR_FIELD, r->x, r->y, r->w, r->h, uik_theme.fieldBg, UIK_EDGE(focused || hot));
	}

	avail = r->w - 8.0f - padL - padR;
	tx = r->x + 4.0f + padL;
	ty = r->y + r->h * 0.5f;

	total = focused ? UIK_TextWidthRaw(buf, UIK_TEXT_NORMAL) : UIK_TextWidth(buf, UIK_TEXT_NORMAL);
	curX = focused ? uik_PrefixWidth(buf, uik_edit.cursor) : 0.0f;
	if (focused)
	{
		if (curX - uik_edit.scroll > avail) uik_edit.scroll = curX - avail;
		if (curX - uik_edit.scroll < 0.0f) uik_edit.scroll = curX;
		if (uik_edit.scroll > total - avail) uik_edit.scroll = total - avail;
		if (uik_edit.scroll < 0.0f) uik_edit.scroll = 0.0f;
	}

	UIK_PushClip(r->x + 2.0f + padL, r->y, r->w - 4.0f - padL - padR, r->h);
	if (focused)
	{
		tx -= uik_edit.scroll;
		if (uik_HasSelection())
		{
			int   a, b;
			float xa, xb;

			uik_SelRange(&a, &b);
			xa = uik_PrefixWidth(buf, a);
			xb = uik_PrefixWidth(buf, b);
			UIK_FillRect(tx + xa, r->y + 2.0f, xb - xa, r->h - 4.0f, uik_theme.accentBg);
		}
	}

	if (buf[0] && focused)
	{
		/* editing: the codes as typed, so the cursor matches the characters */
		UIK_TextRaw(tx, ty, buf, UIK_TEXT_NORMAL, colorWhite, UIK_VCENTER);
	}
	else if (buf[0])
	{
		/* shown as the game shows it: all OSP codes (^X hex, ^B/^b/^F/^f/^N,
		   two codes in a row = shadow + text color) with the shadow */
		UIK_Text(tx, ty, buf, UIK_TEXT_NORMAL, UIK_ValueColor(colorWhite), UIK_VCENTER | UIK_SHADOW);
	}
	else if (!focused && placeholder)
	{
		UIK_Text(tx, ty, placeholder, UIK_TEXT_NORMAL, uik_theme.textDim, UIK_VCENTER);
	}

	if (focused && ((uis.realtime / 400) & 1) == 0)
	{
		UIK_FillRect(tx + curX, r->y + 3.0f, 1.0f, r->h - 6.0f, colorWhite);
	}
	UIK_PopClip();

	return result;
}
