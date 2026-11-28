/*
===========================================================================
beui_shud_edit.c - SuperHUD editor: screen over the live game

List of elements on the left, properties on the right (beui_shud_props.c),
buttons on top, frames of the elements on the HUD itself.

The config is edited as text (beui_shud_doc.c). What changes goes to the draft
hud/be_edit.dat, cgame shows it (cgame/superhud/superhud_edit.c); while something
is dragged only its rect is sent.
===========================================================================
*/

#include "beui_shud_ui.h"

const vec4_t she_panelBg = { 0.0f, 0.0f, 0.0f, 0.82f };

#define SHE_DRAFT          "hud/be_edit.dat"
#define SHE_DRAFT_CVAR     "ui_shudDraft"        /* config the draft is of, empty: none is left */
#define SHE_ERROR_CVAR     "ui_shudEditError"
#define SHE_BUILTIN_LIST   "hud/be_builtin.lst"
#define SHE_SEND_MS        80                    /* drafts while something is dragged */
#define SHE_STATUS_MS      4000
#define SHE_SNAP           4.0f                  /* HUD units */
#define SHE_HANDLE         5.0f                  /* menu units */
#define SHE_CLIP_MAX       24
#define SHE_TAB_W          12.0f                 /* buttons that hide the panels */
#define SHE_TAB_H          44.0f

#define SHE_DRAG_NONE      0
#define SHE_DRAG_READY     1     /* pressed on an element, not moved yet */
#define SHE_DRAG_MOVE      2
#define SHE_DRAG_SIZE      3
#define SHE_DRAG_BOX       4

sheState_t she;

static struct
{
	int        drag;
	float      grabX, grabY;             /* HUD units */
	int        corner;                   /* bit 0 right, bit 1 bottom */
	qboolean   cycle;                    /* released without a move: the next element under the cursor */
	uikRect_t  startFrame[SHD_MAX_ELEMS];
	float      startRect[SHD_MAX_ELEMS][4];
	float      startFont[2];
	qboolean   startFontUsed;
	char       boxSel[SHD_MAX_ELEMS];    /* selection before the box */
	float      lineX, lineY;             /* snap lines, -1000 none */

	int        sentRevision;
	int        sentTime;

	qboolean   hideList;                 /* panels hidden by the player, kept while the ui lives */
	qboolean   hideProps;
	int        gridStep;
	qboolean   snap;
	qboolean   samples;
	qboolean   adding;                   /* the list shows what can be added */
	qboolean   help;
	qboolean   asking;                   /* save / discard / cancel */
	qboolean   saveAs;
	qboolean   restored;                 /* the text is a draft that was not saved */
	char       saveName[64];
	char       search[64];
	char       addSearch[64];
	uikPanel_t list;
	uikPanel_t add;
	char       builtin[4096];            /* \n name \n name ... lower case */

	/* copied elements, and the values of the last of them */
	char       clip[SHE_CLIP_MAX][1024];
	int        clipCount;
	char       clipValue[SHP_COUNT][128];
	qboolean   clipHas[SHP_COUNT];
} sh;

static char she_file[SHD_TEXT_MAX];

static const char* const she_gridNames[] = { "Grid off", "Grid 4", "Grid 8", "Grid 16", "Grid 32" };
static const int         she_gridSteps[] = { 0, 4, 8, 16, 32 };

/* --------------------------------------------------------------------- */
/* selection                                                             */
/* --------------------------------------------------------------------- */

shudKind_t SHE_Kind(int elem)
{
	if (elem < 0 || elem >= shd.numElems || shd.elems[elem].info < 0)
	{
		return SHK_NONE;
	}
	return shm_elems[shd.elems[elem].info].kind;
}

qboolean SHE_Editable(int elem)
{
	if (elem < 0 || elem >= shd.numElems || shd.elems[elem].info < 0)
	{
		return qfalse;
	}
	return SHE_Kind(elem) == SHK_EXEC ? qfalse : qtrue;
}

void SHE_ClearSel(void)
{
	memset(she.sel, 0, sizeof(she.sel));
	she.selCount = 0;
	she.primary = -1;
}

static void SHE_CountSel(void)
{
	int i;

	she.selCount = 0;
	for (i = 0; i < SHD_MAX_ELEMS; i++)
	{
		if (i >= shd.numElems)
		{
			she.sel[i] = 0;
		}
		if (she.sel[i])
		{
			she.selCount++;
		}
	}
	if (she.primary < 0 || she.primary >= shd.numElems || !she.sel[she.primary])
	{
		she.primary = -1;
		for (i = 0; i < shd.numElems; i++)
		{
			if (she.sel[i])
			{
				she.primary = i;
			}
		}
	}
}

void SHE_Select(int elem, qboolean add)
{
	if (!add)
	{
		SHE_ClearSel();
	}
	if (SHE_Editable(elem))
	{
		if (add && she.sel[elem])
		{
			she.sel[elem] = 0;
		}
		else
		{
			she.sel[elem] = 1;
			she.primary = elem;
		}
	}
	SHE_CountSel();
	she.props.scroll = she.props.target = 0.0f;
}

void SHE_Status(const char* text)
{
	Q_strncpyz(she.status, text, sizeof(she.status));
	she.statusTime = uis.realtime;
}

int SHE_Key(void)
{
	if (she.contKey)
	{
		return she.contKey;
	}
	she.keySeq++;
	if (UIK_MouseDown(0))
	{
		she.contKey = she.keySeq;
	}
	return she.keySeq;
}

/* --------------------------------------------------------------------- */
/* frames                                                                */
/* --------------------------------------------------------------------- */

static void SHE_FontSize(int elem, const float* rect, float* fs)
{
	char     cur[96];
	qboolean inh;
	int      n = 0;

	if (SHD_Get(elem, SHP_FONTSIZE, cur, sizeof(cur), &inh))
	{
		n = SHD_Floats(cur, fs, 2);
	}
	if (n == 1)
	{
		fs[1] = fs[0];
	}
	else if (n < 1)
	{
		/* as CG_SHUDConfigDefaultsCheck */
		fs[1] = rect[3];
		fs[0] = fs[1] / 1.618f;
	}
}

static float SHE_TextWidth(int elem, const char* text, const float* fs)
{
	char     cur[96];
	qboolean inh;
	qboolean mono = SHD_Get(elem, SHP_MONOSPACE, cur, sizeof(cur), &inh);
	int      index = -1;
	float    w = 0.0f;

	if (SHD_Get(elem, SHP_FONT, cur, sizeof(cur), &inh))
	{
		char* name = cur[0] == '"' ? cur + 1 : cur;
		char* end = strchr(name, '"');

		if (end)
		{
			*end = 0;
		}
		index = (name[0] >= '0' && name[0] <= '9') ? atoi(name) : UI_FontIndexFromName(name);
	}
	if (index < 0)
	{
		index = UI_FontIndexFromName("sansman");
	}
	if (index >= 0 && UI_FontLoaded(index))
	{
		UI_FontSelect(index);
	}
	for (; *text; text++)
	{
		if (Q_IsColorString(text))
		{
			text++;
			continue;
		}
		w += UI_OSPCharWidth640(*text, fs[0], fs[1], mono ? 0 : 1);
	}
	return w;
}

static int SHE_Letter(int elem, int prop, int def)
{
	char     cur[96];
	qboolean inh;

	if (!SHD_Get(elem, prop, cur, sizeof(cur), &inh) || !cur[0])
	{
		return def;
	}
	return cur[0] >= 'a' ? cur[0] - ('a' - 'A') : cur[0];
}

static qboolean SHE_Rect(int elem, float* rect)
{
	char     cur[96];
	qboolean inh;

	return (SHD_Get(elem, SHP_RECT, cur, sizeof(cur), &inh) && SHD_Floats(cur, rect, 4) == 4) ? qtrue : qfalse;
}

/* the sample text an element is measured by, its own text if it has one */
static const char* SHE_Sample(int elem, char* buf, int size)
{
	qboolean inh;
	int      len;

	if (SHD_Get(elem, SHP_TEXT, buf, size, &inh))
	{
		if (buf[0] == '"')
		{
			len = strlen(buf);
			memmove(buf, buf + 1, len);
			if (len >= 2 && buf[len - 2] == '"')
			{
				buf[len - 2] = 0;
			}
		}
		return buf;
	}
	return shm_elems[shd.elems[elem].info].sample;
}

/* text without a size of its own: where cgame puts it (CG_SHUDTextMakeContext) */
static void SHE_TextFrame(int elem, const float* rect, uikRect_t* out)
{
	char  text[128];
	float fs[2];
	float w;
	int   h = SHE_Letter(elem, SHP_ALIGNH, 'L');
	int   v = SHE_Letter(elem, SHP_ALIGNV, 0);
	int   t = SHE_Letter(elem, SHP_TEXTALIGN, 'L');

	SHE_FontSize(elem, rect, fs);
	w = SHE_TextWidth(elem, SHE_Sample(elem, text, sizeof(text)), fs);
	out->w = w;
	out->h = fs[1];
	out->x = rect[0] + (h == 'C' ? rect[2] * 0.5f : h == 'R' ? rect[2] : 0.0f);
	out->x -= t == 'C' ? w * 0.5f : t == 'R' ? w : 0.0f;
	switch (v)
	{
		case 'T':
			out->y = rect[1] - fs[1];
			break;
		case 'C':
			out->y = rect[1] + rect[3] * 0.5f - fs[1] * 0.5f;
			break;
		case 'B':
			out->y = rect[1] + rect[3];
			break;
		default:
			out->y = rect[1] + rect[3] * 0.5f;
			break;
	}
}

