/*
===========================================================================
uik_core.c - UIKit frame, input, ids, focus, clip, animation
===========================================================================
*/

#define UIK_RAW_CVARS   /* the latched reads below call the real traps */
#include "uik_private.h"

static void uik_DrawTooltip(void);
static void uik_TipMuteHere(void);
static void uik_NavBeginFrame(void);
static void uik_NavReset(void);

#define UIK_MAX_EVENTS    64
#define UIK_DBLCLICK_MS   400
#define UIK_ID_STACK      16
#define UIK_CLIP_STACK    8
#define UIK_ANIM_SLOTS    512
#define UIK_ANIM_MS       150.0f

typedef struct
{
	uikId_t id;
	float   value;
	int     lastFrame;
} uikAnim_t;

typedef struct
{
	/* input collected between frames */
	qboolean mouseDown[2];
	qboolean mousePressed[2];
	qboolean mouseReleased[2];
	int      wheel;
	uikEvent_t events[UIK_MAX_EVENTS];   /* key presses and chars, in order */
	int      numEvents;

	uikId_t  lastClickId;
	int      lastClickTime;
	qboolean lastClickDouble;

	float    mx, my;
	int      frame;

	uikId_t  lastWidget;    /* last id passed to UIK_Hover (UIK_FadeAuto key) */
	uikId_t  hot;
	uikId_t  hotNext;
	uikId_t  active;
	uikId_t  focus;
	qboolean blocked;
	qboolean wheelBlocked;   /* blocked input also takes the wheel */

	uikId_t  idStack[UIK_ID_STACK];
	int      idDepth;

	float    clip[UIK_CLIP_STACK][4];   /* virtual x0 y0 x1 y1 */
	int      clipDepth;

	uikAnim_t anims[UIK_ANIM_SLOTS];

	uikId_t  captureId;     /* key binding row waiting for a key */
	int      capturedKey;   /* -1 until a key is pressed */
} uikCore_t;

static uikCore_t uik;

/* --------------------------------------------------------------------- */

static void uik_ResetInputEdges(void)
{
	uik.mousePressed[0] = uik.mousePressed[1] = qfalse;
	uik.mouseReleased[0] = uik.mouseReleased[1] = qfalse;
	uik.wheel = 0;
	uik.numEvents = 0;
}

void UIK_CoreReset(void)
{
	memset(&uik, 0, sizeof(uik));
	uik_NavReset();
	uik_TipMuteHere();   /* the screen changed under the mouse: the press that did it is lost here */
}

/* called by uik_screen.c for every key event of a UIKit screen */
void UIK_CoreKey(int key, qboolean down)
{
	/* key capture: the next pressed key (mouse buttons and wheel too) goes to the bind row */
	if (uik.captureId && (down || (key & K_CHAR_FLAG)))
	{
		if (down && !(key & K_CHAR_FLAG) && uik.capturedKey < 0)
		{
			uik.capturedKey = key;
		}
		return;
	}

	if (key & K_CHAR_FLAG)
	{
		if (down && uik.numEvents < UIK_MAX_EVENTS)
		{
			uikEvent_t* e = &uik.events[uik.numEvents++];
			e->key = 0;
			e->ch = key & ~K_CHAR_FLAG;
			e->ctrl = trap_Key_IsDown(K_CTRL);
			e->shift = trap_Key_IsDown(K_SHIFT);
		}
		return;
	}

	if (key == K_MOUSE1 || key == K_MOUSE2)
	{
		int b = (key == K_MOUSE1) ? 0 : 1;
		if (down && !uik.mouseDown[b])
		{
			uik.mousePressed[b] = qtrue;
		}
		if (!down && uik.mouseDown[b])
		{
			uik.mouseReleased[b] = qtrue;
		}
		uik.mouseDown[b] = down;
		return;
	}

	if (!down)
	{
		return;
	}

	if (key == K_MWHEELUP)
	{
		uik.wheel++;
		return;
	}
	if (key == K_MWHEELDOWN)
	{
		uik.wheel--;
		return;
	}

	if (uik.numEvents < UIK_MAX_EVENTS)
	{
		uikEvent_t* e = &uik.events[uik.numEvents++];
		e->key = key;
		e->ch = 0;
		e->ctrl = trap_Key_IsDown(K_CTRL);
		e->shift = trap_Key_IsDown(K_SHIFT);
	}
}

/* focused text field swallows ESC (unfocus) */
qboolean UIK_CoreWantsKey(int key, qboolean down)
{
	if (uik.captureId)
	{
		return qtrue;   /* ESC too: it cancels the capture, not the screen */
	}
	if (uik.focus && down)
	{
		if (key == K_ESCAPE)
		{
			uik.focus = 0;
			return qtrue;
		}
		/* everything typed goes to the field */
		return qtrue;
	}
	return qfalse;
}

int UIK_CoreEvents(const uikEvent_t** events)
{
	*events = uik.events;
	return uik.numEvents;
}

void UIK_BeginFrame(void)
{
	uik.frame++;
	UIK_SetTextScale(1.0f);
	uik.mx = uis.cursorx;
	uik.my = uis.cursory;
	uik.hot = uik.hotNext;
	uik.hotNext = 0;
	uik.idDepth = 0;
	uik.clipDepth = 0;
	uik.blocked = qfalse;
	UI_ClearDrawClip();
	UIK_ThemeUpdate();
	UIK_SetMatch(NULL);
	uik_NavBeginFrame();
}

void UIK_EndFrame(void)
{
	if (uik.active && !uik.mouseDown[0] && !uik.mouseDown[1])
	{
		uik.active = 0;
	}
	/* any click outside the focused widget drops the keyboard focus */
	if ((uik.mousePressed[0] || uik.mousePressed[1]) && uik.focus && uik.hotNext != uik.focus)
	{
		uik.focus = 0;
	}
	UI_ClearDrawClip();
	uik.clipDepth = 0;
	uik_DrawTooltip();
	trap_R_SetColor(NULL);
	uik_ResetInputEdges();
}

float UIK_MouseX(void)
{
	return uik.mx;
}

float UIK_MouseY(void)
{
	return uik.my;
}

qboolean UIK_MouseDown(int button)
{
	return uik.mouseDown[button & 1];
}

qboolean UIK_MousePressed(int button)
{
	return uik.mousePressed[button & 1];
}

qboolean UIK_MouseReleased(int button)
{
	return uik.mouseReleased[button & 1];
}

int UIK_Wheel(void)
{
	return (uik.blocked && uik.wheelBlocked) ? 0 : uik.wheel;   /* a modal popup takes the wheel */
}

qboolean UIK_KeyPressed(int key)
{
	int i;

	for (i = 0; i < uik.numEvents; i++)
	{
		if (uik.events[i].key == key)
		{
			return qtrue;
		}
	}
	return qfalse;
}

