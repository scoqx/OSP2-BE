/*
===========================================================================
beui_preview.c - main menu banner and player model preview

Banner: always the new banner model, tinted with ui_bannerColor.
Player previews: one per side (you / team / enemy). Each shows the model
of that side with its cg_*ModelColors and, when cg_drawOutline covers
the side, its outline color and thickness. Rocket launcher in hands;
the model faces the camera and turns when dragged with the left button.

Color codes T / E (team / enemy) have no team outside a game; the
preview shows them as cg_blueTeamColor / cg_redTeamColor.
===========================================================================
*/

#include "../beui_local.h"
#include "../shared/be_loadscreen.h"

#define BEUI_BANNER_MODEL   "models/mapobjects/banner/bannerNew.md3"

static qhandle_t      beui_bannerModel;
static beuiPreview_t  beui_mainPreview;

/* --------------------------------------------------------------------- */
/* banner                                                                */
/* --------------------------------------------------------------------- */

void BEUI_BannerCache(void)
{
	beui_bannerModel = trap_R_RegisterModel(BEUI_BANNER_MODEL);
}

void BEUI_DrawBanner(void)
{
	refdef_t    refdef;
	refEntity_t ent;
	vec3_t      origin;
	vec3_t      angles;
	float       x, y, w, h;
	float       adjust;

	if (!beui_bannerModel)
	{
		return;
	}

	memset(&refdef, 0, sizeof(refdef));
	refdef.rdflags = RDF_NOWORLDMODEL;
	AxisClear(refdef.viewaxis);

	x = 0;
	y = 0;
	w = 640;
	h = 120;
	UI_AdjustFrom640(&x, &y, &w, &h);
	refdef.x = x;
	refdef.y = y;
	refdef.width = w;
	refdef.height = h;
	refdef.fov_x = 60;
	refdef.fov_y = 19.6875f;
	refdef.time = uis.realtime;

	origin[0] = 300;
	origin[1] = 0;
	origin[2] = -32;

	trap_R_ClearScene();

	memset(&ent, 0, sizeof(ent));
	adjust = 5.0f * sin((float)uis.realtime / 5000);
	VectorSet(angles, 0, 180 + adjust, 0);
	AnglesToAxis(angles, ent.axis);
	ent.hModel = beui_bannerModel;
	VectorCopy(origin, ent.origin);
	VectorCopy(origin, ent.lightingOrigin);
	VectorCopy(origin, ent.oldorigin);
	ent.renderfx = RF_LIGHTING_ORIGIN | RF_NOSHADOW;
	ent.shaderRGBA[0] = uis.bannerColor[0] * 255;
	ent.shaderRGBA[1] = uis.bannerColor[1] * 255;
	ent.shaderRGBA[2] = uis.bannerColor[2] * 255;
	ent.shaderRGBA[3] = uis.bannerColor[3] * 255;

	trap_R_AddRefEntityToScene(&ent);
	trap_R_RenderScene(&refdef);
}


/* --------------------------------------------------------------------- */
/* player previews                                                       */
/* --------------------------------------------------------------------- */

/* color cvar as the game reads it (BEUI_ColorGet); white when unset or wrong */
qboolean BEUI_PreviewColorCvar(const char* cvar, vec4_t out)
{
	char text[MAX_CVAR_VALUE_STRING];

	if (!BEUI_ColorGet(cvar, out, text, sizeof(text)))
	{
		Vector4Set(out, 1.0f, 1.0f, 1.0f, 1.0f);
		return qfalse;
	}
	return qtrue;
}

static void BEUI_PreviewModelColors(playerInfo_t* pi, const char* cvar)
{
	vec4_t colors[3];

	pi->useCustomSkinColors = BEUI_ModelColorsGet(cvar, colors);
	if (pi->useCustomSkinColors)
	{
		Vector4Copy(colors[0], pi->customHeadColor);
		Vector4Copy(colors[1], pi->customTorsoColor);
		Vector4Copy(colors[2], pi->customLegsColor);
	}
}

void BEUI_PreviewReset(beuiPreview_t* p)
{
	p->model[0] = 0;
	p->valid = qfalse;
	p->yaw = 0.0f;
}

