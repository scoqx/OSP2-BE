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
// cg_marks.c -- wall marks

#include "cg_local.h"

/*
===================================================================

MARK POLYS

===================================================================
*/


markPoly_t  cg_activeMarkPolys;         // double linked list
markPoly_t*  cg_freeMarkPolys;          // single linked list
markPoly_t  cg_markPolys[MAX_MARK_POLYS];
static      int markTotal;

/*
===================================================================

POLY BATCH

Polys made each frame (the LG trail) are written straight here, and go to the renderer
in one trap_R_AddPolysToScene per run of the same shader and vertex count. Whoever
adds polys here flushes before the end of its pass, so nothing lands in another scene.
Polys that already lie elsewhere (marks, particles) are not copied in: on 2026-11-08
the copy cost more QVM instructions than the engine calls it saved.

===================================================================
*/
#define POLY_BATCH_VERTS    256

static polyVert_t   cg_polyBatchVerts[POLY_BATCH_VERTS];
static qhandle_t    cg_polyBatchShader;
static int          cg_polyBatchPolyVerts;
static int          cg_polyBatchPolys;

void CG_PolyBatchFlush(void)
{
	if (cg_polyBatchPolys)
	{
		if (cg_polyBatchPolys == 1)
		{
			trap_R_AddPolyToScene(cg_polyBatchShader, cg_polyBatchPolyVerts, cg_polyBatchVerts);
		}
		else
		{
			trap_R_AddPolysToScene(cg_polyBatchShader, cg_polyBatchPolyVerts, cg_polyBatchVerts, cg_polyBatchPolys);
		}
		cg_polyBatchPolys = 0;
	}
}

/* Where to write the verts of one more poly, already counted */
polyVert_t* CG_PolyBatchAlloc(qhandle_t shader, int numVerts)
{
	polyVert_t* v;

	if (cg_polyBatchPolys &&
	        (shader != cg_polyBatchShader || numVerts != cg_polyBatchPolyVerts ||
	         (cg_polyBatchPolys + 1) * numVerts > POLY_BATCH_VERTS))
	{
		CG_PolyBatchFlush();
	}
	cg_polyBatchShader = shader;
	cg_polyBatchPolyVerts = numVerts;
	v = &cg_polyBatchVerts[cg_polyBatchPolys * numVerts];
	cg_polyBatchPolys++;
	return v;
}

/*
Player blob shadows only need new geometry when they move onto something else.
trap_CM_MarkFragments costs about 34 us, so between refreshes the last result is
moved along with the player. Slots are direct-mapped by entity number; a collision
only costs a refresh.
*/
#define SHADOW_CACHE_SLOTS      128
#define SHADOW_CACHE_POLYS      12
#define SHADOW_CACHE_VERTS      48
#define SHADOW_CACHE_MS         16
#define SHADOW_CACHE_MAX_MS     64      // when a frame's refreshes are used up, a shadow may wait this long
#define SHADOW_REFRESH_PER_FRAME 2      // keeps many refreshes from landing in a single frame
#define SHADOW_CACHE_MAX_MOVE   16.0f

typedef struct
{
	int         entityNum;      // +1, so that a cleared slot is empty
	int         time;
	qhandle_t   shader;
	vec3_t      origin;
	vec3_t      normal;
	vec3_t      moved;          // how far the verts are from where they were made
	byte        color[3];       // what the verts hold
	int         numVerts;
	int         numPolys;
	int         polyVerts[SHADOW_CACHE_POLYS];
	polyVert_t  verts[SHADOW_CACHE_VERTS];
} shadowCache_t;

static shadowCache_t cg_shadowCache[SHADOW_CACHE_SLOTS];

/*
===================
CG_InitMarkPolys

This is called at startup and for tournement restarts
===================
*/
void    CG_InitMarkPolys(void)
{
	int     i;

	memset(cg_shadowCache, 0, sizeof(cg_shadowCache));
	memset(cg_markPolys, 0, sizeof(cg_markPolys));
	CG_LGTrailReset();

	cg_activeMarkPolys.nextMark = &cg_activeMarkPolys;
	cg_activeMarkPolys.prevMark = &cg_activeMarkPolys;
	cg_freeMarkPolys = cg_markPolys;
	for (i = 0 ; i < MAX_MARK_POLYS - 1 ; i++)
	{
		cg_markPolys[i].nextMark = &cg_markPolys[i + 1];
	}
}


/*
==================
CG_FreeMarkPoly
==================
*/
void CG_FreeMarkPoly(markPoly_t* le)
{
	if (le == NULL)
	{
		CG_Error("CG_FreeMarkPoly: null ponter dereference");
		return;
	}

	if (!le->prevMark)
	{
		CG_Error("CG_FreeMarPoly: no previous mark");
		return;
	}

	// remove from the doubly linked active list
	le->prevMark->nextMark = le->nextMark;
	le->nextMark->prevMark = le->prevMark;

	// the free list is only singly linked
	le->nextMark = cg_freeMarkPolys;
	cg_freeMarkPolys = le;
}

/*
===================
CG_AllocMark

Will allways succeed, even if it requires freeing an old active mark
===================
*/
markPoly_t*  CG_AllocMark(void)
{
	markPoly_t*  le;
	int time;

	if (!cg_freeMarkPolys)
	{
		// no free entities, so free the one at the end of the chain
		// remove the oldest active entity
		if (cg_activeMarkPolys.prevMark)
		{
			time = cg_activeMarkPolys.prevMark->time;
			while (cg_activeMarkPolys.prevMark && time == cg_activeMarkPolys.prevMark->time)
			{
				CG_FreeMarkPoly(cg_activeMarkPolys.prevMark);
			}
		}
	}

	le = cg_freeMarkPolys;
	cg_freeMarkPolys = cg_freeMarkPolys->nextMark;

	memset(le, 0, sizeof(*le));

	// link into the active list
	le->nextMark = cg_activeMarkPolys.nextMark;
	le->prevMark = &cg_activeMarkPolys;
	cg_activeMarkPolys.nextMark->prevMark = le;
	cg_activeMarkPolys.nextMark = le;
	return le;
}



/*
=================
CG_ImpactMark

origin should be a point within a unit of the plane
dir should be the plane normal

temporary marks will not be stored or randomly oriented, but immediately
passed to the renderer.
=================
*/
#define MAX_MARK_FRAGMENTS  1280
#define MAX_MARK_POINTS     384

void CG_ImpactMark(qhandle_t markShader, const vec3_t origin, const vec3_t dir,
                   float orientation, float red, float green, float blue, float alpha,
                   qboolean alphaFade, float radius, qboolean temporary, qboolean force)
{
	vec3_t          axis[3];
	float           texCoordScale;
	vec3_t          originalPoints[4];
	byte            colors[4];
	int             i, j;
	int             numFragments;
	markFragment_t  markFragments[MAX_MARK_FRAGMENTS], * mf;
	vec3_t          markPoints[MAX_MARK_POINTS];
	vec3_t          projection;

	if (!cg_addMarks.integer && !force)
	{
		return;
	}

	/* The live game has already left these marks on the walls */
	if (cg_killcamState == CG_KILLCAM_REPLAY && !temporary)
	{
		return;
	}

	if (radius <= 0)
	{
		CG_Error("CG_ImpactMark called with <= 0 radius");
	}

	//if ( markTotal >= MAX_MARK_POLYS ) {
	//  return;
	//}

	// create the texture axis
	VectorNormalize2(dir, axis[0]);
	PerpendicularVector(axis[1], axis[0]);
	RotatePointAroundVector(axis[2], axis[0], axis[1], orientation);
	CrossProduct(axis[0], axis[2], axis[1]);

	texCoordScale = 0.5 * 1.0 / radius;

	// create the full polygon
	for (i = 0 ; i < 3 ; i++)
	{
		originalPoints[0][i] = origin[i] - radius * axis[1][i] - radius * axis[2][i];
		originalPoints[1][i] = origin[i] + radius * axis[1][i] - radius * axis[2][i];
		originalPoints[2][i] = origin[i] + radius * axis[1][i] + radius * axis[2][i];
		originalPoints[3][i] = origin[i] - radius * axis[1][i] + radius * axis[2][i];
	}

	// get the fragments
	VectorScale(dir, -20, projection);
	numFragments = trap_CM_MarkFragments(4, (void*)originalPoints,
	                                     projection, MAX_MARK_POINTS, markPoints[0],
	                                     MAX_MARK_FRAGMENTS, markFragments);

	colors[0] = red * 255;
	colors[1] = green * 255;
	colors[2] = blue * 255;
	colors[3] = alpha * 255;

	for (i = 0, mf = markFragments ; i < numFragments ; i++, mf++)
	{
		polyVert_t*  v;
		polyVert_t  verts[MAX_VERTS_ON_POLY];
		markPoly_t*  mark;

		// we have an upper limit on the complexity of polygons
		// that we store persistantly
		if (mf->numPoints > MAX_VERTS_ON_POLY)
		{
			mf->numPoints = MAX_VERTS_ON_POLY;
		}
		for (j = 0, v = verts ; j < mf->numPoints ; j++, v++)
		{
			vec3_t      delta;

			VectorCopy(markPoints[mf->firstPoint + j], v->xyz);

			VectorSubtract(v->xyz, origin, delta);
			v->st[0] = 0.5 + DotProduct(delta, axis[1]) * texCoordScale;
			v->st[1] = 0.5 + DotProduct(delta, axis[2]) * texCoordScale;
			memcpy(v->modulate, colors, sizeof(v->modulate));
		}

		// if it is a temporary (shadow) mark, add it immediately and forget about it
		if (temporary)
		{
			trap_R_AddPolyToScene(markShader, mf->numPoints, verts);
			continue;
		}

		// otherwise save it persistantly
		mark = CG_AllocMark();
		mark->time = cg.time;
		mark->alphaFade = alphaFade;
		mark->markShader = markShader;
		mark->poly.numVerts = mf->numPoints;
		mark->color[0] = red;
		mark->color[1] = green;
		mark->color[2] = blue;
		mark->color[3] = alpha;
		VectorCopy(origin, mark->cullOrigin);
		/* the corners of the square, and fragments lie up to 20 units off the plane */
		mark->cullRadius = radius * 1.5f + 32.0f;
		memcpy(mark->verts, verts, mf->numPoints * sizeof(verts[0]));
		markTotal++;
	}
}

/*
=================
CG_ShadowRefresh

Fills the cache slot with new shadow geometry. Returns qfalse when it does not fit,
and then the slot stays empty and the shadow was already submitted with color.
=================
*/
static qboolean CG_ShadowRefresh(shadowCache_t* c, qhandle_t shader, const vec3_t origin, const vec3_t dir,
                                 float orientation, const byte* color)
{
	vec3_t          axis[3];
	vec3_t          originalPoints[4];
	vec3_t          markPoints[MAX_MARK_POINTS];
	vec3_t          projection;
	markFragment_t  markFragments[MAX_MARK_FRAGMENTS], * mf;
	float           texCoordScale;
	const float     radius = 24.0f;
	int             numFragments, numVerts, i, j;
	qboolean        fits;

	VectorNormalize2(dir, axis[0]);
	PerpendicularVector(axis[1], axis[0]);
	RotatePointAroundVector(axis[2], axis[0], axis[1], orientation);
	CrossProduct(axis[0], axis[2], axis[1]);

	texCoordScale = 0.5f / radius;

	for (i = 0 ; i < 3 ; i++)
	{
		originalPoints[0][i] = origin[i] - radius * axis[1][i] - radius * axis[2][i];
		originalPoints[1][i] = origin[i] + radius * axis[1][i] - radius * axis[2][i];
		originalPoints[2][i] = origin[i] + radius * axis[1][i] + radius * axis[2][i];
		originalPoints[3][i] = origin[i] - radius * axis[1][i] + radius * axis[2][i];
	}

	VectorScale(dir, -20, projection);
	numFragments = trap_CM_MarkFragments(4, (void*)originalPoints,
	                                     projection, MAX_MARK_POINTS, markPoints[0],
	                                     MAX_MARK_FRAGMENTS, markFragments);

	numVerts = 0;
	for (i = 0, mf = markFragments ; i < numFragments ; i++, mf++)
	{
		numVerts += mf->numPoints > MAX_VERTS_ON_POLY ? MAX_VERTS_ON_POLY : mf->numPoints;
	}
	fits = numFragments <= SHADOW_CACHE_POLYS && numVerts <= SHADOW_CACHE_VERTS;

	numVerts = 0;
	for (i = 0, mf = markFragments ; i < numFragments ; i++, mf++)
	{
		polyVert_t  temp[MAX_VERTS_ON_POLY];
		polyVert_t* v = fits ? &c->verts[numVerts] : temp;
		const int   n = mf->numPoints > MAX_VERTS_ON_POLY ? MAX_VERTS_ON_POLY : mf->numPoints;

		for (j = 0 ; j < n ; j++)
		{
			vec3_t delta;

			VectorCopy(markPoints[mf->firstPoint + j], v[j].xyz);
			VectorSubtract(v[j].xyz, origin, delta);
			v[j].st[0] = 0.5f + DotProduct(delta, axis[1]) * texCoordScale;
			v[j].st[1] = 0.5f + DotProduct(delta, axis[2]) * texCoordScale;
			v[j].modulate[0] = color[0];
			v[j].modulate[1] = color[1];
			v[j].modulate[2] = color[2];
			v[j].modulate[3] = 255;
		}

		if (fits)
		{
			c->polyVerts[i] = n;
			numVerts += n;
		}
		else
		{
			trap_R_AddPolyToScene(shader, n, temp);
		}
	}

	if (fits)
	{
		c->numPolys = numFragments;
		c->numVerts = numVerts;
	}
	return fits;
}

