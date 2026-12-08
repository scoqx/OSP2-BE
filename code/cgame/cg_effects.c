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
// cg_effects.c -- these functions generate localentities, usually as a result
// of event processing

#include "cg_local.h"
#include "superhud/superhud.h"


/*
==================
CG_BubbleTrail

Bullets shot underwater
==================
*/
void CG_BubbleTrail(vec3_t start, vec3_t end, float spacing)
{
	vec3_t      move;
	vec3_t      vec;
	float       len;
	int         i;

	if (cg_noProjectileTrail.integer || !cg_bubbleTrail.integer)
	{
		return;
	}
	VectorCopy(start, move);
	VectorSubtract(end, start, vec);
	len = VectorNormalize(vec);

	// advance a random amount first
	i = rand() % (int)spacing;
	VectorMA(move, i, vec, move);

	VectorScale(vec, spacing, vec);

	for (; i < len; i += spacing)
	{
		localEntity_t*   le;
		refEntity_t*     re;

		le = CG_AllocLocalEntity();
		le->leFlags = LEF_PUFF_DONT_SCALE;
		le->leType = LE_MOVE_SCALE_FADE;
		le->startTime = cg.time;
		le->endTime = cg.time + 1000 + random() * 250;
		le->lifeRate = 1.0 / (le->endTime - le->startTime);

		re = &le->refEntity;
		re->shaderTime = cg.time / 1000.0f;

		re->reType = RT_SPRITE;
		re->rotation = 0;
		re->radius = 3;
		re->customShader = cgs.media.waterBubbleShader;
		re->shaderRGBA[0] = 0xff;
		re->shaderRGBA[1] = 0xff;
		re->shaderRGBA[2] = 0xff;
		re->shaderRGBA[3] = 0xff;

		le->color[3] = 1.0;

		le->pos.trType = TR_LINEAR;
		le->pos.trTime = cg.time;
		VectorCopy(move, le->pos.trBase);
		le->pos.trDelta[0] = crandom() * 5;
		le->pos.trDelta[1] = crandom() * 5;
		le->pos.trDelta[2] = crandom() * 5 + 6;

		VectorAdd(move, vec, move);
	}
}

/*
=====================
CG_SmokePuff

Adds a smoke puff or blood trail localEntity.
=====================
*/
localEntity_t* CG_SmokePuff(const vec3_t p, const vec3_t vel,
                            float radius,
                            float r, float g, float b, float a,
                            float duration,
                            int startTime,
                            int fadeInTime,
                            int leFlags,
                            qhandle_t hShader)
{
	static int  seed = 0x92;
	localEntity_t*   le;
	refEntity_t*     re;
//	int fadeInTime = startTime + duration / 2;

	le = CG_AllocLocalEntity();
	le->leFlags = leFlags;
	le->radius = radius;

	re = &le->refEntity;
	re->rotation = Q_random(&seed) * 360;
	re->shaderTime = startTime / 1000.0f;

	le->leType = LE_MOVE_SCALE_FADE;
	le->startTime = startTime;
	le->fadeInTime = fadeInTime;
	le->endTime = startTime + duration;
	if (fadeInTime > startTime)
	{
		le->lifeRate = 1.0 / (le->endTime - le->fadeInTime);
	}
	else
	{
		le->lifeRate = 1.0 / (le->endTime - le->startTime);
	}
	le->color[0] = r;
	le->color[1] = g;
	le->color[2] = b;
	le->color[3] = a;


	le->pos.trType = TR_LINEAR;
	le->pos.trTime = startTime;
	VectorCopy(vel, le->pos.trDelta);
	VectorCopy(p, le->pos.trBase);

	VectorCopy(p, re->origin);
	re->customShader = hShader;

	// rage pro can't alpha fade, so use a different shader
	if (cgs.glconfig.hardwareType == GLHW_RAGEPRO)
	{
		re->customShader = cgs.media.smokePuffRageProShader;
		re->shaderRGBA[0] = 0xff;
		re->shaderRGBA[1] = 0xff;
		re->shaderRGBA[2] = 0xff;
		re->shaderRGBA[3] = 0xff;
	}
	else
	{
		re->shaderRGBA[0] = le->color[0] * 0xff;
		re->shaderRGBA[1] = le->color[1] * 0xff;
		re->shaderRGBA[2] = le->color[2] * 0xff;
		re->shaderRGBA[3] = 0xff;
	}

	re->reType = RT_SPRITE;
	re->radius = le->radius;

	return le;
}

/*
==================
CG_SpawnEffect

Player teleporting in or out
==================
*/
refEntity_t* CG_SpawnEffect(vec3_t org, qboolean firstPerson)
{
	localEntity_t*   le;
	refEntity_t*     re;

	le = CG_AllocLocalEntity();
	le->leFlags = 0;
	le->leType = LE_FADE_RGB;
	le->startTime = cg.time;
	le->endTime = cg.time + 500;
	le->lifeRate = 1.0 / (le->endTime - le->startTime);

	le->color[0] = le->color[1] = le->color[2] = le->color[3] = 1.0;

	re = &le->refEntity;

	re->reType = RT_MODEL;
	re->shaderTime = cg.time / 1000.0f;

	re->customShader = cgs.media.teleportEffectShader;
	re->hModel = cgs.media.teleportEffectModel;
	AxisClear(re->axis);

	VectorCopy(org, re->origin);

	if (firstPerson)
	{
		re->origin[2] -= 5.0f;
		re->renderfx = RF_FIRST_PERSON;
		re = CG_SpawnEffect(org, qfalse);
		re->renderfx = RF_THIRD_PERSON;
	}
	else
	{
		re->origin[2] -= 24.0f;
	}

	return re;
}


