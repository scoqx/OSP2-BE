/*
===========================================================================
be_demoscan.c - background scan of a .dm_68 demo (see be_demoscan.h)

The file is read block by block the way the engine plays it back
(CL_ReadDemoMessage / CL_ParseServerMessage of ioquake3):

  block:   int sequence, int length, length bytes of a server message
  message: long reliableAcknowledge, then svc_* commands until svc_EOF

BDS_INFO reads the gamestate, server commands and the server time of each
snapshot (the rest of the message is skipped). BDS_EVENTS (cgame only) also
decodes the playerstate and entity deltas against the old frames, to find
the EV_OBITUARY temp entities for the timeline.

Everything is static: the QVM stack is small and nothing is allocated.
===========================================================================
*/

#include "../../qcommon/q_shared.h"
#include "../../game/bg_public.h"
#include "be_msg.h"
#include "be_demoscan.h"

/* the same traps exist in ui and cgame */
int  trap_Milliseconds(void);
int  trap_FS_FOpenFile(const char* qpath, fileHandle_t* f, fsMode_t mode);
void trap_FS_Read(void* buffer, int len, fileHandle_t f);
void trap_FS_FCloseFile(fileHandle_t f);

#if defined(CGAME)
#define BDS_WITH_EVENTS 1
#endif

#define BDS_MAX_ARGS 1024

typedef struct
{
	bdsState_t   state;
	bdsMode_t    mode;
	fileHandle_t file;
	int          fileSize;
	int          bytesRead;
	char         path[BDS_MAX_PATH];
	int          messageNum;      /* sequence of the current block */
	int          cmdSequence;     /* last executed server command */
	int          warmup;          /* CS_WARMUP was set (warmup in progress) */
	qboolean     intermission;
	int          numEvents;
} bdsScan_t;

static bdsScan_t  bds;
static bdsInfo_t  bds_info;
static bdsEvent_t bds_events[BDS_MAX_EVENTS];
static byte       bds_msgData[BEMSG_MAXLEN];
static char       bds_bigCs[BIG_INFO_STRING];   /* bcs0/1/2 */

/* tokenized server command */
static char       bds_cmdLine[BIG_INFO_STRING];
static char*      bds_argv[BDS_MAX_ARGS];
static int        bds_argc;

#ifdef BDS_WITH_EVENTS
#define BDS_PACKET_BACKUP      32
#define BDS_PACKET_MASK        (BDS_PACKET_BACKUP - 1)
#define BDS_MAX_PARSE_ENTITIES 2048
#define BDS_MAX_SNAP_ENTITIES  256

typedef struct
{
	qboolean      valid;
	int           messageNum;
	int           serverTime;
	int           parseEntitiesNum;
	int           numEntities;
	playerState_t ps;
} bdsFrame_t;

static entityState_t bds_baselines[MAX_GENTITIES];
static entityState_t bds_parseEntities[BDS_MAX_PARSE_ENTITIES];
static int           bds_parseEntitiesNum;
static bdsFrame_t    bds_frames[BDS_PACKET_BACKUP];
static bdsFrame_t    bds_newFrame;
static int           bds_lastFrame;              /* messageNum of the last valid frame, -1 none */
static int           bds_eventSeen[MAX_GENTITIES]; /* frame counter + 1 when the event entity was last seen */
static int           bds_frameCount;
#endif

#ifndef BDS_WITH_EVENTS
static entityState_t bds_scratch;   /* baselines are read and dropped */
#endif

/*
=============================================================================
helpers
=============================================================================
*/

static void BDS_AddEvent(int type, int attacker, int target, int mod)
{
	bdsEvent_t* ev;

	if (bds.numEvents >= BDS_MAX_EVENTS)
	{
		return;
	}
	/* map_restart and the end of warmup come together: one marker */
	if ((type == BDS_EV_MATCH_START || type == BDS_EV_MATCH_END) && bds.numEvents &&
	        bds_events[bds.numEvents - 1].type == type && bds_info.lastTime - bds_events[bds.numEvents - 1].time < 3000)
	{
		return;
	}
	ev           = &bds_events[bds.numEvents++];
	ev->time     = bds_info.lastTime;
	ev->type     = (byte)type;
	ev->attacker = (byte)((attacker >= 0 && attacker < MAX_CLIENTS) ? attacker : 255);
	ev->target   = (byte)((target >= 0 && target < MAX_CLIENTS) ? target : 255);
	ev->mod      = (byte)mod;
}

