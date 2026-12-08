/*
 * CGaz probe: the acceleration inputs of the last PmoveSingle, written by
 * every movement code (OSP, OSDF, QL) right where it accelerates. cgame
 * reads it after predicting the latest command and draws the strafe zones
 * from it, so the HUD follows the physics actually used by prediction.
 * Plain floats only: also included by the QL pmove with its own headers.
 */
#ifndef BG_CGAZPROBE_H
#define BG_CGAZPROBE_H

typedef struct
{
	int   valid;          /* set by an Accelerate of this PmoveSingle */
	int   accelSet;       /* move code already chose accel/accelBack */
	int   walking;        /* ground move */
	float frametime;
	float wishspeed;      /* after all clamps */
	float accel;          /* accel coefficient when dot(vel, wishdir) >= 0 */
	float accelBack;      /* when dot(vel, wishdir) < 0 (CPM air stop), else = accel */
	float slickGravity;   /* gravity * frametime on slick / knockback ground, else 0 */
	float wishdir[3];
	float velPre[3];      /* velocity at the start of PmoveSingle */
	float velFric[3];     /* velocity entering Accelerate (after friction) */
} bgCgazProbe_t;

extern bgCgazProbe_t bg_cgazProbe;

/* start of every PmoveSingle */
#define BG_CGAZ_PROBE_RESET() (bg_cgazProbe.valid = 0, bg_cgazProbe.accelSet = 0)

/* move code picks both coefficients before calling Accelerate */
#define BG_CGAZ_PROBE_ACCEL(fwd, back) (bg_cgazProbe.accelSet = 1, bg_cgazProbe.accel = (fwd), bg_cgazProbe.accelBack = (back))

/* inside Accelerate, before velocity changes */
#define BG_CGAZ_PROBE_STORE(wdir, wspeed, acc, ftime, vel, prevVel, isWalking, slickG) do { \
	bg_cgazProbe.valid = 1; \
	bg_cgazProbe.walking = (isWalking); \
	bg_cgazProbe.slickGravity = (slickG); \
	bg_cgazProbe.frametime = (ftime); \
	bg_cgazProbe.wishspeed = (wspeed); \
	if (!bg_cgazProbe.accelSet) { bg_cgazProbe.accel = (acc); bg_cgazProbe.accelBack = (acc); } \
	bg_cgazProbe.wishdir[0] = (wdir)[0]; bg_cgazProbe.wishdir[1] = (wdir)[1]; bg_cgazProbe.wishdir[2] = (wdir)[2]; \
	bg_cgazProbe.velFric[0] = (vel)[0]; bg_cgazProbe.velFric[1] = (vel)[1]; bg_cgazProbe.velFric[2] = (vel)[2]; \
	bg_cgazProbe.velPre[0] = (prevVel)[0]; bg_cgazProbe.velPre[1] = (prevVel)[1]; bg_cgazProbe.velPre[2] = (prevVel)[2]; \
} while (0)

/* slickG argument for move code with the usual pm / pml globals */
#define BG_CGAZ_SLICKG() ((pml.walking && ((pml.groundTrace.surfaceFlags & SURF_SLICK) || (pm->ps->pm_flags & PMF_TIME_KNOCKBACK))) \
	? pm->ps->gravity * pml.frametime : 0.0f)

/* the usual store from an Accelerate(wishdir, wishspeed, accel) with pm / pml globals */
#define BG_CGAZ_PROBE_STORE_PM(wdir, wspeed, acc) \
	BG_CGAZ_PROBE_STORE(wdir, wspeed, acc, pml.frametime, pm->ps->velocity, pml.previous_velocity, pml.walking, BG_CGAZ_SLICKG())

#endif
