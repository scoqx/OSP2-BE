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
// cg_weapons.c -- events and effects dealing with weapons
#include "cg_local.h"
#include "../game/bg_local.h"

static qboolean CG_PlasmaColorFromCvars(int owner, vec4_t color);


/* Double-shoot filter state (inlined from CG_IsDoubleShoot) */
static int cg_doubleShootTime;
static int cg_doubleShootLastTime;
static int cg_doubleShootAddTime[WP_NUM_WEAPONS];
static qboolean cg_doubleShootAddTimeInited = qfalse;

/*
==========================
CG_MachineGunEjectBrass
==========================
*/
static void CG_MachineGunEjectBrass(centity_t* cent)
{
	localEntity_t*   le;
	refEntity_t*     re;
	vec3_t          velocity, xvelocity;
	vec3_t          offset, xoffset;
	float           waterScale = 1.0f;
	vec3_t          v[3];

	if (cg_brassTime.integer <= 0)
	{
		return;
	}

	le = CG_AllocLocalEntity();
	re = &le->refEntity;

	velocity[0] = 0;
	velocity[1] = -50 + 40 * crandom();
	velocity[2] = 100 + 50 * crandom();

	le->leType = LE_FRAGMENT;
	le->startTime = cg.time;
	le->endTime = le->startTime + cg_brassTime.integer + (cg_brassTime.integer / 4) * random();

	le->pos.trType = TR_GRAVITY;
	le->pos.trTime = cg.time - (rand() & 15);

	AnglesToAxis(cent->lerpAngles, v);

	offset[0] = 8;
	offset[1] = -4;
	offset[2] = 24;

	xoffset[0] = offset[0] * v[0][0] + offset[1] * v[1][0] + offset[2] * v[2][0];
	xoffset[1] = offset[0] * v[0][1] + offset[1] * v[1][1] + offset[2] * v[2][1];
	xoffset[2] = offset[0] * v[0][2] + offset[1] * v[1][2] + offset[2] * v[2][2];
	VectorAdd(cent->lerpOrigin, xoffset, re->origin);

	VectorCopy(re->origin, le->pos.trBase);

	if (CG_PointContents(re->origin, -1) & CONTENTS_WATER)
	{
		waterScale = 0.10f;
	}

	xvelocity[0] = velocity[0] * v[0][0] + velocity[1] * v[1][0] + velocity[2] * v[2][0];
	xvelocity[1] = velocity[0] * v[0][1] + velocity[1] * v[1][1] + velocity[2] * v[2][1];
	xvelocity[2] = velocity[0] * v[0][2] + velocity[1] * v[1][2] + velocity[2] * v[2][2];
	VectorScale(xvelocity, waterScale, le->pos.trDelta);

	AxisCopy(axisDefault, re->axis);
	re->hModel = cgs.media.machinegunBrassModel;

	le->bounceFactor = 0.4 * waterScale;

	le->angles.trType = TR_LINEAR;
	le->angles.trTime = cg.time;
	le->angles.trBase[0] = rand() & 31;
	le->angles.trBase[1] = rand() & 31;
	le->angles.trBase[2] = rand() & 31;
	le->angles.trDelta[0] = 2;
	le->angles.trDelta[1] = 1;
	le->angles.trDelta[2] = 0;

	le->leFlags = LEF_TUMBLE | LEF_PLAYER_BRASS | ((cent->currentState.number & 0xFFFF) << 16);
	le->leBounceSoundType = LEBS_BRASS;
	le->leMarkType = LEMT_NONE;
}

/*
==========================
CG_ShotgunEjectBrass
==========================
*/
static void CG_ShotgunEjectBrass(centity_t* cent)
{
	localEntity_t*   le;
	refEntity_t*     re;
	vec3_t          velocity, xvelocity;
	vec3_t          offset, xoffset;
	vec3_t          v[3];
	int             i;

	if (cg_brassTime.integer <= 0)
	{
		return;
	}

	for (i = 0; i < 2; i++)
	{
		float   waterScale = 1.0f;

		le = CG_AllocLocalEntity();
		re = &le->refEntity;

		velocity[0] = 60 + 60 * crandom();
		if (i == 0)
		{
			velocity[1] = 40 + 10 * crandom();
		}
		else
		{
			velocity[1] = -40 + 10 * crandom();
		}
		velocity[2] = 100 + 50 * crandom();

		le->leType = LE_FRAGMENT;
		le->startTime = cg.time;
		le->endTime = le->startTime + cg_brassTime.integer * 3 + cg_brassTime.integer * random();

		le->pos.trType = TR_GRAVITY;
		le->pos.trTime = cg.time;

		AnglesToAxis(cent->lerpAngles, v);

		offset[0] = 8;
		offset[1] = 0;
		offset[2] = 24;

		xoffset[0] = offset[0] * v[0][0] + offset[1] * v[1][0] + offset[2] * v[2][0];
		xoffset[1] = offset[0] * v[0][1] + offset[1] * v[1][1] + offset[2] * v[2][1];
		xoffset[2] = offset[0] * v[0][2] + offset[1] * v[1][2] + offset[2] * v[2][2];
		VectorAdd(cent->lerpOrigin, xoffset, re->origin);
		VectorCopy(re->origin, le->pos.trBase);
		if (CG_PointContents(re->origin, -1) & CONTENTS_WATER)
		{
			waterScale = 0.10f;
		}

		xvelocity[0] = velocity[0] * v[0][0] + velocity[1] * v[1][0] + velocity[2] * v[2][0];
		xvelocity[1] = velocity[0] * v[0][1] + velocity[1] * v[1][1] + velocity[2] * v[2][1];
		xvelocity[2] = velocity[0] * v[0][2] + velocity[1] * v[1][2] + velocity[2] * v[2][2];
		VectorScale(xvelocity, waterScale, le->pos.trDelta);

		AxisCopy(axisDefault, re->axis);
		re->hModel = cgs.media.shotgunBrassModel;
		le->bounceFactor = 0.3f;

		le->angles.trType = TR_LINEAR;
		le->angles.trTime = cg.time;
		le->angles.trBase[0] = rand() & 31;
		le->angles.trBase[1] = rand() & 31;
		le->angles.trBase[2] = rand() & 31;
		le->angles.trDelta[0] = 1;
		le->angles.trDelta[1] = 0.5;
		le->angles.trDelta[2] = 0;

		le->leFlags = LEF_TUMBLE | LEF_PLAYER_BRASS | ((cent->currentState.number & 0xFFFF) << 16);
		le->leBounceSoundType = LEBS_BRASS;
		le->leMarkType = LEMT_NONE;
	}
}


/*
==========================
CG_RailSpiral - spiral rings (altRail 4,5)
==========================
*/
static void CG_RailSpiral(clientInfo_t* ci, vec3_t start, vec3_t end)
{
	vec3_t axis[36], move, move2, vec, temp;
	float  len;
	int    i, j, skip, spacingVal, rotationStep;
	localEntity_t* le;
	refEntity_t*   re;

	if (cg_railRingsSize.value <= 0.0f)
		return; /* no ring sprites when size 0 */
	spacingVal = cg_railRingsSpacing.integer > 0 ? cg_railRingsSpacing.integer : 5;
	rotationStep = cg_railRingsRotation.integer;

	VectorCopy(start, move);
	VectorSubtract(end, start, vec);
	len = VectorNormalize(vec);
	PerpendicularVector(temp, vec);
	for (i = 0; i < 36; i++)
		RotatePointAroundVector(axis[i], vec, temp, i * 10);

	VectorMA(move, 20, vec, move);
	VectorScale(vec, (float)spacingVal, vec);
	skip = -1;
	j = 18;
	for (i = 0; i < len; i += spacingVal)
	{
		if (i != skip)
		{
			skip = i + spacingVal;
			le = CG_AllocLocalEntity();
			re = &le->refEntity;
			le->leFlags = LEF_PUFF_DONT_SCALE;
			le->leType = LE_MOVE_SCALE_FADE;
			le->startTime = cg.time;
			le->endTime = cg.time + (i >> 1) + 600;
			le->lifeRate = 1.0f / (le->endTime - le->startTime);
			re->shaderTime = cg.time / 1000.0f;
			re->reType = RT_SPRITE;
			re->radius = cg_railRingsSize.value;
			re->customShader = (cg_nomip.integer & 0x20) ? cgs.media.railRingsShaderNoPicMip : cgs.media.railRingsShader;
			re->shaderRGBA[0] = (byte)(ci->colors.railRings[0] * 255);
			re->shaderRGBA[1] = (byte)(ci->colors.railRings[1] * 255);
			re->shaderRGBA[2] = (byte)(ci->colors.railRings[2] * 255);
			re->shaderRGBA[3] = 255;
			le->color[0] = ci->colors.railRings[0] * 0.75f;
			le->color[1] = ci->colors.railRings[1] * 0.75f;
			le->color[2] = ci->colors.railRings[2] * 0.75f;
			le->color[3] = 1.0f;
			le->pos.trType = TR_LINEAR;
			le->pos.trTime = cg.time;
			if (rotationStep)
			{
				VectorCopy(move, move2);
				VectorMA(move2, cg_railRingsRadius.value, axis[j], move2);
				VectorCopy(move2, le->pos.trBase);
				le->pos.trDelta[0] = axis[j][0] * 4;
				le->pos.trDelta[1] = axis[j][1] * 4;
				le->pos.trDelta[2] = axis[j][2] * 4;
			}
			else
			{
				/* rotation 0 = rings on the beam (like cg_altRail 0), no offset */
				VectorCopy(move, le->pos.trBase);
				le->pos.trDelta[0] = 0;
				le->pos.trDelta[1] = 0;
				le->pos.trDelta[2] = 0;
			}
		}
		VectorAdd(move, vec, move);
		if (rotationStep)
			j = (j + rotationStep + 36) % 36;
	}
}

/*
==========================
CG_RailSpiral2 - lightning segments (altRail 2)
==========================
*/
static void CG_RailSpiral2(clientInfo_t* ci, vec3_t start, vec3_t end)
{
	vec3_t axis[36], move, move2, vec, temp, last;
	trajectory_t lastTraj;
	float  len;
	int    i, j, skip, k;
	localEntity_t* le;
	refEntity_t*   re;
#define RAIL2_ROTATION 1
#define RAIL2_SPACING  5

	VectorCopy(start, move);
	VectorSubtract(end, start, vec);
	len = VectorNormalize(vec);
	PerpendicularVector(temp, vec);
	for (i = 0; i < 36; i++)
		RotatePointAroundVector(axis[i], vec, temp, i * 10);
	VectorMA(move, 20, vec, move);
	VectorScale(vec, RAIL2_SPACING, vec);
	skip = -1;
	j = 18;
	VectorCopy(start, last);
	memset(&lastTraj, 0, sizeof(lastTraj));
	k = 0;
	for (i = 0; i < len; i += RAIL2_SPACING)
	{
		if (i != skip)
		{
			trajectory_t traj;
			skip = i + RAIL2_SPACING;
			VectorCopy(move, move2);
			VectorMA(move2, cg_railRingsRadius.value, axis[j], move2);
			traj.trType = TR_LINEAR;
			traj.trTime = cg.time;
			VectorCopy(move2, traj.trBase);
			traj.trDelta[0] = axis[j][0] * 6;
			traj.trDelta[1] = axis[j][1] * 6;
			traj.trDelta[2] = axis[j][2] * 6;
			if (i <= RAIL2_SPACING)
			{
				VectorCopy(move2, last);
				memcpy(&lastTraj, &traj, sizeof(lastTraj));
				goto next2;
			}
			le = CG_AllocLocalEntity();
			re = &le->refEntity;
			le->leType = LE_FADE_RGB;
			le->startTime = cg.time;
			le->endTime = cg.time + 800;
			le->lifeRate = 1.0f / (le->endTime - le->startTime);
			re->shaderTime = cg.time / 1000.0f;
			re->reType = cg_altRailBeefy.integer ? RT_LIGHTNING : RT_RAIL_CORE;
			re->customShader = cgs.media.ratRailSpiralShaders[(k++) % NUM_RAILSPIRALSHADERS];
			re->shaderRGBA[0] = (byte)(ci->colors.railRings[0] * 255);
			re->shaderRGBA[1] = (byte)(ci->colors.railRings[1] * 255);
			re->shaderRGBA[2] = (byte)(ci->colors.railRings[2] * 255);
			re->shaderRGBA[3] = 255;
			le->color[0] = ci->colors.railRings[0] * 0.75f;
			le->color[1] = ci->colors.railRings[1] * 0.75f;
			le->color[2] = ci->colors.railRings[2] * 0.75f;
			le->color[3] = 1.0f;
			AxisClear(re->axis);
			if (cg_altRailBeefy.integer)
			{
				VectorCopy(move2, re->oldorigin);
				VectorCopy(last, re->origin);
				memcpy(&le->pos2, &traj, sizeof(le->pos2));
				memcpy(&le->pos, &lastTraj, sizeof(le->pos));
			}
			else
			{
				VectorCopy(move2, re->origin);
				VectorCopy(last, re->oldorigin);
				memcpy(&le->pos, &traj, sizeof(le->pos));
				memcpy(&le->pos2, &lastTraj, sizeof(le->pos2));
			}
			VectorCopy(move2, last);
			memcpy(&lastTraj, &traj, sizeof(lastTraj));
			le->leFlags = LEF_PUFF_DONT_SCALE | LEF_FADE_RGB | LEF_MOVE_OLDORIGIN;
			le->leType = LE_MOVE_SCALE_FADE;
		}
next2:
		VectorAdd(move, vec, move);
		j = (j + RAIL2_ROTATION) % 36;
	}
}

#define RAIL3_SPIRALLENGTH 180
#define RAIL3_NUMROT 6
/*
==========================
CG_RailSpiral3 - tubes (altRail 3)
==========================
*/
static void CG_RailSpiral3(clientInfo_t* ci, vec3_t start, vec3_t end)
{
	vec3_t rotaxis[RAIL3_NUMROT], rotaxis2[RAIL3_NUMROT], second, direction, s;
	localEntity_t* le;
	refEntity_t*   re;
	float l, len, remaining, tubelength;
	int i, numTubes;

	VectorSubtract(end, start, direction);
	len = VectorNormalize(direction);
	PerpendicularVector(second, direction);
	for (i = 0; i < RAIL3_NUMROT; i++)
	{
		RotatePointAroundVector(rotaxis[i], direction, second, (float)(i * 360) / RAIL3_NUMROT);
		CrossProduct(direction, rotaxis[i], rotaxis2[i]);
		VectorScale(rotaxis[i], 10, rotaxis[i]);
		VectorScale(rotaxis2[i], 10, rotaxis2[i]);
	}
	numTubes = (int)(len / RAIL3_SPIRALLENGTH);
	if (numTubes < 1)
		numTubes = 1;
	tubelength = len / (float)numTubes;
	VectorScale(direction, tubelength, direction);
	VectorCopy(start, s);
	for (l = 0, i = 0; l < len; l += tubelength, i++)
	{
		remaining = (len - l) / (float)RAIL3_SPIRALLENGTH;
		if (remaining < 0.1f)
			return;
		le = CG_AllocLocalEntity();
		re = &le->refEntity;
		le->leType = LE_RAILTUBE;
		le->startTime = cg.time;
		le->endTime = cg.time + 800;
		le->lifeRate = 1.0f / (le->endTime - le->startTime);
		re->shaderTime = cg.time / 1000.0f;
		re->shaderRGBA[0] = (byte)(ci->colors.railRings[0] * 255);
		re->shaderRGBA[1] = (byte)(ci->colors.railRings[1] * 255);
		re->shaderRGBA[2] = (byte)(ci->colors.railRings[2] * 255);
		re->shaderRGBA[3] = 255;
		le->color[0] = ci->colors.railRings[0] * 0.75f;
		le->color[1] = ci->colors.railRings[1] * 0.75f;
		le->color[2] = ci->colors.railRings[2] * 0.75f;
		le->color[3] = 1.0f;
		re->nonNormalizedAxes = qtrue;
		VectorCopy(direction, re->axis[0]);
		VectorCopy(rotaxis[i % RAIL3_NUMROT], re->axis[1]);
		VectorCopy(rotaxis2[i % RAIL3_NUMROT], re->axis[2]);
		re->customShader = remaining < 0.5f ? cgs.media.ratRailTubeShader50 : cgs.media.ratRailTubeShader100;
		re->reType = RT_MODEL;
		re->rotation = 0;
		re->hModel = cgs.media.ratRailSpiralModel;
		re->renderfx = RF_NOSHADOW;
		VectorCopy(s, re->origin);
		VectorAdd(s, direction, s);
	}
}

/*
==========================
CG_RailTrail
==========================
*/
void CG_RailTrail(clientInfo_t* ci, vec3_t start, vec3_t end)
{
	vec3_t axis[36], move, move2, vec, temp;
	float  len;
	int    i, j, skip;
	localEntity_t* le;
	refEntity_t*   re;

	if (cg_altRail.integer == 1)
	{
		CG_RailTrail2(ci, start, end);
		return;
	}
	if (cg_altRail.integer >= 2)
	{
		float railTrailTime = (cg_railTrailTime.value < 300) ? 300 : cg_railTrailTime.value;
		start[2] -= 4;
		/* cg_railRingsRadius 0 = only beam (core), no spiral/rings */
		if (cg_railRingsRadius.value > 0.0f)
		{
			switch (cg_altRail.integer)
			{
				case 2:
					CG_RailSpiral2(ci, start, end);
					break;
				case 3:
					CG_RailSpiral3(ci, start, end);
					break;
				default:
					CG_RailSpiral(ci, start, end);
					break;
			}
		}
		le = CG_AllocLocalEntity();
		re = &le->refEntity;
		le->leType = LE_FADE_RGB;
		le->startTime = cg.time;
		le->endTime = cg.time + (int)railTrailTime;
		le->lifeRate = 1.0f / (le->endTime - le->startTime);
		re->shaderTime = cg.time / 1000.0f;
		re->reType = cg_altRailBeefy.integer ? RT_LIGHTNING : RT_RAIL_CORE;
		re->customShader = (cg_altRail.integer == 4 && cgs.media.ratRailCoreShaderFat) ? cgs.media.ratRailCoreShaderFat : cgs.media.ratRailCoreShader;
		VectorCopy(start, re->origin);
		VectorCopy(end, re->oldorigin);
		re->shaderRGBA[0] = (byte)(ci->colors.railCore[0] * 255);
		re->shaderRGBA[1] = (byte)(ci->colors.railCore[1] * 255);
		re->shaderRGBA[2] = (byte)(ci->colors.railCore[2] * 255);
		re->shaderRGBA[3] = 255;
		le->color[0] = ci->colors.railCore[0] * 0.75f;
		le->color[1] = ci->colors.railCore[1] * 0.75f;
		le->color[2] = ci->colors.railCore[2] * 0.75f;
		le->color[3] = 1.0f;
		AxisClear(re->axis);
		/* overlay for altRail 2-5 */
		le = CG_AllocLocalEntity();
		re = &le->refEntity;
		le->leType = LE_FADE_RGB_SIN;
		le->startTime = cg.time;
		le->endTime = cg.time + (int)((railTrailTime < 1200 ? railTrailTime : 1200) / 2.0f);
		le->lifeRate = 1.0f / (le->endTime - le->startTime);
		re->shaderTime = cg.time / 1000.0f;
		re->reType = cg_altRailBeefy.integer ? RT_LIGHTNING : RT_RAIL_CORE;
		re->customShader = (cg_altRail.integer == 4 && cgs.media.ratRailCoreShaderOverlayFat) ? cgs.media.ratRailCoreShaderOverlayFat : cgs.media.ratRailCoreShaderOverlay;
		VectorCopy(start, re->origin);
		VectorCopy(end, re->oldorigin);
		re->shaderRGBA[0] = re->shaderRGBA[1] = re->shaderRGBA[2] = re->shaderRGBA[3] = 255;
		le->color[0] = le->color[1] = le->color[2] = 1.0f;
		le->color[3] = 1.0f;
		AxisClear(re->axis);
		return;
	}
	// Default rail trail (cg_altRail.integer == 0)



	start[2] -= 4;
	VectorCopy(start, move);
	VectorSubtract(end, start, vec);
	len = VectorNormalize(vec);
	PerpendicularVector(temp, vec);
	for (i = 0 ; i < 36; i++)
	{
		RotatePointAroundVector(axis[i], vec, temp, i * 10);//banshee 2.4 was 10
	}

	le = CG_AllocLocalEntity();
	re = &le->refEntity;

	le->leType = LE_FADE_RGB;
	le->startTime = cg.time;
	le->endTime = cg.time + cg_railTrailTime.value;
	le->lifeRate = 1.0 / (le->endTime - le->startTime);

	re->shaderTime = cg.time / 1000.0f;
	re->reType = RT_RAIL_CORE;
	if (cg_nomip.integer & 0x20)
	{
		re->customShader = cgs.media.railCoreShaderNoPicMip;
	}
	else
	{
		re->customShader = cgs.media.railCoreShader;
	}

	VectorCopy(start, re->origin);
	VectorCopy(end, re->oldorigin);

	/* cg_teamRails */

	if (cg_teamRails.integer && cgs.gametype >= GT_TEAM)
	{
		float* tc;

		if (ci->team == TEAM_RED)
		{
			tc = cgs.beRedTeamColor;
			re->shaderRGBA[0] = tc[0] * 255;
			re->shaderRGBA[1] = tc[1] * 255;
			re->shaderRGBA[2] = tc[2] * 255;

			le->color[0] = tc[0] * 0.75;
			le->color[1] = tc[1] * 0.75;
			le->color[2] = tc[2] * 0.75;
		}
		else if (ci->team == TEAM_BLUE)
		{
			tc = cgs.beBlueTeamColor;
			re->shaderRGBA[0] = tc[0] * 255;
			re->shaderRGBA[1] = tc[1] * 255;
			re->shaderRGBA[2] = tc[2] * 255;

			le->color[0] = tc[0] * 0.75;
			le->color[1] = tc[1] * 0.75;
			le->color[2] = tc[2] * 0.75;
		}
	}
	else
	{
		re->shaderRGBA[0] = ci->colors.railCore[0] * 255;
		re->shaderRGBA[1] = ci->colors.railCore[1] * 255;
		re->shaderRGBA[2] = ci->colors.railCore[2] * 255;

		le->color[0] = ci->colors.railCore[0] * 0.75;
		le->color[1] = ci->colors.railCore[1] * 0.75;
		le->color[2] = ci->colors.railCore[2] * 0.75;
	}

	re->shaderRGBA[3] = 255;
	le->color[3] = 1.0f;

	AxisClear(re->axis);

	VectorMA(move, 20, vec, move);
	VectorScale(vec, cg_railRingsSpacing.integer, vec);

	if (cg_oldRail.integer != 0)
	{
		if (cg_railRingsSize.value > 0.0f)
		{
			le = CG_AllocLocalEntity();
			re = &le->refEntity;
			le->leType = LE_FADE_RGB;
			le->startTime = cg.time;
			le->endTime = cg.time + cg_railTrailTime.value;
			le->lifeRate = 1.0 / (le->endTime - le->startTime);

			re->shaderTime = cg.time / 1000.0f;
			re->reType = RT_RAIL_RINGS;
			re->radius = cg_railRingsSize.value;
			if (cg_nomip.integer & 0x20)
			{
				re->customShader = cgs.media.railRingsShaderNoPicMip;
			}
			else
			{
				re->customShader = cgs.media.railRingsShader;
			}
			VectorCopy(start, re->origin);
			VectorCopy(end, re->oldorigin);

			le->color[0] = ci->colors.railRings[0] * 0.75;
			le->color[1] = ci->colors.railRings[1] * 0.75;
			le->color[2] = ci->colors.railRings[2] * 0.75;
			le->color[3] = 1.0f;

			AxisClear(re->axis);
		}
		return;
	}
	if (cg_railRingsSize.value <= 0.0f)
		goto rail_trail_done_rings; /* no ring sprites when size 0 */
	skip = -1;

	j = 18;
	{
		/* Precompute common settings for ring segment loop */
		qhandle_t ringsShader = (cg_nomip.integer & 0x20) ? cgs.media.railRingsShaderNoPicMip : cgs.media.railRingsShader;
		float ringsRadius = cg_railRingsSize.value;
		float ringsColorR = ci->colors.railRings[0];
		float ringsColorG = ci->colors.railRings[1];
		float ringsColorB = ci->colors.railRings[2];
		byte shaderR = ringsColorR * 255;
		byte shaderG = ringsColorG * 255;
		byte shaderB = ringsColorB * 255;
		float leColorR = ringsColorR * 0.75f;
		float leColorG = ringsColorG * 0.75f;
		float leColorB = ringsColorB * 0.75f;
		float shaderTime = cg.time / 1000.0f;
		qboolean staticRings = cg_railStaticRings.integer;
		int rotationStep = cg_railRingsRotation.integer;
		float ringsRadiusVal = cg_railRingsRadius.value;

		for (i = 0; i < len; i += cg_railRingsSpacing.integer)
		{
			if (i != skip)
			{
				skip = i + cg_railRingsSpacing.integer;
				le = CG_AllocLocalEntity();
				re = &le->refEntity;
				le->leFlags = LEF_PUFF_DONT_SCALE;
				le->leType = LE_MOVE_SCALE_FADE;
				le->startTime = cg.time;
				le->endTime = cg.time + (i >> 1) + 600;
				le->lifeRate = 1.0 / (le->endTime - le->startTime);

				re->shaderTime = shaderTime;
				re->reType = RT_SPRITE;
				re->radius = ringsRadius;
				re->customShader = ringsShader;

				re->shaderRGBA[0] = shaderR;
				re->shaderRGBA[1] = shaderG;
				re->shaderRGBA[2] = shaderB;
				re->shaderRGBA[3] = 255;

				le->color[0] = leColorR;
				le->color[1] = leColorG;
				le->color[2] = leColorB;
				le->color[3] = 1.0f;
				le->pos.trType = staticRings ? TR_STATIONARY : TR_LINEAR;
				le->pos.trTime = cg.time;

				if (!rotationStep)
					VectorCopy(move, le->pos.trBase);
				else
				{
					VectorCopy(move, move2);
					VectorMA(move2, ringsRadiusVal, axis[j], move2);
					VectorCopy(move2, le->pos.trBase);
				}

				le->pos.trDelta[0] = axis[j][0] * 6;
				le->pos.trDelta[1] = axis[j][1] * 6;
				le->pos.trDelta[2] = axis[j][2] * 6;
			}

			VectorAdd(move, vec, move);

			if (rotationStep)
				j = j + rotationStep < 36 ? j + rotationStep : (j + rotationStep) % 36;
		}
	}
rail_trail_done_rings:
	;
}