static void BDS_Tokenize(const char* text)
{
	char* s;

	Q_strncpyz(bds_cmdLine, text, sizeof(bds_cmdLine));
	s        = bds_cmdLine;
	bds_argc = 0;

	while (bds_argc < BDS_MAX_ARGS)
	{
		while (*s && *s <= ' ')
		{
			++s;
		}
		if (!*s)
		{
			break;
		}
		if (*s == '"')
		{
			bds_argv[bds_argc++] = ++s;
			while (*s && *s != '"')
			{
				++s;
			}
		}
		else
		{
			bds_argv[bds_argc++] = s;
			while (*s > ' ')
			{
				++s;
			}
		}
		if (!*s)
		{
			break;
		}
		*s++ = 0;
	}
}

static const char* BDS_Argv(int i)
{
	return (i >= 0 && i < bds_argc) ? bds_argv[i] : "";
}

static void BDS_SetPlayer(int client, const char* cs)
{
	bdsPlayer_t* p;
	const char*  name;

	if (client < 0 || client >= MAX_CLIENTS)
	{
		return;
	}
	p    = &bds_info.players[client];
	name = cs[0] ? Info_ValueForKey(cs, "n") : "";
	if (!name[0])
	{
		p->valid = qfalse;
		return;
	}
	if (!p->valid || Q_stricmp(p->name, name))
	{
		p->scored = qfalse;
		p->score  = 0;
	}
	p->valid = qtrue;
	Q_strncpyz(p->name, name, sizeof(p->name));
	Q_strncpyz(p->model, Info_ValueForKey(cs, "model"), sizeof(p->model));
	p->team = (short)atoi(Info_ValueForKey(cs, "t"));
}

static void BDS_SetConfigString(int index, const char* cs)
{
	if (index == CS_SERVERINFO)
	{
		Q_strncpyz(bds_info.map, Info_ValueForKey(cs, "mapname"), sizeof(bds_info.map));
		Q_strncpyz(bds_info.hostname, Info_ValueForKey(cs, "sv_hostname"), sizeof(bds_info.hostname));
		bds_info.gametype     = atoi(Info_ValueForKey(cs, "g_gametype"));
		bds_info.timelimit    = atoi(Info_ValueForKey(cs, "timelimit"));
		bds_info.fraglimit    = atoi(Info_ValueForKey(cs, "fraglimit"));
		bds_info.capturelimit = atoi(Info_ValueForKey(cs, "capturelimit"));
	}
	else if (index == CS_MESSAGE)
	{
		Q_strncpyz(bds_info.message, cs, sizeof(bds_info.message));
	}
	else if (index == CS_OSP_FREEZE_GAME_TYPE)
	{
		bds_info.freeze = atoi(cs);
	}
	else if (index == CS_LEVEL_START_TIME)
	{
		bds_info.levelStartTime = atoi(cs);
	}
	else if (index == CS_WARMUP)
	{
		const int warmup = cs[0] ? 1 : 0;
		if (bds.warmup && !warmup && bds_info.lastTime)
		{
			BDS_AddEvent(BDS_EV_MATCH_START, -1, -1, 0);
		}
		bds.warmup = warmup;
	}
	else if (index == CS_INTERMISSION)
	{
		const qboolean on = atoi(cs) ? qtrue : qfalse;
		if (on && !bds.intermission && bds_info.lastTime)
		{
			BDS_AddEvent(BDS_EV_MATCH_END, -1, -1, 0);
		}
		bds.intermission = on;
	}
	else if (index == CS_SCORES1 || index == CS_SCORES2)
	{
		if (bds_info.gametype >= GT_TEAM && cs[0] && atoi(cs) != SCORE_NOT_PRESENT)
		{
			bds_info.teamScore[index - CS_SCORES1] = atoi(cs);
		}
	}
	else if (index >= CS_PLAYERS && index < CS_PLAYERS + MAX_CLIENTS)
	{
		BDS_SetPlayer(index - CS_PLAYERS, cs);
	}
}