/*
=================
CG_ShadowMark

Same picture as CG_ImpactMark with a radius of 24 and temporary set, without
asking the engine to clip against the world on every frame.
=================
*/
void CG_ShadowMark(int entityNum, qhandle_t shader, const vec3_t origin, const vec3_t dir,
                   float orientation, float red, float green, float blue)
{
	shadowCache_t*  c;
	polyVert_t*     src;
	vec3_t          move;
	byte            color[3];
	int             age, i;
	qboolean        reuse;
	static int      refreshFrame = -1;
	static int      refreshCount;

	/* Behind the camera it cannot be seen, with room for the shadow's own radius. */
	VectorSubtract(origin, cg.refdef.vieworg, move);
	if (CG_ViewCullAllowed() && DotProduct(move, cg.refdef.viewaxis[0]) < -48.0f)
	{
		return;
	}

	color[0] = red * 255;
	color[1] = green * 255;
	color[2] = blue * 255;

	c = &cg_shadowCache[entityNum % SHADOW_CACHE_SLOTS];
	age = cg.time - c->time;
	VectorSubtract(origin, c->origin, move);

	if (refreshFrame != cg.clientFrame)
	{
		refreshFrame = cg.clientFrame;
		refreshCount = 0;
	}

	/* Still valid geometry that is merely old waits when this frame already did its share.
	   Anything that moved onto a different surface refreshes right away. */
	reuse = c->entityNum == entityNum + 1 && c->shader == shader &&
	        age >= 0 && age < SHADOW_CACHE_MAX_MS &&
	        (age < SHADOW_CACHE_MS || refreshCount >= SHADOW_REFRESH_PER_FRAME) &&
	        DotProduct(dir, c->normal) > 0.999f &&
	        fabs(DotProduct(move, dir)) < 1.0f &&
	        DotProduct(move, move) < SHADOW_CACHE_MAX_MOVE * SHADOW_CACHE_MAX_MOVE;

	if (!reuse)
	{
		const qboolean isNew = c->entityNum != entityNum + 1;

		refreshCount++;

		if (!CG_ShadowRefresh(c, shader, origin, dir, orientation, color))
		{
			c->entityNum = 0;
			return;
		}
		c->entityNum = entityNum + 1;
		c->shader = shader;
		/* Start players at different ages so they do not all refresh in the same frame. */
		c->time = isNew ? cg.time - (entityNum & 3) * 4 : cg.time;
		VectorCopy(origin, c->origin);
		VectorCopy(dir, c->normal);
		VectorClear(move);
		VectorClear(c->moved);
		c->color[0] = color[0];
		c->color[1] = color[1];
		c->color[2] = color[2];
	}

	/* The verts stay where they were last drawn: a player standing still needs nothing here. */
	if (move[0] != c->moved[0] || move[1] != c->moved[1] || move[2] != c->moved[2])
	{
		vec3_t step;

		VectorSubtract(move, c->moved, step);
		VectorCopy(move, c->moved);
		for (i = 0 ; i < c->numVerts ; i++)
		{
			VectorAdd(c->verts[i].xyz, step, c->verts[i].xyz);
		}
	}
	if (color[0] != c->color[0] || color[1] != c->color[1] || color[2] != c->color[2])
	{
		c->color[0] = color[0];
		c->color[1] = color[1];
		c->color[2] = color[2];
		for (i = 0 ; i < c->numVerts ; i++)
		{
			c->verts[i].modulate[0] = color[0];
			c->verts[i].modulate[1] = color[1];
			c->verts[i].modulate[2] = color[2];
		}
	}

	src = c->verts;
	for (i = 0 ; i < c->numPolys ;)
	{
		const int n = c->polyVerts[i];
		int       run = 1;

		while (i + run < c->numPolys && c->polyVerts[i + run] == n)
		{
			run++;
		}
		if (run == 1)
		{
			trap_R_AddPolyToScene(shader, n, src);
		}
		else
		{
			trap_R_AddPolysToScene(shader, n, src, run);
		}
		src += n * run;
		i += run;
	}
}


/*
===============
CG_AddMarks
===============
*/
#define MARK_TOTAL_TIME     10000
#define MARK_FADE_TIME      1000

/* Further than this behind a view plane, a mark cannot come into view in the time below even in a fast turn,
   unless it is very far away, where it is small anyway. */
#define MARK_CULL_FAR_MARGIN    256.0f
#define MARK_CULL_FAR_MS        16
/* The same, a quarter of the distance for a quarter of the time. Closer than this, it is tested every frame. */
#define MARK_CULL_NEAR_MARGIN   64.0f
#define MARK_CULL_NEAR_MS       4
/* A visible mark that has just left the view only costs the renderer one more poly for a moment */
#define MARK_CULL_VISIBLE_MS    32
/* Added to the times above. Marks made together must not come up for the test together, or every fourth
   frame does all the work. */
#define MARK_CULL_SPREAD(mp)    ((int)((mp) - cg_markPolys) & 15)
#define MARK_CULL_HOLD_MAX      (MARK_CULL_VISIBLE_MS + 15)

void CG_AddMarks(void)
{
	int         j;
	markPoly_t*  mp, * next;
	int         t;
	int         fade;
	qboolean    cull;

	if (!cg_addMarks.integer)
	{
		return;
	}

	/* A portal shows the marks from another place, so then all of them go to the renderer. */
	cull = CG_ViewCullAllowed();

	/* New marks go to the head of the list, so the ones to remove are all at the tail */
	while (cg_activeMarkPolys.prevMark != &cg_activeMarkPolys &&
	        cg.time > cg_activeMarkPolys.prevMark->time + MARK_TOTAL_TIME)
	{
		CG_FreeMarkPoly(cg_activeMarkPolys.prevMark);
	}

	mp = cg_activeMarkPolys.nextMark;
	for (; mp != &cg_activeMarkPolys ; mp = next)
	{
		// grab next now, so if the local entity is freed we
		// still have it
		next = mp->nextMark;

		/* Fading is worked out from the time, so a skipped mark looks right when it comes back. */
		if (cull)
		{
			/* Time can go back in a killcam: then the difference is out of range and the mark is tested */
			t = mp->cullUntil - cg.time;
			if (t > 0 && t <= MARK_CULL_HOLD_MAX)
			{
				if (mp->cullHidden)
				{
					continue;
				}
			}
			else if (CG_SPHERE_OUT_OF_VIEW(mp->cullOrigin, mp->cullRadius))
			{
				mp->cullHidden = qtrue;
				if (CG_SPHERE_OUT_OF_VIEW(mp->cullOrigin, mp->cullRadius + MARK_CULL_FAR_MARGIN))
				{
					mp->cullUntil = cg.time + MARK_CULL_FAR_MS + MARK_CULL_SPREAD(mp);
				}
				else if (CG_SPHERE_OUT_OF_VIEW(mp->cullOrigin, mp->cullRadius + MARK_CULL_NEAR_MARGIN))
				{
					mp->cullUntil = cg.time + MARK_CULL_NEAR_MS + (MARK_CULL_SPREAD(mp) & 3);
				}
				else
				{
					mp->cullUntil = cg.time;
				}
				continue;
			}
			else
			{
				mp->cullHidden = qfalse;
				mp->cullUntil = cg.time + MARK_CULL_VISIBLE_MS + MARK_CULL_SPREAD(mp);
			}
		}

		// fade out the energy bursts
		if (mp->markShader == cgs.media.energyMarkShader)
		{

			fade = 450 - 450 * ((cg.time - mp->time) / 3000.0);
			if (fade < 255)
			{
				if (fade < 0)
				{
					fade = 0;
				}
				if (mp->verts[0].modulate[0] != 0)
				{
					for (j = 0 ; j < mp->poly.numVerts ; j++)
					{
						mp->verts[j].modulate[0] = mp->color[0] * fade;
						mp->verts[j].modulate[1] = mp->color[1] * fade;
						mp->verts[j].modulate[2] = mp->color[2] * fade;
					}
				}
			}
		}

		// fade all marks out with time
		t = mp->time + MARK_TOTAL_TIME - cg.time;
		/* The fade changes by one in 4 ms: no eye tells a step of four, and no need to rewrite every vertex for less */
		if (t < MARK_FADE_TIME && t >> 4 != mp->fadeStep)
		{
			mp->fadeStep = t >> 4;
			fade = 255 * t / MARK_FADE_TIME;
			if (mp->alphaFade)
			{
				for (j = 0 ; j < mp->poly.numVerts ; j++)
				{
					mp->verts[j].modulate[3] = fade;
				}
			}
			else
			{
				for (j = 0 ; j < mp->poly.numVerts ; j++)
				{
					mp->verts[j].modulate[0] = mp->color[0] * fade;
					mp->verts[j].modulate[1] = mp->color[1] * fade;
					mp->verts[j].modulate[2] = mp->color[2] * fade;
				}
			}
		}


		trap_R_AddPolyToScene(mp->markShader, mp->poly.numVerts, mp->verts);
	}
}

// cg_particles.c

#define BLOODRED    2
#define EMISIVEFADE 3
#define GREY75      4

typedef struct particle_s
{
	struct particle_s*   next;

	float       time;
	float       endtime;

	vec3_t      org;
	vec3_t      vel;
	vec3_t      accel;
	int         color;
	float       colorvel;
	float       alpha;
	float       alphavel;
	int         type;
	qhandle_t   pshader;

	float       height;
	float       width;

	float       endheight;
	float       endwidth;

	float       start;
	float       end;

	float       startfade;
	qboolean    rotate;
	int         snum;

	qboolean    link;

	// Ridah
	int         shaderAnim;
	int         roll;

	int         accumroll;

} cparticle_t;

typedef enum
{
	P_NONE,
	P_WEATHER,
	P_FLAT,
	P_SMOKE,
	P_ROTATE,
	P_WEATHER_TURBULENT,
	P_ANIM, // Ridah
	P_BAT,
	P_BLEED,
	P_FLAT_SCALEUP,
	P_FLAT_SCALEUP_FADE,
	P_WEATHER_FLURRY,
	P_SMOKE_IMPACT,
	P_BUBBLE,
	P_BUBBLE_TURBULENT,
	P_SPRITE
} particle_type_t;

#define MAX_SHADER_ANIMS        32
#define MAX_SHADER_ANIM_FRAMES  64

static char* shaderAnimNames[MAX_SHADER_ANIMS] =
{
	"explode1",
	NULL
};
static qhandle_t shaderAnims[MAX_SHADER_ANIMS][MAX_SHADER_ANIM_FRAMES];
static int  shaderAnimCounts[MAX_SHADER_ANIMS] = { 23, };

static float    shaderAnimSTRatio[MAX_SHADER_ANIMS] = { 1.0f };
static int  numShaderAnims;
// done.

#define     PARTICLE_GRAVITY    40
#define     MAX_PARTICLES   1024

cparticle_t* active_particles, * free_particles;
cparticle_t particles[MAX_PARTICLES];
int     cl_numparticles = MAX_PARTICLES;

qboolean        initparticles = qfalse;
vec3_t          pvforward, pvright, pvup;
vec3_t          rforward, rright, rup;

float           oldtime;

static void CG_SnowInvalidate(void);

/*
===============
CL_ClearParticles
===============
*/
void CG_ClearParticles(void)
{
	int     i;

	memset(particles, 0, sizeof(particles));

	free_particles = &particles[0];
	active_particles = NULL;

	for (i = 0 ; i < cl_numparticles ; i++)
	{
		particles[i].next = &particles[i + 1];
		particles[i].type = 0;
	}
	particles[cl_numparticles - 1].next = NULL;

	oldtime = cg.time;

	CG_SnowInvalidate();

	// Ridah, init the shaderAnims
	for (i = 0; shaderAnimNames[i]; i++)
	{
		int j;

		for (j = 0; j < shaderAnimCounts[i]; j++)
		{
			shaderAnims[i][j] = trap_R_RegisterShader(va("%s%i", shaderAnimNames[i], j + 1));
		}
	}
	numShaderAnims = i;
	// done.

	initparticles = qtrue;
}


