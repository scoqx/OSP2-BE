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
// cg_snapshot.c -- things that happen on snapshot transition,
// not necessarily every single rendered frame

#include "cg_local.h"



/*
==================
CG_ResetEntity
==================
*/
static void CG_ResetEntity(centity_t* cent)
{
	// Temp-entity slots (ET_EVENTS+) can be reused within EVENT_VALID_MSEC
	// (e.g. LG damage plums then rail). Always allow the new event to fire.
	// For normal entities, only reset after the event window.
	if (cent->currentState.eType >= ET_EVENTS ||
	        cent->snapShotTime < cg.time - EVENT_VALID_MSEC)
	{
		cent->previousEvent = 0;
	}

	cent->trailTime = cg.snap->serverTime;

	VectorCopy(cent->currentState.origin, cent->lerpOrigin);
	VectorCopy(cent->currentState.angles, cent->lerpAngles);
	if (cent->currentState.eType == ET_PLAYER)
	{
		CG_ResetPlayerEntity(cent);
	}
}

/*
===============
CG_TransitionEntity

cent->nextState is moved to cent->currentState and events are fired
===============
*/
void CG_TransitionEntity(centity_t* cent)
{
#ifdef CG_DEBUG_SERVER
	if (!cent->interpolate &&
	        cg_debugServer.integer == 5 &&
	        cent->nextState.eType == ET_MISSILE &&
	        cent->nextState.otherEntityNum == cg.predictedPlayerState.clientNum)
	{
		CG_DebugServerOnMissileAppear(&cent->nextState);
	}
#endif

	cent->currentState = cent->nextState;
	cent->currentValid = qtrue;

	// reset if the entity wasn't in the last frame or was teleported
	if (!cent->interpolate)
	{
		CG_ResetEntity(cent);
	}

	// clear the next state.  if will be set by the next CG_SetNextSnap
	cent->interpolate = qfalse;

	// check for events
	CG_CheckEvents(cent);
}


/*
==================
CG_SetInitialSnapshot

This will only happen on the very first snapshot, or
on tourney restarts.  All other times will use
CG_TransitionSnapshot instead.

FIXME: Also called by map_restart?
==================
*/
void CG_SetInitialSnapshot(snapshot_t* snap)
{
	int             i;
	centity_t*       cent;
	entityState_t*   state;
	const char* version;

	cg.snap = snap;

	BG_PlayerStateToEntityState(&snap->ps, &cg_entities[ snap->ps.clientNum ].currentState, qfalse);

	// sort out solid entities
	CG_BuildSolidList();

	CG_ExecuteNewServerCommands(snap->serverCommandSequence);

	// set our local weapon selection pointer to
	// what the server has indicated the current weapon is
	CG_Respawn();

	for (i = 0 ; i < cg.snap->numEntities ; i++)
	{
		state = &cg.snap->entities[ i ];
		cent = &cg_entities[ state->number ];

		memcpy(&cent->currentState, state, sizeof(entityState_t));
		//cent->currentState = *state;
		cent->interpolate = qfalse;
		cent->currentValid = qtrue;

		CG_ResetEntity(cent);

		// check for events
		CG_CheckEvents(cent);
	}

	version = Info_ValueForKey(CG_ConfigString(0), "gameversion");
	if (version)
	{
		if ((Q_stricmp(version, "OSP v1") >= 0) && (strstr(version, "OSP Tourney") == 0))
		{
			cgs.osp.isOSPv1 = qtrue;
			CG_OSPUpdateUserInfo(qtrue);
		}
	}
	if (cgs.beSupportedServer)
	{
		CG_BEUpdateUserInfo();
	}
	if (cgs.osp.numberOfStringsMotd && (!cg.demoPlayback || !cg_NoMOTDDisplayDuringDemo.integer))
	{
		CG_OSPMoTD_f();
	}

	CG_UpdateHealthLowFlag();
}


