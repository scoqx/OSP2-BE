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
// cg_view.c -- setup all the parameters (position, angle, etc)
// for a 3D rendering
#include "cg_local.h"


/*
=============================================================================

  MODEL TESTING

The viewthing and gun positioning tools from Q2 have been integrated and
enhanced into a single model testing facility.

Model viewing can begin with either "testmodel <modelname>" or "testgun <modelname>".

The names must be the full pathname after the basedir, like
"models/weapons/v_launch/tris.md3" or "players/male/tris.md3"

Testmodel will create a fake entity 100 units in front of the current view
position, directly facing the viewer.  It will remain immobile, so you can
move around it to view it from different angles.

Testgun will cause the model to follow the player around and supress the real
view weapon model.  The default frame 0 of most guns is completely off screen,
so you will probably have to cycle a couple frames to see it.

"nextframe", "prevframe", "nextskin", and "prevskin" commands will change the
frame or skin of the testmodel.  These are bound to F5, F6, F7, and F8 in
q3default.cfg.

If a gun is being tested, the "gun_x", "gun_y", and "gun_z" variables will let
you adjust the positioning.

Note that none of the model testing features update while the game is paused, so
it may be convenient to test with deathmatch set to 1 so that bringing down the
console doesn't pause the game.

=============================================================================
*/

/*
=================
CG_TestModel_f

Creates an entity in front of the current position, which
can then be moved around
=================
*/
// void CG_TestModel_f(void)
// {
//  vec3_t      angles;

//  memset(&cg.testModelEntity, 0, sizeof(cg.testModelEntity));
//  if (trap_Argc() < 2)
//  {
//      return;
//  }

//  Q_strncpyz(cg.testModelName, CG_Argv(1), MAX_QPATH);
//  cg.testModelEntity.hModel = trap_R_RegisterModel(cg.testModelName);

//  if (trap_Argc() == 3)
//  {
//      cg.testModelEntity.backlerp = atof(CG_Argv(2));
//      cg.testModelEntity.frame = 1;
//      cg.testModelEntity.oldframe = 0;
//  }
//  if (! cg.testModelEntity.hModel)
//  {
//      CG_Printf("Can't register model\n");
//      return;
//  }

//  VectorMA(cg.refdef.vieworg, 100, cg.refdef.viewaxis[0], cg.testModelEntity.origin);

//  angles[PITCH] = 0;
//  angles[YAW] = 180 + cg.refdefViewAngles[1];
//  angles[ROLL] = 0;

//  AnglesToAxis(angles, cg.testModelEntity.axis);
//  cg.testGun = qfalse;
// }

// /*
// =================
// CG_TestGun_f

// Replaces the current view weapon with the given model
// =================
// */
// void CG_TestGun_f(void)
// {
//  CG_TestModel_f();
//  cg.testGun = qtrue;
//  cg.testModelEntity.renderfx = RF_MINLIGHT | RF_DEPTHHACK | RF_FIRST_PERSON;
// }


// void CG_TestModelNextFrame_f(void)
// {
//  cg.testModelEntity.frame++;
//  CG_Printf("frame %i\n", cg.testModelEntity.frame);
// }

// void CG_TestModelPrevFrame_f(void)
// {
//  cg.testModelEntity.frame--;
//  if (cg.testModelEntity.frame < 0)
//  {
//      cg.testModelEntity.frame = 0;
//  }
//  CG_Printf("frame %i\n", cg.testModelEntity.frame);
// }

// void CG_TestModelNextSkin_f(void)
// {
//  cg.testModelEntity.skinNum++;
//  CG_Printf("skin %i\n", cg.testModelEntity.skinNum);
// }

// void CG_TestModelPrevSkin_f(void)
// {
//  cg.testModelEntity.skinNum--;
//  if (cg.testModelEntity.skinNum < 0)
//  {
//      cg.testModelEntity.skinNum = 0;
//  }
//  CG_Printf("skin %i\n", cg.testModelEntity.skinNum);
// }

// static void CG_AddTestModel(void)
// {
//  int     i;

//  // re-register the model, because the level may have changed
//  cg.testModelEntity.hModel = trap_R_RegisterModel(cg.testModelName);
//  if (! cg.testModelEntity.hModel)
//  {
//      CG_Printf("Can't register model\n");
//      return;
//  }

//  // if testing a gun, set the origin reletive to the view origin
//  if (cg.testGun)
//  {
//      VectorCopy(cg.refdef.vieworg, cg.testModelEntity.origin);
//      VectorCopy(cg.refdef.viewaxis[0], cg.testModelEntity.axis[0]);
//      VectorCopy(cg.refdef.viewaxis[1], cg.testModelEntity.axis[1]);
//      VectorCopy(cg.refdef.viewaxis[2], cg.testModelEntity.axis[2]);

//      // allow the position to be adjusted
//      for (i = 0 ; i < 3 ; i++)
//      {
//          cg.testModelEntity.origin[i] += cg.refdef.viewaxis[0][i] * cg_gun_x.value;
//          cg.testModelEntity.origin[i] += cg.refdef.viewaxis[1][i] * cg_gun_y.value;
//          cg.testModelEntity.origin[i] += cg.refdef.viewaxis[2][i] * cg_gun_z.value;
//      }
//  }

//  trap_R_AddRefEntityToScene(&cg.testModelEntity);
// }



// //============================================================================


/*
=================
CG_CalcVrect

Sets the coordinates of the rendered window
=================
*/
static void CG_CalcVrect(void)
{
	int     size;

	// the intermission should allways be full screen
	if (cg.snap->ps.pm_type == PM_INTERMISSION)
	{
		size = 100;
	}
	else
	{
		// bound normal viewsize
		if (cg_viewsize.integer < 30)
		{
			trap_Cvar_Set("cg_viewsize", "30");
			size = 30;
		}
		else if (cg_viewsize.integer > 100)
		{
			trap_Cvar_Set("cg_viewsize", "100");
			size = 100;
		}
		else
		{
			size = cg_viewsize.integer;
		}

	}
	cg.refdef.width = cgs.glconfig.vidWidth * size / 100;
	cg.refdef.width &= ~1;

	cg.refdef.height = cgs.glconfig.vidHeight * size / 100;
	cg.refdef.height &= ~1;

	cg.refdef.x = (cgs.glconfig.vidWidth - cg.refdef.width) / 2;
	cg.refdef.y = (cgs.glconfig.vidHeight - cg.refdef.height) / 2;
}

//==============================================================================


/*
===============
CG_OffsetThirdPersonView

===============
*/
#define FOCUS_DISTANCE  512
static void CG_OffsetThirdPersonView(void)
{
	vec3_t      forward, right, up;
	vec3_t      view;
	vec3_t      focusAngles;
	trace_t     trace;
	static vec3_t   mins = { -4, -4, -4 };
	static vec3_t   maxs = { 4, 4, 4 };
	vec3_t      focusPoint;
	float       focusDist;
	float       forwardScale, sideScale;

	cg.refdef.vieworg[2] += cg.predictedPlayerState.viewheight;

	VectorCopy(cg.refdefViewAngles, focusAngles);

	// if dead, look at killer
	if (cg.predictedPlayerState.stats[STAT_HEALTH] <= 0)
	{
		focusAngles[YAW] = cg.predictedPlayerState.stats[STAT_DEAD_YAW];
		cg.refdefViewAngles[YAW] = cg.predictedPlayerState.stats[STAT_DEAD_YAW];

		if (cg_killcamState == CG_KILLCAM_PENDING || cg_killcamState == CG_KILLCAM_CORPSE)
		{
			CG_KillcamDeadAngles(focusAngles);
			cg.refdefViewAngles[YAW] = focusAngles[YAW];
			cg.refdefViewAngles[PITCH] = focusAngles[PITCH];
		}
	}

	if (focusAngles[PITCH] > 45)
	{
		focusAngles[PITCH] = 45;        // don't go too far overhead
	}
	AngleVectors(focusAngles, forward, NULL, NULL);

	VectorMA(cg.refdef.vieworg, FOCUS_DISTANCE, forward, focusPoint);

	VectorCopy(cg.refdef.vieworg, view);

	view[2] += 8;

	cg.refdefViewAngles[PITCH] *= 0.5;

	AngleVectors(cg.refdefViewAngles, forward, right, up);

	forwardScale = cos(cg_thirdPersonAngle.value / 180 * M_PI);
	sideScale = sin(cg_thirdPersonAngle.value / 180 * M_PI);
	VectorMA(view, -cg_thirdPersonRange.value * forwardScale, forward, view);
	VectorMA(view, -cg_thirdPersonRange.value * sideScale, right, view);

	// trace a ray from the origin to the viewpoint to make sure the view isn't
	// in a solid block.  Use an 8 by 8 block to prevent the view from near clipping anything

	if (!cg_cameraMode.integer)
	{
		CG_Trace(&trace, cg.refdef.vieworg, mins, maxs, view, cg.predictedPlayerState.clientNum, MASK_SOLID);

		if (trace.fraction != 1.0)
		{
			VectorCopy(trace.endpos, view);
			view[2] += (1.0 - trace.fraction) * 32;
			// try another trace to this position, because a tunnel may have the ceiling
			// close enogh that this is poking out

			CG_Trace(&trace, cg.refdef.vieworg, mins, maxs, view, cg.predictedPlayerState.clientNum, MASK_SOLID);
			VectorCopy(trace.endpos, view);
		}
	}


	VectorCopy(view, cg.refdef.vieworg);

	// select pitch to look at focus point from vieword
	VectorSubtract(focusPoint, cg.refdef.vieworg, focusPoint);
	focusDist = sqrt(focusPoint[0] * focusPoint[0] + focusPoint[1] * focusPoint[1]);
	if (focusDist < 1)
	{
		focusDist = 1;  // should never happen
	}
	cg.refdefViewAngles[PITCH] = -180 / M_PI * atan2(focusPoint[2], focusDist);
	cg.refdefViewAngles[YAW] -= cg_thirdPersonAngle.value;
}