/* "scores" of baseq3 / OSP / qalive: count red blue, then 14 values per player */
static void BDS_ParseScores(void)
{
	int n, i, base, client, score;
	qboolean any = qfalse;

	n = atoi(BDS_Argv(1));
	if (n < 0 || n > MAX_CLIENTS)
	{
		return;
	}
	/* the reset scoreboard of a restart must not hide the real one */
	for (i = 0; i < n; i++)
	{
		if (atoi(BDS_Argv(i * 14 + 5)))
		{
			any = qtrue;
			break;
		}
	}
	if (!any && (atoi(BDS_Argv(2)) || atoi(BDS_Argv(3))))
	{
		any = qtrue;
	}
	if (!any)
	{
		return;
	}

	if (bds_info.gametype >= GT_TEAM)
	{
		bds_info.teamScore[0] = atoi(BDS_Argv(2));
		bds_info.teamScore[1] = atoi(BDS_Argv(3));
	}
	for (i = 0; i < n; i++)
	{
		base   = i * 14 + 4;
		client = atoi(BDS_Argv(base));
		score  = atoi(BDS_Argv(base + 1));
		if (client < 0 || client >= MAX_CLIENTS || base + 1 >= bds_argc)
		{
			continue;
		}
		bds_info.players[client].score  = score;
		bds_info.players[client].scored = qtrue;
	}
}

static void BDS_ServerCommand(const char* text)
{
	const char* cmd;

	BDS_Tokenize(text);
	cmd = BDS_Argv(0);

	if (!Q_stricmp(cmd, "cs"))
	{
		BDS_SetConfigString(atoi(BDS_Argv(1)), BDS_Argv(2));
	}
	else if (!Q_stricmp(cmd, "bcs0"))
	{
		Q_strncpyz(bds_bigCs, BDS_Argv(2), sizeof(bds_bigCs));
	}
	else if (!Q_stricmp(cmd, "bcs1"))
	{
		Q_strcat(bds_bigCs, sizeof(bds_bigCs), BDS_Argv(2));
	}
	else if (!Q_stricmp(cmd, "bcs2"))
	{
		Q_strcat(bds_bigCs, sizeof(bds_bigCs), BDS_Argv(2));
		BDS_SetConfigString(atoi(BDS_Argv(1)), bds_bigCs);
	}
	else if (!Q_stricmp(cmd, "scores"))
	{
		BDS_ParseScores();
	}
	else if (!Q_stricmp(cmd, "map_restart"))
	{
		if (bds_info.lastTime)
		{
			BDS_AddEvent(BDS_EV_MATCH_START, -1, -1, 0);
		}
	}
}

/*
=============================================================================
message parsing
=============================================================================
*/

static qboolean BDS_ParseGamestate(beMsg_t* msg)
{
	static const entityState_t nullstate;
	int cmd, index, num;

	bds.cmdSequence = BEMsg_ReadLong(msg);

	for (;;)
	{
		cmd = BEMsg_ReadByte(msg);
		if (cmd == BEMSG_SVC_EOF)
		{
			break;
		}
		if (cmd == BEMSG_SVC_CONFIGSTRING)
		{
			index = BEMsg_ReadShort(msg);
			if (index < 0 || index >= MAX_CONFIGSTRINGS)
			{
				return qfalse;
			}
			BDS_SetConfigString(index, BEMsg_ReadBigString(msg));
		}
		else if (cmd == BEMSG_SVC_BASELINE)
		{
			num = BEMsg_ReadBits(msg, GENTITYNUM_BITS);
			if (num < 0 || num >= MAX_GENTITIES)
			{
				return qfalse;
			}
#ifdef BDS_WITH_EVENTS
			if (!BEMsg_ReadDeltaEntity(msg, &nullstate, &bds_baselines[num], num))
#else
			if (!BEMsg_ReadDeltaEntity(msg, &nullstate, &bds_scratch, num))
#endif
			{
				return qfalse;
			}
		}
		else
		{
			return qfalse;
		}
		if (BEMsg_Overflowed(msg))
		{
			return qfalse;
		}
	}

	bds_info.clientNum = BEMsg_ReadLong(msg);
	BEMsg_ReadLong(msg);   /* checksum feed */

#ifdef BDS_WITH_EVENTS
	memset(bds_frames, 0, sizeof(bds_frames));
	bds_lastFrame = -1;
#endif
	return qtrue;
}