static qboolean SHE_MakeFrame(int elem, uikRect_t* out)
{
	float      rect[4];
	shudKind_t kind = SHE_Kind(elem);
	int        h;
	int        v;

	if (!SHE_Editable(elem) || kind == SHK_NONE || kind == SHK_DEFAULT || kind == SHK_GRID || !SHE_Rect(elem, rect))
	{
		return qfalse;
	}
	out->x = rect[0];
	out->y = rect[1];
	out->w = rect[2];
	out->h = rect[3];
	if (kind == SHK_TEXT || (kind == SHK_LIST && (rect[2] <= 0.0f || rect[3] <= 0.0f)))
	{
		if (rect[2] <= 0.0f || rect[3] <= 0.0f)
		{
			SHE_TextFrame(elem, rect, out);
		}
	}
	else if (kind == SHK_BAR || kind == SHK_ICON || kind == SHK_DECOR)
	{
		/* bars hang on their point by align, pictures by imagealign */
		h = SHE_Letter(elem, kind == SHK_BAR ? SHP_ALIGNH : SHP_IMAGEALIGNH, 'L');
		v = SHE_Letter(elem, kind == SHK_BAR ? SHP_ALIGNV : SHP_IMAGEALIGNV, 'T');
		out->x -= h == 'C' ? rect[2] * 0.5f : h == 'R' ? rect[2] : 0.0f;
		out->y -= v == 'C' ? rect[3] * 0.5f : v == 'B' ? rect[3] : 0.0f;
		if (kind == SHK_DECOR && (rect[2] <= 0.0f || rect[3] <= 0.0f))
		{
			SHE_TextFrame(elem, rect, out);
		}
	}
	/* something to grab */
	if (out->w < 4.0f)
	{
		out->w = 4.0f;
	}
	if (out->h < 4.0f)
	{
		out->h = 4.0f;
	}
	return qtrue;
}

/* they are asked for many times a frame: made once for a text */
qboolean SHE_Frame(int elem, uikRect_t* out)
{
	static uikRect_t frames[SHD_MAX_ELEMS];
	static char      has[SHD_MAX_ELEMS];
	static int       revision = -1;
	int              i;

	if (revision != SHD_Revision())
	{
		revision = SHD_Revision();
		for (i = 0; i < shd.numElems; i++)
		{
			has[i] = SHE_MakeFrame(i, &frames[i]) ? 1 : 0;
		}
	}
	if (elem < 0 || elem >= shd.numElems || !has[elem])
	{
		return qfalse;
	}
	*out = frames[elem];
	return qtrue;
}

/* --------------------------------------------------------------------- */
/* changes                                                               */
/* --------------------------------------------------------------------- */

void SHE_Apply(int prop, const char* value)
{
	int key = SHE_Key();
	int i;

	for (i = 0; i < shd.numElems; i++)
	{
		if (!she.sel[i] || !SHE_Editable(i))
		{
			continue;
		}
		if (value)
		{
			SHD_Set(i, prop, value, key);
		}
		else
		{
			SHD_Unset(i, prop, key);
		}
	}
	if (shd.error[0])
	{
		SHE_Status(shd.error);
	}
}

static void SHE_SetRect(int elem, const float* rect, int key)
{
	char value[96];
	char num[24];
	int  revision = SHD_Revision();
	int  i;

	value[0] = 0;
	for (i = 0; i < 4; i++)
	{
		SHD_Num(rect[i], num, sizeof(num));
		if (i)
		{
			Q_strcat(value, sizeof(value), " ");
		}
		Q_strcat(value, sizeof(value), num);
	}
	SHD_Set(elem, SHP_RECT, value, key);
	if (revision != SHD_Revision() && shd.elems[elem].loadIndex >= 0 && she.selCount <= 16)
	{
		trap_Cmd_ExecuteText(EXEC_APPEND, va("shudedit rect %d %s\n", shd.elems[elem].loadIndex, value));
	}
}

static void SHE_Shift(int elem, float dx, float dy, int key)
{
	float rect[4];

	if (SHE_Rect(elem, rect))
	{
		rect[0] += dx;
		rect[1] += dy;
		SHE_SetRect(elem, rect, key);
	}
}

void SHE_Delete(void)
{
	int key = SHE_Key();
	int i;

	for (i = shd.numElems - 1; i >= 0; i--)
	{
		if (she.sel[i])
		{
			SHD_Delete(i, key);
		}
	}
	SHE_ClearSel();
}

/* types that may be there only once are not doubled */
static qboolean SHE_Exists(int info)
{
	int i;

	for (i = 0; i < shd.numElems; i++)
	{
		if (shd.elems[i].info == info)
		{
			return qtrue;
		}
	}
	return qfalse;
}

void SHE_Duplicate(void)
{
	char name[64];
	int  key = SHE_Key();
	int  i;
	int  n;

	if (she.selCount == 1 && !SHM_MultiAllowed(shd.elems[she.primary].info))
	{
		SHD_ElemName(she.primary, name, sizeof(name));
		SHE_Status(va("%s can be in the HUD only once", name));
		return;
	}
	for (i = shd.numElems - 1; i >= 0; i--)
	{
		if (!she.sel[i])
		{
			continue;
		}
		she.sel[i] = 0;
		if (!SHM_MultiAllowed(shd.elems[i].info))
		{
			continue;
		}
		n = SHD_Duplicate(i, key);
		if (n < 0)
		{
			continue;
		}
		/* the selection moves to the copies: those after i are one further now */
		memmove(she.sel + n + 1, she.sel + n, SHD_MAX_ELEMS - n - 1);
		she.sel[n] = 1;
		she.primary = n;
		SHE_Shift(n, 8.0f, 8.0f, key);
	}
	SHE_CountSel();
}

/* 0 left 1 center 2 right, 3 top 4 middle 5 bottom: of the screen, of the selection if there are more */
void SHE_Align(int how)
{
	uikRect_t f;
	uikRect_t box;
	int       key = SHE_Key();
	int       n = 0;
	int       i;

	box.x = box.y = 0.0f;
	box.w = 640.0f;
	box.h = 480.0f;
	if (she.selCount > 1)
	{
		for (i = 0; i < shd.numElems; i++)
		{
			if (!she.sel[i] || !SHE_Frame(i, &f))
			{
				continue;
			}
			if (!n++)
			{
				box = f;
				continue;
			}
			if (f.x < box.x)
			{
				box.w += box.x - f.x;
				box.x = f.x;
			}
			if (f.y < box.y)
			{
				box.h += box.y - f.y;
				box.y = f.y;
			}
			if (f.x + f.w > box.x + box.w)
			{
				box.w = f.x + f.w - box.x;
			}
			if (f.y + f.h > box.y + box.h)
			{
				box.h = f.y + f.h - box.y;
			}
		}
	}
	for (i = 0; i < shd.numElems; i++)
	{
		float dx = 0.0f;
		float dy = 0.0f;

		if (!she.sel[i] || !SHE_Frame(i, &f))
		{
			continue;
		}
		switch (how)
		{
			case 0:
				dx = box.x - f.x;
				break;
			case 1:
				dx = box.x + box.w * 0.5f - (f.x + f.w * 0.5f);
				break;
			case 2:
				dx = box.x + box.w - (f.x + f.w);
				break;
			case 3:
				dy = box.y - f.y;
				break;
			case 4:
				dy = box.y + box.h * 0.5f - (f.y + f.h * 0.5f);
				break;
			default:
				dy = box.y + box.h - (f.y + f.h);
				break;
		}
		SHE_Shift(i, dx, dy, key);
	}
}

static void SHE_SwapLetter(int elem, int prop, int key)
{
	int c = SHE_Letter(elem, prop, 0);

	/* not set: left, and that has to be told now */
	if (!c && prop == SHP_TEXTALIGN)
	{
		c = 'L';
	}
	if (c == 'L')
	{
		SHD_Set(elem, prop, "R", key);
	}
	else if (c == 'R')
	{
		SHD_Set(elem, prop, "L", key);
	}
}

/* to the other side of the screen */
void SHE_Mirror(void)
{
	int   key = SHE_Key();
	int   i;
	float rect[4];

	for (i = 0; i < shd.numElems; i++)
	{
		shudKind_t kind = SHE_Kind(i);

		if (!she.sel[i] || !SHE_Rect(i, rect))
		{
			continue;
		}
		if (kind == SHK_TEXT || kind == SHK_LIST || kind == SHK_DECOR)
		{
			SHE_SwapLetter(i, SHP_TEXTALIGN, key);
		}
		if (kind == SHK_BAR)
		{
			SHE_SwapLetter(i, SHP_DIRECTION, key);
		}
		if ((kind == SHK_BAR && SHE_Letter(i, SHP_ALIGNH, 'L') != 'L') ||
		        ((kind == SHK_ICON || kind == SHK_DECOR) && SHE_Letter(i, SHP_IMAGEALIGNH, 'L') != 'L'))
		{
			/* the point it hangs on is mirrored with the side it hangs to */
			SHE_SwapLetter(i, kind == SHK_BAR ? SHP_ALIGNH : SHP_IMAGEALIGNH, key);
			rect[0] = 640.0f - rect[0];
		}
		else
		{
			if (kind == SHK_TEXT)
			{
				SHE_SwapLetter(i, SHP_ALIGNH, key);
			}
			rect[0] = 640.0f - rect[0] - rect[2];
		}
		SHE_SetRect(i, rect, key);
	}
}

static void SHE_Copy(void)
{
	qboolean inh;
	int      i;
	int      p;

	sh.clipCount = 0;
	for (i = 0; i < shd.numElems && sh.clipCount < SHE_CLIP_MAX; i++)
	{
		if (she.sel[i] && shd.elems[i].end - shd.elems[i].start < (int)sizeof(sh.clip[0]) - 8)
		{
			SHD_Copy(i, sh.clip[sh.clipCount++], sizeof(sh.clip[0]));
		}
	}
	if (she.primary >= 0)
	{
		for (p = 0; p < SHP_COUNT; p++)
		{
			sh.clipHas[p] = SHD_Get(she.primary, p, sh.clipValue[p], sizeof(sh.clipValue[p]), &inh);
		}
	}
	if (sh.clipCount)
	{
		SHE_Status(sh.clipCount == 1 ? "Copied" : va("%d elements copied", sh.clipCount));
	}
}

static void SHE_Paste(void)
{
	int key = SHE_Key();
	int after = she.primary;
	int skipped = 0;
	int i;
	int n;
	int len;
	int info;

	if (!sh.clipCount)
	{
		return;
	}
	SHE_ClearSel();
	for (i = 0; i < sh.clipCount; i++)
	{
		for (len = 0; sh.clip[i][len] && sh.clip[i][len] != ' ' && sh.clip[i][len] != '\t' && sh.clip[i][len] != '{' &&
		        sh.clip[i][len] != '\n' && sh.clip[i][len] != '\r'; len++)
		{
		}
		info = SHM_FindElem(sh.clip[i], len);
		if (!SHM_MultiAllowed(info) && SHE_Exists(info))
		{
			skipped++;
			continue;
		}
		n = SHD_AddText(sh.clip[i], after, key);
		if (n < 0)
		{
			continue;
		}
		if (SHE_Kind(n) == SHK_DECOR)
		{
			SHE_Shift(n, 8.0f, 8.0f, key);
		}
		after = n;
		SHE_Select(n, i ? qtrue : qfalse);
	}
	if (skipped)
	{
		SHE_Status(va("%d not pasted: already in the HUD", skipped));
	}
}