/*
=====================
CG_AddParticleToScene
=====================
*/
void CG_AddParticleToScene(cparticle_t* p, vec3_t org, float alpha)
{

	vec3_t      point;
	polyVert_t  verts[4];
	float       width;
	float       height;
	float       time, time2;
	float       ratio;
	float       invratio;
	vec3_t      color;
	vec3_t      rright2, rup2;

	if (p->type == P_WEATHER || p->type == P_WEATHER_TURBULENT || p->type == P_WEATHER_FLURRY
	        || p->type == P_BUBBLE || p->type == P_BUBBLE_TURBULENT)
	{
		// create a front facing polygon

		if (p->type != P_WEATHER_FLURRY)
		{
			if (p->type == P_BUBBLE || p->type == P_BUBBLE_TURBULENT)
			{
				if (org[2] > p->end)
				{
					p->time = cg.time;
					VectorCopy(org, p->org);  // Ridah, fixes rare snow flakes that flicker on the ground

					p->org[2] = (p->start + crandom() * 4);


					if (p->type == P_BUBBLE_TURBULENT)
					{
						p->vel[0] = crandom() * 4;
						p->vel[1] = crandom() * 4;
					}

				}
			}
			else
			{
				if (org[2] < p->end)
				{
					p->time = cg.time;
					VectorCopy(org, p->org);  // Ridah, fixes rare snow flakes that flicker on the ground

					while (p->org[2] < p->end)
					{
						p->org[2] += (p->start - p->end);
					}


					if (p->type == P_WEATHER_TURBULENT)
					{
						p->vel[0] = crandom() * 16;
						p->vel[1] = crandom() * 16;
					}

				}
			}


			// Rafael snow pvs check
			if (!p->link)
				return;

			p->alpha = 1;
		}

		// Ridah, had to do this or MAX_POLYS is being exceeded in village1.bsp
		if (Distance(cg.snap->ps.origin, org) > 1024)
		{
			return;
		}
		// done.

		if (p->type == P_BUBBLE || p->type == P_BUBBLE_TURBULENT)
		{
			VectorMA(org, -p->height, pvup, point);
			VectorMA(point, -p->width, pvright, point);
			VectorCopy(point, verts[0].xyz);
			verts[0].st[0] = 0;
			verts[0].st[1] = 0;
			verts[0].modulate[0] = 255;
			verts[0].modulate[1] = 255;
			verts[0].modulate[2] = 255;
			verts[0].modulate[3] = 255 * p->alpha;

			VectorMA(org, -p->height, pvup, point);
			VectorMA(point, p->width, pvright, point);
			VectorCopy(point, verts[1].xyz);
			verts[1].st[0] = 0;
			verts[1].st[1] = 1;
			verts[1].modulate[0] = 255;
			verts[1].modulate[1] = 255;
			verts[1].modulate[2] = 255;
			verts[1].modulate[3] = 255 * p->alpha;

			VectorMA(org, p->height, pvup, point);
			VectorMA(point, p->width, pvright, point);
			VectorCopy(point, verts[2].xyz);
			verts[2].st[0] = 1;
			verts[2].st[1] = 1;
			verts[2].modulate[0] = 255;
			verts[2].modulate[1] = 255;
			verts[2].modulate[2] = 255;
			verts[2].modulate[3] = 255 * p->alpha;

			VectorMA(org, p->height, pvup, point);
			VectorMA(point, -p->width, pvright, point);
			VectorCopy(point, verts[3].xyz);
			verts[3].st[0] = 1;
			verts[3].st[1] = 0;
			verts[3].modulate[0] = 255;
			verts[3].modulate[1] = 255;
			verts[3].modulate[2] = 255;
			verts[3].modulate[3] = 255 * p->alpha;
		}
		else
		{
			VectorMA(org, -p->height, pvup, point);
			VectorMA(point, -p->width, pvright, point);
			VectorCopy(point, verts[0].xyz);
			verts[0].st[0] = 0;
			verts[0].st[1] = 0;
			verts[0].modulate[0] = 255;
			verts[0].modulate[1] = 255;
			verts[0].modulate[2] = 255;
			verts[0].modulate[3] = 255 * p->alpha;

			VectorMA(org, -p->height, pvup, point);
			VectorMA(point, p->width, pvright, point);
			VectorCopy(point, verts[1].xyz);
			verts[1].st[0] = 0;
			verts[1].st[1] = 1;
			verts[1].modulate[0] = 255;
			verts[1].modulate[1] = 255;
			verts[1].modulate[2] = 255;
			verts[1].modulate[3] = 255 * p->alpha;

			VectorMA(org, p->height, pvup, point);
			VectorMA(point, p->width, pvright, point);
			VectorCopy(point, verts[2].xyz);
			verts[2].st[0] = 1;
			verts[2].st[1] = 1;
			verts[2].modulate[0] = 255;
			verts[2].modulate[1] = 255;
			verts[2].modulate[2] = 255;
			verts[2].modulate[3] = 255 * p->alpha;

			VectorMA(org, p->height, pvup, point);
			VectorMA(point, -p->width, pvright, point);
			VectorCopy(point, verts[3].xyz);
			verts[3].st[0] = 1;
			verts[3].st[1] = 0;
			verts[3].modulate[0] = 255;
			verts[3].modulate[1] = 255;
			verts[3].modulate[2] = 255;
			verts[3].modulate[3] = 255 * p->alpha;
		}

	}
	else if (p->type == P_SPRITE)
	{
		vec3_t  rr, ru;
		vec3_t  rotate_ang;

		VectorSet(color, 1.0, 1.0, 0.5);
		time = cg.time - p->time;
		time2 = p->endtime - p->time;
		ratio = time / time2;

		width = p->width + (ratio * (p->endwidth - p->width));
		height = p->height + (ratio * (p->endheight - p->height));

		if (p->roll)
		{
			vectoangles(cg.refdef.viewaxis[0], rotate_ang);
			rotate_ang[ROLL] += p->roll;
			AngleVectors(rotate_ang, NULL, rr, ru);
		}

		if (p->roll)
		{
			VectorMA(org, -height, ru, point);
			VectorMA(point, -width, rr, point);
		}
		else
		{
			VectorMA(org, -height, pvup, point);
			VectorMA(point, -width, pvright, point);
		}
		VectorCopy(point, verts[0].xyz);
		verts[0].st[0] = 0;
		verts[0].st[1] = 0;
		verts[0].modulate[0] = 255;
		verts[0].modulate[1] = 255;
		verts[0].modulate[2] = 255;
		verts[0].modulate[3] = 255;

		if (p->roll)
		{
			VectorMA(point, 2 * height, ru, point);
		}
		else
		{
			VectorMA(point, 2 * height, pvup, point);
		}
		VectorCopy(point, verts[1].xyz);
		verts[1].st[0] = 0;
		verts[1].st[1] = 1;
		verts[1].modulate[0] = 255;
		verts[1].modulate[1] = 255;
		verts[1].modulate[2] = 255;
		verts[1].modulate[3] = 255;

		if (p->roll)
		{
			VectorMA(point, 2 * width, rr, point);
		}
		else
		{
			VectorMA(point, 2 * width, pvright, point);
		}
		VectorCopy(point, verts[2].xyz);
		verts[2].st[0] = 1;
		verts[2].st[1] = 1;
		verts[2].modulate[0] = 255;
		verts[2].modulate[1] = 255;
		verts[2].modulate[2] = 255;
		verts[2].modulate[3] = 255;

		if (p->roll)
		{
			VectorMA(point, -2 * height, ru, point);
		}
		else
		{
			VectorMA(point, -2 * height, pvup, point);
		}
		VectorCopy(point, verts[3].xyz);
		verts[3].st[0] = 1;
		verts[3].st[1] = 0;
		verts[3].modulate[0] = 255;
		verts[3].modulate[1] = 255;
		verts[3].modulate[2] = 255;
		verts[3].modulate[3] = 255;
	}
	else if (p->type == P_SMOKE || p->type == P_SMOKE_IMPACT)
	{
		// create a front rotating facing polygon

		if (p->type == P_SMOKE_IMPACT && Distance(cg.snap->ps.origin, org) > 1024)
		{
			return;
		}

		if (p->color == BLOODRED)
		{
			if (cg_blackBlood.integer && !cg_oldBlood.integer)
				VectorSet(color, 0.0f, 0.0f, 0.0f);
			else
				VectorSet(color, 0.22f, 0.0f, 0.0f);
		}
		else if (p->color == GREY75)
		{
			float   len;
			float   greyit;
			float   val;
			len = Distance(cg.snap->ps.origin, org);
			if (!len)
				len = 1;

			val = 4096 / len;
			greyit = 0.25 * val;
			if (greyit > 0.5)
				greyit = 0.5;

			VectorSet(color, greyit, greyit, greyit);
		}
		else
			VectorSet(color, 1.0, 1.0, 1.0);

		time = cg.time - p->time;
		time2 = p->endtime - p->time;
		ratio = time / time2;

		if (cg.time > p->startfade)
		{
			invratio = 1 - ((cg.time - p->startfade) / (p->endtime - p->startfade));

			if (p->color == EMISIVEFADE)
			{
				float fval;
				fval = (invratio * invratio);
				if (fval < 0)
					fval = 0;
				VectorSet(color, fval, fval, fval);
			}
			invratio *= p->alpha;
		}
		else
			invratio = 1 * p->alpha;

		if (cgs.glconfig.hardwareType == GLHW_RAGEPRO)
			invratio = 1;

		if (invratio > 1)
			invratio = 1;

		width = p->width + (ratio * (p->endwidth - p->width));
		height = p->height + (ratio * (p->endheight - p->height));

		if (p->type != P_SMOKE_IMPACT)
		{
			vec3_t temp;

			vectoangles(rforward, temp);
			p->accumroll += p->roll;
			temp[ROLL] += p->accumroll * 0.1;
			AngleVectors(temp, NULL, rright2, rup2);
		}
		else
		{
			VectorCopy(rright, rright2);
			VectorCopy(rup, rup2);
		}

		if (p->rotate)
		{
			VectorMA(org, -height, rup2, point);
			VectorMA(point, -width, rright2, point);
		}
		else
		{
			VectorMA(org, -p->height, pvup, point);
			VectorMA(point, -p->width, pvright, point);
		}
		VectorCopy(point, verts[0].xyz);
		verts[0].st[0] = 0;
		verts[0].st[1] = 0;
		verts[0].modulate[0] = 255 * color[0];
		verts[0].modulate[1] = 255 * color[1];
		verts[0].modulate[2] = 255 * color[2];
		verts[0].modulate[3] = 255 * invratio;

		if (p->rotate)
		{
			VectorMA(org, -height, rup2, point);
			VectorMA(point, width, rright2, point);
		}
		else
		{
			VectorMA(org, -p->height, pvup, point);
			VectorMA(point, p->width, pvright, point);
		}
		VectorCopy(point, verts[1].xyz);
		verts[1].st[0] = 0;
		verts[1].st[1] = 1;
		verts[1].modulate[0] = 255 * color[0];
		verts[1].modulate[1] = 255 * color[1];
		verts[1].modulate[2] = 255 * color[2];
		verts[1].modulate[3] = 255 * invratio;

		if (p->rotate)
		{
			VectorMA(org, height, rup2, point);
			VectorMA(point, width, rright2, point);
		}
		else
		{
			VectorMA(org, p->height, pvup, point);
			VectorMA(point, p->width, pvright, point);
		}
		VectorCopy(point, verts[2].xyz);
		verts[2].st[0] = 1;
		verts[2].st[1] = 1;
		verts[2].modulate[0] = 255 * color[0];
		verts[2].modulate[1] = 255 * color[1];
		verts[2].modulate[2] = 255 * color[2];
		verts[2].modulate[3] = 255 * invratio;

		if (p->rotate)
		{
			VectorMA(org, height, rup2, point);
			VectorMA(point, -width, rright2, point);
		}
		else
		{
			VectorMA(org, p->height, pvup, point);
			VectorMA(point, -p->width, pvright, point);
		}
		VectorCopy(point, verts[3].xyz);
		verts[3].st[0] = 1;
		verts[3].st[1] = 0;
		verts[3].modulate[0] = 255 * color[0];
		verts[3].modulate[1] = 255 * color[1];
		verts[3].modulate[2] = 255 * color[2];
		verts[3].modulate[3] = 255  * invratio;

	}
	else if (p->type == P_BLEED)
	{
		vec3_t  rr, ru;
		vec3_t  rotate_ang;
		float   pAlpha;

		pAlpha = p->alpha;

		if (cgs.glconfig.hardwareType == GLHW_RAGEPRO)
			pAlpha = 1;

		if (p->roll)
		{
			vectoangles(cg.refdef.viewaxis[0], rotate_ang);
			rotate_ang[ROLL] += p->roll;
			AngleVectors(rotate_ang, NULL, rr, ru);
		}
		else
		{
			VectorCopy(pvup, ru);
			VectorCopy(pvright, rr);
		}

		VectorMA(org, -p->height, ru, point);
		VectorMA(point, -p->width, rr, point);
		VectorCopy(point, verts[0].xyz);
		verts[0].st[0] = 0;
		verts[0].st[1] = 0;
		verts[0].modulate[0] = 111;
		verts[0].modulate[1] = 19;
		verts[0].modulate[2] = 9;
		verts[0].modulate[3] = 255 * pAlpha;

		VectorMA(org, -p->height, ru, point);
		VectorMA(point, p->width, rr, point);
		VectorCopy(point, verts[1].xyz);
		verts[1].st[0] = 0;
		verts[1].st[1] = 1;
		verts[1].modulate[0] = 111;
		verts[1].modulate[1] = 19;
		verts[1].modulate[2] = 9;
		verts[1].modulate[3] = 255 * pAlpha;

		VectorMA(org, p->height, ru, point);
		VectorMA(point, p->width, rr, point);
		VectorCopy(point, verts[2].xyz);
		verts[2].st[0] = 1;
		verts[2].st[1] = 1;
		verts[2].modulate[0] = 111;
		verts[2].modulate[1] = 19;
		verts[2].modulate[2] = 9;
		verts[2].modulate[3] = 255 * pAlpha;

		VectorMA(org, p->height, ru, point);
		VectorMA(point, -p->width, rr, point);
		VectorCopy(point, verts[3].xyz);
		verts[3].st[0] = 1;
		verts[3].st[1] = 0;
		verts[3].modulate[0] = 111;
		verts[3].modulate[1] = 19;
		verts[3].modulate[2] = 9;
		verts[3].modulate[3] = 255 * pAlpha;

	}
	else if (p->type == P_FLAT_SCALEUP)
	{
		float sinR, cosR;

		if (p->color == BLOODRED)
		{
			if (cg_blackBlood.integer && !cg_oldBlood.integer)
				VectorSet(color, 0.0f, 0.0f, 0.0f);
			else
				VectorSet(color, 1.0f, 0.0f, 0.0f);
		}
		else
			VectorSet(color, 0.5, 0.5, 0.5);

		time = cg.time - p->time;
		time2 = p->endtime - p->time;
		ratio = time / time2;

		width = p->width + (ratio * (p->endwidth - p->width));
		height = p->height + (ratio * (p->endheight - p->height));

		if (width > p->endwidth)
			width = p->endwidth;

		if (height > p->endheight)
			height = p->endheight;

		sinR = height * sin(DEG2RAD(p->roll)) * sqrt(2);
		cosR = width * cos(DEG2RAD(p->roll)) * sqrt(2);

		VectorCopy(org, verts[0].xyz);
		verts[0].xyz[0] -= sinR;
		verts[0].xyz[1] -= cosR;
		verts[0].st[0] = 0;
		verts[0].st[1] = 0;
		verts[0].modulate[0] = 255 * color[0];
		verts[0].modulate[1] = 255 * color[1];
		verts[0].modulate[2] = 255 * color[2];
		verts[0].modulate[3] = 255;

		VectorCopy(org, verts[1].xyz);
		verts[1].xyz[0] -= cosR;
		verts[1].xyz[1] += sinR;
		verts[1].st[0] = 0;
		verts[1].st[1] = 1;
		verts[1].modulate[0] = 255 * color[0];
		verts[1].modulate[1] = 255 * color[1];
		verts[1].modulate[2] = 255 * color[2];
		verts[1].modulate[3] = 255;

		VectorCopy(org, verts[2].xyz);
		verts[2].xyz[0] += sinR;
		verts[2].xyz[1] += cosR;
		verts[2].st[0] = 1;
		verts[2].st[1] = 1;
		verts[2].modulate[0] = 255 * color[0];
		verts[2].modulate[1] = 255 * color[1];
		verts[2].modulate[2] = 255 * color[2];
		verts[2].modulate[3] = 255;

		VectorCopy(org, verts[3].xyz);
		verts[3].xyz[0] += cosR;
		verts[3].xyz[1] -= sinR;
		verts[3].st[0] = 1;
		verts[3].st[1] = 0;
		verts[3].modulate[0] = 255 * color[0];
		verts[3].modulate[1] = 255 * color[1];
		verts[3].modulate[2] = 255 * color[2];
		verts[3].modulate[3] = 255;
	}
	else if (p->type == P_FLAT)
	{

		VectorCopy(org, verts[0].xyz);
		verts[0].xyz[0] -= p->height;
		verts[0].xyz[1] -= p->width;
		verts[0].st[0] = 0;
		verts[0].st[1] = 0;
		verts[0].modulate[0] = 255;
		verts[0].modulate[1] = 255;
		verts[0].modulate[2] = 255;
		verts[0].modulate[3] = 255;

		VectorCopy(org, verts[1].xyz);
		verts[1].xyz[0] -= p->height;
		verts[1].xyz[1] += p->width;
		verts[1].st[0] = 0;
		verts[1].st[1] = 1;
		verts[1].modulate[0] = 255;
		verts[1].modulate[1] = 255;
		verts[1].modulate[2] = 255;
		verts[1].modulate[3] = 255;

		VectorCopy(org, verts[2].xyz);
		verts[2].xyz[0] += p->height;
		verts[2].xyz[1] += p->width;
		verts[2].st[0] = 1;
		verts[2].st[1] = 1;
		verts[2].modulate[0] = 255;
		verts[2].modulate[1] = 255;
		verts[2].modulate[2] = 255;
		verts[2].modulate[3] = 255;

		VectorCopy(org, verts[3].xyz);
		verts[3].xyz[0] += p->height;
		verts[3].xyz[1] -= p->width;
		verts[3].st[0] = 1;
		verts[3].st[1] = 0;
		verts[3].modulate[0] = 255;
		verts[3].modulate[1] = 255;
		verts[3].modulate[2] = 255;
		verts[3].modulate[3] = 255;

	}
	// Ridah
	else if (p->type == P_ANIM)
	{
		vec3_t  rr, ru;
		vec3_t  rotate_ang;
		int i, j;

		time = cg.time - p->time;
		time2 = p->endtime - p->time;
		ratio = time / time2;
		if (ratio >= 1.0f)
		{
			ratio = 0.9999f;
		}

		width = p->width + (ratio * (p->endwidth - p->width));
		height = p->height + (ratio * (p->endheight - p->height));

		// if we are "inside" this sprite, don't draw
		if (Distance(cg.snap->ps.origin, org) < width / 1.5)
		{
			return;
		}

		i = p->shaderAnim;
		j = (int)floor(ratio * shaderAnimCounts[p->shaderAnim]);
		p->pshader = shaderAnims[i][j];

		if (p->roll)
		{
			vectoangles(cg.refdef.viewaxis[0], rotate_ang);
			rotate_ang[ROLL] += p->roll;
			AngleVectors(rotate_ang, NULL, rr, ru);
		}

		if (p->roll)
		{
			VectorMA(org, -height, ru, point);
			VectorMA(point, -width, rr, point);
		}
		else
		{
			VectorMA(org, -height, pvup, point);
			VectorMA(point, -width, pvright, point);
		}
		VectorCopy(point, verts[0].xyz);
		verts[0].st[0] = 0;
		verts[0].st[1] = 0;
		verts[0].modulate[0] = 255;
		verts[0].modulate[1] = 255;
		verts[0].modulate[2] = 255;
		verts[0].modulate[3] = 255;

		if (p->roll)
		{
			VectorMA(point, 2 * height, ru, point);
		}
		else
		{
			VectorMA(point, 2 * height, pvup, point);
		}
		VectorCopy(point, verts[1].xyz);
		verts[1].st[0] = 0;
		verts[1].st[1] = 1;
		verts[1].modulate[0] = 255;
		verts[1].modulate[1] = 255;
		verts[1].modulate[2] = 255;
		verts[1].modulate[3] = 255;

		if (p->roll)
		{
			VectorMA(point, 2 * width, rr, point);
		}
		else
		{
			VectorMA(point, 2 * width, pvright, point);
		}
		VectorCopy(point, verts[2].xyz);
		verts[2].st[0] = 1;
		verts[2].st[1] = 1;
		verts[2].modulate[0] = 255;
		verts[2].modulate[1] = 255;
		verts[2].modulate[2] = 255;
		verts[2].modulate[3] = 255;

		if (p->roll)
		{
			VectorMA(point, -2 * height, ru, point);
		}
		else
		{
			VectorMA(point, -2 * height, pvup, point);
		}
		VectorCopy(point, verts[3].xyz);
		verts[3].st[0] = 1;
		verts[3].st[1] = 0;
		verts[3].modulate[0] = 255;
		verts[3].modulate[1] = 255;
		verts[3].modulate[2] = 255;
		verts[3].modulate[3] = 255;
	}
	// done.

	if (!p->pshader)
	{
// (SA) temp commented out for DM
//		CG_Printf ("CG_AddParticleToScene type %d p->pshader == ZERO\n", p->type);
		return;
	}

	trap_R_AddPolyToScene(p->pshader, 4, verts);

}

