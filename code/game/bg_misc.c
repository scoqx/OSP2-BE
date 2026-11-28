/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Foobar; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
//
// bg_misc.c -- both games misc functions, all completely stateless

#ifdef asdf
#endif

#include "../qcommon/q_shared.h"
#include "bg_public.h"
#include "bg_local.h"

/* Defined here so UI QVM (links bg_misc, not bg_slidemove) resolves TouchJumpPad. */
int uf_baseq3;
int uf_osp;
int uf_rampjump;
int pmode_q3msk_lock;
int pmode_q3msk;
int pmode_osdf; /* 1: phy_PmoveSingle predict — baseq3a/metarena shared helpers, not OSP */

#if defined(UI) || defined(Q3UI)
Q_EXPORT int modePickupDistance = 36;    // default VQ3 value
Q_EXPORT int modeMaxAmmoShotgun = 200;
Q_EXPORT int modeMaxAmmoGrenade = 200;
Q_EXPORT int modeMaxAmmoRocket = 200;
Q_EXPORT int modeMaxAmmoRail = 200;
Q_EXPORT int pm_armorPromode = 0;
#else
extern int modePickupDistance;    //20e8
extern int modeMaxAmmoShotgun;    //34a0
extern int modeMaxAmmoGrenade;    //34a8
extern int modeMaxAmmoRocket;     //34b0
extern int modeMaxAmmoRail;       //34c0
extern int pm_armorPromode;    //34e4
#endif

/*QUAKED item_***** ( 0 0 0 ) (-16 -16 -16) (16 16 16) suspended
DO NOT USE THIS CLASS, IT JUST HOLDS GENERAL INFORMATION.
The suspended flag will allow items to hang in the air, otherwise they are dropped to the next surface.

If an item is the target of another entity, it will not spawn in until fired.

An item fires all of its targets when it is picked up.  If the toucher can't carry it, the targets won't be fired.

"notfree" if set to 1, don't spawn in free for all games
"notteam" if set to 1, don't spawn in team games
"notsingle" if set to 1, don't spawn in single player games
"wait"  override the default wait before respawning.  -1 = never respawn automatically, which can be used with targeted spawning.
"random" random number of plus or minus seconds varied from the respawn time
"count" override quantity or duration on most items.
*/