/*
==========================
CG_RailTrail2 - WICKED!

Alternate Fire trail

FIXME: Kinda buggy on space maps(when you shoot into space & players) the rail trail disappears instantly.
==========================
*/
void CG_RailTrail2(clientInfo_t* ci, vec3_t start, vec3_t end)
{
	localEntity_t* le;
	refEntity_t* re;
	vec3_t adjustedStart, adjustedEnd;

	// Apply same offset as standard rail
	VectorCopy(start, adjustedStart);
	VectorCopy(end, adjustedEnd);
	adjustedStart[2] -= 4;

	// core beam
	le = CG_AllocLocalEntity();
	re = &le->refEntity;

	le->leType = LE_FADE_RGB;
	le->startTime = cg.time;
	le->endTime = cg.time + cg_railTrailTime.value;
	le->lifeRate = 1.0 / (le->endTime - le->startTime);

	re->shaderTime = cg.time / 1000.0f;
	re->reType = RT_RAIL_CORE;
	re->customShader = cgs.media.railCoreShader;

	VectorCopy(adjustedStart, re->origin);
	VectorCopy(adjustedEnd, re->oldorigin);

	le->color[0] = ci->colors.railCore[0] * 0.75;
	le->color[1] = ci->colors.railCore[1] * 0.75;
	le->color[2] = ci->colors.railCore[2] * 0.75;
	le->color[3] = 1.0f;

	AxisClear(re->axis);

	// spiral effect entity - uses railRings color for proper enemy/team/self detection
	le = CG_AllocLocalEntity();
	re = &le->refEntity;
	//le->generic1 = ci->team;
	le->leType = LE_RAIL_EFFECT;
	le->startTime = cg.time;
	le->endTime = cg.time + cg_railTrailTime.value;

	le->lifeRate = 1.0 / (le->endTime - le->startTime);

	re->shaderTime = cg.time / 1000.0f;
	re->reType = RT_RAIL_CORE;
	re->customShader = cgs.media.railCoreShader;

	VectorCopy(adjustedStart, re->origin);
	VectorCopy(adjustedEnd, re->oldorigin);

	// Use railRings color for spiral particles (like standard rail rings)
	le->color[0] = ci->colors.railRings[0] * 0.75;
	le->color[1] = ci->colors.railRings[1] * 0.75;
	le->color[2] = ci->colors.railRings[2] * 0.75;
	le->color[3] = 1.0f;

	AxisClear(re->axis);
}

#define RAIL_EFFECT_MAX_SEGMENTS    64
#define RAIL_EFFECT_BASE_SPACING    16

/*
sin in half-degree steps. A trail can have hundreds of segments with three trig
syscalls each, and the angles here are whole degrees anyway.
*/
#define RAIL_SIN_STEPS 720

static float railSinTable[RAIL_SIN_STEPS];
static qboolean railSinTableReady;

static void CG_RailSinTableInit(void)
{
	int k;

	for (k = 0; k < RAIL_SIN_STEPS; k++)
	{
		railSinTable[k] = sin((float)k * (float)M_PI / 360.0f);
	}
	railSinTableReady = qtrue;
}

/*
====================
CG_AddRailEffect - CG_RailTrail2 effect(AF trail)
====================
*/
void CG_AddRailEffect(localEntity_t* le)
{
	refEntity_t* re;
	refEntity_t particle;
	vec3_t forward, right, up, posx, posy, pos, oldpos, move, vec;
	float c, len, radius, sn, cs, spacing, fade, invLen;
	int i, r, g, b, step, maxStep, timeDeg, k;

	if (cg_railRingsRadius.value <= 0.0f)
	{
		return;
	}

	if (!railSinTableReady)
	{
		CG_RailSinTableInit();
	}

	re = &le->refEntity;
	c = (le->endTime - cg.time) * le->lifeRate;
	if (c <= 0.0f)
	{
		return;
	}
	c *= 0xff;
	fade = c / 0xff;

	VectorCopy(re->origin, move);
	VectorSubtract(re->oldorigin, re->origin, vec);

	VectorCopy(vec, forward);
	VectorNormalize(forward);
	PerpendicularVector(right, forward);
	CrossProduct(forward, right, up);

	len = VectorNormalize(vec);
	if (len <= 0.0f)
	{
		return;
	}

	spacing = (float)RAIL_EFFECT_BASE_SPACING;
	maxStep = (int)(len / spacing);
	if (maxStep > RAIL_EFFECT_MAX_SEGMENTS)
	{
		spacing = len / (float)RAIL_EFFECT_MAX_SEGMENTS;
		maxStep = RAIL_EFFECT_MAX_SEGMENTS;
	}
	VectorScale(vec, spacing, vec);
	invLen = 1.0f / len;

	r = (int)(le->color[0] / 0.75f * 255.0f * fade);
	g = (int)(le->color[1] / 0.75f * 255.0f * fade);
	b = (int)(le->color[2] / 0.75f * 255.0f * fade);

	memset(&particle, 0, sizeof(particle));
	particle.reType = RT_RAIL_CORE;
	particle.customShader = cgs.media.railCoreShader;
	particle.shaderRGBA[0] = r;
	particle.shaderRGBA[1] = g;
	particle.shaderRGBA[2] = b;
	particle.shaderRGBA[3] = (int)(c * le->color[3]);
	AxisClear(particle.axis);

	VectorCopy(move, oldpos);
	timeDeg = cg.time % 360;

	for (step = 0; step < maxStep; step++)
	{
		i = (int)(step * spacing);

		/* i / len goes from 0 to 1, half a circle in half-degree steps */
		k = (int)((float)i * invLen * 360.0f);
		if (k > 360)
		{
			k = 360;
		}
		radius = cg_railRingsRadius.value * railSinTable[k] * fade;

		/* the angle is 2 * (i - timeDeg) whole degrees, which is 4 * (i - timeDeg) table steps */
		k = (4 * (i - timeDeg)) % RAIL_SIN_STEPS;
		if (k < 0)
		{
			k += RAIL_SIN_STEPS;
		}
		sn = railSinTable[k];
		cs = railSinTable[(k + RAIL_SIN_STEPS / 4) % RAIL_SIN_STEPS];

		VectorScale(right, cs, posx);
		VectorScale(up, sn, posy);
		VectorAdd(posx, posy, pos);
		VectorScale(pos, radius, pos);
		VectorAdd(pos, move, pos);

		if (step > 0)
		{
			VectorCopy(pos, particle.origin);
			VectorCopy(oldpos, particle.oldorigin);
			trap_R_AddRefEntityToScene(&particle);
		}

		VectorAdd(move, vec, move);
		VectorCopy(pos, oldpos);
	}
}

/*
==========================
CG_RocketTrail
==========================
*/
static void CG_RocketTrail(centity_t* ent, const weaponInfo_t* wi)
{
	int     step = 50;
	vec3_t  origin, lastPos;
	int     t;
	int     startTime, contents;
	int     lastContents;
	entityState_t*   es;
	vec3_t  up;
	float radius = 0;
	int flags = 0;

	if (cg_noProjectileTrail.integer)
	{
		return;
	}

	up[0] = 0;
	up[1] = 0;
	up[2] = 0;

	if (wi == &cg_weapons[WP_GRENADE_LAUNCHER])
		step = cg_smokedensity_gl.integer;
	else
		step = cg_smokedensity_rl.integer;

	if (step < 5)
	{
		step = 5;
	}
	else if (step > 100)
	{
		step = 100;
	}

	es = &ent->currentState;
	startTime = ent->trailTime;
	t = step * ((startTime + step) / step);

	BG_EvaluateTrajectory(&es->pos, cg.time, origin);
	contents = CG_PointContents(origin, -1);

	// if object (e.g. grenade) is stationary, don't toss up smoke
	if (es->pos.trType == TR_STATIONARY)
	{
		ent->trailTime = cg.time;
		return;
	}

	BG_EvaluateTrajectory(&es->pos, ent->trailTime, lastPos);
	lastContents = CG_PointContents(lastPos, -1);

	ent->trailTime = cg.time;

	if (contents & (CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA))
	{
		if (contents & lastContents & CONTENTS_WATER)
		{
			CG_BubbleTrail(lastPos, origin, 8);
		}
		return;
	}
	else if (wi == &cg_weapons[WP_GRENADE_LAUNCHER])
	{
		if (cg_smokedensity_gl.integer >= 1 && cg_smokedensity_gl.integer <= 100)
			step = cg_smokedensity_gl.integer;
		radius = (cg_smokeradius_gl.value >= 0) ? cg_smokeradius_gl.value : 64.0f;
		flags = (cg_smokegrowth_gl.integer != 0) ? 0 : LEF_PUFF_DONT_SCALE;
	}
	else
	{
		if (cg_smokedensity_rl.integer >= 1 && cg_smokedensity_rl.integer <= 100)
			step = cg_smokedensity_rl.integer;
		radius = (cg_smokeradius_rl.value >= 0) ? cg_smokeradius_rl.value : 64.0f;
		flags = (cg_smokegrowth_rl.integer != 0) ? 0 : LEF_PUFF_DONT_SCALE;
	}

	for (; t <= ent->trailTime ; t += step)
	{
		BG_EvaluateTrajectory(&es->pos, t, lastPos);

		(void)CG_SmokePuff(lastPos, up,
		                   radius,
		                   1, 1, 1, 0.33f,
		                   wi->wiTrailTime,
		                   t,
		                   0,
		                   flags,
		                   (cg_nomip.integer & 256) ? cgs.media.smokePuffNoPicMipShader : cgs.media.smokePuffShader);
	}

}

/*
==========================
CG_GrappleTrail
==========================
*/
void CG_GrappleTrail(centity_t* ent, const weaponInfo_t* wi)
{
	vec3_t  origin;
	entityState_t*   es;
	vec3_t          forward, up;
	refEntity_t     beam;

	es = &ent->currentState;

	BG_EvaluateTrajectory(&es->pos, cg.time, origin);
	ent->trailTime = cg.time;

	memset(&beam, 0, sizeof(beam));
	//FIXME adjust for muzzle position
	VectorCopy(cg_entities[ ent->currentState.otherEntityNum ].lerpOrigin, beam.origin);
	beam.origin[2] += 26;
	AngleVectors(cg_entities[ ent->currentState.otherEntityNum ].lerpAngles, forward, NULL, up);
	VectorMA(beam.origin, -6, up, beam.origin);
	VectorCopy(origin, beam.oldorigin);

	if (Distance(beam.origin, beam.oldorigin) < 64)
		return; // Don't draw if close

	beam.reType = RT_LIGHTNING;
	beam.customShader = cgs.media.grappleRopeShader ? cgs.media.grappleRopeShader : cgs.media.lightningShader;

	AxisClear(beam.axis);
	beam.shaderRGBA[0] = 0xff;
	beam.shaderRGBA[1] = 0xff;
	beam.shaderRGBA[2] = 0xff;
	beam.shaderRGBA[3] = 0xff;
	trap_R_AddRefEntityToScene(&beam);
}

void CG_UpdateWeaponDlightColor(weapon_t weapon)
{
	static const vmCvar_t* weaponCvars[WP_NUM_WEAPONS] =
	{
		NULL, //WP_NONE
		&cg_dlightGauntlet, //WP_GAUNTLET
		&cg_dlightMG,//WP_MACHINEGUN
		&cg_dlightSG,//WP_SHOTGUN
		&cg_dlightGL,//WP_GRENADE_LAUNCHER
		&cg_dlightRL,//WP_ROCKET_LAUNCHER
		&cg_dlightLG,//WP_LIGHTNING
		&cg_dlightRG,//WP_RAILGUN
		&cg_dlightPG,//WP_PLASMAGUN
		&cg_dlightBFG,//WP_BFG
		NULL,//WP_GRAPPLING_HOOK
	};
	const vmCvar_t* cvar;
	weaponInfo_t* info;
	vec4_t color;

	if (weapon <= WP_NONE || weapon >= WP_NUM_WEAPONS || ((cvar = weaponCvars[weapon]) == NULL))
	{
		return;
	}

	info = &cg_weapons[weapon];
	if (!info->registered)
	{
		return;
	}

	info->dlightColorIsSet = (cvar->string[0] && CG_ParseColorStr(cvar->string, color)) ? qtrue : qfalse;
	if (info->dlightColorIsSet)
	{
		VectorCopy(color, info->flashDlightColor);
		VectorCopy(color, info->missileDlightColor);
		VectorCopy(color, info->explosionDlightColor);
	}
	else if (weapon == WP_ROCKET_LAUNCHER && cg_newRocket.integer)
	{
		/* cg_newRocket: white light by default */
		VectorSet(info->flashDlightColor, 1.0f, 1.0f, 1.0f);
		VectorSet(info->missileDlightColor, 1.0f, 1.0f, 1.0f);
		VectorSet(info->explosionDlightColor, 1.0f, 1.0f, 1.0f);
	}
	else
	{
		VectorCopy(info->baseFlashDlightColor, info->flashDlightColor);
		VectorCopy(info->baseMissileDlightColor, info->missileDlightColor);
		VectorCopy(info->baseFlashDlightColor, info->explosionDlightColor);
	}
}

/*
=================
CG_FlashColorShaderName

Railgun flashes already take their color from the shader in pak0, grapple has no color setting.
=================
*/
static const char* CG_FlashColorShaderName(weapon_t weapon)
{
	switch (weapon)
	{
		case WP_GAUNTLET:
			return "models/weapons2/gauntlet/gauntlet3_color";
		case WP_MACHINEGUN:
			return "models/weapons2/machinegun/f_machinegun_color";
		case WP_SHOTGUN:
			return "models/weapons2/shotgun/f_shotgun_color";
		case WP_GRENADE_LAUNCHER:
			return "models/weapons2/grenadel/f_grenadel_color";
		case WP_ROCKET_LAUNCHER:
			return "models/weapons2/rocketl/f_rocketl_color";
		case WP_LIGHTNING:
			return "models/weapons2/lightning/f_lightning_color";
		case WP_PLASMAGUN:
			return "models/weapons2/plasma/f_plasma_color";
		case WP_BFG:
			return "models/weapons2/bfg/f_bfg_color";
		default:
			return NULL;
	}
}

