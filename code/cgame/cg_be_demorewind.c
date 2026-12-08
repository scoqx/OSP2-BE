/*
===========================================================================
cg_be_demorewind.c - seeking a demo back without restarting it

The engine only plays a demo forward. To go back, cgame reads the demo
file itself and shows it from its own snapshots:

- Index: while the demo plays, a reader goes through the whole file in the
  background (a few ms a frame) and keeps a keyframe every few seconds:
  the file offset, the configstrings, the last server command number, the
  last "scores" and the frames the next deltas are made against.
- Rewind: the engine is stopped with timescale 0 (Quake3e holds a demo in
  place then, cgame is still called every frame). A second reader starts
  at the keyframe at or before the target and decodes up to it, running
  the server commands on the way silently. From there cgame takes its
  snapshots and server commands from that reader and keeps its own clock.
- Back to the engine: the engine has not moved. When the own clock reaches
  the engine's time, timescale comes back and the engine snapshots follow
  on; they have the same numbers (the demo message numbers). A seek past
  the engine's time goes back to the engine at once and plays fast from
  there, as before.

Message parsing follows CL_ParseServerMessage / CL_ParseSnapshot and the
server command handling CL_GetServerCommand of Quake3e. be_msg.c decodes.
Everything is static: the QVM stack is small and nothing is allocated.
===========================================================================
*/

#include "cg_local.h"
#include "../be_ui/shared/be_msg.h"
#include "superhud/superhud.h"

#define BDR_PACKET_BACKUP      32
#define BDR_PACKET_MASK        (BDR_PACKET_BACKUP - 1)
#define BDR_MAX_PARSE_ENTITIES 2048
#define BDR_CMD_BACKUP         64       /* MAX_RELIABLE_COMMANDS */
#define BDR_CMD_MASK           (BDR_CMD_BACKUP - 1)
#define BDR_MAX_ARGS           1024     /* MAX_STRING_TOKENS */

#define BDR_KEY_INTERVAL       5000     /* ms of the demo between keyframes, doubles when the pool is full */
#define BDR_MAX_KEYS           2048
#define BDR_POOL_BYTES         CG_SHARED_BUFFER_BYTES   /* cg_sharedBuffer, the killcam's outside demos */
#define BDR_KEY_FRAMES         2        /* the last frames kept with a keyframe */
#define BDR_INDEX_BUDGET       2        /* ms a frame for the index */
#define BDR_HURRY_BUDGET       10       /* ms a frame while a seek waits for it */
#define BDR_MAX_DECODE_MS      60000    /* past the last keyframe of an unfinished index */

typedef struct
{
	qboolean      valid;
	int           messageNum;
	int           serverTime;
	int           snapFlags;
	int           cmdSequence;        /* the server commands received with it */
	int           parseEntitiesNum;
	int           numEntities;
	byte          areamask[MAX_MAP_AREA_BYTES];
	playerState_t ps;
} bdrFrame_t;

typedef struct
{
	fileHandle_t  file;
	int           fileSize;
	int           offset;             /* of the next block */
	int           messageNum;         /* of the last block read */
	int           cmdSequence;        /* last server command received */
	qboolean      keepCommands;       /* the playback reader: commands wait for cgame */
	qboolean      ended;

	gameState_t   gs;
	char          bigCs[BIG_INFO_STRING];

	bdrFrame_t    frames[BDR_PACKET_BACKUP];
	int           lastFrame;          /* messageNum of the last valid frame, -1 none */
	int           newFrame;           /* the last block brought this valid frame, -1 none */
	entityState_t parseEntities[BDR_MAX_PARSE_ENTITIES];
	int           parseEntitiesNum;

	char          commands[BDR_CMD_BACKUP][MAX_STRING_CHARS];
	char          lastScores[MAX_STRING_CHARS];   /* the index reader: the last "scores" */
} bdrReader_t;

typedef struct
{
	int serverTime;
	int messageNum;
	int offset;
	int cmdSequence;
	int data;                         /* in the pool */
	int size;
} bdrKey_t;

/* the baselines come with the gamestate, the same for both readers */
static entityState_t bdr_baselines[MAX_GENTITIES];
static byte          bdr_msgData[BEMSG_MAXLEN];

static bdrReader_t   bdr_index;
static bdrReader_t   bdr_play;

static bdrKey_t      bdr_keys[BDR_MAX_KEYS];
static int           bdr_numKeys;
#define bdr_pool cg_sharedBuffer
static int           bdr_poolUsed;
static int           bdr_keyInterval;
static int           bdr_nextKeyTime;
static qboolean      bdr_indexRunning;
static qboolean      bdr_indexDone;
static int           bdr_indexedTime;    /* server time of the last frame the index has read */
static qboolean      bdr_hurry;
static char          bdr_path[MAX_QPATH * 4];

static gameState_t   bdr_tmpGs;

/* the command line given to CG_ServerCommand, for CG_Argv */
static char          bdr_cmdLine[BIG_INFO_STRING];
static char          bdr_tokenText[BIG_INFO_STRING + BDR_MAX_ARGS];
static char*         bdr_argv[BDR_MAX_ARGS];
static int           bdr_argc;
qboolean             cg_demoRewindArgs;

typedef struct
{
	qboolean active;
	qboolean syncing;             /* the commands are run again from a keyframe (CG_DemoRewind_Sync) */
	int      clock;               /* the demo time cgame is at */
	float    clockFrac;
	int      lastReal;
	float    speed;               /* 0 paused */
	int      engineTime;          /* the stopped engine */
	int      engineLatest;        /* its latest snapshot number */
} demoRewind_t;

static demoRewind_t rw;

/*
=============================================================================
gamestate
=============================================================================
*/

static void BDR_GsClear(gameState_t* gs)
{
	memset(gs, 0, sizeof(*gs));
	gs->dataCount = 1;    /* the first 0 for the empty strings */
}

