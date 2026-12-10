/*
===========================================================================
uikit.h - BE UI toolkit (UIK_*)

Screens on the q3_ui menu stack plus a small immediate-mode core:
per-frame input, ids, clip stack, text, scroll panels and widgets
bound to cvars. See docs/ui-kit-spec.md.

All coordinates are virtual 640x480 (same as the rest of q3_ui).
===========================================================================
*/

#ifndef UIKIT_H
#define UIKIT_H

#include "../../q3_ui/ui_local.h"
#include "../shared/beui_traits.h"

#ifndef Vector4Set
#define Vector4Set(v, a, b, c, d)   ((v)[0] = (a), (v)[1] = (b), (v)[2] = (c), (v)[3] = (d))
#endif

/* --------------------------------------------------------------------- */
/* screens                                                               */
/* --------------------------------------------------------------------- */

/* uikScreen_t.flags */
#define UIK_SCR_FULLSCREEN  0x0001  /* draw menu background, hide the game */
#define UIK_SCR_SHOWLOGO    0x0002  /* use the main-menu background picture */
#define UIK_SCR_NOBLUR      0x0004  /* in game: the live game stays sharp (editors) */

typedef struct uikScreen_s
{
	const char* name;
	void (*init)(void);       /* optional; on every push */
	void (*draw)(void);       /* required; called between UIK_BeginFrame/EndFrame */
	void (*shutdown)(void);   /* optional; on UIK_PopScreen */
	/*
	Optional low-level key hook: presses AND releases, chars come with
	K_CHAR_FLAG. Called after the core recorded the event. Return qtrue
	if the key was used; unused ESC closes the screen.
	*/
	qboolean (*key)(int key, qboolean down);
	int flags;                /* UIK_SCR_* */
} uikScreen_t;

void               UIK_PushScreen(const uikScreen_t* screen, qboolean root);
void               UIK_PopScreen(void);
const uikScreen_t* UIK_ActiveScreen(void);
qboolean           UIK_KeyEvent(int key, qboolean down);
void               UIK_Shutdown(void);
/*
A window of the active screen over it (an editor opened from a settings row):
draw() runs every frame after the screen, which stays visible and gets no
input; key() gets every key (NULL: Escape closes). The screen push / pop closes it.
*/
void               UIK_ModalOpen(void (*draw)(void), qboolean (*key)(int key, qboolean down));
void               UIK_ModalClose(void);
qboolean           UIK_ModalActive(void);

/* --------------------------------------------------------------------- */
/* core                                                                  */
/* --------------------------------------------------------------------- */

typedef unsigned int uikId_t;

/* one key press (key != 0) or typed char (ch != 0), in arrival order */
typedef struct
{
	int      key;
	int      ch;
	qboolean ctrl;
	qboolean shift;
} uikEvent_t;

typedef struct
{
	float x, y, w, h;
} uikRect_t;

void     UIK_BeginFrame(void);
void     UIK_EndFrame(void);

/* raw input state of the current frame */
float    UIK_MouseX(void);
float    UIK_MouseY(void);
qboolean UIK_MouseDown(int button);       /* 0 - MOUSE1, 1 - MOUSE2 */
qboolean UIK_MousePressed(int button);
qboolean UIK_MouseReleased(int button);
int      UIK_Wheel(void);                 /* >0 up, <0 down */
qboolean UIK_KeyPressed(int key);         /* non-char key pressed this frame */
qboolean UIK_CtrlDown(void);

/* ids */
uikId_t  UIK_Id(const char* str);
void     UIK_PushId(const char* str);
void     UIK_PushIdInt(int n);
void     UIK_PopId(void);

/* hot / active / focus */
qboolean UIK_IsHot(uikId_t id);
qboolean UIK_IsActive(uikId_t id);
qboolean UIK_HasFocus(uikId_t id);
void     UIK_SetFocus(uikId_t id);       /* 0 clears */
/* NB popups / lists: UIK_EndFrame drops the focus on ANY click whose hot widget
   (hotNext) is not the focused one - the click that opened a popup included,
   and clicks on parts that do not call UIK_Hover with the focus id. A popup whose
   "open" is "has the focus" opens and closes in the same click (it blinks).
   Keep "open" in a state of its own; take the focus back each frame if needed. */
