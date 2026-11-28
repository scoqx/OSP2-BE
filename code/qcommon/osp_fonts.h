/*
===========================================================================
osp_fonts.h — built-in HUD/UI font registry (cgame + ui)
===========================================================================
*/

#ifndef OSP_FONTS_H
#define OSP_FONTS_H

typedef struct
{
	const char* name;
	const char* cfgPath;
} ospBuiltinFont_t;

#define OSP_BUILTIN_FONT_COUNT 25

extern const ospBuiltinFont_t ospBuiltinFonts[OSP_BUILTIN_FONT_COUNT];

/*
Font index layout, stable across releases:
  0 .. OSP_FONT_LEGACY_MAX-1    bitmap builtins, then fonts.cfg, then engine TTF
                                (same numbering as before a51 fonts existed)
  OSP_A51_FONT_BASE ..          ospA51Fonts in table order; a new legacy font
                                never shifts them, new a51 fonts go at the end
*/
#define OSP_FONT_LEGACY_MAX    48
#define OSP_A51_FONT_BASE      OSP_FONT_LEGACY_MAX
#define OSP_A51_FONT_COUNT     9
#define OSP_FONT_SLOTS_MAX     (OSP_A51_FONT_BASE + 16)

extern const ospBuiltinFont_t ospA51Fonts[OSP_A51_FONT_COUNT];

#endif /* OSP_FONTS_H */
