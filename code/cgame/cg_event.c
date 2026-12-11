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
// cg_event.c -- handle entity events at snapshot or playerstate transitions

#include "cg_local.h"
#include "superhud/superhud.h"

//==========================================================================

/*
===================
CG_PlaceString

Also called by scoreboard drawing
===================
*/
const char*  CG_PlaceString(int rank)
{
	static char str[64];
	char*    s, * t;

	if (rank & RANK_TIED_FLAG)
	{
		rank &= ~RANK_TIED_FLAG;
		t = "Tied for ";
	}
	else
	{
		t = "";
	}

	if (rank == 1)
	{
		s = S_COLOR_BLUE "1st" S_COLOR_WHITE;       // draw in blue
	}
	else if (rank == 2)
	{
		s = S_COLOR_RED "2nd" S_COLOR_WHITE;        // draw in red
	}
	else if (rank == 3)
	{
		s = S_COLOR_YELLOW "3rd" S_COLOR_WHITE;     // draw in yellow
	}
	else if (rank == 11)
	{
		s = "11th";
	}
	else if (rank == 12)
	{
		s = "12th";
	}
	else if (rank == 13)
	{
		s = "13th";
	}
	else if (rank % 10 == 1)
	{
		s = va("%ist", rank);
	}
	else if (rank % 10 == 2)
	{
		s = va("%ind", rank);
	}
	else if (rank % 10 == 3)
	{
		s = va("%ird", rank);
	}
	else
	{
		s = va("%ith", rank);
	}

	Com_sprintf(str, sizeof(str), "%s%s", t, s);
	return str;
}