/*
=================
CG_RegisterWeapon

The server says this item is used on this level
=================
*/
void CG_RegisterWeapon(int weaponNum)
{
	int i;
	gitem_t* item;
	gitem_t* ammo;
	weaponInfo_t* weaponInfo;
	float mins[3];
	char path[64];
	float maxs[3];

	// weapon numbers from entity / player state are not trusted: nothing outside
	// the weapon table is registered
	if (weaponNum <= 0 || weaponNum >= MAX_WEAPONS) return;

	weaponInfo = &cg_weapons[weaponNum];

	if (weaponInfo->registered) return;

	memset(weaponInfo, 0, sizeof(weaponInfo_t));
	weaponInfo->registered = qtrue;

	for (item = bg_itemlist + 1 ; item->classname ; item++)
	{
		if (item->giType == IT_WEAPON && item->giTag == weaponNum)
		{
			weaponInfo->item = item;
			break;
		}
	}
	if (!item->classname)
	{
		CG_Error("Couldn't find weapon %i", weaponNum);
	}
	CG_RegisterItemVisuals(item - bg_itemlist);

	// load cmodel before model so filecache works
	weaponInfo->weaponModel = trap_R_RegisterModel(item->world_model[0]);

	// calc midpoint for rotation
	trap_R_ModelBounds(weaponInfo->weaponModel, mins, maxs);
	for (i = 0 ; i < 3 ; i++)
	{
		weaponInfo->weaponMidpoint[i] = mins[i] + 0.5 * (maxs[i] - mins[i]);
	}

	weaponInfo->weaponIcon = trap_R_RegisterShader(item->icon);
	weaponInfo->ammoIcon = trap_R_RegisterShader(item->icon);

	for (ammo = bg_itemlist + 1 ; ammo->classname ; ammo++)
	{
		if (ammo->giType == IT_AMMO && ammo->giTag == weaponNum)
		{
			break;
		}
	}
	if (ammo->classname && ammo->world_model[0])
	{
		weaponInfo->ammoModel = trap_R_RegisterModel(ammo->world_model[0]);
	}
	strcpy(path, item->world_model[0]);
	COM_StripExtension(path, path);
	strcat(path, "_flash.md3");
	weaponInfo->flashModel = trap_R_RegisterModel(path);

	strcpy(path, item->world_model[0]);
	COM_StripExtension(path, path);
	strcat(path, "_barrel.md3");
	weaponInfo->barrelModel = trap_R_RegisterModel(path);

	strcpy(path, item->world_model[0]);
	COM_StripExtension(path, path);
	strcat(path, "_hand.md3");
	weaponInfo->handsModel = trap_R_RegisterModel(path);

	if (!weaponInfo->handsModel)
	{
		weaponInfo->handsModel = trap_R_RegisterModel("models/weapons2/shotgun/shotgun_hand.md3");
	}

	weaponInfo->loopFireSound = qfalse;

	switch (weaponNum)
	{
		case WP_GAUNTLET:
			MAKERGB(weaponInfo->flashDlightColor, 0.6f, 0.6f, 1.0f);
			weaponInfo->firingSound = trap_S_RegisterSound("sound/weapons/melee/fstrun.wav", qfalse);
			weaponInfo->flashSound[0] = trap_S_RegisterSound("sound/weapons/melee/fstatck.wav", qfalse);
			break;

		case WP_LIGHTNING:
			MAKERGB(weaponInfo->flashDlightColor, 0.6f, 0.6f, 1.0f);
			weaponInfo->readySound = trap_S_RegisterSound("sound/weapons/melee/fsthum.wav", qfalse);
			weaponInfo->firingSound = trap_S_RegisterSound("sound/weapons/lightning/lg_hum.wav", qfalse);

			weaponInfo->flashSound[0] = trap_S_RegisterSound("sound/weapons/lightning/lg_fire.wav", qfalse);



			{
				int altMisses;

				altMisses = 0;
				for (i = 0; i < MAX_ALT_SHADERS; ++i)
				{
					if (i == 0)//cg_altLightning 0
					{
						cgs.media.lightningBolt[0] = trap_R_RegisterShader("lightningBoltNew");
						cgs.media.lightningBoltNoPicMip[0] = trap_R_RegisterShader("lightningBoltNewNoPicMip");
						cgs.media.enemyLightningBolt[0] = trap_R_RegisterShader("enemyLightningBoltNew");
						cgs.media.enemyLightningBoltNoPicMip[0] = trap_R_RegisterShader("enemyLightningBoltNewNoPicMip");
						if (!cgs.media.lightningBoltNoPicMip[0])
						{
							cgs.media.lightningBoltNoPicMip[0] = cgs.media.lightningBolt[0];
						}
						if (!cgs.media.enemyLightningBoltNoPicMip[0])
						{
							cgs.media.enemyLightningBoltNoPicMip[0] = cgs.media.enemyLightningBolt[0];
						}
					}
					else if (i == 1)//cg_altLightning 1
					{
						cgs.media.lightningBolt[1] = trap_R_RegisterShader("lightningBolt");
						cgs.media.lightningBoltNoPicMip[1] = trap_R_RegisterShader("lightningBoltNoPicMip");
						cgs.media.enemyLightningBolt[1] = trap_R_RegisterShader("enemyLightningBolt");
						cgs.media.enemyLightningBoltNoPicMip[1] = trap_R_RegisterShader("enemyLightningBoltNoPicMip");
						if (!cgs.media.lightningBoltNoPicMip[1])
						{
							cgs.media.lightningBoltNoPicMip[1] = cgs.media.lightningBolt[1];
						}
						if (!cgs.media.enemyLightningBoltNoPicMip[1])
						{
							cgs.media.enemyLightningBoltNoPicMip[1] = cgs.media.enemyLightningBolt[1];
						}
					}
					else if (altMisses >= 2)//cg_altLightning > 1, stop after two missing in a row
					{
						cgs.media.lightningBolt[i] = cgs.media.lightningBolt[0];
						cgs.media.enemyLightningBolt[i] = cgs.media.enemyLightningBolt[0];
						cgs.media.lightningBoltNoPicMip[i] = cgs.media.lightningBolt[i];
						cgs.media.enemyLightningBoltNoPicMip[i] = cgs.media.enemyLightningBolt[i];
					}
					else //cg_altLightning > 1
					{
						qhandle_t bolt;

						bolt = trap_R_RegisterShader(va("lightningBoltNew%i", i));
						cgs.media.enemyLightningBolt[i] = trap_R_RegisterShader(va("enemyLightningBoltNew%i", i));
						if (!bolt)
						{
							altMisses++;
							cgs.media.lightningBolt[i] = cgs.media.lightningBolt[0];
						}
						else
						{
							altMisses = 0;
							cgs.media.lightningBolt[i] = bolt;
						}
						if (!cgs.media.enemyLightningBolt[i])
						{
							cgs.media.enemyLightningBolt[i] = cgs.media.enemyLightningBolt[0];
						}
						cgs.media.lightningBoltNoPicMip[i] = trap_R_RegisterShader(va("lightningBoltNewNoPicMip%i", i));
						cgs.media.enemyLightningBoltNoPicMip[i] = trap_R_RegisterShader(va("enemyLightningBoltNewNoPicMip%i", i));
						if (!cgs.media.lightningBoltNoPicMip[i])
						{
							cgs.media.lightningBoltNoPicMip[i] = cgs.media.lightningBolt[i];
						}
						if (!cgs.media.enemyLightningBoltNoPicMip[i])
						{
							cgs.media.enemyLightningBoltNoPicMip[i] = cgs.media.enemyLightningBolt[i];
						}
					}
				}
			}

			cgs.media.lightningExplosionModel = trap_R_RegisterModel("models/weaphits/crackle.md3");

			cgs.media.sfx_lghit1 = trap_S_RegisterSound("sound/weapons/lightning/lg_hit.wav", qfalse);
			cgs.media.sfx_lghit2 = trap_S_RegisterSound("sound/weapons/lightning/lg_hit2.wav", qfalse);
			cgs.media.sfx_lghit3 = trap_S_RegisterSound("sound/weapons/lightning/lg_hit3.wav", qfalse);

			break;

		case WP_GRAPPLING_HOOK:
			MAKERGB(weaponInfo->flashDlightColor, 0.6f, 0.6f, 1.0f);
			weaponInfo->missileModel = trap_R_RegisterModel("models/weapons2/grapple2/grapple_grip.md3");
			weaponInfo->missileTrailFunc = CG_GrappleTrail;
			weaponInfo->missileDlight = 200;
			weaponInfo->wiTrailTime = 2000;
			weaponInfo->trailRadius = 64;
			MAKERGB(weaponInfo->missileDlightColor, 1, 0.75f, 0);
			weaponInfo->readySound = trap_S_RegisterSound("sound/weapons/melee/fsthum.wav", qfalse);
			weaponInfo->firingSound = trap_S_RegisterSound("sound/weapons/melee/fstrun.wav", qfalse);
			trap_R_RegisterShader("models/weapons2/grapple2/ball");
			trap_R_RegisterShader("models/weapons2/grapple2/spikes");
			cgs.media.grappleRopeShader = trap_R_RegisterShader("grappleRope");
			break;

		case WP_MACHINEGUN:
			MAKERGB(weaponInfo->flashDlightColor, 1, 1, 0);
			weaponInfo->flashSound[0] = trap_S_RegisterSound("sound/weapons/machinegun/machgf1b.wav", qfalse);
			weaponInfo->flashSound[1] = trap_S_RegisterSound("sound/weapons/machinegun/machgf2b.wav", qfalse);
			weaponInfo->flashSound[2] = trap_S_RegisterSound("sound/weapons/machinegun/machgf3b.wav", qfalse);
			weaponInfo->flashSound[3] = trap_S_RegisterSound("sound/weapons/machinegun/machgf4b.wav", qfalse);
			weaponInfo->ejectBrassFunc = CG_MachineGunEjectBrass;
			cgs.media.bulletExplosionShader = trap_R_RegisterShader("bulletExplosion");
			cgs.media.bulletExplosionShaderNoPicMip = trap_R_RegisterShader("bulletExplosionNoPicMip");
			if (!cgs.media.bulletExplosionShaderNoPicMip)
			{
				cgs.media.bulletExplosionShaderNoPicMip = cgs.media.bulletExplosionShader;
			}
			break;

		case WP_SHOTGUN:
			MAKERGB(weaponInfo->flashDlightColor, 1, 1, 0);
			weaponInfo->flashSound[0] = trap_S_RegisterSound("sound/weapons/shotgun/sshotf1b.wav", qfalse);
			weaponInfo->ejectBrassFunc = CG_ShotgunEjectBrass;
			break;

		case WP_ROCKET_LAUNCHER:
			weaponInfo->missileModel = trap_R_RegisterModel("models/ammo/rocket/rocket.md3");
			weaponInfo->missileSound = trap_S_RegisterSound("sound/weapons/rocket/rockfly.wav", qfalse);
			weaponInfo->missileTrailFunc = CG_RocketTrail;
			weaponInfo->missileDlight = 200;
			weaponInfo->wiTrailTime = 2000;
			weaponInfo->trailRadius = 64;

			MAKERGB(weaponInfo->missileDlightColor, 1, 0.75f, 0);
			MAKERGB(weaponInfo->flashDlightColor, 1, 0.75f, 0);

			weaponInfo->flashSound[0] = trap_S_RegisterSound("sound/weapons/rocket/rocklf1a.wav", qfalse);
			cgs.media.rocketExplosionShader = trap_R_RegisterShader("rocketExplosion");
			cgs.media.rocketExplosionShaderNoPicMip = trap_R_RegisterShader("rocketExplosionNoPicMip");
			if (!cgs.media.rocketExplosionShaderNoPicMip)
			{
				cgs.media.rocketExplosionShaderNoPicMip = cgs.media.rocketExplosionShader;
			}
			cgs.media.rocketNewModel = trap_R_RegisterModel("models/ammo/rocket_new/rocket.md3");
			cgs.media.rocketNewExplosionShader = trap_R_RegisterShader("rocketExplosionNew");
			cgs.media.rocketNewExplosionShaderNoPicMip = trap_R_RegisterShader("rocketExplosionNewNoPicMip");
			if (!cgs.media.rocketNewExplosionShader)
			{
				cgs.media.rocketNewExplosionShader = cgs.media.rocketExplosionShader;
			}
			if (!cgs.media.rocketNewExplosionShaderNoPicMip)
			{
				cgs.media.rocketNewExplosionShaderNoPicMip = cgs.media.rocketNewExplosionShader;
			}
			break;

		case WP_GRENADE_LAUNCHER:
			weaponInfo->missileModel = trap_R_RegisterModel("models/ammo/grenade1.md3");
			weaponInfo->missileTrailFunc = CG_RocketTrail;
			weaponInfo->wiTrailTime = 700;
			weaponInfo->trailRadius = 32;
			MAKERGB(weaponInfo->flashDlightColor, 1, 0.70f, 0);
			weaponInfo->flashSound[0] = trap_S_RegisterSound("sound/weapons/grenade/grenlf1a.wav", qfalse);
			cgs.media.grenadeExplosionShader = trap_R_RegisterShader("grenadeExplosion");
			cgs.media.grenadeExplosionShaderNoPicMip = trap_R_RegisterShader("grenadeExplosionNoPicMip");
			if (!cgs.media.grenadeExplosionShaderNoPicMip)
			{
				cgs.media.grenadeExplosionShaderNoPicMip = cgs.media.grenadeExplosionShader;
			}
			break;

		case WP_PLASMAGUN:
			weaponInfo->missileSound = trap_S_RegisterSound("sound/weapons/plasma/lasfly.wav", qfalse);
			weaponInfo->missileDlight = 150;
			MAKERGB(weaponInfo->missileDlightColor, 0.6f, 0.6f, 1.0f);
			MAKERGB(weaponInfo->flashDlightColor, 0.6f, 0.6f, 1.0f);
			weaponInfo->flashSound[0] = trap_S_RegisterSound("sound/weapons/plasma/hyprbf1a.wav", qfalse);
			cgs.media.plasmaExplosionShader = trap_R_RegisterShader("plasmaExplosion");
			cgs.media.plasmaExplosionShaderNoPicMip = trap_R_RegisterShader("plasmaExplosionNoPicMip");
			if (!cgs.media.plasmaExplosionShaderNoPicMip)
			{
				cgs.media.plasmaExplosionShaderNoPicMip = cgs.media.plasmaExplosionShader;
			}

			cgs.media.plasmaNewExplosionShader = trap_R_RegisterShader("plasmanewExplosion");
			if (!cgs.media.plasmaNewExplosionShader)
			{
				cgs.media.plasmaNewExplosionShader = cgs.media.plasmaExplosionShader;
			}

			cgs.media.plasmaNewExplosionShaderNoPicMip = trap_R_RegisterShader("plasmanewExplosionNoPicMip");
			if (!cgs.media.plasmaNewExplosionShaderNoPicMip)
			{
				cgs.media.plasmaNewExplosionShaderNoPicMip = cgs.media.plasmaExplosionShader;
			}

			cgs.media.plasmaOldExplosionShader = trap_R_RegisterShader("plasmaExplosion_old");
			if (!cgs.media.plasmaOldExplosionShader)
			{
				cgs.media.plasmaOldExplosionShader = cgs.media.plasmaExplosionShader;
			}

			cgs.media.plasmaExplosionColorShader = trap_R_RegisterShader("plasmaExplosion2");
			cgs.media.plasmaExplosionColorOldShader = trap_R_RegisterShader("plasmaExplosion2_old");
			if (!cgs.media.plasmaExplosionColorOldShader)
			{
				cgs.media.plasmaExplosionColorOldShader = cgs.media.plasmaExplosionColorShader;
			}

			cgs.media.plasmaExplosionQLShader = trap_R_RegisterShader("plasmaExplosionQL");
			if (!cgs.media.plasmaExplosionQLShader)
				cgs.media.plasmaExplosionQLShader = cgs.media.plasmaExplosionShader;

			cgs.media.railRingsShader = trap_R_RegisterShader("railDisc");
			cgs.media.railRingsShaderNoPicMip = trap_R_RegisterShader("railDiscNoPicMip");
			if (!cgs.media.railRingsShaderNoPicMip)
			{
				cgs.media.railRingsShaderNoPicMip = cgs.media.railRingsShader;
			}
			break;

		case WP_RAILGUN:
			weaponInfo->readySound = trap_S_RegisterSound("sound/weapons/railgun/rg_hum.wav", qfalse);
			MAKERGB(weaponInfo->flashDlightColor, 1, 0.5f, 0);
			weaponInfo->flashSound[0] = trap_S_RegisterSound("sound/weapons/railgun/railgf1a.wav", qfalse);

			cgs.media.railExplosionShader = trap_R_RegisterShader("railExplosion");
			cgs.media.railExplosionShaderNoPicMip = trap_R_RegisterShader("railExplosionNoPicMip");
			if (!cgs.media.railExplosionShaderNoPicMip)
			{
				cgs.media.railExplosionShaderNoPicMip = cgs.media.railExplosionShader;
			}

			cgs.media.railRingsShader = trap_R_RegisterShader("railDisc");
			cgs.media.railRingsShaderNoPicMip = trap_R_RegisterShader("railDiscNoPicMip");
			if (!cgs.media.railRingsShaderNoPicMip)
			{
				cgs.media.railRingsShaderNoPicMip = cgs.media.railRingsShader;
			}

			cgs.media.railCoreShader = trap_R_RegisterShader("railCore");
			cgs.media.railCoreShaderNoPicMip = trap_R_RegisterShader("railCoreNoPicMip");
			if (!cgs.media.railCoreShaderNoPicMip)
			{
				cgs.media.railCoreShaderNoPicMip = cgs.media.railCoreShader;
			}
			/* altRail 2,3,4,5: register all shaders once so no vid_restart needed */
			cgs.media.ratRailCoreShader = trap_R_RegisterShader("ratRailCore");
			cgs.media.ratRailCoreShaderOverlay = trap_R_RegisterShader("ratRailCoreOverlay");
			cgs.media.ratRailCoreShaderFat = trap_R_RegisterShader("ratRailCoreFat");
			cgs.media.ratRailCoreShaderOverlayFat = trap_R_RegisterShader("ratRailCoreOverlayFat");
			cgs.media.ratRailSpiralModel = trap_R_RegisterModel("models/ammo/rail/railTube.md3");
			cgs.media.ratRailTubeShader100 = trap_R_RegisterShader("railTube100");
			cgs.media.ratRailTubeShader50 = trap_R_RegisterShader("railTube50");
			{
				int ri;
				for (ri = 0; ri < NUM_RAILSPIRALSHADERS; ri++)
				{
					cgs.media.ratRailSpiralShaders[ri] = trap_R_RegisterShader(va("ratRailSpiralLightning%i", ri));
				}
			}
			break;

		case WP_BFG:
			weaponInfo->readySound = trap_S_RegisterSound("sound/weapons/bfg/bfg_hum.wav", qfalse);
			MAKERGB(weaponInfo->flashDlightColor, 1, 0.7f, 1);
			weaponInfo->flashSound[0] = trap_S_RegisterSound("sound/weapons/bfg/bfg_fire.wav", qfalse);
			cgs.media.bfgExplosionShader = trap_R_RegisterShader("bfgExplosion");
			cgs.media.bfgExplosionShaderNoPicMip = trap_R_RegisterShader("bfgExplosionNoPicMip");
			MAKERGB(weaponInfo->missileDlightColor, 0, 1, 0);
			weaponInfo->missileDlight = 200;
			weaponInfo->wiTrailTime = 2000;
			weaponInfo->trailRadius = 64;
			if (!cgs.media.bfgExplosionShaderNoPicMip)
			{
				cgs.media.bfgExplosionShaderNoPicMip = cgs.media.bfgExplosionShader;
			}
			weaponInfo->missileModel = trap_R_RegisterModel("models/weaphits/bfg.md3");
			weaponInfo->missileSound = trap_S_RegisterSound("sound/weapons/rocket/rockfly.wav", qfalse);
			break;

		default:
			MAKERGB(weaponInfo->flashDlightColor, 1, 1, 1);
			weaponInfo->flashSound[0] = trap_S_RegisterSound("sound/weapons/rocket/rocklf1a.wav", qfalse);
			break;
	}
	VectorCopy(weaponInfo->flashDlightColor, weaponInfo->baseFlashDlightColor);
	VectorCopy(weaponInfo->missileDlightColor, weaponInfo->baseMissileDlightColor);
	if (CG_FlashColorShaderName(weaponNum))
	{
		weaponInfo->flashColorShader = trap_R_RegisterShader(CG_FlashColorShaderName(weaponNum));
	}
	CG_UpdateWeaponDlightColor(weaponNum);
}

/*
=================
CG_UnregisterItemVisualForPowerup

So quad / enviro visuals can switch between vanilla and dye world models when color cvars change.
=================
*/
void CG_UnregisterItemVisualForPowerup(powerup_t pw)
{
	const gitem_t* it;

	it = BG_FindItemForPowerup(pw);
	if (!it)
	{
		return;
	}
	cg_items[ITEM_INDEX(it)].registered = qfalse;
}

/*
=================
CG_RegisterItemVisuals

The server says this item is used on this level
=================
*/
void CG_RegisterItemVisuals(int itemNum)
{
	itemInfo_t*      itemInfo;
	gitem_t*         item;

	if (itemNum < 0 || itemNum >= bg_numItems)
	{
		CG_Error("CG_RegisterItemVisuals: itemNum %d out of range [0-%d]", itemNum, bg_numItems - 1);
	}

	itemInfo = &cg_items[ itemNum ];
	if (itemInfo->registered)
	{
		return;
	}

	item = &bg_itemlist[ itemNum ];

	memset(itemInfo, 0, sizeof(itemInfo_t));
	itemInfo->registered = qtrue;

	/* item 0 is the empty one ("no holdable", "no pickup"): nothing to load */
	if (!item->classname)
	{
		return;
	}

	if (item->world_model[0])
	{
		itemInfo->models[0] = trap_R_RegisterModel(item->world_model[0]);
	}

	itemInfo->icon = item->icon ? trap_R_RegisterShader(item->icon) : 0;

	if (item->giType == IT_WEAPON)
	{
		CG_RegisterWeapon(item->giTag);
	}

	//
	// powerups have an accompanying ring or sphere
	//
	if (item->giType == IT_POWERUP || item->giType == IT_HEALTH ||
	        item->giType == IT_ARMOR || item->giType == IT_HOLDABLE)
	{
		if (item->world_model[1])
		{
			itemInfo->models[1] = trap_R_RegisterModel(item->world_model[1]);
		}
	}

	{
		const bg_customItemVisuals_t* cv;
		int j;

		cv = BG_CustomItemVisualsFind(item->classname);
		if (cv)
		{
			qboolean useDyeVisuals = qtrue;
			qboolean useDyeFlagModels = qtrue;
			qboolean useDyeFlagIcon = qtrue;
			qhandle_t dyeIcon = 0;

			if (!Q_stricmp(item->classname, "item_quad"))
			{
				useDyeVisuals = cg.quadDamageColorEnabled;
			}
			else if (!Q_stricmp(item->classname, "item_enviro"))
			{
				useDyeVisuals = cg.battleSuitColorEnabled;
			}
			else if (!Q_stricmp(item->classname, "team_CTF_redflag") ||
			         !Q_stricmp(item->classname, "team_CTF_blueflag"))
			{
				useDyeFlagModels = CG_OldFlagModels() ? qfalse : qtrue;
				useDyeFlagIcon = CG_OldFlagIcons() ? qfalse : qtrue;
			}
			if (cv->icon)
			{
				dyeIcon = trap_R_RegisterShader(cv->icon);
			}
			if (useDyeVisuals)
			{
				for (j = 0; j < MAX_ITEM_MODELS; j++)
				{
					if (cv->world_model[j])
					{
						if (!useDyeFlagModels)
						{
							continue;
						}
						itemInfo->models[j] = trap_R_RegisterModel(cv->world_model[j]);
						itemInfo->customVisualMask |= ITEMCV_WORLDMODEL_SLOT(j);
					}
				}

				if (dyeIcon && useDyeFlagIcon)
				{
					itemInfo->icon = dyeIcon;
					itemInfo->customVisualMask |= ITEMCV_ICON;
				}
			}
		}
	}
}


/*
========================================================================================

VIEW WEAPON

========================================================================================
*/

/*
=================
CG_MapTorsoToWeaponFrame

=================
*/
static int CG_MapTorsoToWeaponFrame(clientInfo_t* ci, int frame)
{
	int dropFirst, attackFirst, attack2First;

	dropFirst = ci->animations[TORSO_DROP].firstFrame;
	if (frame >= dropFirst && frame < dropFirst + 9)
		return (cg_drawGun.integer & DRAW_GUN_NO_SWITCH_ANIMATION) ? 0 : (frame - dropFirst + 6);

	attackFirst = ci->animations[TORSO_ATTACK].firstFrame;
	if (frame >= attackFirst && frame < attackFirst + 6)
		return (cg_drawGun.integer & DRAW_GUN_NO_FIRE_ANIMATION) ? 0 : (1 + frame - attackFirst);

	attack2First = ci->animations[TORSO_ATTACK2].firstFrame;
	if (frame >= attack2First && frame < attack2First + 6)
		return (cg_drawGun.integer & DRAW_GUN_NO_FIRE_ANIMATION) ? 0 : (1 + frame - attack2First);

	return 0;
}


