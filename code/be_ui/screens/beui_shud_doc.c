/*
===========================================================================
beui_shud_doc.c - SuperHUD editor: the config as text

The text of the file is the document. An index of the elements and their
properties is made from it, by the same rules as superhud_configparser.c of
cgame; a change replaces a piece of the text and makes the index again. So
everything the editor does not know or does not touch stays as it was.

Elements that are commented out ("#Name { ... }", every line from its first
character) are in the index too, disabled.
===========================================================================
*/

#include "../../qcommon/q_shared.h"
#include "beui_shud.h"

shudDoc_t shd;

typedef struct
{
	int len;
	int key;         /* undo key of the change made from this state */
	int revision;
} shdState_t;

/* ring of earlier texts, and of the undone ones */
static char       shd_undoText[SHD_UNDO_MAX][SHD_TEXT_MAX];
static shdState_t shd_undo[SHD_UNDO_MAX];
static int        shd_undoFirst;       /* oldest */
static int        shd_undoNum;         /* states before the current one */
static int        shd_redoNum;         /* after it, in the ring behind the undo ones */
static int        shd_lastKey;
static int        shd_revision;        /* of the current text */
static int        shd_revisionNext;
static int        shd_savedRevision;

/* a change is built here */
static char       shd_work[SHD_TEXT_MAX];

/* --------------------------------------------------------------------- */
/* characters                                                            */
/* --------------------------------------------------------------------- */

static qboolean SHD_IsName(int c)
{
	return ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '!') ? qtrue : qfalse;
}

/* between elements and properties the parser (signed chars) skips these too */
static qboolean SHD_IsGap(int c)
{
	c &= 255;
	return ((c && c <= ' ') || c >= 128) ? qtrue : qfalse;
}

static qboolean SHD_IsBlank(int c)
{
	return (c == ' ' || c == '\t' || c == '\r') ? qtrue : qfalse;
}

/* chars of the text are read as the parser does: anything below a space is one */
static qboolean SHD_IsSpace(int c)
{
	return (c > 0 && c <= ' ') ? qtrue : qfalse;
}

static int SHD_LineStart(int pos)
{
	while (pos > 0 && shd.text[pos - 1] != '\n')
	{
		pos--;
	}
	return pos;
}

/* position of the \n or of the end of the text */
static int SHD_LineEnd(int pos)
{
	while (pos < shd.len && shd.text[pos] != '\n')
	{
		pos++;
	}
	return pos;
}

/* nothing but blanks (and the # of a disabled element) before pos on its line */
static qboolean SHD_LeadsLine(int pos)
{
	while (pos > 0 && shd.text[pos - 1] != '\n')
	{
		pos--;
		if (!SHD_IsBlank(shd.text[pos]) && shd.text[pos] != '#')
		{
			return qfalse;
		}
	}
	return qtrue;
}

/* the # that comments a line of a disabled element out: the first character of the line */
static qboolean SHD_FirstHash(int pos)
{
	if (shd.text[pos] != '#')
	{
		return qfalse;
	}
	while (pos > 0 && shd.text[pos - 1] != '\n')
	{
		pos--;
		if (!SHD_IsBlank(shd.text[pos]))
		{
			return qfalse;
		}
	}
	return qtrue;
}

static int SHD_LineNumber(int pos)
{
	int n = 1;
	int i;

	for (i = 0; i < pos && i < shd.len; i++)
	{
		if (shd.text[i] == '\n')
		{
			n++;
		}
	}
	return n;
}

static qboolean SHD_Fail(int pos, const char* what)
{
	if (!shd.error[0])
	{
		shd.errorLine = SHD_LineNumber(pos);
		Com_sprintf(shd.error, sizeof(shd.error), "line %d: %s", shd.errorLine, what);
	}
	return qfalse;
}

/* --------------------------------------------------------------------- */
/* index                                                                 */
/* --------------------------------------------------------------------- */

/* a comment goes to the end of its line; the # in front of the lines of a disabled element is none */
static int SHD_SkipComment(int p, int end, qboolean disabled)
{
	if (disabled && SHD_FirstHash(p))
	{
		return p + 1;
	}
	while (p < end && shd.text[p] != '\n')
	{
		p++;
	}
	return p;
}

/* spaces, commas and comments before a value */
static int SHD_SkipToValue(int p, int end, qboolean disabled)
{
	while (p < end)
	{
		if (SHD_IsSpace(shd.text[p]) || shd.text[p] == ',')
		{
			p++;
		}
		else if (shd.text[p] == '#')
		{
			p = SHD_SkipComment(p, end, disabled);
		}
		else
		{
			break;
		}
	}
	return p;
}