// this causes a compiler bug on mac MrC compiler
static void CG_StepOffset(void)
{
	int     timeDelta;

	// smooth out stair climbing
	timeDelta = cg.time - cg.stepTime;
	if (timeDelta < STEP_TIME)
	{
		cg.refdef.vieworg[2] -= cg.stepChange
		                        * (STEP_TIME - timeDelta) / STEP_TIME;
	}
}

/*
===============
CG_OffsetFirstPersonView

===============
*/
static void CG_OffsetFirstPersonView(void)
{
	float*           origin;
	float*           angles;
	float           bob;
	float           ratio;
	float           delta;
	float           speed;
	float           f;
	vec3_t          predictedVelocity;
	int             timeDelta;

	if (cg.snap->ps.pm_type == PM_INTERMISSION)
	{
		return;
	}

	origin = cg.refdef.vieworg;
	angles = cg.refdefViewAngles;

	// if dead, fix the angle and don't add any kick
	if (cg.snap->ps.stats[STAT_HEALTH] <= 0)
	{
		angles[ROLL] = 40;
		angles[PITCH] = -15;
		angles[YAW] = cg.snap->ps.stats[STAT_DEAD_YAW];
		origin[2] += cg.predictedPlayerState.viewheight;
		return;
	}
	// add angles based on weapon kick
	VectorAdd(angles, cg.kick_angles, angles);

	// add angles based on damage kick
	if (cg.damageTime && cg_damageKick.integer)
	{
		ratio = cg.time - cg.damageTime;
		if (ratio < DAMAGE_DEFLECT_TIME)
		{
			ratio /= DAMAGE_DEFLECT_TIME;
			angles[PITCH] += ratio * cg.v_dmg_pitch;
			angles[ROLL] += ratio * cg.v_dmg_roll;
		}
		else
		{
			ratio = 1.0 - (ratio - DAMAGE_DEFLECT_TIME) / DAMAGE_RETURN_TIME;
			if (ratio > 0)
			{
				angles[PITCH] += ratio * cg.v_dmg_pitch;
				angles[ROLL] += ratio * cg.v_dmg_roll;
			}
		}
	}

	// add pitch based on fall kick
#if 0
	ratio = (cg.time - cg.landTime) / FALL_TIME;
	if (ratio < 0)
		ratio = 0;
	angles[PITCH] += ratio * cg.fall_value;
#endif

	// add angles based on velocity
	VectorCopy(cg.predictedPlayerState.velocity, predictedVelocity);

	delta = DotProduct(predictedVelocity, cg.refdef.viewaxis[0]);
	angles[PITCH] += delta * cg_runpitch.value;

	delta = DotProduct(predictedVelocity, cg.refdef.viewaxis[1]);
	angles[ROLL] -= delta * cg_runroll.value;

	// add angles based on bob

	// make sure the bob is visible even at low speeds
	speed = cg.xyspeed > 200 ? cg.xyspeed : 200;

	delta = cg.bobfracsin * cg_bobpitch.value * speed;
	if (cg.predictedPlayerState.pm_flags & PMF_DUCKED)
		delta *= 3;     // crouching
	angles[PITCH] += delta;
	delta = cg.bobfracsin * cg_bobroll.value * speed;
	if (cg.predictedPlayerState.pm_flags & PMF_DUCKED)
		delta *= 3;     // crouching accentuates roll
	if (cg.bobcycle & 1)
		delta = -delta;
	angles[ROLL] += delta;

//===================================

	// add view height
	origin[2] += cg.predictedPlayerState.viewheight;

	// smooth out duck height changes
	timeDelta = cg.time - cg.duckTime;
	if (timeDelta < DUCK_TIME)
	{
		cg.refdef.vieworg[2] -= cg.duckChange
		                        * (DUCK_TIME - timeDelta) / DUCK_TIME;
	}

	// add bob height
	bob = cg.bobfracsin * cg.xyspeed * cg_bobup.value;
	if (bob > 6)
	{
		bob = 6;
	}

	origin[2] += bob;


	// add fall height
	delta = cg.time - cg.landTime;
	if (delta < LAND_DEFLECT_TIME)
	{
		f = delta / LAND_DEFLECT_TIME;
		cg.refdef.vieworg[2] += cg.landChange * f;
	}
	else if (delta < LAND_DEFLECT_TIME + LAND_RETURN_TIME)
	{
		delta -= LAND_DEFLECT_TIME;
		f = 1.0 - (delta / LAND_RETURN_TIME);
		cg.refdef.vieworg[2] += cg.landChange * f;
	}

	if (cg_predictStepOffset.integer)
	{
		// add step offset
		CG_StepOffset();
	}

	// add kick offset

	VectorAdd(origin, cg.kick_origin, origin);

	// pivot the eye based on a neck length
#if 0
	{
#define NECK_LENGTH     8
		vec3_t          forward, up;

		cg.refdef.vieworg[2] -= NECK_LENGTH;
		AngleVectors(cg.refdefViewAngles, forward, NULL, up);
		VectorMA(cg.refdef.vieworg, 3, forward, cg.refdef.vieworg);
		VectorMA(cg.refdef.vieworg, NECK_LENGTH, up, cg.refdef.vieworg);
	}
#endif
}

//======================================================================

void CG_ZoomDown_f(void)
{
	if (cg.zoomed || cg_killcamState == CG_KILLCAM_REPLAY)
	{
		return;
	}
	cg.zoomed = qtrue;
	cg.zoomTime = cg.time;
}

void CG_ZoomUp_f(void)
{
	if (!cg.zoomed)
	{
		return;
	}
	cg.zoomed = qfalse;
	cg.zoomTime = cg.time;
}

void CG_ZoomToggle_f(void)
{
	if (cg_killcamState == CG_KILLCAM_REPLAY)
	{
		return;
	}
	if (cg.zoomed)
	{
		cg.zoomed = qfalse;
		cg.zoomTime = cg.time;
	}
	else
	{
		cg.zoomed = qtrue;
		cg.zoomTime = cg.time;
	}
}

/*
====================
CG_CalcFov

Fixed fov at intermissions, otherwise account for fov variable and zooms.
====================
*/
/*
=================
CG_TanHalfFov

tan(fov / 2) for markers and sprites that keep their size on screen. The fov rarely
changes, so the last two answers are kept: tan() is an engine call.
=================
*/
float CG_TanHalfFov(float fovDegrees)
{
	static float fov[2] = { -1.0f, -1.0f };
	static float result[2];
	static int   next;
	int          i;

	for (i = 0; i < 2; i++)
	{
		if (fov[i] == fovDegrees)
		{
			return result[i];
		}
	}
	i = next;
	next ^= 1;
	fov[i] = fovDegrees;
	result[i] = tan(fovDegrees * (float)M_PI / 360.0f);
	return result[i];
}

#define WAVE_AMPLITUDE  1
#define WAVE_FREQUENCY  0.4

float CG_AdjustViewFov(float fov)
{
	if (cg_fovAspectAdjust.integer && !(cgs.dmflags & DF_FIXED_FOV)
	    && cg.predictedPlayerState.pm_type != PM_INTERMISSION)
	{
		return Q_FovFrom4By3(fov, cg.refdef.width, cg.refdef.height);
	}

	return fov;
}

static int CG_CalcFov(void)
{
	float   x;
	float   phase;
	float   v;
	int     contents;
	float   fov_x, fov_y;
	float   zoomFov;
	float   f;
	int     inwater;
	int     zoomTime = cg_zoomTime.integer;

	if (cg.predictedPlayerState.pm_type == PM_INTERMISSION)
	{
		// if in intermission, use a fixed value
		fov_x = 90;
	}
	else
	{
		// user selectable
		if (cgs.dmflags & DF_FIXED_FOV)
		{
			// dmflag to prevent wide fov for all clients
			fov_x = 90;
		}
		else
		{
			fov_x = cg_fov.value;
			if (fov_x < 1)
			{
				fov_x = 1;
			}
			else if (fov_x > 160)
			{
				fov_x = 160;
			}
		}

		// account for zooms
		zoomFov = cg_zoomFov.value;
		if (zoomFov < 1)
		{
			zoomFov = 1;
		}
		else if (zoomFov > 160)
		{
			zoomFov = 160;
		}

		if (zoomTime > 2000)
		{
			zoomTime = 2000;
		}
		else if (zoomTime < 0)
		{
			zoomTime = 0;
		}

		if (zoomTime)
		{
			f = (cg.time - cg.zoomTime) / (float)zoomTime;
		}
		else
		{
			f = 1.0;
		}

		if (cg.zoomed)
		{
			if (f > 1.0)
			{
				fov_x = zoomFov;
			}
			else
			{
				fov_x = fov_x + f * (zoomFov - fov_x);
			}
		}
		else
		{
			if (f <= 1.0)
			{
				fov_x = zoomFov + f * (fov_x - zoomFov);
			}
		}
	}

	fov_x = CG_AdjustViewFov(fov_x);
	x = cg.refdef.width / tan(fov_x / 360 * M_PI);
	fov_y = atan2(cg.refdef.height, x);
	fov_y = fov_y * 360 / M_PI;

	// warp if underwater
	contents = CG_PointContents(cg.refdef.vieworg, -1);
	if (contents & (CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA) && cg_underwaterFovWarp.integer)
	{
		phase = cg.time / 1000.0 * WAVE_FREQUENCY * M_PI * 2;
		v = WAVE_AMPLITUDE * sin(phase);
		fov_x += v;
		fov_y -= v;
		inwater = qtrue;
	}
	else
	{
		inwater = qfalse;
	}


	// set it
	cg.refdef.fov_x = fov_x;
	cg.refdef.fov_y = fov_y;

	if (!cg.zoomed)
	{
		cg.zoomSensitivity = 1;
	}
	else
	{
		if (cg_zoomSensitivityAuto.integer)
		{
			cg.zoomSensitivity = cg.refdef.fov_y / 75.0;
		}
		else
		{
			cg.zoomSensitivity = cg_zoomSensitivityMultiplier.value;
		}
	}

	return inwater;
}