/* looks of the copied element: not its place, content and visibility */
static void SHE_PasteStyle(void)
{
	int key = SHE_Key();
	int i;
	int p;

	if (!sh.clipCount)
	{
		return;
	}
	for (i = 0; i < shd.numElems; i++)
	{
		if (!she.sel[i])
		{
			continue;
		}
		for (p = 0; p < SHP_COUNT; p++)
		{
			if (p == SHP_RECT || p == SHP_TEXT || p == SHP_IMAGE || p == SHP_IMAGE2 || p == SHP_VISFLAGS || p == SHP_TIME ||
			        p == SHP_ITTEAM || p == SHP_MODEL || p == SHP_WEAPONMAX)
			{
				continue;
			}
			if (sh.clipHas[p])
			{
				SHD_Set(i, p, sh.clipValue[p], key);
			}
			else
			{
				SHD_Unset(i, p, key);
			}
		}
	}
}

static void SHE_AddType(int info)
{
	const shudElemInfo_t* e = &shm_elems[info];
	char                  body[256];
	char                  num[24];
	qboolean              inh;
	char                  cur[96];
	int                   after = she.primary >= 0 ? she.primary : shd.numElems - 1;
	int                   key = SHE_Key();
	int                   n;
	int                   i;

	if (!SHM_MultiAllowed(info) && SHE_Exists(info))
	{
		for (i = 0; i < shd.numElems; i++)
		{
			if (shd.elems[i].info == info)
			{
				SHE_Select(i, qfalse);
			}
		}
		return;
	}
	if (e->kind == SHK_DEFAULT)
	{
		body[0] = 0;
	}
	else
	{
		SHD_Num(320.0f - e->w * 0.5f, num, sizeof(num));
		Com_sprintf(body, sizeof(body), "rect %s 200 %d %d;", num, (int)e->w, (int)e->h);
	}
	n = SHD_Add(info, after, body, key);
	if (n < 0)
	{
		SHE_Status("No room for one more element");
		return;
	}
	if (e->kind == SHK_TEXT && e->h <= 0.0f && !SHD_Get(n, SHP_FONTSIZE, cur, sizeof(cur), &inh))
	{
		SHD_Set(n, SHP_FONTSIZE, "12 16", key);
	}
	if (e->kind == SHK_TEXT && e->w <= 0.0f && !SHD_Get(n, SHP_TEXTALIGN, cur, sizeof(cur), &inh))
	{
		SHD_Set(n, SHP_TEXTALIGN, "C", key);
	}
	if (e->kind == SHK_DECOR)
	{
		SHD_Set(n, SHP_IMAGE, "\"white\"", key);
		SHD_Set(n, SHP_COLOR, "0 0 0 0.5", key);
	}
	if (e->kind == SHK_BAR && !SHD_Get(n, SHP_COLOR, cur, sizeof(cur), &inh))
	{
		SHD_Set(n, SHP_COLOR, "0 1 0 0.8", key);
	}
	if (e->kind == SHK_GRID)
	{
		SHD_Set(n, SHP_RECT, "0 0 10 10", key);
		SHD_Set(n, SHP_COLOR, "1 1 1 0.1", key);
	}
	SHE_Select(n, qfalse);
	sh.adding = qfalse;
}

/* --------------------------------------------------------------------- */
/* files                                                                 */
/* --------------------------------------------------------------------- */

/* length, -1: no file. The text is in she_file */
static int SHE_Read(const char* path)
{
	fileHandle_t f;
	int          len = trap_FS_FOpenFile(path, &f, FS_READ);

	she_file[0] = 0;
	if (!f)
	{
		return -1;
	}
	if (len < 0 || len >= (int)sizeof(she_file) - 1)
	{
		trap_FS_FCloseFile(f);
		return len < 0 ? -1 : len;
	}
	trap_FS_Read(she_file, len, f);
	she_file[len] = 0;
	trap_FS_FCloseFile(f);
	return len;
}

static qboolean SHE_Write(const char* path, const char* text, int len)
{
	fileHandle_t f;

	trap_FS_FOpenFile(path, &f, FS_WRITE);
	if (!f)
	{
		return qfalse;
	}
	trap_FS_Write(text, len, f);
	trap_FS_FCloseFile(f);
	return qtrue;
}

/* the HUDs that come in the pk3 of the mod (made by the build) */
static void SHE_LoadBuiltin(void)
{
	int len = SHE_Read(SHE_BUILTIN_LIST);
	int i;
	int n = 0;

	sh.builtin[n++] = '\n';
	for (i = 0; i < len && n < (int)sizeof(sh.builtin) - 2; i++)
	{
		if (she_file[i] != '\r')
		{
			sh.builtin[n++] = she_file[i];
		}
	}
	sh.builtin[n++] = '\n';
	sh.builtin[n] = 0;
	Q_strlwr(sh.builtin);
}

static qboolean SHE_IsBuiltin(const char* name)
{
	char key[MAX_QPATH + 2];

	Com_sprintf(key, sizeof(key), "\n%s\n", name);
	Q_strlwr(key);
	return strstr(sh.builtin, key) ? qtrue : qfalse;
}

/* name of the player's copy of a config that can not be written: name_user, name_user2 ... */
static void SHE_UserName(const char* name, char* out, int size)
{
	char base[48];
	int  n;

	Q_strncpyz(base, name, sizeof(base));
	for (n = 1; n < 100; n++)
	{
		if (n == 1)
		{
			Com_sprintf(out, size, "%s_user", base);
		}
		else
		{
			Com_sprintf(out, size, "%s_user%d", base, n);
		}
		if (!SHE_IsBuiltin(out) && SHE_Read(va("hud/%s.cfg", out)) < 0)
		{
			return;
		}
	}
}

static qboolean SHE_NameOk(const char* s)
{
	if (!s[0])
	{
		return qfalse;
	}
	for (; *s; s++)
	{
		if (*s <= ' ' || *s == '/' || *s == '\\' || *s == '"' || *s == ';' || *s == ':' || *s == '*' || *s == '?' ||
		        *s == '<' || *s == '>' || *s == '|' || *s >= 127)
		{
			return qfalse;
		}
	}
	return qtrue;
}

static qboolean SHE_SaveTo(const char* name)
{
	int len;

	if (!SHE_NameOk(name))
	{
		SHE_Status("This can not be a file name");
		return qfalse;
	}
	if (SHE_IsBuiltin(name))
	{
		SHE_Status(va("%s is a HUD of the mod, choose another name", name));
		return qfalse;
	}
	len = SHE_Read(va("hud/%s.cfg", name));
	if (len > 0 && len < (int)sizeof(she_file) - 1)
	{
		SHE_Write(va("hud/%s.cfg.bak", name), she_file, len);
	}
	if (!SHE_Write(va("hud/%s.cfg", name), shd.text, shd.len))
	{
		SHE_Status(va("hud/%s.cfg can not be written", name));
		return qfalse;
	}
	/* a file of the same name in some pk3 is read instead of it */
	if (SHE_Read(va("hud/%s.cfg", name)) != shd.len || !SHD_SameBytes(she_file, shd.text, shd.len))
	{
		SHE_Status(va("%s is also in a pk3 and hides the saved file, choose another name", name));
		return qfalse;
	}
	Q_strncpyz(she.name, name, sizeof(she.name));
	SHD_MarkSaved();
	sh.restored = qfalse;
	UIK_CvarSet("ch_file", name);
	trap_Cvar_Set(SHE_DRAFT_CVAR, name);
	SHE_Status(va("Saved to hud/%s.cfg", name));
	return qtrue;
}

static qboolean SHE_Save(void)
{
	char name[MAX_QPATH];

	if (SHE_IsBuiltin(she.name))
	{
		SHE_UserName(she.name, name, sizeof(name));
		return SHE_SaveTo(name);
	}
	if (SHE_SaveTo(she.name))
	{
		return qtrue;
	}
	/* hidden by a pk3: the same as a HUD of the mod */
	SHE_UserName(she.name, name, sizeof(name));
	return SHE_SaveTo(name);
}

static qboolean SHE_Dirty(void)
{
	return (sh.restored || SHD_Dirty()) ? qtrue : qfalse;
}

static void SHE_Send(const char* command)
{
	SHE_Write(SHE_DRAFT, shd.text, shd.len);
	trap_Cmd_ExecuteText(EXEC_APPEND, command);
	sh.sentRevision = SHD_Revision();
	sh.sentTime = uis.realtime;
}

/* the draft goes to cgame when it has changed */
static void SHE_Sync(void)
{
	qboolean dragging = (UIK_MouseDown(0) || UIK_ColorPickerActive()) ? qtrue : qfalse;

	if (SHD_Revision() == sh.sentRevision)
	{
		return;
	}
	/* what is moved is moved by rect commands */
	if (sh.drag == SHE_DRAG_MOVE && she.selCount <= 16)
	{
		return;
	}
	if (sh.drag == SHE_DRAG_SIZE && !sh.startFontUsed)
	{
		return;
	}
	if (dragging && uis.realtime - sh.sentTime < SHE_SEND_MS)
	{
		return;
	}
	SHE_Send("shudedit load\n");
}

/* --------------------------------------------------------------------- */
/* canvas                                                                */
/* --------------------------------------------------------------------- */

static void SHE_Snap1(float edge, float target, float* best, float* delta, float* line)
{
	float d = target - edge;
	float a = d < 0.0f ? -d : d;

	if (a < *best)
	{
		*best = a;
		*delta = d;
		*line = target;
	}
}

