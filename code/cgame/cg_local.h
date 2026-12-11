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
#ifndef CG_LOCAL_H
#define CG_LOCAL_H
#include "../qcommon/q_shared.h"
#include "tr_types.h"
#include "../game/bg_public.h"
#include "../game/bg_pmove_ql.h"
#include "../game/bg_cgazprobe.h"
#include "cg_public.h"
#include "../qcommon/beinfo_colors.h"

#ifdef __cplusplus
extern "C" {
#endif



// The entire cgame module is unloaded and reloaded on each level change,
// so there is NO persistant data between levels on the client side.
// If you absolutely need something stored, it can either be kept
// by the server in the server stored userinfos, or stashed in a cvar.
#define BERUN (be_run.integer & 1)

#define POWERUP_BLINKS      5

#define POWERUP_BLINK_TIME  1000
#define FADE_TIME           200
#define PULSE_TIME          200
#define DAMAGE_DEFLECT_TIME 100
#define DAMAGE_RETURN_TIME  400
#define CG_HEALTH_BLINK_MSEC       400
#define CG_HEALTH_BLINK_PHASE_MSEC 133
#define CG_ALLY_BS_TINFO_INTERVAL_MS 1000

#define CG_HEALTH_BAND_FULL  0
#define CG_HEALTH_BAND_MID   1
#define CG_HEALTH_BAND_LOW   2
#define DAMAGE_TIME         500
#define LAND_DEFLECT_TIME   150
#define LAND_RETURN_TIME    300
#define STEP_TIME           200
#define DUCK_TIME           100
#define PAIN_TWITCH_TIME    200
#define WEAPON_SELECT_TIME  1400
#define ITEM_SCALEUP_TIME   1000
#define ITEM_BLOB_TIME      200
#define MUZZLE_FLASH_TIME   20
#define SINK_TIME           1000        // time for fragments to sink into ground before going away
#define ATTACKER_HEAD_TIME  10000
#define REWARD_TIME         3000

#define CG_MEDAL_TYPE_COUNT     6
#define CG_MEDAL_FRAME_COUNT    48
	
/* Own hitscan hit prediction (cg_unlagged.c); the server turns it on through CS 910 */
#define CG_PREDICT_HITSCAN

/*
CG_DEBUG_SERVER: the cg_debugServer cvar and its console logs. Only in a debug
build (cmake -DOSP2BE_DEBUG=ON, or build.cmd debug); a release build has neither
the cvar nor the code.
*/
	
typedef struct
{
	qhandle_t   shader;
	vec4_t      frameTc[CG_MEDAL_FRAME_COUNT];
} cgMedalAtlas_t;

#define PULSE_SCALE         1.5         // amount to scale up the icons when activating

#define MAX_STEP_CHANGE     32
#define MAX_SELWHEEL_ELEMENTS 10

#define MAX_VERTS_ON_POLY   10
#define MAX_MARK_POLYS      10240       // x20 for cg_gibs 2

#define STAT_MINUS          10  // num frame for '-' stats digit

#define ICON_SIZE           48
#define Q3_CHAR_WIDTH       32
#define Q3_CHAR_HEIGHT      48
#define TEXT_ICON_SPACE     4

#define TEAMCHAT_WIDTH      80
#define TEAMCHAT_HEIGHT     8

#define BE_CHAT_HISTORY_LINES   512
#define BE_CHAT_LINE_CHARS      (MAX_SAY_TEXT + 64)

#define BE_CHAT_MSG_SAY         0
#define BE_CHAT_MSG_TEAM        1
#define BE_CHAT_MSG_TELL        2
#define BE_CHAT_MSG_OTHER       3

typedef struct
{
	char    text[BE_CHAT_LINE_CHARS];
	int     senderClientNum;
	int     repeat;
	int     addTime;
	int     msgKind;
} beChatHistoryLine_t;

typedef struct
{
	beChatHistoryLine_t lines[BE_CHAT_HISTORY_LINES];
	int                 writeIndex;
	int                 count;
} beChatHistory_t;

typedef struct
{
	char    buffer[MAX_SAY_TEXT];
	int     cursor;
	int     scroll;
	int     widthInChars;
} beChatInput_t;

typedef struct
{
	float charW;
	float charH;
	float pad;
	float inputRowH;
	float inputRowBit4Y;
	float sbW;
	float sbGap;
	float sbHitPad;
	float sbBorder;
	float cursorW;
	float cursorH;
	float emojiBtnPad;
	float emojiBtnHitPad;
	float emojiBtnSize;
	float emojiPanelPad;
	float emojiWinPad;
	float emojiPreviewGap;
	float emojiTipPad;
	float helpBtnSize;
} beChatWindowMetrics_t;

#define BECHAT_CHAR_W            (cgs.beChatMetrics.charW)
#define BECHAT_CHAR_H            (cgs.beChatMetrics.charH)
#define BECHAT_PAD               (cgs.beChatMetrics.pad)
#define BECHAT_INPUT_ROW_H       (cgs.beChatMetrics.inputRowH)
#define BECHAT_INPUT_ROW_BIT4_Y  (cgs.beChatMetrics.inputRowBit4Y)
#define BECHAT_SB_W              (cgs.beChatMetrics.sbW)
#define BECHAT_SB_GAP            (cgs.beChatMetrics.sbGap)
#define BECHAT_SB_HIT_PAD        (cgs.beChatMetrics.sbHitPad)
#define BECHAT_SB_BORDER         (cgs.beChatMetrics.sbBorder)
#define BECHAT_CURSOR_W          (cgs.beChatMetrics.cursorW)
#define BECHAT_CURSOR_H          (cgs.beChatMetrics.cursorH)
#define BECHAT_EMOJI_BTN_PAD     (cgs.beChatMetrics.emojiBtnPad)
#define BECHAT_EMOJI_BTN_HIT_PAD (cgs.beChatMetrics.emojiBtnHitPad)
#define BECHAT_EMOJI_BTN_SIZE    (cgs.beChatMetrics.emojiBtnSize)
#define BECHAT_EMOJI_PANEL_PAD   (cgs.beChatMetrics.emojiPanelPad)
#define BECHAT_EMOJI_WIN_PAD     (cgs.beChatMetrics.emojiWinPad)
#define BECHAT_EMOJI_PREVIEW_GAP (cgs.beChatMetrics.emojiPreviewGap)
#define BECHAT_EMOJI_TIP_PAD     (cgs.beChatMetrics.emojiTipPad)
#define BECHAT_HELP_BTN_SIZE     (cgs.beChatMetrics.helpBtnSize)

// very large characters
#define GIANT_WIDTH         32
#define GIANT_HEIGHT        48

#define NUM_CROSSHAIRS      80
#define NUM_DECORS          33

#define TEAM_OVERLAY_MAXNAME_WIDTH  12
#define TEAM_OVERLAY_MAXLOCATION_WIDTH  16

#define DEFAULT_MODEL           "sarge"

#define DEFAULT_TEAM_MODEL      "sarge"
#define DEFAULT_TEAM_HEAD       "sarge"

#define DEFAULT_REDTEAM_NAME        "Stroggs"
#define DEFAULT_BLUETEAM_NAME       "Pagans"

#define MAX_ALT_SHADERS 16

#define CG_FRIENDS_WALLHACK_FOE           1
#define CG_FRIENDS_WALLHACK_TEAM_INDICATOR 2
#define CG_FRIENDS_WALLHACK_GLOBAL_POS    4

/* cg_drawFriend: low bits 0/1/2 mode; bit 4 = show selected markers for spectators */
#define CG_DRAW_FRIEND_SPECTATOR 4
#define CG_DrawFriendMode()     (cg_drawFriend.integer & ~CG_DRAW_FRIEND_SPECTATOR)
#define CG_DrawFriendForSpecs() ((cg_drawFriend.integer & CG_DRAW_FRIEND_SPECTATOR) != 0)

/* cg_playerXray: bit 1 teammates, bit 2 model colors, bit 4 bright weapons, bit 8 spect/demo all players,
   bit 16 enemies (spect/demo follow or sv_cheats 1) */
#define CG_PLAYER_XRAY_TEAM      1
#define CG_PLAYER_XRAY_SPECTATOR 8
#define CG_PLAYER_XRAY_ENEMIES   16

#define DRAW_REWARDS_NOICON (1 << 1)
#define DRAW_REWARDS_NOSPRITE (1 << 2)
#define DRAW_REWARDS_NOSOUND (1 << 3)

#define MIN(a,b) (((a) < (b)) ? (a) : (b))
#define MAX(a,b) (((a) > (b)) ? (a) : (b))

#define CH_TEAM_CROSSHAIR_HEALTH_VALUES 1
#define CH_TEAM_CROSSHAIR_HEALTH_BAR    2

typedef enum
{
	FOOTSTEP_NORMAL,
	FOOTSTEP_BOOT,
	FOOTSTEP_FLESH,
	FOOTSTEP_MECH,
	FOOTSTEP_ENERGY,
	FOOTSTEP_METAL,
	FOOTSTEP_SPLASH,

	FOOTSTEP_TOTAL
} footstep_t;

typedef enum
{
	IMPACTSOUND_DEFAULT,
	IMPACTSOUND_METAL,
	IMPACTSOUND_FLESH
} impactSound_t;

//=================================================

// player entities need to track more information
// than any other type of entity.

// note that not every player entity is a client entity,
// because corpses after respawn are outside the normal
// client numbering range

// when changing animation, set animationTime to frameTime + lerping time
// The current lerp will finish out, then it will lerp to the new animation
typedef struct
{
	int         oldFrame;
	int         oldFrameTime;       // time when ->oldFrame was exactly on

	int         frame;
	int         frameTime;          // time when ->frame will be exactly on

	float       backlerp;

	float       yawAngle;
	qboolean    yawing;
	float       pitchAngle;
	qboolean    pitching;

	int         animationNumber;    // may include ANIM_TOGGLEBIT
	animation_t* animation;
	int         animationTime;      // time when the first frame of the animation will be exact
} lerpFrame_t;


typedef struct
{
	lerpFrame_t     legs, torso, flag;
	int             painTime;
	int             painDirection;  // flip from 0 to 1
	int             lightningFiring;

	// railgun trail spawning
	vec3_t          railgunImpact;
	qboolean        railgunFlash;

	// machinegun spinning
	float           barrelAngle;
	int             barrelTime;
	qboolean        barrelSpinning;
} playerEntity_t;

//=================================================

// centity_t have a direct corespondence with gentity_t in the game, but
// only the entityState_t is directly communicated to the cgame
typedef struct centity_s
{
	entityState_t   currentState;   // from cg.frame
	entityState_t   nextState;      // from cg.nextFrame, if available
	qboolean        interpolate;    // true if next is valid to interpolate to
	qboolean        currentValid;   // true if cg.frame holds this entity

	int             muzzleFlashTime;    // move to playerEntity?
	int             previousEvent;
	int             teleportFlag;

	int             trailTime;      // so missile trails can handle dropped initial packets
	int             dustTrailTime;
	int             miscTime;

	int             snapShotTime;   // last time this entity was found in a snapshot

	playerEntity_t  pe;

	int             errorTime;      // decay the error from this time
	vec3_t          errorOrigin;
	vec3_t          errorAngles;

	qboolean        extrapolated;   // false if origin / angles is an interpolation
	vec3_t          rawOrigin;
	vec3_t          rawAngles;

	vec3_t          beamEnd;

	// exact interpolated position of entity on this frame
	vec3_t          lerpOrigin;
	vec3_t          lerpAngles;
} centity_t;


//======================================================================

// local entities are created as a result of events or predicted actions,
// and live independantly from all server transmitted entities

typedef struct markPoly_s
{
	struct markPoly_s*   prevMark, * nextMark;
	int         time;
	qhandle_t   markShader;
	qboolean    alphaFade;      // fade alpha instead of rgb
	float       color[4];
	vec3_t      cullOrigin;     // sphere around the whole mark
	float       cullRadius;
	int         cullUntil;      // the last cull result holds until this time
	qboolean    cullHidden;     // that result: far out of view
	int         fadeStep;       // the fade its vertex colors were last set for
	poly_t      poly;
	polyVert_t  verts[MAX_VERTS_ON_POLY];
} markPoly_t;


typedef enum
{
	LE_MARK,
	LE_EXPLOSION,
	LE_SPRITE_EXPLOSION,
	LE_FRAGMENT,
	LE_MOVE_SCALE_FADE,
	LE_FALL_SCALE_FADE,
	LE_FADE_RGB,
	LE_SCALE_FADE,
	LE_SCOREPLUM,
	LE_DAMAGEPLUM,
	LE_RAIL_EFFECT,
	LE_FADE_RGB_SIN,    // rail overlay fade (cosine)
	LE_RAILTUBE,        // rail spiral tubes (altRail 3)
	LE_BLOOD_PUFF,      // blood trail of a gib in flight (cg_gibs.c)
	LE_BLOOD_JET        // a drop of blood a hit knocks out of a body (cg_gibs.c)
} leType_t;

typedef enum
{
	LEF_PUFF_DONT_SCALE  = 0x0001,          // do not scale size over time
	LEF_TUMBLE           = 0x0002,          // tumble over time, used for ejecting shells
	LEF_SOUND1           = 0x0004,          // sound 1 for kamikaze
	LEF_SOUND2           = 0x0008,          // sound 2 for kamikaze
	LEF_FADE_RGB         = 0x0010,          // fade all channels, not just alpha
	LEF_MOVE_OLDORIGIN   = 0x0020,          // move oldorigin as well (rail spiral2)
	LEF_PLAYER_BRASS     = 0x0040           // MG/SG shell; clientNum in bits 16-31
} leFlag_t;

#define CG_LE_BRASS_CLIENT_NUM(leFlags)  (((leFlags) >> 16) & 0xFFFF)

typedef enum
{
	LEMT_NONE,
	LEMT_BURN,
	LEMT_BLOOD
} leMarkType_t;         // fragment local entities can leave marks on walls

typedef enum
{
	LEBS_NONE,
	LEBS_BLOOD,
	LEBS_BRASS
} leBounceSoundType_t;  // fragment local entities can make sounds on impacts

typedef struct localEntity_s
{
	int             fadeUpdateTime; // CG_AddMoveScaleFade: when it is next due
	qboolean        viewHidden;     // out of view at that time
	struct localEntity_s*    prev, * next;
	leType_t        leType;
	int             leFlags;

	int             startTime;
	int             endTime;
	int             fadeInTime;

	float           lifeRate;           // 1.0 / (endTime - startTime)

	trajectory_t    pos;
	trajectory_t    pos2;   // for oldorigin (rail spiral2)
	trajectory_t    angles;

	float           bounceFactor;       // 0.0 = no bounce, 1.0 = perfect

	float           color[4];

	float           radius;

	float           light;
	vec3_t          lightColor;

	leMarkType_t        leMarkType;     // mark to leave on fragment impact
	leBounceSoundType_t leBounceSoundType;

	refEntity_t     refEntity;
} localEntity_t;

//======================================================================


typedef struct
{
	int             client;
	int             score;
	int             ping;
	int             time;
	int             scoreFlags;
	int             powerUps;
	int             accuracy;
	int             impressiveCount;
	int             excellentCount;
	int             guantletCount;
	int             defendCount;
	int             assistCount;
	int             captures;
	qboolean    perfect;
	int             team;
} score_t;

typedef struct playerColors_s
{

	vec3_t head;
	vec3_t torso;
	vec3_t legs;

	vec3_t railCore;
	vec3_t railRings;
	vec3_t frozen;
	vec3_t lightning;

} playerColors_t;

// each client has an associated clientInfo_t
// that contains media references necessary to present the
// client model and other color coded effects
// this is regenerated each time a client's configstring changes,
// usually as a result of a userinfo (name, model, etc) change
#define MAX_CUSTOM_SOUNDS   32
#define SKIN_TYPE_DEFAULT   0
#define SKIN_TYPE_PM        1
#define SKIN_TYPE_FB        2

// matches the server-side netname limit (xq3osp game/g_local.h MAX_NETNAME)
#define MAX_CLIENTNAME      512

typedef struct
{
	qboolean        infoValid;

	char            name_original[MAX_CLIENTNAME];
	char            name_clean[MAX_CLIENTNAME];
	char            name[MAX_CLIENTNAME];
	qboolean        nameIsInvisible;
	team_t          team; // best

	unsigned short  xid; //crc32 like in xq3e
	unsigned char   xidStr[5];

	int             botSkill;       // 0 = not bot, 1-5 = bot

	playerColors_t  colors;

	int             score;          // updated by score servercmds
	int             location;       // location index for team mode
	int             health;         // you only get this info about your teammates
	int             armor;
	int             curWeapon;
	// int             respawnTime;
	int             handicap;
	int             wins, losses;   // in tourney mode

	int             teamTask;       // task in teamplay (offence/defence)
	int             teamTaskEvent;  // pending team task event to process (0 = no event)
	// qboolean        teamLeader;     // true when this is a team leader

	int             powerups;       // scoreboard: from scores servercmd
	int             teamPowerups;   // teammates: from tinfo only

	// int             invulnerabilityStartTime;
	// int             invulnerabilityStopTime;

	int             breathPuffTime;

	char            modelName[MAX_QPATH];
	char            skinName[MAX_QPATH];
	int             skinType;       /* SKIN_TYPE_DEFAULT / SKIN_TYPE_PM / SKIN_TYPE_FB */
	char            headModelName[MAX_QPATH];
	char            headSkinName[MAX_QPATH];
	char            redTeam[MAX_TEAMNAME];
	char            blueTeam[MAX_TEAMNAME];
	char            originalHeadModel[MAX_QPATH];

	qboolean        newAnims;       // true if using the new mission pack animations
	qboolean        fixedlegs;      // true if legs yaw is always the same as torso yaw
	qboolean        fixedtorso;     // true if torso never changes yaw

	vec3_t          headOffset;     // move head in icon views
	footstep_t      footsteps;
	gender_t        gender;         // from model

	qhandle_t       legsModel;
	qhandle_t       legsSkin;

	qhandle_t       torsoModel;
	qhandle_t       torsoSkin;

	qhandle_t       headModel;
	qhandle_t       headSkin;

	qhandle_t       modelIcon;

	animation_t     animations[MAX_TOTALANIMATIONS];

	sfxHandle_t     sounds[MAX_CUSTOM_SOUNDS];
	vec3_t          customLocation;
	team_t          rt; // probably for CA
	team_t          st; // 1 for coach
	qboolean        isFrozenEnt; // from cent
	int             frozenEntity; // entity num

	int             medkitUsageTime;

	qboolean        globalPos;      /* zone (QLM1) origin for global WH */
	vec3_t          globalPosOrigin;
	int             teamProxyEntity; /* lean out-of-PVS proxy ent (>= MAX_CLIENTS), or -1 */
} clientInfo_t;


// each WP_* weapon enum has an associated weaponInfo_t
// that contains media references necessary to present the
// weapon and its effects
typedef struct weaponInfo_s
{
	qboolean        registered;
	gitem_t*         item;

	qhandle_t       handsModel;         // the hands don't actually draw, they just position the weapon
	qhandle_t       weaponModel;
	qhandle_t       barrelModel;
	qhandle_t       flashModel;

	vec3_t          weaponMidpoint;     // so it will rotate centered instead of by tag

	float           flashDlight;
	vec3_t          flashDlightColor;
	vec3_t          baseFlashDlightColor;   // used while the weapon's cg_dlight* is empty
	vec3_t          baseMissileDlightColor;
	qboolean        dlightColorIsSet;       // the weapon's cg_dlight* holds a color
	qhandle_t       flashColorShader;       // flash that takes the entity color, 0 when there is none
	sfxHandle_t     flashSound[4];      // fast firing weapons randomly choose

	qhandle_t       weaponIcon;
	qhandle_t       ammoIcon;

	qhandle_t       ammoModel;

	qhandle_t       missileModel;
	sfxHandle_t     missileSound;
	void (*missileTrailFunc)(centity_t*, const struct weaponInfo_s* wi);
	float           missileDlight;
	vec3_t          missileDlightColor;
	int             missileRenderfx;

	void (*ejectBrassFunc)(centity_t*);

	float           trailRadius;
	float           wiTrailTime;

	sfxHandle_t     readySound;
	sfxHandle_t     firingSound;
	qboolean        loopFireSound;
	vec3_t          explosionDlightColor;
} weaponInfo_t;


// each IT_* item has an associated itemInfo_t
// that constains media references necessary to present the
// item and its effects
/*
 * Bitmask: which visual fields are overridden by bg_customItemVisuals_t (vs bg_itemlist).
 * Set once in CG_RegisterItemVisuals — use for per-field dye tint without BG_CustomItemVisualsFind.
 */
#define ITEMCV_ICON               (1u << 0)
#define ITEMCV_WORLDMODEL_0       (1u << 1)
#define ITEMCV_WORLDMODEL_1       (1u << 2)
#define ITEMCV_WORLDMODEL_2       (1u << 3)
#define ITEMCV_WORLDMODEL_3       (1u << 4)
#define ITEMCV_WORLDMODEL_SLOT(s) (1u << (1 + (unsigned int)(s))) /* s in 0..MAX_ITEM_MODELS-1 */

typedef struct
{
	qboolean        registered;
	qhandle_t       models[MAX_ITEM_MODELS];
	qhandle_t       icon;
	unsigned int    customVisualMask; /* ITEMCV_* */
} itemInfo_t;


typedef struct
{
	int             itemNum;
} powerupInfo_t;


// #define MAX_SKULLTRAIL      10

// typedef struct
// {
//  vec3_t positions[MAX_SKULLTRAIL];
//  int numpositions;
// } skulltrail_t;

#define MAX_TEAMTASK_MARKS  32
/* Quantization range for teamtask position (7 bits per axis); must fit typical map bounds */
#define TEAMTASK_COORD_MIN  (-4096)
#define TEAMTASK_COORD_MAX  (4096)

typedef struct
{
	vec3_t origin;
	int markType;
	int startTime;
	int endTime;
	qhandle_t shader; /* 2D in world (player unavailable) */
	vec4_t color;
	qhandle_t markerShader; /* for HUD border draw; set at add, no per-frame call */
	vec4_t markerColor;
	qhandle_t worldSpriteShader; /* 3D sprite in world (player available); 0 if same as shader */
	int clientNum; /* Always filled: sender's client number (whose mark it is) */
	qboolean isOverhead; /* True if mark should track player's head dynamically */
	qboolean isPickup; /* True if this is a pickup mark (toClient=1) */
} teamTaskMark_t;

#define MAX_REWARDSTACK     10
#define MAX_SOUNDBUFFER     20

//======================================================================

// all cg.stepTime, cg.duckTime, cg.landTime, etc are set to cg.time when the action
// occurs, and they will have visible effects for #define STEP_TIME or whatever msec after

#define MAX_PREDICTED_EVENTS    16
#define NUM_SAVED_STATES        (CMD_BACKUP + 2)

// Token Bucket for anti-flood
typedef struct
{
	int tokens;         /* current count */
	int maxTokens;      /* maximum */
	int refillTime;     /* ms per token */
	int lastTime;       /* cg.time of last update */
} tokenBucket_t;

typedef struct cgs_teamMarkers_s
{
	int         numTeamTaskMarks;
	teamTaskMark_t  teamTaskMarks[MAX_TEAMTASK_MARKS];

	/* anti-flood for sending team task commands - fast limit (1 per 150ms) */
	tokenBucket_t sendCommandBucketFast;
	/* anti-flood for sending team task commands - bucket limit (4 tokens, 800ms refill) */
	tokenBucket_t sendCommandBucket;
	/* anti-flood for sending team task commands - flood protection (13 tokens, 300ms refill) */
	tokenBucket_t sendCommandBucketFlood;
	/* cooldown for tHere command (1 token, 2000ms refill = 2 seconds) */
	tokenBucket_t sendCommandBucketHere;
	/* cooldown for tWarn command (1 token, 2000ms refill = 2 seconds) */
	tokenBucket_t sendCommandBucketWarn;

	/* ttwheel mark */
	float       ttwheelMarkX;
	float       ttwheelMarkY;
	int         lastCmdNum;
	int         lastCmdAngles[3];
	int         lastMovementTime;
	int         ttwheelHoveredIcon; /* -1 = none, icon index (updated each frame) */
	int         ttwheelSelectedIcon; /* -1 = none, icon index (fixed when hovered, used on release) */
	int         ttwheelElementCount; /* Number of active elements */
	qhandle_t   ttwheelElementShaders[MAX_SELWHEEL_ELEMENTS]; /* Shaders for each element */
	void (*ttwheelElementActions[MAX_SELWHEEL_ELEMENTS])(void);        /* Action callbacks */
	char        ttwheelElementCommands[MAX_SELWHEEL_ELEMENTS][MAX_STRING_CHARS]; /* Console commands for each element */
	vec4_t      teamTaskThemeColor; /* Theme color for team task UI elements */

	/* smart target memory (for wheel opening) */
	int         smartTargetType; /* 1 = nothing, 2 = enemy, 3 = red armor, ... 16 = blue flag (CTF only) */
	vec3_t      smartTargetPos;
	int         smartTargetTime;
	int         smartTargetEntityNum;

	/* death position storage (for team task markers) */
	vec3_t      deathPosition;
	qboolean    deathPositionValid;

	/* ally death positions from TEAMTASK_PLAYERDEAD marks (for /tShowDead) */
	vec3_t      allyDeathPosition[MAX_CLIENTS];
	qboolean    allyDeathPositionValid[MAX_CLIENTS];

	/* pickup items storage (for /tPickup command) */
	int         pickupItemType; /* 0 = none, TEAMTASK_MEGAHEALTH, TEAMTASK_REDARMOR, TEAMTASK_YELLOWARMOR */
	vec3_t      pickupItemPosition;
	int         pickupItemTime;

	/* sensitivity adjustment for wheel (bitmask & 8) */
	qboolean    sensitivityAdjusted;
	float       savedSensitivity;
	float       savedWheelSensitivity;
	float       adjustedWheelSensitivity;

	qboolean    supportedServer; /* True if server supports team task (has "tt" field in player configstrings) */

	/* Pending pack: set by events, consumed once in CG_TeamTaskUpdateFrame (single place for all removal) */
	qboolean    packRoundNextFrame;     /* clear round-specific marks (FROZEN_ALLY, FROZEN_ENEMY, HERE_DEAD, WARN_DEAD, PLAYERDEAD) */
	qboolean    packLocalDeathNextFrame; /* clear death marks for local player (PLAYERDEAD, HERE_DEAD, WARN_DEAD) */
	int         packHereDeadClientMask0; /* bits 0-31: clear HERE_DEAD for clientNum */
	int         packHereDeadClientMask1; /* bits 32-63: clear HERE_DEAD for clientNum */

	/* Lifetime: single place (CG_TeamTaskUpdateFrame refreshes from cvar; CG_TeamTaskMark uses this for endTime) */
	int         markDurationMs;  /* cached cg_teamTaskMarkTime, 500-5000 ms */

	/* Per-frame cache: updated only in CG_TeamTaskUpdateFrame; hot paths read this instead of cvar/scan */
	qboolean    drawTeamTasks;   /* qtrue if team tasks are enabled and we should draw/use them (gametype, !spectator) */
	qboolean    teamTaskEnabled; /* teamTaskFlags != 0 || CG_BE_FEATURE_ENABLED(CG_BE_TEAMTASKS); single gate for mark/add paths */
	int         teamTaskFlags;   /* cached cg_teamTask.integer */
	qboolean    clientHasOverhead[MAX_CLIENTS]; /* qtrue if client has an active overhead team task mark */
	qboolean    markHasPickupNear[MAX_TEAMTASK_MARKS]; /* qtrue if mark i has pickup of same type within 64 units (skip item draw) */
	/* Cached draw cvars (one read per frame in hot spot; CG_InitTeamTaskMarkConstants / CG_DrawTeamTaskBorderMarker use these) */
	float       teamTaskFade;
	float       teamTaskFadeRadius;
	float       teamTaskScale;
	float       teamTaskIconMinSize;
	float       teamTaskOpaque;
	float       sentPosX; /* cached cg_teamTaskSentPos X (own FP overhead icon) */
	float       sentPosY; /* cached cg_teamTaskSentPos Y */
	int         hudMarkerMaxDistInt;
	float       hudMarkerMaxDistValue;
	float       hudMarkerMaxScale;
	float       hudMarkerMinScale;
	float       hudMarkerSize;
	int         numFrozenAllyMarks;
	vec3_t      frozenAllyMarkOrigin[MAX_TEAMTASK_MARKS];
	qboolean    clientHasFrozenAllyMarkNear[MAX_CLIENTS]; /* qtrue if frozen ally client has active FROZEN_ALLY mark within 64; hot path only reads */
} cgs_teamMarkers_t;

/* Cached font indices from font cvars; updated by CG_UpdateFontIndices (on cvar change and at init) */
typedef struct cgFontIndices_s
{
	int teamTask;
	int scoreboard;
	int teamIndicator;
	int accuracy;
	int centerMessages;
	int infoVersion;
	int bestats;
	int roundStats;
	int emojiList;
	int chatWindow;
	int killcam; /* beinfo.cfg cgame { interface_killcam_font } */
} cgFontIndices_t;

/* Runtime printui entry: startTime = cg.time, duration/fade, active; updated every frame */
#define CG_PRINTUI_MAX 32
typedef struct cg_printui_entry_s
{
	char     text[MAX_STRING_CHARS];
	float    x, y;
	vec4_t   color;
	vec4_t   shadowColor;
	float    charWidth;
	float    charHeight;
	int      flags;
	vec4_t   background;
	vec4_t   border;
	vec4_t   borderColor;
	int      fontIndex;
	int      startTime;
	int      duration;
	int      fadeTime;
	qboolean active;
} printUI_t;

typedef struct
{
	float x, y;
	vec2_t textSize;
	vec4_t bgColor;
	qboolean bgColorIsSet;
	float bgOpaque;
} globalBeStatsSettings_t;

typedef struct
{
	float x, y;
	vec2_t textSize;
	vec4_t bgColor;
	qboolean bgColorIsSet;
	vec4_t borderColor;
	qboolean borderColorIsSet;
} globalRoundStatsSettings_t;

#define ROUNDSTATS_MAX_ENTRIES 16
typedef struct
{
	int clientNum;
	int dmgGiven;
	int dmgTaken;
	int weapGivenMask;
	int weapTakenMask;
	int weapGiven[WP_NUM_WEAPONS];
	int weapTaken[WP_NUM_WEAPONS];
} roundStatsEntry_t;

/*
 * cg_t — current frame state and prediction.
 * Updated every frame. On tournament restart it is effectively recreated with cgame.
 * Examples: cg.time, cg.snap, predictedPlayerState, zoom, scoreboard.
 */
typedef struct
{
	int         clientFrame;        // incremented each frame
	int         portalFrame;        // last clientFrame with a portal entity: the scene is also seen from elsewhere
	float       viewPlanes[4][4];   // sides of the view facing inwards: normal and distance
	int         validClients[MAX_CLIENTS];  // infoValid clients in ascending order, filled each frame
	int         numValidClients;

	int         clientNum;

	qboolean    demoPlayback;
	qboolean    levelShot;          // taking a level menu screenshot
	qboolean    loading;            // don't defer players at initial startup
	qboolean    intermissionStarted;    // don't play voice rewards, because game will end shortly

	// there are only one or two snapshot_t that are relevent at a time
	int         latestSnapshotNum;  // the number of snapshots the client system has received
	int         latestSnapshotTime; // the time from latestSnapshotNum, so we don't need to read the snapshot yet

	snapshot_t*  snap;              // cg.snap->serverTime <= cg.time
	snapshot_t*  nextSnap;          // cg.nextSnap->serverTime > cg.time, or NULL
	snapshot_t  activeSnapshots[2];

	float       frameInterpolation; // (float)( cg.time - cg.frame->serverTime ) / (cg.nextFrame->serverTime - cg.frame->serverTime)

	qboolean    thisFrameTeleport;
	qboolean    nextFrameTeleport;

	int         frametime;      // cg.time - cg.oldTime

	int         time;           // this is the time value that the client
	// is rendering at.
	int         oldTime;        // time at last frame, used for missile trails and prediction checking

	int         physicsTime;    // either cg.snap->time or cg.nextSnap->time

	int         timelimitWarnings;  // 5 min, 1 min, overtime
	int         fraglimitWarnings;
	int         fragWeaponEffectStart;      /* cg.time of the frag: a killcam replay runs on earlier times */
	int         fragWeaponEffectTime;
	int         fragWeaponEffectClientNum;

	qboolean    mapRestart;         // set on a map restart to set back the weapon

	qboolean    renderingThirdPerson;       // during deaths, chasecams, etc

	// prediction state
	qboolean    hyperspace;             // true if prediction has hit a trigger_teleport
	playerState_t   predictedPlayerState;
	centity_t       predictedPlayerEntity;
	qboolean    validPPS;               // clear until the first call to CG_PredictPlayerState
	int         predictedErrorTime;
	vec3_t      predictedError;

	int         eventSequence;
	int         predictableEvents[MAX_PREDICTED_EVENTS];

	float       stepChange;             // for stair up smoothing
	int         stepTime;

	float       duckChange;             // for duck viewheight smoothing
	int         duckTime;

	float       landChange;             // for landing hard
	int         landTime;

	// input state sent to server
	int         weaponSelect;

	// auto rotating items
	vec3_t      autoAngles;
	vec3_t      autoAxis[3];
	vec3_t      autoAnglesFast;
	vec3_t      autoAxisFast[3];

	// view rendering
	refdef_t    refdef;
	vec3_t      refdefViewAngles;       // will be converted to refdef.viewaxis

	// zoom key
	qboolean    zoomed;
	int         zoomTime;
	float       zoomSensitivity;

	// information screen text during loading
	char        infoScreenText[MAX_STRING_CHARS];

	int         realNumClients;
	int         teamPlayerCountRed;
	int         teamPlayerCountBlue;

	// scoreboard
	int         scoresRequestTime;
	int         dstatusRequestTime;  /* last time we sent getdstatus (600 ms min interval, same 2s cycle as score; q3msk only) */
	/* Token bucket for getdstatus: 5 tokens, 1.0/sec refill, refill every frame (like getstatsinfo) */
	float       dstatusRequestTokens;
	int         dstatusRequestTokenTime;
	char        predictedDeadInFreeze[MAX_CLIENTS];  /* -1 no prediction, 0 predicted alive, 1 predicted dead; applied on kill/unfreeze event, cleared when dstatus arrives */
	int         statsRequestTime;
	int         statsAllRequestTime;
	/* Token bucket for getstatsinfo (BE stats + OSPWStatsDown): 5 tokens, 1.0/sec refill, refill every frame */
	float       statsRequestTokens;
	int         statsRequestTokenTime;
	int         statsRequestLastSendTime;  /* last time we sent getstatsinfo (for 1/sec refresh when window open, target unchanged) */
	qboolean    statsRequestSentInIntermission;  /* getstatsinfo sent once per intermission when stats table is shown */
	int         numScores;
	// int         selectedScore;
	int         teamScores[2];
	score_t     scores[MAX_CLIENTS];
	qboolean    showScores;
	qboolean    deadScoresHidden;   /* dead: the scoreboard shows by itself until +scores is pressed and let go */
	qboolean    showAccuracy;
	qboolean    showWStats;
	qboolean    beStatsShowing; /* BEStats window actually drawn this frame (like scoreBoardShowing) */
	/* CA round damage from server "roundstats" / "roundstatsall" */
	qboolean    roundStatsReceived;   /* valid reply for auto-show / after request */
	qboolean    roundStatsSupported;  /* server ever sent — allow later manual open */
	qboolean    roundStatsShow;       /* auto window visible */
	qboolean    roundStatsHold;       /* +roundstats held — show cached table, no server request */
	int         roundStatsShowTime;   /* cg.time when show started */
	qboolean    roundStatsShowUntilIm; /* qtrue = keep until intermission ends */
	int         roundStatsMyGiven;
	int         roundStatsMyTaken;
	int         roundStatsCount;
	roundStatsEntry_t roundStats[ROUNDSTATS_MAX_ENTRIES];
	qboolean    roundStatsAllReceived; /* match totals (sum of rounds) */
	int         roundStatsAllCount;
	struct {
		int clientNum;
		int dmgGiven;
		int dmgTaken;
	} roundStatsAll[MAX_CLIENTS];
	globalRoundStatsSettings_t roundStatsSettings;
	qboolean    scoreBoardShowing;
	int         scoreFadeTime;
	char        killerName[MAX_CLIENTNAME];
	char        spectatorList[MAX_STRING_CHARS];        // list of names
	int         spectatorLen;                                               // length of list
	float       spectatorWidth;                                         // width in device units
	int         spectatorTime;                                          // next time to offset
	int         spectatorPaintX;                                        // current paint x
	int         spectatorPaintX2;                                       // current paint x
	int         spectatorOffset;                                        // current offset from start
	int         spectatorPaintLen;                                  // current offset from start


	// skull trails
	// skulltrail_t    skulltrails[MAX_CLIENTS];

	// centerprinting
	int         centerPrintTime;
	int         centerPrintCharWidth;
	int         centerPrintY;
	char        centerPrint[1024];
	int         centerPrintLines;

	// low ammo warning state
	int         lowAmmoWarning;     // 1 = low, 2 = empty

	// kill timers for carnage reward
	int         lastKillTime;

	// crosshair client ID
	int         crosshairClientNum;
	int         crosshairClientTime;
	qboolean    crosshairIgnoreFog;
	qboolean    teamTinfoLocations; /* CS location names + mapdata QLM1 + cg_friendsWallhack bit 4 */
	int         teamMarkerStackIndex[MAX_CLIENTS];
	int         teamMarkerStackGroupSize[MAX_CLIENTS];
	int         teamMarkerStackCacheTime;
	qboolean    teamMarkerStackCacheAlliesOnly;
	/* Item entity indices this frame (filled in CG_Item; used e.g. for crosshair target) */
	int         itemEntityIndices[MAX_GENTITIES];
	int         numItemEntityIndices;

	// powerup active flashing
	int         powerupActive;
	int         powerupTime;

	// attacking player
	int         attackerTime;
	int         voiceTime;

	// reward medals
	int         rewardStack;
	int         rewardTime;
	int         rewardCount[MAX_REWARDSTACK];
	qhandle_t   rewardShader[MAX_REWARDSTACK];
	qhandle_t   rewardSound[MAX_REWARDSTACK];

	// sound buffer mainly for announcer sounds
	int         soundBufferIn;
	int         soundBufferOut;
	int         soundTime;
	qhandle_t   soundBuffer[MAX_SOUNDBUFFER];

	// warmup countdown
	int         warmup;
	int         warmupCount;
	//==========================

	int         itemPickup;
	int         itemPickupTime;
	int         itemPickupBlendTime;    // the pulse around the crosshair is timed seperately

	int         weaponSelectTime;
	int         weaponAnimation;
	int         weaponAnimationTime;

	// blend blobs
	float       damageTime;
	float       damageX, damageY, damageValue;
	float       damageBloodRotation;	/* fixed random angle for blood splat this hit */

	// status bar head
	float       headYaw;
	float       headEndPitch;
	float       headEndYaw;
	int         headEndTime;
	float       headStartPitch;
	float       headStartYaw;
	int         headStartTime;

	// view movement
	float       v_dmg_time;
	float       v_dmg_pitch;
	float       v_dmg_roll;

	vec3_t      kick_angles;    // weapon kicks
	vec3_t      kick_origin;

	// temp working variables for player view
	float       bobfracsin;
	int         bobcycle;
	float       xyspeed;
	int     nextOrbitTime;

	//qboolean cameraMode;      // if rendering from a loaded camera


	// development tool
	// refEntity_t     testModelEntity;
	// char            testModelName[MAX_QPATH];
	// qboolean        testGun;

	/* BE frame/session state (was cgs.be.*) */
	int         beFollowingMe;
	qboolean    beStatsAllRequested;
	qboolean    beIsHealthLow;
	qboolean    beClientDamagePrinted;
	globalBeStatsSettings_t beSettings;
	qboolean    ttwheelMarkActive; /* team task wheel open (was teamMarkers.ttwheelMarkActive) */
	qboolean    turboupHeld;       /* +autojump held */
	int         turboupSent;       /* +autojump: last sent moveup state (0 none, 1 +moveup, -1 -moveup) */
	cgs_teamMarkers_t teamMarkers;

	/* BE colors (from cvars, parsed in CG_LocalEventCvarParseColor) */
	vec4_t      beMarkedTeamColor;
	vec4_t      beHitBoxColor;
	vec4_t      beEnemyOutlineColor;
	vec4_t      beTeamOutlineColor;
	vec4_t      beAltBloodColor;
	vec4_t      beAltShadowColor;
	vec4_t      beEnemyAltShadowColor;
	qboolean    enemyAltShadowColorEnabled;
	vec4_t      beAltGrenadesColor;
	vec4_t      beEnemyGrenadesColor;
	vec4_t      bePlasmaColor;
	vec4_t      beEnemyPlasmaColor;
	vec4_t      beEnemyBattleSuitColor;
	qboolean    enemyBattleSuitColorEnabled;
	vec4_t      beBattleSuitColor;
	qboolean    battleSuitColorEnabled;
	vec4_t      beEnemyQuadDamageColor;
	qboolean    enemyQuadDamageColorEnabled;
	vec4_t      beQuadDamageColor;
	qboolean    quadDamageColorEnabled;
	qboolean    quadDamageCustomColor;
	qboolean    battleSuitCustomColor;
	vec4_t      beKcEnemyColor;
	qboolean    kcEnemyColorEnabled;
	vec4_t      beKcTeamColor;
	qboolean    kcTeamColorEnabled;
	vec4_t      beFragEffectColor;
	vec4_t      beHealthColor;
	vec4_t      beHealthLowColor;
	vec4_t      beHealthMidColor;
	qboolean    beShowCredits;

	/* healthColorLocal: per-frame from snap; healthColorByClient: from teaminfo + cvar refresh */
	vec4_t      healthColorLocal;       /* local player: cg.snap->ps.stats[STAT_HEALTH/ARMOR] */
	vec4_t      healthColorByClient[MAX_CLIENTS]; /* teammates: tInfo + per-frame damage blink */
	int         allyHealthBand[MAX_CLIENTS];  /* CG_HEALTH_BAND_*; from CG_ParseTeamInfo */
	qboolean    allyHealthBlinkMidLow[MAX_CLIENTS]; /* blink: mid/low phases if LOW at damage */
	int         healthBlinkUntil[MAX_CLIENTS];    /* cg.time+ms while blinking; 0 = idle */
	/* Per-frame ally/enemy from current view; filled in CG_ClientInfoUpdateFrame before AddPacketEntities */
	qboolean    isEnemyView[MAX_CLIENTS];
	qboolean    isEnemyPowerupVisual[MAX_CLIENTS];
	qboolean    allyBattlesuitWarmupHide; /* hide ally BS in UI during/post round warmup */
	int         allyBattlesuitHideUntil; /* cg.time ms; 1 tinfo interval after warmup ends */
	qboolean    hideAllyBattlesuitUi; /* per-tinfo/per-frame: warmup hide or post-warmup tail */
	int         obituaryDropMask[MAX_CLIENTS]; /* tInfo PU at death; cleared on obituary */
	int         obituaryDropFlagTeam[MAX_CLIENTS]; /* CTF flag at death; TEAM_FREE = none */

	/* PrintUI: session UI state; drawn/updated every frame (startTime uses cg.time) */
	printUI_t   printui[CG_PRINTUI_MAX];
	int         printuiActiveCount;
	int         printuiActiveIndices[CG_PRINTUI_MAX];

	/* Stashed during predict Pmove when EV_FIRE_WEAPON (projectile) fires */
	qboolean    missileFireValid;
	int         missileFireTime;
	int         missileFireViewHeight;
	vec3_t      missileFireOriginNew; /* post-pmove origin of the firing command */
#ifdef CG_DEBUG_SERVER
	vec3_t      missileFireOriginOld; /* cg_debugServer 5: pre-pmove origin (the server's oldOrigin) */
#endif
	vec3_t      missileFireAngles;

	/* Incremental prediction (cg_optimizePrediction / UnFreeZe unlagged) */
	int         lastPredictedCommand;
	int         lastServerTime;
	playerState_t savedPmoveStates[NUM_SAVED_STATES];
	int         stateHead, stateTail;

	/* Devotion LG knockback prediction: impulses the server applies later (lgkb) */
	lgKnockbackCmd_t lgKnockback[LG_KNOCKBACK_SLOTS];
	int         lgKnockbackEpoch;
	int         lgKnockbackEpochConfirmed;

	/* own rocket jump: pushes the server gives on our command clock (CS 910 sj) */
	selfSplashCmd_t selfSplash[SELF_SPLASH_SLOTS];

	/* CGaz: acceleration inputs of the latest predicted command (cg_cgaz.c) */
	bgCgazProbe_t cgazProbe;
	int         cgazProbeTime;
	int         cgazWaterLevel;

} cg_t;


// all of the model, shader, and sound references that are
// loaded at gamestate time are stored in cgMedia_t
// Other media that can be tied to clients, weapons, or items are
// stored in the clientInfo_t, itemInfo_t, weaponInfo_t, and powerupInfo_t
typedef struct
{
	qhandle_t   charsetShader1;
	qhandle_t   charsetShader;
	qhandle_t   charsetProp;
	qhandle_t   charsetPropGlow;
	// qhandle_t   charsetPropB;
	qhandle_t   charsetPropBNew;
	qhandle_t   whiteShader;
	qhandle_t   hboxShaderNew;
	qhandle_t   hboxShaderNew_nocull;
	qhandle_t   hboxShaderNew_cullback;
	qhandle_t   outlineThinShader;
	qhandle_t   outlineMediumShader;
	qhandle_t   outlineWideShader;
	qhandle_t   teamOutlineThinShader;
	qhandle_t   teamOutlineMediumShader;
	qhandle_t   teamOutlineWideShader;

	qhandle_t   outlineShader;
	qhandle_t   teamOutlineShader;

	qhandle_t   redCubeModel;
	qhandle_t   blueCubeModel;
	qhandle_t   redCubeIcon;
	qhandle_t   blueCubeIcon;
	qhandle_t   redFlagModel;
	qhandle_t   blueFlagModel;
	qhandle_t   neutralFlagModel;
	qhandle_t   redFlagShader[3];
	qhandle_t   blueFlagShader[3];

	qhandle_t   dyeFlagModel;
	qhandle_t   dyeFlagShader[3];
	qhandle_t   dyeFlagShaderInv[3];
	qhandle_t   classicRedFlagModel;
	qhandle_t   classicBlueFlagModel;
	qhandle_t   classicRedFlagShader[3];
	qhandle_t   classicBlueFlagShader[3];


	qhandle_t   flagPoleModel;
	qhandle_t   flagFlapModel;

	qhandle_t   redFlagFlapSkin;
	qhandle_t   blueFlagFlapSkin;
	qhandle_t   neutralFlagFlapSkin;

	qhandle_t   redFlagBaseModel;
	qhandle_t   blueFlagBaseModel;
	qhandle_t   neutralFlagBaseModel;

	qhandle_t   armorModel[3];
	qhandle_t   armorIcon[3];
	qhandle_t   healthIcon;

	qhandle_t   unknownHeadModel;
	qhandle_t   unknownHeadSkin;

	qhandle_t   teamStatusBar;

	qhandle_t   deferShader;

	qhandle_t   loadingBarFill1Shader;
	qhandle_t   loadingBarBorder1Shader;
	qhandle_t   loadingBarFill2Shader;
	qhandle_t   loadingBarBorder2Shader;

	// gib explosions
	qhandle_t   gibAbdomen;
	qhandle_t   gibArm;
	qhandle_t   gibChest;
	qhandle_t   gibFist;
	qhandle_t   gibFoot;
	qhandle_t   gibForearm;
	qhandle_t   gibIntestine;
	qhandle_t   gibLeg;
	qhandle_t   gibSkull;
	qhandle_t   gibBrain;

	qhandle_t   smoke2;

	qhandle_t   machinegunBrassModel;
	qhandle_t   shotgunBrassModel;

	qhandle_t   railRingsShader;
	qhandle_t   railRingsShaderNoPicMip;
	qhandle_t   railCoreShader;
	qhandle_t   railCoreShaderNoPicMip;
#define NUM_RAILSPIRALSHADERS 10
	qhandle_t   ratRailCoreShader;
	qhandle_t   ratRailCoreShaderOverlay;
	qhandle_t   ratRailCoreShaderFat;
	qhandle_t   ratRailCoreShaderOverlayFat;
	qhandle_t   ratRailSpiralShaders[NUM_RAILSPIRALSHADERS];
	qhandle_t   ratRailSpiralModel;
	qhandle_t   ratRailTubeShader100;
	qhandle_t   ratRailTubeShader50;

	qhandle_t   lightningShader; //probably removed
	qhandle_t   grappleRopeShader;
	qhandle_t   firstPersonGun;
	qhandle_t   fullBrightShader;
	qhandle_t   specXrayShader;
	qhandle_t   altFullBrightShader;
	qhandle_t   shadowItemShader;
	qhandle_t   shadowItemFlagShader;
	qhandle_t   passPlayerShader;
	qhandle_t   flagBrightShader;
	qhandle_t   flagBrightAltShader;
	qhandle_t   spawnModelShader;
	qhandle_t   spawnMarkPlasmaShader;

	qhandle_t   unk_media_60;
	qhandle_t   unk_media_61;
	qhandle_t   unk_media_62;
	qhandle_t   unk_media_63;

#define LIGHTNING_DEFAULT_SHADER 0
	qhandle_t   lightningBolt[MAX_ALT_SHADERS];
	qhandle_t   lightningBoltNoPicMip[MAX_ALT_SHADERS];
	qhandle_t   enemyLightningBolt[MAX_ALT_SHADERS];
	qhandle_t   enemyLightningBoltNoPicMip[MAX_ALT_SHADERS];

	qhandle_t   friendShader;
	qhandle_t   friendShaderWallhack;
	qhandle_t   frozenFoeTagShader;
	qhandle_t   frozenFoeTagShaderWallhack;
	qhandle_t   frozenShader;
	qhandle_t   frozenNewShader;
	qhandle_t   frozenNewShader2;

	qhandle_t   balloonShader;
	qhandle_t   connectionShader;

	qhandle_t   selectShader;
	qhandle_t   viewBloodShader;
	qhandle_t   viewBloodShaderOld;
	qhandle_t   damageIndicatorCenter;
	qhandle_t   vignetteShader;
	qhandle_t   tracerShader;
	qhandle_t   crosshairShader[NUM_CROSSHAIRS];
	qhandle_t   crosshairShader45[NUM_CROSSHAIRS];
	qhandle_t   crosshairDecorShader[NUM_CROSSHAIRS];
	qhandle_t   crosshairDecorShader45[NUM_CROSSHAIRS];
	int         numberOfCrosshairs;
	int         numberOfCrosshairDecors;
	qhandle_t   lagometerShader;
	qhandle_t   backTileShader;
	qhandle_t   noammoShader;

	qhandle_t   smokePuffShader;
	qhandle_t   smokePuffNoPicMipShader;
	qhandle_t   smokePuffRageProShader;
	qhandle_t   shotgunSmokePuffShader;
	qhandle_t   shotgunSmokePuffNoPicMipShader;
	qhandle_t   plasmaBallShader;
	qhandle_t   plasmaBallNoPicMipShader;
	qhandle_t   grenadeCPMANoPicMipShader;
	qhandle_t   grenadeCPMANoPicMipShaderNew;
	qhandle_t   grenadeCPMAModel;
	qhandle_t   waterBubbleShader;
	qhandle_t   snowflakeShader;
	qhandle_t   snowflakeLitShader;
	qhandle_t   bloodTrailShader;
	qhandle_t   bloodTrailShader2;
	qhandle_t   bloodTrailShaderOld;

	qhandle_t   numberShaders[11];

	qhandle_t   shadowMarkShader;
	qhandle_t   shadowMarkShaderNew[MAX_ALT_SHADERS];

	qhandle_t   botSkillShaders[6];

	// wall mark shaders
	qhandle_t   wakeMarkShader;
	qhandle_t   bloodMarkShader;
	qhandle_t   bloodMarkShaderOld;
	qhandle_t   bulletMarkShader;
	qhandle_t   bulletMarkNoPicMipShader;
	qhandle_t   burnMarkShader;
	qhandle_t   burnMarkNoPicMipShader;
	qhandle_t   holeMarkShader;
	qhandle_t   holeMarkNoPicMipShader;
	qhandle_t   lightningTrailShader;   // cg_lightningTrail: alternative LG trail ribbon
	qhandle_t   energyMarkShader;
	qhandle_t   energyMarkNoPicMipShader;

	qhandle_t   energyMarkPlasmaShader; // be

	// powerup shaders
	qhandle_t freezeShader;
	qhandle_t freezeMarkShader;
	qhandle_t frozenGibTrailShader;
	qhandle_t   quadShader;
	qhandle_t   quadShaderDye;
	qhandle_t   redQuadShader;
	qhandle_t   redQuadWeaponShader;
	qhandle_t   quadWeaponShader;
	qhandle_t   quadWeaponShaderDye;
	qhandle_t   fragEffectShader;
	qhandle_t   invisShader;
	qhandle_t   regenShader;
	qhandle_t   battleSuitShader;
	qhandle_t   battleSuitShaderDye;
	qhandle_t   battleWeaponShader;
	qhandle_t   battleWeaponShaderDye;
	qhandle_t   hastePuffShader;
	qhandle_t   redKamikazeShader;
	qhandle_t   blueKamikazeShader;

	// powerup icons
	qhandle_t   quadDamageIcon;
	qhandle_t   battleSuitIcon;
	qhandle_t   hasteIcon;
	qhandle_t   invisIcon;
	qhandle_t   regenIcon;
	qhandle_t   flightIcon;
	qhandle_t   flagIcon_red;
	qhandle_t   flagIcon_blue;
	qhandle_t   teleporterIcon;
	qhandle_t   medkitIcon;
	qhandle_t   unknownSkinIcon;

	// weapon effect models
	qhandle_t   bulletFlashModel;
	qhandle_t   ringFlashModel;
	qhandle_t   dishFlashModel;
	qhandle_t   lightningExplosionModel;

	// weapon effect shaders
	qhandle_t   railExplosionShader;
	qhandle_t   railExplosionShaderNoPicMip;
	qhandle_t   plasmaExplosionShader;
	qhandle_t   plasmaExplosionShaderNoPicMip;
	qhandle_t   plasmaNewExplosionShader;
	qhandle_t   plasmaNewExplosionShaderNoPicMip;
	qhandle_t   bulletExplosionShader;
	qhandle_t   bulletExplosionShaderNoPicMip;
	qhandle_t   rocketExplosionShader;
	qhandle_t   rocketExplosionShaderNoPicMip;
	qhandle_t   rocketNewExplosionShader;
	qhandle_t   rocketNewExplosionShaderNoPicMip;
	qhandle_t   rocketNewModel;
	qhandle_t   grenadeExplosionShader;
	qhandle_t   grenadeExplosionShaderNoPicMip;
	qhandle_t   bfgExplosionShader;
	qhandle_t   bfgExplosionShaderNoPicMip;
	qhandle_t   bloodExplosionShader;
	qhandle_t   bloodExplosionNoPicMipShader;
	qhandle_t   bloodExplosionShaderOld;
	qhandle_t   bloodExplosionShaderNew[MAX_ALT_SHADERS];
	// pre-alpha shaders
	qhandle_t   plasmaOldBallShader;
	qhandle_t   plasmaOldBallNoPicMipShader;
	qhandle_t   plasmaOldExplosionShader;
	qhandle_t   plasmaOldExplosionNoPicMipShader;
	qhandle_t   plasmaQLBallShader;
	qhandle_t   plasmaExplosionQLShader;
	qhandle_t   plasmaBallColorShader;
	qhandle_t   plasmaBallColorOldShader;
	qhandle_t   plasmaExplosionColorShader;
	qhandle_t   plasmaExplosionColorOldShader;

	// special effects models
	qhandle_t   teleportEffectModel;
	qhandle_t   teleportEffectShader;
	qhandle_t   teleporterStarsShader;
	qhandle_t   invulnerabilityPowerupModel;

	// scoreboard headers
	qhandle_t   scoreboardName;
	qhandle_t   scoreboardPing;
	qhandle_t   scoreboardScore;
	qhandle_t   scoreboardTime;

	// BE scoreboard
	qhandle_t   scoreboardBEScore;
	qhandle_t   scoreboardBEStar;
	qhandle_t   scoreboardBEEye;
	qhandle_t   scoreboardBESignal;
	qhandle_t   scoreboardBENoSignal;
	qhandle_t   scoreboardBEExclamation;
	qhandle_t   scoreboardBEClock;
	qhandle_t   scoreboardBELeaderboard;
	qhandle_t   scoreboardBEReady;




	// medals shown during gameplay
	qhandle_t   medalImpressive;
	qhandle_t   medalExcellent;
	qhandle_t   medalGauntlet;
	qhandle_t   medalDefend;
	qhandle_t   medalAssist;
	qhandle_t   medalCapture;
	cgMedalAtlas_t medalAtlas[CG_MEDAL_TYPE_COUNT];
	qhandle_t   blender180Shader;

	//superhud
	qhandle_t   obituariesGrenadeDirect;
	qhandle_t   obituariesRocketDirect;
	qhandle_t   obituariesBFGDirect;
	qhandle_t   obituariesDrowned;
	qhandle_t   obituariesMelted;
	qhandle_t   obituariesLava;
	qhandle_t   obituariesTelefrag;
	qhandle_t   obituariesFallenCrashed;
	qhandle_t   obituariesFalling;
	qhandle_t   obituariesSkull;
	qhandle_t   obituariesDroppedQuad;
	qhandle_t   obituariesDroppedBattlesuit;
	qhandle_t   obituariesDroppedHaste;
	qhandle_t   obituariesDroppedInvis;
	qhandle_t   obituariesDroppedRegen;
	qhandle_t   obituariesDroppedFlight;
	qhandle_t   obituariesDroppedFlag;

	qhandle_t  arrowUp;
	qhandle_t  arrowDown;

	qhandle_t  tempAccIcon;

	qhandle_t cursor;
	qhandle_t selectCursor;
	qhandle_t sizeCursor;
	qhandle_t customShader[16];
	qhandle_t circleShader;
	qhandle_t killcamReplayShader;

	// team tasks
	qhandle_t teamTasksAttack;
	qhandle_t teamTasksDefence;
	qhandle_t teamTasksWatch;
	qhandle_t teamTasksDead;
	qhandle_t teamTasksYes;
	qhandle_t teamTasksNo;
	qhandle_t teamTasksThanks;
	qhandle_t teamTasksLocation;
	qhandle_t teamTasksTarget;
	qhandle_t teamTasksRedarmor;
	qhandle_t teamTasksMegahealth;
	qhandle_t teamTasksQuad;
	qhandle_t teamTasksRegen;
	qhandle_t teamTasksBattlesuit;
	qhandle_t teamTasksHaste;
	qhandle_t teamTasksYellowarmor;
	qhandle_t teamTasksHealth;
	qhandle_t teamTasksMedic;
	qhandle_t teamTasksWarning;
	qhandle_t teamTasksFlag;
	qhandle_t worldFlagsFlagTaken;
	qhandle_t worldFlagsFlagTaken_marker;
	qhandle_t teamTasksFlagcarrier;
	// team tasks pickup items
	qhandle_t teamTasksRedarmorPickup;
	qhandle_t teamTasksMegahealthPickup;
	qhandle_t teamTasksYellowarmorPickup;
	// team tasks overhead sprites (world only)
	qhandle_t teamTasksYesSprite;
	qhandle_t teamTasksNoSprite;
	qhandle_t teamTasksThanksSprite;
	qhandle_t teamTasksLocationSprite;
	qhandle_t teamTasksMedicSprite;
	qhandle_t teamTasksWarningSprite;
	qhandle_t teamTasksFlagcarrierSprite;
	qhandle_t teamTasksRedarmorPickupSprite;
	qhandle_t teamTasksMegahealthPickupSprite;
	qhandle_t teamTasksYellowarmorPickupSprite;
	/*====================
	team tasks hud markers
	====================*/
	qhandle_t teamTasksAttack_marker;
	qhandle_t teamTasksDefence_marker;
	qhandle_t teamTasksWatch_marker;
	qhandle_t teamTasksDead_marker;
	qhandle_t teamTasksYes_marker;
	qhandle_t teamTasksNo_marker;
	qhandle_t teamTasksThanks_marker;
	qhandle_t teamTasksLocation_marker;
	qhandle_t teamTasksTarget_marker;
	qhandle_t teamTasksRedarmor_marker;
	qhandle_t teamTasksMegahealth_marker;
	qhandle_t teamTasksQuad_marker;
	qhandle_t teamTasksRegen_marker;
	qhandle_t teamTasksBattlesuit_marker;
	qhandle_t teamTasksHaste_marker;
	qhandle_t teamTasksYellowarmor_marker;
	qhandle_t teamTasksHealth_marker;
	qhandle_t teamTasksMedic_marker;
	qhandle_t teamTasksWarning_marker;
	qhandle_t teamTasksFrozen_marker;
	qhandle_t teamTasksFlag_marker;
	qhandle_t teamTasksFlagcarrier_marker;
	// team tasks item pickup markers
	qhandle_t teamTasksRedarmorPickup_marker;
	qhandle_t teamTasksMegahealthPickup_marker;
	qhandle_t teamTasksYellowarmorPickup_marker;
	// team tasks misc
	qhandle_t teamTasksCircle;
	qhandle_t teamTasksSmart;
	qhandle_t teamTasksWheelbg;
	qhandle_t teamTasksPointing;
	qhandle_t teamTasksUnknown;
	qhandle_t teamTasksPickupEmpty;

	// sounds
	sfxHandle_t quadSound;
	sfxHandle_t tracerSound;
	sfxHandle_t selectSound;
	sfxHandle_t useNothingSound;
	sfxHandle_t wearOffSound;
	sfxHandle_t footsteps[FOOTSTEP_TOTAL][4];
	qhandle_t vsAmmoGenericIcon;
	qhandle_t vsArmorGenericIcon;
	qhandle_t vsDeadIcon;
	qhandle_t vsEnviroIcon;
	qhandle_t vsExplosionIcon;
	qhandle_t vsFootstepsIcon;
	sfxHandle_t vsGrappleFireSound;
	qhandle_t vsGrappleIcon;
	sfxHandle_t vsGrapplePullSound;
	qhandle_t vsHasteIcon;
	qhandle_t vsHealth25Icon;
	qhandle_t vsHealth50Icon;
	qhandle_t vsHealth5Icon;
	qhandle_t vsJumpIcon;
	qhandle_t vsJumpPadIcon;
	qhandle_t vsKeyIcon;
	qhandle_t vsLandIcon;
	qhandle_t vsMegaHealthIcon;
	qhandle_t vsPain100Icon;
	qhandle_t vsPain25Icon;
	qhandle_t vsPain50Icon;
	qhandle_t vsPain75Icon;
	qhandle_t vsPowerupIcon;
	qhandle_t vsQuadIcon;
	qhandle_t vsShardIcon;
	qhandle_t vsSpawnIcon;
	qhandle_t vsTauntIcon;
	qhandle_t vsTeleportIcon;
	qhandle_t vsWeaponGenericIcon;
	qhandle_t vsWeaponIcon[MAX_WEAPONS];
	qhandle_t vsWeaponSwapIcon;
	sfxHandle_t sfx_lghit1;
	sfxHandle_t sfx_lghit2;
	sfxHandle_t sfx_lghit3;
	sfxHandle_t sfx_ric1;
	sfxHandle_t sfx_ric2;
	sfxHandle_t sfx_ric3;
	sfxHandle_t sfx_railg;
	sfxHandle_t sfx_rockexp;
	sfxHandle_t sfx_plasmaexp;
	sfxHandle_t gibSound;
	sfxHandle_t gibBounce1Sound;
	sfxHandle_t gibBounce2Sound;
	sfxHandle_t gibBounce3Sound;
	sfxHandle_t teleInSound;
	sfxHandle_t teleOutSound;
	sfxHandle_t noAmmoSound;
	sfxHandle_t lowAmmoSound;
	sfxHandle_t respawnSound;
	sfxHandle_t talkSound;
	sfxHandle_t landSound;
	sfxHandle_t fallSound;
	sfxHandle_t jumpPadSound;

	sfxHandle_t oneMinuteSound;
	sfxHandle_t fiveMinuteSound;
	sfxHandle_t suddenDeathSound;

	sfxHandle_t threeFragSound;
	sfxHandle_t twoFragSound;
	sfxHandle_t oneFragSound;

	sfxHandle_t hitLowestSound;
	sfxHandle_t hitLowSound;
	sfxHandle_t hitSound;
	sfxHandle_t hitSounds[4];
	sfxHandle_t hitHighSound;
	sfxHandle_t fragSound;
	sfxHandle_t hitSoundHighArmor;
	sfxHandle_t hitSoundLowArmor;
	sfxHandle_t hitTeamSound;
	sfxHandle_t gotDamageSounds[4];
	sfxHandle_t impressiveSound;
	sfxHandle_t excellentSound;
	sfxHandle_t deniedSound;
	sfxHandle_t humiliationSound;
	sfxHandle_t assistSound;
	sfxHandle_t defendSound;
	sfxHandle_t firstImpressiveSound;
	sfxHandle_t firstExcellentSound;
	sfxHandle_t firstHumiliationSound;

	sfxHandle_t takenLeadSound;
	sfxHandle_t tiedLeadSound;
	sfxHandle_t lostLeadSound;

	sfxHandle_t voteNow;
	sfxHandle_t votePassed;
	sfxHandle_t voteFailed;

	sfxHandle_t watrInSound;
	sfxHandle_t watrOutSound;
	sfxHandle_t watrUnSound;

	sfxHandle_t flightSound;
	sfxHandle_t medkitSound;

	sfxHandle_t weaponHoverSound;

	// teamplay sounds
	sfxHandle_t captureAwardSound;
	sfxHandle_t redScoredSound;
	sfxHandle_t blueScoredSound;
	sfxHandle_t redLeadsSound;
	sfxHandle_t blueLeadsSound;
	sfxHandle_t teamsTiedSound;

	sfxHandle_t captureYourTeamSound;
	sfxHandle_t captureOpponentSound;
	sfxHandle_t returnYourTeamSound;
	sfxHandle_t returnOpponentSound;
	sfxHandle_t takenYourTeamSound;
	sfxHandle_t takenOpponentSound;

	sfxHandle_t redFlagReturnedSound;
	sfxHandle_t blueFlagReturnedSound;
	sfxHandle_t neutralFlagReturnedSound;
	sfxHandle_t enemyTookYourFlagSound;
	sfxHandle_t enemyTookTheFlagSound;
	sfxHandle_t yourTeamTookEnemyFlagSound;
	sfxHandle_t yourTeamTookTheFlagSound;
	sfxHandle_t youHaveFlagSound;
	sfxHandle_t yourBaseIsUnderAttackSound;
	sfxHandle_t holyShitSound;

	// tournament sounds
	sfxHandle_t count3Sound;
	sfxHandle_t count2Sound;
	sfxHandle_t count1Sound;
	sfxHandle_t countFightSound;
	sfxHandle_t countPrepareSound;

	sfxHandle_t regenSound;
	sfxHandle_t protectSound;
	sfxHandle_t n_healthSound;
	sfxHandle_t hgrenb1aSound;
	sfxHandle_t hgrenb2aSound;
	sfxHandle_t wstbimplSound;
	sfxHandle_t wstbimpmSound;
	sfxHandle_t wstbimpdSound;
	sfxHandle_t wstbactvSound;

	sfxHandle_t pingSimpleSound;
	sfxHandle_t pingDeathSound;
	sfxHandle_t pingAcceptSound;
	sfxHandle_t pingDenySound;
	sfxHandle_t pingAttentionSound;
	sfxHandle_t pingPickupSound;
	sfxHandle_t pingSimpleSoundNew;
	sfxHandle_t pingAcceptSoundNew;
	sfxHandle_t pingDenySoundNew;

	sfxHandle_t freezeSoundReplacement;

	sfxHandle_t roundWarmup321Sound;
	sfxHandle_t roundWarmup0Sound;

	sfxHandle_t lastStandingSound;

} cgMedia_t;

typedef struct osp_decal_s
{
	int v1;
	int v2;
	int v3;
	int v4;
	float v5;
	float v6;
	float v7;
	float v8;
	float v9;
	float v10;
	float v11;
} osp_decal_t;

typedef struct playerColorsOverride_s
{
	qboolean isRailColorSet;
	qboolean isModelColorSet;
	qboolean isFrozenColorSet;
	qboolean isLightningColorSet;

} playerColorsOverride_t;

typedef struct weaponStats_s
{
	int hitsStart;
	int shotsStart;
	int lastAmmo;
	int lastAttackTime;
	int hitsCurrent;
	int damageFixed;
	qboolean onTrack;
} customWeaponStats_t;


typedef struct
{
	int hits;
	int shots;
	int kills;
	int deaths;
	int pickUps;
	int drops;
	float accuracy;
} weaponStats_t;

typedef struct
{
	// == text colors ==
	vec4_t title;
	// == bg colors ==
	vec4_t headerBg;
	vec4_t bodyBg;
} scoreboardColors_t;

typedef struct
{
	qboolean infoValid;
	float kdratio;
	float efficiency;
	int dmgGiven;
	int dmgReceived;
	float teamDamage;
	float damageRatio;
	float lastAccuracy;

	int score, suicides, teamKills; // statsinfo only
	int kills, deaths;
	int wins, losses;
	int caps, assists, defences, returns;
	int flagTime;

	int lastTrackedWeapon;

	int armor;
	int health;

	int megahealth;
	int ra;
	int ya;
	int ga;

	int statsLastRequestTime;
	weaponStats_t stats[WP_NUM_WEAPONS];
} newStatsInfo_t;



#define CG_BE_FEATURE_ENABLED(feature) (cgs.beFeaturesEnabled & (feature))



#define CG_SHADOW_ITEMS_CAT_HEALTH      (1 << 0)
#define CG_SHADOW_ITEMS_CAT_ARMOR       (1 << 1)
#define CG_SHADOW_ITEMS_CAT_WEAPON      (1 << 2)
#define CG_SHADOW_ITEMS_CAT_AMMO        (1 << 3)
#define CG_SHADOW_ITEMS_CAT_POWERUP     (1 << 4)
#define CG_SHADOW_ITEMS_CAT_FLAG        (1 << 5)
#define CG_SHADOW_ITEMS_CATEGORY_MASK   (CG_SHADOW_ITEMS_CAT_HEALTH | CG_SHADOW_ITEMS_CAT_ARMOR | CG_SHADOW_ITEMS_CAT_WEAPON | CG_SHADOW_ITEMS_CAT_AMMO | CG_SHADOW_ITEMS_CAT_POWERUP | CG_SHADOW_ITEMS_CAT_FLAG)


// Team task flags (bitmask for cg_teamTask)
#define CG_TEAMTASK_ENABLED        (1 << 0)  // 1 - Enable team task markers
#define CG_TEAMTASK_MARKSOUND      (1 << 1)  // 2 - Play sound when marking
#define CG_TEAMTASK_ONDEATH        (1 << 2)  // 4 - Show marker when player dies
#define CG_TEAMTASK_HUDMARKER      (1 << 3)  // 8 - Show markers on HUD
#define CG_TEAMTASK_SHOWNAME       (1 << 4)  // 16 - Show player name below mark when hovering
#define CG_TEAMTASK_UNIQUECOLORS   (1 << 5)  // 32 - Use unique colors
#define CG_TEAMTASK_SHOWDISTANCE   (1 << 6)  // 64 - Show distance in meters
#define CG_TEAMTASK_SHOWWITHOUTHOVER (1 << 7)  // 128 - Show name/distance without aiming at mark

#define CG_DAMAGEPLUMS_ENABLE      1
#define CG_DAMAGEPLUMS_STACK       2
#define CG_DAMAGEPLUMS_NOCOLOR     4
#define CG_DAMAGEPLUMS_ACTIVE      (CG_DAMAGEPLUMS_ENABLE | CG_DAMAGEPLUMS_STACK | CG_DAMAGEPLUMS_NOCOLOR)
/* Border damage plums: scale edge offset toward crosshair (1 = on edge, lower = inward) */
#define CG_DAMAGE_PLUM_BORDER_POS_SCALE    0.9f


/* shotgun spread patterns, by the physics (CS 806) or a QL server (CS 940): CG_ShotgunPatternType */
#define  SGP_VQ3    0   /* VQ3: 11 pellets, random spread 700 */
#define  SGP_CPM    1   /* OSP promode and CQ3: 16 pellets, table * 900 + random */
#define  SGP_CPMA   2   /* CPMA: 16 pellets, fixed table * 1000 */
#define  SGP_QL     3   /* Quake Live: 20 pellets on 3 fixed rings */
int CG_ShotgunPatternType(void);

#define  CS_OSP_CUSTOM_CLIENT_DEFAULT 47
#define  CS_OSP_CUSTOM_CLIENT2_DEFAULT 0



typedef struct cgs_osp_s
{
	qhandle_t configString_0x368;
	fileHandle_t logFileHandle;
	int unknown_variable_329;
	int server_mode;
	vec3_t rail_color;
	int custom_client;
	int custom_client_2;
	int allow_pmove;
	int serverConfigMinimumTimenudge;
	int serverConfigMaximumTimenudge;
	int serverConfigMinimumMaxpackets;
	int serverConfigMaximumMaxpackets;
	int nextCvarsUpdateTime;
	// int cvarsUpdateDelay;
	qboolean isOSPv1;
	qboolean isOSPbe;	/* gameversion "OSP v1.03be": OSP2-BE's qagame, missiles carry their owner (s.otherEntityNum) */
	int stats_mask;
	int stats_shift;
	qhandle_t quadSoundTime;

	int numberOfStringsMotd;
	char motd[8][64];

	char testFont[MAX_QPATH];
	int custom_gfx_number;
	int custom_gfx[16][8];
	qboolean clanBaseTeamDM;
	int gameTypeFreeze;
	qhandle_t flagStatus;
	qhandle_t redflag;
	qhandle_t blueflag;
	qhandle_t unknown_variable_609;
	qhandle_t decals_number;
	qhandle_t unknown_variable_611;
	int decalOSPShaderCopyCount;
	osp_decal_t decals[32];
	qhandle_t blender180ShaderCopy[17];
	qhandle_t decalOSPShader[17];
	qhandle_t unknown_variable_999;
	int osp_teamcount1;
	int osp_teamcount2;
	qboolean lastStandingSoundPlayed1;
	qboolean lastStandingSoundPlayed2;
	qhandle_t unknown_variable_1002;
	qhandle_t pingPrintTime;
	float pingMs;
	int pingCount;
	char pingString[16];
	qhandle_t pingStringPositionX;
	qhandle_t unknown_variable_1011;
	qhandle_t hboxShader;
	qhandle_t hboxShader_nocull;
	playerColors_t myColors;
	playerColorsOverride_t myColorsOverride;
	playerColors_t teamColors;
	playerColorsOverride_t teamColorsOverride;
	playerColors_t enemyColors;
	playerColorsOverride_t enemyColorsOverride;
	int lastHitTime;
	int lastHitDamage;
	struct
	{
		qboolean forceChat;
		qboolean key[8];
	} shud;
	struct
	{
		qboolean key[4];
		qboolean scoreboard;
	} chud;
} cgs_osp_t;


/*
 * cgs_t — data loaded from gamestate (configstrings, media, rules).
 * Changes on map/gamestate/configstring updates. Not cleared on tournament restart.
 * Examples: cgs.gametype, cgs.media, cgs.clientinfo, cgs.mapname.
 */
typedef struct
{
	gameState_t     gameState;          // gamestate from server
	glconfig_t      glconfig;           // rendering configuration
	float           screenXScale_Old;       // derived from glconfig
	float           screenYScale_Old;
	float           screenXBias_Old;

	float                 screenXScale;
	float                 screenYScale;

	float                 screenXBias;
	float                 screenYBias;

	float                 screenXmin;
	float                 screenXmax;

	float                 screenYmin;
	float                 screenYmax;

	int             serverCommandSequence;  // reliable command stream counter
	int             processedSnapshotNum;// the number of snapshots cgame has requested

	qboolean        localServer;        // detected on startup by checking sv_running
	qboolean        cheatsEnabled;      // detected on startup by checking sv_cheats

	// parsed from serverinfo
	gametype_t      gametype;
	int             dmflags;
	int             teamflags;
	int             fraglimit;
	int             capturelimit;
	int             timelimit;
	int             timelimitMsec;
	int             maxclients;
	char            mapname[MAX_QPATH];
	char            redTeam[MAX_QPATH];
	char            blueTeam[MAX_QPATH];
	// qboolean        isOspServer;            // g_unlagged is not osp
	// I'm not sure how to distinguish OSP and baseq3a servers

	int             voteTime;
	int             voteYes;
	int             voteNo;
	qboolean        voteModified;           // beep whenever changed
	char            voteString[MAX_STRING_TOKENS];

	int             teamVoteTime[2];
	int             teamVoteYes[2];
	int             teamVoteNo[2];
	qboolean        teamVoteModified[2];    // beep whenever changed
	char            teamVoteString[2][MAX_STRING_TOKENS];

	int             levelStartTime;

	int             scores1, scores2;       // from configstrings
	qboolean        deadInFreeze[MAX_CLIENTS];  /* clients dead in freeze (ctf/tdm unfreeze), from getdstatus */
	int             redflag, blueflag;      // flag status from configstrings
	int             flagStatus;
	int             roundStartState; // 0 - not registered, 1 - started, 2 - warmup.
	//
	// locally derived information from gamestate
	//
	qhandle_t       gameModels[MAX_MODELS];
	sfxHandle_t     gameSounds[MAX_SOUNDS];

	int             numInlineModels;
	qhandle_t       inlineDrawModel[MAX_MODELS];
	vec3_t          inlineModelMidpoints[MAX_MODELS];

	clientInfo_t    clientinfo[MAX_CLIENTS];

	// teamchat width is *3 because of embedded color codes
	char            teamChatMsgs[TEAMCHAT_HEIGHT][TEAMCHAT_WIDTH * 3 + 1];
	int             teamChatMsgTimes[TEAMCHAT_HEIGHT];
	int             teamChatPos;
	int             teamLastChatPos;

	beChatHistory_t beChatHistory;

	// // orders
	// int currentOrder;
	// qboolean orderPending;
	// int orderTime;
	// int acceptOrderTime;
	// int acceptTask;
	// int acceptLeader;

	qboolean        customModelSound;
	sfxHandle_t     mySounds[MAX_CUSTOM_SOUNDS];
	sfxHandle_t     teamSounds[MAX_CUSTOM_SOUNDS];
	sfxHandle_t     enemySounds[MAX_CUSTOM_SOUNDS];
	footstep_t      myFootsteps;
	footstep_t      teamFootsteps;
	footstep_t      enemyFootsteps;

	// media
	cgMedia_t       media;
	cgs_osp_t osp;

	/* BE (OSP2-BE) settings - flattened from cgs.be */
	int             beDisableFeatures;    /* server-disabled features bitmask */
	int             beTourneyMode;        /* CS 889 bitmask */
	int             beTourneyLockedMaxfps;
	int             beEnabled;            /* cached be_enabled.integer */
	int             beFeaturesEnabled;    /* final bitmask: enabled features */
	qboolean        damageInfoAllowed;    /* cached: CA=true, else BE|OSP */
	qboolean        beMarkedTeam[MAX_CLIENTS];
	/* Base team colors from cvars (before cg_myTeam remapping) */
	vec4_t          baseRedTeamColor;
	vec4_t          baseBlueTeamColor;

	/* Effective team colors used for rendering after cg_myTeam remapping */
	vec4_t          beRedTeamColor;
	vec4_t          beBlueTeamColor;
	vec4_t          bePlayerIndicatorColor;
	vec4_t          bePlayerIndicatorBgColor;
	vec4_t          beEmojiListBgColor;
	vec4_t          beChatWindowBgColor;
	vec2_t          bePlayerIndicatorFontSize;
	vec2_t          beAccuracyFontSize;
	beChatWindowMetrics_t beChatMetrics;
	customWeaponStats_t beWeaponStats[WP_NUM_WEAPONS];
	qboolean        beSupportedServer;
	qboolean        engineFontAtlas;    /* trap_R_RegisterFontAtlas_Q3E available + TTF preloaded */
	vec3_t          beBrightWeaponsColor[WP_NUM_WEAPONS];
	qboolean        beBrightWeaponsBeinfoSet[WP_NUM_WEAPONS];
	vec3_t      beFlashColor[WP_NUM_WEAPONS];       /* beinfo flashcolor_weapon_* */
	qboolean    beFlashColorSet[WP_NUM_WEAPONS];
	float           beBrightWeaponsBeinfoOpaque[WP_NUM_WEAPONS];
	vec4_t          beBrightItemsColor[MAX_ITEMS];
	qboolean        beBrightItemsBeinfoSet[MAX_ITEMS];
	qboolean        beBrightItemsBeinfoAlphaSet[MAX_ITEMS];   /* beinfo color had an alpha: it wins over cg_brightItemsOpaque */
	team_t          beMyTeam;
	int             beServerEnableBreath;
	int             killConfirmMode;      /* g_killConfirm from CS_SERVERINFO */
	int             sv_fps;      /* CS_SYSTEMINFO sv_fps; default 20 if missing */
	int             beAutohop;   /* legacy; unused — client +autojump / cg_autoHop */
	int             ratFlags;    /* g_altFlags from CS_SERVERINFO */
	qboolean        missilePredictEnabled; /* CS_OSP2BE_PREDICT pr & 1 */
	qboolean        qlMovement;            /* qalive (Quake Live) server: predict with bg_pmove_ql.c */
	int             missilePrestep;
	qboolean        missileClockAttack;    /* CS_OSP2BE_PREDICT mc 1 (ruthless): server trTime = our fire time - pre */
	int             missileClockLimit;     /* CS_OSP2BE_PREDICT ml: how far back the server launches (0 unknown) */
	qboolean        lgKnockbackPredict;    /* CS_OSP2BE_PREDICT kb 1: server sends lgkb / lgkbclear (Devotion) */
	int             hitscanTrailBack;      /* CS_OSP2BE_PREDICT hb: server unions the victim box with its pose hb ms earlier */
	int             hitscanTrailFwd;       /* hn: and hn ms later (G_TimeShiftClient) */
	qboolean        selfSplashPredict;     /* CS_OSP2BE_PREDICT sj 1: own rocket jump push predicted (BG_ApplySelfSplash) */
	float           selfSplashKnockback;   /* sj kn: g_knockback */
	int             selfSplashRlDamage;    /* sj rsd: RL splash damage without quad */
	int             selfSplashRlRadius;    /* sj rsr */
	int             selfSplashNewExplosions; /* sj ne: g_newExplosions line of sight */
	int             selfSplashThroughWalls;  /* sj dtw: g_damageThroughWalls */
	qboolean        selfSplashQLOn;          /* sj ql: server g_knockBackQL 1 */
	bgSelfSplashQL_t selfSplashQL;           /* qrs qmk qcr qz */
	float           muzzleForward;        /* CS_OSP2BE_PREDICT mz: shot start in front of the eye; 14 (Q3) if missing */
	float           muzzleForwardDucked;   /* CS_OSP2BE_PREDICT mzd: the same crouched */
	int             missilePredictRlSpeed;
	int             missilePredictPgSpeed;
	int             missilePredictBfgSpeed;
	qboolean        hitscanPredictEnabled; /* CS_OSP2BE_PREDICT pr & 2; use CG_HITSCAN_PREDICT_ON() */
	qboolean        hitscanPredictSeed;    /* MG/SG spread seeded from the command time */
	int             hitscanDamageMg;
	int             hitscanDamageSg;       /* per pellet (QL: the inner ring); -1 = the pattern's stock */
	int             hitscanDamageSgOuter;  /* QL: the middle and outer rings; -1 = as hitscanDamageSg */
	int             hitscanSgFalloff;      /* QL: damage off per hitscanSgFalloffRange units */
	int             hitscanSgFalloffRange;
	int             hitscanDamageLg;
	int             hitscanDamageRg;
	int             hitscanHitSizeLg;      /* CS 910 lgh / rgh (q3msk lg_hitSize / rg_hitSize): wide shaft / rail, */
	int             hitscanHitSizeRg;      /* the trace is a cube of +-size; 0 - a ray */	float           hitscanMgSpread;      /* MG spread, and crouched (QL ironsights) */
	float           hitscanMgSpreadDucked;
	float           hitscanQuadFactor;
	int             cs_pmove_lock_fps; /* CS 912: 0=off, >0=target FPS (q3msk-style lock) */
	qboolean        cs_pmove_lock_present; /* CS 912 received (even "0") */
	qboolean        pmove_fixed; /* CS_SYSTEMINFO: fixed pmove sampling (baseq3a parity) */
	int             pmove_msec; /* CS_SYSTEMINFO: pmove chunk ms when pmove_fixed */
	int             pmoveMode; /* PMODE_OSP, PMODE_BASEQ3A, PMODE_OSDF */
	/* CS 911: mode 1 = ruthless body; mode 3 = metarena single-token scale; else AABB cube */
	qboolean        hbEnabled;
	int             hbMode;
	float           hbWide;
	float           hbHgh;
	float           hbScale;

	qboolean        q3msk;        // Q3msk.net
	qboolean        ruthless;     /* q3a.space* hostname (colors ignored) */
	qboolean        q3mskRoundWarmup; /* q3msk/ruthless freeze team round warmup active */
	qboolean        gamename_unfreeze;  /* SERVERINFO gamename=unfreeze: demos only, the server itself is refused */
	qboolean        uf_baseq3;    /* UnFreeZe SERVERINFO path A */
	qboolean        uf_osp;
	qboolean        uf_rampjump;  /* default ON when gamename=unfreeze and key missing */
	qboolean        osdf_signature;
	int             pmove_phy_movetype; /* -1: PmoveSingle, >=0: phy_PmoveSingle movetype */
	newStatsInfo_t newStats;
	newStatsInfo_t statsAll[MAX_CLIENTS];
	int             itemCatalogMode; /* CS 890 leading hex nibble: bitmask 1=shadow 2=pui 4=spawns 8=tpexit */
	qboolean        serverHasXName; /* some CS_PLAYERS carried "xn" (extended name), set in CG_NewClientInfo */
} cgs_t;

/* Crosshair colors/distance (top-level global) */
typedef struct
{
	vec4_t color;
	vec4_t actionColor;
	vec4_t actionColorLow;
	vec4_t actionColorMid;
	vec4_t actionColorHigh;
	vec4_t decorColor;
	vec4_t decorActionColor;
	vec4_t decorActionColorLow;
	vec4_t decorActionColorMid;
	vec4_t decorActionColorHigh;
	int distance;
} crosshairData_t;

extern crosshairData_t crosshairData;

//==============================================================================

extern  cgs_t           cgs;
/* Scaled fullscreen rect: avoid CG_AdjustFrom640 call for 0,0,SCREEN_WIDTH,SCREEN_HEIGHT */
#define SCREEN_SCALED_W ((float)(SCREEN_WIDTH) * cgs.screenXScale_Old)
#define SCREEN_SCALED_H ((float)(SCREEN_HEIGHT) * cgs.screenYScale_Old)

extern  cg_t            cg;
extern  centity_t       cg_entities[MAX_GENTITIES];
extern  weaponInfo_t    cg_weapons[MAX_WEAPONS];
extern  itemInfo_t      cg_items[MAX_ITEMS];
extern  markPoly_t      cg_markPolys[MAX_MARK_POLYS];

extern vmCvar_t           osp_client;
extern vmCvar_t           cg_xName;
extern vmCvar_t           osp_hidden;
extern vmCvar_t           osp_debug;
extern vmCvar_t           cg_autoswitch;
extern vmCvar_t           cg_drawGun;
extern vmCvar_t           cg_zoomFov;
extern vmCvar_t           cg_zoomTime;
extern vmCvar_t           cg_zoomSensitivityAuto;
extern vmCvar_t           cg_zoomSensitivityMultiplier;
extern vmCvar_t           cg_fov;
extern vmCvar_t           cg_fovAspectAdjust;
extern vmCvar_t           cg_viewsize;
extern vmCvar_t           cg_stereoSeparation;
extern vmCvar_t           cg_shadows;
extern vmCvar_t           cg_gibs;
extern vmCvar_t           cg_draw2D;
extern vmCvar_t           cg_drawStatus;
extern vmCvar_t           cg_drawTimer;
extern vmCvar_t           cg_drawFPS;
extern vmCvar_t           cg_drawSnapshot;
extern vmCvar_t           cg_draw3dIcons;
extern vmCvar_t           cg_drawIcons;
extern vmCvar_t           cg_drawAmmoWarning;
extern vmCvar_t           cg_drawAttacker;
extern vmCvar_t           cg_drawCrosshair;
extern vmCvar_t           cg_drawCrosshairGauntlet;
extern vmCvar_t           cg_drawCrosshairMachinegun;
extern vmCvar_t           cg_drawCrosshairShotgun;
extern vmCvar_t           cg_drawCrosshairGrenadeLauncher;
extern vmCvar_t           cg_drawCrosshairRocketLauncher;
extern vmCvar_t           cg_drawCrosshairLightning;
extern vmCvar_t           cg_drawCrosshairRailgun;
extern vmCvar_t           cg_drawCrosshairPlasmagun;
extern vmCvar_t           cg_drawCrosshairBFG;
extern vmCvar_t           cg_drawCrosshairNames;
extern vmCvar_t           cg_drawRewards;
extern vmCvar_t           cg_crosshairSize;
extern vmCvar_t           cg_crosshairAspectRatioFix;
extern vmCvar_t           cg_crosshairHealth;
extern vmCvar_t           cg_crosshairX;
extern vmCvar_t           cg_crosshairY;
extern vmCvar_t           cg_brassTime;
extern vmCvar_t           cg_simpleItems;
extern vmCvar_t           cg_addMarks;
extern vmCvar_t           cg_lagometer;
extern vmCvar_t           cg_lagometerPingRange;
extern vmCvar_t           cg_lagometerDrawGrid;
extern vmCvar_t           cg_lagometerDelimiterStep;
extern vmCvar_t           cg_lagometerTab;
extern vmCvar_t           cg_railTrailTime;
extern vmCvar_t           cg_gun_x;
extern vmCvar_t           cg_gun_y;
extern vmCvar_t           cg_gun_z;
extern vmCvar_t           cg_centertime;
extern vmCvar_t           cg_runpitch;
extern vmCvar_t           cg_runroll;
extern vmCvar_t           cg_bobup;
extern vmCvar_t           cg_bobpitch;
extern vmCvar_t           cg_bobroll;
extern vmCvar_t           cg_swingSpeed;
extern vmCvar_t           cg_animSpeed;
extern vmCvar_t           cg_debugAnim;
extern vmCvar_t           cg_debugPosition;
extern vmCvar_t           cg_debugEvents;
extern vmCvar_t           cg_errorDecay;
extern vmCvar_t           cg_nopredict;
extern vmCvar_t           cg_noPlayerAnims;
extern vmCvar_t           cg_showmiss;
extern vmCvar_t           cg_footsteps;
extern vmCvar_t           cg_tracerChance;
extern vmCvar_t           cg_tracerWidth;
extern vmCvar_t           cg_tracerLength;
extern vmCvar_t           cg_thirdPersonRange;
extern vmCvar_t           cg_thirdPersonAngle;
extern vmCvar_t           cg_thirdPerson;
extern vmCvar_t           cg_teamChatTime;
extern vmCvar_t           cg_teamChatHeight;
extern vmCvar_t           cg_forceModel;
extern vmCvar_t           cg_predictItems;
extern vmCvar_t           cg_deferPlayers;
extern vmCvar_t           cg_drawTeamOverlay;
extern vmCvar_t           teamoverlay;
extern vmCvar_t           cg_stats;
extern vmCvar_t           cg_drawFriend;
extern vmCvar_t           cg_buildScript;
extern vmCvar_t           cg_paused;
extern vmCvar_t           com_blood;
extern vmCvar_t           cg_synchronousClients;
extern vmCvar_t           cg_cameraOrbit;
extern vmCvar_t           cg_cameraOrbitDelay;
// extern vmCvar_t           cg_timescaleFadeEnd;
// extern vmCvar_t           cg_timescaleFadeSpeed;
extern vmCvar_t           cg_timescale;
extern vmCvar_t           cg_scorePlums;
extern vmCvar_t           cg_smoothClients;
extern vmCvar_t           cg_cameraMode;
extern vmCvar_t           pmove_fixed;
extern vmCvar_t           pmove_msec;
extern vmCvar_t           phy_movetype;
extern vmCvar_t           phy_snapVectors;
extern vmCvar_t           phy_cpm_crouchslide_time;
extern vmCvar_t           phy_overbounce_fix;
extern vmCvar_t           cg_noTaunt;
extern vmCvar_t           cg_noProjectileTrail;
extern vmCvar_t           cg_oldRail;
extern vmCvar_t           cg_newRocket;
extern vmCvar_t           cg_altGrenades;
extern vmCvar_t           cg_altLightning;
extern vmCvar_t           cg_altPlasma;
extern vmCvar_t           cg_ammoCheck;
extern vmCvar_t           cg_autoAction;
extern vmCvar_t           cg_autoHop;
extern vmCvar_t           cg_clientLog;
extern vmCvar_t           cg_crosshairPulse;
extern vmCvar_t           cg_customLoc;
extern vmCvar_t           cg_damageSound;
extern vmCvar_t           cg_damageDraw;
extern vmCvar_t           cg_damageIndicatorScale;
extern vmCvar_t           cg_damageIndicatorOpaque;
extern vmCvar_t           cg_damageKick;
extern vmCvar_t           cg_deadBodyFilter;
extern vmCvar_t           cg_deadBodyBlack;
extern vmCvar_t           cg_deadBodyInvisible;
extern vmCvar_t           cg_drawDecals;
extern vmCvar_t           cg_drawPing;
extern vmCvar_t           cg_enableOSPHUD;
extern vmCvar_t           cg_shud;
extern vmCvar_t           cg_enableBreath;
extern vmCvar_t           cg_enemyColors;
extern vmCvar_t           cg_enemyModel;
extern vmCvar_t           cg_teamColors;
extern vmCvar_t           cg_teamModel;
extern vmCvar_t           cg_execVstr;
extern vmCvar_t           cg_fallKick;
extern vmCvar_t           cg_followkiller;
extern vmCvar_t           cg_followpowerup;
extern vmCvar_t           cg_followviewcam;
extern vmCvar_t           cg_forceColors;
extern vmCvar_t           cg_lightningImpact;
extern vmCvar_t           cg_lightningImpactCap;
extern vmCvar_t           cg_lightningTrail;
extern vmCvar_t           cg_lightningTrailTime;
extern vmCvar_t           cg_lightningTrailWidth;
extern vmCvar_t           cg_MaxlocationWidth;
extern vmCvar_t           cg_muzzleFlash;
extern vmCvar_t           cg_nochatbeep;
extern vmCvar_t           cg_noTeamChatBeep;
extern vmCvar_t           cg_NoMOTDDisplayDuringDemo;
extern vmCvar_t           cg_nomip;
extern vmCvar_t           cg_oversampleMouse;
extern vmCvar_t           cg_statScrollTime;
extern vmCvar_t           cg_q3compScoreboard;
extern vmCvar_t           cg_scoreTransparency;
extern vmCvar_t           cg_showPlayerLean;
extern vmCvar_t           cg_smoke_sg;
extern vmCvar_t           cg_smokegrowth_gl;
extern vmCvar_t           cg_smokegrowth_rl;
extern vmCvar_t           cg_smokeradius_gl;
extern vmCvar_t           cg_smokeradius_rl;
extern vmCvar_t           cg_smokedensity_gl;
extern vmCvar_t           cg_smokedensity_rl;
extern vmCvar_t           cg_smokeNew;
extern vmCvar_t           cg_killcam;
extern vmCvar_t           cg_smoothTime;
extern vmCvar_t           cg_visualSounds;
extern vmCvar_t           s_volume;
extern vmCvar_t           cg_autoFollow;
extern vmCvar_t           cg_swapSkins;
extern vmCvar_t           cg_teamRails;
extern vmCvar_t           cg_trueLightning;
extern vmCvar_t           cg_useScreenShotJPEG;
extern vmCvar_t           ch_3waveFont;
extern vmCvar_t           ch_ColorLocations;
extern vmCvar_t           cg_CrosshairColor;
extern vmCvar_t           cf_CrosshairNames;
extern vmCvar_t           ch_CrosshairNamesLeft;
extern vmCvar_t           ch_crosshairTeamInfo;
extern vmCvar_t           ch_drawHealthMeters;
extern vmCvar_t           ch_drawFlagNames;
extern vmCvar_t           ch_drawPickup;
extern vmCvar_t           ch_drawSpeed;
extern vmCvar_t           ch_TeamBackground;
extern vmCvar_t           cf_Following;
extern vmCvar_t           ch_FilterLocationsTeamchat;
extern vmCvar_t           ch_fragMessage;
extern vmCvar_t           ch_file;
extern vmCvar_t           cf_Fragmsg;
extern vmCvar_t           ch_graphs;
extern vmCvar_t           ch_InverseTeamChat;
extern vmCvar_t           ch_Obituaries;
extern vmCvar_t           ch_Pickupitem;
extern vmCvar_t           cf_Pickupstring;
extern vmCvar_t           ch_recordMessage;
extern vmCvar_t           cf_Scores;
extern vmCvar_t           cf_Statusbar;
extern vmCvar_t           ch_StatusbarFormat;
extern vmCvar_t           ch_statusbarStyle;
extern vmCvar_t           ch_teamBackground;
extern vmCvar_t           cf_Teamchat;
extern vmCvar_t           ch_TeamchatOnly;
extern vmCvar_t           ch_TeamCrosshairHealth;
extern vmCvar_t           cf_TeamCrosshairHealth;
extern vmCvar_t           ch_Teamoverlay;
extern vmCvar_t           cf_Teamoverlay;
extern vmCvar_t           cf_Vote;
extern vmCvar_t           ch_weaponList;
extern vmCvar_t           ch_weaponListBackground;
extern vmCvar_t           ch_weaponListDrawAll;
extern vmCvar_t           ch_weaponListFlash;
extern vmCvar_t           ch_Weaponswitch;
extern vmCvar_t           cf_WeaponSwitch;
extern vmCvar_t           cf_WeaponName;
extern vmCvar_t           cf_AmmoStatusbar;
extern vmCvar_t           cf_timer;
extern vmCvar_t           s_ambient;
extern vmCvar_t           cl_maxpackets;
extern vmCvar_t           cl_timenudge;
extern vmCvar_t           snaps;
extern vmCvar_t           r_shownormals;
extern vmCvar_t           r_fullbright;
extern vmCvar_t           r_lodCurveError;
extern vmCvar_t           r_showtris;
extern vmCvar_t           r_subdivisions;
extern vmCvar_t           r_znear;
extern vmCvar_t           handicap;
extern vmCvar_t           m_pitch;
extern vmCvar_t           com_maxfps;
extern vmCvar_t           cg_noLeadSounds;
extern vmCvar_t           cg_fragSound;
extern vmCvar_t           cg_lightningHide;
extern vmCvar_t           cg_lightningHideCrosshair;
extern vmCvar_t           cg_lightningSilent;
extern vmCvar_t           cg_delag;
extern vmCvar_t           cg_optimizePrediction;
extern vmCvar_t           cg_drawHitBox;
extern vmCvar_t           cg_projectileNudge;
extern vmCvar_t           cg_hideScores;

extern vmCvar_t           cg_playerModelColors;
extern vmCvar_t           cg_playerRailColors;
extern vmCvar_t           cg_playerFrozenColor;

extern vmCvar_t           cg_teamModelColors;
extern vmCvar_t           cg_teamRailColors;
extern vmCvar_t           cg_teamFrozenColor;
extern vmCvar_t           cg_teamFrozenFoe;

extern vmCvar_t           cg_enemyModelColorsUnique;
extern vmCvar_t           cg_enemyModelColors;
extern vmCvar_t           cg_enemyRailColors;
extern vmCvar_t           cg_enemyFrozenColor;

extern vmCvar_t           cg_spectGlow;
extern vmCvar_t           cg_spectOrigModel;
extern vmCvar_t           cg_hitSounds;
extern vmCvar_t           cg_playersXID;
extern vmCvar_t           cg_playersID;

extern vmCvar_t           cg_chatEnable;
extern vmCvar_t           cg_shudChatEnable;

extern vmCvar_t           cg_healthMid;
extern vmCvar_t           cg_healthLow;
extern vmCvar_t           cg_healthColorLevels;

extern vmCvar_t           ch_crosshairDecor;
extern vmCvar_t           ch_crosshair45;
extern vmCvar_t           ch_crosshairDecor45;
extern vmCvar_t           ch_crosshairOpaque;
extern vmCvar_t           ch_crosshairDecorOpaque;

extern vmCvar_t           ch_crosshairAction;
extern vmCvar_t           ch_crosshairActionColor;
extern vmCvar_t           ch_crosshairActionScale;
extern vmCvar_t           ch_crosshairActionTime;
extern vmCvar_t           ch_crosshairDecorSize;
extern vmCvar_t           ch_crosshairDecorAction;
extern vmCvar_t           ch_crosshairDecorActionColor;
extern vmCvar_t           ch_crosshairDecorActionScale;
extern vmCvar_t           ch_crosshairDecorActionTime;

extern vmCvar_t           ch_crosshairAutoScale;

extern vmCvar_t           cg_dlightGauntlet;
extern vmCvar_t           cg_dlightMG;
extern vmCvar_t           cg_dlightSG;
extern vmCvar_t           cg_dlightGL;
extern vmCvar_t           cg_dlightRL;
extern vmCvar_t           cg_dlightLG;
extern vmCvar_t           cg_dlightRG;
extern vmCvar_t           cg_dlightPG;
extern vmCvar_t           cg_dlightBFG;
extern vmCvar_t           cg_gunColor;
extern vmCvar_t           cg_gunOpaque;
extern vmCvar_t           cg_drawBrightWeapons;
extern vmCvar_t           cg_conObituaries;
extern vmCvar_t           cg_lightningHitsoundRateFix;
extern vmCvar_t           cg_stackHitSounds;
extern vmCvar_t           cg_stackHitSoundsTimeout;
extern vmCvar_t           cg_drawCenterMessages;
extern vmCvar_t           cg_predictStepOffset;
extern vmCvar_t         cg_uniqueColorTable;
extern vmCvar_t             cg_noVoteBeep;
extern vmCvar_t         cg_damageDrawFrame;
extern vmCvar_t         cg_damageFrameSize;
extern vmCvar_t         cg_damageFrameOpaque;
extern vmCvar_t         cg_shud_currentWeapons;
extern vmCvar_t         cg_hitBoxColor;
extern vmCvar_t         cg_drawGunForceAspect;
extern vmCvar_t         cg_drawOutline;
extern vmCvar_t         cg_teamOutlineColor;
extern vmCvar_t         cg_enemyOutlineColor;
extern vmCvar_t         cg_enemyOutlineColorUnique;
extern vmCvar_t         cg_enemyOutlineSize;
extern vmCvar_t         cg_teamOutlineSize;
extern vmCvar_t         cg_underwaterFovWarp;
extern vmCvar_t         cg_altBlood;
extern vmCvar_t         cg_altBloodColor;
extern vmCvar_t         cg_blackBlood;
extern vmCvar_t         cg_shotGunTracer;
extern vmCvar_t         cg_railRingsRadius;
extern vmCvar_t         cg_railRingsRotation;
extern vmCvar_t         cg_railRingsSpacing;
extern vmCvar_t         cg_railRingsSize;
extern vmCvar_t         cg_railStaticRings;
extern vmCvar_t         cg_gunPos;
extern vmCvar_t         cg_altShadow;
extern vmCvar_t         cg_altShadowColor;
extern vmCvar_t         cg_scoreboardShowId;
extern vmCvar_t         cg_teamIndicator;
extern vmCvar_t         cg_teamIndicatorColor;
extern vmCvar_t         cg_teamIndicatorOpaque;
extern vmCvar_t         cg_teamIndicatorBgColor;
extern vmCvar_t         cg_teamIndicatorBgOpaque;
extern vmCvar_t         cg_teamIndicatorOffset;
extern vmCvar_t         cg_teamIndicatorMaxLength;
extern vmCvar_t         cg_teamIndicatorAdjust;
extern vmCvar_t         cg_teamIndicatorFont;
extern vmCvar_t         cg_scoreboardBE;
extern vmCvar_t         cg_scoreboardFont;
extern vmCvar_t         cg_centerMessagesFont;
extern vmCvar_t         cg_railCustomChamber;
extern vmCvar_t         cg_altGrenadesColor;
extern vmCvar_t         cg_enemyGrenadesColor;
extern vmCvar_t         cg_itemFx;
extern vmCvar_t         cg_bubbleTrail;
extern vmCvar_t         cg_ignoreServerMessages;
extern vmCvar_t         cg_healthColor;
extern vmCvar_t         cg_healthLowColor;
extern vmCvar_t         cg_healthMidColor;
extern vmCvar_t         cg_redTeamColor;
extern vmCvar_t         cg_blueTeamColor;
extern vmCvar_t        cg_friendHudMarkerMaxDist;
extern vmCvar_t        cg_friendHudMarkerSize;
extern vmCvar_t        cg_friendHudMarkerMaxScale;
extern vmCvar_t        cg_friendHudMarkerMinScale;
extern vmCvar_t        cg_drawHudMarkers;
extern vmCvar_t        cg_friendsWallhack;
extern vmCvar_t        cg_drawAccuracy;
extern vmCvar_t        cg_accuracyFontSize;
extern vmCvar_t        cg_accuracyIconSize;
extern vmCvar_t         cg_accuracyFont;
extern vmCvar_t        ch_crosshairActionColorLow;
extern vmCvar_t        ch_crosshairActionColorMid;
extern vmCvar_t        ch_crosshairActionColorHigh;
extern vmCvar_t        ch_crosshairDecorActionColorLow;
extern vmCvar_t        ch_crosshairDecorActionColorMid;
extern vmCvar_t        ch_crosshairDecorActionColorHigh;
extern vmCvar_t     cg_markTeam;
extern vmCvar_t     cg_markTeamColor;
extern vmCvar_t     cg_mySound;
extern vmCvar_t     cg_teamSound;
extern vmCvar_t     cg_enemySound;
extern vmCvar_t     cg_scoreboardRtColors;
extern vmCvar_t     cg_scoreboardBtColors;
extern vmCvar_t     cg_scoreboardSpecColor;
extern vmCvar_t     cg_scoreboardDrawPowerUps;
extern vmCvar_t        cg_bestats_style;
extern vmCvar_t        cg_bestats_textSize;
extern vmCvar_t        cg_bestats_font;
extern vmCvar_t        cg_bestats_pos;
extern vmCvar_t         cg_bestats_bgColor;
extern vmCvar_t         cg_bestats_bgOpaque;
extern vmCvar_t         cg_bestats_spacingAdjust;
extern vmCvar_t         cg_bestats_widthCutoff;
extern vmCvar_t         cg_roundStats_autoaction;
extern vmCvar_t         cg_roundStats_textSize;
extern vmCvar_t         cg_roundStats_font;
extern vmCvar_t         cg_roundStats_pos;
extern vmCvar_t         cg_roundStats_bgColor;
extern vmCvar_t         cg_roundStats_bgOpaque;
extern vmCvar_t         cg_roundStats_borderColor;
extern vmCvar_t         cg_roundStats_spacingAdjust;
extern vmCvar_t         cg_roundStats_widthCutoff;
extern vmCvar_t         cg_teamIndicatorFade;
extern vmCvar_t         cg_teamIndicatorFadeRadius;
extern vmCvar_t         be_features;
extern vmCvar_t         compilation_build;
extern vmCvar_t         be_enabled;
extern vmCvar_t         cg_scoreboardTextSize;
extern vmCvar_t         cg_scoreboardScale;
extern vmCvar_t         cg_scoreboardWidth;
extern vmCvar_t         cg_scoreboardColors;
extern vmCvar_t         cg_clearOnLevelLoad;
extern vmCvar_t         cg_spectPOV;
extern vmCvar_t         cg_drawRealHeads;
extern vmCvar_t         cg_giveName;
extern vmCvar_t         cg_bestats_autoaction;
extern vmCvar_t         cg_zoomAutoReset;
extern vmCvar_t         cg_smoothDucking;
extern vmCvar_t         cg_respawnWeapon;
extern vmCvar_t         cg_exec_weapons;
extern vmCvar_t         cg_exec_mg;
extern vmCvar_t         cg_exec_sg;
extern vmCvar_t         cg_exec_gl;
extern vmCvar_t         cg_exec_rl;
extern vmCvar_t         cg_exec_lg;
extern vmCvar_t         cg_exec_rg;
extern vmCvar_t         cg_exec_pg;
extern vmCvar_t         cg_exec_gametypes;
extern vmCvar_t         cg_exec_dm;
extern vmCvar_t         cg_exec_tourney;
extern vmCvar_t         cg_exec_tdm;
extern vmCvar_t         cg_exec_ca;
extern vmCvar_t         cg_exec_ctf;
extern vmCvar_t         cg_exec_freeze;
extern vmCvar_t         cg_damagePlums;
extern vmCvar_t         cg_damagePlumsWeapons;
extern vmCvar_t         cg_damagePlumsColor;
extern vec4_t           cg_damagePlumsBaseColor;
extern vmCvar_t         cg_damagePlumSize;
extern vmCvar_t         cg_teamTaskMarkTime;
extern vmCvar_t         cg_teamTask;
extern vmCvar_t         cg_teamTaskScale;
extern vmCvar_t         cg_teamTaskOpaque;
extern vmCvar_t         cg_teamTaskFade;
extern vmCvar_t         cg_teamTaskFadeRadius;
extern vmCvar_t         cg_teamTaskFont;
extern vmCvar_t         cg_teamTaskWheel;
extern vmCvar_t         cg_teamTaskWheelSet;
extern vmCvar_t         cg_teamTaskWheelSensitivity;
extern vmCvar_t         cg_teamTaskWheelScale;
extern vmCvar_t         cg_storedSensitivity;
extern vmCvar_t         sensitivity;
extern vmCvar_t         cg_teamTaskThemeColor;
extern vmCvar_t         cg_teamTaskSmartDefault;
extern vmCvar_t         cg_teamTaskHudMarkerMaxDist;
extern vmCvar_t         cg_teamTaskHudMarkerSize;
extern vmCvar_t         cg_teamTaskHudMarkerMaxScale;
extern vmCvar_t         cg_teamTaskHudMarkerMinScale;
extern vmCvar_t         cg_printui;
extern vmCvar_t         cg_printui_template;
extern vmCvar_t         cg_printui_template2;
extern vmCvar_t         cg_chatColor;
extern vmCvar_t         cg_teamChatColor;
extern vmCvar_t         cg_countdownTimer;
extern vmCvar_t         cg_teamIndicatorFontSize;
extern vmCvar_t         cg_exec_intermission;
extern vmCvar_t         cg_exec_warmupEnded;
extern vmCvar_t         cg_exec_joinGame;
extern vmCvar_t         cg_exec_joinSpec;
extern vmCvar_t         cg_exec_gauntlet;
extern vmCvar_t         cg_exec_bfg;
extern vmCvar_t         cg_exec_shud;
extern vmCvar_t         cg_simpleItemsRadius;
extern vmCvar_t         cg_simpleItemsBob;
extern vmCvar_t         cg_brightWeaponsOpaque;
extern vmCvar_t         uc_sensitivity;
extern vmCvar_t         cg_teamTaskIconMinSize;
extern vmCvar_t         cg_noExplosions;
extern vmCvar_t         cg_noItemUseSound;
extern vmCvar_t         cg_hitSoundsQC;
extern vmCvar_t         cg_brightWeaponsShader;
extern vmCvar_t         teamoverlay2;
extern vmCvar_t         cg_friendsWallhackFrozen;
extern vmCvar_t         cg_teleportEffect;
extern vmCvar_t         be_infoVersionFont;
extern vmCvar_t         cl_reconnectArgs;
extern vmCvar_t         cg_altRail;
extern vmCvar_t         cg_altRailBeefy;
extern vmCvar_t         cg_teamTaskNewSounds;
extern vmCvar_t         cg_teamTaskVersion;
extern vmCvar_t         cg_freezeSoundFix;
extern vmCvar_t          cg_snow;
extern vmCvar_t         be_infoDetail;
extern vmCvar_t         cg_enhancedInterpolation;
extern vmCvar_t         cg_entityOverpolate;
extern vmCvar_t         cg_healthBarStyle;
extern vmCvar_t         cg_teamHealthBar;
extern vmCvar_t         cg_emojiListFont;
extern vmCvar_t         cg_emojiListBgColor;
extern vmCvar_t         cg_emojiListOpaque;
extern vmCvar_t         cg_battleSuitColor;
extern vmCvar_t         cg_enemyBattleSuitColor;
extern vmCvar_t         cg_mutePowerUpCountdown;
extern vmCvar_t         cg_myTeam;
extern vmCvar_t         cg_roundSound;
#ifdef CG_DEBUG_SERVER
extern vmCvar_t         cg_debugServer;
/* cg_debugPredict bits: 1 the state (CS 910), 2 missiles, 4 hitscan, 8 MG/SG seed */
extern vmCvar_t         cg_debugPredict;
#define CG_DBGP_STATE   1
#define CG_DBGP_MISSILE 2
#define CG_DBGP_HITSCAN 4
#define CG_DBGP_SEED    8   /* MG / SG seed: ours against the server's */
void CG_DebugPredictSeedServer(int weapon, const vec3_t point, int serverSeed);
#define CG_DBGP(bit)    (cg_debugPredict.integer & (bit))
void CG_DebugPredictStatus(const char* why);
#endif
extern vmCvar_t         cg_quadDamageColor;
extern vmCvar_t         cg_enemyQuadDamageColor;
extern vmCvar_t         cg_floatSpriteMaxDist;
extern vmCvar_t         cg_floatSpriteMinSize;
extern vmCvar_t         cg_altLightningColor;
extern vmCvar_t         cg_teamLightningColor;
extern vmCvar_t         cg_enemyLightningColor;
extern vmCvar_t         cg_enemyAltLightning;
extern vmCvar_t         cg_teamAltLightning;
extern vmCvar_t         cg_muteMyJump;
extern vmCvar_t         cg_muteWorldSounds;
extern vmCvar_t         cg_disableTextEffects;
extern vmCvar_t         cg_fragEffectTime;
extern vmCvar_t         cg_fragEffectColor;
extern vmCvar_t         cg_fragEffect;
extern vmCvar_t         cg_drawUniqueColors;
extern vmCvar_t         cg_killerGhost;
extern vmCvar_t         cg_numbersSet;
extern vmCvar_t         cg_oldFlags;
extern vmCvar_t         cg_drawBrightItems;
extern vmCvar_t         cg_brightItemsOpaque;
extern vmCvar_t         cg_myFootsteps;
extern vmCvar_t         cg_teamFootsteps;
extern vmCvar_t         cg_enemyFootsteps;
extern vmCvar_t         cg_oldMedals;
extern vmCvar_t         cg_damagePlumsTimeout;
extern vmCvar_t         cg_freezeShader;
extern vmCvar_t         cg_plasmaColor;
extern vmCvar_t         cg_enemyPlasmaColor;
extern vmCvar_t         cg_shudStyle;
extern vmCvar_t         cg_chatWindow;
extern vmCvar_t         cg_chatWindowMessageTime;
extern vmCvar_t         cg_chatWindowPos;
extern vmCvar_t         cg_chatWindowSize;
extern vmCvar_t         cg_chatWindowFont;
extern vmCvar_t         cg_chatWindowFontSize;
extern vmCvar_t         cg_beLastTellSender;
extern vmCvar_t         cg_chatWindowBgColor;
extern vmCvar_t         cg_chatWindowBgOpaque;
extern vmCvar_t         cg_chatWindowFavEmojis;
extern vmCvar_t         cg_chatWindowNumLock;
extern vmCvar_t         cg_drawSpawns;
extern vmCvar_t         cg_drawTPexit;
extern vmCvar_t         cg_shadowItems;
extern vmCvar_t         cg_worldFlags;
extern vmCvar_t         cg_oldFloatSprites;
extern vmCvar_t         pmove_float;
extern vmCvar_t         pmove_accurate;
extern vmCvar_t         be_fontShadowOffset;
extern vmCvar_t         be_ttfShadowOffset;
extern vmCvar_t         be_ttfScale;
extern vmCvar_t         be_ttfFontOffset;
extern vmCvar_t         cg_debugCon;
extern vmCvar_t         cg_kcEnemyColor;
extern vmCvar_t         cg_kcTeamColor;
extern vmCvar_t         cg_enemyAltShadowColor;
extern vmCvar_t         cg_playerXray;
extern vmCvar_t         cg_specMode;
extern vmCvar_t         cg_teamTaskSentPos;
extern vmCvar_t         cg_predictHitscan;
extern vmCvar_t         cg_predictKnockback;
extern vmCvar_t         cg_teamModelFilter;




extern vmCvar_t         cg_oldBlood;
extern vmCvar_t         cg_demoPanel;
extern vmCvar_t         cg_demoPanelHide;
extern vmCvar_t         cg_demoSeekStep;
extern vmCvar_t         cg_demoSeekSpeed;
extern vmCvar_t         cg_demoMarkers;
extern vmCvar_t         cg_demoPanelAlpha;
extern vmCvar_t         cg_demoView;
extern vmCvar_t         cg_newGibs;
extern vmCvar_t         cg_cgaz;
extern vmCvar_t         cg_cgazAlpha;
extern vmCvar_t         cg_cgazMinSpeed;
extern vmCvar_t         cg_cgazY;
extern vmCvar_t         cg_cgazHeight;
extern vmCvar_t         cg_cgazColorNoAccel;
extern vmCvar_t         cg_cgazColorPartialAccel;
extern vmCvar_t         cg_cgazColorFullAccel;
extern vmCvar_t         cg_cgazColorTurnZone;

// temp cvars
extern vmCvar_t           cg_shud_chatindex;
extern vmCvar_t           cg_shud_chatmsg0;
extern vmCvar_t           cg_shud_chatmsg1;
extern vmCvar_t           cg_shud_chatmsg2;
extern vmCvar_t           cg_shud_chatmsg3;
extern vmCvar_t           cg_shud_chatmsg4;
extern vmCvar_t           cg_shud_chatmsg5;
extern vmCvar_t           cg_shud_chatmsg6;
extern vmCvar_t           cg_shud_chatmsg7;
extern vmCvar_t           cg_shud_chatmsg8;
extern vmCvar_t           cg_shud_chatmsg9;
extern vmCvar_t           cg_shud_chatmsg10;
extern vmCvar_t           cg_shud_chatmsg11;
extern vmCvar_t           cg_shud_chatmsg12;
extern vmCvar_t           cg_shud_chatmsg13;
extern vmCvar_t           cg_shud_chatmsg14;
extern vmCvar_t           cg_shud_chatmsg15;

extern vmCvar_t         be_run;
//
// cg_main.c
//
typedef struct cvarTable_s cvarTable_t;

struct cvarTable_s
{
	vmCvar_t*    vmCvar;
	char*        cvarName;
	char*        defaultString;
	int          cvarFlags;
	void (*onChanged)(cvarTable_t* cvart);
	int          forceModelModificationCount;
	cvarTable_t* next;
	cvarTable_t* prev;
};

extern cvarTable_t cvarTable[];
extern int cvarTableSize;

const char* CG_ConfigString(int index);
const char* CG_ConfigStringName(const char* info);
const char* CG_Argv(int arg);

void QDECL CG_Printf(const char* msg, ...);
void QDECL CG_Error(const char* msg, ...);
void CG_PrintLog(char* msg);
void QDECL CG_PrintOnce(const char* msg, ...);

void CG_StartMusic(void);

void CG_UpdateCvars(int maxEntries);
// void CG_ToggleUpdateCvars_f(void);

int CG_LowAmmoThresholdFor(int weapon);

int CG_CrosshairPlayer(void);
int CG_LastAttacker(void);
int CG_CountRealClients(void);
qboolean CG_AdminNameEqualsRateX7(const char* s);
void CG_BEParseXStatsToStatsAll(void);
void CG_SHUDEventTempAccuracy(int weapon, float accuracy);
void CG_LoadMenus(const char* menuFile);
void CG_KeyEvent(int key, qboolean down);
void CG_MouseEvent(int x, int y);
void CG_EventHandling(int type);
void CG_RankRunFrame(void); // wtf?
void CG_SetScoreSelection(void* menu);
// score_t* CG_GetSelectedScore(void);
void CG_BuildSpectatorString(void);

char* CG_OSPGetCvarName(vmCvar_t* cvar) ;
cvarTable_t* CG_GetCgCvarByName(const char* name);
void CG_CvarTouch(const char* name);
void CG_ReloadColors(void);
void CG_RegisterNumberShaders(void);
void CG_RegisterAltShaderSeries(qhandle_t* out, const char* basename);
void CG_CvarResetToDefault(const char* name);

qhandle_t CG_GetFragSound(void);

void CG_PrintNewCommandsBE_f(void);
//
// cg_view.c
//
// void CG_TestModel_f(void);
// void CG_TestGun_f(void);
// void CG_TestModelNextFrame_f(void);
// void CG_TestModelPrevFrame_f(void);
// void CG_TestModelNextSkin_f(void);
// void CG_TestModelPrevSkin_f(void);
void CG_ZoomDown_f(void);
void CG_ZoomUp_f(void);
void CG_ZoomToggle_f(void);
void CG_AddBufferedSound(sfxHandle_t sfx);

void CG_DrawActiveFrame(int serverTime, stereoFrame_t stereoView, qboolean demoPlayback);
void CG_DrawLagometerGraphsInRect(float ax, float ay, float aw, float ah);
float CG_DrawLagometer(float pos);
void CG_SetCvarDescription(const char* name, const char* description);
qboolean CG_IsRecordingDemo(void);
qboolean CG_KeyCapsLockOn(void);
void CG_DamageBorderVignette(void);
void CG_DamageBorderVignetteLowHealth(float alpha);


//
// cg_drawtools.c
//
typedef struct
{
	vec4_t color;
	int unknown;
	int x;
	int y;
	int w;
	int h;
	int s1;
	int t1;
	int s2;
	int t2;
	qhandle_t hShader;
	qboolean some_flag;
} OSP_PrintInfo_t;

/* Trig of half the view's field of view, shared by everything that projects to the screen. */
typedef struct
{
	float tanX, tanY;
	float sinX, sinY;
	float cosX, cosY;
} viewFovTrig_t;
const viewFovTrig_t* CG_ViewFovTrig(void);

void CG_AdjustFrom640(float* x, float* y, float* w, float* h);
void CG_AdjustFrom640_Old(float* x, float* y, float* w, float* h, qboolean correctWide);
void CG_FillRect(float x, float y, float width, float height, const float* color);
void CG_DrawHealthBar(float x, float y, float width, float height, int health, int armor, float alpha, int fontIndex, qboolean useCvarTextStyle, vec4_t* barColorSrc, qboolean teamOverlayHealthBar);
/* trailClient >= 0: what that teammate just lost stays in red and drains away (team overlay) */
void CG_DrawHealthBarEx(float x, float y, float width, float height, int health, int armor, float alpha, int fontIndex, qboolean useCvarTextStyle, vec4_t* barColorSrc, qboolean teamOverlayHealthBar, int trailClient);

/* Lost health on a bar: the value it still shows, back where the loss started and draining to the real one */
typedef enum
{
	HEALTH_TRAIL_HEALTH,
	HEALTH_TRAIL_ARMOR,
	HEALTH_TRAIL_KINDS
} healthTrailKind_t;
float CG_HealthTrail(int clientNum, healthTrailKind_t kind, int value);
extern const vec4_t cg_healthTrailColor;
void CG_DrawPicOld(float x, float y, float width, float height, qhandle_t hShader);
void CG_DrawPic(float x, float y, float width, float height, qhandle_t hShader);
void CG_DrawPicWithColor(float x, float y, float w, float h, const vec4_t color, qhandle_t shader);
void CG_DrawRotatedPic(float x, float y, float w, float h, qhandle_t shader, float angle, const vec4_t color);

void CG_GetCustomDyeItemTintVec4(const gitem_t* item, vec4_t out);
void CG_ItemDyeResolveTint(const gitem_t* item, vec4_t out);
void CG_ItemDyeResolveTintForClient(const gitem_t* item, int clientNum, vec4_t out);
qboolean CG_OldFlagModels(void);
qboolean CG_OldFlagIcons(void);
void CG_UpdateFlagMedia(void);
qboolean CG_GetDyeFlagTintVec4(int team, vec4_t out);
void CG_GetDyeFlagCarrierLightRgb(int team, vec3_t rgb);
qboolean CG_ItemDyeFlagInverseHudPath(const gitem_t* item);
qhandle_t CG_DyeFlagResolveInverseIcon(int itemNum, qhandle_t shader);
void CG_DrawDyeFlagPicOld(float x, float y, float w, float h, int team, qhandle_t shader);
void CG_DrawClientPowerupIconOld(float x, float y, float w, float h, int powerup, int clientNum);
void CG_ModulateVec4ForCustomItemDyeIcon(int itemNum, vec4_t color);
void CG_ModulateVec4ForCustomItemDyeIconForClient(int itemNum, int clientNum, vec4_t color);

void CG_OSPDrawStringPrepare(const char* from, char* to, int size);
void CG_OSPDrawString(float x, float y, const char* string, const vec4_t setColor, float charWidth, float charHeight, int maxWidth, int flags, vec4_t background);
void CG_OSPDrawStringCached(int* slot, float x, float y, const char* string, const vec4_t setColor,
                            vec4_t shadowColor, float charWidth, float charHeight, int maxWidth, int flags,
                            int fontIndex, vec4_t background, vec4_t border, vec4_t borderColor);
void CG_OSPDrawStringNew(float x, float y, const char* string, const vec4_t setColor, vec4_t shadowColor, float charWidth, float charHeight, int maxWidth, int flags, int fontIndex, vec4_t background, vec4_t border, vec4_t borderColor);
float CG_OSPDrawStringNewTextWidth(const char* string, float charWidth, float charHeight, int flags, int fontIndex);
float CG_OSPDrawStringNewSliceWidth(const char* start, const char* end, float charWidth, float charHeight, int flags, int fontIndex);

typedef struct cg_osp_font_metric_s
{
	float tc_prop[4];
	float tc_mono[4];
	float space1;
	float space2;
	float width;
} cg_osp_font_metric_t;

qhandle_t CG_OSPFontShaderForHeight(int fontIndex, float charHeight);
const cg_osp_font_metric_t* CG_OSPFontMetricsPtr(int fontIndex);

/* Same text as "%i" without going through vsnprintf, which is slow in the VM. Returns buf. */
char* CG_FormatInt(char* buf, int buflen, int val);
#define CG_TEXT_IS_PLAIN_INT(fmt) \
	((fmt) && (fmt)[0] == '%' && ((fmt)[1] == 'i' || (fmt)[1] == 'd') && (fmt)[2] == '\0')

int CG_GetFontCount(void);
void CG_FontSelect(int index);
qboolean CG_FontAvailable(int index);
int CG_FontIndexFromName(const char* name);
int CG_FontIndexFromString(const char* str);
int CG_FontIndexFromCvar(vmCvar_t* cvar);
const char* CG_GetFontName(int index);

qboolean CG_WorldToScreen(const vec3_t world, float* x, float* y);
void CG_OSPAdjustTeamColor(const vec4_t inColor, vec4_t outColor);
void CG_OSPAdjustTeamColorBEStats(const vec4_t inColor, vec4_t outColor);

#define EMOJI_CHAR ':'
typedef struct
{
	int len;
	char name[MAX_NAME_LENGTH];
	qhandle_t shader;
} emoji_t;
const emoji_t* CG_OSPGetEmoji(const char* name);
void CG_OSPLoadEmoji(void);
int CG_OSPEmojiSortedCount(void);
const emoji_t* CG_OSPEmojiSortedAt(int index);
int CG_OSPEmojiPrefixMatch(const char* plainPrefix, const emoji_t** outList, int maxOut);
int CG_OSPEmojiPickerVisualRowCount(void);
qboolean CG_OSPEmojiPickerRowIsHeader(int visualRow);
const char* CG_OSPEmojiPickerRowHeaderTitle(int visualRow);
int CG_OSPEmojiPickerRowEmojiCount(int visualRow);
const emoji_t* CG_OSPEmojiPickerEmojiAt(int visualRow, int col);
int CG_OSPEmojiPickerPickIndexAt(int visualRow, int col);
const emoji_t* CG_OSPEmojiPickerAtPickIndex(int pickIndex);
void CG_OSPEmojiList_f(void);
void CG_OSPDrawEmojiListOverlay(void);

#define OSP_TEXT_CMD_MAX 2048

/* cg_disableTextEffects bitmask */
#define CG_DTEF_PALETTE         1   /* ^0 - ^9 */
#define CG_DTEF_HEX             2   /* ^Xrrggbb ^xrrggbb */
#define CG_DTEF_BLINK           4   /* ^B ^b */
#define CG_DTEF_FLASH           8   /* ^F ^f */
#define CG_DTEF_RESET           16  /* ^N ^n */

typedef enum
{
	OSP_TEXT_CMD_CHAR = 0,
	OSP_TEXT_CMD_STOP,
	OSP_TEXT_CMD_FADE,
	OSP_TEXT_CMD_TEXT_COLOR,
	OSP_TEXT_CMD_SHADOW_COLOR,
	OSP_TEXT_CMD_SHADER,
} text_command_type_t;

typedef struct
{
	text_command_type_t type;
	union
	{
		char character;
		float fade;
		vec4_t color;
		qhandle_t shader;
	} value;
} text_command_t;

text_command_t* CG_CompileText(const char* text, int flags);
void CG_CompiledTextDestroy(text_command_t* root);
qboolean CG_TextControlDisabled(char controlChar);
const char* CG_CenterWrapLine(const char* text, int wrapChars, char* buf, int bufSize);
void CG_OSPDrawGradientFrame(float x, float y, float width, float height, int border, int direction, float speed, float gradientScale, int colored);

extern vec4_t defaultBorderSize;
extern vec4_t thicBorderSize;
// flags for CG_DrawString
enum
{
	DS_VBOTTOM      = 0,   // vertical boootm is default
	DS_HLEFT        = 0,   // horizontal left is default
	DS_SHADOW       = 0x1, // draw shadow
	DS_FORCE_COLOR  = 0x2, // force color, ignore ^x
	DS_PROPORTIONAL = 0x4, // proportional font
	DS_HCENTER      = 0x8, // horizontal center
	DS_HRIGHT       = 0x10,// horizontal right
	DS_VTOP         = 0x20,// vertical top
	DS_VCENTER      = 0x40,// vertical center
	DS_MAX_WIDTH_IS_CHARS = 0x80,// flag for calculation
	DS_CTE_COLOR    = 0x100,// allow ^cT/^cE team/enemy inline colors
	DS_EMOJI        = 0x200,// allow emoji (must not overlap DS_VTOP/DS_VCENTER)
	DS_PLAIN        = 0x400,// caller guarantees no color codes or emoji in the text
};
void CG_DrawString(float x, float y, const char* string, const vec4_t setColor, float charWidth, float charHeight, int maxChars, int flags);

void CG_LoadFonts(void);
void CG_AppendEngineTtfFonts(void);
qboolean CG_FontIsTtf(int index);
const char* CG_FontTtfPath(int index);

void CG_EngineFonts_Init(void);
const fontAtlasInfo_t* CG_EngineFontInfo(int fontIndex, float charHeight);

void CG_DrawStringExt(int x, int y, const char* string, const float* setColor,
                      qboolean forceColor, qboolean shadow, int charWidth, int charHeight, int maxChars);
void CG_DrawBigString(int x, int y, const char* s, const float alpha, int flags, int font);
void CG_DrawSmallString(int x, int y, const char* s, float alpha, int flags, int font);
void CG_DrawSmallStringColor(int x, int y, const char* s, vec4_t color, int flags, int font);

int CG_DrawStrlen(const char* str);

float*   CG_FadeColor(int startMsec, int totalMsec);
float* CG_TeamColor(int team);
void CG_TileClear(void);
int CG_GetTotalHitPoints(int health, int armor);
void CG_GetColorForHealth(int health, int armor, vec4_t hcolor, char* ccolor);
void CG_UpdateHealthLowFlag(void);

void UI_DrawProportionalString(int x, int y, const char* str, int style, vec4_t color);
void UI_DrawProportionalStringScaled(int x, int y, const char* str, int style, vec4_t color, float scale);
void CG_DrawRect(float x, float y, float width, float height, float size, const float* color);
void CG_DrawSides(float x, float y, float w, float h, float size);
void CG_DrawTopBottom(float x, float y, float w, float h, float size);

void CG_OSPDrawPoly(float x, float y, float w, float h, vec4_t color);
qboolean CG_OSPGetClientFontSize(const vmCvar_t* cvar, int* w, int* h);
int CG_OSPDrawStringWithShadow(int x, int y, const char* str, int charWidth, int charHeight, const vec4_t color, int maxChars);
int CG_OSPDrawStringOld(int x, int y, const char* str, int charWidth, int charHeight, vec4_t const colors, int maxChars, qboolean disableColorChange);
qboolean CG_Hex16GetColor(const char* str, float* color);

void CG_OSPDrawFrame(float x, float y, float w, float h, vec4_t borderSize, vec4_t color, qboolean inner);
void CG_OSPDrawFrameNew(float x, float y, float w, float h, vec4_t borderSize, vec4_t color);
void CG_OSPDrawFrameAdjusted(float x, float y, float w, float h, vec4_t borderSize, vec4_t color, qboolean inner);
void CG_OSPDrawBlurFrame(float x, float y, float w, float h, float size, vec4_t color); // inner

extern  int sortedTeamPlayers[TEAM_MAXOVERLAY];
extern  int numSortedTeamPlayers;
extern  int frameTime;
// extern OSP_SlidingPrintContext_t ospPrintContext[16]; // todel
extern const char* monthName[12];
extern const char* dayOfWeekName[7];

void CG_AddLagometerFrameInfo(void);
void CG_CenterPrint(const char* str, int y, int charWidth);
void CG_DrawHead(float x, float y, float w, float h, int clientNum, vec3_t headAngles);
void CG_DrawActive(stereoFrame_t stereoView);
void CG_DrawFlagModel(float x, float y, float w, float h, int team, qboolean force2D);
void CG_DrawTeamBackground(int x, int y, int w, int h, float alpha, int team);
void CG_OwnerDraw(float x, float y, float w, float h, float text_x, float text_y, int ownerDraw, int ownerDrawFlags, int align, float special, float scale, vec4_t color, qhandle_t shader, int textStyle);
void CG_Text_Paint(float x, float y, float scale, vec4_t color, const char* text, float adjust, int limit, int style);
int CG_Text_Width(const char* text, float scale, int limit);
int CG_Text_Height(const char* text, float scale, int limit);
void CG_SelectPrevPlayer(void);
void CG_SelectNextPlayer(void);
float CG_GetValue(int ownerDraw);
qboolean CG_OwnerDrawVisible(int flags);
void CG_RunMenuScript(char** args);
void CG_ShowResponseHead(void);
void CG_SetPrintString(int type, const char* p);
void CG_InitTeamChat(void);
void CG_GetTeamColor(vec4_t* color);
const char* CG_GetGameStatusText(void);
const char* CG_GetKillerText(void);
void CG_Draw3DModel(float x, float y, float w, float h, qhandle_t model, qhandle_t skin, vec3_t origin, vec3_t angles);
void CG_Text_PaintChar(float x, float y, float width, float height, float scale, float s, float t, float s2, float t2, qhandle_t hShader);
void CG_CheckOrderPending(void);
const char* CG_GameTypeString(void);
qboolean CG_YourTeamHasFlag(void);
qboolean CG_OtherTeamHasFlag(void);
qhandle_t CG_StatusHandle(int task);
void CG_DrawField(int x, int y, int width, int value, int w, int h);
void CG_OSPDrawField(int x, int y, int val);
void CG_DrawStatusBar(void);
float CG_DrawSnapshot(float y);
float CG_DrawFPS(float y);
float CG_DrawTimer(float y);
void CG_DrawTimer2(void);
float CG_DrawAttacker(float y);
void CG_DrawAmmoWarning(void);
void CG_DrawReward(void);
void CG_RegisterMedalAnimationShaders(void);
void CG_MedalResolveFrame(qhandle_t medalShader, int startTime, int durationMsec, qhandle_t* outShader, vec4_t outTc);
void CG_DrawWarmup(void);
void CG_ScanForCrosshairEntity(void);
qboolean CG_CrosshairTargetIsTeamAlly(const clientInfo_t* ci);
qboolean CG_CrosshairTeamHealthAllowed(void);
qboolean CG_CrosshairSolidClearToPoint(const vec3_t start, const vec3_t endPoint);
qboolean CG_CrosshairInspectingWorldPoint(const vec3_t worldPoint, float radius);
int CG_CrosshairTarget(vec3_t itemPos);
void CG_CheckAutoshoot(void);
// void CG_OSPDrawLeftSlidingWindowsRoutine(OSP_SlidingPrintContext_t* context);
// int CG_OSPDrawLeftSlidingWindow(float arg0, float arg1, float arg2, float time3Sec, int numberOfLines, int sizeOfLine, int w, int h, char* text, int windowPosX, float* borderColor, float* bodyColor);
void CG_OSPDrawIntermission(void);
void CG_OSPDrawCenterString(void);
void CG_OSPSetColor(vec4_t color);
void CG_OSPDrawPic(float x, float y, float w, float h, qhandle_t hShader);
void CG_OSPDraw3DModel(float x, float y, float w, float h, qhandle_t model, qhandle_t skin, vec3_t pos, vec3_t angles, vec3_t angles2);
void CG_DrawWeaponStatsWrapper(void);

#define LAG_SAMPLES     1024
#define MAX_LAGOMETER_RANGE 300

typedef struct
{
	int     frameSamples[LAG_SAMPLES];
	int     frameCount;
	int     snapshotFlags[LAG_SAMPLES];
	int     snapshotSamples[LAG_SAMPLES];
	int     sortedSnapshotSamples[LAG_SAMPLES];
	int     snapshotCount;
} lagometer_t;

extern lagometer_t     lagometer;

enum
{
	PI_NAME        = 1,
	PI_NAME_CLEAN  = 2,
	PI_STATS       = 4,
	PI_FROZEN      = 8,
	PI_ICON      = 16,
	PI_SPECTATOR = 32,
	PI_STATS_BARS = 64
	                // PI_WEAPON = 128
};

//
// cg_player.c
//
void CG_Player(centity_t* cent);
void CG_ResetPlayerEntity(centity_t* cent);
qboolean CG_PlayerSpecXrayActive(void);
void CG_PlayerSpecXrayAddWeapon(refEntity_t* ent, int weaponNum);
void CG_AddRefEntityWithPowerups(refEntity_t* ent, entityState_t* state, int team);
void CG_NewClientInfo(int clientNum);
sfxHandle_t CG_CustomSound(int clientNum, const char* soundName);
footstep_t CG_EffectiveFootsteps(int clientNum);
void CG_ClearForcedSounds(void);
void CG_LoadForcedSounds(void);
void CG_UpdateAllClientsInfo(void);

/* Inline macros to avoid per-frame function call overhead (C89 has no inline) */
#define CG_IsDead() \
    (cg.snap && (cg.snap->ps.pm_type == PM_DEAD || cg.snap->ps.pm_type == PM_SPINTERMISSION))
#define CG_IsLocalClientSpectator() \
    ((cgs.gametype == GT_CA) ? (cgs.clientinfo[cg.clientNum].rt == TEAM_SPECTATOR) : (cgs.clientinfo[cg.clientNum].team == TEAM_SPECTATOR))
#define CG_IsLocalClientOnScreen() \
    (cg.snap && cg.snap->ps.clientNum == cg.clientNum)
/* Dead, the scoreboard shows by itself, until +scores is pressed and let go (back on respawn) */
#define CG_SCORES_DEAD_AUTO() (cg.predictedPlayerState.pm_type == PM_DEAD && !cg.deadScoresHidden)
#define CG_IS_DEAD() (cg.snap && (cg.snap->ps.pm_type == PM_DEAD || cg.snap->ps.pm_type == PM_SPINTERMISSION))
#define CG_IS_LOCAL_CLIENT_SPECTATOR() ((cgs.gametype >= GT_CA) ? (cgs.clientinfo[cg.clientNum].rt == TEAM_SPECTATOR) : (cgs.clientinfo[cg.clientNum].team == TEAM_SPECTATOR))
/* Who the team markers are for. A dead player in freeze modes gets TEAM_SPECTATOR in the snapshot
   between follow targets while still on a team, and must keep seeing the markers of that team. */
#define CG_MARKER_VIEW_IS_SPECTATOR() (CG_IS_LOCAL_CLIENT_SPECTATOR() || \
                                       (cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR && (cg.snap->ps.pm_flags & PMF_FOLLOW)))
