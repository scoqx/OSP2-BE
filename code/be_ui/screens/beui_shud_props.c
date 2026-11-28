/*
===========================================================================
beui_shud_props.c - SuperHUD editor: properties of the selected elements

The values are those of the primary element (the last selected), a change goes to
all selected. A bar on the left of a row: the element has the value itself; without
it the value comes from !default or is not set. Right click: take it off.
===========================================================================
*/

#include "beui_shud_ui.h"

typedef enum
{
	SHEG_POSITION,
	SHEG_TEXT,
	SHEG_COLORS,
	SHEG_BACK,
	SHEG_BORDER,
	SHEG_IMAGE,
	SHEG_BAR,
	SHEG_OTHER,
	SHEG_FADE,
	SHEG_COUNT
} sheGroup_t;

/*
A group with a gate has a switch in its title: off, the game does not draw what the
group sets (no fill, no border, no fade) and its rows are not shown.
*/
typedef struct
{
	const char* name;
	int         gate;        /* SHP_*, -1 none */
} sheGroupInfo_t;

static const sheGroupInfo_t she_groups[SHEG_COUNT] =
{
	{ "Position", -1 },
	{ "Text", -1 },
	{ "Colors", -1 },
	{ "Background", SHP_FILL },
	{ "Border", SHP_BORDER },
	{ "Image", -1 },
	{ "Bar", -1 },
	{ "Other", -1 },
	{ "Fade out", SHP_FADE },
};

typedef enum
{
	SHEW_NUMS,       /* number cells */
	SHEW_LETTER,     /* up to 3 letters: segments, more: a list */
	SHEW_ANCHOR,     /* 3x3 dots: prop is the H letter, prop + 1 the V one */
	SHEW_FLAG,
	SHEW_STRING,
	SHEW_FONT,
	SHEW_COLOR,      /* with the type: RGBA, team, enemy, item */
	SHEW_RGBA        /* four numbers */
} sheWidget_t;

/* sheRow_t.flags */
#define SHR_CORE     1   /* shown when not set too; the other rows not set wait under "+ N more" */

#define KM(k)        (1 << (k))
#define KM_ALL       0xffff
#define KM_TEXTS     (KM(SHK_TEXT) | KM(SHK_LIST) | KM(SHK_DECOR) | KM(SHK_DEFAULT))
#define KM_IMAGES    (KM(SHK_ICON) | KM(SHK_BAR) | KM(SHK_LIST) | KM(SHK_DECOR) | KM(SHK_DEFAULT))
#define KM_BARS      (KM(SHK_BAR) | KM(SHK_DECOR) | KM(SHK_LIST) | KM(SHK_DEFAULT))
#define KM_SETONLY   0                       /* only when the element has it */

typedef struct
{
	int         prop;
	sheGroup_t  group;
	sheWidget_t widget;
	const char* label;
	int         kinds;       /* KM(): shown for these */
	const char* cells;       /* SHEW_NUMS: a letter for each number */
	const char* const* names;    /* SHEW_LETTER: of shm_props[].letters */
	float       step;
	float       def;         /* number not set */
	int         flags;       /* SHR_* */
} sheRow_t;

static const char* const she_alignH[] = { "Left", "Center", "Right" };
static const char* const she_alignV[] = { "Top", "Center", "Bottom" };
static const char* const she_dir[]    = { "Left to right", "Right to left", "Top to bottom", "Bottom to top" };
static const char* const she_team[]   = { "Blue", "Red", "Neutral", "Own", "Enemy" };

static const sheRow_t she_rows[] =
{
	{ SHP_RECT, SHEG_POSITION, SHEW_NUMS, "", KM_ALL, "XYWH", NULL, 1, 0, SHR_CORE },
	{ SHP_ALIGNH, SHEG_POSITION, SHEW_ANCHOR, "Align in rect", KM_TEXTS | KM(SHK_BAR), NULL, she_alignH, 0, 0, SHR_CORE },

	{ SHP_FONT, SHEG_TEXT, SHEW_FONT, "Font", KM_TEXTS, NULL, NULL, 0, 0, SHR_CORE },
	{ SHP_FONTSIZE, SHEG_TEXT, SHEW_NUMS, "Size", KM_TEXTS, "WH", NULL, 1, 0, SHR_CORE },
	{ SHP_TEXTALIGN, SHEG_TEXT, SHEW_LETTER, "Align", KM_TEXTS, NULL, she_alignH, 0, 0, SHR_CORE },
	{ SHP_TEXTSTYLE, SHEG_TEXT, SHEW_NUMS, "Style (1 shadow)", KM_TEXTS, " ", NULL, 1, 0 },
	{ SHP_MAXCHARS, SHEG_TEXT, SHEW_NUMS, "Max characters", KM_TEXTS, " ", NULL, 1, 0 },
	{ SHP_MONOSPACE, SHEG_TEXT, SHEW_FLAG, "Monospace", KM_TEXTS, NULL, NULL, 0, 0 },
	{ SHP_TEXT, SHEG_TEXT, SHEW_STRING, "Text", KM_TEXTS, NULL, NULL, 0, 0 },
	{ SHP_TEXTOFFSET, SHEG_TEXT, SHEW_NUMS, "Offset", KM_TEXTS, "XY", NULL, 1, 0 },

	{ SHP_COLOR, SHEG_COLORS, SHEW_COLOR, "Color", KM_ALL, NULL, NULL, 0, 0, SHR_CORE },
	{ SHP_COLOR2, SHEG_COLORS, SHEW_COLOR, "Color 2", KM_ALL, NULL, NULL, 0, 0 },
	{ SHP_SHADOWCOLOR, SHEG_COLORS, SHEW_RGBA, "Shadow", KM_TEXTS, NULL, NULL, 0, 0 },
	{ SHP_HLCOLOR, SHEG_COLORS, SHEW_RGBA, "Highlight", KM(SHK_LIST), NULL, NULL, 0, 0, SHR_CORE },
	{ SHP_HLSIZE, SHEG_COLORS, SHEW_NUMS, "Highlight size", KM(SHK_LIST), " ", NULL, 1, 0 },

	/* fill: the switch of the group */
	{ SHP_BGCOLOR, SHEG_BACK, SHEW_COLOR, "Color", KM_ALL, NULL, NULL, 0, 0, SHR_CORE },
	{ SHP_BGCOLOR2, SHEG_BACK, SHEW_COLOR, "Color 2", KM_BARS, NULL, NULL, 0, 0 },
	{ SHP_MARGINS, SHEG_BACK, SHEW_NUMS, "Margins", KM_SETONLY, "LTRB", NULL, 1, 0 },

	{ SHP_BORDER, SHEG_BORDER, SHEW_NUMS, "Width", KM_ALL, "LTRB", NULL, 1, 0, SHR_CORE },
	{ SHP_BORDERCOLOR, SHEG_BORDER, SHEW_COLOR, "Color", KM_ALL, NULL, NULL, 0, 0, SHR_CORE },
	{ SHP_BORDERCOLOR2, SHEG_BORDER, SHEW_COLOR, "Color 2", KM_BARS, NULL, NULL, 0, 0 },

	{ SHP_IMAGE, SHEG_IMAGE, SHEW_STRING, "Image", KM_IMAGES, NULL, NULL, 0, 0, SHR_CORE },
	{ SHP_IMAGE2, SHEG_IMAGE, SHEW_STRING, "Image 2", KM_BARS, NULL, NULL, 0, 0 },
	{ SHP_IMAGEALIGNH, SHEG_IMAGE, SHEW_ANCHOR, "Align", KM_IMAGES, NULL, she_alignH, 0, 0, SHR_CORE },
	{ SHP_IMAGETC, SHEG_IMAGE, SHEW_NUMS, "Part", KM(SHK_DECOR), "LTRB", NULL, 0.01f, 0 },

	{ SHP_DIRECTION, SHEG_BAR, SHEW_LETTER, "Direction", KM_BARS, NULL, she_dir, 0, 0, SHR_CORE },
	{ SHP_DOUBLEBAR, SHEG_BAR, SHEW_FLAG, "Double bar", KM(SHK_BAR) | KM(SHK_DEFAULT), NULL, NULL, 0, 0 },
	{ SHP_WEAPONMAX, SHEG_BAR, SHEW_STRING, "Max ammo", KM(SHK_BAR), NULL, NULL, 0, 0 },

	{ SHP_STYLE, SHEG_OTHER, SHEW_NUMS, "Style", KM_ALL, " ", NULL, 1, 0 },
	{ SHP_TIME, SHEG_OTHER, SHEW_NUMS, "Show time, ms", KM_TEXTS | KM(SHK_ICON), " ", NULL, 100, 0 },
	{ SHP_ITTEAM, SHEG_OTHER, SHEW_LETTER, "Item team", KM_SETONLY, NULL, she_team, 0, 0 },
	{ SHP_MODEL, SHEG_OTHER, SHEW_STRING, "Model", KM_SETONLY, NULL, NULL, 0, 0 },
	{ SHP_ANGLES, SHEG_OTHER, SHEW_NUMS, "Angles", KM_SETONLY, "PYRE", NULL, 1, 0 },
	{ SHP_OFFSET, SHEG_OTHER, SHEW_NUMS, "Offset", KM_SETONLY, "XYZ", NULL, 1, 0 },

	{ SHP_FADE, SHEG_FADE, SHEW_RGBA, "Fade to", KM_TEXTS | KM(SHK_ICON), NULL, NULL, 0, 0, SHR_CORE },
	{ SHP_FADEDELAY, SHEG_FADE, SHEW_NUMS, "Fade time, ms", KM_TEXTS | KM(SHK_ICON), " ", NULL, 100, 0, SHR_CORE },
};