// Ridah, made this static so it doesn't interfere with other files
static float roll = 0.0;

/*
======================
World snow (cg_snow)

Snow has its own flake array and does not take particles from the game pool.
Each flake falls in a column that was traced once on spawn: up to the sky
(no sky above - indoors - no flake) and down to the floor. Flakes are world
bound; a flake that drifts out of the box around the view respawns in a new
column. All flakes go to the renderer in one batched syscall.

The dynamic lights of the game light the flakes. The renderer never lights
polygons with its dlights, so every light of the game goes through
CG_AddLightToScene, which keeps it, and the flakes inside go to the renderer a
second time, with the additive snowflakeLit shader. The lights are taken
as the engine draws them on the world, by its r_dlightIntensity and
r_dlightSaturation; the radius is taken as added, without r_dlightScale.

Projectiles also move the air (rockets and plasma have their own strength,
SNOW_TURB_ROCKET and SNOW_TURB_PLASMA): ahead of a flying one
the nose pushes the flakes away, behind it they are carried off its path while
it passes, then drawn back to the path and dragged after it. The wave of an
explosion throws them off (SNOW_BLAST_RADIUS). A flake keeps that as
extra speed that dies out.
It is then off its column and the floor under it is not known, so on landing
it does not go back to the top of the column, but respawns.
======================
*/
#define SNOW_MAX_FLAKES     8192
#define SNOW_PER_LEVEL      2048    // flakes per cg_snow step
#define SNOW_RADIUS         1400.0f  // horizontal half-size of the snow box
#define SNOW_HEIGHT         800.0f  // vertical half-size of the snow box
#define SNOW_SKY_TRACE      8192.0f
#define SNOW_SPAWNS_FRAME   40      // column searches per frame, three syscalls each
#define SNOW_SIZES          4       // flake sizes, billboard axes are built per size once a frame
#define SNOW_RETRY_MS       250     // an indoor column waits before next try
#define SNOW_PROJECTILES    8       // projectiles kept for a frame
#define SNOW_LIGHTS         32      // dynamic lights kept for one snow pass, as many as the engine draws
#define SNOW_LIT_FLAKES     1024    // flakes of the lit batch
#define SNOW_WAKE_RADIUS    180.0f  // the wake of a projectile is this wide
#define SNOW_WAKE_LENGTH    600.0f  // and reaches this far behind it
#define SNOW_WAKE_SPEED     900.0f  // u/s: a projectile this fast makes the whole wake
#define SNOW_BOW            150.0f  // ahead of it, the nose pushes the air out of the way this far
#define SNOW_WAKE_OUT       450.0f  // u/s: while it passes, the air carries the flakes off the path
#define SNOW_WAKE_SUCK      600.0f  // u/s: then the rare space behind draws them back to the path
#define SNOW_WAKE_FOLLOW    300.0f  // u/s: and drags them after it
#define SNOW_WAKE_SWIRL     300.0f  // u/s: and around it
#define SNOW_BLASTS         4       // explosion waves kept at once
#define SNOW_BLAST_RADIUS   200.0f  // the explosion wave moves the flakes this far
#define SNOW_BLAST_SPEED    300.0f  // u/s: the push at the epicentre, falls off as the cube to the edge
#define SNOW_BLAST_TIME     300     // ms: the wave goes from the epicentre to the edge in this time
#define SNOW_TURB_ROCKET    0.5f    // turbulence strength of a rocket
#define SNOW_TURB_PLASMA    0.15f   // of a plasma cell; other projectiles have 1
#define SNOW_PUSH_DAMP      0.3f    // s: the speed a blast wave gave a flake dies out with this time constant
#define SNOW_WAKE_DAMP      0.12f   // s: a flake needs this long to take the speed of the air of a wake
#define SNOW_PUSH_MIN       1.0f    // u/s: a push below this on every axis is over
#define SNOW_PARMS_MS       1000    // the engine's dlight cvars are read again after this long

#define SNOW_IN_BOX(o, mins, maxs) \
	((o)[0] >= (mins)[0] && (o)[0] <= (maxs)[0] && (o)[1] >= (mins)[1] && (o)[1] <= (maxs)[1] \
	 && (o)[2] >= (mins)[2] && (o)[2] <= (maxs)[2])

#define SNOW_WAKE_RADIUS2   (SNOW_WAKE_RADIUS * SNOW_WAKE_RADIUS)
#define SNOW_WAKE_REACH2    (SNOW_WAKE_LENGTH * SNOW_WAKE_LENGTH + SNOW_WAKE_RADIUS2)
#define SNOW_BOW2           (SNOW_BOW * SNOW_BOW)

typedef struct
{
	vec3_t  org;
	float   bottom;
	float   top;
	float   topX, topY; // where the drift line starts: a landed flake goes back here
	float   vel[3];
	float   push[3];    // air moved by a projectile, dies out
	float   turb;       // -1..1: own strength and way of the swirl
	int     size;       // 0..SNOW_SIZES-1
	int     blast;      // the explosion wave that already pushed it
	int     nextTry;    // > 0 - dead, waiting for a column
	qboolean pushed;    // off its column
	qboolean moving;    // push is not zero
} snowFlake_t;

/* a projectile of the frame: where the game drew it and how it flies */
typedef struct
{
	vec3_t  org;
	vec3_t  vel;
	vec3_t  dir;        // unit vel
	float   k;          // speed next to SNOW_WAKE_SPEED, at most 1, times the turbulence strength of its weapon
	int     weapon;     // WP_*
} snowProj_t;

/* the wave of an explosion */
typedef struct
{
	vec3_t  org;
	int     start;     // cg.time of the explosion
	int     id;
	float   front;     // radius the wave has swept so far
} snowBlast_t;

/* the ring a wave sweeps in this frame */
typedef struct
{
	vec3_t  org;
	float   prev2;     // squared radius it had swept before
	float   front2;    // squared radius it reaches now
	int     id;
} snowWave_t;