qboolean UIK_CtrlDown(void)
{
	return trap_Key_IsDown(K_CTRL);
}

/* --------------------------------------------------------------------- */
/* ids                                                                   */
/* --------------------------------------------------------------------- */

static uikId_t uik_Hash(uikId_t seed, const char* str)
{
	uikId_t h = seed ? seed : 2166136261u;

	while (*str)
	{
		h ^= (unsigned char)*str++;
		h *= 16777619u;
	}
	return h ? h : 1;
}

uikId_t UIK_Id(const char* str)
{
	uikId_t seed = uik.idDepth ? uik.idStack[uik.idDepth - 1] : 0;
	return uik_Hash(seed, str ? str : "");
}

void UIK_PushId(const char* str)
{
	if (uik.idDepth < UIK_ID_STACK)
	{
		uik.idStack[uik.idDepth] = UIK_Id(str);
		uik.idDepth++;
	}
}

void UIK_PushIdInt(int n)
{
	UIK_PushId(va("#%i", n));
}

void UIK_PopId(void)
{
	if (uik.idDepth > 0)
	{
		uik.idDepth--;
	}
}

/* --------------------------------------------------------------------- */
/* hot / active / focus                                                  */
/* --------------------------------------------------------------------- */

qboolean UIK_IsHot(uikId_t id)
{
	return uik.hot == id;
}

qboolean UIK_IsActive(uikId_t id)
{
	return uik.active == id;
}

qboolean UIK_HasFocus(uikId_t id)
{
	return uik.focus == id;
}

void UIK_SetFocus(uikId_t id)
{
	uik.focus = id;
}

void UIK_SetInputBlocked(qboolean blocked)
{
	uik.blocked = blocked;
}

void UIK_SetWheelBlocked(qboolean blocked)
{
	uik.wheelBlocked = blocked;
}

qboolean UIK_Hover(uikId_t id, const uikRect_t* r)
{
	uik.lastWidget = id;
	if (uik.blocked)
	{
		return qfalse;
	}
	if (uik.active && uik.active != id)
	{
		return qfalse;
	}
	if (uik.mx < r->x || uik.mx >= r->x + r->w || uik.my < r->y || uik.my >= r->y + r->h)
	{
		return qfalse;
	}
	if (!UIK_PointInClip(uik.mx, uik.my))
	{
		return qfalse;
	}
	uik.hotNext = id;
	return qtrue;
}

/* mouse over rect and inside the current clip, as UIK_Hover, but no widget becomes hot */
qboolean UIK_MouseIn(const uikRect_t* r)
{
	if (uik.blocked || uik.active)
	{
		return qfalse;
	}
	if (uik.mx < r->x || uik.mx >= r->x + r->w || uik.my < r->y || uik.my >= r->y + r->h)
	{
		return qfalse;
	}
	return UIK_PointInClip(uik.mx, uik.my);
}

qboolean UIK_Press(uikId_t id, const uikRect_t* r, int button)
{
	if (UIK_Hover(id, r) && uik.mousePressed[button & 1] && !uik.active)
	{
		uik.active = id;
		return qtrue;
	}
	return qfalse;
}

qboolean UIK_Click(uikId_t id, const uikRect_t* r)
{
	/* fires on the press (as the main menu items), not on the release;
	   the widget stays active until the release so nothing else takes it */
	if (UIK_Press(id, r, 0))
	{
		uik.lastClickDouble = (uik.lastClickId == id && uis.realtime - uik.lastClickTime < UIK_DBLCLICK_MS) ? qtrue : qfalse;
		/* a double click does not start the next one */
		uik.lastClickId = uik.lastClickDouble ? 0 : id;
		uik.lastClickTime = uis.realtime;
		return qtrue;
	}
	UIK_Hover(id, r);
	return qfalse;
}

/* UIK_Click that is also a keyboard stop (arrows / Tab reach it, Enter / Space click it) */
qboolean UIK_ClickNav(uikId_t id, const uikRect_t* r)
{
	qboolean clicked = UIK_Click(id, r);

	UIK_NavItem(id, r);
	return (clicked || UIK_NavActivate(id)) ? qtrue : qfalse;
}

/* under the mouse or focused by the keyboard */
qboolean UIK_IsHotNav(uikId_t id)
{
	return (UIK_IsHot(id) || UIK_NavFocused(id)) ? qtrue : qfalse;
}

qboolean UIK_LastClickDouble(void)
{
	return uik.lastClickDouble;
}

/* for widgets that act on press (text fields): same rule as UIK_Click */
qboolean UIK_PressDouble(uikId_t id)
{
	qboolean dbl = (uik.lastClickId == id && uis.realtime - uik.lastClickTime < UIK_DBLCLICK_MS) ? qtrue : qfalse;

	uik.lastClickId = dbl ? 0 : id;
	uik.lastClickTime = uis.realtime;
	return dbl;
}

/* --------------------------------------------------------------------- */
/* clip                                                                  */
/* --------------------------------------------------------------------- */

static void uik_ApplyClip(void)
{
	float x, y, w, h;
	const float* c;

	if (!uik.clipDepth)
	{
		UI_ClearDrawClip();
		return;
	}

	c = uik.clip[uik.clipDepth - 1];
	x = c[0];
	y = c[1];
	w = c[2] - c[0];
	h = c[3] - c[1];
	UI_AdjustFrom640(&x, &y, &w, &h);
	UI_SetDrawClip(x, y, x + w, y + h);
}

void UIK_PushClip(float x, float y, float w, float h)
{
	float* c;

	if (uik.clipDepth >= UIK_CLIP_STACK)
	{
		return;
	}

	c = uik.clip[uik.clipDepth];
	c[0] = x;
	c[1] = y;
	c[2] = x + w;
	c[3] = y + h;

	if (uik.clipDepth > 0)
	{
		const float* p = uik.clip[uik.clipDepth - 1];
		if (c[0] < p[0]) c[0] = p[0];
		if (c[1] < p[1]) c[1] = p[1];
		if (c[2] > p[2]) c[2] = p[2];
		if (c[3] > p[3]) c[3] = p[3];
		if (c[2] < c[0]) c[2] = c[0];
		if (c[3] < c[1]) c[3] = c[1];
	}

	uik.clipDepth++;
	uik_ApplyClip();
}

void UIK_PopClip(void)
{
	if (uik.clipDepth > 0)
	{
		uik.clipDepth--;
	}
	uik_ApplyClip();
}

qboolean UIK_PointInClip(float x, float y)
{
	const float* c;

	if (!uik.clipDepth)
	{
		return qtrue;
	}
	c = uik.clip[uik.clipDepth - 1];
	return (x >= c[0] && x < c[2] && y >= c[1] && y < c[3]) ? qtrue : qfalse;
}

/* --------------------------------------------------------------------- */
/* animation                                                             */
/* --------------------------------------------------------------------- */

