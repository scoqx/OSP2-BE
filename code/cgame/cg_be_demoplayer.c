/*
===========================================================================
cg_be_demoplayer.c - control panel while a demo is played (cg_demoPanel)

  [timeline: time, frags / deaths / match marks, playhead, duration]
  [Rec][<] name [>][cam 1st ^]     [|<<][-10][|<][||][>|][+10] [-] 1x [+]     [view][gear][hide][menu][x]
  Play / pause is on the center of the bar. Icons with a tip over them (tools/make_demo_icons.py). The
  camera button opens the list of cameras, the name the list of players; the name takes the room that is
  left before the transport. Chat is in View.

Drawn with the BEL_* primitives of the BE loading screen and the menu theme
(ui writes it to BEL_CVAR_THEME before "demo"), so it looks like the menu.

- Input: KEYCATCH_CGAME while the panel is on. Moving the mouse shows the
  panel, it hides itself after cg_demoPanelHide ms (cg_demoPanel 1).
  Esc leaves the demo as usual, H hides and shows the panel,
  "demopanel" gives the keys back to the binds until it is typed again.
- Time: "timescale" (Quake3e pauses a demo at 0). Seeking forward plays fast
  and muted up to the target. Seeking back is cgame's own reading of the
  demo file from a keyframe (cg_be_demorewind.c), the engine stays where it
  is. Until that index has the place, or for another demo, it restarts the
  demo (ui_beDemo, written by the DEMOS menu) and plays fast from the start;
  what has to survive the restart goes through the cg_demoSeek* cvars.
- Timeline: the demo file is read in the background (be_demoscan.c,
  BDS_EVENTS) for the duration and the obituaries.
- View: first / third person of the recorded player, chase or eyes of
  another player (entity based, as far as the demo has him), orbit around
  him, free camera. The View popup (cg_demoView) changes what is drawn in
  demos only: the cgame copies of the game cvars, not the cvars.
===========================================================================
*/

#include "cg_local.h"
#include "../qcommon/qcommon.h"
#include "../ui/keycodes.h"
#include "../be_ui/shared/be_loadscreen.h"
#include "../be_ui/shared/be_demoscan.h"

void CG_LoadscreenAssets(void);

#define DP_CAM_FIRST   0
#define DP_CAM_THIRD   1
#define DP_CAM_FREE    2
#define DP_CAM_ORBIT   3   /* around the player, right mouse turns, the wheel zooms */


#define DP_MOVE_FWD    1
#define DP_MOVE_BACK   2
#define DP_MOVE_LEFT   4
#define DP_MOVE_RIGHT  8
#define DP_MOVE_UP     16
#define DP_MOVE_DOWN   32
#define DP_MOVE_FAST   64

#define DP_PANEL_H     58.0f
#define DP_BTN_H       16.0f
#define DP_ICON_W      22.0f    /* an icon button */
#define DP_ICON_GAP    3.0f
#define DP_RIGHT_W     (10.0f + DP_ICON_W * 5.0f + DP_ICON_GAP * 4.0f)   /* margin, Exit .. View */
#define DP_NAME_W      140.0f   /* the most the name gets */
#define DP_CAM_W       56.0f    /* camera button: icon, name, arrow */
#define DP_SCAN_BUDGET 3
#define DP_HURRY_BUDGET 10   /* ms a frame for the scan while a seek waits for the reading */

static const float dp_speeds[] = { 0.1f, 0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f };
static const char* const dp_speedNames[] = { "0.1x", "0.25x", "0.5x", "1x", "2x", "4x", "8x" };
#define DP_NUM_SPEEDS  ((int)(sizeof(dp_speeds) / sizeof(dp_speeds[0])))
#define DP_SPEED_1X    3

typedef struct
{
	qboolean inited;           /* set up for this demo */
	qboolean released;         /* H: no panel and no keys until "demopanel" */
	qboolean restarting;       /* "demo" sent to seek back */

	char     demo[BDS_MAX_PATH];  /* as for "demo", "" unknown */
	char     path[BDS_MAX_PATH];  /* "demos/..." for the scan */
	qboolean scanOk;           /* the scan is of this demo */
	int      firstSnapTime;

	int      speedIdx;
	qboolean paused;
	float    appliedScale;     /* last timescale we set, < 0 none */

	int      seekTarget;       /* server time, 0 none */
	int      pendingSeek;      /* server time a seek waits for the background reading to reach, 0 none */
	int      stepFrom;         /* frame step forward: the snapshot it started on, 0 none */
	int      stepStart;        /* real time it started */
	qboolean muted;
	char     volume[32];       /* s_volume before muting */
	int      unmuteTime;       /* real time s_volume was given back */
	float    volLevel;         /* volume slider 0..1 */
	qboolean volMute;          /* the speaker button */
	qboolean volDrag;          /* the slider knob is held */
	qboolean volHot;           /* the cursor is on the button or the slider: the wheel turns the volume */
	int      volShownTime;     /* real time the cursor was last on them, the slider stays a while after */

	int      pov;              /* client, -1 the recorded player */
	int      eyesAwardsFor;    /* the client the medal flags below are his, -1 none */
	int      eyesAwards;
	qboolean eyesAwardsKnown;
	int      cam;

	/* input */
	float    curX, curY;       /* cursor, real pixels */
	int      lastActivity;
	qboolean click;
	qboolean rmb;
	int      moveKeys;
	qboolean gearOpen;
	qboolean playersOpen;
	qboolean overPanel;
	qboolean hidden;           /* H: the panel is not drawn, its keys still work */
	qboolean viewOpen;         /* View popup */
	qboolean camOpen;          /* camera popup */

	/* free camera */
	vec3_t   freeOrg;
	vec3_t   freeAng;
	int      lastReal;

	/* orbit camera */
	float    orbitYaw, orbitPitch, orbitDist;


	float    alpha;
	int      themeCheck;
	vec4_t   accent, title, text, select;

	char     status[96];
	int      statusTime;
	qboolean musicPending;    /* restart the map music the frame after a seek */
} demoPlayer_t;

static demoPlayer_t dp;
int cg_demoEyesClient = -1;

/* --------------------------------------------------------------------- */
/* helpers                                                               */
/* --------------------------------------------------------------------- */

static qboolean DP_Enabled(void)
{
	/* the killcam sets demoPlayback for its replay: that is not a demo, and the demo view options
	   (cg_demoView) would be written into the live cvars, the HUD gone until a vid_restart */
	return cg.demoPlayback && cg_killcamState == CG_KILLCAM_OFF && cg_demoPanel.integer && cg.snap ? qtrue : qfalse;
}

static qboolean DP_Active(void)
{
	/* the killcam replay owns the view, the keys and the screen */
	return DP_Enabled() && dp.inited && !dp.released && cg_killcamState != CG_KILLCAM_REPLAY ? qtrue : qfalse;
}

static float DP_CvarValue(const char* name)
{
	char buf[32];

	trap_Cvar_VariableStringBuffer(name, buf, sizeof(buf));
	return (float)atof(buf);
}

static void DP_Status(const char* text)
{
	Q_strncpyz(dp.status, text, sizeof(dp.status));
	dp.statusTime = trap_Milliseconds();
}

/* --------------------------------------------------------------------- */
/* View: what is shown while a demo is watched (cg_demoView)             */
/* --------------------------------------------------------------------- */

/* One sign of cg_demoView each: '-' as the game cvar, '0' off, '1' on. The value is put into the cgame copy
   of the cvar only (vmCvar_t), the engine cvar stays as the player has it: nothing goes to his config, the
   menu shows his own values. trap_Cvar_Update writes the copy again only when the engine cvar changes:
   that new value is the player's, it is kept and the override goes on top of it again. */
typedef struct
{
	const char* label;
	vmCvar_t*   cv;
	int         onValue;      /* "on" when the player's own value is 0 */
	int         onBits;       /* added when on */
	int         realInt;      /* the player's own value */
	int         realMod;      /* modificationCount it was read at, -1 never */
	int         applied;      /* the value put in, -1 none */
} dpViewOpt_t;

#define DP_VIEW_HUD        0
#define DP_VIEW_ITEMS      1
#define DP_VIEW_HITBOX     2
#define DP_VIEW_XRAY       3
#define DP_VIEW_INDICATOR  4
#define DP_VIEW_COUNT      5
/* the sign after the cvar options: chat. No cvar, the chat is dropped where it comes in and drawn
   (CG_DemoPlayer_ChatHidden): chat window, console and team chat, SuperHUD chat */
#define DP_VIEW_CHAT       DP_VIEW_COUNT
#define DP_VIEW_SIGNS      (DP_VIEW_COUNT + 1)

/* Only 4-byte fields here. q3asm puts initialized char data into the lit segment and 32-bit data into
   the data segment (HackToSegment), so a char array in this initializer would split the table and move
   its label onto other data. */
static dpViewOpt_t dp_view[DP_VIEW_COUNT] =
{
	{ "HUD", &cg_draw2D, 1, 0, 0, -1, -1 },
	{ "Simple items", &cg_simpleItems, 1, 0, 0, -1, -1 },
	{ "Hitbox", &cg_drawHitBox, 1, 0, 0, -1, -1 },
	{ "Silhouettes", &cg_playerXray, 7, 8, 0, -1, -1 },   /* 8: all players in a demo */
	{ "Player indicator", &cg_teamIndicator, 10, 0, 0, -1, -1 },
};

/* the player's own string of each option (bss, no initializer) */
static char dp_viewRealStr[DP_VIEW_COUNT][MAX_CVAR_VALUE_STRING];

/* '-' / '0' / '1' of an option */
static char DP_ViewSign(int opt)
{
	const char c = opt < (int)strlen(cg_demoView.string) ? cg_demoView.string[opt] : '-';

	return c == '0' || c == '1' ? c : '-';
}

/* the value an option has in the demo */
static int DP_ViewValue(int opt)
{
	const dpViewOpt_t* o = &dp_view[opt];
	const char         sign = DP_ViewSign(opt);

	if (sign == '0')
	{
		return 0;
	}
	if (sign == '1')
	{
		return (o->realInt ? o->realInt : o->onValue) | o->onBits;
	}
	return o->realInt;
}

/* once a frame while a demo is played, after the cvar update */
static void DP_ApplyView(void)
{
	qboolean changed = qfalse;
	int      i;

	for (i = 0; i < DP_VIEW_COUNT; i++)
	{
		dpViewOpt_t* o = &dp_view[i];
		int          v;

		if (o->realMod != o->cv->modificationCount)
		{
			/* the engine has written the player's value into it */
			o->realInt = o->cv->integer;
			Q_strncpyz(dp_viewRealStr[i], o->cv->string, sizeof(dp_viewRealStr[i]));
			o->realMod = o->cv->modificationCount;
			o->applied = -1;
		}
		v = DP_ViewValue(i);
		if (v == o->applied)
		{
			continue;
		}
		o->applied = v;
		o->cv->integer = v;
		o->cv->value = (float)v;
		if (v == o->realInt)
		{
			Q_strncpyz(o->cv->string, dp_viewRealStr[i], sizeof(o->cv->string));
		}
		else
		{
			Q_strncpyz(o->cv->string, va("%d", v), sizeof(o->cv->string));
		}
		changed = qtrue;
	}
	if (changed)
	{
		/* hitboxes, the indicator and the silhouettes are BE features made from these cvars */
		CG_UpdateBeFeatures();
	}
}

/* a click on an option: the opposite of what is shown now, kept for the demos */
static void DP_ViewToggle(int opt)
{
	char signs[DP_VIEW_SIGNS + 1];
	int  i;

	for (i = 0; i < DP_VIEW_SIGNS; i++)
	{
		signs[i] = DP_ViewSign(i);
	}
	signs[DP_VIEW_SIGNS] = 0;
	if (opt == DP_VIEW_CHAT)
	{
		signs[opt] = signs[opt] == '0' ? '-' : '0';
	}
	else
	{
		signs[opt] = DP_ViewValue(opt) ? '0' : '1';
	}
	trap_Cvar_Set("cg_demoView", signs);
	/* the copy of cg_demoView is updated a frame later: put it in now, the button answers at once */
	Q_strncpyz(cg_demoView.string, signs, sizeof(cg_demoView.string));
}

/* the panel is turned off in the demo: the player's own values again */
static void DP_RestoreView(void)
{
	qboolean changed = qfalse;
	int      i;

	for (i = 0; i < DP_VIEW_COUNT; i++)
	{
		dpViewOpt_t* o = &dp_view[i];

		if (o->applied < 0 || o->realMod != o->cv->modificationCount)
		{
			continue;
		}
		o->cv->integer = o->realInt;
		o->cv->value = (float)o->realInt;
		Q_strncpyz(o->cv->string, dp_viewRealStr[i], sizeof(o->cv->string));
		o->applied = -1;
		changed = qtrue;
	}
	if (changed)
	{
		CG_UpdateBeFeatures();
	}
}

static void DP_ViewReset(void)
{
	trap_Cvar_Set("cg_demoView", "------");
	Q_strncpyz(cg_demoView.string, "------", sizeof(cg_demoView.string));
}

/* chat turned off in the View popup while a demo is watched with the panel */
qboolean CG_DemoPlayer_ChatHidden(void)
{
	return DP_Enabled() && DP_ViewSign(DP_VIEW_CHAT) == '0' ? qtrue : qfalse;
}