/* mouse over rect and inside the current clip; sets hot */
qboolean UIK_Hover(uikId_t id, const uikRect_t* r);
/* the same test without making anything hot (marks over a widget row) */
qboolean UIK_MouseIn(const uikRect_t* r);
/* hover + press = becomes active; returns qtrue on the press frame */
qboolean UIK_Press(uikId_t id, const uikRect_t* r, int button);
/* released over the rect while active = click */
qboolean UIK_Click(uikId_t id, const uikRect_t* r);
/* UIK_Click that is also a keyboard stop: arrows / Tab reach it, Enter / Space click it */
qboolean UIK_ClickNav(uikId_t id, const uikRect_t* r);
/* under the mouse or focused by the keyboard */
qboolean UIK_IsHotNav(uikId_t id);
/* qtrue if the click UIK_Click just reported was the second of a double click */
qboolean UIK_LastClickDouble(void);

/* while blocked (a modal on top) widgets see no mouse */
void     UIK_SetInputBlocked(qboolean blocked);

/*
Keyboard navigation, as in a Windows dialog: the items registered this
frame (in draw order) are split into zones; Tab / Shift+Tab move between
zones, Up/Down (Ctrl: by 5, PgUp/PgDn: by 10) inside the zone, Enter /
Space activates, Left/Right change the value. Every scroll panel is a zone
(what is drawn after it is the next one), UIK_NavZone starts one by hand.
Text fields and tables are Tab stops of their own. UIK_NavItem registers
and returns qtrue when focused.
*/
qboolean UIK_NavItem(uikId_t id, const uikRect_t* r);
/* item placed side by side with its neighbours (chips): Left/Right move between them */
qboolean UIK_NavItemH(uikId_t id, const uikRect_t* r);
/* text field: Tab gives it the text focus, Tab while editing goes on */
qboolean UIK_NavItemText(uikId_t id, const uikRect_t* r);
/* widget that reads the arrows itself (table), see UIK_NavOwnsKeys */
qboolean UIK_NavItemKeys(uikId_t id, const uikRect_t* r);
qboolean UIK_NavOwnsKeys(uikId_t id);
/* 2D control: reads all four arrows itself while focused (Tab leaves it) */
qboolean UIK_NavItemArrows(uikId_t id, const uikRect_t* r);
/* after registering: id is the selected item of its zone, Tab comes into the zone on it */
void     UIK_NavSelected(uikId_t id);
/* move the keyboard focus to id */
void     UIK_NavSetFocus(uikId_t id);
/* a modal drawn over the screen: from here on only its items navigate (call every frame);
   when it is no longer drawn the focus goes back to the item that opened it */
void     UIK_NavModalBegin(void);
/* items registered from now on belong to this zone */
void     UIK_NavZone(const char* name);
void     UIK_NavZoneId(uikId_t zone);
/* qtrue when keyboard navigation has items on this screen (arrows belong to it) */
qboolean UIK_NavAvailable(void);
/* qtrue while an item has the keyboard focus */
qboolean UIK_NavActive(void);
/* the next navigable control drawn takes the keyboard focus */
void     UIK_NavFocusNext(void);
qboolean UIK_NavFocused(uikId_t id);
qboolean UIK_NavActivate(uikId_t id);
int      UIK_NavDelta(uikId_t id);
void     UIK_NavClear(void);
struct uikPanel_s;
void     UIK_NavSetPanel(struct uikPanel_s* p);

/* tooltip: shown near the cursor after hovering r for 0.5 s, fades in and out */
void     UIK_TooltipArea(const uikRect_t* r, const char* text);
void     UIK_TooltipAreaNamed(const uikRect_t* r, const char* name, const char* text);

/* clip (virtual coords; nested clips intersect) */
void     UIK_PushClip(float x, float y, float w, float h);
void     UIK_PopClip(void);
qboolean UIK_PointInClip(float x, float y);

/* smooth 0..1 per id, towards target, using theme animation speed */
float    UIK_Anim(uikId_t id, qboolean target);
/* out = off..onColor, faded over time by id (hover / selection highlight) */
void     UIK_FadeColor(uikId_t id, qboolean on, const float* off, const float* onColor, vec4_t out);
/* same, from the theme: off .. uik_theme.highlight; returns out */
const float* UIK_HotColor(uikId_t id, qboolean on, const float* off, vec4_t out);
/* inline form for draw calls: keyed by the last widget that tested the mouse
   + source line, result lives in a small ring buffer (use it right away) */