/*
=============
CG_OSPObituaryFragmessage
=============
*/
static void CG_ObituaryFragmessage(const char* msg)
{
	if (cg_shud.integer)
	{
		CG_SHUDEventFrag(msg);
	}
	else
	{
		const char* to_print = msg;
		char buf[256];
		if (cgs.gametype < GT_TEAM)
		{
			to_print = buf;
			Com_sprintf(buf, 256, "%s\n%s place with %i", msg, CG_PlaceString(cg.snap->ps.persistant[PERS_RANK] + 1), cg.snap->ps.persistant[PERS_SCORE]);
		}
		if (cgs.osp.server_mode & OSP_SERVER_MODE_PROMODE)
		{
			CG_CenterPrint(to_print, 120, SMALLCHAR_WIDTH);
		}
		else
		{
			if (cg_enableOSPHUD.integer != 0)
			{
				int w;
				int h;
				CG_OSPGetClientFontSize(&cf_Fragmsg, &w, &h);
				CG_CenterPrint(to_print, 120, (w + h) / 2);
			}
			else
			{
				CG_CenterPrint(to_print, 120, BIGCHAR_WIDTH);
			}
		}
	}
}
/*
=============
CG_OSPObituaryFreeze
=============
*/
void CG_OSPObituaryFreeze(entityState_t* es, char* targetName)
{
	char actorName[MAX_CLIENTNAME];
	int actorId;
	int targetId;
	char actorNameNormalized[64];
	char targetNameNormalized[64];
	const char* actionStr;
	const char* endStr = "";
	const char* cs;

	targetId = es->otherEntityNum;
	actorId = es->otherEntityNum2;

	cs = CG_ConfigString(actorId + CS_PLAYERS);
	if (!cs) return;

	/* Use processed name from clientInfo if available, otherwise fallback to config string */
	if (actorId >= 0 && actorId < MAX_CLIENTS && cgs.clientinfo[actorId].infoValid)
	{
		Q_strncpyz(&actorName[0], cgs.clientinfo[actorId].name, sizeof(actorName));
	}
	else
	{
		Q_strncpyz(&actorName[0], CG_ConfigStringName(cs), sizeof(actorName));
	}
	if (rand() & 1)
	{
		actionStr = "thawed";
		endStr = "like a package of frozen peas";
	}
	else
	{
		actionStr = "evicted";
		switch (cgs.clientinfo[targetId].gender)
		{
			case GENDER_MALE:
				endStr = "from his igloo";
				break;
			case GENDER_FEMALE:
				endStr = "from her igloo";
				break;
			default:
			case GENDER_NEUTER:
				endStr = "from its igloo";
				break;
		}
	}
	CG_SHUDEventObituaries(actorId, targetId, MOD_UNKNOWN, qtrue);

	// Clear HERE_DEAD marks for unfrozen player in freeze tag mode
	if (cgs.osp.gameTypeFreeze)
	{
		CG_ClearClientHereDeadMarks(targetId);
	}

	if (actorId == cg.snap->ps.clientNum)
	{
		CG_ObituaryFragmessage(va("You thawed %s", targetName));
	}
	else if (targetId == cg.snap->ps.clientNum)
	{
		CG_ObituaryFragmessage(va("%s ^7unfroze you", actorName));
	}
	if (actorName[0] && targetName)
	{
		if (cg_conObituaries.integer == 0)
		{
			return;
		}
		CG_OSPNormalizeNameCopy(actorName, actorNameNormalized, 64);
		CG_OSPNormalizeNameCopy(targetName, targetNameNormalized, 64);
		CG_Printf("%s ^6%s ^7%s ^6%s.\n", actorNameNormalized, actionStr, targetNameNormalized, endStr);
	}
}
/*
=============
CG_Obituary
=============
*/
void CG_Obituary(entityState_t* ent)
{
	int         mod;
	int         target, attacker;
	const char*        message;
	char*        message2;
	const char*  targetInfo;
	const char*  attackerInfo;
	char        targetName[MAX_CLIENTNAME];
	char        attackerName[MAX_CLIENTNAME];
	gender_t    gender;
	clientInfo_t*    ci;
	score_t* scores;
	qboolean isUnfreezeEvent = qfalse;

	if (!ent) return;

	target = ent->otherEntityNum;
	attacker = ent->otherEntityNum2;
	mod = ent->eventParm;

	isUnfreezeEvent = (mod == MOD_UNKNOWN) && cgs.osp.gameTypeFreeze;

	if (!isUnfreezeEvent)
	{
		CG_KillcamOnObituary(target, attacker);
		if (cg_autoFollow.integer)
		{
			CG_AutoFollowOnObituary(target, attacker);
		}
	}

	/* the frag sound and effect of the one we look through: in a demo through another player's eyes, his */
	if (attacker == (CG_DEMO_EYES_ACTIVE() ? cg_demoEyesClient : cg.snap->ps.clientNum) &&
	        target != attacker &&
	        !isUnfreezeEvent)
	{
		if (cg_fragSound.integer)
		{
			trap_S_StartLocalSound(CG_GetFragSound(), CHAN_LOCAL_SOUND);
		}
		if (cg_fragEffect.integer && cg_fragEffectTime.integer > 0)
		{
			cg.fragWeaponEffectClientNum = attacker;
			cg.fragWeaponEffectStart = cg.time;
			cg.fragWeaponEffectTime = cg.time + cg_fragEffectTime.integer;
		}
	}

	if (ch_Obituaries.integer == 0) return;

	if (target < 0 || target >= MAX_CLIENTS)
	{
		CG_Error("CG_Obituary: target out of range");
	}
	ci = &cgs.clientinfo[target];

	/* Handle team task marker for local client death */
	CG_HandlePlayerDeathTeamTask(target, isUnfreezeEvent);
#if 0
	if (!cgs.gamename_unfreeze)
	{
		CG_HandlePlayerDeathTeamTask(target, isUnfreezeEvent);
	}
#endif

	if (attacker < 0 || attacker >= MAX_CLIENTS)
	{
		attacker = ENTITYNUM_WORLD;
		attackerInfo = NULL;
	}
	else
	{
		attackerInfo = CG_ConfigString(CS_PLAYERS + attacker);
	}

	targetInfo = CG_ConfigString(CS_PLAYERS + target);
	if (!targetInfo)
	{
		return;
	}

	/* Use processed name from clientInfo if available, otherwise fallback to config string */
	if (target >= 0 && target < MAX_CLIENTS && cgs.clientinfo[target].infoValid)
	{
		Q_strncpyz(targetName, cgs.clientinfo[target].name, sizeof(targetName) - 2);
	}
	else
	{
		Q_strncpyz(targetName, CG_ConfigStringName(targetInfo), sizeof(targetName) - 2);
	}

	strcat(targetName, S_COLOR_WHITE);
	CG_RemoveChatEscapeChar(&targetName[0]);

	message = NULL;
	message2 = "";

	if (isUnfreezeEvent)
	{
		CG_OSPObituaryFreeze(ent, targetName);
		return;
	}

	CG_SHUDEventObituaries(attacker, target, mod, qfalse);
	// check for single client messages
	switch (mod)
	{
		case MOD_SUICIDE:
			message = "suicides";
			break;
		case MOD_FALLING:
			message = "cratered";
			break;
		case MOD_CRUSH:
			message = "was squished";
			break;
		case MOD_WATER:
			message = "sank like a rock";
			break;
		case MOD_SLIME:
			message = "melted";
			break;
		case MOD_LAVA:
			message = "does a back flip into the lava";
			break;
		case MOD_TARGET_LASER:
			message = "saw the light";
			break;
		case MOD_TRIGGER_HURT:
			message = "was in the wrong place";
			break;
		default:
			break;
	}

	if (attacker == target)
	{
		gender = ci->gender;
		switch (mod)
		{
			case MOD_GRENADE_SPLASH:
				if (gender == GENDER_FEMALE)
					message = "tripped on her own grenade";
				else if (gender == GENDER_NEUTER)
					message = "tripped on its own grenade";
				else
					message = "tripped on his own grenade";
				break;
			case MOD_ROCKET_SPLASH:
				if (gender == GENDER_FEMALE)
					message = "blew herself up";
				else if (gender == GENDER_NEUTER)
					message = "blew itself up";
				else
					message = "blew himself up";
				break;
			case MOD_PLASMA_SPLASH:
				if (gender == GENDER_FEMALE)
					message = "melted herself";
				else if (gender == GENDER_NEUTER)
					message = "melted itself";
				else
					message = "melted himself";
				break;
			case MOD_BFG_SPLASH:
				message = "should have used a smaller gun";
				break;
			default:
				if (gender == GENDER_FEMALE)
					message = "killed herself";
				else if (gender == GENDER_NEUTER)
					message = "killed itself";
				else
					message = "killed himself";
				break;
		}
	}
	if (message != NULL)
	{
		if (cg_conObituaries.integer == 0)
		{
			return;
		}
		CG_Printf("%s %s.\n", targetName, message);
		if (cg.demoPlayback != 0)
		{
			int i;
			scores = &cg.scores[0];
			for (i = 0; i < 64; ++i)
			{
				if (cg.scores[i].client == target)
				{
					scores = &cg.scores[i];
					break;
				}
			}
		}
		return;
	}
	if (attacker == (CG_DEMO_EYES_ACTIVE() ? cg_demoEyesClient : cg.snap->ps.clientNum))
	{
		if (ch_fragMessage.integer)
		{
			if (target >= 0 && target < MAX_CLIENTS && cgs.clientinfo[target].infoValid)
			{
				Q_strncpyz(&targetName[0], cgs.clientinfo[target].name, sizeof(targetName) - 2);
			}
			else
			{
				Q_strncpyz(&targetName[0], CG_ConfigStringName(targetInfo), sizeof(targetName) - 2);
			}
			strcat(&targetName[0], "^7");
			CG_ObituaryFragmessage(va("You fragged %s", targetName));

		}
	}
	// check for double client messages
	if (!attackerInfo)
	{
		attacker = ENTITYNUM_WORLD;
		strcpy(attackerName, "noname");
	}
	else
	{
		if (attacker >= 0 && attacker < MAX_CLIENTS && cgs.clientinfo[attacker].infoValid)
		{
			Q_strncpyz(attackerName, cgs.clientinfo[attacker].name, sizeof(attackerName) - 2);
		}
		else
		{
			Q_strncpyz(attackerName, CG_ConfigStringName(attackerInfo), sizeof(attackerName) - 2);
		}
		strcat(attackerName, S_COLOR_WHITE);
		// check for kill messages about the current clientNum
		if (target == cg.snap->ps.clientNum)
		{
			Q_strncpyz(cg.killerName, attackerName, sizeof(cg.killerName));
		}
		CG_RemoveChatEscapeChar(attackerName);
	}

	if (attacker != ENTITYNUM_WORLD)
	{
		message2 = "";
		switch (mod)
		{
			case MOD_GRAPPLE:
				message = "was caught by";
				break;
			case MOD_GAUNTLET:
				message = "was pummeled by";
				break;
			case MOD_MACHINEGUN:
				message = "was machinegunned by";
				break;
			case MOD_SHOTGUN:
				message = "was gunned down by";
				break;
			case MOD_GRENADE:
				message = "ate";
				message2 = "'s grenade";
				break;
			case MOD_GRENADE_SPLASH:
				message = "was shredded by";
				message2 = "'s shrapnel";
				break;
			case MOD_ROCKET:
				message = "ate";
				message2 = "'s rocket";
				break;
			case MOD_ROCKET_SPLASH:
				message = "almost dodged";
				message2 = "'s rocket";
				break;
			case MOD_PLASMA:
			case MOD_PLASMA_SPLASH:
				message = "was melted by";
				message2 = "'s plasmagun";
				break;
			case MOD_RAILGUN:
				message = "was railed by";
				break;
			case MOD_LIGHTNING:
				message = "was electrocuted by";
				break;
			case MOD_BFG:
			case MOD_BFG_SPLASH:
				message = "was blasted by";
				message2 = "'s BFG";
				break;
			case MOD_TELEFRAG:
				message = "tried to invade";
				message2 = "'s personal space";
				break;
			// Mech frenzy MODs
			case MOD_LANDMINE:
				message = "stepped on";
				message2 = "'s mine";
			case MOD_LANDMINE_SPLASH:
				message = "was blown up by";
				message2 = "'s mine";
			case MOD_TURRET:
			case MOD_TURRET_SPLASH:
				message = "was perforated by";
				message2 = "'s mech turret";
			case MOD_TURRET_EXPLOSION:
			case MOD_DISPENSER_EXPLOSION:
				message = "was burned by";
				message2 = "'s mech remains";
			default:
				message = "was killed by";
				break;
		}
		if (cg_conObituaries.integer == 0)
		{
			return;
		}
		CG_RemoveChatEscapeChar(targetName);
		CG_Printf("%s %s %s%s\n", targetName, message, attackerName, message2);

		if (cg.demoPlayback)
		{
			int i;
			scores = &cg.scores[0];
			for (i = 0; i < 64; ++i)
			{
				if (cg.scores[i].client == attacker)
				{
					scores = &cg.scores[i];
					break;
				}
			}
			if ((cgs.gametype == GT_TEAM) && (cgs.clientinfo[attacker].team == cgs.clientinfo[target].team))
			{
				--scores->score;
			}
			else if (target != cg.snap->ps.clientNum)
			{
				++scores->score;
			}
		}
		return;
	}
	// we don't know what it was
	if (!cg_conObituaries.integer == 0)
	{
		CG_Printf("%s died.\n", targetName);
	}
}