static qboolean BDR_GsAppend(gameState_t* gs, int index, const char* s)
{
	const int len = strlen(s);

	if (!len)
	{
		return qtrue;
	}
	if (len + 1 + gs->dataCount > MAX_GAMESTATE_CHARS)
	{
		return qfalse;
	}
	gs->stringOffsets[index] = gs->dataCount;
	memcpy(gs->stringData + gs->dataCount, s, len + 1);
	gs->dataCount += len + 1;
	return qtrue;
}

/* CL_ConfigstringModified: the gamestate is built again without the old string */
static void BDR_GsSet(gameState_t* gs, int index, const char* s)
{
	int i;

	if (index < 0 || index >= MAX_CONFIGSTRINGS || !strcmp(gs->stringData + gs->stringOffsets[index], s))
	{
		return;
	}
	bdr_tmpGs = *gs;
	BDR_GsClear(gs);
	for (i = 0; i < MAX_CONFIGSTRINGS; i++)
	{
		if (!BDR_GsAppend(gs, i, i == index ? s : bdr_tmpGs.stringData + bdr_tmpGs.stringOffsets[i]))
		{
			*gs = bdr_tmpGs;    /* does not fit: keep the old one */
			return;
		}
	}
}

/*
=============================================================================
command lines (Cmd_TokenizeString)
=============================================================================
*/

static void BDR_Tokenize(const char* text)
{
	const char* s = text;
	char*       out = bdr_tokenText;
	char* const end = bdr_tokenText + sizeof(bdr_tokenText) - 1;

	Q_strncpyz(bdr_cmdLine, text, sizeof(bdr_cmdLine));
	bdr_argc = 0;

	for (;;)
	{
		if (bdr_argc >= BDR_MAX_ARGS)
		{
			return;
		}
		for (;;)
		{
			while (*s && *s <= ' ')
			{
				s++;
			}
			if (!*s)
			{
				return;
			}
			if (s[0] == '/' && s[1] == '/')
			{
				return;
			}
			if (s[0] == '/' && s[1] == '*')
			{
				while (*s && !(s[0] == '*' && s[1] == '/'))
				{
					s++;
				}
				if (*s)
				{
					s += 2;
				}
				continue;
			}
			break;
		}

		bdr_argv[bdr_argc++] = out;
		if (*s == '"')
		{
			s++;
			while (*s && *s != '"' && out < end)
			{
				*out++ = *s++;
			}
			*out++ = 0;
			if (!*s)
			{
				return;
			}
			s++;
			continue;
		}
		while (*s > ' ' && out < end)
		{
			if (s[0] == '"')
			{
				break;
			}
			if (s[0] == '/' && (s[1] == '/' || s[1] == '*'))
			{
				break;
			}
			*out++ = *s++;
		}
		*out++ = 0;
		if (!*s || out >= end)
		{
			return;
		}
	}
}

static const char* BDR_Argv(int i)
{
	return (i >= 0 && i < bdr_argc) ? bdr_argv[i] : "";
}

/* Cmd_ArgsFrom */
static void BDR_ArgsFrom(int from, char* buffer, int size)
{
	int i;

	buffer[0] = 0;
	for (i = from; i < bdr_argc; i++)
	{
		Q_strcat(buffer, size, bdr_argv[i]);
		if (i != bdr_argc - 1)
		{
			Q_strcat(buffer, size, " ");
		}
	}
}

/* A server command from the demo rewind is tokenized here, not in the engine. In the QVM the engine's
   Argc/Argv/Args are syscalls of cg_syscalls.asm, so the choice is made here for both builds. */
int trap_Argc(void)
{
	return cg_demoRewindArgs ? bdr_argc : cg_engineArgc();
}

void trap_Argv(int n, char* buffer, int bufferLength)
{
	if (cg_demoRewindArgs)
	{
		Q_strncpyz(buffer, BDR_Argv(n), bufferLength);
		return;
	}
	cg_engineArgv(n, buffer, bufferLength);
}

void trap_Args(char* buffer, int bufferLength)
{
	if (cg_demoRewindArgs)
	{
		BDR_ArgsFrom(1, buffer, bufferLength);
		return;
	}
	cg_engineArgs(buffer, bufferLength);
}

/*
=============================================================================
reader
=============================================================================
*/

static void BDR_Close(bdrReader_t* r)
{
	if (r->file)
	{
		trap_FS_FCloseFile(r->file);
		r->file = 0;
	}
}

static void BDR_ResetFrames(bdrReader_t* r)
{
	int i;

	for (i = 0; i < BDR_PACKET_BACKUP; i++)
	{
		r->frames[i].valid = qfalse;
	}
	r->lastFrame = -1;
	r->newFrame = -1;
	r->parseEntitiesNum = 0;
}

static qboolean BDR_Open(bdrReader_t* r, const char* path, qboolean keepCommands)
{
	BDR_Close(r);
	r->fileSize = trap_FS_FOpenFile(path, &r->file, FS_READ);
	if (!r->file || r->fileSize <= 0)
	{
		BDR_Close(r);
		return qfalse;
	}
	r->offset = 0;
	r->messageNum = 0;
	r->cmdSequence = 0;
	r->keepCommands = keepCommands;
	r->ended = qfalse;
	r->bigCs[0] = 0;
	r->lastScores[0] = 0;
	BDR_GsClear(&r->gs);
	BDR_ResetFrames(r);
	return qtrue;
}

/* The index reader runs the commands at once: the gamestate and the last scores for the keyframes */
static void BDR_IndexCommand(bdrReader_t* r, const char* text)
{
	char        value[BIG_INFO_STRING];
	const char* cmd;

	BDR_Tokenize(text);
	cmd = BDR_Argv(0);
	if (!strcmp(cmd, "cs"))
	{
		BDR_ArgsFrom(2, value, sizeof(value));
		BDR_GsSet(&r->gs, atoi(BDR_Argv(1)), value);
	}
	else if (!strcmp(cmd, "bcs0"))
	{
		Com_sprintf(r->bigCs, sizeof(r->bigCs), "%s", BDR_Argv(2));
	}
	else if (!strcmp(cmd, "bcs1"))
	{
		Q_strcat(r->bigCs, sizeof(r->bigCs), BDR_Argv(2));
	}
	else if (!strcmp(cmd, "bcs2"))
	{
		Q_strcat(r->bigCs, sizeof(r->bigCs), BDR_Argv(2));
		BDR_GsSet(&r->gs, atoi(BDR_Argv(1)), r->bigCs);
		r->bigCs[0] = 0;
	}
	else if (!strcmp(cmd, "scores"))
	{
		Q_strncpyz(r->lastScores, text, sizeof(r->lastScores));
	}
}