/*
==================
CG_ScorePlum
==================
*/
void CG_ScorePlum(int client, vec3_t org, int score)
{
	localEntity_t*   le;
	refEntity_t*     re;
	vec3_t          angles;
	static vec3_t lastPos;

	// only visualize for the client that scored
	if (client != cg.predictedPlayerState.clientNum || cg_scorePlums.integer == 0)
	{
		return;
	}

	le = CG_AllocLocalEntity();
	le->leFlags = 0;
	le->leType = LE_SCOREPLUM;
	le->startTime = cg.time;
	le->endTime = cg.time + 4000;
	le->lifeRate = 1.0 / (le->endTime - le->startTime);


	le->color[0] = le->color[1] = le->color[2] = le->color[3] = 1.0;
	le->radius = score;

	VectorCopy(org, le->pos.trBase);
	if (org[2] >= lastPos[2] - 20 && org[2] <= lastPos[2] + 20)
	{
		le->pos.trBase[2] -= 20;
	}

	//CG_Printf( "Plum origin %i %i %i -- %i\n", (int)org[0], (int)org[1], (int)org[2], (int)Distance(org, lastPos));
	VectorCopy(org, lastPos);


	re = &le->refEntity;

	re->reType = RT_SPRITE;
	re->radius = 16;

	VectorClear(angles);
	AnglesToAxis(angles, re->axis);
}

void CG_DamagePlum(int client, vec3_t org, int damage)
{
	localEntity_t*   le;
	localEntity_t*   check;
	localEntity_t*   next;
	refEntity_t*     re;
	vec3_t          angles;
	int             totalDamage;
	int             timeThreshold;
	int             eventCount;
	qboolean        isMultiHit;
	static vec3_t lastPos;

	// only visualize for the client that scored
	if (client != cg.predictedPlayerState.clientNum || !(cg_damagePlums.integer & CG_DAMAGEPLUMS_ACTIVE))
	{
		return;
	}

	// the replay brings back the events of our own hits; the killer's hits on us are made there
	/* the same through another player's eyes in a demo: the recorder's plums are not his */
	if ((cg_killcamState == CG_KILLCAM_REPLAY || CG_DEMO_EYES_ACTIVE()) && !cg_killcamOwnPlum)
	{
		return;
	}


	totalDamage = damage;
	isMultiHit = qfalse;

	// If stacking enabled (value = 2), check if multiple events came at the same time
	if (cg_damagePlums.integer & CG_DAMAGEPLUMS_STACK)
	{
		timeThreshold = cg_damagePlumsTimeout.integer;
		if (timeThreshold <= 0)
		{
			timeThreshold = 750;
		}

		// Count how many damage plums were created at the same time (before this one)
		// Events that come at the same time indicate one projectile/rail hitting multiple targets
		eventCount = 0;
		check = cg_activeLocalEntities.prev;
		for (; check != &cg_activeLocalEntities; check = check->prev)
		{
			if (check->leType != LE_DAMAGEPLUM)
			{
				continue;
			}

			// Check if this plum was created at the same time (exact match)
			if (check->startTime == cg.time)
			{
				eventCount++;
			}
		}

		// If more than one event at the same time (including this one), don't sum damage
		// This handles rockets, grenades, plasma, and railgun hitting multiple targets
		if (eventCount > 0)
		{
			isMultiHit = qtrue;
		}

		// If not a multi-hit, proceed with normal stacking
		if (!isMultiHit)
		{
			// Sum all recent damage plums and remove them
			check = cg_activeLocalEntities.prev;
			for (; check != &cg_activeLocalEntities; check = next)
			{
				next = check->prev;

				if (check->leType != LE_DAMAGEPLUM)
				{
					continue;
				}

				// Check if this plum is recent (within time threshold)
				if (cg.time - check->startTime > timeThreshold)
				{
					continue;
				}

				// Sum damage and remove old plum
				totalDamage += (int)check->radius;
				CG_FreeLocalEntity(check);
			}
		}
	}

	le = CG_AllocLocalEntity();
	le->leFlags = 0;
	le->leType = LE_DAMAGEPLUM;
	le->startTime = cg.time;
	le->endTime = cg.time + 1200;
	le->lifeRate = 1.0 / (le->endTime - le->startTime);


	le->color[0] = le->color[1] = le->color[2] = le->color[3] = 1.0;
	le->radius = totalDamage;

	VectorCopy(org, le->pos.trBase);
	if (org[2] >= lastPos[2] - 20 && org[2] <= lastPos[2] + 20)
	{
		le->pos.trBase[2] -= 20;
	}

	//CG_Printf( "Plum origin %i %i %i -- %i\n", (int)org[0], (int)org[1], (int)org[2], (int)Distance(org, lastPos));
	VectorCopy(org, lastPos);

	VectorClear(le->pos.trDelta);

	re = &le->refEntity;

	re->reType = RT_SPRITE;
	re->renderfx = RF_FIRST_PERSON;
	re->radius = 11;

	VectorClear(angles);
	AnglesToAxis(angles, re->axis);
}
/*
====================
CG_MakeExplosion
====================
*/
localEntity_t* CG_MakeExplosion(vec3_t origin, vec3_t dir,
                                qhandle_t hModel, qhandle_t shader,
                                int msec, qboolean isSprite)
{
	float           ang;
	localEntity_t*   ex;
	int             offset;
	vec3_t          tmpVec, newOrigin;

	if (msec <= 0)
	{
		CG_Error("CG_MakeExplosion: msec = %i", msec);
	}

	// skew the time a bit so they aren't all in sync
	offset = rand() & 63;

	ex = CG_AllocLocalEntity();
	if (isSprite)
	{
		ex->leType = LE_SPRITE_EXPLOSION;

		// randomly rotate sprite orientation
		ex->refEntity.rotation = rand() % 360;
		VectorScale(dir, 16, tmpVec);
		VectorAdd(tmpVec, origin, newOrigin);
	}
	else
	{
		ex->leType = LE_EXPLOSION;
		VectorCopy(origin, newOrigin);

		// set axis with random rotate
		if (!dir)
		{
			AxisClear(ex->refEntity.axis);
		}
		else
		{
			ang = rand() % 360;
			VectorCopy(dir, ex->refEntity.axis[0]);
			RotateAroundDirection(ex->refEntity.axis, ang);
		}
	}

	ex->startTime = cg.time - offset;
	ex->endTime = ex->startTime + msec;

	// bias the time so all shader effects start correctly
	ex->refEntity.shaderTime = ex->startTime / 1000.0f;

	ex->refEntity.hModel = hModel;
	ex->refEntity.customShader = shader;

	// set origin
	VectorCopy(newOrigin, ex->refEntity.origin);
	VectorCopy(newOrigin, ex->refEntity.oldorigin);

	ex->color[0] = ex->color[1] = ex->color[2] = 1.0;

	return ex;
}