static void DP_Color(vec4_t out, const vec4_t base, float a)
{
	out[0] = base[0];
	out[1] = base[1];
	out[2] = base[2];
	out[3] = base[3] * a * dp.alpha;
}

static const char* DP_Time(int ms)
{
	int s = ms > 0 ? ms / 1000 : 0;

	if (s >= 3600)
	{
		return va("%d:%02d:%02d", s / 3600, (s / 60) % 60, s % 60);
	}
	return va("%d:%02d", s / 60, s % 60);
}

static void DP_ThemeFallback(const char* cvar, vec4_t out, float r, float g, float b)
{
	char buf[64];

	trap_Cvar_VariableStringBuffer(cvar, buf, sizeof(buf));
	if (!buf[0] || !CG_ParseColorStr(buf, out))
	{
		Vector4Set(out, r, g, b, 1.0f);
	}
	out[3] = 1.0f;
}

static void DP_ReadTheme(void)
{
	char        buf[64];
	const char* s;

	DP_ThemeFallback("ui_themeColor2", dp.accent, 1.0f, 0.2f, 0.2f);
	DP_ThemeFallback("ui_themeColor", dp.title, 1.0f, 1.0f, 1.0f);
	DP_ThemeFallback("ui_textColor", dp.text, 1.0f, 1.0f, 1.0f);
	DP_ThemeFallback("ui_selectionColor", dp.select, 1.0f, 0.67f, 0.67f);

	/* exactly what the menu shows, when the menu has written it */
	trap_Cvar_VariableStringBuffer(BEL_CVAR_THEME, buf, sizeof(buf));
	if (buf[0])
	{
		s = BE_ParseHexColor(buf, dp.accent);
		s = BE_ParseHexColor(s, dp.title);
		s = BE_ParseHexColor(s, dp.text);
		BE_ParseHexColor(s, dp.select);
	}
}

static int DP_Recorder(void)
{
	return cg.snap ? cg.snap->ps.clientNum : 0;
}

static int DP_PovClient(void)
{
	return dp.pov >= 0 ? dp.pov : DP_Recorder();
}

/* the demo has the player now: the recorder, or one in the snapshot */
static qboolean DP_Watchable(int client)
{
	const centity_t* cent;

	if (client == DP_Recorder())
	{
		return qtrue;
	}
	if (client < 0 || client >= MAX_CLIENTS || !cgs.clientinfo[client].infoValid ||
	        cgs.clientinfo[client].team == TEAM_SPECTATOR)
	{
		return qfalse;
	}
	cent = &cg_entities[client];
	return cent->currentValid && !(cent->currentState.eFlags & EF_NODRAW) ? qtrue : qfalse;
}

static const char* DP_Name(int client)
{
	if (client < 0 || client >= MAX_CLIENTS || !cgs.clientinfo[client].infoValid)
	{
		return "?";
	}
	return cgs.clientinfo[client].name;
}

/* first and last server time of the demo as far as known */
static void DP_Span(int* first, int* last, qboolean* exact)
{
	const bdsInfo_t* info = BDS_Info();

	*exact = qfalse;
	if (dp.scanOk && info->firstTime)
	{
		*first = info->firstTime;
		*last  = info->lastTime;
		*exact = BDS_State() == BDS_DONE;
	}
	else
	{
		*first = dp.firstSnapTime;
		*last  = cg.time;
	}
	if (*last < cg.time)
	{
		*last = cg.time;
	}
	if (*last <= *first)
	{
		*last = *first + 1;
	}
}

/* --------------------------------------------------------------------- */
/* time                                                                  */
/* --------------------------------------------------------------------- */

static void DP_Mute(void)
{
	if (!dp.muted)
	{
		trap_Cvar_VariableStringBuffer("s_volume", dp.volume, sizeof(dp.volume));
		trap_Cvar_Set("s_volume", "0");
		dp.muted = qtrue;
	}
}

static void DP_Unmute(void)
{
	if (dp.muted)
	{
		trap_Cvar_Set("s_volume", dp.volume[0] ? dp.volume : "0.8");
		dp.muted = qfalse;
		dp.unmuteTime = trap_Milliseconds();
	}
}

/* Voice (VoIP) in the demo: only engines with VoIP (ioq3 and forks) have cl_voip, quake3e does not.
   The engine checks cl_voip for every voice packet, demos too, so a toggle is heard at once. The player's
   own value waits in cg_demoVoipSaved and comes back when the demo is left; the cvar outlives the
   cgame restart of a seek back. */
static qboolean DP_HasVoip(void)
{
	char buf[8];

	trap_Cvar_VariableStringBuffer("cl_voip", buf, sizeof(buf));
	return buf[0] ? qtrue : qfalse;
}

static qboolean DP_VoipOn(void)
{
	return DP_CvarValue("cl_voip") != 0.0f;
}

static void DP_VoipToggle(void)
{
	char saved[8];
	const qboolean on = DP_VoipOn();

	trap_Cvar_VariableStringBuffer("cg_demoVoipSaved", saved, sizeof(saved));
	if (!saved[0])
	{
		trap_Cvar_Set("cg_demoVoipSaved", on ? "1" : "0");
	}
	trap_Cvar_Set("cl_voip", on ? "0" : "1");
}

static void DP_VoipRestore(void)
{
	char saved[8];

	trap_Cvar_VariableStringBuffer("cg_demoVoipSaved", saved, sizeof(saved));
	if (saved[0])
	{
		trap_Cvar_Set("cl_voip", saved);
		trap_Cvar_Set("cg_demoVoipSaved", "");
	}
}

/* Volume: the slider is s_volume. Music is not under s_volume (the engine mixes it apart), so a
   s_musicVolume that is not 0 follows in proportion: it keeps its share of the game volume. s_ambient
   is an on/off of the map's ambient loops, they are game sounds and s_volume covers them.
   The player's own s_volume and s_musicVolume wait in cg_demoVolSaved from the first touch and come back
   when the demo is left; cg_demoVolState keeps the slider over the cgame restart of a seek back. */
static void DP_VolSaved(float* vol, float* mus)
{
	char buf[64];

	*vol = *mus = -1.0f;
	trap_Cvar_VariableStringBuffer("cg_demoVolSaved", buf, sizeof(buf));
	if (buf[0])
	{
		Q_sscanf(buf, "%f %f", vol, mus);
	}
}

/* s_volume as the player hears it, the value under the panel's own mute of a seek */
static float DP_GameVolume(void)
{
	return dp.muted ? (float)atof(dp.volume[0] ? dp.volume : "0.8") : DP_CvarValue("s_volume");
}

static void DP_VolApply(void)
{
	float vol0, mus0, eff;
	const char* s;

	DP_VolSaved(&vol0, &mus0);
	if (vol0 < 0.0f)
	{
		vol0 = DP_GameVolume();
		mus0 = DP_CvarValue("s_musicVolume");
		trap_Cvar_Set("cg_demoVolSaved", va("%g %g", vol0, mus0));
	}
	dp.volLevel = Com_Clamp(0.0f, 1.0f, dp.volLevel);
	eff = dp.volMute ? 0.0f : dp.volLevel;
	s   = va("%.3f", eff);
	if (dp.muted)
	{
		Q_strncpyz(dp.volume, s, sizeof(dp.volume));   /* given back when the seek is over */
	}
	else
	{
		trap_Cvar_Set("s_volume", s);
	}
	if (mus0 > 0.0f)
	{
		const float mus = vol0 > 0.001f ? mus0 * eff / vol0 : mus0 * eff;

		trap_Cvar_Set("s_musicVolume", va("%.3f", Com_Clamp(0.0f, 1.0f, mus)));
	}
	trap_Cvar_Set("cg_demoVolState", va("%.3f %d", dp.volLevel, dp.volMute ? 1 : 0));
}

static void DP_VolSet(float level)
{
	dp.volLevel = level;
	if (level > 0.0f)
	{
		dp.volMute = qfalse;   /* moving the slider up is heard */
	}
	DP_VolApply();
}

static void DP_VolToggleMute(void)
{
	if (dp.volMute || dp.volLevel <= 0.0f)
	{
		dp.volMute = qfalse;
		if (dp.volLevel <= 0.0f)
		{
			dp.volLevel = 0.5f;   /* unmuting a slider at 0 */
		}
	}
	else
	{
		dp.volMute = qtrue;
	}
	DP_VolApply();
}

/* not touched yet: the slider shows the game volume as it is (the console may change it) */
static void DP_VolSync(void)
{
	char buf[8];

	trap_Cvar_VariableStringBuffer("cg_demoVolSaved", buf, sizeof(buf));
	if (!buf[0])
	{
		dp.volLevel = Com_Clamp(0.0f, 1.0f, DP_GameVolume());
		dp.volMute  = qfalse;
	}
}

static void DP_VolRestore(void)
{
	float vol0, mus0;

	DP_VolSaved(&vol0, &mus0);
	if (vol0 >= 0.0f)
	{
		trap_Cvar_Set("s_volume", va("%g", vol0));
		if (mus0 >= 0.0f)
		{
			trap_Cvar_Set("s_musicVolume", va("%g", mus0));
		}
	}
	trap_Cvar_Set("cg_demoVolSaved", "");
	trap_Cvar_Set("cg_demoVolState", "");
}

/* s_volume 0 is the panel's own while it seeks (or a seek restarts the demo, or the volume is on its way
   back): not the player's choice, no hint about cg_visualSounds */
qboolean CG_DemoPlayer_MutesSound(void)
{
	char buf[8];

	/* the restart of a seek back: cgame starts again, the demo is muted by the first half */
	trap_Cvar_VariableStringBuffer("cg_demoSeekActive", buf, sizeof(buf));
	if (atoi(buf) != 0)
	{
		return qtrue;
	}
	if (!cg.demoPlayback)
	{
		return qfalse;
	}
	return dp.muted || (dp.unmuteTime && trap_Milliseconds() - dp.unmuteTime < 1000) ? qtrue : qfalse;
}

/* The seek is there: what piled up while flying over the demo goes, the view starts clean from this frame.
   The sounds started muted are still on their channels, s_stop clears them. It runs from the command buffer
   at the start of the next frame, so the volume comes back after it, the same way, and nothing is heard. */
static void DP_SeekDone(void)
{
	dp.seekTarget = 0;
	/* the engine's fast play drops the commands it goes past: configstrings and scores from the index */
	CG_DemoRewind_SyncAfterSeek();
	if (dp.muted)
	{
		trap_SendConsoleCommand(va("s_stop\nset s_volume %s\n", dp.volume[0] ? dp.volume : "0.8"));
		dp.muted = qfalse;
		dp.unmuteTime = trap_Milliseconds();
	}
	else
	{
		trap_SendConsoleCommand("s_stop\n");
	}
	dp.musicPending = qtrue;

	cg.soundBufferOut = cg.soundBufferIn;   /* queued announcer and reward sounds */
	CG_InitLocalEntities();                 /* explosions, gibs, brass, plums */
	CG_ClearParticles();
	CG_LGTrailReset();
	cg.rewardStack = 0;
	cg.rewardTime = 0;
	cg.centerPrintTime = 0;
	cg.damageTime = 0;
}

#define DP_SEEK_SHARE    0.25f    /* of the way left, played in one frame */
#define DP_SEEK_MIN_STEP 50.0f    /* ms of the demo a frame at least: the end is reached */
#define DP_SEEK_MAX_STEP 5000.0f  /* ms of the demo a frame at most: the engine clamps to it */

/* The speed of a seek by the way left: far - up to seconds of the demo a frame, near - slower, so it stops
   on the target. A long seek takes about a second, a short one a few frames. cg_demoSeekSpeed > 0 caps it. */
static float DP_SeekScale(void)
{
	static int lastReal;
	const int  now  = trap_Milliseconds();
	const int  left = dp.seekTarget - cg.time;
	float      dt, step, scale;

	dt = (float)(now - lastReal);
	lastReal = now;
	if (dt < 1.0f || dt > 100.0f)
	{
		dt = 16.0f;
	}
	step = left * DP_SEEK_SHARE;
	if (step < DP_SEEK_MIN_STEP)
	{
		step = DP_SEEK_MIN_STEP;
	}
	if (step > DP_SEEK_MAX_STEP)
	{
		step = DP_SEEK_MAX_STEP;
	}
	scale = step / dt;
	if (cg_demoSeekSpeed.value > 0.0f && scale > cg_demoSeekSpeed.value)
	{
		scale = cg_demoSeekSpeed.value;
	}
	return scale < 1.0f ? 1.0f : scale;
}

#define DP_STEP_SCALE 0.25f   /* a frame step forward plays this slow, so it stops close to the snapshot */

static void DP_ApplyTimescale(void)
{
	float want;

	/* a rewound demo keeps the engine still and plays on its own clock */
	if (CG_DemoRewind_Active())
	{
		CG_DemoRewind_SetSpeed(dp.paused || dp.pendingSeek ? 0.0f : dp_speeds[dp.speedIdx]);
		if (dp.appliedScale != 0.0f)
		{
			trap_Cvar_Set("timescale", "0");
			dp.appliedScale = 0.0f;
		}
		return;
	}

	if (dp.pendingSeek)
	{
		want = 0.0f;
	}
	else if (dp.stepFrom)
	{
		want = DP_STEP_SCALE;
	}
	else if (dp.seekTarget)
	{
		want = DP_SeekScale();
		/* every frame it changes: only when it is worth a cvar set */
		if (dp.appliedScale > 0.0f && fabs(want - dp.appliedScale) < dp.appliedScale * 0.05f)
		{
			want = dp.appliedScale;
		}
	}
	else if (dp.paused)
	{
		want = 0.0f;
	}
	else
	{
		want = dp_speeds[dp.speedIdx];
	}
	if (want != dp.appliedScale)
	{
		trap_Cvar_Set("timescale", va("%.2f", want));
		dp.appliedScale = want;
	}
}

