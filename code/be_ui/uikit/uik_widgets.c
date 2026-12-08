/*
===========================================================================
uik_widgets.c - UIKit scroll panel and widgets
===========================================================================
*/

#include "uik_private.h"
#include "uikit.h"

#define UIK_SCROLLBAR_W     6.0f    /* space kept for the bar */
#define UIK_SCROLLBAR_ZONE  10.0f   /* mouse hit zone of the bar */
#define UIK_WHEEL_STEP      40.0f
#define UIK_SCROLL_MS       90.0f

static float uik_Abs(float v)
{
	return v < 0.0f ? -v : v;
}

static float uik_Clamp(float v, float lo, float hi)
{
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

static void uik_Sound(sfxHandle_t s)
{
	trap_S_StartLocalSound(s, CHAN_LOCAL_SOUND);
}

/* numeric compare when both look like numbers, else case-insensitive */
static qboolean uik_IsNumber(const char* s)
{
	if (!*s)
	{
		return qfalse;
	}
	if (*s == '-' || *s == '+')
	{
		s++;
	}
	if (!*s)
	{
		return qfalse;
	}
	while (*s)
	{
		if ((*s < '0' || *s > '9') && *s != '.')
		{
			return qfalse;
		}
		s++;
	}
	return qtrue;
}

static qboolean uik_ValueEquals(const char* a, const char* b)
{
	if (uik_IsNumber(a) && uik_IsNumber(b))
	{
		return uik_Abs((float)atof(a) - (float)atof(b)) < 0.0001f ? qtrue : qfalse;
	}
	return Q_stricmp(a, b) ? qfalse : qtrue;
}

/* --------------------------------------------------------------------- */
/* scroll panel                                                          */
/* --------------------------------------------------------------------- */

static float uik_PanelMaxScroll(const uikPanel_t* p)
{
	float m = p->contentH - p->rect.h;
	return m > 0.0f ? m : 0.0f;
}

void UIK_BeginPanel(uikPanel_t* p, const char* id, float x, float y, float w, float h)
{
	float k;

	p->id = UIK_Id(id);
	p->rect.x = x;
	p->rect.y = y;
	p->rect.w = w;
	p->rect.h = h;

	if (UIK_MouseX() >= x && UIK_MouseX() < x + w && UIK_MouseY() >= y && UIK_MouseY() < y + h)
	{
		/* Ctrl: a third of the view per notch / arrow press */
		float step = UIK_CtrlDown() && h / 3.0f > UIK_WHEEL_STEP ? h / 3.0f : UIK_WHEEL_STEP;

		p->target -= UIK_Wheel() * step;

		/* arrows scroll the hovered panel when nothing on the screen takes them */
		if (UIK_HasFocus(0) && !UIK_NavAvailable())
		{
			if (UIK_KeyPressed(K_DOWNARROW) || UIK_KeyPressed(K_KP_DOWNARROW)) p->target += step;
			if (UIK_KeyPressed(K_UPARROW) || UIK_KeyPressed(K_KP_UPARROW)) p->target -= step;
			if (UIK_KeyPressed(K_PGDN) || UIK_KeyPressed(K_KP_PGDN)) p->target += h - UIK_WHEEL_STEP;
			if (UIK_KeyPressed(K_PGUP) || UIK_KeyPressed(K_KP_PGUP)) p->target -= h - UIK_WHEEL_STEP;
			if (UIK_KeyPressed(K_HOME) || UIK_KeyPressed(K_KP_HOME)) p->target = 0.0f;
			if (UIK_KeyPressed(K_END) || UIK_KeyPressed(K_KP_END)) p->target = 1e9f;
		}
	}
	p->target = uik_Clamp(p->target, 0.0f, uik_PanelMaxScroll(p));

	k = (float)uis.frametime / UIK_SCROLL_MS;
	if (k <= 0.0f || k > 1.0f || p->dragging)
	{
		k = 1.0f;
	}
	p->scroll += (p->target - p->scroll) * k;
	if (uik_Abs(p->target - p->scroll) < 0.5f)
	{
		p->scroll = p->target;
	}

	p->cursorY = 0.0f;
	UIK_PushClip(x, y, w - UIK_SCROLLBAR_W - 2.0f, h);
	UIK_NavSetPanel(p);
	UIK_NavZoneId(p->id);
}

uikRect_t UIK_PanelRow(uikPanel_t* p, float h)
{
	uikRect_t r;

	r.x = p->rect.x;
	r.y = p->rect.y - p->scroll + p->cursorY;
	r.w = p->rect.w - UIK_SCROLLBAR_W - 4.0f;
	r.h = h;
	p->cursorY += h;
	return r;
}

qboolean UIK_PanelRowVisible(const uikPanel_t* p, const uikRect_t* r)
{
	/*
	While the keyboard moves the focus, rows up to half a view past the edges
	count too (drawn clipped): they register for the navigation, so Up/Down /
	PgUp/PgDn can step onto a row out of view and scroll it in.
	*/
	float margin = UIK_NavActive() ? p->rect.h * 0.5f : 0.0f;

	return (r->y + r->h > p->rect.y - margin && r->y < p->rect.y + p->rect.h + margin) ? qtrue : qfalse;
}

float UIK_PanelCursor(const uikPanel_t* p)
{
	return p->cursorY;
}

void UIK_PanelScrollTo(uikPanel_t* p, float contentY)
{
	p->target = uik_Clamp(contentY, 0.0f, uik_PanelMaxScroll(p));
}

/*
Modern scrollbar: a thin thumb at the right edge of the view, widening
when hovered or dragged; the track shows only while the mouse is over
the view. Drag the thumb, or click the track to jump a page.
Works on the caller's scroll state (panel or table).
*/
void UIK_Scrollbar(uikId_t id, const uikRect_t* view, float contentH,
                   float* scroll, float* target, qboolean* dragging, float* dragOffset)
{
	static vec4_t trackColor = { 1.0f, 1.0f, 1.0f, 0.06f };
	uikRect_t zone;
	uikRect_t thumb;
	float     maxScroll;
	float     a;
	float     w;
	float     thumbH;
	float     thumbY;
	qboolean  inView;
	qboolean  hot;
	vec4_t    c;

	maxScroll = contentH - view->h;
	if (maxScroll <= 0.0f)
	{
		*dragging = qfalse;
		return;
	}

	thumbH = view->h * view->h / contentH;
	if (thumbH < 20.0f)
	{
		thumbH = 20.0f;
	}
	thumbY = view->y + (view->h - thumbH) * (*scroll / maxScroll);

	/* hit zone is wider than the drawn bar */
	zone.x = view->x + view->w - UIK_SCROLLBAR_ZONE;
	zone.y = view->y;
	zone.w = UIK_SCROLLBAR_ZONE;
	zone.h = view->h;

	if (UIK_Press(id, &zone, 0))
	{
		if (UIK_MouseY() >= thumbY && UIK_MouseY() < thumbY + thumbH)
		{
			*dragging = qtrue;
			*dragOffset = UIK_MouseY() - thumbY;
		}
		else
		{
			/* page jump towards the click */
			if (UIK_MouseY() < thumbY)
			{
				*target -= view->h * 0.9f;
			}
			else
			{
				*target += view->h * 0.9f;
			}
			*target = uik_Clamp(*target, 0.0f, maxScroll);
		}
	}

	if (*dragging)
	{
		if (UIK_IsActive(id) && UIK_MouseDown(0))
		{
			float t = (UIK_MouseY() - *dragOffset - view->y) / (view->h - thumbH);
			*target = uik_Clamp(t, 0.0f, 1.0f) * maxScroll;
			*scroll = *target;
			thumbY = view->y + (view->h - thumbH) * (*scroll / maxScroll);
		}
		else
		{
			*dragging = qfalse;
		}
	}

	hot = UIK_IsHot(id) || *dragging;
	inView = (UIK_MouseX() >= view->x && UIK_MouseX() < view->x + view->w &&
	          UIK_MouseY() >= view->y && UIK_MouseY() < view->y + view->h) ? qtrue : qfalse;

	a = UIK_Anim(id + 7, hot);
	w = 3.0f + 3.0f * a;

	thumb.w = w;
	thumb.x = view->x + view->w - w - 1.0f;
	thumb.y = thumbY;
	thumb.h = thumbH;

	if (inView || hot)
	{
		UIK_RoundRect(UIK_RR_VPILL, view->x + view->w - w - 1.0f, view->y, w, view->h, trackColor, NULL);
	}

	Vector4Copy(UIK_HOT(hot, uik_theme.textDim), c);
	c[3] = hot ? 0.9f : (inView ? 0.55f : 0.3f);
	UIK_RoundRect(UIK_RR_VPILL, thumb.x, thumb.y, thumb.w, thumb.h, c, NULL);
}

void UIK_EndPanel(uikPanel_t* p)
{
	UIK_NavSetPanel(NULL);
	UIK_NavZoneId(p->id + 2);   /* what follows the panel is the next zone */
	UIK_PopClip();
	p->contentH = p->cursorY;
	UIK_Scrollbar(p->id + 1, &p->rect, p->contentH, &p->scroll, &p->target, &p->dragging, &p->dragOffset);
}

/* --------------------------------------------------------------------- */
/* buttons                                                               */
/* --------------------------------------------------------------------- */

qboolean UIK_Button(const char* label, const uikRect_t* r, uikTextSize_t size)
{
	uikId_t  id;
	qboolean clicked;
	qboolean hot;

	id = UIK_Id(label);
	clicked = UIK_Click(id, r);
	hot = UIK_NavItem(id, r) || UIK_IsHot(id) || UIK_IsActive(id);
	if (UIK_NavActivate(id))
	{
		clicked = qtrue;
	}

	/* theme color button; under the mouse / pressed the frame and text take the selection color */
	UIK_RoundRect(UIK_RR_BUTTON, r->x, r->y, r->w, r->h, UIK_FADE(hot, uik_theme.buttonBg, uik_theme.buttonHotBg),
	              UIK_HOT(hot, uik_theme.accent));
	UIK_Text(r->x + r->w * 0.5f, r->y + r->h * 0.5f, label, size,
	         UIK_HOT(hot, uik_theme.text), UIK_ALIGN_CENTER | UIK_VCENTER);

	if (clicked)
	{
		uik_Sound(menu_in_sound);
	}
	return clicked;
}

qboolean UIK_TextButton(const char* label, float x, float y, uikTextSize_t size, int flags, qboolean selected)
{
	uikRect_t r;
	uikId_t   id;
	qboolean  clicked;
	qboolean  hot;
	float     w;
	float     h;

	w = UIK_TextWidth(label, size);
	h = UIK_TextHeight(size);
	r.w = w + 8.0f;
	r.h = h + 4.0f;
	r.y = y - 2.0f;
	if (flags & UIK_ALIGN_CENTER)
	{
		r.x = x - w * 0.5f - 4.0f;
	}
	else if (flags & UIK_ALIGN_RIGHT)
	{
		r.x = x - w - 4.0f;
	}
	else
	{
		r.x = x - 4.0f;
	}

	id = UIK_Id(label);
	clicked = UIK_Click(id, &r);
	hot = UIK_NavItem(id, &r) || UIK_IsHot(id) || UIK_IsActive(id) || selected;
	if (UIK_NavActivate(id))
	{
		clicked = qtrue;
	}

	UIK_Text(x, y, label, size, UIK_HOT(hot, uik_theme.text), flags | UIK_SHADOW);

	if (clicked)
	{
		uik_Sound(menu_in_sound);
	}
	return clicked;
}

/* --------------------------------------------------------------------- */
/* text field (editing lives in uik_textedit.c)                          */
/* --------------------------------------------------------------------- */

qboolean UIK_TextField(const char* idStr, char* buf, int size, const uikRect_t* r, const char* placeholder)
{
	uikId_t id;
	int     result;

	id = UIK_Id(idStr);
	UIK_NavItemText(id, r);
	result = UIK_EditText(id, buf, size, r, placeholder);
	if (result & UIK_EDIT_ENTER)
	{
		UIK_SetFocus(0);
	}
	return (result & UIK_EDIT_CHANGED) ? qtrue : qfalse;
}

/* --------------------------------------------------------------------- */
/* property rows                                                         */
/* --------------------------------------------------------------------- */

static float uik_RowControlX(const uikRect_t* r)
{
	return r->x + r->w * UIK_LABEL_FRAC;
}

static void uik_RowLabel(const uikRect_t* r, const char* label, qboolean hot, int flags)
{
	if (hot)
	{
		UIK_RoundRect(UIK_RR_ROW, r->x, r->y, r->w, r->h, uik_theme.rowHover, NULL);
	}
	if (UIK_IsRowChanged())
	{
		/* changed from the default: a mark in the left padding */
		UIK_RoundRect(UIK_RR_BOX, r->x + 2.0f, r->y + r->h * 0.5f - 2.0f, 4.0f, 4.0f, uik_theme.changed, NULL);
	}
	UIK_Text(r->x + 8.0f, r->y + r->h * 0.5f, label, UIK_TEXT_NORMAL,
	         UIK_HOT(hot, uik_theme.text), UIK_VCENTER | UIK_MATCH);
	if (flags & UIK_CVF_LATCH)
	{
		UIK_Text(r->x + 10.0f + UIK_TextWidth(label, UIK_TEXT_NORMAL), r->y + r->h * 0.5f, "*",
		         UIK_TEXT_NORMAL, uik_theme.warning, UIK_VCENTER);
	}
}

/* < and > of a switch row: chevron pictures, centered on the row as the other marks
   (the text glyphs sit below the middle) */
static void uik_RowArrows(float leftX, const uikRect_t* r, qboolean hot)
{
	float cy = r->y + r->h * 0.5f;

	UIK_Icon(UIK_ICON_CHEVRON_LEFT, leftX + 2.0f, cy - 4.0f, 8.0f, 8.0f, UIK_HOT(hot, uik_theme.textDim));
	UIK_Icon(UIK_ICON_CHEVRON_RIGHT, r->x + r->w - 12.0f, cy - 4.0f, 8.0f, 8.0f, UIK_HOT(hot, uik_theme.textDim));
}

/* faint frame of small controls: they are seen on a dark background when off */
static void uik_FaintFrame(vec4_t out)
{
	Vector4Copy(uik_theme.text, out);
	out[3] *= 0.25f;
}

static void uik_DrawCheckBox(uikId_t id, float cx, float cy, qboolean checked, qboolean hot)
{
	vec4_t c;
	vec4_t frame;
	float  a = UIK_Anim(id, checked);

	uik_FaintFrame(frame);
	Vector4Copy(uik_theme.accent, c);
	c[3] *= a;
	UIK_RoundRect(UIK_RR_BOX, cx - 1.0f, cy - 6.0f, 12.0f, 12.0f, uik_theme.fieldBg, UIK_HOT(hot, frame));
	if (a > 0.0f)
	{
		/* solid accent box, dark check on it */
		UIK_RoundRect(UIK_RR_BOX, cx - 1.0f, cy - 6.0f, 12.0f, 12.0f, c, NULL);
		Vector4Set(c, 0.04f, 0.06f, 0.10f, a);
		UIK_Icon(UIK_ICON_CHECK, cx - 1.0f, cy - 6.0f, 12.0f, 12.0f, c);
	}
}

void UIK_CheckBoxMark(uikId_t id, float x, float cy, qboolean checked, qboolean hot)
{
	uik_DrawCheckBox(id, x, cy, checked, hot);
}

qboolean UIK_CvarCheckbox(const char* label, const char* cvar, const char* offValue, const char* onValue, int flags, const uikRect_t* r)
{
	char      value[MAX_CVAR_VALUE_STRING];
	uikId_t   id;
	qboolean  checked;
	qboolean  clicked;
	qboolean  hot;
	float     cx;
	float     cy;

	id = UIK_Id(cvar);
	trap_Cvar_VariableStringBuffer(cvar, value, sizeof(value));

	if (flags & UIK_CVF_SIGN)
	{
		checked = atof(value) < 0.0f ? qtrue : qfalse;
	}
	else
	{
		checked = uik_ValueEquals(value, offValue) ? qfalse : qtrue;
	}

	clicked = UIK_Click(id, r);
	hot = UIK_NavItem(id, r) || UIK_IsHot(id) || UIK_IsActive(id);
	if (UIK_NavActivate(id) || UIK_NavDelta(id))
	{
		clicked = qtrue;
	}

	if (clicked)
	{
		if (flags & UIK_CVF_SIGN)
		{
			float v = (float)atof(value);
			if (v == 0.0f)
			{
				v = 0.022f;
			}
			UIK_CvarSetValue(cvar, -v);
		}
		else
		{
			UIK_CvarSet(cvar, checked ? offValue : onValue);
		}
		checked = !checked;
		uik_Sound(menu_move_sound);
	}
	else if (UIK_Hover(id, r) && UIK_MousePressed(1))
	{
		/* right click: back to the default, as the other rows */
		UIK_CvarReset(cvar);
		trap_Cvar_VariableStringBuffer(cvar, value, sizeof(value));
		checked = (flags & UIK_CVF_SIGN) ? (atof(value) < 0.0f ? qtrue : qfalse) : (uik_ValueEquals(value, offValue) ? qfalse : qtrue);
		clicked = qtrue;
		uik_Sound(menu_move_sound);
	}

	uik_RowLabel(r, label, hot, flags);

	cx = uik_RowControlX(r);
	cy = r->y + r->h * 0.5f;
	uik_DrawCheckBox(id, cx, cy, checked, hot);
	UIK_Text(cx + 16.0f, cy, checked ? "On" : "Off", UIK_TEXT_NORMAL,
	         UIK_ValueColor(UIK_FADE(checked, uik_theme.textDim, uik_theme.value)), UIK_VCENTER);

	return clicked;
}

#define USL_KNOB_R 5.0f

/* the value box of one slider may be edited at a time */
static uikId_t uik_sliderEditId;
static char    uik_sliderEditBuf[32];

static void uik_SliderSet(const char* cvar, float v, int flags)
{
	if (flags & UIK_CVF_INT)
	{
		UIK_CvarSet(cvar, va("%i", (int)(v + (v < 0 ? -0.5f : 0.5f))));
	}
	else
	{
		UIK_CvarSetValue(cvar, v);
	}
}

static void uik_SliderTextContent(char* dest, int size, float value, int flags, float step) {
	if ((flags & UIK_CVF_INT) || step >= 0.999f)
	{
		Com_sprintf(dest, size, "%i", (int)(value + (value < 0 ? -0.5f : 0.5f)));
	}
	else if (step > 0.0f && step < 0.01f)
	{
		Com_sprintf(dest, size, "%.3f", value);
	}
	else
	{
		Com_sprintf(dest, size, "%.2f", value);
	}
}

/*
Slider row core: draws the row for value, handles mouse, keys and the value
box. Returns qtrue when the value changed (*out is the new one, already in
[min, max]); *reset is set on right click (caller restores the default).
*/
static qboolean uik_SliderRow(const char* label, uikId_t id, float value, float min, float max, float step, int flags,
                              const uikRect_t* r, float* out, qboolean* reset, const beuiSettingExtraTraits_t* traits)
{
	uikRect_t    track;
	uikRect_t    box;
	uikId_t      editId;
	qboolean     hot;
	qboolean     changed;
	float        frac;
	char         text[32];
	int          delta;
	float        valueMultiplier;
	float        unprettiedValue;
	const char*  alias;
	const char*  units;

	editId = id ^ 0x5bd1e995u;
	changed = qfalse;
	*reset = qfalse;
	*out = value;

	unprettiedValue = value;

	uik_SliderTextContent(text, sizeof(text), value, flags, step);

	// Build alias before units pretty-printing for convenient and expectable trait building
	alias = UIK_Traits_AliasFor(traits, text);
	units = UIK_Traits_UnitsFor(traits, value, &value, &valueMultiplier);

	valueMultiplier = 1.0 / valueMultiplier;

	text[0] = '\0';

	uik_SliderTextContent(
		text, sizeof(text), value,
		valueMultiplier < 1.0f ? flags & (~UIK_CVF_INT) : flags,
		step * valueMultiplier
	);

	if (alias) {
		Q_strncpyz(text, alias, sizeof(text));
	} else if (units) {
		Q_strcat(text, sizeof(text), units);
	}

	value = unprettiedValue;

	box.w = 48.0f;
	box.h = r->h - 2.0f;
	box.x = r->x + r->w - box.w - 2.0f;
	box.y = r->y + 1.0f;

	/* the left edge is the one of the checkboxes */
	track.x = uik_RowControlX(r) - 1.0f;
	track.w = box.x - 4.0f - track.x;
	track.y = r->y;
	track.h = r->h;

	UIK_Press(id, &track, 0);
	UIK_Hover(id, r);
	hot = UIK_NavItem(id, r) || UIK_IsHot(id) || UIK_IsActive(id);

	if (UIK_IsActive(id) && UIK_MouseDown(0) && track.w > 4.0f * USL_KNOB_R)
	{
		float v;

		frac = uik_Clamp((UIK_MouseX() - track.x - USL_KNOB_R) / (track.w - 2.0f * USL_KNOB_R), 0.0f, 1.0f);
		v = min + frac * (max - min);
		if (step > 0.0f)
		{
			v = min + (float)((int)((v - min) / step + 0.5f)) * step;
		}
		v = uik_Clamp(v, min, max);
		if (uik_Abs(v - value) > 0.00001f)
		{
			value = v;
			changed = qtrue;
		}
	}

	/* right click on the row: back to the default */
	if (UIK_MousePressed(1) && !UIK_IsActive(id) && UIK_Hover(id, r))
	{
		*reset = qtrue;
		if (uik_sliderEditId == editId)
		{
			UIK_SetFocus(0);
			uik_sliderEditId = 0;
		}
		uik_Sound(menu_move_sound);
	}

	/* keyboard: Left/Right one step, Enter edits the value box */
	delta = UIK_NavDelta(id);
	if (delta)
	{
		float st = step > 0.0f ? step : (max - min) / 100.0f;

		value = uik_Clamp(value + delta * st, min, max);
		changed = qtrue;
		uik_Sound(menu_move_sound);
	}
	if (UIK_NavActivate(id))
	{
		UIK_SetFocus(editId);
	}

	uik_RowLabel(r, label, hot, flags);

	frac = (max > min) ? uik_Clamp((value - min) / (max - min), 0.0f, 1.0f) : 0.0f;
	{
		/* the knob runs inside the track: flush with its ends at min and max */
		float knobX = track.x + USL_KNOB_R + (track.w - 2.0f * USL_KNOB_R) * frac;
		float cy = r->y + r->h * 0.5f;

		UIK_RoundRect(UIK_RR_PILL, track.x, cy - 2.0f, track.w, 4.0f, uik_theme.panelBorder, NULL);
		UIK_RoundRect(UIK_RR_PILL, track.x, cy - 2.0f, knobX - track.x, 4.0f, uik_theme.accent, NULL);
		UIK_RoundRect(UIK_RR_KNOB, knobX - USL_KNOB_R, cy - USL_KNOB_R, 2.0f * USL_KNOB_R, 2.0f * USL_KNOB_R,
		              UIK_HOT(hot, uik_theme.accent), NULL);
	}

	/* value box: click and type a value; it is clamped to the slider range */
	if (UIK_HasFocus(editId))
	{
		int res;

		if (uik_sliderEditId != editId)
		{
			uik_sliderEditId = editId;
			Q_strncpyz(uik_sliderEditBuf, text, sizeof(uik_sliderEditBuf));
		}
		res = UIK_EditText(editId, uik_sliderEditBuf, 16, &box, NULL);
		if (res & UIK_EDIT_ENTER)
		{
			if (uik_sliderEditBuf[0])
			{
				value = uik_Clamp(UIK_ParseAccordingToTraits(traits, uik_sliderEditBuf), min, max);
				changed = qtrue;
			}
			UIK_SetFocus(0);
			uik_sliderEditId = 0;
		}
	}
	else
	{
		if (uik_sliderEditId == editId)
		{
			uik_sliderEditId = 0;   /* left without Enter: keep the old value */
		}
		UIK_EditText(editId, text, sizeof(text), &box, NULL);
	}

	*out = value;
	return changed;
}

qboolean UIK_ValueSlider(const char* label, uikId_t id, float value, float min, float max, float step, int flags,
                         const uikRect_t* r, float* out, qboolean* reset)
{
	return uik_SliderRow(label, id, value, min, max, step, flags, r, out, reset, NULL);
}

qboolean UIK_CvarSlider(const char* label, const char* cvar, float min, float max, float step, int flags, const uikRect_t* r, const beuiSettingExtraTraits_t* traits)
{
	float    v;
	qboolean reset;

	qboolean changed;

	changed = uik_SliderRow(label, UIK_Id(cvar), trap_Cvar_VariableValue(cvar), min, max, step, flags, r, &v, &reset, traits);
	if (reset)
	{
		UIK_CvarReset(cvar);
		return qtrue;
	}
	if (changed)
	{
		uik_SliderSet(cvar, v, flags);
	}
	return changed;
}

/* "W H" cvar (one number = both): part 0 - W, 1 - H; writes "W H" */
static void uik_SizeGet(const char* cvar, float* wh, qboolean* empty)
{
	char        buf[MAX_CVAR_VALUE_STRING];
	const char* p;

	trap_Cvar_VariableStringBuffer(cvar, buf, sizeof(buf));
	p = buf;
	while (*p == ' ')
	{
		p++;
	}
	*empty = (*p == '\0') ? qtrue : qfalse;
	wh[0] = (float)atof(p);
	while (*p && *p != ' ')
	{
		p++;
	}
	while (*p == ' ')
	{
		p++;
	}
	wh[1] = *p ? (float)atof(p) : wh[0];
}

static const char* uik_SizeNum(float v)
{
	int i = (int)(v * 100.0f + (v < 0 ? -0.5f : 0.5f));

	if (i % 100 == 0)
	{
		return va("%i", i / 100);
	}
	return va("%g", (float)i / 100.0f);
}

qboolean UIK_CvarSizeSlider(const char* label, const char* cvar, int part, float min, float max, float step, int flags, const uikRect_t* r)
{
	float    wh[2];
	float    v;
	qboolean empty;
	qboolean reset;
	qboolean changed;
	char     num[2][16];

	part &= 1;
	uik_SizeGet(cvar, wh, &empty);
	changed = uik_SliderRow(empty ? va("%s (default)", label) : label, UIK_Id(cvar) ^ (0x9e3779b9u * (unsigned)(part + 1)),
	                        wh[part], min, max, step, flags, r, &v, &reset, NULL);
	if (reset)
	{
		UIK_CvarReset(cvar);
		return qtrue;
	}
	if (!changed)
	{
		return qfalse;
	}
	if (empty)
	{
		wh[part ^ 1] = v;   /* was "old behavior": start from a square size */
	}
	wh[part] = v;
	Q_strncpyz(num[0], uik_SizeNum(wh[0]), sizeof(num[0]));
	Q_strncpyz(num[1], uik_SizeNum(wh[1]), sizeof(num[1]));
	UIK_CvarSet(cvar, va("%s %s", num[0], num[1]));
	return qtrue;
}

/* --------------------------------------------------------------------- */
/* bitmask rows: the player's value while the row is off */

static int uik_FlagsSaved(const char* cvar)
{
	return (int)trap_Cvar_VariableValue(va("ui_bef_%s", cvar));
}

/* 0: nothing to keep */
static void uik_FlagsSetSaved(const char* cvar, int value)
{
	char name[MAX_CVAR_VALUE_STRING];

	Q_strncpyz(name, va("ui_bef_%s", cvar), sizeof(name));
	if (!value && !uik_FlagsSaved(cvar))
	{
		return;   /* do not create the cvar just to clear it */
	}
	trap_Cvar_Register(NULL, name, "", CVAR_ARCHIVE);
	UIK_CvarSet(name, value ? va("%i", value) : "");
}

/* --------------------------------------------------------------------- */
/* dropdown list of a switch / font row (opened by a click on the value) */

#define UDD_ROW_H     14.0f
#define UDD_MAX_ROWS  14
#define UDD_MAX_ITEMS 256
#define UDD_TYPE_MS   1000   /* letters typed within this time make one word */

static struct
{
	qboolean            open;
	qboolean            justOpened;
	char                cvar[MAX_CVAR_VALUE_STRING];
	qboolean            font;
	const char* const*  values;
	const char* const*  names;
	int                 count;
	const uikFlagSet_t* flagSet;    /* bitmask options: checkboxes, stays open */
	uikSample_t         sample;     /* play buttons on the items, NULL none */
	uikRect_t           anchor;     /* control part of the row */
	float               scroll;
	float               target;
	qboolean            dragging;
	float               dragOffset;
	qboolean            seen;       /* the row was drawn fully visible this frame */
	qboolean            picked;     /* an item was chosen: the row reports a change next frame */
	uikRect_t           list;       /* list rect of the last frame (wheel routing) */
	int                 kbIndex;    /* keyboard row, -1 = not used yet */
	qboolean            kbShow;     /* draw the keyboard row (until the mouse moves) */
	int                 kbMove;     /* rows to move, from the key handler */
	int                 kbJump;     /* -1 home, 1 end */
	qboolean            kbPick;
	qboolean            kbPlay;     /* Right: the sample of the keyboard row */
	char                type[32];   /* letters typed to find an item, as in a Windows list */
	int                 typeLen;
	int                 typeTime;   /* of the last letter */
	qboolean            typeNew;    /* letters came since the last frame */
	qboolean            typeSpace;  /* Space while typing: part of the name, or the pick */
	float               lastMx;
	float               lastMy;
	qboolean            shown;      /* drawn open last frame: a close starts the fold */
	int                 openTime;
	int                 closeTime;
} udd;

#define UDD_ANIM_MS 120

/* UIK_CvarComboSample: play buttons of the list opened by this row */
static uikSample_t uik_comboSample;

static void udd_Open(const char* cvar, qboolean font, const char* const* values, const char* const* names, int count,
                     const uikRect_t* anchor)
{
	memset(&udd, 0, sizeof(udd));
	udd.open = qtrue;
	udd.justOpened = qtrue;
	Q_strncpyz(udd.cvar, cvar, sizeof(udd.cvar));
	udd.font = font;
	udd.values = values;
	udd.names = names;
	udd.count = count;
	udd.sample = uik_comboSample;
	udd.anchor = *anchor;
	udd.seen = qtrue;
	udd.scroll = -1.0f;   /* first draw scrolls to the current item */
	udd.kbIndex = -1;
	udd.lastMx = UIK_MouseX();
	udd.lastMy = UIK_MouseY();
	udd.openTime = uis.realtime;
	uik_Sound(menu_in_sound);
}

static void udd_OpenFlags(const char* cvar, const uikFlagSet_t* set, const uikRect_t* anchor)
{
	udd_Open(cvar, qfalse, NULL, NULL, 0, anchor);
	udd.flagSet = set;
}

qboolean UIK_DropdownActive(void)
{
	return udd.open;
}

void UIK_DropdownReset(void)
{
	memset(&udd, 0, sizeof(udd));
}

qboolean UIK_DropdownKey(int key, qboolean down)
{
	if (!udd.open)
	{
		return qfalse;
	}
	if (!down)
	{
		return qtrue;
	}
	switch (key)
	{
	case K_ESCAPE:
		udd.open = qfalse;
		break;
	case K_UPARROW:
	case K_KP_UPARROW:
		udd.kbMove -= 1;
		break;
	case K_DOWNARROW:
	case K_KP_DOWNARROW:
	case K_TAB:
		udd.kbMove += 1;
		break;
	case K_PGUP:
	case K_KP_PGUP:
		udd.kbMove -= UDD_MAX_ROWS - 1;
		break;
	case K_PGDN:
	case K_KP_PGDN:
		udd.kbMove += UDD_MAX_ROWS - 1;
		break;
	case K_HOME:
	case K_KP_HOME:
		udd.kbJump = -1;
		break;
	case K_END:
	case K_KP_END:
		udd.kbJump = 1;
		break;
	case K_RIGHTARROW:
	case K_KP_RIGHTARROW:
		udd.kbPlay = udd.sample ? qtrue : qfalse;
		break;
	case K_ENTER:
	case K_KP_ENTER:
		udd.kbPick = qtrue;
		break;
	case K_SPACE:
		if (udd.typeLen && uis.realtime - udd.typeTime < UDD_TYPE_MS)
		{
			udd.typeSpace = qtrue;
		}
		else
		{
			udd.kbPick = qtrue;
		}
		break;
	case K_BACKSPACE:
		udd.typeLen = 0;
		break;
	default:
		/* key codes, not chars: the same on any keyboard layout */
		if (key > K_SPACE && key < 127 && key != '`' && key != '~' && !trap_Key_IsDown(K_CTRL) && !trap_Key_IsDown(K_ALT))
		{
			if (uis.realtime - udd.typeTime >= UDD_TYPE_MS)
			{
				udd.typeLen = 0;   /* too late to go on: a new search */
			}
			udd.typeTime = uis.realtime;
			if (udd.typeLen < (int)sizeof(udd.type) - 1)
			{
				udd.type[udd.typeLen++] = key;
				udd.typeNew = qtrue;
			}
		}
		break;
	}
	return qtrue;   /* modal while open */
}

static const char* udd_ItemName(int item)
{
	const char* name;

	if (udd.font)
	{
		return UI_GetFontName(item);
	}
	if (udd.flagSet)
	{
		return udd.flagSet->flags[item].name;
	}
	name = udd.names[item];
	return (name && name[0]) ? name : udd.values[item];
}

static int udd_Lower(int c)
{
	return (c >= 'A' && c <= 'Z') ? c + ('a' - 'A') : c;
}

/* the name starts with the first len typed letters (color codes skipped) */
static qboolean udd_Starts(const char* name, int len)
{
	int i;

	if (!name)
	{
		return qfalse;
	}
	for (i = 0; i < len; i++, name++)
	{
		while (Q_IsColorString(name))
		{
			name += 2;
		}
		if (!*name || udd_Lower(*name) != udd_Lower(udd.type[i]))
		{
			return qfalse;
		}
	}
	return qtrue;
}

/* row (of n) that starts with len typed letters, going round from row start; -1 none */
static int udd_Find(const int* items, int n, int start, int len)
{
	int i;

	for (i = 0; i < n; i++)
	{
		int k = (start + i) % n;

		if (udd_Starts(udd_ItemName(items[k]), len))
		{
			return k;
		}
	}
	return -1;
}

/*
Typed letters: "k" goes to the next item on k (again: to the one after it), "ke"
to keel. After UDD_TYPE_MS without a letter the search starts anew.
*/
static void udd_TypeFind(const int* items, int n)
{
	qboolean same = qtrue;
	int      k = -1;
	int      i;

	for (i = 1; i < udd.typeLen; i++)
	{
		if (udd_Lower(udd.type[i]) != udd_Lower(udd.type[0]))
		{
			same = qfalse;
		}
	}
	if (udd.typeLen > 1)
	{
		k = udd_Find(items, n, udd.kbIndex, udd.typeLen);
	}
	if (k < 0 && same)
	{
		k = udd_Find(items, n, udd.kbIndex + 1, 1);
	}
	if (k >= 0)
	{
		udd.kbMove = k - udd.kbIndex;
		udd.kbJump = 0;
		udd.kbShow = qtrue;
	}
}

static qboolean udd_MouseIn(const uikRect_t* r)
{
	float mx = UIK_MouseX();
	float my = UIK_MouseY();

	return (mx >= r->x && mx < r->x + r->w && my >= r->y && my < r->y + r->h) ? qtrue : qfalse;
}

/* the open list's row reports its control rect every frame (the list follows a scrolled row) */
static qboolean udd_Picked(const char* cvar)
{
	if (udd.picked && !udd.open && !Q_stricmp(cvar, udd.cvar))
	{
		udd.picked = qfalse;
		return qtrue;
	}
	return qfalse;
}

static void udd_Track(const char* cvar, const uikRect_t* area)
{
	if (!udd.open || Q_stricmp(cvar, udd.cvar))
	{
		return;
	}
	udd.anchor = *area;
	if (UIK_PointInClip(area->x + 1.0f, area->y + 1.0f) && UIK_PointInClip(area->x + 1.0f, area->y + area->h - 1.0f))
	{
		udd.seen = qtrue;
	}
}

qboolean UIK_DropdownMouseIn(void)
{
	return (udd.open && udd_MouseIn(&udd.list)) ? qtrue : qfalse;
}

/* control zones of a switch / font row: '<' 20 px, the value, '>' 20 px */
#define UDD_ARROW_W 20.0f

static void udd_ControlArea(const uikRect_t* r, uikRect_t* area)
{
	area->x = uik_RowControlX(r);
	area->y = r->y;
	area->w = r->x + r->w - area->x;
	area->h = r->h;
}

/* font number and its name (in the font itself) centered as one line between x0 and x1 */
static void udd_DrawFontItem(float x0, float x1, float cy, int index, const float* nameColor)
{
	const char* name = (index >= 0 && index < UI_GetFontCount()) ? UI_GetFontName(index) : NULL;
	char        num[16];
	float       numW;
	float       nameW;
	float       x;

	Com_sprintf(num, sizeof(num), "%d", index);
	numW = UIK_TextWidth(num, UIK_TEXT_NORMAL);
	nameW = UIK_TextWidth("?", UIK_TEXT_NORMAL);
	if (name)
	{
		UIK_SetFont(index);
		nameW = UIK_TextWidth(name, UIK_TEXT_MEDIUM);
		UIK_SetFont(-1);
	}
	x = (x0 + x1 - (numW + 8.0f + nameW)) * 0.5f;
	if (x < x0)
	{
		x = x0;
	}
	UIK_PushClip(x0, cy - 10.0f, x1 - x0, 20.0f);
	UIK_Text(x, cy, num, UIK_TEXT_NORMAL, uik_theme.textDim, UIK_VCENTER);
	x += numW + 8.0f;
	if (name)
	{
		UIK_SetFont(index);
		UIK_Text(x, cy, name, UIK_TEXT_MEDIUM, nameColor, UIK_VCENTER | UIK_SHADOW);
		UIK_SetFont(-1);
	}
	else
	{
		UIK_Text(x, cy, "?", UIK_TEXT_NORMAL, nameColor, UIK_VCENTER);
	}
	UIK_PopClip();
}

static void udd_Pick(int item)
{
	if (udd.flagSet)
	{
		int v = (int)trap_Cvar_VariableValue(udd.cvar);

		UIK_CvarSet(udd.cvar, va("%i", UIK_FlagsToggle(udd.flagSet, v, item)));
		uik_FlagsSetSaved(udd.cvar, 0);   /* a new choice replaces the value kept while off */
		uik_Sound(menu_move_sound);
		return;
	}
	if (udd.font)
	{
		UIK_CvarSetValue(udd.cvar, (float)item);
	}
	else
	{
		UIK_CvarSet(udd.cvar, udd.values[item]);
	}
	udd.open = qfalse;
	udd.picked = qtrue;
	uik_Sound(menu_move_sound);
}

void UIK_DropdownDraw(void)
{
	static vec4_t shade = { 0.0f, 0.0f, 0.0f, 0.92f };
	char        value[MAX_CVAR_VALUE_STRING];
	int         items[UDD_MAX_ITEMS];
	int         n;
	int         i;
	int         current;
	int         visible;
	float       below;
	float       above;
	float       maxScroll;
	uikRect_t   list;
	uikRect_t   row;
	qboolean    input;
	qboolean    closing;
	float       unfold;

	closing = qfalse;
	if (!udd.open)
	{
		/* closed: folds for a moment, drawn only, no input */
		if (udd.shown)
		{
			udd.shown = qfalse;
			udd.closeTime = uis.realtime;
		}
		if (!udd.closeTime || uis.realtime - udd.closeTime >= UDD_ANIM_MS)
		{
			return;
		}
		closing = qtrue;
		unfold = 1.0f - (float)(uis.realtime - udd.closeTime) / UDD_ANIM_MS;
	}
	else
	{
		if (!udd.seen)
		{
			udd.open = qfalse;   /* its row scrolled out of view: do not keep the screen locked */
			udd.shown = qfalse;
			udd.closeTime = 0;
			return;
		}
		udd.seen = qfalse;
		udd.shown = qtrue;
		UIK_SetInputBlocked(qfalse);
		unfold = (float)(uis.realtime - udd.openTime) / UDD_ANIM_MS;
	}
	if (unfold < 0.0f) unfold = 0.0f;
	if (unfold > 1.0f) unfold = 1.0f;
	unfold = 1.0f - (1.0f - unfold) * (1.0f - unfold);   /* ease out */
	trap_Cvar_VariableStringBuffer(udd.cvar, value, sizeof(value));

	/* items: indexes of values, or of loaded fonts */
	n = 0;
	current = -1;
	if (udd.font)
	{
		int count = UI_GetFontCount();
		int sel = atoi(value);

		for (i = 0; i < count && n < UDD_MAX_ITEMS; i++)
		{
			if (UI_GetFontName(i) && UI_FontLoaded(i))
			{
				if (i == sel)
				{
					current = n;
				}
				items[n++] = i;
			}
		}
	}
	else if (udd.flagSet)
	{
		for (i = 0; i < udd.flagSet->count && n < UDD_MAX_ITEMS; i++)
		{
			items[n++] = i;
		}
	}
	else
	{
		for (i = 0; i < udd.count && n < UDD_MAX_ITEMS; i++)
		{
			if (current < 0 && uik_ValueEquals(value, udd.values[i]))
			{
				current = n;
			}
			items[n++] = i;
		}
	}
	if (n == 0)
	{
		udd.open = qfalse;
		udd.shown = qfalse;
		udd.closeTime = 0;
		return;
	}

	/* below the row, or above when there is more room there */
	below = 476.0f - (udd.anchor.y + udd.anchor.h);
	above = udd.anchor.y - 4.0f;
	visible = n < UDD_MAX_ROWS ? n : UDD_MAX_ROWS;
	list.x = udd.anchor.x;
	list.w = udd.anchor.w;
	list.h = visible * UDD_ROW_H;
	if (list.h > below && above > below)
	{
		if (list.h > above)
		{
			list.h = (float)((int)(above / UDD_ROW_H)) * UDD_ROW_H;
		}
		list.y = udd.anchor.y - list.h;
	}
	else
	{
		if (list.h > below)
		{
			list.h = (float)((int)(below / UDD_ROW_H)) * UDD_ROW_H;
		}
		list.y = udd.anchor.y + udd.anchor.h;
	}
	if (list.h < UDD_ROW_H)
	{
		list.h = UDD_ROW_H;
	}

	maxScroll = n * UDD_ROW_H - list.h;
	if (maxScroll < 0.0f)
	{
		maxScroll = 0.0f;
	}
	if (udd.scroll < 0.0f)
	{
		udd.scroll = current > 0 ? current * UDD_ROW_H - (list.h - UDD_ROW_H) * 0.5f : 0.0f;
		udd.target = udd.scroll;
	}

	input = !udd.justOpened && !closing;
	udd.justOpened = qfalse;
	if (closing)
	{
		goto draw;
	}

	/* keyboard: the row starts on the current value; the mouse moving takes over */
	if (udd.kbIndex < 0 || udd.kbIndex >= n)
	{
		udd.kbIndex = current >= 0 ? current : 0;
	}
	if (UIK_MouseX() != udd.lastMx || UIK_MouseY() != udd.lastMy)
	{
		udd.kbShow = qfalse;
		udd.lastMx = UIK_MouseX();
		udd.lastMy = UIK_MouseY();
	}
	if (udd.typeNew)
	{
		udd.typeNew = qfalse;
		udd_TypeFind(items, n);
	}
	if (udd.typeSpace)
	{
		/* goes on with the name if there is such one, else it picks as usual */
		udd.typeSpace = qfalse;
		if (udd.typeLen < (int)sizeof(udd.type) - 1)
		{
			int k;

			udd.type[udd.typeLen] = ' ';
			k = udd_Find(items, n, udd.kbIndex + udd.kbMove, udd.typeLen + 1);
			if (k >= 0)
			{
				udd.typeLen++;
				udd.typeTime = uis.realtime;
				udd.kbMove = k - udd.kbIndex;
				udd.kbShow = qtrue;
			}
			else
			{
				udd.kbPick = qtrue;
				udd.typeLen = 0;
			}
		}
	}
	if (udd.kbMove || udd.kbJump)
	{
		int k = udd.kbIndex + udd.kbMove;

		if (udd.kbJump)
		{
			k = udd.kbJump < 0 ? 0 : n - 1;
		}
		if (k < 0) k = 0;
		if (k > n - 1) k = n - 1;
		if (k != udd.kbIndex)
		{
			uik_Sound(menu_move_sound);
		}
		udd.kbIndex = k;
		udd.kbShow = qtrue;
		udd.kbMove = 0;
		udd.kbJump = 0;
		/* keep it in view */
		if (k * UDD_ROW_H < udd.target)
		{
			udd.target = k * UDD_ROW_H;
		}
		else if ((k + 1) * UDD_ROW_H > udd.target + list.h)
		{
			udd.target = (k + 1) * UDD_ROW_H - list.h;
		}
	}
	if (udd.kbPlay)
	{
		udd.kbPlay = qfalse;
		udd.kbShow = qtrue;
		udd.sample(udd.cvar, udd.values[items[udd.kbIndex]], qtrue);
	}
	if (udd.kbPick)
	{
		udd.kbPick = qfalse;
		udd_Pick(items[udd.kbIndex]);
		if (!udd.open)
		{
			UIK_SetInputBlocked(qtrue);
			return;
		}
	}

	if (input && UIK_Wheel() && udd_MouseIn(&list))
	{
		udd.target -= UIK_Wheel() * 3.0f * UDD_ROW_H;
	}
	if (udd.target < 0.0f)
	{
		udd.target = 0.0f;
	}
	if (udd.target > maxScroll)
	{
		udd.target = maxScroll;
	}
	udd.scroll = udd.target;
	udd.list = list;

draw:
	UIK_PushId("dropdown");
	{
		/* unfolds from the row: down below it, up above it */
		float h = list.h * unfold;
		float y0 = list.y < udd.anchor.y ? list.y + list.h - h : list.y;

		if (h < 1.0f)
		{
			UIK_PopId();
			if (!closing)
			{
				UIK_SetInputBlocked(qtrue);
			}
			return;
		}
		UIK_RoundRect(UIK_RR_LIST, list.x - 1.0f, y0 - 1.0f, list.w + 2.0f, h + 2.0f, shade, uik_theme.panelBorder);
		UIK_PushClip(list.x, y0, list.w, h);
	}
	for (i = 0; i < n; i++)
	{
		qboolean over;

		row.x = list.x;
		row.y = list.y + i * UDD_ROW_H - udd.scroll;
		row.w = list.w - (maxScroll > 0.0f ? 6.0f : 0.0f);
		row.h = UDD_ROW_H;
		if (row.y + row.h <= list.y || row.y >= list.y + list.h)
		{
			continue;
		}
		over = (!udd.dragging && udd_MouseIn(&row) && udd_MouseIn(&list)) ? qtrue : qfalse;
		if (over && !udd.kbShow)
		{
			udd.kbIndex = i;
		}
		if (udd.kbShow)
		{
			over = (i == udd.kbIndex) ? qtrue : qfalse;
		}
		if (i == current)
		{
			UIK_RoundRect(UIK_RR_DDROW, row.x + 2.0f, row.y + 1.0f, row.w - 4.0f, row.h - 2.0f, uik_theme.selectBg, NULL);
		}
		if (over)
		{
			UIK_RoundRect(UIK_RR_DDROW, row.x + 2.0f, row.y + 1.0f, row.w - 4.0f, row.h - 2.0f, uik_theme.rowHover, NULL);
		}

		if (udd.font)
		{
			udd_DrawFontItem(list.x + UDD_ARROW_W, list.x + list.w - UDD_ARROW_W, row.y + row.h * 0.5f, items[i],
			                 UIK_HOT(over || i == current, uik_theme.text));
		}
		else if (udd.flagSet)
		{
			qboolean on = UIK_FlagsHas(udd.flagSet, (int)trap_Cvar_VariableValue(udd.cvar), items[i]);

			/* the boxes in a column under the box of the row (x - 1, 12 px), 1 px off the list frame */
			UIK_RoundRect(UIK_RR_BOX, row.x + 1.0f, row.y + 2.0f, 10.0f, 10.0f,
			              uik_theme.fieldBg, UIK_HOT(over, uik_theme.accent));
			if (on)
			{
				UIK_Icon(UIK_ICON_CHECK, row.x + 1.0f, row.y + 2.0f, 10.0f, 10.0f, uik_theme.text);
			}
			UIK_Text(row.x + 16.0f, row.y + row.h * 0.5f, udd.flagSet->flags[items[i]].name, UIK_TEXT_NORMAL,
			         UIK_HOT(over, on ? uik_theme.text : uik_theme.textDim), UIK_VCENTER);
		}
		else
		{
			const char* name = udd.names[items[i]];

			UIK_Text(list.x + list.w * 0.5f, row.y + row.h * 0.5f, name && name[0] ? name : udd.values[items[i]],
			         UIK_TEXT_NORMAL, UIK_HOT(over || i == current, uik_theme.text), UIK_ALIGN_CENTER | UIK_VCENTER);
			if (udd.sample && udd.sample(udd.cvar, udd.values[items[i]], qfalse))
			{
				uikRect_t play;
				qboolean  playHot;

				play = row;
				play.w = 24.0f;
				play.x = row.x + row.w - play.w;
				playHot = (!udd.dragging && udd_MouseIn(&play) && udd_MouseIn(&list)) ? qtrue : qfalse;
				UIK_Icon(UIK_ICON_PLAY, play.x + 7.0f, row.y + 2.0f, 10.0f, 10.0f, UIK_HOT(playHot, uik_theme.textDim));
				if (input && playHot && UIK_MousePressed(0))
				{
					/* heard, not chosen */
					udd.sample(udd.cvar, udd.values[items[i]], qtrue);
					input = qfalse;
				}
			}
		}

		if (input && udd_MouseIn(&row) && udd_MouseIn(&list) && !udd.dragging && UIK_MousePressed(0))
		{
			udd_Pick(items[i]);
			input = qfalse;
		}
	}
	UIK_PopClip();

	if (maxScroll > 0.0f && !closing && unfold >= 1.0f)
	{
		UIK_Scrollbar(UIK_Id("scroll"), &list, n * UDD_ROW_H, &udd.scroll, &udd.target, &udd.dragging, &udd.dragOffset);
	}
	UIK_PopId();
	if (closing)
	{
		return;
	}

	/* click outside closes */
	if (input && udd.open && !udd.dragging && (UIK_MousePressed(0) || UIK_MousePressed(1)) && !udd_MouseIn(&list))
	{
		udd.open = qfalse;
	}

	UIK_SetInputBlocked(qtrue);   /* the rest of the frame still sees the list as modal */
}

qboolean UIK_CvarCombo(const char* label, const char* cvar, const char* const* values, const char* const* names, int count, int flags, const uikRect_t* r)
{
	char      value[MAX_CVAR_VALUE_STRING];
	char      custom[64];
	uikRect_t area;
	uikId_t   id;
	qboolean  hot;
	qboolean  changed;
	const char* shown;
	int       index;
	int       i;
	float     cx;
	float     cy;

	id = UIK_Id(cvar);
	trap_Cvar_VariableStringBuffer(cvar, value, sizeof(value));

	index = -1;
	for (i = 0; i < count; i++)
	{
		if (uik_ValueEquals(value, values[i]))
		{
			index = i;
			break;
		}
	}

	/* an empty cvar works as 0 */
	for (i = 0; index < 0 && !value[0] && i < count; i++)
	{
		if (uik_ValueEquals("0", values[i]))
		{
			index = i;
		}
	}

	udd_ControlArea(r, &area);
	udd_Track(cvar, &area);

	changed = udd_Picked(cvar);   /* chosen from the list last frame */
	if (UIK_NavActivate(id) && count > 0)
	{
		udd_Open(cvar, qfalse, values, names, count, &area);   /* Enter / Space: the list, arrows pick in it */
	}
	else if (UIK_NavDelta(id) && count > 0)
	{
		int d = UIK_NavDelta(id);

		index = (d < 0) ? ((index <= 0) ? count - 1 : index - 1) : (index + 1) % count;
		UIK_CvarSet(cvar, values[index]);
		changed = qtrue;
		uik_Sound(menu_move_sound);
	}
	else if (UIK_Click(id, r) && count > 0)
	{
		/* '<' previous, '>' next, the value opens the list */
		if (UIK_MouseX() >= area.x && UIK_MouseX() < area.x + UDD_ARROW_W)
		{
			index = (index <= 0) ? count - 1 : index - 1;
		}
		else if (UIK_MouseX() >= area.x + area.w - UDD_ARROW_W)
		{
			index = (index + 1) % count;
		}
		else
		{
			udd_Open(cvar, qfalse, values, names, count, &area);
			index = -2;
		}
		if (index != -2)
		{
			UIK_CvarSet(cvar, values[index]);
			changed = qtrue;
			uik_Sound(menu_move_sound);
		}
		else
		{
			index = -1;
			for (i = 0; i < count; i++)
			{
				if (uik_ValueEquals(value, values[i]))
				{
					index = i;
					break;
				}
			}
		}
	}
	else if (UIK_Hover(id, r) && UIK_MousePressed(1) && count > 0)
	{
		/* right click: back to the default (arrows step both ways) */
		UIK_CvarReset(cvar);
		changed = qtrue;
		uik_Sound(menu_move_sound);
	}
	hot = UIK_NavItem(id, r) || UIK_IsHot(id) || UIK_IsActive(id);

	uik_RowLabel(r, label, hot, flags);

	if (index >= 0)
	{
		shown = names[index];
	}
	else
	{
		Com_sprintf(custom, sizeof(custom), "Custom (%s)", value);
		shown = custom;
	}

	cx = area.x;
	cy = r->y + r->h * 0.5f;
	uik_RowArrows(cx, r, hot);
	UIK_Text(area.x + area.w * 0.5f, cy, shown, UIK_TEXT_NORMAL, UIK_ValueColor(uik_theme.value), UIK_ALIGN_CENTER | UIK_VCENTER);

	return changed;
}

/* checkbox zone of a bitmask row, the rest of the row opens the list */
#define UFL_BOX_W 18.0f

static qboolean uik_FlagsRowOn(const uikFlagSet_t* set, int v)
{
	return (UIK_FlagsOn(set, v) || (set->forced && set->forced())) ? qtrue : qfalse;
}

qboolean UIK_CvarFlags(const char* label, const char* cvar, const uikFlagSet_t* set, int flags, const uikRect_t* r)
{
	char      text[256];
	uikRect_t area;
	uikRect_t list;
	uikRect_t box;
	uikId_t   id;
	uikId_t   boxId;
	qboolean  hot;
	qboolean  on;
	qboolean  toggle = qfalse;
	float     cy;
	int       v;
	int       i;

	id = UIK_Id(cvar);
	boxId = id ^ 0x2c1b3c6du;
	v = (int)trap_Cvar_VariableValue(cvar);
	on = uik_FlagsRowOn(set, v);

	/* the list opens under the whole control part, as the combos' (its boxes under the row's box) */
	udd_ControlArea(r, &list);
	area = list;
	box = area;
	box.x -= 4.0f;
	box.w = UFL_BOX_W;
	area.x += UFL_BOX_W - 4.0f;
	area.w -= UFL_BOX_W - 4.0f;
	udd_Track(cvar, &list);

	/* the box is checked first: a click on it does not open the list */
	if (UIK_Click(boxId, &box))
	{
		toggle = qtrue;
	}
	else if (UIK_NavActivate(id))
	{
		udd_OpenFlags(cvar, set, &list);   /* Enter / Space: the list, arrows walk in it */
	}
	else if (UIK_NavDelta(id))
	{
		toggle = qtrue;
	}
	else if (UIK_Click(id, r))
	{
		udd_OpenFlags(cvar, set, &list);
	}
	else if (UIK_Hover(id, r) && UIK_MousePressed(1))
	{
		UIK_CvarReset(cvar);
		uik_FlagsSetSaved(cvar, 0);
		v = (int)trap_Cvar_VariableValue(cvar);
		on = uik_FlagsRowOn(set, v);
		uik_Sound(menu_move_sound);
	}
	hot = UIK_NavItem(id, r) || UIK_IsHot(id) || UIK_IsActive(id) || UIK_IsHot(boxId) || UIK_IsActive(boxId);

	if (toggle)
	{
		if (on)
		{
			if (UIK_FlagsOn(set, v))
			{
				uik_FlagsSetSaved(cvar, v == set->onValue ? 0 : v);
			}
			v = 0;
		}
		else
		{
			v = UIK_FlagsTurnOn(set, v, uik_FlagsSaved(cvar));
			uik_FlagsSetSaved(cvar, 0);
		}
		UIK_CvarSet(cvar, va("%i", v));
		on = uik_FlagsRowOn(set, v);
		uik_Sound(menu_move_sound);
	}

	uik_RowLabel(r, label, hot, flags);
	cy = r->y + r->h * 0.5f;
	uik_DrawCheckBox(boxId, uik_RowControlX(r), cy, on, hot);

	text[0] = '\0';
	if (on)
	{
		for (i = 0; i < set->count; i++)
		{
			/* inverted: the unchecked ones, "All but ..." */
			if (UIK_FlagsHas(set, v, i) != set->inverted)
			{
				if (text[0])
				{
					Q_strcat(text, sizeof(text), ", ");
				}
				else if (set->inverted)
				{
					Q_strcat(text, sizeof(text), "All but ");
				}
				Q_strcat(text, sizeof(text), set->flags[i].name);
			}
		}
		if (set->inverted && !text[0])
		{
			Q_strncpyz(text, "All", sizeof(text));
		}
	}
	/* mark: the row opens a list */
	{
		qboolean open = (udd.open && !Q_stricmp(udd.cvar, cvar)) ? qtrue : qfalse;

		UIK_Icon(open ? UIK_ICON_CHEVRON_UP : UIK_ICON_CHEVRON_DOWN, r->x + r->w - 14.0f, cy - 4.0f, 8.0f, 8.0f,
		         UIK_HOT(hot || open, uik_theme.textDim));
	}
	UIK_PushClip(area.x, r->y, area.w - 20.0f, r->h);
	UIK_Text(area.x + 2.0f, cy, on ? (text[0] ? text : "On") : "Off", UIK_TEXT_NORMAL,
	         UIK_ValueColor(on ? uik_theme.value : uik_theme.textDim), UIK_VCENTER);
	UIK_PopClip();

	return toggle;
}

qboolean UIK_CvarComboSample(const char* label, const char* cvar, const char* const* values, const char* const* names,
                             int count, int flags, uikSample_t sample, const uikRect_t* r)
{
	qboolean changed;

	uik_comboSample = sample;
	changed = UIK_CvarCombo(label, cvar, values, names, count, flags, r);
	uik_comboSample = NULL;
	return changed;
}

/* one cvar text field may be edited at a time */
static uikId_t uik_cvarEditId;
static char    uik_cvarEditBuf[MAX_CVAR_VALUE_STRING];

qboolean UIK_CvarText(const char* label, const char* cvar, int maxLen, int flags, const uikRect_t* r)
{
	char      value[MAX_CVAR_VALUE_STRING];
	uikRect_t field;
	uikId_t   id;
	qboolean  hot;
	qboolean  changed;
	int       size;
	int       result;

	id = UIK_Id(cvar);
	trap_Cvar_VariableStringBuffer(cvar, value, sizeof(value));

	field.x = uik_RowControlX(r);
	field.y = r->y + 1.0f;
	field.w = r->x + r->w - field.x - 4.0f;
	field.h = r->h - 2.0f;

	size = maxLen + 1;
	if (size > (int)sizeof(uik_cvarEditBuf))
	{
		size = sizeof(uik_cvarEditBuf);
	}

	if (UIK_NavActivate(id))
	{
		UIK_SetFocus(id);
	}

	if (UIK_NavActivate(id))
	{
		UIK_SetFocus(id);
	}

	/* the editor works on a copy; the cvar is written on Enter */
	if (uik_cvarEditId != id)
	{
		if (UIK_HasFocus(id))
		{
			uik_cvarEditId = id;
			Q_strncpyz(uik_cvarEditBuf, value, size);
		}
	}
	else if (!UIK_HasFocus(id) && !UIK_IsActive(id))
	{
		/* focus lost without Enter (click elsewhere / ESC): discard */
		uik_cvarEditId = 0;
	}

	UIK_Hover(id, r);
	hot = UIK_NavItem(id, r) || UIK_IsHot(id) || UIK_HasFocus(id);
	uik_RowLabel(r, label, hot, flags);

	changed = qfalse;
	if (uik_cvarEditId == id)
	{
		result = UIK_EditText(id, uik_cvarEditBuf, size, &field, NULL);
		if (result & UIK_EDIT_ENTER)
		{
			if (strcmp(uik_cvarEditBuf, value))
			{
				UIK_CvarSet(cvar, uik_cvarEditBuf);
				changed = qtrue;
			}
			UIK_SetFocus(0);
			uik_cvarEditId = 0;
		}
	}
	else
	{
		/* not editing: show the cvar; a press focuses and starts editing */
		UIK_EditText(id, value, size, &field, NULL);
		if (UIK_HasFocus(id))
		{
			uik_cvarEditId = id;
			Q_strncpyz(uik_cvarEditBuf, value, size);
		}
	}

	return changed;
}

qboolean UIK_ActionRow(const char* label, const char* buttonText, const uikRect_t* r)
{
	uikRect_t b;
	uikId_t   rid;
	qboolean  clicked;
	qboolean  nav;

	rid = UIK_Id(label);
	nav = UIK_NavItem(rid, r);
	uik_RowLabel(r, label, nav, 0);

	b.x = uik_RowControlX(r);
	b.y = r->y + 1.0f;
	b.w = r->x + r->w - b.x - 4.0f;
	b.h = r->h - 2.0f;

	UIK_PushId(label);
	clicked = UIK_Button(buttonText, &b, UIK_TEXT_NORMAL);
	UIK_PopId();
	if (UIK_NavActivate(rid))
	{
		uik_Sound(menu_in_sound);
		clicked = qtrue;
	}
	return clicked;
}

qboolean UIK_ValueActionRow(const char* label, const char* valueText, const char* buttonText, const uikRect_t* r)
{
	uikRect_t b;
	uikId_t   rid;
	qboolean  clicked;
	qboolean  nav;

	rid = UIK_Id(label);
	nav = UIK_NavItem(rid, r);
	uik_RowLabel(r, label, nav, 0);

	b.w = 50.0f;
	b.h = r->h - 2.0f;
	b.x = r->x + r->w - b.w - 4.0f;
	b.y = r->y + 1.0f;

	if (valueText)
	{
		UIK_Text(uik_RowControlX(r), r->y + r->h * 0.5f, valueText, UIK_TEXT_NORMAL,
		         uik_theme.value, UIK_VCENTER);
	}

	UIK_PushId(label);
	clicked = UIK_Button(buttonText, &b, UIK_TEXT_NORMAL);
	UIK_PopId();
	if (UIK_NavActivate(rid))
	{
		uik_Sound(menu_in_sound);
		clicked = qtrue;
	}
	return clicked;
}

#define UCR_SWATCH_W    28.0f
#define UCR_TEXT_W      58.0f
#define UCR_GAP         8.0f
#define UCR_MIN_STRIP   40.0f
#define UCR_STEPS       48        /* steps of the hue: a drag writes the cvar only when the step changes */
/* as in hue.tga: black, white, then the hue circle */
#define UCR_GREY        (1.0f / 16.0f)
#define UCR_HUE0        (2.0f * UCR_GREY)
#define UCR_HUE_LEN     (1.0f - UCR_HUE0)
#define UCR_SHADER      "gfx/be_ui/hue"

static qhandle_t ucr_shader;

/* red is at both ends of the hue circle: the strip whose red was picked at the right end */
static uikId_t ucr_endId;
static char    ucr_endHex[7];

char UIK_NearestPaletteCode(const vec4_t color)
{
	const char* p;
	char        best = '7';
	float       bestD = 100.0f;

	for (p = UIK_CHAT_CODES; *p; p++)
	{
		char   s[2];
		vec4_t c;
		float  d;

		s[0] = *p;
		s[1] = '\0';
		if (!UI_ParseColorStr(s, c))
		{
			continue;
		}
		d = (c[0] - color[0]) * (c[0] - color[0]) + (c[1] - color[1]) * (c[1] - color[1]) +
		    (c[2] - color[2]) * (c[2] - color[2]);
		if (d < bestD)
		{
			bestD = d;
			best = *p;
		}
	}
	return best;
}

/* the value is a single palette code: that code, else 0 */
static char ucr_TextCode(const char* text)
{
	char c;

	if (!text || !text[0] || text[1])
	{
		return '\0';
	}
	c = text[0];
	if (c >= 'A' && c <= 'Z')
	{
		c += 'a' - 'A';
	}
	return strchr(UIK_CHAT_CODES, c) ? c : '\0';
}

/* place of a color on the strip, 0..1 */
static float ucr_PosOf(const float* color, const char* valueText, int flags)
{
	float h = 0.0f;
	float s = 0.0f;
	float v = 0.0f;

	if (flags & UIK_CLR_PALETTE)
	{
		char        code = ucr_TextCode(valueText) ? ucr_TextCode(valueText) : UIK_NearestPaletteCode(color);
		const char* p = strchr(UIK_CHAT_CODES, code);
		int         n = strlen(UIK_CHAT_CODES);

		return ((p ? (int)(p - UIK_CHAT_CODES) : 0) + 0.5f) / n;
	}
	UIK_RgbToHsv(color, &h, &s, &v);
	if (s <= 0.0f || v <= 0.0f)
	{
		return v < 0.5f ? UCR_GREY * 0.5f : UCR_GREY * 1.5f;
	}
	return UCR_HUE0 + h * UCR_HUE_LEN;
}

/* color at pos of the strip; old: keeps its saturation and brightness */
static void ucr_PickAt(uikId_t id, float pos, const float* old, int flags, uikColorPick_t* pick)
{
	int    step = 0;
	vec4_t c;
	float  h = 0.0f;
	float  s = 0.0f;
	float  v = 0.0f;

	pick->code = '\0';
	pick->hex[0] = '\0';
	if (flags & UIK_CLR_PALETTE)
	{
		int n = strlen(UIK_CHAT_CODES);
		int i = (int)(pos * n);

		pick->code = UIK_CHAT_CODES[i < 0 ? 0 : (i >= n ? n - 1 : i)];
		return;
	}
	if (pos < UCR_HUE0)
	{
		Vector4Set(c, 0.0f, 0.0f, 0.0f, 1.0f);
		if (pos >= UCR_GREY)
		{
			Vector4Set(c, 1.0f, 1.0f, 1.0f, 1.0f);
		}
	}
	else
	{
		if (old)
		{
			UIK_RgbToHsv(old, &h, &s, &v);
		}
		if (!old || s < 0.1f || v < 0.1f)
		{
			s = 1.0f;
			v = 1.0f;
		}
		h = (pos - UCR_HUE0) / UCR_HUE_LEN;
		/* steps 0 .. UCR_STEPS: the last one is the first red again */
		step = (int)(h * UCR_STEPS + 0.5f);
		UIK_HsvToRgb((float)(step % UCR_STEPS) / UCR_STEPS, s, v, c);
	}
	UIK_ColorToHex(c, pick->hex);

	if (step == UCR_STEPS)
	{
		ucr_endId = id;
		Q_strncpyz(ucr_endHex, pick->hex, sizeof(ucr_endHex));
	}
	else if (ucr_endId == id)
	{
		ucr_endId = 0;
	}
}

static void ucr_DrawStrip(const uikRect_t* s, float pos, qboolean has, int flags, qboolean hot)
{
	float x;

	if (flags & UIK_CLR_PALETTE)
	{
		int   n = strlen(UIK_CHAT_CODES);
		float w = s->w / n;
		int   i;

		for (i = 0; i < n; i++)
		{
			char   str[2];
			vec4_t c;

			str[0] = UIK_CHAT_CODES[i];
			str[1] = '\0';
			if (UI_ParseColorStr(str, c))
			{
				c[3] = 1.0f;
				UIK_FillRect(s->x + i * w, s->y, w + 0.25f, s->h, c);
			}
		}
	}
	else
	{
		if (!ucr_shader)
		{
			ucr_shader = trap_R_RegisterShaderNoMip(UCR_SHADER);
		}
		UIK_Image(ucr_shader, s->x, s->y, s->w, s->h, NULL);
	}
	/* the black part is seen on a dark background too */
	UIK_DrawFrame(s->x - 0.5f, s->y - 0.5f, s->w + 1.0f, s->h + 1.0f, 0.5f, uik_theme.panelBorder);
	if (has)
	{
		x = s->x + pos * s->w;
		UIK_FillRect(x - 1.5f, s->y - 2.0f, 3.0f, s->h + 4.0f, colorBlack);
		UIK_FillRect(x - 0.5f, s->y - 2.0f, 1.0f, s->h + 4.0f, hot ? uik_theme.highlight : colorWhite);
	}
}

int UIK_ColorRow(const char* label, const float* color, const char* valueText, int flags,
                 uikColorPick_t* pick, const uikRect_t* r)
{
	/* the strip keeps the saturation and brightness the drag started with */
	static vec4_t   dragColor;
	static qboolean dragHas;
	uikRect_t strip;
	uikRect_t press;
	uikId_t   id;
	uikId_t   stripId;
	qboolean  hot;
	qboolean  hasStrip;
	int       result = UIK_CLR_NONE;
	float     sx;
	float     sy;
	float     pos;

	id = UIK_Id(label);
	stripId = id ^ 0x71d8a3f5u;

	sx = uik_RowControlX(r);
	sy = r->y + 2.0f;
	strip.x = sx;
	strip.y = r->y + r->h * 0.5f - 3.0f;
	strip.w = r->x + r->w - sx - UCR_SWATCH_W - UCR_TEXT_W - 2.0f * UCR_GAP;
	strip.h = 6.0f;
	hasStrip = (pick && strip.w >= UCR_MIN_STRIP) ? qtrue : qfalse;
	pos = color ? ucr_PosOf(color, valueText, flags) : 0.0f;
	if (color && ucr_endId == stripId)
	{
		char hex[7];

		UIK_ColorToHex(color, hex);
		if (!Q_stricmp(hex, ucr_endHex))
		{
			pos = 1.0f;
		}
	}

	/* the strip is checked first: a click on it does not open the picker */
	if (hasStrip)
	{
		float p = -1.0f;
		int   d;

		press = strip;
		press.y = r->y;
		press.h = r->h;
		if (UIK_Press(stripId, &press, 0))
		{
			result = UIK_CLR_TOUCHED;
			dragHas = color ? qtrue : qfalse;
			if (color)
			{
				Vector4Copy(color, dragColor);
			}
		}
		if (UIK_IsActive(stripId) && UIK_MouseDown(0))
		{
			p = uik_Clamp((UIK_MouseX() - strip.x) / strip.w, 0.0f, 1.0f);
			ucr_PickAt(stripId, p, dragHas ? dragColor : NULL, flags, pick);
		}
		else if ((d = UIK_NavDelta(id)) != 0)
		{
			if (flags & UIK_CLR_PALETTE)
			{
				p = uik_Clamp(pos + (float)d / strlen(UIK_CHAT_CODES), 0.0f, 0.999f);
			}
			else if (!color || pos < UCR_HUE0)
			{
				/* black - white - the first hue */
				p = !color ? UCR_HUE0 + 0.001f
				    : (d < 0 ? UCR_GREY * 0.5f : (pos < UCR_GREY ? UCR_GREY * 1.5f : UCR_HUE0 + 0.001f));
			}
			else
			{
				p = pos + d * UCR_HUE_LEN / UCR_STEPS;
				if (p < UCR_HUE0 - 0.5f * UCR_HUE_LEN / UCR_STEPS)
				{
					p = UCR_GREY * 1.5f;
				}
				else if (p < UCR_HUE0)
				{
					p = UCR_HUE0;
				}
				p = uik_Clamp(p, 0.0f, 1.0f);
			}
			ucr_PickAt(stripId, p, color, flags, pick);
		}
		if (p >= 0.0f)
		{
			char old[7];

			/* same color as now: nothing to write */
			old[0] = '\0';
			if (color)
			{
				UIK_ColorToHex(color, old);
			}
			if (pick->code ? (ucr_TextCode(valueText) != pick->code) : (Q_stricmp(old, pick->hex) != 0))
			{
				result = UIK_CLR_PICKED;
			}
		}
	}

	if (UIK_Click(id, r))
	{
		result = UIK_CLR_OPEN;
	}
	else if (UIK_Hover(id, r) && UIK_MousePressed(1))
	{
		result = UIK_CLR_RESET;
	}
	if (UIK_NavActivate(id))
	{
		result = UIK_CLR_OPEN;
	}
	hot = UIK_NavItem(id, r) || UIK_IsHot(id) || UIK_IsActive(id) || UIK_IsActive(stripId);

	uik_RowLabel(r, label, hot, 0);

	if (hasStrip)
	{
		ucr_DrawStrip(&strip, pos, color ? qtrue : qfalse, flags, hot);
		sx = strip.x + strip.w + UCR_GAP;
	}
	if (color)
	{
		vec4_t c;
		Vector4Copy(color, c);
		c[3] = 1.0f;
		UIK_RoundRect(UIK_RR_FIELD, sx, sy, UCR_SWATCH_W, r->h - 4.0f, c, UIK_HOT(hot, uik_theme.panelBorder));
	}
	else
	{
		UIK_RoundRect(UIK_RR_FIELD, sx, sy, UCR_SWATCH_W, r->h - 4.0f, uik_theme.fieldBg, UIK_HOT(hot, uik_theme.panelBorder));
	}

	if (valueText)
	{
		UIK_PushClip(sx + UCR_SWATCH_W + UCR_GAP, r->y, r->x + r->w - sx - UCR_SWATCH_W - UCR_GAP, r->h);
		UIK_Text(sx + UCR_SWATCH_W + UCR_GAP, r->y + r->h * 0.5f, valueText, UIK_TEXT_NORMAL,
		         UIK_ValueColor(color ? uik_theme.value : uik_theme.textDim), UIK_VCENTER);
		UIK_PopClip();
	}

	if (result == UIK_CLR_OPEN || result == UIK_CLR_RESET)
	{
		uik_Sound(menu_move_sound);
	}
	return result;
}

/* --------------------------------------------------------------------- */
/* compact controls                                                      */
/* --------------------------------------------------------------------- */

qboolean UIK_CornerCheckbox(const char* label, qboolean on, float rightX, float y, float h)
{
	uikRect_t r;
	uikId_t   id;
	qboolean  hot;
	qboolean  clicked;
	float     lw = UIK_TextWidth(label, UIK_TEXT_NORMAL);

	r.w = lw + 24.0f;
	r.h = h;
	r.x = rightX - r.w;
	r.y = y;

	id = UIK_Id(label);
	clicked = UIK_ClickNav(id, &r);
	hot = UIK_IsHotNav(id);
	if (clicked)
	{
		on = !on;
		uik_Sound(menu_move_sound);
	}
	UIK_Text(r.x + 2.0f, r.y + h * 0.5f, label, UIK_TEXT_NORMAL,
	         UIK_HOT(hot, on ? uik_theme.text : uik_theme.textDim), UIK_VCENTER | UIK_SHADOW);
	uik_DrawCheckBox(id, r.x + lw + 10.0f, r.y + h * 0.5f, on, hot);
	return clicked;
}

qboolean UIK_SearchField(const char* idStr, char* buf, int size, const uikRect_t* r, const char* placeholder)
{
	uikRect_t clear;
	uikId_t   id;
	uikId_t   clearId;
	int       result;
	float     cx;
	float     cy;
	qboolean  changed;
	qboolean  hadText;
	const float* iconColor;

	id = UIK_Id(idStr);
	clear.w = 12.0f;
	clear.h = r->h;
	clear.x = r->x + r->w - clear.w - 1.0f;
	clear.y = r->y;
	UIK_PushId(idStr);
	clearId = UIK_Id("clear");
	UIK_PopId();

	/* the clear button takes the press before the field does */
	hadText = buf[0] ? qtrue : qfalse;
	changed = qfalse;
	if (hadText && UIK_Click(clearId, &clear))
	{
		buf[0] = 0;
		changed = qtrue;
		uik_Sound(menu_out_sound);
	}

	UIK_NavItemText(id, r);
	result = UIK_EditTextPad(id, buf, size, r, placeholder, 12.0f, hadText ? 12.0f : 0.0f);
	if (result & UIK_EDIT_CHANGED)
	{
		changed = qtrue;
	}
	if (result & UIK_EDIT_ENTER)
	{
		UIK_SetFocus(0);
	}

	/* magnifier: ring of rects + handle */
	iconColor = UIK_HOT(UIK_HasFocus(id), uik_theme.textDim);
	UIK_Icon(UIK_ICON_SEARCH, r->x + 3.0f, r->y + r->h * 0.5f - 5.0f, 10.0f, 10.0f, iconColor);

	/* clear */
	if (hadText && buf[0])
	{
		int k;

		iconColor = UIK_HOT(UIK_IsHot(clearId), uik_theme.textDim);
		cx = clear.x + clear.w * 0.5f;
		cy = clear.y + clear.h * 0.5f;
		for (k = -3; k <= 3; k++)
		{
			UIK_FillRect(cx + k - 0.5f, cy + k - 0.5f, 1.0f, 1.0f, iconColor);
			UIK_FillRect(cx + k - 0.5f, cy - k - 0.5f, 1.0f, 1.0f, iconColor);
		}
	}

	return changed;
}

qboolean UIK_Segmented(const char* idStr, const char* const* names, int count, int* index, const uikRect_t* r)
{
	uikRect_t seg;
	uikId_t   sid;
	qboolean  changed = qfalse;
	qboolean  sel;
	qboolean  hot;
	int       i;

	if (count <= 0)
	{
		return qfalse;
	}

	UIK_RoundRect(UIK_RR_FIELD, r->x, r->y, r->w, r->h, uik_theme.fieldBg, NULL);
	UIK_PushId(idStr);
	for (i = 0; i < count; i++)
	{
		seg.x = r->x + r->w * i / count;
		seg.w = r->w / count;
		seg.y = r->y;
		seg.h = r->h;

		sid = UIK_Id(names[i]);
		hot = UIK_NavItemH(sid, &seg);
		if ((UIK_Click(sid, &seg) || UIK_NavActivate(sid)) && *index != i)
		{
			*index = i;
			changed = qtrue;
			uik_Sound(menu_move_sound);
		}
		sel = (*index == i) ? qtrue : qfalse;
		hot = hot || UIK_IsHot(sid);

		if (sel)
		{
			UIK_RoundRect(UIK_RR_DDROW, seg.x + 2.0f, seg.y + 2.0f, seg.w - 4.0f, seg.h - 4.0f, NULL, uik_theme.highlight);
		}
		else if (hot)
		{
			UIK_RoundRect(UIK_RR_DDROW, seg.x + 2.0f, seg.y + 2.0f, seg.w - 4.0f, seg.h - 4.0f, uik_theme.rowHover, NULL);
		}
		UIK_Text(seg.x + seg.w * 0.5f, seg.y + seg.h * 0.5f, names[i], UIK_TEXT_NORMAL,
		         UIK_HOT(sel || hot, uik_theme.text), UIK_ALIGN_CENTER | UIK_VCENTER);
	}
	UIK_PopId();
	return changed;
}

qboolean UIK_Chip(const char* label, qboolean on, float x, float y, float* outW)
{
	return UIK_ChipEx(label, on, x, y, 0.0f, outW);
}

qboolean UIK_IconChip(const char* idStr, qhandle_t icon, qboolean on, float x, float y, float* outW)
{
	vec4_t    frame;
	uikRect_t r;
	uikId_t   id;
	qboolean  clicked;
	qboolean  hot;

	r.x = x;
	r.y = y;
	r.w = 14.0f;
	r.h = 14.0f;
	if (outW)
	{
		*outW = r.w;
	}

	id = UIK_Id(idStr);
	clicked = UIK_Click(id, &r) || UIK_NavActivate(id);
	hot = UIK_NavItemH(id, &r) || UIK_IsHot(id);

	uik_FaintFrame(frame);
	UIK_RoundRect(UIK_RR_FIELD, r.x, r.y, r.w, r.h, UIK_FADE(hot, uik_theme.fieldBg, uik_theme.rowHover),
	              on ? uik_theme.highlight : UIK_HOT(hot, frame));
	if (icon)
	{
		UIK_Image(icon, r.x + 1.0f, r.y + 1.0f, r.w - 2.0f, r.h - 2.0f,
		          UIK_HOT(on || hot, uik_theme.textDim));
	}
	if (clicked)
	{
		uik_Sound(menu_move_sound);
	}
	return clicked;
}

qboolean UIK_ChipEx(const char* label, qboolean on, float x, float y, float minW, float* outW)
{
	vec4_t    frame;
	uikRect_t r;
	uikId_t   id;
	qboolean  clicked;
	qboolean  hot;

	r.x = x;
	r.y = y;
	r.w = UIK_TextWidth(label, UIK_TEXT_SMALL) + 12.0f;
	if (r.w < minW)
	{
		r.w = minW;
	}
	r.h = 14.0f;
	if (outW)
	{
		*outW = r.w;
	}

	id = UIK_Id(label);
	clicked = UIK_Click(id, &r) || UIK_NavActivate(id);
	hot = UIK_NavItemH(id, &r) || UIK_IsHot(id);

	uik_FaintFrame(frame);
	UIK_RoundRect(UIK_RR_FIELD, r.x, r.y, r.w, r.h, UIK_FADE(hot, uik_theme.fieldBg, uik_theme.rowHover),
	              on ? uik_theme.highlight : UIK_HOT(hot, frame));
	UIK_Text(r.x + r.w * 0.5f, r.y + r.h * 0.5f, label, UIK_TEXT_SMALL,
	         UIK_HOT(on || hot, uik_theme.textDim), UIK_ALIGN_CENTER | UIK_VCENTER);

	if (clicked)
	{
		uik_Sound(menu_move_sound);
	}
	return clicked;
}

int UIK_Stepper(const char* idStr, const char* text, const uikRect_t* r)
{
	uikRect_t left;
	uikRect_t right;
	uikId_t   lid;
	uikId_t   rid;
	uikId_t   sid;
	int       delta = 0;

	left.x = r->x;
	left.y = r->y;
	left.w = 12.0f;
	left.h = r->h;
	right = left;
	right.x = r->x + r->w - right.w;

	UIK_PushId(idStr);
	lid = UIK_Id("dec");
	rid = UIK_Id("inc");
	sid = UIK_Id("nav");
	UIK_PopId();

	UIK_NavItem(sid, r);
	delta = UIK_NavDelta(sid);
	if (UIK_NavActivate(sid))
	{
		delta = 1;
	}

	if (UIK_Click(lid, &left))
	{
		delta = -1;
	}
	if (UIK_Click(rid, &right))
	{
		delta = 1;
	}
	if (delta)
	{
		uik_Sound(menu_move_sound);
	}

	UIK_RoundRect(UIK_RR_FIELD, r->x, r->y, r->w, r->h, uik_theme.fieldBg, NULL);
	UIK_Text(left.x + 6.0f, r->y + r->h * 0.5f, "<", UIK_TEXT_SMALL,
	         UIK_HOT(UIK_IsHot(lid), uik_theme.textDim), UIK_ALIGN_CENTER | UIK_VCENTER);
	UIK_Text(right.x + 6.0f, r->y + r->h * 0.5f, ">", UIK_TEXT_SMALL,
	         UIK_HOT(UIK_IsHot(rid), uik_theme.textDim), UIK_ALIGN_CENTER | UIK_VCENTER);
	UIK_Text(r->x + r->w * 0.5f, r->y + r->h * 0.5f, text, UIK_TEXT_SMALL, uik_theme.value, UIK_ALIGN_CENTER | UIK_VCENTER);
	return delta;
}

/* --------------------------------------------------------------------- */
/* inline cvar controls (header strips)                                  */
/* --------------------------------------------------------------------- */

void UIK_InlineComboSize(const char* label, const char* const* names, int count, float* labelW, float* valueW)
{
	float maxW = 0.0f;
	int   i;

	for (i = 0; i < count; i++)
	{
		float w = UIK_TextWidth(names[i], UIK_TEXT_SMALL);
		if (w > maxW)
		{
			maxW = w;
		}
	}
	if (labelW)
	{
		*labelW = UIK_TextWidth(label, UIK_TEXT_SMALL);
	}
	if (valueW)
	{
		*valueW = maxW + 22.0f;
	}
}

/* "Label  < value >" in one line; click: next, right click / left arrow: previous */
qboolean UIK_InlineCvarCombo(const char* label, const char* cvar, const char* const* values,
                             const char* const* names, int count, int flags, float x, float y, float* outW)
{
	return UIK_InlineCvarComboEx(label, cvar, values, names, count, flags, x, y, 0.0f, 0.0f, outW);
}

qboolean UIK_InlineCvarComboEx(const char* label, const char* cvar, const char* const* values,
                               const char* const* names, int count, int flags, float x, float y,
                               float labelW, float valueW, float* outW)
{
	vec4_t    frame;
	char      value[MAX_CVAR_VALUE_STRING];
	uikRect_t r;
	uikId_t   id;
	float     lw;
	float     vw;
	qboolean  hot;
	qboolean  changed = qfalse;
	int       index = -1;
	int       i;

	trap_Cvar_VariableStringBuffer(cvar, value, sizeof(value));
	for (i = 0; i < count; i++)
	{
		if (uik_ValueEquals(value, values[i]))
		{
			index = i;
			break;
		}
	}

	UIK_InlineComboSize(label, names, count, &lw, &vw);
	if (labelW > lw)
	{
		lw = labelW;
	}
	if (valueW > vw)
	{
		vw = valueW;
	}

	r.x = x;
	r.y = y;
	r.w = lw + 6.0f + vw;
	r.h = 14.0f;
	if (outW)
	{
		*outW = r.w;
	}

	id = UIK_Id(cvar);
	UIK_NavItemH(id, &r);
	if (UIK_NavActivate(id) && count > 0)
	{
		/* Enter / Space: next value, Shift: previous (Left/Right move between the inline controls) */
		index = trap_Key_IsDown(K_SHIFT) ? ((index <= 0) ? count - 1 : index - 1) : (index + 1) % count;
		UIK_CvarSet(cvar, values[index]);
		changed = qtrue;
		uik_Sound(menu_move_sound);
	}
	else if (UIK_Click(id, &r) && count > 0)
	{
		if (UIK_MouseX() < x + lw + 6.0f + 11.0f)
		{
			index = (index <= 0) ? count - 1 : index - 1;
		}
		else
		{
			index = (index + 1) % count;
		}
		UIK_CvarSet(cvar, values[index]);
		changed = qtrue;
		uik_Sound(menu_move_sound);
	}
	else if (UIK_Hover(id, &r) && UIK_MousePressed(1) && count > 0)
	{
		/* right click: back to the default (arrows step both ways) */
		UIK_CvarReset(cvar);
		changed = qtrue;
		uik_Sound(menu_move_sound);
	}
	hot = UIK_NavFocused(id) || UIK_IsHot(id) || UIK_IsActive(id);

	UIK_Text(x, y + 7.0f, label, UIK_TEXT_SMALL, UIK_HOT(hot, uik_theme.textDim), UIK_VCENTER);
	if (flags & UIK_CVF_LATCH)
	{
		UIK_Text(x + UIK_TextWidth(label, UIK_TEXT_SMALL) + 1.0f, y + 4.0f, "*", UIK_TEXT_SMALL, uik_theme.warning, UIK_VCENTER);
	}
	uik_FaintFrame(frame);
	UIK_RoundRect(UIK_RR_FIELD, x + lw + 6.0f, y, vw, r.h, UIK_FADE(hot, uik_theme.fieldBg, uik_theme.rowHover),
	              UIK_HOT(hot, frame));
	UIK_Text(x + lw + 10.0f, y + 7.0f, "<", UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	UIK_Text(x + lw + 6.0f + vw * 0.5f, y + 7.0f, index >= 0 ? names[index] : value, UIK_TEXT_SMALL,
	         UIK_ValueColor(uik_theme.value), UIK_ALIGN_CENTER | UIK_VCENTER);
	UIK_Text(x + lw + 6.0f + vw - 4.0f, y + 7.0f, ">", UIK_TEXT_SMALL, uik_theme.textDim, UIK_ALIGN_RIGHT | UIK_VCENTER);
	return changed;
}

/* the same field as UIK_CvarFlagsDropdown (and UIK_CvarDropdown), one control row high */
void UIK_InlineCvarFilter(const char* cvar, const uikFlagSet_t* set, float x, float y, float w)
{
	uikRect_t r;

	r.x = x;
	r.y = y;
	r.w = w;
	r.h = 14.0f;
	UIK_CvarFlagsDropdown(cvar, set, &r);
}

/*
Split button: the main part does the default action (returns 1), the arrow on the
right opens a list of values of cvar (picked one is written to it, returns 2 the
next frame). The list is as wide as the whole button.
*/
#define USB_ARROW_W 20.0f

int UIK_SplitButton(const char* label, const char* cvar, const char* const* values, const char* const* names, int count,
                    const uikRect_t* r, uikTextSize_t size)
{
	uikRect_t main;
	uikRect_t arrow;
	uikId_t   id;
	uikId_t   arrowId;
	qboolean  hot;
	qboolean  arrowHot;
	qboolean  open;
	int       result = 0;

	main = *r;
	main.w = r->w - USB_ARROW_W;
	arrow = *r;
	arrow.x = r->x + main.w;
	arrow.w = USB_ARROW_W;

	UIK_PushId(cvar);
	id = UIK_Id(label);
	arrowId = UIK_Id("arrow");
	udd_Track(cvar, r);
	if (udd_Picked(cvar))
	{
		result = 2;
	}
	if (UIK_Click(id, &main))
	{
		result = 1;
	}
	hot = UIK_NavItem(id, &main) || UIK_IsHot(id) || UIK_IsActive(id);
	if (UIK_NavActivate(id))
	{
		result = 1;
	}
	if ((UIK_Click(arrowId, &arrow) || UIK_NavActivate(arrowId)) && count > 0)
	{
		udd_Open(cvar, qfalse, values, names, count, r);
	}
	arrowHot = UIK_NavItem(arrowId, &arrow) || UIK_IsHot(arrowId) || UIK_IsActive(arrowId);
	UIK_PopId();
	open = (udd.open && !Q_stricmp(udd.cvar, cvar)) ? qtrue : qfalse;

	UIK_RoundRect(UIK_RR_BUTTON, r->x, r->y, r->w, r->h,
	              UIK_FADE(hot || arrowHot || open, uik_theme.buttonBg, uik_theme.buttonHotBg),
	              UIK_HOT(hot || arrowHot || open, uik_theme.accent));
	UIK_FillRect(arrow.x, r->y + 4.0f, 1.0f, r->h - 8.0f, UIK_HOT(arrowHot || open, uik_theme.textDim));
	UIK_Text(main.x + main.w * 0.5f, r->y + r->h * 0.5f, label, size,
	         UIK_HOT(hot, uik_theme.text), UIK_ALIGN_CENTER | UIK_VCENTER);
	UIK_Icon(open ? UIK_ICON_CHEVRON_UP : UIK_ICON_CHEVRON_DOWN, arrow.x + arrow.w * 0.5f - 4.0f, r->y + r->h * 0.5f - 4.0f,
	         8.0f, 8.0f, UIK_HOT(arrowHot || open, uik_theme.text));

	if (result == 1)
	{
		uik_Sound(menu_in_sound);
	}
	return result;
}

qboolean UIK_CvarDropdown(const char* cvar, const char* const* values, const char* const* names, int count,
                          const uikRect_t* r)
{
	vec4_t      frame;
	char        value[MAX_CVAR_VALUE_STRING];
	const char* shown;
	uikId_t     id;
	qboolean    hot;
	qboolean    open;
	qboolean    changed;
	int         i;

	id = UIK_Id(cvar);
	udd_Track(cvar, r);
	changed = udd_Picked(cvar);   /* chosen from the list last frame */
	UIK_NavItemH(id, r);
	if ((UIK_NavActivate(id) || UIK_Click(id, r)) && count > 0)
	{
		udd_Open(cvar, qfalse, values, names, count, r);
	}
	hot = UIK_NavFocused(id) || UIK_IsHot(id) || UIK_IsActive(id);
	open = (udd.open && !Q_stricmp(udd.cvar, cvar)) ? qtrue : qfalse;

	trap_Cvar_VariableStringBuffer(cvar, value, sizeof(value));
	shown = value;
	for (i = 0; i < count; i++)
	{
		if (uik_ValueEquals(value, values[i]))
		{
			shown = names[i];
			break;
		}
	}

	uik_FaintFrame(frame);
	UIK_RoundRect(UIK_RR_FIELD, r->x, r->y, r->w, r->h, UIK_FADE(hot, uik_theme.fieldBg, uik_theme.rowHover),
	              UIK_HOT(hot || open, frame));
	UIK_Icon(open ? UIK_ICON_CHEVRON_UP : UIK_ICON_CHEVRON_DOWN, r->x + r->w - 13.0f, r->y + r->h * 0.5f - 4.0f, 8.0f, 8.0f,
	         UIK_HOT(hot || open, uik_theme.textDim));
	UIK_PushClip(r->x + 4.0f, r->y, r->w - 20.0f, r->h);
	UIK_Text(r->x + 6.0f, r->y + r->h * 0.5f, shown, UIK_TEXT_NORMAL, UIK_ValueColor(uik_theme.value), UIK_VCENTER);
	UIK_PopClip();
	return changed;
}

/*
UIK_CvarDropdown look, but the list has a checkbox for each option of the set
(several can be checked). The field shows the checked ones; with an inverted set
allName ("All" if NULL) while all are checked, "None" when none is.
*/
void UIK_CvarFlagsDropdown(const char* cvar, const uikFlagSet_t* set, const uikRect_t* r)
{
	vec4_t   frame;
	char     text[128];
	uikId_t  id;
	qboolean hot;
	qboolean open;
	int      checked = 0;
	int      v;
	int      i;

	id = UIK_Id(cvar);
	udd_Track(cvar, r);
	UIK_NavItemH(id, r);
	if (UIK_NavActivate(id) || UIK_Click(id, r))
	{
		udd_OpenFlags(cvar, set, r);
	}
	else if (UIK_Hover(id, r) && UIK_MousePressed(1))
	{
		UIK_CvarSet(cvar, "0");
		uik_Sound(menu_move_sound);
	}
	hot = UIK_NavFocused(id) || UIK_IsHot(id) || UIK_IsActive(id);
	open = (udd.open && !Q_stricmp(udd.cvar, cvar)) ? qtrue : qfalse;

	v = (int)trap_Cvar_VariableValue(cvar);
	text[0] = '\0';
	for (i = 0; i < set->count; i++)
	{
		if (UIK_FlagsHas(set, v, i))
		{
			if (text[0])
			{
				Q_strcat(text, sizeof(text), ", ");
			}
			Q_strcat(text, sizeof(text), set->flags[i].name);
			checked++;
		}
	}
	if (set->inverted && checked == set->count)
	{
		Q_strncpyz(text, set->allName ? set->allName : "All", sizeof(text));
	}
	else if (!checked)
	{
		Q_strncpyz(text, "None", sizeof(text));
	}

	uik_FaintFrame(frame);
	UIK_RoundRect(UIK_RR_FIELD, r->x, r->y, r->w, r->h, UIK_FADE(hot, uik_theme.fieldBg, uik_theme.rowHover),
	              UIK_HOT(hot || open, frame));
	UIK_Icon(open ? UIK_ICON_CHEVRON_UP : UIK_ICON_CHEVRON_DOWN, r->x + r->w - 13.0f, r->y + r->h * 0.5f - 4.0f, 8.0f, 8.0f,
	         UIK_HOT(hot || open, uik_theme.textDim));
	UIK_PushClip(r->x + 4.0f, r->y, r->w - 20.0f, r->h);
	UIK_Text(r->x + 6.0f, r->y + r->h * 0.5f, text, UIK_TEXT_NORMAL, UIK_ValueColor(uik_theme.value), UIK_VCENTER);
	UIK_PopClip();
}

/* toggle chip bound to a cvar; bit != 0 toggles that bit of the value instead */
qboolean UIK_CvarChip(const char* label, const char* cvar, int bit, float x, float y, float* outW)
{
	return UIK_CvarChipEx(label, cvar, bit, x, y, 0.0f, outW);
}

qboolean UIK_CvarChipEx(const char* label, const char* cvar, int bit, float x, float y, float minW, float* outW)
{
	int      v = (int)trap_Cvar_VariableValue(cvar);
	qboolean on = bit ? ((v & bit) != 0) : (v != 0);

	UIK_PushId(cvar);
	if (UIK_ChipEx(label, on, x, y, minW, outW))
	{
		if (bit)
		{
			UIK_CvarSetValue(cvar, (float)(v ^ bit));
		}
		else
		{
			UIK_CvarSetValue(cvar, on ? 0.0f : 1.0f);
		}
		UIK_PopId();
		return qtrue;
	}
	UIK_PopId();
	return qfalse;
}

/* small color swatch with an optional label before it; 1 left click, 2 right click */
int UIK_Swatch(const char* id, const char* label, const float* color, float x, float y, float* outW)
{
	uikRect_t r;
	uikId_t   sid;
	float     lw;
	qboolean  hot;
	int       result = 0;

	lw = label ? UIK_TextWidth(label, UIK_TEXT_SMALL) + 4.0f : 0.0f;
	r.x = x;
	r.y = y;
	r.w = lw + 22.0f;
	r.h = 14.0f;
	if (outW)
	{
		*outW = r.w;
	}

	sid = UIK_Id(id);
	if (UIK_Click(sid, &r) || UIK_NavActivate(sid))
	{
		result = 1;
	}
	else if (UIK_Hover(sid, &r) && UIK_MousePressed(1))
	{
		result = 2;
	}
	hot = UIK_NavItemH(sid, &r) || UIK_IsHot(sid);

	if (label)
	{
		UIK_Text(x, y + 7.0f, label, UIK_TEXT_SMALL, UIK_HOT(hot, uik_theme.textDim), UIK_VCENTER);
	}
	if (color)
	{
		vec4_t c;
		Vector4Copy(color, c);
		c[3] = 1.0f;
		UIK_RoundRect(UIK_RR_FIELD, x + lw, y, 22.0f, r.h, c, NULL);
	}
	UIK_RoundRect(UIK_RR_FIELD, x + lw, y, 22.0f, r.h, NULL, UIK_HOT(hot, uik_theme.panelBorder));
	if (result)
	{
		uik_Sound(menu_move_sound);
	}
	return result;
}

/* --------------------------------------------------------------------- */
/* bit and font rows                                                     */
/* --------------------------------------------------------------------- */

/* checkbox row for one bit of a bitmask cvar */
/* Off / On switch drawn like a combo; writes one bit of the cvar, keeps the others */
qboolean UIK_CvarBitSwitch(const char* label, const char* cvar, int bit, int flags, const uikRect_t* r)
{
	uikId_t  id;
	qboolean on;
	qboolean hot;
	qboolean changed;
	float    cx;
	float    cy;
	int      v;
	qboolean bitReset = qfalse;

	UIK_PushIdInt(bit);
	id = UIK_Id(cvar);
	UIK_PopId();

	v = (int)trap_Cvar_VariableValue(cvar);
	on = (v & bit) ? qtrue : qfalse;

	if (UIK_Hover(id, r) && UIK_MousePressed(1))
	{
		/* right click: this bit back to its default, the others kept */
		int def;

		UIK_CvarReset(cvar);
		def = (int)trap_Cvar_VariableValue(cvar);
		UIK_CvarSetValue(cvar, (float)((v & ~bit) | (def & bit)));
		uik_Sound(menu_move_sound);
		v = (v & ~bit) | (def & bit);
		on = (v & bit) ? qtrue : qfalse;
		bitReset = qtrue;
	}
	changed = UIK_NavDelta(id) || UIK_NavActivate(id) || UIK_Click(id, r);
	if (changed)
	{
		UIK_CvarSetValue(cvar, (float)(v ^ bit));
		on = !on;
		uik_Sound(menu_move_sound);
	}
	hot = UIK_NavItem(id, r) || UIK_IsHot(id) || UIK_IsActive(id);

	uik_RowLabel(r, label, hot, flags);
	cx = uik_RowControlX(r);
	cy = r->y + r->h * 0.5f;
	/* toggle: pill track + knob sliding over, the value text after it */
	{
		float  t = UIK_Anim(id, on);
		vec4_t trk;
		int    k;

		for (k = 0; k < 4; k++)
		{
			trk[k] = uik_theme.fieldBg[k] + (uik_theme.accent[k] - uik_theme.fieldBg[k]) * t;
		}
		UIK_RoundRect(UIK_RR_PILL, cx, cy - 6.0f, 26.0f, 12.0f, trk, UIK_EDGE(hot));
		UIK_RoundRect(UIK_RR_KNOB, cx + 1.0f + 14.0f * t, cy - 5.0f, 10.0f, 10.0f, uik_theme.text, NULL);
	}
	UIK_Text(cx + 32.0f, cy, on ? "On" : "Off", UIK_TEXT_NORMAL, UIK_ValueColor(on ? uik_theme.value : uik_theme.textDim), UIK_VCENTER);
	return changed || bitReset;
}

/* font index cvar: '<' / '>' and right click step, the value opens the list; shows the font name in that font */
qboolean UIK_CvarFont(const char* label, const char* cvar, const uikRect_t* r)
{
	uikId_t     id;
	qboolean    hot;
	qboolean    changed = qfalse;
	int         count;
	int         index;
	uikRect_t   area;

	id = UIK_Id(cvar);
	udd_ControlArea(r, &area);
	udd_Track(cvar, &area);
	UIK_TextWidth("", UIK_TEXT_NORMAL);   /* makes sure the fonts are loaded */
	count = UI_GetFontCount();
	index = (int)trap_Cvar_VariableValue(cvar);

	if (count > 0)
	{
		int step = 0;

		if (UIK_NavActivate(id))
		{
			udd_Open(cvar, qtrue, NULL, NULL, 0, &area);
		}
		else if (UIK_NavDelta(id))
		{
			step = UIK_NavDelta(id) < 0 ? -1 : 1;
		}
		else if (UIK_Click(id, r))
		{
			/* '<' previous, '>' next, the value opens the list */
			if (UIK_MouseX() >= area.x && UIK_MouseX() < area.x + UDD_ARROW_W)
			{
				step = -1;
			}
			else if (UIK_MouseX() >= area.x + area.w - UDD_ARROW_W)
			{
				step = 1;
			}
			else
			{
				udd_Open(cvar, qtrue, NULL, NULL, 0, &area);
			}
		}
		else if (UIK_Hover(id, r) && UIK_MousePressed(1))
		{
			/* right click: back to the default font */
			UIK_CvarReset(cvar);
			index = (int)trap_Cvar_VariableValue(cvar);
			uik_Sound(menu_move_sound);
		}
		if (step)
		{
			int tries;

			/* skip the empty slots (between the legacy fonts and the a51 ones) */
			for (tries = 0; tries < count; tries++)
			{
				index = (index + step + count) % count;
				if (UI_GetFontName(index) && UI_FontLoaded(index))
				{
					break;
				}
			}
			changed = qtrue;
		}
		if (changed)
		{
			UIK_CvarSetValue(cvar, (float)index);
			uik_Sound(menu_move_sound);
		}
	}
	hot = UIK_NavItem(id, r) || UIK_IsHot(id) || UIK_IsActive(id);

	uik_RowLabel(r, label, hot, 0);

	uik_RowArrows(area.x, r, hot);
	udd_DrawFontItem(area.x + UDD_ARROW_W, area.x + area.w - UDD_ARROW_W, r->y + r->h * 0.5f, index, UIK_ValueColor(uik_theme.value));
	return changed;
}

/* --------------------------------------------------------------------- */
/* key bindings */

/* up to two keys bound to command, -1 if none */
static void uik_BindKeys(const char* command, int* keys)
{
	char b[256];
	int  n;
	int  k;

	keys[0] = keys[1] = -1;
	n = 0;
	for (k = 0; k < 256 && n < 2; k++)
	{
		trap_Key_GetBindingBuf(k, b, sizeof(b));
		if (b[0] && !Q_stricmp(b, command))
		{
			keys[n++] = k;
		}
	}
}

static void uik_BindClear(const char* command)
{
	char b[256];
	int  k;

	for (k = 0; k < 256; k++)
	{
		trap_Key_GetBindingBuf(k, b, sizeof(b));
		if (b[0] && !Q_stricmp(b, command))
		{
			UIK_KeySetBinding(k, "");
		}
	}
}

void UIK_BindSetDefault(const char* command, int defaultKey)
{
	uik_BindClear(command);
	if (defaultKey > 0)
	{
		UIK_KeySetBinding(defaultKey, command);
	}
}

static const char* uik_KeyName(int key)
{
	static char name[2][32];
	static int  slot;

	slot ^= 1;
	trap_Key_KeynumToStringBuf(key, name[slot], sizeof(name[slot]));
	Q_strupr(name[slot]);
	return name[slot];
}

qboolean UIK_BindRow(const char* label, const char* command, int defaultKey, const uikRect_t* r)
{
	uikId_t   id;
	qboolean  hot;
	qboolean  changed;
	qboolean  capturing;
	int       keys[2];
	int       key;
	float     cx;
	float     cy;
	const char* text;

	id = UIK_Id(command);
	changed = qfalse;
	capturing = UIK_KeyCapturing(id);

	if (capturing)
	{
		key = UIK_TakeCapturedKey(id);
		if (key >= 0)
		{
			if (key == K_BACKSPACE)
			{
				uik_BindClear(command);
				changed = qtrue;
			}
			else if (key != K_ESCAPE)
			{
				uik_BindKeys(command, keys);
				if (keys[1] >= 0 && key != keys[0] && key != keys[1])
				{
					uik_BindClear(command);   /* two keys already: the new one replaces them */
				}
				UIK_KeySetBinding(key, command);   /* also takes the key from another command */
				changed = qtrue;
			}
			UIK_EndKeyCapture();
			capturing = qfalse;
			uik_Sound(menu_move_sound);
		}
	}
	else if (UIK_Click(id, r) || UIK_NavActivate(id))
	{
		UIK_BeginKeyCapture(id);
		capturing = qtrue;
		uik_Sound(menu_move_sound);
	}
	else if (UIK_Hover(id, r) && UIK_MousePressed(1))
	{
		UIK_BindSetDefault(command, defaultKey);
		changed = qtrue;
		uik_Sound(menu_move_sound);
	}

	hot = UIK_NavItem(id, r) || UIK_IsHot(id) || UIK_IsActive(id) || capturing;
	uik_RowLabel(r, label, hot, 0);

	cx = uik_RowControlX(r);
	cy = r->y + r->h * 0.5f;
	if (capturing)
	{
		UIK_FillRect(cx, r->y + 1.0f, r->x + r->w - cx - 2.0f, r->h - 2.0f, uik_theme.selectBg);
		UIK_Text(cx + 6.0f, cy, "Press a key...  ESC - cancel, BACKSPACE - clear", UIK_TEXT_NORMAL, uik_theme.highlight, UIK_VCENTER);
		return changed;
	}

	uik_BindKeys(command, keys);
	if (keys[0] < 0)
	{
		text = "---";
	}
	else if (keys[1] < 0)
	{
		text = uik_KeyName(keys[0]);
	}
	else
	{
		text = va("%s  or  %s", uik_KeyName(keys[0]), uik_KeyName(keys[1]));
	}
	UIK_Text(cx + 6.0f, cy, text, UIK_TEXT_NORMAL, keys[0] < 0 ? uik_theme.textDim : uik_theme.value, UIK_VCENTER);
	return changed;
}

/* --------------------------------------------------------------------- */
/* changed from the default                                              */
/* --------------------------------------------------------------------- */

qboolean UIK_ChangedDot(float cx, float y, float h, const char* defText)
{
	static char tip[MAX_CVAR_VALUE_STRING + 96];
	uikRect_t   area;
	float       cy = y + h * 0.5f;

	area.x = cx - 5.0f;
	area.y = y;
	area.w = 10.0f;
	area.h = h;
	UIK_Icon(UIK_ICON_DOT, cx - UIK_DOT_D * 0.5f, cy - UIK_DOT_D * 0.5f, UIK_DOT_D, UIK_DOT_D, uik_theme.accent);

	if (!UIK_MouseIn(&area) || UIK_DropdownActive() || UIK_ColorPickerActive() || UIK_ConfirmActive())
	{
		return qfalse;
	}
	if (UIK_MousePressed(1))
	{
		return qtrue;
	}
	Com_sprintf(tip, sizeof(tip), "Changed from the default ^3%s^7\nRight click - reset to the default",
	            defText && defText[0] ? defText : "(empty)");
	UIK_TooltipArea(&area, tip);
	return qfalse;
}