/*
=================
CG_GetBloodColor

Default red blood; cg_blackBlood 1 forces black (screen / hit / gibs).
cg_oldBlood 1: stock shaders, no tint (white).
=================
*/
void CG_GetBloodColor(vec4_t color)
{
	if (cg_oldBlood.integer)
	{
		color[0] = color[1] = color[2] = 1.0f;
	}
	else if (cg_blackBlood.integer)
	{
		color[0] = color[1] = color[2] = 0.0f;
	}
	else
	{
		color[0] = 1.0f;
		color[1] = 0.0f;
		color[2] = 0.0f;
	}
	color[3] = 1.0f;
}

/*
=================
CG_Bleed

This is the spurt of blood when a character gets hit
=================
*/
void CG_Bleed(vec3_t origin, int entityNum)
{
	localEntity_t* ex;
	int alt = cg_altBlood.integer;
	vec4_t bloodColor;

	if (!com_blood.integer)
	{
		return;
	}

	ex = CG_AllocLocalEntity();
	ex->leType = LE_EXPLOSION;

	ex->startTime = cg.time;
	ex->endTime = ex->startTime + 500;

	VectorCopy(origin, ex->refEntity.origin);
	ex->refEntity.reType = RT_SPRITE;
	ex->refEntity.rotation = rand() % 360;
	ex->refEntity.radius = (alt)? 24 : 14;
	ex->refEntity.shaderTime = cg.time / 1000.0f;

	if (CG_BE_FEATURE_ENABLED(CG_BE_ALT_BLOOD) && alt)
	{
		if (alt < MAX_ALT_SHADERS)
			ex->refEntity.customShader = cgs.media.bloodExplosionShaderNew[alt - 1];
		else
			ex->refEntity.customShader = cgs.media.bloodExplosionShaderNew[0];

		// cg_altBlood has priority: its own color, cg_blackBlood does not apply
		Vector4Copy(cg.beAltBloodColor, bloodColor);
	}
	else
	{
		if (cg_oldBlood.integer)
			ex->refEntity.customShader = cgs.media.bloodExplosionShaderOld;
		else if ((cg_nomip.integer & 0x80) == 0)
			ex->refEntity.customShader = cgs.media.bloodExplosionShader;
		else
			ex->refEntity.customShader = cgs.media.bloodExplosionNoPicMipShader;

		CG_GetBloodColor(bloodColor);
	}

	ex->refEntity.shaderRGBA[0] = bloodColor[0] * 255;
	ex->refEntity.shaderRGBA[1] = bloodColor[1] * 255;
	ex->refEntity.shaderRGBA[2] = bloodColor[2] * 255;
	ex->refEntity.shaderRGBA[3] = bloodColor[3] * 255;

	// don't show player's own blood in view
	if (entityNum == cg.snap->ps.clientNum)
	{
		ex->refEntity.renderfx |= RF_THIRD_PERSON | RF_DEPTHHACK;
	}
}