/* --------------------------------------------------------------------- */
/* values                                                                */
/* --------------------------------------------------------------------- */

/* widgets bound to a cvar work on one of these; a change of it from outside is a change of the property */
#define SHE_SCRATCH   (SHP_COUNT * 2)

static char     she_synced[SHE_SCRATCH][96];
static qboolean she_syncedSet[SHE_SCRATCH];

static struct
{
	uikId_t  id;                 /* number cell being edited */
	int      elem;               /* of this element */
	char     buf[24];
	uikId_t  scrub;              /* ... or dragged by its letter */
	float    scrubStart;
	float    scrubX;
	int      pickProp;           /* color being picked, -1 none */
	int      pickKey;            /* undo key of all its changes */
	qboolean pickChanged;
	char     pickLast[8];
	qboolean visOpen;
	qboolean closed[SHEG_COUNT];   /* group folded by its title */
	qboolean more[SHEG_COUNT];     /* rows not set are shown too */
} shp;

void SHE_PropsReset(void)
{
	memset(&shp, 0, sizeof(shp));
	memset(she_syncedSet, 0, sizeof(she_syncedSet));
	shp.pickProp = -1;
}

/* name of the cvar; qtrue: the widget changed it, the new value is in out */
static qboolean SHE_Scratch(int slot, const char* cur, char* cvar, int cvarSize, char* out, int outSize)
{
	Com_sprintf(cvar, cvarSize, "ui_she%d", slot);
	trap_Cvar_VariableStringBuffer(cvar, out, outSize);
	if (she_syncedSet[slot] && strcmp(out, she_synced[slot]))
	{
		Q_strncpyz(she_synced[slot], out, sizeof(she_synced[slot]));
		return qtrue;
	}
	if (!she_syncedSet[slot] || strcmp(cur, she_synced[slot]))
	{
		trap_Cvar_Set(cvar, cur);
		Q_strncpyz(she_synced[slot], cur, sizeof(she_synced[slot]));
		she_syncedSet[slot] = qtrue;
	}
	return qfalse;
}

/* a right click made the widget reset its cvar: not a change */
static void SHE_ScratchRestore(int slot, const char* cvar)
{
	trap_Cvar_Set(cvar, she_synced[slot]);
}

static qboolean SHE_RightClick(const uikRect_t* r)
{
	return (UIK_MousePressed(1) && UIK_MouseX() >= r->x && UIK_MouseX() < r->x + r->w && UIK_MouseY() >= r->y &&
	        UIK_MouseY() < r->y + r->h && UIK_PointInClip(UIK_MouseX(), UIK_MouseY())) ? qtrue : qfalse;
}

/* quotes are of the config, not of the value */
static void SHE_Unquote(char* s)
{
	int len = strlen(s);

	if (len >= 2 && s[0] == '"' && s[len - 1] == '"')
	{
		memmove(s, s + 1, len - 2);
		s[len - 2] = 0;
	}
}

/* --------------------------------------------------------------------- */
/* widgets                                                               */
/* --------------------------------------------------------------------- */

static void SHE_OwnMark(const uikRect_t* r, qboolean own)
{
	if (own)
	{
		UIK_FillRect(r->x + 3.0f, r->y + 3.0f, 1.5f, r->h - 6.0f, uik_theme.accent);
	}
}

/*
Letter and field. The field is typed into, the letter is dragged sideways (Shift: ten
times as fast). Returns qtrue with *out when the value changed.
*/
static qboolean SHE_NumCell(uikId_t id, const char* letter, float value, qboolean has, const uikRect_t* r, float step,
                            float* out)
{
	uikRect_t grab;
	uikRect_t field;
	uikId_t   scrubId = id ^ 0x3c6ef372u;
	char      text[24];
	float     lw = letter[0] == ' ' ? 0.0f : 10.0f;
	int       result;
	qboolean  changed = qfalse;

	grab.x = r->x;
	grab.y = r->y;
	grab.w = lw;
	grab.h = r->h;
	field.x = r->x + lw;
	field.y = r->y + 1.0f;
	field.w = r->w - lw;
	field.h = r->h - 2.0f;

	if (lw > 0.0f)
	{
		if (UIK_Press(scrubId, &grab, 0))
		{
			shp.scrub = scrubId;
			shp.scrubStart = value;
			shp.scrubX = UIK_MouseX();
		}
		if (shp.scrub == scrubId)
		{
			if (UIK_IsActive(scrubId) && UIK_MouseDown(0))
			{
				float d = (float)(int)((UIK_MouseX() - shp.scrubX) / 2.0f);
				float v = shp.scrubStart + d * step * (trap_Key_IsDown(K_SHIFT) ? 10.0f : 1.0f);

				if (v != value)
				{
					*out = v;
					changed = qtrue;
				}
			}
			else
			{
				shp.scrub = 0;
			}
		}
		UIK_Text(grab.x + 1.0f, grab.y + grab.h * 0.5f, letter, UIK_TEXT_SMALL,
		         UIK_HOT(UIK_IsHot(scrubId) || shp.scrub == scrubId, uik_theme.textDim), UIK_VCENTER);
	}

	if (has)
	{
		SHD_Num(value, text, sizeof(text));
	}
	else
	{
		text[0] = 0;
	}
	UIK_NavItemText(id, &field);
	if (shp.id != id)
	{
		if (UIK_HasFocus(id))
		{
			shp.id = id;
			shp.elem = she.primary;
			Q_strncpyz(shp.buf, text, sizeof(shp.buf));
		}
	}
	else if (!UIK_HasFocus(id) && !UIK_IsActive(id))
	{
		/* left without Enter: take what was typed, as a spreadsheet does */
		shp.id = 0;
		if (shp.elem == she.primary && shp.buf[0] && strcmp(shp.buf, text))
		{
			*out = atof(shp.buf);
			return qtrue;
		}
	}
	if (shp.id == id)
	{
		result = UIK_EditText(id, shp.buf, sizeof(shp.buf), &field, NULL);
		if (result & UIK_EDIT_ENTER)
		{
			UIK_SetFocus(0);
			shp.id = 0;
			if (shp.buf[0])
			{
				*out = atof(shp.buf);
				changed = qtrue;
			}
		}
	}
	else
	{
		UIK_EditText(id, text, sizeof(text), &field, has ? NULL : "-");
		if (UIK_HasFocus(id))
		{
			shp.id = id;
			shp.elem = she.primary;
			Q_strncpyz(shp.buf, text, sizeof(shp.buf));
		}
	}
	return changed;
}

