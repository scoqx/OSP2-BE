/*
===========================================================================
beui_crosshair.c - crosshair preview for the settings screen

Draws the crosshair and its decoration exactly as cg_crosshair.c does:
shaders gfx/2d/crosshair%i (0-9) / crosshair_%i, decor_%i, "_r45" when
rotated; size, X/Y offset, opacity (1 - ch_*Opaque), color, and the
reactions of ch_crosshairAction / ch_crosshairDecorAction:
  1 pulse (size from 1 to *ActionScale over *ActionTime)
  2 hidden, appears on hit and fades out over *ActionTime
  4 hit color (*ActionColor)
  8 color by damage: >75 *ActionColor, >50 High, >25 Mid, else Low
cg_crosshairPulse: pulse on item pickup (200 ms, x2) instead of the hit pulse.

cg_crosshairHealth: the crosshair takes the health color and ignores its own
colors and hit colors, like CG_CrosshairGetColor; the HP stepper picks the
simulated health (cg_healthColorLevels, cg_healthLow/Mid and their colors).

Layout: HIT / H / M / L (100 / 65 / 40 / 15 damage) and PICKUP above the
box, PIN at the right; weapon chips (per weapon crosshair, -1 = general)
below it.

Backgrounds: gfx/be_ui/crosshair_bg1 .. crosshair_bg8 (tga/jpg/png, any size,
cropped to the box keeping the aspect); "Plain" (number 1) is a flat two-tone.
The < / > strips over the box edges switch it, the number shows which one.
The choice is kept in ui_xhairPreviewBg.
Not simulated: distance auto scale (needs a target).
===========================================================================
*/

#include "../beui_local.h"

#define BXH_DECOR_PULSE   1
#define BXH_DECOR_SHOW    2
#define BXH_DECOR_COLOR   4
#define BXH_DECOR_DAMAGE  8
#define BXH_NUM_CROSSHAIRS 80
#define BXH_MAX_BG         8

static int bxh_hitTime = -100000;
static int bxh_hitDamage;
static int bxh_pickupTime = -100000;
static int bxh_weapon;          /* 0 general, else index into bxh_weapons */
static int bxh_numBg = -1;      /* background pictures found, -1 not looked yet */
static int bxh_healthStep = 4;  /* index into bxh_healthSteps */
static qhandle_t bxh_bg[BXH_MAX_BG];

static void BXH_FindBackgrounds(void)
{
	int i;

	bxh_numBg = 0;
	for (i = 0; i < BXH_MAX_BG; i++)
	{
		qhandle_t h = trap_R_RegisterShaderNoMip(va("gfx/be_ui/crosshair_bg%d", i + 1));
		if (!h)
		{
			break;
		}
		bxh_bg[bxh_numBg++] = h;
	}
}

/* 0 plain, 1..numBg a picture */
static int BXH_BgIndex(void)
{
	int i;

	if (bxh_numBg < 0)
	{
		BXH_FindBackgrounds();
	}
	i = (int)trap_Cvar_VariableValue("ui_xhairPreviewBg");
	if (i < 0 || i > bxh_numBg)
	{
		i = bxh_numBg ? 1 : 0;
	}
	return i;
}

/* simulated health for cg_crosshairHealth (no armor) */
static const int bxh_healthSteps[] = { 25, 50, 75, 100, 125, 150, 175, 200 };

typedef struct
{
	const char* label;
	const char* cvar;
} bxhWeapon_t;

static const bxhWeapon_t bxh_weapons[] =
{
	{ "All", "cg_drawCrosshair" },
	{ "G",   "cg_drawCrosshairGauntlet" },
	{ "MG",  "cg_drawCrosshairMachinegun" },
	{ "SG",  "cg_drawCrosshairShotgun" },
	{ "GL",  "cg_drawCrosshairGrenadeLauncher" },
	{ "RL",  "cg_drawCrosshairRocketLauncher" },
	{ "LG",  "cg_drawCrosshairLightning" },
	{ "RG",  "cg_drawCrosshairRailgun" },
	{ "PG",  "cg_drawCrosshairPlasmagun" },
	{ "BFG", "cg_drawCrosshairBFG" },
};