#ifdef BDS_WITH_EVENTS

static void BDS_DeltaEntity(beMsg_t* msg, bdsFrame_t* frame, int newnum, const entityState_t* old, qboolean unchanged)
{
	entityState_t* state = &bds_parseEntities[bds_parseEntitiesNum & (BDS_MAX_PARSE_ENTITIES - 1)];

	if (unchanged)
	{
		*state = *old;
	}
	else
	{
		BEMsg_ReadDeltaEntity(msg, old, state, newnum);
	}
	if (state->number == MAX_GENTITIES - 1)
	{
		return;    /* removed */
	}
	bds_parseEntitiesNum++;
	frame->numEntities++;
}

static void BDS_ParsePacketEntities(beMsg_t* msg, const bdsFrame_t* oldframe, bdsFrame_t* newframe)
{
	const entityState_t* oldstate = NULL;
	int oldindex = 0;
	int oldnum, newnum;

	newframe->parseEntitiesNum = bds_parseEntitiesNum;
	newframe->numEntities      = 0;

#define BDS_NEXT_OLD()                                                                                         \
	if (!oldframe || oldindex >= oldframe->numEntities) { oldnum = 99999; }                                    \
	else                                                                                                       \
	{                                                                                                          \
		oldstate = &bds_parseEntities[(oldframe->parseEntitiesNum + oldindex) & (BDS_MAX_PARSE_ENTITIES - 1)]; \
		oldnum   = oldstate->number;                                                                           \
	}

	BDS_NEXT_OLD();

	for (;;)
	{
		newnum = BEMsg_ReadBits(msg, GENTITYNUM_BITS);
		if (newnum == MAX_GENTITIES - 1 || BEMsg_Overflowed(msg))
		{
			break;
		}
		while (oldnum < newnum)
		{
			BDS_DeltaEntity(msg, newframe, oldnum, oldstate, qtrue);
			oldindex++;
			BDS_NEXT_OLD();
		}
		if (oldnum == newnum)
		{
			BDS_DeltaEntity(msg, newframe, newnum, oldstate, qfalse);
			oldindex++;
			BDS_NEXT_OLD();
			continue;
		}
		if (oldnum > newnum)
		{
			BDS_DeltaEntity(msg, newframe, newnum, &bds_baselines[newnum], qfalse);
		}
	}
	while (oldnum != 99999)
	{
		BDS_DeltaEntity(msg, newframe, oldnum, oldstate, qtrue);
		oldindex++;
		BDS_NEXT_OLD();
	}
#undef BDS_NEXT_OLD
}

/* temp entities of a new frame: an event fires the first frame it is seen */
static void BDS_FrameEvents(const bdsFrame_t* frame)
{
	int i, num, event, target, attacker;
	const entityState_t* es;

	bds_frameCount++;
	for (i = 0; i < frame->numEntities; i++)
	{
		es  = &bds_parseEntities[(frame->parseEntitiesNum + i) & (BDS_MAX_PARSE_ENTITIES - 1)];
		num = es->number;
		if (es->eType <= ET_EVENTS)
		{
			continue;
		}
		if (bds_eventSeen[num] && bds_eventSeen[num] == bds_frameCount - 1)
		{
			/* seen in the previous frame: same event */
			bds_eventSeen[num] = bds_frameCount;
			continue;
		}
		bds_eventSeen[num] = bds_frameCount;

		event = (es->eType - ET_EVENTS) & ~EV_EVENT_BITS;
		if (event != EV_OBITUARY)
		{
			continue;
		}
		target   = es->otherEntityNum;
		attacker = es->otherEntityNum2;
		if (attacker < 0 || attacker >= MAX_CLIENTS || attacker == target)
		{
			BDS_AddEvent(BDS_EV_SUICIDE, -1, target, es->eventParm);
		}
		else
		{
			BDS_AddEvent(BDS_EV_KILL, attacker, target, es->eventParm);
		}
	}
}
#endif

