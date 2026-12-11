/*
===========================================================================
Gibs and blood of a body torn apart.
A body keeps its momentum when it bursts, and a blast gives it a new one: a
rocket, a grenade or a BFG ball that hits the body throws the pieces along
its flight, one that goes off next to it throws them away from the blast, a
rail throws them along its beam; the speed the body had comes on top. The
pieces come off the body where they sat and turn in flight, and a blast
throws the pieces and the brass that lie in its reach. The blood they shed
starts with the speed of its piece and is stopped by the air, and the stain
a piece leaves grows with the force it hits with. A rail that goes through
a body knocks a thin stream of blood out of the far side of it, ahead of the
body; any other hit drips: the blood of the wound falls in drops to the
ground. Both leave their stains. The pieces themselves are still made by
CG_LaunchGib, the trail by CG_BloodTrail.
===========================================================================
*/
#include "cg_local.h"

/* the burst of the stock gibs: GIB_VELOCITY and GIB_JUMP of cg_effects.c */
#define GIBS_BURST          250
#define GIBS_JUMP           250

/* The speed a blast or a rail gives the pieces, on top of the speed of the
   body: the push the server gives a body a rocket hits squarely (5 u/s per
   point of damage, 500 for a direct hit), so the pieces fly with the camera
   of the gibbed player. */
#define GIBS_BLAST_SPEED    500.0f

/* a rail counts when its beam passed this near the body; a standing body is
   30 wide and its box reaches from 24 below to 32 above its origin */
#define GIBS_RAIL_REACH     40.0f

/* the body of a player: 30 wide, and from 24 below its origin (MINS_Z) up to
   32 above it; crouched it is 24 tall; a corpse on the ground lies 8 thick */
#define GIBS_BODY_WIDTH     30.0f
#define GIBS_BODY_HEIGHT    56.0f
#define GIBS_BODY_CROUCH    24.0f
#define GIBS_BODY_LYING     8.0f

/* A piece turns in flight by its speed: GIBS_TURN degrees a second for every
   u/s, on one axis; the other two take GIBS_TURN_SIDE of that, which looks
   like a piece tumbling rather than spinning. At 500 u/s that is up to
   about a turn a second. */
#define GIBS_TURN           0.7f
#define GIBS_TURN_SIDE      0.375f

/* A blast throws what lies in its reach too: pieces of earlier deaths and
   brass. Weaker to the edge of the reach, as the server weakens its splash
   damage, and lifting what lies. A piece born in the last GIBS_YOUNG ms is
   left alone: it is the burst of this very blast. */
#define GIBS_YOUNG          100
#define GIBS_KICK_LIFE      4000
#define GIBS_KICK_UP        0.5f
#define GIBS_BRASS_LIGHT    1.5f

/* The blood a hit knocks out of a body, in drops that fly, slower and
   slower, and fall (CG_AddBloodJet): the air takes the speed of a drop in
   GIBS_JET_STOP, and gravity has it all along, as it has every piece. Where
   a drop meets the world it ends, and one that is to leave a stain leaves
   one of about its own size again.

   A rail: out of the far side of the body a thin stream along the beam
   (GibsStream). A rail is a trace: its beam gives no speed. But the hit
   kicks the body by GIBS_HIT_KICK for every point of damage, which is the
   rule of the server, and the blood keeps that and leaves the wound at
   GIBS_JET_SPEED more, so it flies ahead of the body. The first drop out
   flies farthest and is the fattest, the last leaves GIBS_JET_LAG later,
   half as far and thin; small drops ahead of the stream fly further and
   wider. Every third leaves a stain.

   Any other weapon: at the place of the hit the blood the shot knocked out
   of the wound (GibsDrip). It does not fly. It comes out in drops, one
   after another, and falls. Every drop leaves a stain. */
#define GIBS_HIT_KICK       5.0f
#define GIBS_RAIL_DAMAGE    100.0f
#define GIBS_JET_SPEED      500.0f
#define GIBS_JET_STOP       250
#define GIBS_JET_DROPS      18
#define GIBS_JET_FAT        3.4f
#define GIBS_JET_THIN       2.0f
#define GIBS_JET_AHEAD      8
#define GIBS_JET_LAG        70
#define GIBS_JET_SPREAD     0.07f
#define GIBS_JET_LIFE       2000

#define GIBS_DRIP_SIZE      1.6f
#define GIBS_DRIP_LAG       45

/* how far beside a body a beam may pass and still have gone through it: the
   server hit the body where it was when the shooter fired, and the body has
   moved on by the time its beam reaches us */
#define GIBS_RAIL_MISS      30.0f

/* a snapshot farther from the one of the gibbing does not say how the body
   flew before the hit */
#define GIBS_BODIES_AGE     1000

/* The air stops the drops of the blood trail in GIBS_BLOOD_STOP seconds.
   They leave their gib with its speed, so they fly
   speed * GIBS_BLOOD_STOP / 2 units: 75 at 1000 u/s, 19 at 250 u/s.
   In air that is a drop of half a millimeter across: mist stops at once,
   a drop of a millimeter flies twice as far. */
#define GIBS_BLOOD_STOP     0.15f

/* The trail is left every GIBS_BLOOD_PERIOD ms, as the stock one, up to a
   gib speed of GIBS_BLOOD_SPEED u/s. A faster gib leaves it more often, down
   to every GIBS_BLOOD_FAST ms: at the stock period its trail would be single
   dots, 150 units apart at 1000 u/s and 300 at 2000. */
#define GIBS_BLOOD_PERIOD   150
#define GIBS_BLOOD_FAST     75
#define GIBS_BLOOD_SPEED    600.0f

/* a puff settles this many units over its life, as the stock one does */
#define GIBS_BLOOD_FALL     40.0f

/* A stain grows with the speed the piece has into the surface: half the
   stock one (16..47 units) at a touch, the stock one at GIBS_STAIN_SPEED
   u/s, at most GIBS_STAIN_MOST times it. Harder than GIBS_STAIN_SPLASH the
   blood flies out of the stain too: one droplet more every GIBS_STAIN_STEP
   u/s, GIBS_STAIN_DROPS at the most, as far as GIBS_STAIN_REACH units and
   GIBS_STAIN_FLY per u/s take them, and farther where the piece was sliding
   and downhill. A piece that still hits this hard stains again where it
   lands next; the stock one stains once. */
#define GIBS_STAIN_SPEED    500.0f
#define GIBS_STAIN_TOUCH    0.5f
#define GIBS_STAIN_MOST     1.6f
#define GIBS_STAIN_SPLASH   600.0f
#define GIBS_STAIN_STEP     200.0f
#define GIBS_STAIN_DROPS    5
#define GIBS_STAIN_REACH    20.0f
#define GIBS_STAIN_FLY      0.05f
#define GIBS_STAIN_SLIDE    100.0f
#define GIBS_STAIN_HARD     2000.0f
#define GIBS_STAIN_AGAIN    300.0f