/* edges and middles of box to those of the screen, the grid and the other elements */
static void SHE_SnapBox(const uikRect_t* box, float* dx, float* dy)
{
	uikRect_t f;
	float     bestX = SHE_SNAP;
	float     bestY = SHE_SNAP;
	float     ex[3];
	float     ey[3];
	float     tx[3];
	float     ty[3];
	float     sx = 0.0f;
	float     sy = 0.0f;
	int       i;
	int       a;
	int       b;

	sh.lineX = sh.lineY = -1000.0f;
	if (!sh.snap || trap_Key_IsDown(K_ALT))
	{
		return;
	}
	ex[0] = box->x + *dx;
	ex[1] = ex[0] + box->w * 0.5f;
	ex[2] = ex[0] + box->w;
	ey[0] = box->y + *dy;
	ey[1] = ey[0] + box->h * 0.5f;
	ey[2] = ey[0] + box->h;

	for (a = 0; a < 3; a++)
	{
		SHE_Snap1(ex[a], 0.0f, &bestX, &sx, &sh.lineX);
		SHE_Snap1(ex[a], 320.0f, &bestX, &sx, &sh.lineX);
		SHE_Snap1(ex[a], 640.0f, &bestX, &sx, &sh.lineX);
		SHE_Snap1(ey[a], 0.0f, &bestY, &sy, &sh.lineY);
		SHE_Snap1(ey[a], 240.0f, &bestY, &sy, &sh.lineY);
		SHE_Snap1(ey[a], 480.0f, &bestY, &sy, &sh.lineY);
	}
	for (i = 0; i < shd.numElems; i++)
	{
		if (she.sel[i] || !shd.elems[i].enabled || !SHE_Frame(i, &f))
		{
			continue;
		}
		tx[0] = f.x;
		tx[1] = f.x + f.w * 0.5f;
		tx[2] = f.x + f.w;
		ty[0] = f.y;
		ty[1] = f.y + f.h * 0.5f;
		ty[2] = f.y + f.h;
		for (a = 0; a < 3; a++)
		{
			for (b = 0; b < 3; b++)
			{
				/* middles only to middles */
				if ((a == 1) != (b == 1))
				{
					continue;
				}
				SHE_Snap1(ex[a], tx[b], &bestX, &sx, &sh.lineX);
				SHE_Snap1(ey[a], ty[b], &bestY, &sy, &sh.lineY);
			}
		}
	}
	if (sh.gridStep)
	{
		float g = (float)she_gridSteps[sh.gridStep];

		/* only when nothing else is near */
		if (bestX >= SHE_SNAP)
		{
			SHE_Snap1(ex[0], g * (float)(int)((ex[0] + (ex[0] < 0.0f ? -g : g) * 0.5f) / g), &bestX, &sx, &sh.lineX);
		}
		if (bestY >= SHE_SNAP)
		{
			SHE_Snap1(ey[0], g * (float)(int)((ey[0] + (ey[0] < 0.0f ? -g : g) * 0.5f) / g), &bestY, &sy, &sh.lineY);
		}
	}
	*dx += sx;
	*dy += sy;
}

/* the smallest first: what lies on something bigger is reached */
static int SHE_Hits(float hx, float hy, int* out, int max)
{
	float     area[16];
	uikRect_t f;
	int       n = 0;
	int       i;
	int       k;

	for (i = 0; i < shd.numElems; i++)
	{
		float a;

		if (!shd.elems[i].enabled || !SHE_Frame(i, &f) || hx < f.x || hx >= f.x + f.w || hy < f.y || hy >= f.y + f.h)
		{
			continue;
		}
		a = f.w * f.h;
		if (n == max && a >= area[n - 1])
		{
			continue;
		}
		k = n < max ? n++ : n - 1;
		while (k > 0 && area[k - 1] > a)
		{
			area[k] = area[k - 1];
			out[k] = out[k - 1];
			k--;
		}
		area[k] = a;
		out[k] = i;
	}
	return n;
}

static void SHE_UiFrame(int elem, uikRect_t* out)
{
	uikRect_t f;

	SHE_Frame(elem, &f);
	BEUI_HudToUi(&f, out);
}

static void SHE_HandleRect(const uikRect_t* f, int corner, uikRect_t* out)
{
	out->w = out->h = SHE_HANDLE;
	out->x = ((corner & 1) ? f->x + f->w : f->x) - SHE_HANDLE * 0.5f;
	out->y = ((corner & 2) ? f->y + f->h : f->y) - SHE_HANDLE * 0.5f;
}

static qboolean SHE_In(const uikRect_t* r, float x, float y)
{
	return (x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h) ? qtrue : qfalse;
}

static void SHE_StartDrag(int drag, float hx, float hy)
{
	int i;

	sh.drag = drag;
	sh.grabX = hx;
	sh.grabY = hy;
	for (i = 0; i < shd.numElems; i++)
	{
		if (she.sel[i])
		{
			if (!SHE_Frame(i, &sh.startFrame[i]))
			{
				sh.startFrame[i].w = 0.0f;
			}
			if (!SHE_Rect(i, sh.startRect[i]))
			{
				sh.startFrame[i].w = 0.0f;
			}
		}
	}
	if (drag == SHE_DRAG_SIZE)
	{
		shudKind_t kind = SHE_Kind(she.primary);
		float*     r = sh.startRect[she.primary];

		SHE_FontSize(she.primary, r, sh.startFont);
		/* a text without a size of its own: the letters grow */
		sh.startFontUsed = ((kind == SHK_TEXT || kind == SHK_DECOR) && (r[2] <= 0.0f || r[3] <= 0.0f)) ? qtrue : qfalse;
	}
}

static float SHE_Round(float v)
{
	return (float)(int)(v + (v < 0.0f ? -0.5f : 0.5f));
}

static void SHE_DragMove(float hx, float hy)
{
	uikRect_t box;
	float     dx = SHE_Round(hx - sh.grabX);
	float     dy = SHE_Round(hy - sh.grabY);
	int       key = SHE_Key();
	int       n = 0;
	int       i;

	/* Shift: along one axis */
	if (trap_Key_IsDown(K_SHIFT))
	{
		if (dx * dx > dy * dy)
		{
			dy = 0.0f;
		}
		else
		{
			dx = 0.0f;
		}
	}
	box.x = box.y = box.w = box.h = 0.0f;
	for (i = 0; i < shd.numElems; i++)
	{
		const uikRect_t* f = &sh.startFrame[i];

		if (!she.sel[i] || f->w <= 0.0f)
		{
			continue;
		}
		if (!n++)
		{
			box = *f;
			continue;
		}
		if (f->x < box.x)
		{
			box.w += box.x - f->x;
			box.x = f->x;
		}
		if (f->y < box.y)
		{
			box.h += box.y - f->y;
			box.y = f->y;
		}
		if (f->x + f->w > box.x + box.w)
		{
			box.w = f->x + f->w - box.x;
		}
		if (f->y + f->h > box.y + box.h)
		{
			box.h = f->y + f->h - box.y;
		}
	}
	if (!n)
	{
		return;
	}
	SHE_SnapBox(&box, &dx, &dy);
	for (i = 0; i < shd.numElems; i++)
	{
		float rect[4];

		if (she.sel[i] && sh.startFrame[i].w > 0.0f)
		{
			Vector4Copy(sh.startRect[i], rect);
			rect[0] += dx;
			rect[1] += dy;
			SHE_SetRect(i, rect, key);
		}
	}
}

static void SHE_DragSize(float hx, float hy)
{
	int        e = she.primary;
	uikRect_t* f = &sh.startFrame[e];
	float      rect[4];
	float      dx = SHE_Round(hx - sh.grabX) * ((sh.corner & 1) ? 1.0f : -1.0f);
	float      dy = SHE_Round(hy - sh.grabY) * ((sh.corner & 2) ? 1.0f : -1.0f);
	int        key = SHE_Key();
	float      w;
	float      h;

	if (sh.startFontUsed)
	{
		char  a[24];
		char  b[24];
		float k = f->h > 0.0f ? (f->h + dy) / f->h : 1.0f;

		if (k < 0.1f)
		{
			k = 0.1f;
		}
		SHD_Num((float)(int)(sh.startFont[0] * k * 2.0f + 0.5f) * 0.5f, a, sizeof(a));
		SHD_Num((float)(int)(sh.startFont[1] * k * 2.0f + 0.5f) * 0.5f, b, sizeof(b));
		SHD_Set(e, SHP_FONTSIZE, va("%s %s", a, b), key);
		return;
	}

	Vector4Copy(sh.startRect[e], rect);
	w = rect[2] + dx;
	h = rect[3] + dy;
	/* Shift: the proportions stay */
	if (trap_Key_IsDown(K_SHIFT) && rect[2] > 0.0f && rect[3] > 0.0f)
	{
		float k = w / rect[2] > h / rect[3] ? w / rect[2] : h / rect[3];

		w = SHE_Round(rect[2] * k);
		h = SHE_Round(rect[3] * k);
	}
	if (w < 1.0f)
	{
		w = 1.0f;
	}
	if (h < 1.0f)
	{
		h = 1.0f;
	}
	/* the opposite corner stays where it is */
	if (!(sh.corner & 1))
	{
		rect[0] += rect[2] - w;
	}
	if (!(sh.corner & 2))
	{
		rect[1] += rect[3] - h;
	}
	rect[2] = w;
	rect[3] = h;
	SHE_SetRect(e, rect, key);
}

static void SHE_BoxRect(float hx, float hy, uikRect_t* out)
{
	out->x = hx < sh.grabX ? hx : sh.grabX;
	out->y = hy < sh.grabY ? hy : sh.grabY;
	out->w = hx < sh.grabX ? sh.grabX - hx : hx - sh.grabX;
	out->h = hy < sh.grabY ? sh.grabY - hy : hy - sh.grabY;
}

static void SHE_DragBox(float hx, float hy)
{
	uikRect_t box;
	uikRect_t f;
	int       i;

	SHE_BoxRect(hx, hy, &box);
	for (i = 0; i < shd.numElems; i++)
	{
		she.sel[i] = sh.boxSel[i];
		if (shd.elems[i].enabled && SHE_Frame(i, &f) && f.x < box.x + box.w && f.x + f.w > box.x && f.y < box.y + box.h &&
		        f.y + f.h > box.y)
		{
			she.sel[i] = 1;
		}
	}
	SHE_CountSel();
}