/*
==============
CG_CalculateWeaponPosition
==============
*/
static void CG_CalculateWeaponPosition(vec3_t origin, vec3_t angles)
{
	float   scale;
	int     delta;
	float   fracsin;


	VectorCopy(cg.refdef.vieworg, origin);
	VectorCopy(cg.refdefViewAngles, angles);

	if (cg_drawGun.integer & DRAW_GUN_NO_MOVE_ANIMATION) return;

	// on odd legs, invert some angles
	if (cg.bobcycle & 1)
	{
		scale = -cg.xyspeed;
	}
	else
	{
		scale = cg.xyspeed;
	}

	// gun angles from bobbing
	angles[ROLL] += scale * cg.bobfracsin * 0.005;
	angles[YAW] += scale * cg.bobfracsin * 0.01;
	angles[PITCH] += cg.xyspeed * cg.bobfracsin * 0.005;

	// drop the weapon when landing
	delta = cg.time - cg.landTime;
	if (delta < LAND_DEFLECT_TIME)
	{
		origin[2] += cg.landChange * 0.25 * delta / LAND_DEFLECT_TIME;
	}
	else if (delta < LAND_DEFLECT_TIME + LAND_RETURN_TIME)
	{
		origin[2] += cg.landChange * 0.25 *
		             (LAND_DEFLECT_TIME + LAND_RETURN_TIME - delta) / LAND_RETURN_TIME;
	}

#if 0
	// drop the weapon when stair climbing
	delta = cg.time - cg.stepTime;
	if (delta < STEP_TIME / 2)
	{
		origin[2] -= cg.stepChange * 0.25 * delta / (STEP_TIME / 2);
	}
	else if (delta < STEP_TIME)
	{
		origin[2] -= cg.stepChange * 0.25 * (STEP_TIME - delta) / (STEP_TIME / 2);
	}
#endif

	// idle drift
	scale = cg.xyspeed + 40;
	fracsin = sin(cg.time * 0.001);
	angles[ROLL] += scale * fracsin * 0.01;
	angles[YAW] += scale * fracsin * 0.01;
	angles[PITCH] += scale * fracsin * 0.01;
}


/*
===============
CG_LightningColorsOverride

Color override for the LG beam (cg_altLightningColor / cg_teamLightningColor /
cg_enemyLightningColor). Returns NULL when the default beam color must be used.
===============
*/
static const playerColors_t* CG_LightningColorsFromCvars(qboolean isOurClient, qboolean isEnemyClient)
{
	if (isOurClient && cgs.osp.myColorsOverride.isLightningColorSet)
	{
		return &cgs.osp.myColors;
	}
	if (isEnemyClient && cgs.osp.enemyColorsOverride.isLightningColorSet)
	{
		return &cgs.osp.enemyColors;
	}
	if (!isOurClient && !isEnemyClient && cgs.osp.teamColorsOverride.isLightningColorSet)
	{
		return &cgs.osp.teamColors;
	}
	if (!isOurClient && cgs.osp.myColorsOverride.isLightningColorSet)
	{
		return &cgs.osp.myColors;
	}
	return NULL;
}

static const playerColors_t* CG_LightningColorsOverride(qboolean isOurClient, qboolean isEnemyClient)
{
	if (!CG_BE_FEATURE_ENABLED(CG_BE_ENEMYLIGHTNING))
	{
		return NULL;
	}
	return CG_LightningColorsFromCvars(isOurClient, isEnemyClient);
}

static void CG_LightningShooterRelation(const centity_t* cent, qboolean* isOurClient, qboolean* isEnemyClient)
{
	*isOurClient = cent->currentState.number == cg.clientNum;
	if (!*isOurClient && cg_spectPOV.integer && cg.snap &&
	        (cg.snap->ps.pm_flags & PMF_FOLLOW) &&
	        cent->currentState.number == cg.snap->ps.clientNum)
		*isOurClient = qtrue;
	*isEnemyClient = !*isOurClient && CG_CACHED_IS_ENEMY_NUM(cent->currentState.number);
}

/*
============================================================================

LG ALTERNATIVE TRAIL (cg_lightningTrail, bit mask)

Independent of cg_lightningImpact (that one only controls the crackle sprite).

One ring buffer of hit points per client. Every frame the buffer is drawn as a
single ribbon; vertex color depends on the age of the point. Wall points lie
on the surface, player hit points stay in the air and are drawn as a
billboard ribbon facing the camera. No local entities / marks are allocated.

  cg_lightningTrail bits:
    0 - off
    1 - trail on walls (standard LG wall marks are removed)
    2 - trail of hits on players in the air (standard LG blood dots are removed)
    4 - "heat" gradient white -> yellow -> red -> black, ignores lightning colors
        (if neither 1 nor 2 is set, 4 works as 1|4)

============================================================================
*/
#define LGT_WALLS       1
#define LGT_HITS        2
#define LGT_HEAT        4

#define LGT_MAX         512      // points per client: enough for a long sweep over cg_lightningTrailTime
#define LGT_MIN_DIST    6.0f     // min distance between points, units
#define LGT_MAX_DIST    128.0f   // bigger jump breaks the ribbon
#define LGT_BREAK_MS    120      // pause in firing breaks the ribbon
#define LGT_MIN_DOT     0.7f     // surface angle limit (corner) for a continuous ribbon
#define LGT_LIFT        0.5f     // lift above the surface, against z-fighting

typedef struct
{
	vec3_t    pos;
	vec3_t    normal;            // wall points only
	int       time;
	qboolean  air;               // hit on a player (in the air), not on a wall
	qboolean  brk;               // not connected to the previous point
} lgtSample_t;

typedef struct
{
	lgtSample_t  s[LGT_MAX];
	int          head;           // index of the newest point
	int          count;
	vec3_t       color;
	int          lastCall;
	qboolean     pendingBreak;
} lgtHistory_t;

static lgtHistory_t lgtHistory[MAX_CLIENTS];

void CG_LGTrailReset(void)
{
	memset(lgtHistory, 0, sizeof(lgtHistory));
}

/*
===============
CG_LGTrailMask

Effective cg_lightningTrail mask (0 = feature off).
===============
*/
static int CG_LGTrailMask(void)
{
	int m = cg_lightningTrail.integer & (LGT_WALLS | LGT_HITS | LGT_HEAT);

	if ((m & LGT_HEAT) && !(m & (LGT_WALLS | LGT_HITS)))
	{
		m |= LGT_WALLS;
	}
	return m;
}

/*
===============
CG_LGTrailUpdate

Separate LG trail entry point, called from CG_LightningBolt for every firing
beam. Does nothing when cg_lightningTrail is 0.
===============
*/
static void CG_LGTrailUpdate(int clientNum, const trace_t* tr, const playerColors_t* colors)
{
	lgtHistory_t*  h;
	lgtSample_t*   prev;
	lgtSample_t*   s;
	int            mask;
	qboolean       air, brk;
	float          distSq;
	float          dot;

	mask = CG_LGTrailMask();
	if (!mask || clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return;
	}
	h = &lgtHistory[clientNum];

	if (cg.time - h->lastCall > LGT_BREAK_MS)
	{
		h->pendingBreak = qtrue;
	}
	h->lastCall = cg.time;

	if (tr->fraction >= 1.0f)
	{
		h->pendingBreak = qtrue;
		return;
	}

	if (tr->entityNum == ENTITYNUM_WORLD)
	{
		// static world surface
		if (!(mask & LGT_WALLS) || (tr->surfaceFlags & SURF_NOIMPACT))
		{
			h->pendingBreak = qtrue;
			return;
		}
		air = qfalse;
	}
	else if (tr->entityNum >= 0 && tr->entityNum < MAX_CLIENTS)
	{
		// hit on a player
		if (!(mask & LGT_HITS))
		{
			h->pendingBreak = qtrue;
			return;
		}
		air = qtrue;
	}
	else
	{
		h->pendingBreak = qtrue;
		return;
	}

	if (colors)
	{
		VectorCopy(colors->lightning, h->color);
	}
	else
	{
		VectorSet(h->color, 0.55f, 0.65f, 1.0f);   // default beam tint
	}

	prev = h->count ? &h->s[h->head] : NULL;
	if (prev)
	{
		distSq = DistanceSquared(prev->pos, tr->endpos);
		dot = air ? 1.0f : DotProduct(prev->normal, tr->plane.normal);
		if (prev->air == air && distSq < LGT_MIN_DIST * LGT_MIN_DIST && dot >= LGT_MIN_DOT)
		{
			// the beam stays on the same spot: keep it hot
			prev->time = cg.time;
			h->pendingBreak = qfalse;
			return;
		}
		brk = h->pendingBreak || prev->air != air || distSq > LGT_MAX_DIST * LGT_MAX_DIST || dot < LGT_MIN_DOT;
	}
	else
	{
		brk = qtrue;
	}

	h->head = prev ? (h->head + 1) % LGT_MAX : 0;
	if (h->count < LGT_MAX)
	{
		h->count++;
	}
	s = &h->s[h->head];
	VectorCopy(tr->endpos, s->pos);
	if (air)
	{
		VectorClear(s->normal);
	}
	else
	{
		VectorCopy(tr->plane.normal, s->normal);
	}
	s->air = air;
	s->time = cg.time;
	s->brk = brk;
	h->pendingBreak = qfalse;
}

/*
===============
CG_LGTrailColor

Color of a point by its age. heat: white -> yellow -> red -> black,
otherwise the beam color fading to black.
===============
*/
static void CG_LGTrailColor(int age, int life, const vec3_t base, qboolean heat, vec3_t out)
{
	static const float heatStops[][4] =
	{
		// t     r     g     b
		{ 0.00f, 1.0f, 1.0f, 1.0f },   // white
		{ 0.20f, 1.0f, 0.9f, 0.1f },   // yellow
		{ 0.55f, 0.9f, 0.1f, 0.0f },   // red
		{ 1.00f, 0.0f, 0.0f, 0.0f },   // black
	};
	float t = (float)age / (float)life;
	int i;

	if (t >= 1.0f)
	{
		VectorClear(out);
		return;
	}
	if (t < 0.0f)
	{
		t = 0.0f;
	}

	if (!heat)
	{
		float k = 1.0f - t;

		VectorScale(base, k * k, out);   // cools down fast, smolders long
		return;
	}

	for (i = 0; i < 3; i++)
	{
		if (t <= heatStops[i + 1][0])
		{
			float f = (t - heatStops[i][0]) / (heatStops[i + 1][0] - heatStops[i][0]);

			out[0] = heatStops[i][1] + (heatStops[i + 1][1] - heatStops[i][1]) * f;
			out[1] = heatStops[i][2] + (heatStops[i + 1][2] - heatStops[i][2]) * f;
			out[2] = heatStops[i][3] + (heatStops[i + 1][3] - heatStops[i][3]) * f;
			return;
		}
	}
	VectorClear(out);
}

static void CG_LGTrailQuad(const vec3_t a, const vec3_t b, const vec3_t c, const vec3_t d,
                           const vec3_t col0, const vec3_t col1)
{
	polyVert_t* v;
	int i, j;
	const float* col;
	float f;

	v = CG_PolyBatchAlloc(cgs.media.lightningTrailShader, 4);
	VectorCopy(a, v[0].xyz);
	VectorCopy(b, v[1].xyz);
	VectorCopy(c, v[2].xyz);
	VectorCopy(d, v[3].xyz);
	for (i = 0; i < 4; i++)
	{
		col = (i < 2) ? col0 : col1;
		v[i].st[0] = 0.0f;
		v[i].st[1] = 0.0f;
		for (j = 0; j < 3; j++)
		{
			f = col[j];
			if (f < 0.0f) f = 0.0f;
			if (f > 1.0f) f = 1.0f;
			v[i].modulate[j] = (byte)(f * 255.0f);
		}
		v[i].modulate[3] = 255;
	}
}

/*
===============
CG_AddLGTrails

Called once per frame, draws the trails of all clients (also after the
beam is released, so the line keeps cooling down).
===============
*/
void CG_AddLGTrails(void)
{
	int      clientNum, j, life, mask;
	float    half;
	qboolean heat;
	static vec3_t L[LGT_MAX];
	static vec3_t R[LGT_MAX];
	static vec3_t N[LGT_MAX];
	static vec3_t C[LGT_MAX];

	mask = CG_LGTrailMask();
	if (!mask || !cgs.media.lightningTrailShader)
	{
		return;
	}
	heat = (mask & LGT_HEAT) != 0;

	life = cg_lightningTrailTime.integer;
	if (life < 100) life = 100;
	if (life > 5000) life = 5000;
	half = cg_lightningTrailWidth.value;
	if (half < 0.5f) half = 0.5f;
	if (half > 16.0f) half = 16.0f;

	for (clientNum = 0; clientNum < MAX_CLIENTS; clientNum++)
	{
		lgtHistory_t*  h = &lgtHistory[clientNum];
		int            oldest;

		// drop the points which are already cold
		while (h->count)
		{
			oldest = (h->head - h->count + 1 + LGT_MAX) % LGT_MAX;
			if (cg.time - h->s[oldest].time <= life)
			{
				break;
			}
			h->count--;
		}
		if (!h->count)
		{
			continue;
		}
		oldest = (h->head - h->count + 1 + LGT_MAX) % LGT_MAX;

		// side vectors for every point, so neighbouring quads share their edges
		for (j = 0; j < h->count; j++)
		{
			lgtSample_t*  s = &h->s[(oldest + j) % LGT_MAX];
			qboolean      hasPrev = (j > 0 && !s->brk);
			qboolean      hasNext = (j < h->count - 1 && !h->s[(oldest + j + 1) % LGT_MAX].brk);
			vec3_t        dir, side, center;

			CG_LGTrailColor(cg.time - s->time, life, h->color, heat, C[j]);

			if (s->air)
			{
				// in the air: ribbon faces the camera
				VectorSubtract(cg.refdef.vieworg, s->pos, N[j]);
				if (VectorNormalize(N[j]) < 0.001f)
				{
					VectorCopy(cg.refdef.viewaxis[0], N[j]);
					VectorNegate(N[j], N[j]);
				}
				VectorCopy(s->pos, center);
			}
			else
			{
				VectorCopy(s->normal, N[j]);
				VectorMA(s->pos, LGT_LIFT, s->normal, center);
			}

			if (hasPrev || hasNext)
			{
				const lgtSample_t* p = hasPrev ? &h->s[(oldest + j - 1) % LGT_MAX] : s;
				const lgtSample_t* n = hasNext ? &h->s[(oldest + j + 1) % LGT_MAX] : s;

				VectorSubtract(n->pos, p->pos, dir);
				CrossProduct(dir, N[j], side);
				if (VectorNormalize(side) < 0.001f)
				{
					PerpendicularVector(side, N[j]);
				}
			}
			else
			{
				PerpendicularVector(side, N[j]);
			}
			VectorMA(center, half, side, L[j]);
			VectorMA(center, -half, side, R[j]);
		}

		for (j = 0; j < h->count; j++)
		{
			lgtSample_t*  s = &h->s[(oldest + j) % LGT_MAX];
			qboolean      hasPrev = (j > 0 && !s->brk);
			qboolean      hasNext = (j < h->count - 1 && !h->s[(oldest + j + 1) % LGT_MAX].brk);

			if (hasNext)
			{
				CG_LGTrailQuad(L[j], R[j], R[j + 1], L[j + 1], C[j], C[j + 1]);
			}
			else if (!hasPrev)
			{
				// single point (the beam stays on one spot): small hot square
				vec3_t fwd, sideVec, a, b, c, d;

				VectorSubtract(L[j], R[j], sideVec);         // 2 * half * side
				CrossProduct(N[j], sideVec, fwd);            // second axis on the surface
				VectorNormalize(fwd);
				VectorMA(L[j], half, fwd, a);
				VectorMA(R[j], half, fwd, b);
				VectorMA(R[j], -half, fwd, c);
				VectorMA(L[j], -half, fwd, d);
				CG_LGTrailQuad(a, b, c, d, C[j], C[j]);
			}
		}
	}
	CG_PolyBatchFlush();
}

/* our own continuous fire (LG / gauntlet) state: predicted with the hitscan predict or
   cg_delag 1/2, so the beam starts at the press, not a ping later; else the server's */
static qboolean CG_OwnFirePredicted(void)
{
	if (cg.demoPlayback || (cg.snap->ps.pm_flags & PMF_FOLLOW))
		return qfalse;
#ifdef CG_PREDICT_HITSCAN
	if (CG_HITSCAN_PREDICT_ON())
		return qtrue;
#endif
	return (cg_delag.integer & 1 || cg_delag.integer & 2) ? qtrue : qfalse;
}

static const playerState_t* CG_OwnFirePs(void)
{
	return CG_OwnFirePredicted() ? &cg.predictedPlayerState : &cg.snap->ps;
}

/* can we shoot at all: alive, normal movement, weapon held, has ammo, attack pressed */
static qboolean CG_OwnCanFire(const playerState_t* ps, int weapon)
{
	return ps->weapon == weapon && ps->stats[STAT_HEALTH] > 0 && ps->pm_type == PM_NORMAL &&
	       (weapon == WP_GAUNTLET || ps->ammo[weapon] != 0) && (ps->eFlags & EF_FIRING);
}

/* eye height of a player entity: crouched by the legs animation */
static int CG_EntityViewHeight(const centity_t* cent)
{
	const int anim = cent->currentState.legsAnim & ~ANIM_TOGGLEBIT;

	return (anim == LEGS_WALKCR || anim == LEGS_IDLECR) ? CROUCH_VIEWHEIGHT : DEFAULT_VIEWHEIGHT;
}

/*
===============
CG_LightningBolt

Origin will be the exact tag point, which is slightly
different than the muzzle point used for determining hits.
The cent should be the non-predicted cent if it is from the player,
so the endpoint will reflect the simulated strike (lagging the predicted
angle)
===============
*/
void CG_LightningBolt(centity_t* cent, float* origin)
{
	int shaft_type;
	float tl;
	qboolean isViewClient;
	qboolean isOurClient;
	qboolean isEnemyClient;
	qboolean isDelagEnabled;
	qboolean hideBeam;

	shaft_type = cg_altLightning.integer;
	/* In a killcam replay our own body is seen from outside: its beam is drawn like anyone else's.
	   The same in a demo seen not through the recorder's eyes (free camera, another player, 3rd person):
	   the view is not his aim, the beam and its trail would follow the camera. */
	isViewClient = cent->currentState.number == cg.predictedPlayerState.clientNum && cg_killcamState != CG_KILLCAM_REPLAY &&
	               !(cg.demoPlayback && cg.renderingThirdPerson);
	CG_LightningShooterRelation(cent, &isOurClient, &isEnemyClient);
	isDelagEnabled = CG_OwnFirePredicted();

	if (cent->currentState.weapon != WP_LIGHTNING)
		return;
	if (isViewClient)
	{
		const playerState_t* ps = CG_OwnFirePs();

		if (!CG_OwnCanFire(ps, WP_LIGHTNING))
			return;
		/* cg_lightningHide hides our beam, the alternative trail still works */
		if (cg_lightningHide.integer && !CG_LGTrailMask())
			return;
		if (ps->weaponstate != WEAPON_FIRING)
			return;
	}
	else if (!(cent->currentState.eFlags & EF_FIRING))
		return;

	{
		refEntity_t beam;
		vec3_t muzzlePoint;
		vec3_t baseAngles;
		vec3_t forward;
		trace_t trace;
		vec3_t endPoint;

		memset(&beam, 0, sizeof(refEntity_t));
		tl = cg_trueLightning.value;
		if (tl > 1.0f)
			tl = 1.0f;
		if (tl < 0.0f)
			tl = 0.0f;

		if (isViewClient && isDelagEnabled)
		{
			VectorCopy(cg.predictedPlayerState.viewangles, baseAngles);
			VectorCopy(cg.predictedPlayerState.origin, muzzlePoint);
			muzzlePoint[2] += cg.predictedPlayerState.viewheight;
		}
		else if ((isViewClient && tl) || CG_KILLCAM_EYES_OF(cent->currentState.number))
		{
			/* In a first person killcam the view is the killer's aim, as smoothed for the screen */
			VectorCopy(cg.refdefViewAngles, baseAngles);
			VectorCopy(cg.refdef.vieworg, muzzlePoint);
		}
		else
		{
			VectorCopy(cent->lerpAngles, baseAngles);
			VectorCopy(cent->lerpOrigin, muzzlePoint);
			muzzlePoint[2] += CG_EntityViewHeight(cent);
		}

		if (isViewClient && tl)
		{
			int i;
			float a;

			for (i = 0; i < 3; i++)
			{
				a = cent->lerpAngles[i] - baseAngles[i];
				if (a > 180.0f)
					a -= 360.0f;
				else if (a < -180.0f)
					a += 360.0f;
				baseAngles[i] = baseAngles[i] + a * (1.0f - tl);
				if (baseAngles[i] < 0.0f)
					baseAngles[i] += 360.0f;
				else if (baseAngles[i] > 360.0f)
					baseAngles[i] -= 360.0f;
			}
		}
		AngleVectors(baseAngles, forward, NULL, NULL);

		VectorMA(muzzlePoint, 14, forward, muzzlePoint);
		VectorMA(muzzlePoint, LIGHTNING_RANGE, forward, endPoint);
		CG_Trace(&trace, muzzlePoint, vec3_origin, vec3_origin, endPoint, cent->currentState.number, MASK_SHOT);

		VectorCopy(trace.endpos, beam.oldorigin);
		VectorCopy(origin, beam.origin);
		beam.reType = RT_LIGHTNING;

		if (isEnemyClient)
		{
			if (cg_enemyAltLightning.string[0])
				shaft_type = cg_enemyAltLightning.integer;
		}
		else if (!isOurClient)
		{
			if (cg_teamAltLightning.string[0])
				shaft_type = cg_teamAltLightning.integer;
		}

		if (shaft_type >= MAX_ALT_SHADERS || shaft_type < 0)
			shaft_type = LIGHTNING_DEFAULT_SHADER;

		{
			const playerColors_t* colors;
			qboolean useColorShader;

			colors = CG_LightningColorsOverride(isOurClient, isEnemyClient);
			useColorShader = (colors != NULL);
			if (useColorShader)
			{
				beam.customShader = cg_nomip.integer & 1 ? cgs.media.enemyLightningBoltNoPicMip[shaft_type] : cgs.media.enemyLightningBolt[shaft_type];
				beam.shaderRGBA[0] = colors->lightning[0] * 255;
				beam.shaderRGBA[1] = colors->lightning[1] * 255;
				beam.shaderRGBA[2] = colors->lightning[2] * 255;
				beam.shaderRGBA[3] = 255;
			}
			else
				beam.customShader = cg_nomip.integer & 1 ? cgs.media.lightningBoltNoPicMip[shaft_type] : cgs.media.lightningBolt[shaft_type];
		}

		hideBeam = isViewClient && cg_lightningHide.integer;
		if (!hideBeam)
		{
			trap_R_AddRefEntityToScene(&beam);
		}

		// alternative trail (cg_lightningTrail), independent of cg_lightningImpact
		CG_LGTrailUpdate(cent->currentState.number, &trace, CG_LightningColorsOverride(isOurClient, isEnemyClient));

		if (trace.fraction < 1.0f && cg_lightningImpact.integer && !hideBeam)
		{
			vec3_t angles;
			vec3_t dir;
			float dist;

			VectorSubtract(beam.oldorigin, beam.origin, dir);
			dist = VectorNormalize(dir);
			memset(&beam, 0, sizeof(beam));
			beam.hModel = cgs.media.lightningExplosionModel;
			VectorMA(trace.endpos, -16, dir, beam.origin);
			angles[0] = rand() % 360;
			angles[1] = rand() % 360;
			angles[2] = rand() % 360;
			AnglesToAxis(angles, beam.axis);

			/* Quake Live: the crackle shrinks when the hit is closer than cg_lightningImpactCap */
			if (cg_lightningImpactCap.integer > 0 && dist < cg_lightningImpactCap.integer)
			{
				float scale = dist / (float)cg_lightningImpactCap.integer;

				if (scale < 0.125f)
				{
					scale = 0.125f;
				}
				beam.nonNormalizedAxes = qtrue;
				VectorScale(beam.axis[0], scale, beam.axis[0]);
				VectorScale(beam.axis[1], scale, beam.axis[1]);
				VectorScale(beam.axis[2], scale, beam.axis[2]);
			}
			trap_R_AddRefEntityToScene(&beam);
		}
	}
}