static void BEUI_PreviewSetup(beuiPreview_t* p, const char* model)
{
	vec3_t viewAngles;
	vec3_t moveAngles;

	memset(&p->pi, 0, sizeof(p->pi));
	UI_PlayerInfo_SetModel(&p->pi, model);

	VectorSet(viewAngles, 0, 180, 0);
	VectorClear(moveAngles);
	UI_PlayerInfo_SetInfo(&p->pi, LEGS_IDLE, TORSO_STAND, viewAngles, moveAngles, WP_ROCKET_LAUNCHER, qfalse);

	Q_strncpyz(p->model, model, sizeof(p->model));
	p->valid = qtrue;
}

void BEUI_PreviewDraw(beuiPreview_t* p, const beuiPreviewSpec_t* spec, float x, float y, float w, float h)
{
	char  model[MAX_QPATH];

	model[0] = 0;
	if (spec->modelName)
	{
		Q_strncpyz(model, spec->modelName, sizeof(model));
	}
	else if (spec->modelCvar)
	{
		trap_Cvar_VariableStringBuffer(spec->modelCvar, model, sizeof(model));
	}
	if (!model[0])
	{
		/* empty team/enemy model: players keep their own model */
		trap_Cvar_VariableStringBuffer("model", model, sizeof(model));
	}
	if (!p->valid || Q_stricmp(model, p->model))
	{
		BEUI_PreviewSetup(p, model);
	}

	BEUI_PreviewModelColors(&p->pi, spec->colorsCvar ? spec->colorsCvar : "cg_playerModelColors");

	/* outline: as cgame, outlineThin / outlineMedium by thickness */
	p->pi.useOutline = qfalse;
	if (spec->outlineColorCvar && spec->outlineSize > 0)
	{
		BEUI_PreviewColorCvar(spec->outlineColorCvar, p->pi.outlineColor);
		p->pi.outlineColor[3] = 1.0f;
		p->pi.outlineShader = trap_R_RegisterShaderNoMip(spec->outlineSize >= 2 ? "outlineMedium" : "outlineThin");
		p->pi.useOutline = p->pi.outlineShader ? qtrue : qfalse;
	}

	/* shadow: off / static / on like cg_shadows; alt shadow shader and color like cgame */
	p->pi.drawShadow = qfalse;
	if (spec->shadow)
	{
		int mode = (int)trap_Cvar_VariableValue("cg_shadows");
		int alt = (int)trap_Cvar_VariableValue("cg_altShadow");

		if (mode == 1 || mode == -1)
		{
			p->pi.drawShadow = qtrue;
			p->pi.shadowStatic = (mode == -1) ? qtrue : qfalse;
			Vector4Set(p->pi.shadowColor, 1.0f, 1.0f, 1.0f, 1.0f);
			if (alt > 0)
			{
				p->pi.shadowShader = trap_R_RegisterShaderNoMip(alt == 1 ? "markShadowNew" : va("markShadowNew%d", alt));
				if (!p->pi.shadowShader)
				{
					p->pi.shadowShader = trap_R_RegisterShaderNoMip("markShadowNew");
				}
				/* empty side color falls back to cg_altShadowColor */
				if (!spec->shadowColorCvar || !BEUI_PreviewColorCvar(spec->shadowColorCvar, p->pi.shadowColor))
				{
					BEUI_PreviewColorCvar("cg_altShadowColor", p->pi.shadowColor);
				}
			}
			else
			{
				p->pi.shadowShader = trap_R_RegisterShaderNoMip("markShadow");
			}
			p->pi.drawShadow = p->pi.shadowShader ? qtrue : qfalse;
		}
	}

	/* frozen: shaders like cgame (cg_freezeShader 1 frozen, 2 frozenNew, 3 frozenNew2) */
	p->pi.freezeActive = qfalse;
	if (spec->frozen)
	{
		int mode = (int)trap_Cvar_VariableValue("cg_freezeShader");
		const char* shader = (mode == 2) ? "textures/effects/frozenNew" :
		                     (mode == 3) ? "textures/effects/frozenNew2" : "textures/effects/frozen";

		p->pi.freezeShader = trap_R_RegisterShaderNoMip(shader);
		if (spec->frozenColorSet)
		{
			Vector4Copy(spec->frozenColor, p->pi.freezeColor);
		}
		else if (!spec->frozenColorCvar || !BEUI_PreviewColorCvar(spec->frozenColorCvar, p->pi.freezeColor))
		{
			Vector4Set(p->pi.freezeColor, 1.0f, 1.0f, 1.0f, 1.0f);
		}
		p->pi.freezeColor[3] = 1.0f;
		p->pi.freezeActive = p->pi.freezeShader ? qtrue : qfalse;

		/* cg_deadBodyBlack paints dead and frozen bodies gray, levels as in cgame */
		mode = (int)trap_Cvar_VariableValue("cg_deadBodyBlack");
		if (mode > 0)
		{
			static const float levels[] = { 55.0f, 165.0f, 110.0f, 55.0f };
			float l = levels[mode > 2 ? 3 : mode] / 255.0f;

			Vector4Set(p->pi.customHeadColor, l, l, l, 1.0f);
			Vector4Set(p->pi.customTorsoColor, l, l, l, 1.0f);
			Vector4Set(p->pi.customLegsColor, l, l, l, 1.0f);
			p->pi.useCustomSkinColors = qtrue;
		}
	}

	p->pi.drawPlatform = spec->platform;

	/* powerup shell like CG_AddRefEntityWithPowerups: dye shader with a color, else the stock
	   one; a frozen body (battle suit without a weapon in cgame) gets no battle suit shell */
	p->pi.shellActive = qfalse;
	if (spec->shell == BEUI_SHELL_QUAD || (spec->shell == BEUI_SHELL_BATTLESUIT && !spec->frozen))
	{
		const char* shader;

		if (spec->shell == BEUI_SHELL_QUAD)
		{
			shader = spec->shellColorSet ? "powerups/quadDye" : "powerups/quad";
		}
		else
		{
			shader = spec->shellColorSet ? "powerups/battleSuitDye" : "powerups/battleSuit";
		}
		p->pi.shellShader = trap_R_RegisterShaderNoMip(shader);
		if (spec->shellColorSet)
		{
			Vector4Copy(spec->shellColor, p->pi.shellColor);
		}
		else
		{
			Vector4Set(p->pi.shellColor, 1.0f, 1.0f, 1.0f, 1.0f);
		}
		p->pi.shellActive = p->pi.shellShader ? qtrue : qfalse;
	}

	/* hit box: shaders by cg_drawHitBox as CG_AddHitBox, cg_hitBoxColor or stock green */
	p->pi.hitBoxActive = qfalse;
	if (spec->hitBox > 0)
	{
		if (spec->hitBox == 2)
		{
			p->pi.hitBoxEdgeShader = trap_R_RegisterShaderNoMip("hboxNew_cullback");
			p->pi.hitBoxSideShader = p->pi.hitBoxEdgeShader;
		}
		else if (spec->hitBox == 3)
		{
			p->pi.hitBoxEdgeShader = trap_R_RegisterShaderNoMip("hboxNew");
			p->pi.hitBoxSideShader = trap_R_RegisterShaderNoMip("hboxNew_nocull");
		}
		else
		{
			p->pi.hitBoxEdgeShader = trap_R_RegisterShaderNoMip("gfx/misc/hbox");
			p->pi.hitBoxSideShader = trap_R_RegisterShaderNoMip("gfx/misc/hbox_nocull");
		}
		if (!spec->hitBoxColorCvar || !BEUI_PreviewColorCvar(spec->hitBoxColorCvar, p->pi.hitBoxColor))
		{
			Vector4Set(p->pi.hitBoxColor, 0.0f, 128.0f / 255.0f, 0.0f, 1.0f);
		}
		p->pi.hitBoxActive = qtrue;
	}

	/* x-ray: silhouette as CG_PlayerSpecXrayBegin colors it; no outline, shadow, frozen or shell */
	p->pi.xrayActive = qfalse;
	if (spec->xray)
	{
		/* cgame bright colors (cg_weapons.c weaponBrightColors) of the preview weapon */
		static const float rocketBright[3] = { 1.0f, 0.0f, 0.0f };
		const float*       part[3];
		byte*              out[3];
		int                i;
		int                k;
		byte               alpha = 38;   /* as cgame: 0.15 */

		p->pi.xrayShader = trap_R_RegisterShaderNoMip("specXrayOccluded");
		if (spec->xrayModelColors && p->pi.useCustomSkinColors)
		{
			part[0] = p->pi.customLegsColor;
			part[1] = p->pi.customTorsoColor;
			part[2] = p->pi.customHeadColor;
		}
		else if (spec->xrayModelColors)
		{
			static const float white[3] = { 1.0f, 1.0f, 1.0f };

			part[0] = part[1] = part[2] = white;
		}
		else
		{
			part[0] = part[1] = part[2] = spec->xrayColor;
		}
		out[0] = p->pi.xrayLegs;
		out[1] = p->pi.xrayTorso;
		out[2] = p->pi.xrayHead;
		for (i = 0; i < 3; i++)
		{
			for (k = 0; k < 3; k++)
			{
				float v = part[i][k] < 0.0f ? 0.0f : (part[i][k] > 1.0f ? 1.0f : part[i][k]);

				out[i][k] = (byte)(v * 255.0f);
			}
			out[i][3] = alpha;
		}
		if (spec->xrayBrightWeapon)
		{
			p->pi.xrayWeapon[0] = (byte)(rocketBright[0] * 255.0f);
			p->pi.xrayWeapon[1] = (byte)(rocketBright[1] * 255.0f);
			p->pi.xrayWeapon[2] = (byte)(rocketBright[2] * 255.0f);
			p->pi.xrayWeapon[3] = alpha;
		}
		else
		{
			memcpy(p->pi.xrayWeapon, p->pi.xrayTorso, 4);
		}
		p->pi.xrayActive = p->pi.xrayShader ? qtrue : qfalse;
		if (p->pi.xrayActive)
		{
			p->pi.useOutline = qfalse;
			p->pi.drawShadow = qfalse;
			p->pi.freezeActive = qfalse;
			p->pi.shellActive = qfalse;
		}
	}

	/* the model does not follow the cursor: grab it with the left button and drag to turn it */
	{
		uikRect_t area;
		uikId_t   id = UIK_Id("modelDrag");

		area.x = x;
		area.y = y;
		area.w = w;
		area.h = (spec->dragH > 0.0f && spec->dragH < h) ? spec->dragH : h;
		if (UIK_Press(id, &area, 0))
		{
			p->dragX = UIK_MouseX();
		}
		if (UIK_IsActive(id) && UIK_MouseDown(0))
		{
			p->yaw += (UIK_MouseX() - p->dragX) * 1.2f;
			p->dragX = UIK_MouseX();
			while (p->yaw >= 360.0f) p->yaw -= 360.0f;
			while (p->yaw < 0.0f) p->yaw += 360.0f;
		}
	}

	p->pi.viewAngles[YAW] = 180.0f + BEUI_PREVIEW_YAW + p->yaw;
	p->pi.viewAngles[PITCH] = 0.0f;
	p->pi.viewAngles[ROLL] = 0.0f;
	/* the whole model turns at once (no torso / legs swing behind the head) */
	p->pi.torso.yawAngle = AngleMod(180.0f + BEUI_PREVIEW_YAW + p->yaw);
	p->pi.legs.yawAngle = p->pi.torso.yawAngle;
	p->pi.torso.yawing = qfalse;
	p->pi.legs.yawing = qfalse;

	UI_DrawPlayer(x, y, w, h, &p->pi, uis.realtime / 2);
}