static void DP_CancelPendingSeek(void)
{
	if (dp.pendingSeek)
	{
		dp.pendingSeek = 0;
		CG_DemoRewind_Hurry(qfalse);
	}
}

/* The background reading has not got to the target yet: wait for it, the demo stands still, instead of
   restarting the demo (a cgame reload). qfalse: nothing to wait for. */
static qboolean DP_WaitForReading(int target)
{
	if (!dp.path[0] || !CG_DemoRewind_Indexing())
	{
		return qfalse;
	}
	dp.pendingSeek = target;
	dp.seekTarget = 0;
	CG_DemoRewind_Hurry(qtrue);
	return qtrue;
}

/* 0..1 of the background reading: the timeline scan, then the index for seeking back */
static float DP_LoadProgress(void)
{
	const float scan = BDS_State() == BDS_RUNNING ? BDS_Progress() : 1.0f;

	return (scan + CG_DemoRewind_IndexProgress()) * 0.5f;
}

static void DP_SeekTo(int target)
{
	int first, last;
	qboolean exact;

	DP_CancelPendingSeek();
	DP_Span(&first, &last, &exact);
	if (target < first)
	{
		target = first;
	}
	if (exact && target > last - 500)
	{
		target = last - 500;
	}

	if (target >= cg.time - 100)
	{
		if (target - cg.time < 300)
		{
			return;
		}
		/* forward in a rewound demo: to the place there, or back to the engine first */
		if (CG_DemoRewind_Active())
		{
			const int engineTime = CG_DemoRewind_EngineTime();

			DP_Mute();
			dp.seekTarget = 0;
			if (!CG_DemoRewind_SeekTo(target < engineTime ? target : engineTime) && target < engineTime && DP_WaitForReading(target))
			{
				return;
			}
			if (target - engineTime < 300)
			{
				DP_SeekDone();
				return;
			}
		}
		/* forward: play fast and muted up to it */
		dp.seekTarget = target;
		DP_Mute();
		return;
	}

	/* back: from cgame's own reading of the demo, the engine stops where it is */
	DP_Mute();
	if (CG_DemoRewind_SeekTo(target))
	{
		DP_SeekDone();
		return;
	}
	if (DP_WaitForReading(target))
	{
		return;
	}

	/* or restart the demo and play fast from the start */
	if (!dp.demo[0])
	{
		DP_Unmute();
		DP_Status("Seeking back works for demos started from the DEMOS menu");
		return;
	}
	trap_Cvar_Set("cg_demoSeekActive", "1");
	trap_Cvar_Set("cg_demoSeekTarget", va("%d", target));
	trap_Cvar_Set("cg_demoSeekSpeedIdx", va("%d", dp.speedIdx));
	trap_Cvar_Set("cg_demoSeekPaused", dp.paused ? "1" : "0");
	trap_Cvar_Set("cg_demoSeekPov", va("%d", dp.pov));
	trap_Cvar_Set("cg_demoSeekCam", va("%d", dp.cam));
	trap_Cvar_Set("cg_demoSeekVolume", dp.volume);
	trap_Cvar_Set("cg_demoSeekDemo", dp.demo);
	trap_Cvar_Set("cg_demoSeekView", va("%.1f %.1f %.1f %.1f %.1f %.1f", dp.freeOrg[0], dp.freeOrg[1], dp.freeOrg[2],
	                                     dp.freeAng[0], dp.freeAng[1], dp.freeAng[2]));
	trap_Cvar_Set("cg_demoSeekOrbit", va("%.1f %.1f %.1f", dp.orbitYaw, dp.orbitPitch, dp.orbitDist));
	dp.restarting = qtrue;
	trap_SendConsoleCommand(va("demo \"%s\"\n", dp.demo));
}

static void DP_SeekStep(int dir)
{
	const int step = (cg_demoSeekStep.integer > 0 ? cg_demoSeekStep.integer : 10) * 1000;
	const int from = dp.pendingSeek ? dp.pendingSeek : dp.seekTarget ? dp.seekTarget : cg.time;

	DP_SeekTo(from + dir * step);
}

/* One snapshot back or forward, paused after it. Back - from cgame's own reading of the demo; forward in a
   rewound demo - the same, otherwise the engine plays slowly until the next snapshot comes. */
static void DP_FrameStep(int dir)
{
	int interval = 50;

	if (!cg.snap || dp.seekTarget || dp.pendingSeek)
	{
		return;
	}
	dp.paused = qtrue;
	dp.stepFrom = 0;
	if (cg.nextSnap && cg.nextSnap->serverTime > cg.snap->serverTime)
	{
		interval = cg.nextSnap->serverTime - cg.snap->serverTime;
	}
	interval = interval < 8 ? 8 : interval > 200 ? 200 : interval;

	if (dir < 0)
	{
		/* The seek stops on the first snapshot at or after its target. Between two snapshots: back to the one
		   shown. On it: a snapshot interval before it, more if the demo skipped snapshots there. */
		const int from = cg.snap->serverTime;
		int first, last, i;
		qboolean exact;

		DP_Span(&first, &last, &exact);
		if (cg.time > from + 2)
		{
			if (!CG_DemoRewind_SeekTo(from))
			{
				DP_Status("Frame back: the demo is not indexed that far yet");
			}
			return;
		}
		for (i = 1; i <= 4; i++)
		{
			const int target = from - interval * i;

			if (target < first)
			{
				return;
			}
			if (!CG_DemoRewind_SeekTo(target))
			{
				DP_Status("Frame back: the demo is not indexed that far yet");
				return;
			}
			if (!cg.snap || cg.snap->serverTime < from)
			{
				return;
			}
		}
		return;
	}

	if (CG_DemoRewind_Active())
	{
		const int target = cg.nextSnap && cg.nextSnap->serverTime > cg.time ? cg.nextSnap->serverTime : cg.time + 1;

		CG_DemoRewind_SeekTo(target);
		return;
	}
	dp.stepFrom  = cg.snap->serverTime;
	dp.stepStart = trap_Milliseconds();
}

static void DP_SetSpeed(int idx)
{
	if (idx < 0)
	{
		idx = 0;
	}
	if (idx >= DP_NUM_SPEEDS)
	{
		idx = DP_NUM_SPEEDS - 1;
	}
	dp.speedIdx = idx;
	dp.paused   = qfalse;
}

/* --------------------------------------------------------------------- */
/* view                                                                  */
/* --------------------------------------------------------------------- */

static void DP_CyclePov(int dir)
{
	const int rec = DP_Recorder();
	int cur = DP_PovClient();
	int i;

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		cur = (cur + dir + MAX_CLIENTS) % MAX_CLIENTS;
		if (DP_Watchable(cur))
		{
			dp.pov = (cur == rec) ? -1 : cur;
			return;
		}
	}
	dp.pov = -1;
}

static void DP_SetCam(int cam)
{
	if (cam == DP_CAM_FREE && dp.cam != DP_CAM_FREE)
	{
		VectorCopy(cg.refdef.vieworg, dp.freeOrg);
		VectorCopy(cg.refdefViewAngles, dp.freeAng);
		dp.freeAng[ROLL] = 0.0f;
	}
	if (cam == DP_CAM_ORBIT && dp.cam != DP_CAM_ORBIT)
	{
		/* behind him as he looks now, a little from above */
		dp.orbitYaw   = cg.refdefViewAngles[YAW] + 180.0f;
		dp.orbitPitch = 18.0f;
		if (dp.orbitDist < 32.0f)
		{
			dp.orbitDist = 140.0f;
		}
	}
	dp.cam = cam;
	dp.moveKeys = 0;
}

/* Menu: the in-game menu (ui_ingamemenu), the panel takes the keys back when it is closed */
static void DP_OpenMenu(void)
{
	dp.gearOpen = qfalse;
	dp.viewOpen = qfalse;
	dp.camOpen = qfalse;
	dp.playersOpen = qfalse;
	dp.rmb = qfalse;
	dp.moveKeys = 0;
	trap_Key_SetCatcher(trap_Key_GetCatcher() & ~KEYCATCH_CGAME);
	trap_SendConsoleCommand("ui_ingamemenu\n");
}

/* the view of the one who recorded the demo, through his eyes */
static void DP_BackToRecorder(void)
{
	dp.pov = -1;
	DP_SetCam(DP_CAM_FIRST);
	dp.playersOpen = qfalse;
}

void CG_DemoPlayer_ViewSetup(void)
{
	/* out of his eyes: his medals are counted anew next time */
	if (cg_demoEyesClient < 0)
	{
		dp.eyesAwardsFor = -1;
	}
	cg_demoEyesClient = -1;
	if (!DP_Active())
	{
		return;
	}
	if (dp.cam != DP_CAM_FIRST || dp.pov >= 0)
	{
		cg.renderingThirdPerson = qtrue;
	}
}

void CG_DemoPlayer_ApplyView(void)
{
	static const vec3_t mins = { -6, -6, -6 };
	static const vec3_t maxs = { 6, 6, 6 };
	vec3_t org, ang, forward, end;
	trace_t tr;

	if (!DP_Active())
	{
		return;
	}

	if (dp.cam == DP_CAM_FREE)
	{
		VectorCopy(dp.freeOrg, org);
		VectorCopy(dp.freeAng, ang);
	}
	else if (dp.cam == DP_CAM_ORBIT)
	{
		static const vec3_t omins = { -4, -4, -4 };
		static const vec3_t omaxs = { 4, 4, 4 };
		vec3_t focus, dir;
		int    subject = DP_Recorder();

		/* the picked player while the demo has him, else the recorder */
		if (dp.pov >= 0 && DP_Watchable(dp.pov))
		{
			subject = dp.pov;
			VectorCopy(cg_entities[subject].lerpOrigin, focus);
		}
		else
		{
			VectorCopy(cg.predictedPlayerState.origin, focus);
		}
		focus[2] += DEFAULT_VIEWHEIGHT;

		ang[PITCH] = -dp.orbitPitch;
		ang[YAW]   = dp.orbitYaw;
		ang[ROLL]  = 0.0f;
		AngleVectors(ang, forward, NULL, NULL);
		VectorMA(focus, dp.orbitDist, forward, end);
		CG_Trace(&tr, focus, omins, omaxs, end, subject, MASK_SOLID);
		VectorCopy(tr.endpos, org);
		if (tr.fraction < 1.0f && Distance(org, focus) > 12.0f)
		{
			/* off the wall a little */
			VectorSubtract(focus, org, dir);
			VectorNormalize(dir);
			VectorMA(org, 8.0f, dir, org);
		}
		/* looking at him */
		VectorSubtract(focus, org, dir);
		vectoangles(dir, ang);
	}
	else if (dp.pov >= 0)
	{
		centity_t* cent = &cg_entities[dp.pov];

		if (!cent->currentValid || (cent->currentState.eFlags & EF_NODRAW))
		{
			return;   /* not in the demo now: the recorded player's view */
		}
		VectorCopy(cent->lerpOrigin, org);
		VectorCopy(cent->lerpAngles, ang);
		org[2] += DEFAULT_VIEWHEIGHT;
		if (dp.cam == DP_CAM_FIRST && !(cent->currentState.eFlags & EF_DEAD))
		{
			/* his eyes: the body is hidden, his gun is in the view */
			const int legsAnim = cent->currentState.legsAnim & ~ANIM_TOGGLEBIT;

			if (legsAnim == LEGS_WALKCR || legsAnim == LEGS_IDLECR)
			{
				org[2] += CROUCH_VIEWHEIGHT - DEFAULT_VIEWHEIGHT;
			}
			ang[ROLL] = 0.0f;
			/* his aim smoothed as in the killcam: the demo is read ahead, so no lag (cg_be_demoaim.c) */
			/* by cg.time, not by the next snapshot: without one (it comes late now and then) the frame was
			   not smoothed and the view jumped between the two */
			CG_DemoAim_Angles(dp.pov, (float)cg.time, ang);
			cg.bobcycle = 0;
			cg.bobfracsin = 0;
			cg.xyspeed = 0;
			cg_demoEyesClient = dp.pov;
			/* his medals, as the killcam has the killer's: only the ones earned from now on */
			if (dp.eyesAwardsFor != dp.pov)
			{
				dp.eyesAwardsFor   = dp.pov;
				dp.eyesAwardsKnown = qfalse;
			}
			CG_EyesCheckAwards(cent, &dp.eyesAwards, &dp.eyesAwardsKnown);
		}
		else
		{
			ang[PITCH] *= 0.5f;
			AngleVectors(ang, forward, NULL, NULL);
			VectorMA(org, -90.0f, forward, end);
			end[2] += 12.0f;
			CG_Trace(&tr, org, mins, maxs, end, dp.pov, MASK_SOLID);
			VectorCopy(tr.endpos, org);
		}
	}
	else
	{
		return;
	}

	VectorCopy(org, cg.refdef.vieworg);
	VectorCopy(ang, cg.refdefViewAngles);
	AnglesToAxis(cg.refdefViewAngles, cg.refdef.viewaxis);
}