/* The speed of every player body in the snapshot that is left behind, to
   know how a body flew before the hit of the frame that tore it apart: the
   speed in the snapshot of the gibbing has the push of the server in it.
   The corpses a player leaves behind are player entities too. */
#define GIBS_BODIES          (MAX_CLIENTS + 8)
typedef struct
{
	int     num;
	vec3_t  speed;
} gibBody_t;

static gibBody_t  goneBody[GIBS_BODIES];
static int        goneBodies;
static int        goneAt;       /* server time of the snapshot they come from */

/*
=================
GibsSplashRadius

The radius a missile throws bodies from, or 0 when its blast is too small:
   rocket and BFG 120, grenade 150, a plasma cell 20.
=================
*/
static float GibsSplashRadius(int weapon)
{
	if (weapon == WP_ROCKET_LAUNCHER || weapon == WP_BFG)
	{
		return 120.0f;
	}
	if (weapon == WP_GRENADE_LAUNCHER)
	{
		return 150.0f;
	}
	return 0.0f;
}

/*
=================
GibsBlast

The blast that tore the body apart, in the snapshot the gibbing came with
(GibsSnapshot). The server puts it into the same snapshot as the gibbing:
a missile turns into an ET_GENERAL entity with the
event of its impact, its origin, its flight (pos.trDelta) and, when that was
a player, his number in otherEntityNum; the rail leaves an event entity with
the muzzle in origin2 and the end of the beam in pos.trBase.

A rocket, a grenade or a BFG ball that hit the body throws the pieces along
its flight, one that went off next to it throws them away from the blast,
a rail whose beam passed through the body throws them along the beam. The
push goes to push at GIBS_BLAST_SPEED.

qfalse when there is none in range: the body then only keeps the speed the
server pushed it with.
=================
*/
static qboolean GibsBlast(const snapshot_t* snap, const vec3_t body, int bodyNum, vec3_t push)
{
	const entityState_t* es;
	const entityState_t* nearest;
	vec3_t              toBody, beam;
	float               best, along, radius;
	int                 i, event;
	qboolean            railed;

	nearest = NULL;
	best = 0.0f;
	railed = qfalse;
	VectorClear(beam);

	for (i = 0 ; i < snap->numEntities ; i++)
	{
		es = &snap->entities[i];
		event = es->event & ~EV_EVENT_BITS;

		if (es->eType == ET_GENERAL &&
		        (event == EV_MISSILE_HIT || event == EV_MISSILE_MISS || event == EV_MISSILE_MISS_METAL))
		{
			radius = GibsSplashRadius(es->weapon);
			if (!radius)
			{
				continue;
			}

			// into the body: along the flight
			if (event == EV_MISSILE_HIT && es->otherEntityNum == bodyNum &&
			        es->pos.trType != TR_STATIONARY &&
			        VectorNormalize2(es->pos.trDelta, push) > 0.0f)
			{
				VectorScale(push, GIBS_BLAST_SPEED, push);
				return qtrue;
			}

			// next to the body: away from the blast, the nearest one
			VectorSubtract(body, es->pos.trBase, toBody);
			if (DotProduct(toBody, toBody) <= radius * radius &&
			        (!nearest || DotProduct(toBody, toBody) < best))
			{
				nearest = es;
				best = DotProduct(toBody, toBody);
			}
		}
		else if (es->eType == ET_EVENTS + EV_RAILTRAIL && !railed)
		{
			// through the body: along the beam
			VectorSubtract(es->pos.trBase, es->origin2, beam);
			along = VectorNormalize2(beam, beam);
			VectorSubtract(body, es->origin2, toBody);
			if (along < 1.0f || DotProduct(toBody, beam) < 0.0f || DotProduct(toBody, beam) > along)
			{
				continue;
			}
			VectorMA(toBody, -DotProduct(toBody, beam), beam, toBody);
			if (DotProduct(toBody, toBody) <= GIBS_RAIL_REACH * GIBS_RAIL_REACH)
			{
				railed = qtrue;
			}
		}
	}

	if (railed)
	{
		VectorScale(beam, GIBS_BLAST_SPEED, push);
		return qtrue;
	}

	if (nearest)
	{
		VectorSubtract(body, nearest->pos.trBase, toBody);
		VectorSet(push, 0.0f, 0.0f, 1.0f);
		if (VectorNormalize2(toBody, toBody) > 0.0f)
		{
			VectorCopy(toBody, push);
		}
		VectorScale(push, GIBS_BLAST_SPEED, push);
		return qtrue;
	}

	return qfalse;
}

/*
=================
CG_GibsBodiesLeaving

Called when a snapshot is about to be left for the next one: keeps the speed
of every player body in it. The gibbing comes with the next snapshot.
=================
*/
void CG_GibsBodiesLeaving(const snapshot_t* snap)
{
	const entityState_t* es;
	int                 i;

	goneBodies = 0;
	goneAt = snap->serverTime;

	for (i = 0 ; i < snap->numEntities && goneBodies < GIBS_BODIES ; i++)
	{
		es = &snap->entities[i];
		if (es->eType == ET_PLAYER)
		{
			goneBody[goneBodies].num = es->number;
			VectorCopy(es->pos.trDelta, goneBody[goneBodies].speed);
			goneBodies++;
		}
	}

	// the player of the player state: ours, or the one we follow
	if (goneBodies < GIBS_BODIES)
	{
		goneBody[goneBodies].num = snap->ps.clientNum;
		VectorCopy(snap->ps.velocity, goneBody[goneBodies].speed);
		goneBodies++;
	}
}

/*
=================
GibsSpeedBefore

The speed of the body before the hit, if the snapshot before the one of the
gibbing had the body. speed is left alone when it did not.
=================
*/
static void GibsSpeedBefore(const snapshot_t* snap, int bodyNum, vec3_t speed)
{
	int i;

	// a frame early (GibsSnapshot): the snapshot before the one of the gibbing is the current one
	if (snap == cg.nextSnap)
	{
		if (cg.snap->ps.clientNum == bodyNum)
		{
			VectorCopy(cg.snap->ps.velocity, speed);
		}
		return;
	}

	if (!goneBodies || goneAt > snap->serverTime || snap->serverTime - goneAt > GIBS_BODIES_AGE)
	{
		return;
	}

	for (i = 0 ; i < goneBodies ; i++)
	{
		if (goneBody[i].num == bodyNum)
		{
			VectorCopy(goneBody[i].speed, speed);
			return;
		}
	}
}