static qboolean BDR_ParseGamestate(bdrReader_t* r, beMsg_t* msg)
{
	static const entityState_t nullstate;
	int cmd, index, num;

	BDR_GsClear(&r->gs);
	r->cmdSequence = BEMsg_ReadLong(msg);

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
			if (!BDR_GsAppend(&r->gs, index, BEMsg_ReadBigString(msg)))
			{
				return qfalse;
			}
		}
		else if (cmd == BEMSG_SVC_BASELINE)
		{
			num = BEMsg_ReadBits(msg, GENTITYNUM_BITS);
			if (num < 0 || num >= MAX_GENTITIES)
			{
				return qfalse;
			}
			if (!BEMsg_ReadDeltaEntity(msg, &nullstate, &bdr_baselines[num], num))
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
	BEMsg_ReadLong(msg);   /* clientNum */
	BEMsg_ReadLong(msg);   /* checksum feed */
	BDR_ResetFrames(r);
	return qtrue;
}

static void BDR_DeltaEntity(bdrReader_t* r, beMsg_t* msg, bdrFrame_t* frame, int newnum, const entityState_t* old, qboolean unchanged)
{
	entityState_t* state = &r->parseEntities[r->parseEntitiesNum & (BDR_MAX_PARSE_ENTITIES - 1)];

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
	r->parseEntitiesNum++;
	frame->numEntities++;
}

static void BDR_ParsePacketEntities(bdrReader_t* r, beMsg_t* msg, const bdrFrame_t* oldframe, bdrFrame_t* newframe)
{
	const entityState_t* oldstate = NULL;
	int oldindex = 0;
	int oldnum, newnum;

	newframe->parseEntitiesNum = r->parseEntitiesNum;
	newframe->numEntities      = 0;

#define BDR_NEXT_OLD()                                                                                            \
	if (!oldframe || oldindex >= oldframe->numEntities) { oldnum = 99999; }                                       \
	else                                                                                                          \
	{                                                                                                             \
		oldstate = &r->parseEntities[(oldframe->parseEntitiesNum + oldindex) & (BDR_MAX_PARSE_ENTITIES - 1)];     \
		oldnum   = oldstate->number;                                                                              \
	}

	BDR_NEXT_OLD();

	for (;;)
	{
		newnum = BEMsg_ReadBits(msg, GENTITYNUM_BITS);
		if (newnum == MAX_GENTITIES - 1 || BEMsg_Overflowed(msg))
		{
			break;
		}
		while (oldnum < newnum)
		{
			BDR_DeltaEntity(r, msg, newframe, oldnum, oldstate, qtrue);
			oldindex++;
			BDR_NEXT_OLD();
		}
		if (oldnum == newnum)
		{
			BDR_DeltaEntity(r, msg, newframe, newnum, oldstate, qfalse);
			oldindex++;
			BDR_NEXT_OLD();
			continue;
		}
		if (oldnum > newnum)
		{
			BDR_DeltaEntity(r, msg, newframe, newnum, &bdr_baselines[newnum], qfalse);
		}
	}
	while (oldnum != 99999)
	{
		BDR_DeltaEntity(r, msg, newframe, oldnum, oldstate, qtrue);
		oldindex++;
		BDR_NEXT_OLD();
	}
#undef BDR_NEXT_OLD
}

static qboolean BDR_ParseSnapshot(bdrReader_t* r, beMsg_t* msg)
{
	static bdrFrame_t newFrame;
	bdrFrame_t* old = NULL;
	int deltaNum, len, n;

	memset(&newFrame, 0, sizeof(newFrame));
	newFrame.serverTime  = BEMsg_ReadLong(msg);
	newFrame.messageNum  = r->messageNum;
	newFrame.cmdSequence = r->cmdSequence;

	deltaNum = BEMsg_ReadByte(msg);
	deltaNum = deltaNum ? r->messageNum - deltaNum : -1;
	newFrame.snapFlags = BEMsg_ReadByte(msg);

	if (deltaNum <= 0)
	{
		newFrame.valid = qtrue;
	}
	else
	{
		old = &r->frames[deltaNum & BDR_PACKET_MASK];
		if (old->valid && old->messageNum == deltaNum &&
		        r->parseEntitiesNum - old->parseEntitiesNum <= BDR_MAX_PARSE_ENTITIES - MAX_ENTITIES_IN_SNAPSHOT)
		{
			newFrame.valid = qtrue;
		}
	}

	len = BEMsg_ReadByte(msg);
	if (len < 0 || len > (int)sizeof(newFrame.areamask))
	{
		return qfalse;
	}
	BEMsg_ReadData(msg, newFrame.areamask, len);

	if (!BEMsg_ReadDeltaPlayerstate(msg, old ? &old->ps : NULL, &newFrame.ps))
	{
		return qfalse;
	}
	BDR_ParsePacketEntities(r, msg, old, &newFrame);

	if (!newFrame.valid || BEMsg_Overflowed(msg))
	{
		return qtrue;    /* a lost delta: the next frames will do */
	}

	n = r->lastFrame + 1;
	if (r->lastFrame < 0 || newFrame.messageNum - n >= BDR_PACKET_BACKUP)
	{
		n = newFrame.messageNum - (BDR_PACKET_BACKUP - 1);
	}
	for (; n < newFrame.messageNum; n++)
	{
		r->frames[n & BDR_PACKET_MASK].valid = qfalse;
	}
	r->frames[newFrame.messageNum & BDR_PACKET_MASK] = newFrame;
	r->lastFrame = newFrame.messageNum;
	r->newFrame = newFrame.messageNum;
	return qtrue;
}