float UIK_Anim(uikId_t id, qboolean target)
{
	uikAnim_t* slot;
	uikAnim_t* oldest;
	float      step;
	float      goal;
	int        i;

	slot = NULL;
	oldest = &uik.anims[0];
	for (i = 0; i < UIK_ANIM_SLOTS; i++)
	{
		if (uik.anims[i].id == id)
		{
			slot = &uik.anims[i];
			break;
		}
		if (uik.anims[i].lastFrame < oldest->lastFrame)
		{
			oldest = &uik.anims[i];
		}
	}

	if (!slot)
	{
		slot = oldest;
		slot->id = id;
		slot->value = target ? 1.0f : 0.0f;
	}

	slot->lastFrame = uik.frame;
	goal = target ? 1.0f : 0.0f;
	step = (float)uis.frametime / UIK_ANIM_MS;
	if (step <= 0.0f || step > 1.0f)
	{
		step = 1.0f;
	}

	if (slot->value < goal)
	{
		slot->value += step;
		if (slot->value > goal) slot->value = goal;
	}
	else if (slot->value > goal)
	{
		slot->value -= step;
		if (slot->value < goal) slot->value = goal;
	}
	return slot->value;
}

void UIK_FadeColor(uikId_t id, qboolean on, const float* off, const float* onColor, vec4_t out)
{
	float k;
	int   i;

	/* salted: the widget may run its own UIK_Anim on the same id */
	k = UIK_Anim(id ^ 0x9E3779B9u, on);
	for (i = 0; i < 4; i++)
	{
		out[i] = off[i] + (onColor[i] - off[i]) * k;
	}
}

const float* UIK_HotColor(uikId_t id, qboolean on, const float* off, vec4_t out)
{
	UIK_FadeColor(id, on, off, uik_theme.highlight, out);
	return out;
}

const float* UIK_FadeAuto(int line, qboolean on, const float* off, const float* onColor)
{
	static vec4_t ring[64];
	static int    next;
	float*        out;

	/* same key drawn several times a frame (rows of one list): number them */
	static uikId_t seen[256];
	static int     seenCount[256];
	static int     seenFrame[256];
	uikId_t        key;
	int            h;
	int            tries;

	key = uik.lastWidget * 2654435761u + (uikId_t)line;
	h = (int)(key & 255);
	for (tries = 0; tries < 256; tries++, h = (h + 1) & 255)
	{
		if (seenFrame[h] != uik.frame)
		{
			seenFrame[h] = uik.frame;
			seen[h] = key;
			seenCount[h] = 0;
			break;
		}
		if (seen[h] == key)
		{
			break;
		}
	}
	key += (uikId_t)seenCount[h]++ * 40503u;

	out = ring[next];
	next = (next + 1) & 63;
	UIK_FadeColor(key, on, off, onColor, out);
	return out;
}

/* --------------------------------------------------------------------- */
/* tooltips                                                              */
/* --------------------------------------------------------------------- */

#define UIK_TIP_DELAY_MS   500
#define UIK_TIP_FADE_MS    100.0f
#define UIK_TIP_MAX_W      270.0f
#define UIK_TIP_PAD        6.0f
#define UIK_TIP_LINE_H     11.0f
#define UIK_TIP_MAX_LINES  14

static const char* uik_tipCandidate;   /* text under the mouse this frame */
static const char* uik_tipCurrent;     /* text that is being hovered */
static const char* uik_tipCandName;    /* cvar name above the text, NULL none */
static const char* uik_tipName;
static int         uik_tipSince;
static uikRect_t   uik_tipRect;        /* area of uik_tipCandidate */

/* after a mouse press no tooltip until the mouse leaves the area it was pressed in */
static qboolean    uik_tipMuted;
static qboolean    uik_tipMuteHasRect;
static uikRect_t   uik_tipMuteRect;
static float       uik_tipMuteX;
static float       uik_tipMuteY;

#define UIK_TIP_MUTE_MOVE  2.0f

void UIK_TooltipArea(const uikRect_t* r, const char* text)
{
	if (!text || !text[0] || uik.blocked)
	{
		return;
	}
	if (uik.mx < r->x || uik.mx >= r->x + r->w || uik.my < r->y || uik.my >= r->y + r->h)
	{
		return;
	}
	if (!UIK_PointInClip(uik.mx, uik.my))
	{
		return;
	}
	uik_tipCandidate = text;
	uik_tipCandName = NULL;
	uik_tipRect = *r;
}

/* the same with a name (a cvar) on the first line; text may be NULL */
void UIK_TooltipAreaNamed(const uikRect_t* r, const char* name, const char* text)
{
	const char* prev = uik_tipCandidate;
	const char* shown = (text && text[0]) ? text : name;

	uik_tipCandidate = NULL;
	UIK_TooltipArea(r, shown);
	if (!uik_tipCandidate)
	{
		uik_tipCandidate = prev;   /* the mouse is not here */
		return;
	}
	uik_tipCandName = (shown == name) ? NULL : name;
}

/* word wrap into lines; a line keeps its color codes */
static int uik_TipWrap(const char* text, char lines[][160], int maxLines, float maxW, float* widest)
{
	char line[160];
	char word[96];
	int  n = 0;
	int  len = 0;
	const char* p = text;

	*widest = 0.0f;
	line[0] = 0;

	while (*p && n < maxLines)
	{
		int wl = 0;
		qboolean newline = qfalse;

		while (*p == ' ')
		{
			p++;
		}
		while (*p && *p != ' ' && *p != '\n' && wl < (int)sizeof(word) - 1)
		{
			word[wl++] = *p++;
		}
		word[wl] = 0;
		if (*p == '\n')
		{
			newline = qtrue;
			p++;
		}

		if (wl)
		{
			char test[256];

			Com_sprintf(test, sizeof(test), len ? "%s %s" : "%s%s", line, word);
			if (len && UIK_TextWidth(test, UIK_TEXT_SMALL) > maxW)
			{
				float w = UIK_TextWidth(line, UIK_TEXT_SMALL);
				if (w > *widest) *widest = w;
				Q_strncpyz(lines[n++], line, sizeof(lines[0]));
				Q_strncpyz(line, word, sizeof(line));
			}
			else
			{
				Q_strncpyz(line, test, sizeof(line));
			}
			len = strlen(line);
		}

		if (newline && len && n < maxLines)
		{
			float w = UIK_TextWidth(line, UIK_TEXT_SMALL);
			if (w > *widest) *widest = w;
			Q_strncpyz(lines[n++], line, sizeof(lines[0]));
			line[0] = 0;
			len = 0;
		}
	}

	if (len && n < maxLines)
	{
		float w = UIK_TextWidth(line, UIK_TEXT_SMALL);
		if (w > *widest) *widest = w;
		Q_strncpyz(lines[n++], line, sizeof(lines[0]));
	}
	return n;
}

