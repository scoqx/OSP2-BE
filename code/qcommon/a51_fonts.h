/*
===========================================================================
a51_fonts.h - pre-baked "a51font" atlas fonts (cgame + ui)

An a51font .cfg describes one packed atlas page with several LODs of
proportional glyphs (per-glyph offsets and 26.6 advances) plus an optional
"symbols" file that supplies codes the font itself does not have.
Loaded LODs are exposed as fontAtlasInfo_t, so they draw through the same
path as the engine TTF atlases.
===========================================================================
*/

#ifndef A51_FONTS_H
#define A51_FONTS_H

#define A51_FONTS_MAX       12
#define A51_FONTS_LODS      4

typedef qhandle_t (*A51Fonts_RegisterShaderFn)(const char* name);
typedef int (*A51Fonts_FSOpenFn)(const char* qpath, fileHandle_t* f, fsMode_t mode);
typedef int (*A51Fonts_FSReadFn)(void* buffer, int len, fileHandle_t f);
typedef void (*A51Fonts_FSCloseFn)(fileHandle_t f);
typedef void (*A51Fonts_PrintFn)(const char* msg);

typedef struct
{
	A51Fonts_RegisterShaderFn registerShader;
	A51Fonts_FSOpenFn         fsOpen;
	A51Fonts_FSReadFn         fsRead;
	A51Fonts_FSCloseFn        fsClose;
	A51Fonts_PrintFn          print;
} A51Fonts_Hooks;

void A51Fonts_SetHooks(const A51Fonts_Hooks* hooks);

/* Drop all loaded fonts (call before a full font reload). */
void A51Fonts_Reset(void);

/* Load cfgPath as an a51font for registry slot fontIndex. qfalse if the file is not an a51font or fails. */
qboolean A51Fonts_Load(int fontIndex, const char* cfgPath);

qboolean A51Fonts_Has(int fontIndex);
qboolean A51Fonts_Any(void);

/* Best LOD for charHeight, or NULL if fontIndex is not an a51font. */
const fontAtlasInfo_t* A51Fonts_Info(int fontIndex, float charHeight);

/*
LOD that draws charHeight closest to 1:1: a small stretch up beats halving a
bigger LOD (that one comes out thin and soft). NULL if not an a51font.
*/
const fontAtlasInfo_t* A51Fonts_InfoNearest(int fontIndex, float charHeight);

/* Per-glyph left offsets (same units as glyph sizes) for info from A51Fonts_Info, NULL for any other atlas. */
const short* A51Fonts_XOffsets(const fontAtlasInfo_t* info);

#endif