static void SHE_RowNums(const sheRow_t* row, const char* cur, qboolean has, qboolean own)
{
	float     v[4];
	char      value[96];
	char      num[24];
	char      letter[2];
	uikRect_t r;
	uikRect_t cell;
	int       n = strlen(row->cells);
	int       have;
	int       i;
	int       k;
	int       lines = (n + 1) / 2;
	float     out;

	for (i = 0; i < 4; i++)
	{
		v[i] = row->def;
	}
	have = has ? SHD_Floats(cur, v, n) : 0;
	if (row->prop == SHP_FONTSIZE && have == 1)
	{
		v[1] = v[0];
		have = 2;
	}

	for (i = 0; i < lines; i++)
	{
		r = UIK_PanelRow(&she.props, SHE_ROW_H);
		if (!UIK_PanelRowVisible(&she.props, &r))
		{
			continue;
		}
		if (SHE_RightClick(&r))
		{
			SHE_Apply(row->prop, NULL);
			return;
		}
		SHE_OwnMark(&r, own);
		if (!i && row->label[0])
		{
			UIK_Text(r.x + 8.0f, r.y + r.h * 0.5f, row->label, UIK_TEXT_NORMAL, uik_theme.text, UIK_VCENTER);
		}
		for (k = 0; k < 2 && i * 2 + k < n; k++)
		{
			float x0 = row->label[0] ? r.x + r.w * UIK_LABEL_FRAC : r.x + 8.0f;
			float w = (r.x + r.w - 4.0f - x0 - 6.0f) * 0.5f;
			int   c = i * 2 + k;

			cell.x = x0 + k * (w + 6.0f);
			cell.y = r.y;
			cell.w = n == 1 ? r.x + r.w - 4.0f - x0 : w;
			cell.h = r.h;
			letter[0] = row->cells[c];
			letter[1] = 0;
			UIK_PushIdInt(row->prop * 8 + c);
			if (SHE_NumCell(UIK_Id("num"), letter, v[c], c < have ? qtrue : qfalse, &cell, row->step, &out))
			{
				int m;

				v[c] = out;
				value[0] = 0;
				for (m = 0; m < n; m++)
				{
					SHD_Num(v[m], num, sizeof(num));
					if (m)
					{
						Q_strcat(value, sizeof(value), " ");
					}
					Q_strcat(value, sizeof(value), num);
				}
				SHE_Apply(row->prop, value);
			}
			UIK_PopId();
		}
	}
}

static void SHE_RowLetter(const sheRow_t* row, const char* cur, qboolean has, qboolean own)
{
	static char        letters[SHP_COUNT][6][2];
	static const char* values[SHP_COUNT][6];
	static const char* names[SHP_COUNT][6];
	const char*        l = shm_props[row->prop].letters;
	char               cvar[16];
	char               now[96];
	char               upper[2];
	uikRect_t          r;
	int                n = strlen(l);
	int                i;

	r = UIK_PanelRow(&she.props, SHE_ROW_H);
	if (!UIK_PanelRowVisible(&she.props, &r))
	{
		return;
	}
	values[row->prop][0] = "";
	names[row->prop][0] = "Default";
	for (i = 0; i < n; i++)
	{
		letters[row->prop][i][0] = l[i];
		letters[row->prop][i][1] = 0;
		values[row->prop][i + 1] = letters[row->prop][i];
		names[row->prop][i + 1] = row->names[i];
	}
	upper[0] = has ? cur[0] : 0;
	upper[1] = 0;
	if (upper[0] >= 'a' && upper[0] <= 'z')
	{
		upper[0] -= 'a' - 'A';
	}
	if (SHE_Scratch(row->prop, upper, cvar, sizeof(cvar), now, sizeof(now)))
	{
		SHE_Apply(row->prop, now[0] ? now : NULL);
	}
	UIK_CvarCombo(row->label, cvar, values[row->prop], names[row->prop], n + 1, 0, &r);
	if (SHE_RightClick(&r))
	{
		SHE_ScratchRestore(row->prop, cvar);
		SHE_Apply(row->prop, NULL);
	}
	SHE_OwnMark(&r, own);
}

/* index of the letter of cur in letters (any case), -1 none */
static int SHE_LetterIndex(const char* letters, const char* cur, qboolean has)
{
	int c = has ? cur[0] : 0;
	int i;

	if (c >= 'a' && c <= 'z')
	{
		c -= 'a' - 'A';
	}
	for (i = 0; c && letters[i]; i++)
	{
		if (letters[i] == c)
		{
			return i;
		}
	}
	return -1;
}

static void SHE_ApplyLetter(int prop, int index)
{
	char value[2];

	value[0] = shm_props[prop].letters[index];
	value[1] = 0;
	SHE_Apply(prop, value);
}

/* up to three letters: segments, none lit when not set; right click takes it off */
static void SHE_RowSegments(const sheRow_t* row, const char* cur, qboolean has, qboolean own)
{
	const char* l = shm_props[row->prop].letters;
	uikRect_t   r;
	uikRect_t   c;
	int         index = SHE_LetterIndex(l, cur, has);

	r = UIK_PanelRow(&she.props, SHE_ROW_H);
	if (!UIK_PanelRowVisible(&she.props, &r))
	{
		return;
	}
	if (SHE_RightClick(&r))
	{
		SHE_Apply(row->prop, NULL);
		return;
	}
	UIK_Text(r.x + 8.0f, r.y + r.h * 0.5f, row->label, UIK_TEXT_NORMAL, uik_theme.text, UIK_VCENTER);
	c.x = r.x + r.w * UIK_LABEL_FRAC;
	c.y = r.y + 1.0f;
	c.w = r.x + r.w - 4.0f - c.x;
	c.h = r.h - 2.0f;
	UIK_PushIdInt(row->prop);
	if (UIK_Segmented("seg", row->names, strlen(l), &index, &c))
	{
		SHE_ApplyLetter(row->prop, index);
	}
	UIK_PopId();
	SHE_OwnMark(&r, own);
}

/*
Two letters as one 3x3 of dots: the H one (prop) picks the column, the V one
(prop + 1) the row. A letter that is not set lights its whole line dimly.
*/
#define SHE_ANCHOR_H     35.0f
#define SHE_ANCHOR_CELL  10.0f