static void SHE_CanvasInput(qboolean mouseFree)
{
	int      hits[16];
	int      n;
	int      i;
	float    hx;
	float    hy;
	qboolean add = (trap_Key_IsDown(K_SHIFT) || trap_Key_IsDown(K_CTRL)) ? qtrue : qfalse;

	BEUI_UiToHud(UIK_MouseX(), UIK_MouseY(), &hx, &hy);

	if (sh.drag != SHE_DRAG_NONE && !UIK_MouseDown(0))
	{
		if (sh.drag == SHE_DRAG_READY && sh.cycle)
		{
			n = SHE_Hits(hx, hy, hits, ARRAY_LEN(hits));
			for (i = 0; i < n; i++)
			{
				if (hits[i] == she.primary)
				{
					SHE_Select(hits[(i + 1) % n], qfalse);
					break;
				}
			}
		}
		sh.drag = SHE_DRAG_NONE;
		sh.lineX = sh.lineY = -1000.0f;
	}
	switch (sh.drag)
	{
		case SHE_DRAG_READY:
			if ((hx - sh.grabX) * (hx - sh.grabX) + (hy - sh.grabY) * (hy - sh.grabY) > 9.0f)
			{
				sh.drag = SHE_DRAG_MOVE;
			}
			return;
		case SHE_DRAG_MOVE:
			SHE_DragMove(hx, hy);
			return;
		case SHE_DRAG_SIZE:
			SHE_DragSize(hx, hy);
			return;
		case SHE_DRAG_BOX:
			SHE_DragBox(hx, hy);
			return;
		default:
			break;
	}
	if (!mouseFree || !UIK_MousePressed(0))
	{
		return;
	}
	/* the field being typed in is finished first, for the element it belongs to */
	if (!UIK_HasFocus(0))
	{
		UIK_SetFocus(0);
		return;
	}

	/* corners of the selected one */
	if (she.selCount == 1 && SHE_Frame(she.primary, &sh.startFrame[she.primary]))
	{
		uikRect_t f;
		uikRect_t h;

		SHE_UiFrame(she.primary, &f);
		for (i = 0; i < 4; i++)
		{
			SHE_HandleRect(&f, i, &h);
			h.x -= 2.0f;
			h.y -= 2.0f;
			h.w += 4.0f;
			h.h += 4.0f;
			if (SHE_In(&h, UIK_MouseX(), UIK_MouseY()))
			{
				sh.corner = i;
				SHE_StartDrag(SHE_DRAG_SIZE, hx, hy);
				return;
			}
		}
	}

	n = SHE_Hits(hx, hy, hits, ARRAY_LEN(hits));
	if (!n)
	{
		if (!add)
		{
			SHE_ClearSel();
		}
		memcpy(sh.boxSel, she.sel, sizeof(sh.boxSel));
		SHE_StartDrag(SHE_DRAG_BOX, hx, hy);
		return;
	}
	if (add)
	{
		SHE_Select(hits[0], qtrue);
		return;
	}
	sh.cycle = qfalse;
	for (i = 0; i < n; i++)
	{
		if (she.sel[hits[i]])
		{
			sh.cycle = (she.selCount == 1 && n > 1) ? qtrue : qfalse;
			break;
		}
	}
	if (i == n)
	{
		SHE_Select(hits[0], qfalse);
	}
	SHE_StartDrag(SHE_DRAG_READY, hx, hy);
}

static void SHE_DrawGrid(void)
{
	vec4_t    c;
	uikRect_t in;
	uikRect_t out;
	int       step = she_gridSteps[sh.gridStep];
	int       i;

	if (!step)
	{
		return;
	}
	Vector4Set(c, 1.0f, 1.0f, 1.0f, 0.06f);
	for (i = step; i < 640; i += step)
	{
		in.x = (float)i;
		in.y = 0.0f;
		in.w = 0.5f;
		in.h = 480.0f;
		BEUI_HudToUi(&in, &out);
		UIK_FillRect(out.x, out.y, 0.5f, out.h, c);
	}
	for (i = step; i < 480; i += step)
	{
		in.x = 0.0f;
		in.y = (float)i;
		in.w = 640.0f;
		in.h = 0.5f;
		BEUI_HudToUi(&in, &out);
		UIK_FillRect(out.x, out.y, out.w, 0.5f, c);
	}
}

static void SHE_DrawCanvas(qboolean mouseFree)
{
	vec4_t    c;
	uikRect_t f;
	uikRect_t h;
	char      name[64];
	float     hx;
	float     hy;
	int       hits[16];
	int       hover = -1;
	int       i;

	SHE_DrawGrid();
	BEUI_UiToHud(UIK_MouseX(), UIK_MouseY(), &hx, &hy);
	if (mouseFree && sh.drag == SHE_DRAG_NONE && SHE_Hits(hx, hy, hits, ARRAY_LEN(hits)))
	{
		hover = hits[0];
	}
	for (i = 0; i < shd.numElems; i++)
	{
		uikRect_t hud;

		if (!SHE_Frame(i, &hud) || (!shd.elems[i].enabled && !she.sel[i]))
		{
			continue;
		}
		BEUI_HudToUi(&hud, &f);
		if (she.sel[i])
		{
			Vector4Copy(uik_theme.highlight, c);
			c[3] = i == she.primary ? 1.0f : 0.7f;
		}
		else if (i == hover)
		{
			Vector4Set(c, 1.0f, 1.0f, 1.0f, 0.8f);
		}
		else
		{
			Vector4Set(c, 1.0f, 1.0f, 1.0f, 0.22f);
		}
		UIK_DrawFrame(f.x, f.y, f.w, f.h, she.sel[i] ? 1.0f : 0.5f, c);
	}
	if (hover >= 0 && !she.sel[hover])
	{
		SHE_UiFrame(hover, &f);
		SHD_ElemName(hover, name, sizeof(name));
		UIK_Text(f.x, f.y - 5.0f, name, UIK_TEXT_SMALL, colorWhite, UIK_VCENTER | UIK_SHADOW);
	}
	if (she.selCount == 1 && SHE_Frame(she.primary, &f))
	{
		char  x[24];
		char  y[24];
		float rect[4];

		SHE_UiFrame(she.primary, &f);
		for (i = 0; i < 4; i++)
		{
			SHE_HandleRect(&f, i, &h);
			UIK_FillRect(h.x, h.y, h.w, h.h, uik_theme.highlight);
		}
		SHD_ElemName(she.primary, name, sizeof(name));
		if (SHE_Rect(she.primary, rect))
		{
			SHD_Num(rect[0], x, sizeof(x));
			SHD_Num(rect[1], y, sizeof(y));
			UIK_Text(f.x, f.y > 12.0f ? f.y - 6.0f : f.y + f.h + 7.0f, va("%s  %s %s", name, x, y), UIK_TEXT_SMALL,
			         uik_theme.highlight, UIK_VCENTER | UIK_SHADOW);
		}
	}

	/* snap lines */
	Vector4Copy(uik_theme.highlight, c);
	c[3] = 0.6f;
	if (sh.lineX > -999.0f)
	{
		f.x = sh.lineX;
		f.y = 0.0f;
		f.w = 1.0f;
		f.h = 480.0f;
		BEUI_HudToUi(&f, &h);
		UIK_FillRect(h.x, h.y, 0.5f, h.h, c);
	}
	if (sh.lineY > -999.0f)
	{
		f.x = 0.0f;
		f.y = sh.lineY;
		f.w = 640.0f;
		f.h = 1.0f;
		BEUI_HudToUi(&f, &h);
		UIK_FillRect(h.x, h.y, h.w, 0.5f, c);
	}
	if (sh.drag == SHE_DRAG_BOX)
	{
		SHE_BoxRect(hx, hy, &f);
		BEUI_HudToUi(&f, &h);
		c[3] = 0.15f;
		UIK_FillRect(h.x, h.y, h.w, h.h, c);
		c[3] = 0.8f;
		UIK_DrawFrame(h.x, h.y, h.w, h.h, 0.5f, c);
	}
}

/* --------------------------------------------------------------------- */
/* panels                                                                */
/* --------------------------------------------------------------------- */

qboolean SHE_Button(const char* label, float* x, float y)
{
	uikRect_t r;

	r.x = *x;
	r.y = y;
	r.w = UIK_TextWidth(label, UIK_TEXT_SMALL) + 12.0f;
	r.h = 14.0f;
	*x += r.w + 3.0f;
	return UIK_Button(label, &r, UIK_TEXT_SMALL);
}

static void SHE_PanelTab(const char* idStr, const uikRect_t* r, const char* label, qboolean* hidden)
{
	uikId_t  id = UIK_Id(idStr);
	qboolean hot;

	if (UIK_Click(id, r))
	{
		*hidden = !*hidden;
		/* a field of the panel may have it */
		UIK_SetFocus(0);
		trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
	}
	hot = UIK_IsHot(id);
	UIK_RoundRect(UIK_RR_PANEL, r->x, r->y, r->w, r->h, uik_theme.panelBg, UIK_HOT(hot, uik_theme.panelBorder));
	UIK_Text(r->x + r->w * 0.5f, r->y + r->h * 0.5f, label, UIK_TEXT_NORMAL, UIK_HOT(hot, uik_theme.text),
	         UIK_ALIGN_CENTER | UIK_VCENTER);
	UIK_TooltipArea(r, *hidden ? "Show the panel (H: both)" : "Hide the panel (H: both)");
}

static void SHE_DrawAdd(const uikRect_t* r)
{
	uikRect_t row;
	uikRect_t s;
	int       group;
	int       i;

	s.x = r->x + 6.0f;
	s.y = r->y + 24.0f;
	s.w = r->w - 12.0f;
	s.h = 15.0f;
	UIK_SearchField("addsearch", sh.addSearch, sizeof(sh.addSearch), &s, "Search");
	UIK_BeginPanel(&sh.add, "addlist", r->x + 2.0f, r->y + 43.0f, r->w - 4.0f, r->h - 47.0f);
	for (group = 0; group < SHG_COUNT; group++)
	{
		qboolean title = qfalse;

		for (i = 0; i < shm_numElems; i++)
		{
			const shudElemInfo_t* e = &shm_elems[i];
			uikId_t               id;

			if ((int)e->group != group || e->kind == SHK_NONE || e->kind == SHK_EXEC ||
			        (!SHM_MultiAllowed(i) && SHE_Exists(i)))
			{
				continue;
			}
			if (sh.addSearch[0] && !Q_stristr(e->name, sh.addSearch) && !Q_stristr(e->help, sh.addSearch))
			{
				continue;
			}
			if (!title)
			{
				row = UIK_PanelRow(&sh.add, 17.0f);
				if (UIK_PanelRowVisible(&sh.add, &row))
				{
					BEUI_DrawGroupTitle(shm_groupNames[group], &row);
				}
				title = qtrue;
			}
			row = UIK_PanelRow(&sh.add, 13.0f);
			if (!UIK_PanelRowVisible(&sh.add, &row))
			{
				continue;
			}
			id = UIK_Id(e->name);
			UIK_TooltipAreaNamed(&row, e->name, e->help);
			if (UIK_Click(id, &row))
			{
				trap_S_StartLocalSound(menu_in_sound, CHAN_LOCAL_SOUND);
				SHE_AddType(i);
				break;
			}
			if (UIK_IsHot(id))
			{
				UIK_RoundRect(UIK_RR_ROW, row.x + 2.0f, row.y, row.w - 4.0f, row.h, uik_theme.rowHover, NULL);
			}
			UIK_Text(row.x + 12.0f, row.y + row.h * 0.5f, e->name, UIK_TEXT_SMALL, UIK_HOT(UIK_IsHot(id), uik_theme.text),
			         UIK_VCENTER);
		}
		if (!sh.adding)
		{
			break;
		}
	}
	UIK_EndPanel(&sh.add);
}