const float* UIK_FadeAuto(int line, qboolean on, const float* off, const float* onColor);
#define UIK_FADE(cond, off, onColor) UIK_FadeAuto(__LINE__, (cond) ? qtrue : qfalse, (off), (onColor))
#define UIK_HOT(cond, off)           UIK_FADE(cond, off, uik_theme.highlight)
/* outline that shows only while hot / focused */
#define UIK_EDGE(cond)               UIK_FADE(cond, uik_theme.edgeOff, uik_theme.highlight)

/* --------------------------------------------------------------------- */
/* theme                                                                 */
/* --------------------------------------------------------------------- */

typedef enum
{
	UIK_TEXT_SMALL,
	UIK_TEXT_NORMAL,
	UIK_TEXT_MEDIUM,     /* between NORMAL and LARGE: group titles */
	UIK_TEXT_LARGE,
	UIK_TEXT_TITLE,
	UIK_TEXT_MENU        /* main / in-game menu items */
} uikTextSize_t;

/*
User colors. The accent marks only what can be pressed or is on; frames,
row and selection backgrounds are neutral (white at a low alpha), so the
accent and the values do not blend into one tint.
  accent    (ui_themeColor2)    checkboxes, sliders, buttons, the mark of the current tab / section
  title     (ui_themeColor)     menu items, screen titles, category / group headers
  value     (ui_themeColor)     control values: On/Off, combo / slider value, key
  changed   (fixed, unused now) values and mark of a row changed from its default, UIK_RowChanged
  text      (ui_textColor)      setting names, tabs, list text
  highlight (ui_selectionColor) hovered / pressed / selected / current tab text and outlines
*/
typedef struct
{
	vec4_t text;        /* labels (ui_textColor) */
	vec4_t highlight;   /* hovered / pressed / selected (ui_selectionColor) */
	vec4_t accent;      /* ui_themeColor2 */
	vec4_t title;       /* ui_themeColor */
	vec4_t value;       /* ui_themeColor */
	vec4_t changed;     /* changed row (UIK_RowChanged); no cvar, nothing sets it yet */
	vec4_t textDim;
	vec4_t panelBg;
	vec4_t panelBorder; /* neutral hairline: panels, slider track */
	vec4_t rowHover;
	vec4_t accentBg;    /* "on" background: chips, segments, checked flags, text selection (accent, translucent) */
	vec4_t selectBg;    /* selected list row (neutral); UIK_SelectRow adds the accent mark */
	vec4_t buttonBg;    /* button fill (accent, translucent) */
	vec4_t buttonHotBg; /* button fill under the mouse */
	vec4_t matchBg;     /* search match background (accent, translucent) */
	vec4_t fieldBg;
	vec4_t warning;
	vec4_t edgeOff;     /* highlight at alpha 0: outlines fade in on hover only */
} uikTheme_t;

extern uikTheme_t uik_theme;
void     UIK_ThemeUpdate(void);         /* once per frame from UIK_BeginFrame */

/*
The next cvar row differs from its default: a mark before its label and its
value in uik_theme.changed. Set right before the row widget, then clear with
qfalse; UIK_BeginFrame clears it too. Kept for later: no screen calls it now.
*/
void     UIK_RowChanged(qboolean changed);
qboolean UIK_IsRowChanged(void);
/* normal, or uik_theme.changed inside a changed row */
const float* UIK_ValueColor(const float* normal);

/* --------------------------------------------------------------------- */
/* drawing                                                               */
/* --------------------------------------------------------------------- */

/* text flags */
#define UIK_ALIGN_LEFT    0x0000
#define UIK_ALIGN_CENTER  0x0001
#define UIK_ALIGN_RIGHT   0x0002
#define UIK_VCENTER       0x0004   /* y is the vertical center */
#define UIK_SHADOW        0x0008
#define UIK_MATCH         0x0010   /* background under the matches of UIK_SetMatch */
#define UIK_NAME          0x0020   /* player name: obeys cg_disableTextEffects */

/* search text that UIK_MATCH texts highlight (case-insensitive); NULL / "" off.
   Cleared every frame by UIK_BeginFrame: set it right before drawing results. */
void     UIK_SetMatch(const char* pattern);

