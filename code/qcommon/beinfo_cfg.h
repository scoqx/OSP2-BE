/*
===========================================================================
beinfo_cfg.h — optional beconfigs/beinfo.cfg (AddVar overrides, ui + cgame blocks)
===========================================================================
*/

#ifndef BEINFO_CFG_H
#define BEINFO_CFG_H

typedef void (*beinfoBrightColorFn_t)(const char* classname, float r, float g, float b, float a);

void BeinfoCfg_Load(void);

const char* BeinfoCfg_GetStatusServerPrimary(void);
const char* BeinfoCfg_GetStatusServerAlternate(void);

/* Per-font TTF tune from ttfFonts { }. qtrue if name has an entry (scale/offset filled). */
qboolean BeinfoCfg_GetTtfFontTune(const char* name, float* scale, float* offset);

/* Per-font TTF shadow from ttfFonts { }. qtrue only if shadowOffset was set for name. */
qboolean BeinfoCfg_GetTtfFontShadow(const char* name, float* offX, float* offY);

#if defined(Q3UI) || defined(UI)
/* brightcolor_* / flashcolor_* of beinfo_colorKeys (beinfo_colors.h) as the file has them;
   out[3] < 0 when the file gives no alpha. qfalse - not in the file (built-in default). */
qboolean BeinfoCfg_GetColor(const char* key, vec4_t out);
/* set key to rgb (keeps an alpha the file has), rgb NULL removes it. Shown at once; the file is
   written a moment later (BeinfoCfg_Frame): #RRGGBB into the cgame block, the file made if needed,
   then a running cgame reads it again (be_reloadBeinfo). */
qboolean BeinfoCfg_SetColor(const char* key, const float* rgb);
void     BeinfoCfg_Frame(void);   /* every ui frame */
void     BeinfoCfg_Flush(void);   /* now, on ui shutdown */
/* interface_killcam_font: a font name, "" / NULL removes the key (the default font) */
qboolean BeinfoCfg_SetKillcamFont(const char* font);
/* "RRGGBB", or "RRGGBBAA" when a >= 0 */
void     BeinfoCfg_ColorToHex(const float* rgb, float a, char out[9]);
#endif

#if defined(CGAME)
void BeinfoCfg_SetBrightColorHandler(beinfoBrightColorFn_t fn);
void BeinfoCfg_SetFlashColorHandler(beinfoBrightColorFn_t fn);
#endif

/* cgame { interface_killcam_font }: font name or index as written, "" if not set */
const char* BeinfoCfg_GetKillcamFont(void);

#endif /* BEINFO_CFG_H */