//==========================================================================

/*
===============
CG_UseItem
===============
*/
static void CG_UseItem(centity_t* cent)
{
	clientInfo_t* ci;
	int         itemNum, clientNum;
	gitem_t*     item;
	entityState_t* es;

	es = &cent->currentState;

	itemNum = (es->event & ~EV_EVENT_BITS) - EV_USE_ITEM0;
	if (itemNum < 0 || itemNum > HI_NUM_HOLDABLE)
	{
		itemNum = 0;
	}

	// print a message if the local player
	if (es->number == cg.snap->ps.clientNum)
	{
		if (!itemNum)
		{
			CG_CenterPrint("No item to use", SCREEN_HEIGHT * 0.30, SMALLCHAR_WIDTH);
		}
		else
		{
			item = BG_FindItemForHoldable(itemNum);
			CG_CenterPrint(va("Use %s", item->pickup_name), SCREEN_HEIGHT * 0.30, SMALLCHAR_WIDTH);
		}
	}

	switch (itemNum)
	{
		default:
		case HI_NONE:
			if (!cg_noItemUseSound.integer)
			{
				trap_S_StartSound(NULL, es->number, CHAN_BODY, cgs.media.useNothingSound);
			}
			break;

		case HI_TELEPORTER:
			break;

		case HI_MEDKIT:
			clientNum = cent->currentState.clientNum;
			if (clientNum >= 0 && clientNum < MAX_CLIENTS)
			{
				ci = &cgs.clientinfo[ clientNum ];
				ci->medkitUsageTime = cg.time;
			}
			trap_S_StartSound(NULL, es->number, CHAN_BODY, cgs.media.medkitSound);
			break;
	}

}

/*
================
CG_ItemPickup

A new item was picked up this frame
================
*/
/*
=================
CG_TrackPickupItemForTeamTask

Track picked up item for /tPickup command (5 seconds memory)
Only tracks megahealth, redarmor, yellowarmor
=================
*/
static void CG_TrackPickupItemForTeamTask(int itemNum)
{
	gitem_t* item;
	const char* classname;

	// Check if teamTask is enabled
	if (cg_teamTask.integer == 0)
	{
		return;
	}

	if (!CG_BE_FEATURE_ENABLED(CG_BE_TEAMTASKS))
	{
		return;
	}

	// Only track if we're observing ourselves (not spectating another player)
	if (!CG_IS_LOCAL_CLIENT_ON_SCREEN())
	{
		return;
	}

	item = &bg_itemlist[itemNum];
	if (item->classname)
	{
		classname = item->classname;
		if (!Q_stricmp(classname, "item_health_mega"))
		{
			cg.teamMarkers.pickupItemType = TEAMTASK_MEGAHEALTH;
			VectorCopy(cg.predictedPlayerState.origin, cg.teamMarkers.pickupItemPosition);
			cg.teamMarkers.pickupItemTime = cg.time;
		}
		else if (!Q_stricmp(classname, "item_armor_body"))
		{
			cg.teamMarkers.pickupItemType = TEAMTASK_REDARMOR;
			VectorCopy(cg.predictedPlayerState.origin, cg.teamMarkers.pickupItemPosition);
			cg.teamMarkers.pickupItemTime = cg.time;
		}
		else if (!Q_stricmp(classname, "item_armor_combat"))
		{
			cg.teamMarkers.pickupItemType = TEAMTASK_YELLOWARMOR;
			VectorCopy(cg.predictedPlayerState.origin, cg.teamMarkers.pickupItemPosition);
			cg.teamMarkers.pickupItemTime = cg.time;
		}
	}
}

static void CG_ItemPickup(int itemNum)
{
	cg.itemPickup = itemNum;
	cg.itemPickupTime = cg.time;
	cg.itemPickupBlendTime = cg.time;
	// see if it should be the grabbed weapon
	if (bg_itemlist[itemNum].giType == IT_WEAPON)
	{
		// select it immediately
		if (cg_autoswitch.integer && bg_itemlist[itemNum].giTag != WP_MACHINEGUN)
		{
			cg.weaponSelectTime = cg.time;
			cg.weaponSelect = bg_itemlist[itemNum].giTag;
		}
	}

	// Track pickup item for /tPickup command
	CG_TrackPickupItemForTeamTask(itemNum);
}


/*
================
CG_PainEvent

Also called by playerstate transition
================
*/
void CG_PainEvent(centity_t* cent, int health)
{
	char*    snd;

	// don't do more than two pain sounds a second
	if (cg.time - cent->pe.painTime < 500)
	{
		return;
	}

	if (health < 25)
	{
		snd = "*pain25_1.wav";
	}
	else if (health < 50)
	{
		snd = "*pain50_1.wav";
	}
	else if (health < 75)
	{
		snd = "*pain75_1.wav";
	}
	else
	{
		snd = "*pain100_1.wav";
	}
	trap_S_StartSound(NULL, cent->currentState.number, CHAN_VOICE,
	                  CG_CustomSound(cent->currentState.number, snd));

	// save pain time for programitic twitch animation
	cent->pe.painTime = cg.time;
	cent->pe.painDirection ^= 1;
}



/*
==============
CG_GetFreezeSoundReplacement

Returns replacement sound handle for forced sounds, or 0 if no replacement needed
==============
*/
static sfxHandle_t CG_GetFreezeSoundReplacement(const char* soundName, int eventParm)
{
	if (!soundName || !soundName[0])
	{
		return 0;
	}

	if (Q_stricmp(soundName, "sound/player/tankjr/jump1.wav") == 0)
	{
		if (cg_freezeSoundFix.integer == 1 && cgs.media.freezeSoundReplacement)
		{
			return cgs.media.freezeSoundReplacement;
		}
	}
	return 0;
}