/* one number or $variable at p; returns the position after it, p if there is none */
static int SHD_SkipNumber(int p, int end)
{
	int q = p;
	int digits = 0;

	if (q < end && shd.text[q] == '$')
	{
		q++;
		while (q < end && SHD_IsName(shd.text[q]))
		{
			q++;
		}
		return q > p + 1 ? q : p;
	}
	while (q < end && ((shd.text[q] >= '0' && shd.text[q] <= '9') || shd.text[q] == '.' || shd.text[q] == '-'))
	{
		if (shd.text[q] >= '0' && shd.text[q] <= '9')
		{
			digits++;
		}
		q++;
	}
	return digits ? q : p;
}

static int SHD_SkipNumbers(shudDocProp_t* out, int p, int end, int max, qboolean disabled)
{
	int n;
	int q;
	int r;

	for (n = 0; n < max; n++)
	{
		q = SHD_SkipToValue(p, end, disabled);
		r = SHD_SkipNumber(q, end);
		if (r == q)
		{
			break;
		}
		if (!n)
		{
			out->value = q;
		}
		p = r;
	}
	out->end = p;
	return n;
}

/* value of a property; p: after its name */
static qboolean SHD_ScanValue(shudDocProp_t* out, int p, int end, qboolean disabled)
{
	const shudProp_t* prop = &shm_props[out->prop];
	int               q;
	char              c;

	out->value = out->end = p;
	switch (prop->value)
	{
		case SHV_FLAG:
			return qtrue;

		case SHV_NUMBERS:
			if (SHD_SkipNumbers(out, p, end, prop->max, disabled) < prop->min)
			{
				return SHD_Fail(p, va("%s: not enough numbers", prop->name));
			}
			return qtrue;

		case SHV_COLOR:
			q = SHD_SkipToValue(p, end, disabled);
			c = q < end ? shd.text[q] : 0;
			if (c == 't' || c == 'T' || c == 'e' || c == 'E' || c == 'i' || c == 'I')
			{
				out->value = q;
				out->end = q + 1;
				return qtrue;
			}
			if (SHD_SkipNumbers(out, p, end, 4, disabled) < 4)
			{
				return SHD_Fail(p, va("%s: not a color", prop->name));
			}
			return qtrue;

		case SHV_LETTER:
			q = SHD_SkipToValue(p, end, disabled);
			c = q < end ? shd.text[q] : 0;
			if (c >= 'a' && c <= 'z')
			{
				c -= 'a' - 'A';
			}
			if (!c || !strchr(prop->letters, c))
			{
				return SHD_Fail(p, va("%s: wrong value", prop->name));
			}
			out->value = q;
			out->end = q + 1;
			return qtrue;

		case SHV_STRING:
			q = SHD_SkipToValue(p, end, disabled);
			out->value = q;
			while (q < end && shd.text[q] != ';' && shd.text[q] != '#' && shd.text[q] != '\n' && shd.text[q] != '}')
			{
				q++;
			}
			while (q > out->value && SHD_IsBlank(shd.text[q - 1]))
			{
				q--;
			}
			out->end = q;
			if (q == out->value)
			{
				return SHD_Fail(p, va("%s: no value", prop->name));
			}
			return qtrue;

		case SHV_VISFLAGS:
		default:
			q = SHD_SkipToValue(p, end, disabled);
			out->value = out->end = q;
			while (q < end && shd.text[q] != ';' && shd.text[q] != '}')
			{
				if (SHD_IsName(shd.text[q]))
				{
					while (q < end && SHD_IsName(shd.text[q]))
					{
						q++;
					}
					out->end = q;
				}
				else if (SHD_IsSpace(shd.text[q]) || shd.text[q] == ',' || shd.text[q] == '#')
				{
					q = SHD_SkipToValue(q, end, disabled);
				}
				else
				{
					return SHD_Fail(q, "visflags: wrong character");
				}
			}
			if (out->end == out->value)
			{
				out->value = out->end = p;
			}
			return qtrue;
	}
}