/*
==================
CG_ResyncSnapshot

Time jumps to this snapshot, for the killcam: everything that remembers the old
time starts anew. The events of the snapshot have passed and do not fire.
cg.time must already be set.
==================
*/
void CG_ResyncSnapshot(snapshot_t* snap)
{
	int i;

	memset(cg_entities, 0, sizeof(cg_entities));
	memset(&cg.predictedPlayerEntity, 0, sizeof(cg.predictedPlayerEntity));

	CG_InitLocalEntities();
	CG_ClearParticles();
	CG_LGTrailReset();

	cg.snap = snap;
	cg.nextSnap = NULL;
	cg.validPPS = qfalse;
	cg.thisFrameTeleport = qtrue;
	cg.nextFrameTeleport = qfalse;
	cg.oldTime = cg.time;
	cg.landTime = 0;
	cg.stepTime = 0;
	cg.duckTime = 0;
	cg.damageTime = 0;
	cg.predictedErrorTime = 0;
	cg.crosshairClientTime = 0;
	cg.itemPickupTime = 0;
	cg.itemPickupBlendTime = 0;
	cg.powerupTime = 0;
	cg.teamMarkers.pickupItemTime = 0;

	BG_PlayerStateToEntityState(&snap->ps, &cg_entities[ snap->ps.clientNum ].currentState, qfalse);
	CG_BuildSolidList();

	for (i = 0 ; i < snap->numEntities ; i++)
	{
		const entityState_t* state = &snap->entities[ i ];
		centity_t*           cent = &cg_entities[ state->number ];

		cent->currentState = *state;
		cent->currentValid = qtrue;
		cent->snapShotTime = snap->serverTime;

		CG_ResetEntity(cent);

		cent->previousEvent = (state->eType > ET_EVENTS) ? 1 : state->event;
	}
}


/*
===================
CG_TransitionSnapshot

The transition point from snap to nextSnap has passed
===================
*/
static void CG_TransitionSnapshot(void)
{
	centity_t*           cent;
	snapshot_t*          oldFrame;
	int                 i;

	if (!cg.snap)
	{
		CG_Error("CG_TransitionSnapshot: NULL cg.snap");
	}
	if (!cg.nextSnap)
	{
		CG_Error("CG_TransitionSnapshot: NULL cg.nextSnap");
	}

	// execute any server string commands before transitioning entities
	CG_ExecuteNewServerCommands(cg.nextSnap->serverCommandSequence);

	// clear the currentValid flag for all entities in the existing snapshot
	for (i = 0 ; i < cg.snap->numEntities ; ++i)
	{
		cent = &cg_entities[ cg.snap->entities[ i ].number ];
		cent->currentValid = qfalse;
	}

	// keep the speed of the bodies of this snapshot for a gibbing that comes with the next one
	CG_GibsBodiesLeaving(cg.snap);

	// move nextSnap to snap and do the transitions
	oldFrame = cg.snap;
	cg.snap = cg.nextSnap;

	CG_UpdateHealthLowFlag();

	BG_PlayerStateToEntityState(&cg.snap->ps, &cg_entities[ cg.snap->ps.clientNum ].currentState, qfalse);
	cg_entities[ cg.snap->ps.clientNum ].interpolate = qfalse;

	for (i = 0 ; i < cg.snap->numEntities ; ++i)
	{
		cent = &cg_entities[ cg.snap->entities[ i ].number ];
		CG_TransitionEntity(cent);

		// remember time of snapshot this entity was last updated in
		cent->snapShotTime = cg.snap->serverTime;
	}

	cg.nextSnap = NULL;

	// check for playerstate transition events
	{
		playerState_t*   ops, * ps;

		ops = &oldFrame->ps;
		ps = &cg.snap->ps;
		// teleporting checks are irrespective of prediction
		if ((ps->eFlags ^ ops->eFlags) & EF_TELEPORT_BIT)
		{
			cg.thisFrameTeleport = qtrue;   // will be cleared by prediction code
		}

		// if we are not doing client side movement prediction for any
		// reason, then the client events and view changes will be issued now
		if (cg_killcamState != CG_KILLCAM_REPLAY && (cg.demoPlayback || (cg.snap->ps.pm_flags & PMF_FOLLOW)
		        || cg_nopredict.integer || cg_synchronousClients.integer))
		{
			CG_TransitionPlayerState(ps, ops);
		}
		else if (cg_killcamState == CG_KILLCAM_REPLAY)
		{
			/* the killer's hits on us, as he had them: hit sound, crosshair, damage plum */
			CG_KillcamHitsOnUs(ps, ops);
		}
	}

}