static void DP_FreeMove(void)
{
	const int now = trap_Milliseconds();
	float     dt, speed;
	vec3_t    forward, right;

	dt = (now - dp.lastReal) * 0.001f;
	dp.lastReal = now;
	if (dp.cam != DP_CAM_FREE || !dp.moveKeys || dt <= 0.0f || dt > 0.2f)
	{
		return;
	}
	speed = (dp.moveKeys & DP_MOVE_FAST) ? 1000.0f : 400.0f;
	AngleVectors(dp.freeAng, forward, right, NULL);
	if (dp.moveKeys & DP_MOVE_FWD)
	{
		VectorMA(dp.freeOrg, speed * dt, forward, dp.freeOrg);
	}
	if (dp.moveKeys & DP_MOVE_BACK)
	{
		VectorMA(dp.freeOrg, -speed * dt, forward, dp.freeOrg);
	}
	if (dp.moveKeys & DP_MOVE_RIGHT)
	{
		VectorMA(dp.freeOrg, speed * dt, right, dp.freeOrg);
	}
	if (dp.moveKeys & DP_MOVE_LEFT)
	{
		VectorMA(dp.freeOrg, -speed * dt, right, dp.freeOrg);
	}
	/* up and down 30% slower: 280, with Shift 700 */
	if (dp.moveKeys & DP_MOVE_UP)
	{
		dp.freeOrg[2] += speed * 0.7f * dt;
	}
	if (dp.moveKeys & DP_MOVE_DOWN)
	{
		dp.freeOrg[2] -= speed * 0.7f * dt;
	}
}

/* --------------------------------------------------------------------- */
/* frame                                                                 */
/* --------------------------------------------------------------------- */

static void DP_Init(void)
{
	char buf[MAX_QPATH];

	memset(&dp, 0, sizeof(dp));
	dp.inited       = qtrue;
	dp.appliedScale = -1.0f;
	dp.speedIdx     = DP_SPEED_1X;
	dp.pov          = -1;
	dp.eyesAwardsFor = -1;
	dp.firstSnapTime = cg.snap->serverTime;
	dp.lastActivity = trap_Milliseconds();
	dp.lastReal     = dp.lastActivity;
	dp.curX         = cgs.glconfig.vidWidth * 0.5f;
	dp.curY         = cgs.glconfig.vidHeight * 0.75f;

	CG_LoadscreenAssets();
	DP_ReadTheme();
	dp.themeCheck = trap_Milliseconds();

	trap_Cvar_VariableStringBuffer("ui_beDemo", dp.demo, sizeof(dp.demo));
	trap_Cvar_VariableStringBuffer("cg_demoSeekActive", buf, sizeof(buf));
	if (atoi(buf) && !dp.demo[0])
	{
		trap_Cvar_VariableStringBuffer("cg_demoSeekDemo", dp.demo, sizeof(dp.demo));
		trap_Cvar_Set("ui_beDemo", dp.demo);
	}
	if (dp.demo[0])
	{
		Com_sprintf(dp.path, sizeof(dp.path), "demos/%s", dp.demo);
		if (!BDS_Begin(dp.path, BDS_EVENTS))
		{
			dp.path[0] = 0;
		}
		else
		{
			CG_DemoRewind_Begin(dp.path);   /* the keyframes for seeking back */
		}
	}

	/* the second half of a seek back */
	trap_Cvar_VariableStringBuffer("cg_demoSeekActive", buf, sizeof(buf));
	if (atoi(buf))
	{
		char view[128];

		trap_Cvar_Set("cg_demoSeekActive", "0");
		dp.seekTarget = (int)DP_CvarValue("cg_demoSeekTarget");
		dp.speedIdx   = (int)DP_CvarValue("cg_demoSeekSpeedIdx");
		dp.paused     = DP_CvarValue("cg_demoSeekPaused") != 0.0f;
		dp.pov        = (int)DP_CvarValue("cg_demoSeekPov");
		dp.cam        = (int)DP_CvarValue("cg_demoSeekCam");
		trap_Cvar_VariableStringBuffer("cg_demoSeekVolume", dp.volume, sizeof(dp.volume));
		trap_Cvar_VariableStringBuffer("cg_demoSeekView", view, sizeof(view));
		Q_sscanf(view, "%f %f %f %f %f %f", &dp.freeOrg[0], &dp.freeOrg[1], &dp.freeOrg[2],
		         &dp.freeAng[0], &dp.freeAng[1], &dp.freeAng[2]);
		trap_Cvar_VariableStringBuffer("cg_demoSeekOrbit", view, sizeof(view));
		Q_sscanf(view, "%f %f %f", &dp.orbitYaw, &dp.orbitPitch, &dp.orbitDist);
		dp.muted = qtrue;   /* muted by the first half */
		if (dp.speedIdx < 0 || dp.speedIdx >= DP_NUM_SPEEDS)
		{
			dp.speedIdx = DP_SPEED_1X;
		}
		if (dp.cam < DP_CAM_FIRST || dp.cam > DP_CAM_ORBIT)
		{
			dp.cam = DP_CAM_FIRST;
		}
		if (dp.pov < -1 || dp.pov >= MAX_CLIENTS)
		{
			dp.pov = -1;
		}
		trap_Cvar_VariableStringBuffer("cg_demoVolState", view, sizeof(view));
		if (view[0])
		{
			int mute = 0;

			Q_sscanf(view, "%f %i", &dp.volLevel, &mute);
			dp.volLevel = Com_Clamp(0.0f, 1.0f, dp.volLevel);
			dp.volMute  = mute ? qtrue : qfalse;
		}
		if (dp.seekTarget <= cg.time)
		{
			DP_SeekDone();
		}
	}
	else
	{
		/* left over when the game was quit in the middle of a demo */
		DP_VoipRestore();
		DP_VolRestore();
	}
	DP_VolSync();
}

/* once a frame after the snapshots, before the view */
void CG_DemoPlayer_Frame(void)
{
	int catcher;

	/* turned off during the demo: give the keys and the time back */
	if (dp.inited && !dp.released && cg.demoPlayback && !cg_demoPanel.integer)
	{
		dp.released = qtrue;
		DP_CancelPendingSeek();
		dp.cam = DP_CAM_FIRST;
		dp.pov = -1;
		/* a rewound demo goes back to where the engine stands */
		if (CG_DemoRewind_Active())
		{
			CG_DemoRewind_SeekTo(CG_DemoRewind_EngineTime());
		}
		trap_Key_SetCatcher(trap_Key_GetCatcher() & ~KEYCATCH_CGAME);
		trap_Cvar_Set("timescale", "1");
		dp.appliedScale = 1.0f;
		DP_Unmute();
	}
	if (dp.inited && cg.demoPlayback && !cg_demoPanel.integer)
	{
		DP_RestoreView();
	}
	if (!DP_Enabled())
	{
		return;
	}
	if (!dp.inited)
	{
		DP_Init();
	}
	DP_ApplyView();

	/* the background scan, until it is done */
	if (dp.path[0] && BDS_State() == BDS_RUNNING)
	{
		BDS_Tick(dp.pendingSeek ? DP_HURRY_BUDGET : DP_SCAN_BUDGET);
	}
	if (!dp.scanOk && dp.path[0] && BDS_Info()->map[0])
	{
		/* ui_beDemo may be of another demo when this one was started from the console */
		if (!Q_stricmp(va("maps/%s.bsp", BDS_Info()->map), cgs.mapname))
		{
			dp.scanOk = qtrue;
		}
		else
		{
			BDS_Stop();
			CG_DemoRewind_Stop();
			dp.path[0] = 0;
			dp.demo[0] = 0;
		}
	}
	/* after the timeline scan: they read the same file */
	if (dp.path[0] && BDS_State() != BDS_RUNNING)
	{
		CG_DemoRewind_IndexTick();
	}
	/* a seek waiting for the reading: there now, or the reading has ended without it */
	if (dp.pendingSeek)
	{
		const int target = dp.pendingSeek;

		if (CG_DemoRewind_SeekTo(target))
		{
			DP_CancelPendingSeek();
			DP_SeekDone();
		}
		else if (!CG_DemoRewind_Indexing())
		{
			DP_CancelPendingSeek();
			DP_Status("Could not seek there");
			DP_Unmute();
		}
	}

	if (dp.musicPending)
	{
		/* s_stop of the seek has stopped it too */
		dp.musicPending = qfalse;
		CG_StartMusic();
	}
	if (dp.seekTarget && cg.time >= dp.seekTarget)
	{
		DP_SeekDone();
	}
	/* frame step forward: the next snapshot is on, or nothing comes (the end of the demo) */
	if (dp.stepFrom && (!dp.paused || !cg.snap || cg.snap->serverTime != dp.stepFrom || trap_Milliseconds() - dp.stepStart > 1000))
	{
		dp.stepFrom = 0;
	}
	if (dp.released)
	{
		if (dp.seekTarget)
		{
			DP_ApplyTimescale();
		}
		return;
	}
	DP_ApplyTimescale();
	if (cg_killcamState == CG_KILLCAM_REPLAY)
	{
		/* the key-ups went to the killcam */
		dp.moveKeys = 0;
		dp.rmb = qfalse;
		dp.gearOpen = qfalse;
		dp.viewOpen = qfalse;
		dp.camOpen = qfalse;
		dp.playersOpen = qfalse;
	}
	DP_FreeMove();

	if (trap_Milliseconds() - dp.themeCheck > 1000)
	{
		dp.themeCheck = trap_Milliseconds();
		DP_ReadTheme();
	}

	catcher = trap_Key_GetCatcher();
	/* the menu (Menu button) or the console has the keys: the panel takes them back after */
	if (!(catcher & KEYCATCH_CGAME) && !(catcher & (KEYCATCH_UI | KEYCATCH_CONSOLE)))
	{
		trap_Key_SetCatcher(catcher | KEYCATCH_CGAME);
	}
}

void CG_DemoPlayer_Shutdown(void)
{
	if (!dp.inited)
	{
		return;
	}
	BDS_Stop();
	CG_DemoRewind_Stop();
	if (!dp.restarting)
	{
		trap_Cvar_Set("timescale", "1");
		DP_Unmute();
		DP_VoipRestore();
		DP_VolRestore();
	}
	dp.inited = qfalse;
	cg_demoEyesClient = -1;
}

/* H, the Hide button: the panel goes away and comes back, the keys stay with it */
static void DP_SetHidden(qboolean hidden)
{
	dp.hidden = hidden;
	dp.viewOpen = qfalse;
	dp.camOpen = qfalse;
	dp.gearOpen = qfalse;
	dp.playersOpen = qfalse;
	dp.click = qfalse;
	dp.lastActivity = trap_Milliseconds();
	if (hidden)
	{
		CG_Printf("Demo panel hidden: ^3H^7 shows it again (^3demopanel^7 gives the keys back)\n");
	}
}

void CG_DemoPlayer_Toggle_f(void)
{
	if (!cg.demoPlayback || !dp.inited)
	{
		CG_Printf("demopanel: only while a demo is played\n");
		return;
	}
	dp.released = !dp.released;
	dp.lastActivity = trap_Milliseconds();
	dp.hidden = qfalse;
	if (dp.released)
	{
		trap_Key_SetCatcher(trap_Key_GetCatcher() & ~KEYCATCH_CGAME);
		dp.cam = DP_CAM_FIRST;
		dp.pov = -1;
		CG_Printf("Demo panel off, the keys are back to the binds: ^3demopanel^7 turns it on again\n");
	}
}

/* The view is not the recorder's: a picked player or the free camera. The HUD is the recorder's, so then
   SuperHUD draws only its killcam elements (CG_Draw2D), FollowMessage says whom we watch. */
qboolean CG_DemoPlayer_Following(void)
{
	if (!DP_Active() || cg.snap->ps.pm_type == PM_INTERMISSION)
	{
		return qfalse;
	}
	if (dp.cam == DP_CAM_FREE || dp.cam == DP_CAM_ORBIT)
	{
		return qtrue;
	}
	return dp.pov >= 0 && dp.pov != DP_Recorder() && DP_Watchable(dp.pov) ? qtrue : qfalse;
}

/* the player the view follows, -1 - none (the recorder's own view, the free camera) */
int CG_DemoPlayer_FollowClient(void)
{
	if (!CG_DemoPlayer_Following() || dp.cam == DP_CAM_FREE)
	{
		return -1;
	}
	return dp.pov >= 0 ? dp.pov : DP_Recorder();
}

/* the text of the SuperHUD FollowMessage while following */
const char* CG_DemoPlayer_FollowText(void)
{
	const int client = CG_DemoPlayer_FollowClient();

	if (client < 0)
	{
		return "Free camera";
	}
	return va("Following ^7%s", cgs.clientinfo[client].name);
}

/* --------------------------------------------------------------------- */
/* input                                                                 */
/* --------------------------------------------------------------------- */

qboolean CG_DemoPlayer_WantsInput(void)
{
	return DP_Active();
}

/* Esc: the engine took the keys back */
void CG_DemoPlayer_EscapeEvent(void)
{
	if (DP_Active())
	{
		trap_SendConsoleCommand("disconnect\n");
	}
}