/* no tooltip for the area under the mouse until the mouse leaves it */
static void uik_TipMuteHere(void)
{
	uik_tipMuted = qtrue;
	uik_tipMuteHasRect = qfalse;
	uik_tipMuteX = uis.cursorx;
	uik_tipMuteY = uis.cursory;
}

/* qtrue while tooltips are muted by a mouse press; call once a frame */
static qboolean uik_TipMuted(void)
{
	qboolean moved;

	if (uik.mousePressed[0] || uik.mousePressed[1] || uik.mouseDown[0] || uik.mouseDown[1])
	{
		uik_tipMuted = qtrue;
		uik_tipMuteHasRect = uik_tipCandidate ? qtrue : qfalse;
		uik_tipMuteRect = uik_tipRect;
		uik_tipMuteX = uik.mx;
		uik_tipMuteY = uik.my;
		return qtrue;
	}
	if (!uik_tipMuted)
	{
		return qfalse;
	}

	if (!uik_tipMuteHasRect)
	{
		moved = (fabs(uik.mx - uik_tipMuteX) > UIK_TIP_MUTE_MOVE || fabs(uik.my - uik_tipMuteY) > UIK_TIP_MUTE_MOVE) ? qtrue : qfalse;
		if (!moved && uik_tipCandidate)
		{
			/* the press closed what covered this area (list, picker) */
			uik_tipMuteHasRect = qtrue;
			uik_tipMuteRect = uik_tipRect;
		}
	}
	else
	{
		moved = (uik.mx < uik_tipMuteRect.x || uik.mx >= uik_tipMuteRect.x + uik_tipMuteRect.w ||
		         uik.my < uik_tipMuteRect.y || uik.my >= uik_tipMuteRect.y + uik_tipMuteRect.h) ? qtrue : qfalse;
	}
	if (moved)
	{
		uik_tipMuted = qfalse;
	}
	return uik_tipMuted;
}

static void uik_DrawTooltip(void)
{
	/* what was drawn last: kept for the fade out after the mouse leaves */
	static char   lines[UIK_TIP_MAX_LINES][160];
	static char   full[1024];
	static int    n;
	static float  x;
	static float  y;
	static float  w;
	static float  h;
	static float  alpha;
	static int    lastTime;
	vec4_t        bg;
	vec4_t        border;
	vec4_t        fg;
	float         widest;
	float         step;
	qboolean      visible = qfalse;
	int           dt;
	int           i;

	/* same text as last frame: keep counting; else restart the delay */
	if (uik_TipMuted() || uik_tipCandidate != uik_tipCurrent || uik_tipCandName != uik_tipName)
	{
		uik_tipCurrent = uik_tipCandidate;
		uik_tipName = uik_tipCandName;
		uik_tipSince = uis.realtime;
	}
	uik_tipCandidate = NULL;
	uik_tipCandName = NULL;

	dt = uis.realtime - lastTime;
	lastTime = uis.realtime;
	if (dt < 0 || dt > 100)
	{
		dt = 0;   /* first frame or the menu was closed: start hidden */
		alpha = 0.0f;
	}

	if (uik_tipCurrent && uis.realtime - uik_tipSince >= UIK_TIP_DELAY_MS)
	{
		int nn;

		if (uik_tipName)
		{
			Com_sprintf(full, sizeof(full), "^3%s^7\n%s", uik_tipName, uik_tipCurrent);
		}
		nn = uik_TipWrap(uik_tipName ? full : uik_tipCurrent, lines, UIK_TIP_MAX_LINES, UIK_TIP_MAX_W, &widest);
		if (nn)
		{
			visible = qtrue;
			n = nn;
			w = widest + UIK_TIP_PAD * 2.0f;
			h = n * UIK_TIP_LINE_H + UIK_TIP_PAD * 2.0f - 2.0f;
			x = uik.mx + 14.0f;
			y = uik.my + 18.0f;
			if (x + w > uis.screenXmax - 4.0f)
			{
				x = uis.screenXmax - 4.0f - w;
			}
			if (y + h > 476.0f)
			{
				y = uik.my - 8.0f - h;
			}
			if (y < 4.0f)
			{
				y = 4.0f;
			}
		}
	}

	step = (float)dt / UIK_TIP_FADE_MS;
	alpha += visible ? step : -step;
	if (alpha > 1.0f)
	{
		alpha = 1.0f;
	}
	if (alpha <= 0.0f || !n)
	{
		alpha = 0.0f;
		return;
	}

	Vector4Set(bg, 0.04f, 0.04f, 0.05f, 0.95f * alpha);
	Vector4Copy(uik_theme.panelBorder, border);
	border[3] *= alpha;
	Vector4Set(fg, 1.0f, 1.0f, 1.0f, alpha);

	UIK_RoundRect(UIK_RR_LIST, x, y, w, h, bg, border);
	for (i = 0; i < n; i++)
	{
		UIK_Text(x + UIK_TIP_PAD, y + UIK_TIP_PAD + i * UIK_TIP_LINE_H + 4.0f, lines[i], UIK_TEXT_SMALL,
		         fg, UIK_VCENTER);
	}
}

/* --------------------------------------------------------------------- */
/* keyboard navigation                                                   */
/* --------------------------------------------------------------------- */

#define UIK_NAV_MAX      512
#define UIK_NAV_ZONES    32
#define UIK_NAV_ZONEMEM  16

/* item flags */
#define UIK_NAVF_HORIZ   0x01   /* side by side (chips): Left/Right move between them */
#define UIK_NAVF_TEXT    0x02   /* text field: a Tab stop of its own, Tab starts editing */
#define UIK_NAVF_KEYS    0x04   /* takes the arrows itself (table): a Tab stop of its own */
#define UIK_NAVF_VIS     0x08   /* fully inside its scroll panel */
#define UIK_NAVF_ARROWS  0x10   /* takes all four arrows (2D control): a Tab stop of its own */
#define UIK_NAVF_SEL     0x20   /* selected one of its zone: Tab comes into the zone on it */
#define UIK_NAVF_OWN     (UIK_NAVF_TEXT | UIK_NAVF_KEYS | UIK_NAVF_ARROWS)   /* zones of one item */

/*
Zones work like the controls of a Windows dialog: Tab / Shift+Tab move the
focus from zone to zone, the arrows move it inside the zone only. Every
scroll panel is a zone (what follows it is the next one), screens add their
own with UIK_NavZone. Text fields and tables are zones of one item.
*/
typedef struct
{
	uikId_t ids[UIK_NAV_MAX];
	uikId_t zone[UIK_NAV_MAX];
	byte    flags[UIK_NAV_MAX];
	float   rect[UIK_NAV_MAX][4];   /* x y w h on screen, for the arrows */
	int     count;
} uikNavList_t;

static uikId_t      uik_navValueId;  /* focused item reads Left/Right (UIK_NavDelta) */

