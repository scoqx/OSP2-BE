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

// cg_localents.c -- every frame, generate renderer commands for locally
// processed entities, like smoke puffs, gibs, shells, etc.

#include "cg_local.h"

#define MAX_LOCAL_ENTITIES  512
localEntity_t   cg_localEntities[MAX_LOCAL_ENTITIES];
localEntity_t   cg_activeLocalEntities;     // double linked list
localEntity_t*   cg_freeLocalEntities;      // single linked list

/*
===================
CG_InitLocalEntities

This is called at startup and for tournement restarts
===================
*/
void    CG_InitLocalEntities(void)
{
	int     i;

	memset(cg_localEntities, 0, sizeof(cg_localEntities));
	cg_activeLocalEntities.next = &cg_activeLocalEntities;
	cg_activeLocalEntities.prev = &cg_activeLocalEntities;
	cg_freeLocalEntities = cg_localEntities;
	for (i = 0 ; i < MAX_LOCAL_ENTITIES - 1 ; i++)
	{
		cg_localEntities[i].next = &cg_localEntities[i + 1];
	}
}


/*
==================
CG_FreeLocalEntity
==================
*/
void CG_FreeLocalEntity(localEntity_t* le)
{
	if (!le->prev)
	{
		CG_Error("CG_FreeLocalEntity: not active");
		return;
	}

	// remove from the doubly linked active list
	le->prev->next = le->next;
	le->next->prev = le->prev;

	// the free list is only singly linked
	le->next = cg_freeLocalEntities;
	cg_freeLocalEntities = le;
}

/*
===================
CG_AllocLocalEntity

Will allways succeed, even if it requires freeing an old active entity
===================
*/
localEntity_t*   CG_AllocLocalEntity(void)
{
	localEntity_t*   le;

	if (!cg_freeLocalEntities)
	{
		// no free entities, so free the one at the end of the chain
		// remove the oldest active entity
		CG_FreeLocalEntity(cg_activeLocalEntities.prev);
	}

	le = cg_freeLocalEntities;
	cg_freeLocalEntities = cg_freeLocalEntities->next;

	memset(le, 0, sizeof(*le));

	/* link into the active list */
	le->next = cg_activeLocalEntities.next;
	le->prev = &cg_activeLocalEntities;
	cg_activeLocalEntities.next->prev = le;
	cg_activeLocalEntities.next = le;
	return le;
}


/*
====================================================================================

FRAGMENT PROCESSING

A fragment localentity interacts with the environment in some way (hitting walls),
or generates more localentities along a trail.

====================================================================================
*/

/*
================
CG_BloodTrail

Leave expanding blood puffs behind gibs
================
*/
void CG_BloodTrail(localEntity_t* le)
{
	int     t;
	int     t2;
	int     step;
	vec3_t  newOrigin;
	localEntity_t*   blood;

	step = CG_GibsBloodTrailStep(le);
	t = step * ((cg.time - cg.frametime + step) / step);
	t2 = step * (cg.time / step);

	for (; t <= t2; t += step)
	{
		vec4_t bloodColor;
		qhandle_t trailShader;
		float radius = 20.0f;

		BG_EvaluateTrajectory(&le->pos, t, newOrigin);

		if (le->refEntity.customShader == cgs.media.freezeShader)
		{
			Vector4Set(bloodColor, 1.0f, 1.0f, 1.0f, 1.0f);
			trailShader = cgs.media.frozenGibTrailShader;
			radius = 10.0f;
		}
		else
		{
			CG_GetBloodColor(bloodColor);
			if (cg_oldBlood.integer)
				trailShader = cgs.media.bloodTrailShaderOld;
			else
				trailShader = (rand() & 1) ? cgs.media.bloodTrailShader : cgs.media.bloodTrailShader2;
		}

		blood = CG_SmokePuff(newOrigin, vec3_origin,
		                     radius,
		                     bloodColor[0], bloodColor[1], bloodColor[2], bloodColor[3],
		                     2000,     // trailTime
		                     t,        // startTime
		                     0,        // fadeInTime
		                     0,        // flags
		                     trailShader);
		CG_GibsBloodPuff(blood, le, t);
	}
}


