/*
===========================================================================
cg_be_demoaim.c - the players' aim through the whole demo, for a smooth view through their eyes

The demo panel shows a player's eyes from his entity: his angles come once a snapshot, and the straight
line between them turns in pieces. The killcam smooths the killer's aim from the snapshots around the
moment (CG_EyesSmooth); here the same is done in a demo. The engine gives only the next snapshot, but the
rewind index (cg_be_demorewind.c) reads the whole file in the background, far ahead of the playback: each
of its snapshots puts the players' pitch and yaw here, by server time. So the snapshots after the moment
are known too, and the smoothed view has no lag.

Everything is static. When it is full, the rest of the demo keeps the plain angles.
===========================================================================
*/

#include "cg_local.h"

#define DA_MAX_FRAMES   65536     /* snapshots: 27 minutes at 40 a second */
#define DA_MAX_ENTRIES  524288    /* player angles in them, ~3 MB */
#define DA_KEYS         10        /* as the killcam: 4 back, the moment, 5 ahead */
#define DA_JUMP_DEG     90.0f     /* a bigger turn between two snapshots is a jump (respawn, teleport) */

#define DA_DEAD         1
#define DA_TELEPORT     2         /* EF_TELEPORT_BIT as it was: it flips on a respawn and a teleport */

typedef struct
{
	int serverTime;
	int first;                    /* its entries: first .. next frame's first */
} daFrame_t;

typedef struct
{
	byte  client;
	byte  flags;
	short pitch;                  /* ANGLE2SHORT */
	short yaw;
} daEntry_t;

static daFrame_t da_frames[DA_MAX_FRAMES];
static daEntry_t da_entries[DA_MAX_ENTRIES];
static int       da_numFrames;
static int       da_numEntries;
static qboolean  da_full;
static qboolean  da_frameOpen;    /* the last BeginFrame took its frame: its players go in */
static int       da_gapSum;       /* the snapshot intervals of the demo, pauses left out: the window */
static int       da_gapCount;

/* the keys gathered for one client at one snapshot */
static int   da_keysClient = -1;
static int   da_keysFrame = -1;
static int   da_keyTime[DA_KEYS];
static float da_keyAngle[DA_KEYS][2];
static int   da_keyCount;
static int   da_keysLast;         /* the last frame in the keys */
static int   da_keysRead;         /* da_numFrames when they were gathered */

void CG_DemoAim_Reset(void)
{
	da_numFrames  = 0;
	da_numEntries = 0;
	da_full       = qfalse;
	da_frameOpen  = qfalse;
	da_gapSum     = 0;
	da_gapCount   = 0;
	da_keysClient = -1;
	da_keysFrame  = -1;
	da_keyCount   = 0;
}

void CG_DemoAim_BeginFrame(int serverTime)
{
	da_frameOpen = qfalse;
	if (da_full)
	{
		return;
	}
	/* the snapshots come in time order; one that is not later is left out, its players with it */
	if (da_numFrames && serverTime <= da_frames[da_numFrames - 1].serverTime)
	{
		return;
	}
	if (da_numFrames >= DA_MAX_FRAMES)
	{
		da_full = qtrue;
		return;
	}
	if (da_numFrames && serverTime - da_frames[da_numFrames - 1].serverTime <= 200)
	{
		da_gapSum += serverTime - da_frames[da_numFrames - 1].serverTime;
		da_gapCount++;
	}
	da_frames[da_numFrames].serverTime = serverTime;
	da_frames[da_numFrames].first      = da_numEntries;
	da_numFrames++;
	da_frameOpen = qtrue;
}

void CG_DemoAim_AddEntity(const entityState_t* es)
{
	daEntry_t* e;

	if (da_full || !da_frameOpen || es->number >= MAX_CLIENTS || es->eType != ET_PLAYER || (es->eFlags & EF_NODRAW))
	{
		return;
	}
	if (da_numEntries >= DA_MAX_ENTRIES)
	{
		da_full = qtrue;
		return;
	}
	e = &da_entries[da_numEntries++];
	e->client = (byte)es->number;
	e->flags  = (byte)(((es->eFlags & EF_DEAD) ? DA_DEAD : 0) | ((es->eFlags & EF_TELEPORT_BIT) ? DA_TELEPORT : 0));
	e->pitch  = (short)ANGLE2SHORT(es->apos.trBase[PITCH]);
	e->yaw    = (short)ANGLE2SHORT(es->apos.trBase[YAW]);
}