/* properties of an element; p: after the {. Returns the position of the }, -1 on an error */
static int SHD_ScanBody(shudDocElem_t* e, int p, int end)
{
	qboolean       disabled = e->enabled ? qfalse : qtrue;
	shudDocProp_t* prop;
	int            q;

	e->firstProp = shd.numProps;
	e->numProps = 0;
	while (p < end)
	{
		if (SHD_IsGap(shd.text[p]) || shd.text[p] == ';')
		{
			p++;
			continue;
		}
		if (shd.text[p] == '#')
		{
			p = SHD_SkipComment(p, end, disabled);
			continue;
		}
		if (shd.text[p] == '}')
		{
			return p;
		}
		q = p;
		while (q < end && SHD_IsName(shd.text[q]))
		{
			q++;
		}
		if (shd.numProps >= SHD_MAX_PROPS)
		{
			SHD_Fail(p, "too many properties");
			return -1;
		}
		prop = &shd.props[shd.numProps];
		prop->prop = SHM_FindProp(shd.text + p, q - p);
		prop->start = p;
		if (prop->prop < 0)
		{
			SHD_Fail(p, "unknown property");
			return -1;
		}
		if (!SHD_ScanValue(prop, q, end, disabled))
		{
			return -1;
		}
		p = prop->end;
		shd.numProps++;
		e->numProps++;
	}
	SHD_Fail(end, "no } at the end of an element");
	return -1;
}

/* } of the body of exec or of an unknown element, -1: none */
static int SHD_SkipBody(int p, int info)
{
	int depth = 1;

	while (p < shd.len)
	{
		if (info >= 0)
		{
			/* exec: a comment hides the rest of its line */
			if (shd.text[p] == '#')
			{
				p = SHD_LineEnd(p);
				continue;
			}
			if (shd.text[p] == '}')
			{
				return p;
			}
		}
		else if (shd.text[p] == '{')
		{
			depth++;
		}
		else if (shd.text[p] == '}' && --depth == 0)
		{
			return p;
		}
		p++;
	}
	return -1;
}

/*
p: the first # of a line. Is it "#Name { ... }" with every line commented out?
Returns the position after the } and fills the element, 0 if it is a plain comment.
*/
static int SHD_ScanDisabled(shudDocElem_t* e, int p)
{
	int savedProps = shd.numProps;
	int savedLine = shd.errorLine;
	int start = p;
	int end;
	int limit;
	int close;

	while (p < shd.len && (shd.text[p] == '#' || SHD_IsBlank(shd.text[p])))
	{
		p++;
	}
	end = p;
	while (end < shd.len && SHD_IsName(shd.text[end]))
	{
		end++;
	}
	if (end == p)
	{
		return 0;
	}
	e->info = SHM_FindElem(shd.text + p, end - p);
	if (e->info < 0 || shm_elems[e->info].kind == SHK_EXEC)
	{
		return 0;
	}
	e->start = start;
	e->nameStart = p;
	e->nameEnd = end;
	/* as far as the lines begin with a # */
	limit = SHD_LineEnd(end);
	while (limit < shd.len)
	{
		int q = limit + 1;

		while (q < shd.len && SHD_IsBlank(shd.text[q]))
		{
			q++;
		}
		if (q >= shd.len || shd.text[q] != '#')
		{
			break;
		}
		limit = SHD_LineEnd(q);
	}

	/* the { may be on the next line */
	p = end;
	while (p < limit && (SHD_IsSpace(shd.text[p]) || SHD_FirstHash(p)))
	{
		p++;
	}
	if (p >= limit || shd.text[p] != '{')
	{
		return 0;
	}
	e->body = p + 1;
	e->enabled = qfalse;

	close = SHD_ScanBody(e, e->body, limit);
	if (close < 0)
	{
		/* text that only looks like an element */
		shd.numProps = savedProps;
		shd.errorLine = savedLine;
		shd.error[0] = 0;
		return 0;
	}
	e->bodyEnd = close;
	e->end = close + 1;
	return e->end;
}