static void SHE_RowAnchor(const sheRow_t* row)
{
	char      cur[96];
	qboolean  inh;
	qboolean  hasH;
	qboolean  hasV;
	qboolean  own;
	uikRect_t r;
	uikRect_t c;
	uikId_t   id;
	float     gx;
	float     gy;
	int       hi;
	int       vi;
	int       h;
	int       v;

	hasH = SHD_Get(she.primary, row->prop, cur, sizeof(cur), &inh);
	own = (hasH && !inh) ? qtrue : qfalse;
	hi = SHE_LetterIndex(shm_props[row->prop].letters, cur, hasH);
	hasV = SHD_Get(she.primary, row->prop + 1, cur, sizeof(cur), &inh);
	own = (own || (hasV && !inh)) ? qtrue : qfalse;
	vi = SHE_LetterIndex(shm_props[row->prop + 1].letters, cur, hasV);

	r = UIK_PanelRow(&she.props, SHE_ANCHOR_H);
	if (!UIK_PanelRowVisible(&she.props, &r))
	{
		return;
	}
	if (SHE_RightClick(&r))
	{
		SHE_Apply(row->prop, NULL);
		SHE_Apply(row->prop + 1, NULL);
		return;
	}
	UIK_Text(r.x + 8.0f, r.y + 9.0f, row->label, UIK_TEXT_NORMAL, uik_theme.text, UIK_VCENTER);
	UIK_Text(r.x + 8.0f, r.y + 23.0f,
	         (hi < 0 && vi < 0) ? "Default" : va("%s, %s", hi < 0 ? "-" : she_alignH[hi], vi < 0 ? "-" : she_alignV[vi]),
	         UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);

	gx = r.x + r.w * UIK_LABEL_FRAC;
	gy = r.y + (r.h - 3.0f * SHE_ANCHOR_CELL - 4.0f) * 0.5f;
	UIK_RoundRect(UIK_RR_FIELD, gx, gy, 3.0f * SHE_ANCHOR_CELL + 4.0f, 3.0f * SHE_ANCHOR_CELL + 4.0f, uik_theme.fieldBg,
	              NULL);
	for (v = 0; v < 3; v++)
	{
		for (h = 0; h < 3; h++)
		{
			qboolean     on = (h == hi && v == vi) ? qtrue : qfalse;
			qboolean     half = ((h == hi && vi < 0) || (v == vi && hi < 0)) ? qtrue : qfalse;
			const float* color = on ? uik_theme.accent : half ? uik_theme.value : uik_theme.panelBorder;
			float        d = on ? 8.0f : 4.0f;

			c.x = gx + 2.0f + h * SHE_ANCHOR_CELL;
			c.y = gy + 2.0f + v * SHE_ANCHOR_CELL;
			c.w = c.h = SHE_ANCHOR_CELL;
			id = UIK_Id(va("anchor%d_%d", row->prop, v * 3 + h));
			if (UIK_ClickNav(id, &c))
			{
				SHE_ApplyLetter(row->prop, h);
				SHE_ApplyLetter(row->prop + 1, v);
				trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
			}
			if (UIK_IsHotNav(id) && !on)
			{
				color = uik_theme.highlight;
				d = 6.0f;
			}
			UIK_RoundRect(UIK_RR_KNOB, c.x + (c.w - d) * 0.5f, c.y + (c.h - d) * 0.5f, d, d, color, NULL);
		}
	}
	UIK_TooltipArea(&r, "Click a dot: where the content sits in the rect. Right click: default");
	SHE_OwnMark(&r, own);
}

static void SHE_RowFlag(const sheRow_t* row, qboolean has, qboolean own)
{
	char      cvar[16];
	char      now[96];
	uikRect_t r;

	r = UIK_PanelRow(&she.props, SHE_ROW_H);
	if (!UIK_PanelRowVisible(&she.props, &r))
	{
		return;
	}
	if (SHE_Scratch(row->prop, has ? "1" : "0", cvar, sizeof(cvar), now, sizeof(now)))
	{
		if (!atoi(now) && has && !own)
		{
			SHE_Status("It comes from !default: there is no way to turn it off here");
		}
		SHE_Apply(row->prop, atoi(now) ? "" : NULL);
	}
	UIK_CvarCheckbox(row->label, cvar, "0", "1", 0, &r);
	SHE_OwnMark(&r, own);
}

static void SHE_RowString(const sheRow_t* row, const char* cur, qboolean has, qboolean own)
{
	char      cvar[16];
	char      now[96];
	char      shown[96];
	uikRect_t r;

	r = UIK_PanelRow(&she.props, SHE_ROW_H);
	if (!UIK_PanelRowVisible(&she.props, &r))
	{
		return;
	}
	Q_strncpyz(shown, has ? cur : "", sizeof(shown));
	SHE_Unquote(shown);
	if (SHE_Scratch(row->prop, shown, cvar, sizeof(cvar), now, sizeof(now)))
	{
		if (!now[0])
		{
			SHE_Apply(row->prop, NULL);
		}
		else if (!SHD_StringOk(now) || strchr(now, '"'))
		{
			SHE_Status("The text can not have ; # { } or quotes");
		}
		else if (row->prop == SHP_WEAPONMAX)
		{
			SHE_Apply(row->prop, now);
		}
		else
		{
			SHE_Apply(row->prop, va("\"%s\"", now));
		}
	}
	UIK_CvarText(row->label, cvar, 63, 0, &r);
	if (SHE_RightClick(&r))
	{
		SHE_Apply(row->prop, NULL);
	}
	SHE_OwnMark(&r, own);
}

static void SHE_RowFont(const sheRow_t* row, const char* cur, qboolean has, qboolean own)
{
	char        cvar[16];
	char        now[96];
	char        name[96];
	uikRect_t   r;
	int         index = -1;
	const char* font;

	r = UIK_PanelRow(&she.props, SHE_ROW_H);
	if (!UIK_PanelRowVisible(&she.props, &r))
	{
		return;
	}
	if (has)
	{
		Q_strncpyz(name, cur, sizeof(name));
		SHE_Unquote(name);
		index = (name[0] >= '0' && name[0] <= '9') ? atoi(name) : UI_FontIndexFromName(name);
	}
	if (index < 0)
	{
		index = UI_FontIndexFromName("sansman");
	}
	if (SHE_Scratch(row->prop, va("%d", index), cvar, sizeof(cvar), now, sizeof(now)))
	{
		font = UI_GetFontName(atoi(now));
		if (font)
		{
			SHE_Apply(row->prop, font);
		}
	}
	UIK_CvarFont(row->label, cvar, &r);
	if (SHE_RightClick(&r))
	{
		SHE_ScratchRestore(row->prop, cvar);
		SHE_Apply(row->prop, NULL);
	}
	SHE_OwnMark(&r, own);
}

/* --------------------------------------------------------------------- */
/* colors                                                                */
/* --------------------------------------------------------------------- */

static const char* const she_typeValues[] = { "", "T", "E", "I" };
static const char* const she_typeNames[]  = { "RGB", "Own team", "Enemy", "By value" };

static void SHE_ColorText(const vec4_t c, char* out, int size)
{
	char num[24];
	int  i;

	out[0] = 0;
	for (i = 0; i < 4; i++)
	{
		SHD_Num(c[i], num, sizeof(num));
		if (i)
		{
			Q_strcat(out, size, " ");
		}
		Q_strcat(out, size, num);
	}
}

/* rgb of hex, the opacity stays */
static void SHE_SetHex(int prop, const char* hex)
{
	vec4_t   c;
	vec4_t   old;
	char     cur[96];
	char     value[96];
	qboolean inh;

	Vector4Set(old, 1.0f, 1.0f, 1.0f, 1.0f);
	if (SHD_Get(she.primary, prop, cur, sizeof(cur), &inh))
	{
		SHD_Floats(cur, old, 4);
	}
	if (!BEUI_ParseColor(hex, c))
	{
		return;
	}
	c[3] = old[3];
	SHE_ColorText(c, value, sizeof(value));
	SHE_Apply(prop, value);
}