/*
================
CG_FragmentBounceMark
================
*/
void CG_FragmentBounceMark(localEntity_t* le, trace_t* trace)
{
	int radius, i;

	if (!cg_gibs.integer) return;

	if (le->leMarkType == LEMT_BLOOD)
	{
		// more gibs and blood
		if (cg_gibs.integer == 2)
		{
			for (i = 0; i < 4; i++)
			{
				vec3_t offset;
				VectorCopy(trace->endpos, offset);
				offset[0] += crandom() * 16;
				offset[1] += crandom() * 16;
				offset[2] += crandom() * 4;

				radius = 32 + (rand() & 63);

				if (le->refEntity.customShader == cgs.media.freezeShader)
				{
					CG_ImpactMark(cgs.media.freezeMarkShader, offset, trace->plane.normal, random() * 360,
					              1, 1, 1, 1, qtrue, radius, qfalse, qfalse);
				}
				else
				{
					vec4_t bloodColor;

					CG_GetBloodColor(bloodColor);
					CG_ImpactMark(cg_oldBlood.integer ? cgs.media.bloodMarkShaderOld : cgs.media.bloodMarkShader, offset, trace->plane.normal, random() * 360,
					              bloodColor[0], bloodColor[1], bloodColor[2], bloodColor[3],
					              qtrue, radius, qfalse, qfalse);
				}
			}
		}
		else
		{
			// default
			radius = 16 + (rand() & 31);
			if (le->refEntity.customShader == cgs.media.freezeShader)
			{
				CG_ImpactMark(cgs.media.freezeMarkShader, trace->endpos, trace->plane.normal, random() * 360,
				              1, 1, 1, 1, qtrue, radius, qfalse, qfalse);
			}
			else
			{
				vec4_t bloodColor;

				CG_GetBloodColor(bloodColor);
				CG_ImpactMark(cg_oldBlood.integer ? cgs.media.bloodMarkShaderOld : cgs.media.bloodMarkShader, trace->endpos, trace->plane.normal, random() * 360,
				              bloodColor[0], bloodColor[1], bloodColor[2], bloodColor[3],
				              qtrue, radius, qfalse, qfalse);
			}
		}
	}
	else if (le->leMarkType == LEMT_BURN)
	{
		radius = 8 + (rand() & 15);
		CG_ImpactMark(cgs.media.burnMarkShader, trace->endpos, trace->plane.normal, random() * 360,
		              1, 1, 1, 1, qtrue, radius, qfalse, qfalse);
	}

	le->leMarkType = LEMT_NONE;
}


/*
================
CG_FragmentBounceSound
================
*/
void CG_FragmentBounceSound(localEntity_t* le, trace_t* trace)
{
	if (le->leBounceSoundType == LEBS_BLOOD)
	{
		// half the gibs will make splat sounds
		if (rand() & 1)
		{
			int r = rand() & 3;
			sfxHandle_t s;

			if (r == 0)
			{
				s = cgs.media.gibBounce1Sound;
			}
			else if (r == 1)
			{
				s = cgs.media.gibBounce2Sound;
			}
			else
			{
				s = cgs.media.gibBounce3Sound;
			}
			trap_S_StartSound(trace->endpos, ENTITYNUM_WORLD, CHAN_AUTO, s);
		}
	}
	else if (le->leBounceSoundType == LEBS_BRASS)
	{

	}

	// don't allow a fragment to make multiple bounce sounds,
	// or it gets too noisy as they settle
	le->leBounceSoundType = LEBS_NONE;
}


/*
================
CG_ReflectVelocity
================
*/
void CG_ReflectVelocity(localEntity_t* le, trace_t* trace)
{
	vec3_t  velocity;
	float   dot;
	int     hitTime;

	// reflect the velocity on the trace plane
	hitTime = cg.time - cg.frametime + cg.frametime * trace->fraction;
	BG_EvaluateTrajectoryDelta(&le->pos, hitTime, velocity);
	dot = DotProduct(velocity, trace->plane.normal);
	VectorMA(velocity, -2 * dot, trace->plane.normal, le->pos.trDelta);

	VectorScale(le->pos.trDelta, le->bounceFactor, le->pos.trDelta);

	VectorCopy(trace->endpos, le->pos.trBase);
	le->pos.trTime = cg.time;


	// check for stop, making sure that even on low FPS systems it doesn't bobble
	if (trace->allsolid ||
	        (trace->plane.normal[2] > 0 &&
	         (le->pos.trDelta[2] < 40 || le->pos.trDelta[2] < -cg.frametime * le->pos.trDelta[2])))
	{
		le->pos.trType = TR_STATIONARY;
	}
	else
	{

	}
}
void CG_AddFragmentHideFrozen(localEntity_t* le)
{
	qhandle_t customShader = le->refEntity.customShader;

	if (customShader == cgs.media.frozenShader || customShader == cgs.media.frozenNewShader
	        || customShader == cgs.media.frozenNewShader2)
	{
		le->refEntity.customShader = 0;
		trap_R_AddRefEntityToScene(&le->refEntity);
		le->refEntity.customShader = customShader;
	}
}