void     UIK_FillRect(float x, float y, float w, float h, const vec4_t color);
void     UIK_Image(qhandle_t shader, float x, float y, float w, float h, const float* color);
void     UIK_ImageST(qhandle_t shader, float x, float y, float w, float h, float s1, float t1, float s2, float t2);
void     UIK_DrawFrame(float x, float y, float w, float h, float t, const vec4_t color);

/* rounded pieces from gfx/2d/hudres/rounded/ui (tools/gen_ui_kit.py): corners stay
   round at any size, the middle strips stretch */
typedef enum
{
	UIK_RR_BUTTON,   /* picks the 14 / 18 / 22 kit by height */
	UIK_RR_FIELD,    /* text field, search, segmented, stepper, chips */
	UIK_RR_ROW,      /* category / selected row */
	UIK_RR_DDROW,    /* dropdown item */
	UIK_RR_PILL,     /* toggle track */
	UIK_RR_LIST,     /* dropdown list, tooltip (9 slices) */
	UIK_RR_PANEL,    /* big frames (9 slices) */
	UIK_RR_BOX,      /* checkbox (one picture) */
	UIK_RR_KNOB,     /* round dot (one picture) */
	UIK_RR_VPILL,    /* vertical pill: scrollbars (3 slices, any height) */
	UIK_RR_COUNT
} uikRound_t;

typedef enum
{
	UIK_ICON_CHECK,
	UIK_ICON_CHEVRON_DOWN,
	UIK_ICON_CHEVRON_UP,
	UIK_ICON_SEARCH,
	UIK_ICON_PLAY,
	UIK_ICON_CHEVRON_RIGHT,
	UIK_ICON_DOT,
	UIK_ICON_CHEVRON_LEFT,          /* small smooth disc (16 px picture) */
	UIK_ICON_CLOSE,
	UIK_ICON_COUNT
} uikIcon_t;

/* fill and/or 1px outline, either color may be NULL */
void     UIK_RoundRect(uikRound_t kind, float x, float y, float w, float h, const float* fill, const float* border);
/* selected list row: neutral background and a 2px accent mark on the left */
void     UIK_SelectRow(float x, float y, float w, float h);
/* the box of the checkbox rows alone (12x12 from x - 1, centered on cy), for custom rows */
void     UIK_CheckBoxMark(uikId_t id, float x, float cy, qboolean checked, qboolean hot);
void     UIK_RoundBlur(uikRound_t kind, float x, float y, float w, float h, float radius, float alpha);
/* glass window as the in-game menu: what is behind it blurred (ui_menuBlur * 2), dark tint, frame */
void     UIK_Window(float x, float y, float w, float h);
void     UIK_Icon(uikIcon_t icon, float x, float y, float w, float h, const float* color);
void     UIK_Text(float x, float y, const char* text, uikTextSize_t size, const vec4_t color, int flags);
float    UIK_TextWidth(const char* text, uikTextSize_t size);
/* exactly as drawn (UIK_TextWidth is at the 640 size and counts ^xRRGGBB digits) */
float    UIK_TextWidthDrawn(const char* text, uikTextSize_t size);
/* player name as drawn with UIK_NAME; flashing text counts as shown, so the width does not jump */
float    UIK_NameWidth(const char* name, uikTextSize_t size);
/* every character as typed, color codes included (text being edited) */
float    UIK_TextWidthRaw(const char* text, uikTextSize_t size);
void     UIK_TextRaw(float x, float y, const char* text, uikTextSize_t size, const vec4_t color, int flags);
float    UIK_TextHeight(uikTextSize_t size);
/* text of all sizes drawn and measured at this scale (< 1: not below 8 high); UIK_BeginFrame sets 1 */
void     UIK_SetTextScale(float scale);
/* draw following text in this OSP font (font preview); -1 back to the menu font */
void     UIK_SetFont(int fontIndex);

/* --------------------------------------------------------------------- */
/* scroll panel                                                          */
/* --------------------------------------------------------------------- */

typedef struct uikPanel_s
{
	uikId_t   id;
	uikRect_t rect;        /* visible area */
	float     scroll;      /* current offset (smoothed) */
	float     target;      /* wanted offset */
	float     contentH;    /* measured on the previous frame */
	float     cursorY;     /* layout cursor, content space */
	qboolean  dragging;
	float     dragOffset;
} uikPanel_t;