static qboolean BDS_ParseSnapshot(beMsg_t* msg)
{
	const int serverTime = BEMsg_ReadLong(msg);

	if (BEMsg_Overflowed(msg))
	{
		return qfalse;
	}
	if (!bds_info.firstTime)
	{
		bds_info.firstTime = serverTime;
	}
	if (serverTime > bds_info.lastTime)
	{
		bds_info.lastTime = serverTime;
	}

#ifdef BDS_WITH_EVENTS
	if (bds.mode == BDS_EVENTS)
	{
		bdsFrame_t* old = NULL;
		int deltaNum, len;
		byte areamask[MAX_MAP_AREA_BYTES];

		memset(&bds_newFrame, 0, sizeof(bds_newFrame));
		bds_newFrame.serverTime = serverTime;
		bds_newFrame.messageNum = bds.messageNum;

		deltaNum = BEMsg_ReadByte(msg);
		deltaNum = deltaNum ? bds.messageNum - deltaNum : -1;
		BEMsg_ReadByte(msg);   /* snapFlags */

		if (deltaNum <= 0)
		{
			bds_newFrame.valid = qtrue;
		}
		else
		{
			old = &bds_frames[deltaNum & BDS_PACKET_MASK];
			if (old->valid && old->messageNum == deltaNum &&
			        bds_parseEntitiesNum - old->parseEntitiesNum <= BDS_MAX_PARSE_ENTITIES - BDS_MAX_SNAP_ENTITIES)
			{
				bds_newFrame.valid = qtrue;
			}
		}

		len = BEMsg_ReadByte(msg);
		if (len < 0 || len > (int)sizeof(areamask))
		{
			return qfalse;
		}
		BEMsg_ReadData(msg, areamask, len);

		if (!BEMsg_ReadDeltaPlayerstate(msg, old ? &old->ps : NULL, &bds_newFrame.ps))
		{
			return qfalse;
		}
		BDS_ParsePacketEntities(msg, old, &bds_newFrame);

		if (bds_newFrame.valid && !BEMsg_Overflowed(msg))
		{
			int n = bds_lastFrame + 1;
			if (bds_lastFrame < 0 || bds_newFrame.messageNum - n >= BDS_PACKET_BACKUP)
			{
				n = bds_newFrame.messageNum - (BDS_PACKET_BACKUP - 1);
			}
			for (; n < bds_newFrame.messageNum; n++)
			{
				bds_frames[n & BDS_PACKET_MASK].valid = qfalse;
			}
			bds_frames[bds_newFrame.messageNum & BDS_PACKET_MASK] = bds_newFrame;
			bds_lastFrame = bds_newFrame.messageNum;
			BDS_FrameEvents(&bds_newFrame);
		}
	}
#endif
	return qtrue;
}

static qboolean BDS_ParseMessage(beMsg_t* msg)
{
	int cmd, seq;
	const char* s;

	BEMsg_Bitstream(msg);
	BEMsg_ReadLong(msg);   /* reliableAcknowledge */

	for (;;)
	{
		if (BEMsg_Overflowed(msg))
		{
			return qtrue;   /* truncated message: skip it */
		}
		cmd = BEMsg_ReadByte(msg);
		switch (cmd)
		{
			case BEMSG_SVC_EOF:
				return qtrue;
			case BEMSG_SVC_NOP:
				break;
			case BEMSG_SVC_SERVERCOMMAND:
				seq = BEMsg_ReadLong(msg);
				s   = BEMsg_ReadString(msg);
				if (seq > bds.cmdSequence)
				{
					bds.cmdSequence = seq;
					BDS_ServerCommand(s);
				}
				break;
			case BEMSG_SVC_GAMESTATE:
				if (!BDS_ParseGamestate(msg))
				{
					return qfalse;
				}
				break;
			case BEMSG_SVC_SNAPSHOT:
				if (!BDS_ParseSnapshot(msg))
				{
					return qfalse;
				}
				/* INFO: the rest of the snapshot is not needed */
				if (bds.mode == BDS_INFO)
				{
					return qtrue;
				}
				break;
			default:
				/* download, voip, extensions: nothing more to read here */
				return qtrue;
		}
	}
}