/*
==============
CG_EntityEvent

An entity has an event value
also called by CG_CheckPlayerstateEvents
==============
*/
#define DEBUGNAME(x) if(cg_debugEvents.integer){CG_Printf(x"\n");}
void CG_EntityEvent(centity_t* cent, vec3_t position)
{
	entityState_t*   es;
	int             event;
	vec3_t          dir;
	const char*      s;
	int             clientNum;
	clientInfo_t*    ci;

	es = &cent->currentState;
	event = es->event & ~EV_EVENT_BITS;

	if (cg_debugEvents.integer)
	{
		CG_Printf("ent:%3i  event:%3i ", es->number, event);
	}

	if (!event)
	{
		DEBUGNAME("ZEROEVENT");
		return;
	}

	clientNum = es->clientNum;
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		clientNum = 0;
	}
	ci = &cgs.clientinfo[ clientNum ];

	switch (event)
	{
		//
		// movement generated events
		//
		case EV_FOOTSTEP:
			DEBUGNAME("EV_FOOTSTEP");
			if (cg_footsteps.integer)
			{
				trap_S_StartSound(NULL, es->number, CHAN_BODY,
				                  cgs.media.footsteps[ CG_EffectiveFootsteps(clientNum) ][rand() & 3]);
			}
			break;
		case EV_FOOTSTEP_METAL:
			DEBUGNAME("EV_FOOTSTEP_METAL");
			if (cg_footsteps.integer)
			{
				/* Replace metal with normal step only if client set cg_footsteps 2 and server allows (CG_BE_METAL_FOOTSTEPS; when be_enabled 0 feature is off) */
				footstep_t stepType = (cg_footsteps.integer == 2 && CG_BE_FEATURE_ENABLED(CG_BE_METAL_FOOTSTEPS)) ? CG_EffectiveFootsteps(clientNum) : FOOTSTEP_METAL;
				trap_S_StartSound(NULL, es->number, CHAN_BODY,
				                  cgs.media.footsteps[ stepType ][rand() & 3]);
			}
			break;
		case EV_FOOTSPLASH:
			DEBUGNAME("EV_FOOTSPLASH");
			if (cg_footsteps.integer)
			{
				trap_S_StartSound(NULL, es->number, CHAN_BODY,
				                  cgs.media.footsteps[ FOOTSTEP_SPLASH ][rand() & 3]);
			}
			break;
		case EV_FOOTWADE:
			DEBUGNAME("EV_FOOTWADE");
			if (cg_footsteps.integer)
			{
				trap_S_StartSound(NULL, es->number, CHAN_BODY,
				                  cgs.media.footsteps[ FOOTSTEP_SPLASH ][rand() & 3]);
			}
			break;
		case EV_SWIM:
			DEBUGNAME("EV_SWIM");
			if (cg_footsteps.integer)
			{
				trap_S_StartSound(NULL, es->number, CHAN_BODY,
				                  cgs.media.footsteps[ FOOTSTEP_SPLASH ][rand() & 3]);
			}
			break;


		case EV_FALL_SHORT:
			DEBUGNAME("EV_FALL_SHORT");
			trap_S_StartSound(NULL, es->number, CHAN_AUTO, cgs.media.landSound);
			if (clientNum == cg.predictedPlayerState.clientNum)
			{
				if (!cg_fallKick.integer) break;
				// smooth landing z changes
				cg.landChange = -8;
				cg.landTime = cg.time;
			}
			break;
		case EV_FALL_MEDIUM:
			DEBUGNAME("EV_FALL_MEDIUM");
			// use normal pain sound
			trap_S_StartSound(NULL, es->number, CHAN_VOICE, CG_CustomSound(es->number, "*pain100_1.wav"));
			if (clientNum == cg.predictedPlayerState.clientNum)
			{
				if (!cg_fallKick.integer) break;
				// smooth landing z changes
				cg.landChange = -16;
				cg.landTime = cg.time;
			}
			break;
		case EV_FALL_FAR:
			DEBUGNAME("EV_FALL_FAR");
			trap_S_StartSound(NULL, es->number, CHAN_AUTO, CG_CustomSound(es->number, "*fall1.wav"));
			cent->pe.painTime = cg.time;    // don't play a pain sound right after this
			if (clientNum == cg.predictedPlayerState.clientNum)
			{
				if (!cg_fallKick.integer) break;
				// smooth landing z changes
				cg.landChange = -24;
				cg.landTime = cg.time;
			}
			break;

		case EV_STEP_4:
		case EV_STEP_8:
		case EV_STEP_12:
		case EV_STEP_16:        // smooth out step up transitions
			DEBUGNAME("EV_STEP");
			{
				float   oldStep;
				int     delta;
				int     step;

				if (clientNum != cg.predictedPlayerState.clientNum)
				{
					break;
				}
				// if we are interpolating, we don't need to smooth steps
				if (cg.demoPlayback || (cg.snap->ps.pm_flags & PMF_FOLLOW) ||
				        cg_nopredict.integer || cg_synchronousClients.integer)
				{
					break;
				}
				// check for stepping up before a previous step is completed
				delta = cg.time - cg.stepTime;
				if (delta < STEP_TIME)
				{
					oldStep = cg.stepChange * (STEP_TIME - delta) / STEP_TIME;
				}
				else
				{
					oldStep = 0;
				}

				// add this amount
				step = 4 * (event - EV_STEP_4 + 1);
				cg.stepChange = oldStep + step;
				if (cg.stepChange > MAX_STEP_CHANGE)
				{
					cg.stepChange = MAX_STEP_CHANGE;
				}
				cg.stepTime = cg.time;
				break;
			}

		case EV_JUMP_PAD:
			DEBUGNAME("EV_JUMP_PAD");
//		CG_Printf( "EV_JUMP_PAD w/effect #%i\n", es->eventParm );
			{
				vec3_t          up = {0, 0, 1};

				(void)CG_SmokePuff(cent->lerpOrigin, up,
				                   32,
				                   1, 1, 1, 0.33f,
				                   1000,
				                   cg.time, 0,
				                   LEF_PUFF_DONT_SCALE,
				                   (cg_nomip.integer & 0x100) ? cgs.media.smokePuffNoPicMipShader : cgs.media.smokePuffShader);
			}

			// boing sound at origin, jump sound on player
			trap_S_StartSound(cent->lerpOrigin, -1, CHAN_VOICE, cgs.media.jumpPadSound);
			/* Ice remnant entityNum is not a client — *jump1 resolves wrong (beep). Pad only. */
			if (!CG_IS_FROZEN_ENTITY(cent)
			    && (!cg_muteMyJump.integer || !cg.snap || es->number != cg.snap->ps.clientNum))
			{
				trap_S_StartSound(NULL, es->number, CHAN_VOICE, CG_CustomSound(es->number, "*jump1.wav"));
			}
			break;

		case EV_JUMP:
			DEBUGNAME("EV_JUMP");
			if (!cg_muteMyJump.integer || !cg.snap || es->number != cg.snap->ps.clientNum)
			{
				trap_S_StartSound(NULL, es->number, CHAN_VOICE, CG_CustomSound(es->number, "*jump1.wav"));
			}
			break;
		case EV_TAUNT:
			DEBUGNAME("EV_TAUNT");
			if (cg_noTaunt.integer == 0)
			{
				trap_S_StartSound(NULL, es->number, CHAN_VOICE, CG_CustomSound(es->number, "*taunt.wav"));
			}
			break;
		case EV_WATER_TOUCH:
			DEBUGNAME("EV_WATER_TOUCH");
			trap_S_StartSound(NULL, es->number, CHAN_AUTO, cgs.media.watrInSound);
			break;
		case EV_WATER_LEAVE:
			DEBUGNAME("EV_WATER_LEAVE");
			trap_S_StartSound(NULL, es->number, CHAN_AUTO, cgs.media.watrOutSound);
			break;
		case EV_WATER_UNDER:
			DEBUGNAME("EV_WATER_UNDER");
			trap_S_StartSound(NULL, es->number, CHAN_AUTO, cgs.media.watrUnSound);
			break;
		case EV_WATER_CLEAR:
			DEBUGNAME("EV_WATER_CLEAR");
			trap_S_StartSound(NULL, es->number, CHAN_AUTO, CG_CustomSound(es->number, "*gasp.wav"));
			break;

		case EV_ITEM_PICKUP:
			DEBUGNAME("EV_ITEM_PICKUP");
			{
				gitem_t* item;
				int     index;

				index = es->eventParm;      // player predicted

				if (index < 1 || index >= bg_numItems)
				{
					break;
				}
				item = &bg_itemlist[ index ];

				// powerups and team items will have a separate global sound, this one
				// will be played at prediction time
				if (item->giType == IT_POWERUP || item->giType == IT_TEAM)
				{
					trap_S_StartSound(NULL, es->number, CHAN_AUTO, cgs.media.n_healthSound);
				}
				else if (item->giType == IT_PERSISTANT_POWERUP)
				{
				}
				else
				{
					trap_S_StartSound(NULL, es->number, CHAN_AUTO, trap_S_RegisterSound(item->pickup_sound, qfalse));
				}

				// show icon and name on status bar
				if (es->number == cg.snap->ps.clientNum)
				{
					CG_ItemPickup(index);
				}

				CG_ShadowItems_OnItemPickup(index, position);
			}
			break;

		case EV_GLOBAL_ITEM_PICKUP:
			DEBUGNAME("EV_GLOBAL_ITEM_PICKUP");
			{
				gitem_t* item;
				int     index;

				index = es->eventParm;      // player predicted

				if (index < 1 || index >= bg_numItems)
				{
					break;
				}
				item = &bg_itemlist[ index ];

				// powerup pickups are global
				if (item->pickup_sound)
				{
					trap_S_StartSound(NULL, CG_LISTENER(), CHAN_AUTO, trap_S_RegisterSound(item->pickup_sound, qfalse));
					if (item->giType == IT_POWERUP)
					{
						CG_AnnouncerSoundName(item->pickup_sound);
					}
				}

				// For powerups, check if it appeared in playerState (local or spectated player)
				// For OSP 1.03, powerups are not picked up by the local player, so we need to check if it appeared in playerState
				if (item->giType == IT_POWERUP && cg.snap->ps.powerups[item->giTag] != 0)
				{
					// Prevent double pickup when both EV_ITEM_PICKUP and EV_GLOBAL_ITEM_PICKUP are sent
					if (!(cg.itemPickup == index && (cg.time - cg.itemPickupTime) < 200))
					{
						CG_ItemPickup(index);
					}
				}

				if (cg.snap)
				{
					CG_ShadowItems_OnItemPickup(index, cg.snap->ps.origin);
				}
			}
			break;

		//
		// weapon events
		//
		case EV_NOAMMO:
			DEBUGNAME("EV_NOAMMO");
//		trap_S_StartSound (NULL, es->number, CHAN_AUTO, cgs.media.noAmmoSound );
			if (es->number == cg.snap->ps.clientNum)
			{
				CG_OutOfAmmoChange();
			}
			break;
		case EV_CHANGE_WEAPON:
			DEBUGNAME("EV_CHANGE_WEAPON");
			trap_S_StartSound(NULL, es->number, CHAN_AUTO, cgs.media.selectSound);
			break;
		case EV_FIRE_WEAPON:
			DEBUGNAME("EV_FIRE_WEAPON");
			CG_FireWeapon(cent);
			break;

		case EV_USE_ITEM0:
			DEBUGNAME("EV_USE_ITEM0");
			CG_UseItem(cent);
			break;
		case EV_USE_ITEM1:
			DEBUGNAME("EV_USE_ITEM1");
			CG_UseItem(cent);
			break;
		case EV_USE_ITEM2:
			DEBUGNAME("EV_USE_ITEM2");
			CG_UseItem(cent);
			break;
		case EV_USE_ITEM3:
			DEBUGNAME("EV_USE_ITEM3");
			CG_UseItem(cent);
			break;
		case EV_USE_ITEM4:
			DEBUGNAME("EV_USE_ITEM4");
			CG_UseItem(cent);
			break;
		case EV_USE_ITEM5:
			DEBUGNAME("EV_USE_ITEM5");
			CG_UseItem(cent);
			break;
		case EV_USE_ITEM6:
			DEBUGNAME("EV_USE_ITEM6");
			CG_UseItem(cent);
			break;
		case EV_USE_ITEM7:
			DEBUGNAME("EV_USE_ITEM7");
			CG_UseItem(cent);
			break;
		case EV_USE_ITEM8:
			DEBUGNAME("EV_USE_ITEM8");
			CG_UseItem(cent);
			break;
		case EV_USE_ITEM9:
			DEBUGNAME("EV_USE_ITEM9");
			CG_UseItem(cent);
			break;
		case EV_USE_ITEM10:
			DEBUGNAME("EV_USE_ITEM10");
			CG_UseItem(cent);
			break;
		case EV_USE_ITEM11:
			DEBUGNAME("EV_USE_ITEM11");
			CG_UseItem(cent);
			break;
		case EV_USE_ITEM12:
			DEBUGNAME("EV_USE_ITEM12");
			CG_UseItem(cent);
			break;
		case EV_USE_ITEM13:
			DEBUGNAME("EV_USE_ITEM13");
			CG_UseItem(cent);
			break;
		case EV_USE_ITEM14:
			DEBUGNAME("EV_USE_ITEM14");
			CG_UseItem(cent);
			break;

		//=================================================================

		//
		// other events
		//
		case EV_PLAYER_TELEPORT_IN:
			DEBUGNAME("EV_PLAYER_TELEPORT_IN");
			trap_S_StartSound(NULL, es->number, CHAN_AUTO, cgs.media.teleInSound);
			if (cg_teleportEffect.integer || (cg.snap && es->clientNum != cg.snap->ps.clientNum))
			{
				CG_SpawnEffect(position, cg.snap && cg.snap->ps.clientNum == clientNum && cg_thirdPerson.integer == 0);
			}
			break;

		case EV_PLAYER_TELEPORT_OUT:
			DEBUGNAME("EV_PLAYER_TELEPORT_OUT");
			trap_S_StartSound(NULL, es->number, CHAN_AUTO, cgs.media.teleOutSound);
			if (cg_teleportEffect.integer || (cg.snap && es->clientNum != cg.snap->ps.clientNum))
			{
				CG_SpawnEffect(position, qfalse);
			}
			break;

		case EV_ITEM_POP:
			DEBUGNAME("EV_ITEM_POP");
			trap_S_StartSound(NULL, es->number, CHAN_AUTO, cgs.media.respawnSound);
			CG_ShadowItems_OnItemRespawnEvent(cent);
			break;
		case EV_ITEM_RESPAWN:
			DEBUGNAME("EV_ITEM_RESPAWN");
			cent->miscTime = cg.time;   // scale up from this
			trap_S_StartSound(NULL, es->number, CHAN_AUTO, cgs.media.respawnSound);
			CG_ShadowItems_OnItemRespawnEvent(cent);
			break;

		case EV_GRENADE_BOUNCE:
			DEBUGNAME("EV_GRENADE_BOUNCE");
			if (rand() & 1)
			{
				trap_S_StartSound(NULL, es->number, CHAN_AUTO, cgs.media.hgrenb1aSound);
			}
			else
			{
				trap_S_StartSound(NULL, es->number, CHAN_AUTO, cgs.media.hgrenb2aSound);
			}
			break;
		case EV_SCOREPLUM:
			DEBUGNAME("EV_SCOREPLUM");
			CG_ScorePlum(cent->currentState.otherEntityNum, cent->lerpOrigin, cent->currentState.time);
			break;

		case EV_DAMAGEPLUM:
			DEBUGNAME("EV_DAMAGEPLUM");
#ifdef CG_PREDICT_HITSCAN
			/* the hit prediction has already drawn this one */
			if (CG_PredictHitscanConfirmPlum(cent->currentState.otherEntityNum, cent->currentState.time))
			{
				break;
			}
#endif
			if (cg_damagePlums.integer & CG_DAMAGEPLUMS_ACTIVE)
			{
				CG_DamagePlum(cent->currentState.otherEntityNum, cent->lerpOrigin, cent->currentState.time);
			}
			break;
		//
		// missile impacts
		//
		case EV_MISSILE_HIT:
			DEBUGNAME("EV_MISSILE_HIT");
			ByteToDir(es->eventParm, dir);
			/* a demo through a player's eyes: whose hit it is (cg_be_demohits.c) */
			if (es->weapon == WP_LIGHTNING)
			{
				CG_DemoHitLightning(es->otherEntityNum, position);
			}
			else
			{
				CG_DemoHitMissile(es);
			}
			if (cgs.missilePredictEnabled
			        && (es->weapon == WP_ROCKET_LAUNCHER
			            || es->weapon == WP_PLASMAGUN
			            || es->weapon == WP_BFG))
			{
				int mi;
				qboolean skipFx = qfalse;

				for (mi = 0; mi < MAX_PREDICTED_MISSILES; mi++)
				{
					predictedMissile_t* ppm = &cg_predictedMissiles[mi];

					if (!ppm->active || !ppm->exploded || ppm->weapon != es->weapon)
					{
						continue;
					}
					if (Distance(ppm->explosionOrigin, position) < 128.0f)
					{
						ppm->active = qfalse;
						skipFx = qtrue;
						break;
					}
				}
				if (!skipFx)
				{
					CG_MissileHitPlayer(es->weapon, position, dir, es->otherEntityNum);
					// and what drips out of the wound
					CG_GibsHitBlood(position, es->otherEntityNum, es->weapon);
				}
				/* else: explosion already predicted; hitsound from CG_HitSound on PS */
			}
			else if (!(es->weapon == WP_LIGHTNING && CG_PredictLightningImpactTake(position)))
			{
				CG_MissileHitPlayer(es->weapon, position, dir, es->otherEntityNum);
				CG_GibsHitBlood(position, es->otherEntityNum, es->weapon);
			}
			break;

		case EV_MISSILE_MISS:
			DEBUGNAME("EV_MISSILE_MISS");
			ByteToDir(es->eventParm, dir);
			if (cgs.missilePredictEnabled
			        && (es->weapon == WP_ROCKET_LAUNCHER
			            || es->weapon == WP_PLASMAGUN
			            || es->weapon == WP_BFG))
			{
				int mi;
				qboolean skipFx = qfalse;

				for (mi = 0; mi < MAX_PREDICTED_MISSILES; mi++)
				{
					predictedMissile_t* ppm = &cg_predictedMissiles[mi];

					if (!ppm->active || !ppm->exploded || ppm->weapon != es->weapon)
					{
						continue;
					}
					if (Distance(ppm->explosionOrigin, position) < 128.0f)
					{
						ppm->active = qfalse;
						skipFx = qtrue;
						break;
					}
				}
				if (!skipFx)
				{
					CG_MissileHitWall(es->weapon, es->otherEntityNum, position, dir, IMPACTSOUND_DEFAULT);
				}
			}
			else if (!(es->weapon == WP_LIGHTNING && CG_PredictLightningImpactTake(position)))
			{
				CG_MissileHitWall(es->weapon, es->otherEntityNum, position, dir, IMPACTSOUND_DEFAULT);
			}
			break;

		case EV_MISSILE_MISS_METAL:
			DEBUGNAME("EV_MISSILE_MISS_METAL");
			ByteToDir(es->eventParm, dir);
			if (cgs.missilePredictEnabled
			        && (es->weapon == WP_ROCKET_LAUNCHER
			            || es->weapon == WP_PLASMAGUN
			            || es->weapon == WP_BFG))
			{
				int mi;
				qboolean skipFx = qfalse;

				for (mi = 0; mi < MAX_PREDICTED_MISSILES; mi++)
				{
					predictedMissile_t* ppm = &cg_predictedMissiles[mi];

					if (!ppm->active || !ppm->exploded || ppm->weapon != es->weapon)
					{
						continue;
					}
					if (Distance(ppm->explosionOrigin, position) < 128.0f)
					{
						ppm->active = qfalse;
						skipFx = qtrue;
						break;
					}
				}
				if (!skipFx)
				{
					CG_MissileHitWall(es->weapon, es->otherEntityNum, position, dir, IMPACTSOUND_METAL);
				}
			}
			else if (!(es->weapon == WP_LIGHTNING && CG_PredictLightningImpactTake(position)))
			{
				CG_MissileHitWall(es->weapon, es->otherEntityNum, position, dir, IMPACTSOUND_METAL);
			}
			break;

		case EV_RAILTRAIL:
			DEBUGNAME("EV_RAILTRAIL");
			cent->currentState.weapon = WP_RAILGUN;
			/* no explosion at the end: it hit a body */
			if (es->eventParm == 255)
			{
				CG_DemoHitRail(es->clientNum, es->pos.trBase);
			}
			// if the end was on a nomark surface, don't make an explosion
			if (es->clientNum == cg.predictedPlayerState.clientNum &&
			        (cg_delag.integer & 1 || cg_delag.integer & 4 || CG_HITSCAN_PREDICT_ON()) && !cg.demoPlayback)
			{
				// do nothing, because it was already predicted
				//Com_Printf("Ignoring rail trail event\n");
			}
			else
			{
				vec3_t railStart;

				// our own shot in first person: start at the drawn gun's muzzle tag
				if (es->clientNum == cg.predictedPlayerState.clientNum &&
				        !cg.renderingThirdPerson && !cg.demoPlayback)
				{
					// Calculate muzzle position from weapon model tag
					if (!CG_GetFirstPersonRailgunMuzzlePoint(railStart))
					{
						// Fallback to original position if model tag lookup fails
						VectorCopy(es->origin2, railStart);
					}
				}
				else if (es->clientNum != cg.predictedPlayerState.clientNum)
				{
					// someone else's shot, as Quake Live draws it (retail cgamex86
					// CG_RailTrail 0x1004F961): 5 units along the viewer's left axis and 4
					// down it, which lines the trail up with the shooter's gun model as we
					// see it. CG_RailTrail takes 4 off world z again, so put that back.
					VectorMA(es->origin2, 5.0f, cg.refdef.viewaxis[1], railStart);
					VectorMA(railStart, -4.0f, cg.refdef.viewaxis[2], railStart);
					railStart[2] += 4.0f;
				}
				else
				{
					// Use original position from server (old logic)
					VectorCopy(es->origin2, railStart);
				}

				CG_RailTrail(ci, railStart, es->pos.trBase);
				// the blood it knocked out of the bodies it went through
				CG_GibsRailBlood(es->origin2, es->pos.trBase, es->clientNum);
				if (es->eventParm != 255)
				{
					ByteToDir(es->eventParm, dir);
					CG_MissileHitWall(es->weapon, es->clientNum, position, dir, IMPACTSOUND_DEFAULT);
				}
			}
			break;

		case EV_BULLET_HIT_WALL:
			DEBUGNAME("EV_BULLET_HIT_WALL");
			ByteToDir(es->eventParm, dir);
			/* ours is drawn at the shot already (hitscan predict) */
			if (!CG_PredictHitscanOwnImpact(WP_MACHINEGUN, es->otherEntityNum))
			{
				CG_Bullet(es->pos.trBase, es->otherEntityNum, dir, qfalse, ENTITYNUM_WORLD);
			}
#ifdef CG_DEBUG_SERVER
			if (CG_DBGP(CG_DBGP_SEED) && es->otherEntityNum == cg.predictedPlayerState.clientNum)
			{
				CG_DebugPredictSeedServer(WP_MACHINEGUN, es->pos.trBase, -1);
			}
#endif
			break;

		case EV_BULLET_HIT_FLESH:
			DEBUGNAME("EV_BULLET_HIT_FLESH");
			CG_DemoHit(es->otherEntityNum, es->eventParm, WP_MACHINEGUN, 0);
			if (!CG_PredictHitscanOwnImpact(WP_MACHINEGUN, es->otherEntityNum))
			{
				CG_Bullet(es->pos.trBase, es->otherEntityNum, dir, qtrue, es->eventParm);
			}
#ifdef CG_DEBUG_SERVER
			if (CG_DBGP(CG_DBGP_SEED) && es->otherEntityNum == cg.predictedPlayerState.clientNum)
			{
				CG_DebugPredictSeedServer(WP_MACHINEGUN, es->pos.trBase, -1);
			}
#endif
			break;

		case EV_SHOTGUN:
			DEBUGNAME("EV_SHOTGUN");
			CG_DemoHitShotgun(es);
			if (!CG_PredictHitscanOwnImpact(WP_SHOTGUN, es->otherEntityNum))
			{
				CG_ShotgunFire(es);
			}
#ifdef CG_DEBUG_SERVER
			if (CG_DBGP(CG_DBGP_SEED) && es->otherEntityNum == cg.predictedPlayerState.clientNum)
			{
				CG_DebugPredictSeedServer(WP_SHOTGUN, es->pos.trBase, es->eventParm & 255);
			}
#endif
			break;

		case EV_GENERAL_SOUND:
		{
			sfxHandle_t soundHandle;
			DEBUGNAME("EV_GENERAL_SOUND");
			if (CG_IsMutedWorldSound(es->eventParm))
			{
				break;
			}
			s = CG_ConfigString(CS_SOUNDS + es->eventParm);
#ifdef CG_DEBUG_SERVER
			if (cg_debugServer.integer == 4)
			{
				CG_Printf("^3[SOUND]^7 EV_GENERAL_SOUND index=^2%i^7 sound=^2%s^7 ent=^2%i^7%s\n",
				          es->eventParm,
				          s[0] ? s : "(empty)",
				          es->number,
				          cgs.gameSounds[es->eventParm] ? " ^5registered" : "");
			}
#endif
			if (cg_freezeSoundFix.integer != 0)
			{
				soundHandle = CG_GetFreezeSoundReplacement(s, es->eventParm);
				if (soundHandle)
				{
					trap_S_StartSound(NULL, es->number, CHAN_VOICE, soundHandle);
				}
				else
				{
					trap_S_StartSound(NULL, es->number, CHAN_VOICE, CG_CustomSound(es->number, s));
				}
			}
			else
			{
				if (cgs.gameSounds[ es->eventParm ])
				{
					trap_S_StartSound(NULL, es->number, CHAN_VOICE, cgs.gameSounds[ es->eventParm ]);
				}
				else
				{
					trap_S_StartSound(NULL, es->number, CHAN_VOICE, CG_CustomSound(es->number, s));
				}
			}
			break;
		}

		case EV_GLOBAL_SOUND:   // play from the player's head so it never diminishes
			DEBUGNAME("EV_GLOBAL_SOUND");
			if (CG_IsMutedWorldSound(es->eventParm))
			{
				break;
			}
			s = CG_ConfigString(CS_SOUNDS + es->eventParm);
#ifdef CG_DEBUG_SERVER
			if (cg_debugServer.integer == 4)
			{
				CG_Printf("^3[SOUND]^7 EV_GLOBAL_SOUND index=^2%i^7 sound=^2%s^7 ent=^2%i^7%s\n",
				          es->eventParm,
				          s[0] ? s : "(empty)",
				          es->number,
				          cgs.gameSounds[es->eventParm] ? " ^5registered" : "");
			}
#endif
			if (cgs.gameSounds[ es->eventParm ])
			{
				trap_S_StartSound(NULL, CG_LISTENER(), CHAN_AUTO, cgs.gameSounds[ es->eventParm ]);
			}
			else
			{
				trap_S_StartSound(NULL, CG_LISTENER(), CHAN_AUTO, CG_CustomSound(es->number, s));
			}
			CG_AnnouncerSoundName(s);
			break;

		case EV_GLOBAL_TEAM_SOUND:  // play from the player's head so it never diminishes
		{
			team_t team;
			qboolean swap;

			DEBUGNAME("EV_GLOBAL_TEAM_SOUND");

			/* Perspective team: beMyTeam (viewed); free-spec without spectPOV = no POV */
			team = cgs.beMyTeam;
			if (cgs.clientinfo[cg.clientNum].team == TEAM_SPECTATOR && !cg_spectPOV.integer)
				team = TEAM_SPECTATOR;
			/* Same swap formula as SetScoreboardColors (cg_myTeam visual sides) */
			swap = (cgs.clientinfo[cg.clientNum].team != TEAM_SPECTATOR || cg_spectPOV.integer) &&
			       ((cg_myTeam.integer == 1 && cgs.beMyTeam == TEAM_BLUE) ||
			        (cg_myTeam.integer == 2 && cgs.beMyTeam == TEAM_RED));

			switch (es->eventParm)
			{
				case GTS_RED_CAPTURE: // CTF: red team captured the blue flag, 1FCTF: red team captured the neutral flag
					if (team == TEAM_RED)
						CG_AddBufferedSound(cgs.media.captureYourTeamSound);
					else
						CG_AddBufferedSound(cgs.media.captureOpponentSound);
					break;
				case GTS_BLUE_CAPTURE: // CTF: blue team captured the red flag, 1FCTF: blue team captured the neutral flag
					if (team == TEAM_BLUE)
						CG_AddBufferedSound(cgs.media.captureYourTeamSound);
					else
						CG_AddBufferedSound(cgs.media.captureOpponentSound);
					break;
				case GTS_RED_RETURN: // CTF: blue flag returned, 1FCTF: never used
					if (team == TEAM_RED)
						CG_AddBufferedSound(cgs.media.returnYourTeamSound);
					else
						CG_AddBufferedSound(cgs.media.returnOpponentSound);
					if (swap)
						CG_AddBufferedSound(cgs.media.redFlagReturnedSound);
					else
						CG_AddBufferedSound(cgs.media.blueFlagReturnedSound);
					break;
				case GTS_BLUE_RETURN: // CTF red flag returned, 1FCTF: neutral flag returned
					if (team == TEAM_BLUE)
						CG_AddBufferedSound(cgs.media.returnYourTeamSound);
					else
						CG_AddBufferedSound(cgs.media.returnOpponentSound);
					if (swap)
						CG_AddBufferedSound(cgs.media.blueFlagReturnedSound);
					else
						CG_AddBufferedSound(cgs.media.redFlagReturnedSound);
					break;

				case GTS_RED_TAKEN: // CTF: red team took blue flag, 1FCTF: blue team took the neutral flag
					/* if this player picked up the flag then a sound is played in CG_CheckLocalSounds */
					if (cg.snap->ps.powerups[PW_BLUEFLAG] || cg.snap->ps.powerups[PW_NEUTRALFLAG])
					{
					}
					else if (team == TEAM_BLUE)
					{
						CG_AddBufferedSound(cgs.media.enemyTookYourFlagSound);
					}
					else if (team == TEAM_RED)
					{
						CG_AddBufferedSound(cgs.media.yourTeamTookEnemyFlagSound);
					}
					break;
				case GTS_BLUE_TAKEN: // CTF: blue team took the red flag, 1FCTF red team took the neutral flag
					/* if this player picked up the flag then a sound is played in CG_CheckLocalSounds */
					if (cg.snap->ps.powerups[PW_REDFLAG] || cg.snap->ps.powerups[PW_NEUTRALFLAG])
					{
					}
					else if (team == TEAM_RED)
					{
						CG_AddBufferedSound(cgs.media.enemyTookYourFlagSound);
					}
					else if (team == TEAM_BLUE)
					{
						CG_AddBufferedSound(cgs.media.yourTeamTookEnemyFlagSound);
					}
					break;
				case GTS_REDOBELISK_ATTACKED: // Overload: red obelisk is being attacked
					if (team == TEAM_RED)
						CG_AddBufferedSound(cgs.media.yourBaseIsUnderAttackSound);
					break;
				case GTS_BLUEOBELISK_ATTACKED: // Overload: blue obelisk is being attacked
					if (team == TEAM_BLUE)
						CG_AddBufferedSound(cgs.media.yourBaseIsUnderAttackSound);
					break;

				case GTS_REDTEAM_SCORED:
					if (swap)
						CG_AddBufferedSound(cgs.media.blueScoredSound);
					else
						CG_AddBufferedSound(cgs.media.redScoredSound);
					break;
				case GTS_BLUETEAM_SCORED:
					if (swap)
						CG_AddBufferedSound(cgs.media.redScoredSound);
					else
						CG_AddBufferedSound(cgs.media.blueScoredSound);
					break;
				case GTS_REDTEAM_TOOK_LEAD:
					if (swap)
						CG_AddBufferedSound(cgs.media.blueLeadsSound);
					else
						CG_AddBufferedSound(cgs.media.redLeadsSound);
					break;
				case GTS_BLUETEAM_TOOK_LEAD:
					if (swap)
						CG_AddBufferedSound(cgs.media.redLeadsSound);
					else
						CG_AddBufferedSound(cgs.media.blueLeadsSound);
					break;
				case GTS_TEAMS_ARE_TIED:
					CG_AddBufferedSound(cgs.media.teamsTiedSound);
					break;
				default:
					break;
			}
			break;
		}

		case EV_PAIN:
			// local player sounds are triggered in CG_CheckLocalSounds,
			// so ignore events on the player
			DEBUGNAME("EV_PAIN");
			if (cent->currentState.number != cg.snap->ps.clientNum)
			{
				CG_PainEvent(cent, es->eventParm);
				/* in a demo an event hit on him has drawn the frame already, from its side */
				if (CG_KILLCAM_EYES_OF(cent->currentState.number) &&
				        !(CG_DEMO_EYES_ACTIVE() && CG_DemoHitPainShown(cent->currentState.number)))
				{
					CG_KillcamEyesPain(es->eventParm);
				}
			}
			break;

		case EV_DEATH1:
		case EV_DEATH2:
		case EV_DEATH3:
			DEBUGNAME("EV_DEATHx");
			trap_S_StartSound(NULL, es->number, CHAN_VOICE,
			                  CG_CustomSound(es->number, va("*death%i.wav", event - EV_DEATH1 + 1)));
			break;


		case EV_OBITUARY:
			DEBUGNAME("EV_OBITUARY");
			/* What comes from the killcam's history has already run: only the frags of the one watched play again */
			if (!cg_killcamRingRead)
			{
				CG_Obituary(es);
			}
			else
			{
				CG_KillcamReplayObituary(es);
			}
			break;

		//
		// powerup events
		//
		case EV_POWERUP_QUAD:
			DEBUGNAME("EV_POWERUP_QUAD");
			if (es->number == cg.snap->ps.clientNum)
			{
				cg.powerupActive = PW_QUAD;
				cg.powerupTime = cg.time;
			}
			trap_S_StartSound(NULL, es->number, CHAN_ITEM, cgs.media.quadSound);
			break;
		case EV_POWERUP_BATTLESUIT:
			DEBUGNAME("EV_POWERUP_BATTLESUIT");
			if (es->number == cg.snap->ps.clientNum)
			{
				cg.powerupActive = PW_BATTLESUIT;
				cg.powerupTime = cg.time;
			}
			trap_S_StartSound(NULL, es->number, CHAN_ITEM, cgs.media.protectSound);
			break;
		case EV_POWERUP_REGEN:
			DEBUGNAME("EV_POWERUP_REGEN");
			if (es->number == cg.snap->ps.clientNum)
			{
				cg.powerupActive = PW_REGEN;
				cg.powerupTime = cg.time;
			}
			trap_S_StartSound(NULL, es->number, CHAN_ITEM, cgs.media.regenSound);
			break;

		case EV_GIB_PLAYER:
		{
			qboolean frozen = cgs.osp.gameTypeFreeze && es->eventParm == 255;

			DEBUGNAME("EV_GIB_PLAYER");
			// don't play gib sound when using the kamikaze because it interferes
			// with the kamikaze sound, downside is that the gib sound will also
			// not be played when someone is gibbed while just carrying the kamikaze
			if (!(es->eFlags & EF_KAMIKAZE))
			{
				trap_S_StartSound(NULL, es->number, CHAN_BODY, cgs.media.gibSound);
			}
			if (cg_newGibs.integer)
			{
				CG_LaunchGibs(cent->lerpOrigin, es, frozen);
			}
			else
			{
				CG_GibPlayer(cent->lerpOrigin, frozen);
			}
			break;
		}

		case EV_STOPLOOPINGSOUND:
			DEBUGNAME("EV_STOPLOOPINGSOUND");
			trap_S_StopLoopingSound(es->number);
			es->loopSound = 0;
			break;

		case EV_DEBUG_LINE:
			DEBUGNAME("EV_DEBUG_LINE");
			CG_Beam(cent);
			break;

		default:
			DEBUGNAME("UNKNOWN");
			CG_Error("Unknown event: %i", event);
			break;
	}

}


/*
==============
CG_CheckEvents
==============
*/
void CG_CheckEvents(centity_t* cent)
{
	// check for event-only entities
	if (cent->currentState.eType > ET_EVENTS)
	{
		if (cent->previousEvent)
		{
			return; // already fired
		}
		// if this is a player event set the entity number of the client entity number
		if (cent->currentState.eFlags & EF_PLAYER_EVENT)
		{
			cent->currentState.number = cent->currentState.otherEntityNum;
		}

		cent->previousEvent = 1;

		cent->currentState.event = cent->currentState.eType - ET_EVENTS;
	}
	else
	{
		// check for events riding with another entity
		if (cent->currentState.event == cent->previousEvent)
		{
			return;
		}
		cent->previousEvent = cent->currentState.event;
		if ((cent->currentState.event & ~EV_EVENT_BITS) == 0)
		{
			return;
		}
	}

	// calculate the position at exactly the frame time
	BG_EvaluateTrajectory(&cent->currentState.pos, cg.snap->serverTime, cent->lerpOrigin);
	CG_SetEntitySoundPosition(cent);

	CG_EntityEvent(cent, cent->lerpOrigin);
}
