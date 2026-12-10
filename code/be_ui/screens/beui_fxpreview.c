/*
===========================================================================
beui_fxpreview.c - weapon effect preview of the player screen

First person view in the model box with the look the game would give:
  lightning  the gun as cg_drawGun / cg_gunPos / cg_gunX/Y/Z place it, the
             beam from its muzzle (cg_altLightning type, beam color)
  railgun    a shot every two seconds, the trail as CG_RailTrail draws it
             (cg_altRail 0..5, rings, spirals, tubes, cg_railTrailTime)
  plasma     bolts from the gun (cg_altPlasma, plasma color)
  grenades   a grenade turning in the middle (cg_altGrenades, color)

The UI cannot call cgame, so the drawing below follows the cgame code
(cg_weapons.c, cg_localents.c, cg_ents.c) with its own small list of
fading entities in place of the cgame local entities.
===========================================================================
*/

#include "../beui_local.h"

#define FX_LE_MAX        1024
#define FX_RAIL_PERIOD   2000     /* ms between two rail shots */
#define FX_PLASMA_PERIOD 200      /* ms between two plasma bolts (half the game rate) */
#define FX_PLASMA_SPEED  1000.0f   /* half the game speed, easier to see */
#define FX_PLASMA_LIFE   1000
#define FX_LG_RANGE      600.0f   /* the beam hits a wall this far */
#define FX_RAIL_RANGE    1200.0f
#define FX_RAIL_RANGE_SPIRAL 300.0f
#define FX_ALT_SHADERS   16       /* MAX_ALT_SHADERS of cgame */
#define FX_RAILSPIRALS   10       /* NUM_RAILSPIRALSHADERS of cgame */

/* cg_drawGun bits */
#define FX_GUN_NO_MOVE   2

typedef enum
{
	FXLE_FREE,
	FXLE_FADE_RGB,          /* LE_FADE_RGB */
	FXLE_FADE_RGB_SIN,      /* LE_FADE_RGB_SIN */
	FXLE_MOVE_SCALE_FADE,   /* LE_MOVE_SCALE_FADE */
	FXLE_RAILTUBE,          /* LE_RAILTUBE */
	FXLE_RAIL_EFFECT,       /* LE_RAIL_EFFECT */
	FXLE_SPRITE_MOVE        /* plasma bolt: moves, no fade */
} fxLeType_t;

#define FXLEF_FADE_RGB        1
#define FXLEF_MOVE_OLDORIGIN  2

typedef struct
{
	int     type;
	vec3_t  base;     /* linear move: base + delta * seconds */
	vec3_t  delta;
	vec3_t  base2;    /* FXLEF_MOVE_OLDORIGIN */
	vec3_t  delta2;
	int     flags;
} fxMove_t;

typedef struct
{
	fxLeType_t  type;
	int         startTime;
	int         endTime;
	float       lifeRate;
	vec4_t      color;
	int         slot;     /* FXC_*: color taken again every frame (live while picking) */
	fxMove_t    pos;
	refEntity_t re;
} fxLe_t;

#define FXC_NONE    0
#define FXC_CORE    1     /* rail core */
#define FXC_RINGS   2     /* rail rings / spiral */
#define FXC_PLASMA  3     /* plasma bolt sprite */

/* colors of this frame for the slots */
static vec3_t   fx_colCore;
static vec3_t   fx_colRings;
static vec3_t   fx_colPlasma;
static qboolean fx_hasPlasma;

static fxLe_t fx_le[FX_LE_MAX];
static void  FX_SetRGBA(refEntity_t* re, const vec3_t c);
static int    fx_kind;
static int    fx_side;
static int    fx_nextShot;
static int    fx_lastShot;

/* --------------------------------------------------------------------- */
/* fading entities                                                       */
/* --------------------------------------------------------------------- */

static fxLe_t* FX_Alloc(fxLeType_t type, int life)
{
	int i;

	for (i = 0; i < FX_LE_MAX; i++)
	{
		if (fx_le[i].type == FXLE_FREE)
		{
			fxLe_t* le = &fx_le[i];

			memset(le, 0, sizeof(*le));
			le->type = type;
			le->startTime = uis.realtime;
			le->endTime = uis.realtime + (life > 1 ? life : 1);
			le->lifeRate = 1.0f / (float)(le->endTime - le->startTime);
			le->re.shaderTime = uis.realtime / 1000.0f;
			AxisClear(le->re.axis);
			return le;
		}
	}
	return NULL;
}

static void FX_Clear(void)
{
	memset(fx_le, 0, sizeof(fx_le));
}

static void FX_Eval(const vec3_t base, const vec3_t delta, int startTime, vec3_t out)
{
	VectorMA(base, (uis.realtime - startTime) * 0.001f, delta, out);
}

static void FX_SetRGBA(refEntity_t* re, const vec3_t c)
{
	re->shaderRGBA[0] = (byte)(c[0] * 255.0f);
	re->shaderRGBA[1] = (byte)(c[1] * 255.0f);
	re->shaderRGBA[2] = (byte)(c[2] * 255.0f);
	re->shaderRGBA[3] = 255;
}

static void FX_ColorScaled(fxLe_t* le, const vec3_t c, float s)
{
	le->color[0] = c[0] * s;
	le->color[1] = c[1] * s;
	le->color[2] = c[2] * s;
	le->color[3] = 1.0f;
}

static float FX_RingsRadius(void)
{
	return trap_Cvar_VariableValue("cg_railRingsRadius");
}