/* the client's entry in a frame, NULL when he is not in it */
static const daEntry_t* DA_Entry(int frame, int client)
{
	const int last = frame + 1 < da_numFrames ? da_frames[frame + 1].first : da_numEntries;
	int i;

	for (i = da_frames[frame].first; i < last; i++)
	{
		if (da_entries[i].client == client)
		{
			return &da_entries[i];
		}
	}
	return NULL;
}

/* the last frame at or before t, -1 none */
static int DA_FrameAt(float t)
{
	int lo = 0, hi = da_numFrames - 1, found = -1;

	while (lo <= hi)
	{
		const int mid = (lo + hi) >> 1;

		if (da_frames[mid].serverTime <= t)
		{
			found = mid;
			lo = mid + 1;
		}
		else
		{
			hi = mid - 1;
		}
	}
	return found;
}

/* b follows a: alive, the same life, no jump */
static qboolean DA_Follows(const daEntry_t* a, const daEntry_t* b)
{
	if (!b || (b->flags & DA_DEAD) || (b->flags & DA_TELEPORT) != (a->flags & DA_TELEPORT))
	{
		return qfalse;
	}
	return fabs(AngleSubtract(SHORT2ANGLE(b->pitch), SHORT2ANGLE(a->pitch))) < DA_JUMP_DEG &&
	       fabs(AngleSubtract(SHORT2ANGLE(b->yaw), SHORT2ANGLE(a->yaw))) < DA_JUMP_DEG ? qtrue : qfalse;
}

/* the keys around the frame, unwrapped: each angle is the one before plus the short way to it */
static void DA_GatherKeys(int client, int here)
{
	const daEntry_t* at = DA_Entry(here, client);
	const daEntry_t* prev;
	const daEntry_t* next;
	int first, last, i;
	float p0 = 0.0f, y0 = 0.0f;

	da_keysClient = client;
	da_keysFrame  = here;
	da_keyCount   = 0;
	da_keysLast   = here;
	da_keysRead   = da_numFrames;
	if (!at || (at->flags & DA_DEAD))
	{
		return;
	}

	first = here;
	prev  = at;
	while (first - 1 >= 0 && here - (first - 1) < DA_KEYS / 2 && DA_Follows(prev, next = DA_Entry(first - 1, client)))
	{
		prev = next;
		first--;
	}
	last = here;
	prev = at;
	while (last + 1 < da_numFrames && last + 1 - first < DA_KEYS && DA_Follows(prev, next = DA_Entry(last + 1, client)))
	{
		prev = next;
		last++;
	}
	da_keysLast = last;

	for (i = first; i <= last; i++)
	{
		const daEntry_t* e = DA_Entry(i, client);
		const float p = SHORT2ANGLE(e->pitch);
		const float y = SHORT2ANGLE(e->yaw);

		da_keyTime[da_keyCount] = da_frames[i].serverTime;
		if (da_keyCount)
		{
			da_keyAngle[da_keyCount][0] = da_keyAngle[da_keyCount - 1][0] + AngleSubtract(p, p0);
			da_keyAngle[da_keyCount][1] = da_keyAngle[da_keyCount - 1][1] + AngleSubtract(y, y0);
		}
		else
		{
			da_keyAngle[0][0] = p;
			da_keyAngle[0][1] = y;
		}
		p0 = p;
		y0 = y;
		da_keyCount++;
	}
}

/* The client's aim at demo time t (cg.time), smoothed over t - w .. t + w. False when the index has not
   read so far, or he is not there or dead: the caller keeps his plain angles. Only pitch and yaw are written.
   The window is the demo's usual snapshot interval, the same in every frame: from the two snapshots around
   the moment it went from 25 to 50 ms and back where the server skipped one, and the view jumped with it. */
qboolean CG_DemoAim_Angles(int client, float t, vec3_t out)
{
	int here;
	float w;

	if (client < 0 || client >= MAX_CLIENTS || da_numFrames < 2)
	{
		return qfalse;
	}
	here = DA_FrameAt(t);
	if (here < 0)
	{
		return qfalse;
	}
	/* gathered again for a new snapshot, or when the keys stopped at the end of what was read then */
	if (client != da_keysClient || here != da_keysFrame || (da_keysLast == da_keysRead - 1 && da_numFrames > da_keysRead))
	{
		DA_GatherKeys(client, here);
	}
	/* nothing read after the moment yet: the plain angles, not a window cut to nothing */
	if (da_keyCount < 2 || da_keyTime[da_keyCount - 1] <= t)
	{
		return qfalse;
	}
	w = da_gapCount ? (float)da_gapSum / (float)da_gapCount : 25.0f;
	return CG_EyesSmooth(da_keyTime, da_keyAngle, da_keyCount, t, w, out);
}