#define CG_IS_LOCAL_CLIENT_ON_SCREEN() (cg.snap && cg.snap->ps.clientNum == cg.clientNum)
#define CG_IS_LOCAL_CLIENT_1STPOS_FROZEN() (cg.snap && cg.snap->ps.clientNum == cg.clientNum && cg.snap->ps.pm_type == PM_FREEZE)
#define CG_IS_FROZEN_ENTITY(cent) ((cent)->currentValid && cgs.osp.gameTypeFreeze && (cent)->currentState.eType == ET_PLAYER && ((cent)->currentState.powerups & (1 << PW_BATTLESUIT)) && (cent)->currentState.weapon == WP_NONE && ((cent) - cg_entities >= MAX_CLIENTS && (cent)->currentState.otherEntityNum >= 0 && (cent)->currentState.otherEntityNum <= MAX_CLIENTS) && (cent)->currentState.otherEntityNum2 != TEAM_PROXY_MARKER)
#define CG_IS_TEAM_PROXY(cent) ((cent)->currentState.eType == ET_PLAYER && ((cent) - cg_entities >= MAX_CLIENTS) && (cent)->currentState.otherEntityNum2 == TEAM_PROXY_MARKER && (cent)->currentState.otherEntityNum >= 0 && (cent)->currentState.otherEntityNum < MAX_CLIENTS)
/* Round warmup: q3msk or ruthless freeze team (GT_TEAM, freeze). */
#define CG_Q3MSK_ROUND_WARMUP() (cgs.q3mskRoundWarmup)
#define CG_Q3MSK_ROUND_WARMUP_UPDATE() \
    cgs.q3mskRoundWarmup = (qboolean)((cgs.q3msk || cgs.ruthless) && cgs.gametype == GT_TEAM && cgs.osp.gameTypeFreeze)