static qboolean BDR_ParseMessage(bdrReader_t* r, beMsg_t* msg)
{
	int cmd, seq;
	const char* s;

	BEMsg_Bitstream(msg);
	BEMsg_ReadLong(msg);   /* reliableAcknowledge */

	for (;;)
	{
		if (BEMsg_Overflowed(msg))
		{
			return qtrue;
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
				if (seq > r->cmdSequence)
				{
					r->cmdSequence = seq;
					if (r->keepCommands)
					{
						Q_strncpyz(r->commands[seq & BDR_CMD_MASK], s, MAX_STRING_CHARS);
					}
					else
					{
						BDR_IndexCommand(r, s);
					}
				}
				break;
			case BEMSG_SVC_GAMESTATE:
				if (!BDR_ParseGamestate(r, msg))
				{
					return qfalse;
				}
				break;
			case BEMSG_SVC_SNAPSHOT:
				if (!BDR_ParseSnapshot(r, msg))
				{
					return qfalse;
				}
				break;
			default:
				return qtrue;
		}
	}
}

/* one block of the file; qfalse at the end of the demo */
static qboolean BDR_ReadBlock(bdrReader_t* r)
{
	int     seq, len;
	beMsg_t msg;

	r->newFrame = -1;
	if (r->ended || !r->file || r->offset + 8 > r->fileSize)
	{
		r->ended = qtrue;
		return qfalse;
	}
	trap_FS_Read(&seq, 4, r->file);
	trap_FS_Read(&len, 4, r->file);
	r->offset += 8;

	if (seq == -1 || len == -1 || len <= 0 || len > BEMSG_MAXLEN || r->offset + len > r->fileSize)
	{
		r->ended = qtrue;
		return qfalse;
	}
	trap_FS_Read(bdr_msgData, len, r->file);
	r->offset += len;
	r->messageNum = seq;

	BEMsg_Init(&msg, bdr_msgData, len);
	if (!BDR_ParseMessage(r, &msg))
	{
		r->ended = qtrue;
		return qfalse;
	}
	return qtrue;
}

/* CL_GetSnapshot */
static qboolean BDR_GetSnapshot(const bdrReader_t* r, int number, snapshot_t* dest)
{
	const bdrFrame_t* frame = &r->frames[number & BDR_PACKET_MASK];
	int i, count;

	if (!frame->valid || frame->messageNum != number ||
	        r->parseEntitiesNum - frame->parseEntitiesNum >= BDR_MAX_PARSE_ENTITIES)
	{
		return qfalse;
	}
	dest->snapFlags = frame->snapFlags;
	dest->ping = 999;
	dest->serverTime = frame->serverTime;
	memcpy(dest->areamask, frame->areamask, sizeof(dest->areamask));
	dest->ps = frame->ps;
	count = frame->numEntities;
	if (count > MAX_ENTITIES_IN_SNAPSHOT)
	{
		count = MAX_ENTITIES_IN_SNAPSHOT;
	}
	dest->numEntities = count;
	for (i = 0; i < count; i++)
	{
		dest->entities[i] = r->parseEntities[(frame->parseEntitiesNum + i) & (BDR_MAX_PARSE_ENTITIES - 1)];
	}
	dest->numServerCommands = frame->cmdSequence;
	dest->serverCommandSequence = frame->cmdSequence;
	return qtrue;
}

/*
=============================================================================
keyframes
=============================================================================
*/

static qboolean BDR_PoolPut(const void* data, int size)
{
	if (bdr_poolUsed + size > BDR_POOL_BYTES)
	{
		return qfalse;
	}
	memcpy(bdr_pool + bdr_poolUsed, data, size);
	bdr_poolUsed += size;
	return qtrue;
}

/* The pool is full: every second keyframe goes, the rest come closer, the interval doubles */
static void BDR_ThinKeys(void)
{
	int i, kept = 0, used = 0;

	for (i = 0; i < bdr_numKeys; i += 2)
	{
		bdrKey_t key = bdr_keys[i];

		memmove(bdr_pool + used, bdr_pool + key.data, key.size);
		key.data = used;
		used += key.size;
		bdr_keys[kept++] = key;
	}
	bdr_numKeys = kept;
	bdr_poolUsed = used;
	bdr_keyInterval *= 2;
}

/* after a block with a new valid frame */
static qboolean BDR_PutKey(const bdrReader_t* r)
{
	const int   start = bdr_poolUsed;
	const int   csBytes = r->gs.dataCount;
	const int   scoresLen = strlen(r->lastScores) + 1;
	const bdrFrame_t* frames[BDR_KEY_FRAMES];
	int         numFrames = 0;
	int         n, i;
	bdrKey_t*   key;

	if (r->bigCs[0])
	{
		return qtrue;    /* in the middle of a big configstring: the next frame */
	}
	for (n = r->lastFrame; n > r->lastFrame - BDR_PACKET_BACKUP && numFrames < BDR_KEY_FRAMES; n--)
	{
		const bdrFrame_t* f = &r->frames[n & BDR_PACKET_MASK];
		if (f->valid && f->messageNum == n && r->parseEntitiesNum - f->parseEntitiesNum < BDR_MAX_PARSE_ENTITIES)
		{
			frames[numFrames++] = f;
		}
	}

	if (!BDR_PoolPut(&csBytes, sizeof(csBytes)) ||
	        !BDR_PoolPut(r->gs.stringOffsets, sizeof(r->gs.stringOffsets)) ||
	        !BDR_PoolPut(r->gs.stringData, csBytes) ||
	        !BDR_PoolPut(&scoresLen, sizeof(scoresLen)) ||
	        !BDR_PoolPut(r->lastScores, scoresLen) ||
	        !BDR_PoolPut(&numFrames, sizeof(numFrames)))
	{
		bdr_poolUsed = start;
		return qfalse;
	}
	for (i = 0; i < numFrames; i++)
	{
		const bdrFrame_t* f = frames[i];
		const int count = f->numEntities < MAX_ENTITIES_IN_SNAPSHOT ? f->numEntities : MAX_ENTITIES_IN_SNAPSHOT;
		int e;

		if (!BDR_PoolPut(f, sizeof(*f)))
		{
			bdr_poolUsed = start;
			return qfalse;
		}
		for (e = 0; e < count; e++)
		{
			if (!BDR_PoolPut(&r->parseEntities[(f->parseEntitiesNum + e) & (BDR_MAX_PARSE_ENTITIES - 1)], sizeof(entityState_t)))
			{
				bdr_poolUsed = start;
				return qfalse;
			}
		}
	}

	key = &bdr_keys[bdr_numKeys++];
	key->serverTime  = r->frames[r->lastFrame & BDR_PACKET_MASK].serverTime;
	key->messageNum  = r->messageNum;
	key->offset      = r->offset;
	key->cmdSequence = r->cmdSequence;
	key->data        = start;
	key->size        = bdr_poolUsed - start;
	return qtrue;
}