/*
===================
CG_SetNextSnap

A new snapshot has just been read in from the client system.
===================
*/
static void CG_SetNextSnap(snapshot_t* snap)
{
	int                 num;
	entityState_t*       es;
	centity_t*           cent;

	cg.nextSnap = snap;

	BG_PlayerStateToEntityState(&snap->ps, &cg_entities[ snap->ps.clientNum ].nextState, qfalse);
	cg_entities[ cg.snap->ps.clientNum ].interpolate = qtrue;

	// check for extrapolation errors
	for (num = 0 ; num < snap->numEntities ; num++)
	{
		es = &snap->entities[num];
		cent = &cg_entities[ es->number ];

		memcpy(&cent->nextState, es, sizeof(entityState_t));
		//cent->nextState = *es;

		// if this frame is a teleport, or the entity wasn't in the
		// previous frame, don't interpolate
		if (!cent->currentValid || ((cent->currentState.eFlags ^ es->eFlags) & EF_TELEPORT_BIT))
		{
			cent->interpolate = qfalse;
		}
		else
		{
			cent->interpolate = qtrue;
		}
	}

	// if the next frame is a teleport for the playerstate, we
	// can't interpolate during demos
	if ((snap->ps.eFlags ^ cg.snap->ps.eFlags) & EF_TELEPORT_BIT)
	{
		cg.nextFrameTeleport = qtrue;
	}
	else
	{
		cg.nextFrameTeleport = qfalse;
	}

	// if changing follow mode, don't interpolate
	if (cg.snap && cg.nextSnap->ps.clientNum != cg.snap->ps.clientNum)
	{
		cg.nextFrameTeleport = qtrue;
	}

	// if changing server restarts, don't interpolate
	if (cg.snap && (cg.nextSnap->snapFlags ^ cg.snap->snapFlags) & SNAPFLAG_SERVERCOUNT)
	{
		cg.nextFrameTeleport = qtrue;
	}

	// sort out solid entities
	CG_BuildSolidList();
}


/*
========================
CG_AddSampleToSortedSnapshotRingBuffer

Implements adding value to a sorted ring buffer. The purpose is to optimize perfomance,
as sorting lagometer.snapshotSamples every frame is quite expensive and may be slow
on machines of early 2000's.
========================
*/
static void CG_AddSampleToSortedSnapshotRingBuffer(int oldValue, int newValue) {
	int oldValueIndex;
	int i;

	if (lagometer.snapshotCount == 0) {
		Com_Memset(&lagometer.sortedSnapshotSamples, 0, sizeof(lagometer.sortedSnapshotSamples));

		if (newValue > 0) {
			lagometer.sortedSnapshotSamples[LAG_SAMPLES - 1] = newValue;
		} else {
			lagometer.sortedSnapshotSamples[0] = newValue;
		}

		return;
	}

	if (newValue == oldValue) return;

	for (oldValueIndex = 0; oldValueIndex < LAG_SAMPLES; ++oldValueIndex) {
		if (lagometer.sortedSnapshotSamples[oldValueIndex] == oldValue) break;
	}

	if (oldValue < newValue) {
		for (i = oldValueIndex; i + 1 < LAG_SAMPLES; ++i) {
			if (lagometer.sortedSnapshotSamples[i + 1] >= newValue) break;

			lagometer.sortedSnapshotSamples[i] = lagometer.sortedSnapshotSamples[i + 1];
		}

		if (lagometer.sortedSnapshotSamples[LAG_SAMPLES - 1] < newValue) i = LAG_SAMPLES - 1;
	} else {
		for (i = oldValueIndex; i > 0; --i) {
			if (lagometer.sortedSnapshotSamples[i - 1] <= newValue) break;

			lagometer.sortedSnapshotSamples[i] = lagometer.sortedSnapshotSamples[i - 1];
		}

		if (lagometer.sortedSnapshotSamples[0] > newValue) i = 0;
	}

	lagometer.sortedSnapshotSamples[i] = newValue;
}

