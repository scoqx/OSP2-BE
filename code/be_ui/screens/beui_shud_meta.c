/*
===========================================================================
beui_shud_meta.c - SuperHUD editor: elements and properties

Elements as in CG_SHUDAvailableElementsInit (cgame/superhud), properties as in
superHUDConfigItemCommands (superhud_configparser.c).
===========================================================================
*/

#include "../../qcommon/q_shared.h"
#include "beui_shud.h"

/* order: shudPropId_t */
const shudProp_t shm_props[SHP_COUNT] =
{
	{ "rect",           SHV_NUMBERS, 4, 4, NULL },
	{ "alignh",         SHV_LETTER,  0, 0, "LCR" },
	{ "alignv",         SHV_LETTER,  0, 0, "TCB" },
	{ "font",           SHV_STRING,  0, 0, NULL },
	{ "fontsize",       SHV_NUMBERS, 1, 2, NULL },
	{ "textalign",      SHV_LETTER,  0, 0, "LCR" },
	{ "textstyle",      SHV_NUMBERS, 1, 1, NULL },
	{ "textoffset",     SHV_NUMBERS, 2, 2, NULL },
	{ "monospace",      SHV_FLAG,    0, 0, NULL },
	{ "maxchars",       SHV_NUMBERS, 1, 1, NULL },
	{ "text",           SHV_STRING,  0, 0, NULL },
	{ "color",          SHV_COLOR,   4, 4, NULL },
	{ "color2",         SHV_COLOR,   4, 4, NULL },
	{ "shadowColor",    SHV_NUMBERS, 4, 4, NULL },
	{ "hlcolor",        SHV_NUMBERS, 4, 4, NULL },
	{ "hlsize",         SHV_NUMBERS, 1, 1, NULL },
	{ "fill",           SHV_FLAG,    0, 0, NULL },
	{ "bgcolor",        SHV_COLOR,   4, 4, NULL },
	{ "bgcolor2",       SHV_COLOR,   4, 4, NULL },
	{ "border",         SHV_NUMBERS, 4, 4, NULL },
	{ "borderColor",    SHV_COLOR,   4, 4, NULL },
	{ "borderColor2",   SHV_COLOR,   4, 4, NULL },
	{ "margins",        SHV_NUMBERS, 4, 4, NULL },
	{ "image",          SHV_STRING,  0, 0, NULL },
	{ "image2",         SHV_STRING,  0, 0, NULL },
	{ "imagealignh",    SHV_LETTER,  0, 0, "LCR" },
	{ "imagealignv",    SHV_LETTER,  0, 0, "TCB" },
	{ "imagetc",        SHV_NUMBERS, 4, 4, NULL },
	{ "direction",      SHV_LETTER,  0, 0, "LRTB" },
	{ "doublebar",      SHV_FLAG,    0, 0, NULL },
	{ "style",          SHV_NUMBERS, 1, 1, NULL },
	{ "weaponMaxValue", SHV_STRING,  0, 0, NULL },
	{ "itteam",         SHV_LETTER,  0, 0, "BRNOE" },
	{ "time",           SHV_NUMBERS, 1, 1, NULL },
	{ "fade",           SHV_NUMBERS, 0, 4, NULL },
	{ "fadedelay",      SHV_NUMBERS, 1, 1, NULL },
	{ "model",          SHV_STRING,  0, 0, NULL },
	{ "angles",         SHV_NUMBERS, 3, 4, NULL },
	{ "offset",         SHV_NUMBERS, 3, 3, NULL },
	{ "visflags",       SHV_VISFLAGS, 0, 0, NULL },
};

const char* const shm_groupNames[SHG_COUNT] =
{
	"Health, armor, ammo", "Match", "Messages", "Team", "Weapons", "Player", "Spectator", "Decoration", "Other"
};

typedef struct
{
	const char* name;      /* %d: numbered 1..count */
	int         count;
	shudGroup_t group;
	shudKind_t  kind;
	const char* sample;
	float       w, h;
	const char* help;
} shmRow_t;