/*
A modal (color picker) drawn over the screen calls UIK_NavModalBegin before
its items: while it is open only they take part in the navigation, and when
it closes the focus goes back to the item that opened it.
*/
static int          uik_navModalStart = -1;  /* this frame: first item of the modal */
static qboolean     uik_navModalOpen;        /* a modal was drawn last frame */
static uikId_t      uik_navModalOpener;

static uikNavList_t uik_navCur;      /* registered this frame */
static uikNavList_t uik_navPrev;     /* last frame: order for Up/Down */
static uikId_t      uik_navId;       /* item with the keyboard focus */
static qboolean     uik_navMoved;    /* moved this frame: scroll it into view */
static int          uik_navKeyDelta; /* Left/Right this frame */
static qboolean     uik_navEnter;
static uikPanel_t*  uik_navPanel;    /* panel being drawn, for scrolling */
static uikId_t      uik_navZone;     /* zone of the items registered now */
/* last focused item of each zone: Tab comes back to it */
static uikId_t      uik_navMemZone[UIK_NAV_ZONEMEM];
static uikId_t      uik_navMemItem[UIK_NAV_ZONEMEM];
static int          uik_navMemNext;

static void uik_NavReset(void)
{
	uik_navCur.count = 0;
	uik_navPrev.count = 0;
	uik_navId = 0;
	uik_navMoved = qfalse;
	uik_navPanel = NULL;
	uik_navZone = 0;
	memset(uik_navMemZone, 0, sizeof(uik_navMemZone));
	memset(uik_navMemItem, 0, sizeof(uik_navMemItem));
	uik_navMemNext = 0;
}

static int uik_NavIndexOf(uikId_t id)
{
	int i;

	if (!id)
	{
		return -1;
	}
	for (i = 0; i < uik_navPrev.count; i++)
	{
		if (uik_navPrev.ids[i] == id)
		{
			return i;
		}
	}
	return -1;
}

static void uik_NavRemember(int index)
{
	uikId_t zone;
	int     i;

	if (index < 0)
	{
		return;
	}
	zone = uik_navPrev.zone[index];
	for (i = 0; i < UIK_NAV_ZONEMEM; i++)
	{
		if (uik_navMemZone[i] == zone)
		{
			uik_navMemItem[i] = uik_navPrev.ids[index];
			return;
		}
	}
	uik_navMemZone[uik_navMemNext] = zone;
	uik_navMemItem[uik_navMemNext] = uik_navPrev.ids[index];
	uik_navMemNext = (uik_navMemNext + 1) % UIK_NAV_ZONEMEM;
}

/* item to focus when coming into a zone: its selected one (UIK_NavSelected), else the one
   focused there before, else the first in view */
static int uik_NavZoneEntry(uikId_t zone)
{
	int i;
	int first = -1;

	for (i = 0; i < uik_navPrev.count; i++)
	{
		if (uik_navPrev.zone[i] == zone && (uik_navPrev.flags[i] & UIK_NAVF_SEL))
		{
			return i;
		}
	}
	for (i = 0; i < UIK_NAV_ZONEMEM; i++)
	{
		if (uik_navMemZone[i] == zone && uik_navMemItem[i])
		{
			int k = uik_NavIndexOf(uik_navMemItem[i]);

			if (k >= 0 && uik_navPrev.zone[k] == zone && (uik_navPrev.flags[k] & UIK_NAVF_VIS))
			{
				return k;
			}
			break;
		}
	}
	for (i = 0; i < uik_navPrev.count; i++)
	{
		if (uik_navPrev.zone[i] != zone)
		{
			continue;
		}
		if (uik_navPrev.flags[i] & UIK_NAVF_VIS)
		{
			return i;
		}
		if (first < 0)
		{
			first = i;
		}
	}
	return first;
}

/* Tab / Shift+Tab: the next / previous zone in draw order (wraps) */
static int uik_NavNextZone(int index, int dir)
{
	uikId_t zones[UIK_NAV_ZONES];
	int     numZones = 0;
	int     pos = -1;
	int     i;
	int     k;

	for (i = 0; i < uik_navPrev.count; i++)
	{
		for (k = 0; k < numZones; k++)
		{
			if (zones[k] == uik_navPrev.zone[i])
			{
				break;
			}
		}
		if (k == numZones)
		{
			if (numZones == UIK_NAV_ZONES)
			{
				continue;
			}
			zones[numZones++] = uik_navPrev.zone[i];
		}
		if (i == index)
		{
			pos = k;
		}
	}
	if (!numZones)
	{
		return -1;
	}
	if (pos < 0)
	{
		pos = (dir > 0) ? 0 : numZones - 1;
	}
	else
	{
		pos = (pos + dir + numZones) % numZones;
	}
	return uik_NavZoneEntry(zones[pos]);
}

/* arrows without a focused item: a table first, else the first row in view */
static int uik_NavFirstItem(void)
{
	int i;
	int first = -1;

	for (i = 0; i < uik_navPrev.count; i++)
	{
		if (uik_navPrev.flags[i] & (UIK_NAVF_KEYS | UIK_NAVF_ARROWS))
		{
			return i;
		}
	}
	for (i = 0; i < uik_navPrev.count; i++)
	{
		if (uik_navPrev.flags[i] & UIK_NAVF_TEXT)
		{
			continue;
		}
		if (uik_navPrev.flags[i] & UIK_NAVF_VIS)
		{
			return i;
		}
		if (first < 0)
		{
			first = i;
		}
	}
	return first;
}

