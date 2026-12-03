/*
===========================================================================
beinfo_colors.h - beinfo.cfg color keys and their built-in defaults (cgame + ui)

cgame paints bright weapons / items with these defaults until beinfo.cfg
sets brightcolor_<classname>; the menu shows them and writes the keys.
flashcolor_weapon_* have no default: the stock flash is drawn.
===========================================================================
*/

#ifndef BEINFO_COLORS_H
#define BEINFO_COLORS_H

/* icons/dye/colors.cfg - default powerup / classic flag tints (0.0-1.0) */
#define CG_DEFAULT_QUAD_DAMAGE_R    0.0f
#define CG_DEFAULT_QUAD_DAMAGE_G    (227.0f / 255.0f)
#define CG_DEFAULT_QUAD_DAMAGE_B    (241.0f / 255.0f)
#define CG_DEFAULT_BATTLE_SUIT_R    1.0f
#define CG_DEFAULT_BATTLE_SUIT_G    (166.0f / 255.0f)
#define CG_DEFAULT_BATTLE_SUIT_B    (1.0f / 255.0f)
#define CG_DEFAULT_FLAG_RED_R       1.0f
#define CG_DEFAULT_FLAG_RED_G       0.0f
#define CG_DEFAULT_FLAG_RED_B       0.0f
#define CG_DEFAULT_FLAG_BLUE_R      0.0f
#define CG_DEFAULT_FLAG_BLUE_G      (34.0f / 255.0f)
#define CG_DEFAULT_FLAG_BLUE_B      1.0f

#define BEINFO_KEY_BRIGHT_PREFIX    "brightcolor_"
#define BEINFO_KEY_FLASH_PREFIX     "flashcolor_"

typedef enum
{
	BEINFO_CLR_WEAPON,   /* brightcolor_weapon_*: cg_drawBrightWeapons */
	BEINFO_CLR_ITEM,     /* brightcolor_<item>: cg_drawBrightItems */
	BEINFO_CLR_FLASH     /* flashcolor_weapon_*: muzzle flash */
} beinfoColorGroup_t;

typedef struct
{
	const char* key;     /* full beinfo key, "brightcolor_weapon_railgun" */
	const char* label;   /* menu label */
	int         group;   /* beinfoColorGroup_t */
	int         weapon;  /* weapon_t of weapon rows (WP_* order), 0 for items */
	float       r;       /* default color; r < 0 - none (stock look) */
	float       g;
	float       b;
} beinfoColorKey_t;

extern const beinfoColorKey_t beinfo_colorKeys[];
extern const int              beinfo_colorKeyCount;

/* the brightcolor_ row of an item / weapon classname, NULL if none */
const beinfoColorKey_t* BeinfoColors_FindBright(const char* classname);
/* the row of a full key, NULL if none */
const beinfoColorKey_t* BeinfoColors_FindKey(const char* key);

#endif /* BEINFO_COLORS_H */