static const shmRow_t shm_rows[] =
{
	{ "!default", 0, SHG_OTHER, SHK_DEFAULT, "", 0, 0, "Values for the elements after it, up to the next !default" },
	{ "exec", 0, SHG_OTHER, SHK_EXEC, "", 0, 0, "Console commands run when the HUD is loaded" },
	{ "execute", 0, SHG_OTHER, SHK_EXEC, "", 0, 0, "Console commands run when the HUD is loaded" },

	{ "StatusBar_HealthCount", 0, SHG_STATUS, SHK_TEXT, "100", 0, 0, "Health" },
	{ "StatusBar_HealthBar", 0, SHG_STATUS, SHK_BAR, "", 200, 10, "Health bar" },
	{ "StatusBar_HealthIcon", 0, SHG_STATUS, SHK_ICON, "", 32, 32, "Health icon" },
	{ "StatusBar_ArmorCount", 0, SHG_STATUS, SHK_TEXT, "100", 0, 0, "Armor" },
	{ "StatusBar_ArmorBar", 0, SHG_STATUS, SHK_BAR, "", 200, 10, "Armor bar" },
	{ "StatusBar_ArmorIcon", 0, SHG_STATUS, SHK_ICON, "", 32, 32, "Armor icon" },
	{ "StatusBar_AmmoCount", 0, SHG_STATUS, SHK_TEXT, "100", 0, 0, "Ammo of the weapon in hand" },
	{ "StatusBar_AmmoBar", 0, SHG_STATUS, SHK_BAR, "", 200, 10, "Ammo bar" },
	{ "StatusBar_AmmoIcon", 0, SHG_STATUS, SHK_ICON, "", 24, 24, "Ammo icon" },
	{ "AmmoMessage", 0, SHG_STATUS, SHK_TEXT, "LOW AMMO WARNING", 0, 0, "Low ammo / out of ammo" },

	{ "GameTime", 0, SHG_MATCH, SHK_TEXT, "12:45", 0, 0, "Match time" },
	{ "Timelimit", 0, SHG_MATCH, SHK_TEXT, "20", 0, 0, "Time limit, minutes" },
	{ "GameType", 0, SHG_MATCH, SHK_TEXT, "Team Deathmatch", 0, 0, "Game type, in warmup" },
	{ "Score_OWN", 0, SHG_MATCH, SHK_TEXT, "15", 0, 0, "Your score or the score of your team" },
	{ "Score_NME", 0, SHG_MATCH, SHK_TEXT, "15", 0, 0, "Score of the enemy, team or leader" },
	{ "Score_Limit", 0, SHG_MATCH, SHK_TEXT, "50", 0, 0, "Score limit" },
	{ "Name_OWN", 0, SHG_MATCH, SHK_TEXT, "PlayerName", 0, 0, "Your name or the name of your team" },
	{ "Name_NME", 0, SHG_MATCH, SHK_TEXT, "EnemyName", 0, 0, "Name of the enemy or the enemy team" },
	{ "WarmupInfo", 0, SHG_MATCH, SHK_TEXT, "Waiting for players", 0, 0, "Countdown, waiting for players" },
	{ "roundwarmup_text", 0, SHG_MATCH, SHK_TEXT, "Round begins in", 0, 0, "Round warmup" },
	{ "roundwarmup_time", 0, SHG_MATCH, SHK_TEXT, "5", 0, 0, "Time before the round" },
	{ "roundwarmup_fight", 0, SHG_MATCH, SHK_TEXT, "FIGHT!", 0, 0, "Start of the round" },
	{ "laststanding", 0, SHG_MATCH, SHK_TEXT, "Last standing", 0, 0, "Last alive in the team" },
	{ "VoteMessageWorld", 0, SHG_MATCH, SHK_TEXT, "VOTE (30): map q3dm6 yes: 1 no: 0", 0, 0, "Vote" },
	{ "votemessagearena", 0, SHG_MATCH, SHK_NONE, "", 0, 0, "" },
	{ "thaw_own", 0, SHG_MATCH, SHK_TEXT, "50%", 0, 0, "Freeze: how far you are thawed" },
	{ "thaw_freezing", 0, SHG_MATCH, SHK_TEXT, "50%", 0, 0, "Freeze: how far the other one is thawed" },
	{ "thaw_own_bar", 0, SHG_MATCH, SHK_BAR, "", 120, 8, "Freeze: how far you are thawed" },
	{ "thaw_freezing_bar", 0, SHG_MATCH, SHK_BAR, "", 120, 8, "Freeze: how far the other one is thawed" },

	{ "Chat%d", 16, SHG_MESSAGES, SHK_TEXT, "Player: some words of the chat", 300, 12, "Chat line, 1 is the newest" },
	{ "chat", 0, SHG_MESSAGES, SHK_NONE, "", 0, 0, "" },
	{ "Obituary%d", 8, SHG_MESSAGES, SHK_LIST, "Attacker   Target", 160, 12, "Kill feed line, 1 is the newest" },
	{ "FragMessage", 0, SHG_MESSAGES, SHK_TEXT, "You fragged EnemyName", 0, 0, "Who you fragged" },
	{ "RankMessage", 0, SHG_MESSAGES, SHK_TEXT, "1st place with 15", 0, 0, "Your place after a frag" },
	{ "KillConfirm", 0, SHG_MESSAGES, SHK_TEXT, "Kill confirmed", 0, 0, "Kill confirm" },
	{ "CenterMessage", 0, SHG_MESSAGES, SHK_TEXT, "Message of the server", 0, 0, "Messages of the server" },
	{ "Announcer", 0, SHG_MESSAGES, SHK_TEXT, "Excellent", 0, 0, "Words of the announcer" },
	{ "ItemPickup", 0, SHG_MESSAGES, SHK_TEXT, "Red Armor 12:45", 0, 0, "Item picked up and the time" },
	{ "ItemPickupIcon", 0, SHG_MESSAGES, SHK_ICON, "", 24, 24, "Icon of the item picked up" },
	{ "RewardIcons", 0, SHG_MESSAGES, SHK_ICON, "", 32, 32, "Medal" },
	{ "RewardNumbers", 0, SHG_MESSAGES, SHK_TEXT, "3", 0, 0, "Number of medals" },
	{ "RespawnMessage", 0, SHG_MESSAGES, SHK_TEXT, "Press fire to respawn", 0, 0, "Respawn" },
	{ "recordingdemo", 0, SHG_MESSAGES, SHK_TEXT, "REC demo", 0, 0, "Demo is being recorded" },
	{ "gameevents", 0, SHG_MESSAGES, SHK_NONE, "", 0, 0, "" },
	{ "console", 0, SHG_MESSAGES, SHK_NONE, "", 0, 0, "" },

	{ "Team%d", 16, SHG_TEAM, SHK_LIST, "Teammate 100/100 Red Armor", 240, 12, "Team overlay line (cg_drawTeamOverlay)" },
	{ "teamRed%d", 8, SHG_TEAM, SHK_LIST, "Player 100/100", 200, 12, "Team overlay of red, for spectators" },
	{ "teamBlue%d", 8, SHG_TEAM, SHK_LIST, "Player 100/100", 200, 12, "Team overlay of blue, for spectators" },
	{ "Team%d_NME", 8, SHG_TEAM, SHK_NONE, "", 0, 0, "" },
	{ "TeamTask%d", 8, SHG_TEAM, SHK_TEXT, "12:45 Player: Attack", 200, 12, "Team task line" },
	{ "TeamCount_OWN", 0, SHG_TEAM, SHK_TEXT, "4", 0, 0, "Alive players of your team" },
	{ "TeamCount_NME", 0, SHG_TEAM, SHK_TEXT, "4", 0, 0, "Alive players of the enemy team" },
	{ "teamicon_own", 0, SHG_TEAM, SHK_NONE, "", 0, 0, "" },
	{ "teamicon_nme", 0, SHG_TEAM, SHK_NONE, "", 0, 0, "" },
	{ "FlagStatus_OWN", 0, SHG_TEAM, SHK_ICON, "", 32, 32, "Your flag" },
	{ "FlagStatus_NME", 0, SHG_TEAM, SHK_ICON, "", 32, 32, "Flag of the enemy" },
	{ "FlagStatus_CARRY", 0, SHG_TEAM, SHK_ICON, "", 32, 32, "Flag you carry" },
	{ "TargetStatus", 0, SHG_TEAM, SHK_TEXT, "100/100", 0, 0, "Health and armor of the teammate under the crosshair" },
	{ "TargetStatusBar", 0, SHG_TEAM, SHK_BAR, "", 80, 6, "Bar of the teammate under the crosshair" },

	{ "WeaponList", 0, SHG_WEAPONS, SHK_LIST, "100", 20, 20, "Weapons and ammo; the rect is one icon" },
	{ "weaponselection", 0, SHG_WEAPONS, SHK_NONE, "", 0, 0, "" },
	{ "weaponselectionname", 0, SHG_WEAPONS, SHK_NONE, "", 0, 0, "" },
	{ "Powerup%d_icon", 8, SHG_WEAPONS, SHK_ICON, "", 24, 24, "Powerup" },
	{ "Powerup%d_time", 8, SHG_WEAPONS, SHK_TEXT, "30", 0, 0, "Time of the powerup" },
	{ "CurrentWeaponStats", 0, SHG_WEAPONS, SHK_TEXT, "45%", 0, 0, "Accuracy of the weapon in hand" },
	{ "CurrentWeaponStats_icon", 0, SHG_WEAPONS, SHK_ICON, "", 16, 16, "Icon of the weapon in hand" },
	{ "weaponStats_MG", 0, SHG_WEAPONS, SHK_TEXT, "45%", 0, 0, "Accuracy: machinegun" },
	{ "weaponStats_SG", 0, SHG_WEAPONS, SHK_TEXT, "45%", 0, 0, "Accuracy: shotgun" },
	{ "weaponStats_GL", 0, SHG_WEAPONS, SHK_TEXT, "45%", 0, 0, "Accuracy: grenade launcher" },
	{ "weaponStats_RL", 0, SHG_WEAPONS, SHK_TEXT, "45%", 0, 0, "Accuracy: rocket launcher" },
	{ "weaponStats_LG", 0, SHG_WEAPONS, SHK_TEXT, "45%", 0, 0, "Accuracy: lightning gun" },
	{ "weaponStats_PG", 0, SHG_WEAPONS, SHK_TEXT, "45%", 0, 0, "Accuracy: plasma gun" },
	{ "weaponStats_RG", 0, SHG_WEAPONS, SHK_TEXT, "45%", 0, 0, "Accuracy: railgun" },
	{ "weaponStats_MG_icon", 0, SHG_WEAPONS, SHK_ICON, "", 16, 16, "Icon: machinegun" },
	{ "weaponStats_SG_icon", 0, SHG_WEAPONS, SHK_ICON, "", 16, 16, "Icon: shotgun" },
	{ "weaponStats_GL_icon", 0, SHG_WEAPONS, SHK_ICON, "", 16, 16, "Icon: grenade launcher" },
	{ "weaponStats_RL_icon", 0, SHG_WEAPONS, SHK_ICON, "", 16, 16, "Icon: rocket launcher" },
	{ "weaponStats_LG_icon", 0, SHG_WEAPONS, SHK_ICON, "", 16, 16, "Icon: lightning gun" },
	{ "weaponStats_PG_icon", 0, SHG_WEAPONS, SHK_ICON, "", 16, 16, "Icon: plasma gun" },
	{ "weaponStats_RG_icon", 0, SHG_WEAPONS, SHK_ICON, "", 16, 16, "Icon: railgun" },
	{ "tempAcc_current", 0, SHG_WEAPONS, SHK_TEXT, "45%", 0, 0, "Lightning accuracy of the last shots" },
	{ "tempAcc_icon", 0, SHG_WEAPONS, SHK_ICON, "", 16, 16, "Icon of the lightning accuracy" },

	{ "player_name", 0, SHG_PLAYER, SHK_TEXT, "PlayerName", 0, 0, "Name of the player you see through" },
	{ "PlayerSpeed", 0, SHG_PLAYER, SHK_TEXT, "320ups", 0, 0, "Speed" },
	{ "FPS", 0, SHG_PLAYER, SHK_TEXT, "125fps", 0, 0, "Frames per second" },
	{ "NetGraph", 0, SHG_PLAYER, SHK_ICON, "", 48, 48, "Lagometer" },
	{ "NetGraphPing", 0, SHG_PLAYER, SHK_TEXT, "25 ms", 0, 0, "Ping" },
	{ "LocalTime", 0, SHG_PLAYER, SHK_TEXT, "12:45", 0, 0, "Real time" },
	{ "LocalDate", 0, SHG_PLAYER, SHK_TEXT, "25.11.2026", 0, 0, "Date" },
	{ "Location", 0, SHG_PLAYER, SHK_TEXT, "Red Armor", 0, 0, "Place on the map" },
	{ "TargetName", 0, SHG_PLAYER, SHK_TEXT, "PlayerName", 0, 0, "Player under the crosshair" },
	{ "AttackerName", 0, SHG_PLAYER, SHK_TEXT, "Attacker", 0, 0, "Who hit you last" },
	{ "AttackerIcon", 0, SHG_PLAYER, SHK_ICON, "", 32, 32, "Who hit you last" },
	{ "playerStats_DG", 0, SHG_PLAYER, SHK_TEXT, "1250", 0, 0, "Damage given" },
	{ "playerStats_DR", 0, SHG_PLAYER, SHK_TEXT, "1250", 0, 0, "Damage received" },
	{ "playerStats_DG_icon", 0, SHG_PLAYER, SHK_ICON, "", 16, 16, "Icon of the damage given" },
	{ "playerStats_DR_icon", 0, SHG_PLAYER, SHK_ICON, "", 16, 16, "Icon of the damage received" },
	{ "playerStats_damageRatio", 0, SHG_PLAYER, SHK_TEXT, "1.25", 0, 0, "Damage given to received" },
	{ "keydown_back", 0, SHG_PLAYER, SHK_NONE, "", 0, 0, "" },
	{ "keydown_crouch", 0, SHG_PLAYER, SHK_NONE, "", 0, 0, "" },
	{ "keydown_forward", 0, SHG_PLAYER, SHK_NONE, "", 0, 0, "" },
	{ "keydown_jump", 0, SHG_PLAYER, SHK_NONE, "", 0, 0, "" },
	{ "keydown_left", 0, SHG_PLAYER, SHK_NONE, "", 0, 0, "" },
	{ "keydown_right", 0, SHG_PLAYER, SHK_NONE, "", 0, 0, "" },
	{ "keyup_back", 0, SHG_PLAYER, SHK_NONE, "", 0, 0, "" },
	{ "keyup_crouch", 0, SHG_PLAYER, SHK_NONE, "", 0, 0, "" },
	{ "keyup_forward", 0, SHG_PLAYER, SHK_NONE, "", 0, 0, "" },
	{ "keyup_jump", 0, SHG_PLAYER, SHK_NONE, "", 0, 0, "" },
	{ "keyup_left", 0, SHG_PLAYER, SHK_NONE, "", 0, 0, "" },
	{ "keyup_right", 0, SHG_PLAYER, SHK_NONE, "", 0, 0, "" },

	{ "FollowMessage", 0, SHG_SPECTATOR, SHK_TEXT, "Following PlayerName", 0, 0, "Who you follow" },
	{ "SpecMessage", 0, SHG_SPECTATOR, SHK_TEXT, "SPECTATOR", 0, 0, "Spectator" },
	{ "Spectators", 0, SHG_SPECTATOR, SHK_TEXT, "Spectator1", 100, 60, "Who watches you" },
	{ "Spectator_ItemSpawns", 0, SHG_SPECTATOR, SHK_LIST, "12:45", 120, 24, "Item timers" },
	{ "Spectator_ItemSpawnsRed", 0, SHG_SPECTATOR, SHK_LIST, "12:45", 120, 24, "Item timers, red side" },
	{ "Spectator_ItemSpawnsBlue", 0, SHG_SPECTATOR, SHK_LIST, "12:45", 120, 24, "Item timers, blue side" },
	{ "Spectator_ItemPickups%d", 8, SHG_SPECTATOR, SHK_LIST, "12:45 Player", 140, 12, "Item pickups" },
	{ "itemtimers%d_icons", 4, SHG_SPECTATOR, SHK_NONE, "", 0, 0, "" },
	{ "itemtimers%d_times", 4, SHG_SPECTATOR, SHK_NONE, "", 0, 0, "" },
	{ "multiview", 0, SHG_SPECTATOR, SHK_NONE, "", 0, 0, "" },

	{ "PreDecorate", 0, SHG_DECOR, SHK_DECOR, "Text", 64, 32, "Picture, box or text under the HUD" },
	{ "PostDecorate", 0, SHG_DECOR, SHK_DECOR, "Text", 64, 32, "Picture, box or text over the HUD" },
	{ "grid", 0, SHG_DECOR, SHK_GRID, "", 10, 10, "Grid" },
};