/* The nine pieces, in the order the stock gibs launch them.
   up, side, front: where a piece sits in a standing body: its height as a
   share of the body (0 at the feet, 1 at the top of the head), and its place
   across the body, to its right and to the front, as shares of half its width.
   Every place is inside the box of the body, so no piece is born in a wall.
   speed: how hard a blast throws the piece by its size. A small piece flies
   faster than a big one, with one over the square root of the size (a size
   from 1.3 for the chest to 0.5 for a fist), scaled so that the pieces, by
   their volume, together carry the momentum of the body.
   pitch, roll: how the piece hangs in the body, in degrees. */
typedef struct
{
	float   up, side, front;
	float   speed;
	float   pitch, roll;
} gibPiece_t;

static const gibPiece_t gibPiece[9] =
{
	/* head       */ { 0.95f,  0.0f,  0.2f, 1.24f,   0.0f,    0.0f },
	/* abdomen    */ { 0.62f,  0.0f,  0.0f, 0.94f,   0.0f,    0.0f },
	/* arm        */ { 0.65f,  0.75f, 0.0f, 1.04f,  45.0f,   70.0f },
	/* chest      */ { 0.80f,  0.0f,  0.0f, 0.91f,   0.0f,    0.0f },
	/* fist       */ { 0.47f,  0.7f,  0.15f, 1.46f, -80.0f,    0.0f },
	/* foot       */ { 0.06f, -0.5f,  0.4f, 1.24f, -45.0f,    0.0f },
	/* forearm    */ { 0.55f, -0.7f,  0.1f, 1.15f, -75.0f,  -90.0f },
	/* intestine  */ { 0.55f,  0.0f,  0.0f, 1.46f, -15.0f,  -30.0f },
	/* leg        */ { 0.30f,  0.45f, 0.0f, 0.94f,  15.0f,    0.0f }
};

/*
=================
GibsPieceOf

The piece of a fragment by its model, or -1 when it is none of them
=================
*/
static int GibsPieceOf(qhandle_t model)
{
	if (model == cgs.media.gibSkull || model == cgs.media.gibBrain)
	{
		return 0;
	}
	if (model == cgs.media.gibAbdomen)
	{
		return 1;
	}
	if (model == cgs.media.gibArm)
	{
		return 2;
	}
	if (model == cgs.media.gibChest)
	{
		return 3;
	}
	if (model == cgs.media.gibFist)
	{
		return 4;
	}
	if (model == cgs.media.gibFoot)
	{
		return 5;
	}
	if (model == cgs.media.gibForearm)
	{
		return 6;
	}
	if (model == cgs.media.gibIntestine)
	{
		return 7;
	}
	if (model == cgs.media.gibLeg)
	{
		return 8;
	}
	return -1;
}

/*
=================
GibsTumble

A piece turns in flight from the angles it has now, by its speed
=================
*/
static void GibsTumble(localEntity_t* le, const vec3_t velocity, const vec3_t angles)
{
	float   turn;
	int     main, i;

	turn = VectorLength(velocity) * GIBS_TURN;
	main = rand() % 3;

	le->leFlags |= LEF_TUMBLE;
	le->angles.trType = TR_LINEAR;
	le->angles.trTime = cg.time;
	VectorCopy(angles, le->angles.trBase);
	for (i = 0; i < 3; i++)
	{
		le->angles.trDelta[i] = crandom() * turn * ((i == main) ? 1.0f : GIBS_TURN_SIDE);
	}
}

/*
=================
GibsBounce

The turn of a piece of a body through a bounce. The hit takes from the turn
what it takes from its flight, the bounce factor. And where the flight ends,
on the floor, the turn ends too, and the piece comes to rest as the stock
ones do: not standing on end, half in the floor.

Called from CG_GibsBounceMark, which comes right before CG_ReflectVelocity:
the rule for the end of the flight is the one it applies there.
=================
*/
static void GibsBounce(localEntity_t* le, const trace_t* trace)
{
	vec3_t  velocity;
	int     hitTime;

	hitTime = cg.time - cg.frametime + cg.frametime * trace->fraction;
	BG_EvaluateTrajectoryDelta(&le->pos, hitTime, velocity);
	VectorMA(velocity, -2.0f * DotProduct(velocity, trace->plane.normal), trace->plane.normal, velocity);
	VectorScale(velocity, le->bounceFactor, velocity);

	if (trace->allsolid ||
	        (trace->plane.normal[2] > 0.0f && (velocity[2] < 40.0f || velocity[2] < -cg.frametime * velocity[2])))
	{
		le->leFlags &= ~LEF_TUMBLE;
		AxisCopy(axisDefault, le->refEntity.axis);
		return;
	}

	// it goes on, and so does the turn: from where it is, slower
	BG_EvaluateTrajectory(&le->angles, hitTime, le->angles.trBase);
	le->angles.trTime = hitTime;
	VectorScale(le->angles.trDelta, le->bounceFactor, le->angles.trDelta);
}

/*
=================
GibsPlace

Where a piece comes off the body. Standing, it is its place in the box of
the body. Crouched, the same shares of a body 24 tall.

A corpse lies on the ground, as long as the body is: the height of a piece
is the way along the ground then, from the feet towards the head; lying
says which way the head points along forward: -1 for a body that fell on its
back, 1 for one that fell on its face, 0 when it does not lie. The ends of
a corpse can lie in a wall; a piece there stays with the body.
=================
*/
static void GibsPlace(vec3_t place, const vec3_t playerOrigin, const gibPiece_t* piece, qboolean crouched,
                      float lying, const vec3_t forward, const vec3_t right)
{
	VectorCopy(playerOrigin, place);
	VectorMA(place, piece->side * 0.5f * GIBS_BODY_WIDTH, right, place);

	if (lying)
	{
		VectorMA(place, (piece->up - 0.5f) * GIBS_BODY_HEIGHT * lying, forward, place);
		place[2] += MINS_Z + GIBS_BODY_LYING + piece->front * 4.0f;
		if (trap_CM_PointContents(place, 0) & CONTENTS_SOLID)
		{
			VectorCopy(playerOrigin, place);
		}
		return;
	}

	VectorMA(place, piece->front * 0.5f * GIBS_BODY_WIDTH, forward, place);
	place[2] += MINS_Z + piece->up * (crouched ? GIBS_BODY_CROUCH : GIBS_BODY_HEIGHT);
}