static int DP_MoveBit(int key)
{
	switch (key)
	{
		case 'w': return DP_MOVE_FWD;
		case 's': return DP_MOVE_BACK;
		case 'a': return DP_MOVE_LEFT;
		case 'd': return DP_MOVE_RIGHT;
		case 'e': return DP_MOVE_UP;
		case 'q': return DP_MOVE_DOWN;
		case K_SHIFT: return DP_MOVE_FAST;
	}
	return 0;
}

static qboolean DP_KeyIs(int key, const char* command)
{
	const int bound = trap_Key_GetKey(command);
	return bound > 0 && bound == key;
}

void CG_DemoPlayer_KeyEvent(int key, qboolean down)
{
	int bit;

	dp.lastActivity = trap_Milliseconds();

	if (key == K_MOUSE1)
	{
		if (down)
		{
			dp.click = qtrue;
		}
		if (!down)
		{
			dp.volDrag = qfalse;
		}
		return;
	}
	/* the wheel over the volume button or slider turns the volume */
	if ((key == K_MWHEELUP || key == K_MWHEELDOWN) && dp.volHot)
	{
		if (down)
		{
			DP_VolSet(dp.volLevel + (key == K_MWHEELUP ? 0.05f : -0.05f));
			dp.volShownTime = trap_Milliseconds();
		}
		return;
	}
	if (key == K_MOUSE2)
	{
		dp.rmb = down;
		return;
	}

	if (dp.cam == DP_CAM_FREE && (bit = DP_MoveBit(key >= 'A' && key <= 'Z' ? key + 32 : key)) != 0)
	{
		if (down)
		{
			dp.moveKeys |= bit;
		}
		else
		{
			dp.moveKeys &= ~bit;
		}
		return;
	}

	if ((key == K_MWHEELUP || key == K_MWHEELDOWN) && dp.cam == DP_CAM_ORBIT)
	{
		if (down)
		{
			dp.orbitDist = Com_Clamp(32.0f, 800.0f, dp.orbitDist + (key == K_MWHEELUP ? -28.0f : 28.0f));
		}
		return;
	}
	if (DP_KeyIs(key, "+scores"))
	{
		if (down)
		{
			CG_ScoresDown_f();
		}
		else
		{
			CG_ScoresUp_f();
		}
		return;
	}
	if (!down)
	{
		return;
	}
	if (DP_KeyIs(key, "screenshot") || DP_KeyIs(key, "screenshotJPEG") || DP_KeyIs(key, "screenshotPNG"))
	{
		trap_SendConsoleCommand(DP_KeyIs(key, "screenshot") ? "screenshot\n" :
		                        DP_KeyIs(key, "screenshotJPEG") ? "screenshotJPEG\n" : "screenshotPNG\n");
		return;
	}

	switch (key)
	{
		case K_SPACE:
		case 'p':
			dp.paused = !dp.paused;
			dp.stepFrom = 0;
			break;
		case K_LEFTARROW:
		case K_RIGHTARROW:
			if (trap_Key_IsDown(K_CTRL))
			{
				DP_FrameStep(key == K_RIGHTARROW ? 1 : -1);
			}
			else
			{
				DP_SeekStep(key == K_RIGHTARROW ? 1 : -1);
			}
			break;
		case K_UPARROW:
			DP_SetSpeed(dp.speedIdx + 1);
			break;
		case K_DOWNARROW:
			DP_SetSpeed(dp.speedIdx - 1);
			break;
		case K_HOME:
			DP_SeekTo(0);
			break;
		case K_PGUP:
			DP_CyclePov(-1);
			break;
		case K_BACKSPACE:
			DP_BackToRecorder();
			break;
		case K_PGDN:
			DP_CyclePov(1);
			break;
		case '1':
			DP_SetCam(DP_CAM_FIRST);
			break;
		case '2':
			DP_SetCam(DP_CAM_THIRD);
			break;
		case '3':
			DP_SetCam(DP_CAM_ORBIT);
			break;
		case '4':
			DP_SetCam(DP_CAM_FREE);
			break;
		case 'h':
		case 'H':
			DP_SetHidden(!dp.hidden);
			break;
	}
}

void CG_DemoPlayer_MouseEvent(int dx, int dy)
{
	const qboolean shown = dp.alpha > 0.01f && !dp.hidden;

	if (!dp.hidden)
	{
		dp.lastActivity = trap_Milliseconds();
	}

	if (dp.cam == DP_CAM_ORBIT && (dp.rmb || !shown))
	{
		dp.orbitYaw   -= dx * 0.22f;
		dp.orbitPitch += dy * 0.22f;
		dp.orbitPitch  = Com_Clamp(-80.0f, 80.0f, dp.orbitPitch);
		return;
	}
	if (dp.cam == DP_CAM_FREE && (dp.rmb || !shown))
	{
		const float sens = Com_Clamp(0.1f, 100.0f, DP_CvarValue("sensitivity")) * 0.022f;

		dp.freeAng[YAW]   -= dx * sens;
		dp.freeAng[PITCH] += dy * sens;
		if (dp.freeAng[PITCH] > 89.0f)
		{
			dp.freeAng[PITCH] = 89.0f;
		}
		if (dp.freeAng[PITCH] < -89.0f)
		{
			dp.freeAng[PITCH] = -89.0f;
		}
		return;
	}

	dp.curX += dx;
	dp.curY += dy;
	if (dp.curX < 0.0f)
	{
		dp.curX = 0.0f;
	}
	if (dp.curY < 0.0f)
	{
		dp.curY = 0.0f;
	}
	if (dp.curX > cgs.glconfig.vidWidth - 1)
	{
		dp.curX = (float)(cgs.glconfig.vidWidth - 1);
	}
	if (dp.curY > cgs.glconfig.vidHeight - 1)
	{
		dp.curY = (float)(cgs.glconfig.vidHeight - 1);
	}
}

/* --------------------------------------------------------------------- */
/* drawing                                                               */
/* --------------------------------------------------------------------- */

/* cursor in the 640x480 units of BEL_* */
static float DP_MX(void)
{
	return (dp.curX - cgs.screenXBias) / cgs.screenXScale;
}

static float DP_MY(void)
{
	return (dp.curY - cgs.screenYBias) / cgs.screenYScale;
}

static qboolean DP_Hover(float x, float y, float w, float h)
{
	const float mx = DP_MX();
	const float my = DP_MY();
	return dp.alpha > 0.5f && mx >= x && mx < x + w && my >= y && my < y + h;
}

static qboolean DP_TakeClick(float x, float y, float w, float h)
{
	if (dp.click && DP_Hover(x, y, w, h))
	{
		dp.click = qfalse;
		return qtrue;
	}
	return qfalse;
}

static void DP_TextCenter(float cx, float cy, const char* text, belSize_t size, const float* color)
{
	BEL_Text(cx - BEL_TextWidth(text, size) * 0.5f, cy, text, size, color, BEL_LEFT);
}

/* a hint over a control: centered on cx, its middle at cy */
static void DP_Tip(float cx, float cy, const char* text)
{
	const float w = BEL_TextWidth(text, BEL_SMALL) + 10.0f;
	float       x = cx - w * 0.5f;
	vec4_t      bg, c;

	if (x + w > BEL_XMax() - 4.0f)
	{
		x = BEL_XMax() - 4.0f - w;
	}
	Vector4Set(bg, 0.0f, 0.0f, 0.0f, 0.8f * dp.alpha);
	BEL_Pill(x, cy - 6.0f, w, 12.0f, bg);
	DP_Color(c, dp.text, 1.0f);
	BEL_Text(x + 5.0f, cy, text, BEL_SMALL, c, BEL_LEFT);
}

static qboolean DP_Button(float x, float y, float w, const char* label, qboolean on)
{
	const qboolean hot = DP_Hover(x, y, w, DP_BTN_H);
	vec4_t bg, fg;

	if (on)
	{
		DP_Color(bg, dp.accent, hot ? 0.85f : 0.65f);
	}
	else
	{
		DP_Color(bg, dp.accent, hot ? 0.40f : 0.18f);
	}
	BEL_Pill(x, y, w, DP_BTN_H, bg);
	DP_Color(fg, on || hot ? dp.title : dp.text, 1.0f);
	DP_TextCenter(x + w * 0.5f, y + DP_BTN_H * 0.5f, label, BEL_NORMAL, fg);
	return DP_TakeClick(x, y, w, DP_BTN_H);
}

/* icons of the panel (tools/make_demo_icons.py), registered on the first draw */
typedef enum
{
	DP_ICON_START,
	DP_ICON_FRAME_BACK,
	DP_ICON_PLAY,
	DP_ICON_PAUSE,
	DP_ICON_FRAME_FWD,
	DP_ICON_CAMERA,
	DP_ICON_VIEW,
	DP_ICON_GEAR,
	DP_ICON_HIDE,
	DP_ICON_MENU,
	DP_ICON_EXIT,
	DP_ICON_ARROW,
	DP_ICON_VOLUME,
	DP_ICON_SPEAKER,     /* muted: the speaker alone, DP_ICON_VOLUME_X over it in red */
	DP_ICON_VOLUME_X,
	DP_NUM_ICONS
} dpIcon_t;

static qhandle_t dp_icons[DP_NUM_ICONS];
static qboolean  dp_iconsLoaded;
static qhandle_t dp_pillL, dp_pillR;   /* the caps of BEL_Pill, for DP_VPill */

static void DP_LoadIcons(void)
{
	static const char* const names[DP_NUM_ICONS] =
	{
		"gfx/be_ui/demo/start", "gfx/be_ui/demo/frame_back", "gfx/be_ui/demo/play", "gfx/be_ui/demo/pause",
		"gfx/be_ui/demo/frame_fwd", "gfx/be_ui/demo/camera",
		"gfx/be_ui/demo/view", "gfx/be_ui/demo/gear", "gfx/be_ui/demo/hide", "gfx/be_ui/demo/menu",
		"gfx/be_ui/demo/exit", "menu/be/chevron_up", "gfx/be_ui/demo/volume", "gfx/be_ui/demo/speaker",
		"gfx/be_ui/demo/volume_x"
	};
	int i;

	for (i = 0; i < DP_NUM_ICONS; i++)
	{
		dp_icons[i] = trap_R_RegisterShaderNoMip(names[i]);
	}
	dp_pillL = trap_R_RegisterShaderNoMip("gfx/2d/hudres/rounded/ui/tgl_l");
	dp_pillR = trap_R_RegisterShaderNoMip("gfx/2d/hudres/rounded/ui/tgl_r");
	dp_iconsLoaded = qtrue;
}

/* a part of a picture: s0..s1, t0..t1 of it into the 640x480 box */
static void DP_SubPic(qhandle_t shader, float x, float y, float w, float h, float s0, float t0, float s1, float t1)
{
	if (w > 0.0f && h > 0.0f)
	{
		trap_R_DrawStretchPic(x * cgs.screenXScale + cgs.screenXBias, y * cgs.screenYScale + cgs.screenYBias,
		                      w * cgs.screenXScale, h * cgs.screenYScale, s0, t0, s1, t1, shader);
	}
}

/* BEL_Pill standing up: round at the top and the bottom. The caps of BEL_Pill are half discs (left and
   right), their upper and lower halves are the quarters of the round ends; stretched they go pointed. */
static void DP_VPill(float x, float y, float w, float h, const float* color)
{
	float r = w * 0.5f;

	if (r * 2.0f > h)
	{
		r = h * 0.5f;
	}
	trap_R_SetColor(color);
	DP_SubPic(dp_pillL, x, y, w * 0.5f, r, 0.0f, 0.0f, 1.0f, 0.5f);
	DP_SubPic(dp_pillR, x + w * 0.5f, y, w * 0.5f, r, 0.0f, 0.0f, 1.0f, 0.5f);
	DP_SubPic(dp_pillL, x, y + h - r, w * 0.5f, r, 0.0f, 0.5f, 1.0f, 1.0f);
	DP_SubPic(dp_pillR, x + w * 0.5f, y + h - r, w * 0.5f, r, 0.0f, 0.5f, 1.0f, 1.0f);
	trap_R_SetColor(NULL);
	BEL_Fill(x, y + r, w, h - 2.0f * r, color);
}

static void DP_Icon(dpIcon_t icon, float cx, float cy, float size, const float* color)
{
	BEL_Image(dp_icons[icon], cx - size * 0.5f, cy - size * 0.5f, size, size, color);
	trap_R_SetColor(NULL);
}

/* a button with an icon, its tip over it while the cursor is on it */
static qboolean DP_IconButton(float x, float y, float w, dpIcon_t icon, qboolean on, const char* tip)
{
	const qboolean hot = DP_Hover(x, y, w, DP_BTN_H);
	vec4_t bg, fg;

	if (on)
	{
		DP_Color(bg, dp.accent, hot ? 0.85f : 0.65f);
	}
	else
	{
		DP_Color(bg, dp.accent, hot ? 0.40f : 0.18f);
	}
	BEL_Pill(x, y, w, DP_BTN_H, bg);
	DP_Color(fg, on || hot ? dp.title : dp.text, 1.0f);
	DP_Icon(icon, x + w * 0.5f, y + DP_BTN_H * 0.5f, 12.0f, fg);
	if (hot && tip)
	{
		DP_Tip(x + w * 0.5f, y - 8.0f, tip);
	}
	return DP_TakeClick(x, y, w, DP_BTN_H);
}

