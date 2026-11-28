/*
===========================================================================
beui_shud.h - SuperHUD editor: config document and descriptions

beui_shud_meta.c  what elements and properties there are
beui_shud_doc.c   the config as text, with an index of it

Both know nothing of the menu (the tests build them alone).
===========================================================================
*/

#ifndef BEUI_SHUD_H
#define BEUI_SHUD_H

/* --------------------------------------------------------------------- */
/* properties (commands of superhud_configparser.c)                      */
/* --------------------------------------------------------------------- */

typedef enum
{
	SHP_RECT,
	SHP_ALIGNH,
	SHP_ALIGNV,
	SHP_FONT,
	SHP_FONTSIZE,
	SHP_TEXTALIGN,
	SHP_TEXTSTYLE,
	SHP_TEXTOFFSET,
	SHP_MONOSPACE,
	SHP_MAXCHARS,
	SHP_TEXT,
	SHP_COLOR,
	SHP_COLOR2,
	SHP_SHADOWCOLOR,
	SHP_HLCOLOR,
	SHP_HLSIZE,
	SHP_FILL,
	SHP_BGCOLOR,
	SHP_BGCOLOR2,
	SHP_BORDER,
	SHP_BORDERCOLOR,
	SHP_BORDERCOLOR2,
	SHP_MARGINS,
	SHP_IMAGE,
	SHP_IMAGE2,
	SHP_IMAGEALIGNH,
	SHP_IMAGEALIGNV,
	SHP_IMAGETC,
	SHP_DIRECTION,
	SHP_DOUBLEBAR,
	SHP_STYLE,
	SHP_WEAPONMAX,
	SHP_ITTEAM,
	SHP_TIME,
	SHP_FADE,
	SHP_FADEDELAY,
	SHP_MODEL,
	SHP_ANGLES,
	SHP_OFFSET,
	SHP_VISFLAGS,
	SHP_COUNT
} shudPropId_t;

/* how the value is written; it decides where the value ends */
typedef enum
{
	SHV_FLAG,      /* the name alone */
	SHV_NUMBERS,   /* min..max numbers */
	SHV_COLOR,     /* four numbers or T / E / I */
	SHV_LETTER,    /* one of letters */
	SHV_STRING,    /* up to ; # } or the end of the line */
	SHV_VISFLAGS   /* words up to ; or } */
} shudValue_t;

typedef struct
{
	const char* name;       /* as written to the config */
	shudValue_t value;
	int         min;        /* numbers */
	int         max;
	const char* letters;    /* SHV_LETTER */
} shudProp_t;

extern const shudProp_t shm_props[SHP_COUNT];

/* --------------------------------------------------------------------- */
/* elements                                                              */
/* --------------------------------------------------------------------- */

typedef enum
{
	SHG_STATUS,
	SHG_MATCH,
	SHG_MESSAGES,
	SHG_TEAM,
	SHG_WEAPONS,
	SHG_PLAYER,
	SHG_SPECTATOR,
	SHG_DECOR,
	SHG_OTHER,
	SHG_COUNT
} shudGroup_t;

typedef enum
{
	SHK_TEXT,
	SHK_ICON,
	SHK_BAR,
	SHK_DECOR,
	SHK_LIST,       /* weapon list, team overlay: icons and text */
	SHK_GRID,
	SHK_DEFAULT,
	SHK_EXEC,
	SHK_NONE        /* known to the parser, draws nothing */
} shudKind_t;

typedef struct
{
	char        name[32];
	shudGroup_t group;
	shudKind_t  kind;
	const char* sample;     /* text the frame is measured by when the rect has no size */
	float       w, h;       /* size when added */
	const char* help;
} shudElemInfo_t;

#define SHM_MAX_ELEMS  256

extern shudElemInfo_t shm_elems[SHM_MAX_ELEMS];
extern int            shm_numElems;
extern const char* const shm_groupNames[SHG_COUNT];

void     SHM_Init(void);
int      SHM_FindElem(const char* name, int len);     /* -1: the parser does not know it */
int      SHM_FindProp(const char* name, int len);
qboolean SHM_MultiAllowed(int elem);                   /* may be in the config more than once */

/* --------------------------------------------------------------------- */
/* document                                                              */
/* --------------------------------------------------------------------- */

#define SHD_TEXT_MAX    40960
#define SHD_MAX_ELEMS   384
#define SHD_MAX_PROPS   3072
#define SHD_UNDO_MAX    24

/* offsets in the text */
typedef struct
{
	int prop;        /* SHP_* */
	int start;       /* of the name */
	int value;       /* of the value; == end: none */
	int end;
} shudDocProp_t;

typedef struct
{
	int      start;       /* of the name, of the first # when disabled */
	int      end;         /* after the } */
	int      nameStart;
	int      nameEnd;
	int      body;        /* after the { */
	int      bodyEnd;     /* the } */
	int      firstProp;
	int      numProps;
	int      info;        /* shm_elems, -1 unknown name */
	qboolean enabled;     /* qfalse: commented out */
	int      def;         /* element index of its !default, -1 none */
	int      loadIndex;   /* as counted by the loader of cgame, -1 not loaded */
} shudDocElem_t;

typedef struct
{
	char          text[SHD_TEXT_MAX];
	int           len;
	shudDocElem_t elems[SHD_MAX_ELEMS];
	int           numElems;
	shudDocProp_t props[SHD_MAX_PROPS];
	int           numProps;
	char          error[128];
	int           errorLine;
} shudDoc_t;

extern shudDoc_t shd;

/* qfalse: shd.error tells why */
qboolean SHD_Load(const char* text, int len);

void     SHD_ElemName(int elem, char* out, int size);
/* the element's own value; qfalse: not set */
qboolean SHD_Own(int elem, int prop, char* out, int size);
/* own or from !default; *inherited tells which */
qboolean SHD_Get(int elem, int prop, char* out, int size, qboolean* inherited);

/* every change is one undo step; a change with the same key as the one before (not 0) joins its step */
qboolean SHD_Set(int elem, int prop, const char* value, int undoKey);
qboolean SHD_Unset(int elem, int prop, int undoKey);
/* returns the index of the new element, -1: no room */
int      SHD_Add(int info, int after, const char* body, int undoKey);
int      SHD_AddText(const char* text, int after, int undoKey);
int      SHD_Duplicate(int elem, int undoKey);
qboolean SHD_Delete(int elem, int undoKey);
qboolean SHD_Enable(int elem, qboolean on, int undoKey);
/* text of the element, without the # of a disabled one */
void     SHD_Copy(int elem, char* out, int size);

qboolean SHD_Undo(void);
qboolean SHD_Redo(void);
int      SHD_UndoCount(void);
int      SHD_RedoCount(void);
/* the next change starts a step of its own */
void     SHD_UndoBreak(void);
void     SHD_MarkSaved(void);
qboolean SHD_Dirty(void);
int      SHD_Revision(void);           /* grows with every change of the text */

/* value helpers */
int      SHD_Floats(const char* value, float* out, int max);
void     SHD_Num(float v, char* out, int size);        /* 12  12.5  0.125, no trailing zeros */
/* the same len bytes (the QVM has no memcmp) */
qboolean SHD_SameBytes(const char* a, const char* b, int len);
/* a string that can be written as a value */
qboolean SHD_StringOk(const char* s);

#endif