static float BXH_Value(const char* cvar)
{
	return trap_Cvar_VariableValue(cvar);
}

static int BXH_Int(const char* cvar)
{
	return (int)trap_Cvar_VariableValue(cvar);
}

/* 1 .. scale over pulseTime after the event, then back to 1 */
static float BXH_Pulse(float pulseTime, float scale, int eventTime)
{
	int time = uis.realtime - eventTime;

	if (time > 0 && time < pulseTime)
	{
		return 1.0f + ((float)time / pulseTime) * (scale - 1.0f);
	}
	return 1.0f;
}

static float BXH_HitVisibility(float visible, float period)
{
	int time = uis.realtime - bxh_hitTime;

	if (time > 0 && time < period)
	{
		return visible - (visible / period) * time;
	}
	return 0.0f;
}

/* color of the crosshair or the decoration ("ch_crosshair" or "ch_crosshairDecor") */
static void BXH_Color(const char* base, int action, float period, vec4_t out)
{
	int    time = uis.realtime - bxh_hitTime;
	vec4_t c;

	BEUI_PreviewColorCvar(va("%sColor", base), out);

	if (action & BXH_DECOR_DAMAGE)
	{
		if (time > 0 && time < (int)period)
		{
			if (bxh_hitDamage > 75)
				BEUI_PreviewColorCvar(va("%sActionColor", base), c);
			else if (bxh_hitDamage > 50)
				BEUI_PreviewColorCvar(va("%sActionColorHigh", base), c);
			else if (bxh_hitDamage > 25)
				BEUI_PreviewColorCvar(va("%sActionColorMid", base), c);
			else
				BEUI_PreviewColorCvar(va("%sActionColorLow", base), c);
			VectorCopy(c, out);
		}
	}
	else if (action & BXH_DECOR_COLOR)
	{
		if (time > 0 && time < period)
		{
			BEUI_PreviewColorCvar(va("%sActionColor", base), c);
			VectorCopy(c, out);
		}
	}
}

/* CG_GetColorForHealth with no armor */
static void BXH_HealthColor(int health, vec4_t out)
{
	Vector4Set(out, 1.0f, 1.0f, 1.0f, 1.0f);
	if (health <= 0)
	{
		VectorClear(out);
		return;
	}
	if (!BXH_Int("cg_healthColorLevels"))
	{
		/* vq3: white, to yellow below 100, to red below 60 */
		if (health < 66)
			out[2] = 0.0f;
		else if (health < 100)
			out[2] = (health - 66) / 33.0f;
		if (health < 30)
			out[1] = 0.0f;
		else if (health <= 60)
			out[1] = (health - 30) / 30.0f;
		return;
	}
	if (health <= BXH_Int("cg_healthLow"))
		BEUI_PreviewColorCvar("cg_healthLowColor", out);
	else if (health >= BXH_Int("cg_healthMid"))
		BEUI_PreviewColorCvar("cg_healthMidColor", out);
	else
		BEUI_PreviewColorCvar("cg_healthColor", out);
	out[3] = 1.0f;
}

static qhandle_t BXH_CrosshairShader(void)
{
	int crosshair = BXH_Int(bxh_weapons[bxh_weapon].cvar);
	qboolean r45 = BXH_Int("ch_crosshair45") ? qtrue : qfalse;

	if (crosshair == -1)
	{
		crosshair = BXH_Int("cg_drawCrosshair");
	}
	if (!crosshair || !BXH_Int("cg_drawCrosshair"))
	{
		return 0;
	}
	crosshair %= BXH_NUM_CROSSHAIRS;
	if (crosshair < 0)
	{
		crosshair = -crosshair;
	}
	if (crosshair < 10)
	{
		return trap_R_RegisterShaderNoMip(va("gfx/2d/crosshair%i%s", crosshair, r45 ? "_r45" : ""));
	}
	return trap_R_RegisterShaderNoMip(va("gfx/2d/crosshair_%i%s", crosshair, r45 ? "_r45" : ""));
}

