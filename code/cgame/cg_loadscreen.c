/*
===========================================================================
cg_loadscreen.c - loading screen of the BE new menu, cgame side

Same panel as the connection screen of ui (be_ui/shared/be_loadscreen.c). What
ui knew about the server when the player connected comes in cvars and stays as it
is; the configstrings fill only what is missing.
===========================================================================
*/

#include "cg_local.h"
#include "../be_ui/shared/be_loadscreen.h"

#define CGL_PATH        "gfx/2d/hudres/rounded/ui/"
#define CGL_CORNER      8.0f        /* "panel" kit: 64 source pixels, 8 per unit (uik_draw.c) */
#define CGL_FONT_DEF    "55"        /* be_newMenuFont: quakelive */

static const char* const cgl_parts9[9] = { "tl", "t", "tr", "l", "c", "r", "bl", "b", "br" };
static const char* const cgl_parts3[3] = { "l", "c", "r" };

/* same sizes and char aspect (2:3) as the UIKit text of the new menu */
static const float cgl_sizes[][2] =
{
	{ 9.0f * 2.0f / 3.0f, 9.0f },     /* BEL_SMALL */
	{ 11.0f * 2.0f / 3.0f, 11.0f },   /* BEL_NORMAL */
	{ 13.0f * 2.0f / 3.0f, 13.0f },   /* BEL_LARGE */
};

static struct
{
	qboolean     ready;
	int          font;
	qhandle_t    panel[2][9];   /* fill, border */
	qhandle_t    pill[3];
	qhandle_t    white;
	qhandle_t    back[2];       /* menu background: under, over */
	qhandle_t    overlay;       /* second layer over it, empty by default (be_ui.shader) */
	qhandle_t    backFade;      /* the same picture that can be translucent */
	qhandle_t    detail;
	float        darken;
	beLoadInfo_t info;
} cgl;

/* --------------------------------------------------------------------- */
/* primitives                                                            */
/* --------------------------------------------------------------------- */

float BEL_XMin(void)
{
	return cgs.screenXmin;
}

float BEL_XMax(void)
{
	return cgs.screenXmax;
}

float BEL_YMin(void)
{
	return cgs.screenYmin;
}

float BEL_YMax(void)
{
	return cgs.screenYmax;
}

int BEL_Milliseconds(void)
{
	return trap_Milliseconds();
}

static void CGL_Pic(qhandle_t shader, float x, float y, float w, float h)
{
	if (!shader || w <= 0.0f || h <= 0.0f)
	{
		return;
	}
	trap_R_DrawStretchPic(x * cgs.screenXScale + cgs.screenXBias, y * cgs.screenYScale + cgs.screenYBias,
	                      w * cgs.screenXScale, h * cgs.screenYScale, 0, 0, 1, 1, shader);
}

void BEL_Panel(float x, float y, float w, float h, const float* fill, const float* border)
{
	const float c = CGL_CORNER;
	const float mw = w - 2.0f * c;
	const float mh = h - 2.0f * c;
	int         b;

	for (b = 0; b < 2; b++)
	{
		const qhandle_t* s = cgl.panel[b];

		if (!(b ? border : fill))
		{
			continue;
		}
		trap_R_SetColor(b ? border : fill);
		CGL_Pic(s[0], x, y, c, c);
		CGL_Pic(s[1], x + c, y, mw, c);
		CGL_Pic(s[2], x + w - c, y, c, c);
		CGL_Pic(s[3], x, y + c, c, mh);
		CGL_Pic(s[4], x + c, y + c, mw, mh);
		CGL_Pic(s[5], x + w - c, y + c, c, mh);
		CGL_Pic(s[6], x, y + h - c, c, c);
		CGL_Pic(s[7], x + c, y + h - c, mw, c);
		CGL_Pic(s[8], x + w - c, y + h - c, c, c);
	}
	trap_R_SetColor(NULL);
}

void BEL_Image(qhandle_t shader, float x, float y, float w, float h, const float* color)
{
	trap_R_SetColor(color);
	CGL_Pic(shader, x, y, w, h);
	trap_R_SetColor(NULL);
}

void BEL_Fill(float x, float y, float w, float h, const float* color)
{
	BEL_Image(cgl.white, x, y, w, h, color);
}