static void SHE_ListRow(int elem)
{
	const shudDocElem_t* e = &shd.elems[elem];
	char                 name[64];
	uikRect_t            row;
	uikRect_t            box;
	uikId_t              id;
	const float*         color;

	row = UIK_PanelRow(&sh.list, 13.0f);
	if (!UIK_PanelRowVisible(&sh.list, &row))
	{
		return;
	}
	SHD_ElemName(elem, name, sizeof(name));
	UIK_PushIdInt(elem);
	id = UIK_Id("row");

	/* on / off */
	if (SHE_Editable(elem))
	{
		uikId_t boxId = UIK_Id("on");

		box.w = box.h = 9.0f;
		box.x = row.x + row.w - 14.0f;
		box.y = row.y + 2.0f;
		if (UIK_Click(boxId, &box))
		{
			if (!SHD_Enable(elem, e->enabled ? qfalse : qtrue, SHE_Key()))
			{
				SHE_Status("This element can not be turned off here");
			}
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
			UIK_PopId();
			return;
		}
		UIK_RoundRect(UIK_RR_BOX, box.x, box.y, box.w, box.h, e->enabled ? uik_theme.accentBg : uik_theme.fieldBg,
		              UIK_HOT(UIK_IsHot(boxId), uik_theme.panelBorder));
		if (e->enabled)
		{
			UIK_Icon(UIK_ICON_CHECK, box.x, box.y, box.w, box.h, uik_theme.text);
		}
		row.w -= 16.0f;
		if (UIK_Click(id, &row))
		{
			SHE_Select(elem, (trap_Key_IsDown(K_SHIFT) || trap_Key_IsDown(K_CTRL)) ? qtrue : qfalse);
		}
	}
	if (she.sel[elem])
	{
		UIK_SelectRow(row.x + 2.0f, row.y, row.w - 2.0f, row.h);
	}
	else if (UIK_IsHot(id))
	{
		UIK_RoundRect(UIK_RR_ROW, row.x + 2.0f, row.y, row.w - 2.0f, row.h, uik_theme.rowHover, NULL);
	}
	color = !e->enabled || !SHE_Editable(elem) ? uik_theme.textDim : she.sel[elem] ? uik_theme.highlight : uik_theme.text;
	UIK_PushClip(row.x, row.y, row.w, row.h);
	UIK_Text(row.x + 12.0f, row.y + row.h * 0.5f, name, UIK_TEXT_SMALL, color, UIK_VCENTER | UIK_MATCH);
	UIK_PopClip();
	UIK_PopId();
}

static void SHE_DefaultRow(int elem, int number)
{
	uikRect_t row;
	uikId_t   id;
	int       users = 0;
	int       i;

	row = UIK_PanelRow(&sh.list, 13.0f);
	if (!UIK_PanelRowVisible(&sh.list, &row))
	{
		return;
	}
	for (i = 0; i < shd.numElems; i++)
	{
		if (shd.elems[i].def == elem && shd.elems[i].enabled)
		{
			users++;
		}
	}
	UIK_PushIdInt(elem);
	id = UIK_Id("def");
	if (UIK_Click(id, &row))
	{
		SHE_Select(elem, qfalse);
	}
	if (she.sel[elem])
	{
		UIK_SelectRow(row.x + 2.0f, row.y, row.w - 4.0f, row.h);
	}
	else if (UIK_IsHot(id))
	{
		UIK_RoundRect(UIK_RR_ROW, row.x + 2.0f, row.y, row.w - 4.0f, row.h, uik_theme.rowHover, NULL);
	}
	UIK_Text(row.x + 12.0f, row.y + row.h * 0.5f, va("Defaults %d", number), UIK_TEXT_SMALL,
	         she.sel[elem] ? uik_theme.highlight : uik_theme.text, UIK_VCENTER);
	UIK_Text(row.x + row.w - 6.0f, row.y + row.h * 0.5f, va("%d", users), UIK_TEXT_SMALL, uik_theme.textDim,
	         UIK_VCENTER | UIK_ALIGN_RIGHT);
	UIK_PopId();
}

static void SHE_DrawList(const uikRect_t* r)
{
	uikRect_t row;
	uikRect_t s;
	float     x;
	int       group;
	int       i;
	int       number = 0;

	UIK_RoundRect(UIK_RR_PANEL, r->x, r->y, r->w, r->h, she_panelBg, uik_theme.panelBorder);
	UIK_Text(r->x + 8.0f, r->y + 13.0f, sh.adding ? "ADD" : "ELEMENTS", UIK_TEXT_LARGE, uik_theme.title, UIK_VCENTER);
	x = r->x + r->w - 6.0f - UIK_TextWidth(sh.adding ? "BACK" : "+ ADD", UIK_TEXT_SMALL) - 12.0f;
	if (SHE_Button(sh.adding ? "BACK" : "+ ADD", &x, r->y + 6.0f))
	{
		sh.adding = !sh.adding;
		sh.addSearch[0] = 0;
	}
	if (sh.adding)
	{
		SHE_DrawAdd(r);
		return;
	}

	s.x = r->x + 6.0f;
	s.y = r->y + 24.0f;
	s.w = r->w - 12.0f;
	s.h = 15.0f;
	UIK_SearchField("search", sh.search, sizeof(sh.search), &s, "Search");
	UIK_SetMatch(sh.search);
	UIK_BeginPanel(&sh.list, "list", r->x + 2.0f, r->y + 43.0f, r->w - 4.0f, r->h - 47.0f);

	for (i = 0; i < shd.numElems; i++)
	{
		if (SHE_Kind(i) != SHK_DEFAULT || !shd.elems[i].enabled || sh.search[0])
		{
			continue;
		}
		if (!number)
		{
			row = UIK_PanelRow(&sh.list, 17.0f);
			if (UIK_PanelRowVisible(&sh.list, &row))
			{
				BEUI_DrawGroupTitle("Defaults", &row);
			}
		}
		SHE_DefaultRow(i, ++number);
	}
	for (group = 0; group < SHG_COUNT; group++)
	{
		qboolean title = qfalse;

		for (i = 0; i < shd.numElems; i++)
		{
			const shudDocElem_t* e = &shd.elems[i];
			char                 name[64];

			if ((e->info < 0 ? SHG_OTHER : shm_elems[e->info].group) != group || SHE_Kind(i) == SHK_DEFAULT)
			{
				continue;
			}
			if (sh.search[0])
			{
				SHD_ElemName(i, name, sizeof(name));
				if (!Q_stristr(name, sh.search))
				{
					continue;
				}
			}
			if (!title)
			{
				row = UIK_PanelRow(&sh.list, 17.0f);
				if (UIK_PanelRowVisible(&sh.list, &row))
				{
					BEUI_DrawGroupTitle(shm_groupNames[group], &row);
				}
				title = qtrue;
			}
			SHE_ListRow(i);
		}
	}
	UIK_EndPanel(&sh.list);
	UIK_SetMatch(NULL);
}

static void SHE_Close(void)
{
	trap_Cvar_Set(SHE_DRAFT_CVAR, "");
	trap_Cmd_ExecuteText(EXEC_APPEND, "shudedit end\n");
	UIK_PopScreen();
}

/* leave, or ask first; qtrue: the screen is closed */
static qboolean SHE_Back(void)
{
	if (SHE_Dirty())
	{
		sh.asking = qtrue;
		return qfalse;
	}
	SHE_Close();
	return qtrue;
}

static void SHE_UndoRedo(qboolean redo)
{
	if (!(redo ? SHD_Redo() : SHD_Undo()))
	{
		SHE_Status(redo ? "Nothing to redo" : "Nothing to undo");
		return;
	}
	SHE_CountSel();
}

static void SHE_OpenSaveAs(void)
{
	if (SHE_IsBuiltin(she.name))
	{
		SHE_UserName(she.name, sh.saveName, sizeof(sh.saveName));
	}
	else
	{
		Q_strncpyz(sh.saveName, she.name, sizeof(sh.saveName));
	}
	sh.saveAs = qtrue;
	UIK_SetFocus(UIK_Id("savename"));
}