/* Panels keep state in the caller's struct (one per screen panel). */
void     UIK_BeginPanel(uikPanel_t* p, const char* id, float x, float y, float w, float h);
/* next row of height h; returns its rect in screen space (may be off-view) */
uikRect_t UIK_PanelRow(uikPanel_t* p, float h);
qboolean UIK_PanelRowVisible(const uikPanel_t* p, const uikRect_t* r);
float    UIK_PanelCursor(const uikPanel_t* p);              /* content y of next row */
void     UIK_PanelScrollTo(uikPanel_t* p, float contentY);  /* smooth */
void     UIK_EndPanel(uikPanel_t* p);

#define UIK_SCROLLBAR_SPACE   8.0f   /* width kept free for the scrollbar */
#define UIK_TABLE_HEADER_H    14.0f  /* UIK_Table: rows start this far below the rect top */

/* --------------------------------------------------------------------- */
/* table                                                                 */
/* --------------------------------------------------------------------- */

#define UIK_TABLE_MAX_COLS    12

/* uikColumn_t.flags */
#define UIK_COL_RIGHT         0x01
#define UIK_COL_CENTER        0x02
#define UIK_COL_NOSORT        0x04
#define UIK_COL_DESC_FIRST    0x08   /* first click sorts descending (players) */
#define UIK_COL_MATCH         0x10   /* UIK_TableCellText: highlight search matches */

typedef struct
{
	const char* title;
	float       width;    /* > 0 fixed, 0 or < 0 flexible (weight = -width, 0 = 1) */
	int         flags;
} uikColumn_t;

typedef void (*uikCellFn_t)(int row, int col, const uikRect_t* cell, qboolean selected, void* user);

typedef struct
{
	/* kept by the caller between frames */
	int      selected;
	int      sortColumn;
	qboolean sortDesc;
	float    scroll;
	float    target;
	qboolean dragging;
	float    dragOffset;
	int      lastPressRow;
	int      lastPressTime;

	/* results of this frame */
	int      activated;     /* row: double click or Enter, else -1 */
	int      clickedRow;    /* row pressed this frame, else -1 */
	int      clickedCol;
	qboolean sortChanged;
} uikTableState_t;

void     UIK_Table(const char* id, const uikRect_t* r, const uikColumn_t* cols, int numCols,
                   int rowCount, float rowH, uikCellFn_t drawCell, void* user, uikTableState_t* st);
void     UIK_TableCellText(const uikRect_t* cell, const char* text, const vec4_t color, int colFlags);

/* --------------------------------------------------------------------- */
/* compact controls                                                      */
/* --------------------------------------------------------------------- */

/* text field with a magnifier and a clear button; qtrue when text changed */
qboolean UIK_SearchField(const char* id, char* buf, int size, const uikRect_t* r, const char* placeholder);
/* equal segments in r; qtrue when *index changed */
qboolean UIK_Segmented(const char* id, const char* const* names, int count, int* index, const uikRect_t* r);
/* toggle chip at x,y (height 14); returns qtrue on click; *outW = its width */
qboolean UIK_Chip(const char* label, qboolean on, float x, float y, float* outW);
/* same, at least minW wide */
qboolean UIK_ChipEx(const char* label, qboolean on, float x, float y, float minW, float* outW);
/* label and a checkbox right of it, ending at rightX (corner of a screen); qtrue on click */
qboolean UIK_CornerCheckbox(const char* label, qboolean on, float rightX, float y, float h);
/* square 14x14 toggle with an icon */
qboolean UIK_IconChip(const char* id, qhandle_t icon, qboolean on, float x, float y, float* outW);
/* "<  text  >" in r; returns -1 / +1 when an arrow was clicked, else 0 */
int      UIK_Stepper(const char* id, const char* text, const uikRect_t* r);

/* one-line cvar controls for header strips (height 14); *outW = width used */
qboolean UIK_InlineCvarCombo(const char* label, const char* cvar, const char* const* values,
                             const char* const* names, int count, int flags, float x, float y, float* outW);
/* label and value box widths of an inline combo (to line several up) */
void     UIK_InlineComboSize(const char* label, const char* const* names, int count, float* labelW, float* valueW);
/* labelW / valueW > 0: use these widths (value boxes of a column line up) */
qboolean UIK_InlineCvarComboEx(const char* label, const char* cvar, const char* const* values,
                               const char* const* names, int count, int flags, float x, float y,
                               float labelW, float valueW, float* outW);