static qboolean SHD_Index(void)
{
	shudDocElem_t* e;
	int            p = 0;
	int            q;
	int            def = -1;
	int            loadIndex = 0;

	shd.numElems = 0;
	shd.numProps = 0;
	shd.error[0] = 0;
	shd.errorLine = 0;

	while (p < shd.len)
	{
		if (SHD_IsGap(shd.text[p]))
		{
			p++;
			continue;
		}
		if (shd.numElems >= SHD_MAX_ELEMS)
		{
			return SHD_Fail(p, "too many elements");
		}
		e = &shd.elems[shd.numElems];
		memset(e, 0, sizeof(*e));
		e->info = -1;
		e->def = -1;
		e->loadIndex = -1;
		e->firstProp = shd.numProps;

		if (shd.text[p] == '#')
		{
			q = SHD_LeadsLine(p) ? SHD_ScanDisabled(e, p) : 0;
			if (q)
			{
				e->def = def;
				shd.numElems++;
				p = q;
			}
			else
			{
				p = SHD_LineEnd(p);
			}
			continue;
		}

		e->start = e->nameStart = p;
		q = p;
		while (q < shd.len && SHD_IsName(shd.text[q]))
		{
			q++;
		}
		if (q == p)
		{
			return SHD_Fail(p, "element name expected");
		}
		e->nameEnd = q;
		e->info = SHM_FindElem(shd.text + p, q - p);
		e->enabled = qtrue;

		p = q;
		if (e->info < 0)
		{
			/* the loader goes to the first {, whatever is before it */
			while (p < shd.len && shd.text[p] != '{')
			{
				p++;
			}
		}
		while (p < shd.len && (SHD_IsSpace(shd.text[p]) || shd.text[p] == '#'))
		{
			p = shd.text[p] == '#' ? SHD_LineEnd(p) : p + 1;
		}
		if (p >= shd.len || shd.text[p] != '{')
		{
			return SHD_Fail(e->start, "{ expected after the element name");
		}
		e->body = p + 1;

		if (e->info < 0 || shm_elems[e->info].kind == SHK_EXEC)
		{
			e->bodyEnd = SHD_SkipBody(e->body, e->info);
			if (e->bodyEnd < 0)
			{
				return SHD_Fail(e->start, "no } at the end of an element");
			}
		}
		else
		{
			e->bodyEnd = SHD_ScanBody(e, e->body, shd.len);
			if (e->bodyEnd < 0)
			{
				return qfalse;
			}
			e->loadIndex = loadIndex++;
			if (shm_elems[e->info].kind == SHK_DEFAULT)
			{
				def = shd.numElems;
			}
			else
			{
				e->def = def;
			}
		}
		e->end = e->bodyEnd + 1;
		p = e->end;
		shd.numElems++;
	}
	return qtrue;
}

/* --------------------------------------------------------------------- */
/* undo                                                                  */
/* --------------------------------------------------------------------- */

static int SHD_Slot(int n)
{
	return (shd_undoFirst + n) % SHD_UNDO_MAX;
}

/* the current text is kept in the slot n of the ring */
static void SHD_StoreState(int n, int key)
{
	int s = SHD_Slot(n);

	memcpy(shd_undoText[s], shd.text, shd.len + 1);
	shd_undo[s].len = shd.len;
	shd_undo[s].key = key;
	shd_undo[s].revision = shd_revision;
}

static void SHD_LoadState(int n)
{
	int s = SHD_Slot(n);

	memcpy(shd.text, shd_undoText[s], shd_undo[s].len + 1);
	shd.len = shd_undo[s].len;
	shd_revision = shd_undo[s].revision;
	SHD_Index();
}

/*
shd.text becomes shd_work, len long. The text before is an undo step, unless the
change goes on with the one before. A text that is not a config is not taken.
*/
static qboolean SHD_Commit(int len, int undoKey)
{
	static char old[SHD_TEXT_MAX];
	int         oldLen = shd.len;
	qboolean    join = (undoKey && undoKey == shd_lastKey && shd_undoNum > 0 && !shd_redoNum) ? qtrue : qfalse;

	if (len == shd.len && SHD_SameBytes(shd.text, shd_work, len))
	{
		return qtrue;
	}
	memcpy(old, shd.text, oldLen + 1);
	memcpy(shd.text, shd_work, len);
	shd.text[len] = 0;
	shd.len = len;
	if (!SHD_Index())
	{
		memcpy(shd.text, old, oldLen + 1);
		shd.len = oldLen;
		SHD_Index();
		return qfalse;
	}

	if (!join)
	{
		/* the text before the change; shd.text is the new one already */
		memcpy(shd_work, shd.text, len + 1);
		memcpy(shd.text, old, oldLen + 1);
		shd.len = oldLen;
		if (shd_undoNum == SHD_UNDO_MAX)
		{
			shd_undoFirst = (shd_undoFirst + 1) % SHD_UNDO_MAX;
			shd_undoNum--;
		}
		SHD_StoreState(shd_undoNum, undoKey);
		shd_undoNum++;
		memcpy(shd.text, shd_work, len + 1);
		shd.len = len;
	}
	shd_redoNum = 0;
	shd_lastKey = undoKey;
	shd_revision = ++shd_revisionNext;
	return qtrue;
}