static void BDR_IndexKeyframe(void)
{
	const bdrFrame_t* frame;

	if (bdr_index.newFrame < 0)
	{
		return;
	}
	frame = &bdr_index.frames[bdr_index.newFrame & BDR_PACKET_MASK];
	if (frame->serverTime < bdr_nextKeyTime)
	{
		return;
	}
	if (bdr_numKeys >= BDR_MAX_KEYS)
	{
		BDR_ThinKeys();
	}
	if (!BDR_PutKey(&bdr_index))
	{
		BDR_ThinKeys();
		if (!BDR_PutKey(&bdr_index))
		{
			return;
		}
	}
	bdr_nextKeyTime = frame->serverTime + bdr_keyInterval;
}

/* The playback reader at a keyframe; the last "scores" before it goes to the caller */
static void BDR_LoadKey(bdrReader_t* r, const bdrKey_t* key, char* scores, int scoresSize)
{
	const byte* p = bdr_pool + key->data;
	int csBytes, scoresLen, numFrames, i;

	BDR_ResetFrames(r);
	BDR_GsClear(&r->gs);
	memcpy(&csBytes, p, sizeof(csBytes));
	p += sizeof(csBytes);
	memcpy(r->gs.stringOffsets, p, sizeof(r->gs.stringOffsets));
	p += sizeof(r->gs.stringOffsets);
	memcpy(r->gs.stringData, p, csBytes);
	r->gs.dataCount = csBytes;
	p += csBytes;
	memcpy(&scoresLen, p, sizeof(scoresLen));
	p += sizeof(scoresLen);
	Q_strncpyz(scores, (const char*)p, scoresSize);
	p += scoresLen;
	memcpy(&numFrames, p, sizeof(numFrames));
	p += sizeof(numFrames);

	/* the oldest first, so the newest is the last frame */
	{
		const byte* frameData[BDR_KEY_FRAMES];
		for (i = 0; i < numFrames; i++)
		{
			bdrFrame_t f;
			memcpy(&f, p, sizeof(f));
			frameData[i] = p;
			p += sizeof(f) + (f.numEntities < MAX_ENTITIES_IN_SNAPSHOT ? f.numEntities : MAX_ENTITIES_IN_SNAPSHOT) * sizeof(entityState_t);
		}
		for (i = numFrames - 1; i >= 0; i--)
		{
			bdrFrame_t* f;
			bdrFrame_t  tmp;
			int count;

			memcpy(&tmp, frameData[i], sizeof(tmp));
			count = tmp.numEntities < MAX_ENTITIES_IN_SNAPSHOT ? tmp.numEntities : MAX_ENTITIES_IN_SNAPSHOT;
			tmp.numEntities = count;
			tmp.parseEntitiesNum = r->parseEntitiesNum;
			memcpy(&r->parseEntities[r->parseEntitiesNum], frameData[i] + sizeof(tmp), count * sizeof(entityState_t));
			r->parseEntitiesNum += count;
			f = &r->frames[tmp.messageNum & BDR_PACKET_MASK];
			*f = tmp;
			if (tmp.messageNum > r->lastFrame)
			{
				r->lastFrame = tmp.messageNum;
			}
		}
	}

	r->offset = key->offset;
	r->messageNum = key->messageNum;
	r->cmdSequence = key->cmdSequence;
	r->bigCs[0] = 0;
	r->ended = qfalse;
	trap_FS_Seek(r->file, key->offset, FS_SEEK_SET);
}

static const bdrKey_t* BDR_FindKey(int serverTime)
{
	int lo = 0, hi = bdr_numKeys - 1, found = -1;

	while (lo <= hi)
	{
		const int mid = (lo + hi) / 2;
		if (bdr_keys[mid].serverTime <= serverTime)
		{
			found = mid;
			lo = mid + 1;
		}
		else
		{
			hi = mid - 1;
		}
	}
	return found >= 0 ? &bdr_keys[found] : NULL;
}

/*
=============================================================================
index API
=============================================================================
*/

static void CG_DemoRewind_Leave(qboolean jump);

void CG_DemoRewind_Begin(const char* path)
{
	/* the player starts again while a rewind plays: back to the engine first, the view is its */
	if (rw.active && cg.demoPlayback && cg.snap)
	{
		CG_DemoRewind_Leave(qtrue);
	}
	CG_DemoRewind_Stop();
	/* the pool is the killcam's ring in live play */
	if (!cg.demoPlayback || cg_killcamState != CG_KILLCAM_OFF)
	{
		return;
	}
	if (!path || !path[0] || !BDR_Open(&bdr_index, path, qfalse))
	{
		return;
	}
	Q_strncpyz(bdr_path, path, sizeof(bdr_path));
	bdr_numKeys = 0;
	bdr_poolUsed = 0;
	bdr_keyInterval = BDR_KEY_INTERVAL;
	bdr_nextKeyTime = 0;
	bdr_indexRunning = qtrue;
	bdr_indexDone = qfalse;
	bdr_indexedTime = 0;
	CG_DemoAim_Reset();
}