static void CG_AddFragmentToScene(localEntity_t* le)
{
	CG_ApplyBrightBrassIfNeeded(le);
	if (cgs.osp.gameTypeFreeze)
	{
		CG_AddFragmentHideFrozen(le);
	}
	trap_R_AddRefEntityToScene(&le->refEntity);
}

/*
================
CG_AddFragment
================
*/
void CG_AddFragment(localEntity_t* le)
{
	vec3_t  newOrigin;
	trace_t trace;

	if (le->pos.trType == TR_STATIONARY)
	{
		// sink into the ground if near the removal time
		int     t;
		float   oldZ;

		t = le->endTime - cg.time;
		if (t < SINK_TIME)
		{
			// we must use an explicit lighting origin, otherwise the
			// lighting would be lost as soon as the origin went
			// into the ground
			VectorCopy(le->refEntity.origin, le->refEntity.lightingOrigin);
			le->refEntity.renderfx |= RF_LIGHTING_ORIGIN;
			oldZ = le->refEntity.origin[2];
			le->refEntity.origin[2] -= 16 * (1.0 - (float)t / SINK_TIME);
			CG_AddFragmentToScene(le);
			le->refEntity.origin[2] = oldZ;
		}
		else
		{
			CG_AddFragmentToScene(le);
		}

		return;
	}

	// calculate new position
	BG_EvaluateTrajectory(&le->pos, cg.time, newOrigin);

	// trace a line from previous position to new position
	CG_Trace(&trace, le->refEntity.origin, NULL, NULL, newOrigin, -1, CONTENTS_SOLID);
	if (trace.fraction == 1.0)
	{
		// still in free fall
		VectorCopy(newOrigin, le->refEntity.origin);

		if (le->leFlags & LEF_TUMBLE)
		{
			vec3_t angles;

			BG_EvaluateTrajectory(&le->angles, cg.time, angles);
			AnglesToAxis(angles, le->refEntity.axis);
		}

		CG_AddFragmentToScene(le);

		// add a blood trail
		if (cg_gibs.integer && le->leBounceSoundType == LEBS_BLOOD)
		{
			CG_BloodTrail(le);
		}

		return;
	}

	// if it is in a nodrop zone, remove it
	// this keeps gibs from waiting at the bottom of pits of death
	// and floating levels
	if (trap_CM_PointContents(trace.endpos, 0) & CONTENTS_NODROP)
	{
		CG_FreeLocalEntity(le);
		return;
	}

	// leave a mark
	CG_GibsBounceMark(le, &trace);

	// do a bouncy sound
	CG_FragmentBounceSound(le, &trace);

	// reflect the velocity on the trace plane
	CG_ReflectVelocity(le, &trace);

	CG_AddFragmentToScene(le);
}

/*
=====================================================================

TRIVIAL LOCAL ENTITIES

These only do simple scaling or modulation before passing to the renderer
=====================================================================
*/

/*
====================
CG_AddFadeRGB
====================
*/
void CG_AddFadeRGB(localEntity_t* le)
{
	refEntity_t* re;
	float c;

	re = &le->refEntity;

	c = (le->endTime - cg.time) * le->lifeRate;
	c *= 0xff;

	re->shaderRGBA[0] = le->color[0] * c;
	re->shaderRGBA[1] = le->color[1] * c;
	re->shaderRGBA[2] = le->color[2] * c;
	re->shaderRGBA[3] = le->color[3] * c;

	trap_R_AddRefEntityToScene(re);
}