static void SHE_Picked(const char* hex6, char code, void* user)
{
	(void)code;
	(void)user;
	if (shp.pickProp >= 0)
	{
		she.contKey = shp.pickKey;
		SHE_SetHex(shp.pickProp, hex6);
		she.contKey = 0;
	}
	shp.pickProp = -1;
}

static void SHE_RowColor(const sheRow_t* row, const char* cur, qboolean has, qboolean own, const uikRect_t* panel)
{
	uikColorPick_t pick;
	vec4_t         c;
	char           cvar[16];
	char           now[96];
	char           type[2];
	const char*    text = "-";
	qboolean       rgba = qfalse;
	uikRect_t      r;
	float          out;
	qboolean       reset;
	int            result;

	type[0] = type[1] = 0;
	Vector4Set(c, 1.0f, 1.0f, 1.0f, 1.0f);
	if (has)
	{
		if (row->widget == SHEW_COLOR && cur[0] && strchr("TEIteiI", cur[0]))
		{
			type[0] = cur[0] >= 'a' ? cur[0] - ('a' - 'A') : cur[0];
			text = type[0] == 'T' ? "Own team" : type[0] == 'E' ? "Enemy" : "By value";
		}
		else if (SHD_Floats(cur, c, 4) == 4)
		{
			rgba = qtrue;
			text = "";
		}
	}

	r = UIK_PanelRow(&she.props, SHE_ROW_H);
	if (UIK_PanelRowVisible(&she.props, &r))
	{
		UIK_PushIdInt(row->prop);
		result = UIK_ColorRow(row->label, rgba ? c : NULL, text, 0, &pick, &r);
		UIK_PopId();
		if (result == UIK_CLR_OPEN)
		{
			shp.pickProp = row->prop;
			shp.pickLast[0] = 0;
			shp.pickChanged = qfalse;
			shp.pickKey = ++she.keySeq;
			UIK_ColorPickerOpenAt(row->label, c, SHE_Picked, NULL, panel->x - 6.0f);
		}
		else if (result == UIK_CLR_RESET)
		{
			SHE_Apply(row->prop, NULL);
		}
		else if (result == UIK_CLR_PICKED)
		{
			SHE_SetHex(row->prop, pick.hex);
		}
		SHE_OwnMark(&r, own);
	}
	if (!has)
	{
		return;
	}

	if (rgba)
	{
		r = UIK_PanelRow(&she.props, SHE_ROW_H);
		if (UIK_PanelRowVisible(&she.props, &r))
		{
			if (UIK_ValueSlider("  opacity", UIK_Id(va("alpha%d", row->prop)), c[3], 0.0f, 1.0f, 0.01f, 0, &r, &out, &reset))
			{
				c[3] = out;
				SHE_ColorText(c, now, sizeof(now));
				SHE_Apply(row->prop, now);
			}
		}
	}
	if (row->widget == SHEW_COLOR)
	{
		r = UIK_PanelRow(&she.props, SHE_ROW_H);
		if (UIK_PanelRowVisible(&she.props, &r))
		{
			int slot = SHP_COUNT + row->prop;

			if (SHE_Scratch(slot, type, cvar, sizeof(cvar), now, sizeof(now)))
			{
				SHE_Apply(row->prop, now[0] ? now : "1 1 1 1");
			}
			UIK_CvarCombo("  kind", cvar, she_typeValues, she_typeNames, ARRAY_LEN(she_typeNames), 0, &r);
			if (SHE_RightClick(&r))
			{
				SHE_ScratchRestore(slot, cvar);
			}
		}
	}
}

/* the color of the open picker is shown at once */
static void SHE_LivePick(void)
{
	vec4_t c;
	char   hex[7];

	if (shp.pickProp < 0)
	{
		return;
	}
	if (!UIK_ColorPickerActive() || !UIK_ColorPickerCurrent(c))
	{
		/* closed without OK: what was tried is taken back */
		if (shp.pickChanged)
		{
			SHD_Undo();
		}
		shp.pickProp = -1;
		return;
	}
	UIK_ColorToHex(c, hex);
	if (shp.pickLast[0] && Q_stricmp(hex, shp.pickLast))
	{
		she.contKey = shp.pickKey;
		SHE_SetHex(shp.pickProp, hex);
		shp.pickChanged = qtrue;
	}
	Q_strncpyz(shp.pickLast, hex, sizeof(shp.pickLast));
}

/* --------------------------------------------------------------------- */
/* visflags                                                              */
/* --------------------------------------------------------------------- */

typedef struct
{
	const char* flag;        /* NULL: title */
	const char* label;
	const char* yes;         /* what it does set, and with ! */
	const char* no;
} sheVis_t;

static const sheVis_t she_vis[] =
{
	{ NULL, "When", NULL, NULL },
	{ "im", "Match end", "Shown", "Hidden" },
	{ "spectator", "Spectating", "Shown", "Hidden" },
	{ "dead", "Dead", "Shown", "Hidden" },
	{ "warmup", "Warmup", "Only", "Not" },
	{ "lowhp", "Low health", "Only", "Not" },
	{ "teamonly", "Team games", "Only", "Not" },
	{ "promode", "CPM physics", "Only", "Not" },
	{ "demohide", "Demo", "Hidden", "Only" },
	{ "killcam", "Kill cam", "Shown", "Hidden" },
	{ "showempty", "Empty value", "Shown", "Hidden" },
	{ NULL, "Windows", NULL, NULL },
	{ "scoreshide", "Scoreboard", "Hidden", "Only" },
	{ "bestats", "BE stats", "Only", "Not" },
	{ "enterchat", "Entering chat", "Only", "Not" },
	{ "showchat", "Chat history", "Only", "Not" },
	{ "printui", "PrintUI", "Only", "Not" },
	{ "console", "Console", "Only", "Not" },
	{ "menu", "Menu", "Only", "Not" },
	{ NULL, "Game types", NULL, NULL },
	{ "gt_ffa", "FFA", "Only", "Not" },
	{ "gt_tourney", "1v1", "Only", "Not" },
	{ "gt_tdm", "TDM", "Only", "Not" },
	{ "gt_ctf", "CTF", "Only", "Not" },
	{ "gt_clanarena", "Clan Arena", "Only", "Not" },
	{ "gt_freezetag", "Freeze", "Only", "Not" },
	{ NULL, "Weapon in hand", NULL, NULL },
	{ "gauntlet", "Gauntlet", "Only", "Not" },
	{ "machinegun", "Machinegun", "Only", "Not" },
	{ "shotgun", "Shotgun", "Only", "Not" },
	{ "grenade", "Grenade launcher", "Only", "Not" },
	{ "rocket", "Rocket launcher", "Only", "Not" },
	{ "lightning", "Lightning gun", "Only", "Not" },
	{ "railgun", "Railgun", "Only", "Not" },
	{ "plasma", "Plasma gun", "Only", "Not" },
	{ "bfg", "BFG", "Only", "Not" },
	{ NULL, "Keys +shudkey", NULL, NULL },
	{ "key1show", "Key 1", "Held", "Not held" },
	{ "key2show", "Key 2", "Held", "Not held" },
	{ "key3show", "Key 3", "Held", "Not held" },
	{ "key4show", "Key 4", "Held", "Not held" },
	{ "key5show", "Key 5", "Held", "Not held" },
	{ "key6show", "Key 6", "Held", "Not held" },
	{ "key7show", "Key 7", "Held", "Not held" },
	{ "key8show", "Key 8", "Held", "Not held" },
	{ NULL, "HUD style (cg_shudStyle)", NULL, NULL },
	{ "style1", "Style 1", "Only", "Not" },
	{ "style2", "Style 2", "Only", "Not" },
	{ "style3", "Style 3", "Only", "Not" },
	{ "style4", "Style 4", "Only", "Not" },
};

