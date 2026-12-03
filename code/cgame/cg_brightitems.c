/*
===========================================================================
Bright 3D world items (cg_drawBrightItems). Default colors per classname are
in qcommon/beinfo_colors.c (shared with the menu); unmatched classnames stay
white, opaque. beinfo.cfg brightcolor_<classname> overrides them.
===========================================================================
*/
#include "cg_local.h"
#include "../game/bg_local.h"
#include "../qcommon/beinfo_cfg.h"

#define BRIGHT_CLASSNAME_HASH_SIZE 65536u

static unsigned long brightItemNameHash[MAX_ITEMS];
static unsigned long brightKnownHashQuad;
static unsigned long brightKnownHashEnviro;
static unsigned long brightKnownHashRedFlag;
static unsigned long brightKnownHashBlueFlag;
static int           brightItemIdxQuad;
static int           brightItemIdxEnviro;
static int           brightItemIdxRedFlag;
static int           brightItemIdxBlueFlag;

static void CG_BrightItemsCacheClassnameData(void)
{
	int           i;
	const char*   cn;

	brightKnownHashQuad = Com_GenerateHashValue("item_quad", BRIGHT_CLASSNAME_HASH_SIZE);
	brightKnownHashEnviro = Com_GenerateHashValue("item_enviro", BRIGHT_CLASSNAME_HASH_SIZE);
	brightKnownHashRedFlag = Com_GenerateHashValue("team_CTF_redflag", BRIGHT_CLASSNAME_HASH_SIZE);
	brightKnownHashBlueFlag = Com_GenerateHashValue("team_CTF_blueflag", BRIGHT_CLASSNAME_HASH_SIZE);

	brightItemIdxQuad = -1;
	brightItemIdxEnviro = -1;
	brightItemIdxRedFlag = -1;
	brightItemIdxBlueFlag = -1;

	for (i = 1; i < bg_numItems; i++)
	{
		cn = bg_itemlist[i].classname;
		if (!cn)
		{
			brightItemNameHash[i] = 0;
			continue;
		}
		brightItemNameHash[i] = Com_GenerateHashValue(cn, BRIGHT_CLASSNAME_HASH_SIZE);

		if (brightItemIdxQuad < 0 && brightItemNameHash[i] == brightKnownHashQuad &&
		        !Q_stricmp(cn, "item_quad"))
		{
			brightItemIdxQuad = i;
		}
		else if (brightItemIdxEnviro < 0 && brightItemNameHash[i] == brightKnownHashEnviro &&
		         !Q_stricmp(cn, "item_enviro"))
		{
			brightItemIdxEnviro = i;
		}
		else if (brightItemIdxRedFlag < 0 && brightItemNameHash[i] == brightKnownHashRedFlag &&
		         !Q_stricmp(cn, "team_CTF_redflag"))
		{
			brightItemIdxRedFlag = i;
		}
		else if (brightItemIdxBlueFlag < 0 && brightItemNameHash[i] == brightKnownHashBlueFlag &&
		         !Q_stricmp(cn, "team_CTF_blueflag"))
		{
			brightItemIdxBlueFlag = i;
		}
	}
}

static int CG_BrightItemIndexByClassname(const char* classname)
{
	unsigned long h;
	int           i;
	const char*   cn;

	if (!classname || !classname[0])
	{
		return -1;
	}

	h = Com_GenerateHashValue(classname, BRIGHT_CLASSNAME_HASH_SIZE);
	for (i = 1; i < bg_numItems; i++)
	{
		if (brightItemNameHash[i] != h)
		{
			continue;
		}
		cn = bg_itemlist[i].classname;
		if (cn && !Q_stricmp(cn, classname))
		{
			return i;
		}
	}
	return -1;
}

static int CG_SetBrightItemColorByClassname(const char* classname, const float rgba[4])
{
	int idx;

	idx = CG_BrightItemIndexByClassname(classname);
	if (idx < 0 || !rgba)
	{
		return -1;
	}

	cgs.beBrightItemsColor[idx][0] = rgba[0];
	cgs.beBrightItemsColor[idx][1] = rgba[1];
	cgs.beBrightItemsColor[idx][2] = rgba[2];
	cgs.beBrightItemsColor[idx][3] = rgba[3];
	return idx;
}

qboolean CG_BrightItemBeinfoOverrideAllowed(const char* classname)
{
	unsigned long h;

	if (!classname || !classname[0])
	{
		return qfalse;
	}

	h = Com_GenerateHashValue(classname, BRIGHT_CLASSNAME_HASH_SIZE);
	if (h == brightKnownHashQuad && !Q_stricmp(classname, "item_quad"))
	{
		return cg.quadDamageCustomColor ? qfalse : qtrue;
	}
	if (h == brightKnownHashEnviro && !Q_stricmp(classname, "item_enviro"))
	{
		return cg.battleSuitCustomColor ? qfalse : qtrue;
	}
	if ((h == brightKnownHashRedFlag && !Q_stricmp(classname, "team_CTF_redflag")) ||
	        (h == brightKnownHashBlueFlag && !Q_stricmp(classname, "team_CTF_blueflag")))
	{
		return CG_FlagUsesClassicBrightColor();
	}

	return qtrue;
}