shudElemInfo_t shm_elems[SHM_MAX_ELEMS];
int            shm_numElems;

static void SHM_Append(const shmRow_t* row, const char* name)
{
	shudElemInfo_t* e;

	if (shm_numElems >= SHM_MAX_ELEMS)
	{
		return;
	}
	e = &shm_elems[shm_numElems++];
	Q_strncpyz(e->name, name, sizeof(e->name));
	e->group = row->group;
	e->kind = row->kind;
	e->sample = row->sample;
	e->w = row->w;
	e->h = row->h;
	e->help = row->help;
}

void SHM_Init(void)
{
	int i;
	int n;

	if (shm_numElems)
	{
		return;
	}
	for (i = 0; i < (int)(sizeof(shm_rows) / sizeof(shm_rows[0])); i++)
	{
		if (!shm_rows[i].count)
		{
			SHM_Append(&shm_rows[i], shm_rows[i].name);
			continue;
		}
		for (n = 1; n <= shm_rows[i].count; n++)
		{
			SHM_Append(&shm_rows[i], va((char*)shm_rows[i].name, n));
		}
	}
}

static qboolean SHM_Same(const char* name, const char* s, int len)
{
	/* most differ in the first character already; | 32 makes letters lower case */
	if (!len || (name[0] | 32) != (s[0] | 32))
	{
		return qfalse;
	}
	return ((int)strlen(name) == len && !Q_stricmpn(name, s, len)) ? qtrue : qfalse;
}

int SHM_FindElem(const char* name, int len)
{
	int i;

	for (i = 0; i < shm_numElems; i++)
	{
		if (SHM_Same(shm_elems[i].name, name, len))
		{
			return i;
		}
	}
	return -1;
}

int SHM_FindProp(const char* name, int len)
{
	int i;

	for (i = 0; i < SHP_COUNT; i++)
	{
		if (SHM_Same(shm_props[i].name, name, len))
		{
			return i;
		}
	}
	return -1;
}

qboolean SHM_MultiAllowed(int elem)
{
	if (elem < 0)
	{
		return qfalse;
	}
	return (shm_elems[elem].kind == SHK_DECOR || shm_elems[elem].kind == SHK_DEFAULT) ? qtrue : qfalse;
}
