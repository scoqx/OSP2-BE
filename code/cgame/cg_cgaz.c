/*
===========================================================================
CGaz: strafe acceleration zones around the view direction.

Zone math ported from cgame-proxymod (cg_cgaz.c):
  Jelvan1, nightmare, hk - mdd cgame Proxymod (GPL-3.0-or-later)

Proxymod rebuilds DeFRaG's movement inside the HUD. Here the inputs come
from our own prediction instead (bg_cgazprobe.h): the wishspeed, the
acceleration and the velocity the movement code used for the latest
command, so the zones follow every physics OSP2-BE predicts (OSP, CPM,
OSDF, Quake Live) with the real frametime.

Own player only: following someone, spectating and demos have no
commands to read.
===========================================================================
*/
#include "cg_local.h"

#define CGAZ_STALE_MS 100

/* Own server, or a server that has cheats on. The client cvar can stay at 1 after a demo. */
static qboolean CG_CgazAllowed(void)
{
	if (cgs.localServer)
	{
		return qtrue;
	}
	return Info_ValueForKey(CG_ConfigString(CS_SYSTEMINFO), "sv_cheats")[0] == '1';
}

typedef struct
{
	float g_squared;  /* 0 when not on slick */
	float v_squared;
	float vf_squared;
	float a_squared;
	float v;
	float vf;
	float a;
	float wishspeed;
} cgazState_t;

/* last acceleration seen with keys held, for frames without movement keys */
typedef struct
{
	int   valid;
	float accel;
	float accelBack;
} cgazAccel_t;

static cgazAccel_t s_lastAir, s_lastGround;

static vec4_t s_colNoAccel, s_colPartial, s_colFull, s_colTurn;
static int    s_colorMods = -1;

/*
=================
CG_CgazCapture

Called by prediction right after the Pmove of the latest command.
=================
*/
void CG_CgazCapture(int waterlevel)
{
	const bgCgazProbe_t* p = &bg_cgazProbe;
	const playerState_t* ps = &cg.predictedPlayerState;
	bgCgazProbe_t* out = &cg.cgazProbe;
	cgazAccel_t* last;
	int walking;

	if (!cg_cgaz.integer || !CG_CgazAllowed())
	{
		return;
	}

	cg.cgazWaterLevel = waterlevel;

	if (p->valid && p->wishspeed > 0.0f && p->frametime > 0.0f)
	{
		*out = *p;
		last = p->walking ? &s_lastGround : &s_lastAir;
		last->valid = 1;
		last->accel = p->accel;
		last->accelBack = p->accelBack;
		cg.cgazProbeTime = cg.time;
		return;
	}

	/* no movement keys: show the zones for holding forward, like proxymod */
	walking = p->valid ? p->walking : ps->groundEntityNum != ENTITYNUM_NONE;
	last = walking ? &s_lastGround : &s_lastAir;
	if (!last->valid)
	{
		return;
	}

	out->valid = 1;
	out->walking = walking;
	out->accel = last->accel;
	out->accelBack = last->accel;
	out->wishspeed = ps->speed;
	out->slickGravity = p->valid ? p->slickGravity : 0.0f;
	if (p->valid && p->frametime > 0.0f)
	{
		out->frametime = p->frametime;
	}
	if (out->frametime <= 0.0f)
	{
		out->frametime = 0.008f;
	}
	{
		float yaw = DEG2RAD(ps->viewangles[YAW]);
		out->wishdir[0] = cos(yaw);
		out->wishdir[1] = sin(yaw);
		out->wishdir[2] = 0.0f;
	}
	if (p->valid)
	{
		VectorCopy(p->velFric, out->velFric);
		VectorCopy(p->velPre, out->velPre);
	}
	else
	{
		VectorCopy(ps->velocity, out->velFric);
		VectorCopy(ps->velocity, out->velPre);
	}
	cg.cgazProbeTime = cg.time;
}

/* acos that never sees an argument out of [-1, 1] */
static float CG_CgazAcos(float x)
{
	if (x >= 1.0f)
	{
		return 0.0f;
	}
	if (x <= -1.0f)
	{
		return M_PI;
	}
	return acos(x);
}

static float CG_CgazNormPI(float a)
{
	while (a > M_PI)
	{
		a -= 2.0f * M_PI;
	}
	while (a <= -M_PI)
	{
		a += 2.0f * M_PI;
	}
	return a;
}

static float CG_CgazDMin(const cgazState_t* s)
{
	float num_squared = s->wishspeed * s->wishspeed - s->v_squared + s->vf_squared + s->g_squared;
	float num;

	if (num_squared < 0.0f)
	{
		num_squared = 0.0f;
	}
	num = sqrt(num_squared);
	return num >= s->vf ? 0.0f : CG_CgazAcos(num / s->vf);
}