void CG_UpdateRuthlessFromServerinfo(void);
void CG_PmovePhysicsUpdate(void);
void CG_ParseMovementLockConfigString(const char* str);
void CG_QLMovementUpdate(void);
/* In non-team modes (FFA, Tournament, SP) everyone except self is enemy; else use team/rt */
#define CG_IS_ENEMY_SIMPLE(ci) ((ci) != NULL && (ci) != &cgs.clientinfo[cg.clientNum] && ((cgs.gametype < GT_TEAM) ? 1 : ((cgs.gametype >= GT_CA) ? (cgs.clientinfo[cg.clientNum].rt != (ci)->rt) : (cgs.clientinfo[cg.clientNum].team != (ci)->team))))
#define CG_CACHED_IS_ENEMY_NUM(n) (((n) >= 0 && (n) < MAX_CLIENTS) ? cg.isEnemyView[(n)] : qfalse)
#define CG_CACHED_IS_ENEMY_CI(ci) CG_CACHED_IS_ENEMY_NUM((int)((ci) - cgs.clientinfo))
#define CG_CACHED_IS_ENEMY_POWERUP_NUM(n) (((n) >= 0 && (n) < MAX_CLIENTS) ? cg.isEnemyPowerupVisual[(n)] : qfalse)
#define CG_CACHED_IS_ENEMY_POWERUP_CI(ci) CG_CACHED_IS_ENEMY_POWERUP_NUM((int)((ci) - cgs.clientinfo))
/* Enemy from current view: per-frame cache in CG_ClientInfoUpdateFrame; hot paths use CG_CACHED_IS_ENEMY_* */
qboolean CG_ClientMarkerIsFrozen(const clientInfo_t* ci);
/* Specs see both teams; hide warmup BS for everyone. In-game: allies only.
 * Freeze: PW_BATTLESUIT in tinfo/entity marks ice, not a real battlesuit — never show as PU. */