void BEL_Pill(float x, float y, float w, float h, const float* color)
{
	float cap = h * 0.5f;

	if (cap * 2.0f > w)
	{
		cap = w * 0.5f;
	}
	trap_R_SetColor(color);
	CGL_Pic(cgl.pill[0], x, y, cap, h);
	CGL_Pic(cgl.pill[1], x + cap, y, w - 2.0f * cap, h);
	CGL_Pic(cgl.pill[2], x + w - cap, y, cap, h);
	trap_R_SetColor(NULL);
}

/* the text functions scale x and y by the whole screen each */
static float CGL_TextScaleX(void)
{
	return cgs.screenXScale / cgs.screenXScale_Old;
}

static float CGL_TextScaleY(void)
{
	return cgs.screenYScale / cgs.screenYScale_Old;
}

float BEL_TextWidth(const char* text, belSize_t size)
{
	return CG_OSPDrawStringNewTextWidth(text, cgl_sizes[size][0] * CGL_TextScaleX(), cgl_sizes[size][1] * CGL_TextScaleY(),
	                                    DS_PROPORTIONAL, cgl.font) / CGL_TextScaleX();
}

void BEL_Text(float x, float y, const char* text, belSize_t size, const float* color, int flags)
{
	vec4_t shadow;

	Vector4Set(shadow, 0.0f, 0.0f, 0.0f, color[3]);
	CG_OSPDrawStringNew((x * cgs.screenXScale + cgs.screenXBias) / cgs.screenXScale_Old,
	                    (y * cgs.screenYScale + cgs.screenYBias) / cgs.screenYScale_Old,
	                    text, color, shadow,
	                    cgl_sizes[size][0] * CGL_TextScaleX(), cgl_sizes[size][1] * CGL_TextScaleY(),
	                    SCREEN_WIDTH,
	                    DS_PROPORTIONAL | DS_VCENTER | ((flags & BEL_RIGHT) ? DS_HRIGHT : 0) |
	                    ((flags & BEL_SHADOW) ? DS_SHADOW : 0),
	                    cgl.font, NULL, NULL, NULL);
}

/* --------------------------------------------------------------------- */
/* data                                                                  */
/* --------------------------------------------------------------------- */

static void CGL_Assets(void)
{
	vmCvar_t font;
	int      b;
	int      i;

	for (b = 0; b < 2; b++)
	{
		for (i = 0; i < 9; i++)
		{
			cgl.panel[b][i] = trap_R_RegisterShaderNoMip(va(CGL_PATH "panel%s_%s", b ? "_b" : "", cgl_parts9[i]));
		}
	}
	for (i = 0; i < 3; i++)
	{
		cgl.pill[i] = trap_R_RegisterShaderNoMip(va(CGL_PATH "tgl_%s", cgl_parts3[i]));
	}

	cgl.white = trap_R_RegisterShaderNoMip("white");
	/* the new menu's shaders (be_ui.shader), as on the connect screen; a player can override them */
	cgl.back[0] = trap_R_RegisterShaderNoMip("gfx/be_ui/menuback");
	cgl.back[1] = 0;
	cgl.overlay = trap_R_RegisterShaderNoMip("gfx/be_ui/loadoverlay");
	cgl.backFade = trap_R_RegisterShaderNoMip("gfx/be_ui/loadback");
	cgl.detail = trap_R_RegisterShaderNoMip("levelShotDetail");
	{
		char buf[16];

		trap_Cvar_VariableStringBuffer("ui_menuDarken", buf, sizeof(buf));
		cgl.darken = Com_Clamp(0.0f, 1.0f, atof(buf));
	}

	trap_Cvar_Register(&font, "be_newMenuFont", CGL_FONT_DEF, CVAR_ARCHIVE);
	cgl.font = CG_FontIndexFromCvar(&font);
	if (!CG_FontAvailable(cgl.font))
	{
		cgl.font = 2;
	}
}

/* the BEL_* primitives outside the loading screen (demo panel) */
void CG_LoadscreenAssets(void)
{
	static qboolean done;

	if (!done)
	{
		done = qtrue;
		CGL_Assets();
	}
}