/*
===============
CG_DamageBlendBlob

===============
*/
static void CG_DamageBlendBlob(void)
{
	int         t;
	int         maxTime;
	refEntity_t     ent;

	if (cg_damageDraw.integer < 1 || cg_damageDraw.integer > 2)
	{
		return;
	}

	if (!cg.damageValue)
	{
		return;
	}

	//if (cg.cameraMode) {
	//  return;
	//}

	// ragePro systems can't fade blends, so don't obscure the screen
	if (cgs.glconfig.hardwareType == GLHW_RAGEPRO)
	{
		return;
	}

	maxTime = DAMAGE_TIME;
	t = cg.time - cg.damageTime;
	if (t <= 0 || t >= maxTime)
	{
		return;
	}


	memset(&ent, 0, sizeof(ent));
	ent.reType = RT_SPRITE;
	ent.renderfx = RF_FIRST_PERSON;

	VectorMA(cg.refdef.vieworg, 8, cg.refdef.viewaxis[0], ent.origin);
	if (cg_damageDraw.integer == 1)
	{
		VectorMA(ent.origin, cg.damageX * -8, cg.refdef.viewaxis[1], ent.origin);
		VectorMA(ent.origin, cg.damageY * 8, cg.refdef.viewaxis[2], ent.origin);
	}


	if (cg_damageDraw.integer == 2)
	{
		float opaque = 1.0f - cg_damageIndicatorOpaque.value;
		float phi = atan2(cg.damageY, cg.damageX);
		phi = phi / M_PI * 180;
		if (phi < 0)
		{
			phi += 360;
		}
		ent.rotation = phi;
		// make sure it stays the same size regardless of fov
		ent.radius = tan(cg.refdef.fov_x * M_PI / 360.0);
		ent.radius *= 3.5 * cg_damageIndicatorScale.value;
		ent.customShader = cgs.media.damageIndicatorCenter;
		ent.shaderRGBA[0] = 255;
		ent.shaderRGBA[1] = 0;
		ent.shaderRGBA[2] = 0;
		ent.shaderRGBA[3] = 255.0 * opaque * (1.0 - ((float)t / maxTime));
	}
	else
	{
		vec4_t bloodColor;

		CG_GetBloodColor(bloodColor);
		ent.radius = cg.damageValue * 3;
		ent.rotation = cg.damageBloodRotation;
		ent.customShader = cg_oldBlood.integer ? cgs.media.viewBloodShaderOld : cgs.media.viewBloodShader;
		ent.shaderRGBA[0] = bloodColor[0] * 255;
		ent.shaderRGBA[1] = bloodColor[1] * 255;
		ent.shaderRGBA[2] = bloodColor[2] * 255;
		ent.shaderRGBA[3] = 200 * (1.0 - ((float)t / maxTime));
	}

	trap_R_AddRefEntityToScene(&ent);
}


/*
===============
CG_DrawVignetteBorder

Draws the vignette texture as an 8-piece border (4 corners + 4 edges).
===============
*/
static void CG_DrawVignetteBorder(float alpha, float damageIntensity, qboolean directional)
{
	float   coverage;
	int     borderBase;
	int     leftBorder, rightBorder, topBorder, bottomBorder;
	int     innerWidth, innerHeight;
	float   leftWeight, rightWeight, topWeight, bottomWeight;
	vec4_t  red;
	int     x, y, w, h;
	const float UV_EDGE_H = 0.21f;
	const float UV_EDGE_V = 0.30f;

	if (alpha <= 0.0f || damageIntensity <= 0.0f)
	{
		return;
	}

	coverage = damageIntensity / 4.0f;
	borderBase = (int)(coverage * cg.refdef.height);
	if (borderBase < 1)
	{
		borderBase = 1;
	}

	if (directional)
	{
		leftWeight = 1.0f - cg.damageX;
		rightWeight = 1.0f + cg.damageX;
		topWeight = 1.0f + cg.damageY;
		bottomWeight = 1.0f - cg.damageY;
	}
	else
	{
		leftWeight = rightWeight = topWeight = bottomWeight = 1.0f;
	}

	leftBorder = (int)(borderBase * leftWeight);
	rightBorder = (int)(borderBase * rightWeight);
	topBorder = (int)(borderBase * topWeight);
	bottomBorder = (int)(borderBase * bottomWeight);

	innerWidth = cg.refdef.width - leftBorder - rightBorder;
	innerHeight = cg.refdef.height - topBorder - bottomBorder;

	red[0] = 1.0f;
	red[1] = 0.0f;
	red[2] = 0.0f;
	red[3] = alpha;

	trap_R_SetColor(red);

	x = cg.refdef.x;
	y = cg.refdef.y;
	w = cg.refdef.width;
	h = cg.refdef.height;

	if (leftBorder > 0 && topBorder > 0)
	{
		trap_R_DrawStretchPic(x, y, leftBorder, topBorder,
		                      0.0f, 0.0f, UV_EDGE_H, UV_EDGE_V, cgs.media.vignetteShader);
	}
	if (rightBorder > 0 && topBorder > 0)
	{
		trap_R_DrawStretchPic(x + w - rightBorder, y, rightBorder, topBorder,
		                      1.0f - UV_EDGE_H, 0.0f, 1.0f, UV_EDGE_V, cgs.media.vignetteShader);
	}
	if (leftBorder > 0 && bottomBorder > 0)
	{
		trap_R_DrawStretchPic(x, y + h - bottomBorder, leftBorder, bottomBorder,
		                      0.0f, 1.0f - UV_EDGE_V, UV_EDGE_H, 1.0f, cgs.media.vignetteShader);
	}
	if (rightBorder > 0 && bottomBorder > 0)
	{
		trap_R_DrawStretchPic(x + w - rightBorder, y + h - bottomBorder, rightBorder, bottomBorder,
		                      1.0f - UV_EDGE_H, 1.0f - UV_EDGE_V, 1.0f, 1.0f, cgs.media.vignetteShader);
	}
	if (leftBorder > 0 && innerHeight > 0)
	{
		trap_R_DrawStretchPic(x, y + topBorder, leftBorder, innerHeight,
		                      0.0f, UV_EDGE_V, UV_EDGE_H, 1.0f - UV_EDGE_V, cgs.media.vignetteShader);
	}
	if (rightBorder > 0 && innerHeight > 0)
	{
		trap_R_DrawStretchPic(x + w - rightBorder, y + topBorder, rightBorder, innerHeight,
		                      1.0f - UV_EDGE_H, UV_EDGE_V, 1.0f, 1.0f - UV_EDGE_V, cgs.media.vignetteShader);
	}
	if (topBorder > 0 && innerWidth > 0)
	{
		trap_R_DrawStretchPic(x + leftBorder, y, innerWidth, topBorder,
		                      UV_EDGE_H, 0.0f, 1.0f - UV_EDGE_H, UV_EDGE_V, cgs.media.vignetteShader);
	}
	if (bottomBorder > 0 && innerWidth > 0)
	{
		trap_R_DrawStretchPic(x + leftBorder, y + h - bottomBorder, innerWidth, bottomBorder,
		                      UV_EDGE_H, 1.0f - UV_EDGE_V, 1.0f - UV_EDGE_H, 1.0f, cgs.media.vignetteShader);
	}

	trap_R_SetColor(NULL);
}

/*
===============
CG_DamageBorderVignette

Hit damage vignette border (cg_damageDraw 3). Opacity via cg_damageFrameOpaque.
===============
*/
void CG_DamageBorderVignette(void)
{
	int     t, maxTime;
	float   alpha, damageIntensity;

	if (cg.renderingThirdPerson || !cg.damageValue)
	{
		return;
	}

	maxTime = DAMAGE_TIME;
	t = cg.time - cg.damageTime;
	if (t <= 0 || t >= maxTime)
	{
		return;
	}

	alpha = (1.0f - ((float)t / maxTime)) * cg_damageFrameOpaque.value;

	damageIntensity = (cg.damageValue - 5.0f) / 5.0f;
	if (damageIntensity < 0.2f)
	{
		damageIntensity = 0.2f;
	}

	CG_DrawVignetteBorder(alpha, damageIntensity, qtrue);
}

