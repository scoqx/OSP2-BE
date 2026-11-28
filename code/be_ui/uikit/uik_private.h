/*
===========================================================================
uik_private.h - internals shared by the UIKit source files
===========================================================================
*/

#ifndef UIK_PRIVATE_H
#define UIK_PRIVATE_H

#include "uikit.h"

/* uik_core.c */
void     UIK_CoreReset(void);
void     UIK_CoreKey(int key, qboolean down);
qboolean UIK_CoreWantsKey(int key, qboolean down);
int      UIK_CoreEvents(const uikEvent_t** events);
qboolean UIK_PressDouble(uikId_t id);

/* uik_textedit.c: single-line editor shared by all text fields */
#define UIK_EDIT_CHANGED  0x1
#define UIK_EDIT_ENTER    0x2
int      UIK_EditText(uikId_t id, char* buf, int size, const uikRect_t* r, const char* placeholder);
/* same, with extra inner padding for icons drawn by the caller */
int      UIK_EditTextPad(uikId_t id, char* buf, int size, const uikRect_t* r, const char* placeholder, float padL, float padR);

/* uik_colorpicker.c */
#define UIK_PALETTE_CODES "0123456789abcdefghijklmnopqrstuvwxyz"
void     UIK_HsvToRgb(float h, float s, float v, vec4_t out);
/* grey colors keep *h */
void     UIK_RgbToHsv(const vec4_t c, float* h, float* s, float* v);
void     UIK_ColorToHex(const vec4_t c, char out[7]);
qboolean UIK_ColorPickerKey(int key, qboolean down);
void     UIK_ColorPickerDraw(void);
void     UIK_ColorPickerReset(void);
qboolean UIK_ConfirmKey(int key, qboolean down);
void     UIK_ConfirmDraw(void);
void     UIK_ConfirmReset(void);

/* uik_widgets.c: dropdown list of switch / font rows */
qboolean UIK_DropdownMouseIn(void);
void     UIK_SetWheelBlocked(qboolean blocked);
qboolean UIK_DropdownKey(int key, qboolean down);
void     UIK_DropdownDraw(void);
void     UIK_DropdownReset(void);

#endif