/*
====================
CG_AddFadeRGBSin - rail overlay (cosine fade)
====================
*/
void CG_AddFadeRGBSin(localEntity_t* le)
{
	refEntity_t* re;
	float c;

	re = &le->refEntity;
	c = 1.0f - (float)(le->endTime - cg.time) / (float)(le->endTime - le->startTime);
	c = (cos(c * (float)M_PI) + 1.0f) * 0.5f;
	c *= 0xff;
	re->shaderRGBA[0] = (byte)(le->color[0] * c);
	re->shaderRGBA[1] = (byte)(le->color[1] * c);
	re->shaderRGBA[2] = (byte)(le->color[2] * c);
	re->shaderRGBA[3] = (byte)(le->color[3] * c);
	trap_R_AddRefEntityToScene(re);
}

#define RAIL3_EXPAND_DIAMETER 12
/*
====================
CG_AddRailtube - rail spiral tubes (altRail 3)
====================
*/
void CG_AddRailtube(localEntity_t* le)
{
	refEntity_t* re;
	float f, c;

	re = &le->refEntity;
	f = (le->endTime - cg.time) * le->lifeRate;
	c = f * 0xff;
	re->shaderRGBA[0] = (byte)(le->color[0] * c);
	re->shaderRGBA[1] = (byte)(le->color[1] * c);
	re->shaderRGBA[2] = (byte)(le->color[2] * c);
	re->shaderRGBA[3] = (byte)(le->color[3] * c);
	VectorNormalize(re->axis[1]);
	VectorNormalize(re->axis[2]);
	f = 1.0f - f;
	VectorScale(re->axis[1], f * RAIL3_EXPAND_DIAMETER + cg_railRingsRadius.value * 2, re->axis[1]);
	VectorScale(re->axis[2], f * RAIL3_EXPAND_DIAMETER + cg_railRingsRadius.value * 2, re->axis[2]);
	trap_R_AddRefEntityToScene(re);
}

/*
==================
CG_AddMoveScaleFade
==================
*/
#define LE_FADE_UPDATE_MS 16
/* Held for LE_FADE_UPDATE_MS, so only what is well out of view is skipped: a fast turn must not show it late */
#define LE_CULL_MARGIN 128.0f

static void CG_AddMoveScaleFade(localEntity_t* le)
{
	qboolean    updated;
	refEntity_t* re;
	float       c;
	vec3_t      delta;
	int         left;

	re = &le->refEntity;

	/* Fade and size change slowly, and there can be hundreds of these. Time going back means a killcam. */
	left = le->fadeUpdateTime - cg.time;
	updated = left <= 0 || left > LE_FADE_UPDATE_MS + 7;
	if (!updated && le->viewHidden)
	{
		return;
	}
	if (updated)
	{
		/* Spread over the frames: puffs made together must not update together */
		le->fadeUpdateTime = cg.time + LE_FADE_UPDATE_MS + ((int)(le - cg_localEntities) & 7);

		if (le->fadeInTime > le->startTime && cg.time < le->fadeInTime)
		{
			// fade / grow time
			c = 1.0 - (float)(le->fadeInTime - cg.time) / (le->fadeInTime - le->startTime);
		}
		else
		{
			// fade / grow time
			c = (le->endTime - cg.time) * le->lifeRate;
		}

		re->shaderRGBA[3] = 0xff * c * le->color[3];

		if (le->leFlags & LEF_FADE_RGB)
		{
			re->shaderRGBA[0] = (byte)(0xff * c * le->color[0]);
			re->shaderRGBA[1] = (byte)(0xff * c * le->color[1]);
			re->shaderRGBA[2] = (byte)(0xff * c * le->color[2]);
		}

		if (!(le->leFlags & LEF_PUFF_DONT_SCALE))
		{
			re->radius = le->radius * (1.0 - c) + 8;
		}
	}

	/* Smoke trails and static rail rings do not move, and there can be hundreds of them. */
	if (le->pos.trType == TR_LINEAR && !le->pos.trDelta[0] && !le->pos.trDelta[1] && !le->pos.trDelta[2])
	{
		VectorCopy(le->pos.trBase, re->origin);
	}
	else
	{
		BG_EvaluateTrajectory(&le->pos, cg.time, re->origin);
	}
	if (le->leFlags & LEF_MOVE_OLDORIGIN)
		BG_EvaluateTrajectory(&le->pos2, cg.time, re->oldorigin);

	// if the view would be "inside" the sprite, kill the sprite
	// so it doesn't add too much overdraw
	VectorSubtract(re->origin, cg.refdef.vieworg, delta);
	if (DotProduct(delta, delta) < le->radius * le->radius)
	{
		CG_FreeLocalEntity(le);
		return;
	}

	/* The renderer does not cull sprites. The puff lives on as usual and shows when the view comes back. */
	if (updated)
	{
		le->viewHidden = re->reType == RT_SPRITE && CG_ViewCullAllowed() &&
		                 CG_SPHERE_OUT_OF_VIEW(re->origin, re->radius + LE_CULL_MARGIN);
	}
	if (le->viewHidden)
	{
		return;
	}

	trap_R_AddRefEntityToScene(re);
}