/*
===============
CG_SpawnRailTrail

Origin will be the exact tag point, which is slightly
different than the muzzle point used for determining hits.
===============
*/
static void CG_SpawnRailTrail(centity_t* cent, vec3_t origin)
{
	clientInfo_t*    ci;

	if (cent->currentState.weapon != WP_RAILGUN)
	{
		return;
	}
	if (!cent->pe.railgunFlash)
	{
		return;
	}
	cent->pe.railgunFlash = qtrue;
	ci = &cgs.clientinfo[ cent->currentState.clientNum ];
	CG_RailTrail(ci, origin, cent->pe.railgunImpact);
}


void CG_InitBrightWeaponsColors(void)
{
	int i;

	for (i = 0; i < WP_NUM_WEAPONS; i++)
	{
		VectorClear(cgs.beBrightWeaponsColor[i]);
		cgs.beBrightWeaponsBeinfoSet[i] = qfalse;
		cgs.beBrightWeaponsBeinfoOpaque[i] = 1.0f;
	}
	/* defaults: qcommon/beinfo_colors.c */
	for (i = 0; i < beinfo_colorKeyCount; i++)
	{
		const beinfoColorKey_t* k = &beinfo_colorKeys[i];

		if (k->group == BEINFO_CLR_WEAPON && k->weapon > WP_NONE && k->weapon < WP_NUM_WEAPONS)
		{
			VectorSet(cgs.beBrightWeaponsColor[k->weapon], k->r, k->g, k->b);
		}
	}
}

static float CG_GetBrightWeaponOpacity(int weaponNum)
{
	float op;

	if (weaponNum > WP_NONE && weaponNum < WP_NUM_WEAPONS &&
	        cgs.beBrightWeaponsBeinfoSet[weaponNum])
	{
		op = cgs.beBrightWeaponsBeinfoOpaque[weaponNum];
	}
	else
	{
		op = cg_brightWeaponsOpaque.value;
	}

	if (op < 0.0f)
	{
		op = 0.0f;
	}
	else if (op > 1.0f)
	{
		op = 1.0f;
	}

	return op;
}

void CG_SetWeaponBrightColor(refEntity_t* gun, int weaponNum)
{
	float opacity;
	float* color;

	if (weaponNum > WP_NONE && weaponNum < WP_NUM_WEAPONS)
	{
		color = cgs.beBrightWeaponsColor[weaponNum];
		opacity = CG_GetBrightWeaponOpacity(weaponNum);

		gun->shaderRGBA[0] = 255 * color[0];
		gun->shaderRGBA[1] = 255 * color[1];
		gun->shaderRGBA[2] = 255 * color[2];
		gun->shaderRGBA[3] = 255 * opacity;
	}
}

void CG_SetWeaponBrightColorWorld(refEntity_t* ent, int weaponNum)
{
	float opacity;

	if (weaponNum > WP_NONE && weaponNum < WP_NUM_WEAPONS)
	{
		opacity = CG_GetBrightWeaponOpacity(weaponNum);

		ent->shaderRGBA[0] = 255 * cgs.beBrightWeaponsColor[weaponNum][0];
		ent->shaderRGBA[1] = 255 * cgs.beBrightWeaponsColor[weaponNum][1];
		ent->shaderRGBA[2] = 255 * cgs.beBrightWeaponsColor[weaponNum][2];
		ent->shaderRGBA[3] = 255 * opacity;
	}
}

qhandle_t CG_SelectBrightWeaponsShader(void)
{
	if (cg_brightWeaponsShader.integer == 2)
	{
		if (cgs.media.altFullBrightShader)
		{
			return cgs.media.altFullBrightShader;
		}
	}
	if (cgs.media.fullBrightShader)
	{
		return cgs.media.fullBrightShader;
	}
	return cgs.media.firstPersonGun;
}

void CG_ApplyBrightBrassIfNeeded(localEntity_t* le)
{
	weapon_t      weaponNum;
	int           clientNum;
	int           drawBright;
	qboolean      isEnemy;
	qboolean      isTeammate;
	qboolean      isOwn;
	qboolean      isSpectatingFollow;
	qhandle_t     hModel;

	if (!(le->leFlags & LEF_PLAYER_BRASS) || le->leBounceSoundType != LEBS_BRASS)
	{
		return;
	}

	drawBright = cg_drawBrightWeapons.integer;
	if (!drawBright || !CG_BE_FEATURE_ENABLED(CG_BE_FULLBRIGHT))
	{
		return;
	}

	clientNum = CG_LE_BRASS_CLIENT_NUM(le->leFlags);
	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return;
	}

	isOwn = (clientNum == cg.clientNum);
	isEnemy = CG_CACHED_IS_ENEMY_NUM(clientNum);
	isTeammate = !isEnemy && !isOwn;
	isSpectatingFollow = (cg.snap->ps.pm_flags & PMF_FOLLOW) && (clientNum == cg.snap->ps.clientNum);

	if (!(((drawBright & 1) && (isOwn || isSpectatingFollow)) ||
	        ((drawBright & 2) && isTeammate) ||
	        ((drawBright & 4) && isEnemy)))
	{
		return;
	}

	hModel = le->refEntity.hModel;
	if (hModel == cgs.media.machinegunBrassModel)
	{
		weaponNum = WP_MACHINEGUN;
	}
	else if (hModel == cgs.media.shotgunBrassModel)
	{
		weaponNum = WP_SHOTGUN;
	}
	else
	{
		return;
	}

	CG_SetWeaponBrightColor(&le->refEntity, weaponNum);
	le->refEntity.customShader = CG_SelectBrightWeaponsShader();
}

/*
=================
CG_FlashColor

The color of a muzzle flash. Flash colors do not depend on what the server allows.
Returns qfalse when the standard flash must be drawn.
=================
*/
static qboolean CG_FlashColor(weapon_t weaponNum, const weaponInfo_t* weapon, const centity_t* cent, vec3_t color)
{
	if (!weapon->flashColorShader)
	{
		return qfalse;
	}

	if (weaponNum == WP_LIGHTNING)
	{
		const playerColors_t* colors;
		qboolean isOurClient;
		qboolean isEnemyClient;

		CG_LightningShooterRelation(cent, &isOurClient, &isEnemyClient);
		colors = CG_LightningColorsFromCvars(isOurClient, isEnemyClient);
		if (colors)
		{
			VectorCopy(colors->lightning, color);
			return qtrue;
		}
	}
	else
	{
		vec4_t plasmaColor;

		if (weaponNum == WP_PLASMAGUN && CG_PlasmaColorFromCvars(cent->currentState.clientNum, plasmaColor))
		{
			VectorCopy(plasmaColor, color);
			return qtrue;
		}
		if (weapon->dlightColorIsSet)
		{
			VectorCopy(weapon->flashDlightColor, color);
			return qtrue;
		}
		/* cg_newRocket: a white flash unless cg_dlightRL sets one */
		if (weaponNum == WP_ROCKET_LAUNCHER && cg_newRocket.integer)
		{
			VectorSet(color, 1.0f, 1.0f, 1.0f);
			return qtrue;
		}
	}

	if (cgs.beFlashColorSet[weaponNum])
	{
		VectorCopy(cgs.beFlashColor[weaponNum], color);
		return qtrue;
	}
	return qfalse;
}

/*
=============
CG_AddPlayerWeapon

Used for both the view weapon (ps is valid) and the world model / other character models (ps is NULL).
The main player has this called for BOTH cases; effects like light and sound are done only for world model.
=============
*/
/* The loops of a weapon in the world */
static void CG_AddPlayerWeaponSounds(centity_t* cent)
{
	const weapon_t weaponNum = cent->currentState.weapon;
	weaponInfo_t*  weapon;

	if (!cg_weapons[weaponNum].registered)
		CG_RegisterWeapon(weaponNum);
	weapon = &cg_weapons[weaponNum];
	if (!weapon->weaponModel)
		return;

	cent->pe.lightningFiring = qfalse;
	if ((cent->currentState.eFlags & EF_FIRING) && weapon->firingSound &&
	        (cent->currentState.number != cg.clientNum || cg.snap->ps.weaponstate == WEAPON_READY || cg.snap->ps.weaponstate == WEAPON_FIRING))
	{
		trap_S_AddLoopingSound(cent->currentState.number, cent->lerpOrigin, vec3_origin, weapon->firingSound);
		cent->pe.lightningFiring = qtrue;
	}
	else if (weapon->readySound)
		trap_S_AddLoopingSound(cent->currentState.number, cent->lerpOrigin, vec3_origin, weapon->readySound);
}