/*
===============
CG_DamageBorderVignetteLowHealth

Low-health pulsing vignette (cg_damageDraw 3 + cg_damageDrawFrame bit 4).
===============
*/
void CG_DamageBorderVignetteLowHealth(float alpha)
{
	if (cg.renderingThirdPerson)
	{
		return;
	}

	/* Medium hit coverage, uniform sides */
	CG_DrawVignetteBorder(alpha, 0.5f, qfalse);
}


/*
===============
CG_CalcViewValues

Sets cg.refdef view values
===============
*/
static int CG_CalcViewValues(void)
{
	playerState_t*   ps;

	memset(&cg.refdef, 0, sizeof(cg.refdef));

	// strings for in game rendering
	// Q_strncpyz( cg.refdef.text[0], "Park Ranger", sizeof(cg.refdef.text[0]) );
	// Q_strncpyz( cg.refdef.text[1], "19", sizeof(cg.refdef.text[1]) );

	// calculate size of 3D view
	CG_CalcVrect();

	ps = &cg.predictedPlayerState;
	/*
	    if (cg.cameraMode) {
	        vec3_t origin, angles;
	        if (trap_getCameraInfo(cg.time, &origin, &angles)) {
	            VectorCopy(origin, cg.refdef.vieworg);
	            angles[ROLL] = 0;
	            VectorCopy(angles, cg.refdefViewAngles);
	            AnglesToAxis( cg.refdefViewAngles, cg.refdef.viewaxis );
	            return CG_CalcFov();
	        } else {
	            cg.cameraMode = qfalse;
	        }
	    }
	*/
	// intermission view
	if (ps->pm_type == PM_INTERMISSION)
	{
		VectorCopy(ps->origin, cg.refdef.vieworg);
		VectorCopy(ps->viewangles, cg.refdefViewAngles);
		AnglesToAxis(cg.refdefViewAngles, cg.refdef.viewaxis);
		return CG_CalcFov();
	}

	cg.bobcycle = (ps->bobCycle & 128) >> 7;
	cg.bobfracsin = fabs(sin((ps->bobCycle & 127) / 127.0 * M_PI));
	cg.xyspeed = sqrt(ps->velocity[0] * ps->velocity[0] +
	                  ps->velocity[1] * ps->velocity[1]);


	VectorCopy(ps->origin, cg.refdef.vieworg);
	VectorCopy(ps->viewangles, cg.refdefViewAngles);

	if (cg_cameraOrbit.integer)
	{
		if (cg.time > cg.nextOrbitTime)
		{
			cg.nextOrbitTime = cg.time + cg_cameraOrbitDelay.integer;
			cg_thirdPersonAngle.value += cg_cameraOrbit.value;
		}
	}
	// add error decay
	if (cg_errorDecay.value > 0)
	{
		int     t;
		float   f;

		t = cg.time - cg.predictedErrorTime;
		f = (cg_errorDecay.value - t) / cg_errorDecay.value;
		if (f > 0 && f < 1)
		{
			VectorMA(cg.refdef.vieworg, f, cg.predictedError, cg.refdef.vieworg);
		}
		else
		{
			cg.predictedErrorTime = 0;
		}
	}

	if (cg.renderingThirdPerson)
	{
		// back away from character
		CG_OffsetThirdPersonView();
	}
	else
	{
		// offset for local bobbing and kicks
		CG_OffsetFirstPersonView();
	}

	// position eye reletive to origin
	AnglesToAxis(cg.refdefViewAngles, cg.refdef.viewaxis);

	if (cg.hyperspace)
	{
		cg.refdef.rdflags |= RDF_NOWORLDMODEL | RDF_HYPERSPACE;
	}

	// field of view
	return CG_CalcFov();
}

/*
=====================
CG_PowerupTimerSounds
=====================
*/
static void CG_PowerupTimerSounds(void)
{
	int     i;
	int     t;
	int     tBs;
	qboolean roundWarmupActive;
	static int cg_prevBattleSuitEnd;
#ifdef CG_DEBUG_SERVER
	static int cg_prevRoundStartState;
	static int cg_roundWarmupBsEndTime;
#endif

	roundWarmupActive = (qboolean)(cgs.q3mskRoundWarmup && cgs.roundStartState == 2);

#ifdef CG_DEBUG_SERVER
	if (cg_debugServer.integer == 1)
	{
		if (cgs.q3mskRoundWarmup && cg_prevRoundStartState != cgs.roundStartState)
		{
			if (cg_prevRoundStartState == 2 && cgs.roundStartState == 1 && cg_roundWarmupBsEndTime > 0)
			{
				CG_Printf("Round warmup: ^5%.3f^7 sec\n",
				          (cg.time - cg_roundWarmupBsEndTime) * 0.001f);
				cg_roundWarmupBsEndTime = 0;
			}
			else if (cgs.roundStartState == 2)
			{
				cg_roundWarmupBsEndTime = 0;
			}
			cg_prevRoundStartState = cgs.roundStartState;
		}
	}
	else
	{
		cg_prevRoundStartState = cgs.roundStartState;
		cg_roundWarmupBsEndTime = 0;
	}
#endif

	/* Round warmup "0": battlesuit timer ended while in warmup */
	if (roundWarmupActive && cg_roundSound.integer == 2 && cgs.media.roundWarmup0Sound &&
	        cg_prevBattleSuitEnd > 0)
	{
		tBs = cg.snap->ps.powerups[PW_BATTLESUIT];
		if ((cg_prevBattleSuitEnd > cg.oldTime && cg_prevBattleSuitEnd <= cg.time) ||
		        (tBs == 0 && cg_prevBattleSuitEnd > cg.oldTime))
		{
			trap_S_StartSound(NULL, CG_LISTENER(), CHAN_ITEM, cgs.media.roundWarmup0Sound);
			CG_AnnouncerCountdown(0);
		}
	}

#ifdef CG_DEBUG_SERVER
	if (roundWarmupActive && cg_debugServer.integer == 1 && cg_prevBattleSuitEnd > 0)
	{
		tBs = cg.snap->ps.powerups[PW_BATTLESUIT];
		if ((cg_prevBattleSuitEnd > cg.oldTime && cg_prevBattleSuitEnd <= cg.time) ||
		        (tBs == 0 && cg_prevBattleSuitEnd > cg.oldTime))
		{
			cg_roundWarmupBsEndTime = cg_prevBattleSuitEnd;
		}
	}
#endif

	cg_prevBattleSuitEnd = cg.snap->ps.powerups[PW_BATTLESUIT];

	// powerup timers going away
	for (i = 0 ; i < MAX_POWERUPS ; i++)
	{
		t = cg.snap->ps.powerups[i];
		if (t <= cg.time)
		{
			continue;
		}
		if (t - cg.time >= POWERUP_BLINKS * POWERUP_BLINK_TIME)
		{
			continue;
		}
		if ((t - cg.time) / POWERUP_BLINK_TIME != (t - cg.oldTime) / POWERUP_BLINK_TIME)
		{
			sfxHandle_t sfx;

			sfx = cgs.media.wearOffSound;

			if (roundWarmupActive && i == PW_BATTLESUIT)
			{
				if (cg_roundSound.integer == 0)
				{
					continue;
				}
				if (cg_roundSound.integer == 2)
				{
					sfx = cgs.media.roundWarmup321Sound;
				}
			}
			else if (i >= PW_QUAD && i <= PW_FLIGHT &&
			         (cg_mutePowerUpCountdown.integer & (1 << (i - PW_QUAD))))
			{
				continue;
			}

			/* the recorder's powerups wearing off are not the watched player's; the round beeps are everyone's */
			if (CG_DEMO_EYES_ACTIVE() && !(roundWarmupActive && i == PW_BATTLESUIT))
			{
				continue;
			}

			if (sfx)
			{
				trap_S_StartSound(NULL, CG_LISTENER(), CHAN_ITEM, sfx);
				/* the beeps before a round: one for each second left */
				if (roundWarmupActive && i == PW_BATTLESUIT)
				{
					CG_AnnouncerCountdown((t - cg.time) / POWERUP_BLINK_TIME + 1);
				}
			}
		}
	}
}

/*
=====================
CG_AddBufferedSound
=====================
*/
void CG_AddBufferedSound(sfxHandle_t sfx)
{
	if (!sfx)
		return;
	cg.soundBuffer[cg.soundBufferIn] = sfx;
	cg.soundBufferIn = (cg.soundBufferIn + 1) % MAX_SOUNDBUFFER;
	if (cg.soundBufferIn == cg.soundBufferOut)
	{
		/* full: the oldest goes (past the end it read outside the buffer) */
		cg.soundBufferOut = (cg.soundBufferOut + 1) % MAX_SOUNDBUFFER;
	}
}

/*
=====================
CG_PlayBufferedSounds
=====================
*/
static void CG_PlayBufferedSounds(void)
{
	if (cg.soundTime < cg.time)
	{
		if (cg.soundBufferOut != cg.soundBufferIn && cg.soundBuffer[cg.soundBufferOut])
		{
			trap_S_StartLocalSound(cg.soundBuffer[cg.soundBufferOut], CHAN_ANNOUNCER);
			cg.soundBuffer[cg.soundBufferOut] = 0;
			cg.soundBufferOut = (cg.soundBufferOut + 1) % MAX_SOUNDBUFFER;
			cg.soundTime = cg.time + 750;
		}
	}
}

//=========================================================================