gitem_t bg_itemlist[] =
{
	{
		NULL,
		NULL,
		{
			NULL,
			NULL,
			0, 0
		},
		/* icon */      NULL,
		/* pickup */    NULL,
		0,
		0,
		0,
		/* precache */ "",
		/* sounds */ ""
	},  // leave index 0 alone

	//
	// ARMOR
	//

	/*QUAKED item_armor_shard (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"item_armor_shard",
		"sound/misc/ar1_pkup.wav",
		{
			"models/powerups/armor/shard.md3",
			"models/powerups/armor/shard_sphere.md3",
			0, 0
		},
		/* icon */      "icons/iconr_shard",
		/* pickup */    "Armor Shard",
		5,
		IT_ARMOR,
		0,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED item_armor_combat (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"item_armor_combat",
		"sound/misc/ar2_pkup.wav",
		{
			"models/powerups/armor/armor_yel.md3",
			0, 0, 0
		},
		/* icon */      "icons/iconr_yellow",
		/* pickup */    "Armor",
		50,
		IT_ARMOR,
		0,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED item_armor_body (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"item_armor_body",
		"sound/misc/ar2_pkup.wav",
		{
			"models/powerups/armor/armor_red.md3",
			0, 0, 0
		},
		/* icon */      "icons/iconr_red",
		/* pickup */    "Heavy Armor",
		100,
		IT_ARMOR,
		0,
		/* precache */ "",
		/* sounds */ ""
	},

	//
	// health
	//
	/*QUAKED item_health_small (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"item_health_small",
		"sound/items/s_health.wav",
		{
			"models/powerups/health/small_cross.md3",
			"models/powerups/health/small_sphere.md3",
			0, 0
		},
		/* icon */      "icons/iconh_green",
		/* pickup */    "5 Health",
		5,
		IT_HEALTH,
		0,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED item_health (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"item_health",
		"sound/items/n_health.wav",
		{
			"models/powerups/health/medium_cross.md3",
			"models/powerups/health/medium_sphere.md3",
			0, 0
		},
		/* icon */      "icons/iconh_yellow",
		/* pickup */    "25 Health",
		25,
		IT_HEALTH,
		0,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED item_health_large (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"item_health_large",
		"sound/items/l_health.wav",
		{
			"models/powerups/health/large_cross.md3",
			"models/powerups/health/large_sphere.md3",
			0, 0
		},
		/* icon */      "icons/iconh_red",
		/* pickup */    "50 Health",
		50,
		IT_HEALTH,
		0,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED item_health_mega (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"item_health_mega",
		"sound/items/m_health.wav",
		{
			"models/powerups/health/mega_cross.md3",
			"models/powerups/health/mega_sphere.md3",
			0, 0
		},
		/* icon */      "icons/iconh_mega",
		/* pickup */    "Mega Health",
		100,
		IT_HEALTH,
		0,
		/* precache */ "",
		/* sounds */ ""
	},


	//
	// WEAPONS
	//

	/*QUAKED weapon_gauntlet (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"weapon_gauntlet",
		"sound/misc/w_pkup.wav",
		{
			"models/weapons2/gauntlet/gauntlet.md3",
			0, 0, 0
		},
		/* icon */      "icons/iconw_gauntlet",
		/* pickup */    "Gauntlet",
		0,
		IT_WEAPON,
		WP_GAUNTLET,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED weapon_shotgun (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"weapon_shotgun",
		"sound/misc/w_pkup.wav",
		{
			"models/weapons2/shotgun/shotgun.md3",
			0, 0, 0
		},
		/* icon */      "icons/iconw_shotgun",
		/* pickup */    "Shotgun",
		10,
		IT_WEAPON,
		WP_SHOTGUN,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED weapon_machinegun (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"weapon_machinegun",
		"sound/misc/w_pkup.wav",
		{
			"models/weapons2/machinegun/machinegun.md3",
			0, 0, 0
		},
		/* icon */      "icons/iconw_machinegun",
		/* pickup */    "Machinegun",
		40,
		IT_WEAPON,
		WP_MACHINEGUN,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED weapon_grenadelauncher (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"weapon_grenadelauncher",
		"sound/misc/w_pkup.wav",
		{
			"models/weapons2/grenadel/grenadel.md3",
			0, 0, 0
		},
		/* icon */      "icons/iconw_grenade",
		/* pickup */    "Grenade Launcher",
		10,
		IT_WEAPON,
		WP_GRENADE_LAUNCHER,
		/* precache */ "",
		/* sounds */ "sound/weapons/grenade/hgrenb1a.wav sound/weapons/grenade/hgrenb2a.wav"
	},

	/*QUAKED weapon_rocketlauncher (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"weapon_rocketlauncher",
		"sound/misc/w_pkup.wav",
		{
			"models/weapons2/rocketl/rocketl.md3",
			0, 0, 0
		},
		/* icon */      "icons/iconw_rocket",
		/* pickup */    "Rocket Launcher",
		10,
		IT_WEAPON,
		WP_ROCKET_LAUNCHER,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED weapon_lightning (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"weapon_lightning",
		"sound/misc/w_pkup.wav",
		{
			"models/weapons2/lightning/lightning.md3",
			0, 0, 0
		},
		/* icon */      "icons/iconw_lightning",
		/* pickup */    "Lightning Gun",
		100,
		IT_WEAPON,
		WP_LIGHTNING,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED weapon_railgun (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"weapon_railgun",
		"sound/misc/w_pkup.wav",
		{
			"models/weapons2/railgun/railgun.md3",
			0, 0, 0
		},
		/* icon */      "icons/iconw_railgun",
		/* pickup */    "Railgun",
		10,
		IT_WEAPON,
		WP_RAILGUN,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED weapon_plasmagun (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"weapon_plasmagun",
		"sound/misc/w_pkup.wav",
		{
			"models/weapons2/plasma/plasma.md3",
			0, 0, 0
		},
		/* icon */      "icons/iconw_plasma",
		/* pickup */    "Plasma Gun",
		50,
		IT_WEAPON,
		WP_PLASMAGUN,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED weapon_bfg (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"weapon_bfg",
		"sound/misc/w_pkup.wav",
		{
			"models/weapons2/bfg/bfg.md3",
			0, 0, 0
		},
		/* icon */      "icons/iconw_bfg",
		/* pickup */    "BFG10K",
		20,
		IT_WEAPON,
		WP_BFG,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED weapon_grapplinghook (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"weapon_grapplinghook",
		"sound/misc/w_pkup.wav",
		{
			"models/weapons2/grapple/grapple.md3",
			0, 0, 0
		},
		/* icon */      "icons/iconw_grapple",
		/* pickup */    "Grappling Hook",
		0,
		IT_WEAPON,
		WP_GRAPPLING_HOOK,
		/* precache */ "",
		/* sounds */ ""
	},

	//
	// AMMO ITEMS
	//

	/*QUAKED ammo_shells (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"ammo_shells",
		"sound/misc/am_pkup.wav",
		{
			"models/powerups/ammo/shotgunam.md3",
			0, 0, 0
		},
		/* icon */      "icons/icona_shotgun",
		/* pickup */    "Shells",
		10,
		IT_AMMO,
		WP_SHOTGUN,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED ammo_bullets (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"ammo_bullets",
		"sound/misc/am_pkup.wav",
		{
			"models/powerups/ammo/machinegunam.md3",
			0, 0, 0
		},
		/* icon */      "icons/icona_machinegun",
		/* pickup */    "Bullets",
		50,
		IT_AMMO,
		WP_MACHINEGUN,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED ammo_grenades (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"ammo_grenades",
		"sound/misc/am_pkup.wav",
		{
			"models/powerups/ammo/grenadeam.md3",
			0, 0, 0
		},
		/* icon */      "icons/icona_grenade",
		/* pickup */    "Grenades",
		5,
		IT_AMMO,
		WP_GRENADE_LAUNCHER,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED ammo_cells (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"ammo_cells",
		"sound/misc/am_pkup.wav",
		{
			"models/powerups/ammo/plasmaam.md3",
			0, 0, 0
		},
		/* icon */      "icons/icona_plasma",
		/* pickup */    "Cells",
		30,
		IT_AMMO,
		WP_PLASMAGUN,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED ammo_lightning (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"ammo_lightning",
		"sound/misc/am_pkup.wav",
		{
			"models/powerups/ammo/lightningam.md3",
			0, 0, 0
		},
		/* icon */      "icons/icona_lightning",
		/* pickup */    "Lightning",
		60,
		IT_AMMO,
		WP_LIGHTNING,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED ammo_rockets (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"ammo_rockets",
		"sound/misc/am_pkup.wav",
		{
			"models/powerups/ammo/rocketam.md3",
			0, 0, 0
		},
		/* icon */      "icons/icona_rocket",
		/* pickup */    "Rockets",
		5,
		IT_AMMO,
		WP_ROCKET_LAUNCHER,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED ammo_slugs (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"ammo_slugs",
		"sound/misc/am_pkup.wav",
		{
			"models/powerups/ammo/railgunam.md3",
			0, 0, 0
		},
		/* icon */      "icons/icona_railgun",
		/* pickup */    "Slugs",
		10,
		IT_AMMO,
		WP_RAILGUN,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED ammo_bfg (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"ammo_bfg",
		"sound/misc/am_pkup.wav",
		{
			"models/powerups/ammo/bfgam.md3",
			0, 0, 0
		},
		/* icon */      "icons/icona_bfg",
		/* pickup */    "Bfg Ammo",
		15,
		IT_AMMO,
		WP_BFG,
		/* precache */ "",
		/* sounds */ ""
	},

	//
	// HOLDABLE ITEMS
	//
	/*QUAKED holdable_teleporter (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"holdable_teleporter",
		"sound/items/holdable.wav",
		{
			"models/powerups/holdable/teleporter.md3",
			0, 0, 0
		},
		/* icon */      "icons/teleporter",
		/* pickup */    "Personal Teleporter",
		60,
		IT_HOLDABLE,
		HI_TELEPORTER,
		/* precache */ "",
		/* sounds */ ""
	},
	/*QUAKED holdable_medkit (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"holdable_medkit",
		"sound/items/holdable.wav",
		{
			"models/powerups/holdable/medkit.md3",
			"models/powerups/holdable/medkit_sphere.md3",
			0, 0
		},
		/* icon */      "icons/medkit",
		/* pickup */    "Medkit",
		60,
		IT_HOLDABLE,
		HI_MEDKIT,
		/* precache */ "",
		/* sounds */ "sound/items/use_medkit.wav"
	},

	//
	// POWERUP ITEMS
	//
	/*QUAKED item_quad (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"item_quad",
		"sound/items/quaddamage.wav",
		{
			"models/powerups/instant/quad.md3",
			"models/powerups/instant/quad_ring.md3",
			0, 0
		},
		/* icon */      "icons/quad",
		/* pickup */    "Quad Damage",
		30,
		IT_POWERUP,
		PW_QUAD,
		/* precache */ "",
		/* sounds */ "sound/items/damage2.wav sound/items/damage3.wav"
	},

	/*QUAKED item_enviro (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"item_enviro",
		"sound/items/protect.wav",
		{
			"models/powerups/instant/enviro.md3",
			"models/powerups/instant/enviro_ring.md3",
			0, 0
		},
		/* icon */      "icons/envirosuit",
		/* pickup */    "Battle Suit",
		30,
		IT_POWERUP,
		PW_BATTLESUIT,
		/* precache */ "",
		/* sounds */ "sound/items/airout.wav sound/items/protect3.wav"
	},

	/*QUAKED item_haste (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"item_haste",
		"sound/items/haste.wav",
		{
			"models/powerups/instant/haste.md3",
			"models/powerups/instant/haste_ring.md3",
			0, 0
		},
		/* icon */      "icons/haste",
		/* pickup */    "Speed",
		30,
		IT_POWERUP,
		PW_HASTE,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED item_invis (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"item_invis",
		"sound/items/invisibility.wav",
		{
			"models/powerups/instant/invis.md3",
			"models/powerups/instant/invis_ring.md3",
			0, 0
		},
		/* icon */      "icons/invis",
		/* pickup */    "Invisibility",
		30,
		IT_POWERUP,
		PW_INVIS,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED item_regen (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"item_regen",
		"sound/items/regeneration.wav",
		{
			"models/powerups/instant/regen.md3",
			"models/powerups/instant/regen_ring.md3",
			0, 0
		},
		/* icon */      "icons/regen",
		/* pickup */    "Regeneration",
		30,
		IT_POWERUP,
		PW_REGEN,
		/* precache */ "",
		/* sounds */ "sound/items/regen.wav"
	},

	/*QUAKED item_flight (.3 .3 1) (-16 -16 -16) (16 16 16) suspended
	*/
	{
		"item_flight",
		"sound/items/flight.wav",
		{
			"models/powerups/instant/flight.md3",
			"models/powerups/instant/flight_ring.md3",
			0, 0
		},
		/* icon */      "icons/flight",
		/* pickup */    "Flight",
		60,
		IT_POWERUP,
		PW_FLIGHT,
		/* precache */ "",
		/* sounds */ "sound/items/flight.wav"
	},

	/*QUAKED team_CTF_redflag (1 0 0) (-16 -16 -16) (16 16 16)
	Only in CTF games
	*/
	{
		"team_CTF_redflag",
		NULL,
		{
			"models/flags/r_flag.md3",
			0, 0, 0
		},
		/* icon */      "icons/iconf_red1",
		/* pickup */    "Red Flag",
		0,
		IT_TEAM,
		PW_REDFLAG,
		/* precache */ "",
		/* sounds */ ""
	},

	/*QUAKED team_CTF_blueflag (0 0 1) (-16 -16 -16) (16 16 16)
	Only in CTF games
	*/
	{
		"team_CTF_blueflag",
		NULL,
		{
			"models/flags/b_flag.md3",
			0, 0, 0
		},
		/* icon */      "icons/iconf_blu1",
		/* pickup */    "Blue Flag",
		0,
		IT_TEAM,
		PW_BLUEFLAG,
		/* precache */ "",
		/* sounds */ ""
	},
	{
		"item_armor_jacket",
		"sound/misc/ar2_pkup.wav",
		{
			"models/powerups/armor/armor_gre.md3",
			0, 0, 0
		},
		/* icon */      "icons/iconr_green",
		/* pickup */    "Green Armor",
		25,
		IT_ARMOR,
		0,
		/* precache */ "",
		/* sounds */ ""
	},
	// end of list marker
	{NULL}
};

int     bg_numItems = sizeof(bg_itemlist) / sizeof(bg_itemlist[0]) - 1;

const bg_customItemVisuals_t bg_customItemVisuals[] =
{
	{
		"item_quad",
		{
			"models/powerups/instant/quadDye.md3",
			"models/powerups/instant/quad_ringDye.md3",
			NULL,
			NULL
		},
		"icons/dye/quad"
	},
	{
		"item_enviro",
		{
			"models/powerups/instant/enviroDye.md3",
			"models/powerups/instant/enviro_ringDye.md3",
			NULL,
			NULL
		},
		"icons/dye/envirosuit"
	},
	{
		"team_CTF_redflag",
		{
			"models/flags/flagDye.md3",
			NULL,
			NULL,
			NULL
		},
		"icons/dye/iconf_dye1"
	},
	{
		"team_CTF_blueflag",
		{
			"models/flags/flagDye.md3",
			NULL,
			NULL,
			NULL
		},
		"icons/dye/iconf_dye1"
	},
	{ NULL }
};

const bg_customItemVisuals_t* BG_CustomItemVisualsFind(const char* classname)
{
	int i;

	if (!classname)
	{
		return NULL;
	}
	for (i = 0; bg_customItemVisuals[i].classname; i++)
	{
		if (!Q_stricmp(classname, bg_customItemVisuals[i].classname))
		{
			return &bg_customItemVisuals[i];
		}
	}
	return NULL;
}

/*
==============
BG_FindItemForPowerup
==============
*/
gitem_t* BG_FindItemForPowerup(powerup_t pw)
{
	static gitem_t* found[PW_NUM_POWERUPS];
	int     i;

	if (pw >= 0 && pw < PW_NUM_POWERUPS && found[pw])
	{
		return found[pw];
	}

	for (i = 0 ; i < bg_numItems ; i++)
	{
		if ((bg_itemlist[i].giType == IT_POWERUP ||
		        bg_itemlist[i].giType == IT_TEAM ||
		        bg_itemlist[i].giType == IT_PERSISTANT_POWERUP) &&
		        bg_itemlist[i].giTag == pw)
		{
			if (pw >= 0 && pw < PW_NUM_POWERUPS)
			{
				found[pw] = &bg_itemlist[i];
			}
			return &bg_itemlist[i];
		}
	}

	return NULL;
}


/*
==============
BG_FindItemForHoldable
==============
*/
gitem_t* BG_FindItemForHoldable(holdable_t pw)
{
	int     i;

	for (i = 0 ; i < bg_numItems ; i++)
	{
		if (bg_itemlist[i].giType == IT_HOLDABLE && bg_itemlist[i].giTag == pw)
		{
			return &bg_itemlist[i];
		}
	}

	Com_Error(ERR_DROP, "HoldableItem not found");

	return NULL;
}


/*
===============
BG_FindItemForWeapon

===============
*/
gitem_t* BG_FindItemForWeapon(weapon_t weapon)
{
	gitem_t* it;

	for (it = bg_itemlist + 1 ; it->classname ; it++)
	{
		if (it->giType == IT_WEAPON && it->giTag == weapon)
		{
			return it;
		}
	}

	Com_Error(ERR_DROP, "Couldn't find item for weapon %i", weapon);
	return NULL;
}

/*
===============
BG_FindItem

===============
*/
gitem_t* BG_FindItem(const char* pickupName)
{
	gitem_t* it;

	for (it = bg_itemlist + 1 ; it->classname ; it++)
	{
		if (!Q_stricmp(it->pickup_name, pickupName))
			return it;
	}

	return NULL;
}

/*
============
BG_PlayerTouchesItem

Items can be picked up without actually touching their physical bounds to make
grabbing them easier
============
*/
qboolean    BG_PlayerTouchesItem(playerState_t* ps, entityState_t* item, int atTime)
{
	vec3_t      origin;

	BG_EvaluateTrajectory(&item->pos, atTime, origin);

	// we are ignoring ducked differences here
	if (ps->origin[0] - origin[0] > 44
	        || ps->origin[0] - origin[0] < -50
	        || ps->origin[1] - origin[1] > 36
	        || ps->origin[1] - origin[1] < -36
	        || ps->origin[2] - origin[2] > modePickupDistance
	        || ps->origin[2] - origin[2] < -36)
	{
		return qfalse;
	}

	return qtrue;
}

static qboolean BG_CanArmorBeGrabbed(gitem_t* item, const playerState_t* ps)
{
	int armorMax;
	armorType_t armorTypeItem;
	armorType_t armorTypePlayer = ps->stats[STAT_ARMOR_TYPE];
	static float armorKoeff[3] = { 0.5f, 0.66f, 0.75f };

	if (pm_armorPromode == 0)
	{
		if (ps->stats[STAT_ARMOR] < ps->stats[STAT_MAX_HEALTH])
		{
			return qtrue;
		}
		else
		{
			return qfalse;
		}
	}

	switch (item->quantity)
	{
		case 5:
			armorTypeItem = armorTypePlayer;
			break;
		case 25:
			armorTypeItem = ARMOR_GREEN;
			break;
		case 50:
			armorTypeItem = ARMOR_YELLOW;
			break;
		case 100:
			armorTypeItem = ARMOR_RED;
			break;
		default:
			// unknown armor type
			return qfalse;
			break;
	}

	switch (armorTypeItem)
	{
		case ARMOR_GREEN:
			armorMax = 100;
			break;
		case ARMOR_YELLOW:
			armorMax = 150;
			break;
		case ARMOR_RED:
			armorMax = 200;
			break;
		default:
			// unknown armor type
			return qfalse;
			break;
	}


	if (armorTypeItem == armorTypePlayer)
	{
		return (ps->stats[STAT_ARMOR] < armorMax);
	}

	return (ps->stats[STAT_ARMOR] <= (int)((armorKoeff[armorTypeItem] / armorKoeff[armorTypePlayer]) * (float)armorMax));
}

static qboolean BG_CanAmmoBeGrabbed(weapon_t ammoType, const playerState_t* ps)
{
	int ammoMax;

	switch (ammoType)
	{
		case WP_SHOTGUN:
			ammoMax = modeMaxAmmoShotgun;
			break;
		case WP_GRENADE_LAUNCHER:
			ammoMax = modeMaxAmmoGrenade;
			break;
		case WP_ROCKET_LAUNCHER:
			ammoMax = modeMaxAmmoRocket;
			break;
		case WP_RAILGUN:
			ammoMax = modeMaxAmmoRail;
			break;
		default:
			ammoMax = 200;
			break;
	}

	return ps->ammo[ammoType] < ammoMax;
}


/*
================
BG_CanItemBeGrabbed

Returns false if the item should not be picked up.
This needs to be the same for client side prediction and server use.
================
*/
qboolean BG_CanItemBeGrabbed(int gametype, const entityState_t* ent, const playerState_t* ps, qboolean disableArmorCheck)
{
	gitem_t* item;

	if (ent->modelindex < 1 || ent->modelindex >= bg_numItems)
	{
		Com_Error(ERR_DROP, "BG_CanItemBeGrabbed: index out of range");
	}

	item = &bg_itemlist[ent->modelindex];

	switch (item->giType)
	{
		case IT_WEAPON:
			return qtrue;   // weapons are always picked up

		case IT_AMMO:
			return BG_CanAmmoBeGrabbed(item->giTag, ps);

		case IT_ARMOR:
			/* Kill-confirm tokens: always grabable by living team players. */
			if (ent->otherEntityNum == KILLCONFIRM_MARKER)
			{
				if (ps->stats[STAT_HEALTH] <= 0)
				{
					return qfalse;
				}
				if (ps->persistant[PERS_TEAM] != TEAM_RED
				        && ps->persistant[PERS_TEAM] != TEAM_BLUE)
				{
					return qfalse;
				}
				return qtrue;
			}
			if (!disableArmorCheck)
			{
				if (pm_armorPromode)
				{
					return BG_CanArmorBeGrabbed(item, ps);
				}
				if (ps->stats[STAT_ARMOR] >= ps->stats[STAT_MAX_HEALTH] * 2)
				{
					return qfalse;
				}
			}
			return qtrue;

		case IT_HEALTH:
			// small and mega healths will go over the max, otherwise
			// don't pick up if already at max
			if (item->quantity == 5 || item->quantity == 100)
			{
				if (ps->stats[STAT_HEALTH] >= ps->stats[STAT_MAX_HEALTH] * 2)
				{
					return qfalse;
				}
				return qtrue;
			}

			if (ps->stats[STAT_HEALTH] >= ps->stats[STAT_MAX_HEALTH])
			{
				return qfalse;
			}
			return qtrue;

		case IT_POWERUP:
			return qtrue;   // powerups are always picked up

		case IT_TEAM: // team items, such as flags
			if (gametype == GT_CTF)
			{
				// ent->modelindex2 is non-zero on items if they are dropped
				// we need to know this because we can pick up our dropped flag (and return it)
				// but we can't pick up our flag at base
				if (ps->persistant[PERS_TEAM] == TEAM_RED)
				{
					if (item->giTag == PW_BLUEFLAG ||
					        (item->giTag == PW_REDFLAG && ent->modelindex2) ||
					        (item->giTag == PW_REDFLAG && ps->powerups[PW_BLUEFLAG]))
						return qtrue;
				}
				else if (ps->persistant[PERS_TEAM] == TEAM_BLUE)
				{
					if (item->giTag == PW_REDFLAG ||
					        (item->giTag == PW_BLUEFLAG && ent->modelindex2) ||
					        (item->giTag == PW_BLUEFLAG && ps->powerups[PW_REDFLAG]))
						return qtrue;
				}
			}

			return qfalse;

		case IT_HOLDABLE:
			// can only hold one item at a time
			if (ps->stats[STAT_HOLDABLE_ITEM])
			{
				return qfalse;
			}
			return qtrue;

		case IT_BAD:
			Com_Error(ERR_DROP, "BG_CanItemBeGrabbed: IT_BAD");
		default:
#ifndef Q3_VM
#ifndef NDEBUG // bk0001204
			Com_Printf("BG_CanItemBeGrabbed: unknown enum %d\n", item->giType);
#endif
#endif
			break;
	}

	return qfalse;
}

//======================================================================

/*
================
BG_EvaluateTrajectory

================
*/
void BG_EvaluateTrajectory(const trajectory_t* tr, int atTime, vec3_t result)
{
	float       deltaTime;
	float       phase;

	switch (tr->trType)
	{
		case TR_STATIONARY:
		case TR_INTERPOLATE:
			VectorCopy(tr->trBase, result);
			break;
		case TR_LINEAR:
			deltaTime = (atTime - tr->trTime) * 0.001;   // milliseconds to seconds
			VectorMA(tr->trBase, deltaTime, tr->trDelta, result);
			break;
		case TR_SINE:
			deltaTime = (atTime - tr->trTime) / (float) tr->trDuration;
			phase = sin(deltaTime * M_PI * 2);
			VectorMA(tr->trBase, phase, tr->trDelta, result);
			break;
		case TR_LINEAR_STOP:
			if (atTime > tr->trTime + tr->trDuration)
			{
				atTime = tr->trTime + tr->trDuration;
			}
			deltaTime = (atTime - tr->trTime) * 0.001;   // milliseconds to seconds
			if (deltaTime < 0)
			{
				deltaTime = 0;
			}
			VectorMA(tr->trBase, deltaTime, tr->trDelta, result);
			break;
		case TR_GRAVITY:
			deltaTime = (atTime - tr->trTime) * 0.001;   // milliseconds to seconds
			VectorMA(tr->trBase, deltaTime, tr->trDelta, result);
			result[2] -= 0.5 * DEFAULT_GRAVITY * deltaTime * deltaTime;     // FIXME: local gravity...
			break;
		default:
			Com_Error(ERR_DROP, "BG_EvaluateTrajectory: unknown trType: %i", tr->trTime);
			break;
	}
}

/*
================
BG_EvaluateTrajectoryDelta

For determining velocity at a given time
================
*/
void BG_EvaluateTrajectoryDelta(const trajectory_t* tr, int atTime, vec3_t result)
{
	float   deltaTime;
	float   phase;

	switch (tr->trType)
	{
		case TR_STATIONARY:
		case TR_INTERPOLATE:
			VectorClear(result);
			break;
		case TR_LINEAR:
			VectorCopy(tr->trDelta, result);
			break;
		case TR_SINE:
			deltaTime = (atTime - tr->trTime) / (float) tr->trDuration;
			phase = cos(deltaTime * M_PI * 2);   // derivative of sin = cos
			phase *= 0.5;
			VectorScale(tr->trDelta, phase, result);
			break;
		case TR_LINEAR_STOP:
			if (atTime > tr->trTime + tr->trDuration)
			{
				VectorClear(result);
				return;
			}
			VectorCopy(tr->trDelta, result);
			break;
		case TR_GRAVITY:
			deltaTime = (atTime - tr->trTime) * 0.001;   // milliseconds to seconds
			VectorCopy(tr->trDelta, result);
			result[2] -= DEFAULT_GRAVITY * deltaTime;       // FIXME: local gravity...
			break;
		default:
			Com_Error(ERR_DROP, "BG_EvaluateTrajectoryDelta: unknown trType: %i", tr->trTime);
			break;
	}
}

char* eventnames[] =
{
	"EV_NONE",

	"EV_FOOTSTEP",
	"EV_FOOTSTEP_METAL",
	"EV_FOOTSPLASH",
	"EV_FOOTWADE",
	"EV_SWIM",

	"EV_STEP_4",
	"EV_STEP_8",
	"EV_STEP_12",
	"EV_STEP_16",

	"EV_FALL_SHORT",
	"EV_FALL_MEDIUM",
	"EV_FALL_FAR",

	"EV_JUMP_PAD",          // boing sound at origin", jump sound on player

	"EV_JUMP",
	"EV_WATER_TOUCH",   // foot touches
	"EV_WATER_LEAVE",   // foot leaves
	"EV_WATER_UNDER",   // head touches
	"EV_WATER_CLEAR",   // head leaves

	"EV_ITEM_PICKUP",           // normal item pickups are predictable
	"EV_GLOBAL_ITEM_PICKUP",    // powerup / team sounds are broadcast to everyone

	"EV_NOAMMO",
	"EV_CHANGE_WEAPON",
	"EV_FIRE_WEAPON",

	"EV_USE_ITEM0",
	"EV_USE_ITEM1",
	"EV_USE_ITEM2",
	"EV_USE_ITEM3",
	"EV_USE_ITEM4",
	"EV_USE_ITEM5",
	"EV_USE_ITEM6",
	"EV_USE_ITEM7",
	"EV_USE_ITEM8",
	"EV_USE_ITEM9",
	"EV_USE_ITEM10",
	"EV_USE_ITEM11",
	"EV_USE_ITEM12",
	"EV_USE_ITEM13",
	"EV_USE_ITEM14",
	"EV_USE_ITEM15",

	"EV_ITEM_RESPAWN",
	"EV_ITEM_POP",
	"EV_PLAYER_TELEPORT_IN",
	"EV_PLAYER_TELEPORT_OUT",

	"EV_GRENADE_BOUNCE",        // eventParm will be the soundindex

	"EV_GENERAL_SOUND",
	"EV_GLOBAL_SOUND",      // no attenuation
	"EV_GLOBAL_TEAM_SOUND",

	"EV_BULLET_HIT_FLESH",
	"EV_BULLET_HIT_WALL",

	"EV_MISSILE_HIT",
	"EV_MISSILE_MISS",
	"EV_MISSILE_MISS_METAL",
	"EV_RAILTRAIL",
	"EV_SHOTGUN",
	"EV_BULLET",                // otherEntity is the shooter

	"EV_PAIN",
	"EV_DEATH1",
	"EV_DEATH2",
	"EV_DEATH3",
	"EV_OBITUARY",

	"EV_POWERUP_QUAD",
	"EV_POWERUP_BATTLESUIT",
	"EV_POWERUP_REGEN",

	"EV_GIB_PLAYER",            // gib a previously living player
	"EV_SCOREPLUM",         // score plum

//#ifdef MISSIONPACK
	"EV_PROXIMITY_MINE_STICK",
	"EV_PROXIMITY_MINE_TRIGGER",
	"EV_KAMIKAZE",          // kamikaze explodes
	"EV_OBELISKEXPLODE",        // obelisk explodes
	"EV_INVUL_IMPACT",      // invulnerability sphere impact
	"EV_JUICED",                // invulnerability juiced effect
	"EV_LIGHTNINGBOLT",     // lightning bolt bounced of invulnerability sphere
//#endif

	"EV_DEBUG_LINE",
	"EV_STOPLOOPINGSOUND",
	"EV_TAUNT",
	"EV_DAMAGEPLUM",
};

/*
===============
BG_AddPredictableEventToPlayerstate

Handles the sequence numbers
===============
*/

void    trap_Cvar_VariableStringBuffer(const char* var_name, char* buffer, int bufsize);

void BG_AddPredictableEventToPlayerstate(int newEvent, int eventParm, playerState_t* ps)
{

#ifdef _DEBUG
	{
		char buf[256];
		trap_Cvar_VariableStringBuffer("showevents", buf, sizeof(buf));
		if (atof(buf) != 0)
		{
#ifdef QAGAME
			Com_Printf(" game event svt %5d -> %5d: num = %20s parm %d\n", ps->pmove_framecount/*ps->commandTime*/, ps->eventSequence, eventnames[newEvent], eventParm);
#else
			Com_Printf("Cgame event svt %5d -> %5d: num = %20s parm %d\n", ps->pmove_framecount/*ps->commandTime*/, ps->eventSequence, eventnames[newEvent], eventParm);
#endif
		}
	}
#endif
	ps->events[ps->eventSequence & (MAX_PS_EVENTS - 1)] = newEvent;
	ps->eventParms[ps->eventSequence & (MAX_PS_EVENTS - 1)] = eventParm;
	ps->eventSequence++;
}

/*
========================
BG_TouchJumpPad
========================
*/
void BG_TouchJumpPad(playerState_t* ps, entityState_t* jumppad)
{
	vec3_t  angles;
	float p;
	int effectNum;

	// spectators don't use jump pads
	if (ps->pm_type != PM_NORMAL)
	{
		return;
	}

	// flying characters don't hit bounce pads
	if (ps->powerups[PW_FLIGHT])
	{
		return;
	}

	// if we didn't hit this same jumppad the previous frame
	// then don't play the event sound again if we are in a fat trigger
	if (ps->jumppad_ent != jumppad->number)
	{

		vectoangles(jumppad->origin2, angles);
		p = fabs(AngleNormalize180(angles[PITCH]));
		if (p < 45)
		{
			effectNum = 0;
		}
		else
		{
			effectNum = 1;
		}
		if (!uf_osp)
		{
			BG_AddPredictableEventToPlayerstate(EV_JUMP_PAD, effectNum, ps);
		}
	}
	// remember hitting this jumppad this frame
	ps->jumppad_ent = jumppad->number;
	ps->jumppad_frame = ps->pmove_framecount;
	// give the player the velocity from the jumppad
	VectorCopy(jumppad->origin2, ps->velocity);
}

/*
========================
BG_PlayerStateToEntityState

This is done after each set of usercmd_t on the server,
and after local prediction on the client
========================
*/
void BG_PlayerStateToEntityState(playerState_t* ps, entityState_t* s, qboolean snap)
{
	int     i;

	if (ps->pm_type == PM_INTERMISSION || ps->pm_type == PM_SPECTATOR)
	{
		s->eType = ET_INVISIBLE;
	}
	else if (ps->stats[STAT_HEALTH] <= GIB_HEALTH)
	{
		s->eType = ET_INVISIBLE;
	}
	else
	{
		s->eType = ET_PLAYER;
	}

	s->number = ps->clientNum;

	s->pos.trType = TR_INTERPOLATE;
	VectorCopy(ps->origin, s->pos.trBase);
	if (snap)
	{
		SnapVector(s->pos.trBase);
	}
	// set the trDelta for flag direction
	VectorCopy(ps->velocity, s->pos.trDelta);

	s->apos.trType = TR_INTERPOLATE;
	VectorCopy(ps->viewangles, s->apos.trBase);
	if (snap)
	{
		SnapVector(s->apos.trBase);
	}

	s->angles2[YAW] = ps->movementDir;
	s->legsAnim = ps->legsAnim;
	s->torsoAnim = ps->torsoAnim;
	s->clientNum = ps->clientNum;       // ET_PLAYER looks here instead of at number
	// so corpses can also reference the proper config
	s->eFlags = ps->eFlags;
	if (ps->stats[STAT_HEALTH] <= 0)
	{
		s->eFlags |= EF_DEAD;
	}
	else
	{
		s->eFlags &= ~EF_DEAD;
	}

	if (ps->externalEvent)
	{
		s->event = ps->externalEvent;
		s->eventParm = ps->externalEventParm;
	}
	else if (ps->entityEventSequence < ps->eventSequence)
	{
		int     seq;

		if (ps->entityEventSequence < ps->eventSequence - MAX_PS_EVENTS)
		{
			ps->entityEventSequence = ps->eventSequence - MAX_PS_EVENTS;
		}
		seq = ps->entityEventSequence & (MAX_PS_EVENTS - 1);
		s->event = ps->events[ seq ] | ((ps->entityEventSequence & 3) << 8);
		s->eventParm = ps->eventParms[ seq ];
		ps->entityEventSequence++;
	}

	s->weapon = ps->weapon;
	s->groundEntityNum = ps->groundEntityNum;

	s->powerups = 0;
	for (i = 0 ; i < MAX_POWERUPS ; i++)
	{
		if (ps->powerups[ i ])
		{
			s->powerups |= 1 << i;
		}
	}

	s->loopSound = ps->loopSound;
	s->generic1 = ps->generic1;
}

/*
========================
BG_PlayerStateToEntityStateExtraPolate

This is done after each set of usercmd_t on the server,
and after local prediction on the client
========================
*/
void BG_PlayerStateToEntityStateExtraPolate(playerState_t* ps, entityState_t* s, int time, qboolean snap)
{
	int     i;

	if (ps->pm_type == PM_INTERMISSION || ps->pm_type == PM_SPECTATOR)
	{
		s->eType = ET_INVISIBLE;
	}
	else if (ps->stats[STAT_HEALTH] <= GIB_HEALTH)
	{
		s->eType = ET_INVISIBLE;
	}
	else
	{
		s->eType = ET_PLAYER;
	}

	s->number = ps->clientNum;

	s->pos.trType = TR_LINEAR_STOP;
	VectorCopy(ps->origin, s->pos.trBase);
	if (snap)
	{
		SnapVector(s->pos.trBase);
	}
	// set the trDelta for flag direction and linear prediction
	VectorCopy(ps->velocity, s->pos.trDelta);
	// set the time for linear prediction
	s->pos.trTime = time;
	// set maximum extra polation time
	s->pos.trDuration = 50; // 1000 / sv_fps (default = 20)

	s->apos.trType = TR_INTERPOLATE;
	VectorCopy(ps->viewangles, s->apos.trBase);
	if (snap)
	{
		SnapVector(s->apos.trBase);
	}

	s->angles2[YAW] = ps->movementDir;
	s->legsAnim = ps->legsAnim;
	s->torsoAnim = ps->torsoAnim;
	s->clientNum = ps->clientNum;       // ET_PLAYER looks here instead of at number
	// so corpses can also reference the proper config
	s->eFlags = ps->eFlags;
	if (ps->stats[STAT_HEALTH] <= 0)
	{
		s->eFlags |= EF_DEAD;
	}
	else
	{
		s->eFlags &= ~EF_DEAD;
	}

	if (ps->externalEvent)
	{
		s->event = ps->externalEvent;
		s->eventParm = ps->externalEventParm;
	}
	else if (ps->entityEventSequence < ps->eventSequence)
	{
		int     seq;

		if (ps->entityEventSequence < ps->eventSequence - MAX_PS_EVENTS)
		{
			ps->entityEventSequence = ps->eventSequence - MAX_PS_EVENTS;
		}
		seq = ps->entityEventSequence & (MAX_PS_EVENTS - 1);
		s->event = ps->events[ seq ] | ((ps->entityEventSequence & 3) << 8);
		s->eventParm = ps->eventParms[ seq ];
		ps->entityEventSequence++;
	}

	s->weapon = ps->weapon;
	s->groundEntityNum = ps->groundEntityNum;

	s->powerups = 0;
	for (i = 0 ; i < MAX_POWERUPS ; i++)
	{
		if (ps->powerups[ i ])
		{
			s->powerups |= 1 << i;
		}
	}

	s->loopSound = ps->loopSound;
	s->generic1 = ps->generic1;
}


int BG_PuiTypeFromItem(gitem_t* item)
{
	if (!item)
	{
		return -1;
	}

	if (!Q_stricmp(item->classname, "item_health_mega"))
	{
		return PUI_MH;
	}
	if (!Q_stricmp(item->classname, "item_armor_body"))
	{
		return PUI_RA;
	}
	if (!Q_stricmp(item->classname, "item_armor_combat"))
	{
		return PUI_YA;
	}

	if (item->giType == IT_POWERUP)
	{
		switch (item->giTag)
		{
			case PW_QUAD:
				return PUI_QD;
			case PW_BATTLESUIT:
				return PUI_BS;
			case PW_REGEN:
				return PUI_REG;
			case PW_INVIS:
				return PUI_INV;
			case PW_HASTE:
				return PUI_HST;
			case PW_FLIGHT:
				return PUI_FLG;
			default:
				break;
		}
	}

	return -1;
}


int BG_PuiIdType(int itemId)
{
	return itemId & 0xF;
}


int BG_PuiIdSide(int itemId)
{
	return (itemId >> 8) & 3;
}


int BG_PuiIdSlot(int itemId)
{
	return (itemId >> 4) & 0xF;
}


void BG_PuiUnpackCmd(int cmd, int* picker, int* pickId, int* nextId)
{
	if (picker)
	{
		*picker = (cmd >> 20) & (MAX_CLIENTS - 1);
	}
	if (pickId)
	{
		*pickId = (cmd >> 10) & 0x3FF;
	}
	if (nextId)
	{
		*nextId = cmd & 0x3FF;
	}
}

char BG_ItemCatalogModeChar(int mode)
{
	mode &= 15;
	if (mode < 10)
	{
		return (char)('0' + mode);
	}
	return (char)('a' + (mode - 10));
}

/* Returns mode 0..15, or -1 if c is not a hex nibble. */
int BG_ItemCatalogParseMode(char c)
{
	if (c >= '0' && c <= '9')
	{
		return c - '0';
	}
	if (c >= 'a' && c <= 'f')
	{
		return 10 + (c - 'a');
	}
	if (c >= 'A' && c <= 'F')
	{
		return 10 + (c - 'A');
	}
	return -1;
}

/*
===============
BG_BE_AuthResponse

Lightweight mix of connect challenge + compile-time secret -> BE_AUTH_NUM_BITS bits.
Not crypto; raises the bar vs spoofing osp_client alone.
===============
*/
unsigned BG_BE_AuthResponse(unsigned challenge)
{
	unsigned x;

	x = (challenge ^ BE_AUTH_SECRET) * 0x45d9f3bu;
	x ^= x >> 16;
	x *= 0x119de1f3u;
	x ^= x >> 16;
	return x & ((1u << BE_AUTH_NUM_BITS) - 1u);
}

/*
========================
BG_InsertLightningKnockback

Devotion LG knockback prediction: queue one deferred impulse. When the
queue is full, the impulse with the earliest applyTime is replaced. The
queue is sized for a long lightning stream at high ping; eviction is a
fallback, not the normal path.
========================
*/
void BG_InsertLightningKnockback( lgKnockbackCmd_t *kb, int slots, int applyTime,
		int vx, int vy, int vz, int pmTime, int epoch ) {
	int i;
	int slot;
	int oldestTime;

	slot = -1;
	oldestTime = 0;
	for ( i = 0; i < slots; i++ ) {
		if ( !kb[i].valid ) {
			slot = i;
			break;
		}
		if ( slot < 0 || kb[i].applyTime < oldestTime ) {
			slot = i;
			oldestTime = kb[i].applyTime;
		}
	}
	if ( slot < 0 ) {
		return;
	}
	kb[slot].valid = qtrue;
	kb[slot].applyTime = applyTime;
	kb[slot].vel[0] = vx;
	kb[slot].vel[1] = vy;
	kb[slot].vel[2] = vz;
	kb[slot].pmTime = pmTime;
	kb[slot].epoch = epoch;
}

/*
========================
BG_ApplyLightningKnockback

Add impulses whose applyTime falls in (ps->commandTime, cmdTime].
Does not consume them; the caller drops entries once they are passed.
Call immediately before Pmove so both sides integrate the same velocity
through that command.
========================
*/
void BG_ApplyLightningKnockback( playerState_t *ps, int cmdTime, lgKnockbackCmd_t *kb, int count ) {
	int i;
	int prev;
	vec3_t kvel;

	if ( !ps ) {
		return;
	}
	prev = ps->commandTime;
	for ( i = 0; i < count; i++ ) {
		int t;

		if ( !kb[i].valid ) {
			continue;
		}
		if ( kb[i].applyTime <= prev || kb[i].applyTime > cmdTime ) {
			continue;
		}
		kvel[0] = kb[i].vel[0] * ( 1.0f / LG_KNOCKBACK_VEL_SCALE );
		kvel[1] = kb[i].vel[1] * ( 1.0f / LG_KNOCKBACK_VEL_SCALE );
		kvel[2] = kb[i].vel[2] * ( 1.0f / LG_KNOCKBACK_VEL_SCALE );
		VectorAdd( ps->velocity, kvel, ps->velocity );
		if ( !ps->pm_time ) {
			/* server sends Q3 (50..200) or QL (no floor) time, keep it */
			t = kb[i].pmTime;
			if ( t < 1 ) {
				t = 1;
			}
			if ( t > 200 ) {
				t = 200;
			}
			ps->pm_time = t;
			ps->pm_flags |= PMF_TIME_KNOCKBACK;
		}
	}
}

qboolean BG_LightningKnockbackPending( const lgKnockbackCmd_t *kb, int count, int commandTime ) {
	int i;

	for ( i = 0; i < count; i++ ) {
		if ( kb[i].valid && kb[i].applyTime > commandTime ) {
			return qtrue;
		}
	}
	return qfalse;
}

/*
========================
Self splash knockback prediction (rocket jump)

The shooter's own rocket lives on the shooter's command clock (CS 910 mc 1:
trTime = fire command - prestep). Both sides compute when it hits the static
world and push the shooter right before the Pmove of the command at
applyTime, from the origin at that moment, so the rocket jump is not a
prediction error. Must stay byte-identical in ruthless-server and OSP2-BE.
========================
*/

/* the first command that may carry the push: never the firing one itself */
int BG_SelfSplashApplyTime( int fireTime, int prestep, const vec3_t muzzle,
		const vec3_t impact, int speed ) {
	vec3_t	d;
	int		t;

	if ( speed <= 0 ) {
		return fireTime + 1;
	}
	VectorSubtract( impact, muzzle, d );
	t = fireTime - prestep + (int)( VectorLength( d ) * 1000.0f / (float)speed );
	if ( t <= fireTime ) {
		t = fireTime + 1;
	}
	return t;
}

/* same fireTime replaces (prediction replays the firing command), else a free
 * slot, else the earliest applyTime */
void BG_InsertSelfSplash( selfSplashCmd_t *kb, int slots, int fireTime, int applyTime,
		const vec3_t impact, int damage, int radius ) {
	int i;
	int slot;

	slot = -1;
	for ( i = 0; i < slots; i++ ) {
		if ( kb[i].valid && kb[i].fireTime == fireTime ) {
			slot = i;
			break;
		}
	}
	if ( slot < 0 ) {
		for ( i = 0; i < slots; i++ ) {
			if ( !kb[i].valid ) {
				slot = i;
				break;
			}
			if ( slot < 0 || kb[i].applyTime < kb[slot].applyTime ) {
				slot = i;
			}
		}
	}
	if ( slot < 0 ) {
		return;
	}
	kb[slot].valid = qtrue;
	kb[slot].fireTime = fireTime;
	kb[slot].applyTime = applyTime;
	VectorCopy( impact, kb[slot].impact );
	kb[slot].damage = damage;
	kb[slot].radius = radius;
}

/* g_combat.c CanDamage for a player box (baseq3a corners, or id +/-15 probes) */
static qboolean BG_SelfSplashCanDamage( const vec3_t absmin, const vec3_t absmax,
		const vec3_t origin, int newExplosions, bgTraceFn_t trace ) {
	vec3_t	dest;
	vec3_t	mid;
	vec3_t	size;
	trace_t	tr;
	int		i;

	VectorAdd( absmin, absmax, mid );
	VectorScale( mid, 0.5f, mid );
	trace( &tr, origin, vec3_origin, vec3_origin, mid, ENTITYNUM_NONE, MASK_SOLID );
	if ( tr.fraction == 1.0f ) {
		return qtrue;
	}

	if ( newExplosions ) {
		static const float ofs[4][2] = { { 15, 15 }, { 15, -15 }, { -15, 15 }, { -15, -15 } };

		for ( i = 0; i < 4; i++ ) {
			VectorCopy( mid, dest );
			dest[0] += ofs[i][0];
			dest[1] += ofs[i][1];
			trace( &tr, origin, vec3_origin, vec3_origin, dest, ENTITYNUM_NONE, MASK_SOLID );
			if ( tr.fraction == 1.0f ) {
				return qtrue;
			}
		}
		return qfalse;
	}

	VectorSubtract( absmax, absmin, size );
	for ( i = 0; i < 8; i++ ) {
		/* top quad from absmax, bottom quad from absmin, same walk as CanDamage */
		static const int walk[8][2] = {
			{ 0, 0 }, { -1, 0 }, { -1, -1 }, { 0, -1 },
			{ 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };

		if ( i < 4 ) {
			VectorCopy( absmax, dest );
		} else {
			VectorCopy( absmin, dest );
		}
		dest[0] += walk[i][0] * size[0];
		dest[1] += walk[i][1] * size[1];
		trace( &tr, origin, vec3_origin, vec3_origin, dest, ENTITYNUM_NONE, MASK_SOLID );
		if ( tr.fraction == 1.0f ) {
			return qtrue;
		}
	}
	return qfalse;
}

/*
 * Push from entries whose applyTime falls in (ps->commandTime, cmdTime].
 * Does not consume them. Math of G_RadiusDamage + G_Damage knockback.
 */
void BG_ApplySelfSplash( playerState_t *ps, int cmdTime, const selfSplashCmd_t *kb, int count,
		float knockbackScale, int newExplosions, int throughWalls, bgTraceFn_t trace,
		const bgSelfSplashQL_t *ql ) {
	int		i, j;
	int		prev;
	int		knockback;
	float	dist;
	vec3_t	absmin, absmax;
	vec3_t	v, dir, kvel;

	if ( !ps || !trace || ps->pm_type != PM_NORMAL ) {
		return;
	}
	prev = ps->commandTime;
	for ( i = 0; i < count; i++ ) {
		if ( !kb[i].valid || kb[i].radius < 1 ) {
			continue;
		}
		if ( kb[i].applyTime <= prev || kb[i].applyTime > cmdTime ) {
			continue;
		}

		absmin[0] = ps->origin[0] - 15;
		absmin[1] = ps->origin[1] - 15;
		absmin[2] = ps->origin[2] + MINS_Z;
		absmax[0] = ps->origin[0] + 15;
		absmax[1] = ps->origin[1] + 15;
		absmax[2] = ps->origin[2] + ( ( ps->pm_flags & PMF_DUCKED ) ? 16 : 32 );

		for ( j = 0; j < 3; j++ ) {
			if ( kb[i].impact[j] < absmin[j] ) {
				v[j] = absmin[j] - kb[i].impact[j];
			} else if ( kb[i].impact[j] > absmax[j] ) {
				v[j] = kb[i].impact[j] - absmax[j];
			} else {
				v[j] = 0;
			}
		}
		dist = VectorLength( v );
		if ( dist >= kb[i].radius ) {
			continue;
		}
		if ( !throughWalls
				&& !BG_SelfSplashCanDamage( absmin, absmax, kb[i].impact, newExplosions, trace ) ) {
			continue;
		}

		knockback = (int)( kb[i].damage * ( 1.0f - dist / kb[i].radius ) );
		if ( ql ) {
			/* G_Damage g_knockBackQL 1: (int)(rl_self * points), cap g_max_knockback */
			volatile double qkb = (double)ql->scale * (double)knockback;

			knockback = (int)qkb;
			if ( knockback > ql->maxKnockback ) {
				knockback = ql->maxKnockback;
			}
		} else if ( knockback > 200 ) {
			knockback = 200;
		}
		if ( knockback <= 0 ) {
			continue;
		}

		VectorSubtract( ps->origin, kb[i].impact, dir );
		dir[2] += ql ? ql->z : 24.0f;
		VectorNormalize( dir );
		VectorScale( dir, knockbackScale * (float)knockback / 200.0f, kvel );
		VectorAdd( ps->velocity, kvel, ps->velocity );

		if ( !ps->pm_time ) {
			int t;

			if ( ql ) {
				/* G_KnockbackPmTime QL: max(cripple, min(2*kb, 200)), no floor */
				float f = (float)( knockback * 2 );

				if ( ql->cripple > f ) {
					f = ql->cripple;
				} else if ( f > 200.0f ) {
					f = 200.0f;
				}
				t = (int)f;
				if ( t < 1 ) {
					t = 1;
				}
			} else {
				t = knockback * 2;
				if ( t < 50 ) {
					t = 50;
				}
				if ( t > 200 ) {
					t = 200;
				}
			}
			ps->pm_time = t;
			ps->pm_flags |= PMF_TIME_KNOCKBACK;
		}
	}
}

qboolean BG_SelfSplashPending( const selfSplashCmd_t *kb, int count, int commandTime ) {
	int i;

	for ( i = 0; i < count; i++ ) {
		if ( kb[i].valid && kb[i].applyTime > commandTime ) {
			return qtrue;
		}
	}
	return qfalse;
}

/*
================
BG_PlayerHbShape

mins/maxs: the true (unexpanded) player box. Same math as the server's
G_PlayerHbBuild (ruthless) and qalive CM_TraceCylinderAndHead (QL).
================
*/
void BG_PlayerHbShape( int mode, float wide, float hgh, float scale,
		const vec3_t origin, const vec3_t mins, const vec3_t maxs, bgPlayerHb_t *hb ) {
	hb->cx = origin[0];
	hb->cy = origin[1];
	hb->hasHead = qfalse;
	hb->headR = 0.0f;
	VectorClear( hb->head );

	if ( mode == BG_HB_QL ) {
		float cz, halfW, halfH, r, cylHalf;

		halfW = ( maxs[0] - mins[0] ) * 0.5f;
		halfH = ( maxs[2] - mins[2] ) * 0.5f;
		cz = origin[2] + ( mins[2] + maxs[2] ) * 0.5f;
		if ( halfH < halfW ) {
			r = halfH;
			cylHalf = halfW;
		} else {
			r = halfW;
			cylHalf = halfH;
		}
		if ( r < 1.0f ) {
			r = 1.0f;
		}
		hb->bodyR = r * ( scale > 0.0f ? scale : 1.1f );
		hb->z0 = cz - cylHalf;
		hb->z1 = cz + cylHalf;
		hb->hasHead = qtrue;
		hb->head[0] = origin[0] + ( mins[0] + maxs[0] ) * 0.5f;
		hb->head[1] = origin[1] + ( mins[1] + maxs[1] ) * 0.5f;
		hb->head[2] = cz + halfH;
		hb->headR = r * 0.7f;
		return;
	}

	if ( mode == BG_HB_METARENA ) {
		hb->bodyR = 15.0f * scale;
		if ( hb->bodyR < 1.0f ) {
			hb->bodyR = 1.0f;
		}
		hb->z0 = origin[2] + mins[2];
		hb->z1 = origin[2] + maxs[2];
	} else {
		float bodyH = hgh;
		float standExtent;

		hb->bodyR = wide;
		if ( bodyH < 1.0f ) {
			bodyH = 1.0f;
		}
		if ( hb->bodyR < 1.0f ) {
			hb->bodyR = 1.0f;
		}
		/* crouch: scale the rest height by ducked/stand extent */
		standExtent = 32.0f - mins[2];
		if ( standExtent < 1.0f ) {
			standExtent = 56.0f;
		}
		if ( maxs[2] < 32.0f ) {
			bodyH = bodyH * ( ( maxs[2] - mins[2] ) / standExtent );
			if ( bodyH < 1.0f ) {
				bodyH = 1.0f;
			}
		}
		hb->z0 = origin[2] + mins[2];
		hb->z1 = hb->z0 + bodyH;
	}
	if ( hb->z1 < hb->z0 + 1.0f ) {
		hb->z1 = hb->z0 + 1.0f;
	}
}

/* world bounds of the shape (the server grows the clip box to this) */
void BG_PlayerHbBounds( const bgPlayerHb_t *hb, vec3_t absMins, vec3_t absMaxs ) {
	absMins[0] = hb->cx - hb->bodyR;
	absMins[1] = hb->cy - hb->bodyR;
	absMins[2] = hb->z0;
	absMaxs[0] = hb->cx + hb->bodyR;
	absMaxs[1] = hb->cy + hb->bodyR;
	absMaxs[2] = hb->z1;
	if ( hb->hasHead && hb->head[2] + hb->headR > absMaxs[2] ) {
		absMaxs[2] = hb->head[2] + hb->headR;
	}
}

static void BG_RayPoint( const vec3_t start, const vec3_t end, float t, vec3_t out ) {
	out[0] = start[0] + t * ( end[0] - start[0] );
	out[1] = start[1] + t * ( end[1] - start[1] );
	out[2] = start[2] + t * ( end[2] - start[2] );
}

/*
================
BG_RayHitsVertCylinder

Ray vs finite vertical cylinder (axis world Z through cx,cy), flat caps.
qtrue and the earliest t in [0,1].
================
*/
qboolean BG_RayHitsVertCylinder( const vec3_t start, const vec3_t end,
		float cx, float cy, float z0, float z1, float radius, float *hitT, vec3_t hitPos ) {
	float dx, dy, dz;
	float fx, fy;
	float a, b, c, disc, sqrtDisc, t0, t1, t, z;
	float r2;
	int i;

	dx = end[0] - start[0];
	dy = end[1] - start[1];
	dz = end[2] - start[2];
	fx = start[0] - cx;
	fy = start[1] - cy;
	r2 = radius * radius;

	a = dx * dx + dy * dy;
	b = 2.0f * ( fx * dx + fy * dy );
	c = fx * fx + fy * fy - r2;

	/* start inside the cylinder */
	if ( c <= 0.0f && start[2] >= z0 && start[2] <= z1 ) {
		t = 0.0f;
		goto hit;
	}

	if ( a < 0.00001f ) {
		/* nearly vertical: inside the radius and crossing the slab */
		if ( c > 0.0f ) {
			return qfalse;
		}
		if ( fabs( dz ) < 0.00001f ) {
			if ( start[2] >= z0 && start[2] <= z1 ) {
				t = 0.0f;
				goto hit;
			}
			return qfalse;
		}
		if ( start[2] < z0 && end[2] >= z0 ) {
			t = ( z0 - start[2] ) / dz;
		} else if ( start[2] > z1 && end[2] <= z1 ) {
			t = ( z1 - start[2] ) / dz;
		} else if ( start[2] >= z0 && start[2] <= z1 ) {
			t = 0.0f;
		} else {
			return qfalse;
		}
		if ( t < 0.0f || t > 1.0f ) {
			return qfalse;
		}
		goto hit;
	}

	disc = b * b - 4.0f * a * c;
	if ( disc < 0.0f ) {
		return qfalse;
	}
	sqrtDisc = sqrt( disc );
	t0 = ( -b - sqrtDisc ) / ( 2.0f * a );
	t1 = ( -b + sqrtDisc ) / ( 2.0f * a );

	for ( i = 0; i < 2; i++ ) {
		t = ( i == 0 ) ? t0 : t1;
		if ( t < 0.0f || t > 1.0f ) {
			continue;
		}
		z = start[2] + t * dz;
		if ( z < z0 || z > z1 ) {
			continue;
		}
		goto hit;
	}

	/* caps */
	if ( fabs( dz ) > 0.00001f ) {
		t = ( z0 - start[2] ) / dz;
		if ( t >= 0.0f && t <= 1.0f ) {
			fx = start[0] + t * dx - cx;
			fy = start[1] + t * dy - cy;
			if ( fx * fx + fy * fy <= r2 ) {
				goto hit;
			}
		}
		t = ( z1 - start[2] ) / dz;
		if ( t >= 0.0f && t <= 1.0f ) {
			fx = start[0] + t * dx - cx;
			fy = start[1] + t * dy - cy;
			if ( fx * fx + fy * fy <= r2 ) {
				goto hit;
			}
		}
	}
	return qfalse;

hit:
	if ( hitT ) {
		*hitT = t;
	}
	if ( hitPos ) {
		BG_RayPoint( start, end, t, hitPos );
	}
	return qtrue;
}

/* Ray vs sphere, earliest t in [0,1]. */
qboolean BG_RayHitsSphere( const vec3_t start, const vec3_t end, const vec3_t center, float radius, float *hitT ) {
	vec3_t d, f;
	float a, b, c, disc, t;

	VectorSubtract( end, start, d );
	VectorSubtract( start, center, f );
	c = DotProduct( f, f ) - radius * radius;
	if ( c <= 0.0f ) {
		*hitT = 0.0f;
		return qtrue;
	}
	a = DotProduct( d, d );
	if ( a < 0.00001f ) {
		return qfalse;
	}
	b = 2.0f * DotProduct( f, d );
	disc = b * b - 4.0f * a * c;
	if ( disc < 0.0f ) {
		return qfalse;
	}
	t = ( -b - sqrt( disc ) ) / ( 2.0f * a );
	if ( t < 0.0f || t > 1.0f ) {
		return qfalse;
	}
	*hitT = t;
	return qtrue;
}

qboolean BG_RayHitsPlayerHb( const bgPlayerHb_t *hb, const vec3_t start, const vec3_t end, vec3_t hitPos ) {
	float tBody = 0.0f, tHead = 0.0f, t;
	qboolean hitB, hitH;

	hitB = BG_RayHitsVertCylinder( start, end, hb->cx, hb->cy, hb->z0, hb->z1, hb->bodyR, &tBody, NULL );
	hitH = hb->hasHead ? BG_RayHitsSphere( start, end, hb->head, hb->headR, &tHead ) : qfalse;
	if ( !hitB && !hitH ) {
		return qfalse;
	}
	t = !hitB ? tHead : ( !hitH ? tBody : ( tHead < tBody ? tHead : tBody ) );
	if ( hitPos ) {
		BG_RayPoint( start, end, t, hitPos );
	}
	return qtrue;
}
