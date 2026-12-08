/*
===========================================================================
cg_be_demohits.c - the hits of a demo, for the player watched through his eyes

A demo has only the recorder's playerstate: his hits and his damage. Watching through another player's
eyes, the killcam's way is taken (cg_killcam.c): what we know of the watched player's hits is played as
his own. The impact events of the server are in the demo for everyone, and most of them say who hit whom:

- MG: EV_BULLET_HIT_FLESH, the target in eventParm, the shooter in otherEntityNum
- SG: EV_SHOTGUN, the shooter in otherEntityNum; the pellets are traced again (CG_ShotgunPatternDamage)
- rail: EV_RAILTRAIL, the shooter in clientNum; eventParm 255 on a body: the player at the end of it
- LG: EV_MISSILE_HIT with the LG, the target in otherEntityNum, no shooter: the one firing an LG whose
  aim passes closest to the hit
- missiles: EV_MISSILE_HIT, the target in otherEntityNum; the owner was in otherEntityNum while it flew

The splash on others is in no event. The hits on the recorder are known exactly from his playerstate
(CG_EyesHitsOnUs) and are left to it. The damage of an event hit is the weapon's usual one.

The watched player's hits: his hit sound. The hits on him: the damage frame from the shooter's side.
===========================================================================
*/

#include "cg_local.h"

#define DH_PAIN_KEEP     300      /* ms an event hit on the eyes covers his EV_PAIN */
#define DH_LG_RANGE      900.0f   /* LIGHTNING_RANGE 768 and some */
#define DH_LG_MISS       64.0f    /* the most the hit may be off the aim line */
#define DH_RAIL_REACH    48.0f    /* the end of a rail on a body: from his origin */

static int dh_painTime;           /* cg.time of the last event hit on the eyes */
static int dh_painClient = -1;
static int dh_missileOwner[MAX_GENTITIES];   /* + 1, 0 unknown */

/* origin, view angles, weapon and flags of a client as the demo shows him now; false if he is not in it */
static qboolean DH_Client(int client, vec3_t origin, vec3_t angles, int* weapon, int* eFlags, int* powerups)
{
	const centity_t* cent;

	if (client < 0 || client >= MAX_CLIENTS)
	{
		return qfalse;
	}
	if (client == cg.snap->ps.clientNum)
	{
		VectorCopy(cg.predictedPlayerEntity.lerpOrigin, origin);
		VectorCopy(cg.predictedPlayerState.viewangles, angles);
		*weapon   = cg.predictedPlayerState.weapon;
		*eFlags   = cg.predictedPlayerState.eFlags;
		*powerups = cg_entities[client].currentState.powerups;
		return cg.predictedPlayerState.stats[STAT_HEALTH] > 0 ? qtrue : qfalse;
	}
	cent = &cg_entities[client];
	if (!cent->currentValid || cent->currentState.eType != ET_PLAYER || (cent->currentState.eFlags & (EF_DEAD | EF_NODRAW)))
	{
		return qfalse;
	}
	VectorCopy(cent->lerpOrigin, origin);
	VectorCopy(cent->lerpAngles, angles);
	*weapon   = cent->currentState.weapon;
	*eFlags   = cent->currentState.eFlags;
	*powerups = cent->currentState.powerups;
	return qtrue;
}

static int DH_Damage(int weapon)
{
	switch (weapon)
	{
		case WP_MACHINEGUN:
			return cgs.hitscanDamageMg > 0 ? cgs.hitscanDamageMg : 7;
		case WP_LIGHTNING:
			return cgs.hitscanDamageLg > 0 ? cgs.hitscanDamageLg : 8;
		case WP_RAILGUN:
			return cgs.hitscanDamageRg > 0 ? cgs.hitscanDamageRg : 100;
		case WP_PLASMAGUN:
			return 20;
		case WP_GAUNTLET:
			return 50;
		default:
			return 100;
	}
}