/*
=================
CG_CheckStatChanges

Check for changes in player stats and print them to console
=================
*/
// static void CG_CheckStatChanges(void)
// {
//  static int lastStats[16] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
//  static int lastPers[16] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
//  static qboolean initialized = qfalse;
//  int currentStats[16];
//  int currentPers[16];
//  int i;
//  qboolean hasChanges = qfalse;

//  if (!cg.snap)
//      return;

//  // Get current stats
//  currentStats[STAT_HEALTH] = cg.snap->ps.stats[STAT_HEALTH];
//  currentStats[STAT_HOLDABLE_ITEM] = cg.snap->ps.stats[STAT_HOLDABLE_ITEM];
//  currentStats[STAT_WEAPONS] = cg.snap->ps.stats[STAT_WEAPONS];
//  currentStats[STAT_ARMOR] = cg.snap->ps.stats[STAT_ARMOR];
//  currentStats[STAT_DEAD_YAW] = cg.snap->ps.stats[STAT_DEAD_YAW];
//  currentStats[STAT_CLIENTS_READY] = cg.snap->ps.stats[STAT_CLIENTS_READY];
//  currentStats[STAT_MAX_HEALTH] = cg.snap->ps.stats[STAT_MAX_HEALTH];
//  currentStats[STAT_OSP_PHYS] = cg.snap->ps.stats[STAT_OSP_PHYS];
//  currentStats[STAT_RAIL_DELAY] = cg.snap->ps.stats[STAT_RAIL_DELAY];
//  currentStats[STAT_ARMOR_TYPE] = cg.snap->ps.stats[STAT_ARMOR_TYPE];
//  currentStats[STAT_OSP_10] = cg.snap->ps.stats[STAT_OSP_10];
//  currentStats[STAT_WEAPON_DELAY] = cg.snap->ps.stats[STAT_WEAPON_DELAY];

//  // Get current persistent values
//  currentPers[PERS_SCORE] = cg.snap->ps.persistant[PERS_SCORE];
//  currentPers[PERS_HITS] = cg.snap->ps.persistant[PERS_HITS];
//  currentPers[PERS_RANK] = cg.snap->ps.persistant[PERS_RANK];
//  currentPers[PERS_TEAM] = cg.snap->ps.persistant[PERS_TEAM];
//  currentPers[PERS_SPAWN_COUNT] = cg.snap->ps.persistant[PERS_SPAWN_COUNT];
//  currentPers[PERS_PLAYEREVENTS] = cg.snap->ps.persistant[PERS_PLAYEREVENTS];
//  currentPers[PERS_ATTACKER] = cg.snap->ps.persistant[PERS_ATTACKER];
//  currentPers[PERS_ATTACKEE_ARMOR] = cg.snap->ps.persistant[PERS_ATTACKEE_ARMOR];
//  currentPers[PERS_KILLED] = cg.snap->ps.persistant[PERS_KILLED];
//  currentPers[PERS_IMPRESSIVE_COUNT] = cg.snap->ps.persistant[PERS_IMPRESSIVE_COUNT];
//  currentPers[PERS_EXCELLENT_COUNT] = cg.snap->ps.persistant[PERS_EXCELLENT_COUNT];
//  currentPers[PERS_DEFEND_COUNT] = cg.snap->ps.persistant[PERS_DEFEND_COUNT];
//  currentPers[PERS_ASSIST_COUNT] = cg.snap->ps.persistant[PERS_ASSIST_COUNT];
//  currentPers[PERS_GAUNTLET_FRAG_COUNT] = cg.snap->ps.persistant[PERS_GAUNTLET_FRAG_COUNT];
//  currentPers[PERS_CAPTURES] = cg.snap->ps.persistant[PERS_CAPTURES];

//  // Initialize on first call
//  if (!initialized)
//  {
//      for (i = 0; i < 16; i++)
//      {
//          lastStats[i] = currentStats[i];
//          lastPers[i] = currentPers[i];
//      }
//      initialized = qtrue;
//      return;
//  }

//  // Check for stat changes
//  for (i = 0; i < 12; i++) // Only check the first 12 stats (0-11)
//  {
//      if (lastStats[i] != currentStats[i])
//      {
//          if (!hasChanges)
//          {
//              CG_Printf("^5Stat Changes:\n");
//              hasChanges = qtrue;
//          }

//          // Print stat name and value
//          switch (i)
//          {
//              case STAT_HEALTH:
//                  CG_Printf("^7STAT_HEALTH: ^1%d ^7-> ^2%d\n", lastStats[i], currentStats[i]);
//                  break;
//              case STAT_HOLDABLE_ITEM:
//                  CG_Printf("^7STAT_HOLDABLE_ITEM: ^1%d ^7-> ^2%d\n", lastStats[i], currentStats[i]);
//                  break;
//              case STAT_WEAPONS:
//                  CG_Printf("^7STAT_WEAPONS: ^1%d ^7-> ^2%d ^3(16 bit fields)\n", lastStats[i], currentStats[i]);
//                  break;
//              case STAT_ARMOR:
//                  CG_Printf("^7STAT_ARMOR: ^1%d ^7-> ^2%d\n", lastStats[i], currentStats[i]);
//                  break;
//              case STAT_DEAD_YAW:
//                  CG_Printf("^7STAT_DEAD_YAW: ^1%d ^7-> ^2%d ^3(look this direction when dead)\n", lastStats[i], currentStats[i]);
//                  break;
//              case STAT_CLIENTS_READY:
//                  CG_Printf("^7STAT_CLIENTS_READY: ^1%d ^7-> ^2%d ^3(bit mask of clients wishing to exit intermission)\n", lastStats[i], currentStats[i]);
//                  break;
//              case STAT_MAX_HEALTH:
//                  CG_Printf("^7STAT_MAX_HEALTH: ^1%d ^7-> ^2%d ^3(health/armor limit, changeable by handicap)\n", lastStats[i], currentStats[i]);
//                  break;
//              case STAT_OSP_PHYS:
//                  CG_Printf("^7STAT_OSP_PHYS: ^1%d ^7-> ^2%d\n", lastStats[i], currentStats[i]);
//                  break;
//              case STAT_RAIL_DELAY:
//                  CG_Printf("^7STAT_RAIL_DELAY: ^1%d ^7-> ^2%d\n", lastStats[i], currentStats[i]);
//                  break;
//              case STAT_ARMOR_TYPE:
//                  CG_Printf("^7STAT_ARMOR_TYPE: ^1%d ^7-> ^2%d ^3(armor: red/green/yellow)\n", lastStats[i], currentStats[i]);
//                  break;
//              case STAT_OSP_10:
//                  CG_Printf("^7STAT_OSP_10: ^1%d ^7-> ^2%d\n", lastStats[i], currentStats[i]);
//                  break;
//              case STAT_WEAPON_DELAY:
//                  CG_Printf("^7STAT_WEAPON_DELAY: ^1%d ^7-> ^2%d\n", lastStats[i], currentStats[i]);
//                  break;
//          }
//      }
//  }

//  // Check for persistent value changes
//  for (i = 0; i < 15; i++) // PERS enum has 15 values (0-14)
//  {
//      if (lastPers[i] != currentPers[i])
//      {
//          if (!hasChanges)
//          {
//              CG_Printf("^5Stat Changes:\n");
//              hasChanges = qtrue;
//          }

//          // Print persistent value name and value
//          switch (i)
//          {
//              case PERS_SCORE:
//                  CG_Printf("^7PERS_SCORE: ^1%d ^7-> ^2%d ^3(!!! MUST NOT CHANGE, SERVER AND GAME BOTH REFERENCE !!!)\n", lastPers[i], currentPers[i]);
//                  break;
//              case PERS_HITS:
//                  CG_Printf("^7PERS_HITS: ^1%d ^7-> ^2%d ^3(total points damage inflicted so damage beeps can sound on change)\n", lastPers[i], currentPers[i]);
//                  break;
//              case PERS_RANK:
//                  CG_Printf("^7PERS_RANK: ^1%d ^7-> ^2%d ^3(player rank or team rank)\n", lastPers[i], currentPers[i]);
//                  break;
//              case PERS_TEAM:
//                  CG_Printf("^7PERS_TEAM: ^1%d ^7-> ^2%d ^3(player team)\n", lastPers[i], currentPers[i]);
//                  break;
//              case PERS_SPAWN_COUNT:
//                  CG_Printf("^7PERS_SPAWN_COUNT: ^1%d ^7-> ^2%d ^3(incremented every respawn)\n", lastPers[i], currentPers[i]);
//                  break;
//              case PERS_PLAYEREVENTS:
//                  CG_Printf("^7PERS_PLAYEREVENTS: ^1%d ^7-> ^2%d ^3(16 bits that can be flipped for events)\n", lastPers[i], currentPers[i]);
//                  break;
//              case PERS_ATTACKER:
//                  CG_Printf("^7PERS_ATTACKER: ^1%d ^7-> ^2%d ^3(clientnum of last damage inflicter)\n", lastPers[i], currentPers[i]);
//                  break;
//              case PERS_ATTACKEE_ARMOR:
//                  CG_Printf("^7PERS_ATTACKEE_ARMOR: ^1%d ^7-> ^2%d ^3(health/armor of last person we attacked)\n", lastPers[i], currentPers[i]);
//                  {
//                      int diff = currentPers[i] - lastPers[i];
//                      CG_Printf("^8    diff: ^5%d^7, hex: ^6%04X ^7-> ^6%04X\n",
//                                diff,
//                                (unsigned short)lastPers[i], (unsigned short)currentPers[i]);
//                      if (diff < 0) {
//                          int damage = (-diff) / 256;
//                          CG_Printf("^8    damage: ^6%d\n", damage);
//                      }
//                  }
//                  break;
//              case PERS_KILLED:
//                  CG_Printf("^7PERS_KILLED: ^1%d ^7-> ^2%d ^3(count of the number of times you died)\n", lastPers[i], currentPers[i]);
//                  break;
//              case PERS_IMPRESSIVE_COUNT:
//                  CG_Printf("^7PERS_IMPRESSIVE_COUNT: ^1%d ^7-> ^2%d ^3(two railgun hits in a row)\n", lastPers[i], currentPers[i]);
//                  break;
//              case PERS_EXCELLENT_COUNT:
//                  CG_Printf("^7PERS_EXCELLENT_COUNT: ^1%d ^7-> ^2%d ^3(two successive kills in a short amount of time)\n", lastPers[i], currentPers[i]);
//                  break;
//              case PERS_DEFEND_COUNT:
//                  CG_Printf("^7PERS_DEFEND_COUNT: ^1%d ^7-> ^2%d ^3(defend awards)\n", lastPers[i], currentPers[i]);
//                  break;
//              case PERS_ASSIST_COUNT:
//                  CG_Printf("^7PERS_ASSIST_COUNT: ^1%d ^7-> ^2%d ^3(assist awards)\n", lastPers[i], currentPers[i]);
//                  break;
//              case PERS_GAUNTLET_FRAG_COUNT:
//                  CG_Printf("^7PERS_GAUNTLET_FRAG_COUNT: ^1%d ^7-> ^2%d ^3(kills with the guantlet)\n", lastPers[i], currentPers[i]);
//                  break;
//              case PERS_CAPTURES:
//                  CG_Printf("^7PERS_CAPTURES: ^1%d ^7-> ^2%d ^3(captures)\n", lastPers[i], currentPers[i]);
//                  break;
//          }
//      }
//  }