/*
===================
CG_AddScaleFade

For rocket smokes that hang in place, fade out, and are
removed if the view passes through them.
There are often many of these, so it needs to be simple.
===================
*/
static void CG_AddScaleFade(localEntity_t* le)
{
	refEntity_t* re;
	float       c;
	vec3_t      delta;
	float       len;

	re = &le->refEntity;

	// fade / grow time
	c = (le->endTime - cg.time) * le->lifeRate;

	re->shaderRGBA[3] = 0xff * c * le->color[3];
	re->radius = le->radius * (1.0 - c) + 8;

	// if the view would be "inside" the sprite, kill the sprite
	// so it doesn't add too much overdraw
	VectorSubtract(re->origin, cg.refdef.vieworg, delta);
	len = VectorLength(delta);
	if (len < le->radius)
	{
		CG_FreeLocalEntity(le);
		return;
	}

	trap_R_AddRefEntityToScene(re);
}


/*
=================
CG_AddFallScaleFade

This is just an optimized CG_AddMoveScaleFade
For blood mists that drift down, fade out, and are
removed if the view passes through them.
There are often 100+ of these, so it needs to be simple.
=================
*/
static void CG_AddFallScaleFade(localEntity_t* le)
{
	refEntity_t* re;
	float       c;
	vec3_t      delta;
	float       len;

	re = &le->refEntity;

	// fade time
	c = (le->endTime - cg.time) * le->lifeRate;

	re->shaderRGBA[3] = 0xff * c * le->color[3];

	re->origin[2] = le->pos.trBase[2] - (1.0 - c) * le->pos.trDelta[2];

	re->radius = le->radius * (1.0 - c) +
	             (cgs.media.frozenGibTrailShader && re->customShader == cgs.media.frozenGibTrailShader ? 8.0f : 16.0f);

	// if the view would be "inside" the sprite, kill the sprite
	// so it doesn't add too much overdraw
	VectorSubtract(re->origin, cg.refdef.vieworg, delta);
	len = VectorLength(delta);
	if (len < le->radius)
	{
		CG_FreeLocalEntity(le);
		return;
	}

	trap_R_AddRefEntityToScene(re);
}



/*
================
CG_AddExplosion
================
*/
static void CG_AddExplosion(localEntity_t* ex)
{
	refEntity_t* ent;

	ent = &ex->refEntity;

	// add the entity
	trap_R_AddRefEntityToScene(ent);

	// add the dlight
	if (ex->light)
	{
		float       light;

		light = (float)(cg.time - ex->startTime) / (ex->endTime - ex->startTime);
		if (light < 0.5)
		{
			light = 1.0;
		}
		else
		{
			light = 1.0 - (light - 0.5) * 2;
		}
		light = ex->light * light;
		CG_AddLightToScene(ent->origin, light, ex->lightColor[0], ex->lightColor[1], ex->lightColor[2]);
	}
}