/* the marker the cursor is over, for the tooltip */
static const bdsEvent_t* dp_hoverEvent;

static void DP_DrawTimeline(float x, float y, float w)
{
	const float h = 14.0f;
	const float ty = y + h * 0.5f;
	int first, last, i, n;
	qboolean exact;
	float tx, tw, px;
	vec4_t c;
	const bdsEvent_t* ev;
	const int pov = DP_PovClient();
	const int marks = cg_demoMarkers.integer;

	DP_Span(&first, &last, &exact);

	/* times */
	DP_Color(c, dp.text, 1.0f);
	BEL_Text(x, ty, DP_Time(cg.time - first), BEL_NORMAL, c, BEL_LEFT);
	DP_Color(c, dp.text, exact ? 1.0f : 0.5f);
	BEL_Text(x + w, ty, exact ? DP_Time(last - first) : va("%s ...", DP_Time(last - first)), BEL_NORMAL, c, BEL_RIGHT);

	tx = x + 44.0f;
	tw = w - 44.0f - 58.0f;

	/* track and progress */
	Vector4Set(c, 1.0f, 1.0f, 1.0f, 0.14f * dp.alpha);
	BEL_Pill(tx, ty - 2.0f, tw, 4.0f, c);
	/* the background reading: how far seeking back is ready, and how much is read */
	if (dp.path[0] && CG_DemoRewind_Indexing())
	{
		const int indexed = CG_DemoRewind_IndexedTime();

		if (indexed > first)
		{
			float bx = tx + tw * (float)(indexed - first) / (float)(last - first);

			if (bx > tx + tw)
			{
				bx = tx + tw;
			}
			Vector4Set(c, 1.0f, 1.0f, 1.0f, 0.18f * dp.alpha);
			BEL_Pill(tx, ty - 2.0f, bx - tx, 4.0f, c);
		}
		DP_Color(c, dp.text, 0.6f);
		BEL_Text(tx + tw, ty - 9.0f, va("loading %d%%", (int)(DP_LoadProgress() * 100.0f)), BEL_SMALL, c, BEL_RIGHT);
	}
	px = tx + tw * (float)(cg.time - first) / (float)(last - first);
	if (px > tx + tw)
	{
		px = tx + tw;
	}
	DP_Color(c, dp.accent, 0.9f);
	BEL_Pill(tx, ty - 2.0f, px - tx, 4.0f, c);

	/* marks */
	dp_hoverEvent = NULL;
	if (dp.scanOk)
	{
		n  = BDS_NumEvents();
		ev = BDS_Events();
		for (i = 0; i < n; i++, ev++)
		{
			float mx, mh;
			const float* base;
			float a;

			if (ev->type == BDS_EV_KILL && ev->attacker == pov && (marks & 1))
			{
				base = dp.select;
				mh   = 10.0f;
				a    = 1.0f;
			}
			else if ((ev->type == BDS_EV_KILL || ev->type == BDS_EV_SUICIDE) && ev->target == pov && (marks & 2))
			{
				base = dp.text;
				mh   = 6.0f;
				a    = 0.45f;
			}
			else if ((ev->type == BDS_EV_MATCH_START || ev->type == BDS_EV_MATCH_END) && (marks & 4))
			{
				base = dp.title;
				mh   = 14.0f;
				a    = 0.8f;
			}
			else
			{
				continue;
			}
			mx = tx + tw * (float)(ev->time - first) / (float)(last - first);
			if (mx < tx || mx > tx + tw)
			{
				continue;
			}
			DP_Color(c, base, a);
			BEL_Fill(mx - 0.75f, ty - mh * 0.5f, 1.5f, mh, c);
			if (DP_Hover(mx - 3.0f, y, 6.0f, h))
			{
				dp_hoverEvent = ev;
			}
		}
	}

	/* target of a seek, playhead */
	if (dp.seekTarget)
	{
		const float sx = tx + tw * (float)(dp.seekTarget - first) / (float)(last - first);
		DP_Color(c, dp.title, 0.5f);
		BEL_Fill(sx - 0.5f, ty - 6.0f, 1.0f, 12.0f, c);
	}
	DP_Color(c, dp.title, 1.0f);
	BEL_Pill(px - 4.0f, ty - 4.0f, 8.0f, 8.0f, c);

	/* hover: time under the cursor, click: seek there */
	if (DP_Hover(tx - 4.0f, y, tw + 8.0f, h))
	{
		int t = first + (int)((DP_MX() - tx) / tw * (float)(last - first));
		const char* tip;
		float tipW;
		vec4_t bg;

		if (dp_hoverEvent)
		{
			t = dp_hoverEvent->time;
			switch (dp_hoverEvent->type)
			{
				case BDS_EV_KILL:
					tip = dp_hoverEvent->attacker == pov ? va("%s  ^7fragged %s", DP_Time(t - first), DP_Name(dp_hoverEvent->target))
					      : va("%s  ^7killed by %s", DP_Time(t - first), DP_Name(dp_hoverEvent->attacker));
					break;
				case BDS_EV_SUICIDE:
					tip = va("%s  ^7died", DP_Time(t - first));
					break;
				case BDS_EV_MATCH_START:
					tip = va("%s  ^7match start", DP_Time(t - first));
					break;
				default:
					tip = va("%s  ^7match end", DP_Time(t - first));
					break;
			}
		}
		else
		{
			tip = DP_Time(t - first);
		}
		tipW = BEL_TextWidth(tip, BEL_SMALL) + 10.0f;
		px   = Com_Clamp(tx, tx + tw - tipW, DP_MX() - tipW * 0.5f);
		Vector4Set(bg, 0.0f, 0.0f, 0.0f, 0.8f * dp.alpha);
		BEL_Pill(px, y - 14.0f, tipW, 12.0f, bg);
		DP_Color(c, dp.text, 1.0f);
		BEL_Text(px + 5.0f, y - 8.0f, tip, BEL_SMALL, c, BEL_LEFT);

		if (DP_TakeClick(tx - 4.0f, y, tw + 8.0f, h))
		{
			/* a frag: a moment before it */
			DP_SeekTo(dp_hoverEvent ? t - 3000 : t);
		}
	}
}

static qboolean dp_overPopup;

static void DP_PopupBack(float x, float y, float w, float h)
{
	vec4_t bg, border;

	Vector4Set(bg, 0.0f, 0.0f, 0.0f, Com_Clamp(0.5f, 1.0f, cg_demoPanelAlpha.value + 0.25f) * dp.alpha);
	DP_Color(border, dp.accent, 0.35f);
	BEL_Panel(x, y, w, h, bg, border);
	if (DP_Hover(x, y, w, h))
	{
		dp.overPanel = qtrue;
		dp_overPopup = qtrue;
	}
}

/* right: right edge, bottom: lower edge of the popup */
/* View: what is shown in the demo, the game settings stay as they are */
static void DP_DrawView(float right, float bottom)
{
	static const char hint[] = "Only for demos, your game settings stay";
	const float rowH = 16.0f;
	const qboolean voip = DP_HasVoip();
	const float h = (rowH + 2.0f) * (DP_VIEW_SIGNS + 1 + (voip ? 1 : 0)) + 4.0f + 26.0f;
	float w = BEL_TextWidth(hint, BEL_SMALL) + 20.0f;
	float x, y, ry;
	vec4_t c;
	int i;

	if (w < 170.0f)
	{
		w = 170.0f;
	}
	x  = right - w;
	y  = bottom - h;
	ry = y + 6.0f;
	DP_PopupBack(x, y, w, h);

	for (i = 0; i < DP_VIEW_COUNT; i++)
	{
		const qboolean on = DP_ViewValue(i) != 0;
		const char*    label = va("%s: %s%s", dp_view[i].label, on ? "on" : "off", DP_ViewSign(i) == '-' ? " (game)" : "");

		if (DP_Button(x + 6.0f, ry, w - 12.0f, label, on))
		{
			DP_ViewToggle(i);
		}
		ry += rowH + 2.0f;
	}
	{
		const qboolean on = DP_ViewSign(DP_VIEW_CHAT) != '0';

		if (DP_Button(x + 6.0f, ry, w - 12.0f, on ? "Chat: on (game)" : "Chat: off", on))
		{
			DP_ViewToggle(DP_VIEW_CHAT);
		}
		ry += rowH + 2.0f;
	}
	if (voip)
	{
		const qboolean on = DP_VoipOn();

		if (DP_Button(x + 6.0f, ry, w - 12.0f, on ? "Voice: on" : "Voice: off", on))
		{
			DP_VoipToggle();
		}
		ry += rowH + 2.0f;
	}	ry += 4.0f;
	if (DP_Button(x + 6.0f, ry, w - 12.0f, "Use game settings", qfalse))
	{
		DP_ViewReset();
	}
	ry += rowH + 6.0f;
	DP_Color(c, dp.text, 0.55f);
	BEL_Text(x + 10.0f, ry + 4.0f, hint, BEL_SMALL, c, BEL_LEFT);
}

static void DP_DrawGear(float right, float bottom)
{
	static const char hint[] = "More: Settings > Demo playback";
	const float rowH = 16.0f;
	const float h = rowH * 4.0f + 2.0f * 3.0f + 32.0f;
	float w = BEL_TextWidth(hint, BEL_SMALL) + 20.0f;
	float x, y, ry;
	vec4_t c;
	int marks = cg_demoMarkers.integer;

	if (w < 150.0f)
	{
		w = 150.0f;
	}
	x  = right - w;
	y  = bottom - h;
	ry = y + 6.0f;
	DP_PopupBack(x, y, w, h);

	if (DP_Button(x + 6.0f, ry, w - 12.0f, (marks & 1) ? "Frags: on" : "Frags: off", (marks & 1) != 0))
	{
		trap_Cvar_Set("cg_demoMarkers", va("%d", marks ^ 1));
	}
	ry += rowH + 2.0f;
	if (DP_Button(x + 6.0f, ry, w - 12.0f, (marks & 2) ? "Deaths: on" : "Deaths: off", (marks & 2) != 0))
	{
		trap_Cvar_Set("cg_demoMarkers", va("%d", marks ^ 2));
	}
	ry += rowH + 2.0f;
	if (DP_Button(x + 6.0f, ry, w - 12.0f, (marks & 4) ? "Match marks: on" : "Match marks: off", (marks & 4) != 0))
	{
		trap_Cvar_Set("cg_demoMarkers", va("%d", marks ^ 4));
	}
	ry += rowH + 2.0f;
	if (DP_Button(x + 6.0f, ry, w - 12.0f, cg_demoPanel.integer == 2 ? "Always shown" : "Auto hide", cg_demoPanel.integer != 2))
	{
		trap_Cvar_Set("cg_demoPanel", cg_demoPanel.integer == 2 ? "1" : "2");
	}
	ry += rowH + 4.0f;
	DP_Color(c, dp.text, 0.55f);
	BEL_Text(x + 10.0f, ry + 6.0f, hint, BEL_SMALL, c, BEL_LEFT);
}

/* Volume slider over the speaker button, its box laid over the panel's edge. It comes out when the cursor
   is on the button and stays while the cursor is on the slider or the button, and DP_VOL_LINGER ms after.
   Looks as the scrollbars of the menu: a thin track, a pill thumb that widens under the cursor. */
#define DP_VOL_W       22.0f
#define DP_VOL_H       92.0f
#define DP_VOL_GAP     3.0f      /* between the box and the button */
#define DP_VOL_LINGER  1500
/* the volume button from the center of the bar: play, frame, +step, speed -, the speed, +, a gap */
#define DP_VOL_OFS     (-13.0f + 28.0f + DP_ICON_W + 2.0f + 32.0f + 8.0f + 20.0f + 36.0f + 18.0f + 8.0f)

/* the box of the slider for the button at btnX, btnY */
static void DP_VolumeRect(float btnX, float btnY, float* x, float* y)
{
	*x = btnX + DP_ICON_W * 0.5f - DP_VOL_W * 0.5f;
	*y = btnY - DP_VOL_GAP - DP_VOL_H;
}

static void DP_DrawVolume(float btnX, float btnY)
{
	float x, y, cx, tTop, tBot, lvl, ty, tw;
	const float thumbH = 14.0f;
	qboolean hot;
	vec4_t c;

	DP_VolumeRect(btnX, btnY, &x, &y);
	cx   = x + DP_VOL_W * 0.5f;
	tTop = y + 20.0f + thumbH * 0.5f;
	tBot = y + DP_VOL_H - 6.0f - thumbH * 0.5f;
	DP_PopupBack(x, y, DP_VOL_W, DP_VOL_H);

	/* input first, the thumb is drawn where it is now */
	if (DP_TakeClick(x, y, DP_VOL_W, DP_VOL_H))
	{
		dp.volDrag = qtrue;
	}
	if (dp.volDrag)
	{
		if (!trap_Key_IsDown(K_MOUSE1))
		{
			dp.volDrag = qfalse;
		}
		else
		{
			const float v = Com_Clamp(0.0f, 1.0f, (tBot - DP_MY()) / (tBot - tTop));

			if (v - dp.volLevel > 0.004f || dp.volLevel - v > 0.004f || (dp.volMute && v > 0.0f))
			{
				DP_VolSet(v);
			}
		}
	}
	hot = dp.volDrag || DP_Hover(x, y + 16.0f, DP_VOL_W, DP_VOL_H - 16.0f);

	/* value */
	lvl = dp.volMute ? 0.0f : dp.volLevel;
	DP_Color(c, dp.text, dp.volMute ? 0.5f : 1.0f);
	DP_TextCenter(cx, y + 10.0f, dp.volMute ? "off" : va("%d", (int)(dp.volLevel * 100.0f + 0.5f)), BEL_SMALL, c);

	/* track, the part up to the level in the accent */
	Vector4Set(c, 1.0f, 1.0f, 1.0f, (hot ? 0.14f : 0.08f) * dp.alpha);
	DP_VPill(cx - 2.5f, tTop - thumbH * 0.5f, 5.0f, tBot - tTop + thumbH, c);
	ty = tBot - (tBot - tTop) * lvl;
	DP_Color(c, dp.accent, hot ? 0.9f : 0.7f);
	DP_VPill(cx - 2.5f, ty, 5.0f, tBot + thumbH * 0.5f - ty, c);

	/* thumb */
	tw = hot ? 10.0f : 8.0f;
	DP_Color(c, dp.volDrag ? dp.select : dp.title, hot ? 1.0f : 0.85f);
	DP_VPill(cx - tw * 0.5f, ty - thumbH * 0.5f, tw, thumbH, c);
}