/*
==================
CG_LaunchGib
==================
*/
void CG_LaunchGib(vec3_t origin, vec3_t velocity, qhandle_t hModel)
{
	localEntity_t*   le;
	refEntity_t*     re;

	le = CG_AllocLocalEntity();
	re = &le->refEntity;

	le->leType = LE_FRAGMENT;
	le->startTime = cg.time;
	le->endTime = le->startTime + 5000 + random() * 3000;

	VectorCopy(origin, re->origin);
	AxisCopy(axisDefault, re->axis);
	re->hModel = hModel;

	le->pos.trType = TR_GRAVITY;
	VectorCopy(origin, le->pos.trBase);
	VectorCopy(velocity, le->pos.trDelta);
	le->pos.trTime = cg.time;

	le->bounceFactor = 0.6f;

	le->leBounceSoundType = LEBS_BLOOD;
	le->leMarkType = LEMT_BLOOD;

	if (cgs.osp.gameTypeFreeze)
	{
		int i;
		centity_t* cent;
		for (i = 0; i < cg.snap->numEntities; ++i)
		{
			cent = &cg_entities[cg.snap->entities[i].number];
			if ((cent->currentState.eventParm == 255) && VectorCompare(cent->lerpOrigin, origin))
			{
				re->customShader = cgs.media.freezeShader;
				break;
			}
		}
	}
}

/*
===================
CG_GibPlayer

Generated a bunch of gibs launching out from the bodies location
===================
*/
#define GIB_VELOCITY    250
#define GIB_JUMP        250
void CG_GibPlayer(vec3_t playerOrigin)
{
	vec3_t  origin, velocity;

	if (!com_blood.integer || !cg_gibs.integer)
	{
		return;
	}

	VectorCopy(playerOrigin, origin);
	velocity[0] = crandom() * GIB_VELOCITY;
	velocity[1] = crandom() * GIB_VELOCITY;
	velocity[2] = GIB_JUMP + crandom() * GIB_VELOCITY;
	if (rand() & 1)
	{
		CG_LaunchGib(origin, velocity, cgs.media.gibSkull);
	}
	else
	{
		CG_LaunchGib(origin, velocity, cgs.media.gibBrain);
	}

	VectorCopy(playerOrigin, origin);
	velocity[0] = crandom() * GIB_VELOCITY;
	velocity[1] = crandom() * GIB_VELOCITY;
	velocity[2] = GIB_JUMP + crandom() * GIB_VELOCITY;
	CG_LaunchGib(origin, velocity, cgs.media.gibAbdomen);

	VectorCopy(playerOrigin, origin);
	velocity[0] = crandom() * GIB_VELOCITY;
	velocity[1] = crandom() * GIB_VELOCITY;
	velocity[2] = GIB_JUMP + crandom() * GIB_VELOCITY;
	CG_LaunchGib(origin, velocity, cgs.media.gibArm);

	VectorCopy(playerOrigin, origin);
	velocity[0] = crandom() * GIB_VELOCITY;
	velocity[1] = crandom() * GIB_VELOCITY;
	velocity[2] = GIB_JUMP + crandom() * GIB_VELOCITY;
	CG_LaunchGib(origin, velocity, cgs.media.gibChest);

	VectorCopy(playerOrigin, origin);
	velocity[0] = crandom() * GIB_VELOCITY;
	velocity[1] = crandom() * GIB_VELOCITY;
	velocity[2] = GIB_JUMP + crandom() * GIB_VELOCITY;
	CG_LaunchGib(origin, velocity, cgs.media.gibFist);

	VectorCopy(playerOrigin, origin);
	velocity[0] = crandom() * GIB_VELOCITY;
	velocity[1] = crandom() * GIB_VELOCITY;
	velocity[2] = GIB_JUMP + crandom() * GIB_VELOCITY;
	CG_LaunchGib(origin, velocity, cgs.media.gibFoot);

	VectorCopy(playerOrigin, origin);
	velocity[0] = crandom() * GIB_VELOCITY;
	velocity[1] = crandom() * GIB_VELOCITY;
	velocity[2] = GIB_JUMP + crandom() * GIB_VELOCITY;
	CG_LaunchGib(origin, velocity, cgs.media.gibForearm);

	VectorCopy(playerOrigin, origin);
	velocity[0] = crandom() * GIB_VELOCITY;
	velocity[1] = crandom() * GIB_VELOCITY;
	velocity[2] = GIB_JUMP + crandom() * GIB_VELOCITY;
	CG_LaunchGib(origin, velocity, cgs.media.gibIntestine);

	VectorCopy(playerOrigin, origin);
	velocity[0] = crandom() * GIB_VELOCITY;
	velocity[1] = crandom() * GIB_VELOCITY;
	velocity[2] = GIB_JUMP + crandom() * GIB_VELOCITY;
	CG_LaunchGib(origin, velocity, cgs.media.gibLeg);
}

/*
==================
CG_LaunchGib
==================
*/
void CG_LaunchExplode(vec3_t origin, vec3_t velocity, qhandle_t hModel)
{
	localEntity_t*   le;
	refEntity_t*     re;

	le = CG_AllocLocalEntity();
	re = &le->refEntity;

	le->leType = LE_FRAGMENT;
	le->startTime = cg.time;
	le->endTime = le->startTime + 10000 + random() * 6000;

	VectorCopy(origin, re->origin);
	AxisCopy(axisDefault, re->axis);
	re->hModel = hModel;

	le->pos.trType = TR_GRAVITY;
	VectorCopy(origin, le->pos.trBase);
	VectorCopy(velocity, le->pos.trDelta);
	le->pos.trTime = cg.time;

	le->bounceFactor = 0.1f;

	le->leBounceSoundType = LEBS_BRASS;
	le->leMarkType = LEMT_NONE;
}