/*
================
CG_AddSpriteExplosion
================
*/
static void CG_AddSpriteExplosion(localEntity_t* le)
{
	refEntity_t re;
	float c;

	re = le->refEntity;

	c = (le->endTime - cg.time) / (float)(le->endTime - le->startTime);
	if (c > 1)
	{
		c = 1.0;    // can happen during connection problems
	}

	re.shaderRGBA[0] = 0xff;
	re.shaderRGBA[1] = 0xff;
	re.shaderRGBA[2] = 0xff;
	re.shaderRGBA[3] = 0xff * c * 0.33;

	re.reType = RT_SPRITE;
	re.radius = 42 * (1.0 - c) + 30;

	trap_R_AddRefEntityToScene(&re);

	// add the dlight
	if (le->light)
	{
		float       light;

		light = (float)(cg.time - le->startTime) / (le->endTime - le->startTime);
		if (light < 0.5)
		{
			light = 1.0;
		}
		else
		{
			light = 1.0 - (light - 0.5) * 2;
		}
		light = le->light * light;
		CG_AddLightToScene(re.origin, light, le->lightColor[0], le->lightColor[1], le->lightColor[2]);
	}
}

/*
===================
CG_AddScorePlum
===================
*/
#define NUMBER_SIZE     8
#define MAX_PLUM_DIGITS 10

void CG_AddScorePlum(localEntity_t* le)
{
	refEntity_t* re;
	vec3_t      origin, delta, dir, vec, up = {0, 0, 1};
	float       c, len;
	int         i, score, digits[10], numdigits, negative;

	re = &le->refEntity;

	c = (le->endTime - cg.time) * le->lifeRate;

	score = le->radius;
	if (score < 0)
	{
		re->shaderRGBA[0] = 0xff;
		re->shaderRGBA[1] = 0x11;
		re->shaderRGBA[2] = 0x11;
	}
	else
	{
		re->shaderRGBA[0] = 0xff;
		re->shaderRGBA[1] = 0xff;
		re->shaderRGBA[2] = 0xff;
		if (score >= 50)
		{
			re->shaderRGBA[1] = 0;
		}
		else if (score >= 20)
		{
			re->shaderRGBA[0] = re->shaderRGBA[1] = 0;
		}
		else if (score >= 10)
		{
			re->shaderRGBA[2] = 0;
		}
		else if (score >= 2)
		{
			re->shaderRGBA[0] = re->shaderRGBA[2] = 0;
		}

	}
	if (c < 0.25)
		re->shaderRGBA[3] = 0xff * 4 * c;
	else
		re->shaderRGBA[3] = 0xff;

	re->radius = NUMBER_SIZE / 2;

	VectorCopy(le->pos.trBase, origin);
	origin[2] += 110 - c * 100;

	VectorSubtract(cg.refdef.vieworg, origin, dir);
	CrossProduct(dir, up, vec);
	VectorNormalize(vec);

	VectorMA(origin, -10 + 20 * sin(c * 2 * M_PI), vec, origin);

	// if the view would be "inside" the sprite, kill the sprite
	// so it doesn't add too much overdraw
	VectorSubtract(origin, cg.refdef.vieworg, delta);
	len = VectorLength(delta);
	if (len < 20)
	{
		CG_FreeLocalEntity(le);
		return;
	}

	negative = qfalse;
	if (score < 0)
	{
		negative = qtrue;
		score = -score;
	}

	for (numdigits = 0; !(numdigits && !score); numdigits++)
	{
		digits[numdigits] = score % 10;
		score = score / 10;
	}

	if (negative)
	{
		digits[numdigits] = 10;
		numdigits++;
	}

	for (i = 0; i < numdigits; i++)
	{
		VectorMA(origin, (float)(((float) numdigits / 2) - i) * NUMBER_SIZE, vec, re->origin);
		re->customShader = cgs.media.numberShaders[digits[numdigits - 1 - i]];
		trap_R_AddRefEntityToScene(re);
	}
}

/* cg_damagePlumsColor: the color of small hits, and where the colors of bigger ones start from */
vec4_t cg_damagePlumsBaseColor = { 1.0f, 1.0f, 1.0f, 1.0f };

static void CG_DamagePlumSetBaseColor(refEntity_t* re)
{
	re->shaderRGBA[0] = (byte)(cg_damagePlumsBaseColor[0] * 255.0f);
	re->shaderRGBA[1] = (byte)(cg_damagePlumsBaseColor[1] * 255.0f);
	re->shaderRGBA[2] = (byte)(cg_damagePlumsBaseColor[2] * 255.0f);
}