/*
=================
GibsSnapshot

The snapshot the gibbing came with, with the speed of the body in it;
playerOrigin becomes the place of the body when the event does not have it.

It is not always cg.snap. The engine never sends a player his
own entity, so his events come through the player state, and the prediction
takes that from the newest snapshot there is (cg.predictedPlayerState in
CG_PredictPlayerState): our own gibbing comes a frame early, while the
snapshot it came in is still cg.nextSnap and cg.snap is the one before.
The engine then hands the event on with the state of the frame before:
the speed of es is the one before the hit, and cg.snap holds no blast.
So when the event is the one of the player state in cg.nextSnap, that is the
snapshot: the body is at the origin of the player state and flies at its
speed.

In a demo or while following someone the player state is taken at the
transition of the snapshot, as it is for every other player, and cg.snap is
right.
=================
*/
static const snapshot_t* GibsSnapshot(const entityState_t* es, vec3_t playerOrigin, vec3_t speed)
{
	if (cg.nextSnap && cg.nextSnap->ps.clientNum == es->number &&
	        (es->event & ~EV_EVENT_BITS) == EV_GIB_PLAYER && cg.nextSnap->ps.externalEvent == es->event)
	{
		VectorCopy(cg.nextSnap->ps.origin, playerOrigin);
		VectorCopy(cg.nextSnap->ps.velocity, speed);
		return cg.nextSnap;
	}

	VectorCopy(es->pos.trDelta, speed);
	return cg.snap;
}

/*
=================
CG_LaunchGibs

The stock nine pieces, each off the place it has in the body (gibPiece),
with the speed of the body added to the stock burst. The body keeps its
momentum and scatters around the path it was taking.

A blast that tore it apart (GibsBlast) replaces the push the server gave the
body by its own: the pieces then fly with the speed the body had before the
hit, the push by the size of the piece, and a burst the same on every axis.

In flight every piece turns by its speed (GibsTumble).

Stands in for CG_GibPlayer at EV_GIB_PLAYER. es is the state the event came
on: its number is the body.
=================
*/
void CG_LaunchGibs(vec3_t playerOrigin, const entityState_t* es, qboolean frozen)
{
	const gibPiece_t* piece;
	const snapshot_t* snap;
	localEntity_t*     le;
	qhandle_t          models[9];
	vec3_t            speed, push, velocity, place, angles, forward, right;
	qboolean           blast, crouched;
	float              lying;
	int               yaw, legs, i;

	if (!com_blood.integer || !cg_gibs.integer || !cg.snap)
	{
		return;
	}

	snap = GibsSnapshot(es, playerOrigin, speed);

	// The frame of the pieces is the body: where it looks, and how it stands.
	// A corpse lies, which its legs say with a death animation: on its back
	// with the first death, on its face with the others. Crouched, it is lower.
	// The event entity of a second event of a player in one server frame
	// carries no animation: standing.
	yaw = (snap->ps.clientNum == es->number) ? (int)snap->ps.viewangles[YAW] : (int)es->apos.trBase[YAW];
	legs = (es->eType > ET_EVENTS) ? LEGS_IDLE : (es->legsAnim & ~ANIM_TOGGLEBIT);
	crouched = (legs == LEGS_WALKCR || legs == LEGS_IDLECR || legs == LEGS_BACKCR);
	if (legs == BOTH_DEATH1 || legs == BOTH_DEAD1)
	{
		lying = -1.0f;
	}
	else if (legs >= BOTH_DEATH2 && legs <= BOTH_DEAD3)
	{
		lying = 1.0f;
	}
	else
	{
		lying = 0.0f;
	}
	VectorSet(angles, 0.0f, (float)yaw, 0.0f);
	AngleVectors(angles, forward, right, NULL);

	VectorClear(push);
	blast = GibsBlast(snap, playerOrigin, es->number, push);
	if (blast)
	{
		GibsSpeedBefore(snap, es->number, speed);
	}

	// the stock pieces in the stock order; the head is a skull or a brain
	models[0] = (rand() & 1) ? cgs.media.gibSkull : cgs.media.gibBrain;
	models[1] = cgs.media.gibAbdomen;
	models[2] = cgs.media.gibArm;
	models[3] = cgs.media.gibChest;
	models[4] = cgs.media.gibFist;
	models[5] = cgs.media.gibFoot;
	models[6] = cgs.media.gibForearm;
	models[7] = cgs.media.gibIntestine;
	models[8] = cgs.media.gibLeg;

	for (i = 0; i < 9; i++)
	{
		piece = &gibPiece[i];
		velocity[0] = crandom() * GIBS_BURST;
		velocity[1] = crandom() * GIBS_BURST;
		velocity[2] = crandom() * GIBS_BURST;
		// without a blast the pieces hop up, as the stock ones
		if (!blast)
		{
			velocity[2] += GIBS_JUMP;
		}
		VectorAdd(velocity, speed, velocity);
		if (blast)
		{
			VectorMA(velocity, piece->speed, push, velocity);
		}

		CG_LaunchGib(playerOrigin, velocity, models[i], frozen);
		// which is the head of the list now (CG_AllocLocalEntity)
		le = cg_activeLocalEntities.next;

		GibsPlace(place, playerOrigin, piece, crouched, lying, forward, right);
		VectorCopy(place, le->pos.trBase);
		VectorCopy(place, le->refEntity.origin);

		VectorSet(angles, piece->pitch, (float)yaw, piece->roll);
		GibsTumble(le, velocity, angles);
	}
}