/*
Nearest item from item 'from' in direction (dx, dy): it must lie past the
middle of the current one that way; the distance along the move counts,
the side offset counts three times (stay in the column / on the line).
sameZone: in the zone of 'from' only, else in the other zones and in view.
Text fields are reached by Tab only (they would take the arrows).
*/
static int uik_NavStep(int from, int dx, int dy, qboolean otherZones)
{
	const float* c = uik_navPrev.rect[from];
	float cx = c[0] + c[2] * 0.5f;
	float cy = c[1] + c[3] * 0.5f;
	float bestScore = 1e9f;
	int   best = -1;
	int   i;

	for (i = 0; i < uik_navPrev.count; i++)
	{
		const float* r = uik_navPrev.rect[i];
		float along;
		float side;
		float score;

		if (i == from || (uik_navPrev.flags[i] & UIK_NAVF_TEXT))
		{
			continue;
		}
		if (otherZones)
		{
			if (uik_navPrev.zone[i] == uik_navPrev.zone[from] || !(uik_navPrev.flags[i] & UIK_NAVF_VIS))
			{
				continue;
			}
		}
		else if (uik_navPrev.zone[i] != uik_navPrev.zone[from])
		{
			continue;
		}

		if (dy)
		{
			if (dy > 0 ? (r[1] < cy) : (r[1] + r[3] > cy))
			{
				continue;
			}
			along = dy > 0 ? r[1] - (c[1] + c[3]) : c[1] - (r[1] + r[3]);
			side = (r[0] > c[0] + c[2]) ? r[0] - (c[0] + c[2]) : (c[0] > r[0] + r[2]) ? c[0] - (r[0] + r[2]) : 0.0f;
			score = (along > 0.0f ? along : 0.0f) + side * 3.0f;
			/* tie (several on the next line): the one nearest to our middle */
			score += 0.01f * (r[0] + r[2] * 0.5f > cx ? r[0] + r[2] * 0.5f - cx : cx - r[0] - r[2] * 0.5f);
		}
		else
		{
			if (dx > 0 ? (r[0] < cx) : (r[0] + r[2] > cx))
			{
				continue;
			}
			along = dx > 0 ? r[0] - (c[0] + c[2]) : c[0] - (r[0] + r[2]);
			side = (r[1] > c[1] + c[3]) ? r[1] - (c[1] + c[3]) : (c[1] > r[1] + r[3]) ? c[1] - (r[1] + r[3]) : 0.0f;
			score = (along > 0.0f ? along : 0.0f) + side * 3.0f;
			score += 0.01f * (r[1] + r[3] * 0.5f > cy ? r[1] + r[3] * 0.5f - cy : cy - r[1] - r[3] * 0.5f);
		}
		if (score < bestScore)
		{
			bestScore = score;
			best = i;
		}
	}
	return best;
}

/* Home / End: the first / last item of the zone */
static int uik_NavZoneEnd(int from, int dir)
{
	int i;
	int found = -1;

	for (i = 0; i < uik_navPrev.count; i++)
	{
		if (uik_navPrev.zone[i] == uik_navPrev.zone[from] && !(uik_navPrev.flags[i] & UIK_NAVF_TEXT))
		{
			found = i;
			if (dir < 0)
			{
				break;
			}
		}
	}
	return found;
}

static void uik_NavFocusIndex(int index)
{
	if (index < 0 || uik_navPrev.ids[index] == uik_navId)
	{
		return;
	}
	uik_navId = uik_navPrev.ids[index];
	uik_navMoved = qtrue;
	uik_NavRemember(index);
	if (uik_navPrev.flags[index] & UIK_NAVF_TEXT)
	{
		uik.focus = uik_navId;   /* a text field reached by Tab starts editing */
	}
	trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
}

/* called from UIK_BeginFrame: input of the frame is known, list of last frame too */
static void uik_NavBeginFrame(void)
{
	int      tab = 0;
	int      index;
	int      dx = 0;
	int      dy = 0;
	int      steps = 1;
	int      home = 0;
	qboolean keys;
	qboolean value;
	qboolean usable;

	uik_navPrev = uik_navCur;
	if (uik_navModalStart >= 0)
	{
		/* a modal is open: only its items */
		int n = uik_navPrev.count - uik_navModalStart;
		int k;

		for (k = 0; k < n; k++)
		{
			int from = uik_navModalStart + k;

			uik_navPrev.ids[k] = uik_navPrev.ids[from];
			uik_navPrev.zone[k] = uik_navPrev.zone[from];
			uik_navPrev.flags[k] = uik_navPrev.flags[from];
			uik_navPrev.rect[k][0] = uik_navPrev.rect[from][0];
			uik_navPrev.rect[k][1] = uik_navPrev.rect[from][1];
			uik_navPrev.rect[k][2] = uik_navPrev.rect[from][2];
			uik_navPrev.rect[k][3] = uik_navPrev.rect[from][3];
		}
		uik_navPrev.count = n;
		uik_navModalOpen = qtrue;
	}
	else if (uik_navModalOpen)
	{
		/* closed: back to the item that opened it */
		uik_navModalOpen = qfalse;
		uik_navId = uik_navModalOpener;
		uik_navModalOpener = 0;
	}
	uik_navModalStart = -1;
	uik_navCur.count = 0;
	uik_navMoved = qfalse;
	uik_navKeyDelta = 0;
	uik_navEnter = qfalse;
	uik_navPanel = NULL;
	uik_navZone = 0;

	/* a mouse click ends keyboard navigation */
	if (uik.mousePressed[0] || uik.mousePressed[1])
	{
		uik_navId = 0;
	}

	if (UIK_KeyPressed(K_TAB))
	{
		tab = trap_Key_IsDown(K_SHIFT) ? -1 : 1;
	}

	/* Tab leaves a text field (one that is a Tab stop) for the next zone */
	if (tab && uik.focus && !UIK_DropdownActive())
	{
		index = uik_NavIndexOf(uik.focus);
		if (index >= 0 && (uik_navPrev.flags[index] & UIK_NAVF_TEXT))
		{
			uik_navId = uik.focus;
			uik.focus = 0;
		}
	}

	/* text editing and modals keep the keys */
	/* the color picker takes part through UIK_NavModalBegin; the confirm box has its own keys */
	usable = (uik.focus == 0 && !UIK_ConfirmActive() && !UIK_DropdownActive() && uik_navPrev.count > 0 &&
	          (!UIK_ColorPickerActive() || uik_navModalOpen)) ? qtrue : qfalse;
	if (!usable)
	{
		return;
	}

	index = uik_NavIndexOf(uik_navId);

	if (tab)
	{
		int next = uik_NavNextZone(index, tab);

		/* one zone only: Tab walks its items (wraps), as Down / Up did */
		if (index >= 0 && next >= 0 && uik_navPrev.zone[next] == uik_navPrev.zone[index])
		{
			next = index;
			do
			{
				next = (next + tab + uik_navPrev.count) % uik_navPrev.count;
			}
			while (next != index && uik_navPrev.zone[next] != uik_navPrev.zone[index]);
		}
		uik_NavFocusIndex(next);
		return;
	}

	/*
	Arrows move to the nearest item on the screen in their direction: first in
	the zone of the focused item, else (single steps only) in another zone.
	Left/Right change the value of a control that has one (switch, slider,
	combo, stepper: the ones that read UIK_NavDelta) instead.
	A table keeps Up/Down/PgUp/PgDn/Home/End while focused.
	*/
	keys = (index >= 0 && (uik_navPrev.flags[index] & (UIK_NAVF_KEYS | UIK_NAVF_ARROWS))) ? qtrue : qfalse;
	value = (index >= 0 && uik_navValueId == uik_navId) ? qtrue : qfalse;
	if (index >= 0 && (uik_navPrev.flags[index] & UIK_NAVF_ARROWS))
	{
		/* a 2D control (color square) reads all the arrows itself */
		if (UIK_KeyPressed(K_ENTER) || UIK_KeyPressed(K_KP_ENTER) || UIK_KeyPressed(K_SPACE))
		{
			uik_navEnter = qtrue;
		}
		return;
	}

	if (!keys)
	{
		if (UIK_KeyPressed(K_DOWNARROW) || UIK_KeyPressed(K_KP_DOWNARROW))
		{
			dy = 1;
		}
		if (UIK_KeyPressed(K_UPARROW) || UIK_KeyPressed(K_KP_UPARROW))
		{
			dy = -1;
		}
		if (dy && trap_Key_IsDown(K_CTRL))
		{
			steps = 5;   /* Ctrl + arrows: five items at a time */
		}
		if (UIK_KeyPressed(K_PGDN) || UIK_KeyPressed(K_KP_PGDN))
		{
			dy = 1;
			steps = 10;
		}
		if (UIK_KeyPressed(K_PGUP) || UIK_KeyPressed(K_KP_PGUP))
		{
			dy = -1;
			steps = 10;
		}
		if (UIK_KeyPressed(K_HOME) || UIK_KeyPressed(K_KP_HOME))
		{
			home = -1;
		}
		if (UIK_KeyPressed(K_END) || UIK_KeyPressed(K_KP_END))
		{
			home = 1;
		}
	}
	if (UIK_KeyPressed(K_LEFTARROW) || UIK_KeyPressed(K_KP_LEFTARROW))
	{
		dx = -1;
	}
	if (UIK_KeyPressed(K_RIGHTARROW) || UIK_KeyPressed(K_KP_RIGHTARROW))
	{
		dx = 1;
	}

	if (index < 0)
	{
		/* nothing focused (or the focused item is gone): start in view */
		if (dy || dx || home)
		{
			uik_NavFocusIndex(uik_NavFirstItem());
		}
		return;
	}

	if (home)
	{
		uik_NavFocusIndex(uik_NavZoneEnd(index, home));
	}
	else if (dy)
	{
		int to = uik_NavStep(index, 0, dy, qfalse);
		int k;

		if (to < 0 && steps == 1)
		{
			to = uik_NavStep(index, 0, dy, qtrue);
		}
		for (k = 1; k < steps && to >= 0; k++)
		{
			int further = uik_NavStep(to, 0, dy, qfalse);

			if (further < 0)
			{
				break;
			}
			to = further;
		}
		uik_NavFocusIndex(to);
	}
	else if (dx)
	{
		if (value)
		{
			uik_navKeyDelta = dx;
		}
		else
		{
			int to = uik_NavStep(index, dx, 0, qfalse);

			if (to < 0)
			{
				to = uik_NavStep(index, dx, 0, qtrue);
			}
			uik_NavFocusIndex(to);
		}
	}

	if (UIK_KeyPressed(K_ENTER) || UIK_KeyPressed(K_KP_ENTER) || UIK_KeyPressed(K_SPACE))
	{
		uik_navEnter = qtrue;
	}
}