static float CG_CgazDOpt(const cgazState_t* s)
{
	float num = s->wishspeed - s->a;
	return num >= s->vf ? 0.0f : CG_CgazAcos(num / s->vf);
}

static float CG_CgazDMaxCos(const cgazState_t* s, float d_opt)
{
	float vg = s->v_squared - s->g_squared;
	float num = (vg > 0.0f ? sqrt(vg) : 0.0f) - s->vf;
	float d_max_cos = num >= s->a ? 0.0f : CG_CgazAcos(num / s->a);

	return d_max_cos < d_opt ? d_opt : d_max_cos;
}

/* angle past which acceleration a no longer speeds up (turn zone end) */
static float CG_CgazDMaxFor(float v_squared, float vf_squared, float vf, float g_squared, float a)
{
	float num = v_squared - vf_squared - a * a - g_squared;
	float den = 2.0f * a * vf;

	if (den <= 0.0f || num >= den)
	{
		return 0.0f;
	}
	if (-num >= den)
	{
		return M_PI;
	}
	return CG_CgazAcos(num / den);
}

/*
=================
Screen projection, real pixels (rectilinear, like the 3D view)
=================
*/
typedef struct
{
	float width;
	float halfFov;
	float tanHalfFov;
} cgazView_t;

static float CG_CgazProjX(const cgazView_t* view, float angle)
{
	if (angle >= view->halfFov)
	{
		return 0.0f;
	}
	if (angle <= -view->halfFov)
	{
		return view->width;
	}
	return view->width * 0.5f * (1.0f - tan(angle) / view->tanHalfFov);
}

/* fill the yaw range [start, end] (relative to the screen centre direction) */
static void CG_CgazFillYaw(const cgazView_t* view, float start, float end, float yaw, float y, float h, const float* color)
{
	qboolean split;
	float x1, x2;

	if (end - start > 2.0f * M_PI || start - end > 2.0f * M_PI)
	{
		x1 = 0.0f;
		x2 = view->width;
		split = qfalse;
	}
	else
	{
		split = end > start;
		start = CG_CgazNormPI(start - yaw);
		end = CG_CgazNormPI(end - yaw);
		if (end > start)
		{
			float tmp = start;
			split = !split;
			start = end;
			end = tmp;
		}
		x1 = CG_CgazProjX(view, start);
		x2 = CG_CgazProjX(view, end);
	}

	trap_R_SetColor(color);
	if (!split)
	{
		if (x2 > x1)
		{
			trap_R_DrawStretchPic(x1, y, x2 - x1, h, 0, 0, 0, 0, cgs.media.whiteShader);
		}
	}
	else
	{
		if (x1 > 0.0f)
		{
			trap_R_DrawStretchPic(0, y, x1, h, 0, 0, 0, 0, cgs.media.whiteShader);
		}
		if (view->width > x2)
		{
			trap_R_DrawStretchPic(x2, y, view->width - x2, h, 0, 0, 0, 0, cgs.media.whiteShader);
		}
	}
}

static void CG_CgazParseColor(vmCvar_t* cv, const char* def, vec4_t out)
{
	if (!CG_ParseColorStr(cv->string, out))
	{
		CG_ParseColorStr(def, out);
	}
	out[3] = cg_cgazAlpha.value;
}

static void CG_CgazUpdateColors(void)
{
	int mods = cg_cgazColorNoAccel.modificationCount + cg_cgazColorPartialAccel.modificationCount
	           + cg_cgazColorFullAccel.modificationCount + cg_cgazColorTurnZone.modificationCount
	           + cg_cgazAlpha.modificationCount;

	if (mods == s_colorMods)
	{
		return;
	}
	s_colorMods = mods;
	CG_CgazParseColor(&cg_cgazColorNoAccel, "404040", s_colNoAccel);
	CG_CgazParseColor(&cg_cgazColorPartialAccel, "00ff00", s_colPartial);
	CG_CgazParseColor(&cg_cgazColorFullAccel, "004040", s_colFull);
	CG_CgazParseColor(&cg_cgazColorTurnZone, "ffff00", s_colTurn);
}

/*
=================
CG_StrafeHudProbe

The probe of the latest command when a strafe HUD may be drawn, else NULL.
=================
*/
static const bgCgazProbe_t* CG_StrafeHudProbe(void)
{
	const bgCgazProbe_t* p = &cg.cgazProbe;
	const playerState_t* ps;

	if (!cg_cgaz.integer || !CG_CgazAllowed() || !cg.snap || cg.demoPlayback || cg.showScores)
	{
		return NULL;
	}
	ps = &cg.predictedPlayerState;
	if ((cg.snap->ps.pm_flags & PMF_FOLLOW) || cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR
	        || ps->pm_type != PM_NORMAL || ps->powerups[PW_FLIGHT] || cg.cgazWaterLevel > 1)
	{
		return NULL;
	}
	if (!p->valid || cg.time - cg.cgazProbeTime > CGAZ_STALE_MS || cg.time < cg.cgazProbeTime)
	{
		return NULL;
	}
	return p;
}