#define CG_HIDE_ALLY_BATTLESUIT_UI(ci) \
    ((cg.hideAllyBattlesuitUi && \
      (CG_IS_LOCAL_CLIENT_SPECTATOR() || !CG_CACHED_IS_ENEMY_CI(ci))) || \
     CG_ClientMarkerIsFrozen(ci))
qboolean CG_IsWarmup(void);
qboolean CG_IsIntermission(void);

//
// cg_predict.c
//
void CG_BuildSolidList(void);
int CG_PointContents(const vec3_t point, int passEntityNum);
void CG_Trace(trace_t* result, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end,
              int skipNumber, int mask);
void CG_PredictPlayerState(void);
void CG_ClearLightningKnockback(void);
void CG_LightningKnockbackCommand(void);
void CG_LightningKnockbackClearCommand(void);


//
// cg_events.c
//
void CG_CheckEvents(centity_t* cent);
const char*  CG_PlaceString(int rank);
void CG_EntityEvent(centity_t* cent, vec3_t position);
void CG_PainEvent(centity_t* cent, int health);
void CG_KillcamEyesPain(int health);
qboolean CG_EyesSmooth(const int* keyTime, float keyAngle[][2], int count, float t, float w, vec3_t out);
void CG_DamageFeedback(int yawByte, int pitchByte, int damage);