static void CGL_InfoInt(const char* info, const char* key, int* out)
{
	const char* v;

	if (*out >= 0)
	{
		return;
	}
	v = Info_ValueForKey(info, key);
	if (v[0])
	{
		*out = atoi(v);
	}
}

/* score of a team from its configstring, -1: not known */
static void CGL_TeamScore(int index, int* out)
{
	const char* cs = CG_ConfigString(index);

	if (*out < 0 && cs[0] && atoi(cs) != SCORE_NOT_PRESENT)
	{
		*out = atoi(cs);
	}
}

static void CGL_Names(beLoadInfo_t* li)
{
	char        name[64];
	const char* cs;
	qboolean    fill = li->names[0] ? qfalse : qtrue;
	qboolean    teamGame = li->gametype >= GT_TEAM ? qtrue : qfalse;
	int         count = 0;
	int         i;

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		cs = CG_ConfigString(CS_PLAYERS + i);
		/* not us: the server has us in already */
		if (!cs[0] || (i == cg.clientNum && !cg.demoPlayback))
		{
			continue;
		}
		count++;
		if (fill)
		{
			/* in a team game the "t" of the configstring puts the name into its column, as the
			   connection screen does with Players_Red / Players_Blue of the server */
			const int team = teamGame ? atoi(Info_ValueForKey(cs, "t")) : TEAM_FREE;
			const char mark = team == TEAM_RED ? BEL_TEAM_RED : team == TEAM_BLUE ? BEL_TEAM_BLUE : BEL_TEAM_NONE;

			if (mark != BEL_TEAM_NONE)
			{
				li->teams = qtrue;
			}
			Q_strncpyz(name, CG_ConfigStringName(cs), sizeof(name));
			BE_LoadAddName(li, name, mark);
		}
	}
	if (li->players < 0)
	{
		li->players = count;
	}
	if (li->teams)
	{
		CGL_TeamScore(CS_SCORES1, &li->scoreRed);
		CGL_TeamScore(CS_SCORES2, &li->scoreBlue);
	}
}

/* once per loading: the picture does not change after that */
static void CGL_Setup(void)
{
	static char   buf[BEL_PACK_SIZE];
	beLoadInfo_t* li = &cgl.info;
	const char*   info = CG_ConfigString(CS_SERVERINFO);
	char          map[MAX_QPATH];
	qboolean      local;

	cgl.ready = qtrue;
	CGL_Assets();

	BE_LoadInit(li);
	trap_Cvar_VariableStringBuffer(BEL_CVAR_SERVER, buf, sizeof(buf));
	BE_LoadUnpack(li, buf);
	li->cheatsEnabled = atoi(Info_ValueForKey(CG_ConfigString(CS_SYSTEMINFO), "sv_cheats")) ? qtrue : qfalse;
	trap_Cvar_VariableStringBuffer(BEL_CVAR_PLAYERS, li->names, sizeof(li->names));
	trap_Cvar_VariableStringBuffer(BEL_CVAR_TIP, li->tip, sizeof(li->tip));
	trap_Cvar_VariableStringBuffer(BEL_CVAR_THEME, buf, sizeof(buf));
	BE_LoadTheme(li, buf);
	{
		vec4_t c;

		if (CG_ParseColorStr(cg_redTeamColor.string, c))
		{
			VectorCopy(c, li->teamRed);
		}
		if (CG_ParseColorStr(cg_blueTeamColor.string, c))
		{
			VectorCopy(c, li->teamBlue);
		}
	}

	/* the map is the only thing that has to be right */
	Q_strncpyz(map, Info_ValueForKey(info, "mapname"), sizeof(map));
	if (Q_stricmp(li->map, map))
	{
		Q_strncpyz(li->map, map, sizeof(li->map));
		li->mapTitle[0] = 0;
		li->gametype = li->timelimit = li->fraglimit = li->capturelimit = -1;
	}
	if (!li->mapTitle[0])
	{
		Q_strncpyz(li->mapTitle, CG_ConfigString(CS_MESSAGE), sizeof(li->mapTitle));
		Q_CleanStr(li->mapTitle);
	}

	trap_Cvar_VariableStringBuffer("sv_running", buf, sizeof(buf));
	local = atoi(buf) ? qtrue : qfalse;
	if (!li->host[0])
	{
		Q_strncpyz(li->host, local ? "Local game" : Info_ValueForKey(info, "sv_hostname"), sizeof(li->host));
	}
	if (!li->mod[0])
	{
		Q_strncpyz(li->mod, Info_ValueForKey(info, "gamename"), sizeof(li->mod));
	}
	CGL_InfoInt(info, "g_gametype", &li->gametype);
	CGL_InfoInt(info, "timelimit", &li->timelimit);
	CGL_InfoInt(info, "fraglimit", &li->fraglimit);
	CGL_InfoInt(info, "capturelimit", &li->capturelimit);
	CGL_InfoInt(info, "sv_maxclients", &li->maxPlayers);
	if (li->players < 0 || (li->players > 0 && !li->names[0]))
	{
		CGL_Names(li);
	}
}