#define EXP_VELOCITY    100
#define EXP_JUMP        150
/*
===================
CG_GibPlayer

Generated a bunch of gibs launching out from the bodies location
===================
*/
void CG_BigExplode(vec3_t playerOrigin)
{
	vec3_t  origin, velocity;

	if (!com_blood.integer)
	{
		return;
	}

	VectorCopy(playerOrigin, origin);//-V760
	velocity[0] = crandom() * EXP_VELOCITY;
	velocity[1] = crandom() * EXP_VELOCITY;
	velocity[2] = EXP_JUMP + crandom() * EXP_VELOCITY;
	CG_LaunchExplode(origin, velocity, cgs.media.smoke2);

	VectorCopy(playerOrigin, origin);//-V760
	velocity[0] = crandom() * EXP_VELOCITY;
	velocity[1] = crandom() * EXP_VELOCITY;
	velocity[2] = EXP_JUMP + crandom() * EXP_VELOCITY;
	CG_LaunchExplode(origin, velocity, cgs.media.smoke2);

	VectorCopy(playerOrigin, origin);
	velocity[0] = crandom() * EXP_VELOCITY * 1.5;
	velocity[1] = crandom() * EXP_VELOCITY * 1.5;
	velocity[2] = EXP_JUMP + crandom() * EXP_VELOCITY;
	CG_LaunchExplode(origin, velocity, cgs.media.smoke2);

	VectorCopy(playerOrigin, origin);
	velocity[0] = crandom() * EXP_VELOCITY * 2.0;
	velocity[1] = crandom() * EXP_VELOCITY * 2.0;
	velocity[2] = EXP_JUMP + crandom() * EXP_VELOCITY;
	CG_LaunchExplode(origin, velocity, cgs.media.smoke2);

	VectorCopy(playerOrigin, origin);
	velocity[0] = crandom() * EXP_VELOCITY * 2.5;
	velocity[1] = crandom() * EXP_VELOCITY * 2.5;
	velocity[2] = EXP_JUMP + crandom() * EXP_VELOCITY;
	CG_LaunchExplode(origin, velocity, cgs.media.smoke2);
}

#define DAMAGE_PLUM_BORDER_MAX_DIGITS 10

/*
===================
CG_ComputeHudBorderWorldPos

Same visibility test as HUD border markers. Returns qtrue when origin is outside
the view frustum and writes the world position on the screen edge to outWorldPos.
===================
*/
qboolean CG_ComputeHudBorderWorldPos(vec3_t origin, float markerRadius, float offsetScale, vec3_t outWorldPos)
{
	vec3_t dir;
	float front, left, up;
	vec3_t flu;
	float r;
	const viewFovTrig_t* fovTrig;
	float tanX, tanY, cosX, cosY, sinX, sinY;
	float phi, cosPhi, sinPhi;
	float dist, ratio;
	float circleSz;
	float rX, rY;
	float h1, h2, len;
	float edgeRadius;
	vec3_t offset;
	vec3_t middleOfPlane;
	vec3_t planeAxis[2];

	VectorSubtract(origin, cg.refdef.vieworg, dir);
	front = DotProduct(dir, cg.refdef.viewaxis[0]);
	left = DotProduct(dir, cg.refdef.viewaxis[1]);
	up = DotProduct(dir, cg.refdef.viewaxis[2]);
	flu[0] = front;
	flu[1] = left;
	flu[2] = up;

	r = VectorLength(flu);
	if (r < 0.001f)
	{
		return qfalse;
	}

	fovTrig = CG_ViewFovTrig();
	tanX = fovTrig->tanX;
	tanY = fovTrig->tanY;
	cosX = fovTrig->cosX;
	cosY = fovTrig->cosY;
	sinX = fovTrig->sinX;
	sinY = fovTrig->sinY;

	/* Inside the view: the azimuth is within the horizontal half-angle and the elevation
	   within the vertical one. Compared by tangent and sine, no angles needed. */
	if (front > 0.0f && fabs(flu[1]) < front * tanX && fabs(flu[2]) < r * sinY)
	{
		return qfalse;
	}

	dist = 8.0f;
	circleSz = 100.0f;
	ratio = tanY / tanX;

	phi = atan2(-flu[2], flu[1]);
	edgeRadius = markerRadius;
	if (edgeRadius < 0.1f)
	{
		edgeRadius = 0.1f;
	}

	VectorScale(cg.refdef.viewaxis[0], dist, middleOfPlane);
	rX = dist / cosX;
	rY = dist / cosY;
	VectorScale(cg.refdef.viewaxis[1], rX * sinX - edgeRadius, planeAxis[0]);
	VectorScale(cg.refdef.viewaxis[2], -(rY * sinY - edgeRadius), planeAxis[1]);

	cosPhi = cos(phi);
	sinPhi = sin(phi);
	if (fabs(cosPhi) < 0.001f)
	{
		cosPhi = (cosPhi >= 0.0f) ? 0.001f : -0.001f;
	}
	if (fabs(sinPhi) < 0.001f)
	{
		sinPhi = (sinPhi >= 0.0f) ? 0.001f : -0.001f;
	}

	r = cosPhi * circleSz;
	VectorScale(planeAxis[0], r, offset);
	r = sinPhi * circleSz / ratio;
	VectorMA(offset, r, planeAxis[1], offset);

	h1 = fabs(rX * sinX - edgeRadius) / fabs(cosPhi);
	h2 = fabs(rY * sinY - edgeRadius) / fabs(sinPhi);
	if (h2 < h1)
	{
		h1 = h2;
	}
	len = VectorLength(offset);
	if (len > h1)
	{
		VectorScale(offset, h1 / len, offset);
	}

	if (offsetScale > 0.0f && offsetScale < 1.0f)
	{
		VectorScale(offset, offsetScale, offset);
	}

	VectorAdd(middleOfPlane, offset, offset);
	VectorAdd(cg.refdef.vieworg, offset, outWorldPos);
	return qtrue;
}