void UIK_NavSetPanel(struct uikPanel_s* p)
{
	uik_navPanel = p;
}

void UIK_NavZone(const char* name)
{
	uik_navZone = UIK_Id(name);
}

void UIK_NavZoneId(uikId_t zone)
{
	uik_navZone = zone;
}

static qboolean uik_navGrabNext;

void UIK_NavFocusNext(void)
{
	uik_navGrabNext = qtrue;
}

static qboolean uik_NavRegister(uikId_t id, const uikRect_t* r, int flags);

qboolean UIK_NavItem(uikId_t id, const uikRect_t* r)
{
	return uik_NavRegister(id, r, 0);
}

qboolean UIK_NavItemH(uikId_t id, const uikRect_t* r)
{
	return uik_NavRegister(id, r, UIK_NAVF_HORIZ);
}

qboolean UIK_NavItemText(uikId_t id, const uikRect_t* r)
{
	return uik_NavRegister(id, r, UIK_NAVF_TEXT);
}

qboolean UIK_NavItemKeys(uikId_t id, const uikRect_t* r)
{
	return uik_NavRegister(id, r, UIK_NAVF_KEYS);
}

qboolean UIK_NavItemArrows(uikId_t id, const uikRect_t* r)
{
	return uik_NavRegister(id, r, UIK_NAVF_ARROWS);
}

/* the item id just registered is the selected one of its zone */
void UIK_NavSelected(uikId_t id)
{
	int i;

	for (i = uik_navCur.count - 1; i >= 0 && i >= uik_navCur.count - 4; i--)
	{
		if (uik_navCur.ids[i] == id)
		{
			uik_navCur.flags[i] |= UIK_NAVF_SEL;
			return;
		}
	}
}

/* keyboard focus to id (shown from the next frame on) */
void UIK_NavSetFocus(uikId_t id)
{
	uik_navId = id;
	uik_navMoved = qtrue;
	/* the key that brought it here (Enter on the opener) is not for it */
	uik_navEnter = qfalse;
	uik_navKeyDelta = 0;
}

void UIK_NavModalBegin(void)
{
	if (uik_navModalStart >= 0)
	{
		return;
	}
	if (!uik_navModalOpen)
	{
		uik_navModalOpener = uik_navId;   /* opened this frame: remember who by */
	}
	uik_navModalStart = uik_navCur.count;
}

static qboolean uik_NavRegister(uikId_t id, const uikRect_t* r, int flags)
{
	if (uik_navGrabNext && !(flags & UIK_NAVF_OWN))
	{
		uik_navId = id;
		uik_navGrabNext = qfalse;
	}
	if (!uik_navPanel ||
	        (r->y >= uik_navPanel->rect.y - 0.5f && r->y + r->h <= uik_navPanel->rect.y + uik_navPanel->rect.h + 0.5f))
	{
		flags |= UIK_NAVF_VIS;
	}
	if (uik_navCur.count < UIK_NAV_MAX)
	{
		uik_navCur.flags[uik_navCur.count] = (byte)flags;
		uik_navCur.rect[uik_navCur.count][0] = r->x;
		uik_navCur.rect[uik_navCur.count][1] = r->y;
		uik_navCur.rect[uik_navCur.count][2] = r->w;
		uik_navCur.rect[uik_navCur.count][3] = r->h;
		/* text fields and tables are zones of their own */
		uik_navCur.zone[uik_navCur.count] = (flags & UIK_NAVF_OWN) ? id : uik_navZone;
		uik_navCur.ids[uik_navCur.count++] = id;
	}
	if (id != uik_navId)
	{
		return qfalse;
	}

	/* keep the focused row inside its scroll panel */
	if (uik_navMoved && uik_navPanel)
	{
		uikPanel_t* p = uik_navPanel;

		if (r->y < p->rect.y)
		{
			p->target -= p->rect.y - r->y + 4.0f;
		}
		else if (r->y + r->h > p->rect.y + p->rect.h)
		{
			p->target += r->y + r->h - (p->rect.y + p->rect.h) + 4.0f;
		}
		if (p->target < 0.0f)
		{
			p->target = 0.0f;
		}
	}
	return qtrue;
}