/* qfalse: end of the demo */
static qboolean BDS_ReadBlock(void)
{
	int      seq, len;
	beMsg_t  msg;

	if (bds.bytesRead + 8 > bds.fileSize)
	{
		return qfalse;
	}
	trap_FS_Read(&seq, 4, bds.file);
	trap_FS_Read(&len, 4, bds.file);
	bds.bytesRead += 8;
	/* the file is little endian, like every platform the game runs on */

	if (seq == -1 || len == -1 || len <= 0 || len > BEMSG_MAXLEN || bds.bytesRead + len > bds.fileSize)
	{
		return qfalse;
	}
	trap_FS_Read(bds_msgData, len, bds.file);
	bds.bytesRead += len;
	bds.messageNum = seq;

	BEMsg_Init(&msg, bds_msgData, len);
	if (!BDS_ParseMessage(&msg))
	{
		bds.state = BDS_ERROR;
		return qfalse;
	}
	return qtrue;
}

/*
=============================================================================
API
=============================================================================
*/

static void BDS_Close(void)
{
	if (bds.file)
	{
		trap_FS_FCloseFile(bds.file);
		bds.file = 0;
	}
}

qboolean BDS_Begin(const char* path, bdsMode_t mode)
{
	int i;

	BDS_Stop();

	memset(&bds_info, 0, sizeof(bds_info));
	bds_info.teamScore[0] = bds_info.teamScore[1] = -1;
	bds_info.clientNum    = -1;
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		bds_info.players[i].team = TEAM_FREE;
	}
#ifdef BDS_WITH_EVENTS
	bds_parseEntitiesNum = 0;
	bds_lastFrame        = -1;
	bds_frameCount       = 0;
	memset(bds_eventSeen, 0, sizeof(bds_eventSeen));
#else
	if (mode == BDS_EVENTS)
	{
		mode = BDS_INFO;
	}
#endif

	Q_strncpyz(bds.path, path, sizeof(bds.path));
	bds.mode     = mode;
	bds.fileSize = trap_FS_FOpenFile(path, &bds.file, FS_READ);
	if (!bds.file || bds.fileSize <= 0)
	{
		BDS_Close();
		bds.state = BDS_ERROR;
		return qfalse;
	}
	bds.state = BDS_RUNNING;
	return qtrue;
}

bdsState_t BDS_Tick(int budgetMs)
{
	const int start = trap_Milliseconds();
	int blocks = 0;

	if (bds.state != BDS_RUNNING)
	{
		return bds.state;
	}
	for (;;)
	{
		if (!BDS_ReadBlock())
		{
			BDS_Close();
			if (bds.state == BDS_RUNNING)
			{
				bds.state = BDS_DONE;
			}
			/* an error after the gamestate still leaves a useful card */
			if (bds.state == BDS_ERROR && bds_info.map[0])
			{
				bds.state = BDS_DONE;
			}
			break;
		}
		/* the clock is cheap but not free: check it every few blocks */
		if ((++blocks & 7) == 0 && trap_Milliseconds() - start >= budgetMs)
		{
			break;
		}
	}
	return bds.state;
}

void BDS_Stop(void)
{
	BDS_Close();
	bds.state       = BDS_IDLE;
	bds.bytesRead   = 0;
	bds.fileSize    = 0;
	bds.cmdSequence = 0;
	bds.warmup      = 0;
	bds.intermission = qfalse;
	bds.numEvents   = 0;
	bds.path[0]     = 0;
}

bdsState_t BDS_State(void)
{
	return bds.state;
}

const char* BDS_Path(void)
{
	return bds.path;
}

float BDS_Progress(void)
{
	if (bds.state == BDS_DONE)
	{
		return 1.0f;
	}
	return bds.fileSize > 0 ? (float)bds.bytesRead / (float)bds.fileSize : 0.0f;
}

const bdsInfo_t* BDS_Info(void)
{
	return &bds_info;
}

int BDS_NumEvents(void)
{
	return bds.numEvents;
}

const bdsEvent_t* BDS_Events(void)
{
	return bds_events;
}