/* cx: center over the camera button, bottom: lower edge of the popup */
static void DP_DrawCams(float cx, float bottom)
{
	static const char* const names[4] = { "1st person", "3rd person", "Free", "Orbit" };
	static const int order[4] = { DP_CAM_FIRST, DP_CAM_THIRD, DP_CAM_ORBIT, DP_CAM_FREE };
	const float rowH = 16.0f;
	const float w = 96.0f;
	const float h = (rowH + 2.0f) * 4.0f + 10.0f;
	const float x = Com_Clamp(BEL_XMin() + 4.0f, BEL_XMax() - 4.0f - w, cx - w * 0.5f);
	float y = bottom - h;
	int i;

	DP_PopupBack(x, y, w, h);
	y += 6.0f;
	for (i = 0; i < 4; i++)
	{
		const int cam = order[i];

		if (DP_Button(x + 6.0f, y, w - 12.0f, va("^3%d^7 %s", i + 1, names[cam]), dp.cam == cam))
		{
			DP_SetCam(cam);
			dp.camOpen = qfalse;
		}
		y += rowH + 2.0f;
	}
}

/* --------------------------------------------------------------------- */
/* player list: click on the POV name                                     */
/* --------------------------------------------------------------------- */

#define DP_LIST_ROW_H   11.0f     /* as the team columns of the demo card */
#define DP_LIST_HEAD_H  13.0f
#define DP_LIST_MAX     16

/* team colors as the menu derives them from cg_redTeamColor / cg_blueTeamColor */
static void DP_TeamColors(int team, vec4_t text, vec4_t bg)
{
	vec4_t c;

	if (!CG_ParseColorStr(team == TEAM_RED ? cg_redTeamColor.string : cg_blueTeamColor.string, c))
	{
		if (team == TEAM_RED)
		{
			Vector4Set(c, 1.0f, 0.0f, 0.0f, 1.0f);
		}
		else
		{
			Vector4Set(c, 0.0f, 0.0f, 1.0f, 1.0f);
		}
	}
	BE_TeamColorsFrom(c, 0.45f, text, bg);
}

static int dp_listOrder[MAX_CLIENTS];

static int QDECL DP_ListCompare(const void* a, const void* b)
{
	const int ca = *(const int*)a;
	const int cb = *(const int*)b;

	if (cgs.clientinfo[ca].score != cgs.clientinfo[cb].score)
	{
		return cgs.clientinfo[cb].score - cgs.clientinfo[ca].score;
	}
	return ca - cb;
}

/* players of a team (or everybody playing: team < 0), sorted by score */
static int DP_ListPlayers(int team)
{
	int i, n = 0;

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		const clientInfo_t* ci = &cgs.clientinfo[i];
		if (ci->infoValid && ci->team != TEAM_SPECTATOR && (team < 0 || ci->team == team))
		{
			dp_listOrder[n++] = i;
		}
	}
	qsort(dp_listOrder, n, sizeof(dp_listOrder[0]), DP_ListCompare);
	return n;
}

static int DP_TeamCount(int team)
{
	int i, n = 0;

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		if (cgs.clientinfo[i].infoValid && cgs.clientinfo[i].team == team)
		{
			n++;
		}
	}
	return n;
}

/* one column: colored title (team) or none, then the rows */
static void DP_DrawPlayerColumn(int team, float x, float y, float w, int rows)
{
	const int pov = DP_PovClient();
	const int rec = DP_Recorder();
	vec4_t text, bg, c;
	int n, i;

	if (team == TEAM_RED || team == TEAM_BLUE)
	{
		const int score = team == TEAM_RED ? cgs.scores1 : cgs.scores2;

		DP_TeamColors(team, text, bg);
		text[3] *= dp.alpha;
		bg[3] *= dp.alpha;
		BEL_Pill(x, y, w, DP_LIST_HEAD_H, bg);
		BEL_Text(x + 5.0f, y + DP_LIST_HEAD_H * 0.5f, team == TEAM_RED ? "RED" : "BLUE", BEL_SMALL, text, BEL_SHADOW);
		if (score != SCORE_NOT_PRESENT)
		{
			BEL_Text(x + w - 5.0f, y + DP_LIST_HEAD_H * 0.5f, va("%d", score), BEL_NORMAL, text, BEL_RIGHT | BEL_SHADOW);
		}
		y += DP_LIST_HEAD_H + 2.0f;
	}
	else
	{
		Vector4Copy(dp.text, text);
		text[3] = dp.alpha;
	}

	n = DP_ListPlayers(team == TEAM_RED || team == TEAM_BLUE ? team : -1);
	if (!n)
	{
		DP_Color(c, dp.text, 0.45f);
		DP_TextCenter(x + w * 0.5f, y + DP_LIST_ROW_H * 0.5f, "empty", BEL_SMALL, c);
		return;
	}
	for (i = 0; i < n && i < rows; i++)
	{
		const int           client = dp_listOrder[i];
		const clientInfo_t* ci     = &cgs.clientinfo[client];
		const qboolean      ok     = DP_Watchable(client);
		const qboolean      hot    = ok && DP_Hover(x, y, w, DP_LIST_ROW_H);
		const char*         score  = va("%d", ci->score);
		const float         sw     = BEL_TextWidth(score, BEL_SMALL);
		const char*         tag    = client == rec ? "rec" : "";
		const float         tw     = tag[0] ? BEL_TextWidth(tag, BEL_SMALL) + 6.0f : 0.0f;
		char                name[40];
		int                 len;

		if (client == pov || hot)
		{
			DP_Color(c, client == pov ? dp.accent : dp.text, client == pov ? 0.45f : 0.12f);
			BEL_Pill(x, y, w, DP_LIST_ROW_H, c);
		}
		if (ci->modelIcon)
		{
			DP_Color(c, colorWhite, ok ? 1.0f : 0.3f);
			BEL_Image(ci->modelIcon, x + 1.0f, y + 1.0f, 9.0f, 9.0f, c);
			trap_R_SetColor(NULL);
		}
		Q_strncpyz(name, ci->name, sizeof(name));
		if (!ok)
		{
			/* the colors would hide that it is dimmed */
			Q_CleanStr(name);
		}
		for (len = (int)strlen(name); len > 1 && BEL_TextWidth(name, BEL_SMALL) > w - 17.0f - sw - tw; len--)
		{
			name[len - 1] = 0;
		}
		if (ok)
		{
			BEL_Text(x + 13.0f, y + DP_LIST_ROW_H * 0.5f, name, BEL_SMALL, text, BEL_LEFT);
		}
		else
		{
			DP_Color(c, dp.text, 0.35f);
			BEL_Text(x + 13.0f, y + DP_LIST_ROW_H * 0.5f, name, BEL_SMALL, c, BEL_LEFT);
		}
		if (tag[0])
		{
			DP_Color(c, dp.text, 0.5f);
			BEL_Text(x + w - 2.0f - sw - 6.0f, y + DP_LIST_ROW_H * 0.5f, tag, BEL_SMALL, c, BEL_RIGHT);
		}
		DP_Color(c, dp.title, ok ? 1.0f : 0.4f);
		BEL_Text(x + w - 2.0f, y + DP_LIST_ROW_H * 0.5f, score, BEL_SMALL, c, BEL_RIGHT);

		if (DP_TakeClick(x, y, w, DP_LIST_ROW_H))
		{
			if (ok)
			{
				dp.pov = client == rec ? -1 : client;
				dp.playersOpen = qfalse;
			}
			else
			{
				DP_Status(va("%s^7 is not in the demo here", ci->name));
			}
		}
		y += DP_LIST_ROW_H;
	}
	if (n > rows)
	{
		DP_Color(c, dp.text, 0.45f);
		BEL_Text(x + 4.0f, y + DP_LIST_ROW_H * 0.5f, va("+%d more", n - rows), BEL_SMALL, c, BEL_LEFT);
	}
}

/* cx: center over the name, bottom: lower edge of the popup */
static void DP_DrawPlayers(float cx, float bottom)
{
	const qboolean teams = cgs.gametype >= GT_TEAM;
	const float    colW  = 150.0f;
	const float    gap   = 8.0f;
	const float    pad   = 6.0f;
	int            rows, n;
	float          w, h, x, y;

	if (teams)
	{
		const int r = DP_TeamCount(TEAM_RED);
		const int b = DP_TeamCount(TEAM_BLUE);
		n = r > b ? r : b;
	}
	else
	{
		n = DP_ListPlayers(-1);
	}
	rows = n < 1 ? 1 : (n > DP_LIST_MAX ? DP_LIST_MAX : n);

	w = teams ? colW * 2.0f + gap + pad * 2.0f : colW + pad * 2.0f;
	h = rows * DP_LIST_ROW_H + pad * 2.0f + (teams ? DP_LIST_HEAD_H + 2.0f : 0.0f) + (n > DP_LIST_MAX ? DP_LIST_ROW_H : 0.0f);
	x = Com_Clamp(BEL_XMin() + 4.0f, BEL_XMax() - 4.0f - w, cx - w * 0.5f);
	y = bottom - h;
	DP_PopupBack(x, y, w, h);

	if (teams)
	{
		DP_DrawPlayerColumn(TEAM_RED, x + pad, y + pad, colW, rows);
		DP_DrawPlayerColumn(TEAM_BLUE, x + pad + colW + gap, y + pad, colW, rows);
	}
	else
	{
		DP_DrawPlayerColumn(TEAM_FREE, x + pad, y + pad, colW, rows);
	}
}