/* main menu: our own model, no outline */
void BEUI_PlayerPreviewReset(void)
{
	BEUI_PreviewReset(&beui_mainPreview);
}

void BEUI_DrawPlayerPreview(float x, float y, float w, float h)
{
	beuiPreviewSpec_t spec;

	memset(&spec, 0, sizeof(spec));
	spec.modelCvar = "model";
	spec.colorsCvar = "cg_playerModelColors";
	BEUI_PreviewDraw(&beui_mainPreview, &spec, x, y, w, h);
}

/* --------------------------------------------------------------------- */
/* layout                                                                */
/* --------------------------------------------------------------------- */

float BEUI_X0(void)
{
	return uis.screenXmin + 20.0f;
}

float BEUI_X1(void)
{
	return uis.screenXmax - 20.0f;
}

/* mod version, same spot and look as on the BE loading screen */
void BEUI_DrawVersion(void)
{
	static const vec4_t dim = { 0.65f, 0.65f, 0.65f, 1.0f };
	const char*         ver = XSTRINGIFY(OSP_VERSION);

	if (Q_strncmp(ver, "be-", 3) == 0)
	{
		ver += 3;
	}
	BEL_Text(BEL_XMax() - 12.0f, BEL_YMin() + 12.0f, va("OSP2-BE(%s)", ver), BEL_SMALL, dim, BEL_RIGHT | BEL_SHADOW);
}

float BEUI_ModelW(void)
{
	float extra = (BEUI_X1() - BEUI_X0() - 600.0f) * 0.4f;

	if (extra < 0.0f) extra = 0.0f;
	if (extra > 120.0f) extra = 120.0f;
	return 260.0f + extra;
}

float BEUI_ModelX(void)
{
	return BEUI_X1() - BEUI_ModelW();
}