/*
===================
CG_DrawDamagePlumDigitsHorizontal

Draw damage digits at a world position without rotating them to the border angle.
===================
*/
void CG_DrawDamagePlumDigitsHorizontal(vec3_t origin, int damage, const byte rgba[4], float digitSize)
{
	refEntity_t ent;
	vec3_t right;
	int digits[DAMAGE_PLUM_BORDER_MAX_DIGITS];
	int numdigits;
	int i;
	qboolean negative;
	float halfSpread;

	if (digitSize < 0.01f)
	{
		return;
	}

	negative = qfalse;
	if (damage < 0)
	{
		negative = qtrue;
		damage = -damage;
	}

	for (numdigits = 0; !(numdigits && !damage) && numdigits < DAMAGE_PLUM_BORDER_MAX_DIGITS - 1; numdigits++)
	{
		digits[numdigits] = damage % 10;
		damage = damage / 10;
	}

	if (negative)
	{
		digits[numdigits] = 10;
		numdigits++;
	}

	if (numdigits < 1)
	{
		return;
	}

	memset(&ent, 0, sizeof(ent));
	ent.reType = RT_SPRITE;
	ent.renderfx = RF_FIRST_PERSON | RF_DEPTHHACK;
	ent.rotation = 0.0f;
	ent.radius = digitSize * 0.5f;
	ent.shaderRGBA[0] = rgba[0];
	ent.shaderRGBA[1] = rgba[1];
	ent.shaderRGBA[2] = rgba[2];
	ent.shaderRGBA[3] = rgba[3];

	VectorCopy(cg.refdef.viewaxis[1], right);
	halfSpread = ((float)numdigits - 1.0f) * 0.5f;

	for (i = 0; i < numdigits; i++)
	{
		VectorMA(origin, (halfSpread - (float)i) * digitSize, right, ent.origin);
		ent.customShader = cgs.media.numberShaders[digits[numdigits - 1 - i]];
		trap_R_AddRefEntityToScene(&ent);
	}
}

/*
 * Draw an indicator at the screen border.
 */
void CG_HudBorderMarker(vec3_t origin, vec4_t color, float radius, qhandle_t shader, int baseAngle)
{
	vec3_t dir;
	float front, left, up;
	vec3_t flu;
	vec3_t worldPos;
	float hfov_x;
	float tanX;
	float phi;
	float markerRadius;
	refEntity_t ent;

	if (!shader)
	{
		return;
	}

	(void)hfov_x;
	tanX = CG_TanHalfFov(cg.refdef.fov_x);
	markerRadius = 0.5f * radius * tanX;
	if (markerRadius < 0.1f)
	{
		markerRadius = 0.1f;
	}

	if (!CG_ComputeHudBorderWorldPos(origin, markerRadius, 1.0f, worldPos))
	{
		return;
	}

	VectorSubtract(origin, cg.refdef.vieworg, dir);
	front = DotProduct(dir, cg.refdef.viewaxis[0]);
	left = DotProduct(dir, cg.refdef.viewaxis[1]);
	up = DotProduct(dir, cg.refdef.viewaxis[2]);
	flu[0] = front;
	flu[1] = left;
	flu[2] = up;
	phi = atan2(-flu[2], flu[1]);

	memset(&ent, 0, sizeof(ent));
	ent.reType = RT_SPRITE;
	ent.renderfx = RF_FIRST_PERSON | RF_DEPTHHACK;
	ent.rotation = phi / (float)M_PI * 180.0f + (float)baseAngle;
	ent.radius = markerRadius;
	ent.customShader = shader;
	ent.shaderRGBA[0] = (byte)(color[0] * 255.0f);
	ent.shaderRGBA[1] = (byte)(color[1] * 255.0f);
	ent.shaderRGBA[2] = (byte)(color[2] * 255.0f);
	ent.shaderRGBA[3] = (byte)(color[3] * 168.0f);
	VectorCopy(worldPos, ent.origin);

	trap_R_AddRefEntityToScene(&ent);
}