/*
Bitmask row: checkbox (on / off) and the chosen options as text. A click on the
row opens the list of options (as a combo row does), the list stays open while
they are picked. Turned off, the player's own value waits in ui_bef_<cvar>.

A bitmask cvar turns its feature on in different ways:
  - any bit does it, all bits are options:  base 0, active 0
  - some bits do nothing alone:             active = the bits that work
  - one bit is just "on" (not in the list): base = that bit; it goes away when
    one of the replaces options is chosen
*/
typedef struct
{
	int         bit;         /* 0: "All" of a filter, sets the cvar to 0 */
	const char* name;
	int         clears;      /* options that cannot go together with this one */
} uikFlag_t;

typedef struct
{
	const uikFlag_t* flags;
	int              count;
	int              base;
	int              replaces;
	int              active;     /* 0: any value but 0 */
	int              onValue;    /* turned on without a saved value */
	int              alias;      /* value that is read as aliasAs (a preset), 0 - none */
	int              aliasAs;
	qboolean         inverted;   /* a set bit hides its option: all are checked until some are unchecked */
	qboolean         (*forced)(void);   /* NULL, or qtrue: on whatever the value is (another cvar does it); the
	                                       caller handles the box turned off */
	const char*      allName;    /* inverted, UIK_CvarFlagsDropdown: the field text when all are checked,
	                                NULL - "All" */
} uikFlagSet_t;

/* filter: a field with the chosen options that opens their list; right click: 0.
   The set is a plain one (base, active 0), its first option may be "All" (bit 0). */
void     UIK_InlineCvarFilter(const char* cvar, const uikFlagSet_t* set, float x, float y, float w);
/* UIK_CvarDropdown look with a checkbox list of the set; right click: 0.
   Inverted set: all checked by default (0), the field says allName while all are. */
void     UIK_CvarFlagsDropdown(const char* cvar, const uikFlagSet_t* set, const uikRect_t* r);
/* field with the value of the cvar, a click opens the list; qtrue when it was changed */
qboolean UIK_CvarDropdown(const char* cvar, const char* const* values, const char* const* names, int count,
                          const uikRect_t* r);
/* bit == 0: on/off cvar; bit != 0: toggles that bit of the cvar */
qboolean UIK_CvarChip(const char* label, const char* cvar, int bit, float x, float y, float* outW);
qboolean UIK_CvarChipEx(const char* label, const char* cvar, int bit, float x, float y, float minW, float* outW);
/* color swatch (color NULL = default) with optional label; 1 left click, 2 right click */
int      UIK_Swatch(const char* id, const char* label, const float* color, float x, float y, float* outW);

/* modern thin scrollbar on the right edge of view; used by panels and tables */
void     UIK_Scrollbar(uikId_t id, const uikRect_t* view, float contentH,
                       float* scroll, float* target, qboolean* dragging, float* dragOffset);

/* --------------------------------------------------------------------- */
/* widgets                                                               */
/* --------------------------------------------------------------------- */

/* Property rows: label on the left part of r, control on the right part. */
#define UIK_LABEL_FRAC    0.48f

qboolean UIK_Button(const char* label, const uikRect_t* r, uikTextSize_t size);
/* split button: 1 - main part clicked, 2 - a value of cvar was picked from the arrow's list */
int      UIK_SplitButton(const char* label, const char* cvar, const char* const* values, const char* const* names, int count,
                         const uikRect_t* r, uikTextSize_t size);
qboolean UIK_TextButton(const char* label, float x, float y, uikTextSize_t size, int flags, qboolean selected);

/* changed from the default: a dot centered at cx on the row y..y+h; hover - the default
   (defText, "" shows "(empty)"), returns qtrue on a right click over it (reset it then) */
#define UIK_DOT_D         4.0f    /* dot diameter */
#define UIK_DOT_GAP       7.0f    /* dot center: this far left of the control */
qboolean UIK_ChangedDot(float cx, float y, float h, const char* defText);

/* text field; returns qtrue when the text changed */
qboolean UIK_TextField(const char* id, char* buf, int size, const uikRect_t* r, const char* placeholder);

/* cvar-bound rows; return qtrue when the cvar was changed */
#define UIK_CVF_LATCH     0x0001   /* mark: applies after a restart */
#define UIK_CVF_INT       0x0002   /* slider writes integers */
#define UIK_CVF_SIGN      0x0004   /* checkbox: checked = value < 0, toggles the sign */