static void CG_DamagePlumSetColor(int colorDamage, refEntity_t* re)
{
	float t;
	float r;
	float g;
	float b;
	float pulse;
	int   ir;
	int   ig;
	int   ib;

	if (colorDamage < 25)
	{
		CG_DamagePlumSetBaseColor(re);
		return;
	}

	if (colorDamage < 50)
	{
		const float* base = cg_damagePlumsBaseColor;

		t = (float)(colorDamage - 25) * (1.0f / 25.0f);
		r = base[0] * 255.0f + t * (255.0f - base[0] * 255.0f);
		g = base[1] * 255.0f + t * (255.0f - base[1] * 255.0f);
		b = base[2] * 255.0f + t * (80.0f - base[2] * 255.0f);
	}
	else if (colorDamage < 75)
	{
		t = (float)(colorDamage - 50) * (1.0f / 25.0f);
		r = 255.0f;
		g = 255.0f + t * (178.0f - 255.0f);
		b = 80.0f;
	}
	else if (colorDamage <= 100)
	{
		t = (float)(colorDamage - 75) * (1.0f / 25.0f);
		r = 255.0f;
		g = 178.0f + t * (80.0f - 178.0f);
		b = 80.0f;
	}
	else
	{
		r = 255.0f;
		g = 80.0f;
		if (colorDamage <= 120)
		{
			b = 80.0f;
		}
		else if (colorDamage >= 250)
		{
			t = 1.0f;
			b = 255.0f;
			pulse = sin((float)cg.time * 0.004f);
			b += pulse * 28.0f;
		}
		else
		{
			t = (float)(colorDamage - 120) * (1.0f / 130.0f);
			b = 80.0f + t * 175.0f;
			pulse = sin((float)cg.time * 0.004f);
			b += pulse * 28.0f * t;
		}
	}

	ir = (int)r;
	ig = (int)g;
	ib = (int)b;
	if (ir < 0)
	{
		ir = 0;
	}
	else if (ir > 255)
	{
		ir = 255;
	}
	if (ig < 0)
	{
		ig = 0;
	}
	else if (ig > 255)
	{
		ig = 255;
	}
	if (ib < 0)
	{
		ib = 0;
	}
	else if (ib > 255)
	{
		ib = 255;
	}

	re->shaderRGBA[0] = (byte)ir;
	re->shaderRGBA[1] = (byte)ig;
	re->shaderRGBA[2] = (byte)ib;
}

/*
===================
CG_DamagePlumFovSizeScale

RF_FIRST_PERSON sprites grow on screen when FOV shrinks (zoom). Scale world size
so plums stay near the size they have at the normal (unzoomed) FOV.
===================
*/
static float CG_DamagePlumFovSizeScale(void)
{
	float baseFov;
	float hfovRender;
	float hfovBase;

	if (cg.predictedPlayerState.pm_type == PM_INTERMISSION)
	{
		return 1.0f;
	}

	if (cgs.dmflags & DF_FIXED_FOV)
	{
		baseFov = 90.0f;
	}
	else
	{
		baseFov = cg_fov.value;
		if (baseFov < 1.0f)
		{
			baseFov = 1.0f;
		}
		else if (baseFov > 160.0f)
		{
			baseFov = 160.0f;
		}
	}

	hfovRender = cg.refdef.fov_x * (float)M_PI / 360.0f;
	hfovBase = CG_AdjustViewFov(baseFov) * (float)M_PI / 360.0f;

	return tan(hfovRender) / tan(hfovBase);
}