/*
========================
CG_ReadNextSnapshot

This is the only place new snapshots are requested
This may increment cgs.processedSnapshotNum multiple
times if the client system fails to return a
valid snapshot.
========================
*/
qboolean CG_ReadEngineSnapshot(snapshot_t* dest)
{
	qboolean    r;

	if (cg.latestSnapshotNum > cgs.processedSnapshotNum + 1000)
	{
		CG_Printf("WARNING: CG_ReadNextSnapshot: way out of range, %i > %i",
		          cg.latestSnapshotNum, cgs.processedSnapshotNum);
	}

	while (cgs.processedSnapshotNum < cg.latestSnapshotNum)
	{
		cgs.processedSnapshotNum++;
		r = trap_GetSnapshot(cgs.processedSnapshotNum, dest);

		if (r)
		{
			// OSP ping average: only when we have a valid snapshot
			if (cgs.osp.pingCount > 0)
				cgs.osp.pingMs *= cgs.osp.pingCount - 1;
			if (cgs.osp.pingCount < 50)
				++cgs.osp.pingCount;
			cgs.osp.pingMs += dest->ping;
			cgs.osp.pingMs /= cgs.osp.pingCount;

			CG_AddSampleToSortedSnapshotRingBuffer(
				lagometer.snapshotSamples[lagometer.snapshotCount & (LAG_SAMPLES - 1)],
				dest->ping
			);

			lagometer.snapshotSamples[lagometer.snapshotCount & (LAG_SAMPLES - 1)] = dest->ping;
			lagometer.snapshotFlags[lagometer.snapshotCount & (LAG_SAMPLES - 1)] = dest->snapFlags;

			lagometer.snapshotCount++;
			return qtrue;
		}

		CG_AddSampleToSortedSnapshotRingBuffer(
			lagometer.snapshotSamples[lagometer.snapshotCount & (LAG_SAMPLES - 1)],
			-256
		);

		// dropped packet: snapshot never arrived or too old
		lagometer.snapshotSamples[lagometer.snapshotCount & (LAG_SAMPLES - 1)] = -256;
		lagometer.snapshotCount++;
	}

	// nothing left to read
	return qfalse;
}

static snapshot_t* CG_ReadNextSnapshot(void)
{
	snapshot_t* dest = (cg.snap == &cg.activeSnapshots[0]) ? &cg.activeSnapshots[1] : &cg.activeSnapshots[0];

	/* a demo seeked back: its own reading, the engine stands still */
	if (CG_DemoRewind_Active())
	{
		return CG_DemoRewind_ReadSnapshot(dest) ? dest : NULL;
	}

	if (cg_killcamRingRead)
	{
		if (CG_KillcamReadRing(dest))
		{
			return dest;
		}
		if (cg_killcamState == CG_KILLCAM_REPLAY)
		{
			return NULL;
		}
		cg_killcamRingRead = qfalse;
	}

	if (!CG_ReadEngineSnapshot(dest))
	{
		return NULL;
	}
	if (CG_BE_FEATURE_ENABLED(CG_BE_KILLCAM))
	{
		CG_KillcamRecordSnapshot(dest);
	}
	return dest;
}