/*
===================
CG_DrawPulseMarker

Pulsing copy of a HUD border marker sprite (e.g. the friend arrow), positioned at
the same screen-edge point as CG_HudBorderMarker but scaled by pulseScale (scales
in place). Only drawn when origin is off-screen. color includes the final alpha.
===================
*/
void CG_DrawPulseMarker(vec3_t origin, float markerRadius, float pulseScale, const vec4_t color, qhandle_t shader, int baseAngle)
{
	vec3_t dir;
	float front, left, up;
	vec3_t flu;
	vec3_t worldPos;
	float hfov_x;
	float tanX;
	float phi;
	float posRadius;
	refEntity_t ent;

	if (!shader)
	{
		return;
	}

	(void)hfov_x;
	tanX = CG_TanHalfFov(cg.refdef.fov_x);
	posRadius = 0.5f * markerRadius * tanX;
	if (posRadius < 0.1f)
	{
		posRadius = 0.1f;
	}

	if (!CG_ComputeHudBorderWorldPos(origin, posRadius, 1.0f, worldPos))
	{
		return;
	}

	VectorSubtract(origin, cg.refdef.vieworg, dir);
	front = DotProduct(dir, cg.refdef.viewaxis[0]);
	left = DotProduct(dir, cg.refdef.viewaxis[1]);
	up = DotProduct(dir, cg.refdef.viewaxis[2]);
	flu[0] = front;
	flu[1] = left;
	flu[2] = up;
	phi = atan2(-flu[2], flu[1]);

	memset(&ent, 0, sizeof(ent));
	ent.reType = RT_SPRITE;
	ent.renderfx = RF_FIRST_PERSON | RF_DEPTHHACK;
	ent.rotation = phi / (float)M_PI * 180.0f + (float)baseAngle;
	ent.radius = posRadius * pulseScale;
	ent.customShader = shader;
	ent.shaderRGBA[0] = (byte)(color[0] * 255.0f);
	ent.shaderRGBA[1] = (byte)(color[1] * 255.0f);
	ent.shaderRGBA[2] = (byte)(color[2] * 255.0f);
	ent.shaderRGBA[3] = (byte)(color[3] * 255.0f);
	VectorCopy(worldPos, ent.origin);

	trap_R_AddRefEntityToScene(&ent);
}