static void CGL_Full(qhandle_t shader, float s, float t)
{
	if (shader)
	{
		trap_R_DrawStretchPic(0, 0, cgs.glconfig.vidWidth, cgs.glconfig.vidHeight, 0, 0, s, t, shader);
	}
}

/*
The menu background. Its shaders are opaque: to fade it out there is a shader of
ours with the same picture (be_ui.shader).
*/
static void CGL_Background(qboolean fading, float alpha)
{
	vec4_t c;

	Vector4Set(c, 1.0f, 1.0f, 1.0f, alpha);
	if (fading)
	{
		trap_R_SetColor(c);
		CGL_Full(cgl.backFade, 1.0f, 1.0f);
	}
	else
	{
		trap_R_SetColor(NULL);
		CGL_Full(cgl.back[0], 1.0f, 1.0f);
		CGL_Full(cgl.back[1], 1.0f, 1.0f);
		CGL_Full(cgl.overlay, 1.0f, 1.0f);
	}
	if (cgl.darken > 0.0f)
	{
		Vector4Set(c, 0.0f, 0.0f, 0.0f, cgl.darken * alpha);
		trap_R_SetColor(c);
		CGL_Full(cgl.white, 1.0f, 1.0f);
	}
	/* modulates what is under it whatever the alpha: not over the game */
	if (be_infoDetail.integer && !fading)
	{
		trap_R_SetColor(NULL);
		CGL_Full(cgl.detail, be_infoDetail.integer == 2 ? 1.0f : 2.5f, be_infoDetail.integer == 2 ? 1.0f : 2.0f);
	}
	trap_R_SetColor(NULL);
}

void CG_LoadScreenDraw(qboolean entering, float progress, float alpha)
{
	static char step[MAX_STRING_CHARS];   /* not va: the panel uses its buffers up */

	if (!cgl.ready)
	{
		CGL_Setup();
	}
	if (entering)
	{
		Q_strncpyz(step, "Entering the game", sizeof(step));
	}
	else if (cg.infoScreenText[0])
	{
		Com_sprintf(step, sizeof(step), "Loading %s", cg.infoScreenText);
	}
	else
	{
		Q_strncpyz(step, "Awaiting snapshot...", sizeof(step));
	}
	cgl.info.stage = cg.demoPlayback ? "LOADING DEMO" : "LOADING";
	cgl.info.step = step;
	cgl.info.progress = progress;
	CGL_Background(entering, alpha);
	BE_LoadScreenDraw(&cgl.info, alpha);
}

/* be_newMenu is latched: the cvar has the value the menu runs with */
qboolean CG_LoadScreenActive(void)
{
	static int active = -1;

	if (active < 0)
	{
		char buf[8];

		trap_Cvar_VariableStringBuffer("be_newMenu", buf, sizeof(buf));
		active = atoi(buf) ? 1 : 0;
	}
	return active ? qtrue : qfalse;
}

/* the game has started: the next map of this server is not a new connection */
void CG_LoadScreenDone(void)
{
	if (!CG_LoadScreenActive())
	{
		return;
	}
	trap_Cvar_Set(BEL_CVAR_SERVER, "");
	trap_Cvar_Set(BEL_CVAR_PLAYERS, "");
	trap_Cvar_Set(BEL_CVAR_TIP, "");
}