static qhandle_t BXH_DecorShader(void)
{
	int decor = BXH_Int("ch_crosshairDecor");

	if (decor <= 0)
	{
		return 0;
	}
	return trap_R_RegisterShaderNoMip(va("gfx/2d/decor_%i%s", decor, BXH_Int("ch_crosshairDecor45") ? "_r45" : ""));
}

/*
Screen size as cgame (CG_AdjustFrom640_Old) in menu units: height and Y by
vidHeight / 480, X offset by vidWidth / 640, width by vidWidth / 640 too
unless cg_crosshairAspectRatioFix, then like the height. The menu keeps the
aspect (uis.scale), so on a wide screen without the fix the crosshair is
wider here as well.
*/
static float bxh_scaleX;    /* X offset */
static float bxh_scaleY;    /* height, Y offset */
static float bxh_scaleW;    /* width */

static void BXH_UpdateScale(void)
{
	float s = uis.scale > 0.0f ? uis.scale : 1.0f;

	bxh_scaleX = (uis.glconfig.vidWidth / 640.0f) / s;
	bxh_scaleY = (uis.glconfig.vidHeight / 480.0f) / s;
	if (bxh_scaleX <= 0.0f || bxh_scaleY <= 0.0f)
	{
		bxh_scaleX = bxh_scaleY = 1.0f;
	}
	bxh_scaleW = BXH_Int("cg_crosshairAspectRatioFix") ? bxh_scaleY : bxh_scaleX;
}

static void BXH_DrawPart(qhandle_t shader, float cx, float cy, float size, const vec4_t color)
{
	float w;
	float h;

	if (!shader || size <= 0.0f || color[3] <= 0.0f)
	{
		return;
	}
	w = size * bxh_scaleW;
	h = size * bxh_scaleY;
	UIK_Image(shader, cx - w * 0.5f, cy - h * 0.5f, w, h, color);
}

static void BXH_DrawScene(const uikRect_t* box)
{
	static vec4_t bg1 = { 0.22f, 0.22f, 0.24f, 1.0f };
	static vec4_t bg2 = { 0.30f, 0.30f, 0.32f, 1.0f };
	vec4_t color;
	float  cx;
	float  cy;
	float  size;
	int    action;
	int    i;

	i = BXH_BgIndex();
	if (i > 0)
	{
		/* picture cropped to the box aspect (pictures are square or wider) */
		float t = (box->h / box->w) * 0.5f;

		if (t > 0.5f)
		{
			t = 0.5f;
		}
		UIK_ImageST(bxh_bg[i - 1], box->x, box->y, box->w, box->h, 0.0f, 0.5f - t, 1.0f, 0.5f + t);
	}
	else
	{
		/* plain: two tones, so light and dark crosshairs both read */
		UIK_FillRect(box->x, box->y, box->w, box->h, bg1);
		for (i = 0; i < 4; i++)
		{
			UIK_FillRect(box->x + box->w * i / 4.0f, box->y + box->h * 0.5f, box->w / 8.0f, box->h * 0.5f, bg2);
		}
	}
	UIK_DrawFrame(box->x, box->y, box->w, box->h, 1.0f, uik_theme.panelBorder);

	BXH_UpdateScale();
	cx = box->x + box->w * 0.5f + BXH_Value("cg_crosshairX") * bxh_scaleX;
	cy = box->y + box->h * 0.5f + BXH_Value("cg_crosshairY") * bxh_scaleY;

	UIK_PushClip(box->x + 1.0f, box->y + 1.0f, box->w - 2.0f, box->h - 2.0f);

	/* decoration first, like cgame */
	action = BXH_Int("ch_crosshairDecorAction");
	BXH_Color("ch_crosshairDecor", action, BXH_Value("ch_crosshairDecorActionTime"), color);
	color[3] = 1.0f - BXH_Value("ch_crosshairDecorOpaque");
	if (action & BXH_DECOR_SHOW)
	{
		color[3] = BXH_HitVisibility(color[3], BXH_Value("ch_crosshairDecorActionTime"));
	}
	size = BXH_Value("ch_crosshairDecorSize");
	if (action & BXH_DECOR_PULSE)
	{
		size *= BXH_Pulse(BXH_Value("ch_crosshairDecorActionTime"), BXH_Value("ch_crosshairDecorActionScale"), bxh_hitTime);
	}
	BXH_DrawPart(BXH_DecorShader(), cx, cy, size, color);

	/* crosshair */
	action = BXH_Int("ch_crosshairAction");
	if (BXH_Int("cg_crosshairHealth"))
	{
		BXH_HealthColor(bxh_healthSteps[bxh_healthStep], color);
	}
	else
	{
		BXH_Color("ch_crosshair", action, BXH_Value("ch_crosshairActionTime"), color);
	}
	color[3] = 1.0f - BXH_Value("ch_crosshairOpaque");
	if (action & BXH_DECOR_SHOW)
	{
		color[3] = BXH_HitVisibility(color[3], BXH_Value("ch_crosshairActionTime"));
	}
	size = BXH_Value("cg_crosshairSize");
	if (BXH_Int("cg_crosshairPulse"))
	{
		size *= BXH_Pulse(200.0f, 2.0f, bxh_pickupTime);
	}
	else if (action & BXH_DECOR_PULSE)
	{
		size *= BXH_Pulse(BXH_Value("ch_crosshairActionTime"), BXH_Value("ch_crosshairActionScale"), bxh_hitTime);
	}
	BXH_DrawPart(BXH_CrosshairShader(), cx, cy, size, color);

	UIK_PopClip();
}