//  // Update last values
//  for (i = 0; i < 16; i++)
//  {
//      lastStats[i] = currentStats[i];
//      lastPers[i] = currentPers[i];
//  }
// }

// /*
// =================
// CG_ClientInfoUpdateLocalHealth
// =================
// POV (self or follow): snap stats → cg.healthColorLocal. Teammates: tInfo → healthColorByClient.
// */
// static void CG_ClientInfoUpdateLocalHealth(void)
// {
//  CG_HealthColorFromStats(
//      cg.snap->ps.stats[STAT_HEALTH],
//      cg.snap->ps.stats[STAT_ARMOR],
//      cg.healthColorLocal
//  );
// }

/*
=================
CG_ClientInfoUpdateEnemyViewFrame
=================
isEnemyView / isEnemyPowerupVisual, realNumClients, team roster counts (valid slots only).
*/
static int CG_ClientInfoUpdateEnemyViewFrame(qboolean teamMode, qboolean gtAllEnemies,
        qboolean swapPwEnemy, qboolean isCA, qboolean isSpectator,
        qboolean spectFollowPOV, int myRealTeam, int myStateTeam,
        int followTeam, clientInfo_t* followCi)
{
	int i;
	int count;
	int enemyTeam;
	qboolean isEnemy;
	clientInfo_t* ci;
	team_t rosterTeam;
	static byte wasValid[MAX_CLIENTS];
	static int lastTeamMode = -1;

	cg.teamPlayerCountRed = 0;
	cg.teamPlayerCountBlue = 0;

	/* Empty slots are the rule: clear what they hold only once. */
	if (teamMode != lastTeamMode)
	{
		memset(wasValid, 1, sizeof(wasValid));
		lastTeamMode = teamMode;
	}

	cg.numValidClients = 0;
	count = 0;
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		ci = &cgs.clientinfo[i];

		if (!ci->infoValid)
		{
			if (!wasValid[i])
			{
				continue;
			}
			wasValid[i] = qfalse;
			cg.isEnemyView[i] = qfalse;
			cg.isEnemyPowerupVisual[i] = qfalse;
			if (teamMode)
			{
				VectorClear(cg.healthColorByClient[i]);
				cg.healthColorByClient[i][3] = 1;
				cg.allyHealthBand[i] = CG_HEALTH_BAND_FULL;
				cg.allyHealthBlinkMidLow[i] = qfalse;
			}
			continue;
		}
		wasValid[i] = qtrue;
		cg.validClients[cg.numValidClients++] = i;

		count++;

		if (teamMode)
		{
			rosterTeam = isCA ? ci->rt : ci->team;
			if (rosterTeam == TEAM_RED)
			{
				cg.teamPlayerCountRed++;
			}
			else if (rosterTeam == TEAM_BLUE)
			{
				cg.teamPlayerCountBlue++;
			}
		}

		if (i == cg.clientNum)
		{
			cg.isEnemyView[i] = qfalse;
			cg.isEnemyPowerupVisual[i] = qfalse;
			continue;
		}

		if (gtAllEnemies)
		{
			cg.isEnemyView[i] = qtrue;
			cg.isEnemyPowerupVisual[i] = qtrue;
			continue;
		}

		enemyTeam = isCA ? ci->rt : ci->team;
		isEnemy = qfalse;
		if (isSpectator && spectFollowPOV && ci != followCi)
		{
			isEnemy = (qboolean)(followTeam != enemyTeam);
		}
		else if (isSpectator && !spectFollowPOV &&
		         (myRealTeam == TEAM_RED || myRealTeam == TEAM_SPECTATOR))
		{
			isEnemy = (qboolean)(enemyTeam == TEAM_BLUE);
		}
		else if (isSpectator && !spectFollowPOV && myRealTeam == TEAM_BLUE)
		{
			isEnemy = (qboolean)(enemyTeam == TEAM_RED);
		}
		else if (!isSpectator &&
		         (myStateTeam == TEAM_RED || myStateTeam == TEAM_BLUE))
		{
			isEnemy = (qboolean)(myStateTeam != enemyTeam);
		}

		cg.isEnemyView[i] = isEnemy;
		cg.isEnemyPowerupVisual[i] = (qboolean)(isEnemy ^ swapPwEnemy);
	}

	return count;
}

/*
=================
CG_ClientInfoUpdateHealthBlinkPhases
=================
Timed low-color flash (base color from teaminfo; trigger in CG_ParseTeamInfo).
*/
static void CG_ClientInfoUpdateHealthBlinkPhases(void)
{
	int i;
	int levels;
	int elapsed;
	int phase;
	clientInfo_t* ci;

	levels = cg_healthColorLevels.integer;
	if (!levels || (levels & 4))
	{
		return;
	}

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		int until;

		until = cg.healthBlinkUntil[i];
		if (!until || cg.time >= until)
		{
			if (until && cg.time >= until)
			{
				ci = &cgs.clientinfo[i];
				if (ci->infoValid && i != cg.clientNum && ci->health > 0)
				{
					CG_HealthColorFromAllyBand(cg.allyHealthBand[i], cg.healthColorByClient[i]);
				}
				cg.healthBlinkUntil[i] = 0;
				cg.allyHealthBlinkMidLow[i] = qfalse;
			}
			continue;
		}

		ci = &cgs.clientinfo[i];
		if (!ci->infoValid || i == cg.clientNum || ci->health <= 0)
		{
			continue;
		}

		elapsed = cg.time - (until - CG_HEALTH_BLINK_MSEC);
		if (elapsed < 0)
		{
			elapsed = 0;
		}
		phase = elapsed / CG_HEALTH_BLINK_PHASE_MSEC;
		if (phase >= 3)
		{
			CG_HealthColorFromAllyBand(cg.allyHealthBand[i], cg.healthColorByClient[i]);
			continue;
		}
		if (cg.allyHealthBlinkMidLow[i])
		{
			if (phase & 1)
			{
				VectorCopy(cg.beHealthLowColor, cg.healthColorByClient[i]);
			}
			else
			{
				VectorCopy(cg.beHealthColor, cg.healthColorByClient[i]);
			}
			cg.healthColorByClient[i][3] = 1.0f;
		}
		else if (phase & 1)
		{
			CG_HealthColorFromAllyBand(cg.allyHealthBand[i], cg.healthColorByClient[i]);
		}
		else
		{
			VectorCopy(cg.beHealthLowColor, cg.healthColorByClient[i]);
			cg.healthColorByClient[i][3] = 1.0f;
		}
	}
}