/* the states after the current one stay in the ring, one slot further: the current text takes the place between */
qboolean SHD_Undo(void)
{
	static char cur[SHD_TEXT_MAX];
	int         curLen = shd.len;
	int         curRevision = shd_revision;
	int         s;

	if (!shd_undoNum)
	{
		return qfalse;
	}
	memcpy(cur, shd.text, curLen + 1);
	shd_undoNum--;
	SHD_LoadState(shd_undoNum);
	/* swap: the slot now holds what redo brings back */
	s = SHD_Slot(shd_undoNum);
	memcpy(shd_undoText[s], cur, curLen + 1);
	shd_undo[s].len = curLen;
	shd_undo[s].revision = curRevision;
	shd_redoNum++;
	shd_lastKey = 0;
	return qtrue;
}

qboolean SHD_Redo(void)
{
	static char cur[SHD_TEXT_MAX];
	int         curLen = shd.len;
	int         curRevision = shd_revision;
	int         s;

	if (!shd_redoNum)
	{
		return qfalse;
	}
	memcpy(cur, shd.text, curLen + 1);
	SHD_LoadState(shd_undoNum);
	s = SHD_Slot(shd_undoNum);
	memcpy(shd_undoText[s], cur, curLen + 1);
	shd_undo[s].len = curLen;
	shd_undo[s].revision = curRevision;
	shd_undoNum++;
	shd_redoNum--;
	shd_lastKey = 0;
	return qtrue;
}

int SHD_UndoCount(void)
{
	return shd_undoNum;
}

int SHD_RedoCount(void)
{
	return shd_redoNum;
}

void SHD_UndoBreak(void)
{
	shd_lastKey = 0;
}

void SHD_MarkSaved(void)
{
	shd_savedRevision = shd_revision;
}

qboolean SHD_Dirty(void)
{
	return shd_savedRevision != shd_revision ? qtrue : qfalse;
}

int SHD_Revision(void)
{
	return shd_revision;
}

/* --------------------------------------------------------------------- */
/* reading                                                               */
/* --------------------------------------------------------------------- */

qboolean SHD_Load(const char* text, int len)
{
	SHM_Init();
	shd_undoFirst = shd_undoNum = shd_redoNum = 0;
	shd_lastKey = 0;
	shd_revision = ++shd_revisionNext;
	shd_savedRevision = shd_revision;
	shd.len = 0;
	shd.text[0] = 0;
	shd.numElems = shd.numProps = 0;
	shd.error[0] = 0;
	if (len >= SHD_TEXT_MAX - 1)
	{
		Com_sprintf(shd.error, sizeof(shd.error), "the config is too big (%d KB)", len / 1024);
		return qfalse;
	}
	memcpy(shd.text, text, len);
	shd.text[len] = 0;
	/* the loader ends at the first 0 */
	shd.len = strlen(shd.text);
	return SHD_Index();
}

static void SHD_Slice(int start, int end, char* out, int size)
{
	int i = 0;

	while (start < end && i < size - 1)
	{
		out[i++] = shd.text[start++];
	}
	out[i] = 0;
}

void SHD_ElemName(int elem, char* out, int size)
{
	out[0] = 0;
	if (elem >= 0 && elem < shd.numElems)
	{
		SHD_Slice(shd.elems[elem].nameStart, shd.elems[elem].nameEnd, out, size);
	}
}

/* the last one counts; NULL: not set */
static const shudDocProp_t* SHD_FindProp(int elem, int prop)
{
	const shudDocElem_t* e;
	int                  i;

	if (elem < 0 || elem >= shd.numElems)
	{
		return NULL;
	}
	e = &shd.elems[elem];
	for (i = e->numProps - 1; i >= 0; i--)
	{
		if (shd.props[e->firstProp + i].prop == prop)
		{
			return &shd.props[e->firstProp + i];
		}
	}
	return NULL;
}

/* comments and line breaks in a value become one space */
static void SHD_ValueText(const shudDocProp_t* p, qboolean disabled, char* out, int size)
{
	int      q = p->value;
	int      i = 0;
	qboolean space = qfalse;

	while (q < p->end && i < size - 2)
	{
		if (SHD_IsSpace(shd.text[q]) || (shd.text[q] == ',' && shm_props[p->prop].value != SHV_STRING))
		{
			space = qtrue;
			q++;
			continue;
		}
		if (shd.text[q] == '#')
		{
			q = SHD_SkipComment(q, p->end, disabled);
			space = qtrue;
			continue;
		}
		if (space && i)
		{
			out[i++] = ' ';
		}
		space = qfalse;
		out[i++] = shd.text[q++];
	}
	out[i] = 0;
}