static void BXH_Hit(int damage)
{
	bxh_hitTime = uis.realtime;
	bxh_hitDamage = damage;
}

qboolean BEUI_DrawCrosshairPreview(const uikRect_t* r, qboolean pinned)
{
	uikRect_t box;
	uikRect_t b;
	qboolean  pinClicked = qfalse;
	float     w;
	int       i;

	/* the box is at least as wide as the "Gun" chip row under it */
	{
		float need = UIK_TextWidth("Gun", UIK_TEXT_SMALL) + 8.0f;

		for (i = 0; i < (int)ARRAY_LEN(bxh_weapons); i++)
		{
			need += UIK_TextWidth(bxh_weapons[i].label, UIK_TEXT_SMALL) + 12.0f + (i ? 2.0f : 0.0f);
		}
		box.w = need > 260.0f ? need : 260.0f;
		if (box.w > r->w - 12.0f)
		{
			box.w = r->w - 12.0f;
		}
	}
	box.x = r->x + 6.0f;
	box.y = r->y + 26.0f;
	box.h = 104.0f;

	UIK_PushId("xhair");

	/* above the box: HIT [H|M|L] PICKUP, PIN at the right (order of the hit colors) */
	b.x = box.x;
	b.y = r->y + 4.0f;
	b.w = 44.0f;
	b.h = 18.0f;
	if (UIK_Button("HIT", &b, UIK_TEXT_NORMAL))
	{
		BXH_Hit(100);
	}
	b.x += b.w + 1.0f;
	b.w = 20.0f;
	if (UIK_Button("H", &b, UIK_TEXT_NORMAL))
	{
		BXH_Hit(65);
	}
	b.x += b.w + 1.0f;
	if (UIK_Button("M", &b, UIK_TEXT_NORMAL))
	{
		BXH_Hit(40);
	}
	b.x += b.w + 1.0f;
	if (UIK_Button("L", &b, UIK_TEXT_NORMAL))
	{
		BXH_Hit(15);
	}
	b.x += b.w + 8.0f;
	b.w = 60.0f;
	if (UIK_Button("PICKUP", &b, UIK_TEXT_NORMAL))
	{
		bxh_pickupTime = uis.realtime;
	}

	b.w = 56.0f;
	b.x = r->x + r->w - b.w - 4.0f;
	if (UIK_Button(pinned ? "UNPIN" : "PIN", &b, UIK_TEXT_NORMAL))
	{
		pinClicked = qtrue;
	}

	BXH_DrawScene(&box);

	/* background switch: arrows over the left / right edge of the box, number at the bottom */
	if (bxh_numBg > 0)
	{
		static vec4_t shade = { 0.0f, 0.0f, 0.0f, 0.5f };
		static vec4_t shadeHot = { 0.0f, 0.0f, 0.0f, 0.75f };
		int   bg = BXH_BgIndex();
		int   count = bxh_numBg + 1;     /* plain + pictures */
		int   delta = 0;
		int   side;
		char  num[8];
		float tw;

		for (side = 0; side < 2; side++)
		{
			uikId_t id = UIK_Id(side ? "bgNext" : "bgPrev");
			qboolean hot;

			b.w = 14.0f;
			b.h = box.h - 2.0f;
			b.y = box.y + 1.0f;
			b.x = side ? box.x + box.w - 1.0f - b.w : box.x + 1.0f;
			if (UIK_ClickNav(id, &b))
			{
				delta = side ? 1 : -1;
				trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
			}
			hot = UIK_IsHotNav(id);
			UIK_FillRect(b.x, b.y, b.w, b.h, hot ? shadeHot : shade);
			UIK_Text(b.x + b.w * 0.5f, b.y + b.h * 0.5f, side ? ">" : "<", UIK_TEXT_NORMAL,
			         UIK_HOT(hot, colorWhite), UIK_ALIGN_CENTER | UIK_VCENTER);
		}
		if (delta)
		{
			bg = (bg + delta + count) % count;
			trap_Cvar_Set("ui_xhairPreviewBg", va("%d", bg));
		}

		Com_sprintf(num, sizeof(num), "%d", bg + 1);
		tw = UIK_TextWidth(num, UIK_TEXT_SMALL) + 10.0f;
		UIK_FillRect(box.x + (box.w - tw) * 0.5f, box.y + box.h - 14.0f, tw, 13.0f, shade);
		UIK_Text(box.x + box.w * 0.5f, box.y + box.h - 7.5f, num, UIK_TEXT_SMALL, colorWhite,
		         UIK_ALIGN_CENTER | UIK_VCENTER);
	}

	/* simulated health while the crosshair is colored by it */
	if (BXH_Int("cg_crosshairHealth"))
	{
		int n = (int)ARRAY_LEN(bxh_healthSteps);

		b.x = box.x + 18.0f;
		b.y = box.y + box.h - 16.0f;
		b.w = 66.0f;
		b.h = 13.0f;
		bxh_healthStep = (bxh_healthStep + UIK_Stepper("xhp", va("HP %d", bxh_healthSteps[bxh_healthStep]), &b) + n) % n;
	}

	/* below the box: gun whose crosshair is previewed; the chips share the box width */
	{
		int   n = (int)ARRAY_LEN(bxh_weapons);
		float cy = box.y + box.h + 6.0f;
		float x0 = box.x + UIK_TextWidth("Gun", UIK_TEXT_SMALL) + 8.0f;
		float natural = 0.0f;
		float extra;
		float cx = x0;

		for (i = 0; i < n; i++)
		{
			natural += UIK_TextWidth(bxh_weapons[i].label, UIK_TEXT_SMALL) + 12.0f;
		}
		extra = (box.x + box.w - x0 - natural - 2.0f * (n - 1)) / n;
		if (extra < 0.0f)
		{
			extra = 0.0f;
		}

		UIK_Text(box.x, cy + 7.0f, "Gun", UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
		for (i = 0; i < n; i++)
		{
			float minW = UIK_TextWidth(bxh_weapons[i].label, UIK_TEXT_SMALL) + 12.0f + extra;

			if (UIK_ChipEx(bxh_weapons[i].label, bxh_weapon == i, cx, cy, minW, &w))
			{
				bxh_weapon = i;
			}
			cx += w + 2.0f;
		}
	}
	UIK_PopId();
	return pinClicked;
}