qboolean UIK_CvarCheckbox(const char* label, const char* cvar, const char* offValue, const char* onValue, int flags, const uikRect_t* r);
/* no cvar: qtrue when *out is a new value, *reset on a right click */
qboolean UIK_ValueSlider(const char* label, uikId_t id, float value, float min, float max, float step, int flags,
                         const uikRect_t* r, float* out, qboolean* reset);
qboolean UIK_CvarSlider(const char* label, const char* cvar, float min, float max, float step, int flags, const uikRect_t* r, const beuiSettingExtraTraits_t* traits);
/* one number of a "W H" size cvar (one number = both); part 0 - W, 1 - H */
qboolean UIK_CvarSizeSlider(const char* label, const char* cvar, int part, float min, float max, float step, int flags, const uikRect_t* r);
qboolean UIK_CvarCombo(const char* label, const char* cvar, const char* const* values, const char* const* names, int count, int flags, const uikRect_t* r);
/* the same; the list has play buttons (Right on the keyboard): sample() tells if the value has
   a sound and plays it with play set */
typedef qboolean (*uikSample_t)(const char* cvar, const char* value, qboolean play);
qboolean UIK_CvarComboSample(const char* label, const char* cvar, const char* const* values, const char* const* names,
                             int count, int flags, uikSample_t sample, const uikRect_t* r);
qboolean UIK_CvarText(const char* label, const char* cvar, int maxLen, int flags, const uikRect_t* r);
/* key binding row: click / Enter waits for a key, right click - default key, BACKSPACE clears */
qboolean UIK_BindRow(const char* label, const char* command, int defaultKey, const uikRect_t* r);
/* unbinds every key of command and binds defaultKey (<= 0: none) */
void     UIK_BindSetDefault(const char* command, int defaultKey);
/* key capture (uik_core.c): the next key pressed goes to the row id */
void     UIK_BeginKeyCapture(uikId_t id);
void     UIK_EndKeyCapture(void);
qboolean UIK_KeyCapturing(uikId_t id);
int      UIK_TakeCapturedKey(uikId_t id);
qboolean UIK_ActionRow(const char* label, const char* buttonText, const uikRect_t* r);
/* label, value text in the control part and a small button on the right; qtrue on click */
qboolean UIK_ValueActionRow(const char* label, const char* valueText, const char* buttonText, const uikRect_t* r);
qboolean UIK_FlagsOn(const uikFlagSet_t* set, int v);
qboolean UIK_FlagsHas(const uikFlagSet_t* set, int v, int index);
int      UIK_FlagsToggle(const uikFlagSet_t* set, int v, int index);
int      UIK_FlagsTurnOn(const uikFlagSet_t* set, int v, int saved);
qboolean UIK_CvarFlags(const char* label, const char* cvar, const uikFlagSet_t* set, int flags, const uikRect_t* r);
qboolean UIK_CvarBitSwitch(const char* label, const char* cvar, int bit, int flags, const uikRect_t* r);
qboolean UIK_CvarFont(const char* label, const char* cvar, const uikRect_t* r);

const char* UIK_Traits_AliasFor(const beuiSettingExtraTraits_t* traits, const char* value);
const char* UIK_Traits_UnitsFor(const beuiSettingExtraTraits_t* traits, float value, float *prettyValue, float *quantity);

float UIK_ParseAccordingToTraits(const beuiSettingExtraTraits_t* traits, const char* value);