/*
=================
CG_GibsShockwave

Comes with the explosion of a rocket, a grenade or a BFG ball
(CG_MissileHitWall), at blast on the surface it went off at, whose way out
is dir.

The blast throws what lies in its reach: the pieces of earlier deaths and
the brass. Each flies on from where it is, away from the blast and up, at
GIBS_BLAST_SPEED by the size of the piece (GibsTumble turns it again),
weaker to the edge of the reach as the server weakens its splash damage.
A piece of a body bleeds again from its next landing on.

Left alone: what was born in the last GIBS_YOUNG ms (the burst of this very
blast), and what is behind a wall from the blast.
=================
*/
void CG_GibsShockwave(const vec3_t blast, const vec3_t dir, int weapon)
{
	localEntity_t*   le;
	vec3_t           from, place, way, velocity, angles;
	trace_t          trace;
	float            radius, fall, dist, speed;
	int              piece;

	if (!cg_newGibs.integer)
	{
		return;
	}

	radius = GibsSplashRadius(weapon);
	if (!radius)
	{
		return;
	}

	// from just off the surface: the blast point lies on it, and a hair into it
	VectorMA(blast, 2.0f, dir, from);

	for (le = cg_activeLocalEntities.next ; le != &cg_activeLocalEntities ; le = le->next)
	{
		if (le->leType != LE_FRAGMENT)
		{
			continue;
		}
		piece = GibsPieceOf(le->refEntity.hModel);
		if (piece < 0 && !(le->leFlags & LEF_PLAYER_BRASS))
		{
			continue;
		}
		if (le->startTime > cg.time - GIBS_YOUNG)
		{
			continue;
		}

		BG_EvaluateTrajectory(&le->pos, cg.time, place);
		VectorSubtract(place, blast, way);
		dist = VectorNormalize2(way, way);
		if (dist > radius)
		{
			continue;
		}

		// behind a wall the blast does not reach. A trace that starts in the
		// surface, or ends on the ground right under the piece, is open.
		CG_Trace(&trace, from, vec3_origin, vec3_origin, place, ENTITYNUM_NONE, CONTENTS_SOLID);
		if (trace.fraction < 1.0f && !trace.startsolid && Distance(trace.endpos, place) > 8.0f)
		{
			continue;
		}

		fall = 1.0f - dist / radius;
		if (dist < 1.0f)
		{
			VectorSet(way, 0.0f, 0.0f, 1.0f);
		}
		way[2] += GIBS_KICK_UP;
		VectorNormalize(way);
		speed = GIBS_BLAST_SPEED * fall * ((piece < 0) ? GIBS_BRASS_LIGHT : gibPiece[piece].speed);

		// with what it still had, which is nothing where it lies
		BG_EvaluateTrajectoryDelta(&le->pos, cg.time, velocity);
		VectorMA(velocity, speed, way, velocity);

		VectorCopy(place, le->pos.trBase);
		le->pos.trTime = cg.time;
		VectorCopy(velocity, le->pos.trDelta);
		le->pos.trType = TR_GRAVITY;
		// it flies again, so it is not to go away while it does
		if (le->endTime < cg.time + GIBS_KICK_LIFE)
		{
			le->endTime = cg.time + GIBS_KICK_LIFE;
		}
		if (piece >= 0)
		{
			le->leBounceSoundType = LEBS_BLOOD;
			le->leMarkType = LEMT_BLOOD;
		}

		BG_EvaluateTrajectory(&le->angles, cg.time, angles);
		GibsTumble(le, velocity, angles);
	}
}

/*
=================
GibsBeamThroughBody

Where the beam from -> to goes into a body standing at org and where it
comes out, in into and out. qfalse when it does not go through it.

The body is a box 30 wide, from 24 below its origin to top above it. The
server hit it where it was when the shooter fired, and it has moved on by
the time its beam reaches us: so a beam that passes within GIBS_RAIL_MISS
of the body without going through its box counts too. It goes in where the
beam passes closest, and out a body's width further on.
=================
*/
static qboolean GibsBeamThroughBody(const vec3_t from, const vec3_t to, const vec3_t org, float top,
                                    vec3_t into, vec3_t out)
{
	vec3_t d, centre, close;
	float t0, t1, a, b, lo, hi, len, s;
	int i;

	VectorSubtract(to, from, d);
	t0 = 0.0f;
	t1 = 1.0f;
	for (i = 0 ; i < 3 ; i++)
	{
		lo = org[i] - ((i == 2) ? -MINS_Z : 0.5f * GIBS_BODY_WIDTH);
		hi = org[i] + ((i == 2) ? top : 0.5f * GIBS_BODY_WIDTH);
		if (d[i] > -0.00001f && d[i] < 0.00001f)
		{
			if (from[i] < lo || from[i] > hi)
			{
				break;
			}
		}
		else
		{
			a = (lo - from[i]) / d[i];
			b = (hi - from[i]) / d[i];
			if (a > b)
			{
				float   swap;

				swap = a;
				a = b;
				b = swap;
			}
			if (a > t0)
			{
				t0 = a;
			}
			if (b < t1)
			{
				t1 = b;
			}
		}
	}
	if (i == 3 && t0 <= t1)
	{
		VectorMA(from, t0, d, into);
		VectorMA(from, t1, d, out);
		return qtrue;
	}

	// beside it: the place where the beam passes closest to the middle of the body
	VectorCopy(org, centre);
	centre[2] += 4.0f;
	len = VectorLength(d);
	if (len < 1.0f)
	{
		return qfalse;
	}
	s = DotProduct(centre, d) - DotProduct(from, d);
	s /= len * len;
	if (s < 0.0f)
	{
		s = 0.0f;
	}
	else if (s > 1.0f)
	{
		s = 1.0f;
	}
	VectorMA(from, s, d, close);
	VectorSubtract(centre, close, centre);
	if (VectorLength(centre) > GIBS_RAIL_MISS)
	{
		return qfalse;
	}
	VectorCopy(close, into);
	VectorScale(d, 1.0f / len, d);
	VectorMA(close, GIBS_BODY_WIDTH, d, out);
	return qtrue;
}

/*
=================
GibsEnemies

Whether a shot of shooter hurts victim, as the server sees it: anyone but a
teammate. Without a shooter to go by, whether we see the victim as an enemy.
=================
*/
static qboolean GibsEnemies(int shooter, int victim)
{
	const clientInfo_t* a;

	if (victim < 0 || victim >= MAX_CLIENTS)
	{
		return qfalse;
	}
	if (shooter < 0 || shooter >= MAX_CLIENTS)
	{
		return CG_IS_ENEMY_SIMPLE(&cgs.clientinfo[victim]);
	}
	a = &cgs.clientinfo[shooter];
	if (cgs.gametype < GT_TEAM)
	{
		return qtrue;
	}
	if (cgs.gametype >= GT_CA)
	{
		return (a->rt != cgs.clientinfo[victim].rt) ? qtrue : qfalse;
	}
	return (a->team != cgs.clientinfo[victim].team) ? qtrue : qfalse;
}

/*
=================
GibsHitDrops

The drops a hit of a weapon knocks out of the wound, at the place of the
hit. A shot says what its weapon was, not how it went home, so it goes by
the weapon. None for the rail, whose blood is the stream out of the far
side of the body, and none for what is no shot.
=================
*/
static int GibsHitDrops(int weapon)
{
	switch (weapon)
	{
	case WP_MACHINEGUN:
	case WP_SHOTGUN:     // one pellet
	case WP_LIGHTNING:
		return 2;

	case WP_PLASMAGUN:
		return 3;

	case WP_ROCKET_LAUNCHER:
	case WP_GRENADE_LAUNCHER:
	case WP_BFG:
		return 6;         // when the body stays whole

	default:
		return 0;
	}
}