/* a dynamic light of the game as it was added: the engine's dlight cvars are applied to it when the snow is drawn */
typedef struct
{
	vec3_t  org;
	float   intensity;    // the radius it was added with
	float   color[3];
} snowLight_t;

/* that light with the radius and color the engine draws it with */
typedef struct
{
	vec3_t  org;
	float   invR2;     // 1 / radius squared
	float   color[3];
} snowLit_t;

static snowFlake_t snowFlakes[SNOW_MAX_FLAKES];
static polyVert_t  snowVerts[SNOW_MAX_FLAKES * 4];
static int         snowCount = -1;

static snowProj_t  snowProjs[SNOW_PROJECTILES];
static int         numSnowProjs;
static snowLight_t snowLights[SNOW_LIGHTS];
static int         numSnowLights;
static snowBlast_t snowBlasts[SNOW_BLASTS];
static int         numSnowBlasts;
static int         snowBlastId;
static polyVert_t  snowLitVerts[SNOW_LIT_FLAKES * 4];

/* the engine's dlight cvars, read once in SNOW_PARMS_MS */
static int         snowParmsTime;       // trap_Milliseconds of the last read, 0 - not read yet
static qboolean    snowDlightOn;        // r_dynamiclight
static float       snowDlightIntensity; // r_dlightIntensity, 1 for the legacy dlights
static float       snowDlightSaturation;

/* Start of the entities of a frame: the projectiles are kept until the snow is drawn */
void CG_SnowFrameStart(void)
{
	numSnowProjs = 0;
}

/* Every dynamic light of the game goes through here: the engine draws it, the snow keeps it for its next pass */
void CG_AddLightToScene(const vec3_t org, float intensity, float r, float g, float b)
{
	snowLight_t* l;

	trap_R_AddLightToScene(org, intensity, r, g, b);

	if (!cg_snow.integer || numSnowLights >= SNOW_LIGHTS)
	{
		return;
	}
	l = &snowLights[numSnowLights++];
	VectorCopy(org, l->org);
	l->intensity = intensity;
	l->color[0] = r;
	l->color[1] = g;
	l->color[2] = b;
}

/* Turbulence strength of a projectile's weapon */
static float CG_SnowTurbulenceOf(int weapon)
{
	if (weapon == WP_ROCKET_LAUNCHER)
	{
		return SNOW_TURB_ROCKET;
	}
	if (weapon == WP_PLASMAGUN)
	{
		return SNOW_TURB_PLASMA;
	}
	return 1.0f;
}

/* Comes next to the CG_AddLightToScene of a projectile */
void CG_SnowProjectile(const vec3_t org, const vec3_t vel, int weapon)
{
	snowProj_t* p;

	if (numSnowProjs >= SNOW_PROJECTILES)
	{
		return;
	}
	p = &snowProjs[numSnowProjs++];
	VectorCopy(org, p->org);
	VectorCopy(vel, p->vel);
	p->weapon = weapon;
}

/* Comes with the explosion effect of a rocket, grenade or BFG */
void CG_SnowExplosion(const vec3_t org)
{
	snowBlast_t* b;

	if (numSnowBlasts >= SNOW_BLASTS)
	{
		return;
	}
	b = &snowBlasts[numSnowBlasts++];
	VectorCopy(org, b->org);
	b->start = cg.time;
	b->front = 0.0f;
	b->id = ++snowBlastId;
}

/* Value of an engine cvar, def when the engine has no such one */
static float CG_SnowEngineValue(const char* name, float def)
{
	char var[16];

	trap_Cvar_VariableStringBuffer(name, var, sizeof(var));
	return var[0] ? (float)atof(var) : def;
}

/* The engine's dlight cvars as its RE_AddDynamicLightToScene applies them to the color, read again
   once in SNOW_PARMS_MS of real time. The radius is taken as added, without r_dlightScale.
   qfalse - the engine draws no dlights at all (r_dynamiclight 0) */
static qboolean CG_SnowDlightParms(void)
{
	int t = trap_Milliseconds();

	if (!snowParmsTime || t - snowParmsTime >= SNOW_PARMS_MS || t < snowParmsTime)
	{
		snowParmsTime = t ? t : 1;
		snowDlightOn = CG_SnowEngineValue("r_dynamiclight", 1.0f) > 0.0f;
		/* only the per-pixel modes (r_dlightMode 1 and 2) scale the color */
		snowDlightIntensity = 1.0f;
		if (CG_SnowEngineValue("r_dlightMode", 0.0f) != 0.0f)
		{
			snowDlightIntensity = CG_SnowEngineValue("r_dlightIntensity", 1.0f);
		}
		snowDlightSaturation = CG_SnowEngineValue("r_dlightSaturation", 1.0f);
	}
	return snowDlightOn;
}

/* Light on a flake, 0..255 per channel. qfalse - the flake is out of every light */
static qboolean CG_SnowLightColor(const vec3_t org, const snowLit_t* lights, int numLights, byte* color)
{
	const snowLit_t* l;
	float            c[3] = { 0, 0, 0 };
	int              i;

	for (l = lights; l < lights + numLights; l++)
	{
		vec3_t d;
		float  falloff;

		VectorSubtract(org, l->org, d);
		/* falls off to the edge of the light as the engine's lighting pass does */
		falloff = 1.0f - DotProduct(d, d) * l->invR2;
		if (falloff <= 0.0f)
		{
			continue;
		}
		c[0] += falloff * l->color[0];
		c[1] += falloff * l->color[1];
		c[2] += falloff * l->color[2];
	}

	for (i = 0; i < 3; i++)
	{
		color[i] = c[i] >= 1.0f ? 255 : (byte)(c[i] * 255.0f + 0.5f);
	}
	return color[0] || color[1] || color[2];
}

/* Air of the projectiles on one flake, u/s, into air. Ahead of a projectile its nose pushes the air away;
   behind it the air first carries the flake off the path, then the rare space there draws it back
   to the path and drags it after the projectile. qfalse - no air moves here */
static qboolean CG_SnowAir(const snowFlake_t* f, const snowProj_t* projs, int numProjs, vec3_t air)
{
	const snowProj_t* p;
	vec3_t            d, v;
	float             d2, along, perp2, x, q, s;
	qboolean          moved = qfalse;

	VectorClear(air);
	for (p = projs; p < projs + numProjs; p++)
	{
		VectorSubtract(f->org, p->org, d);
		d2 = DotProduct(d, d);
		if (d2 > SNOW_WAKE_REACH2)
		{
			continue; // the whole wake is closer to the projectile
		}
		along = DotProduct(d, p->dir);
		if (along > 0.0f)
		{
			/* ahead of it the air is compressed: the nose pushes it out of the way */
			if (d2 > SNOW_BOW2 || d2 < 0.01f)
			{
				continue;
			}
			s = sqrt(d2);
			q = 1.0f - s * (1.0f / SNOW_BOW);
			VectorMA(air, SNOW_WAKE_OUT * p->k * q * q / s, d, air);
			moved = qtrue;
			continue;
		}
		if (along < -SNOW_WAKE_LENGTH)
		{
			continue; // the wake is over
		}
		VectorMA(d, -along, p->dir, d); // from the path to the flake
		perp2 = DotProduct(d, d);
		if (perp2 >= SNOW_WAKE_RADIUS2)
		{
			continue; // too wide
		}
		x = -along * (1.0f / SNOW_WAKE_LENGTH); // 0 at the projectile, 1 at the end of the wake
		q = (1.0f - perp2 * (1.0f / SNOW_WAKE_RADIUS2)) * p->k; // dies out to the edge of the wake

		/* the rare space drags the flake after the projectile, and to the path: the further behind, the more */
		VectorMA(air, SNOW_WAKE_FOLLOW * q * (1.0f - x), p->dir, air);
		VectorMA(air, -SNOW_WAKE_SUCK * q * x * (1.0f / SNOW_WAKE_RADIUS), d, air);

		/* while it passes, the flake is carried off the path */
		if (x < 0.5f && perp2 > 0.01f)
		{
			VectorMA(air, SNOW_WAKE_OUT * q * (1.0f - 2.0f * x) / sqrt(perp2), d, air);
		}
		/* and the air swirls around the path */
		CrossProduct(p->dir, d, v);
		VectorMA(air, SNOW_WAKE_SWIRL * q * (1.0f - x) * (1.0f / SNOW_WAKE_RADIUS) * f->turb, v, air);
		moved = qtrue;
	}
	return moved;
}

/* The rings the explosion waves sweep in this frame push the flake */
static void CG_SnowWaves(snowFlake_t* f, const snowWave_t* waves, int numWaves)
{
	const snowWave_t* w;
	vec3_t            d;
	float             dist2, x, q, s;

	for (w = waves; w < waves + numWaves; w++)
	{
		if (f->blast == w->id)
		{
			continue; // already taken by this wave
		}
		VectorSubtract(f->org, w->org, d);
		dist2 = DotProduct(d, d);
		if (dist2 > w->front2 || dist2 <= w->prev2)
		{
			continue; // the wave has not reached it, or is past it
		}
		/* the force falls off from the epicentre to the edge of the radius, as the cube: mostly near the epicentre */
		x = 1.0f - dist2 * (1.0f / (SNOW_BLAST_RADIUS * SNOW_BLAST_RADIUS));
		q = SNOW_BLAST_SPEED * x * x * x;
		s = q / sqrt(dist2);
		f->push[0] += d[0] * s;
		f->push[1] += d[1] * s;
		f->push[2] += d[2] * s + q * 0.3f; // off the ground too
		f->pushed = f->moving = qtrue;
		f->blast = w->id;
	}
}

/* map change or reconnect: columns of the old world are no longer valid */
static void CG_SnowInvalidate(void)
{
	snowCount = -1;
	numSnowBlasts = 0;
}

static void CG_SnowReset(void)
{
	int i;
	int n = cg_snow.integer;

	if (n < 0)
	{
		n = 0;
	}
	n *= SNOW_PER_LEVEL;
	if (n > SNOW_MAX_FLAKES)
	{
		n = SNOW_MAX_FLAKES;
	}
	snowCount = n;
	for (i = 0; i < n; i++)
	{
		snowFlakes[i].nextTry = 1;
	}
	/* st and white color never change: set them once */
	for (i = 0; i < n * 4; i += 4)
	{
		snowVerts[i + 0].st[0] = 0;
		snowVerts[i + 0].st[1] = 0;
		snowVerts[i + 1].st[0] = 0;
		snowVerts[i + 1].st[1] = 1;
		snowVerts[i + 2].st[0] = 1;
		snowVerts[i + 2].st[1] = 1;
		snowVerts[i + 3].st[0] = 1;
		snowVerts[i + 3].st[1] = 0;
	}
	for (i = 0; i < n * 4; i++)
	{
		snowVerts[i].modulate[0] = 255;
		snowVerts[i].modulate[1] = 255;
		snowVerts[i].modulate[2] = 255;
	}
}

/* Finds an outdoor column for the flake. fromTop - start at the top of it */
static qboolean CG_SnowSpawn(snowFlake_t* f, const vec3_t view, qboolean fromTop)
{
	trace_t tr;
	vec3_t  start, end;
	float   top, bottom;

	start[0] = view[0] + crandom() * SNOW_RADIUS;
	start[1] = view[1] + crandom() * SNOW_RADIUS;
	start[2] = view[2];

	VectorCopy(start, end);
	end[2] += SNOW_SKY_TRACE;
	trap_CM_BoxTrace(&tr, start, end, NULL, NULL, 0, MASK_SOLID);
	if (tr.startsolid || tr.allsolid || tr.fraction == 1.0f || !(tr.surfaceFlags & SURF_SKY))
	{
		return qfalse; // in a wall or under a roof
	}
	top = tr.endpos[2] - 4.0f;
	if (top > view[2] + SNOW_HEIGHT)
	{
		top = view[2] + SNOW_HEIGHT;
	}

	f->vel[0] = crandom() * 16.0f;
	f->vel[1] = crandom() * 16.0f;
	f->vel[2] = -(55.0f + random() * 30.0f);

	/* the flake falls along a straight line: trace that line from the top,
	   so it stops on water (and walls) it drifts into. Starting at the top,
	   not at the view, keeps an underwater view from seeding flakes in water */
	start[2] = top;
	if (trap_CM_PointContents(start, 0) & (CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA))
	{
		return qfalse;
	}
	bottom = view[2] - SNOW_HEIGHT;
	end[0] = start[0] + f->vel[0] * (top - bottom) / -f->vel[2];
	end[1] = start[1] + f->vel[1] * (top - bottom) / -f->vel[2];
	end[2] = bottom;
	trap_CM_BoxTrace(&tr, start, end, NULL, NULL, 0, MASK_SOLID | CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA);
	if (tr.startsolid)
	{
		return qfalse;
	}
	bottom = tr.endpos[2];

	if (top - bottom < 8.0f)
	{
		return qfalse;
	}

	f->top = top;
	f->bottom = bottom;
	f->org[2] = fromTop ? top : bottom + random() * (top - bottom);
	f->org[0] = start[0] + f->vel[0] * (top - f->org[2]) / -f->vel[2];
	f->org[1] = start[1] + f->vel[1] * (top - f->org[2]) / -f->vel[2];
	f->topX = start[0];
	f->topY = start[1];
	f->size = rand() & (SNOW_SIZES - 1);
	f->turb = crandom();
	VectorClear(f->push);
	f->pushed = f->moving = qfalse;
	f->blast = 0; // no wave has taken this flake yet
	f->nextTry = 0;
	return qtrue;
}