void CG_DemoRewind_IndexTick(void)
{
	const int start = trap_Milliseconds();
	int blocks = 0;

	if (!bdr_indexRunning)
	{
		return;
	}
	for (;;)
	{
		if (!BDR_ReadBlock(&bdr_index))
		{
			BDR_Close(&bdr_index);
			bdr_indexRunning = qfalse;
			bdr_indexDone = qtrue;
			return;
		}
		if (bdr_index.newFrame >= 0)
		{
			const bdrFrame_t* f = &bdr_index.frames[bdr_index.newFrame & BDR_PACKET_MASK];
			int e;

			bdr_indexedTime = f->serverTime;
			/* the players' aim for the smoothed view through their eyes */
			CG_DemoAim_BeginFrame(f->serverTime);
			for (e = 0; e < f->numEntities; e++)
			{
				CG_DemoAim_AddEntity(&bdr_index.parseEntities[(f->parseEntitiesNum + e) & (BDR_MAX_PARSE_ENTITIES - 1)]);
			}
		}
		BDR_IndexKeyframe();
		if ((++blocks & 7) == 0 && trap_Milliseconds() - start >= (bdr_hurry ? BDR_HURRY_BUDGET : BDR_INDEX_BUDGET))
		{
			return;
		}
	}
}

void CG_DemoRewind_Stop(void)
{
	BDR_Close(&bdr_index);
	BDR_Close(&bdr_play);
	bdr_indexRunning = qfalse;
	bdr_indexDone = qfalse;
	bdr_indexedTime = 0;
	bdr_hurry = qfalse;
	bdr_numKeys = 0;
	bdr_poolUsed = 0;
	bdr_path[0] = 0;
	CG_DemoAim_Reset();
	rw.active = qfalse;
	cg_demoRewindArgs = qfalse;
}

/* a keyframe at or before the time: the rewind can go there */
qboolean CG_DemoRewind_CanSeek(int serverTime)
{
	return bdr_path[0] && BDR_FindKey(serverTime) ? qtrue : qfalse;
}

/* the index is on its way: started, or waiting for the timeline scan */
qboolean CG_DemoRewind_Indexing(void)
{
	return bdr_path[0] && !bdr_indexDone ? qtrue : qfalse;
}

/* the index has read the demo up to this server time, 0 nothing yet */
int CG_DemoRewind_IndexedTime(void)
{
	return bdr_indexedTime;
}

/* 0..1 of the file the index has read */
float CG_DemoRewind_IndexProgress(void)
{
	if (bdr_indexDone)
	{
		return 1.0f;
	}
	if (!bdr_indexRunning || bdr_index.fileSize <= 0)
	{
		return 0.0f;
	}
	return (float)bdr_index.offset / (float)bdr_index.fileSize;
}

/* a seek waits for the index: more time a frame for it */
void CG_DemoRewind_Hurry(qboolean on)
{
	bdr_hurry = on;
}

qboolean CG_DemoRewind_Active(void)
{
	return rw.active;
}

int CG_DemoRewind_EngineTime(void)
{
	return rw.engineTime;
}

void CG_DemoRewind_SetSpeed(float speed)
{
	rw.speed = speed;
}

/*
=============================================================================
cgame side
=============================================================================
*/

/* What is run while the rewind decodes up to its target: what the view needs later, nothing it says */
static qboolean CG_DemoRewind_SilentAllowed(const char* cmd)
{
	static const char* const allowed[] =
	{
		"cs", "scores", "tinfo", "map_restart", "remapShader", "dstatus", "votelimits", "votemodes", "lgkbclear"
	};
	int i;

	for (i = 0; i < (int)(sizeof(allowed) / sizeof(allowed[0])); i++)
	{
		if (!Q_stricmp(cmd, allowed[i]))
		{
			return qtrue;
		}
	}
	return qfalse;
}

static void CG_DemoRewind_RunLine(const char* text, qboolean silent)
{
	BDR_Tokenize(text);
	if (!bdr_argc || (silent && !CG_DemoRewind_SilentAllowed(bdr_argv[0])))
	{
		return;
	}
	cg_demoRewindArgs = qtrue;
	CG_ServerCommand();
	cg_demoRewindArgs = qfalse;
}

/* CL_GetServerCommand on the playback reader: bcs is put together and cs goes into its gamestate */
static void CG_DemoRewind_RunCommand(int sequence, qboolean silent)
{
	bdrReader_t* r = &bdr_play;
	const char*  s;
	const char*  cmd;
	char         value[BIG_INFO_STRING];

	if (sequence > r->cmdSequence || r->cmdSequence - sequence >= BDR_CMD_BACKUP)
	{
		return;
	}
	s = r->commands[sequence & BDR_CMD_MASK];

	BDR_Tokenize(s);
	cmd = BDR_Argv(0);
	if (!strcmp(cmd, "disconnect"))
	{
		return;
	}
	if (!strcmp(cmd, "bcs0"))
	{
		Com_sprintf(r->bigCs, sizeof(r->bigCs), "cs %s \"%s", BDR_Argv(1), BDR_Argv(2));
		return;
	}
	if (!strcmp(cmd, "bcs1"))
	{
		Q_strcat(r->bigCs, sizeof(r->bigCs), BDR_Argv(2));
		return;
	}
	if (!strcmp(cmd, "bcs2"))
	{
		Q_strcat(r->bigCs, sizeof(r->bigCs), BDR_Argv(2));
		Q_strcat(r->bigCs, sizeof(r->bigCs), "\"");
		Q_strncpyz(value, r->bigCs, sizeof(value));
		r->bigCs[0] = 0;
		s = value;
		BDR_Tokenize(s);
		cmd = BDR_Argv(0);
	}
	if (!strcmp(cmd, "cs"))
	{
		char cs[BIG_INFO_STRING];
		BDR_ArgsFrom(2, cs, sizeof(cs));
		BDR_GsSet(&r->gs, atoi(BDR_Argv(1)), cs);
	}
	CG_DemoRewind_RunLine(s, silent);
}