qboolean SHD_Own(int elem, int prop, char* out, int size)
{
	const shudDocProp_t* p = SHD_FindProp(elem, prop);

	out[0] = 0;
	if (!p)
	{
		return qfalse;
	}
	SHD_ValueText(p, shd.elems[elem].enabled ? qfalse : qtrue, out, size);
	return qtrue;
}

qboolean SHD_Get(int elem, int prop, char* out, int size, qboolean* inherited)
{
	if (inherited)
	{
		*inherited = qfalse;
	}
	if (SHD_Own(elem, prop, out, size))
	{
		return qtrue;
	}
	if (elem < 0 || elem >= shd.numElems || shd.elems[elem].def < 0)
	{
		return qfalse;
	}
	if (!SHD_Own(shd.elems[elem].def, prop, out, size))
	{
		return qfalse;
	}
	if (inherited)
	{
		*inherited = qtrue;
	}
	return qtrue;
}

/* --------------------------------------------------------------------- */
/* changes                                                               */
/* --------------------------------------------------------------------- */

/* shd_work := the text with [start, end) replaced; returns the new length, -1: no room */
static int SHD_Splice(int start, int end, const char* with, int withLen)
{
	int len = shd.len - (end - start) + withLen;

	if (len >= SHD_TEXT_MAX - 1)
	{
		return -1;
	}
	memcpy(shd_work, shd.text, start);
	memcpy(shd_work + start, with, withLen);
	memcpy(shd_work + start + withLen, shd.text + end, shd.len - end);
	shd_work[len] = 0;
	return len;
}

static qboolean SHD_Replace(int start, int end, const char* with, int undoKey)
{
	int len = SHD_Splice(start, end, with, strlen(with));

	return len < 0 ? qfalse : SHD_Commit(len, undoKey);
}

/* something that ends a value comes next on the line */
static qboolean SHD_Terminated(int p)
{
	while (p < shd.len && SHD_IsBlank(shd.text[p]))
	{
		p++;
	}
	return (p < shd.len && (shd.text[p] == ';' || shd.text[p] == '}')) ? qtrue : qfalse;
}

qboolean SHD_Set(int elem, int prop, const char* value, int undoKey)
{
	char                 buf[512];
	char                 lead[64];
	const shudDocProp_t* p;
	const shudDocProp_t* last;
	const shudDocElem_t* e;
	int                  at;
	int                  i;

	if (elem < 0 || elem >= shd.numElems || prop < 0 || prop >= SHP_COUNT)
	{
		return qfalse;
	}
	e = &shd.elems[elem];
	if (e->info < 0 || shm_elems[e->info].kind == SHK_EXEC)
	{
		return qfalse;
	}

	p = SHD_FindProp(elem, prop);
	if (p)
	{
		if (p->value == p->end)
		{
			/* the name alone: fill, "fade" */
			if (!value[0])
			{
				return qtrue;
			}
			Com_sprintf(buf, sizeof(buf), " %s%s", value, SHD_Terminated(p->end) ? "" : ";");
		}
		else
		{
			Com_sprintf(buf, sizeof(buf), "%s%s", value, SHD_Terminated(p->end) ? "" : ";");
		}
		return SHD_Replace(p->value, p->end, buf, undoKey);
	}

	/* after the last property, on a line of its own if that one is */
	if (!e->numProps)
	{
		Com_sprintf(buf, sizeof(buf), " %s%s%s;%s", shm_props[prop].name, value[0] ? " " : "", value,
		            shd.text[e->body] == '}' ? " " : "");
		return SHD_Replace(e->body, e->body, buf, undoKey);
	}
	last = &shd.props[e->firstProp + e->numProps - 1];
	at = last->end;
	lead[0] = 0;
	if (SHD_LeadsLine(last->start))
	{
		int from = SHD_LineStart(last->start);

		for (i = 0; from + i < last->start && i < (int)sizeof(lead) - 1; i++)
		{
			lead[i] = shd.text[from + i];
		}
		lead[i] = 0;
	}
	if (SHD_Terminated(at))
	{
		while (SHD_IsBlank(shd.text[at]))
		{
			at++;
		}
		if (shd.text[at] == ';')
		{
			at++;
		}
		else
		{
			at = last->end;
		}
	}
	i = (at > last->end && shd.text[at - 1] == ';') ? 1 : 0;
	if (lead[0] || SHD_LineStart(last->start) == last->start)
	{
		/* a comment after the last property stays with it */
		int q = at;

		while (SHD_IsBlank(shd.text[q]))
		{
			q++;
		}
		if (i && shd.text[q] == '#')
		{
			at = SHD_LineEnd(q);
		}
		Com_sprintf(buf, sizeof(buf), "%s\n%s%s%s%s;", i ? "" : ";", lead, shm_props[prop].name, value[0] ? " " : "", value);
	}
	else
	{
		Com_sprintf(buf, sizeof(buf), "%s %s%s%s;", i ? "" : ";", shm_props[prop].name, value[0] ? " " : "", value);
	}
	return SHD_Replace(at, at, buf, undoKey);
}