/*
=================
CG_ClientInfoUpdateFrame
=================
Per-frame: local health color, isEnemyView, blink phases, realNumClients, UpdateMyTeam.
Teammate health colors: CG_ParseTeamInfo. Must run before CG_AddPacketEntities.
*/
static void CG_ClientInfoUpdateFrame(void)
{
	int myRealTeam;
	int myStateTeam;
	int followNum;
	int followTeam;
	qboolean teamMode;
	qboolean swapPwEnemy;
	qboolean isCA;
	qboolean gtAllEnemies;
	qboolean isSpectator;
	qboolean spectFollowPOV;
	clientInfo_t* followCi;
	const clientInfo_t* localCi;

	if (!cg.snap)
		return;

	if (cg.allyBattlesuitHideUntil > 0 && cg.time >= cg.allyBattlesuitHideUntil)
	{
		cg.allyBattlesuitHideUntil = 0;
	}
	cg.hideAllyBattlesuitUi = (qboolean)(cg.allyBattlesuitWarmupHide ||
	                                     (cg.allyBattlesuitHideUntil > cg.time));

	// Get main stats
	CG_HealthColorFromStats(
	    cg.snap->ps.stats[STAT_HEALTH],
	    cg.snap->ps.stats[STAT_ARMOR],
	    cg.healthColorLocal,
	    NULL
	);

	teamMode = (cgs.gametype >= GT_TEAM);
	swapPwEnemy = (teamMode && cg_swapSkins.integer);
	gtAllEnemies = (qboolean)(cgs.gametype <= GT_SINGLE_PLAYER);

	/* T/E colors = team of the player we're viewing (snap) */
	if (teamMode)
		CG_UpdateMyTeam();

	isCA = CG_OSPIsGameTypeCA(cgs.gametype);
	localCi = &cgs.clientinfo[cg.clientNum];
	myRealTeam = isCA ? localCi->rt : localCi->team;
	myStateTeam = cg.snap->ps.persistant[PERS_TEAM];
	/* Follow copies viewed PS (incl. PERS_TEAM). Dead team players keep real team in
	 * clientinfo — models/colors already use that; keep isEnemyView in sync. */
	if ((cg.snap->ps.pm_flags & PMF_FOLLOW) &&
	        (myRealTeam == TEAM_RED || myRealTeam == TEAM_BLUE))
		myStateTeam = myRealTeam;
	isSpectator = (qboolean)(myRealTeam == TEAM_SPECTATOR || myStateTeam == TEAM_SPECTATOR);
	spectFollowPOV = qfalse;
	followCi = NULL;
	followTeam = 0;
	if (isSpectator)
	{
		followNum = cg.snap->ps.clientNum;
		if ((cg.snap->ps.pm_flags & PMF_FOLLOW) && followNum >= 0 &&
		        followNum < MAX_CLIENTS && cg_spectPOV.integer)
		{
			spectFollowPOV = qtrue;
			followCi = &cgs.clientinfo[followNum];
			followTeam = isCA ? followCi->rt : followCi->team;
		}
	}

	/* All of it comes from the snapshot and from what the server commands with it say.
	   The cvars among it are picked up soon enough by the time they come up. */
	{
		static int lastSnapTime = -1;

		if (cg.snap->serverTime != lastSnapTime || !(cg.clientFrame & 15))
		{
			lastSnapTime = cg.snap->serverTime;
			cg.realNumClients = CG_ClientInfoUpdateEnemyViewFrame(teamMode, gtAllEnemies,
			                    swapPwEnemy, isCA, isSpectator, spectFollowPOV,
			                    myRealTeam, myStateTeam, followTeam, followCi);
		}
	}

	if (teamMode)
		CG_ClientInfoUpdateHealthBlinkPhases();
}

static void CG_UpdateViewPlanes(void)
{
	const viewFovTrig_t* trig = CG_ViewFovTrig();
	const float* forward = cg.refdef.viewaxis[0];
	const float* right = cg.refdef.viewaxis[1];
	const float* up = cg.refdef.viewaxis[2];
	int i;

	for (i = 0; i < 3; i++)
	{
		cg.viewPlanes[0][i] = forward[i] * trig->sinX + right[i] * trig->cosX;
		cg.viewPlanes[1][i] = forward[i] * trig->sinX - right[i] * trig->cosX;
		cg.viewPlanes[2][i] = forward[i] * trig->sinY + up[i] * trig->cosY;
		cg.viewPlanes[3][i] = forward[i] * trig->sinY - up[i] * trig->cosY;
	}
	for (i = 0; i < 4; i++)
	{
		cg.viewPlanes[i][3] = DotProduct(cg.viewPlanes[i], cg.refdef.vieworg);
	}
}

/*
=================
CG_SteadyServerTime

cg_smoothTime. The engine's frames are even, but on each snapshot it corrects game time by +1 or -2 ms, so at 250 fps
a step of 4 ms is now and then 5 or 2. Here those corrections are left out: time goes in steps of the
usual frame length and comes back to the engine's time only when it is out of a small band.
A step the corrections can't explain is a real change of the frame's length and is taken as it is.
Time never goes back. Demos have no corrections and don't come here.
=================
*/
#define STEADY_TIME_AVERAGE     0.005f  /* share of a new step in the average */
#define STEADY_TIME_AVERAGE_NEW 0.02f   /* same, for a step of another length */
#define STEADY_TIME_WHOLE       0.15f   /* the average this close to a whole number is that number */
#define STEADY_TIME_AHEAD       2       /* ms ahead of the engine's time */
#define STEADY_TIME_BEHIND      5       /* ms behind it */
#define STEADY_TIME_JUMP        30      /* ms */

static qboolean steadyTimeValid;
static int      steadyTimeRaw;
static int      steadyTimeWhole;
static float    steadyTimeFrac;
static float    steadyTimeStep;

static int CG_SteadyServerTime(int raw)
{
	const int step = raw - steadyTimeRaw;
	float usual;
	int rounded;
	int off;
	int next;

	if (!steadyTimeValid || step < 0)
	{
		steadyTimeValid = qtrue;
		steadyTimeRaw = raw;
		steadyTimeWhole = raw;
		steadyTimeFrac = 0;
		steadyTimeStep = 4;
		return raw;
	}
	steadyTimeRaw = raw;

	if (step == 0)
	{
		return steadyTimeWhole;
	}

	usual = steadyTimeStep;
	rounded = (int)(usual + 0.5f);
	if (usual - rounded < STEADY_TIME_WHOLE && rounded - usual < STEADY_TIME_WHOLE)
	{
		usual = rounded;
	}

	if (step - rounded > 1 || step - rounded < -2)
	{
		steadyTimeStep += ((step > steadyTimeStep * 2 ? steadyTimeStep * 2 : step) - steadyTimeStep) * STEADY_TIME_AVERAGE_NEW;
		next = steadyTimeWhole + step;
	}
	else
	{
		steadyTimeStep += (step - steadyTimeStep) * STEADY_TIME_AVERAGE;
		steadyTimeFrac += usual;
		next = (int)steadyTimeFrac;
		steadyTimeFrac -= next;
		next += steadyTimeWhole;
	}

	off = raw - next;
	if (off > STEADY_TIME_JUMP)
	{
		next = raw;
		steadyTimeFrac = 0;
	}
	else if (off > STEADY_TIME_BEHIND)
	{
		next++;
	}
	else if (off < -STEADY_TIME_JUMP)
	{
		next = steadyTimeWhole;
	}
	else if (off < -STEADY_TIME_AHEAD && next > steadyTimeWhole)
	{
		next--;
	}

	steadyTimeWhole = next;
	return next;
}

/*
=================
CG_AutoTeamMenuFrame

Once per server visit, team modes only: if we are still a spectator a moment
(0.3 s) after entering the game, open the team selection menu. ui_teamMenuDone
is set on the first check in a team mode (whatever the team) and cleared by the
main menu (UIMENU_MAIN in ui_atoms.c), so
later maps and vid_restart do not repeat it.
=================
*/
static void CG_AutoTeamMenuFrame(void)
{
	static int firstTime;
	static qboolean done;
	char last[16];

	if (done)
	{
		return;
	}
	if (cg.demoPlayback || cg.intermissionStarted)
	{
		done = qtrue;
		return;
	}
	if (!firstTime)
	{
		firstTime = cg.time ? cg.time : 1;
		return;
	}
	if (cg.time - firstTime < 300)
	{
		return;
	}
	if (trap_Key_GetCatcher() & (KEYCATCH_UI | KEYCATCH_CONSOLE))
	{
		return; /* wait until the user closes the console or a menu */
	}
	done = qtrue;

	trap_Cvar_VariableStringBuffer("ui_autoTeamMenu", last, sizeof(last));
	if (!atoi(last))
	{
		return;
	}

	/* a non-team map does not use up the visit: a later team map still gets the menu */
	if (cgs.gametype < GT_TEAM)
	{
		return;
	}

	/* once per server visit: the ui clears it in the main menu */
	trap_Cvar_VariableStringBuffer("ui_teamMenuDone", last, sizeof(last));
	if (atoi(last))
	{
		return;
	}
	trap_Cvar_Set("ui_teamMenuDone", "1");

	if (cgs.clientinfo[cg.clientNum].team != TEAM_SPECTATOR)
	{
		return;
	}
	trap_SendConsoleCommand("ui_teammenu\n");
}

/*
=================
CG_AutoJumpInWater

qtrue when we are the local alive player swimming (waterlevel >= 2, same
sampling as PM_SetWaterLevel). +autojump then holds plain +moveup.
=================
*/
static qboolean CG_AutoJumpInWater(void)
{
	const playerState_t* ps = &cg.predictedPlayerState;
	vec3_t point;

	if (ps->clientNum != cg.clientNum || ps->pm_type != PM_NORMAL || ps->stats[STAT_HEALTH] <= 0)
		return qfalse;

	point[0] = ps->origin[0];
	point[1] = ps->origin[1];
	point[2] = ps->origin[2] + MINS_Z + 1;
	if (!(CG_PointContents(point, -1) & MASK_WATER))
		return qfalse;

	point[2] = ps->origin[2] + MINS_Z + (ps->viewheight - MINS_Z) / 2;
	return (CG_PointContents(point, -1) & MASK_WATER) ? qtrue : qfalse;
}