/* CG_ExecuteNewServerCommands while the rewind plays */
void CG_DemoRewind_ExecuteCommands(int latestSequence)
{
	while (cgs.serverCommandSequence < latestSequence)
	{
		CG_DemoRewind_RunCommand(++cgs.serverCommandSequence, qfalse);
	}
}

/*
A "cs" came (CG_ConfigStringModified). While the rewind plays, the gamestate is its reader's. In a demo
otherwise only this string is taken from the engine: its gamestate misses the configstrings of the
commands a fast seek went past (in a demo the engine drops them without a word), and the rest of its
gamestate would take cgame back to those. Live, the engine's gamestate is whole and taken as it is.
*/
void CG_DemoRewind_ConfigStringModified(int num)
{
	static gameState_t engineGs;

	if (rw.active || rw.syncing)
	{
		cgs.gameState = bdr_play.gs;
		return;
	}
	if (!cg.demoPlayback || num < 0 || num >= MAX_CONFIGSTRINGS)
	{
		trap_GetGameState(&cgs.gameState);
		return;
	}
	trap_GetGameState(&engineGs);
	BDR_GsSet(&cgs.gameState, num, engineGs.stringData + engineGs.stringOffsets[num]);
}

/* CG_ReadNextSnapshot while the rewind plays: never past what the engine has, it takes over there */
qboolean CG_DemoRewind_ReadSnapshot(snapshot_t* dest)
{
	bdrReader_t* r = &bdr_play;

	while (r->messageNum < rw.engineLatest)
	{
		if (!BDR_ReadBlock(r))
		{
			return qfalse;
		}
		if (r->newFrame >= 0 && BDR_GetSnapshot(r, r->newFrame, dest))
		{
			cgs.processedSnapshotNum = r->newFrame;
			cg.latestSnapshotNum = r->newFrame;
			return qtrue;
		}
	}
	return qfalse;
}

/* What remembers a later time goes: the view starts clean at the new one */
static void CG_DemoRewind_ClearTimes(void)
{
	CG_InitMarkPolys();
	CG_HitSoundResetDelayed();
	cg.zoomed = qfalse;
	cg.zoomTime = 0;
	cg.rewardStack = 0;
	cg.rewardTime = 0;
	cg.centerPrintTime = 0;
	cg.soundBufferOut = cg.soundBufferIn;
	cgs.osp.lastHitTime = 0;
	cgs.osp.lastHitDamage = 0;
	cg.fragWeaponEffectTime = 0;

	/* the HUD's lists (obituaries, chat, team tasks, item pickups, frag messages) */
	CG_SHUDTimeWentBack();
	CG_BEChat_TimeWentBack();
	CG_VisualSounds_Clear();
	CG_AnnouncerClear();
	/* the old team chat lines are all from later or as good as gone */
	cgs.teamLastChatPos = cgs.teamChatPos;

	/* "until then" times: they would hold for as long as the jump back */
	cg.headStartTime = 0;
	cg.headEndTime = 0;
	cg.weaponSelectTime = 0;
	cg.scoreFadeTime = 0;
	cg.scoresRequestTime = 0;
	cg.statsRequestTime = 0;
	cg.soundTime = 0;
	cg.nextOrbitTime = 0;
	cgs.osp.pingPrintTime = 0;
	if (cgs.osp.nextCvarsUpdateTime > cg.time)
	{
		cgs.osp.nextCvarsUpdateTime = cg.time;
	}
}

/* The configstrings that differ are handled as if they had come one by one */
static void CG_DemoRewind_SwitchGameState(const gameState_t* gs)
{
	static gameState_t old;

	old = cgs.gameState;
	CG_ApplyGameState(&old, gs);
}

static void CG_DemoRewind_Resync(snapshot_t* snap, int number)
{
	cg.time = snap->serverTime;
	CG_ResyncSnapshot(snap);
	cgs.processedSnapshotNum = number;
	cg.latestSnapshotNum = number;
	CG_DemoRewind_ClearTimes();
}

/*
The state the server commands up to this one leave, rebuilt from the keyframe before this time: the
configstrings and scores from there, the commands after it run again silently. The engine drops the
commands a fast seek goes past without a word (in a demo), the keyframe's own state misses the ones after
it. bdr_play is free (the rewind is not playing).
*/
static qboolean CG_DemoRewind_SyncCommands(int serverTime, int sequence)
{
	static char scores[MAX_STRING_CHARS];
	bdrReader_t* r = &bdr_play;
	const bdrKey_t* key = BDR_FindKey(serverTime);

	if (!key || key->cmdSequence > sequence || (!bdr_indexDone && serverTime - key->serverTime > BDR_MAX_DECODE_MS))
	{
		return qfalse;
	}
	if (!BDR_Open(r, bdr_path, qtrue))
	{
		return qfalse;
	}
	BDR_LoadKey(r, key, scores, sizeof(scores));
	rw.syncing = qtrue;
	CG_DemoRewind_SwitchGameState(&r->gs);
	cgs.serverCommandSequence = key->cmdSequence;
	if (scores[0])
	{
		CG_DemoRewind_RunLine(scores, qtrue);
	}
	while (cgs.serverCommandSequence < sequence)
	{
		while (cgs.serverCommandSequence < sequence && cgs.serverCommandSequence < r->cmdSequence)
		{
			CG_DemoRewind_RunCommand(++cgs.serverCommandSequence, qtrue);
		}
		if (cgs.serverCommandSequence >= sequence || !BDR_ReadBlock(r))
		{
			break;
		}
	}
	rw.syncing = qfalse;
	BDR_Close(r);
	cgs.serverCommandSequence = sequence;
	return qtrue;
}

