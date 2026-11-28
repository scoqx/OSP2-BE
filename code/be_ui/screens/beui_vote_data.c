/*
===========================================================================
beui_vote_data.c - votes the servers understand

From the server sources: OSP - osp_voteTable and OSP_Vote_Parse (the masks of
modes are its own), qalive - Cmd_CallVote_f, ruthless - the classic vote menu
(VF_*), baseq3 - retail Cmd_CallVote_f.
map, clientkick / kick are on the home page and not here.
===========================================================================
*/

#include "../beui_local.h"
#include "beui_vote.h"

/* g_voteFlags of qalive (bg_public.h there): a set bit forbids */
#define QVF_MAP_RESTART   0x0002
#define QVF_NEXTMAP       0x0004
#define QVF_GAMETYPE      0x0008
#define QVF_TIMELIMIT     0x0020
#define QVF_FRAGLIMIT     0x0040
#define QVF_SHUFFLE       0x0080
#define QVF_TEAMSIZE      0x0100
#define QVF_COINTOSS      0x0200
#define QVF_LOADOUTS      0x0400
#define QVF_AMMO          0x1000
#define QVF_TIMERS        0x2000
#define QVF_WEAPRESPAWN   0x4000

const char* const bvo_sectionNames[BVS_COUNT] =
{
	"Map", "Match", "Mode", "Gameplay", "Items", "Players", "Client", "Custom"
};

static const char* const bvo_onOffValues[]  = { "OFF", "ON" };
static const char* const bvo_onOffNames[]   = { "Off", "On" };
static const char* const bvo_ammoValues[]   = { "WEAP", "GLOBAL" };
static const char* const bvo_ammoNames[]    = { "Per weapon", "Global" };
static const char* const bvo_coinValues[]   = { "heads", "tails" };
static const char* const bvo_coinNames[]    = { "Heads", "Tails" };
static const char* const bvo_overValues[]   = { "0", "1", "2", "3" };
static const char* const bvo_overNames[]    = { "Sudden death", "Overtime", "None", "Tie-timed" };
static const char* const bvo_powValues[]    = { "60", "90", "120" };

#define BV_ACT(s, l, c, p, m, b, f, t)                 { s, BVT_ACTION, l, c, p, m, b, f, 0, 0, 0, 0, NULL, NULL, 0, NULL, NULL, t }
#define BV_TGL(s, l, c, p, m, b, f, key, cv, t)        { s, BVT_TOGGLE, l, c, p, m, b, f, 0, 0, 0, 0, NULL, NULL, 0, key, cv, t }
#define BV_NUM(s, l, c, p, m, b, f, mn, mx, st, d, key, cv, t) { s, BVT_NUMBER, l, c, p, m, b, f, mn, mx, st, d, NULL, NULL, 0, key, cv, t }
#define BV_LST(s, l, c, p, m, b, f, v, n, key, cv, t)  { s, BVT_LIST, l, c, p, m, b, f, 0, 0, 0, 0, v, n, ARRAY_LEN(v), key, cv, t }
#define BV_CVL(s, l, c, p, b, f, key, cv, t)           { s, BVT_CVARLIST, l, c, p, 0, b, f, 0, 0, 0, 0, NULL, NULL, 0, key, cv, t }
#define BV_PLR(s, l, c, p, m, b, t)                    { s, BVT_PLAYER, l, c, p, m, b, 0, 0, 0, 0, 0, NULL, NULL, 0, NULL, NULL, t }

#define G_FFA   (1 << GT_FFA)
#define G_1V1   (1 << GT_TOURNAMENT)
#define G_TDM   (1 << GT_TEAM)
#define G_CTF   (1 << GT_CTF)
#define G_CA    (1 << GT_CA)
#define G_TEAMS (G_TDM | G_CTF | G_CA)
#define G_NOCA  (G_FFA | G_1V1 | G_TDM | G_CTF)