/*
Modal HSV color picker. done() gets "rrggbb" and the OSP color code
(0-9, a-z) if one was picked from the palette and not changed, else 0.
*/
typedef void (*uikColorDone_t)(const char* hex6, char code, void* user);
void     UIK_ColorPickerOpen(const char* title, const vec4_t initial, uikColorDone_t done, void* user);
/* same, the picker's right edge at rightEdge (keeps what is right of it visible) */
void     UIK_ColorPickerOpenAt(const char* title, const vec4_t initial, uikColorDone_t done, void* user, float rightEdge);
/* after opening: the codes it offers, UIK_CLR_PALETTE / UIK_CLR_OSP, 0 usual */
void     UIK_ColorPickerSetPalette(int flags);
/*
after opening: live mode. preview gets every new color while it is picked
(not added to recent), cancel is called when the picker closes without Apply
(Cancel, Escape, click outside) so the caller can restore the old value.
The screen behind is shaded less, the result is seen on it.
*/
typedef void (*uikColorCancel_t)(void* user);
void     UIK_ColorPickerSetLive(uikColorDone_t preview, uikColorCancel_t cancel);
qboolean UIK_ColorPickerActive(void);
/*
Cvar writes of the widgets and of the settings screens. They call
trap_Cvar_Set and then the hook (be_ui: menu overrides, beui_overrides.c)
with the value the engine keeps.
*/
typedef void (*uikCvarHook_t)(const char* name, const char* value);
void     UIK_SetCvarHook(uikCvarHook_t hook);
void     UIK_CvarSet(const char* name, const char* value);
void     UIK_CvarSetValue(const char* name, float value);
/* trap_Cvar_Reset; the hook gets value NULL (reset to the default) */
void     UIK_CvarReset(const char* name);

/*
Latched cvars (r_mode, in_joystick, CVAR_LATCH of cgame): the engine keeps the
old value until a restart, so the row would not change on a click or a reset.
The hook returns the default of a latched cvar, NULL for the others; a value
written to such a cvar through UIK_CvarSet / SetValue / Reset is read back by
UIK_CvarStringBuffer / UIK_CvarValue until the engine has it. Out of uik_core.c
the trap reads of the menu go through them (macros below).
*/
typedef const char* (*uikLatchedHook_t)(const char* name);
void     UIK_SetLatchedHook(uikLatchedHook_t hook);
void     UIK_CvarStringBuffer(const char* name, char* buffer, int bufsize);
float    UIK_CvarValue(const char* name);
#ifndef UIK_RAW_CVARS
#define trap_Cvar_VariableStringBuffer UIK_CvarStringBuffer
#define trap_Cvar_VariableValue        UIK_CvarValue
#endif
/* key bindings of the bind rows: trap_Key_SetBinding and then the hook (command "" - unbound) */
typedef void (*uikBindHook_t)(int key, const char* command);
void     UIK_SetBindHook(uikBindHook_t hook);
void     UIK_KeySetBinding(int key, const char* command);

/* yes / no box over the current screen; action gets the answer */
void     UIK_ConfirmOpen(const char* question, void (*action)(qboolean yes));
/* own button labels (NULL: YES / NO); cancelable: Escape / click outside close without an answer */
void     UIK_ConfirmOpenEx(const char* question, const char* yesLabel, const char* noLabel,
                           void (*action)(qboolean yes), qboolean cancelable);
qboolean UIK_ConfirmActive(void);
/* a list of a switch row is open */
qboolean UIK_DropdownActive(void);
/* color being picked right now (live, before OK); qfalse when closed */
qboolean UIK_ColorPickerCurrent(vec4_t out);

/*
Color row: label, color strip, swatch (color NULL = engine default), value text.
The strip is black, white and then the hue circle; a hue keeps the saturation
and brightness of the color. Left / Right do the same. It is left out when the row is too narrow.
UIK_CLR_PALETTE: the strip is made of the text color codes (cvars that keep one code).
UIK_CLR_OSP: the codes mean the OSP model / rail palette (picker only, the strip has no codes).
Returns UIK_CLR_*; picked by the strip: hex6 / code to store are in *pick.
*/
#define UIK_CLR_NONE      0
#define UIK_CLR_OPEN      1     /* left click / Enter: open the picker */
#define UIK_CLR_RESET     2     /* right click: default */
#define UIK_CLR_PICKED    3     /* strip: store *pick */
#define UIK_CLR_TOUCHED   4     /* strip pressed, the color is the same: nothing to store */

#define UIK_CLR_PALETTE   0x0001
#define UIK_CLR_OSP       0x0002

/* text color codes: ^b ^f ^n ^x are effects */
#define UIK_CHAT_CODES    "0123456789acdeghijklmopqrstuvwyz"

typedef struct
{
	char hex[7];
	char code;                  /* palette code, 0 - use hex */
} uikColorPick_t;

int      UIK_ColorRow(const char* label, const float* color, const char* valueText, int flags,
                      uikColorPick_t* pick, const uikRect_t* r);
/* palette code closest to the color */
char     UIK_NearestPaletteCode(const vec4_t color);

#endif