/* screen width and horizontal fov; qfalse when the fov cannot be drawn */
static qboolean CG_StrafeHudView(cgazView_t* view)
{
	view->width = cgs.glconfig.vidWidth;
	view->halfFov = DEG2RAD(cg.refdef.fov_x) * 0.5f;
	if (view->halfFov <= 0.0f || view->halfFov >= M_PI / 2.0f)
	{
		return qfalse;
	}
	view->tanHalfFov = tan(view->halfFov);
	return qtrue;
}

/*
=================
CG_DrawCgaz
=================
*/
void CG_DrawCgaz(void)
{
	const bgCgazProbe_t* p;
	cgazState_t s;
	cgazView_t view;
	float d_min, d_opt, d_max_cos, d_max, yaw, y, h, minSpeed;

	p = CG_StrafeHudProbe();
	if (!p)
	{
		return;
	}

	s.vf_squared = p->velFric[0] * p->velFric[0] + p->velFric[1] * p->velFric[1];
	minSpeed = cg_cgazMinSpeed.value;
	if (s.vf_squared < minSpeed * minSpeed || s.vf_squared < 1.0f)
	{
		return;
	}

	s.g_squared = p->slickGravity * p->slickGravity;
	s.v_squared = p->velPre[0] * p->velPre[0] + p->velPre[1] * p->velPre[1];
	s.wishspeed = p->wishspeed;
	s.a = p->accel * s.wishspeed * p->frametime;
	s.a_squared = s.a * s.a;
	if (s.v_squared - s.vf_squared >= 2.0f * s.a * s.wishspeed - s.a_squared)
	{
		s.v_squared = s.vf_squared;
	}
	s.v = sqrt(s.v_squared);
	s.vf = sqrt(s.vf_squared);
	if (s.a <= 0.0f)
	{
		return;
	}

	d_min = CG_CgazDMin(&s);
	d_opt = CG_CgazDOpt(&s);
	if (d_opt < d_min)
	{
		d_opt = d_min;
	}
	d_max_cos = CG_CgazDMaxCos(&s, d_opt);
	d_max = CG_CgazDMaxFor(s.v_squared, s.vf_squared, s.vf, s.g_squared, s.a);
	if (d_max < d_max_cos)
	{
		d_max = d_max_cos;
	}

	/* CPM air stop: past 90 degrees the other acceleration applies */
	if (p->accelBack != p->accel && d_max > M_PI / 2.0f)
	{
		float ab = p->accelBack * s.wishspeed * p->frametime;
		float v_squared = s.v_squared;

		if (ab > 0.0f)
		{
			if (v_squared - s.vf_squared >= 2.0f * ab * s.wishspeed - ab * ab)
			{
				v_squared = s.vf_squared;
			}
			d_max = CG_CgazDMaxFor(v_squared, s.vf_squared, s.vf, s.g_squared, ab);
			if (d_max < d_max_cos)
			{
				d_max = d_max_cos;
			}
		}
	}

	if (!CG_StrafeHudView(&view))
	{
		return;
	}

	CG_CgazUpdateColors();

	yaw = atan2(p->wishdir[1], p->wishdir[0]) - atan2(p->velFric[1], p->velFric[0]);
	y = cg_cgazY.value * cgs.glconfig.vidHeight / 480.0f;
	h = cg_cgazHeight.value * cgs.glconfig.vidHeight / 480.0f;

	CG_CgazFillYaw(&view, -d_min, +d_min, yaw, y, h, s_colNoAccel);

	CG_CgazFillYaw(&view, +d_min, +d_opt, yaw, y, h, s_colPartial);
	CG_CgazFillYaw(&view, -d_opt, -d_min, yaw, y, h, s_colPartial);

	CG_CgazFillYaw(&view, +d_opt, +d_max_cos, yaw, y, h, s_colFull);
	CG_CgazFillYaw(&view, -d_max_cos, -d_opt, yaw, y, h, s_colFull);

	CG_CgazFillYaw(&view, +d_max_cos, +d_max, yaw, y, h, s_colTurn);
	CG_CgazFillYaw(&view, -d_max, -d_max_cos, yaw, y, h, s_colTurn);

	trap_R_SetColor(NULL);
}