qboolean UIK_NavAvailable(void)
{
	return uik_navPrev.count > 0 ? qtrue : qfalse;
}

qboolean UIK_NavActive(void)
{
	return uik_navId ? qtrue : qfalse;
}

qboolean UIK_NavFocused(uikId_t id)
{
	return (uik_navId && id == uik_navId) ? qtrue : qfalse;
}

/* a widget that reads the arrows itself (table): only while it is focused or nothing is */
qboolean UIK_NavOwnsKeys(uikId_t id)
{
	if (uik_navModalOpen || uik_navModalStart >= 0)
	{
		return (uik_navId && id == uik_navId) ? qtrue : qfalse;   /* a modal is on top */
	}
	return (!uik_navId || id == uik_navId) ? qtrue : qfalse;
}

qboolean UIK_NavActivate(uikId_t id)
{
	return (uik_navEnter && id == uik_navId) ? qtrue : qfalse;
}

int UIK_NavDelta(uikId_t id)
{
	if (!uik_navId || id != uik_navId)
	{
		return 0;
	}
	uik_navValueId = id;   /* it has a value: Left/Right are for it, not for moving */
	return uik_navKeyDelta;
}

void UIK_NavClear(void)
{
	uik_navId = 0;
}

/* --------------------------------------------------------------------- */
/* key capture for key binding rows */

void UIK_BeginKeyCapture(uikId_t id)
{
	uik.captureId = id;
	uik.capturedKey = -1;
	uik.focus = 0;
}

void UIK_EndKeyCapture(void)
{
	uik.captureId = 0;
	uik.capturedKey = -1;
}

qboolean UIK_KeyCapturing(uikId_t id)
{
	return (uik.captureId && uik.captureId == id) ? qtrue : qfalse;
}

/* the captured key of row id, or -1 while still waiting */
int UIK_TakeCapturedKey(uikId_t id)
{
	int key;

	if (!UIK_KeyCapturing(id) || uik.capturedKey < 0)
	{
		return -1;
	}
	key = uik.capturedKey;
	uik.capturedKey = -1;
	return key;
}

static uikCvarHook_t uik_cvarHook;

void UIK_SetCvarHook(uikCvarHook_t hook)
{
	uik_cvarHook = hook;
}

/* --------------------------------------------------------------------- */
/* latched cvars: the value written, until the engine has it             */
/* --------------------------------------------------------------------- */

#define UIK_LATCHED_MAX 32

typedef struct
{
	char name[64];
	char value[MAX_CVAR_VALUE_STRING];
} uikLatched_t;

static uikLatchedHook_t uik_latchedHook;
static uikLatched_t     uik_latched[UIK_LATCHED_MAX];
static int              uik_latchedCount;

void UIK_SetLatchedHook(uikLatchedHook_t hook)
{
	uik_latchedHook = hook;
}

static int uik_LatchedFind(const char* name)
{
	int i;

	for (i = 0; i < uik_latchedCount; i++)
	{
		if (!Q_stricmp(uik_latched[i].name, name))
		{
			return i;
		}
	}
	return -1;
}

static void uik_LatchedDrop(int i)
{
	uik_latchedCount--;
	if (i < uik_latchedCount)
	{
		uik_latched[i] = uik_latched[uik_latchedCount];
	}
}

/* value NULL: reset to the default */
static void uik_LatchedNote(const char* name, const char* value)
{
	char        current[MAX_CVAR_VALUE_STRING];
	const char* def;
	int         i;

	if (!uik_latchedHook || !name || !name[0] || strlen(name) >= sizeof(uik_latched[0].name))
	{
		return;
	}
	def = uik_latchedHook(name);
	if (!def)
	{
		return;
	}
	if (!value)
	{
		value = def;
	}
	trap_Cvar_VariableStringBuffer(name, current, sizeof(current));
	i = uik_LatchedFind(name);
	if (!Q_stricmp(current, value))
	{
		if (i >= 0)
		{
			uik_LatchedDrop(i);
		}
		return;
	}
	if (i < 0)
	{
		if (uik_latchedCount == UIK_LATCHED_MAX)
		{
			return;
		}
		i = uik_latchedCount++;
		Q_strncpyz(uik_latched[i].name, name, sizeof(uik_latched[i].name));
	}
	Q_strncpyz(uik_latched[i].value, value, sizeof(uik_latched[i].value));
}

void UIK_CvarStringBuffer(const char* name, char* buffer, int bufsize)
{
	int i;

	trap_Cvar_VariableStringBuffer(name, buffer, bufsize);
	if (!uik_latchedCount || (i = uik_LatchedFind(name)) < 0)
	{
		return;
	}
	if (!Q_stricmp(buffer, uik_latched[i].value))
	{
		uik_LatchedDrop(i);   /* restarted: the engine has it */
		return;
	}
	Q_strncpyz(buffer, uik_latched[i].value, bufsize);
}

float UIK_CvarValue(const char* name)
{
	char value[MAX_CVAR_VALUE_STRING];

	if (!uik_latchedCount || uik_LatchedFind(name) < 0)
	{
		return trap_Cvar_VariableValue(name);
	}
	UIK_CvarStringBuffer(name, value, sizeof(value));
	return (float)atof(value);
}

void UIK_CvarSet(const char* name, const char* value)
{
	trap_Cvar_Set(name, value);
	uik_LatchedNote(name, value);
	if (uik_cvarHook && name && name[0])
	{
		uik_cvarHook(name, value);
	}
}

static uikBindHook_t uik_bindHook;

void UIK_SetBindHook(uikBindHook_t hook)
{
	uik_bindHook = hook;
}

void UIK_KeySetBinding(int key, const char* command)
{
	trap_Key_SetBinding(key, command);
	if (uik_bindHook)
	{
		uik_bindHook(key, command ? command : "");
	}
}

void UIK_CvarReset(const char* name)
{
	trap_Cvar_Reset(name);
	uik_LatchedNote(name, NULL);
	if (uik_cvarHook && name && name[0])
	{
		uik_cvarHook(name, NULL);
	}
}

void UIK_CvarSetValue(const char* name, float value)
{
	char  buf[64];
	char* end;

	trap_Cvar_SetValue(name, value);
	if (!name || !name[0])
	{
		return;
	}
	/* the string the engine makes of it (latched cvars still read the old one) */
	if (value == (float)(int)value)
	{
		Q_strncpyz(buf, va("%i", (int)value), sizeof(buf));
	}
	else
	{
		Q_strncpyz(buf, va("%f", value), sizeof(buf));
		end = buf + strlen(buf) - 1;
		while (end > buf && *end == '0')
		{
			*end-- = 0;
		}
		if (*end == '.')
		{
			*end = 0;
		}
	}
	uik_LatchedNote(name, buf);
	if (uik_cvarHook)
	{
		uik_cvarHook(name, buf);
	}
}