void CG_AddPlayerWeapon(refEntity_t* parent, playerState_t* ps, centity_t* cent, int team)
{
	clientInfo_t*    ci;
	refEntity_t      gun;
	refEntity_t      barrel;
	refEntity_t      flash;
	vec3_t           angles;
	weapon_t         weaponNum;
	weaponInfo_t*    weapon;
	centity_t*       nonPredictedCent;
	orientation_t    lerped;
	vec4_t           gunColor;
	vec3_t           flashColor;
	qboolean        ghostGun;
	qboolean isOwnGun;
	qboolean isEnemy;
	qboolean isTeammate;
	qboolean usedBrightColor;
	qboolean isSpectatingFollow;
	qboolean continuousWeaponFiring;
	int drawGunFlags;
	int railChamberFlags;
	float brightWeaponOpacity;

	/* --- cvars (hot path: 64 players * 60 FPS) --- */
	drawGunFlags = cg_drawGun.integer;
	railChamberFlags = cg_railCustomChamber.integer;

	/* --- who we're drawing: own gun, enemy, teammate, spectate follow --- */
	isOwnGun = ps && cent->currentState.number == cg.clientNum;
	isEnemy = CG_CACHED_IS_ENEMY_NUM(cent->currentState.number);
	isTeammate = !isEnemy && (cent->currentState.number != cg.clientNum);
	usedBrightColor = qfalse;
	isSpectatingFollow = (cg.snap->ps.pm_flags & PMF_FOLLOW) && (cent->currentState.number == cg.snap->ps.clientNum);

	weaponNum = cent->currentState.weapon;
	if (!cg_weapons[weaponNum].registered)
		CG_RegisterWeapon(weaponNum);
	weapon = &cg_weapons[weaponNum];
	ci = &cgs.clientinfo[ps ? cg.predictedPlayerState.clientNum : cent->currentState.clientNum];
	continuousWeaponFiring = (cent->currentState.eFlags & EF_FIRING) != 0;
	if ((weaponNum == WP_LIGHTNING || weaponNum == WP_GAUNTLET) && cent->currentState.number == cg.predictedPlayerState.clientNum)
	{
		const playerState_t* fps = CG_OwnFirePs();

		continuousWeaponFiring = CG_OwnCanFire(fps, weaponNum) &&
		                         (weaponNum == WP_LIGHTNING ? fps->weaponstate == WEAPON_FIRING :
		                          fps->weaponstate == WEAPON_READY || fps->weaponstate == WEAPON_FIRING);
	}

	/* --- base gun refEntity (default white; rail overrides below when applicable) --- */
	memset(&gun, 0, sizeof(gun));
	VectorCopy(parent->lightingOrigin, gun.lightingOrigin);
	gun.shadowPlane = parent->shadowPlane;
	gun.renderfx = parent->renderfx;
	gun.shaderRGBA[0] = gun.shaderRGBA[1] = gun.shaderRGBA[2] = gun.shaderRGBA[3] = 255;

	/* --- rail chamber color: cg_railCustomChamber bitmask 1=reload railCore, 2=ready railRings --- */
	if (weaponNum == WP_RAILGUN && railChamberFlags)
	{
		if (ps)
		{
			if (cg.predictedPlayerState.weaponstate == WEAPON_FIRING)
			{
				float f = (float)cg.predictedPlayerState.weaponTime / 1500.0f;
				if (railChamberFlags & 1)
				{
					gun.shaderRGBA[0] = 255 * ci->colors.railCore[0] * (1.0f - f);
					gun.shaderRGBA[1] = 255 * ci->colors.railCore[1] * (1.0f - f);
					gun.shaderRGBA[2] = 255 * ci->colors.railCore[2] * (1.0f - f);
				}
				else
				{
					gun.shaderRGBA[1] = 0;
					gun.shaderRGBA[0] = gun.shaderRGBA[2] = (byte)(255 * (1.0f - f));
				}
			}
			else if (railChamberFlags & 2)
			{
				gun.shaderRGBA[0] = (byte)(255 * ci->colors.railRings[0]);
				gun.shaderRGBA[1] = (byte)(255 * ci->colors.railRings[1]);
				gun.shaderRGBA[2] = (byte)(255 * ci->colors.railRings[2]);
			}
		}
		else if (railChamberFlags & 2)
		{
			gun.shaderRGBA[0] = (byte)(255 * ci->colors.railRings[0]);
			gun.shaderRGBA[1] = (byte)(255 * ci->colors.railRings[1]);
			gun.shaderRGBA[2] = (byte)(255 * ci->colors.railRings[2]);
		}
	}

	gun.hModel = weapon->weaponModel;
	if (!gun.hModel)
		return;

	/* --- world model only: looping weapon sounds (LG etc.) --- */
	if (!ps)
	{
		CG_AddPlayerWeaponSounds(cent);
	}

	/* --- gun position/orient from tag_weapon + cg_gunPos (left/center/right) --- */
	trap_R_LerpTag(&lerped, parent->hModel, parent->oldframe, parent->frame,
	               1.0f - parent->backlerp, "tag_weapon");
	VectorCopy(parent->origin, gun.origin);
	VectorMA(gun.origin, lerped.origin[0], parent->axis[0], gun.origin);

	/* offset for each weapon to center (magic numbers; md3 fix would be better) + cg_gunPos (left/center/right) */
	if (ps)
	{
		static const float gunOffsetY[WP_NUM_WEAPONS] = {0, 0, 0.275f, 0.05f, 0.275f, 0.4f, 0.425f, 0.45f, 0, 0.225f};
		weapon_t w = cg.predictedPlayerState.weapon;
		if (w > WP_NONE && w < WP_NUM_WEAPONS && gunOffsetY[w] != 0.0f)
			VectorMA(gun.origin, gunOffsetY[w], parent->axis[1], gun.origin);
		if (cg_gunPos.integer == 2)
			VectorMA(gun.origin, -lerped.origin[1], parent->axis[1], gun.origin);
		else if (cg_gunPos.integer != 3)
			VectorMA(gun.origin, lerped.origin[1], parent->axis[1], gun.origin);
	}
	else
		VectorMA(gun.origin, lerped.origin[1], parent->axis[1], gun.origin);


	VectorMA(gun.origin, lerped.origin[2], parent->axis[2], gun.origin);
	{
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wstringop-overflow"
		MatrixMultiply(lerped.axis, parent->axis, gun.axis);
#pragma GCC diagnostic pop
	}
	gun.backlerp = parent->backlerp;

	/* --- bright weapons (BE fullbright + cg_drawBrightWeapons bits) --- */
	{
		qboolean wantBright =
		    CG_BE_FEATURE_ENABLED(CG_BE_FULLBRIGHT) &&
		    (
		        ((cg_drawBrightWeapons.integer & 1) && (isOwnGun || isSpectatingFollow)) ||
		        ((cg_drawBrightWeapons.integer & 2) && isTeammate) ||
		        ((cg_drawBrightWeapons.integer & 4) && isEnemy)
		    );

		if (wantBright && weaponNum > WP_NONE && weaponNum < WP_NUM_WEAPONS)
		{
			float* bc = cgs.beBrightWeaponsColor[weaponNum];
			brightWeaponOpacity = CG_GetBrightWeaponOpacity(weaponNum);
			gun.shaderRGBA[0] = (byte)(255 * bc[0]);
			gun.shaderRGBA[1] = (byte)(255 * bc[1]);
			gun.shaderRGBA[2] = (byte)(255 * bc[2]);
			gun.shaderRGBA[3] = (byte)(255 * brightWeaponOpacity);
			usedBrightColor = qtrue;
			gun.customShader = CG_SelectBrightWeaponsShader();
		}
	}
	/* --- ghost gun (cg_gunColor / cg_gunOpaque) --- */
	{
		ghostGun = ((drawGunFlags & DRAW_GUN_GHOST) || drawGunFlags == 3) && (parent->renderfx & RF_FIRST_PERSON);
		if (ghostGun)
		{
			if (!CG_ParseColorStr(cg_gunColor.string, gunColor))
				CG_CvarResetToDefault("cg_guncolor");
			gunColor[3] = (float)atof(cg_gunOpaque.string);
			if (gunColor[3] < 0.0f) gunColor[3] = 0.0f;
			if (gunColor[3] > 1.0f) gunColor[3] = 1.0f;
			if (!usedBrightColor)
			{
				gun.shaderRGBA[0] = (byte)(255 * gunColor[0]);
				gun.shaderRGBA[1] = (byte)(255 * gunColor[1]);
				gun.shaderRGBA[2] = (byte)(255 * gunColor[2]);
				gun.shaderRGBA[3] = (byte)(255 * gunColor[3]);
			}
			gun.customShader = cgs.media.firstPersonGun;
		}
	}
	if ((parent->renderfx & RF_FIRST_PERSON) && cg_drawGunForceAspect.integer)
		VectorScale(gun.axis[1], 0.75f, gun.axis[1]);

	/* --- draw gun + spinning barrel (invis/battle/quad) --- */
	{
		int pw = cent->currentState.powerups;
		qboolean pwInvis = pw & (1 << PW_INVIS);
		qboolean pwBattle = pw & (1 << PW_BATTLESUIT);
		qboolean pwQuad = pw & (1 << PW_QUAD);
		qboolean pwIsEnemy;
		qboolean needPwEnemy;
		qboolean useEnemyMono;
		qboolean useBattleMono;
		qboolean useEnemyQuadMono;
		qboolean useQuadMono;
		qboolean fragWeaponEffect = qfalse;
		qhandle_t battleShader = 0;
		qhandle_t quadGunShader = 0;
		int pwClientNum;

		useEnemyMono = useBattleMono = useEnemyQuadMono = useQuadMono = qfalse;
		if (pwBattle || pwQuad)
		{
			pwIsEnemy = qfalse;
			needPwEnemy = qfalse;
			if (pwBattle && (cg.enemyBattleSuitColorEnabled || cg.battleSuitColorEnabled))
			{
				needPwEnemy = qtrue;
			}
			if (pwQuad && (cg.enemyQuadDamageColorEnabled || cg.quadDamageColorEnabled))
			{
				needPwEnemy = qtrue;
			}
			pwClientNum = cent->currentState.clientNum;
			if ((pwClientNum < 0 || pwClientNum >= MAX_CLIENTS) &&
			        cent->currentState.number >= 0 && cent->currentState.number < MAX_CLIENTS)
			{
				pwClientNum = cent->currentState.number;
			}
			if (needPwEnemy && pwClientNum >= 0 && pwClientNum < MAX_CLIENTS)
			{
				pwIsEnemy = CG_CACHED_IS_ENEMY_POWERUP_NUM(pwClientNum);
			}
			useEnemyMono = pwBattle && cg.enemyBattleSuitColorEnabled && pwIsEnemy;
			useBattleMono = pwBattle && cg.battleSuitColorEnabled && !useEnemyMono;
			useEnemyQuadMono = pwQuad && cg.enemyQuadDamageColorEnabled && pwIsEnemy;
			useQuadMono = pwQuad && cg.quadDamageColorEnabled && !useEnemyQuadMono;

			if (pwBattle)
			{
				if (useEnemyMono || useBattleMono)
				{
					battleShader = cgs.media.battleWeaponShaderDye;
				}
				else
				{
					battleShader = cgs.media.battleWeaponShader;
				}
			}
			if (pwQuad)
			{
				if (useEnemyQuadMono || useQuadMono)
				{
					quadGunShader = cgs.media.quadWeaponShaderDye;
				}
				else if (!ps && team == TEAM_RED && cgs.media.redQuadWeaponShader)
				{
					quadGunShader = cgs.media.redQuadWeaponShader;
				}
				else
				{
					quadGunShader = cgs.media.quadWeaponShader;
				}
			}
		}

		if (cg_fragEffect.integer &&
		        cg_fragEffectTime.integer > 0 &&
		        ps && (parent->renderfx & RF_FIRST_PERSON) &&
		        cg.time >= cg.fragWeaponEffectStart && cg.time < cg.fragWeaponEffectTime &&
		        cg.fragWeaponEffectClientNum == ps->clientNum)
		{
			fragWeaponEffect = qtrue;
		}

		/* gun */
		if (pwInvis)
		{
			gun.customShader = cgs.media.invisShader;
			trap_R_AddRefEntityToScene(&gun);
		}
		else
		{
			trap_R_AddRefEntityToScene(&gun);
			if (!ps && CG_PlayerSpecXrayActive())
				CG_PlayerSpecXrayAddWeapon(&gun, weaponNum);
			if (pwBattle)
			{
				if (useEnemyMono)
				{
					gun.shaderRGBA[0] = (byte)(cg.beEnemyBattleSuitColor[0] * 255.0f);
					gun.shaderRGBA[1] = (byte)(cg.beEnemyBattleSuitColor[1] * 255.0f);
					gun.shaderRGBA[2] = (byte)(cg.beEnemyBattleSuitColor[2] * 255.0f);
					gun.shaderRGBA[3] = 255;
				}
				else if (useBattleMono)
				{
					gun.shaderRGBA[0] = (byte)(cg.beBattleSuitColor[0] * 255.0f);
					gun.shaderRGBA[1] = (byte)(cg.beBattleSuitColor[1] * 255.0f);
					gun.shaderRGBA[2] = (byte)(cg.beBattleSuitColor[2] * 255.0f);
					gun.shaderRGBA[3] = 255;
				}
				gun.customShader = battleShader;
				trap_R_AddRefEntityToScene(&gun);
			}
			if (pwQuad)
			{
				if (useEnemyQuadMono)
				{
					gun.shaderRGBA[0] = (byte)(cg.beEnemyQuadDamageColor[0] * 255.0f);
					gun.shaderRGBA[1] = (byte)(cg.beEnemyQuadDamageColor[1] * 255.0f);
					gun.shaderRGBA[2] = (byte)(cg.beEnemyQuadDamageColor[2] * 255.0f);
					gun.shaderRGBA[3] = 255;
				}
				else if (useQuadMono)
				{
					gun.shaderRGBA[0] = (byte)(cg.beQuadDamageColor[0] * 255.0f);
					gun.shaderRGBA[1] = (byte)(cg.beQuadDamageColor[1] * 255.0f);
					gun.shaderRGBA[2] = (byte)(cg.beQuadDamageColor[2] * 255.0f);
					gun.shaderRGBA[3] = 255;
				}
				gun.customShader = quadGunShader;
				trap_R_AddRefEntityToScene(&gun);
			}
			if (fragWeaponEffect)
			{
				gun.shaderRGBA[0] = (byte)(cg.beFragEffectColor[0] * 255.0f);
				gun.shaderRGBA[1] = (byte)(cg.beFragEffectColor[1] * 255.0f);
				gun.shaderRGBA[2] = (byte)(cg.beFragEffectColor[2] * 255.0f);
				gun.shaderRGBA[3] = (byte)(cg.beFragEffectColor[3] * 255.0f);
				gun.customShader = cgs.media.fragEffectShader;
				trap_R_AddRefEntityToScene(&gun);
			}
		}

		/* spinning barrel */
		if (weapon->barrelModel)
		{
			float brlAngle;

			memset(&barrel, 0, sizeof(barrel));
			VectorCopy(parent->lightingOrigin, barrel.lightingOrigin);
			barrel.shadowPlane = parent->shadowPlane;
			barrel.renderfx = parent->renderfx;
			barrel.hModel = weapon->barrelModel;

			angles[YAW] = angles[PITCH] = 0;
			if ((drawGunFlags & DRAW_GUN_NO_FIRE_ANIMATION) && (parent->renderfx & RF_FIRST_PERSON))
				angles[ROLL] = 0;
			else
			{
				/* inline CG_MachinegunSpinAngle */
				int d = cg.time - cent->pe.barrelTime;
				qboolean barrelFiring = (cent->currentState.eFlags & EF_FIRING) != 0;
				if (cent->currentState.number == cg.predictedPlayerState.clientNum)
				{
					barrelFiring = cg.snap->ps.weapon == weaponNum && (cg.snap->ps.eFlags & EF_FIRING) &&
					               (cg.snap->ps.weaponstate == WEAPON_READY || cg.snap->ps.weaponstate == WEAPON_FIRING);
				}
				if (cent->pe.barrelSpinning)
					brlAngle = cent->pe.barrelAngle + d * 0.9f;
				else
				{
					float spd;
					if (d > 1000) d = 1000;
					spd = 0.5f * (0.9f + (float)(1000 - d) / 1000.0f);
					brlAngle = cent->pe.barrelAngle + d * spd;
				}
				if (cent->pe.barrelSpinning == !barrelFiring)
				{
					cent->pe.barrelTime = cg.time;
					cent->pe.barrelAngle = AngleMod(brlAngle);
					cent->pe.barrelSpinning = barrelFiring;
				}
				angles[ROLL] = brlAngle;
			}
			CG_ModelAnglesToAxis(angles, barrel.axis);
			CG_PositionRotatedEntityOnTag(&barrel, &gun, weapon->weaponModel, "tag_barrel");

			if (usedBrightColor && weaponNum > WP_NONE && weaponNum < WP_NUM_WEAPONS)
			{
				float* bc = cgs.beBrightWeaponsColor[weaponNum];
				brightWeaponOpacity = CG_GetBrightWeaponOpacity(weaponNum);
				barrel.shaderRGBA[0] = (byte)(255 * bc[0]);
				barrel.shaderRGBA[1] = (byte)(255 * bc[1]);
				barrel.shaderRGBA[2] = (byte)(255 * bc[2]);
				barrel.shaderRGBA[3] = (byte)(255 * brightWeaponOpacity);
				barrel.customShader = CG_SelectBrightWeaponsShader();
			}
			else if (ghostGun)
			{
				barrel.shaderRGBA[0] = (byte)(255 * gunColor[0]);
				barrel.shaderRGBA[1] = (byte)(255 * gunColor[1]);
				barrel.shaderRGBA[2] = (byte)(255 * gunColor[2]);
				barrel.shaderRGBA[3] = (byte)(255 * gunColor[3]);
				barrel.customShader = cgs.media.firstPersonGun;
			}
			if ((parent->renderfx & RF_FIRST_PERSON) && cg_drawGunForceAspect.integer)
				VectorScale(barrel.axis[1], 0.75f, barrel.axis[1]);
			if (pwInvis)
			{
				barrel.customShader = cgs.media.invisShader;
				trap_R_AddRefEntityToScene(&barrel);
			}
			else
			{
				trap_R_AddRefEntityToScene(&barrel);
				if (!ps && CG_PlayerSpecXrayActive())
					CG_PlayerSpecXrayAddWeapon(&barrel, weaponNum);
				if (pwBattle)
				{
					if (useEnemyMono)
					{
						barrel.shaderRGBA[0] = (byte)(cg.beEnemyBattleSuitColor[0] * 255.0f);
						barrel.shaderRGBA[1] = (byte)(cg.beEnemyBattleSuitColor[1] * 255.0f);
						barrel.shaderRGBA[2] = (byte)(cg.beEnemyBattleSuitColor[2] * 255.0f);
						barrel.shaderRGBA[3] = 255;
					}
					else if (useBattleMono)
					{
						barrel.shaderRGBA[0] = (byte)(cg.beBattleSuitColor[0] * 255.0f);
						barrel.shaderRGBA[1] = (byte)(cg.beBattleSuitColor[1] * 255.0f);
						barrel.shaderRGBA[2] = (byte)(cg.beBattleSuitColor[2] * 255.0f);
						barrel.shaderRGBA[3] = 255;
					}
					barrel.customShader = battleShader;
					trap_R_AddRefEntityToScene(&barrel);
				}
				if (pwQuad)
				{
					if (useEnemyQuadMono)
					{
						barrel.shaderRGBA[0] = (byte)(cg.beEnemyQuadDamageColor[0] * 255.0f);
						barrel.shaderRGBA[1] = (byte)(cg.beEnemyQuadDamageColor[1] * 255.0f);
						barrel.shaderRGBA[2] = (byte)(cg.beEnemyQuadDamageColor[2] * 255.0f);
						barrel.shaderRGBA[3] = 255;
					}
					else if (useQuadMono)
					{
						barrel.shaderRGBA[0] = (byte)(cg.beQuadDamageColor[0] * 255.0f);
						barrel.shaderRGBA[1] = (byte)(cg.beQuadDamageColor[1] * 255.0f);
						barrel.shaderRGBA[2] = (byte)(cg.beQuadDamageColor[2] * 255.0f);
						barrel.shaderRGBA[3] = 255;
					}
					barrel.customShader = quadGunShader;
					trap_R_AddRefEntityToScene(&barrel);
				}
				if (fragWeaponEffect)
				{
					barrel.shaderRGBA[0] = (byte)(cg.beFragEffectColor[0] * 255.0f);
					barrel.shaderRGBA[1] = (byte)(cg.beFragEffectColor[1] * 255.0f);
					barrel.shaderRGBA[2] = (byte)(cg.beFragEffectColor[2] * 255.0f);
					barrel.shaderRGBA[3] = (byte)(cg.beFragEffectColor[3] * 255.0f);
					barrel.customShader = cgs.media.fragEffectShader;
					trap_R_AddRefEntityToScene(&barrel);
				}
			}
		}
	}

	/* --- muzzle flash: skip impulse weapons when flash too old (avoid building flash/nonPredictedCent) --- */
	if (weaponNum != WP_LIGHTNING && weaponNum != WP_GAUNTLET && weaponNum != WP_GRAPPLING_HOOK)
	{
		if (cg.time - cent->muzzleFlashTime > MUZZLE_FLASH_TIME && !cent->pe.railgunFlash)
			return;
	}

	nonPredictedCent = &cg_entities[cent->currentState.clientNum];
	if ((nonPredictedCent - cg_entities) != cent->currentState.clientNum)
		nonPredictedCent = cent;

	memset(&flash, 0, sizeof(flash));
	VectorCopy(parent->lightingOrigin, flash.lightingOrigin);
	flash.shadowPlane = parent->shadowPlane;
	flash.renderfx = parent->renderfx;
	flash.hModel = weapon->flashModel;
	if (!flash.hModel)
	{
		return;
	}
	angles[YAW] = angles[PITCH] = 0;
	angles[ROLL] = crandom() * 10;
	CG_ModelAnglesToAxis(angles, flash.axis);
	flash.shaderRGBA[0] = flash.shaderRGBA[1] = flash.shaderRGBA[2] = flash.shaderRGBA[3] = 255;
	if (weaponNum == WP_RAILGUN)
	{
		flash.shaderRGBA[0] = (byte)(255 * ci->colors.railCore[0]);
		flash.shaderRGBA[1] = (byte)(255 * ci->colors.railCore[1]);
		flash.shaderRGBA[2] = (byte)(255 * ci->colors.railCore[2]);
	}
	else if (CG_FlashColor(weaponNum, weapon, nonPredictedCent, flashColor))
	{
		flash.customShader = weapon->flashColorShader;
		flash.shaderRGBA[0] = (byte)(255 * flashColor[0]);
		flash.shaderRGBA[1] = (byte)(255 * flashColor[1]);
		flash.shaderRGBA[2] = (byte)(255 * flashColor[2]);
	}
	CG_PositionRotatedEntityOnTag(&flash, &gun, weapon->weaponModel, "tag_flash");
	/* continuous (LG/gauntlet/hook): show flash and effects only when actually firing */
	if (weaponNum == WP_LIGHTNING || weaponNum == WP_GAUNTLET || weaponNum == WP_GRAPPLING_HOOK)
	{
		if (weaponNum == WP_GRAPPLING_HOOK ? (nonPredictedCent->currentState.eFlags & EF_FIRING) : continuousWeaponFiring)
		{
			if (cg_muzzleFlash.integer || cent->currentState.clientNum != cg.clientNum)
				trap_R_AddRefEntityToScene(&flash);
			if (ps || ((cg.renderingThirdPerson || cent->currentState.number != cg.predictedPlayerState.clientNum) && !CG_KILLCAM_BEAM_FROM_VIEW(cent->currentState.number)))
			{
				if (weaponNum == WP_LIGHTNING)
					CG_LightningBolt(nonPredictedCent, flash.origin);
				if (weapon->flashDlightColor[0] || weapon->flashDlightColor[1] || weapon->flashDlightColor[2])
					CG_AddLightToScene(flash.origin, 300 + (rand() & 31),
					                       weapon->flashDlightColor[0],
					                       weapon->flashDlightColor[1],
					                       weapon->flashDlightColor[2]);
			}
		}
	}
	else
	{
		if (cg_muzzleFlash.integer || cent->currentState.clientNum != cg.clientNum)
			trap_R_AddRefEntityToScene(&flash);
		if (ps || ((cg.renderingThirdPerson || cent->currentState.number != cg.predictedPlayerState.clientNum) && !CG_KILLCAM_SHOOTS_FROM_VIEW(cent->currentState.number)))
		{
			if (weaponNum == WP_RAILGUN)
				CG_SpawnRailTrail(cent, flash.origin);
			if (weapon->flashDlightColor[0] || weapon->flashDlightColor[1] || weapon->flashDlightColor[2])
				CG_AddLightToScene(flash.origin, 300 + (rand() & 31),
				                       weapon->flashDlightColor[0],
				                       weapon->flashDlightColor[1],
				                       weapon->flashDlightColor[2]);
		}
	}
}

/*
The weapon of a player far out of view: what can be heard, and what a shot leaves in the view.
The beam and the trail start at the eyes and not at the gun: that end is out of view anyway,
and this way it takes no model tags.
*/
void CG_AddPlayerWeaponHidden(centity_t* cent)
{
	const weapon_t weaponNum = cent->currentState.weapon;
	const qboolean continuous = weaponNum == WP_LIGHTNING || weaponNum == WP_GAUNTLET || weaponNum == WP_GRAPPLING_HOOK;
	weaponInfo_t*  weapon;
	vec3_t         forward, origin;

	CG_AddPlayerWeaponSounds(cent);

	if (continuous ? !(cent->currentState.eFlags & EF_FIRING) :
	        (cg.time - cent->muzzleFlashTime > MUZZLE_FLASH_TIME && !cent->pe.railgunFlash))
	{
		return;
	}
	weapon = &cg_weapons[weaponNum];
	if (!weapon->weaponModel || !weapon->flashModel)
	{
		return;
	}

	AngleVectors(cent->lerpAngles, forward, NULL, NULL);
	VectorCopy(cent->lerpOrigin, origin);
	origin[2] += CG_EntityViewHeight(cent);
	VectorMA(origin, 14, forward, origin);

	if (weaponNum == WP_LIGHTNING)
	{
		CG_LightningBolt(cent, origin);
	}
	else if (weaponNum == WP_RAILGUN)
	{
		CG_SpawnRailTrail(cent, origin);
	}
	if (weapon->flashDlightColor[0] || weapon->flashDlightColor[1] || weapon->flashDlightColor[2])
	{
		CG_AddLightToScene(origin, 300 + (rand() & 31),
		                       weapon->flashDlightColor[0], weapon->flashDlightColor[1], weapon->flashDlightColor[2]);
	}
}



/*
==============
CG_AddViewWeapon

Add the weapon, and flash for the player's view
==============
*/
void CG_AddViewWeapon(playerState_t* ps)
{
	if (ps->persistant[PERS_TEAM] == TEAM_SPECTATOR || ps->pm_type == PM_INTERMISSION || cg.renderingThirdPerson)
		return;

	if (!cg_drawGun.integer)
	{
		if (cg.predictedPlayerState.eFlags & EF_FIRING)
		{
			vec3_t origin;
			VectorCopy(cg.refdef.vieworg, origin);
			VectorMA(origin, -8, cg.refdef.viewaxis[2], origin);
			CG_LightningBolt(&cg_entities[ps->clientNum], origin);
		}
		return;
	}

	// if (cg.testGun)
	//  return;

	CG_AddViewWeaponFor(ps, &cg.predictedPlayerEntity);
}

/* The gun in the view, with the firing and the animation of cent */
void CG_AddViewWeaponFor(playerState_t* ps, centity_t* cent)
{
	refEntity_t hand;
	clientInfo_t* ci;
	float fovOffset;
	vec3_t angles;
	weaponInfo_t* weapon;

	// drop gun lower at higher fov
	if (cg_fov.integer > 90)
	{
		fovOffset = -0.2 * (cg_fov.integer - 90);
	}
	else
	{
		fovOffset = 0;
	}

	if (!cg_weapons[ps->weapon].registered)
		CG_RegisterWeapon(ps->weapon);
	weapon = &cg_weapons[ps->weapon];

	memset(&hand, 0, sizeof(hand));

	// set up gun position
	CG_CalculateWeaponPosition(hand.origin, angles);

	VectorMA(hand.origin, cg_gun_x.value, cg.refdef.viewaxis[0], hand.origin);
	VectorMA(hand.origin, cg_gun_y.value, cg.refdef.viewaxis[1], hand.origin);
	VectorMA(hand.origin, (cg_gun_z.value + fovOffset), cg.refdef.viewaxis[2], hand.origin);

	AnglesToAxis(angles, hand.axis);

	// map torso animations to weapon animations
	ci = &cgs.clientinfo[cent->currentState.clientNum];
	hand.frame = CG_MapTorsoToWeaponFrame(ci, cent->pe.torso.frame);
	hand.oldframe = CG_MapTorsoToWeaponFrame(ci, cent->pe.torso.oldFrame);
	hand.backlerp = cent->pe.torso.backlerp;

	hand.hModel = weapon->handsModel;
	hand.renderfx = RF_DEPTHHACK | RF_FIRST_PERSON | RF_MINLIGHT;

	// add everything onto the hand
	CG_AddPlayerWeapon(&hand, ps, cent, ps->persistant[PERS_TEAM]);
}

/*
==============================================================================

WEAPON SELECTION

==============================================================================
*/

/*
===================
CG_DrawWeaponSelect
===================
*/
void CG_DrawWeaponSelect(void)
{
	int i, n, w;
	int indices[15];
	int bits, x, y;
	char* name;
	float* color;

	if (cg.predictedPlayerState.stats[STAT_HEALTH] <= 0)
		return;

	color = CG_FadeColor(cg.weaponSelectTime, WEAPON_SELECT_TIME);
	if (!color)
		return;

	trap_R_SetColor(color);
	cg.itemPickupTime = 0;

	bits = cg.snap->ps.stats[STAT_WEAPONS];
	n = 0;
	for (i = 1; i < 16; i++)
	{
		if (bits & (1 << i))
			indices[n++] = i;
	}

	x = 320 - n * 20;
	y = 380;

	for (i = 0; i < n; i++)
	{
		w = indices[i];
		if (!cg_weapons[w].registered)
			CG_RegisterWeapon(w);
		CG_DrawPicOld(x, y, 32, 32, cg_weapons[w].weaponIcon);
		if (w == cg.weaponSelect)
			CG_DrawPicOld(x - 4, y - 4, 40, 40, cgs.media.selectShader);
		if (!cg.snap->ps.ammo[w])
			CG_DrawPicOld(x, y, 32, 32, cgs.media.noammoShader);
		x += 40;
	}

	if (cg_weapons[cg.weaponSelect].item)
	{
		name = cg_weapons[cg.weaponSelect].item->pickup_name;
		if (name)
			CG_DrawBigString(SCREEN_WIDTH / 2.0f, y, name, color[3], DS_HCENTER | DS_SHADOW, 0);
	}

	trap_R_SetColor(NULL);
}


/*
===============
CG_NextWeapon_f
===============
*/
void CG_NextWeapon_f(void)
{
	int i, original, w;

	if (!cg.snap || (cg.snap->ps.pm_flags & PMF_FOLLOW))
		return;

	cg.weaponSelectTime = cg.time;
	original = cg.weaponSelect;

	for (i = 0; i < 16; i++)
	{
		w = cg.weaponSelect + 1;
		if (w == 16)
			w = 0;
		cg.weaponSelect = w;
		if (w == WP_GAUNTLET)
			continue;
		if (cg.snap->ps.ammo[w] && (cg.snap->ps.stats[STAT_WEAPONS] & (1 << w)))
			return;
	}
	cg.weaponSelect = original;
}

/*
===============
CG_PrevWeapon_f
===============
*/
void CG_PrevWeapon_f(void)
{
	int i, original, w;

	if (!cg.snap || (cg.snap->ps.pm_flags & PMF_FOLLOW))
		return;

	cg.weaponSelectTime = cg.time;
	original = cg.weaponSelect;

	for (i = 0; i < 16; i++)
	{
		w = cg.weaponSelect - 1;
		if (w == -1)
			w = 15;
		cg.weaponSelect = w;
		if (w == WP_GAUNTLET)
			continue;
		if (cg.snap->ps.ammo[w] && (cg.snap->ps.stats[STAT_WEAPONS] & (1 << w)))
			return;
	}
	cg.weaponSelect = original;
}