static void CG_AddSnow(void)
{
	snowFlake_t* f;
	snowLight_t* l;
	snowLit_t*   litLight;
	polyVert_t*  v;
	polyVert_t*  lit;
	snowBlast_t* b;
	snowWave_t*  w;
	snowProj_t   projs[SNOW_PROJECTILES]; // those that make a wake in the snow box
	snowLit_t    lights[SNOW_LIGHTS];     // the lights that reach it
	snowWave_t   waves[SNOW_BLASTS];      // the rings of the explosion waves in this frame
	vec3_t       view, d, fwd, air;
	vec3_t       rights[SNOW_SIZES], ups[SNOW_SIZES];
	vec3_t       litMins, litMaxs;        // every light of the snow is inside
	vec3_t       wakeMins, wakeMaxs;      // every wake
	vec3_t       waveMins, waveMaxs;      // every ring
	float*       right;
	float*       up;
	byte         color[3];
	float        dt, dist2, alpha, fadeStart2, invFade, hMax, hMin, reach, damp, dampWake, wakeK;
	float        radius, luma, age, front;
	float        r2 = SNOW_RADIUS * SNOW_RADIUS;
	int          i, j, numPolys, numLit, numProjs, numLights, numWaves, count, spawns, a, now;
	qhandle_t    shader = cgs.media.snowflakeShader;

	if (snowCount < 0)
	{
		CG_SnowReset();
	}
	if (!snowCount || !shader || !cg.snap)
	{
		return;
	}

	dt = cg.frametime * 0.001f;
	if (dt > 0.1f)
	{
		dt = 0.1f;
	}
	else if (dt < 0)
	{
		dt = 0;
	}

	VectorCopy(cg.refdef.vieworg, view);
	fadeStart2 = r2 * 0.5f;
	invFade = 1.0f / (r2 - fadeStart2);
	VectorCopy(cg.refdef.viewaxis[0], fwd);
	hMax = view[2] + SNOW_HEIGHT * 1.5f;
	hMin = view[2] - SNOW_HEIGHT * 1.5f;
	now = cg.time;
	for (i = 0; i < SNOW_SIZES; i++)
	{
		float s = 0.6f + 0.8f * i / (SNOW_SIZES - 1);
		VectorScale(pvright, s, rights[i]);
		VectorScale(pvup, s, ups[i]);
	}

	/* the lights since the previous pass, as the engine draws them on the world (RE_AddDynamicLightToScene):
	   with the per-pixel dlights r_dlightIntensity takes the color, r_dlightSaturation mixes the color
	   to its brightness. A flake out of the box of them all is not looked at again */
	numLights = 0;
	count = numSnowLights;
	numSnowLights = 0; // taken, whatever comes of them
	ClearBounds(litMins, litMaxs);
	if (count && cgs.media.snowflakeLitShader && CG_SnowDlightParms())
	{
		for (i = 0; i < count; i++)
		{
			l = &snowLights[i];
			radius = l->intensity;
			if (radius < 1.0f
			        || fabs(l->org[0] - view[0]) > SNOW_RADIUS + radius
			        || fabs(l->org[1] - view[1]) > SNOW_RADIUS + radius
			        || l->org[2] - radius > hMax || l->org[2] + radius < hMin)
			{
				continue; // nothing to light with, or the flakes never get near it
			}
			litLight = &lights[numLights++];
			VectorCopy(l->org, litLight->org);
			litLight->invR2 = 1.0f / (radius * radius);
			litLight->color[0] = l->color[0] * snowDlightIntensity;
			litLight->color[1] = l->color[1] * snowDlightIntensity;
			litLight->color[2] = l->color[2] * snowDlightIntensity;
			if (snowDlightSaturation != 1.0f)
			{
				luma = 0.2126f * litLight->color[0] + 0.7152f * litLight->color[1] + 0.0722f * litLight->color[2];
				for (j = 0; j < 3; j++)
				{
					litLight->color[j] += (luma - litLight->color[j]) * (1.0f - snowDlightSaturation);
				}
			}
			for (j = 0; j < 3; j++)
			{
				if (l->org[j] - radius < litMins[j])
				{
					litMins[j] = l->org[j] - radius;
				}
				if (l->org[j] + radius > litMaxs[j])
				{
					litMaxs[j] = l->org[j] + radius;
				}
			}
		}
	}

	/* the projectiles that make a wake in the snow box: how they fly and how strong their turbulence is.
	   The box of every wake: from the nose (its bow is narrower than the wake) to the end of the wake */
	numProjs = 0;
	ClearBounds(wakeMins, wakeMaxs);
	reach = SNOW_RADIUS + SNOW_WAKE_LENGTH + SNOW_WAKE_RADIUS;
	for (i = 0; i < numSnowProjs; i++)
	{
		snowProj_t* p = &snowProjs[i];

		if (fabs(p->org[0] - view[0]) > reach || fabs(p->org[1] - view[1]) > reach
		        || p->org[2] - reach > hMax || p->org[2] + reach < hMin)
		{
			continue; // flakes never get near it
		}
		wakeK = VectorNormalize2(p->vel, d) * (1.0f / SNOW_WAKE_SPEED);
		if (wakeK > 1.0f)
		{
			wakeK = 1.0f;
		}
		wakeK *= CG_SnowTurbulenceOf(p->weapon);
		if (wakeK <= 0.0f)
		{
			continue; // it stands
		}
		projs[numProjs] = *p;
		p = &projs[numProjs++];
		VectorCopy(d, p->dir);
		p->k = wakeK;
		for (j = 0; j < 3; j++)
		{
			float tail = p->org[j] - p->dir[j] * SNOW_WAKE_LENGTH;
			float lo = (tail < p->org[j] ? tail : p->org[j]) - SNOW_WAKE_RADIUS;
			float hi = (tail > p->org[j] ? tail : p->org[j]) + SNOW_WAKE_RADIUS;

			if (lo < wakeMins[j])
			{
				wakeMins[j] = lo;
			}
			if (hi > wakeMaxs[j])
			{
				wakeMaxs[j] = hi;
			}
		}
	}

	/* the rings the explosion waves sweep in this frame, and the box of them all */
	numWaves = 0;
	ClearBounds(waveMins, waveMaxs);
	for (i = 0; i < numSnowBlasts; )
	{
		b = &snowBlasts[i];
		age = (float)(now - b->start);
		if (age < 0.0f)
		{
			*b = snowBlasts[--numSnowBlasts]; // the time went back: a demo seek
			continue;
		}
		front = SNOW_BLAST_RADIUS;
		if (age < (float)SNOW_BLAST_TIME)
		{
			front = SNOW_BLAST_RADIUS * age * (1.0f / SNOW_BLAST_TIME);
		}
		if (front > b->front)
		{
			w = &waves[numWaves++];
			VectorCopy(b->org, w->org);
			w->prev2 = b->front * b->front;
			w->front2 = front * front;
			w->id = b->id;
			for (j = 0; j < 3; j++)
			{
				if (b->org[j] - front < waveMins[j])
				{
					waveMins[j] = b->org[j] - front;
				}
				if (b->org[j] + front > waveMaxs[j])
				{
					waveMaxs[j] = b->org[j] + front;
				}
			}
			b->front = front;
		}
		if (front >= SNOW_BLAST_RADIUS)
		{
			*b = snowBlasts[--numSnowBlasts]; // the wave is through after this frame
			continue;
		}
		i++;
	}
	/* part of a push left after the frame: one a blast wave gave, one the air of a wake gives */
	{
		float t = dt * (1.0f / SNOW_PUSH_DAMP);

		damp = 1.0f / (1.0f + t + 0.5f * t * t);
		t = dt * (1.0f / SNOW_WAKE_DAMP);
		dampWake = 1.0f / (1.0f + t + 0.5f * t * t);
	}

	spawns = SNOW_SPAWNS_FRAME;
	numPolys = 0;
	numLit = 0;
	v = snowVerts;
	lit = snowLitVerts;

	for (i = 0, f = snowFlakes; i < snowCount; i++, f++)
	{
		if (f->nextTry)
		{
			if (spawns <= 0 || now < f->nextTry)
			{
				continue;
			}
			--spawns;
			if (!CG_SnowSpawn(f, view, qfalse))
			{
				f->nextTry = now + SNOW_RETRY_MS + (rand() & 127);
				continue;
			}
		}

		/* an explosion wave throws it */
		if (numWaves && SNOW_IN_BOX(f->org, waveMins, waveMaxs))
		{
			CG_SnowWaves(f, waves, numWaves);
		}
		/* in the air of a wake the flake takes the speed of the air; out of it the push dies out */
		if (numProjs && SNOW_IN_BOX(f->org, wakeMins, wakeMaxs) && CG_SnowAir(f, projs, numProjs, air))
		{
			f->push[0] += (air[0] - f->push[0]) * (1.0f - dampWake);
			f->push[1] += (air[1] - f->push[1]) * (1.0f - dampWake);
			f->push[2] += (air[2] - f->push[2]) * (1.0f - dampWake);
			f->pushed = f->moving = qtrue;
		}
		else if (f->moving)
		{
			f->push[0] *= damp;
			f->push[1] *= damp;
			f->push[2] *= damp;
			if (fabs(f->push[0]) < SNOW_PUSH_MIN && fabs(f->push[1]) < SNOW_PUSH_MIN && fabs(f->push[2]) < SNOW_PUSH_MIN)
			{
				VectorClear(f->push); // over, before it goes down to the denormals
				f->moving = qfalse;
			}
		}

		f->org[0] += (f->vel[0] + f->push[0]) * dt;
		f->org[1] += (f->vel[1] + f->push[1]) * dt;
		f->org[2] += (f->vel[2] + f->push[2]) * dt;

		if (f->org[2] < f->bottom)
		{
			if (f->pushed)
			{
				f->nextTry = 1; // off its column: another one, the floor here is not known
				continue;
			}
			/* landed: back to the top of the same column, no traces */
			f->org[0] = f->topX;
			f->org[1] = f->topY;
			f->org[2] = f->top;
		}

		d[0] = f->org[0] - view[0];
		d[1] = f->org[1] - view[1];
		dist2 = d[0] * d[0] + d[1] * d[1];
		if (dist2 > r2 || f->org[2] > hMax || f->org[2] < hMin)
		{
			f->nextTry = 1; // left the box around the view
			continue;
		}

		/* behind the camera */
		d[2] = f->org[2] - view[2];
		if (d[0] * fwd[0] + d[1] * fwd[1] + d[2] * fwd[2] < 0)
		{
			continue;
		}

		alpha = 255.0f;
		if (dist2 > fadeStart2)
		{
			alpha = 255.0f * (r2 - dist2) * invFade;
		}
		a = (int)alpha;

		right = rights[f->size];
		up = ups[f->size];

		v[0].xyz[0] = f->org[0] - up[0] - right[0];
		v[0].xyz[1] = f->org[1] - up[1] - right[1];
		v[0].xyz[2] = f->org[2] - up[2] - right[2];
		v[1].xyz[0] = f->org[0] - up[0] + right[0];
		v[1].xyz[1] = f->org[1] - up[1] + right[1];
		v[1].xyz[2] = f->org[2] - up[2] + right[2];
		v[2].xyz[0] = f->org[0] + up[0] + right[0];
		v[2].xyz[1] = f->org[1] + up[1] + right[1];
		v[2].xyz[2] = f->org[2] + up[2] + right[2];
		v[3].xyz[0] = f->org[0] + up[0] - right[0];
		v[3].xyz[1] = f->org[1] + up[1] - right[1];
		v[3].xyz[2] = f->org[2] + up[2] - right[2];
		v[0].modulate[3] = a;
		v[1].modulate[3] = a;
		v[2].modulate[3] = a;
		v[3].modulate[3] = a;

		/* the same flake once more, with the light as its color: goes after the plain one */
		if (numLights && numLit < SNOW_LIT_FLAKES && SNOW_IN_BOX(f->org, litMins, litMaxs)
		        && CG_SnowLightColor(f->org, lights, numLights, color))
		{
			for (j = 0; j < 4; j++)
			{
				lit[j] = v[j];
				lit[j].modulate[0] = color[0];
				lit[j].modulate[1] = color[1];
				lit[j].modulate[2] = color[2];
			}
			lit += 4;
			++numLit;
		}

		v += 4;
		++numPolys;
	}

	if (numPolys)
	{
		trap_R_AddPolysToScene(shader, 4, snowVerts, numPolys);
	}
	/* sent after the plain flakes: the engine's limit of polys is the same for both */
	if (numLit)
	{
		trap_R_AddPolysToScene(cgs.media.snowflakeLitShader, 4, snowLitVerts, numLit);
	}
}


