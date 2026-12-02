/*
===========================================================================
be_demoscan.h - background scan of a .dm_68 demo

One scan at a time, spread over frames with a time budget. Compiled into
ui (demo card: map, gametype, players, scores, duration) and cgame (the
same plus the timeline: frags, deaths, match start and end).
===========================================================================
*/

#ifndef BE_DEMOSCAN_H
#define BE_DEMOSCAN_H

#define BDS_MAX_EVENTS   512
/* "demos/<name>": XQ3E names (date, server, map) often pass MAX_QPATH (64) */
#define BDS_MAX_PATH     256
#define BDS_NAME_LEN     36
#define BDS_MODEL_LEN    40

typedef enum
{
	BDS_IDLE,
	BDS_RUNNING,
	BDS_DONE,
	BDS_ERROR
} bdsState_t;

typedef enum
{
	BDS_INFO,      /* gamestate, server commands, snapshot times */
	BDS_EVENTS     /* + entity deltas for the timeline (cgame) */
} bdsMode_t;

typedef enum
{
	BDS_EV_KILL,         /* attacker killed target */
	BDS_EV_SUICIDE,      /* target died by itself or by the world */
	BDS_EV_MATCH_START,  /* warmup is over */
	BDS_EV_MATCH_END     /* intermission */
} bdsEventType_t;

typedef struct
{
	int  time;           /* server time */
	byte type;           /* bdsEventType_t */
	byte attacker;       /* client, 255 - none */
	byte target;         /* client, 255 - none */
	byte mod;            /* means of death */
} bdsEvent_t;

typedef struct
{
	char  name[BDS_NAME_LEN];       /* with color codes */
	char  model[BDS_MODEL_LEN];
	short team;                     /* team_t */
	short valid;
	int   score;
	short scored;                   /* score is known */
} bdsPlayer_t;

typedef struct
{
	char        map[MAX_QPATH];
	char        message[64];        /* CS_MESSAGE: long map name */
	char        hostname[64];
	int         gametype;
	int         timelimit;
	int         fraglimit;
	int         capturelimit;
	int         freeze;             /* OSP freeze tag (CS_OSP_FREEZE_GAME_TYPE) */
	int         clientNum;          /* the player who recorded the demo */
	int         teamScore[2];       /* red, blue; -1 unknown */
	int         firstTime;          /* first / last snapshot server time, 0 - none */
	int         lastTime;
	int         levelStartTime;     /* CS_LEVEL_START_TIME */
	bdsPlayer_t players[MAX_CLIENTS];
} bdsInfo_t;

/* path is relative to the game dir: "demos/x.dm_68" */
qboolean          BDS_Begin(const char* path, bdsMode_t mode);
/* parse until the budget (ms) is used; returns the state */
bdsState_t        BDS_Tick(int budgetMs);
void              BDS_Stop(void);
bdsState_t        BDS_State(void);
const char*       BDS_Path(void);
/* 0..1 of the file read */
float             BDS_Progress(void);

const bdsInfo_t*  BDS_Info(void);
int               BDS_NumEvents(void);
const bdsEvent_t* BDS_Events(void);

#endif
