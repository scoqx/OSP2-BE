/*
===========================================================================
beui_shud_ui.h - SuperHUD editor: what its two ui files share

beui_shud_edit.c   screen: canvas, list of elements, toolbar, files
beui_shud_props.c  properties of the selected elements
===========================================================================
*/

#ifndef BEUI_SHUD_UI_H
#define BEUI_SHUD_UI_H

#include "../beui_local.h"
#include "../uikit/uik_private.h"
#include "beui_shud.h"

#define SHE_ROW_H       15.0f
#define SHE_LIST_W      156.0f
#define SHE_PROPS_W     212.0f
#define SHE_MARGIN      4.0f
#define SHE_TEXT_SCALE  0.85f    /* text of the panels and the toolbar, UIK_SetTextScale */

/* list and properties: darker than the menu panels, the HUD behind is busy */
extern const vec4_t she_panelBg;   /* beui_shud_edit.c: one copy, q3asm refuses a static in two files */

typedef struct
{
	char     name[MAX_QPATH];            /* config being edited, as in ch_file */
	char     sel[SHD_MAX_ELEMS];         /* 1: selected */
	int      selCount;
	int      primary;                    /* its values are shown; -1 none */
	int      keySeq;                     /* undo keys */
	int      contKey;                    /* key of the drag going on, 0 none */
	char     status[128];
	int      statusTime;
	uikPanel_t props;
} sheState_t;

extern sheState_t she;

/* selection */
void     SHE_ClearSel(void);
void     SHE_Select(int elem, qboolean add);
qboolean SHE_Editable(int elem);          /* has properties */
shudKind_t SHE_Kind(int elem);

/* undo key for a change made now: the same one until the mouse button is let go */
int      SHE_Key(void);
void     SHE_Status(const char* text);

/* sets a property of all selected elements; value NULL: unset */
void     SHE_Apply(int prop, const char* value);
void     SHE_Delete(void);
void     SHE_Duplicate(void);
void     SHE_Align(int how);
void     SHE_Mirror(void);

/* frame of an element in HUD units; qfalse: it has no place */
qboolean SHE_Frame(int elem, uikRect_t* out);

void     SHE_PropsReset(void);
void     SHE_DrawProps(const uikRect_t* r);

/* small button; qtrue on click */
qboolean SHE_Button(const char* label, float* x, float y);

#endif