/*
===============
CG_AddParticles
===============
*/
void CG_AddParticles(void)
{
	cparticle_t*     p, * next;
	float           alpha;
	float           time, time2;
	vec3_t          org;
	cparticle_t*     active, * tail;
	vec3_t          rotate_ang;

	if (!initparticles)
		CG_ClearParticles();

	VectorCopy(cg.refdef.viewaxis[0], pvforward);
	VectorCopy(cg.refdef.viewaxis[1], pvright);
	VectorCopy(cg.refdef.viewaxis[2], pvup);

	/* own flake array, does not use the particle pool */
	if (cg_snow.integer)
	{
		CG_AddSnow();
	}

	vectoangles(cg.refdef.viewaxis[0], rotate_ang);
	roll += ((cg.time - oldtime) * 0.1) ;
	rotate_ang[ROLL] += (roll * 0.9);
	AngleVectors(rotate_ang, rforward, rright, rup);

	oldtime = cg.time;

	active = NULL;
	tail = NULL;

	for (p = active_particles ; p ; p = next)
	{

		next = p->next;

		time = (cg.time - p->time) * 0.001;

		alpha = p->alpha + time * p->alphavel;
		if (alpha <= 0)
		{
			// faded out
			p->next = free_particles;
			free_particles = p;
			p->type = 0;
			p->color = 0;
			p->alpha = 0;
			continue;
		}

		if (p->type == P_SMOKE || p->type == P_ANIM || p->type == P_BLEED || p->type == P_SMOKE_IMPACT)
		{
			if (cg.time > p->endtime)
			{
				p->next = free_particles;
				free_particles = p;
				p->type = 0;
				p->color = 0;
				p->alpha = 0;

				continue;
			}

		}

		if (p->type == P_WEATHER_FLURRY)
		{
			if (cg.time > p->endtime)
			{
				p->next = free_particles;
				free_particles = p;
				p->type = 0;
				p->color = 0;
				p->alpha = 0;

				continue;
			}
		}


		if (p->type == P_FLAT_SCALEUP_FADE)
		{
			if (cg.time > p->endtime)
			{
				p->next = free_particles;
				free_particles = p;
				p->type = 0;
				p->color = 0;
				p->alpha = 0;
				continue;
			}

		}

		if ((p->type == P_BAT || p->type == P_SPRITE) && p->endtime < 0)
		{
			// temporary sprite
			CG_AddParticleToScene(p, p->org, alpha);
			p->next = free_particles;
			free_particles = p;
			p->type = 0;
			p->color = 0;
			p->alpha = 0;
			continue;
		}

		p->next = NULL;
		if (!tail)
			active = tail = p;
		else
		{
			tail->next = p;
			tail = p;
		}

		if (alpha > 1.0)
			alpha = 1;

		time2 = time * time;

		org[0] = p->org[0] + p->vel[0] * time + p->accel[0] * time2;
		org[1] = p->org[1] + p->vel[1] * time + p->accel[1] * time2;
		org[2] = p->org[2] + p->vel[2] * time + p->accel[2] * time2;

		CG_AddParticleToScene(p, org, alpha);
	}

	active_particles = active;
}

/*
======================
CG_AddParticles
======================
*/
void CG_ParticleSnowFlurry(qhandle_t pshader, centity_t* cent)
{
	cparticle_t* p;

	if (!pshader)
		CG_Printf("CG_ParticleSnowFlurry pshader == ZERO!\n");

	if (!free_particles)
		return;
	p = free_particles;
	free_particles = p->next;
	p->next = active_particles;
	active_particles = p;
	p->time = cg.time;
	p->color = 0;
	p->alpha = 0.90f;
	p->alphavel = 0;

	p->start = cent->currentState.origin2[0];
	p->end = cent->currentState.origin2[1];

	p->endtime = cg.time + cent->currentState.time;
	p->startfade = cg.time + cent->currentState.time2;

	p->pshader = pshader;

	if (rand() % 100 > 90)
	{
		p->height = 32;
		p->width = 32;
		p->alpha = 0.10f;
	}
	else
	{
		p->height = 1;
		p->width = 1;
	}

	p->type = P_WEATHER_FLURRY;

	p->vel[2] = -10;

	VectorCopy(cent->currentState.origin, p->org);

	p->vel[0] = p->vel[1] = 0;

	p->vel[0] += cent->currentState.angles[0] * 32 + (crandom() * 16);
	p->vel[1] += cent->currentState.angles[1] * 32 + (crandom() * 16);
	p->vel[2] += cent->currentState.angles[2];

	p->accel[0] = crandom() * 16;
	p->accel[1] = crandom() * 16;
	p->accel[2] = 0;

}

void CG_ParticleSnow(qhandle_t pshader, vec3_t origin, vec3_t origin2, int turb, float range, int snum)
{
	cparticle_t* p;

	if (!pshader)
		CG_Printf("CG_ParticleSnow pshader == ZERO!\n");

	if (!free_particles)
		return;
	p = free_particles;
	free_particles = p->next;
	p->next = active_particles;
	active_particles = p;
	p->time = cg.time;
	p->color = 0;
	p->alpha = 0.40f;
	p->alphavel = 0;
	p->start = origin[2];
	p->end = origin2[2];

	// Select random snowflake from 32 available

	// Fallback to original shader if snowflake not loaded
	p->pshader = pshader;

	p->height = 1;
	p->width = 1;

	p->vel[2] = -50;

	if (turb)
	{
		p->type = P_WEATHER_TURBULENT;
		p->vel[2] = -50 * 1.3;
	}
	else
	{
		p->type = P_WEATHER;
	}

	VectorCopy(origin, p->org);

	p->org[0] = p->org[0] + (crandom() * range);
	p->org[1] = p->org[1] + (crandom() * range);
	p->org[2] = p->org[2] + (crandom() * (p->start - p->end));

	p->vel[0] = p->vel[1] = 0;

	p->accel[0] = p->accel[1] = p->accel[2] = 0;

	if (turb)
	{
		p->vel[0] = crandom() * 16;
		p->vel[1] = crandom() * 16;
	}

	// Rafael snow pvs check
	p->snum = snum;
	p->link = qtrue;

}

void CG_ParticleBubble(qhandle_t pshader, vec3_t origin, vec3_t origin2, int turb, float range, int snum)
{
	cparticle_t* p;
	float       randsize;

	if (!pshader)
		CG_Printf("CG_ParticleSnow pshader == ZERO!\n");

	if (!free_particles)
		return;
	p = free_particles;
	free_particles = p->next;
	p->next = active_particles;
	active_particles = p;
	p->time = cg.time;
	p->color = 0;
	p->alpha = 0.40f;
	p->alphavel = 0;
	p->start = origin[2];
	p->end = origin2[2];
	p->pshader = pshader;

	randsize = 1 + (crandom() * 0.5);

	p->height = randsize;
	p->width = randsize;

	p->vel[2] = 50 + (crandom() * 10);

	if (turb)
	{
		p->type = P_BUBBLE_TURBULENT;
		p->vel[2] = 50 * 1.3;
	}
	else
	{
		p->type = P_BUBBLE;
	}

	VectorCopy(origin, p->org);

	p->org[0] = p->org[0] + (crandom() * range);
	p->org[1] = p->org[1] + (crandom() * range);
	p->org[2] = p->org[2] + (crandom() * (p->start - p->end));

	p->vel[0] = p->vel[1] = 0;

	p->accel[0] = p->accel[1] = p->accel[2] = 0;

	if (turb)
	{
		p->vel[0] = crandom() * 4;
		p->vel[1] = crandom() * 4;
	}

	// Rafael snow pvs check
	p->snum = snum;
	p->link = qtrue;

}

void CG_ParticleSmoke(qhandle_t pshader, centity_t* cent)
{

	// using cent->density = enttime
	//       cent->frame = startfade
	cparticle_t* p;

	if (!pshader)
		CG_Printf("CG_ParticleSmoke == ZERO!\n");

	if (!free_particles)
		return;
	p = free_particles;
	free_particles = p->next;
	p->next = active_particles;
	active_particles = p;
	p->time = cg.time;

	p->endtime = cg.time + cent->currentState.time;
	p->startfade = cg.time + cent->currentState.time2;

	p->color = 0;
	p->alpha = 1.0;
	p->alphavel = 0;
	p->start = cent->currentState.origin[2];
	p->end = cent->currentState.origin2[2];
	p->pshader = pshader;
	p->rotate = qfalse;
	p->height = 8;
	p->width = 8;
	p->endheight = 32;
	p->endwidth = 32;
	p->type = P_SMOKE;

	VectorCopy(cent->currentState.origin, p->org);

	p->vel[0] = p->vel[1] = 0;
	p->accel[0] = p->accel[1] = p->accel[2] = 0;

	p->vel[2] = 5;

	if (cent->currentState.frame == 1)// reverse gravity
		p->vel[2] *= -1;

	p->roll = 8 + (crandom() * 4);
}


void CG_ParticleBulletDebris(vec3_t org, vec3_t vel, int duration)
{

	cparticle_t* p;

	if (!free_particles)
		return;
	p = free_particles;
	free_particles = p->next;
	p->next = active_particles;
	active_particles = p;
	p->time = cg.time;

	p->endtime = cg.time + duration;
	p->startfade = cg.time + duration / 2.0;

	p->color = EMISIVEFADE;
	p->alpha = 1.0;
	p->alphavel = 0;

	p->height = 0.5;
	p->width = 0.5;
	p->endheight = 0.5;
	p->endwidth = 0.5;

	p->pshader = cgs.media.tracerShader;

	p->type = P_SMOKE;

	VectorCopy(org, p->org);

	p->vel[0] = vel[0];
	p->vel[1] = vel[1];
	p->vel[2] = vel[2];

	p->accel[0] = 0;
	p->accel[1] = 0;
	p->accel[2] = -60;

	p->vel[2] += -20;

}

/*
======================
CG_ParticleExplosion
======================
*/

void CG_ParticleExplosion(char* animStr, vec3_t origin, vec3_t vel, int duration, int sizeStart, int sizeEnd)
{
	cparticle_t* p;
	int anim;

	if (animStr < (char*)10)
		CG_Error("CG_ParticleExplosion: animStr is probably an index rather than a string");

	// find the animation string
	for (anim = 0; shaderAnimNames[anim]; anim++)
	{
		if (!Q_stricmp(animStr, shaderAnimNames[anim]))
			break;
	}
	if (!shaderAnimNames[anim])
	{
		CG_Error("CG_ParticleExplosion: unknown animation string: %s\n", animStr);
		return;
	}

	if (!free_particles)
		return;
	p = free_particles;
	free_particles = p->next;
	p->next = active_particles;
	active_particles = p;
	p->time = cg.time;
	p->alpha = 0.5;
	p->alphavel = 0;

	if (duration < 0)
	{
		duration *= -1;
		p->roll = 0;
	}
	else
	{
		p->roll = crandom() * 179;
	}

	p->shaderAnim = anim;

	p->width = sizeStart;
	p->height = sizeStart * shaderAnimSTRatio[anim]; // for sprites that are stretch in either direction

	p->endheight = sizeEnd;
	p->endwidth = sizeEnd * shaderAnimSTRatio[anim];

	p->endtime = cg.time + duration;

	p->type = P_ANIM;

	VectorCopy(origin, p->org);
	VectorCopy(vel, p->vel);
	VectorClear(p->accel);

}

// Rafael Shrapnel
void CG_AddParticleShrapnel(localEntity_t* le)
{
	return;
}
// done.

int CG_NewParticleArea(int num)
{
	// const char *str;
	char* str;
	char* token;
	int type;
	vec3_t origin, origin2;
	int     i;
	float range = 0;
	int turb;
	int numparticles;
	int snum;

	str = (char*) CG_ConfigString(num);
	if (!str[0])
		return (0);

	// returns type 128 64 or 32
	token = COM_Parse(&str);
	type = atoi(token);

	if (type == 1)
		range = 128;
	else if (type == 2)
		range = 64;
	else if (type == 3)
		range = 32;
	else if (type == 0)
		range = 256;
	else if (type == 4)
		range = 8;
	else if (type == 5)
		range = 16;
	else if (type == 6)
		range = 32;
	else if (type == 7)
		range = 64;


	for (i = 0; i < 3; i++)
	{
		token = COM_Parse(&str);
		origin[i] = atof(token);
	}

	for (i = 0; i < 3; i++)
	{
		token = COM_Parse(&str);
		origin2[i] = atof(token);
	}

	token = COM_Parse(&str);
	numparticles = atoi(token);

	token = COM_Parse(&str);
	turb = atoi(token);

	token = COM_Parse(&str);
	snum = atoi(token);

	for (i = 0; i < numparticles; i++)
	{
		if (type >= 4)
			CG_ParticleBubble(cgs.media.waterBubbleShader, origin, origin2, turb, range, snum);
		else
			CG_ParticleSnow(cgs.media.waterBubbleShader, origin, origin2, turb, range, snum);
	}

	return (1);
}

void    CG_SnowLink(centity_t* cent, qboolean particleOn)
{
	cparticle_t*     p, * next;
	int id;

	id = cent->currentState.frame;

	for (p = active_particles ; p ; p = next)
	{
		next = p->next;

		if (p->type == P_WEATHER || p->type == P_WEATHER_TURBULENT)
		{
			if (p->snum == id)
			{
				if (particleOn)
					p->link = qtrue;
				else
					p->link = qfalse;
			}
		}

	}
}