//
// cg_ents.c
//
void CG_SetEntitySoundPosition(centity_t* cent);
void CG_AddPacketEntities(void);
void CG_Beam(centity_t* cent);
void CG_AdjustPositionForMover(const vec3_t in, int moverNum, int fromTime, int toTime, vec3_t out, vec3_t angles_in, vec3_t angles_out);

void CG_PositionEntityOnTag(refEntity_t* entity, const refEntity_t* parent,
                            qhandle_t parentModel, char* tagName);
void CG_PositionRotatedEntityOnTag(refEntity_t* entity, const refEntity_t* parent,
                                   qhandle_t parentModel, char* tagName);

/* Only for what is seen from the view: with a portal in the scene (CG_ViewCullAllowed) it shows other places too. */
#define CG_ViewCullAllowed() (cg.portalFrame + 1 < cg.clientFrame)
#define CG_PLANE_DIST(o, p) ((o)[0] * (p)[0] + (o)[1] * (p)[1] + (o)[2] * (p)[2] - (p)[3])
#define CG_SPHERE_OUT_OF_VIEW(o, r) (CG_PLANE_DIST(o, cg.viewPlanes[0]) < -(r) || CG_PLANE_DIST(o, cg.viewPlanes[1]) < -(r) || \
                                     CG_PLANE_DIST(o, cg.viewPlanes[2]) < -(r) || CG_PLANE_DIST(o, cg.viewPlanes[3]) < -(r))