void CG_AddDamagePlum(localEntity_t* le)
{
	refEntity_t* re;
	vec3_t      origin, dir, vec, up = {0, 0, 1};
	int         i, damage, digits[MAX_PLUM_DIGITS], numdigits, negative;
	float deltaTime;
	float size;

	re = &le->refEntity;

	damage = le->radius;
	{
		int colorDamage;

		colorDamage = damage;
		if (colorDamage < 0)
		{
			colorDamage = -colorDamage;
		}

		if (cg_damagePlums.integer & CG_DAMAGEPLUMS_NOCOLOR)
		{
			CG_DamagePlumSetBaseColor(re);
		}
		else
		{
			CG_DamagePlumSetColor(colorDamage, re);
		}
	}

	deltaTime = (cg.time - le->startTime) * 0.001f;
	if (deltaTime >= 0.9f)
	{
		float fade;

		fade = (1.2f - deltaTime) * (1.0f / 0.3f);
		if (fade < 0.0f)
		{
			fade = 0.0f;
		}
		re->shaderRGBA[3] = (byte)(0xff * fade);
	}
	else
	{
		re->shaderRGBA[3] = 0xff;
	}

	size = cg_damagePlumSize.value * 0.03f;
	size *= CG_DamagePlumFovSizeScale();
	re->radius = size * 0.5f;

	if (CG_ComputeHudBorderWorldPos(le->pos.trBase, re->radius, CG_DAMAGE_PLUM_BORDER_POS_SCALE, origin))
	{
		CG_DrawDamagePlumDigitsHorizontal(origin, (int)le->radius, re->shaderRGBA, size);
		return;
	}

	VectorCopy(le->pos.trBase, origin);

	origin[2] += 4.0f;

	VectorSubtract(cg.refdef.vieworg, origin, dir);
	CrossProduct(dir, up, vec);
	VectorNormalize(vec);
	VectorNormalize(dir);
	VectorMA(cg.refdef.vieworg, -8, dir, origin);

	{
		float riseT;

		riseT = deltaTime / 3.2f;
		if (riseT > 1.0f)
		{
			riseT = 1.0f;
		}
		origin[2] += 2.0f * riseT;
	}

	negative = qfalse;
	if (damage < 0)
	{
		negative = qtrue;
		damage = -damage;
	}

	for (numdigits = 0; !(numdigits && !damage) && numdigits < MAX_PLUM_DIGITS - 1; numdigits++)
	{
		digits[numdigits] = damage % 10;
		damage = damage / 10;
	}

	if (negative)
	{
		digits[numdigits] = 10;
		numdigits++;
	}

	for (i = 0; i < numdigits; i++)
	{
		VectorMA(origin, ((float)numdigits / 2.0 - 0.5 - (float) i) * size, vec, re->origin);
		re->customShader = cgs.media.numberShaders[digits[numdigits - 1 - i]];
		trap_R_AddRefEntityToScene(re);
	}
}


//==============================================================================

/*
===================
CG_AddLocalEntities

===================
*/
void CG_AddLocalEntities(void)
{
	localEntity_t*   le, * next;

	// walk the list backwards, so any new local entities generated
	// (trails, marks, etc) will be present this frame
	le = cg_activeLocalEntities.prev;
	for (; le != &cg_activeLocalEntities ; le = next)
	{
		// grab next now, so if the local entity is freed we
		// still have it
		next = le->prev;

		if (cg.time >= le->endTime)
		{
			CG_FreeLocalEntity(le);
			continue;
		}
		switch (le->leType)
		{
			default:
				CG_Error("Bad leType: %i", le->leType);
				break;

			case LE_MARK:
				break;

			case LE_SPRITE_EXPLOSION:
				CG_AddSpriteExplosion(le);
				break;

			case LE_EXPLOSION:
				CG_AddExplosion(le);
				break;

			case LE_FRAGMENT:           // gibs and brass
				CG_AddFragment(le);
				break;

			case LE_MOVE_SCALE_FADE:        // water bubbles
				CG_AddMoveScaleFade(le);
				break;

			case LE_FADE_RGB:               // teleporters, railtrails
				CG_AddFadeRGB(le);
				break;

			case LE_FADE_RGB_SIN:           // rail overlay
				CG_AddFadeRGBSin(le);
				break;

			case LE_RAILTUBE:               // rail spiral tubes (altRail 3)
				CG_AddRailtube(le);
				break;

			case LE_FALL_SCALE_FADE: // gib blood trails
				CG_AddFallScaleFade(le);
				break;

			case LE_BLOOD_PUFF:      // gib blood trails in flight
				CG_AddBloodPuff(le);
				break;

			case LE_BLOOD_JET:       // a drop of blood a hit knocks out of a body
				CG_AddBloodJet(le);
				break;

			case LE_SCALE_FADE:     // rocket trails
				CG_AddScaleFade(le);
				break;

			case LE_SCOREPLUM:
				CG_AddScorePlum(le);
				break;

			case LE_DAMAGEPLUM:
				CG_AddDamagePlum(le);
				break;

			case LE_RAIL_EFFECT:
				CG_AddRailEffect(le);
				break;

		}
	}
}