/* the flag in a list of words: 1, -1 with !, 0 not there. out: the list without it */
static int SHE_VisFind(const char* list, const char* flag, char* out, int size)
{
	char word[32];
	int  state = 0;
	int  i;

	if (out)
	{
		out[0] = 0;
	}
	while (*list)
	{
		while (*list == ' ')
		{
			list++;
		}
		for (i = 0; list[i] && list[i] != ' '; i++)
		{
			if (i < (int)sizeof(word) - 1)
			{
				word[i] = list[i];
			}
		}
		word[i < (int)sizeof(word) - 1 ? i : (int)sizeof(word) - 1] = 0;
		list += i;
		if (!word[0])
		{
			break;
		}
		if (!Q_stricmp(word[0] == '!' ? word + 1 : word, flag))
		{
			state = word[0] == '!' ? -1 : 1;
			continue;
		}
		if (out)
		{
			if (out[0])
			{
				Q_strcat(out, size, " ");
			}
			Q_strcat(out, size, word);
		}
	}
	return state;
}

/*
A flag as a chip, the chips of a title flow in lines. Click: not set, set (accent),
with a ! (warning); right click: not set. What it means is in the tooltip.
*/
#define SHE_CHIP_H    14.0f
#define SHE_CHIP_GAP  3.0f
#define SHE_CHIP_LINE 17.0f

static void SHE_VisChip(const sheVis_t* v, const char* cur, const uikRect_t* c)
{
	char         rest[256];
	vec4_t       bg;
	const float* fill;
	const float* text;
	uikId_t      id;
	qboolean     hot;
	int          state;

	id = UIK_Id(v->flag);
	state = SHE_VisFind(cur, v->flag, rest, sizeof(rest));
	hot = UIK_NavItemH(id, c) || UIK_IsHot(id);
	if (UIK_Click(id, c) || UIK_NavActivate(id) || SHE_RightClick(c))
	{
		/* not set, set, with a ! */
		state = UIK_MousePressed(1) ? 0 : state == 0 ? 1 : state == 1 ? -1 : 0;
		if (state)
		{
			if (rest[0])
			{
				Q_strcat(rest, sizeof(rest), " ");
			}
			Q_strcat(rest, sizeof(rest), state < 0 ? "!" : "");
			Q_strcat(rest, sizeof(rest), v->flag);
		}
		trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		SHE_Apply(SHP_VISFLAGS, rest[0] ? rest : NULL);
		return;
	}
	if (state > 0)
	{
		fill = uik_theme.accentBg;
		text = uik_theme.value;
	}
	else if (state < 0)
	{
		Vector4Copy(uik_theme.warning, bg);
		bg[3] *= 0.22f;
		fill = bg;
		text = uik_theme.warning;
	}
	else
	{
		fill = hot ? uik_theme.rowHover : uik_theme.fieldBg;
		text = uik_theme.textDim;
	}
	UIK_RoundRect(UIK_RR_FIELD, c->x, c->y, c->w, c->h, fill, UIK_EDGE(hot));
	UIK_Text(c->x + c->w * 0.5f, c->y + c->h * 0.5f, v->label, UIK_TEXT_SMALL, UIK_HOT(hot, text),
	         UIK_ALIGN_CENTER | UIK_VCENTER);
	UIK_TooltipAreaNamed(c, v->label,
	                     va("%s. Click: %s / %s / not set", state > 0 ? v->yes : state < 0 ? v->no : "Not set", v->yes, v->no));
}

static void SHE_VisChips(const char* cur)
{
	uikRect_t line;
	uikRect_t c;
	float     x = 0.0f;
	qboolean  open = qfalse;
	int       i;

	memset(&line, 0, sizeof(line));
	for (i = 0; i < ARRAY_LEN(she_vis); i++)
	{
		const sheVis_t* v = &she_vis[i];

		if (!v->flag)
		{
			line = UIK_PanelRow(&she.props, 13.0f);
			if (UIK_PanelRowVisible(&she.props, &line))
			{
				UIK_Text(line.x + 8.0f, line.y + line.h * 0.5f + 1.0f, v->label, UIK_TEXT_SMALL, uik_theme.textDim,
				         UIK_VCENTER);
			}
			open = qfalse;
			continue;
		}
		c.w = UIK_TextWidth(v->label, UIK_TEXT_SMALL) + 10.0f;
		if (!open || x + c.w > line.x + line.w - 6.0f)
		{
			line = UIK_PanelRow(&she.props, SHE_CHIP_LINE);
			x = line.x + 8.0f;
			open = qtrue;
		}
		c.x = x;
		c.y = line.y + (SHE_CHIP_LINE - SHE_CHIP_H) * 0.5f;
		c.h = SHE_CHIP_H;
		x += c.w + SHE_CHIP_GAP;
		if (UIK_PanelRowVisible(&she.props, &line))
		{
			SHE_VisChip(v, cur, &c);
		}
	}
	line = UIK_PanelRow(&she.props, 4.0f);
}