#define CG_KILLER_GHOST_POWERUPS ((1 << PW_QUAD) | (1 << PW_INVIS))
#define CG_IS_KILLER_GHOST_BODY(s) ((s)->weapon == 0 && ((s)->powerups & CG_KILLER_GHOST_POWERUPS) == CG_KILLER_GHOST_POWERUPS)


//
// cg_weapons.c
//

enum
{
	DRAW_GUN_SHOW               = 1,   /* 000001 */
	DRAW_GUN_NO_MOVE_ANIMATION  = 2,   /* 000010 */
	DRAW_GUN_NO_SWITCH_ANIMATION = 4,  /* 001000 */
	DRAW_GUN_NO_FIRE_ANIMATION  = 8,   /* 010000 */
	DRAW_GUN_GHOST              = 16   /* 000100 */
};

void CG_NextWeapon_f(void);
void CG_PrevWeapon_f(void);
void CG_Weapon_f(void);

void CG_RegisterWeapon(int weaponNum);
void CG_RegisterItemVisuals(int itemNum);
void CG_UnregisterItemVisualForPowerup(powerup_t pw);

void CG_FireWeapon(centity_t* cent);
qboolean CG_PlasmaColorForOwner(int owner, vec4_t color);
qhandle_t CG_PlasmaColorBallShader(void);
qhandle_t CG_PlasmaColorExplosionShader(void);
void CG_ApplyPlasmaEntityColor(int owner, refEntity_t* ent, qhandle_t* shader);
void CG_AddPlasmaMissileDlight(vec3_t origin, const vec3_t vel, int ownerNum, qhandle_t spawnShader, const vec3_t spawnTeamColor);
void CG_AddPlasmaMissileScene(vec3_t origin, const vec3_t vel, int ownerNum, qhandle_t spawnShader, const vec3_t spawnTeamColor, qboolean addDlight);
void CG_MissileHitWall(int weapon, int clientNum, vec3_t origin, vec3_t dir, impactSound_t soundType);
void CG_LGTrailReset(void);
void CG_AddLGTrails(void);
void CG_MissileHitPlayer(int weapon, vec3_t origin, vec3_t dir, int entityNum);
void CG_ShotgunFire(entityState_t* es);
void CG_Bullet(vec3_t origin, int sourceEntityNum, vec3_t normal, qboolean flesh, int fleshEntityNum);

void CG_RailTrail(clientInfo_t* ci, vec3_t start, vec3_t end);
void CG_RailTrail2(clientInfo_t* ci, vec3_t start, vec3_t end);
void CG_AddRailEffect(localEntity_t* le);
void CG_GrappleTrail(centity_t* ent, const weaponInfo_t* wi);
qboolean CG_GetFirstPersonRailgunMuzzlePoint(vec3_t muzzle);
void CG_AddViewWeapon(playerState_t* ps);
void CG_AddPlayerWeapon(refEntity_t* parent, playerState_t* ps, centity_t* cent, int team);
void CG_DrawWeaponSelect(void);

void CG_OutOfAmmoChange(void);   // should this be in pmove?

void CG_UpdateWeaponDlightColor(weapon_t weapon);

float CG_GetWeaponTempAccuracy(int weapon);
void CG_SetWeaponBrightColorWorld(refEntity_t* ent, int weaponNum);
void CG_InitBrightWeaponsColors(void);
void CG_BeinfoApplyBrightColor(const char* classname, float r, float g, float b, float a);
void CG_BeinfoApplyFlashColor(const char* classname, float r, float g, float b, float a);
qhandle_t CG_SelectBrightWeaponsShader(void);
void CG_ApplyBrightBrassIfNeeded(localEntity_t* le);
/* CG_DEFAULT_QUAD_DAMAGE_* / BATTLE_SUIT_* / FLAG_*: qcommon/beinfo_colors.h */

void CG_InitBrightItemsColors(void);
void CG_ReloadBeinfoColors(void);
void CG_UpdateBrightItemsDynamicColors(void);
void CG_GetDefaultQuadDamageColor(vec4_t out);
void CG_GetDefaultBattleSuitColor(vec4_t out);
qboolean CG_FlagUsesClassicBrightColor(void);
qboolean CG_BrightItemBeinfoOverrideAllowed(const char* classname);
qhandle_t CG_SelectBrightItemsShader(int gitype);
qboolean CG_ApplyBrightItem(refEntity_t* ent, int itemNum, int gitype);


//
// cg_marks.c
//
void    CG_InitMarkPolys(void);
void    CG_AddMarks(void);
void    CG_ShadowMark(int entityNum, qhandle_t shader, const vec3_t origin, const vec3_t dir,
                      float orientation, float red, float green, float blue);
void    CG_ImpactMark(qhandle_t markShader,
                      const vec3_t origin, const vec3_t dir,
                      float orientation,
                      float r, float g, float b, float a,
                      qboolean alphaFade,
                      float radius, qboolean temporary, qboolean force);

//
// cg_localents.c
//
void    CG_InitLocalEntities(void);
localEntity_t*   CG_AllocLocalEntity(void);
void CG_FreeLocalEntity(localEntity_t* le);
extern localEntity_t cg_activeLocalEntities;
void    CG_AddLocalEntities(void);

//
// cg_effects.c
//
localEntity_t* CG_SmokePuff(const vec3_t p,
                            const vec3_t vel,
                            float radius,
                            float r, float g, float b, float a,
                            float duration,
                            int startTime,
                            int fadeInTime,
                            int leFlags,
                            qhandle_t hShader);
void CG_BubbleTrail(vec3_t start, vec3_t end, float spacing);
refEntity_t*     CG_SpawnEffect(vec3_t org, qboolean firstPerson);
void CG_ScorePlum(int client, vec3_t org, int score);
void CG_DamagePlum(int client, vec3_t org, int damage);
void CG_ParseClientDamagePlum(playerState_t* ps, playerState_t* ops);


void CG_GibPlayer(vec3_t playerOrigin, qboolean frozen);
void CG_BigExplode(vec3_t playerOrigin);
// cg_gibs.c: gibs and blood of a body torn apart
void CG_LaunchGib(vec3_t origin, vec3_t velocity, qhandle_t hModel, qboolean frozen);
void CG_LaunchGibs(vec3_t playerOrigin, const entityState_t* es, qboolean frozen);
void CG_GibsBodiesLeaving(const snapshot_t* snap);
void CG_GibsShockwave(const vec3_t blast, const vec3_t dir, int weapon);
void CG_GibsHitBlood(const vec3_t point, int victim, int weapon);
void CG_GibsRailBlood(vec3_t from, vec3_t to, int shooter);
void CG_GibsRailHit(vec3_t from, vec3_t to, int victim);
void CG_AddBloodJet(localEntity_t* le);
int CG_GibsBloodTrailStep(const localEntity_t* gib);
void CG_GibsBloodPuff(localEntity_t* puff, const localEntity_t* gib, int atTime);
void CG_AddBloodPuff(localEntity_t* le);
void CG_FragmentBounceMark(localEntity_t* le, trace_t* trace);
void CG_GibsBounceMark(localEntity_t* le, trace_t* trace);

void CG_Bleed(vec3_t origin, int entityNum);
void CG_GetBloodColor(vec4_t color);

localEntity_t* CG_MakeExplosion(vec3_t origin, vec3_t dir,
                                qhandle_t hModel, qhandle_t shader, int msec,
                                qboolean isSprite);

void CG_HudBorderMarker(vec3_t origin, vec4_t color, float radius, qhandle_t shader, int baseAngle);
void CG_DrawPulseMarker(vec3_t origin, float markerRadius, float pulseScale, const vec4_t color, qhandle_t shader, int baseAngle);
qboolean CG_ComputeHudBorderWorldPos(vec3_t origin, float markerRadius, float offsetScale, vec3_t outWorldPos);
void CG_DrawDamagePlumDigitsHorizontal(vec3_t origin, int damage, const byte rgba[4], float digitSize);
void CG_TestSkullMarker(void);
void CG_TeamTaskUpdateFrame(void);
void CG_AddTeamTaskOverheadSprites(void);
void CG_DrawTeamTaskMarks(void);
void CG_DrawTeamTaskSentMarks(void);
void CG_DrawTeamTaskBorderHudMarkers(void);
void CG_DrawTeamTaskBorderMarker(teamTaskMark_t* mark);

// Token Bucket functions for anti-flood
void TokenBucket_Init(tokenBucket_t* b, int maxTokens, int refillTime, int now);
qboolean TokenBucket_Consume(tokenBucket_t* b, int now);
int TokenBucket_TimeToNext(tokenBucket_t* b, int now);
void CG_GetTeamTaskMarkerShaderAndColor(int markType, qhandle_t* shader, vec4_t color, qboolean useMarkerShader, int clientNum, qboolean isPickup, qhandle_t* worldSpriteShaderOut);


//
// cg_snapshot.c
//
void CG_ProcessSnapshots(void);
void CG_TransitionEntity(centity_t* cent);
qboolean CG_ReadEngineSnapshot(snapshot_t* dest);
void CG_ResyncSnapshot(snapshot_t* snap);

/* One buffer for the killcam ring (live play only) and the demo rewind keyframes (demo only):
   they never run together. cgame data+bss must stay under 32 MB, or the VM rounds up to 64 MB
   and the hunk runs out on map load. */
#define CG_SHARED_BUFFER_BYTES (12 * 1024 * 1024)
extern byte cg_sharedBuffer[CG_SHARED_BUFFER_BYTES];

//
// cg_killcam.c
//
#define CG_KILLCAM_OFF      0
#define CG_KILLCAM_PENDING  1
#define CG_KILLCAM_REPLAY   2
#define CG_KILLCAM_CORPSE   3   /* the replay is over, still dead */
extern int      cg_killcamState;
extern qboolean cg_killcamRingRead;
void CG_KillcamRecordSnapshot(const snapshot_t* snap);
qboolean CG_KillcamReadRing(snapshot_t* dest);
void CG_KillcamOnObituary(int target, int attacker);
void CG_KillcamReplayObituary(const entityState_t* es);
void CG_KillcamMapRestart(void);
void CG_KillcamFrame(int serverTime);
void CG_KillcamApplyView(void);
void CG_KillcamHoldView(void);
void CG_KillcamDeadAngles(vec3_t angles);
void CG_KillcamHitsOnUs(const playerState_t* ps, const playerState_t* ops);
extern qboolean cg_killcamOwnPlum;
void CG_KillcamDraw2D(void);
void CG_KillcamDrawFade(void);
void CG_KillcamDrawFrame(void);
void CG_AddPlayerWeaponHidden(centity_t* cent);
const char* CG_KillcamFollowText(void);
void CG_KillcamKeyEvent(int key, qboolean down);
int CG_KillcamLiveClock(void);
int CG_KillcamLiveTimeEnter(void);
void CG_KillcamConsoleCommand(void (*function)(void));
void CG_KillcamMouseEvent(int dx, int dy);
void CG_KillcamDrawLive2D(void);
void CG_KillcamSkip(void);
void CG_KillcamTeamsEnter(void);
void CG_KillcamTeamsLeave(void);
void CG_ScoresUp_f(void);
void CG_SelwheelMarkStop(void);
void CG_SelwheelMouseMove(int dx, int dy);
void CG_DrawCrosshairNames(void);
void CG_KillcamAddViewWeapon(void);
void CG_AddViewWeaponFor(playerState_t* ps, centity_t* cent);
/* cg_newRocket 1: the rocket from its own model */
#define CG_MISSILE_MODEL(weaponNum, wi) \
	(((weaponNum) == WP_ROCKET_LAUNCHER && cg_newRocket.integer && cgs.media.rocketNewModel) ? cgs.media.rocketNewModel : (wi)->missileModel)
void CG_FastSinCos(float degrees, float* outSin, float* outCos);
void CG_DrawInformationFade(void);

//
// cg_be_demoplayer.c: control panel while a demo is played
//
void     CG_DemoPlayer_Frame(void);
void     CG_DemoPlayer_ViewSetup(void);
void     CG_DemoPlayer_ApplyView(void);
void     CG_DemoPlayer_Draw(void);
void     CG_DemoPlayer_Shutdown(void);
void     CG_DemoPlayer_Toggle_f(void);
qboolean CG_DemoPlayer_WantsInput(void);
void     CG_DemoPlayer_KeyEvent(int key, qboolean down);
void     CG_DemoPlayer_MouseEvent(int dx, int dy);
void     CG_DemoPlayer_EscapeEvent(void);
qboolean CG_DemoPlayer_Following(void);
qboolean CG_DemoPlayer_ChatHidden(void);
qboolean CG_DemoPlayer_MutesSound(void);

/* cg_be_demorewind.c: seeking back from cgame's own reading of the demo */
extern qboolean cg_demoRewindArgs;   /* CG_Argv reads the rewind's command line */
void     CG_DemoRewind_Begin(const char* path);
void     CG_DemoRewind_IndexTick(void);
void     CG_DemoRewind_Stop(void);
qboolean CG_DemoRewind_CanSeek(int serverTime);
qboolean CG_DemoRewind_SeekTo(int target);
qboolean CG_DemoRewind_Active(void);
qboolean CG_DemoRewind_Indexing(void);
int      CG_DemoRewind_IndexedTime(void);
float    CG_DemoRewind_IndexProgress(void);
void     CG_DemoRewind_Hurry(qboolean on);
int      CG_DemoRewind_EngineTime(void);
void     CG_DemoRewind_SetSpeed(float speed);
int      CG_DemoRewind_Frame(int serverTime);
qboolean CG_DemoRewind_ReadSnapshot(snapshot_t* dest);
void     CG_DemoRewind_ExecuteCommands(int latestSequence);
void     CG_DemoRewind_ConfigStringModified(int num);
void     CG_DemoRewind_SyncAfterSeek(void);
int      CG_DemoPlayer_FollowClient(void);
const char* CG_DemoPlayer_FollowText(void);
extern int cg_demoEyesClient;    /* the player whose eyes the demo panel looks through, or -1 */

/* cg_be_demoaim.c: the players' aim through the whole demo, read by the rewind index, for smoothing */
void     CG_DemoAim_Reset(void);
void     CG_DemoAim_BeginFrame(int serverTime);
void     CG_DemoAim_AddEntity(const entityState_t* es);
qboolean CG_DemoAim_Angles(int client, float t, vec3_t out);

//
// cg_loadscreen.c: loading screen of the BE new menu
//
qboolean CG_LoadScreenActive(void);
void CG_LoadScreenDraw(qboolean entering, float progress, float alpha);
void CG_LoadScreenDone(void);

void CG_PolyBatchFlush(void);
polyVert_t* CG_PolyBatchAlloc(qhandle_t shader, int numVerts);
void CG_ModelAnglesToAxis(const vec3_t angles, vec3_t axis[3]);
float CG_TanHalfFov(float fovDegrees);
float CG_AdjustViewFov(float fov);
void CG_LightningBolt(centity_t* cent, float* origin);
extern int cg_killcamEyesClient;    /* the killer whose eyes the first person replay looks through, or -1 */
/* The player whose eyes the view looks through, other than our own: the killer in a first person killcam,
   or the player picked on the demo panel. His body is hidden, his gun is in the view. -1 - none. */