void CG_DemoHit(int shooter, int target, int weapon, int damage)
{
	const int eyes = cg_demoEyesClient;
	vec3_t sOrg, tOrg, ang, dir;
	int w, f, pw;

	if (!CG_DEMO_EYES_ACTIVE() || target < 0 || target >= MAX_CLIENTS || target == shooter)
	{
		return;
	}
	if (damage <= 0)
	{
		damage = DH_Damage(weapon);
	}

	/* his hit; the ones on the recorder come exactly from the recorder's damage */
	if (shooter == eyes && target != cg.snap->ps.clientNum)
	{
		const qboolean haste = (cg_entities[eyes].currentState.powerups & (1 << PW_HASTE)) ? qtrue : qfalse;

		CG_PlayKillcamHitSound(weapon, haste, damage);
		return;
	}

	/* a hit on him: the frame from where it came */
	if (target == eyes)
	{
		int yawByte = 255, pitchByte = 255;

		if (DH_Client(shooter, sOrg, ang, &w, &f, &pw) && DH_Client(target, tOrg, ang, &w, &f, &pw))
		{
			VectorSubtract(tOrg, sOrg, dir);
			vectoangles(dir, ang);
			yawByte   = ((int)(ang[YAW] / 360.0f * 256.0f)) & 255;
			pitchByte = ((int)(ang[PITCH] / 360.0f * 256.0f)) & 255;
		}
		CG_DamageFeedback(yawByte, pitchByte, damage);
		dh_painTime   = cg.time;
		dh_painClient = eyes;
	}
}

/* EV_PAIN of the eyes: its flash only when no event hit on him came just before (splash, a fall) */
qboolean CG_DemoHitPainShown(int client)
{
	return client == dh_painClient && cg.time - dh_painTime >= 0 && cg.time - dh_painTime < DH_PAIN_KEEP ? qtrue : qfalse;
}

void CG_DemoHitLightning(int target, const vec3_t at)
{
	vec3_t org, ang, fwd, d;
	int i, w, f, pw, best = -1;
	float bestMiss = DH_LG_MISS;

	if (!CG_DEMO_EYES_ACTIVE())
	{
		return;
	}
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		float along, miss;

		if (i == target || !DH_Client(i, org, ang, &w, &f, &pw) || w != WP_LIGHTNING || !(f & EF_FIRING))
		{
			continue;
		}
		org[2] += DEFAULT_VIEWHEIGHT;
		AngleVectors(ang, fwd, NULL, NULL);
		VectorSubtract(at, org, d);
		along = DotProduct(d, fwd);
		if (along < 0.0f || along > DH_LG_RANGE)
		{
			continue;
		}
		VectorMA(d, -along, fwd, d);
		miss = VectorLength(d);
		if (miss < bestMiss)
		{
			bestMiss = miss;
			best = i;
		}
	}
	CG_DemoHit(best, target, WP_LIGHTNING, 0);
}

void CG_DemoHitRail(int shooter, const vec3_t end)
{
	vec3_t org, ang;
	int i, w, f, pw, best = -1;
	float bestDist = DH_RAIL_REACH;

	if (!CG_DEMO_EYES_ACTIVE())
	{
		return;
	}
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		float dist;

		if (i == shooter || !DH_Client(i, org, ang, &w, &f, &pw))
		{
			continue;
		}
		/* the middle of his box */
		org[2] += 8.0f;
		dist = Distance(org, end);
		if (dist < bestDist)
		{
			bestDist = dist;
			best = i;
		}
	}
	if (best >= 0)
	{
		CG_DemoHit(shooter, best, WP_RAILGUN, 0);
	}
}

void CG_DemoHitShotgun(const entityState_t* es)
{
	int damage[MAX_CLIENTS];
	int i;
	float quad = 1.0f;

	if (!CG_DEMO_EYES_ACTIVE() || es->otherEntityNum < 0 || es->otherEntityNum >= MAX_CLIENTS)
	{
		return;
	}
	if (cg_entities[es->otherEntityNum].currentState.powerups & (1 << PW_QUAD))
	{
		quad = 3.0f;
	}
	memset(damage, 0, sizeof(damage));
	CG_ShotgunPatternDamage((float*)es->pos.trBase, (float*)es->origin2, es->eventParm, es->otherEntityNum, quad, damage);
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		if (damage[i] > 0)
		{
			CG_DemoHit(es->otherEntityNum, i, WP_SHOTGUN, damage[i]);
		}
	}
}

/* a missile in flight: its owner, for the hit when it lands */
void CG_DemoHitMissileSeen(const entityState_t* es)
{
	if (cg.demoPlayback && es->number >= 0 && es->number < MAX_GENTITIES && es->otherEntityNum >= 0 && es->otherEntityNum < MAX_CLIENTS)
	{
		dh_missileOwner[es->number] = es->otherEntityNum + 1;
	}
}

void CG_DemoHitMissile(const entityState_t* es)
{
	int owner = -1;

	if (es->number >= 0 && es->number < MAX_GENTITIES)
	{
		owner = dh_missileOwner[es->number] - 1;
		dh_missileOwner[es->number] = 0;
	}
	CG_DemoHit(owner, es->otherEntityNum, es->weapon, 0);
}