/* [*start, *end) of a property with its ; and the blanks, of the whole line if there is nothing else on it */
static void SHD_PropRange(const shudDocProp_t* p, int* start, int* end)
{
	int s = p->start;
	int e = p->end;
	int q = e;

	while (q < shd.len && SHD_IsBlank(shd.text[q]))
	{
		q++;
	}
	if (q < shd.len && shd.text[q] == ';')
	{
		e = q + 1;
	}
	q = e;
	while (q < shd.len && SHD_IsBlank(shd.text[q]))
	{
		q++;
	}
	if (SHD_LeadsLine(s) && q < shd.len && shd.text[q] == '\n')
	{
		s = SHD_LineStart(s);
		e = q + 1;
	}
	else if (q < shd.len && shd.text[q] != '\n')
	{
		e = q;
	}
	*start = s;
	*end = e;
}

qboolean SHD_Unset(int elem, int prop, int undoKey)
{
	const shudDocProp_t* p;
	int                  start;
	int                  end;
	int                  key = undoKey;
	qboolean             changed = qfalse;

	/* more than one: they go one by one, as one step */
	while ((p = SHD_FindProp(elem, prop)) != NULL)
	{
		if (!key)
		{
			key = 0x7f000000 | (elem << 8) | prop;
			shd_lastKey = 0;
		}
		SHD_PropRange(p, &start, &end);
		if (!SHD_Replace(start, end, "", key))
		{
			break;
		}
		changed = qtrue;
	}
	if (!undoKey)
	{
		shd_lastKey = 0;
	}
	return changed;
}

/* where an element put after elem goes: the beginning of the line after it */
static int SHD_After(int elem)
{
	int p;

	if (elem < 0 || elem >= shd.numElems)
	{
		return shd.len;
	}
	p = SHD_LineEnd(shd.elems[elem].end);
	/* another element begins on the same line */
	if (elem + 1 < shd.numElems && shd.elems[elem + 1].start < p)
	{
		return shd.elems[elem].end;
	}
	return p < shd.len ? p + 1 : p;
}

int SHD_AddText(const char* text, int after, int undoKey)
{
	static char buf[4096];
	int         at = SHD_After(after);
	int         i;

	buf[0] = 0;
	if (at > 0 && shd.text[at - 1] != '\n')
	{
		Q_strcat(buf, sizeof(buf), "\n");
	}
	Q_strcat(buf, sizeof(buf), text);
	if ((int)strlen(text) + 4 > (int)sizeof(buf))
	{
		return -1;
	}
	Q_strcat(buf, sizeof(buf), "\n");
	i = (buf[0] == '\n') ? 1 : 0;
	if (!SHD_Replace(at, at, buf, undoKey))
	{
		return -1;
	}
	at += i;
	for (i = 0; i < shd.numElems; i++)
	{
		if (shd.elems[i].start >= at)
		{
			return i;
		}
	}
	return -1;
}

int SHD_Add(int info, int after, const char* body, int undoKey)
{
	char buf[512];

	if (info < 0 || info >= shm_numElems)
	{
		return -1;
	}
	Com_sprintf(buf, sizeof(buf), "%s { %s }", shm_elems[info].name, body);
	return SHD_AddText(buf, after, undoKey);
}

/* own text of an element; the # of a disabled one is taken off */
void SHD_Copy(int elem, char* out, int size)
{
	const shudDocElem_t* e;
	int                  p;
	int                  i = 0;

	out[0] = 0;
	if (elem < 0 || elem >= shd.numElems)
	{
		return;
	}
	e = &shd.elems[elem];
	p = e->enabled ? e->start : e->nameStart;
	while (p < e->end && i < size - 1)
	{
		if (!e->enabled && SHD_FirstHash(p))
		{
			p++;
			continue;
		}
		out[i++] = shd.text[p++];
	}
	out[i] = 0;
}