#define CG_EYES_CLIENT() (cg_killcamState == CG_KILLCAM_REPLAY ? cg_killcamEyesClient : cg_demoEyesClient)
#define CG_KILLCAM_EYES_ACTIVE() (CG_EYES_CLIENT() >= 0)
#define CG_KILLCAM_EYES_OF(number) (CG_EYES_CLIENT() >= 0 && (number) == CG_EYES_CLIENT())
/* A first person replay: what our own player state says about us is not shown */
#define CG_KILLCAM_FIRST_PERSON() (cg_killcamState == CG_KILLCAM_REPLAY && cg_killcam.integer == 2)
/* The killer's shots start at the gun in the view, not at the hidden model around the camera.
   With no gun drawn the beam still does, as it does for the local player, and the rest stays on the model. */
#define CG_KILLCAM_SHOOTS_FROM_VIEW(number) (CG_KILLCAM_EYES_OF(number) && cg_drawGun.integer)
#define CG_KILLCAM_BEAM_FROM_VIEW(number) CG_KILLCAM_EYES_OF(number)
/* The one who hears: the player whose eyes we look through, else the snapshot's. The sounds for everyone
   (announcer, global pickups) start on him, so they come from no side */
#define CG_LISTENER() (CG_KILLCAM_EYES_ACTIVE() ? CG_EYES_CLIENT() : cg.snap->ps.clientNum)
/* A demo watched through another player's eyes: the recorder's own sounds, hits and medals are not his */
#define CG_DEMO_EYES_ACTIVE() (cg.demoPlayback && cg_killcamState != CG_KILLCAM_REPLAY && cg_demoEyesClient >= 0)
void CG_EyesHitsOnUs(int attacker, const playerState_t* ps, const playerState_t* ops);
void CG_EyesCheckAwards(const centity_t* cent, int* awards, qboolean* known);
/* cg_be_demohits.c: whose hit an event of the demo is, for the eyes being watched */
void CG_DemoHit(int shooter, int target, int weapon, int damage);
void CG_DemoHitLightning(int target, const vec3_t at);
void CG_DemoHitRail(int shooter, const vec3_t end);
void CG_DemoHitShotgun(const entityState_t* es);
void CG_DemoHitMissileSeen(const entityState_t* es);
void CG_DemoHitMissile(const entityState_t* es);
qboolean CG_DemoHitPainShown(int client);
void CG_AutoFollowOnObituary(int target, int attacker);
void CG_AutoFollowFrame(void);
extern qboolean cg_autoFollowActive;
#ifdef CG_PREDICT_HITSCAN
/* testing: cg_predictHitscan 0 turns it off also when the server turns it on (CS 910 pr & 2);
   without the server it forces it (LG/RG only without the server's seed) */
/* off on a local OSP v1.03be server: no lag there, the server's hits come at once */
#define CG_HITSCAN_PREDICT_ON() ((cg_predictHitscan.integer & 3) != 0 && !(cgs.localServer && cgs.osp.isOSPbe))
/* cg_predictHitscan bit 4: no console lines about predicted hits the server did not confirm */
#define CG_HITSCAN_PREDICT_HIDE_MISS 4
qboolean CG_PredictHitscanConfirm(int hits, qboolean isDamage);
void CG_PredictHitscanDrop(void);
qboolean CG_PredictHitscanConfirmPlum(int client, int damage);
/* our MG / SG / LG impacts are drawn at the shot: the server's event of the same shot is skipped */
qboolean CG_PredictHitscanOwnImpact(int weapon, int shooter);
void CG_PredictLightningImpactAdd(const vec3_t origin);
qboolean CG_PredictLightningImpactTake(const vec3_t origin);
void CG_PredictHitscanSavePoses(void);
void CG_ShotgunPatternDamage(float* origin, float* origin2, int seed, int skipNum, float quad, int* damage);
#endif
void CG_PlayPredictedHitSound(int weapon, int damage);
void CG_PlayKillcamHitSound(int weapon, qboolean haste, int damage);
void CG_HitSoundResetDelayed(void);
void CG_Obituary(entityState_t* ent);
void CG_CalcEntityLerpPositions(centity_t* cent);

//
// cg_info.c
//
void CG_LoadingString(const char* s);
void CG_LoadingItem(int itemNum);
void CG_LoadingClient(int clientNum);
void CG_DrawInformation(void);

//
// cg_scoreboard.c
//
qboolean CG_DrawOldScoreboard(void);
void CG_DrawOldTourneyScoreboard(void);
void CG_BEStatsShowStatsInfo(void);
qboolean CG_BEStatsIsShowing(void);
void CG_RoundStatsShow(void);
qboolean CG_RoundStatsIsShowing(void);
void CG_RefillStatsRequestTokens(void);
qboolean CG_TrySendStatsRequest(void);
void CG_AddStatsRequestToken(void);
void CG_RefillDstatusRequestTokens(void);
qboolean CG_TrySendDstatusRequest(void);
qboolean CG_GetDeadInFreeze(int clientNum);
qboolean CG_OSPDrawScoretable(void);
qboolean CG_BEDrawTeamScoretable(void);
void CG_ScoreboardAccuracyStatsRefresh(void);


extern int customScoreboardColorIsSet;
extern vec4_t scoreboard_colorBody;
extern vec4_t scoreboard_colorHeader;

extern vec4_t scoreboard_rtColor;
extern int customScoreboardColorIsSet_red;
extern vec4_t scoreboard_rtColorBody;
extern vec4_t scoreboard_rtColorHeader;
extern vec4_t scoreboard_rtColorTitle;

extern vec4_t scoreboard_btColor;
extern int customScoreboardColorIsSet_blue;
extern vec4_t scoreboard_btColorBody;
extern vec4_t scoreboard_btColorHeader;
extern vec4_t scoreboard_btColorTitle;

extern int customScoreboardColorIsSet_spec;
extern vec4_t scoreboard_specColorTitle;
extern vec4_t scoreboard_specColor;


//
// cg_consolecmds.c
//
qboolean CG_ConsoleCommand(void);
void CG_InitConsoleCommands(void);
void CG_OSPPrintTime_f(void);
void CG_OSPClientAuth_f(void);
void CG_OSPMoTD_f(void);
void CG_ScoresDown_f(void);
void CG_OSPWStatsDown_f(void);
void CG_OSPWStatsUp_f(void);
void CG_RoundStatsDown_f(void);
void CG_RoundStatsUp_f(void);

//
// cg_servercmds.c
//
#define CG_CHAT_COMMMON_ENABLED 1
#define CG_CHAT_TEAM_ENABLED 2
void CG_ExecuteNewServerCommands(int latestSequence);
void CG_ApplyGameState(const gameState_t* old, const gameState_t* gs);
void CG_ServerCommand(void);
void CG_ParseServerinfo(void);
void CG_ParseSysteminfo(void);
void CG_SetConfigValues(void);
void CG_ShaderStateChanged(void);
void CG_RemoveChatEscapeChar(char* text);
void CG_RemoveChatEscapeCharAll(char* text);
void CG_StringMakeEscapeCharRAW(const char* in, char* out, int max);
void CG_GetOriginalHeadHandles(const clientInfo_t* ci, qhandle_t* outModel, qhandle_t* outSkin, qhandle_t* outIcon);
qboolean CG_ClientSupportsTeamTask(int clientNum);
//
// cg_playerstate.c
//
void CG_Respawn(void);
void CG_TransitionPlayerState(playerState_t* ps, playerState_t* ops);
void CG_ExecWeaponFrame(void);
#ifdef CG_DEBUG_SERVER
void CG_DebugServerOnFireWeapon(int weapon);
void CG_DebugServerOnMissileAppear(const entityState_t* es);
void CG_DebugServerMissileFrame(const centity_t* cent, int timeshift);
#endif
void CG_CheckTeamChangeCommands(team_t prevTeam, team_t currentTeam);
void CG_CheckChangedPredictableEvents(playerState_t* ps);


//
// cg_customloc.c
//
extern qboolean customLocationsEnabled;
void CG_CustomLocationsLoad(void);

qboolean CG_MapLocs_Load(void);
void CG_MapSpawns_Load(void);
qboolean CG_MapSpawns_LoadQSP1Binary(const byte* raw, int rawLen);
qboolean CG_MapSpawns_LoadFromCatalog(const char* payload);
qboolean CG_MapSpawns_FromServer(void);
qboolean CG_MapSpawns_FromMapdata(void);
qboolean CG_MapSpawns_GetFlagStandOrigin(qboolean redFlag, vec3_t out);
void CG_AddMapSpawns(void);
int CG_MapSpawns_NumPoints(void);
int CG_MapSpawns_NumPointsForMode(int mode);
int CG_MapSpawns_ActiveModeIndex(void);
const char* CG_MapSpawns_DataSource(void);
void CG_MapSpawns_PrintList(int maxList);
/* mapdata/mapdata.q3lb entry count cap (must match tools batch size). */
#define CG_MAPDATA_Q3LB_MAX_MAPS    1024
void CG_MapBundle_Load(void);
void CG_MapBundle_LoadAllMapData(void);
void CG_MapData_GetMapBaseName(char* out, int outSize);
qboolean CG_MapBundle_HasPayload(void);
qboolean CG_MapBundle_Section(const char* magic4, const byte** out, int* outLen);
qboolean CG_MapBundle_QuerySections(int* version, int* qspLen, int* qitmLen, int* qlmLen, int* qtxLen);
const char* CG_MapBundle_DataSource(void);
void CG_TestQ3lb_f(void);
void CG_ShadowItems_Load(void);
qboolean CG_ShadowItems_ClassnameFromAbbrev(const char* abbrev, const char** outClassname);

#define CG_ITEM_NOTIFY_GROUP_YA             0
#define CG_ITEM_NOTIFY_GROUP_RA             1
/* group 2 reserved (green armor — not tracked yet) */
#define CG_ITEM_NOTIFY_GROUP_MH             3
#define CG_ITEM_NOTIFY_GROUP_POWERUP_BASE   4
#define CG_ITEM_NOTIFY_MAX_GROUPS           (4 + PW_NUM_POWERUPS)
#define CG_ITEM_NOTIFY_MAX_ENTRIES          64
#define CG_ITEM_SPAWNS_DRAW_MAX             64
#define CG_ITEM_SPAWNS_OVERLAY_MAX          3
#define CG_ITEM_SPAWNS_SPOT_MAX             32
#define CG_ITEM_SPAWNS_SPOT_MEMBERS_MAX     8

typedef struct cg_spectatorItemSpotDrawRef_s
{
	int primaryGroup;
	int overlayGroups[CG_ITEM_SPAWNS_OVERLAY_MAX];
	int overlayCount;
	int timerTrackId;
	int sortKey;
} cg_spectatorItemSpotDrawRef_t;

void CG_SpectatorItems_OnConfigStringChanged(void);
qboolean CG_SpectatorItems_GetTrackPadCoords(int trackId, int* ix, int* iy, int* iz);
void CG_SpectatorItems_OnPickedUpItem(int pickerNum, int pickItemId, int nextSpawnTime,
                                      int nextItemId);
int CG_SpectatorItems_GetGroup(int entryIndex);
int CG_SpectatorItems_GetNextSpawnTime(int entryIndex);
int CG_SpectatorItems_RemainingMs(int entryIndex);
void CG_SpectatorItems_SetHudTeamTables(qboolean hasRedTable, qboolean hasBlueTable);
int CG_SpectatorItems_BuildSpotDrawList(int trackSideFilter, cg_spectatorItemSpotDrawRef_t* out, int maxOut);
qhandle_t CG_SpectatorItems_IconShader(int group);
qboolean CG_SpectatorItems_ServerCommand(void);
void CG_ShadowItems_OnConfigStringChanged(void);
int CG_ShadowItems_NoteLiveItem(centity_t* cent);
void CG_AddShadowItems(void);
int CG_ShadowItems_PhaseEntForPoint(int pointIdx);
int CG_ShadowItems_MapPointForItemBob(centity_t* cent);
void CG_ShadowItems_OnServerNextItem(int modelindex, int trackId);
void CG_ShadowItems_OnItemPickup(int modelindex, const vec3_t playerOrigin);
void CG_ShadowItems_OnItemRespawnEvent(centity_t* cent);
int CG_ShadowItems_NumPoints(void);
int CG_ShadowItems_NumPointsForMode(int mode);
int CG_ShadowItems_ActiveModeIndex(void);
int CG_ShadowItems_DebugEffectiveMask(void);
int CG_ShadowItems_UsesServerLayout(void);
void CG_ShadowItems_PrintList(int maxList);
qboolean CG_KillConfirm_HandleEntity(centity_t* cent);
qboolean CG_KillConfirm_ApplyItemStyle(refEntity_t* ent, int team);
void CG_KillConfirm_AddQuadOverlay(const refEntity_t* baseEnt, int team);
void CG_KillConfirm_HandleServerCmd(const char* action);
void CG_AddWorldItem3D(const vec3_t origin, int modelindex, int entNumber, int miscTime, qboolean shadowGhost, int shadowGhostAlpha);
void CG_MapTPExit_Load(void);
qboolean CG_MapTPExit_LoadFromCatalog(const char* payload);
qboolean CG_MapTPExit_FromServer(void);
qboolean CG_MapTPExit_FromMapdata(void);
void CG_AddMapTPExits(void);
int CG_MapTPExit_NumPoints(void);
const char* CG_MapTPExit_DataSource(void);
void CG_MapTPExit_PrintList(int maxList);
void CG_MapCatalog_OnConfigStringChanged(void);
qboolean CG_MapLocs_GetById(int id, vec3_t origin, char* name, int nameSize);
qboolean CG_MapLocs_Count(void);
qboolean CG_MapLocs_ServerHasLocationNames(void);
void CG_MapLocs_NotifyLocationConfigStringChanged(void);
int CG_MapLocs_NumZones(void);
const char* CG_MapLocs_DataSource(void);
void CG_MapLocs_PrintList(int maxList);
const char *CG_LocationName(int locationId);
void CG_ClearTeamGlobalPosFrame(void);

void CG_WorldFlags_Reset(void);
void CG_WorldFlags_Update(void);
void CG_WorldFlags_OnFlagMark(int markType, const vec3_t origin);
qboolean CG_WorldFlags_TryConsumeDroppedFlagTeamMark(int markType, const vec3_t origin, int clientNum);
void CG_WorldFlags_DrawWorld(void);
void CG_WorldFlags_AddSceneSprites(void);
void CG_WorldFlags_DrawBorderHudMarkers(void);
int CG_WorldFlags_GetStackDropClients(int outClients[2]);
qboolean CG_WorldFlags_ClientHasStackDropFlag(int clientNum);
void CG_WorldFlags_GetStackDropFlagColor(int clientNum, vec4_t color);

void CG_UpdateTeamGlobalPosFrame(void);
qboolean CG_ClientTeamMarkerOrigin(int clientNum, vec3_t out);
qboolean CG_IsPointVisibleFromView(const vec3_t point);
void CG_EnsureTeamMarkerStackCache(qboolean gameModeNotSpectator);
int CG_TeamMarkerStackEffectiveSize(int clientNum);
float CG_TeamIndicatorLayoutPitch(float h, qboolean hasName, qboolean hasStats, qboolean hasStatsBars, qboolean hasIcon, qboolean showHealthRows);
void CG_AddGlobalPosFriendFloatSprites(void);
void CG_DrawGlobalPosFriendHudMarkers(void);
float CG_FloatSpriteRadiusAtDist(vec3_t worldOrigin, float minSize, int maxDist, float zLift);
void CG_AddFloatSpriteAtOriginParams(vec3_t worldOrigin, int subjectClientNum, qhandle_t shader, vec4_t color,
                                     float minSize, int maxDist, float alphaScale, float zLift);
void CG_FriendHudMarkerAtOriginExt(vec3_t origin, const clientInfo_t* ci, int clientNum, qboolean isFrozen, qboolean useTeamFrozen, qboolean useTeamFoeWh, int baseAngle, float alphaScale, qboolean proxyForceAlive);
/* Alpha of global pos and team proxy markers: dimmer than a visible ally, so a far one is told apart. */
#define GLOBAL_POS_DRAW_ALPHA 0.66f
void CG_TeamProxyDrawFriendMarkers(centity_t* cent);
qboolean CG_ClientMarkerFromProxy(int clientNum);
const char* CG_CustomLocationsGetName(const float* pos);
void CG_CustomLocationsSetLocation(const char* info, vec3_t loc);
qboolean CG_CustomLocationsTeamChatCode(const char* str, vec3_t cloc, char** cloc_begin, char** cloc_end);
void CG_CustomLocationsAddEntry(vec3_t pos, const char* str);
void CG_InitCTFLocations(void);
const char* CG_GetCTFLocation(int loc);


//
//cg_be_util.c
//
extern cgFontIndices_t cgFontIndices;
void CG_UpdateFontIndices(void);
void CG_UpdateBeFeatures(void);
void CG_ParseHitboxConfigString(const char* str);
void cg_printsa_f(void);
void CG_ParseCvarTwoColorsSimple(const vmCvar_t* cvar, vec4_t out1, vec4_t out2);
int CG_GetRemainingGameTimeMsec(qboolean forItemPickup);
void CG_ColorWhitenSmart(vec3_t rgb, float* alpha, float strength);
void CG_Get_f(void);

//
//cg_be_auth.c
//
extern qboolean cg_beAuthFrameDone;
void CG_BE_AuthReset(void);
void CG_BE_AuthFrame(void);
qboolean CG_BE_AuthReady(void);

//
//cg_be_autologin.c
//
void CG_BE_AutologinReset(void);
void CG_BE_AutologinFrame(void);
void CG_BE_Autologin_ServerCommand(const char *cmd);

//
//cg_be_stats
//
void CG_BEStatsResetInit(void);

//
//cg_cvardescriptions.c
//
void CG_RegisterCvarDescriptions(void);
const char* CG_GetCvarDescription(const char* cvarName);

//
// cg_teamtasks_utils.c
//
qboolean CG_IsTeamTaskSupported(void);
void CG_NotifyTeamTaskServerSupportOnMapLoad(void);
qboolean CG_TeamTaskShouldUseDeadHereWarn(void);
qhandle_t CG_GetTeamTaskShaderByType(teamtask_t taskType);
qhandle_t CG_GetPickupShader(void);
//===============================================

//
// system traps
// These functions are how the cgame communicates with the main game system
//

// print message on the local console
void        trap_Print(const char* fmt);

#ifndef Q3_VM

// Special functions to call from native VM. Fixes segmentation fault in Q3E.

// Use them as wrappers, pass acquired function address to `cmd` to make actual call.
int     trap_CG_GetValue_Q3E(int cmd, char* value, int valueSize, const char* key);
int     trap_CG_RegisterFontAtlas_Q3E(int cmd, const char* faceName, int pointSize, const char* alphabet, fontAtlasInfo_t* out);
int     trap_CG_SetDescription_Q3E(int cmd, const char* name, const char* description);
int     trap_IsRecordingDemo_Q3E(int cmd);
int     trap_Key_CapsLockOn_Q3E(int cmd);

#endif

// abort the game
void        trap_Error(const char* fmt);

// milliseconds should only be used for performance tuning, never
// for anything game related.  Get time from the CG_DrawActiveFrame parameter
int         trap_Milliseconds(void);

// console variable interaction
void        trap_Cvar_Register(vmCvar_t* vmCvar, const char* varName, const char* defaultValue, int flags);
void        trap_Cvar_Update(vmCvar_t* vmCvar);
void        trap_Cvar_Set(const char* var_name, const char* value);
void        trap_Cvar_VariableStringBuffer(const char* var_name, char* buffer, int bufsize);

// ServerCommand and ConsoleCommand parameter access
int         trap_Argc(void);
void        trap_Argv(int n, char* buffer, int bufferLength);
void        trap_Args(char* buffer, int bufferLength);
/* the engine's tokens (cg_syscalls); the trap_ ones above give the demo rewind's while it runs a command */
int         cg_engineArgc(void);
void        cg_engineArgv(int n, char* buffer, int bufferLength);
void        cg_engineArgs(char* buffer, int bufferLength);

// filesystem access
// returns length of file
int         trap_FS_FOpenFile(const char* qpath, fileHandle_t* f, fsMode_t mode);
void        trap_FS_Read(void* buffer, int len, fileHandle_t f);
void        trap_FS_Write(const void* buffer, int len, fileHandle_t f);
void        trap_FS_FCloseFile(fileHandle_t f);
int         trap_FS_Seek(fileHandle_t f, long offset, int origin);   // fsOrigin_t

// add commands to the local console as if they were typed in
// for map changing, etc.  The command is not executed immediately,
// but will be executed in order the next time console commands
// are processed
void        trap_SendConsoleCommand(const char* text);

// register a command name so the console can perform command completion.
// FIXME: replace this with a normal console command "defineCommand"?
void        trap_AddCommand(const char* cmdName);

// send a string to the server over the network
void        trap_SendClientCommand(const char* s);

// force a screen update, only used during gamestate load
void        trap_UpdateScreen(void);

// model collision
void        trap_CM_LoadMap(const char* mapname);
int         trap_CM_NumInlineModels(void);
clipHandle_t trap_CM_InlineModel(int index);         // 0 = world, 1+ = bmodels
clipHandle_t trap_CM_TempBoxModel(const vec3_t mins, const vec3_t maxs);
int         trap_CM_PointContents(const vec3_t p, clipHandle_t model);
int         trap_CM_TransformedPointContents(const vec3_t p, clipHandle_t model, const vec3_t origin, const vec3_t angles);
void        trap_CM_BoxTrace(trace_t* results, const vec3_t start, const vec3_t end,
                             const vec3_t mins, const vec3_t maxs,
                             clipHandle_t model, int brushmask);
void        trap_CM_TransformedBoxTrace(trace_t* results, const vec3_t start, const vec3_t end,
                                        const vec3_t mins, const vec3_t maxs,
                                        clipHandle_t model, int brushmask,
                                        const vec3_t origin, const vec3_t angles);

// Returns the projection of a polygon onto the solid brushes in the world
int         trap_CM_MarkFragments(int numPoints, const vec3_t* points,
                                  const vec3_t projection,
                                  int maxPoints, vec3_t pointBuffer,
                                  int maxFragments, markFragment_t* fragmentBuffer);

// normal sounds will have their volume dynamically changed as their entity
// moves and the listener moves
void        trap_S_StartSound(vec3_t origin, int entityNum, int entchannel, sfxHandle_t sfx);
void        trap_S_StopLoopingSound(int entnum);

// a local sound is always played full volume
void        trap_S_StartLocalSound(sfxHandle_t sfx, int channelNum);
void        trap_S_ClearLoopingSounds(qboolean killall);
void        trap_S_AddLoopingSound(int entityNum, const vec3_t origin, const vec3_t velocity, sfxHandle_t sfx);

/* The sounds also go to cg_visualSounds. cg_syscalls.c and cg_visualsounds.c call the real ones. */
void CG_VisualSounds_Note(const vec3_t origin, int entityNum, sfxHandle_t sfx, qboolean looping);
void CG_VisualSounds_NoteExplosion(const vec3_t origin, int clientNum, int weapon);
void CG_DrawVisualSounds(void);
void CG_VisualSounds_Clear(void);

/* cg_cgaz.c */
void CG_CgazCapture(int waterlevel);
void CG_DrawCgaz(void);
void CG_WrappedStartSound(vec3_t origin, int entityNum, int entchannel, sfxHandle_t sfx);
void CG_WrappedAddLoopingSound(int entityNum, const vec3_t origin, const vec3_t velocity, sfxHandle_t sfx);
#ifndef CG_SKIP_SOUND_WRAP
#define trap_S_StartSound(origin, entityNum, entchannel, sfx) CG_WrappedStartSound((origin), (entityNum), (entchannel), (sfx))
#define trap_S_AddLoopingSound(entityNum, origin, velocity, sfx) CG_WrappedAddLoopingSound((entityNum), (origin), (velocity), (sfx))
#endif
void        trap_S_AddRealLoopingSound(int entityNum, const vec3_t origin, const vec3_t velocity, sfxHandle_t sfx);
void        trap_S_UpdateEntityPosition(int entityNum, const vec3_t origin);

// respatialize recalculates the volumes of sound as they should be heard by the
// given entityNum and position
void        trap_S_Respatialize(int entityNum, const vec3_t origin, vec3_t axis[3], int inwater);
sfxHandle_t trap_S_RegisterSound(const char* sample, qboolean compressed);       // returns buzz if not found
void        trap_S_StartBackgroundTrack(const char* intro, const char* loop);    // empty name stops music
void    trap_S_StopBackgroundTrack(void);

/* Announcer captions (cg_announcer.c, cg_announcerText) */
#define ANNOUNCER_MAX_LINES 4
void        CG_AnnouncerClear(void);
void        CG_AnnouncerText(const char* text);
const char* CG_AnnouncerLine(int age, int* time);
void        CG_AnnouncerSound(sfxHandle_t sfx);
void        CG_AnnouncerSoundName(const char* name);
void        CG_AnnouncerCountdown(int secondsLeft);
extern vmCvar_t cg_announcerText;

/* With cg_visualSounds these do not reach the engine either: nothing to set back, no cvar touched */
void CG_WrappedStartLocalSound(sfxHandle_t sfx, int channelNum);
void CG_WrappedAddRealLoopingSound(int entityNum, const vec3_t origin, const vec3_t velocity, sfxHandle_t sfx);
#ifndef CG_SKIP_SOUND_WRAP
#define trap_S_StartLocalSound(sfx, channelNum) CG_WrappedStartLocalSound((sfx), (channelNum))
#define trap_S_AddRealLoopingSound(entityNum, origin, velocity, sfx) CG_WrappedAddRealLoopingSound((entityNum), (origin), (velocity), (sfx))
#endif


void        trap_R_LoadWorldMap(const char* mapname);

// all media should be registered during level startup to prevent
// hitches during gameplay
qhandle_t   trap_R_RegisterModel(const char* name);              // returns rgb axis if not found
qhandle_t   trap_R_RegisterSkin(const char* name);           // returns all white if not found
qhandle_t   trap_R_RegisterShader(const char* name);             // returns all white if not found
qhandle_t   trap_R_RegisterShaderNoMip(const char* name);            // returns all white if not found

// a scene is built up by calls to R_ClearScene and the various R_Add functions.
// Nothing is drawn until R_RenderScene is called.
void        trap_R_ClearScene(void);
void        trap_R_AddRefEntityToScene(const refEntity_t* re);

// polys are intended for simple wall marks, not really for doing
// significant construction
void        trap_R_AddPolyToScene(qhandle_t hShader, int numVerts, const polyVert_t* verts);
void        trap_R_AddPolysToScene(qhandle_t hShader, int numVerts, const polyVert_t* verts, int numPolys);
void        trap_R_AddLightToScene(const vec3_t org, float intensity, float r, float g, float b);
int         trap_R_LightForPoint(vec3_t point, vec3_t ambientLight, vec3_t directedLight, vec3_t lightDir);
void        trap_R_RenderScene(const refdef_t* fd);
void        trap_R_SetColor(const float* rgba);      // NULL = 1,1,1,1
void        trap_R_DrawStretchPic(float x, float y, float w, float h,
                                  float s1, float t1, float s2, float t2, qhandle_t hShader);