void CG_DemoPlayer_Draw(void)
{
	const int now = trap_Milliseconds();
	float x0, x1, y, x, w, target;
	float panelTop, nameW, cx, transportLeft, nameCx = 0.0f, camCx = 0.0f, gearRight = 0.0f, viewRight = 0.0f;
	float volX, btnY;
	qboolean clickUsed, volOpen, volClick = qfalse;
	vec4_t bg, border, c;
	qboolean visible;
	const char* label;

	if (!DP_Active())
	{
		return;
	}
	if (!dp_iconsLoaded)
	{
		DP_LoadIcons();
	}
	dp.volHot = qfalse;
	if (!dp.volDrag && !dp.volMute)
	{
		DP_VolSync();
	}

	visible = !dp.hidden && (cg_demoPanel.integer == 2 || dp.volDrag || now - dp.volShownTime < DP_VOL_LINGER || dp.gearOpen || dp.viewOpen || dp.playersOpen || dp.camOpen || dp.seekTarget || dp.pendingSeek || dp.overPanel ||
	          now - dp.lastActivity < (cg_demoPanelHide.integer > 0 ? cg_demoPanelHide.integer : 3000));
	target = visible ? 1.0f : 0.0f;
	if (dp.alpha < target)
	{
		dp.alpha = dp.alpha + 0.12f > target ? target : dp.alpha + 0.12f;
	}
	else if (dp.alpha > target)
	{
		dp.alpha = dp.alpha - 0.06f < target ? target : dp.alpha - 0.06f;
	}

	/* a click while hidden only shows the panel */
	if (dp.alpha < 0.5f)
	{
		dp.click = qfalse;
	}

	/* status line (seek progress, messages) */
	if (dp.seekTarget || dp.pendingSeek || now - dp.statusTime < 3000)
	{
		int first, last;
		qboolean exact;

		DP_Span(&first, &last, &exact);
		label = dp.pendingSeek ? va("Loading the demo %d%% ... then to %s", (int)(DP_LoadProgress() * 100.0f), DP_Time(dp.pendingSeek - first))
		        : dp.seekTarget ? va("Seeking to %s ...", DP_Time(dp.seekTarget - first)) : dp.status;
		w = BEL_TextWidth(label, BEL_NORMAL) + 20.0f;
		Vector4Set(bg, 0.0f, 0.0f, 0.0f, 0.65f);
		BEL_Pill(320.0f - w * 0.5f, BEL_YMax() - DP_PANEL_H - 40.0f, w, 18.0f, bg);
		DP_TextCenter(320.0f, BEL_YMax() - DP_PANEL_H - 31.0f, label, BEL_NORMAL, dp.text);
	}

	if (dp.alpha <= 0.0f)
	{
		dp.overPanel = qfalse;
		return;
	}

	x0 = BEL_XMin() + 12.0f;
	x1 = BEL_XMax() - 12.0f;
	y  = BEL_YMax() - DP_PANEL_H - 10.0f;

	Vector4Set(bg, 0.0f, 0.0f, 0.0f, Com_Clamp(0.0f, 1.0f, cg_demoPanelAlpha.value) * dp.alpha);
	DP_Color(border, dp.accent, 0.35f);
	BEL_Panel(x0, y, x1 - x0, DP_PANEL_H, bg, border);
	dp.overPanel = DP_Hover(x0, y - 16.0f, x1 - x0, DP_PANEL_H + 16.0f);

	/* transport in the middle, play / pause on the center of the bar, the volume after the speed; when the
	   screen is narrow it all moves left of the right group, the name gets less */
	panelTop = y;
	cx = (x0 + x1) * 0.5f;
	if (cx + DP_VOL_OFS + DP_ICON_W > x1 - DP_RIGHT_W - 6.0f)
	{
		cx = x1 - DP_RIGHT_W - 6.0f - DP_VOL_OFS - DP_ICON_W;
	}
	volX = cx + DP_VOL_OFS;
	btnY = y + 32.0f;

	/* the volume slider, open or not: its box lies over the timeline, a click there is the slider's */
	{
		float vx, vy;
		const qboolean btnHot = DP_Hover(volX, btnY, DP_ICON_W, DP_BTN_H);

		DP_VolumeRect(volX, btnY, &vx, &vy);
		volOpen = btnHot || dp.volDrag || now - dp.volShownTime < DP_VOL_LINGER;
		if (volOpen)
		{
			/* the box and the gap down to the button keep it */
			dp.volHot = btnHot || DP_Hover(vx, vy, DP_VOL_W, btnY + DP_BTN_H - vy);
			if (dp.click && !dp.volHot && !dp.volDrag)
			{
				/* a click elsewhere puts it away at once (the click still does its own thing) */
				dp.volShownTime = 0;
				volOpen = qfalse;
			}
			else if (dp.volHot || dp.volDrag)
			{
				dp.volShownTime = now;
			}
			if (volOpen && DP_Hover(vx, vy, DP_VOL_W, DP_VOL_H))
			{
				volClick = dp.click;
				dp.click = qfalse;
			}
		}
	}

	/* timeline */
	DP_DrawTimeline(x0 + 10.0f, y + 6.0f, x1 - x0 - 20.0f);
	if (volClick)
	{
		dp.click = qtrue;
	}

	y = btnY;
	x = cx - 13.0f - 2.0f - DP_ICON_W - 2.0f - 32.0f - 2.0f - DP_ICON_W;
	transportLeft = x;
	if (DP_IconButton(x, y, DP_ICON_W, DP_ICON_START, qfalse, "To the start (^3Home^7)"))
	{
		DP_SeekTo(0);
	}
	x += DP_ICON_W + 2.0f;
	if (DP_Button(x, y, 32.0f, va("-%d", cg_demoSeekStep.integer > 0 ? cg_demoSeekStep.integer : 10), qfalse))
	{
		DP_SeekStep(-1);
	}
	x += 34.0f;
	if (DP_IconButton(x, y, DP_ICON_W, DP_ICON_FRAME_BACK, qfalse, "One frame back (^3Ctrl+Left^7)"))
	{
		DP_FrameStep(-1);
	}
	x = cx - 13.0f;
	if (DP_IconButton(x, y, 26.0f, dp.paused ? DP_ICON_PLAY : DP_ICON_PAUSE, dp.paused, dp.paused ? "Play (^3Space^7)" : "Pause (^3Space^7)"))
	{
		dp.paused = !dp.paused;
		dp.stepFrom = 0;
	}
	x += 28.0f;
	if (DP_IconButton(x, y, DP_ICON_W, DP_ICON_FRAME_FWD, qfalse, "One frame forward (^3Ctrl+Right^7)"))
	{
		DP_FrameStep(1);
	}
	x += DP_ICON_W + 2.0f;
	if (DP_Button(x, y, 32.0f, va("+%d", cg_demoSeekStep.integer > 0 ? cg_demoSeekStep.integer : 10), qfalse))
	{
		DP_SeekStep(1);
	}
	x += 32.0f + 8.0f;

	/* speed */
	if (DP_Button(x, y, 18.0f, "-", qfalse))
	{
		DP_SetSpeed(dp.speedIdx - 1);
	}
	x += 20.0f;
	{
		label = dp_speedNames[dp.speedIdx];
		DP_Color(c, dp.speedIdx == DP_SPEED_1X ? dp.text : dp.select, 1.0f);
		DP_TextCenter(x + 17.0f, y + DP_BTN_H * 0.5f, dp.paused ? "pause" : label, BEL_NORMAL, c);
		if (DP_TakeClick(x, y, 34.0f, DP_BTN_H))
		{
			DP_SetSpeed(DP_SPEED_1X);
		}
	}
	x += 36.0f;
	if (DP_Button(x, y, 18.0f, "+", qfalse))
	{
		DP_SetSpeed(dp.speedIdx + 1);
	}

	/* volume (volX = cx + DP_VOL_OFS, just after the speed): the button mutes, the slider over it comes out
	   on hover (drawn with the popups); muted, a red cross over the speaker */
	{
		const qboolean silent = dp.volMute || dp.volLevel <= 0.0f;

		if (DP_IconButton(volX, y, DP_ICON_W, silent ? DP_ICON_SPEAKER : DP_ICON_VOLUME, qfalse, NULL))
		{
			DP_VolToggleMute();
		}
		if (silent)
		{
			vec4_t red;

			Vector4Set(red, 1.0f, 0.3f, 0.3f, dp.alpha);
			DP_Icon(DP_ICON_VOLUME_X, volX + DP_ICON_W * 0.5f, y + DP_BTN_H * 0.5f, 12.0f, red);
		}
	}

	/* left: player and camera, the name takes what is left before the transport */
	x = x0 + 10.0f;
	{
		const float rest = 30.0f + 18.0f + 2.0f + 22.0f + DP_CAM_W;   /* Rec, <, after the name, >, camera */

		nameW = Com_Clamp(32.0f, DP_NAME_W, transportLeft - 10.0f - x - rest);
	}

	/* player: back to the recorder's own view, lit while it is not his */
	if (DP_Button(x, y, 28.0f, "Rec", dp.pov >= 0 || dp.cam != DP_CAM_FIRST))
	{
		DP_BackToRecorder();
	}
	x += 30.0f;
	if (DP_Button(x, y, 16.0f, "<", qfalse))
	{
		DP_CyclePov(-1);
	}
	x += 18.0f;
	{
		const char* name = DP_Name(DP_PovClient());
		char clipped[40];
		int len;

		Q_strncpyz(clipped, name, sizeof(clipped));
		for (len = (int)strlen(clipped); len > 1 && BEL_TextWidth(clipped, BEL_NORMAL) > nameW - 6.0f; len--)
		{
			clipped[len - 1] = 0;
		}
		if (DP_Hover(x, y, nameW, DP_BTN_H) || dp.playersOpen)
		{
			vec4_t hb;

			DP_Color(hb, dp.accent, dp.playersOpen ? 0.55f : 0.25f);
			BEL_Pill(x, y, nameW, DP_BTN_H, hb);
		}
		DP_Color(c, dp.pov >= 0 ? dp.select : dp.text, 1.0f);
		DP_TextCenter(x + nameW * 0.5f, y + DP_BTN_H * 0.5f, clipped, BEL_NORMAL, c);
		nameCx = x + nameW * 0.5f;
		if (DP_TakeClick(x, y, nameW, DP_BTN_H))
		{
			dp.playersOpen = !dp.playersOpen;
			dp.gearOpen = qfalse;
			dp.viewOpen = qfalse;
			dp.camOpen = qfalse;
		}
		x += nameW + 2.0f;
	}
	if (DP_Button(x, y, 16.0f, ">", qfalse))
	{
		DP_CyclePov(1);
	}
	x += 22.0f;

	/* camera: one button, the popup has them all */
	{
		static const char* const camNames[] = { "1st", "3rd", "Free", "Orbit" };
		const qboolean hot = DP_Hover(x, y, DP_CAM_W, DP_BTN_H);
		vec4_t hb, fg;

		DP_Color(hb, dp.accent, dp.camOpen ? (hot ? 0.85f : 0.65f) : (hot ? 0.40f : 0.18f));
		BEL_Pill(x, y, DP_CAM_W, DP_BTN_H, hb);
		DP_Color(fg, dp.camOpen || hot ? dp.title : dp.text, 1.0f);
		DP_Icon(DP_ICON_CAMERA, x + 9.0f, y + DP_BTN_H * 0.5f, 12.0f, fg);
		/* the name in the middle between the icon and the arrow */
		DP_TextCenter(x + (16.0f + DP_CAM_W - 14.0f) * 0.5f, y + DP_BTN_H * 0.5f, camNames[dp.cam], BEL_NORMAL, fg);
		DP_Icon(DP_ICON_ARROW, x + DP_CAM_W - 8.0f, y + DP_BTN_H * 0.5f, 8.0f, fg);
		camCx = x + DP_CAM_W * 0.5f;
		if (hot)
		{
			DP_Tip(camCx, y - 8.0f, "Camera (^31^7 - ^34^7)");
		}
		if (DP_TakeClick(x, y, DP_CAM_W, DP_BTN_H))
		{
			dp.camOpen = !dp.camOpen;
			dp.playersOpen = qfalse;
			dp.gearOpen = qfalse;
			dp.viewOpen = qfalse;
		}
	}

	/* right group, from the right: Exit, Menu, Hide, Settings, View (DP_RIGHT_W in all); chat is in View */
	x = x1 - 10.0f - DP_ICON_W;
	if (DP_IconButton(x, y, DP_ICON_W, DP_ICON_EXIT, qfalse, "Leave the demo"))
	{
		trap_SendConsoleCommand("disconnect\n");
	}
	x -= DP_ICON_GAP + DP_ICON_W;
	if (DP_IconButton(x, y, DP_ICON_W, DP_ICON_MENU, qfalse, "Menu"))
	{
		DP_OpenMenu();
	}
	x -= DP_ICON_GAP + DP_ICON_W;
	if (DP_IconButton(x, y, DP_ICON_W, DP_ICON_HIDE, qfalse, "Hide the panel (^3H^7)"))
	{
		DP_SetHidden(qtrue);
	}
	x -= DP_ICON_GAP + DP_ICON_W;
	if (DP_IconButton(x, y, DP_ICON_W, DP_ICON_GEAR, dp.gearOpen, "Panel settings"))
	{
		dp.gearOpen = !dp.gearOpen;
		dp.playersOpen = qfalse;
		dp.viewOpen = qfalse;
		dp.camOpen = qfalse;
	}
	gearRight = x + DP_ICON_W;
	x -= DP_ICON_GAP + DP_ICON_W;
	if (DP_IconButton(x, y, DP_ICON_W, DP_ICON_VIEW, dp.viewOpen, "View: HUD, chat and more in demos"))
	{
		dp.viewOpen = !dp.viewOpen;
		dp.gearOpen = qfalse;
		dp.playersOpen = qfalse;
		dp.camOpen = qfalse;
	}
	viewRight = x + DP_ICON_W;

	/* popups over everything; the buttons that open them took their click already */
	clickUsed = !dp.click;
	dp_overPopup = qfalse;
	if (dp.gearOpen)
	{
		DP_DrawGear(gearRight, panelTop - 4.0f);
	}
	if (dp.viewOpen)
	{
		DP_DrawView(viewRight, panelTop - 4.0f);
	}
	if (dp.playersOpen)
	{
		DP_DrawPlayers(nameCx, panelTop - 4.0f);
	}
	if (dp.camOpen)
	{
		DP_DrawCams(camCx, panelTop - 4.0f);
	}
	/* volume slider: opened and kept above, before the timeline */
	if (volOpen)
	{
		DP_DrawVolume(volX, btnY);
	}
	/* a click that nothing took closes them */
	if (!clickUsed && dp.click && !dp_overPopup)
	{
		dp.gearOpen = qfalse;
		dp.viewOpen = qfalse;
		dp.playersOpen = qfalse;
		dp.camOpen = qfalse;
	}

	/* camera hints */
	if (dp.cam == DP_CAM_FREE || dp.cam == DP_CAM_ORBIT)
	{
		DP_Color(c, dp.text, 0.55f);
		BEL_Text(x0 + 10.0f, BEL_YMax() - DP_PANEL_H - 18.0f,
		         dp.cam == DP_CAM_FREE ? "Free camera: WASD move, Q / E down / up, Shift faster, right mouse look"
		         : "Orbit: right mouse turns around the player, mouse wheel zooms", BEL_SMALL, c, BEL_LEFT);
	}

	dp.click = qfalse;

	/* cursor */
	if (!((dp.cam == DP_CAM_FREE || dp.cam == DP_CAM_ORBIT) && dp.rmb) && !(trap_Key_GetCatcher() & KEYCATCH_UI))
	{
		const float cs = 32.0f * cgs.screenXScale_Old;
		trap_R_SetColor(NULL);
		trap_R_DrawStretchPic(dp.curX - cs * 0.5f, dp.curY - cs * 0.5f, cs, cs, 0, 0, 1, 1, cgs.media.cursor);
	}
}