/* CG_AddRailEffect: the cg_altRail 1 spiral, built every frame */
static void FX_AddRailEffect(fxLe_t* le)
{
	refEntity_t particle;
	vec3_t      forward, right, up, pos, oldpos, move, vec;
	float       c, len, radius, spacing, fade, ringsRadius;
	int         step, maxStep, i, timeDeg;

	ringsRadius = FX_RingsRadius();
	if (ringsRadius <= 0.0f)
	{
		return;
	}
	c = (le->endTime - uis.realtime) * le->lifeRate;
	if (c <= 0.0f)
	{
		return;
	}
	fade = c;
	c *= 255.0f;

	VectorCopy(le->re.origin, move);
	VectorSubtract(le->re.oldorigin, le->re.origin, vec);
	VectorCopy(vec, forward);
	VectorNormalize(forward);
	PerpendicularVector(right, forward);
	CrossProduct(forward, right, up);
	len = VectorNormalize(vec);
	if (len <= 0.0f)
	{
		return;
	}

	spacing = 16.0f;
	maxStep = (int)(len / spacing);
	if (maxStep > 64)
	{
		spacing = len / 64.0f;
		maxStep = 64;
	}
	VectorScale(vec, spacing, vec);

	memset(&particle, 0, sizeof(particle));
	particle.reType = RT_RAIL_CORE;
	particle.customShader = trap_R_RegisterShaderNoMip("railCore");
	particle.shaderRGBA[0] = (byte)(le->color[0] / 0.75f * 255.0f * fade);
	particle.shaderRGBA[1] = (byte)(le->color[1] / 0.75f * 255.0f * fade);
	particle.shaderRGBA[2] = (byte)(le->color[2] / 0.75f * 255.0f * fade);
	particle.shaderRGBA[3] = (byte)(c * le->color[3]);
	AxisClear(particle.axis);

	VectorCopy(move, oldpos);
	timeDeg = uis.realtime % 360;
	for (step = 0; step < maxStep; step++)
	{
		float a;
		float k;

		i = (int)(step * spacing);
		k = (float)i / len;
		if (k > 1.0f)
		{
			k = 1.0f;
		}
		radius = ringsRadius * sin(k * M_PI) * fade;
		a = DEG2RAD(2.0f * (float)(i - timeDeg));

		VectorScale(right, cos(a), pos);
		VectorMA(pos, sin(a), up, pos);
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

static void FX_AddEntities(void)
{
	int i;

	for (i = 0; i < FX_LE_MAX; i++)
	{
		fxLe_t*      le = &fx_le[i];
		refEntity_t* re = &le->re;
		float        c;

		if (le->type == FXLE_FREE)
		{
			continue;
		}
		if (uis.realtime >= le->endTime || uis.realtime < le->startTime)
		{
			le->type = FXLE_FREE;
			continue;
		}

		/* the color as it is now: a color being picked shows at once, not on the next shot */
		if (le->slot == FXC_CORE || le->slot == FXC_RINGS)
		{
			const float* c = le->slot == FXC_CORE ? fx_colCore : fx_colRings;

			VectorScale(c, 0.75f, le->color);
			re->shaderRGBA[0] = (byte)(c[0] * 255.0f);
			re->shaderRGBA[1] = (byte)(c[1] * 255.0f);
			re->shaderRGBA[2] = (byte)(c[2] * 255.0f);
		}
		else if (le->slot == FXC_PLASMA && fx_hasPlasma)
		{
			FX_SetRGBA(re, fx_colPlasma);
		}

		switch (le->type)
		{
			case FXLE_FADE_RGB:
				c = (le->endTime - uis.realtime) * le->lifeRate * 255.0f;
				re->shaderRGBA[0] = (byte)(le->color[0] * c);
				re->shaderRGBA[1] = (byte)(le->color[1] * c);
				re->shaderRGBA[2] = (byte)(le->color[2] * c);
				re->shaderRGBA[3] = (byte)(le->color[3] * c);
				trap_R_AddRefEntityToScene(re);
				break;

			case FXLE_FADE_RGB_SIN:
				c = 1.0f - (float)(le->endTime - uis.realtime) / (float)(le->endTime - le->startTime);
				c = (cos(c * M_PI) + 1.0f) * 0.5f * 255.0f;
				re->shaderRGBA[0] = (byte)(le->color[0] * c);
				re->shaderRGBA[1] = (byte)(le->color[1] * c);
				re->shaderRGBA[2] = (byte)(le->color[2] * c);
				re->shaderRGBA[3] = (byte)(le->color[3] * c);
				trap_R_AddRefEntityToScene(re);
				break;

			case FXLE_MOVE_SCALE_FADE:
				c = (le->endTime - uis.realtime) * le->lifeRate;
				re->shaderRGBA[3] = (byte)(255.0f * c * le->color[3]);
				if (le->pos.flags & FXLEF_FADE_RGB)
				{
					re->shaderRGBA[0] = (byte)(255.0f * c * le->color[0]);
					re->shaderRGBA[1] = (byte)(255.0f * c * le->color[1]);
					re->shaderRGBA[2] = (byte)(255.0f * c * le->color[2]);
				}
				FX_Eval(le->pos.base, le->pos.delta, le->startTime, re->origin);
				if (le->pos.flags & FXLEF_MOVE_OLDORIGIN)
				{
					FX_Eval(le->pos.base2, le->pos.delta2, le->startTime, re->oldorigin);
				}
				trap_R_AddRefEntityToScene(re);
				break;

			case FXLE_RAILTUBE:
			{
				float f = (le->endTime - uis.realtime) * le->lifeRate;
				float d;

				c = f * 255.0f;
				re->shaderRGBA[0] = (byte)(le->color[0] * c);
				re->shaderRGBA[1] = (byte)(le->color[1] * c);
				re->shaderRGBA[2] = (byte)(le->color[2] * c);
				re->shaderRGBA[3] = (byte)(le->color[3] * c);
				VectorNormalize(re->axis[1]);
				VectorNormalize(re->axis[2]);
				d = (1.0f - f) * 12.0f + FX_RingsRadius() * 2.0f;
				VectorScale(re->axis[1], d, re->axis[1]);
				VectorScale(re->axis[2], d, re->axis[2]);
				trap_R_AddRefEntityToScene(re);
				break;
			}

			case FXLE_RAIL_EFFECT:
				FX_AddRailEffect(le);
				break;

			case FXLE_SPRITE_MOVE:
				FX_Eval(le->pos.base, le->pos.delta, le->startTime, re->origin);
				VectorCopy(re->origin, re->oldorigin);
				trap_R_AddRefEntityToScene(re);
				break;

			default:
				break;
		}
	}
}

/* --------------------------------------------------------------------- */
/* colors of the side                                                    */
/* --------------------------------------------------------------------- */

static qboolean FX_BE(void)
{
	return trap_Cvar_VariableValue("be_enabled") != 0.0f ? qtrue : qfalse;
}

/* the color open in the picker (BEUI_FxPreviewLive) */
static char     fx_liveCvar[MAX_CVAR_VALUE_STRING];
static int      fx_livePart;
static vec3_t   fx_liveColor;

void BEUI_FxPreviewLive(const char* cvar, int part, const vec4_t color)
{
	if (!cvar || !color)
	{
		fx_liveCvar[0] = 0;
		return;
	}
	Q_strncpyz(fx_liveCvar, cvar, sizeof(fx_liveCvar));
	fx_livePart = part;
	VectorCopy(color, fx_liveColor);
}

static qboolean FX_Live(const char* cvar, int part, vec4_t out)
{
	if (!fx_liveCvar[0] || fx_livePart != part || Q_stricmp(cvar, fx_liveCvar))
	{
		return qfalse;
	}
	VectorCopy(fx_liveColor, out);
	out[3] = 1.0f;
	return qtrue;
}

/* cvar color, or the one being picked for it */
static qboolean FX_ColorCvar(const char* cvar, vec4_t out)
{
	return FX_Live(cvar, -1, out) || BEUI_PreviewColorCvar(cvar, out);
}

static qboolean FX_ColorPart(const char* cvar, int part, vec4_t out)
{
	char dummy[64];

	return FX_Live(cvar, part, out) || BEUI_ColorPartGet(cvar, 2, part, out, dummy, sizeof(dummy));
}

static qboolean FX_CvarSet(const char* cvar)
{
	char v[MAX_CVAR_VALUE_STRING];

	trap_Cvar_VariableStringBuffer(cvar, v, sizeof(v));
	return v[0] ? qtrue : qfalse;
}

/* rail core / rings; empty cvar: as cgame, your color1 / color2, others white */
static void FX_RailColors(int side, vec3_t core, vec3_t rings)
{
	static const char* const cvars[BEUI_FX_SIDES] = { "cg_playerRailColors", "cg_teamRailColors", "cg_enemyRailColors" };
	vec4_t c;

	VectorSet(core, 1.0f, 1.0f, 1.0f);
	VectorSet(rings, 1.0f, 1.0f, 1.0f);
	if (side == BEUI_FX_YOU)
	{
		vec4_t ownCore;
		vec4_t ownRings;

		BEUI_OwnRailColors(ownCore, ownRings);
		VectorCopy(ownCore, core);
		VectorCopy(ownRings, rings);
	}
	if (FX_ColorPart(cvars[side], 0, c)) VectorCopy(c, core);
	if (FX_ColorPart(cvars[side], 1, c)) VectorCopy(c, rings);
}

/* CG_LightningColorsFromCvars: own color, team / enemy color, else your own for the others */
static qboolean FX_LightningColor(int side, vec3_t out)
{
	vec4_t c;

	if (!FX_BE())
	{
		return qfalse;
	}
	if (side == BEUI_FX_TEAM && FX_ColorCvar("cg_teamLightningColor", c))
	{
		VectorCopy(c, out);
		return qtrue;
	}
	if (side == BEUI_FX_ENEMY && FX_ColorCvar("cg_enemyLightningColor", c))
	{
		VectorCopy(c, out);
		return qtrue;
	}
	if (FX_ColorCvar("cg_altLightningColor", c))
	{
		VectorCopy(c, out);
		return qtrue;
	}
	return qfalse;
}

static int FX_LightningType(int side)
{
	const char* cvar = side == BEUI_FX_TEAM ? "cg_teamAltLightning" : side == BEUI_FX_ENEMY ? "cg_enemyAltLightning" : NULL;
	int         t;

	t = (cvar && FX_CvarSet(cvar)) ? (int)trap_Cvar_VariableValue(cvar) : (int)trap_Cvar_VariableValue("cg_altLightning");
	if (t < 0 || t >= FX_ALT_SHADERS)
	{
		t = 0;
	}
	return t;
}

/* the beam shaders as CG_RegisterWeapon names them; missing ones fall back to type 0 */
static qhandle_t FX_LightningShader(int type, qboolean colored)
{
	qboolean    nomip = ((int)trap_Cvar_VariableValue("cg_nomip") & 1) ? qtrue : qfalse;
	const char* pre = colored ? "enemyLightningBolt" : "lightningBolt";
	qhandle_t   h = 0;

	if (type == 1)
	{
		if (nomip) h = trap_R_RegisterShaderNoMip(va("%sNoPicMip", pre));
		if (!h) h = trap_R_RegisterShaderNoMip(pre);
	}
	else if (type > 1)
	{
		if (nomip) h = trap_R_RegisterShaderNoMip(va("%sNewNoPicMip%i", pre, type));
		if (!h) h = trap_R_RegisterShaderNoMip(va("%sNew%i", pre, type));
	}
	if (!h)
	{
		if (nomip) h = trap_R_RegisterShaderNoMip(va("%sNewNoPicMip", pre));
		if (!h) h = trap_R_RegisterShaderNoMip(va("%sNew", pre));
	}
	return h;
}

/* you and team share cg_plasmaColor / cg_altGrenadesColor, enemies have their own */
static qboolean FX_SideColor(int side, const char* own, const char* enemy, vec3_t out)
{
	vec4_t c;

	if (!FX_ColorCvar(side == BEUI_FX_ENEMY ? enemy : own, c))
	{
		return qfalse;
	}
	VectorCopy(c, out);
	return qtrue;
}

/* --------------------------------------------------------------------- */
/* the gun                                                               */
/* --------------------------------------------------------------------- */

typedef struct
{
	qhandle_t hands;
	qhandle_t weapon;
	float     offsetY;   /* gunOffsetY of CG_AddPlayerWeapon */
} fxGun_t;

static void FX_GunModels(int kind, fxGun_t* g)
{
	const char* name = kind == BEUI_FX_RAIL ? "railgun/railgun" :
	                   kind == BEUI_FX_PLASMA ? "plasma/plasma" : "lightning/lightning";

	g->weapon = trap_R_RegisterModel(va("models/weapons2/%s.md3", name));
	g->hands = trap_R_RegisterModel(va("models/weapons2/%s_hand.md3", name));
	g->offsetY = kind == BEUI_FX_RAIL ? 0.45f : kind == BEUI_FX_LG ? 0.425f : 0.0f;
}

/*
CG_AddViewWeaponFor + CG_AddPlayerWeapon: hand at the view (cg_gunX/Y/Z, idle
drift unless cg_drawGun 2), gun on tag_weapon moved by cg_gunPos, muzzle on
tag_flash. Adds the gun when draw is set; returns the muzzle point.
*/
static qboolean FX_Gun(int kind, const vec3_t vieworg, vec3_t viewaxis[3], qboolean draw,
                       const byte* gunRGBA, vec3_t muzzle, vec3_t handUp)
{
	fxGun_t       g;
	refEntity_t   hand;
	refEntity_t   gun;
	orientation_t lerped;
	vec3_t        angles;
	int           drawGun = (int)trap_Cvar_VariableValue("cg_drawGun");
	int           gunPos = (int)trap_Cvar_VariableValue("cg_gunPos");
	float         fov = trap_Cvar_VariableValue("cg_fov");
	float         fovOffset = fov > 90.0f ? -0.2f * (fov - 90.0f) : 0.0f;
	int           i;

	FX_GunModels(kind, &g);
	if (!g.hands || !g.weapon)
	{
		return qfalse;
	}

	memset(&hand, 0, sizeof(hand));
	VectorCopy(vieworg, hand.origin);
	VectorClear(angles);
	if (!(drawGun & FX_GUN_NO_MOVE))
	{
		/* CG_CalculateWeaponPosition, standing still: the idle drift */
		float s = 40.0f * sin(uis.realtime * 0.001f) * 0.01f;

		angles[ROLL] += s;
		angles[YAW] += s;
		angles[PITCH] += s;
	}
	VectorMA(hand.origin, trap_Cvar_VariableValue("cg_gunX"), viewaxis[0], hand.origin);
	VectorMA(hand.origin, trap_Cvar_VariableValue("cg_gunY"), viewaxis[1], hand.origin);
	VectorMA(hand.origin, trap_Cvar_VariableValue("cg_gunZ") + fovOffset, viewaxis[2], hand.origin);
	AnglesToAxis(angles, hand.axis);
	hand.hModel = g.hands;
	VectorCopy(hand.axis[2], handUp);

	memset(&gun, 0, sizeof(gun));
	trap_CM_LerpTag(&lerped, g.hands, 0, 0, 1.0f, "tag_weapon");
	VectorCopy(hand.origin, gun.origin);
	VectorMA(gun.origin, lerped.origin[0], hand.axis[0], gun.origin);
	VectorMA(gun.origin, g.offsetY, hand.axis[1], gun.origin);
	if (gunPos == 2)
	{
		VectorMA(gun.origin, -lerped.origin[1], hand.axis[1], gun.origin);
	}
	else if (gunPos != 3)
	{
		VectorMA(gun.origin, lerped.origin[1], hand.axis[1], gun.origin);
	}
	VectorMA(gun.origin, lerped.origin[2], hand.axis[2], gun.origin);
	MatrixMultiply(lerped.axis, hand.axis, gun.axis);
	gun.hModel = g.weapon;
	gun.renderfx = RF_DEPTHHACK | RF_FIRST_PERSON | RF_MINLIGHT;
	for (i = 0; i < 4; i++)
	{
		gun.shaderRGBA[i] = gunRGBA ? gunRGBA[i] : 255;
	}

	/* muzzle: tag_flash of the gun */
	trap_CM_LerpTag(&lerped, g.weapon, 0, 0, 1.0f, "tag_flash");
	VectorCopy(gun.origin, muzzle);
	for (i = 0; i < 3; i++)
	{
		VectorMA(muzzle, lerped.origin[i], gun.axis[i], muzzle);
	}

	if (draw && drawGun)
	{
		trap_R_AddRefEntityToScene(&gun);
	}
	return qtrue;
}

/* --------------------------------------------------------------------- */
/* rail trail (CG_RailTrail)                                             */
/* --------------------------------------------------------------------- */

static qhandle_t FX_RingsShader(void)
{
	qhandle_t h = 0;

	if ((int)trap_Cvar_VariableValue("cg_nomip") & 0x20)
	{
		h = trap_R_RegisterShaderNoMip("railDiscNoPicMip");
	}
	return h ? h : trap_R_RegisterShaderNoMip("railDisc");
}

/* rings around the beam (CG_RailSpiral and the cg_altRail 0 rings) */
static void FX_RailRings(const vec3_t start, const vec3_t end, const vec3_t rings, qboolean oldStyle)
{
	vec3_t axis[36], move, move2, vec, temp;
	float  len, size, radius;
	int    i, j, skip, spacing, rotation;
	qboolean staticRings;

	size = trap_Cvar_VariableValue("cg_railRingsSize");
	if (size <= 0.0f)
	{
		return;
	}
	spacing = (int)trap_Cvar_VariableValue("cg_railRingsSpacing");
	if (spacing <= 0)
	{
		spacing = 5;
	}
	rotation = (int)trap_Cvar_VariableValue("cg_railRingsRotation");
	radius = FX_RingsRadius();
	staticRings = trap_Cvar_VariableValue("cg_railStaticRings") != 0.0f ? qtrue : qfalse;

	VectorCopy(start, move);
	VectorSubtract(end, start, vec);
	len = VectorNormalize(vec);
	PerpendicularVector(temp, vec);
	for (i = 0; i < 36; i++)
	{
		RotatePointAroundVector(axis[i], vec, temp, i * 10);
	}
	VectorMA(move, 20, vec, move);
	VectorScale(vec, (float)spacing, vec);

	skip = -1;
	j = 18;
	for (i = 0; i < len; i += spacing)
	{
		if (i != skip)
		{
			fxLe_t* le;

			skip = i + spacing;
			le = FX_Alloc(FXLE_MOVE_SCALE_FADE, (i >> 1) + 600);
			if (!le)
			{
				return;
			}
			le->re.reType = RT_SPRITE;
			le->re.radius = size;
			le->re.customShader = FX_RingsShader();
			FX_SetRGBA(&le->re, rings);
			FX_ColorScaled(le, rings, 0.75f); le->slot = FXC_RINGS;
			if (rotation)
			{
				VectorMA(move, radius, axis[j], move2);
				VectorCopy(move2, le->pos.base);
			}
			else
			{
				VectorCopy(move, le->pos.base);
			}
			/* cg_altRail 0 rings drift outwards unless static; the spiral rings drift when they turn */
			if (oldStyle ? !staticRings : rotation != 0)
			{
				VectorScale(axis[j], oldStyle ? 6.0f : 4.0f, le->pos.delta);
			}
		}
		VectorAdd(move, vec, move);
		if (rotation)
		{
			j = (j + rotation + 36) % 36;
		}
	}
}

/* CG_RailSpiral2: lightning segments */
static void FX_RailSpiral2(const vec3_t start, const vec3_t end, const vec3_t rings, qboolean beefy)
{
	vec3_t axis[36], move, move2, vec, temp, last, lastDelta;
	float  len, radius;
	int    i, j, skip, k;

	radius = FX_RingsRadius();
	VectorCopy(start, move);
	VectorSubtract(end, start, vec);
	len = VectorNormalize(vec);
	PerpendicularVector(temp, vec);
	for (i = 0; i < 36; i++)
	{
		RotatePointAroundVector(axis[i], vec, temp, i * 10);
	}
	VectorMA(move, 20, vec, move);
	VectorScale(vec, 5.0f, vec);
	skip = -1;
	j = 18;
	k = 0;
	VectorCopy(start, last);
	VectorClear(lastDelta);
	for (i = 0; i < len; i += 5)
	{
		if (i != skip)
		{
			vec3_t  delta;
			fxLe_t* le;

			skip = i + 5;
			VectorMA(move, radius, axis[j], move2);
			VectorScale(axis[j], 6.0f, delta);
			if (i <= 5)
			{
				VectorCopy(move2, last);
				VectorCopy(delta, lastDelta);
			}
			else if ((le = FX_Alloc(FXLE_MOVE_SCALE_FADE, 800)) != NULL)
			{
				le->re.reType = beefy ? RT_LIGHTNING : RT_RAIL_CORE;
				le->re.customShader = trap_R_RegisterShaderNoMip(va("ratRailSpiralLightning%i", (k++) % FX_RAILSPIRALS));
				FX_SetRGBA(&le->re, rings);
				FX_ColorScaled(le, rings, 0.75f); le->slot = FXC_RINGS;
				le->pos.flags = FXLEF_FADE_RGB | FXLEF_MOVE_OLDORIGIN;
				if (beefy)
				{
					VectorCopy(last, le->pos.base);
					VectorCopy(lastDelta, le->pos.delta);
					VectorCopy(move2, le->pos.base2);
					VectorCopy(delta, le->pos.delta2);
				}
				else
				{
					VectorCopy(move2, le->pos.base);
					VectorCopy(delta, le->pos.delta);
					VectorCopy(last, le->pos.base2);
					VectorCopy(lastDelta, le->pos.delta2);
				}
				VectorCopy(move2, last);
				VectorCopy(delta, lastDelta);
			}
		}
		VectorAdd(move, vec, move);
		j = (j + 1) % 36;
	}
}

/* CG_RailSpiral3: tubes */
static void FX_RailSpiral3(const vec3_t start, const vec3_t end, const vec3_t rings)
{
	vec3_t rotaxis[6], rotaxis2[6], second, direction, s;
	float  l, len, remaining, tubelength;
	int    i, numTubes;

	VectorSubtract(end, start, direction);
	len = VectorNormalize(direction);
	PerpendicularVector(second, direction);
	for (i = 0; i < 6; i++)
	{
		RotatePointAroundVector(rotaxis[i], direction, second, (float)(i * 360) / 6.0f);
		CrossProduct(direction, rotaxis[i], rotaxis2[i]);
		VectorScale(rotaxis[i], 10, rotaxis[i]);
		VectorScale(rotaxis2[i], 10, rotaxis2[i]);
	}
	numTubes = (int)(len / 180.0f);
	if (numTubes < 1)
	{
		numTubes = 1;
	}
	tubelength = len / (float)numTubes;
	VectorScale(direction, tubelength, direction);
	VectorCopy(start, s);
	for (l = 0, i = 0; l < len; l += tubelength, i++)
	{
		fxLe_t* le;

		remaining = (len - l) / 180.0f;
		if (remaining < 0.1f || (le = FX_Alloc(FXLE_RAILTUBE, 800)) == NULL)
		{
			return;
		}
		FX_SetRGBA(&le->re, rings);
		FX_ColorScaled(le, rings, 0.75f); le->slot = FXC_RINGS;
		le->re.nonNormalizedAxes = qtrue;
		VectorCopy(direction, le->re.axis[0]);
		VectorCopy(rotaxis[i % 6], le->re.axis[1]);
		VectorCopy(rotaxis2[i % 6], le->re.axis[2]);
		le->re.customShader = trap_R_RegisterShaderNoMip(remaining < 0.5f ? "railTube50" : "railTube100");
		le->re.reType = RT_MODEL;
		le->re.hModel = trap_R_RegisterModel("models/ammo/rail/railTube.md3");
		le->re.renderfx = RF_NOSHADOW;
		VectorCopy(s, le->re.origin);
		VectorAdd(s, direction, s);
	}
}

static fxLe_t* FX_RailBeam(fxLeType_t type, int life, int reType, qhandle_t shader,
                           const vec3_t start, const vec3_t end)
{
	fxLe_t* le = FX_Alloc(type, life);

	if (le)
	{
		le->re.reType = reType;
		le->re.customShader = shader;
		VectorCopy(start, le->re.origin);
		VectorCopy(end, le->re.oldorigin);
	}
	return le;
}

static void FX_RailTrail(int side, const vec3_t muzzle, const vec3_t end)
{
	vec3_t   core, rings, start;
	int      altRail = (int)trap_Cvar_VariableValue("cg_altRail");
	float    trailTime = trap_Cvar_VariableValue("cg_railTrailTime");
	qboolean beefy = trap_Cvar_VariableValue("cg_altRailBeefy") != 0.0f ? qtrue : qfalse;
	qboolean nomip = ((int)trap_Cvar_VariableValue("cg_nomip") & 0x20) ? qtrue : qfalse;
	fxLe_t*  le;

	FX_RailColors(side, core, rings);
	VectorCopy(muzzle, start);
	start[2] -= 4.0f;

	if (altRail == 1)
	{
		/* CG_RailTrail2: core + the turning spiral */
		le = FX_RailBeam(FXLE_FADE_RGB, (int)trailTime, RT_RAIL_CORE, trap_R_RegisterShaderNoMip("railCore"), start, end);
		if (le) { FX_ColorScaled(le, core, 0.75f); le->slot = FXC_CORE; }
		le = FX_RailBeam(FXLE_RAIL_EFFECT, (int)trailTime, RT_RAIL_CORE, 0, start, end);
		if (le) { FX_ColorScaled(le, rings, 0.75f); le->slot = FXC_RINGS; }
		return;
	}

	if (altRail >= 2)
	{
		qhandle_t coreShader = 0;
		qhandle_t overlay = 0;

		if (trailTime < 300.0f)
		{
			trailTime = 300.0f;
		}
		if (FX_RingsRadius() > 0.0f)
		{
			if (altRail == 2) FX_RailSpiral2(start, end, rings, beefy);
			else if (altRail == 3) FX_RailSpiral3(start, end, rings);
			else FX_RailRings(start, end, rings, qfalse);
		}
		if (altRail == 4)
		{
			coreShader = trap_R_RegisterShaderNoMip("ratRailCoreFat");
			overlay = trap_R_RegisterShaderNoMip("ratRailCoreOverlayFat");
		}
		if (!coreShader) coreShader = trap_R_RegisterShaderNoMip("ratRailCore");
		if (!overlay) overlay = trap_R_RegisterShaderNoMip("ratRailCoreOverlay");

		le = FX_RailBeam(FXLE_FADE_RGB, (int)trailTime, beefy ? RT_LIGHTNING : RT_RAIL_CORE, coreShader, start, end);
		if (le)
		{
			FX_SetRGBA(&le->re, core);
			FX_ColorScaled(le, core, 0.75f); le->slot = FXC_CORE;
		}
		le = FX_RailBeam(FXLE_FADE_RGB_SIN, (int)((trailTime < 1200.0f ? trailTime : 1200.0f) / 2.0f),
		                 beefy ? RT_LIGHTNING : RT_RAIL_CORE, overlay, start, end);
		if (le)
		{
			Vector4Set(le->color, 1.0f, 1.0f, 1.0f, 1.0f);
		}
		return;
	}

	/* cg_altRail 0 */
	{
		qhandle_t coreShader = nomip ? trap_R_RegisterShaderNoMip("railCoreNoPicMip") : 0;

		if (!coreShader) coreShader = trap_R_RegisterShaderNoMip("railCore");
		le = FX_RailBeam(FXLE_FADE_RGB, (int)trailTime, RT_RAIL_CORE, coreShader, start, end);
		if (le)
		{
			FX_SetRGBA(&le->re, core);
			FX_ColorScaled(le, core, 0.75f); le->slot = FXC_CORE;
		}
	}
	if (trap_Cvar_VariableValue("cg_oldRail") != 0.0f)
	{
		float size = trap_Cvar_VariableValue("cg_railRingsSize");

		if (size > 0.0f)
		{
			le = FX_RailBeam(FXLE_FADE_RGB, (int)trailTime, RT_RAIL_RINGS, FX_RingsShader(), start, end);
			if (le)
			{
				le->re.radius = size;
				FX_ColorScaled(le, rings, 0.75f); le->slot = FXC_RINGS;
			}
		}
		return;
	}
	FX_RailRings(start, end, rings, qtrue);
}

/* --------------------------------------------------------------------- */
/* scene                                                                 */
/* --------------------------------------------------------------------- */

void BEUI_FxPreviewSet(int kind, int side)
{
	if (kind != fx_kind || side != fx_side)
	{
		FX_Clear();
		fx_nextShot = 0;
		fx_lastShot = -100000;
	}
	fx_kind = kind;
	fx_side = side;
}

int BEUI_FxPreviewKind(void)
{
	return fx_kind;
}

static void FX_Lightning(const vec3_t vieworg, vec3_t viewaxis[3])
{
	refEntity_t beam;
	vec3_t      muzzle, up, end;
	vec3_t      color;
	qboolean    colored;
	qboolean    gun;

	gun = FX_Gun(BEUI_FX_LG, vieworg, viewaxis, qtrue, NULL, muzzle, up);
	if (!gun || trap_Cvar_VariableValue("cg_drawGun") == 0.0f)
	{
		/* CG_AddViewWeapon without a gun: the beam from under the eye */
		VectorMA(vieworg, -8.0f, viewaxis[2], muzzle);
	}
	/* cg_lightningHide hides only your own beam in the game; the preview shows it anyway (with a note) */

	/* the beam ends where the view looks (cg_trueLightning) */
	VectorMA(vieworg, 14.0f + FX_LG_RANGE, viewaxis[0], end);

	memset(&beam, 0, sizeof(beam));
	beam.reType = RT_LIGHTNING;
	VectorCopy(muzzle, beam.origin);
	VectorCopy(end, beam.oldorigin);
	colored = FX_LightningColor(fx_side, color);
	beam.customShader = FX_LightningShader(FX_LightningType(fx_side), colored);
	if (colored)
	{
		FX_SetRGBA(&beam, color);
	}
	trap_R_AddRefEntityToScene(&beam);

	if (trap_Cvar_VariableValue("cg_lightningImpact") != 0.0f)
	{
		vec3_t angles;
		vec3_t dir;

		VectorSubtract(beam.oldorigin, beam.origin, dir);
		VectorNormalize(dir);
		memset(&beam, 0, sizeof(beam));
		beam.hModel = trap_R_RegisterModel("models/weaphits/crackle.md3");
		VectorMA(end, -16.0f, dir, beam.origin);
		angles[0] = rand() % 360;
		angles[1] = rand() % 360;
		angles[2] = rand() % 360;
		AnglesToAxis(angles, beam.axis);
		trap_R_AddRefEntityToScene(&beam);
	}
}

static void FX_Rail(const vec3_t vieworg, vec3_t viewaxis[3])
{
	vec3_t muzzle, up, end, core, rings;
	byte   rgba[4] = { 255, 255, 255, 255 };
	int    chamber = (int)trap_Cvar_VariableValue("cg_railCustomChamber");
	int    since = uis.realtime - fx_lastShot;

	/* cg_railCustomChamber: reloading in the core color, ready in the rings color */
	FX_RailColors(fx_side, core, rings);
	if (chamber && since < 1500)
	{
		float f = 1.0f - (float)since / 1500.0f;

		if (chamber & 1)
		{
			rgba[0] = (byte)(255.0f * core[0] * (1.0f - f));
			rgba[1] = (byte)(255.0f * core[1] * (1.0f - f));
			rgba[2] = (byte)(255.0f * core[2] * (1.0f - f));
		}
		else
		{
			rgba[1] = 0;
			rgba[0] = rgba[2] = (byte)(255.0f * (1.0f - f));
		}
	}
	else if (chamber & 2)
	{
		rgba[0] = (byte)(255.0f * rings[0]);
		rgba[1] = (byte)(255.0f * rings[1]);
		rgba[2] = (byte)(255.0f * rings[2]);
	}

	if (!FX_Gun(BEUI_FX_RAIL, vieworg, viewaxis, qtrue, rgba, muzzle, up))
	{
		VectorCopy(vieworg, muzzle);
		VectorClear(up);
	}
	/* CG_GetFirstPersonRailgunMuzzlePoint: 2 up from tag_flash */
	VectorMA(muzzle, 2.0f, up, muzzle);

	if (uis.realtime >= fx_nextShot)
	{
		fx_nextShot = uis.realtime + FX_RAIL_PERIOD;
		fx_lastShot = uis.realtime;
		if ((int)trap_Cvar_VariableValue("cg_altRail") == 1)
		{
			/* the altRail 1 spiral is widest mid-beam: a long beam puts it
			   ~600 units away (sub-pixel); shoot closer, still at the center */
			VectorMA(vieworg, FX_RAIL_RANGE_SPIRAL, viewaxis[0], end);
		}
		else
		{
			VectorMA(vieworg, FX_RAIL_RANGE, viewaxis[0], end);
		}
		FX_RailTrail(fx_side, muzzle, end);
	}
}

static void FX_Plasma(const vec3_t vieworg, vec3_t viewaxis[3])
{
	vec3_t muzzle, up, dir, end;
	vec3_t color;

	if (!FX_Gun(BEUI_FX_PLASMA, vieworg, viewaxis, qtrue, NULL, muzzle, up))
	{
		VectorCopy(vieworg, muzzle);
	}
	if (uis.realtime >= fx_nextShot)
	{
		fxLe_t*  le = FX_Alloc(FXLE_SPRITE_MOVE, FX_PLASMA_LIFE);
		int      alt = (int)trap_Cvar_VariableValue("cg_altPlasma");
		qhandle_t shader;

		fx_nextShot = uis.realtime + FX_PLASMA_PERIOD;
		if (!le)
		{
			return;
		}
		le->re.reType = RT_SPRITE;
		le->re.radius = 16.0f;
		if (alt == 3)
		{
			shader = trap_R_RegisterShaderNoMip("sprites/plasmaQL");
		}
		else if (alt == 2)
		{
			shader = trap_R_RegisterShaderNoMip("sprites/plasma_old");
		}
		else
		{
			shader = ((int)trap_Cvar_VariableValue("cg_nomip") & 2) ? trap_R_RegisterShaderNoMip("sprites/plasma1NoPicMip") : 0;
		}
		if (!shader)
		{
			shader = trap_R_RegisterShaderNoMip("sprites/plasma1");
		}
		/* CG_ApplyPlasmaEntityColor: the color sprite when a color is set (BE) */
		if (FX_BE() && FX_SideColor(fx_side, "cg_plasmaColor", "cg_enemyPlasmaColor", color))
		{
			qhandle_t c = trap_R_RegisterShaderNoMip(alt == 2 ? "sprites/plasma_color_old" : "sprites/plasma_color");

			if (!c && alt == 2)
			{
				c = trap_R_RegisterShaderNoMip("sprites/plasma_color");
			}
			if (c)
			{
				shader = c;
				FX_SetRGBA(&le->re, color);
				le->slot = FXC_PLASMA;
			}
		}
		le->re.customShader = shader;
		/* from the muzzle to where the view looks */
		VectorMA(vieworg, 2000.0f, viewaxis[0], end);
		VectorSubtract(end, muzzle, dir);
		VectorNormalize(dir);
		VectorCopy(muzzle, le->pos.base);
		VectorScale(dir, FX_PLASMA_SPEED, le->pos.delta);
	}
}

static void FX_Grenade(const vec3_t vieworg, vec3_t viewaxis[3])
{
	refEntity_t ent;
	int         alt = (int)trap_Cvar_VariableValue("cg_altGrenades");
	vec3_t      color;

	memset(&ent, 0, sizeof(ent));
	ent.hModel = trap_R_RegisterModel("models/ammo/grenade1.md3");
	if (alt)
	{
		qhandle_t cpma = trap_R_RegisterModel("models/ammo/grenadeCPMA.md3");
		qboolean  hasCpma = cpma ? qtrue : qfalse;

		if (hasCpma)
		{
			ent.hModel = cpma;
		}
		if ((alt == 2 || alt == 3) && FX_BE())
		{
			/* CG_Missile: BE grenades in the side color */
			ent.customShader = trap_R_RegisterShaderNoMip("grenadeCPMANew");
			if (!FX_SideColor(fx_side, "cg_altGrenadesColor", "cg_enemyGrenadesColor", color))
			{
				VectorSet(color, 1.0f, 1.0f, 1.0f);
			}
			FX_SetRGBA(&ent, color);
		}
		else if (hasCpma && ((int)trap_Cvar_VariableValue("cg_nomip") & 8))
		{
			ent.customShader = trap_R_RegisterShaderNoMip("grenadeCPMA_NPM");
		}
	}
	if (!ent.hModel)
	{
		return;
	}

	/* in the middle of the view, turning like a flying grenade */
	VectorMA(vieworg, 28.0f, viewaxis[0], ent.origin);
	VectorCopy(ent.origin, ent.oldorigin);
	VectorCopy(ent.origin, ent.lightingOrigin);
	VectorSet(ent.axis[0], 0.0f, 1.0f, 0.3f);
	VectorNormalize(ent.axis[0]);
	RotateAroundDirection(ent.axis, uis.realtime / 12);
	ent.renderfx = RF_NOSHADOW | RF_MINLIGHT;
	if (!ent.shaderRGBA[3])
	{
		ent.shaderRGBA[0] = ent.shaderRGBA[1] = ent.shaderRGBA[2] = ent.shaderRGBA[3] = 255;
	}
	trap_R_AddRefEntityToScene(&ent);
}

/*
The view keeps the shape of the screen (so the gun sits where it would in
game) and fills the width of the box, centered in its height.
*/
void BEUI_FxPreviewDraw(float x, float y, float w, float h)
{
	refdef_t refdef;
	vec3_t   light;
	float    aspect;
	float    vh;
	float    fov;
	float    xx;

	if (fx_kind == BEUI_FX_NONE)
	{
		return;
	}

	aspect = (uis.glconfig.vidWidth > 0 && uis.glconfig.vidHeight > 0) ?
	         (float)uis.glconfig.vidWidth / (float)uis.glconfig.vidHeight : 4.0f / 3.0f;
	/* virtual units: 640x480 stretched to the screen, so one virtual x unit is wider */
	vh = w * (640.0f / 480.0f) / aspect;
	if (vh > h)
	{
		vh = h;
	}
	y += (h - vh) * 0.5f;
	UIK_FillRect(x, y, w, vh, colorBlack);

	memset(&refdef, 0, sizeof(refdef));
	refdef.x = x;
	refdef.y = y;
	refdef.width = w;
	refdef.height = vh;
	{
		float fx = x, fy = y, fw = w, fh = vh;

		UI_AdjustFrom640(&fx, &fy, &fw, &fh);
		refdef.x = (int)fx;
		refdef.y = (int)fy;
		refdef.width = (int)fw;
		refdef.height = (int)fh;
	}
	if (refdef.width <= 0 || refdef.height <= 0)
	{
		return;
	}

	fov = trap_Cvar_VariableValue("cg_fov");
	if (fov < 1.0f) fov = 90.0f;
	if (fov > 160.0f) fov = 160.0f;
	refdef.fov_x = fov;
	if ((int)trap_Cvar_VariableValue("cg_fovAspectAdjust"))
	{
		refdef.fov_x = Q_FovFrom4By3(fov, refdef.width, refdef.height);
	}
	xx = refdef.width / tan(refdef.fov_x / 360.0f * M_PI);
	refdef.fov_y = atan2(refdef.height, xx) * (360.0f / M_PI);

	VectorClear(refdef.vieworg);
	AxisClear(refdef.viewaxis);
	refdef.rdflags = RDF_NOWORLDMODEL;
	refdef.time = uis.realtime;

	trap_R_ClearScene();

	FX_RailColors(fx_side, fx_colCore, fx_colRings);
	fx_hasPlasma = (FX_BE() && FX_SideColor(fx_side, "cg_plasmaColor", "cg_enemyPlasmaColor", fx_colPlasma)) ? qtrue : qfalse;

	switch (fx_kind)
	{
		case BEUI_FX_LG:      FX_Lightning(refdef.vieworg, refdef.viewaxis); break;
		case BEUI_FX_RAIL:    FX_Rail(refdef.vieworg, refdef.viewaxis); break;
		case BEUI_FX_PLASMA:  FX_Plasma(refdef.vieworg, refdef.viewaxis); break;
		case BEUI_FX_GRENADE: FX_Grenade(refdef.vieworg, refdef.viewaxis); break;
		default: break;
	}
	FX_AddEntities();

	VectorSet(light, -20.0f, 30.0f, 40.0f);
	trap_R_AddLightToScene(light, 400.0f, 1.0f, 1.0f, 1.0f);
	trap_R_RenderScene(&refdef);

	/* what the game does differently from the preview */
	{
		const char* note = NULL;

		if (fx_kind == BEUI_FX_LG && fx_side == BEUI_FX_YOU && trap_Cvar_VariableValue("cg_lightningHide") != 0.0f)
		{
			note = "cg_lightningHide 1: your beam is hidden in the game";
		}
		else if (fx_kind == BEUI_FX_RAIL && (int)trap_Cvar_VariableValue("cg_altRail") >= 1
		         && trap_Cvar_VariableValue("cg_railRingsRadius") <= 0.0f)
		{
			note = "cg_railRingsRadius 0: no rings";
		}
		if (note)
		{
			UIK_Text(x + w * 0.5f, y + vh + 8.0f, note, UIK_TEXT_SMALL, colorRed, UIK_ALIGN_CENTER | UIK_VCENTER);
		}
	}
}