void CG_TeamTaskMark(vec3_t coord, int markType, int clientNum, int toClient)
{
	teamTaskMark_t* mark;
	vec3_t center;
	int i;
	int writeIndex;
	centity_t* cent;
	qboolean playerAvailable;
	qboolean isOverheadMark;
	qboolean isHereWarnDead;
	qboolean isTopSlotMark;

	if (!cg.teamMarkers.teamTaskEnabled || !markType)
		return;

	if (CG_WorldFlags_TryConsumeDroppedFlagTeamMark(markType, coord, clientNum))
	{
		if (cg.teamMarkers.teamTaskFlags & CG_TEAMTASK_MARKSOUND)
		{
			sfxHandle_t soundToPlay;

			soundToPlay = 0;
			if (cg_teamTaskNewSounds.integer & 1 && cgs.media.pingSimpleSoundNew)
			{
				soundToPlay = cgs.media.pingSimpleSoundNew;
			}
			else if (cgs.media.pingSimpleSound)
			{
				soundToPlay = cgs.media.pingSimpleSound;
			}
			if (soundToPlay)
			{
				trap_S_StartLocalSound(soundToPlay, CHAN_ANNOUNCER);
			}
		}
		return;
	}

	/* One pack pass: remove marks to be replaced before adding new (O(n) not O(n²)) */
	isOverheadMark = (markType == TEAMTASK_YES || markType == TEAMTASK_NO || markType == TEAMTASK_THANKS ||
	                  markType == TEAMTASK_MEDIC || markType == TEAMTASK_HERE_ALIVE);
	isHereWarnDead = (markType == TEAMTASK_HERE_DEAD || markType == TEAMTASK_WARN_DEAD);
	/* Top/overhead slot: own FP overlay + overhead sprites — one active per client */
	isTopSlotMark = (isOverheadMark || toClient == 1 ||
	                 markType == TEAMTASK_HERE_FLAG || isHereWarnDead);
	if (clientNum >= 0 && clientNum < MAX_CLIENTS && cg.teamMarkers.numTeamTaskMarks > 0)
	{
		writeIndex = 0;
		for (i = 0; i < cg.teamMarkers.numTeamTaskMarks; i++)
		{
			mark = &cg.teamMarkers.teamTaskMarks[i];
			/* Remove: same client+type, same client top-slot group, PLAYERDEAD when adding HERE/WARN_DEAD */
			if (mark->clientNum == clientNum &&
			        (mark->markType == markType ||
			         (isTopSlotMark && (mark->isOverhead || mark->isPickup ||
			                           mark->markType == TEAMTASK_HERE_FLAG ||
			                           mark->markType == TEAMTASK_HERE_DEAD ||
			                           mark->markType == TEAMTASK_WARN_DEAD)) ||
			         (isHereWarnDead && mark->markType == TEAMTASK_PLAYERDEAD)))
			{
				continue;
			}
			if (writeIndex != i)
			{
				cg.teamMarkers.teamTaskMarks[writeIndex] = cg.teamMarkers.teamTaskMarks[i];
			}
			writeIndex++;
		}
		cg.teamMarkers.numTeamTaskMarks = writeIndex;
	}

	/* Check if we have space for new mark */
	if (cg.teamMarkers.numTeamTaskMarks >= MAX_TEAMTASK_MARKS)
	{
		/* Remove oldest mark */
		for (i = 0; i < MAX_TEAMTASK_MARKS - 1; i++)
		{
			cg.teamMarkers.teamTaskMarks[i] = cg.teamMarkers.teamTaskMarks[i + 1];
		}
		cg.teamMarkers.numTeamTaskMarks = MAX_TEAMTASK_MARKS - 1;
	}

	mark = &cg.teamMarkers.teamTaskMarks[cg.teamMarkers.numTeamTaskMarks];
	cg.teamMarkers.numTeamTaskMarks++;

	/* Store markType directly (no overhead flag anymore) */
	mark->markType = markType;

	/* Check if this is an overhead mark type (YES, NO, THANKS, MEDIC, or HERE_ALIVE) - if so, track player dynamically */
	/* Also check for pickup marks (isPickup=true) - they should track player if available */
	playerAvailable = qfalse;
	if ((isOverheadMark || (toClient == 1)) && clientNum >= 0 && clientNum < MAX_CLIENTS)
	{
		/* Special case for local player - use predicted player entity */
		if (clientNum == cg.clientNum)
		{
			cent = &cg.predictedPlayerEntity;
			/* Player is available - use their position above head */
			VectorCopy(cent->lerpOrigin, mark->origin);
			mark->origin[2] += 48.0f; /* Offset above head */
			playerAvailable = qtrue;
		}
		else
		{
			/* Try to find player entity */
			for (i = 0; i < MAX_GENTITIES; i++)
			{
				cent = &cg_entities[i];
				if (cent->currentState.eType == ET_PLAYER &&
				        cent->currentState.clientNum == clientNum &&
				        cent->currentValid)
				{
					/* Player is available - use their position above head */
					VectorCopy(cent->lerpOrigin, mark->origin);
					mark->origin[2] += 48.0f; /* Offset above head */
					playerAvailable = qtrue;
					break;
				}
			}
		}
	}

	/* If player not available or not an overhead/pickup mark, use coordinates from message */
	/* Note: WARN_ALIVE coordinates are set inline in CG_ClientInfoUpdateTeamTask do_aim_point (cg_players.c) */
	if (!playerAvailable)
	{
		VectorCopy(coord, center);
		VectorCopy(center, mark->origin);
	}

	mark->startTime = cg.time;
	mark->endTime = cg.time + cg.teamMarkers.markDurationMs;
	mark->clientNum = clientNum; /* Always store sender's clientNum (whose mark it is) */
	mark->isOverhead = isOverheadMark;
	mark->isPickup = (toClient == 1); /* True if this is a pickup mark (toClient=1) */



	CG_GetTeamTaskMarkerShaderAndColor(mark->markType, &mark->shader, mark->color, qfalse, mark->clientNum, mark->isPickup, &mark->worldSpriteShader);
	CG_GetTeamTaskMarkerShaderAndColor(mark->markType, &mark->markerShader, mark->markerColor, qtrue, mark->clientNum, mark->isPickup, NULL);

	/* Register team task event for SuperHUD */
	if (clientNum >= 0 && clientNum < MAX_CLIENTS)
	{
		CG_SHUDEventTeamTask(clientNum, markType, mark->isPickup);
	}

	/* Play sound when mark appears */
	if (markType == TEAMTASK_REDFLAG || markType == TEAMTASK_BLUEFLAG)
	{
		if (!(cg_worldFlags.integer & 1) || ((markType == TEAMTASK_REDFLAG) ? cgs.redflag : cgs.blueflag) != 2)
		{
			CG_WorldFlags_OnFlagMark(markType, mark->origin);
		}
	}

	/* our own mark sent from a killcam replay: no sound over it, the mark at the top says it went out */
	if ((cg.teamMarkers.teamTaskFlags & CG_TEAMTASK_MARKSOUND) &&
	        !(cg_killcamState == CG_KILLCAM_REPLAY && clientNum == cg.clientNum))
	{
		sfxHandle_t soundToPlay;
		soundToPlay = 0;

		if (markType == TEAMTASK_PLAYERDEAD && cgs.media.pingDeathSound)
		{
			soundToPlay = cgs.media.pingDeathSound;
		}
		else if (markType == TEAMTASK_YES)
		{
			if (cg_teamTaskNewSounds.integer & 2 && cgs.media.pingAcceptSoundNew)
			{
				soundToPlay = cgs.media.pingAcceptSoundNew;
			}
			else if (cgs.media.pingAcceptSound)
			{
				soundToPlay = cgs.media.pingAcceptSound;
			}
		}
		else if (markType == TEAMTASK_NO)
		{
			if (cg_teamTaskNewSounds.integer & 4 && cgs.media.pingDenySoundNew)
			{
				soundToPlay = cgs.media.pingDenySoundNew;
			}
			else if (cgs.media.pingDenySound)
			{
				soundToPlay = cgs.media.pingDenySound;
			}
		}
		else if (mark->isPickup && cgs.media.pingPickupSound)
		{
			soundToPlay = cgs.media.pingPickupSound;
		}
		else if ((markType == TEAMTASK_WARN_ALIVE || markType == TEAMTASK_WARN_DEAD) && cgs.media.pingAttentionSound)
		{
			soundToPlay = cgs.media.pingAttentionSound;
		}
		else
		{
			if (cg_teamTaskNewSounds.integer & 1 && cgs.media.pingSimpleSoundNew)
			{
				soundToPlay = cgs.media.pingSimpleSoundNew;
			}
			else if (cgs.media.pingSimpleSound)
			{
				soundToPlay = cgs.media.pingSimpleSound;
			}
		}

		if (soundToPlay)
		{
			trap_S_StartLocalSound(soundToPlay, CHAN_ANNOUNCER);
		}
	}
}