/*
=================
GibsJetDrop

One drop of blood knocked out of a body, at place. It leaves delay ms from
now, goes its whole way way, slower and slower, and falls (CG_AddBloodJet).
Where it meets something it ends, with a stain if stain.
=================
*/
static void GibsJetDrop(const vec3_t place, const vec3_t way, float radius, int delay, qboolean stain, const vec4_t color)
{
	localEntity_t*  le;
	refEntity_t*    re;

	le = CG_AllocLocalEntity();
	le->leType = LE_BLOOD_JET;
	le->startTime = cg.time + delay;
	le->endTime = le->startTime + GIBS_JET_LIFE;
	le->leMarkType = stain ? LEMT_BLOOD : LEMT_NONE;
	le->radius = radius;
	VectorCopy(place, le->pos.trBase);
	VectorCopy(way, le->pos.trDelta);
	Vector4Copy(color, le->color);

	re = &le->refEntity;
	re->reType = RT_SPRITE;
	re->rotation = random() * 360;
	re->radius = radius;
	VectorCopy(place, re->origin);
	re->customShader = (rand() & 1) ? cgs.media.bloodTrailShader : cgs.media.bloodTrailShader2;
	re->shaderRGBA[0] = color[0] * 0xff;
	re->shaderRGBA[1] = color[1] * 0xff;
	re->shaderRGBA[2] = color[2] * 0xff;
	re->shaderRGBA[3] = color[3] * 0xff;
}

/*
=================
GibsStreamDrop

A drop of the stream of a rail (GibsStream): out of the far side of the
body at out, along the beam dir, aside by spread, with a way of length.
=================
*/
static void GibsStreamDrop(const vec3_t out, const vec3_t dir, const vec3_t side, const vec3_t up,
                           float length, float spread, float radius, int delay, qboolean stain, const vec4_t color)
{
	vec3_t way;

	VectorCopy(dir, way);
	VectorMA(way, crandom() * spread, side, way);
	VectorMA(way, crandom() * spread, up, way);
	VectorNormalize(way);
	VectorScale(way, length, way);
	GibsJetDrop(out, way, radius, delay, stain, color);
}

/*
=================
GibsStream

The stream a rail knocks out of the far side of a body, at out, along the
beam dir: the stock blood puff, small, in a line.

The first drop out flies farthest and is the fattest; the last leaves
GIBS_JET_LAG later, half as far and thin: a jet that thins out towards the
wound. Small drops ahead of the stream fly on further and wider.
=================
*/
static void GibsStream(const vec3_t out, const vec3_t dir, const vec3_t side, const vec3_t up, const vec4_t color)
{
	// half the speed of the drops over the time the air takes it
	const float way = (GIBS_HIT_KICK * GIBS_RAIL_DAMAGE + GIBS_JET_SPEED) * GIBS_JET_STOP / 2000.0f;
	float share;
	int i;

	for (i = 0 ; i < GIBS_JET_DROPS ; i++)
	{
		share = (float)i / (GIBS_JET_DROPS - 1);
		GibsStreamDrop(out, dir, side, up,
		               way * (1.0f - 0.5f * share) * (0.85f + 0.3f * random()),
		               GIBS_JET_SPREAD,
		               GIBS_JET_FAT - (GIBS_JET_FAT - GIBS_JET_THIN) * share + 0.4f * random(),
		               (int)(GIBS_JET_LAG * share), (i % 3) == 0, color);
	}

	for (i = 0 ; i < GIBS_JET_AHEAD ; i++)
	{
		GibsStreamDrop(out, dir, side, up,
		               way * (1.0f + 0.5f * random()), 3.0f * GIBS_JET_SPREAD,
		               1.4f + 0.8f * random(), (int)(random() * 20.0f), (i % 3) == 0, color);
	}
}

/*
=================
GibsDrip

The blood a hit of any weapon but the rail knocked out of the body at
point. It does not fly: it comes out of the wound in drops, one after
another, and falls. Every drop leaves a stain where it lands.
=================
*/
static void GibsDrip(const vec3_t point, int drops, const vec4_t color)
{
	vec3_t place, way;
	int i;

	for (i = 0 ; i < drops ; i++)
	{
		// about the place of the hit, and each its own little way: aside by
		// 3 units at the most and up or down by one, so that they do not
		// all land in one point
		VectorSet(place, crandom() * 2.0f, crandom() * 2.0f, crandom() * 1.5f);
		VectorAdd(point, place, place);
		VectorSet(way, crandom() * 3.0f, crandom() * 3.0f, crandom());
		GibsJetDrop(place, way, GIBS_DRIP_SIZE + random() * 0.6f, i * GIBS_DRIP_LAG, qtrue, color);
	}
}

/*
=================
CG_GibsHitBlood

The blood a hit knocks out of the body it went into at point: a hit by
weapon on the body number victim. The hit itself is drawn where it is, as
every hit is; this is what comes out of the wound and falls. A rail has
its own, the stream out of the far side (CG_GibsRailBlood).

Only a living player, and not the body of the viewer (it is not in the
snapshot, and the blood on the screen covers it).
=================
*/
void CG_GibsHitBlood(const vec3_t point, int victim, int weapon)
{
	const centity_t* cent;
	vec4_t          color;
	int             drops;

	if (!cg_newGibs.integer)
	{
		return;
	}

	drops = GibsHitDrops(weapon);
	if (!drops || victim < 0 || victim >= MAX_CLIENTS || victim == cg.snap->ps.clientNum)
	{
		return;
	}
	cent = &cg_entities[victim];
	if (!cent->currentValid || cent->currentState.eType != ET_PLAYER || (cent->currentState.eFlags & EF_DEAD))
	{
		return;
	}

	CG_GetBloodColor(color);
	GibsDrip(point, drops, color);
}

/*
=================
GibsRailSpray

The blood of a body a rail went into at into and came out of out, on its
way from -> to: the hit where it went in, as every hit is drawn (a rail
draws none), and out of the far side the stream, which only a rail has.
=================
*/
static void GibsRailSpray(vec3_t into, vec3_t out, vec3_t from, vec3_t to, int victim)
{
	vec3_t  dir, side, up;
	vec4_t  color;

	VectorSubtract(to, from, dir);
	if (VectorNormalize2(dir, dir) <= 0.0f)
	{
		return;
	}
	PerpendicularVector(side, dir);
	CrossProduct(dir, side, up);
	CG_GetBloodColor(color);

	CG_Bleed(into, victim);
	GibsStream(out, dir, side, up, color);
}