int SHD_Duplicate(int elem, int undoKey)
{
	static char buf[4096];

	if (elem < 0 || elem >= shd.numElems || shd.elems[elem].info < 0)
	{
		return -1;
	}
	if (shd.elems[elem].end - shd.elems[elem].start >= (int)sizeof(buf) - 8)
	{
		return -1;
	}
	SHD_Copy(elem, buf, sizeof(buf));
	return SHD_AddText(buf, elem, undoKey);
}

qboolean SHD_Delete(int elem, int undoKey)
{
	const shudDocElem_t* e;
	int                  start;
	int                  end;

	if (elem < 0 || elem >= shd.numElems)
	{
		return qfalse;
	}
	e = &shd.elems[elem];
	start = e->start;
	end = e->end;

	/* alone on its lines: they go with the comment after it */
	if (SHD_LeadsLine(start))
	{
		int lineEnd = SHD_LineEnd(end);
		int q = end;

		while (q < lineEnd && SHD_IsBlank(shd.text[q]))
		{
			q++;
		}
		if (q == lineEnd || shd.text[q] == '#')
		{
			start = SHD_LineStart(start);
			end = lineEnd < shd.len ? lineEnd + 1 : lineEnd;
		}
	}
	return SHD_Replace(start, end, "", undoKey);
}

/* comments the lines of an element out, or takes the # off */
qboolean SHD_Enable(int elem, qboolean on, int undoKey)
{
	static char          buf[8192];
	const shudDocElem_t* e;
	int                  p;
	int                  i = 0;
	int                  lineEnd;

	if (elem < 0 || elem >= shd.numElems)
	{
		return qfalse;
	}
	e = &shd.elems[elem];
	if (e->info < 0 || shm_elems[e->info].kind == SHK_EXEC || e->enabled == on)
	{
		return qfalse;
	}
	if (e->end - e->start > (int)sizeof(buf) / 2)
	{
		return qfalse;
	}

	if (on)
	{
		for (p = e->nameStart; p < e->end; p++)
		{
			if (SHD_FirstHash(p))
			{
				continue;
			}
			buf[i++] = shd.text[p];
		}
		buf[i] = 0;
		return SHD_Replace(e->start, e->end, buf, undoKey);
	}

	/* another element before it on the line would hide nothing, after it would be hidden too */
	if (!SHD_LeadsLine(e->start))
	{
		buf[i++] = '\n';
	}
	buf[i++] = '#';
	for (p = e->start; p < e->end; p++)
	{
		buf[i++] = shd.text[p];
		if (shd.text[p] == '\n')
		{
			buf[i++] = '#';
		}
	}
	lineEnd = SHD_LineEnd(e->end);
	if (elem + 1 < shd.numElems && shd.elems[elem + 1].start < lineEnd)
	{
		buf[i++] = '\n';
	}
	buf[i] = 0;
	return SHD_Replace(e->start, e->end, buf, undoKey);
}

/* --------------------------------------------------------------------- */
/* values                                                                */
/* --------------------------------------------------------------------- */

int SHD_Floats(const char* value, float* out, int max)
{
	int n = 0;

	while (n < max)
	{
		while (*value == ' ')
		{
			value++;
		}
		if ((*value < '0' || *value > '9') && *value != '-' && *value != '.')
		{
			break;
		}
		out[n++] = atof(value);
		while (*value && *value != ' ')
		{
			value++;
		}
	}
	return n;
}

void SHD_Num(float v, char* out, int size)
{
	int   i;
	int   n;
	char* dot;

	/* what is nothing after three digits is nothing */
	n = (int)(v * 1000.0f + (v < 0.0f ? -0.5f : 0.5f));
	if (!(n % 1000))
	{
		Com_sprintf(out, size, "%d", n / 1000);
		return;
	}
	i = n < 0 ? -n : n;
	Com_sprintf(out, size, "%s%d.%d%d%d", n < 0 ? "-" : "", i / 1000, (i / 100) % 10, (i / 10) % 10, i % 10);
	dot = strchr(out, '.');
	i = strlen(out) - 1;
	while (dot && i > dot - out + 1 && out[i] == '0')
	{
		out[i--] = 0;
	}
}

qboolean SHD_SameBytes(const char* a, const char* b, int len)
{
	int i;

	for (i = 0; i < len; i++)
	{
		if (a[i] != b[i])
		{
			return qfalse;
		}
	}
	return qtrue;
}

qboolean SHD_StringOk(const char* s)
{
	if (!s[0])
	{
		return qfalse;
	}
	for (; *s; s++)
	{
		if (*s == ';' || *s == '#' || *s == '{' || *s == '}' || *s < ' ')
		{
			return qfalse;
		}
	}
	return qtrue;
}