/*
===============
CG_Weapon_f
===============
*/
void CG_Weapon_f(void)
{
	int num;

	if (!cg.snap || (cg.snap->ps.pm_flags & PMF_FOLLOW))
		return;

	num = atoi(CG_Argv(1));
	if (num < 1 || num > 15)
		return;

	cg.weaponSelectTime = cg.time;
	if (!cg_ammoCheck.integer && !(cg.snap->ps.stats[STAT_WEAPONS] & (1 << num)))
		return;

	cg.weaponSelect = num;
}

/*
===================
CG_OutOfAmmoChange

The current weapon has just run out of ammo
===================
*/
void CG_OutOfAmmoChange(void)
{
	int i;

	cg.weaponSelectTime = cg.time;

	for (i = 15; i > 0; i--)
	{
		if (cg.snap->ps.ammo[i] && (cg.snap->ps.stats[STAT_WEAPONS] & (1 << i)))
		{
			cg.weaponSelect = i;
			return;
		}
	}
}



/*
===================================================================================================

WEAPON EVENTS

===================================================================================================
*/

float CG_GetWeaponTempAccuracy(int weapon)
{
	static int lastHits[WP_NUM_WEAPONS] = {0};
	static int lastShots[WP_NUM_WEAPONS] = {0};
	static float lastAcc[WP_NUM_WEAPONS] = {0.0f};

	int hits, shots;
	float acc;

	if (!cgs.beWeaponStats[weapon].onTrack)
	{
		return 0.0f;
	}

	hits = cgs.beWeaponStats[weapon].hitsCurrent - cgs.beWeaponStats[weapon].hitsStart;
	shots = cgs.beWeaponStats[weapon].shotsStart - cg.snap->ps.ammo[weapon];

	if (shots <= 0)
	{
		return 0.0f;
	}

	// Check whether values changed
	if (hits == lastHits[weapon] && shots == lastShots[weapon])
	{
		return lastAcc[weapon]; // return previous value
	}

	acc = (hits / (float)shots) * 100.0f;
	if (acc > 100.0f)
	{
		acc = 100.0f;
	}

	// Update cache
	lastHits[weapon] = hits;
	lastShots[weapon] = shots;
	lastAcc[weapon] = acc;

	CG_SHUDEventTempAccuracy(weapon, acc);

	return acc;
}


/*
================
CG_FireWeapon

Caused by an EV_FIRE_WEAPON event
================
*/
void CG_FireWeapon(centity_t* cent)
{
	entityState_t* ent = &cent->currentState;
	weaponInfo_t* weap;
	int c;

	if (ent->weapon == WP_NONE)
		return;
	if (ent->weapon >= WP_NUM_WEAPONS)
	{
		CG_Error("CG_FireWeapon: ent->weapon >= WP_NUM_WEAPONS");
		return;
	}

	weap = &cg_weapons[ent->weapon];
	if (cent->currentState.number == cg.predictedPlayerState.clientNum)
	{
		int addTime = 0;
		/* the time went back (demo rewind): the elapsed time would come out negative and the guard
		   would grow by the whole jump, dropping every own shot until the old place */
		if (cg.time < cg_doubleShootLastTime)
		{
			cg_doubleShootTime = 0;
			cg_doubleShootLastTime = cg.time;
		}
		if (cg_doubleShootTime > 0)
		{
			cg_doubleShootTime -= (cg.time - cg_doubleShootLastTime);
			cg_doubleShootLastTime = cg.time;
			if (cg_doubleShootTime < 0)
				cg_doubleShootTime = 0;
			if (cg_doubleShootTime > 0)
			{
#ifdef CG_DEBUG_SERVER
				if (CG_DBGP(CG_DBGP_MISSILE | CG_DBGP_HITSCAN))
				{
					CG_Printf("^3predict:^7 EV_FIRE_WEAPON wp %i ^1dropped^7 by the double-shot guard (%i ms left)\n",
					          ent->weapon, cg_doubleShootTime);
				}
#endif
				return;
			}
		}
		if (!cg_doubleShootAddTimeInited)
		{
			cg_doubleShootAddTime[WP_GAUNTLET] = 360;
			cg_doubleShootAddTime[WP_LIGHTNING] = 45;
			cg_doubleShootAddTime[WP_SHOTGUN] = 900;
			cg_doubleShootAddTime[WP_MACHINEGUN] = 90;
			cg_doubleShootAddTime[WP_GRENADE_LAUNCHER] = 700;
			cg_doubleShootAddTime[WP_ROCKET_LAUNCHER] = 700;
			cg_doubleShootAddTime[WP_PLASMAGUN] = 90;
			cg_doubleShootAddTime[WP_RAILGUN] = 200;
			cg_doubleShootAddTime[WP_BFG] = 180;
			cg_doubleShootAddTime[WP_GRAPPLING_HOOK] = 360;
			cg_doubleShootAddTimeInited = qtrue;
		}
		cg_doubleShootAddTime[WP_MACHINEGUN] = cgs.gamename_unfreeze ? 70 : 90;
		cg_doubleShootAddTime[WP_GRENADE_LAUNCHER] = modeGrenadeTime - 100;
		addTime = cg_doubleShootAddTime[ent->weapon];
		if (cg.predictedPlayerState.powerups[PW_HASTE])
			addTime = (int)(addTime / 1.3f);
		cg_doubleShootTime += addTime;
		cg_doubleShootLastTime = cg.time;
	}

	cent->muzzleFlashTime = cg.time;

	if (ent->weapon == WP_LIGHTNING && cent->pe.lightningFiring)
	{
#ifdef CG_PREDICT_HITSCAN
		/* every cell of the beam is a shot of its own */
		CG_PredictWeaponEffects(cent);
#endif
		return;
	}

#ifdef CG_DEBUG_SERVER
	if (cent->currentState.number == cg.predictedPlayerState.clientNum)
		CG_DebugServerOnFireWeapon(ent->weapon);
#endif

	if ((cent->currentState.powerups & (1 << PW_QUAD)) && cg.time > cgs.osp.quadSoundTime)
	{
		cgs.osp.quadSoundTime = cg.time + 1050;
		trap_S_StartSound(NULL, cent->currentState.number, CHAN_ITEM, cgs.media.quadSound);
	}

	for (c = 0; c < 4 && weap->flashSound[c]; c++)
		;
	if (c > 0)
	{
		c = rand() % c;
		if (weap->flashSound[c])
			trap_S_StartSound(NULL, ent->number, CHAN_WEAPON, weap->flashSound[c]);
	}

	// do brass ejection
	if (weap->ejectBrassFunc && cg_brassTime.integer > 0)
	{
		weap->ejectBrassFunc(cent);
	}

	CG_PredictWeaponEffects(cent);
}


/*
=================
CG_PlasmaColorFromCvars

Returns qtrue when cg_plasmaColor / cg_enemyPlasmaColor hold a color for this shooter.
=================
*/
static qboolean CG_PlasmaColorFromCvars(int owner, vec4_t color)
{
	const clientInfo_t* ci;

	if (!color || owner < 0 || owner >= MAX_CLIENTS)
	{
		return qfalse;
	}

	ci = &cgs.clientinfo[owner];
	if (!ci->infoValid)
	{
		return qfalse;
	}

	if (CG_MISSILE_OWNER_UNKNOWN() || !CG_CACHED_IS_ENEMY_NUM(owner))
	{
		if (!cg_plasmaColor.string[0])
		{
			return qfalse;
		}
		color[0] = cg.bePlasmaColor[0];
		color[1] = cg.bePlasmaColor[1];
		color[2] = cg.bePlasmaColor[2];
		color[3] = cg.bePlasmaColor[3];
	}
	else
	{
		if (!cg_enemyPlasmaColor.string[0])
		{
			return qfalse;
		}
		color[0] = cg.beEnemyPlasmaColor[0];
		color[1] = cg.beEnemyPlasmaColor[1];
		color[2] = cg.beEnemyPlasmaColor[2];
		color[3] = cg.beEnemyPlasmaColor[3];
	}

	return qtrue;
}

/*
=================
CG_PlasmaColorForOwner

Returns qtrue when plasma bolts and impacts of this shooter take a custom color.
=================
*/
qboolean CG_PlasmaColorForOwner(int owner, vec4_t color)
{
	if (!CG_BE_FEATURE_ENABLED(CG_BE_PLASMAGUN_COLOR))
	{
		return qfalse;
	}
	return CG_PlasmaColorFromCvars(owner, color);
}

static qboolean CG_PlasmaAltUsesOldColorAssets(void)
{
	return (cg_altPlasma.integer == 2);
}

qhandle_t CG_PlasmaColorBallShader(void)
{
	if (CG_PlasmaAltUsesOldColorAssets())
	{
		return cgs.media.plasmaBallColorOldShader;
	}

	return cgs.media.plasmaBallColorShader;
}

qhandle_t CG_PlasmaColorExplosionShader(void)
{
	if (CG_PlasmaAltUsesOldColorAssets())
	{
		return cgs.media.plasmaExplosionColorOldShader;
	}

	return cgs.media.plasmaExplosionColorShader;
}

void CG_ApplyPlasmaEntityColor(int owner, refEntity_t* ent, qhandle_t* shader)
{
	vec4_t          color;
	qhandle_t       colorShader;

	if (!ent || !shader || !CG_PlasmaColorForOwner(owner, color))
	{
		return;
	}

	colorShader = CG_PlasmaColorBallShader();
	if (!colorShader)
	{
		return;
	}

	*shader = colorShader;
	ent->shaderRGBA[0] = (byte)(color[0] * 255.0f);
	ent->shaderRGBA[1] = (byte)(color[1] * 255.0f);
	ent->shaderRGBA[2] = (byte)(color[2] * 255.0f);
	ent->shaderRGBA[3] = 255;
}

/*
=================
CG_AddPlasmaMissileDlight
=================
*/
void CG_AddPlasmaMissileDlight(vec3_t origin, const vec3_t vel, int ownerNum, qhandle_t spawnShader, const vec3_t spawnTeamColor)
{
	const weaponInfo_t* weapon;
	float               dlR;
	float               dlG;
	float               dlB;
	vec4_t              plasmaColor;

	weapon = &cg_weapons[WP_PLASMAGUN];
	if (!weapon->missileDlight)
	{
		return;
	}

	dlR = weapon->missileDlightColor[0];
	dlG = weapon->missileDlightColor[1];
	dlB = weapon->missileDlightColor[2];
	if (spawnShader && spawnTeamColor)
	{
		dlR = spawnTeamColor[0];
		dlG = spawnTeamColor[1];
		dlB = spawnTeamColor[2];
	}
	else if (CG_PlasmaColorForOwner(ownerNum, plasmaColor))
	{
		dlR = plasmaColor[0];
		dlG = plasmaColor[1];
		dlB = plasmaColor[2];
	}

	CG_AddLightToScene(origin, weapon->missileDlight, dlR, dlG, dlB);
	if (!spawnShader)
	{
		CG_SnowProjectile(origin, vel, WP_PLASMAGUN); // a cell in flight, not a spawn marker
	}
}

/*
=================
CG_AddPlasmaMissileScene

Missile visuals for WP_PLASMAGUN: trail (unless spawnShader), optional dlight, sprite.
=================
*/
void CG_AddPlasmaMissileScene(vec3_t origin, const vec3_t vel, int ownerNum, qhandle_t spawnShader, const vec3_t spawnTeamColor, qboolean addDlight)
{
	refEntity_t         ent;

	if (addDlight)
	{
		CG_AddPlasmaMissileDlight(origin, vel, ownerNum, spawnShader, spawnTeamColor);
	}

	memset(&ent, 0, sizeof(ent));
	VectorCopy(origin, ent.origin);
	VectorCopy(origin, ent.oldorigin);
	ent.reType = RT_SPRITE;
	ent.radius = 16;
	ent.rotation = 0;

	if (spawnShader)
	{
		ent.customShader = spawnShader;
		if (spawnTeamColor)
		{
			ent.shaderRGBA[0] = (byte)(spawnTeamColor[0] * 255.0f);
			ent.shaderRGBA[1] = (byte)(spawnTeamColor[1] * 255.0f);
			ent.shaderRGBA[2] = (byte)(spawnTeamColor[2] * 255.0f);
			ent.shaderRGBA[3] = 255;
		}
	}
	else
	{
		int altPlasma;

		ent.customShader = cgs.media.plasmaBallShader;
		altPlasma = cg_altPlasma.integer;

		if (altPlasma == 3)
		{
			ent.customShader = cgs.media.plasmaQLBallShader;
		}
		else if (altPlasma == 2)
		{
			ent.customShader = cgs.media.plasmaOldBallShader;
		}
		else
		{
			if ((cg_nomip.integer & 2) == 0)
			{
				ent.customShader = cgs.media.plasmaBallShader;
			}
			else
			{
				ent.customShader = cgs.media.plasmaBallNoPicMipShader;
			}
		}

		CG_ApplyPlasmaEntityColor(ownerNum, &ent, &ent.customShader);
	}

	trap_R_AddRefEntityToScene(&ent);
}

/*
=================
CG_MissileHitWall

Caused by an EV_MISSILE_MISS event, or directly by local bullet tracing
=================
*/
void CG_MissileHitWall(int weapon, int clientNum, vec3_t origin, vec3_t dir, impactSound_t soundType)
{
	qhandle_t       mod;
	qhandle_t       mark;
	qhandle_t       shader;
	sfxHandle_t     sfx;
	float           radius;
	float           light;
	vec3_t          lightColor;
	localEntity_t*   le;
	int             r;
	qboolean        alphaFade;
	qboolean        isSprite;
	int             duration;
	qboolean        allowExplosions;

	allowExplosions = !cg_noExplosions.integer || (cg_noExplosions.integer && !CG_BE_FEATURE_ENABLED(CG_BE_NO_EXPLOSIONS));
	mark = 0;
	radius = 32;
	sfx = 0;
	mod = 0;
	shader = 0;
	light = 0;
	VectorCopy(cg_weapons[weapon].explosionDlightColor, lightColor);

	// set defaults
	isSprite = qfalse;
	duration = 600;

	switch (weapon)
	{
		default:
		case WP_LIGHTNING:
			// no explosion at LG impact, it is added with the beam
			r = rand() & 3;
			if (r < 2)
			{
				sfx = cgs.media.sfx_lghit2;
			}
			else if (r == 2)
			{
				sfx = cgs.media.sfx_lghit1;
			}
			else
			{
				sfx = cgs.media.sfx_lghit3;
			}
			if (cg_nomip.integer & 1)
			{
				mark = cgs.media.holeMarkNoPicMipShader;
			}
			else
			{
				mark = cgs.media.holeMarkShader;
			}
			radius = 12;
			break;
		case WP_GRENADE_LAUNCHER:
			mod = cgs.media.dishFlashModel;
			sfx = cgs.media.sfx_rockexp;
			if ((cg_nomip.integer & 0x8) == 0)
			{
				shader = cgs.media.grenadeExplosionShader;
				mark = cgs.media.burnMarkShader;
			}
			else
			{
				shader = cgs.media.grenadeExplosionShaderNoPicMip;
				mark = cgs.media.burnMarkNoPicMipShader;
			}
			radius = 64;
			light = 300;
			isSprite = qtrue;
			break;
		case WP_ROCKET_LAUNCHER:
			mod = cgs.media.dishFlashModel;
			sfx = cgs.media.sfx_rockexp;
			if ((cg_nomip.integer & 0x4) == 0)
			{
				shader = cg_newRocket.integer ? cgs.media.rocketNewExplosionShader : cgs.media.rocketExplosionShader;
				mark = cgs.media.burnMarkShader;
			}
			else
			{
				shader = cg_newRocket.integer ? cgs.media.rocketNewExplosionShaderNoPicMip : cgs.media.rocketExplosionShaderNoPicMip;
				mark = cgs.media.burnMarkNoPicMipShader;
			}
			radius = 64;
			light = 300;
			isSprite = qtrue;
			duration = 1000;
			break;
		case WP_RAILGUN:
			mod = cgs.media.ringFlashModel;
			sfx = cgs.media.sfx_plasmaexp;
			if ((cg_nomip.integer & 0x20) == 0)
			{
				shader = cgs.media.railExplosionShader;
				mark = cgs.media.energyMarkShader;
			}
			else
			{
				shader = cgs.media.railExplosionShaderNoPicMip;
				mark = cgs.media.energyMarkNoPicMipShader;
			}
			radius = 24;
			break;
		case WP_PLASMAGUN:
		{
			int altPlasma;

			mod = cgs.media.ringFlashModel;
			sfx = cgs.media.sfx_plasmaexp;
			shader = cgs.media.plasmaExplosionShader;
			mark = cgs.media.energyMarkShader;
			altPlasma = cg_altPlasma.integer;

			if (altPlasma == 0)
			{
				if ((cg_nomip.integer & 2) == 0)
				{
					shader = cgs.media.plasmaExplosionShader;
					mark = cgs.media.energyMarkShader;
				}
				else
				{
					shader = cgs.media.plasmaExplosionShaderNoPicMip;
					mark = cgs.media.energyMarkNoPicMipShader;
				}
			}
			else if (altPlasma == 1)
			{
				if ((cg_nomip.integer & 2) == 0)
				{
					shader = cgs.media.plasmaNewExplosionShader;
					mark = cgs.media.energyMarkShader;
				}
				else
				{
					shader = cgs.media.plasmaNewExplosionShaderNoPicMip;
					mark = cgs.media.energyMarkNoPicMipShader;
				}
			}
			else if (altPlasma == 2)
			{
				if ((cg_nomip.integer & 2) == 0)
				{
					shader = cgs.media.plasmaOldExplosionShader; // fallback in case old version failed
					if (cgs.media.plasmaOldExplosionShader)
					{
						shader = cgs.media.plasmaExplosionShader; // default
					}
					if (cgs.media.plasmaOldExplosionShader)
					{
						shader = cgs.media.plasmaOldExplosionShader; // use old if available
					}
					mark = cgs.media.energyMarkPlasmaShader;
				}
				else
				{
					shader = cgs.media.plasmaExplosionShaderNoPicMip; // fallback
					if (cgs.media.plasmaOldExplosionShader)
					{
						shader = cgs.media.plasmaOldExplosionShader; // use old for mip-disabled too
					}
					mark = cgs.media.energyMarkNoPicMipShader;
				}
			}
			else if (altPlasma == 3)
			{
				shader = cgs.media.plasmaExplosionQLShader;
				mark = (cg_nomip.integer & 2) ? cgs.media.energyMarkNoPicMipShader : cgs.media.energyMarkShader;
			}
		}
		radius = 16;
		break;

		case WP_BFG:
			mod = cgs.media.dishFlashModel;
			sfx = cgs.media.sfx_rockexp;
			if ((cg_nomip.integer & 0x40) == 0)
			{
				shader = cgs.media.bfgExplosionShader;
				mark = cgs.media.burnMarkShader;
			}
			else
			{
				shader = cgs.media.bfgExplosionShaderNoPicMip;
				mark = cgs.media.burnMarkNoPicMipShader;
			}
			duration = 800;
			light = 200;
			radius = 64;
			isSprite = qtrue;
			break;
		case WP_SHOTGUN:
			mod = cgs.media.bulletFlashModel;
			if ((cg_nomip.integer & 0x10) == 0)
			{
				shader = cgs.media.bulletExplosionShader;
				mark = cgs.media.bulletMarkShader;
			}
			else
			{
				shader = cgs.media.bulletExplosionShaderNoPicMip;
				mark = cgs.media.bulletMarkNoPicMipShader;
			}
			sfx = 0;
			radius = 4;
			break;
		case WP_MACHINEGUN:
			mod = cgs.media.bulletFlashModel;
			if ((cg_nomip.integer & 0x10) == 0)
			{
				shader = cgs.media.bulletExplosionShader;
				mark = cgs.media.bulletMarkShader;
			}
			else
			{
				shader = cgs.media.bulletExplosionShaderNoPicMip;
				mark = cgs.media.bulletMarkNoPicMipShader;
			}

			r = rand() & 3;
			if (r == 0)
			{
				sfx = cgs.media.sfx_ric1;
			}
			else if (r == 1)
			{
				sfx = cgs.media.sfx_ric2;
			}
			else
			{
				sfx = cgs.media.sfx_ric3;
			}

			radius = 8;
			break;
	}

	// cg_lightningTrail & 1: the LG wall mark is replaced by the alternative trail (CG_AddLGTrails)
	if (mark && (mark == cgs.media.holeMarkShader || mark == cgs.media.holeMarkNoPicMipShader)
    && (CG_LGTrailMask() & LGT_WALLS))
	{
        mark = 0;
	}

	if (sfx)
	{
		trap_S_StartSound(origin, ENTITYNUM_WORLD, CHAN_AUTO, sfx);
		if (cg_visualSounds.integer && sfx == cgs.media.sfx_rockexp)
		{
			CG_VisualSounds_NoteExplosion(origin, ENTITYNUM_WORLD, weapon);
		}
	}

	//
	// create the explosion
	//
	if (allowExplosions)
	{
		if (weapon == WP_ROCKET_LAUNCHER || weapon == WP_GRENADE_LAUNCHER || weapon == WP_BFG)
		{
			CG_SnowExplosion(origin);
			CG_GibsShockwave(origin, dir, weapon);
		}
		if (mod)
		{
			le = CG_MakeExplosion(origin, dir,
			                      mod, shader,
			                      duration, isSprite);
			le->light = light;
			VectorCopy(lightColor, le->lightColor);
			if (weapon == WP_RAILGUN)
			{
				// colorize with client color
				VectorCopy(cgs.clientinfo[clientNum].colors.railCore, le->color);
			}
			else if (weapon == WP_PLASMAGUN)
			{
				vec4_t          plasmaColor;
				qhandle_t       colorShader;

				if (CG_PlasmaColorForOwner(clientNum, plasmaColor))
				{
					colorShader = CG_PlasmaColorExplosionShader();
					if (colorShader)
					{
						le->refEntity.customShader = colorShader;
						le->refEntity.shaderRGBA[0] = (byte)(plasmaColor[0] * 255.0f);
						le->refEntity.shaderRGBA[1] = (byte)(plasmaColor[1] * 255.0f);
						le->refEntity.shaderRGBA[2] = (byte)(plasmaColor[2] * 255.0f);
						le->refEntity.shaderRGBA[3] = 255;
					}
				}
			}
		}
	}

	//
	// impact mark
	//
	if (!mark)
	{
		return;
	}
	alphaFade = (mark == cgs.media.energyMarkShader);   // plasma fades alpha, all others fade color
	if (weapon == WP_RAILGUN)
	{
		float*   color;

		// colorize with client color
		color = cgs.clientinfo[clientNum].colors.railRings;
		CG_ImpactMark(mark, origin, dir, random() * 360, color[0], color[1], color[2], 1, alphaFade, radius, qfalse, qfalse);
	}
	else
	{
		CG_ImpactMark(mark, origin, dir, random() * 360, 1, 1, 1, 1, alphaFade, radius, qfalse, qfalse);
	}
}