/* qtrue: the screen is closed */
static qboolean SHE_DrawToolbar(uikRect_t* bar)
{
	char  err[128];
	float x;
	float w = 0.0f;

	bar->w = 262.0f;
	bar->h = 42.0f;
	bar->x = 320.0f - bar->w * 0.5f;
	bar->y = SHE_MARGIN;
	/* between the panels on a narrow screen */
	if (!sh.hideList && bar->x < uis.screenXmin + SHE_MARGIN * 2.0f + SHE_LIST_W)
	{
		bar->x = uis.screenXmin + SHE_MARGIN * 2.0f + SHE_LIST_W;
	}
	if (!sh.hideProps && bar->x + bar->w > uis.screenXmax - SHE_MARGIN * 2.0f - SHE_PROPS_W)
	{
		bar->x = uis.screenXmax - SHE_MARGIN * 2.0f - SHE_PROPS_W - bar->w;
	}
	UIK_RoundRect(UIK_RR_PANEL, bar->x, bar->y, bar->w, bar->h, uik_theme.panelBg, uik_theme.panelBorder);

	x = bar->x + 6.0f;
	if (SHE_Button("UNDO", &x, bar->y + 5.0f))
	{
		SHE_UndoRedo(qfalse);
	}
	if (SHE_Button("REDO", &x, bar->y + 5.0f))
	{
		SHE_UndoRedo(qtrue);
	}
	x += 6.0f;
	if (SHE_Button("SAVE", &x, bar->y + 5.0f))
	{
		SHE_Save();
	}
	if (SHE_Button("SAVE AS", &x, bar->y + 5.0f))
	{
		SHE_OpenSaveAs();
	}
	x = bar->x + bar->w - 6.0f - UIK_TextWidth("BACK", UIK_TEXT_SMALL) - 12.0f;
	if (SHE_Button("BACK", &x, bar->y + 5.0f))
	{
		if (SHE_Back())
		{
			return qtrue;
		}
	}

	x = bar->x + 6.0f;
	if (UIK_Chip(she_gridNames[sh.gridStep], sh.gridStep ? qtrue : qfalse, x, bar->y + 23.0f, &w))
	{
		sh.gridStep = (sh.gridStep + 1) % ARRAY_LEN(she_gridSteps);
	}
	x += w + 4.0f;
	if (UIK_Chip("Snap", sh.snap, x, bar->y + 23.0f, &w))
	{
		sh.snap = !sh.snap;
	}
	x += w + 4.0f;
	if (UIK_Chip("Samples", sh.samples, x, bar->y + 23.0f, &w))
	{
		sh.samples = !sh.samples;
		trap_Cmd_ExecuteText(EXEC_APPEND, va("shudedit samples %d\n", sh.samples ? 1 : 0));
	}
	x += w + 4.0f;
	if (UIK_Chip("Help", sh.help, x, bar->y + 23.0f, &w))
	{
		sh.help = !sh.help;
	}

	/* name, messages */
	UIK_Text(bar->x + bar->w * 0.5f, bar->y + bar->h + 8.0f, va("%s%s", she.name, SHE_Dirty() ? " *" : ""), UIK_TEXT_SMALL,
	         SHE_Dirty() ? uik_theme.warning : uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER | UIK_SHADOW);
	trap_Cvar_VariableStringBuffer(SHE_ERROR_CVAR, err, sizeof(err));
	if (err[0])
	{
		UIK_Text(bar->x + bar->w * 0.5f, bar->y + bar->h + 20.0f, err, UIK_TEXT_SMALL, uik_theme.warning,
		         UIK_ALIGN_CENTER | UIK_VCENTER | UIK_SHADOW);
	}
	else if (she.status[0] && uis.realtime - she.statusTime < SHE_STATUS_MS)
	{
		UIK_Text(bar->x + bar->w * 0.5f, bar->y + bar->h + 20.0f, she.status, UIK_TEXT_SMALL, colorWhite,
		         UIK_ALIGN_CENTER | UIK_VCENTER | UIK_SHADOW);
	}
	return qfalse;
}

/* --------------------------------------------------------------------- */
/* boxes                                                                 */
/* --------------------------------------------------------------------- */

static void SHE_BoxBegin(float w, float h, const char* title, uikRect_t* out)
{
	static const vec4_t shade = { 0.0f, 0.0f, 0.0f, 0.4f };

	UIK_SetInputBlocked(qfalse);
	UIK_NavModalBegin();
	UIK_FillRect(uis.screenXmin, 0.0f, uis.screenXmax - uis.screenXmin, 480.0f, shade);
	out->w = w;
	out->h = h;
	out->x = 320.0f - w * 0.5f;
	out->y = 240.0f - h * 0.5f;
	UIK_Window(out->x, out->y, w, h);
	UIK_Text(320.0f, out->y + 16.0f, title, UIK_TEXT_LARGE, uik_theme.title, UIK_ALIGN_CENTER | UIK_VCENTER);
}

/* qtrue: the screen is closed */
static qboolean SHE_DrawAsk(void)
{
	uikRect_t box;
	uikRect_t b;

	SHE_BoxBegin(300.0f, 80.0f, va("Save the changes of %s?", she.name), &box);
	b.w = 84.0f;
	b.h = 20.0f;
	b.y = box.y + 44.0f;
	b.x = 320.0f - 84.0f * 1.5f - 8.0f;
	if (UIK_Button("SAVE", &b, UIK_TEXT_NORMAL))
	{
		sh.asking = qfalse;
		if (SHE_Save())
		{
			SHE_Close();
			return qtrue;
		}
		return qfalse;
	}
	b.x += 92.0f;
	if (UIK_Button("DISCARD", &b, UIK_TEXT_NORMAL))
	{
		SHE_Close();
		return qtrue;
	}
	b.x += 92.0f;
	if (UIK_Button("CANCEL", &b, UIK_TEXT_NORMAL))
	{
		sh.asking = qfalse;
	}
	return qfalse;
}

static void SHE_DrawSaveAs(void)
{
	uikRect_t box;
	uikRect_t b;
	qboolean  enter;

	SHE_BoxBegin(280.0f, 92.0f, "Save as", &box);
	b.x = box.x + 20.0f;
	b.y = box.y + 32.0f;
	b.w = box.w - 40.0f;
	b.h = 18.0f;
	enter = (UIK_HasFocus(UIK_Id("savename")) && (UIK_KeyPressed(K_ENTER) || UIK_KeyPressed(K_KP_ENTER))) ? qtrue : qfalse;
	UIK_TextField("savename", sh.saveName, 48, &b, "File name");
	b.y = box.y + 60.0f;
	b.w = 100.0f;
	b.h = 20.0f;
	b.x = 320.0f - 104.0f;
	if (UIK_Button("SAVE", &b, UIK_TEXT_NORMAL) || enter)
	{
		if (SHE_SaveTo(sh.saveName))
		{
			sh.saveAs = qfalse;
		}
	}
	b.x = 320.0f + 4.0f;
	if (UIK_Button("CANCEL", &b, UIK_TEXT_NORMAL))
	{
		sh.saveAs = qfalse;
	}
	if (she.status[0] && uis.realtime - she.statusTime < SHE_STATUS_MS)
	{
		UIK_Text(320.0f, box.y + box.h + 12.0f, she.status, UIK_TEXT_SMALL, uik_theme.warning,
		         UIK_ALIGN_CENTER | UIK_VCENTER | UIK_SHADOW);
	}
}

static void SHE_DrawHelp(void)
{
	static const char* const lines[] =
	{
		"Drag", "move, Shift: along one axis, Alt: no snap",
		"Corner", "size, Shift: keep proportions",
		"Drag empty place", "select several",
		"Shift / Ctrl + click", "add to the selection",
		"Click again", "next element under the cursor",
		"Arrows", "move by 1, Shift: 10, Alt: size",
		"Ctrl+Z  Ctrl+Y", "undo, redo",
		"Ctrl+C  Ctrl+V", "copy, paste elements",
		"Ctrl+Shift+C  V", "copy, paste the look",
		"Ctrl+D  Del", "duplicate, delete",
		"Ctrl+A  Ctrl+S", "select all, save",
		"H  G  M", "panels, grid, mirror",
		"Right click", "take a property off",
		"Drag a letter", "change the number (X Y W H)",
		"Red bar", "the value is the element's own",
	};
	uikRect_t box;
	int       i;

	box.w = 360.0f;
	box.h = 14.0f * (ARRAY_LEN(lines) / 2) + 20.0f;
	box.x = 320.0f - box.w * 0.5f;
	box.y = 240.0f - box.h * 0.5f;
	UIK_Window(box.x, box.y, box.w, box.h);
	for (i = 0; i < ARRAY_LEN(lines); i += 2)
	{
		float y = box.y + 17.0f + 7.0f * i;

		UIK_Text(box.x + 130.0f, y, lines[i], UIK_TEXT_SMALL, uik_theme.value, UIK_VCENTER | UIK_ALIGN_RIGHT);
		UIK_Text(box.x + 142.0f, y, lines[i + 1], UIK_TEXT_SMALL, uik_theme.text, UIK_VCENTER);
	}
}

/* --------------------------------------------------------------------- */
/* keys                                                                  */
/* --------------------------------------------------------------------- */

static qboolean SHE_Letter2(int c)
{
	return (UIK_KeyPressed(c) || UIK_KeyPressed(c - ('a' - 'A'))) ? qtrue : qfalse;
}

static void SHE_Nudge(float dx, float dy)
{
	float rect[4];
	int   key = SHE_Key();
	int   i;

	for (i = 0; i < shd.numElems; i++)
	{
		if (!she.sel[i] || !SHE_Rect(i, rect))
		{
			continue;
		}
		if (trap_Key_IsDown(K_ALT))
		{
			rect[2] = rect[2] + dx < 0.0f ? 0.0f : rect[2] + dx;
			rect[3] = rect[3] + dy < 0.0f ? 0.0f : rect[3] + dy;
		}
		else
		{
			rect[0] += dx;
			rect[1] += dy;
		}
		SHE_SetRect(i, rect, key);
	}
}

static void SHE_Keys(qboolean canvasKeys)
{
	qboolean ctrl = UIK_CtrlDown();
	qboolean shift = trap_Key_IsDown(K_SHIFT);
	float    step = shift ? 10.0f : 1.0f;
	int      i;

	if (UIK_KeyPressed(K_F1))
	{
		sh.help = !sh.help;
	}
	if (ctrl)
	{
		if (SHE_Letter2('z'))
		{
			SHE_UndoRedo(shift);
		}
		else if (SHE_Letter2('y'))
		{
			SHE_UndoRedo(qtrue);
		}
		else if (SHE_Letter2('s'))
		{
			SHE_Save();
		}
		else if (SHE_Letter2('c'))
		{
			SHE_Copy();
		}
		else if (SHE_Letter2('v'))
		{
			if (shift)
			{
				SHE_PasteStyle();
			}
			else
			{
				SHE_Paste();
			}
		}
		else if (SHE_Letter2('d') && she.selCount)
		{
			SHE_Duplicate();
		}
		else if (SHE_Letter2('a'))
		{
			uikRect_t f;

			for (i = 0; i < shd.numElems; i++)
			{
				she.sel[i] = (shd.elems[i].enabled && SHE_Frame(i, &f)) ? 1 : 0;
			}
			SHE_CountSel();
		}
		return;
	}
	if (UIK_KeyPressed(K_DEL) && she.selCount)
	{
		SHE_Delete();
	}
	if (SHE_Letter2('h'))
	{
		/* both: hidden if any is seen */
		sh.hideList = sh.hideProps = (sh.hideList && sh.hideProps) ? qfalse : qtrue;
	}
	if (SHE_Letter2('g'))
	{
		sh.gridStep = (sh.gridStep + 1) % ARRAY_LEN(she_gridSteps);
	}
	if (SHE_Letter2('m') && she.selCount)
	{
		SHE_Mirror();
	}
	if (!canvasKeys)
	{
		return;
	}
	if (UIK_KeyPressed(K_LEFTARROW))
	{
		SHE_Nudge(-step, 0.0f);
	}
	if (UIK_KeyPressed(K_RIGHTARROW))
	{
		SHE_Nudge(step, 0.0f);
	}
	if (UIK_KeyPressed(K_UPARROW))
	{
		SHE_Nudge(0.0f, -step);
	}
	if (UIK_KeyPressed(K_DOWNARROW))
	{
		SHE_Nudge(0.0f, step);
	}
}