/*
============
CG_ProcessSnapshots

We are trying to set up a renderable view, so determine
what the simulated time is, and try to get snapshots
both before and after that time if available.

If we don't have a valid cg.snap after exiting this function,
then a 3D game view cannot be rendered.  This should only happen
right after the initial connection.  After cg.snap has been valid
once, it will never turn invalid.

Even if cg.snap is valid, cg.nextSnap may not be, if the snapshot
hasn't arrived yet (it becomes an extrapolating situation instead
of an interpolating one)

============
*/
void CG_ProcessSnapshots(void)
{
	snapshot_t*      snap;
	int             n;
	static int      last_spect_player = -1;

	// see what the latest snapshot the client system has is
	// (the demo rewind numbers its own, the demo's message numbers like the engine)
	if (!CG_DemoRewind_Active())
	{
		trap_GetCurrentSnapshotNumber(&n, &cg.latestSnapshotTime);
		if (n < cg.latestSnapshotNum)
			CG_Error("CG_ProcessSnapshots: n < cg.latestSnapshotNum");
		if (n != cg.latestSnapshotNum)
			cg.latestSnapshotNum = n;
	}

	// If we have yet to receive a snapshot, check for it.
	// Once we have gotten the first snapshot, cg.snap will
	// always have valid data for the rest of the game
	while (!cg.snap)
	{
		snap = CG_ReadNextSnapshot();
		if (!snap)
		{
			// we can't continue until we get a snapshot
			return;
		}

		// set our weapon selection to what
		// the playerstate is currently using
		if (!(snap->snapFlags & SNAPFLAG_NOT_ACTIVE))
		{
			CG_SetInitialSnapshot(snap);
		}
	}

	// loop until we either have a valid nextSnap with a serverTime
	// greater than cg.time to interpolate towards, or we run
	// out of available snapshots
	do
	{
		// if we don't have a nextframe, try and read a new one in
		if (!cg.nextSnap)
		{
			snap = CG_ReadNextSnapshot();

			// if we still don't have a nextframe, we will just have to
			// extrapolate
			if (!snap)
			{
				break;
			}

			CG_SetNextSnap(snap);


			// if time went backwards, we have a level restart
			if (cg.nextSnap->serverTime < cg.snap->serverTime)
			{
				CG_Error("CG_ProcessSnapshots: Server time went backwards");
			}
		}

		// if our time is < nextFrame's, we have a nice interpolating state
		if (cg.nextSnap && cg.time >= cg.snap->serverTime && cg.time < cg.nextSnap->serverTime)
			break;

		// we have passed the transition from nextFrame to frame
		CG_TransitionSnapshot();
	}
	while (1);

	// assert our valid conditions upon exiting
	if (cg.snap == NULL)
	{
		CG_Error("CG_ProcessSnapshots: cg.snap == NULL");
	}
	if (cg.time < cg.snap->serverTime)
	{
		// this can happen right after a vid_restart
		cg.time = cg.snap->serverTime;
	}
	if (cg.nextSnap != NULL && cg.nextSnap->serverTime <= cg.time)
	{
		CG_Error("CG_ProcessSnapshots: cg.nextSnap->serverTime <= cg.time");
	}

	// spectOrigModel: refresh client info when spectated player changes
	// refresh client info when viewed player changes (spect orig model or demo POV switch)
	if ((cg.demoPlayback && cg_killcamState != CG_KILLCAM_REPLAY && cg.clientNum != cg.snap->ps.clientNum) ||
	        (cg_spectOrigModel.integer && last_spect_player != cg.snap->ps.clientNum))
	{
		/* not in a killcam replay: it sets demoPlayback too, and its snapshots can follow a teammate */
		if (cg.demoPlayback && cg_killcamState != CG_KILLCAM_REPLAY)
			cg.clientNum = cg.snap->ps.clientNum;
		if (cg_spectOrigModel.integer)
			last_spect_player = cg.snap->ps.clientNum;
		CG_UpdateAllClientsInfo();
	}
}