/*
=================
CG_GibsRailBlood

The blood a rail knocks out of every body its beam went through. Comes with
the trail of a rail (EV_RAILTRAIL), which says where the beam began and
ended and who fired it, and with our own rail drawn at the shot
(CG_PredictWeaponEffects) when the hitscan prediction is off.

Every player in the beam but the shooter, and only those the shot of the
shooter hurts: not teammates, not the dead. A body that was torn apart by
the same beam is no player entity any more, and its pieces carry the blood.
The body of the viewer is not in the snapshot (the engine never sends it),
so a rail through us leaves this to the blood on the screen.
=================
*/
void CG_GibsRailBlood(vec3_t from, vec3_t to, int shooter)
{
	const entityState_t* es;
	vec3_t              into, out;
	float               top;
	int                 i, legs;

	if (!cg_newGibs.integer)
	{
		return;
	}

	if (!cg.snap)
	{
		return;
	}

	for (i = 0 ; i < cg.snap->numEntities ; i++)
	{
		es = &cg.snap->entities[i];
		if (es->eType != ET_PLAYER || es->number >= MAX_CLIENTS || es->number == shooter ||
		        (es->eFlags & EF_DEAD))
		{
			continue;
		}
		if (!GibsEnemies(shooter, es->number))
		{
			continue;
		}
		legs = es->legsAnim & ~ANIM_TOGGLEBIT;
		top = (legs == LEGS_WALKCR || legs == LEGS_IDLECR || legs == LEGS_BACKCR) ? 4.0f : 32.0f;
		if (GibsBeamThroughBody(from, to, es->pos.trBase, top, into, out))
		{
			GibsRailSpray(into, out, from, to, es->number);
		}
	}
}

/*
=================
CG_GibsRailHit

The same for one body the client's own rail went through, which the hitscan
prediction knows as the server knows it (CG_PredictHitscanFire): the beam
from -> to, the body number victim.
=================
*/
void CG_GibsRailHit(vec3_t from, vec3_t to, int victim)
{
	const centity_t* cent;
	vec3_t          into, out;
	float           top;
	int             legs;

	if (!cg_newGibs.integer)
	{
		return;
	}

	if (victim < 0 || victim >= MAX_CLIENTS)
	{
		return;
	}
	cent = &cg_entities[victim];
	legs = cent->currentState.legsAnim & ~ANIM_TOGGLEBIT;
	top = (legs == LEGS_WALKCR || legs == LEGS_IDLECR || legs == LEGS_BACKCR) ? 4.0f : 32.0f;
	if (GibsBeamThroughBody(from, to, cent->lerpOrigin, top, into, out))
	{
		GibsRailSpray(into, out, from, to, victim);
	}
}

/*
====================
CG_AddBloodJet

A drop of blood knocked out of a body (GibsJetDrop). pos.trBase is where
it came out of the body, pos.trDelta the whole way of the drop.

The drop is not drawn before its time. Then it goes its way, slower and
slower: the air has its speed in GIBS_JET_STOP, as it has the speed of the
drops of a trail. Gravity has it all along, and for the drips of a hit,
whose way is a few units, that is about all they do. Where it meets the
world it ends, with its stain if it is one to leave one.
====================
*/
void CG_AddBloodJet(localEntity_t* le)
{
	refEntity_t* re;
	vec3_t       newOrigin;
	trace_t      trace;
	float        age, gone, fallen;

	re = &le->refEntity;
	age = (float)(cg.time - le->startTime);
	if (age < 0.0f)
	{
		return;
	}

	// the share of the way still ahead: 1 at the wound, 0 when the air has the speed
	gone = age * (1.0f / GIBS_JET_STOP);
	if (gone > 1.0f)
	{
		gone = 1.0f;
	}
	VectorMA(le->pos.trBase, 1.0f - (1.0f - gone) * (1.0f - gone), le->pos.trDelta, newOrigin);
	fallen = age * 0.001f;
	newOrigin[2] -= 0.5f * DEFAULT_GRAVITY * fallen * fallen;

	// the ground, a wall: there it ends
	CG_Trace(&trace, re->origin, NULL, NULL, newOrigin, -1, CONTENTS_SOLID);
	if (trace.fraction < 1.0f || trace.startsolid)
	{
		if (le->leMarkType == LEMT_BLOOD && cg_gibs.integer && !trace.allsolid)
		{
			// a stain of about the size of the drop again
			CG_ImpactMark(cg_oldBlood.integer ? cgs.media.bloodMarkShaderOld : cgs.media.bloodMarkShader,
			              trace.endpos, trace.plane.normal, random() * 360,
			              le->color[0], le->color[1], le->color[2], le->color[3],
			              qtrue, le->radius * 1.5f + 0.5f + random() * 1.5f, qfalse, qfalse);
		}
		CG_FreeLocalEntity(le);
		return;
	}

	VectorCopy(newOrigin, re->origin);
	trap_R_AddRefEntityToScene(re);
}

/*
=================
CG_GibsBloodTrailStep

Milliseconds between the puffs of the blood trail of a gib
=================
*/
int CG_GibsBloodTrailStep(const localEntity_t* gib)
{
	float   speed, step;

	if (!cg_newGibs.integer)
	{
		return GIBS_BLOOD_PERIOD;
	}

	// the speed the gib was launched or bounced at: it does not change
	// along the flight, so the puffs keep their rhythm
	speed = VectorLength(gib->pos.trDelta);
	if (speed <= GIBS_BLOOD_SPEED)
	{
		return GIBS_BLOOD_PERIOD;
	}

	step = GIBS_BLOOD_PERIOD * GIBS_BLOOD_SPEED / speed;
	if (step < GIBS_BLOOD_FAST)
	{
		step = GIBS_BLOOD_FAST;
	}
	return (int)step;
}

/*
=================
CG_GibsBloodPuff

A puff that CG_BloodTrail made for a gib at atTime. It leaves the gib with
the speed the gib had then and glides on until the air stops it; the stock
puff (LE_FALL_SCALE_FADE) stays where it was made and is left when there is
no speed to give.
=================
*/
void CG_GibsBloodPuff(localEntity_t* puff, const localEntity_t* gib, int atTime)
{
	vec3_t  velocity;

	if (!cg_newGibs.integer)
	{
		puff->leType = LE_FALL_SCALE_FADE;
		puff->pos.trDelta[2] = GIBS_BLOOD_FALL;
		return;
	}

	BG_EvaluateTrajectoryDelta(&gib->pos, atTime, velocity);

	if (VectorCompare(velocity, vec3_origin))
	{
		// the stock puff: drop a total of 40 units over its lifetime
		puff->leType = LE_FALL_SCALE_FADE;
		puff->pos.trDelta[2] = GIBS_BLOOD_FALL;
		return;
	}

	puff->leType = LE_BLOOD_PUFF;
	// the whole way of the puff, gone before the air stops it
	VectorScale(velocity, GIBS_BLOOD_STOP * 0.5f, puff->pos.trDelta);
}