static weapon_t CG_BrightWeaponByClassname(const char* classname)
{
	unsigned long h;
	int           i;
	const char*   cn;

	if (!classname || !classname[0])
	{
		return WP_NONE;
	}

	h = Com_GenerateHashValue(classname, BRIGHT_CLASSNAME_HASH_SIZE);
	for (i = 1; i < bg_numItems; i++)
	{
		if (bg_itemlist[i].giType != IT_WEAPON)
		{
			continue;
		}
		if (brightItemNameHash[i] != h)
		{
			continue;
		}
		cn = bg_itemlist[i].classname;
		if (cn && !Q_stricmp(cn, classname))
		{
			return bg_itemlist[i].giTag;
		}
	}

	return WP_NONE;
}

static void CG_BeinfoBrightWeaponOverride(const char* classname, float r, float g, float b, float a)
{
	weapon_t weapon;

	weapon = CG_BrightWeaponByClassname(classname);
	if (weapon <= WP_NONE || weapon >= WP_NUM_WEAPONS)
	{
		return;
	}

	cgs.beBrightWeaponsColor[weapon][0] = r;
	cgs.beBrightWeaponsColor[weapon][1] = g;
	cgs.beBrightWeaponsColor[weapon][2] = b;
	/* no alpha in the file (a < 0): cg_brightWeaponsOpaque stays in charge */
	if (a >= 0.0f)
	{
		cgs.beBrightWeaponsBeinfoOpaque[weapon] = a;
		cgs.beBrightWeaponsBeinfoSet[weapon] = qtrue;
	}
}

void CG_BeinfoApplyFlashColor(const char* classname, float r, float g, float b, float a)
{
	weapon_t weapon;

	(void)a;
	weapon = CG_BrightWeaponByClassname(classname);
	if (weapon <= WP_NONE || weapon >= WP_NUM_WEAPONS)
	{
		return;
	}

	cgs.beFlashColor[weapon][0] = r;
	cgs.beFlashColor[weapon][1] = g;
	cgs.beFlashColor[weapon][2] = b;
	cgs.beFlashColorSet[weapon] = qtrue;
}

static void CG_BeinfoBrightItemOverride(const char* classname, float r, float g, float b, float a)
{
	vec4_t color;
	int    idx;

	if (!CG_BrightItemBeinfoOverrideAllowed(classname))
	{
		return;
	}

	color[0] = r;
	color[1] = g;
	color[2] = b;
	color[3] = a >= 0.0f ? a : 1.0f;
	idx = CG_SetBrightItemColorByClassname(classname, color);
	if (idx >= 0)
	{
		cgs.beBrightItemsBeinfoSet[idx] = qtrue;
		/* no alpha in the file (a < 0): cg_brightItemsOpaque stays in charge */
		cgs.beBrightItemsBeinfoAlphaSet[idx] = a >= 0.0f ? qtrue : qfalse;
	}
}

void CG_UpdateBrightItemsDynamicColors(void)
{
	vec4_t color;

	if (cg.quadDamageCustomColor)
	{
		color[0] = cg.beQuadDamageColor[0];
		color[1] = cg.beQuadDamageColor[1];
		color[2] = cg.beQuadDamageColor[2];
		color[3] = 1.0f;
		CG_SetBrightItemColorByClassname("item_quad", color);
	}
	else if (brightItemIdxQuad < 0 || !cgs.beBrightItemsBeinfoSet[brightItemIdxQuad])
	{
		CG_GetDefaultQuadDamageColor(color);
		CG_SetBrightItemColorByClassname("item_quad", color);
	}

	if (cg.battleSuitCustomColor)
	{
		color[0] = cg.beBattleSuitColor[0];
		color[1] = cg.beBattleSuitColor[1];
		color[2] = cg.beBattleSuitColor[2];
		color[3] = 1.0f;
		CG_SetBrightItemColorByClassname("item_enviro", color);
	}
	else if (brightItemIdxEnviro < 0 || !cgs.beBrightItemsBeinfoSet[brightItemIdxEnviro])
	{
		CG_GetDefaultBattleSuitColor(color);
		CG_SetBrightItemColorByClassname("item_enviro", color);
	}

	if (CG_FlagUsesClassicBrightColor())
	{
		color[0] = CG_DEFAULT_FLAG_RED_R;
		color[1] = CG_DEFAULT_FLAG_RED_G;
		color[2] = CG_DEFAULT_FLAG_RED_B;
		color[3] = 1.0f;
		CG_SetBrightItemColorByClassname("team_CTF_redflag", color);

		color[0] = CG_DEFAULT_FLAG_BLUE_R;
		color[1] = CG_DEFAULT_FLAG_BLUE_G;
		color[2] = CG_DEFAULT_FLAG_BLUE_B;
		color[3] = 1.0f;
		CG_SetBrightItemColorByClassname("team_CTF_blueflag", color);
	}
	else
	{
		color[0] = cgs.beRedTeamColor[0];
		color[1] = cgs.beRedTeamColor[1];
		color[2] = cgs.beRedTeamColor[2];
		color[3] = 1.0f;
		CG_SetBrightItemColorByClassname("team_CTF_redflag", color);

		color[0] = cgs.beBlueTeamColor[0];
		color[1] = cgs.beBlueTeamColor[1];
		color[2] = cgs.beBlueTeamColor[2];
		color[3] = 1.0f;
		CG_SetBrightItemColorByClassname("team_CTF_blueflag", color);
	}
}

