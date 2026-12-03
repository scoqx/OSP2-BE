/*
===========================================================================
beinfo_colors.c - beinfo.cfg color keys and their built-in defaults (cgame + ui)
===========================================================================
*/

#include "q_shared.h"
#include "beinfo_colors.h"

#define BW(n, l, w, r, g, b)   { BEINFO_KEY_BRIGHT_PREFIX "weapon_" n, l, BEINFO_CLR_WEAPON, w, r, g, b }
#define BI(n, l, r, g, b)      { BEINFO_KEY_BRIGHT_PREFIX n, l, BEINFO_CLR_ITEM, 0, r, g, b }
#define BF(n, l, w)            { BEINFO_KEY_FLASH_PREFIX "weapon_" n, l, BEINFO_CLR_FLASH, w, -1.0f, -1.0f, -1.0f }

const beinfoColorKey_t beinfo_colorKeys[] =
{
	/* bright weapons, weapon_t order */
	BW("gauntlet",        "Gauntlet",          1, 1.00f, 1.00f, 1.00f),
	BW("machinegun",      "Machinegun",        2, 1.00f, 1.00f, 0.00f),
	BW("shotgun",         "Shotgun",           3, 1.00f, 0.50f, 0.00f),
	BW("grenadelauncher", "Grenade launcher",  4, 0.00f, 1.00f, 0.00f),
	BW("rocketlauncher",  "Rocket launcher",   5, 1.00f, 0.00f, 0.00f),
	BW("lightning",       "Lightning gun",     6, 1.00f, 1.00f, 1.00f),
	BW("railgun",         "Railgun",           7, 0.00f, 1.00f, 1.00f),
	BW("plasmagun",       "Plasma gun",        8, 1.00f, 0.00f, 1.00f),
	BW("bfg",             "BFG",               9, 0.00f, 0.00f, 1.00f),

	/* armor */
	BI("item_armor_shard",     "Armor shard",       0.49f, 0.69f, 0.28f),
	BI("item_armor_combat",    "Yellow armor",      1.00f, 1.00f, 0.00f),
	BI("item_armor_body",      "Red armor",         1.00f, 0.00f, 0.00f),
	BI("item_armor_jacket",    "Green armor",       0.00f, 1.00f, 0.00f),
	/* health */
	BI("item_health_small",    "Health +5",         0.00f, 1.00f, 0.00f),
	BI("item_health",          "Health +25",        1.00f, 1.00f, 0.00f),
	BI("item_health_large",    "Health +50",        1.00f, 0.50f, 0.00f),
	BI("item_health_mega",     "Mega health",       0.15f, 0.60f, 0.95f),
	/* ammo (world weapons: cg_drawBrightWeapons bit 8) */
	BI("ammo_shells",          "Shells",            1.00f, 0.50f, 0.00f),
	BI("ammo_bullets",         "Bullets",           1.00f, 1.00f, 0.00f),
	BI("ammo_grenades",        "Grenades",          0.00f, 1.00f, 0.00f),
	BI("ammo_cells",           "Cells",             1.00f, 0.00f, 1.00f),
	BI("ammo_lightning",       "Lightning ammo",    1.00f, 1.00f, 1.00f),
	BI("ammo_rockets",         "Rockets",           1.00f, 0.00f, 0.00f),
	BI("ammo_slugs",           "Slugs",             0.00f, 1.00f, 1.00f),
	BI("ammo_bfg",             "BFG ammo",          0.00f, 0.00f, 1.00f),
	/* holdables */
	BI("holdable_teleporter",  "Teleporter",        0.00f, 1.00f, 1.00f),
	BI("holdable_medkit",      "Medkit",            1.00f, 0.00f, 0.00f),
	/* powerups */
	BI("item_quad",            "Quad damage",       CG_DEFAULT_QUAD_DAMAGE_R, CG_DEFAULT_QUAD_DAMAGE_G, CG_DEFAULT_QUAD_DAMAGE_B),
	BI("item_enviro",          "Battle suit",       CG_DEFAULT_BATTLE_SUIT_R, CG_DEFAULT_BATTLE_SUIT_G, CG_DEFAULT_BATTLE_SUIT_B),
	BI("item_haste",           "Haste",             1.00f, 1.00f, 0.00f),
	BI("item_invis",           "Invisibility",      0.60f, 0.60f, 1.00f),
	BI("item_regen",           "Regeneration",      1.00f, 0.00f, 0.00f),
	BI("item_flight",          "Flight",            1.00f, 0.20f, 1.00f),
	/* CTF (classic flags only, cg_oldFlags bit 1) */
	BI("team_CTF_redflag",     "Red flag",          CG_DEFAULT_FLAG_RED_R, CG_DEFAULT_FLAG_RED_G, CG_DEFAULT_FLAG_RED_B),
	BI("team_CTF_blueflag",    "Blue flag",         CG_DEFAULT_FLAG_BLUE_R, CG_DEFAULT_FLAG_BLUE_G, CG_DEFAULT_FLAG_BLUE_B),

	/* muzzle flashes (no railgun: it has none) */
	BF("gauntlet",        "Gauntlet flash",         1),
	BF("machinegun",      "Machinegun flash",       2),
	BF("shotgun",         "Shotgun flash",          3),
	BF("grenadelauncher", "Grenade launcher flash", 4),
	BF("rocketlauncher",  "Rocket launcher flash",  5),
	BF("lightning",       "Lightning gun flash",    6),
	BF("plasmagun",       "Plasma gun flash",       8),
	BF("bfg",             "BFG flash",              9),
};

const int beinfo_colorKeyCount = (int)ARRAY_LEN(beinfo_colorKeys);

const beinfoColorKey_t* BeinfoColors_FindKey(const char* key)
{
	int i;

	if (!key || !key[0])
	{
		return NULL;
	}
	for (i = 0; i < beinfo_colorKeyCount; i++)
	{
		if (!Q_stricmp(beinfo_colorKeys[i].key, key))
		{
			return &beinfo_colorKeys[i];
		}
	}
	return NULL;
}

const beinfoColorKey_t* BeinfoColors_FindBright(const char* classname)
{
	const int prefixLen = (int)sizeof(BEINFO_KEY_BRIGHT_PREFIX) - 1;
	int       i;

	if (!classname || !classname[0])
	{
		return NULL;
	}
	for (i = 0; i < beinfo_colorKeyCount; i++)
	{
		if (beinfo_colorKeys[i].group == BEINFO_CLR_FLASH)
		{
			continue;
		}
		if (!Q_stricmp(beinfo_colorKeys[i].key + prefixLen, classname))
		{
			return &beinfo_colorKeys[i];
		}
	}
	return NULL;
}