/*
=================
CG_DrawActiveFrame

Generates and draws a game scene and status information at the given time.
=================
*/
void CG_DrawActiveFrame(int serverTime, stereoFrame_t stereoView, qboolean demoPlayback)
{
	int     inwater;

	if (cgs.gamename_unfreeze && !demoPlayback)
	{
		CG_UnfreezeServerRefuse();
	}

	if (cg_smoothTime.integer && !demoPlayback)
	{
		serverTime = CG_SteadyServerTime(serverTime);
	}
	else
	{
		steadyTimeValid = qfalse;
	}

	cg.time = serverTime;
	cg.demoPlayback = demoPlayback;
	/* a demo seeked back runs on its own clock while the engine stands still */
	if (CG_DemoRewind_Active())
	{
		serverTime = CG_DemoRewind_Frame(serverTime);
		cg.time = serverTime;
	}

	CG_UpdateCvars(0);

	// if we are only updating the screen as a loading
	// pacifier, don't even try to read snapshots
	if (cg.infoScreenText[0] != 0)
	{
		CG_DrawInformation();
		return;
	}

	if (cg_killcamState != CG_KILLCAM_OFF)
	{
		CG_KillcamFrame(serverTime);
	}
	/* the replay is drawn with the teams of its start, the live server commands already ran */
	CG_KillcamTeamsEnter();
	if (cg_autoFollowActive)
	{
		CG_AutoFollowFrame();
	}

	// any looped sounds will be respecified as entities
	// are added to the render list
	trap_S_ClearLoopingSounds(qfalse);

	// clear all the render lists
	trap_R_ClearScene();

	// set up cg.snap and possibly cg.nextSnap
	CG_ProcessSnapshots();

	{
		const int chatSavedTime = CG_KillcamLiveTimeEnter();
		CG_BEChat_Frame(stereoView);
		cg.time = chatSavedTime;
	}

	// if we haven't received any snapshots yet, all
	// we can draw is the information screen
	if (!cg.snap || (cg.snap->snapFlags & SNAPFLAG_NOT_ACTIVE))
	{
		CG_KillcamTeamsLeave();
		CG_DrawInformation();
		return;
	}

	if (!cg_beAuthFrameDone)
	{
		CG_BE_AuthFrame();
	}

	CG_AutoTeamMenuFrame();

	cg.numItemEntityIndices = 0;

	// let the client system know what our weapon and zoom settings are
	trap_SetUserCmdValue(cg.weaponSelect, cg.zoomSensitivity);

	// this counter will be bumped for every valid scene we generate
	cg.clientFrame++;

	// update cg.predictedPlayerState
	CG_PredictPlayerState();

	/* cg_exec_<weapon>: after prediction, from the live state */
	CG_ExecWeaponFrame();

	// check for stat changes and print to console
	// CG_CheckStatChanges();

	/* demo panel: input, time, background scan */
	CG_DemoPlayer_Frame();

	// decide on third person view
	cg.renderingThirdPerson = (cg_thirdPerson.integer && (cg.demoPlayback || cgs.localServer)) || (cg.snap->ps.stats[STAT_HEALTH] <= 0) || cg_killcamState == CG_KILLCAM_REPLAY;
	CG_DemoPlayer_ViewSetup();

	// build cg.refdef
	inwater = CG_CalcViewValues();
	CG_DemoPlayer_ApplyView();
	if (cg_killcamState == CG_KILLCAM_REPLAY)
	{
		CG_KillcamApplyView();
		CG_KillcamHoldView();
	}
	CG_UpdateViewPlanes();

	// first person blend blobs, done after AnglesToAxis
	/* A first person killcam shows the killer's damage the same way */
	if ((!cg.renderingThirdPerson || CG_KILLCAM_EYES_ACTIVE()) && cg_damageDraw.integer)
	{
		CG_DamageBlendBlob();
	}

	/* Enemy/health client caches before entity add (hot paths read isEnemyView[]) */
	CG_ClientInfoUpdateFrame();

	// build the render lists
	if (!cg.hyperspace)
	{
		CG_SnowFrameStart();          /* the projectiles are kept for the snow of this frame */
		CG_AddPacketEntities();         /* after calcViewValues, so predicted player state is correct */
		CG_AddPredictedMissiles();
		CG_AddMarks();
		CG_AddLGTrails();
		CG_AddParticles();
		CG_AddLocalEntities();
	}
	/* Single place per frame: pack team task marks (after AddPacketEntities so frozen cache is filled in CG_Player) */
	if (cgs.gametype >= GT_TEAM ||
	        cg_teamTask.integer ||
	        CG_BE_FEATURE_ENABLED(CG_BE_TEAMTASKS) ||
	        cg.teamMarkers.supportedServer)
	{
		/* marks live in live time, also during a killcam replay */
		const int ttSavedTime = CG_KillcamLiveTimeEnter();
		CG_TeamTaskUpdateFrame();
		cg.time = ttSavedTime;
	}

	CG_ScanForCrosshairEntity();
	if ((cg_friendsWallhack.integer & CG_FRIENDS_WALLHACK_GLOBAL_POS) && CG_BE_FEATURE_ENABLED(CG_BE_TEAM_FOE_WH) &&
	        cgs.gametype >= GT_TEAM && cg.snap)
	{
		CG_UpdateTeamGlobalPosFrame();
	}
	else
	{
		CG_ClearTeamGlobalPosFrame();
	}

	if (cgs.gametype == GT_CTF && cg_worldFlags.integer)
	{
		CG_WorldFlags_Update();
	}

	if (cg_killcamState == CG_KILLCAM_REPLAY || CG_KILLCAM_EYES_ACTIVE())
	{
		CG_KillcamAddViewWeapon();
	}
	else
	{
		CG_AddViewWeapon(&cg.predictedPlayerState);
	}

	// add buffered sounds
	CG_PlayBufferedSounds();

	// // finish up the rest of the refdef
	// if (cg.testModelEntity.hModel)
	// {
	//  CG_AddTestModel();
	// }
	cg.refdef.time = cg.time;
	memcpy(cg.refdef.areamask, cg.snap->areamask, sizeof(cg.refdef.areamask));

	// warning sounds when powerup is wearing off
	CG_PowerupTimerSounds();

	// update audio positions
	/* through a player's eyes (killcam, demo panel) he is the listener: his sounds are ours, the rest from
	   where it is */
	trap_S_Respatialize(CG_LISTENER(), cg.refdef.vieworg, cg.refdef.viewaxis, inwater);

	// make sure the lagometerSample and frame timing isn't done twice when in stereo
	if (stereoView != STEREO_RIGHT)
	{
		int         offset;
		cg.frametime = cg.time - cg.oldTime;
		if (cg.frametime < 0)
		{
			cg.frametime = 0;
		}
		cg.oldTime = cg.time;
		offset = cg.time - cg.latestSnapshotTime;
		lagometer.frameSamples[ lagometer.frameCount & (LAG_SAMPLES - 1) ] = offset;
		lagometer.frameCount++;

	}

	// if (cg_timescale.value != cg_timescaleFadeEnd.value)
	// {
	//  if (cg_timescale.value < cg_timescaleFadeEnd.value)
	//  {
	//      cg_timescale.value += cg_timescaleFadeSpeed.value * ((float)cg.frametime) / 1000;
	//      if (cg_timescale.value > cg_timescaleFadeEnd.value)
	//          cg_timescale.value = cg_timescaleFadeEnd.value;
	//  }
	//  else
	//  {
	//      cg_timescale.value -= cg_timescaleFadeSpeed.value * ((float)cg.frametime) / 1000;
	//      if (cg_timescale.value < cg_timescaleFadeEnd.value)
	//          cg_timescale.value = cg_timescaleFadeEnd.value;
	//  }
	//  if (cg_timescaleFadeSpeed.value)
	//  {
	//      trap_Cvar_Set("timescale", va("%f", cg_timescale.value));
	//  }
	// }

	// actually issue the rendering calls
	CG_DrawActive(stereoView);
	CG_DrawInformationFade();
	CG_KillcamTeamsLeave();

	if (cg_stats.integer)
	{
		CG_Printf("cg.clientFrame:%i\n", cg.clientFrame);
	}

	if (cgs.osp.isOSPv1 && cgs.osp.nextCvarsUpdateTime && cgs.osp.nextCvarsUpdateTime < cg.time)
	{
		CG_OSPUpdateUserInfo(qfalse);
	}

	/* +autojump held (BE feature autojump enabled): pmove blocks a jump only while
	 * PMF_JUMP_HELD is set, and clears it on a cmd with upmove < 10. So release
	 * moveup while the predicted flag is set and hold it otherwise, also through
	 * the air: the landing frame always has upmove > 0 and jumps at once.
	 * Commands go out only when the state changes.
	 * Swimming: hold plain +moveup. No prediction: the flag comes one ping late,
	 * so fall back to alternating every frame. */
	if (cg.turboupHeld && CG_BE_FEATURE_ENABLED(CG_BE_AUTOJUMP))
	{
		int want;

		if (CG_AutoJumpInWater())
			want = 1;
		else if (cg_nopredict.integer || cg_synchronousClients.integer)
			want = (cg.clientFrame & 1) ? 1 : -1;
		else
			want = (cg.predictedPlayerState.pm_flags & PMF_JUMP_HELD) ? -1 : 1;

		if (want != cg.turboupSent)
		{
			trap_SendConsoleCommand(want > 0 ? "+moveup\n" : "-moveup\n");
			cg.turboupSent = want;
		}
	}
}