/*
====================
CG_AddBloodPuff

A blood trail puff in flight (CG_GibsBloodPuff). The rest is the stock
CG_AddFallScaleFade: it fades, grows and settles over its life, and is
removed if the view passes through it.

pos.trBase is where the puff was made, pos.trDelta the whole way it glides.
It slows down evenly to a stop in GIBS_BLOOD_STOP seconds, so by age it has
gone the share 1 - (1 - age / GIBS_BLOOD_STOP) ^ 2 of the way.
====================
*/
void CG_AddBloodPuff(localEntity_t* le)
{
	refEntity_t* re;
	float        c, left;
	vec3_t       delta;

	re = &le->refEntity;

	// fade time
	c = (le->endTime - cg.time) * le->lifeRate;

	re->shaderRGBA[3] = 0xff * c * le->color[3];

	// the share of the way still ahead: 1 at the gib, 0 at the stop
	left = 1.0f - (float)(cg.time - le->startTime) / (GIBS_BLOOD_STOP * 1000.0f);
	if (left > 1.0f)
	{
		left = 1.0f;
	}
	else if (left < 0.0f)
	{
		left = 0.0f;
	}

	VectorCopy(le->pos.trBase, re->origin);
	VectorMA(re->origin, 1.0f - left * left, le->pos.trDelta, re->origin);
	re->origin[2] -= (1.0 - c) * GIBS_BLOOD_FALL;

	re->radius = le->radius * (1.0 - c) +
	             (cgs.media.frozenGibTrailShader && re->customShader == cgs.media.frozenGibTrailShader ? 8.0f : 16.0f);

	// if the view would be "inside" the sprite, kill the sprite
	// so it doesn't add too much overdraw
	VectorSubtract(re->origin, cg.refdef.vieworg, delta);
	if (VectorLength(delta) < le->radius)
	{
		CG_FreeLocalEntity(le);
		return;
	}

	trap_R_AddRefEntityToScene(re);
}

/*
=================
CG_GibsBounceMark

The stain a gib leaves where it hits, by the force of the impact: the speed
the piece has into the surface. Everything that is not the blood of a gib
is the stock mark (CG_FragmentBounceMark).

Stands in for CG_FragmentBounceMark in CG_AddFragment; it has to come before
CG_ReflectVelocity, which changes the path of the piece.
=================
*/
void CG_GibsBounceMark(localEntity_t* le, trace_t* trace)
{
	vec3_t      velocity, slide, downhill, side, ahead, way, spot;
	vec4_t      color;
	qhandle_t   shader;
	float       into, hard, size, more, reach;
	int         drops, i;

	if (!cg_newGibs.integer)
	{
		CG_FragmentBounceMark(le, trace);
		return;
	}

	// a piece of a body in flight: what the hit does to its turn
	if ((le->leFlags & LEF_TUMBLE) && GibsPieceOf(le->refEntity.hModel) >= 0)
	{
		GibsBounce(le, trace);
	}

	// the stock one: burn marks, the ice of a frozen body; and it ends the staining of the piece
	if (le->leMarkType != LEMT_BLOOD || le->refEntity.customShader == cgs.media.freezeShader)
	{
		CG_FragmentBounceMark(le, trace);
		return;
	}

	// born inside something: there is no speed of impact to go by
	if (trace->allsolid || trace->startsolid)
	{
		CG_FragmentBounceMark(le, trace);
		return;
	}

	// the speed the piece has into the surface at the hit; CG_ReflectVelocity takes the same moment
	BG_EvaluateTrajectoryDelta(&le->pos, cg.time - cg.frametime + cg.frametime * trace->fraction, velocity);
	into = -DotProduct(velocity, trace->plane.normal);
	if (into < 0.0f)
	{
		into = 0.0f;
	}
	hard = (into < GIBS_STAIN_HARD) ? into : GIBS_STAIN_HARD;

	// cg_gibs 2, more gibs and blood: its stains are twice the stock ones, four at every bounce
	more = (cg_gibs.integer == 2) ? 2.0f : 1.0f;

	// the way the piece slides along the surface, and downhill on it: the blood flies that way
	VectorCopy(velocity, slide);
	VectorMA(slide, -DotProduct(slide, trace->plane.normal), trace->plane.normal, slide);
	if (VectorNormalize2(slide, slide) < GIBS_STAIN_SLIDE)
	{
		VectorClear(slide);
	}
	VectorSet(downhill, 0.0f, 0.0f, -1.0f);
	VectorMA(downhill, trace->plane.normal[2], trace->plane.normal, downhill);
	if (VectorNormalize2(downhill, downhill) < 0.3f)
	{
		VectorClear(downhill);
	}
	PerpendicularVector(side, trace->plane.normal);
	CrossProduct(trace->plane.normal, side, ahead);

	CG_GetBloodColor(color);
	shader = cg_oldBlood.integer ? cgs.media.bloodMarkShaderOld : cgs.media.bloodMarkShader;

	// the stain itself
	size = GIBS_STAIN_TOUCH + (1.0f - GIBS_STAIN_TOUCH) * into / GIBS_STAIN_SPEED;
	if (size > GIBS_STAIN_MOST)
	{
		size = GIBS_STAIN_MOST;
	}
	CG_ImpactMark(shader, trace->endpos, trace->plane.normal, random() * 360,
	              color[0], color[1], color[2], color[3],
	              qtrue, (16 + (rand() & 31)) * size * more, qfalse, qfalse);

	// the blood that flies out of a hard hit
	drops = (hard - GIBS_STAIN_SPLASH) / GIBS_STAIN_STEP;
	if (drops < 0)
	{
		drops = 0;
	}
	if (drops > GIBS_STAIN_DROPS)
	{
		drops = GIBS_STAIN_DROPS;
	}
	if (more > 1.0f)
	{
		drops += 3;
	}

	for (i = 0 ; i < drops ; i++)
	{
		float   angle, radius;

		angle = random() * 2.0f * M_PI;
		VectorScale(side, cos(angle), way);
		VectorMA(way, sin(angle), ahead, way);

		reach = (0.4f + 0.6f * random()) * (GIBS_STAIN_REACH + hard * GIBS_STAIN_FLY);
		if (DotProduct(way, slide) > 0.0f)
		{
			reach *= 1.0f + 0.8f * DotProduct(way, slide);
		}
		if (DotProduct(way, downhill) > 0.0f)
		{
			reach *= 1.0f + 0.5f * DotProduct(way, downhill);
		}
		VectorMA(trace->endpos, reach, way, spot);

		radius = (4.0f + random() * (3.0f + hard * 0.004f)) * more;
		CG_ImpactMark(shader, spot, trace->plane.normal, random() * 360,
		              color[0], color[1], color[2], color[3],
		              qtrue, radius, qfalse, qfalse);
	}

	// hard enough to stain again where it lands next
	le->leMarkType = (into >= GIBS_STAIN_AGAIN) ? LEMT_BLOOD : LEMT_NONE;
}