/*
=================
CG_MissileHitPlayer
=================
*/
void CG_MissileHitPlayer(int weapon, vec3_t origin, vec3_t dir, int entityNum)
{
	// cg_lightningTrail & 2: LG hits on players are shown by the trail, no blood dots
	if (!(weapon == WP_LIGHTNING && (CG_LGTrailMask() & LGT_HITS)))
	{
		CG_Bleed(origin, entityNum);
	}

	/* some weapons will make an explosion with the blood, while
	   others will just make the blood */
	switch (weapon)
	{
		case WP_GRENADE_LAUNCHER:
		case WP_ROCKET_LAUNCHER:
			CG_MissileHitWall(weapon, 0, origin, dir, IMPACTSOUND_FLESH);
			break;
		default:
			break;
	}
}



/*
============================================================================

SHOTGUN TRACING

============================================================================
*/
/*
===============
CG_Tracer
===============
*/
void CG_Tracer(vec3_t source, vec3_t dest)
{
	vec3_t      forward, right;
	polyVert_t  verts[4];
	vec3_t      line;
	float       len, begin, end;
	vec3_t      start, finish;
	vec3_t      midpoint;

	// tracer
	VectorSubtract(dest, source, forward);
	len = VectorNormalize(forward);

	// start at least a little ways from the muzzle
	if (len < 100)
	{
		return;
	}
	begin = 50 + random() * (len - 60);
	end = begin + cg_tracerLength.value;
	if (end > len)
	{
		end = len;
	}
	VectorMA(source, begin, forward, start);
	VectorMA(source, end, forward, finish);

	line[0] = DotProduct(forward, cg.refdef.viewaxis[1]);
	line[1] = DotProduct(forward, cg.refdef.viewaxis[2]);

	VectorScale(cg.refdef.viewaxis[1], line[1], right);
	VectorMA(right, -line[0], cg.refdef.viewaxis[2], right);
	VectorNormalize(right);

	VectorMA(finish, cg_tracerWidth.value, right, verts[0].xyz);
	verts[0].st[0] = 0;
	verts[0].st[1] = 1;
	verts[0].modulate[0] = 255;
	verts[0].modulate[1] = 255;
	verts[0].modulate[2] = 255;
	verts[0].modulate[3] = 255;

	VectorMA(finish, -cg_tracerWidth.value, right, verts[1].xyz);
	verts[1].st[0] = 1;
	verts[1].st[1] = 0;
	verts[1].modulate[0] = 255;
	verts[1].modulate[1] = 255;
	verts[1].modulate[2] = 255;
	verts[1].modulate[3] = 255;

	VectorMA(start, -cg_tracerWidth.value, right, verts[2].xyz);
	verts[2].st[0] = 1;
	verts[2].st[1] = 1;
	verts[2].modulate[0] = 255;
	verts[2].modulate[1] = 255;
	verts[2].modulate[2] = 255;
	verts[2].modulate[3] = 255;

	VectorMA(start, cg_tracerWidth.value, right, verts[3].xyz);
	verts[3].st[0] = 0;
	verts[3].st[1] = 0;
	verts[3].modulate[0] = 255;
	verts[3].modulate[1] = 255;
	verts[3].modulate[2] = 255;
	verts[3].modulate[3] = 255;

	trap_R_AddPolyToScene(cgs.media.tracerShader, 4, verts);

	midpoint[0] = (start[0] + finish[0]) * 0.5;
	midpoint[1] = (start[1] + finish[1]) * 0.5;
	midpoint[2] = (start[2] + finish[2]) * 0.5;

	// add the tracer sound
	trap_S_StartSound(midpoint, ENTITYNUM_WORLD, CHAN_AUTO, cgs.media.tracerSound);

}
/*
================
CG_ShotgunPellet
================
*/
static void CG_ShotgunPellet(vec3_t start, vec3_t end, int skipNum)
{
	trace_t     tr;
	int         sourceContentType, destContentType;

	CG_PredictHitTrace(&tr, start, end, skipNum, MASK_SHOT, qtrue);
	if (cg_shotGunTracer.integer)
	{
		if (!(tr.surfaceFlags & SURF_NOIMPACT))
		{
			if (random() < cg_tracerChance.value)
			{
				CG_Tracer(start, tr.endpos);
			}
		}
	}
	sourceContentType = trap_CM_PointContents(start, 0);
	destContentType = trap_CM_PointContents(tr.endpos, 0);

	if (sourceContentType == destContentType)
	{
		if (sourceContentType & CONTENTS_WATER)
		{
			CG_BubbleTrail(start, tr.endpos, 32);
		}
	}
	else if (sourceContentType & CONTENTS_WATER)
	{
		trace_t trace;
		trap_CM_BoxTrace(&trace, end, start, NULL, NULL, 0, CONTENTS_WATER);
		CG_BubbleTrail(start, trace.endpos, 32);
	}
	else if (destContentType & CONTENTS_WATER)
	{
		trace_t trace;
		trap_CM_BoxTrace(&trace, start, end, NULL, NULL, 0, CONTENTS_WATER);
		CG_BubbleTrail(tr.endpos, trace.endpos, 32);
	}

	if (tr.surfaceFlags & SURF_NOIMPACT)
	{
		return;
	}

	if (cg_entities[tr.entityNum].currentState.eType == ET_PLAYER)
	{
		CG_MissileHitPlayer(WP_SHOTGUN, tr.endpos, tr.plane.normal, tr.entityNum);
		// and what drips out of the wound
		CG_GibsHitBlood(tr.endpos, tr.entityNum, WP_SHOTGUN);
	}
	else
	{
		if (tr.surfaceFlags & SURF_METALSTEPS)
		{
			CG_MissileHitWall(WP_SHOTGUN, 0, tr.endpos, tr.plane.normal, IMPACTSOUND_METAL);
		}
		else
		{
			CG_MissileHitWall(WP_SHOTGUN, 0, tr.endpos, tr.plane.normal, IMPACTSOUND_DEFAULT);
		}
	}
}


/*
================
CG_ShotgunPattern

Perform the same traces the server did to locate the
hit splashes.

Four patterns (SGP_*), from what the server is: a Quake Live server says so
(CS 940, qalive ShotgunPattern), else the OSP physics of CS 806 gives it:
VQ3, promode and CQ3 (one pattern in OSP 1.03, bg_promode.c), CPMA. They
match baseq3 / OSP ShotgunPattern and ruthless.
================
*/

static const float shotgunPatternMap[32] =
{
	0.25, 0.10, 0.10, 0.25, 0.70, 0.30, 0.30, 0.70,
	-0.25, 0.10, -0.10, 0.25, -0.70, 0.30, -0.30, 0.70,
	0.25, -0.10, 0.10, -0.25, 0.70, -0.30, 0.30, -0.70,
	-0.25, -0.10, -0.10, -0.25, -0.70, -0.30, -0.30, -0.70
};

#define SG_MAX_PELLETS  20

typedef struct
{
	float r, u;     /* offsets at the range 8192 * 16 */
	qboolean inner; /* ql: the inner ring, full damage */
} sgPellet_t;

int CG_ShotgunPatternType(void)
{
	if (cgs.qlMovement)
	{
		return SGP_QL;
	}
	if (modeCpmaPmove)
	{
		return SGP_CPMA;
	}
	return modeShotgunPromode ? SGP_CPM : SGP_VQ3;
}

/*
The pellets of one blast. exact: the server's hits; else the drawn blast,
which on ql has the retail client's jitter (the server's rings have none).
*/
static int CG_ShotgunPellets(int pattern, int seed, qboolean exact, sgPellet_t* p)
{
	int i, n = 0;

	switch (pattern)
	{
		case SGP_QL:
			for (i = 0; i < 20; i++, n++)
			{
				float angle, ringRadius, jitter;

				if (i < 6)
				{
					jitter = 0.4f;
					ringRadius = 4000.0f;
					angle = (float)(i - 20) * 1.0471976f;
				}
				else if (i < 12)
				{
					jitter = 0.3f;
					ringRadius = 8000.0f;
					/* retail adds literal +30.0 radians, not 30 degrees */
					angle = (float)i * 1.0471976f + 30.0f;
				}
				else
				{
					jitter = 0.2f;
					ringRadius = 12000.0f;
					angle = (float)i * 0.7853982f;
				}
				if (exact)
				{
					p[n].r = cos(angle) * ringRadius;
					p[n].u = sin(angle) * ringRadius;
				}
				else
				{
					p[n].r = (cos(angle) + Q_crandom(&seed) * jitter) * ringRadius;
					p[n].u = (sin(angle) + Q_crandom(&seed) * jitter) * ringRadius;
				}
				p[n].inner = (i < 6) ? qtrue : qfalse;
			}
			break;

		case SGP_CPMA:
			/* CPMA QVM: fixed table, no Q_crandom, koeff 1000 */
			for (i = 0; i < 32; i += 2, n++)
			{
				p[n].r = 16.0f * 1000.0f * shotgunPatternMap[i];
				p[n].u = 16.0f * 1000.0f * shotgunPatternMap[i + 1];
				p[n].inner = qfalse;
			}
			break;

		case SGP_CPM:
			for (i = 0; i < 32; i += 2, n++)
			{
				p[n].r = 16.0f * 900.0f * (shotgunPatternMap[i] + (Q_crandom(&seed) / 10.0f));
				p[n].u = 16.0f * 900.0f * (shotgunPatternMap[i + 1] + (Q_crandom(&seed) / 10.0f));
				p[n].inner = qfalse;
			}
			break;

		default:
			for (n = 0; n < 11; n++)
			{
				p[n].r = 16.0f * Q_crandom(&seed) * 700.0f;
				p[n].u = 16.0f * Q_crandom(&seed) * 700.0f;
				p[n].inner = qfalse;
			}
			break;
	}
	return n;
}

/* forward, right, up of a blast: qalive sends a world point in origin2, Q3 a direction */
static void CG_ShotgunAxis(const float* origin, const float* origin2, vec3_t forward, vec3_t right, vec3_t up)
{
	if (cgs.qlMovement)
	{
		VectorSubtract(origin2, origin, forward);
		VectorNormalize(forward);
	}
	else
	{
		VectorNormalize2(origin2, forward);
	}
	PerpendicularVector(right, forward);
	CrossProduct(forward, right, up);
}

void CG_ShotgunPattern(float* origin, float* origin2, int seed, int otherEntityNum)
{
	sgPellet_t  pellets[SG_MAX_PELLETS];
	vec3_t      end, forward, right, up;
	int         i, n;

	CG_ShotgunAxis(origin, origin2, forward, right, up);
	n = CG_ShotgunPellets(CG_ShotgunPatternType(), seed, qfalse, pellets);
	for (i = 0; i < n; i++)
	{
		VectorMA(origin, 8192 * 16, forward, end);
		VectorMA(end, pellets[i].r, right, end);
		VectorMA(end, pellets[i].u, up, end);
		CG_ShotgunPellet(origin, end, otherEntityNum);
	}
}

#ifdef CG_PREDICT_HITSCAN
/*
==============
CG_ShotgunPatternDamage

The server's blast with no effects: damage[client] gets the damage of the
pellets that landed, quad in. Per pellet: VQ3 10, CPM / CPMA 6, or CS 910 sg;
ql the inner ring sg and the rest sgo, quad first, then falloff (sgf per sgr
units, not under 1), as qalive ShotgunPellet.
==============
*/
void CG_ShotgunPatternDamage(float* origin, float* origin2, int seed, int skipNum, float quad, int* damage)
{
	sgPellet_t  pellets[SG_MAX_PELLETS];
	vec3_t      end, forward, right, up;
	trace_t     tr;
	int         i, n;
	const int   pattern = CG_ShotgunPatternType();
	int         base, outer;

	base = cgs.hitscanDamageSg;
	if (base < 0)
	{
		base = (pattern == SGP_QL) ? 5 : (pattern == SGP_VQ3) ? 10 : 6;
	}
	outer = cgs.hitscanDamageSgOuter >= 0 ? cgs.hitscanDamageSgOuter : base;

	CG_ShotgunAxis(origin, origin2, forward, right, up);
	n = CG_ShotgunPellets(pattern, seed, qtrue, pellets);
	for (i = 0; i < n; i++)
	{
		int d;

		VectorMA(origin, 8192 * 16, forward, end);
		VectorMA(end, pellets[i].r, right, end);
		VectorMA(end, pellets[i].u, up, end);
		CG_PredictHitTrace(&tr, origin, end, skipNum, MASK_SHOT, qtrue);
		if (tr.entityNum >= MAX_CLIENTS || (tr.surfaceFlags & SURF_NOIMPACT))
		{
			continue;
		}
		if (pattern == SGP_QL)
		{
			d = (int)((pellets[i].inner ? base : outer) * quad);
			if (cgs.hitscanSgFalloff && cgs.hitscanSgFalloffRange > 0)
			{
				int dist = (int)Distance(origin, tr.endpos);

				while (dist > 0)
				{
					dist -= cgs.hitscanSgFalloffRange;
					d -= cgs.hitscanSgFalloff;
				}
				if (d < 1)
				{
					d = 1;
				}
			}
		}
		else
		{
			d = (int)(base * quad);
		}
		damage[tr.entityNum] += d;
	}
}
#endif

/*
==============
CG_ShotgunFire
==============
*/
void CG_ShotgunFire(entityState_t* es)
{
	vec3_t  v;
	int     contents;

	VectorSubtract(es->origin2, es->pos.trBase, v);
	VectorNormalize(v);
	VectorScale(v, 32, v);
	VectorAdd(es->pos.trBase, v, v);
	if (cgs.glconfig.hardwareType != GLHW_RAGEPRO && cg_smoke_sg.integer)
	{
		// ragepro can't alpha fade, so don't even bother with smoke
		vec3_t          up;

		contents = trap_CM_PointContents(es->pos.trBase, 0);
		if (!(contents & CONTENTS_WATER))
		{
			VectorSet(up, 0, 0, 8);
			CG_SmokePuff(v, up, 32, 1, 1, 1, 0.33f, 900, cg.time, 0, LEF_PUFF_DONT_SCALE,
			             (cg_nomip.integer & 256) ? cgs.media.shotgunSmokePuffNoPicMipShader : cgs.media.shotgunSmokePuffShader);
		}
	}
	CG_ShotgunPattern(es->pos.trBase, es->origin2, es->eventParm, es->otherEntityNum);
}

/*
============================================================================

BULLETS

============================================================================
*/

/*
======================
CG_GetFirstPersonRailgunMuzzlePoint

Calculate railgun muzzle position for first person view using weapon model tags
Same logic as CG_AddPlayerWeapon, just get flash.origin for railgun
======================
*/
qboolean CG_GetFirstPersonRailgunMuzzlePoint(vec3_t muzzle)
{
	refEntity_t hand;
	refEntity_t gun;
	refEntity_t flash;
	orientation_t lerped;
	vec3_t angles;
	weaponInfo_t* weapon;
	centity_t* cent;
	clientInfo_t* ci;
	float fovOffset;

	if (cg.renderingThirdPerson)
	{
		return qfalse;
	}

	cent = &cg.predictedPlayerEntity;
	weapon = &cg_weapons[WP_RAILGUN];

	if (!weapon->registered || !weapon->handsModel || !weapon->weaponModel || !weapon->flashModel)
	{
		return qfalse;
	}

	// Set up hand (minimal setup for tag positioning)
	memset(&hand, 0, sizeof(hand));
	CG_CalculateWeaponPosition(hand.origin, angles);
	fovOffset = (cg_fov.integer > 90) ? -0.2 * (cg_fov.integer - 90) : 0;
	VectorMA(hand.origin, cg_gun_x.value, cg.refdef.viewaxis[0], hand.origin);
	VectorMA(hand.origin, cg_gun_y.value, cg.refdef.viewaxis[1], hand.origin);
	VectorMA(hand.origin, (cg_gun_z.value + fovOffset), cg.refdef.viewaxis[2], hand.origin);
	AnglesToAxis(angles, hand.axis);
	ci = &cgs.clientinfo[cent->currentState.clientNum];
	hand.frame = CG_MapTorsoToWeaponFrame(ci, cent->pe.torso.frame);
	hand.oldframe = CG_MapTorsoToWeaponFrame(ci, cent->pe.torso.oldFrame);
	hand.backlerp = cent->pe.torso.backlerp;
	hand.hModel = weapon->handsModel;

	// Position gun on tag_weapon, then apply railgun offset
	CG_PositionEntityOnTag(&gun, &hand, weapon->handsModel, "tag_weapon");
	trap_R_LerpTag(&lerped, weapon->handsModel, hand.oldframe, hand.frame,
	               1.0f - hand.backlerp, "tag_weapon");
	/* Undo tag Y (already in gun from PositionEntityOnTag), match CG_AddPlayerWeapon cg_gunPos logic */
	VectorMA(gun.origin, -lerped.origin[1], hand.axis[1], gun.origin);
	VectorMA(gun.origin, 0.45, hand.axis[1], gun.origin);
	if (cg_gunPos.integer == 2)
	{
		VectorMA(gun.origin, -lerped.origin[1], hand.axis[1], gun.origin);
	}
	else if (cg_gunPos.integer != 3)
	{
		VectorMA(gun.origin, lerped.origin[1], hand.axis[1], gun.origin);
	}
	gun.frame = hand.frame;
	gun.oldframe = hand.oldframe;
	gun.backlerp = hand.backlerp;
	gun.hModel = weapon->weaponModel;

	// Position flash on tag_flash
	memset(&flash, 0, sizeof(flash));
	flash.hModel = weapon->flashModel;
	CG_PositionRotatedEntityOnTag(&flash, &gun, weapon->weaponModel, "tag_flash");

	VectorCopy(flash.origin, muzzle);
	VectorMA(muzzle, 2, hand.axis[2], muzzle);
	return qtrue;
}

/*
======================
CG_CalcMuzzlePoint
======================
*/
static qboolean CG_CalcMuzzlePoint(int entityNum, vec3_t muzzle)
{
	vec3_t      forward;
	centity_t*   cent;

	if (entityNum == cg.snap->ps.clientNum)
	{
		VectorCopy(cg.snap->ps.origin, muzzle);
		muzzle[2] += cg.snap->ps.viewheight;
		AngleVectors(cg.snap->ps.viewangles, forward, NULL, NULL);
		VectorMA(muzzle, 14, forward, muzzle);
		return qtrue;
	}

	cent = &cg_entities[entityNum];
	if (!cent->currentValid)
	{
		return qfalse;
	}

	VectorCopy(cent->currentState.pos.trBase, muzzle);

	AngleVectors(cent->currentState.apos.trBase, forward, NULL, NULL);
	muzzle[2] += CG_EntityViewHeight(cent);

	VectorMA(muzzle, 14, forward, muzzle);

	return qtrue;

}

/*
======================
CG_Bullet

Renders bullet effects.
======================
*/
void CG_Bullet(vec3_t end, int sourceEntityNum, vec3_t normal, qboolean flesh, int fleshEntityNum)
{
	trace_t trace;
	int sourceContentType, destContentType;
	vec3_t      start;

	// if the shooter is currently valid, calc a source point and possibly
	// do trail effects
	if (sourceEntityNum >= 0 && cg_tracerChance.value > 0)
	{
		if (CG_CalcMuzzlePoint(sourceEntityNum, start))
		{
			sourceContentType = trap_CM_PointContents(start, 0);
			destContentType = trap_CM_PointContents(end, 0);

			// do a complete bubble trail if necessary
			if ((sourceContentType == destContentType) && (sourceContentType & CONTENTS_WATER))
			{
				CG_BubbleTrail(start, end, 32);
			}
			// bubble trail from water into air
			else if ((sourceContentType & CONTENTS_WATER))
			{
				trap_CM_BoxTrace(&trace, end, start, NULL, NULL, 0, CONTENTS_WATER);
				CG_BubbleTrail(start, trace.endpos, 32);
			}
			// bubble trail from air into water
			else if ((destContentType & CONTENTS_WATER))
			{
				trap_CM_BoxTrace(&trace, start, end, NULL, NULL, 0, CONTENTS_WATER);
				CG_BubbleTrail(trace.endpos, end, 32);
			}

			// draw a tracer
			if (random() < cg_tracerChance.value)
			{
				CG_Tracer(start, end);
			}
		}
	}

	// impact splash and mark
	if (flesh)
	{
		CG_Bleed(end, fleshEntityNum);
		// and what drips out of the wound
		CG_GibsHitBlood(end, fleshEntityNum, WP_MACHINEGUN);
	}
	else
	{
		CG_MissileHitWall(WP_MACHINEGUN, 0, end, normal, IMPACTSOUND_DEFAULT);
	}

}