/* --------------------------------------------------------------------- */
/* screen                                                                */
/* --------------------------------------------------------------------- */

static void SHE_Restore(qboolean yes)
{
	int len;

	if (yes)
	{
		len = SHE_Read(SHE_DRAFT);
		if (len > 0 && len < (int)sizeof(she_file) - 1)
		{
			/* SHD_Load starts over: the text in the file is another one */
			if (SHD_Load(she_file, len))
			{
				sh.restored = qtrue;
			}
			else
			{
				SHE_Read(va("hud/%s.cfg", she.name));
				SHD_Load(she_file, strlen(she_file));
				SHE_Status("The draft can not be read");
			}
		}
	}
	trap_Cvar_Set(SHE_DRAFT_CVAR, she.name);
	SHE_ClearSel();
	SHE_Send("shudedit load\n");
}

static void SHE_Init(void)
{
	SHE_PropsReset();
	uis.cursorx = 320.0f;
	uis.cursory = 200.0f;
}

static void SHE_Draw(void)
{
	uikRect_t list;
	uikRect_t props;
	uikRect_t bar;
	uikRect_t canvas;
	uikId_t   canvasId;
	qboolean  modal;
	qboolean  blocked;
	uikRect_t listTab;
	uikRect_t propsTab;
	qboolean  panels;
	qboolean  showList;
	qboolean  showProps;
	qboolean  mouseFree;
	float     mx = UIK_MouseX();
	float     my = UIK_MouseY();

	if (!UIK_MouseDown(0))
	{
		if (she.contKey)
		{
			SHD_UndoBreak();
		}
		she.contKey = 0;
	}

	modal = (sh.asking || sh.saveAs) ? qtrue : qfalse;
	blocked = (modal || UIK_ColorPickerActive() || UIK_ConfirmActive() || UIK_DropdownActive()) ? qtrue : qfalse;
	/* out of the way while something is moved */
	panels = (sh.drag != SHE_DRAG_MOVE && sh.drag != SHE_DRAG_SIZE && sh.drag != SHE_DRAG_BOX) ? qtrue : qfalse;
	showList = (panels && !sh.hideList) ? qtrue : qfalse;
	showProps = (panels && !sh.hideProps) ? qtrue : qfalse;

	list.x = uis.screenXmin + SHE_MARGIN;
	list.y = SHE_MARGIN;
	list.w = SHE_LIST_W;
	list.h = 480.0f - SHE_MARGIN * 2.0f;
	props = list;
	props.w = SHE_PROPS_W;
	props.x = uis.screenXmax - SHE_MARGIN - props.w;
	bar.x = bar.y = bar.w = bar.h = 0.0f;

	/* buttons that hide the panels: on their inner edges, at the edge of the screen when hidden */
	listTab.w = propsTab.w = SHE_TAB_W;
	listTab.h = propsTab.h = SHE_TAB_H;
	listTab.y = propsTab.y = 240.0f - SHE_TAB_H * 0.5f;
	listTab.x = sh.hideList ? uis.screenXmin : list.x + list.w;
	propsTab.x = sh.hideProps ? uis.screenXmax - SHE_TAB_W : props.x - SHE_TAB_W;

	if (modal)
	{
		UIK_SetInputBlocked(qtrue);
	}

	/* where the toolbar is drawn, for the mouse; it is drawn after the frames */
	{
		static uikRect_t lastBar;

		mouseFree = !blocked;
		if ((showList && SHE_In(&list, mx, my)) || (showProps && SHE_In(&props, mx, my)) ||
		        (panels && (SHE_In(&listTab, mx, my) || SHE_In(&propsTab, mx, my))))
		{
			mouseFree = qfalse;
		}
		if (SHE_In(&lastBar, mx, my) && sh.drag == SHE_DRAG_NONE)
		{
			mouseFree = qfalse;
		}

		canvasId = UIK_Id("canvas");
		canvas.x = uis.screenXmin;
		canvas.y = 0.0f;
		canvas.w = uis.screenXmax - uis.screenXmin;
		canvas.h = 480.0f;
		UIK_NavZone("canvas");
		UIK_NavItemArrows(canvasId, &canvas);
		if (!blocked && !UIK_NavActive() && UIK_HasFocus(0))
		{
			UIK_NavSetFocus(canvasId);
		}

		if (!blocked && UIK_HasFocus(0))
		{
			SHE_Keys(UIK_NavFocused(canvasId));
		}
		if (!blocked)
		{
			SHE_CanvasInput(mouseFree);
		}
		SHE_DrawCanvas(mouseFree);

		/* the panels have dense rows: their text is smaller than in the menu */
		UIK_SetTextScale(SHE_TEXT_SCALE);
		if (showList)
		{
			UIK_NavZone("list");
			SHE_DrawList(&list);
		}
		if (showProps)
		{
			UIK_NavZone("props");
			SHE_DrawProps(&props);
		}
		if (panels)
		{
			SHE_PanelTab("listtab", &listTab, sh.hideList ? ">" : "<", &sh.hideList);
			SHE_PanelTab("propstab", &propsTab, sh.hideProps ? "<" : ">", &sh.hideProps);
		}
		UIK_NavZone("bar");
		if (sh.drag == SHE_DRAG_NONE || sh.drag == SHE_DRAG_READY)
		{
			if (SHE_DrawToolbar(&bar))
			{
				return;
			}
		}
		lastBar = bar;
		UIK_SetTextScale(1.0f);
	}

	if (sh.help && !modal)
	{
		SHE_DrawHelp();
	}
	if (sh.asking && SHE_DrawAsk())
	{
		return;
	}
	if (sh.saveAs)
	{
		SHE_DrawSaveAs();
	}
	SHE_Sync();
}

static qboolean SHE_ScreenKey(int key, qboolean down)
{
	if (key != K_ESCAPE)
	{
		return qfalse;
	}
	if (!down)
	{
		return qtrue;
	}
	if (sh.saveAs)
	{
		sh.saveAs = qfalse;
	}
	else if (sh.asking)
	{
		sh.asking = qfalse;
	}
	else if (sh.help)
	{
		sh.help = qfalse;
	}
	else if (sh.adding)
	{
		sh.adding = qfalse;
	}
	else if (sh.drag == SHE_DRAG_NONE)
	{
		SHE_Back();
	}
	return qtrue;
}

static const uikScreen_t beui_shudEditScreen =
{
	"shudedit",
	SHE_Init,
	SHE_Draw,
	NULL,
	SHE_ScreenKey,
	UIK_SCR_NOBLUR
};

const char* BEUI_OpenShudEdit(void)
{
	static char     error[160];
	uiClientState_t cs;
	char            draft[MAX_QPATH];
	int             len;

	trap_GetClientState(&cs);
	if (cs.connState != CA_ACTIVE)
	{
		return "The editor works in a game";
	}
	trap_Cvar_VariableStringBuffer("ch_file", she.name, sizeof(she.name));
	if (!she.name[0])
	{
		Q_strncpyz(she.name, "roamer", sizeof(she.name));
	}
	if (trap_Cvar_VariableValue("cg_shud") == 0.0f)
	{
		UIK_CvarSet("cg_shud", "1");
	}

	len = SHE_Read(va("hud/%s.cfg", she.name));
	if (len <= 0)
	{
		Com_sprintf(error, sizeof(error), "hud/%s.cfg can not be read", she.name);
		return error;
	}
	if (!SHD_Load(she_file, len))
	{
		Com_sprintf(error, sizeof(error), "%s: %s", she.name, shd.error);
		return error;
	}

	/* the clipboard goes on from one HUD to another */
	sh.drag = SHE_DRAG_NONE;
	sh.lineX = sh.lineY = -1000.0f;
	sh.snap = qtrue;
	sh.adding = sh.help = sh.asking = sh.saveAs = sh.restored = qfalse;
	sh.search[0] = 0;
	memset(&sh.list, 0, sizeof(sh.list));
	memset(&sh.add, 0, sizeof(sh.add));
	memset(&she.props, 0, sizeof(she.props));
	she.contKey = 0;
	she.status[0] = 0;
	SHE_ClearSel();
	SHE_LoadBuiltin();
	trap_Cvar_Set(SHE_ERROR_CVAR, "");

	trap_Cvar_VariableStringBuffer(SHE_DRAFT_CVAR, draft, sizeof(draft));
	UIK_PushScreen(&beui_shudEditScreen, qfalse);
	if (draft[0] && !Q_stricmp(draft, she.name) && SHE_Read(SHE_DRAFT) > 0 && strcmp(she_file, shd.text))
	{
		/* the draft in the file is asked about, it is not written over yet */
		UIK_ConfirmOpen("Restore the changes that were not saved?", SHE_Restore);
		sh.sentRevision = SHD_Revision();
		trap_Cmd_ExecuteText(EXEC_APPEND, va("shudedit begin %d\n", sh.samples ? 1 : 0));
	}
	else
	{
		trap_Cvar_Set(SHE_DRAFT_CVAR, she.name);
		SHE_Send(va("shudedit begin %d\n", sh.samples ? 1 : 0));
	}
	return NULL;
}

/* typed in the console: shudedit */
void BEUI_ShudEditCommand(void)
{
	const char* error;

	if (!BEUI_Active())
	{
		Com_Printf("The SuperHUD editor is in the new menu: be_newMenu 1, vid_restart\n");
		return;
	}
	if (UIK_ActiveScreen() == &beui_shudEditScreen && (trap_Key_GetCatcher() & KEYCATCH_UI))
	{
		return;
	}
	uis.menusp = 0;
	uis.activemenu = NULL;
	error = BEUI_OpenShudEdit();
	if (error)
	{
		Com_Printf("^3SuperHUD editor: %s\n", error);
		return;
	}
	trap_Key_SetCatcher(KEYCATCH_UI);
}