void CG_InitBrightItemsColors(void)
{
	int                     i;
	const beinfoColorKey_t* def;

	for (i = 0; i < MAX_ITEMS; i++)
	{
		Vector4Set(cgs.beBrightItemsColor[i], 1.0f, 1.0f, 1.0f, 1.0f);
		cgs.beBrightItemsBeinfoSet[i] = qfalse;
		cgs.beBrightItemsBeinfoAlphaSet[i] = qfalse;
	}

	CG_BrightItemsCacheClassnameData();

	/* defaults: qcommon/beinfo_colors.c */
	for (i = 1; i < bg_numItems; i++)
	{
		if (bg_itemlist[i].giType == IT_WEAPON)
		{
			continue;
		}
		def = BeinfoColors_FindBright(bg_itemlist[i].classname);
		if (def && def->r >= 0.0f)
		{
			Vector4Set(cgs.beBrightItemsColor[i], def->r, def->g, def->b, 1.0f);
		}
	}

	CG_UpdateBrightItemsDynamicColors();
}

/*
be_reloadBeinfo: the menu wrote beconfigs/beinfo.cfg, read its colors and killcam font again
*/
void CG_ReloadBeinfoColors(void)
{
	int i;

	CG_InitBrightWeaponsColors();
	CG_InitBrightItemsColors();
	for (i = 0; i < WP_NUM_WEAPONS; i++)
	{
		cgs.beFlashColorSet[i] = qfalse;
	}
	BeinfoCfg_Load();
	CG_UpdateBrightItemsDynamicColors();
	cgFontIndices.killcam = CG_FontIndexFromString(BeinfoCfg_GetKillcamFont());
}

void CG_BeinfoApplyBrightColor(const char* classname, float r, float g, float b, float a)
{
	if (!classname || !classname[0])
	{
		return;
	}

	if (classname[0] == 'w' && !Q_stricmpn(classname, "weapon_", 7))
	{
		CG_BeinfoBrightWeaponOverride(classname, r, g, b, a);
		return;
	}

	CG_BeinfoBrightItemOverride(classname, r, g, b, a);
}

static float CG_GetBrightItemOpacity(int itemNum)
{
	const float* bc;
	float        op;

	if (itemNum < 1 || itemNum >= MAX_ITEMS)
	{
		return 1.0f;
	}

	bc = cgs.beBrightItemsColor[itemNum];
	if (cgs.beBrightItemsBeinfoAlphaSet[itemNum])
	{
		op = bc[3];
	}
	else
	{
		op = cg_brightItemsOpaque.value;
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

qhandle_t CG_SelectBrightItemsShader(int gitype)
{
	if (gitype == IT_TEAM)
	{
		if (cg_drawBrightItems.integer == 2)
		{
			if (cgs.media.flagBrightAltShader)
			{
				return cgs.media.flagBrightAltShader;
			}
		}
		return cgs.media.flagBrightShader;
	}
	if (cg_drawBrightItems.integer == 2)
	{
		if (cgs.media.altFullBrightShader)
		{
			return cgs.media.altFullBrightShader;
		}
	}
	return cgs.media.fullBrightShader;
}

qboolean CG_ApplyBrightItem(refEntity_t* ent, int itemNum, int gitype)
{
	const float* bc;
	float       op;
	int         drawBright;

	if (gitype == IT_WEAPON)
	{
		return qfalse;
	}
	if (!CG_BE_FEATURE_ENABLED(CG_BE_FULLBRIGHT))
	{
		return qfalse;
	}
	drawBright = cg_drawBrightItems.integer;
	if (!drawBright)
	{
		return qfalse;
	}
	if (cg_simpleItems.integer && gitype != IT_TEAM)
	{
		return qfalse;
	}
	if (itemNum < 1 || itemNum >= MAX_ITEMS)
	{
		return qfalse;
	}

	bc = cgs.beBrightItemsColor[itemNum];
	op = CG_GetBrightItemOpacity(itemNum);

	ent->customShader = CG_SelectBrightItemsShader(gitype);
	{
		float r;
		float g;
		float b;

		r = bc[0];
		g = bc[1];
		b = bc[2];
		if (r <= 0.0f && g <= 0.0f && b <= 0.0f)
		{
			r = 1.0f;
			g = 1.0f;
			b = 1.0f;
		}
		ent->shaderRGBA[0] = (byte)(255 * r);
		ent->shaderRGBA[1] = (byte)(255 * g);
		ent->shaderRGBA[2] = (byte)(255 * b);
	}
	ent->shaderRGBA[3] = (byte)(255 * op);
	return qtrue;
}
