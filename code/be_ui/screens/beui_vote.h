/*
===========================================================================
beui_vote.h - table of votes of the CALL VOTE window (beui_vote_data.c)
===========================================================================
*/

#ifndef BEUI_VOTE_H
#define BEUI_VOTE_H

/* kinds of servers: each has its own set of votes */
#define BVP_BASEQ3    0x01
#define BVP_OSP       0x02
#define BVP_QL        0x04   /* qalive: g_voteFlags, a set bit forbids */
#define BVP_RUTHLESS  0x08   /* voteflags, a set bit allows */

typedef enum
{
	BVS_MAP,          /* on the home page */
	BVS_MATCH,
	BVS_MODE,
	BVS_GAMEPLAY,
	BVS_ITEMS,
	BVS_PLAYERS,
	BVS_CLIENT,
	BVS_CUSTOM,
	BVS_COUNT
} bvoSection_t;

typedef enum
{
	BVT_ACTION,       /* cmd as is */
	BVT_TOGGLE,       /* cmd 0 / 1 */
	BVT_NUMBER,       /* cmd <number> */
	BVT_LIST,         /* cmd <one of values> */
	BVT_CVARLIST,     /* cmd <one of the numbers of the cvar "/10/20/">, sent by the server */
	BVT_PLAYER        /* cmd <client number> */
} bvoType_t;

#define BVF_QUICK     0x01   /* card in THIS MATCH */
#define BVF_OSPMAP    0x02   /* OSP mode: needs a map (the current one is added) */
#define BVF_WARMUP    0x04   /* only during the warmup */

typedef struct
{
	bvoSection_t       section;
	bvoType_t          type;
	const char*        label;
	const char*        cmd;
	int                profiles;   /* BVP_* */
	int                modes;      /* 1 << gametype, 0 - all */
	int                bit;        /* of voteflags / g_voteFlags, 0 - none */
	int                flags;      /* BVF_* */
	int                min;
	int                max;
	int                step;
	int                def;
	const char* const* values;     /* BVT_LIST */
	const char* const* names;
	int                count;
	const char*        key;        /* current value: key of the serverinfo, NULL - not told */
	const char*        cvar;       /* current value on a local server; BVT_CVARLIST: the list */
	const char*        tip;
} bvoVote_t;

extern const bvoVote_t   bvo_votes[];
extern const int         bvo_numVotes;
extern const char* const bvo_sectionNames[BVS_COUNT];

#endif