#define B3  BVP_BASEQ3
#define OS  BVP_OSP
#define QL  BVP_QL
#define RU  BVP_RUTHLESS

const bvoVote_t bvo_votes[] =
{
	/* ---- map ---- */
	BV_ACT(BVS_MAP, "Next map", "nextmap", B3 | OS, 0, 0, 0, "Goes on to the next map of the server."),
	BV_ACT(BVS_MAP, "Next map", "nextmap", QL, 0, QVF_NEXTMAP, 0, "Goes on to the next map of the server."),
	BV_ACT(BVS_MAP, "Next map", "nextmap", RU, 0, VF_nextmap, 0, "Goes on to the next map of the server."),
	BV_ACT(BVS_MAP, "Restart", "map_restart", B3 | OS, 0, 0, 0, "Starts this map again."),
	BV_ACT(BVS_MAP, "Restart", "map_restart", QL, 0, QVF_MAP_RESTART, 0, "Starts this map again."),
	BV_ACT(BVS_MAP, "Restart", "map_restart", RU, 0, VF_map_restart, 0, "Starts this map again."),

	/* ---- match ---- */
	BV_NUM(BVS_MATCH, "Time limit", "timelimit", B3 | OS, 0, 0, BVF_QUICK, 0, 60, 5, 15, "timelimit", "timelimit", "Minutes. 0 - no limit."),
	BV_NUM(BVS_MATCH, "Time limit", "timelimit", QL, 0, QVF_TIMELIMIT, BVF_QUICK, 0, 60, 5, 15, "timelimit", "timelimit", "Minutes. 0 - no limit."),
	BV_CVL(BVS_MATCH, "Time limit", "timelimit", RU, VF_timelimit, BVF_QUICK, "timelimit", "ui_voteTimelimits", "Minutes. 0 - no limit."),
	BV_NUM(BVS_MATCH, "Frag limit", "fraglimit", B3, 0, 0, BVF_QUICK, 0, 200, 5, 30, "fraglimit", "fraglimit", "The match ends at this score. 0 - no limit."),
	BV_NUM(BVS_MATCH, "Frag limit", "fraglimit", OS, G_NOCA, 0, BVF_QUICK, 0, 200, 5, 30, "fraglimit", "fraglimit", "The match ends at this score. 0 - no limit."),
	BV_NUM(BVS_MATCH, "Frag limit", "fraglimit", QL, 0, QVF_FRAGLIMIT, BVF_QUICK, 0, 200, 5, 30, "fraglimit", "fraglimit", "The match ends at this score. 0 - no limit."),
	BV_CVL(BVS_MATCH, "Frag limit", "fraglimit", RU, VF_fraglimit, BVF_QUICK, "fraglimit", "ui_voteFraglimits", "The match ends at this score. 0 - no limit."),
	BV_NUM(BVS_MATCH, "Capture limit", "capturelimit", OS, G_CTF, 0, BVF_QUICK, 0, 50, 1, 8, "capturelimit", "capturelimit", "0 - no limit."),
	BV_NUM(BVS_MATCH, "Round limit", "roundlimit", OS, G_CA, 0, BVF_QUICK, 1, 50, 1, 7, NULL, "roundlimit", "Rounds a team needs to win."),
	BV_LST(BVS_MATCH, "Overtime", "overtime", OS, G_NOCA, 0, 0, bvo_overValues, bvo_overNames, NULL, "match_overtime", "What happens when the time is up and the score is equal."),
	BV_TGL(BVS_MATCH, "Warmup", "g_doWarmup", B3, 0, 0, BVF_QUICK, "g_doWarmup", "g_doWarmup", "Warmup before the match."),
	BV_TGL(BVS_MATCH, "Warmup", "g_doWarmup", RU, 0, VF_g_doWarmup, BVF_QUICK, "g_doWarmup", "g_doWarmup", "Warmup before the match."),
	BV_TGL(BVS_MATCH, "Friendly fire", "teamdamage", OS, G_TEAMS, 0, 0, NULL, "g_friendlyFire", "Teammates can hurt each other."),
	BV_NUM(BVS_MATCH, "Team size", "teamsize", QL, G_TEAMS | G_FFA, QVF_TEAMSIZE, BVF_QUICK, 0, 16, 1, 4, "teamsize", "teamsize", "Players in a team. 0 - no limit."),
	BV_ACT(BVS_MATCH, "Shuffle teams", "shuffle", QL, 0, QVF_SHUFFLE, BVF_WARMUP, "Mixes the teams by skill. Only during the warmup."),
	BV_ACT(BVS_MATCH, "Shuffle teams", "shuffle", RU, 0, VF_shuffle, 0, "Mixes the teams."),
	BV_LST(BVS_MATCH, "Coin toss", "cointoss", QL, 0, QVF_COINTOSS, 0, bvo_coinValues, bvo_coinNames, NULL, NULL, "The server tosses a coin."),
	BV_NUM(BVS_MATCH, "Random number", "random", QL, 0, QVF_COINTOSS, 0, 2, 100, 1, 10, NULL, NULL, "The server picks a number from 1 to this one."),
	BV_TGL(BVS_MATCH, "Mute spectators", "mutespecs", OS, 0, 0, 0, NULL, "match_mutespecs", "Players do not see the chat of spectators."),
	BV_TGL(BVS_MATCH, "Captain commands", "allcaptain", OS, G_TEAMS, 0, 0, NULL, "team_allcaptain", "All players have the commands of a captain."),

	/* ---- mode ---- */
	BV_ACT(BVS_MODE, "Free For All", "setffa", OS, 0, 0, BVF_OSPMAP, NULL),
	BV_ACT(BVS_MODE, "1v1", "set1v1", OS, 0, 0, BVF_OSPMAP, NULL),
	BV_ACT(BVS_MODE, "Team Deathmatch", "settdm", OS, 0, 0, BVF_OSPMAP, NULL),
	BV_ACT(BVS_MODE, "ClanBase TDM", "clanbase", OS, 0, 0, BVF_OSPMAP, NULL),
	BV_ACT(BVS_MODE, "Capture The Flag", "setctf", OS, 0, 0, BVF_OSPMAP, NULL),
	BV_ACT(BVS_MODE, "Clan Arena", "setca", OS, 0, 0, BVF_OSPMAP, NULL),
	BV_ACT(BVS_MODE, "Freeze Tag", "setft", OS, 0, 0, BVF_OSPMAP, NULL),
	BV_ACT(BVS_MODE, "Freeze Vanilla", "setftv", OS, 0, 0, BVF_OSPMAP, NULL),
	BV_ACT(BVS_MODE, "Free For All", "g_gametype 0", B3, 0, 0, 0, NULL),
	BV_ACT(BVS_MODE, "Tournament 1v1", "g_gametype 1", B3, 0, 0, 0, NULL),
	BV_ACT(BVS_MODE, "Team Deathmatch", "g_gametype 3", B3, 0, 0, 0, NULL),
	BV_ACT(BVS_MODE, "Capture The Flag", "g_gametype 4", B3, 0, 0, 0, NULL),
	BV_ACT(BVS_MODE, "Free For All", "g_gametype 0", QL, 0, QVF_GAMETYPE, 0, NULL),
	BV_ACT(BVS_MODE, "Duel", "g_gametype 1", QL, 0, QVF_GAMETYPE, 0, NULL),
	BV_ACT(BVS_MODE, "Race", "g_gametype 2", QL, 0, QVF_GAMETYPE, 0, NULL),
	BV_ACT(BVS_MODE, "Team Deathmatch", "g_gametype 3", QL, 0, QVF_GAMETYPE, 0, NULL),
	BV_ACT(BVS_MODE, "Clan Arena", "g_gametype 4", QL, 0, QVF_GAMETYPE, 0, NULL),
	BV_ACT(BVS_MODE, "Capture The Flag", "g_gametype 5", QL, 0, QVF_GAMETYPE, 0, NULL),
	BV_ACT(BVS_MODE, "One Flag CTF", "g_gametype 6", QL, 0, QVF_GAMETYPE, 0, NULL),
	BV_ACT(BVS_MODE, "Overload", "g_gametype 7", QL, 0, QVF_GAMETYPE, 0, NULL),
	BV_ACT(BVS_MODE, "Harvester", "g_gametype 8", QL, 0, QVF_GAMETYPE, 0, NULL),
	BV_ACT(BVS_MODE, "Freeze Tag", "g_gametype 9", QL, 0, QVF_GAMETYPE, 0, NULL),
	BV_ACT(BVS_MODE, "Domination", "g_gametype 10", QL, 0, QVF_GAMETYPE, 0, NULL),
	BV_ACT(BVS_MODE, "Attack & Defend", "g_gametype 11", QL, 0, QVF_GAMETYPE, 0, NULL),
	BV_ACT(BVS_MODE, "Red Rover", "g_gametype 12", QL, 0, QVF_GAMETYPE, 0, NULL),
	/* ruthless: also filtered by g_voteGametypes */
	BV_ACT(BVS_MODE, "Free For All", "g_gametype 0", RU, 0, VF_g_gametype, 0, NULL),
	BV_ACT(BVS_MODE, "Tournament", "g_gametype 1", RU, 0, VF_g_gametype, 0, NULL),
	BV_ACT(BVS_MODE, "Team Deathmatch", "g_gametype 3", RU, 0, VF_g_gametype, 0, NULL),
	BV_ACT(BVS_MODE, "Capture The Flag", "g_gametype 4", RU, 0, VF_g_gametype, 0, NULL),
	BV_ACT(BVS_MODE, "One Flag Capture", "g_gametype 5", RU, 0, VF_g_gametype, 0, NULL),
	BV_ACT(BVS_MODE, "Overload", "g_gametype 6", RU, 0, VF_g_gametype, 0, NULL),
	BV_ACT(BVS_MODE, "Harvester", "g_gametype 7", RU, 0, VF_g_gametype, 0, NULL),
	BV_ACT(BVS_MODE, "Elimination", "g_gametype 8", RU, 0, VF_g_gametype, 0, NULL),
	BV_ACT(BVS_MODE, "CTF Elimination", "g_gametype 9", RU, 0, VF_g_gametype, 0, NULL),
	BV_ACT(BVS_MODE, "Last Man Standing", "g_gametype 10", RU, 0, VF_g_gametype, 0, NULL),
	BV_TGL(BVS_MODE, "Promode", "promode", RU, 0, VF_promode, BVF_QUICK, NULL, "ui_voteModePromode", "Faster CPM movement and weapons."),
	BV_TGL(BVS_MODE, "Instagib", "instagib", RU, 0, VF_instagib, BVF_QUICK, NULL, "ui_voteModeInstagib", "Railgun only, one hit kills."),
	BV_TGL(BVS_MODE, "Quad", "quad", RU, 0, VF_quad, 0, NULL, "ui_voteModeQuad", NULL),
	BV_TGL(BVS_MODE, "Freeze", "freeze", RU, 0, VF_freeze, 0, NULL, "ui_voteModeFreeze", NULL),
	BV_TGL(BVS_MODE, "Aim", "aim", RU, 0, VF_aim, 0, NULL, "ui_voteModeAim", NULL),

	/* ---- gameplay ---- */
	BV_TGL(BVS_GAMEPLAY, "Instagib", "instagib", OS, 0, 0, BVF_QUICK, NULL, "match_instagib", "Railgun only, one hit kills."),
	BV_NUM(BVS_GAMEPLAY, "Instagib reload", "reload", OS, 0, 0, 0, 100, 5000, 100, 1500, NULL, "instagib_reload", "Reload time of the railgun in instagib, milliseconds."),
	BV_TGL(BVS_GAMEPLAY, "Promode", "promode", OS, 0, 0, BVF_QUICK, NULL, "server_promode", "Faster CPM movement and weapons."),
	BV_TGL(BVS_GAMEPLAY, "CQ3", "cq3", OS, 0, 0, 0, NULL, "server_cq3", "CQ3 weapons and movement."),
	BV_TGL(BVS_GAMEPLAY, "Fast rail", "fastrail", OS, 0, 0, 0, NULL, "server_fastrail", "CPM: faster switch from the railgun."),
	BV_TGL(BVS_GAMEPLAY, "Lightning cooldown", "lgcooldown", OS, 0, 0, 0, NULL, "server_lgcooldown", "CPM: delay after the lightning gun."),
	BV_NUM(BVS_GAMEPLAY, "Weapon respawn", "weaponrespawn", OS, G_NOCA, 0, 0, 1, 60, 1, 5, NULL, NULL, "Seconds until a taken weapon is back."),
	BV_NUM(BVS_GAMEPLAY, "Weapon respawn", "weaprespawn", QL, 0, QVF_WEAPRESPAWN, 0, 1, 60, 1, 5, NULL, NULL, "Seconds until a taken weapon is back."),
	BV_NUM(BVS_GAMEPLAY, "Force respawn", "respawn", OS, 0, 0, 0, 1, 60, 1, 10, NULL, "g_forcerespawn", "Seconds until a dead player respawns by himself."),
	BV_LST(BVS_GAMEPLAY, "Powerup respawn", "poweruprespawn", OS, G_NOCA, 0, 0, bvo_powValues, bvo_powValues, NULL, "match_poweruprespawn", "Seconds. CPM only."),
	BV_NUM(BVS_GAMEPLAY, "Machinegun damage", "mg_damage", OS, 0, 0, 0, 1, 10, 1, 7, NULL, NULL, "Damage of one bullet."),
	BV_NUM(BVS_GAMEPLAY, "Machinegun ammo", "mg_startammo", OS, 0, 0, 0, 0, 500, 25, 100, NULL, "start_bullets", "Bullets of a spawning player."),
	BV_TGL(BVS_GAMEPLAY, "Falling damage", "fallingdamage", OS, 0, 0, 0, NULL, NULL, "Falling from a height hurts."),
	BV_TGL(BVS_GAMEPLAY, "Damage through floors", "thrufloors", OS, 0, 0, 0, NULL, "server_thrufloors", "Splash damage goes through thin floors and walls."),
	BV_TGL(BVS_GAMEPLAY, "Grappling hook", "hook", OS, 0, 0, 0, NULL, "hook_enable", "Players have the grappling hook."),
	BV_TGL(BVS_GAMEPLAY, "Drop items", "dropitems", OS, G_TEAMS & ~G_CA, 0, 0, NULL, "match_dropitems", "Players can drop weapons and ammo (/drop)."),
	BV_TGL(BVS_GAMEPLAY, "Armor stripping", "armordamage", OS, G_CA, 0, 0, NULL, "team_armordamage", "Your own weapons take your armor."),
	BV_TGL(BVS_GAMEPLAY, "Respawn each round", "startrespawn", OS, G_CA, 0, 0, NULL, "match_carespawn", "Players are respawned when a round starts."),
	BV_TGL(BVS_GAMEPLAY, "Fire in warmup", "warmupfire", OS, G_CA, 0, 0, NULL, "match_cawarmupfire", "Players can shoot before the round."),
	BV_LST(BVS_GAMEPLAY, "Loadouts", "loadouts", QL, 0, QVF_LOADOUTS, BVF_WARMUP, bvo_onOffValues, bvo_onOffNames, NULL, NULL, "Players choose their weapons. Only during the warmup."),
	BV_LST(BVS_GAMEPLAY, "Ammo", "ammo", QL, 0, QVF_AMMO, BVF_WARMUP, bvo_ammoValues, bvo_ammoNames, NULL, NULL, "Ammo boxes for one weapon or for all. Only during the warmup."),
	BV_LST(BVS_GAMEPLAY, "Item timers", "timers", QL, 0, QVF_TIMERS, BVF_WARMUP, bvo_onOffValues, bvo_onOffNames, NULL, NULL, "Timers over the items. Only during the warmup."),

	/* ---- items (OSP) ---- */
	BV_TGL(BVS_ITEMS, "Quad Damage", "quad", OS, G_NOCA, 0, 0, NULL, NULL, NULL),
	BV_TGL(BVS_ITEMS, "Battle Suit", "bsuit", OS, G_NOCA, 0, 0, NULL, NULL, NULL),
	BV_TGL(BVS_ITEMS, "Regeneration", "regen", OS, G_NOCA, 0, 0, NULL, NULL, NULL),
	BV_TGL(BVS_ITEMS, "Invisibility", "invis", OS, G_NOCA, 0, 0, NULL, NULL, NULL),
	BV_TGL(BVS_ITEMS, "BFG", "bfg", OS, G_NOCA, 0, 0, NULL, NULL, NULL),
	BV_TGL(BVS_ITEMS, "Medkit", "medkit", OS, G_NOCA, 0, 0, NULL, NULL, NULL),
	BV_TGL(BVS_ITEMS, "Teleporter", "teleporter", OS, G_NOCA, 0, 0, NULL, NULL, NULL),

	/* ---- players (OSP) ---- */
	BV_PLR(BVS_PLAYERS, "Make referee", "referee", OS, 0, 0, "The player gets the referee commands."),
	BV_PLR(BVS_PLAYERS, "Remove referee", "unreferee", OS, 0, 0, "The player loses the referee commands."),

	/* ---- client settings (OSP) ---- */
	BV_TGL(BVS_CLIENT, "Enhanced sampling", "pmove", OS, 0, 0, 0, NULL, "pmove_fixed", "pmove_fixed: movement does not depend on the fps."),
	BV_TGL(BVS_CLIENT, "FPS cap 125", "capfps", OS, 0, 0, 0, NULL, NULL, "Limits the fps of the players to 125."),
	BV_NUM(BVS_CLIENT, "Max packets, least", "maxpackets_min", OS, 0, 0, 0, 15, 30, 5, 30, NULL, "server_maxpacketsmin", "Smallest allowed cl_maxpackets."),
	BV_NUM(BVS_CLIENT, "Max packets, most", "maxpackets_max", OS, 0, 0, 0, 30, 125, 5, 125, NULL, "server_maxpacketsmax", "Biggest allowed cl_maxpackets."),
	BV_NUM(BVS_CLIENT, "Timenudge, least", "timenudge_min", OS, 0, 0, 0, -200, 0, 10, -20, NULL, "server_timenudgemin", "Smallest allowed cl_timenudge."),
	BV_NUM(BVS_CLIENT, "Timenudge, most", "timenudge_max", OS, 0, 0, 0, -200, 500, 10, 20, NULL, "server_timenudgemax", "Biggest allowed cl_timenudge."),
	BV_TGL(BVS_CLIENT, "Alternative graphics", "altgraphics", OS, 0, 0, 0, NULL, NULL, "Players may use alternative weapon graphics."),
	BV_TGL(BVS_CLIENT, "OSP HUD", "osphud", OS, 0, 0, 0, NULL, NULL, "Players may use cg_enableOSPHUD."),
	BV_TGL(BVS_CLIENT, "Hide the timer", "notimer", OS, 0, 0, 0, NULL, NULL, "The match timer is not drawn."),
};

const int bvo_numVotes = ARRAY_LEN(bvo_votes);