void CG_ParticleImpactSmokePuff(qhandle_t pshader, vec3_t origin)
{
	cparticle_t* p;

	if (!pshader)
		CG_Printf("CG_ParticleImpactSmokePuff pshader == ZERO!\n");

	if (!free_particles)
		return;
	p = free_particles;
	free_particles = p->next;
	p->next = active_particles;
	active_particles = p;
	p->time = cg.time;
	p->alpha = 0.25;
	p->alphavel = 0;
	p->roll = crandom() * 179;

	p->pshader = pshader;

	p->startfade = cg.time + 100;

	p->width = rand() % 4 + 8;
	p->height = rand() % 4 + 8;

	p->endheight = p->height * 2;
	p->endwidth = p->width * 2;

	p->endtime = cg.time + 500;

	p->type = P_SMOKE_IMPACT;

	VectorCopy(origin, p->org);
	VectorSet(p->vel, 0, 0, 20);
	VectorSet(p->accel, 0, 0, 20);

	p->rotate = qtrue;
}

void CG_Particle_Bleed(qhandle_t pshader, vec3_t start, vec3_t dir, int fleshEntityNum, int duration)
{
	cparticle_t* p;

	if (!pshader)
		CG_Printf("CG_Particle_Bleed pshader == ZERO!\n");

	if (!free_particles)
		return;
	p = free_particles;
	free_particles = p->next;
	p->next = active_particles;
	active_particles = p;
	p->time = cg.time;
	p->alphavel = 0;
	p->roll = 0;

	p->pshader = pshader;

	p->endtime = cg.time + duration;

	if (fleshEntityNum)
		p->startfade = cg.time;
	else
		p->startfade = cg.time + 100;

	p->width = 4;
	p->height = 4;

	p->endheight = 4 + rand() % 3;
	p->endwidth = p->endheight;

	p->type = P_SMOKE;

	VectorCopy(start, p->org);
	p->vel[0] = 0;
	p->vel[1] = 0;
	p->vel[2] = -20;
	VectorClear(p->accel);

	p->rotate = qfalse;

	p->roll = rand() % 179;

	p->color = BLOODRED;
	p->alpha = 0.75;

}

void CG_Particle_OilParticle(qhandle_t pshader, centity_t* cent)
{
	cparticle_t* p;

	int         time;
	int         time2;
	float       ratio;

	float   duration = 1500;

	time = cg.time;
	time2 = cg.time + cent->currentState.time;

	ratio = (float)1 - ((float)time / (float)time2);

	if (!pshader)
		CG_Printf("CG_Particle_OilParticle == ZERO!\n");

	if (!free_particles)
		return;
	p = free_particles;
	free_particles = p->next;
	p->next = active_particles;
	active_particles = p;
	p->time = cg.time;
	p->alphavel = 0;
	p->roll = 0;

	p->pshader = pshader;

	p->endtime = cg.time + duration;

	p->startfade = p->endtime;

	p->width = 1;
	p->height = 3;

	p->endheight = 3;
	p->endwidth = 1;

	p->type = P_SMOKE;

	VectorCopy(cent->currentState.origin, p->org);

	p->vel[0] = (cent->currentState.origin2[0] * (16 * ratio));
	p->vel[1] = (cent->currentState.origin2[1] * (16 * ratio));
	p->vel[2] = (cent->currentState.origin2[2]);

	p->snum = 1.0f;

	VectorClear(p->accel);

	p->accel[2] = -20;

	p->rotate = qfalse;

	p->roll = rand() % 179;

	p->alpha = 0.75;

}


void CG_Particle_OilSlick(qhandle_t pshader, centity_t* cent)
{
	cparticle_t* p;

	if (!pshader)
		CG_Printf("CG_Particle_OilSlick == ZERO!\n");

	if (!free_particles)
		return;
	p = free_particles;
	free_particles = p->next;
	p->next = active_particles;
	active_particles = p;
	p->time = cg.time;

	if (cent->currentState.angles2[2])
		p->endtime = cg.time + cent->currentState.angles2[2];
	else
		p->endtime = cg.time + 60000;

	p->startfade = p->endtime;

	p->alphavel = 0;
	p->roll = 0;

	p->pshader = pshader;

	if (cent->currentState.angles2[0] || cent->currentState.angles2[1])
	{
		p->width = cent->currentState.angles2[0];
		p->height = cent->currentState.angles2[0];

		p->endheight = cent->currentState.angles2[1];
		p->endwidth = cent->currentState.angles2[1];
	}
	else
	{
		p->width = 8;
		p->height = 8;

		p->endheight = 16;
		p->endwidth = 16;
	}

	p->type = P_FLAT_SCALEUP;

	p->snum = 1.0;

	VectorCopy(cent->currentState.origin, p->org);

	p->org[2] += 0.55 + (crandom() * 0.5);

	p->vel[0] = 0;
	p->vel[1] = 0;
	p->vel[2] = 0;
	VectorClear(p->accel);

	p->rotate = qfalse;

	p->roll = rand() % 179;

	p->alpha = 0.75;

}

void CG_OilSlickRemove(centity_t* cent)
{
	cparticle_t*     p, * next;
	int             id;

	id = 1.0f;

	if (!id)
		CG_Printf("CG_OilSlickRevove NULL id\n");

	for (p = active_particles ; p ; p = next)
	{
		next = p->next;

		if (p->type == P_FLAT_SCALEUP)
		{
			if (p->snum == id)
			{
				p->endtime = cg.time + 100;
				p->startfade = p->endtime;
				p->type = P_FLAT_SCALEUP_FADE;

			}
		}

	}
}

qboolean ValidBloodPool(vec3_t start)
{
#define EXTRUDE_DIST    0.5

	vec3_t  angles;
	vec3_t  right, up;
	vec3_t  this_pos, x_pos, center_pos, end_pos;
	float   x, y;
	float   fwidth, fheight;
	trace_t trace;
	vec3_t  normal;

	fwidth = 16;
	fheight = 16;

	VectorSet(normal, 0, 0, 1);

	vectoangles(normal, angles);
	AngleVectors(angles, NULL, right, up);

	VectorMA(start, EXTRUDE_DIST, normal, center_pos);

	for (x = -fwidth / 2; x < fwidth; x += fwidth)
	{
		VectorMA(center_pos, x, right, x_pos);

		for (y = -fheight / 2; y < fheight; y += fheight)
		{
			VectorMA(x_pos, y, up, this_pos);
			VectorMA(this_pos, -EXTRUDE_DIST * 2, normal, end_pos);

			CG_Trace(&trace, this_pos, NULL, NULL, end_pos, -1, CONTENTS_SOLID);


			if (trace.entityNum < (MAX_ENTITIES - 1)) // may only land on world
				return qfalse;

			if (!(!trace.startsolid && trace.fraction < 1))
				return qfalse;

		}
	}

	return qtrue;
}

void CG_BloodPool(localEntity_t* le, qhandle_t pshader, trace_t* tr)
{
	cparticle_t* p;
	qboolean    legit;
	vec3_t      start;
	float       rndSize;

	if (!pshader)
		CG_Printf("CG_BloodPool pshader == ZERO!\n");

	if (!free_particles)
		return;

	VectorCopy(tr->endpos, start);
	legit = ValidBloodPool(start);

	if (!legit)
		return;

	p = free_particles;
	free_particles = p->next;
	p->next = active_particles;
	active_particles = p;
	p->time = cg.time;

	p->endtime = cg.time + 3000;
	p->startfade = p->endtime;

	p->alphavel = 0;
	p->roll = 0;

	p->pshader = pshader;

	rndSize = 0.4 + random() * 0.6;

	p->width = 8 * rndSize;
	p->height = 8 * rndSize;

	p->endheight = 16 * rndSize;
	p->endwidth = 16 * rndSize;

	p->type = P_FLAT_SCALEUP;

	VectorCopy(start, p->org);

	p->vel[0] = 0;
	p->vel[1] = 0;
	p->vel[2] = 0;
	VectorClear(p->accel);

	p->rotate = qfalse;

	p->roll = rand() % 179;

	p->alpha = 0.75;

	p->color = BLOODRED;
}

#define NORMALSIZE  16
#define LARGESIZE   32

void CG_ParticleBloodCloud(centity_t* cent, vec3_t origin, vec3_t dir)
{
	float   length;
	float   dist;
	float   crittersize;
	vec3_t  angles, forward;
	vec3_t  point;
	cparticle_t* p;
	int     i;

	dist = 0;

	length = VectorLength(dir);
	vectoangles(dir, angles);
	AngleVectors(angles, forward, NULL, NULL);

	crittersize = LARGESIZE;

	if (length)
		dist = length / crittersize;

	if (dist < 1)
		dist = 1;

	VectorCopy(origin, point);

	for (i = 0; i < dist; i++)
	{
		VectorMA(point, crittersize, forward, point);

		if (!free_particles)
			return;

		p = free_particles;
		free_particles = p->next;
		p->next = active_particles;
		active_particles = p;

		p->time = cg.time;
		p->alphavel = 0;
		p->roll = 0;

		p->pshader = cgs.media.smokePuffShader;

		p->endtime = cg.time + 350 + (crandom() * 100);

		p->startfade = cg.time;

		p->width = LARGESIZE;
		p->height = LARGESIZE;
		p->endheight = LARGESIZE;
		p->endwidth = LARGESIZE;

		p->type = P_SMOKE;

		VectorCopy(origin, p->org);

		p->vel[0] = 0;
		p->vel[1] = 0;
		p->vel[2] = -1;

		VectorClear(p->accel);

		p->rotate = qfalse;

		p->roll = rand() % 179;

		p->color = BLOODRED;

		p->alpha = 0.75;

	}


}

void CG_ParticleSparks(vec3_t org, vec3_t vel, int duration, float x, float y, float speed)
{
	cparticle_t* p;

	if (!free_particles)
		return;
	p = free_particles;
	free_particles = p->next;
	p->next = active_particles;
	active_particles = p;
	p->time = cg.time;

	p->endtime = cg.time + duration;
	p->startfade = (float)cg.time + (float)duration / 2.0f;

	p->color = EMISIVEFADE;
	p->alpha = 0.4f;
	p->alphavel = 0;

	p->height = 0.5;
	p->width = 0.5;
	p->endheight = 0.5;
	p->endwidth = 0.5;

	p->pshader = cgs.media.tracerShader;

	p->type = P_SMOKE;

	VectorCopy(org, p->org);

	p->org[0] += (crandom() * x);
	p->org[1] += (crandom() * y);

	p->vel[0] = vel[0];
	p->vel[1] = vel[1];
	p->vel[2] = vel[2];


	p->vel[0] += (crandom() * 4);
	p->vel[1] += (crandom() * 4);
	p->vel[2] += (20 + (crandom() * 10)) * speed;

	p->accel[0] = crandom() * 4;
	p->accel[1] = crandom() * 4;
	p->accel[2] = 0;

}

void CG_ParticleDust(centity_t* cent, vec3_t origin, vec3_t dir)
{
	float   length;
	float   dist;
	float   crittersize;
	vec3_t  angles, forward;
	vec3_t  point;
	cparticle_t* p;
	int     i;

	dist = 0;

	VectorNegate(dir, dir);
	length = VectorLength(dir);
	vectoangles(dir, angles);
	AngleVectors(angles, forward, NULL, NULL);

	crittersize = LARGESIZE;

	if (length)
		dist = length / crittersize;

	if (dist < 1)
		dist = 1;

	VectorCopy(origin, point);

	for (i = 0; i < dist; i++)
	{
		VectorMA(point, crittersize, forward, point);

		if (!free_particles)
			return;

		p = free_particles;
		free_particles = p->next;
		p->next = active_particles;
		active_particles = p;

		p->time = cg.time;
		p->alphavel = 0;
		p->roll = 0;

		p->pshader = cgs.media.smokePuffShader;

		// RF, stay around for long enough to expand and dissipate naturally
		if (length)
			p->endtime = cg.time + 4500 + (crandom() * 3500);
		else
			p->endtime = cg.time + 750 + (crandom() * 500);

		p->startfade = cg.time;

		p->width = LARGESIZE;
		p->height = LARGESIZE;

		// RF, expand while falling
		p->endheight = LARGESIZE * 3.0;
		p->endwidth = LARGESIZE * 3.0;

		if (!length)
		{
			p->width *= 0.2f;
			p->height *= 0.2f;

			p->endheight = NORMALSIZE;
			p->endwidth = NORMALSIZE;
		}

		p->type = P_SMOKE;

		VectorCopy(point, p->org);

		p->vel[0] = crandom() * 6;
		p->vel[1] = crandom() * 6;
		p->vel[2] = random() * 20;

		// RF, add some gravity/randomness
		p->accel[0] = crandom() * 3;
		p->accel[1] = crandom() * 3;
		p->accel[2] = -PARTICLE_GRAVITY * 0.4;

		VectorClear(p->accel);

		p->rotate = qfalse;

		p->roll = rand() % 179;

		p->alpha = 0.75;

	}


}

void CG_ParticleMisc(qhandle_t pshader, vec3_t origin, int size, int duration, float alpha)
{
	cparticle_t* p;

	if (!pshader)
		CG_Printf("CG_ParticleImpactSmokePuff pshader == ZERO!\n");

	if (!free_particles)
		return;

	p = free_particles;
	free_particles = p->next;
	p->next = active_particles;
	active_particles = p;
	p->time = cg.time;
	p->alpha = 1.0;
	p->alphavel = 0;
	p->roll = rand() % 179;

	p->pshader = pshader;

	if (duration > 0)
		p->endtime = cg.time + duration;
	else
		p->endtime = duration;

	p->startfade = cg.time;

	p->width = size;
	p->height = size;

	p->endheight = size;
	p->endwidth = size;

	p->type = P_SPRITE;

	VectorCopy(origin, p->org);

	p->rotate = qfalse;
}