void        trap_R_ModelBounds(clipHandle_t model, vec3_t mins, vec3_t maxs);
int         trap_R_LerpTag(orientation_t* tag, clipHandle_t mod, int startFrame, int endFrame,
                           float frac, const char* tagName);
void        trap_R_RemapShader(const char* oldShader, const char* newShader, const char* timeOffset);

// The glconfig_t will not change during the life of a cgame.
// If it needs to change, the entire cgame will be restarted, because
// all the qhandle_t are then invalid.
void        trap_GetGlconfig(glconfig_t* glconfig);

// the gamestate should be grabbed at startup, and whenever a
// configstring changes
void        trap_GetGameState(gameState_t* gamestate);

// cgame will poll each frame to see if a newer snapshot has arrived
// that it is interested in.  The time is returned seperately so that
// snapshot latency can be calculated.
void        trap_GetCurrentSnapshotNumber(int* snapshotNumber, int* serverTime);

// a snapshot get can fail if the snapshot (or the entties it holds) is so
// old that it has fallen out of the client system queue
qboolean    trap_GetSnapshot(int snapshotNumber, snapshot_t* snapshot);

// retrieve a text command from the server stream
// the current snapshot will hold the number of the most recent command
// qfalse can be returned if the client system handled the command
// argc() / argv() can be used to examine the parameters of the command
qboolean    trap_GetServerCommand(int serverCommandNumber);

// returns the most recent command number that can be passed to GetUserCmd
// this will always be at least one higher than the number in the current
// snapshot, and it may be quite a few higher if it is a fast computer on
// a lagged connection
int         trap_GetCurrentCmdNumber(void);

qboolean    trap_GetUserCmd(int cmdNumber, usercmd_t* ucmd);

// used for the weapon select and zoom
void        trap_SetUserCmdValue(int stateValue, float sensitivityScale);

// aids for VM testing
void        testPrintInt(char* string, int i);
void        testPrintFloat(char* string, float f);

int         trap_MemoryRemaining(void);
void        trap_R_RegisterFont(const char* fontName, int pointSize, fontInfo_t* font);
qboolean    trap_Key_IsDown(int keynum);
int         trap_Key_GetCatcher(void);
void        trap_Key_SetCatcher(int catcher);
int         trap_Key_GetKey(const char* binding);

int         trap_RealTime(qtime_t* qtime);

typedef enum
{
	SYSTEM_PRINT,
	CHAT_PRINT,
	TEAMCHAT_PRINT
} q3print_t; // bk001201 - warning: useless keyword or type name in empty declaration


int trap_CIN_PlayCinematic(const char* arg0, int xpos, int ypos, int width, int height, int bits);
e_status trap_CIN_StopCinematic(int handle);
e_status trap_CIN_RunCinematic(int handle);
void trap_CIN_DrawCinematic(int handle);
void trap_CIN_SetExtents(int handle, int x, int y, int w, int h);

void trap_SnapVector(float* v);

qboolean    trap_loadCamera(const char* name);
void        trap_startCamera(int time);
qboolean    trap_getCameraInfo(int time, vec3_t* origin, vec3_t* angles);

qboolean    trap_GetEntityToken(char* buffer, int bufferSize);

void    CG_ClearParticles(void);
void    CG_AddParticles(void);
void    CG_SnowFrameStart(void);
void    CG_SnowProjectile(const vec3_t org, const vec3_t vel, int weapon);
void    CG_SnowExplosion(const vec3_t org);
/* every dynamic light of the game: trap_R_AddLightToScene, and the snow keeps the light */
void    CG_AddLightToScene(const vec3_t org, float intensity, float r, float g, float b);
void    CG_ParticleSnow(qhandle_t pshader, vec3_t origin, vec3_t origin2, int turb, float range, int snum);
void    CG_ParticleSmoke(qhandle_t pshader, centity_t* cent);
void    CG_AddParticleShrapnel(localEntity_t* le);
void    CG_ParticleSnowFlurry(qhandle_t pshader, centity_t* cent);
void    CG_ParticleBulletDebris(vec3_t org, vec3_t vel, int duration);
void    CG_ParticleSparks(vec3_t org, vec3_t vel, int duration, float x, float y, float speed);
void    CG_ParticleDust(centity_t* cent, vec3_t origin, vec3_t dir);
void    CG_ParticleMisc(qhandle_t pshader, vec3_t origin, int size, int duration, float alpha);
void    CG_ParticleExplosion(char* animStr, vec3_t origin, vec3_t vel, int duration, int sizeStart, int sizeEnd);
extern qboolean     initparticles;
int CG_NewParticleArea(int num);

qboolean CG_DrawIntermission(void);
/*************************************************************************************************/


//
// cg_ospconfig.c
//
extern int modeShotgunPromode;
extern int modeShotgunNumberOfPellets;
extern float modeShotgunKoeff;
extern int modeCpmaPmove;
extern const char* weaponNames[10];
extern const char* weaponShortNames[10];
extern int global_viewlistFirstOption;
extern int statsInfo[24];

#define OSP_STATS_UNKNOWN0          0
#define OSP_STATS_SCORE             1
#define OSP_STATS_TEAM              2
#define OSP_STATS_KILLS             3
#define OSP_STATS_DEATHS            4
#define OSP_STATS_SUCIDES           5
#define OSP_STATS_TEAM_KILLS        6
#define OSP_STATS_DMG_TEAM          7
#define OSP_STATS_DMG_GIVEN         8
#define OSP_STATS_DMG_RCVD          9
#define OSP_STATS_WINS              10
#define OSP_STATS_LOSSES            11
#define OSP_STATS_CAPS              12
#define OSP_STATS_ASSIST            13
#define OSP_STATS_DEFENCES          14
#define OSP_STATS_RETURNS           15
#define OSP_STATS_TIME              16
#define OSP_STATS_MH                17
#define OSP_STATS_GA                18
#define OSP_STATS_RA                19
#define OSP_STATS_YA                20
#define OSP_STATS_WEAPON_MASK       21
#define OSP_STATS_UNKNOWN1          22
#define OSP_STATS_UNKNOWN2          23
#define OSP_STATS_NUM               24





#define OSP_CUSTOM_CLIENT_2_IS_OPTION_ENABLED(BIT) (cgs.osp.custom_client_2 & BIT)
#define OSP_CUSTOM_CLIENT_2_IS_DMG_INFO_ALLOWED() OSP_CUSTOM_CLIENT_2_IS_OPTION_ENABLED(OSP_CUSTOM_CLIENT_2_ENABLE_DMG_INFO)


void CG_UpdateDamageInfoAllowed(void);  /* recalc cached cgs.damageInfoAllowed */

void CG_OSPEnforceCustomClientSettings(void);
void CG_BETourneyRestrict(void);
void CG_OSPCvarsRestrictValues(void);
#define CG_OSPIsGameTypeCA(gt) ((gt) >= GT_CA)
/* Missile owner (s.otherEntityNum) can't be trusted: plain OSP in CA / tourney, so own/enemy
 * plasma and grenade colors fall back to the own color. OSP2-BE servers and OSP v1.03be send it. */
#define CG_MISSILE_OWNER_UNKNOWN() (!cgs.beSupportedServer && !cgs.osp.isOSPbe                                     && (CG_OSPIsGameTypeCA(cgs.gametype) || cgs.gametype == GT_TOURNAMENT))
qboolean CG_OSPIsGameTypeFreeze(void);
qboolean CG_ClientInfoIsFreezeTinfoFrozen(const clientInfo_t* ci);
#define CG_OBITUARY_DROP_PU_MASK \
    ((1 << PW_QUAD) | (1 << PW_BATTLESUIT) | (1 << PW_HASTE) | \
     (1 << PW_INVIS) | (1 << PW_REGEN) | (1 << PW_FLIGHT))

qboolean CG_OSPIsGameTypeTDM(void);
qboolean CG_OSPIsStatsHidden(qboolean check_gametype, qboolean check_warmup);
void CG_OSPUpdateUserInfo(qboolean arg);
void CG_BEUpdateUserInfo(void);
void CG_ApplyUnfreezePhysFromServerinfo(void);
void CG_UnfreezeServerRefuse(void);

void CG_OSPConfigSetMode(int value);
void CG_OSPConfigPmoveSet(int value);
void CG_OSPConfigMinMaxPacketsSet(int value);
void CG_OSPConfigMaxMaxPacketsSet(int value);
void CG_OSPConfigMinTimenudgeSet(int value);
void CG_OSPConfigMaxTimenudgeSet(int value);
void CG_OSPConfig0x368Set(qboolean value);
void CG_OSPConfigClanBaseTDMSet(qboolean value);
void CG_OSPConfigCustomClientSet(int value);
void CG_OSPConfigCustomClient2Set(int value);
void CG_OSPConfigModeSet(int value);
void CG_OSPSetMode(int value);
void CG_PmovePhysicsResetBaseGlobals(void);
void CG_OSPConfigFreezeModeSet(int value);
void CG_OSPConfigDisableBEFeatures(int value);
void CG_OSP2BEOnComMaxfpsChanged(int value);
void CG_OSPSupportedBEServer(qboolean value);
void CG_PrintDisabledFeatures(qboolean request);
int CG_ApplyFpsclassicoDisableMask(int raw);

qboolean CG_IsSpectatorOnScreen(void);
qboolean CG_IsClientFreeFloat(void);
qboolean CG_IsFollowing(void);

//
//cg_osphud.c
//
extern int teamOverlayWidth;
void CG_OSPHUDRoutine(void);
float CG_OSPDrawPing(float y);

//
//cg_osphud.c
//
void CG_DrawCrosshair(void);

//
// cg_osputil.c
//
void CG_OSPNormalizeText(char* src, int size, char* dst);
int CG_OSPGetNormalizedStringSize(const char* str);
void CG_OSPColorsFromString(const char* s, float* a, float* b, float* c, float* d);
void CG_OSPColorFromChar(char c, float* vector);
void CG_OSPColorFromNumber(int number, float* vector);
void CG_OSPNormalizeNameCopy(char* from, char* to, unsigned int size);
void CG_DynamicMemReport(void);
const char* CG_LoadLine(const char* ptr, char* out, int outSize);
qboolean CG_ParseColorStr(const char* str, vec4_t out);
qboolean CG_IsMutedWorldSound(int soundIndex);
void CG_MuteWorldSoundCacheInvalidate(int soundIndex);
void CG_PrintUI_f(void);

qboolean CG_SendReplyMessage(const char* message);
int CG_LastTellSenderClientNum(void);
void CG_SetLastTellSenderClientNum(int clientNum);
void CG_SetLastTellSenderName(const char* name);

void CG_BEChat_UpdateFontSizeFromCvar(void);
void CG_BEChat_Init(void);
void CG_BEChat_Open(void);
void CG_BEChat_OpenHistoryView(void);
void CG_BEChat_CloseHistoryView(void);
void CG_BEChat_Close(void);
void CG_BEChat_AddLine(const char* text, int senderClientNum, int msgKind);
void CG_BEChat_TimeWentBack(void);
int CG_BEChat_HistorySenderClientNum(int linesBack);
void CG_BEChat_KeyEvent(int key, qboolean down);
void CG_BEChat_MouseEvent(int dx, int dy);
void CG_BEChat_Draw(void);
void CG_BEChat_Frame(stereoFrame_t stereoView);
void CG_BEChat_EventHandling(int type);
qboolean CG_BEChat_IsOpen(void);
qboolean CG_BEChat_IsEnterChat(void);
qboolean CG_BEChat_IsShowChat(void);
void CG_BEChat_f(void);
void CG_BEChat_Team_f(void);
void CG_BEChat_ShowHistoryDown_f(void);
void CG_BEChat_ShowHistoryUp_f(void);
void CG_BEChat_ScrollUp_f(void);
void CG_BEChat_ScrollDown_f(void);
void CG_BEChat_WindowLayout(float* outX, float* outY, float* outW, float* outH);

void CG_BEChat_EmojiSessionOpen(void);
float CG_BEChat_InputRowY(float winY, float winH);
float CG_BEChat_InputRowBgY(float winY, float winH);
void CG_BEChat_EmojiPrepareInputRow(float winX, float winY, float winW, float winH);
float CG_BEChat_EmojiInputTextMaxWidth(float contentX);
void CG_BEChat_EmojiPickerDragPoll(void);
void CG_BEChat_EmojiPickerHoverFrame(void);
void CG_BEChat_VirtualCursorPos(float* virtX, float* virtY);
void CG_BEChat_EmojiSessionClose(void);
void CG_BEChat_EmojiOnInputChanged(beChatInput_t* edit);
qboolean CG_BEChat_EmojiProcessKey(int keycode, beChatInput_t* edit, float maxTextW);
qboolean CG_BEChat_EmojiAcIsActive(void);
qboolean CG_BEChat_EmojiAcCompleteForSend(beChatInput_t* edit, float maxTextW);
qboolean CG_BEChat_AltFavHintActive(void);
qboolean CG_BEChat_AltIsHeld(void);
void CG_BEChat_AltSuppressPickerOnRelease(void);
void CG_BEChat_EmojiCursorStepLeft(beChatInput_t* edit);
void CG_BEChat_EmojiCursorStepRight(beChatInput_t* edit);
void CG_BEChat_EmojiBackspace(beChatInput_t* edit, float maxTextW);
void CG_BEChat_EmojiDelete(beChatInput_t* edit, float maxTextW);
void CG_BEChat_EmojiInsertToken(beChatInput_t* edit, const char* token, float maxTextW);
qboolean CG_BEChat_EmojiInsertFav(beChatInput_t* edit, int slotIndex, float maxTextW);
void CG_BEChat_EmojiDrawUI(float inputX, float inputY, float inputW, beChatInput_t* edit, const vec4_t color, int textFlags);
qboolean CG_BEChat_EmojiMouseDown(float virtX, float virtY, beChatInput_t* edit, float maxTextW);
qboolean CG_BEChat_EmojiPickerWheel(int wheelUp);
float CG_BEChat_EmojiButtonReserveWidth(void);
float CG_BEChat_HelpBtnReserveWidth(void);
int CG_BEChat_EmojiTextFlags(int baseFlags);

float CG_BEChat_InputFieldMaxWidth(void);
int CG_BEChat_InputByteUnitLen(const char* text, int pos, int textLen);
void CG_BEChat_InputSnapScrollPos(beChatInput_t* edit);
qboolean CG_BEChat_InputTryBackspacePalette(beChatInput_t* edit);
void CG_BEChat_InputClampScroll(beChatInput_t* edit, float maxTextW);
const char* CG_BEChat_InputPromptText(void);
float CG_BEChat_InputTextDrawX(float contentX);
qboolean CG_BEChat_CmdAcIsActive(void);
qboolean CG_BEChat_CmdAcProcessKey(int keycode, beChatInput_t* edit, float maxTextW);
void CG_BEChat_CmdAcDraw(float inputX, float inputY, beChatInput_t* edit, const vec4_t color, int textFlags);
void CG_BEChat_EmojiTogglePicker(void);

void CG_DrawPrintUI(void);
void CG_PrintUIRemoveFromActiveList(int idx);


/*
 * Check memory after allocation
 * There is qvm shutdown in CG_Error, but infinitie loop needed to make static analyzers happy
 */
#define OSP_MEMORY_CHECK(TESTPTR) \
if(!TESTPTR){\
    CG_DynamicMemReport();\
    CG_Error( "%s:%d: Couldn't allocate memory\n", __FILE__, __LINE__);\
}

//
// cg_unlagged.c
//
void CG_PredictWeaponEffects(centity_t* cent);
void CG_AddPredictedMissiles(void);
void CG_PredictInfoUpdate(void);
float CG_PredictMuzzleForward(int pmFlags);
int CG_ServerTick(void);
int CG_MissileHandoffShift(const centity_t* cent);
qboolean CG_MissileHandoffDone(const centity_t* cent);
void CG_MissileHandoffSet(const centity_t* cent, int slot);

#define MAX_PREDICTED_MISSILES 32
typedef struct
{
	qboolean     active;
	int          weapon;
	int          removeTime;
	trajectory_t pos;
	vec3_t       lastOrigin;
	qboolean     exploded;
	vec3_t       explosionOrigin;
} predictedMissile_t;
extern predictedMissile_t cg_predictedMissiles[MAX_PREDICTED_MISSILES];

//
// cg_playerscolors.c
//

#define UNIQUE_COLORS_TABLE_SIZE 24

extern const vec3_t uniqueColorTable[UNIQUE_COLORS_TABLE_SIZE];
extern const vec3_t uniqueColorTableLight[UNIQUE_COLORS_TABLE_SIZE];

#define UNIQUE_COLOR(CI) ((cg_uniqueColorTable.integer == 2) ? uniqueColorTableLight[CI % UNIQUE_COLORS_TABLE_SIZE] : uniqueColorTable[CI % UNIQUE_COLORS_TABLE_SIZE])

void CG_RebuildPlayerColors(void);
void CG_PlayerColorsLoadDefault(playerColors_t* colors);
void CG_ClientInfoUpdateColors(clientInfo_t* ci, int clientNum);
void CG_PlayerColorsFromCS(playerColors_t* colors, playerColorsOverride_t* override, const char* color1, const char* color2);
//
// cg_chatfilter.c
//
#define CG_CHATFILTER_DEFAULT_FILE "chatfilter"
typedef enum
{
	MESSAGE_NOTALLOWED,
	MESSAGE_ALLOWED_PLAYER,
	MESSAGE_ALLOWED_OTHER,
} messageAllowed_t;
messageAllowed_t CG_ChatCheckMessageAllowed(const char* message);
qboolean CG_ChatExtractSenderName(const char* message, char* name, int nameSize);
int CG_ChatResolveSenderClientNum(const char* rawMessage, int serverClientNum);
int CG_ChatClientNumFromSenderName(const char* senderName);
void CG_ChatfilterLoadFile(const char* filename);
void CG_ChatfilterSaveFile(const char* filename);
void CG_ChatfilterAddName(const char* name);
void CG_ChatfilterDeleteName(const char* name);
void CG_ChatfilterMuteClient(int clientNum);
void CG_ChatfilterUnmuteClient(int clientNum);
qboolean CG_ChatfilterIsNameMuted(const char* name);
void CG_ChatfilterDump(void);

//
// team task filter (cg_teamtasks_utils.c)
//
#define CG_TEAMTASKFILTER_DEFAULT_FILE "teamtaskfilter"
void CG_TeamTaskFilterLoadFile(const char* filename);
void CG_TeamTaskFilterSaveFile(const char* filename);
void CG_TeamTaskFilterAddName(const char* name);
void CG_TeamTaskFilterDeleteName(const char* name);
qboolean CG_TeamTaskFilterIsNameMuted(const char* name);
void CG_TeamTaskFilterDump(void);

//
// cg_teamtasks.c
//
int CG_TeamTaskPack(int toClient, int templateID, int x, int y, int z);
void CG_TeamTaskUnpack(int packed, int senderClientID, int* toClient, int* templateID, int* x, int* y, int* z);
void CG_SendTeamTaskMarkAtPosition(int toClient, int templateID, vec3_t position, qboolean ignoreDead);
void CG_HandlePlayerDeathTeamTask(int target, qboolean isUnfreezeEvent);
void CG_ClearRoundSpecificTeamTaskMarks(void);
void CG_ClearClientHereDeadMarks(int clientNum);
void CG_InitTeamTaskMarkers(void);
void CG_TeamTaskMark(vec3_t coord, int markType, int clientNum, int toClient);
void CG_TeamTaskMarkOffense(void);
void CG_TeamTaskMarkDefence(void);
void CG_TeamTaskMarkWatch(void);
void CG_TeamTaskMarkYes(void);
void CG_TeamTaskMarkThanks(void);
void CG_TeamTaskMarkNo(void);
void CG_TeamTaskMarkMedic(void);
void CG_TeamTaskMarkLocation(void);
void CG_TeamTaskMarkHere(void);
void CG_TeamTaskMarkWarn(void);
void CG_TeamTaskMarkPickup(void);
void CG_TeamTaskMarkShowDead(void);
void CG_TeamTaskMarkSend(void);
void CG_TeamTaskStoreAllyDeathPosition(int clientNum, vec3_t coord);
void CG_SelwheelMarkStart(void);
void CG_SelwheelMarkStop(void);
void CG_SelwheelMarkClose(void);
void CG_UpdateSelwheelMark(void);
void CG_UpdateAndDrawSelwheelMark(void);
void CG_DrawSelwheelIcons(void);
void CG_DrawSelwheelPointers(void);

/* TeamTask command structure */
typedef struct
{
	const char* name;
	const char* altName; /* Alternative name (e.g., "position" for "location") */
	teamtask_t taskType;
	qboolean isOverhead;
	qboolean isSelectable; /* Can be selected as default in smart mode */
	void (*action)(void);
	const char* command;
} teamTaskCommand_t;

teamTaskCommand_t* CG_GetTeamTaskCommandByName(const char* name);
qboolean CG_IsTeamTaskOverhead(teamtask_t taskType);
int CG_GetSelwheelIconAtPosition(float x, float y);
void CG_SelwheelSetElements(int count, qhandle_t* shaders, void (**actions)(void), const char** commands);
void CG_SelwheelParseTeamTaskWheel(void);


//
// cg_localevents.c
//
void CG_UpdateMyTeam(void);
void CG_HealthColorFromStats(int health, int armor, vec4_t hcolorOut, int* healthBandOut);
void CG_HealthColorFromAllyBand(int band, vec4_t hcolorOut);
void CG_UpdateVisualTeamColors(team_t realTeam);
void CG_InvalidateVisualTeamColorsCache(void);

void CG_LocalEventCvarChanged_cg_drawTimer(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_drawTeamOverlay(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cl_maxpackets(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cl_timenudge(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_ch_recordMessage(cvarTable_t* cvart);

void CG_LocalEventCvarChanged_cg_followpowerup(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_followkiller(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_followviewcam(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_autoAction(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_autoHop(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_snaps(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_useScreenShotJPEG(cvarTable_t* cvart);

void CG_LocalEventCvarChanged_r_lodCurveError(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_r_subdivisions(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_r_znear(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_trueLightning(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_r_shownormals(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_r_showtris(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_shadows(cvarTable_t* cvart);
// void CG_LocalEventCvarChanged_r_fullbright(cvarTable_t* cvart);

void CG_LocalEventCvarChanged_cg_swapSkins(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_enemyColors(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_enemyModel(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_teamColors(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_teamModel(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_teamModelFilter(cvarTable_t* cvart);

void CG_LocalEventCvarChanged_handicap(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_s_ambient(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_visualSounds(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_s_volume(cvarTable_t* cvart);
void CG_VisualSoundsHint(void);
void CG_LocalEventCvarChanged_pmove_fixed(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_phy_movetype(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_hitSounds(cvarTable_t* cvart);

void CG_LocalEventCvarChanged_cg_playerModelColors(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_playerRailColors(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_playerFrozenColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_teamModelColors(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_teamRailColors(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_teamFrozenColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_enemyModelColors(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_enemyRailColors(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_enemyFrozenColor(cvarTable_t* cvart);

void CG_LocalEventCvarChanged_cg_fragSound(cvarTable_t* cvart);

void CG_LocalEventCvarChanged_ch_file(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_shud(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_shudStyle(cvarTable_t* cvart);

void CG_LocalEventCvarChanged_ch_crosshairColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_damagePlumsColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_ch_crosshairActionColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_ch_crosshairDecorColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_ch_crosshairDecorActionColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_ch_crosshairDecorOpaque(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_ch_crosshairOpaque(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_ch_crosshairActionScale(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_ch_crosshairDecorActionScale(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_ch_crosshairActionTime(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_ch_crosshairDecorActionTime(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_damageIndicatorOpaque(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_bobup(cvarTable_t* cvart);

void CG_LocalEventCvarChanged_cg_dlightGauntlet(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_dlightMG(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_dlightSG(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_dlightGL(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_dlightRL(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_dlightLG(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_dlightRG(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_dlightPG(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_dlightBFG(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_conObituaries(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_enemyLightningColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_hitBoxColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_damageDrawFrame(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_damageFrameSize(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_damageFrameOpaque(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_enemyOutlineColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_teamOutlineColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_altBloodColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_altBlood(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_railRingsRadius(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_railRingsRotation(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_railRingsSpacing(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_railRingsSize(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_altShadowColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_enemyAltShadowColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_teamIndicatorAdjust(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_teamIndicatorColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_teamIndicatorOpaque(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_teamIndicatorBgColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_teamIndicatorBgOpaque(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_gunX(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_gunY(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_gunZ(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_teamIndicatorOffset(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_teamIndicatorMaxLength(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_teamIndicatorFade(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_teamIndicatorFontSize(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_scoreboardFont(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_teamIndicatorFont(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_teamTaskFont(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_be_infoVersionFont(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_emojiListFont(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_chatWindowFont(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_chatWindowFontSize(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_chatWindowBgColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_chatWindowBgOpaque(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_emojiListBgColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_emojiListOpaque(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_ReloadTeamTaskWheel(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_teamTaskThemeColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_centerMessagesFont(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_altGrenadesColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_enemyGrenadesColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_plasmaColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_enemyPlasmaColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_healthColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_healthLowColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_healthMidColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_redTeamColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_blueTeamColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_myTeam(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_accuracyFontSize(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_be_fontShadowOffset(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_be_ttfShadowOffset(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_accuracyFont(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_markTeam(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_markTeamColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_customSound(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_scoreboardRtColors(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_scoreboardBtColors(cvarTable_t* cvart);
void CG_RefreshScoreboardTeamColors(void);
void CG_LocalEventCvarChanged_cg_scoreboardSpecColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_bestats_font(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_bestats_pos(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_bestats_textSize(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_bestats_bgColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_roundStats_font(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_roundStats_pos(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_roundStats_textSize(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_roundStats_bgColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_roundStats_borderColor(cvarTable_t* cvart);
void CG_LocalEventBeFeaturesChanged(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_exec_weapon(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_respawnWeapon(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_exec_gametype(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_brightWeaponsOpaque(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_brightItemsOpaque(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_printui(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_teamTaskMarkTime(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_simpleItemsRadius(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_com_maxfps(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_entityOverpolate(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_battleSuitColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_enemyBattleSuitColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_quadDamageColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_enemyQuadDamageColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_kcEnemyColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_kcTeamColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_fragEffectColor(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_numbersSet(cvarTable_t* cvart);
void CG_LocalEventCvarChanged_cg_oldFlags(cvarTable_t* cvart);

#ifdef __cplusplus
}
#endif
qboolean CG_PlayerHbShapeFor(const vec3_t origin, const vec3_t mins, const vec3_t maxs, bgPlayerHb_t* hb);
void CG_PredictHitTrace(trace_t* tr, const vec3_t start, const vec3_t end, int skip, int mask, qboolean shapeEnd);
extern qboolean cg_hitscanTrailOn; /* CG_ClipMoveToEntities stretches enemy boxes (hitscan predict) */

#endif //ifndef CG_LOCAL_H