/* A forward seek of the engine is there: what it went past is put right */
void CG_DemoRewind_SyncAfterSeek(void)
{
	if (rw.active || !cg.snap || !cg.demoPlayback)
	{
		return;
	}
	CG_DemoRewind_SyncCommands(cg.snap->serverTime, cgs.serverCommandSequence);
}

/* Back to the engine where it stands: at its time, from its own snapshots */
static void CG_DemoRewind_Leave(qboolean jump)
{
	snapshot_t* snap = &cg.activeSnapshots[0];
	int latestTime, n, latestSeq, from;

	rw.active = qfalse;
	BDR_Close(&bdr_play);

	trap_GetCurrentSnapshotNumber(&rw.engineLatest, &latestTime);

	if (!jump)
	{
		/* cgame has played up to here: the engine goes on with the next snapshots and commands. The
		   gamestate stays the reader's: the engine's misses what a fast seek went past. */
		if (cg.latestSnapshotNum > rw.engineLatest)
		{
			cg.latestSnapshotNum = rw.engineLatest;
		}
		return;
	}

	/* the newest engine snapshot that is not past its time */
	for (n = rw.engineLatest; n > rw.engineLatest - BDR_PACKET_BACKUP; n--)
	{
		if (trap_GetSnapshot(n, snap) && snap->serverTime <= rw.engineTime)
		{
			break;
		}
	}
	if (n <= rw.engineLatest - BDR_PACKET_BACKUP)
	{
		n = rw.engineLatest;
		if (!trap_GetSnapshot(n, snap))
		{
			return;
		}
	}

	/* what was said between the rewind's place and the engine's: kept quiet, the state is kept */
	latestSeq = snap->serverCommandSequence;
	if (!CG_DemoRewind_SyncCommands(snap->serverTime, latestSeq))
	{
		/* no keyframe for it: the engine's own last commands */
		from = cgs.serverCommandSequence;
		if (from < latestSeq - (BDR_CMD_BACKUP - 4))
		{
			from = latestSeq - (BDR_CMD_BACKUP - 4);
		}
		while (from < latestSeq)
		{
			from++;
			if (trap_GetServerCommand(from))
			{
				char cmd[64];
				trap_Argv(0, cmd, sizeof(cmd));
				if (CG_DemoRewind_SilentAllowed(cmd))
				{
					CG_ServerCommand();
				}
			}
		}
	}
	cgs.serverCommandSequence = latestSeq;
	CG_DemoRewind_Resync(snap, n);
	cg.time = rw.engineTime;
}

/*
Go to this time of the demo from cgame's own reading. qfalse: not possible (no index for it), the caller
restarts the demo. A target at or past the engine's time is the engine's again.
*/
qboolean CG_DemoRewind_SeekTo(int target)
{
	static snapshot_t snap;
	static char scores[MAX_STRING_CHARS];
	const bdrKey_t* key;
	bdrReader_t* r = &bdr_play;
	int latestTime, number = -1;

	if (rw.active && target >= rw.engineTime)
	{
		CG_DemoRewind_Leave(qtrue);
		return qtrue;
	}

	key = BDR_FindKey(target);
	/* the index has not got there yet: decoding that far would stall the frame, the restart does it */
	if (!key || (!bdr_indexDone && target - key->serverTime > BDR_MAX_DECODE_MS))
	{
		return qfalse;
	}

	if (!rw.active)
	{
		if (!BDR_Open(r, bdr_path, qtrue))
		{
			return qfalse;
		}
		rw.engineTime = cg.time;
		trap_GetCurrentSnapshotNumber(&rw.engineLatest, &latestTime);
	}

	BDR_LoadKey(r, key, scores, sizeof(scores));
	rw.active = qtrue;

	/* the keyframe's state, then everything up to the target, silently */
	CG_DemoRewind_SwitchGameState(&r->gs);
	cgs.serverCommandSequence = key->cmdSequence;
	if (scores[0])
	{
		CG_DemoRewind_RunLine(scores, qtrue);
	}
	number = r->lastFrame;
	while (r->messageNum < rw.engineLatest)
	{
		if (number >= 0 && r->frames[number & BDR_PACKET_MASK].serverTime >= target)
		{
			break;
		}
		if (!BDR_ReadBlock(r))
		{
			break;
		}
		while (cgs.serverCommandSequence < r->cmdSequence)
		{
			CG_DemoRewind_RunCommand(++cgs.serverCommandSequence, qtrue);
		}
		if (r->newFrame >= 0)
		{
			number = r->newFrame;
		}
	}

	if (number < 0 || !BDR_GetSnapshot(r, number, &snap))
	{
		CG_DemoRewind_Leave(qtrue);
		return qtrue;
	}
	cg.activeSnapshots[0] = snap;
	CG_DemoRewind_Resync(&cg.activeSnapshots[0], number);
	rw.clock = cg.time;
	rw.clockFrac = 0.0f;
	rw.lastReal = trap_Milliseconds();
	return qtrue;
}

/* Once a frame before the snapshots: the time cgame shows. The engine stands still meanwhile. */
int CG_DemoRewind_Frame(int serverTime)
{
	const int now = trap_Milliseconds();
	int latestTime, dt;

	if (!rw.active)
	{
		return serverTime;
	}
	if (!cg.demoPlayback)
	{
		CG_DemoRewind_Stop();
		return serverTime;
	}
	rw.engineTime = serverTime;
	trap_GetCurrentSnapshotNumber(&rw.engineLatest, &latestTime);

	dt = now - rw.lastReal;
	rw.lastReal = now;
	if (dt < 0 || dt > 200)
	{
		dt = 0;
	}
	rw.clockFrac += dt * rw.speed;
	if (rw.clockFrac >= 1.0f)
	{
		const int whole = (int)rw.clockFrac;
		rw.clock += whole;
		rw.clockFrac -= whole;
	}
	if (rw.clock >= rw.engineTime)
	{
		CG_DemoRewind_Leave(qfalse);
		return serverTime;
	}
	return rw.clock;
}