static void SHE_DrawVis(void)
{
	char      cur[256];
	qboolean  inh;
	qboolean  has;
	uikRect_t r;
	uikId_t   id;

	has = SHD_Get(she.primary, SHP_VISFLAGS, cur, sizeof(cur), &inh);
	r = UIK_PanelRow(&she.props, 18.0f);
	if (UIK_PanelRowVisible(&she.props, &r))
	{
		id = UIK_Id("visgroup");
		if (UIK_Click(id, &r))
		{
			shp.visOpen = !shp.visOpen;
		}
		if (SHE_RightClick(&r))
		{
			SHE_Apply(SHP_VISFLAGS, NULL);
		}
		BEUI_DrawGroupTitle("Visibility", &r);
		SHE_OwnMark(&r, (has && !inh) ? qtrue : qfalse);
		UIK_Icon(shp.visOpen ? UIK_ICON_CHEVRON_UP : UIK_ICON_CHEVRON_DOWN, r.x + r.w - 16.0f, r.y + 4.0f, 10.0f, 10.0f,
		         uik_theme.textDim);
		if (has && !shp.visOpen)
		{
			UIK_PushClip(r.x + 84.0f, r.y, r.w - 102.0f, r.h);
			UIK_Text(r.x + 84.0f, r.y + r.h * 0.5f + 1.0f, cur, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
			UIK_PopClip();
		}
	}
	if (!shp.visOpen)
	{
		return;
	}
	SHE_VisChips(has ? cur : "");
}

/* --------------------------------------------------------------------- */
/* panel                                                                 */
/* --------------------------------------------------------------------- */

static void SHE_DrawHead(const uikRect_t* r, float* y)
{
	char        name[64];
	const char* help = "";
	float       x;
	int         def;

	SHD_ElemName(she.primary, name, sizeof(name));
	UIK_PushClip(r->x + 4.0f, r->y, r->w - 8.0f, r->h);
	UIK_Text(r->x + 8.0f, *y + 8.0f, she.selCount > 1 ? va("%d elements", she.selCount) : name, UIK_TEXT_LARGE,
	         uik_theme.title, UIK_VCENTER);
	*y += 18.0f;
	if (shd.elems[she.primary].info >= 0)
	{
		help = shm_elems[shd.elems[she.primary].info].help;
	}
	if (help[0])
	{
		uikRect_t tip;

		UIK_Text(r->x + 8.0f, *y + 5.0f, help, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
		tip.x = r->x;
		tip.y = *y - 16.0f;
		tip.w = r->w;
		tip.h = 26.0f;
		UIK_TooltipAreaNamed(&tip, name, help);
	}
	*y += 14.0f;
	UIK_PopClip();

	x = r->x + 6.0f;
	if (SHE_Button("DUP", &x, *y))
	{
		SHE_Duplicate();
		return;
	}
	if (SHE_Button("DEL", &x, *y))
	{
		SHE_Delete();
		return;
	}
	if (SHE_Button("MIRROR", &x, *y))
	{
		SHE_Mirror();
	}
	def = shd.elems[she.primary].def;
	if (def >= 0 && SHE_Button("DEFAULTS", &x, *y))
	{
		SHE_Select(def, qfalse);
		return;
	}
	*y += 18.0f;
	if (SHE_Kind(she.primary) != SHK_DEFAULT)
	{
		static const char* const labels[] = { "L", "C", "R", "T", "M", "B" };
		int                      i;

		x = r->x + 6.0f;
		for (i = 0; i < ARRAY_LEN(labels); i++)
		{
			if (SHE_Button(labels[i], &x, *y))
			{
				SHE_Align(i);
			}
		}
		UIK_Text(x + 4.0f, *y + 7.0f, she.selCount > 1 ? "align together" : "align to screen", UIK_TEXT_SMALL,
		         uik_theme.textDim, UIK_VCENTER);
		*y += 18.0f;
	}
}

/* --------------------------------------------------------------------- */
/* groups                                                                */
/* --------------------------------------------------------------------- */

/* numbers of the property, 0 when not set */
static int SHE_PropFloats(int prop, float* v, int n)
{
	char     cur[96];
	qboolean inh;

	if (!SHD_Get(she.primary, prop, cur, sizeof(cur), &inh))
	{
		return 0;
	}
	return SHD_Floats(cur, v, n);
}

/*
The gate of a group is on: the game draws what the group sets.
  fill    fill set and bgcolor not transparent
  border  any width but 0 (bordercolor is set with it)
  fade    fade set and fadedelay not 0
A gate that comes from !default is turned off by the value that stops it.
*/
static qboolean SHE_GateOn(int gate, qboolean* own)
{
	char     cur[96];
	float    v[4];
	qboolean inh;
	int      n;
	int      i;

	*own = qfalse;
	if (!SHD_Get(she.primary, gate, cur, sizeof(cur), &inh))
	{
		return qfalse;
	}
	*own = inh ? qfalse : qtrue;
	if (gate == SHP_BORDER)
	{
		n = SHD_Floats(cur, v, 4);
		for (i = 0; i < n; i++)
		{
			if (v[i] != 0.0f)
			{
				return qtrue;
			}
		}
		return qfalse;
	}
	if (gate == SHP_FILL)
	{
		return (SHE_PropFloats(SHP_BGCOLOR, v, 4) == 4 && v[3] <= 0.0f) ? qfalse : qtrue;
	}
	if (gate == SHP_FADE)
	{
		return (SHE_PropFloats(SHP_FADEDELAY, v, 1) == 1 && v[0] <= 0.0f) ? qfalse : qtrue;
	}
	return qtrue;
}

/* on: what the game needs to draw it at once; off: the own value goes, then what stops the inherited one */
static void SHE_GateSet(int gate, qboolean on)
{
	char     cur[96];
	vec4_t   c;
	qboolean inh;
	qboolean own;

	if (on)
	{
		if (gate == SHP_FILL)
		{
			if (!SHD_Get(she.primary, SHP_FILL, cur, sizeof(cur), &inh))
			{
				SHE_Apply(SHP_FILL, "");
			}
			if (SHE_PropFloats(SHP_BGCOLOR, c, 4) == 4 && c[3] <= 0.0f)
			{
				SHE_Apply(SHP_BGCOLOR, NULL);
			}
			if (!SHD_Get(she.primary, SHP_BGCOLOR, cur, sizeof(cur), &inh) ||
			        (SHE_PropFloats(SHP_BGCOLOR, c, 4) == 4 && c[3] <= 0.0f))
			{
				SHE_Apply(SHP_BGCOLOR, "0 0 0 0.5");
			}
		}
		else if (gate == SHP_BORDER)
		{
			SHE_Apply(SHP_BORDER, "1 1 1 1");
			if (!SHD_Get(she.primary, SHP_BORDERCOLOR, cur, sizeof(cur), &inh))
			{
				SHE_Apply(SHP_BORDERCOLOR, "1 1 1 1");
			}
		}
		else
		{
			if (!SHD_Get(she.primary, SHP_FADE, cur, sizeof(cur), &inh))
			{
				/* to the color of the element, transparent */
				Vector4Set(c, 1.0f, 1.0f, 1.0f, 1.0f);
				if (SHD_Get(she.primary, SHP_COLOR, cur, sizeof(cur), &inh))
				{
					SHD_Floats(cur, c, 4);
				}
				c[3] = 0.0f;
				SHE_ColorText(c, cur, sizeof(cur));
				SHE_Apply(SHP_FADE, cur);
			}
			if (SHE_PropFloats(SHP_FADEDELAY, c, 1) == 1 && c[0] <= 0.0f)
			{
				SHE_Apply(SHP_FADEDELAY, NULL);
				if (SHE_PropFloats(SHP_FADEDELAY, c, 1) == 1 && c[0] <= 0.0f)
				{
					SHE_Apply(SHP_FADEDELAY, "1000");
				}
			}
		}
		return;
	}
	SHE_Apply(gate, NULL);
	if (SHE_GateOn(gate, &own))
	{
		if (gate == SHP_BORDER)
		{
			SHE_Apply(SHP_BORDER, "0 0 0 0");
		}
		else if (gate == SHP_FILL)
		{
			SHE_Apply(SHP_BGCOLOR, "0 0 0 0");
		}
		else
		{
			SHE_Apply(SHP_FADEDELAY, "0");
		}
	}
}

/* value of the row; an anchor has one when either of its letters is set */
static qboolean SHE_RowValue(const sheRow_t* row, char* cur, int size, qboolean* own)
{
	char     other[96];
	qboolean inh;
	qboolean has;
	qboolean has2;

	has = SHD_Get(she.primary, row->prop, cur, size, &inh);
	*own = (has && !inh) ? qtrue : qfalse;
	if (row->widget == SHEW_ANCHOR)
	{
		has2 = SHD_Get(she.primary, row->prop + 1, other, sizeof(other), &inh);
		*own = (*own || (has2 && !inh)) ? qtrue : qfalse;
		has = (has || has2) ? qtrue : qfalse;
	}
	return has;
}

static void SHE_Switch(uikId_t id, const uikRect_t* sw, qboolean on, qboolean hot)
{
	float  t = UIK_Anim(id, on);
	float  cy = sw->y + sw->h * 0.5f;
	vec4_t trk;
	int    k;

	for (k = 0; k < 4; k++)
	{
		trk[k] = uik_theme.fieldBg[k] + (uik_theme.accent[k] - uik_theme.fieldBg[k]) * t;
	}
	UIK_RoundRect(UIK_RR_PILL, sw->x + 2.0f, cy - 6.0f, 26.0f, 12.0f, trk, UIK_EDGE(hot));
	UIK_RoundRect(UIK_RR_KNOB, sw->x + 3.0f + 14.0f * t, cy - 5.0f, 10.0f, 10.0f, uik_theme.text, NULL);
}

/*
Title of a group: a click folds it, the switch of a gated group is on its right
(right click on the title turns it off too). qtrue: draw the rows.
*/
static qboolean SHE_GroupHead(int group)
{
	const sheGroupInfo_t* g = &she_groups[group];
	uikRect_t             r;
	uikRect_t             head;
	uikRect_t             sw;
	uikId_t               id;
	uikId_t               swId;
	qboolean              on = qtrue;
	qboolean              own = qfalse;
	qboolean              hot;
	float                 chevronX;

	if (g->gate >= 0)
	{
		on = SHE_GateOn(g->gate, &own);
	}
	r = UIK_PanelRow(&she.props, 18.0f);
	if (!UIK_PanelRowVisible(&she.props, &r))
	{
		return (on && !shp.closed[group]) ? qtrue : qfalse;
	}

	head = r;
	chevronX = r.x + r.w - 16.0f;
	if (g->gate >= 0)
	{
		head.w -= 40.0f;
		sw.x = r.x + r.w - 38.0f;
		sw.y = r.y;
		sw.w = 30.0f;
		sw.h = r.h;
		chevronX = sw.x - 12.0f;
		swId = UIK_Id(va("gate%d", group));
		hot = (UIK_NavItem(swId, &sw) || UIK_IsHot(swId)) ? qtrue : qfalse;
		if (UIK_Click(swId, &sw) || UIK_NavActivate(swId))
		{
			on = !on;
			SHE_GateSet(g->gate, on);
			if (on)
			{
				shp.closed[group] = qfalse;
			}
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		}
		SHE_Switch(swId, &sw, on, hot);
		UIK_TooltipArea(&sw, on ? "On: the game draws it. Click: off" : "Off: the game does not draw it. Click: on");
		if (on && SHE_RightClick(&head))
		{
			SHE_GateSet(g->gate, qfalse);
			on = qfalse;
		}
	}

	id = UIK_Id(va("group%d", group));
	hot = (UIK_NavItem(id, &head) || UIK_IsHot(id)) ? qtrue : qfalse;
	if (on && (UIK_Click(id, &head) || UIK_NavActivate(id)))
	{
		shp.closed[group] = !shp.closed[group];
	}
	if (hot && on)
	{
		UIK_RoundRect(UIK_RR_ROW, head.x, head.y, head.w, head.h, uik_theme.rowHover, NULL);
	}
	if (on)
	{
		BEUI_DrawGroupTitle(g->name, &r);
		UIK_Icon(shp.closed[group] ? UIK_ICON_CHEVRON_DOWN : UIK_ICON_CHEVRON_UP, chevronX, r.y + 4.0f, 10.0f, 10.0f,
		         uik_theme.textDim);
	}
	else
	{
		UIK_FillRect(r.x + 6.0f, r.y + r.h * 0.5f - 4.0f, 2.0f, 9.0f, uik_theme.panelBorder);
		UIK_Text(r.x + 13.0f, r.y + r.h * 0.5f + 1.0f, g->name, UIK_TEXT_MEDIUM, uik_theme.textDim, UIK_VCENTER);
	}
	SHE_OwnMark(&r, own);
	return (on && !shp.closed[group]) ? qtrue : qfalse;
}

/* "+ N more" under the rows of a group: the rows it has no value for */
static void SHE_MoreRow(int group, int count)
{
	uikRect_t r;
	uikId_t   id;
	qboolean  hot;

	r = UIK_PanelRow(&she.props, 14.0f);
	if (!UIK_PanelRowVisible(&she.props, &r))
	{
		return;
	}
	id = UIK_Id(va("more%d", group));
	hot = (UIK_NavItem(id, &r) || UIK_IsHot(id)) ? qtrue : qfalse;
	if (UIK_Click(id, &r) || UIK_NavActivate(id))
	{
		shp.more[group] = !shp.more[group];
	}
	if (hot)
	{
		UIK_RoundRect(UIK_RR_ROW, r.x, r.y, r.w, r.h, uik_theme.rowHover, NULL);
	}
	UIK_Text(r.x + 13.0f, r.y + r.h * 0.5f, shp.more[group] ? "- fewer" : va("+ %d more", count), UIK_TEXT_SMALL,
	         UIK_HOT(hot, uik_theme.textDim), UIK_VCENTER);
}

static void SHE_DrawRow(const sheRow_t* row, const char* cur, qboolean has, qboolean own, const uikRect_t* panel)
{
	switch (row->widget)
	{
		case SHEW_NUMS:
			SHE_RowNums(row, cur, has, own);
			break;
		case SHEW_LETTER:
			if (strlen(shm_props[row->prop].letters) <= 3)
			{
				SHE_RowSegments(row, cur, has, own);
			}
			else
			{
				SHE_RowLetter(row, cur, has, own);
			}
			break;
		case SHEW_ANCHOR:
			SHE_RowAnchor(row);
			break;
		case SHEW_FLAG:
			SHE_RowFlag(row, has, own);
			break;
		case SHEW_STRING:
			SHE_RowString(row, cur, has, own);
			break;
		case SHEW_FONT:
			SHE_RowFont(row, cur, has, own);
			break;
		default:
			SHE_RowColor(row, cur, has, own, panel);
			break;
	}
}

void SHE_DrawProps(const uikRect_t* r)
{
	char       cur[256];
	qboolean   has;
	qboolean   own;
	shudKind_t kind;
	float      y = r->y + 4.0f;
	int        group;
	int        i;

	UIK_RoundRect(UIK_RR_PANEL, r->x, r->y, r->w, r->h, she_panelBg, uik_theme.panelBorder);
	SHE_LivePick();

	if (she.primary < 0 || she.primary >= shd.numElems || !SHE_Editable(she.primary))
	{
		UIK_Text(r->x + r->w * 0.5f, r->y + 30.0f, "Select an element", UIK_TEXT_NORMAL, uik_theme.textDim,
		         UIK_ALIGN_CENTER | UIK_VCENTER);
		UIK_Text(r->x + r->w * 0.5f, r->y + 46.0f, "F1 - help", UIK_TEXT_SMALL, uik_theme.textDim,
		         UIK_ALIGN_CENTER | UIK_VCENTER);
		return;
	}
	SHE_DrawHead(r, &y);
	if (she.primary < 0)
	{
		return;
	}

	kind = SHE_Kind(she.primary);
	UIK_BeginPanel(&she.props, "props", r->x + 2.0f, y, r->w - 4.0f, r->y + r->h - 4.0f - y);
	for (group = 0; group < SHEG_COUNT; group++)
	{
		qboolean any = qfalse;
		int      optional = 0;

		/* rows of this kind of element, and those it has itself */
		for (i = 0; i < ARRAY_LEN(she_rows) && !any; i++)
		{
			if (she_rows[i].group == group)
			{
				SHE_RowValue(&she_rows[i], cur, sizeof(cur), &own);
				any = ((she_rows[i].kinds & KM(kind)) || own) ? qtrue : qfalse;
			}
		}
		if (!any || !SHE_GroupHead(group))
		{
			continue;
		}
		for (i = 0; i < ARRAY_LEN(she_rows); i++)
		{
			const sheRow_t* row = &she_rows[i];

			if (row->group != group)
			{
				continue;
			}
			has = SHE_RowValue(row, cur, sizeof(cur), &own);
			if (!(row->kinds & KM(kind)) && !own)
			{
				continue;
			}
			if (!has && !(row->flags & SHR_CORE))
			{
				optional++;
				if (!shp.more[group])
				{
					continue;
				}
			}
			SHE_DrawRow(row, cur, has, own, r);
		}
		if (optional)
		{
			SHE_MoreRow(group, optional);
		}
	}
	SHE_DrawVis();
	UIK_EndPanel(&she.props);
}
