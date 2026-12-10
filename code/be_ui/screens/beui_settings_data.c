/*
===========================================================================
beui_settings_data.c - settings of the new menu

Written by hand. Categories, groups, rows; rows with BES_F_ADV are shown in
the Advanced mode only and go last in their group.
Bitmasks: how each one turns on is described in its f_* set, see uikFlagSet_t.
Player, team and enemy appearance lives on the player screen.

After adding, renaming or removing cvars:
    python tools/menu_cvars/gen_menu_cvars.py --check
===========================================================================
*/

#include "../beui_local.h"
#include "beui_settings_data.h"

static void BEUI_ResetBindsAnswer(qboolean yes)
{
	int i;

	if (!yes)
	{
		return;
	}
	for (i = 0; i < beui_numSettings; i++)
	{
		if (beui_settings[i].type == BES_BIND)
		{
			UIK_BindSetDefault(beui_settings[i].cvar, beui_settings[i].bit);
		}
	}
}

static void BEUI_Act_ResetBinds(void)
{
	UIK_ConfirmOpen("Reset all key bindings to the defaults?", BEUI_ResetBindsAnswer);
}

static void BEUI_ResetOverridesAnswer(qboolean yes)
{
	if (yes)
	{
		BEUI_OverridesReset();
	}
}

static void BEUI_Act_ResetOverrides(void)
{
	UIK_ConfirmOpen(va("Clear %i settings of the extended menu config?", BEUI_OverridesCount()), BEUI_ResetOverridesAnswer);
}

static void BEUI_Act_VidRestart(void)
{
	trap_Cmd_ExecuteText(EXEC_APPEND, "vid_restart\n");
}

static void BEUI_Act_SndRestart(void)
{
	trap_Cmd_ExecuteText(EXEC_APPEND, "snd_restart\n");
}

static void BEUI_Act_ClassicSetup(void)
{
	UI_SetupMenu();
}

static void BEUI_Act_LayoutPreview(void)
{
	BEUI_OpenLayoutEditor(NULL);
}

static void BEUI_Act_HudConfig(void)
{
	BEUI_OpenSuperHud();
}

static void BEUI_Act_PlayerScreen(void)
{
	BEUI_OpenPlayer();
}

static const char* const mode_values[] = { "-2", "-1", "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11" };
static const char* const mode_names[]  = { "Desktop", "Custom (r_customWidth/Height)", "320x240", "400x300", "512x384", "640x480", "800x600", "960x720", "1024x768", "1152x864", "1280x1024", "1600x1200", "2048x1536", "856x480" };
static const char* const picmip_values[] = { "3", "2", "1", "0" };
static const char* const picmip_names[]  = { "Low", "Medium", "High", "Maximum" };
static const char* const bits_values[] = { "0", "16", "32" };
static const char* const bits_names[]  = { "Default", "16 bit", "32 bit" };
static const char* const filter_values[] = { "GL_LINEAR_MIPMAP_NEAREST", "GL_LINEAR_MIPMAP_LINEAR" };
static const char* const filter_names[]  = { "Bilinear", "Trilinear" };
static const char* const lighting_values[] = { "0", "1" };
static const char* const lighting_names[]  = { "Lightmap", "Vertex" };
static const char* const lodbias_values[] = { "2", "1", "0" };
static const char* const lodbias_names[]  = { "Low", "Medium", "High" };
/* tSmart with nothing under the crosshair: tasks it can place at the aim point */
static const char* const smartdef_values[] = { "attack", "defence", "watch", "location", "warn" };
static const char* const smartdef_names[]  = { "Attack", "Defence", "Watch", "Location", "Caution" };
static const char* const khz_values[] = { "11", "22", "44" };
static const char* const khz_names[]  = { "11 kHz (low)", "22 kHz (high)", "44 kHz" };
static const char* const rate_values[] = { "2500", "3000", "4000", "5000", "25000", "50000", "75000", "100000" };
static const char* const rate_names[]  = { "<= 28.8K", "33.6K", "56K", "ISDN", "25000 (LAN/Cable/xDSL)", "50000", "75000", "100000" };

static const uikFlag_t b_cg_zoomautoreset[] =
{
	{ 1, "On death", 0 },
	{ 2, "On respawn", 0 },
	{ 4, "On weapon change", 0 },
};
static const uikFlagSet_t f_cg_zoomautoreset = { b_cg_zoomautoreset, ARRAY_LEN(b_cg_zoomautoreset), 0, 0, 0, 3, 0, 0 };
static const char* const v_cg_killcam[] = { "0", "1", "2" };
static const char* const n_cg_killcam[] = { "Off", "From behind the killer", "From the killer's eyes" };
static const char* const v_cg_specmode[] = { "0", "2" };
static const char* const n_cg_specmode[] = { "Default", "Followed team / everyone" };
static const uikFlag_t b_cg_autoaction[] =
{
	{ 1, "Save stats to a file", 0 },
	{ 2, "Screenshot", 0 },
	{ 4, "Record the match", 0 },
	{ 8, "Team weapon stats", 0 },
	{ 16, "All players' weapon stats", 0 },
};
static const uikFlagSet_t f_cg_autoaction = { b_cg_autoaction, ARRAY_LEN(b_cg_autoaction), 0, 0, 0, 4, 0, 0 };
static const char* const v_cg_demopanel[] = { "0", "1", "2" };
static const char* const n_cg_demopanel[] = { "Off", "On, hides itself", "On, always shown" };
static const char* const v_ui_demosort[] = { "3", "4", "1", "2", "0" };
static const char* const n_ui_demosort[] = { "Newest first", "Oldest first", "Name A-Z", "Name Z-A", "Unsorted" };
static const char* const v_ui_demodatefilter[] = { "0", "1", "2", "3", "4" };
static const char* const n_ui_demodatefilter[] = { "All demos", "Today", "Yesterday", "Last 7 days", "Last 30 days" };
static const uikFlag_t b_cg_demomarkers[] =
{
	{ 1, "Frags", 0 },
	{ 2, "Deaths", 0 },
	{ 4, "Match start and end", 0 },
};
static const uikFlagSet_t f_cg_demomarkers = { b_cg_demomarkers, ARRAY_LEN(b_cg_demomarkers), 0, 0, 0, 7, 0, 0 };
static const uikFlag_t b_cg_predicthitscan[] =
{
	{ 2, "With damage numbers", 0 },
	{ 4, "Hide predict miss error", 0 },
};
static const uikFlagSet_t f_cg_predicthitscan = { b_cg_predicthitscan, ARRAY_LEN(b_cg_predicthitscan), 1, 2, 3, 1, 0, 0 };
static const char* const v_cg_delag[] = { "0", "1", "2", "4" };
static const char* const n_cg_delag[] = { "Off", "Lightning gun and railgun", "Lightning gun", "Railgun" };
static const char* const v_cg_projectilenudge[] = { "0", "1", "2", "3" };
static const char* const n_cg_projectilenudge[] = { "Off", "Enemy", "Own", "Both" };
static const char* const v_cg_predictknockback[] = { "0", "1", "2", "3" };
static const char* const n_cg_predictknockback[] = { "Off", "Lightning gun hits you take", "Your own rocket jumps", "Both" };
static const char* const v_cg_givename[] = { "0", "1", "2" };
static const char* const n_cg_givename[] = { "Off", "All players", "Duplicate, invisible, no name" };
static const char* const v_cg_playersid[] = { "0", "1", "2" };
static const char* const n_cg_playersid[] = { "Off", "Always", "Duplicate or empty names" };
static const char* const v_cg_playersxid[] = { "0", "1", "2" };
static const char* const n_cg_playersxid[] = { "Off", "Always", "Duplicate or empty names" };
static const char* const v_cg_drawcrosshairnames[] = { "0", "1", "2", "3" };
static const char* const n_cg_drawcrosshairnames[] = { "Off", "On", "Teammates only", "Enemies only" };
static const char* const v_cg_deadbodyblack[] = { "0", "1", "2", "3" };
static const char* const n_cg_deadbodyblack[] = { "Default", "Light gray", "Gray", "Dark gray" };
static const uikFlag_t b_cg_drawfriend[] =
{
	{ 2, "Frozen teammates only", 0 },
	{ 4, "Everyone when spectating", 0 },
};
static const uikFlagSet_t f_cg_drawfriend = { b_cg_drawfriend, ARRAY_LEN(b_cg_drawfriend), 1, 2, 3, 1, 0, 0 };
static const uikFlag_t b_cg_friendswallhack[] =
{
	{ 1, "Markers", 0 },
	{ 2, "Team indicator", 0 },
	{ 4, "Anywhere on the map", 0 },
};
static const uikFlagSet_t f_cg_friendswallhack = { b_cg_friendswallhack, ARRAY_LEN(b_cg_friendswallhack), 0, 0, 0, 7, 0, 0 };
static const uikFlag_t b_cg_teamindicator[] =
{
	{ 1, "Name", 2 },
	{ 2, "Name in text color", 1 },
	{ 4, "Health / armor text", 0 },
	{ 64, "Health / armor bar", 0 },
	{ 16, "Status icon", 0 },
	{ 8, "Frozen info", 0 },
	{ 32, "When spectating", 0 },
};
static const uikFlagSet_t f_cg_teamindicator = { b_cg_teamindicator, ARRAY_LEN(b_cg_teamindicator), 0, 0, 87, 10, 0, 0 };
static const uikFlag_t b_cg_teamtask[] =
{
	{ 2, "Sound", 0 },
	{ 4, "Player deaths", 0 },
	{ 8, "Screen edge markers", 0 },
	{ 16, "Player name", 0 },
	{ 32, "Unique colors", 0 },
	{ 64, "Distance", 0 },
	{ 128, "Name / distance without aiming", 0 },
};
static const uikFlagSet_t f_cg_teamtask = { b_cg_teamtask, ARRAY_LEN(b_cg_teamtask), 1, 0, 0, 31, 0, 0 };
static const uikFlag_t b_cg_teamtasknewsounds[] =
{
	{ 1, "Default", 0 },
	{ 2, "Accept", 0 },
	{ 4, "Deny", 0 },
};
static const uikFlagSet_t f_cg_teamtasknewsounds = { b_cg_teamtasknewsounds, ARRAY_LEN(b_cg_teamtasknewsounds), 0, 0, 0, 1, 0, 0 };
static const uikFlag_t b_cg_teamtaskwheel[] =
{
	{ 2, "First item in the center", 0 },
	{ 4, "Cursor", 0 },
	{ 8, "Pointers", 0 },
	{ 16, "Free aim", 0 },
};
static const uikFlagSet_t f_cg_teamtaskwheel = { b_cg_teamtaskwheel, ARRAY_LEN(b_cg_teamtaskwheel), 1, 0, 0, 12, 0, 0 };
static const uikFlag_t b_ch_crosshairaction[] =
{
	{ 1, "Pulse", 0 },
	{ 2, "Appear only on a hit", 0 },
	{ 4, "Change color", 0 },
	{ 8, "Color by damage", 0 },
};
static const uikFlagSet_t f_ch_crosshairaction = { b_ch_crosshairaction, ARRAY_LEN(b_ch_crosshairaction), 0, 0, 0, 4, 0, 0 };
static const uikFlag_t b_ch_crosshairdecoraction[] =
{
	{ 1, "Pulse", 0 },
	{ 2, "Appear only on a hit", 0 },
	{ 4, "Change color", 0 },
	{ 8, "Color by damage", 0 },
};
static const uikFlagSet_t f_ch_crosshairdecoraction = { b_ch_crosshairdecoraction, ARRAY_LEN(b_ch_crosshairdecoraction), 0, 0, 0, 4, 0, 0 };
static const char* const v_cg_shudstyle[] = { "1", "2", "3", "4" };
static const char* const n_cg_shudstyle[] = { "Style 1", "Style 2", "Style 3", "Style 4" };
static const uikFlag_t b_cg_shud_currentweapons[] =
{
	{ 1, "Gauntlet", 0 },
	{ 2, "Machinegun", 0 },
	{ 4, "Shotgun", 0 },
	{ 8, "Grenade launcher", 0 },
	{ 16, "Rocket launcher", 0 },
	{ 32, "Lightning gun", 0 },
	{ 64, "Railgun", 0 },
	{ 128, "Plasma gun", 0 },
};
static const uikFlagSet_t f_cg_shud_currentweapons = { b_cg_shud_currentweapons, ARRAY_LEN(b_cg_shud_currentweapons), 0, 0, 0, 226, 0, 0 };
static const char* const v_cg_drawtimer[] = { "0", "1", "2" };
static const char* const n_cg_drawtimer[] = { "Off", "On", "In the center" };
static const char* const v_ch_drawspeed[] = { "0", "1", "2" };
static const char* const n_ch_drawspeed[] = { "Off", "Top right", "Above the crosshair" };
static const char* const v_cg_visualsounds[] = { "0", "1", "2" };
static const char* const n_cg_visualsounds[] = { "Off", "Light icons", "Dark icons" };
static const uikFlag_t b_cg_drawrewards[] =
{
	{ 2, "No icon on the HUD", 0 },
	{ 4, "No icon above players", 0 },
	{ 8, "No sound", 0 },
};
static const uikFlagSet_t f_cg_drawrewards = { b_cg_drawrewards, ARRAY_LEN(b_cg_drawrewards), 1, 0, 0, 1, 0, 0 };
static const char* const v_cg_drawuniquecolors[] = { "0", "1", "2", "3" };
static const char* const n_cg_drawuniquecolors[] = { "Off", "Background", "Thin border", "Border" };
static const uikFlag_t b_cg_healthcolorlevels[] =
{
	{ 2, "Not on teammate markers", 0 },
	{ 4, "No damage blink of the team", 0 },
};
static const uikFlagSet_t f_cg_healthcolorlevels = { b_cg_healthcolorlevels, ARRAY_LEN(b_cg_healthcolorlevels), 1, 0, 0, 1, 0, 0 };
static const uikFlag_t b_cg_healthbarstyle[] =
{
	{ 1, "White frame", 2 },
	{ 2, "Black frame", 1 },
	{ 4, "Black text", 0 },
	{ 8, "Text shadow", 0 },
};
static const uikFlagSet_t f_cg_healthbarstyle = { b_cg_healthbarstyle, ARRAY_LEN(b_cg_healthbarstyle), 0, 0, 0, 10, 0, 0 };
static const uikFlag_t b_cg_damageplums[] =
{
	{ 2, "Stacking", 0 },
	{ 4, "One color", 0 },
};
static const uikFlagSet_t f_cg_damageplums = { b_cg_damageplums, ARRAY_LEN(b_cg_damageplums), 1, 0, 0, 1, 0, 0 };
static const char* const v_cg_numbersset[] = { "1", "2", "3", "4", "5", "6" };
static const char* const n_cg_numbersset[] = { "Default", "Elite", "Eternal", "Odyssey", "Trinity", "Cookie" };
static const uikFlag_t b_cg_damageplumsweapons[] =
{
	{ 1, "Gauntlet", 0 },
	{ 2, "Machinegun", 0 },
	{ 4, "Shotgun", 0 },
	{ 8, "Grenade launcher", 0 },
	{ 16, "Rocket launcher", 0 },
	{ 32, "Lightning gun", 0 },
	{ 64, "Railgun", 0 },
	{ 128, "Plasma gun", 0 },
	{ 256, "BFG", 0 },
};
static const uikFlagSet_t f_cg_damageplumsweapons = { b_cg_damageplumsweapons, ARRAY_LEN(b_cg_damageplumsweapons), 0, 0, 0, 511, 0, 0 };
static const char* const v_cg_damagedraw[] = { "0", "1", "2", "3" };
static const char* const n_cg_damagedraw[] = { "Off", "Blood on the screen", "Direction indicator", "Vignette" };
static const uikFlag_t b_cg_damagedrawframe[] =
{
	{ 1, "Gradient", 0 },
	{ 2, "Solid", 0 },
	{ 4, "Low health pulse", 0 },
};
static const uikFlagSet_t f_cg_damagedrawframe = { b_cg_damagedrawframe, ARRAY_LEN(b_cg_damagedrawframe), 0, 0, 0, 2, 0, 0 };
static const char* const v_cg_drawteamoverlay[] = { "0", "2", "3" };
static const char* const n_cg_drawteamoverlay[] = { "Off", "Bottom left", "Bottom right" };
static const char* const v_cg_teamhealthbar[] = { "0", "1", "2" };
static const char* const n_cg_teamhealthbar[] = { "Numbers", "Bar", "Bar and numbers" };
static const char* const v_cg_chatenable[] = { "0", "1", "2", "3" };
static const char* const n_cg_chatenable[] = { "Off", "Global", "Team", "Global and team" };
static const char* const v_cg_shudchatenable[] = { "0", "1", "2", "3" };
static const char* const n_cg_shudchatenable[] = { "Off", "Global", "Team", "Global and team" };
static const uikFlag_t b_cg_ignoreservermessages[] =
{
	{ 1, "Killer's health and armor", 0 },
	{ 2, "Chat fragged", 0 },
	{ 4, "Chat from the server", 0 },
	{ 8, "Backpack pickups", 0 },
};
static const uikFlagSet_t f_cg_ignoreservermessages = { b_cg_ignoreservermessages, ARRAY_LEN(b_cg_ignoreservermessages), 0, 0, 0, 15, 0, 0 };
static const uikFlag_t b_cg_chatwindow[] =
{
	{ 2, "Stay open after sending", 0 },
	{ 4, "No history background", 0 },
	{ 8, "Separate repeated messages", 0 },
	{ 16, "No emoji hint bar", 0 },
};
static const uikFlagSet_t f_cg_chatwindow = { b_cg_chatwindow, ARRAY_LEN(b_cg_chatwindow), 1, 0, 0, 1, 0, 0 };
static const char* const v_cg_chatwindownumlock[] = { "0", "1" };
static const char* const n_cg_chatwindownumlock[] = { "NumPad", "Ctrl + 0..9" };
static const char* const v_cg_drawcentermessages[] = { "0", "1", "2" };
static const char* const n_cg_drawcentermessages[] = { "Off", "On", "With shadow" };
static const uikFlag_t b_cg_scoreboardbe[] =
{
	{ 1, "Proportional font", 0 },
	{ 2, "Old team scores", 0 },
	{ 4, "White titles", 8 },
	{ 8, "Team colored titles", 4 },
	{ 16, "No team scores", 0 },
	{ 32, "No Fragged by", 0 },
	{ 64, "No place", 0 },
	{ 128, "Hide crosshair", 0 },
};
static const uikFlagSet_t f_cg_scoreboardbe = { b_cg_scoreboardbe, ARRAY_LEN(b_cg_scoreboardbe), 0, 0, 0, 1, 0, 0 };
static const char* const v_cg_scoreboarddrawpowerups[] = { "0", "1", "2", "3" };
static const char* const n_cg_scoreboarddrawpowerups[] = { "Off", "Full frame", "Left border", "Icon instead of ID" };
static const char* const v_cg_drawaccuracy[] = { "0", "1", "2", "3", "4" };
static const char* const n_cg_drawaccuracy[] = { "Off", "Left", "Top", "Right", "Bottom" };
static const char* const v_cg_bestats_style[] = { "1", "2" };
static const char* const n_cg_bestats_style[] = { "Default", "Minimized" };
static const uikFlag_t b_cg_disabletexteffects[] =
{
	{ 1, "Palette colors", 0 },
	{ 2, "Hex colors", 0 },
	{ 4, "Blink", 0 },
	{ 8, "Flash", 0 },
	{ 16, "Reset", 0 },
};
static const uikFlagSet_t f_cg_disabletexteffects = { b_cg_disabletexteffects, ARRAY_LEN(b_cg_disabletexteffects), 0, 0, 0, 31, 0, 0 };
static const char* const v_cg_lagometer[] = { "0", "1", "2" };
static const char* const n_cg_lagometer[] = { "Off", "Bottom right", "Top right" };
static const uikFlag_t b_cg_drawgun[] =
{
	{ 2, "No movement animation", 0 },
	{ 4, "No switch animation", 0 },
	{ 8, "No fire animation", 0 },
	{ 16, "Ghost", 0 },
};
static const uikFlagSet_t f_cg_drawgun = { b_cg_drawgun, ARRAY_LEN(b_cg_drawgun), 1, 30, 0, 1, 3, 18 };
static const char* const v_cg_gunpos[] = { "1", "2", "3" };
static const char* const n_cg_gunpos[] = { "Right", "Left", "Center" };
static const uikFlag_t b_cg_drawbrightweapons[] =
{
	{ 1, "Own", 0 },
	{ 2, "Teammates", 0 },
	{ 4, "Enemies", 0 },
	{ 8, "On the ground", 0 },
};
static const uikFlagSet_t f_cg_drawbrightweapons = { b_cg_drawbrightweapons, ARRAY_LEN(b_cg_drawbrightweapons), 0, 0, 0, 6, 0, 0 };
static const char* const v_cg_brightweaponsshader[] = { "1", "2" };
static const char* const n_cg_brightweaponsshader[] = { "Default", "Alternative" };
static const char* const v_cg_altrail[] = { "0", "1", "2", "3", "4", "5" };
static const char* const n_cg_altrail[] = { "Default", "Alternate spiral", "Lightning spiral", "Tube spiral", "Ring spiral + fat core", "Ring spiral + rat core" };
static const uikFlag_t b_cg_railcustomchamber[] =
{
	{ 1, "Reloading (core color)", 0 },
	{ 2, "Ready (rings color)", 0 },
};
static const uikFlagSet_t f_cg_railcustomchamber = { b_cg_railcustomchamber, ARRAY_LEN(b_cg_railcustomchamber), 0, 0, 0, 1, 0, 0 };
static const char* const v_cg_railringsrotation[] = { "0", "1", "2" };
static const char* const n_cg_railringsrotation[] = { "Off", "Default", "Frequent" };
static const uikFlag_t b_cg_lightningtrail[] =
{
	{ 1, "On walls", 0 },
	{ 2, "On players in air", 0 },
	{ 4, "Heat colors", 0 },
};
static const uikFlagSet_t f_cg_lightningtrail = { b_cg_lightningtrail, ARRAY_LEN(b_cg_lightningtrail), 0, 0, 0, 1, 0, 0 };
static const char* const v_cg_altplasma[] = { "0", "1", "2", "3" };
static const char* const n_cg_altplasma[] = { "Default", "Alternative", "Pre-alpha", "Quake Live" };
static const char* const v_cg_altgrenades[] = { "0", "1", "2", "3" };
static const char* const n_cg_altgrenades[] = { "Default", "OSP", "BE, own color", "BE, own color, never bright" };
static const char* const v_cg_gibs[] = { "0", "1", "2" };
static const char* const n_cg_gibs[] = { "Off", "On", "More gibs and blood" };
static const char* const v_cg_simpleitems[] = { "0", "1", "2" };
static const char* const n_cg_simpleitems[] = { "Off (3D)", "On", "On, raised" };
static const char* const v_cg_simpleitemsbob[] = { "0", "1", "2" };
static const char* const n_cg_simpleitemsbob[] = { "Off", "All items", "Armor, powerups, mega" };
static const char* const v_cg_lagometerTab[] = { "0", "1", "2" };
static const char* const n_cg_lagometerTab[] = { "History", "Distribution", "Distribution shape" };
static const uikFlag_t b_cg_itemfx[] =
{
	{ 1, "Bounce", 0 },
	{ 2, "Rotate", 0 },
	{ 4, "Grow on respawn", 0 },
};
static const uikFlagSet_t f_cg_itemfx = { b_cg_itemfx, ARRAY_LEN(b_cg_itemfx), 0, 0, 0, 7, 0, 0 };
static const char* const v_cg_drawbrightitems[] = { "0", "1", "2" };
static const char* const n_cg_drawbrightitems[] = { "Off", "Default", "Alternative" };
static const uikFlag_t b_cg_shadowitems[] =
{
	{ 1, "Health", 0 },
	{ 2, "Armor", 0 },
	{ 4, "Weapons", 0 },
	{ 8, "Ammo", 0 },
	{ 16, "Powerups", 0 },
	{ 32, "Flags", 0 },
};
static const uikFlagSet_t f_cg_shadowitems = { b_cg_shadowitems, ARRAY_LEN(b_cg_shadowitems), 0, 0, 0, 63, 0, 0 };
static const uikFlag_t b_cg_oldflags[] =
{
	{ 1, "Models", 0 },
	{ 2, "HUD icons", 0 },
};
static const uikFlagSet_t f_cg_oldflags = { b_cg_oldflags, ARRAY_LEN(b_cg_oldflags), 0, 0, 0, 3, 0, 0 };
static const uikFlag_t b_cg_worldflags[] =
{
	{ 1, "In the world", 0 },
	{ 2, "Screen edge", 0 },
};
static const uikFlagSet_t f_cg_worldflags = { b_cg_worldflags, ARRAY_LEN(b_cg_worldflags), 0, 0, 0, 3, 0, 0 };
static const uikFlag_t b_cg_drawspawns[] =
{
	{ 1, "Ghost models", 0 },
	{ 2, "Plasma markers", 0 },
	{ 4, "No team colors", 0 },
};
static const uikFlagSet_t f_cg_drawspawns = { b_cg_drawspawns, ARRAY_LEN(b_cg_drawspawns), 0, 0, 3, 1, 0, 0 };
static const char* const v_cg_hitsounds[] = { "-1", "0", "1", "2" };
static const char* const n_cg_hitsounds[] = { "Off", "Same pitch", "Lower with damage", "Higher with damage" };
static const char* const v_cg_smokenew[] = { "0", "1" };
static const char* const n_cg_smokenew[] = { "Old", "New, black" };
static const char* const v_cg_oldfloatsprites[] = { "0", "1" };
static const char* const n_cg_oldfloatsprites[] = { "New", "Old" };
static const char* const v_cg_hitsoundsqc[] = { "0", "1" };
static const char* const n_cg_hitsoundsqc[] = { "Default", "Quake Champions" };
static const char* const v_cg_fragsound[] = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9" };
static const char* const n_cg_fragsound[] = { "Off", "Sound 1", "Sound 2", "Sound 3", "Sound 4", "Sound 5", "Custom 6", "Custom 7", "Custom 8", "Custom 9" };
static const char* const v_cg_roundsound[] = { "0", "1", "2" };
static const char* const n_cg_roundsound[] = { "Off", "Powerup tick", "Countdown" };
static const char* const v_cg_freezesoundfix[] = { "0", "1" };
static const char* const n_cg_freezesoundfix[] = { "Default", "Replaced" };
static const char* const v_cg_footsteps[] = { "0", "1", "2" };
static const char* const n_cg_footsteps[] = { "Off", "Normal", "No metal sound" };
static const uikFlag_t b_cg_mutepowerupcountdown[] =
{
	{ 1, "Quad", 0 },
	{ 2, "Battle Suit", 0 },
	{ 4, "Haste", 0 },
	{ 8, "Invisibility", 0 },
	{ 16, "Regeneration", 0 },
	{ 32, "Flight", 0 },
};
static const uikFlagSet_t f_cg_mutepowerupcountdown = { b_cg_mutepowerupcountdown, ARRAY_LEN(b_cg_mutepowerupcountdown), 0, 0, 0, 63, 0, 0 };
static const char* const v_ui_banner[] = { "0", "1", "2" };
static const char* const n_ui_banner[] = { "Off", "Default", "Alternative" };
static const char* const v_ui_menubgstyle[] = { "1", "0" };
static const char* const n_ui_menubgstyle[] = { "Picture everywhere", "Picture in main menu only" };
static const char* const v_be_infodetail[] = { "0", "1", "2" };
static const char* const v_be_browserstarttab[] = { "0", "1", "2", "3", "4" };
static const char* const n_be_browserstarttab[] = { "Last used", "Internet", "LAN", "Favourites", "History" };
static const char* const n_be_infodetail[] = { "Off", "Default", "Fullscreen" };

// ******************************************************
// *                   COMMON TRAITS                    *
// ******************************************************

static beuiTraitUnits_t beui_units_ms[] = {{ 1000.0f, "s" }, { 60000.0f, "min" }, { 1.0f, "ms" }};
static beuiTraitUnits_t beui_units_s[] = {{ 0.001f, "ms" }, { 60.0f, "min" }, { 1.0f, "s" }};
static beuiTraitUnits_t beui_units_percentage = { 1.0f, "%" };
static beuiTraitUnits_t beui_units_mathPercentage = { 0.01f, "%" };

static const beuiSettingExtraTraits_t beui_traits_millisecondUnits[] = {
	{
		BEUI_TRAIT_VALUE_UNITS,
		&beui_units_ms[0],
	},
	{
		BEUI_TRAIT_VALUE_UNITS,
		&beui_units_ms[1],
	},
	{
		BEUI_TRAIT_VALUE_UNITS,
		&beui_units_ms[2],
	},
	{
		BEUI_TRAIT_NONE,
		NULL
	}
};

static const beuiSettingExtraTraits_t beui_traits_secondUnits[] = {
	{
		BEUI_TRAIT_VALUE_UNITS,
		&beui_units_s[0],
	},
	{
		BEUI_TRAIT_VALUE_UNITS,
		&beui_units_s[1],
	},
	{
		BEUI_TRAIT_VALUE_UNITS,
		&beui_units_s[2],
	},
	{
		BEUI_TRAIT_NONE,
		NULL
	}
};

static const beuiSettingExtraTraits_t beui_traits_percentage[] = {
	{
		BEUI_TRAIT_VALUE_UNITS,
		&beui_units_percentage,
	},
	{
		BEUI_TRAIT_NONE,
		NULL
	}
};

static const beuiSettingExtraTraits_t beui_traits_mathPercentage[] = {
	{
		BEUI_TRAIT_VALUE_UNITS,
		&beui_units_mathPercentage,
	},
	{
		BEUI_TRAIT_NONE,
		NULL
	}
};

static beuiTraitAlias_t beui_alias_negativeAsNone = { "-1", "None" };
static beuiTraitAlias_t beui_alias_zeroAsOff = { "0", "Off" };

static const beuiSettingExtraTraits_t beui_traits_negativeIsNone[] = {
	{
		BEUI_TRAIT_VALUE_ALIAS,
		&beui_alias_negativeAsNone,
	},
	{
		BEUI_TRAIT_NONE,
		NULL
	}
};

static const beuiSettingExtraTraits_t beui_traits_zeroIsOff[] = {
	{
		BEUI_TRAIT_VALUE_ALIAS,
		&beui_alias_zeroAsOff,
	},
	{
		BEUI_TRAIT_NONE,
		NULL
	}
};

// ******************************************************
// *              SETTING-SPECIFIC TRAITS               *
// ******************************************************

static beuiTraitAlias_t beui_aliases_lagometer[] = {
	{
		"0",
		"Auto"
	},
	{
		"900",
		"Vanilla"
	}
};

static const beuiSettingExtraTraits_t beui_traits_lagometerPingRange[] = {
	{
		BEUI_TRAIT_VALUE_ALIAS,
		&beui_aliases_lagometer[0]
	},
	{
		BEUI_TRAIT_VALUE_ALIAS,
		&beui_aliases_lagometer[1]
	},
	{
		BEUI_TRAIT_VALUE_UNITS,
		&beui_units_ms[2]
	},
	{
		BEUI_TRAIT_NONE,
		NULL
	}
};

static beuiTraitAlias_t beui_aliases_snow[] = {
	{
		"0",
		"Off"
	},
	{
		"1",
		"2048"
	},
	{
		"2",
		"4096"
	},
	{
		"3",
		"6144"
	},
	{
		"4",
		"8192"
	}
};

static const beuiSettingExtraTraits_t beui_traits_snow[] = {
	{
		BEUI_TRAIT_VALUE_ALIAS,
		&beui_aliases_snow[0]
	},
	{
		BEUI_TRAIT_VALUE_ALIAS,
		&beui_aliases_snow[1]
	},
	{
		BEUI_TRAIT_VALUE_ALIAS,
		&beui_aliases_snow[2]
	},
	{
		BEUI_TRAIT_VALUE_ALIAS,
		&beui_aliases_snow[3]
	},
	{
		BEUI_TRAIT_VALUE_ALIAS,
		&beui_aliases_snow[4]
	},
	{
		BEUI_TRAIT_NONE,
		NULL
	}
};

// ******************************************************
// *                      SETTINGS                      *
// ******************************************************

const beuiSetting_t beui_settings[] =
{
	BES_CAT("Controls"),
	BES_GRP("Mouse"),
	BES_SLD("Sensitivity", "sensitivity", 0.1f, 20.0f, 0.05f, 0),
	BES_CHKV("Invert mouse", "m_pitch", NULL, NULL, UIK_CVF_SIGN),
	BES_CHK("Auto zoom sensitivity", "cg_zoomSensitivityAuto", 0),
	BES_SLD("Zoom sensitivity", "cg_zoomSensitivityMultiplier", 0.01f, 2.0f, 0.01f, 0),
	BES_MAC("Acceleration", "cl_mouseAccelStyle", 0),
	BES_MAA("Acceleration amount", "cl_mouseAccel", 0),
	BES_SLD("Acceleration offset", "cl_mouseAccelOffset", 0.5f, 50.0f, 0.5f, BES_F_ADV | BES_F_ENGCVAR),
	BES_CHK("Smooth mouse", "m_filter", BES_F_ADV),
	BES_CHK("Free look", "cl_freelook", BES_F_ADV),
	BES_CHK("Oversample mouse", "cg_oversampleMouse", BES_F_ADV),
	BES_GRP("Movement & Weapons"),
	BES_CHK("Always run", "cl_run", 0),
	BES_CHK("Switch to picked up weapon", "cg_autoswitch", 0),
	BES_CHK("Skip empty weapons", "cg_ammoCheck", 0),
	BES_GRP("Keys: Move"),
	BES_KEY("Run / walk", "+speed", K_SHIFT, 0),
	BES_KEY("Walk forward", "+forward", K_UPARROW, 0),
	BES_KEY("Backpedal", "+back", K_DOWNARROW, 0),
	BES_KEY("Step left", "+moveleft", ',', 0),
	BES_KEY("Step right", "+moveright", '.', 0),
	BES_KEY("Up / jump", "+moveup", K_SPACE, 0),
	BES_KEY("Autojump", "+autojump", 0, 0),
	BES_KEY("Down / crouch", "+movedown", 'c', 0),
	BES_KEY("Turn left", "+left", K_LEFTARROW, BES_F_ADV),
	BES_KEY("Turn right", "+right", K_RIGHTARROW, BES_F_ADV),
	BES_KEY("Sidestep / turn", "+strafe", K_ALT, BES_F_ADV),
	BES_GRP("Keys: Look"),
	BES_KEY("Zoom view", "+zoom", 0, 0),
	BES_KEY("Look up", "+lookup", K_PGDN, BES_F_ADV),
	BES_KEY("Look down", "+lookdown", K_DEL, BES_F_ADV),
	BES_KEY("Mouse look", "+mlook", '/', BES_F_ADV),
	BES_KEY("Center view", "centerview", K_END, BES_F_ADV),
	BES_GRP("Keys: Shoot"),
	BES_KEY("Attack", "+attack", K_CTRL, 0),
	BES_KEY("Next weapon", "weapnext", ']', 0),
	BES_KEY("Previous weapon", "weapprev", '[', 0),
	BES_KEY("Gauntlet", "weapon 1", '1', 0),
	BES_KEY("Machinegun", "weapon 2", '2', 0),
	BES_KEY("Shotgun", "weapon 3", '3', 0),
	BES_KEY("Grenade launcher", "weapon 4", '4', 0),
	BES_KEY("Rocket launcher", "weapon 5", '5', 0),
	BES_KEY("Lightning gun", "weapon 6", '6', 0),
	BES_KEY("Railgun", "weapon 7", '7', 0),
	BES_KEY("Plasma gun", "weapon 8", '8', 0),
	BES_KEY("BFG", "weapon 9", '9', 0),
	BES_GRP("Keys: Misc"),
	BES_KEY("Show scores", "+scores", K_TAB, 0),
	BES_KEY("Show stats", "+wstats", 0, 0),
	BES_KEY("Use item", "+button2", K_ENTER, 0),
	BES_KEY("Gesture", "+button3", K_MOUSE3, 0),
	BES_KEY("Chat", "messagemode", 't', 0),
	BES_KEY("Chat - team", "messagemode2", 0, 0),
	BES_KEY("Enter chat", "enterchat", 0, 0),
	BES_KEY("Enter team chat", "enterchatteam", 0, 0),
	BES_KEY("Show chat", "+showchat", 0, 0),
	BES_KEY("Open team task wheel", "+ttwheel", 0, 0),
	BES_KEY("Chat - target", "messagemode3", 0, BES_F_ADV),
	BES_KEY("Chat - attacker", "messagemode4", 0, BES_F_ADV),
	BES_GRP("Keys: SuperHUD"),
	BES_KEY("SuperHUD 1", "+shudkey1", 0, 0),
	BES_KEY("SuperHUD 2", "+shudkey2", 0, 0),
	BES_KEY("SuperHUD 3", "+shudkey3", 0, 0),
	BES_KEY("SuperHUD 4", "+shudkey4", 0, 0),
	BES_KEY("SuperHUD 5", "+shudkey5", 0, 0),
	BES_KEY("SuperHUD 6", "+shudkey6", 0, 0),
	BES_KEY("SuperHUD 7", "+shudkey7", 0, 0),
	BES_KEY("SuperHUD 8", "+shudkey8", 0, 0),
	BES_ACT("Reset all key bindings", "Reset", BEUI_Act_ResetBinds, 0),
	BES_GRP("Joystick"),
	BES_CHK("Use joystick", "in_joystick", UIK_CVF_LATCH | BES_F_ADV),
	BES_SLD("Joystick threshold", "joy_threshold", 0.05f, 0.75f, 0.05f, BES_F_ADV),

	BES_CAT("Game"),
	BES_GRP("General"),
	BES_CHK("BE features", "be_enabled", 0),
	BES_INV("Taunts", "cg_noTaunt", 0),
	BES_CHK("Use extended menu config", "be_menuOverrides", 0),
	BES_CHK("Remember menu positions", "be_menuRemember", 0),
	BES_ACT("Clear extended menu config", "Clear", BEUI_Act_ResetOverrides, BES_F_ADV),
	BES_GRP("View"),
	BES_SLD("Field of view", "cg_fov", 60.0f, 160.0f, 1.0f, UIK_CVF_INT),
	BES_CHK("Widescreen FOV (Hor+)", "cg_fovAspectAdjust", 0),
	BES_CHK("Damage kick", "cg_damageKick", 0),
	BES_CHK("Fall kick", "cg_fallKick", 0),
	BES_SLD_EX("Screen size", "cg_viewsize", 30.0f, 100.0f, 10.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_percentage),
	BES_CHK("Underwater warp", "cg_underwaterFovWarp", BES_F_ADV),
	BES_SLD("Bob pitch (walk)", "cg_bobpitch", 0.0f, 0.01f, 0.001f, BES_F_ADV),
	BES_SLD("Bob roll (walk)", "cg_bobroll", 0.0f, 0.01f, 0.001f, BES_F_ADV),
	BES_SLD("Bob up (walk)", "cg_bobup", 0.0f, 0.02f, 0.001f, BES_F_ADV),
	BES_SLD("Run pitch", "cg_runpitch", 0.0f, 0.01f, 0.001f, BES_F_ADV),
	BES_SLD("Run roll", "cg_runroll", 0.0f, 0.01f, 0.001f, BES_F_ADV),
	BES_CHK("Third person", "cg_thirdPerson", BES_F_ADV),
	BES_SLD_EX("Third person orbit delay", "cg_cameraOrbitDelay", 0.0f, 500.0f, 5.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_millisecondUnits),
	BES_GRP("Zoom"),
	BES_SLD("Zoom field of view", "cg_zoomfov", 5.0f, 90.0f, 0.5f, 0),
	BES_SLD_EX("Zoom time", "cg_zoomTime", 0.0f, 1000.0f, 10.0f, UIK_CVF_INT, beui_traits_millisecondUnits),
	BES_FLG("Reset zoom", "cg_zoomAutoReset", &f_cg_zoomautoreset, 0),
	BES_GRP("Kill cam"),
	BES_CMB("Kill cam", "cg_killcam", v_cg_killcam, n_cg_killcam, 0),
	BES_BIC("Kill cam font", "interface_killcam_font", 0),
	BES_GRP("Spectating"),
	BES_CHK("Always follow someone alive", "cg_autoFollow", 0),
	BES_CHK("Follow the killer", "cg_followkiller", 0),
	BES_CHK("Follow powerups", "cg_followpowerup", 0),
	BES_CMB("Enemy markers", "cg_specMode", v_cg_specmode, n_cg_specmode, 0),
	BES_CHK("Highlight players", "cg_spectGlow", 0),
	BES_CHK("Team perspective", "cg_spectPOV", 0),
	BES_CHK("Original followed player model", "cg_spectOrigModel", 0),
	BES_CHK("View cam follows players", "cg_followviewcam", BES_F_ADV),
	BES_GRP("Demos & Screenshots"),
	BES_FLG("At match end", "cg_autoAction", &f_cg_autoaction, 0),
	BES_CHK("Auto record demos", "cl_autoRecordDemo", BES_F_ENGCVAR),
	BES_CHK("Recording message", "ch_recordMessage", 0),
	BES_INV("MOTD in demos", "cg_NoMOTDDisplayDuringDemo", BES_F_ADV),
	BES_CHK("JPEG screenshots", "cg_useScreenShotJPEG", BES_F_ADV),
	BES_GRP("Demo playback"),
	BES_CMB("Control panel", "cg_demoPanel", v_cg_demopanel, n_cg_demopanel, 0),
	BES_SLD_EX("Hide after", "cg_demoPanelHide", 500.0f, 10000.0f, 250.0f, UIK_CVF_INT, beui_traits_millisecondUnits),
	BES_SLD_EX("Panel opacity", "cg_demoPanelAlpha", 0.0f, 1.0f, 0.05f, 0, beui_traits_mathPercentage),
	BES_FLG("Timeline marks", "cg_demoMarkers", &f_cg_demomarkers, 0),
	BES_SLD_EX("Seek step", "cg_demoSeekStep", 1.0f, 60.0f, 1.0f, UIK_CVF_INT, beui_traits_secondUnits),
	BES_SLD("Seek speed limit", "cg_demoSeekSpeed", 0.0f, 1000.0f, 50.0f, UIK_CVF_INT | BES_F_ADV),
	BES_CHK("Demo card in DEMOS", "ui_demoCard", 0),
	BES_CMB("Sort in DEMOS", "ui_demoSort", v_ui_demosort, n_ui_demosort, 0),
	BES_CMB("Dates in DEMOS", "ui_demoDateFilter", v_ui_demodatefilter, n_ui_demodatefilter, 0),
	BES_CHK("Read demos for the card", "ui_demoScan", BES_F_ADV),
	BES_GRP("Hits & Prediction"),
	BES_FLG("Instant hits", "cg_predictHitscan", &f_cg_predicthitscan, 0),
	BES_CMB("Instant shots", "cg_delag", v_cg_delag, n_cg_delag, 0),
	BES_CMB("Projectile lag compensation", "cg_projectileNudge", v_cg_projectilenudge, n_cg_projectilenudge, 0),
	BES_CHK("Instant item pickups", "cg_predictItems", 0),
	BES_CHK("Smooth steps", "cg_predictStepOffset", 0),
	BES_CHK("Smooth ducking", "cg_smoothDucking", 0),
	BES_INV("Movement prediction", "cg_nopredict", BES_F_ADV),
	BES_CHK("Optimize prediction", "cg_optimizePrediction", BES_F_ADV),
	BES_SLD_EX("Error decay", "cg_errordecay", 0.0f, 500.0f, 10.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_millisecondUnits),
	BES_CMB("Instant knockback", "cg_predictKnockback", v_cg_predictknockback, n_cg_predictknockback, BES_F_ADV),
	BES_GRP("Player smoothing"),
	BES_CHK("Smooth players", "cg_smoothClients", 0),
	BES_CHK("Enhanced interpolation", "cg_enhancedInterpolation", 0),
	BES_SLD_EX("Interpolation offset", "cg_entityOverpolate", -20.0f, 20.0f, 1.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_millisecondUnits),
	BES_CHK("Smooth time (test)", "cg_smoothTime", BES_F_ADV),
	BES_GRP("Connection"),
	BES_CHK("Allow downloads", "cl_allowDownload", 0),
	BES_CMB("Data rate", "rate", rate_values, rate_names, BES_F_ADV),
	BES_SLD("Max packets", "cl_maxpackets", 15.0f, 125.0f, 1.0f, UIK_CVF_INT | BES_F_ADV),
	BES_SLD_EX("Time nudge", "cl_timenudge", -50.0f, 50.0f, 1.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_millisecondUnits),
	BES_SLD_EX("Pmove msec", "pmove_msec", 1.0f, 33.0f, 1.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_millisecondUnits),
	BES_GRP("Automation"),
	BES_CHK("Weapon commands", "cg_exec_weapons", BES_F_ADV),
	BES_TXT("On Gauntlet", "cg_exec_gauntlet", 255, BES_F_ADV),
	BES_TXT("On Machinegun", "cg_exec_mg", 255, BES_F_ADV),
	BES_TXT("On Shotgun", "cg_exec_sg", 255, BES_F_ADV),
	BES_TXT("On Grenade launcher", "cg_exec_gl", 255, BES_F_ADV),
	BES_TXT("On Rocket launcher", "cg_exec_rl", 255, BES_F_ADV),
	BES_TXT("On Lightning gun", "cg_exec_lg", 255, BES_F_ADV),
	BES_TXT("On Railgun", "cg_exec_rg", 255, BES_F_ADV),
	BES_TXT("On Plasma gun", "cg_exec_pg", 255, BES_F_ADV),
	BES_TXT("On BFG", "cg_exec_bfg", 255, BES_F_ADV),
	BES_CHK("Game type commands", "cg_exec_gametypes", BES_F_ADV),
	BES_TXT("On FFA", "cg_exec_dm", 255, BES_F_ADV),
	BES_TXT("On Tournament", "cg_exec_tourney", 255, BES_F_ADV),
	BES_TXT("On Team Deathmatch", "cg_exec_tdm", 255, BES_F_ADV),
	BES_TXT("On Capture The Flag", "cg_exec_ctf", 255, BES_F_ADV),
	BES_TXT("On Clan Arena", "cg_exec_ca", 255, BES_F_ADV),
	BES_TXT("On Freeze Tag", "cg_exec_freeze", 255, BES_F_ADV),
	BES_TXT("On joining the game", "cg_exec_joinGame", 255, BES_F_ADV),
	BES_TXT("On joining spectators", "cg_exec_joinSpec", 255, BES_F_ADV),
	BES_TXT("On match start", "cg_exec_warmupEnded", 255, BES_F_ADV),
	BES_TXT("On match end", "cg_exec_intermission", 255, BES_F_ADV),
	BES_CHK("Commands of HUD configs", "cg_exec_shud", BES_F_ADV),

	BES_CAT("Players & Team"),
	BES_GRP("Appearance"),
	BES_ACT("You, team and enemy settings", "Open...", BEUI_Act_PlayerScreen, 0),
	BES_GRP("Names"),
	BES_CMB("Replace names", "cg_giveName", v_cg_givename, n_cg_givename, UIK_CVF_LATCH),
	BES_CMB("Player ID", "cg_playersID", v_cg_playersid, n_cg_playersid, UIK_CVF_LATCH),
	BES_CMB("Player XID", "cg_playersXID", v_cg_playersxid, n_cg_playersxid, UIK_CVF_LATCH),
	BES_CMB("Names under crosshair", "cg_drawCrosshairNames", v_cg_drawcrosshairnames, n_cg_drawcrosshairnames, 0),
	BES_GRP("Bodies & Models"),
	BES_CMB("Dead body tint", "cg_deadBodyBlack", v_cg_deadbodyblack, n_cg_deadbodyblack, 0),
	BES_CHK("Hide dead bodies", "cg_deadBodyFilter", 0),
	BES_CHK("Invisible dead bodies", "cg_deadBodyInvisible", 0),
	BES_CHK("Lean animation", "cg_showPlayerLean", BES_F_ADV),
	BES_CHK("Breath", "cg_enableBreath", BES_F_ADV),
	BES_GRP("Teammate markers"),
	BES_FLG("Marker above teammates", "cg_drawFriend", &f_cg_drawfriend, 0),
	BES_CHK("Screen edge markers", "cg_drawHudMarkers", 0),
	BES_FLG("See teammates through walls", "cg_friendsWallhack", &f_cg_friendswallhack, 0),
	BES_CHK("See frozen through walls", "cg_friendsWallhackFrozen", 0),
	BES_CHK("Snowflake on frozen", "cg_teamFrozenFoe", 0),
	BES_CMB("Marker look", "cg_oldFloatSprites", v_cg_oldfloatsprites, n_cg_oldfloatsprites, UIK_CVF_LATCH),
	BES_SLD("Edge marker size", "cg_friendHudMarkerSize", 0.25f, 4.0f, 0.05f, BES_F_ADV),
	BES_SLD("Edge marker max distance", "cg_friendHudMarkerMaxDist", 0.0f, 4000.0f, 50.0f, UIK_CVF_INT | BES_F_ADV),
	BES_SLD_EX("Edge marker min scale", "cg_friendHudMarkerMinScale", 0.0f, 2.0f, 0.05f, BES_F_ADV, beui_traits_mathPercentage),
	BES_SLD_EX("Edge marker max scale", "cg_friendHudMarkerMaxScale", 0.0f, 4.0f, 0.1f, BES_F_ADV, beui_traits_mathPercentage),
	BES_SLD("Overhead icon size", "cg_floatSpriteMinSize", 0.4f, 2.0f, 0.1f, BES_F_ADV),
	BES_SLD("Overhead icon distance", "cg_floatSpriteMaxDist", 0.0f, 3200.0f, 50.0f, UIK_CVF_INT | BES_F_ADV),
	BES_GRP("Team indicator"),
	BES_FLG("Team indicator", "cg_teamIndicator", &f_cg_teamindicator, 0),
	BES_SLD_EX("Text scale", "cg_teamIndicatorAdjust", 0.5f, 2.0f, 0.05f, 0, beui_traits_mathPercentage),
	BES_FNT("Font", "cg_teamIndicatorfont", 0),
	BES_CLR("Text color", "cg_teamIndicatorColor", BES_F_ADV),
	BES_SLD_EX("Text opacity", "cg_teamIndicatorOpaque", 0.0f, 1.0f, 0.01f, BES_F_ADV, beui_traits_mathPercentage),
	BES_CLR("Background color", "cg_teamIndicatorBgColor", BES_F_ADV),
	BES_SLD_EX("Background opacity", "cg_teamIndicatorBgOpaque", 0.0f, 1.0f, 0.01f, BES_F_ADV, beui_traits_mathPercentage),
	BES_SZP("Font width", "cg_teamIndicatorFontSize", 0, 2.0f, 32.0f, 0.5f, BES_F_ADV),
	BES_SZP("Font height", "cg_teamIndicatorFontSize", 1, 2.0f, 32.0f, 0.5f, BES_F_ADV),
	BES_SLD("Name length", "cg_teamIndicatorMaxLength", 1.0f, 32.0f, 1.0f, UIK_CVF_INT | BES_F_ADV),
	BES_SLD("Height offset", "cg_teamIndicatorOffset", -12.0f, 32.0f, 1.0f, UIK_CVF_INT | BES_F_ADV),
	BES_CHK("Fade when aimed at", "cg_teamIndicatorFade", BES_F_ADV),
	BES_SLD("Fade radius", "cg_teamIndicatorFadeRadius", 0.0f, 1024.0f, 16.0f, UIK_CVF_INT | BES_F_ADV),
	BES_GRP("Team tasks"),
	BES_FLG("Team tasks", "cg_teamTask", &f_cg_teamtask, 0),
	BES_FNT("Font", "cg_teamTaskfont", 0),
	BES_SLD("Edge marker size", "cg_teamTaskHudMarkerSize", 0.25f, 4.0f, 0.05f, 0),
	BES_SLD_EX("Show time", "cg_teamTaskMarkTime", 500.0f, 30000.0f, 500.0f, UIK_CVF_INT, beui_traits_millisecondUnits),
	BES_CLR("Theme color", "cg_teamTaskThemeColor", 0),
	BES_FLG("New sounds", "cg_teamTaskNewSounds", &f_cg_teamtasknewsounds, 0),
	BES_FLG("Task wheel", "cg_teamTaskWheel", &f_cg_teamtaskwheel, 0),
	BES_SLD_EX("Wheel scale", "cg_teamTaskWheelScale", 0.25f, 3.0f, 0.05f, 0, beui_traits_mathPercentage),
	BES_SLD("Wheel sensitivity", "cg_teamTaskWheelSensitivity", 0.1f, 10.0f, 0.1f, BES_F_ADV),
	BES_TTW("Wheel items", "cg_teamTaskWheelSet", 0),
	BES_CMB("Smart default task", "cg_teamTaskSmartDefault", smartdef_values, smartdef_names, 0),
	BES_RCT("Sent mark position", "sentmark", BES_F_ADV),
	BES_SLD_EX("Marker opacity", "cg_teamTaskOpaque", 0.0f, 1.0f, 0.01f, BES_F_ADV, beui_traits_mathPercentage),
	BES_SLD_EX("Marker scale", "cg_teamTaskScale", 0.25f, 4.0f, 0.05f, BES_F_ADV, beui_traits_mathPercentage),
	BES_SLD("Marker min size", "cg_teamTaskIconMinSize", 0.0f, 32.0f, 1.0f, UIK_CVF_INT | BES_F_ADV),
	BES_SLD_EX("Opacity when aimed at", "cg_teamTaskFade", 0.0f, 1.0f, 0.05f, BES_F_ADV, beui_traits_mathPercentage),
	BES_SLD("Fade radius", "cg_teamTaskFadeRadius", 0.0f, 1024.0f, 16.0f, UIK_CVF_INT | BES_F_ADV),
	BES_SLD("Edge marker max distance", "cg_teamTaskHudMarkerMaxDist", 0.0f, 4000.0f, 50.0f, UIK_CVF_INT | BES_F_ADV),
	BES_SLD_EX("Edge marker min scale", "cg_teamTaskHudMarkerMinScale", 0.0f, 2.0f, 0.05f, BES_F_ADV, beui_traits_mathPercentage),
	BES_SLD_EX("Edge marker max scale", "cg_teamTaskHudMarkerMaxScale", 0.0f, 4.0f, 0.1f, BES_F_ADV, beui_traits_mathPercentage),

	BES_CAT("Crosshair"),
	BES_GRP("Preview"),
	BES_XPV("Crosshair preview"),
	BES_GRP("Crosshair"),
	BES_SLD("Crosshair", "cg_drawCrosshair", 0.0f, 80.0f, 1.0f, UIK_CVF_INT),
	BES_SLD("Size", "cg_crosshairSize", 1.0f, 128.0f, 1.0f, UIK_CVF_INT),
	BES_CLR("Color", "ch_crosshairColor", 0),
	BES_SLD_EX("Transparency", "ch_crosshairOpaque", 0.0f, 1.0f, 0.05f, 0, beui_traits_mathPercentage),
	BES_CHK("Scale with distance", "ch_crosshairAutoScale", 0),
	BES_CHK("Rotate 45 degrees", "ch_crosshair45", BES_F_ADV),
	BES_CHK("Color by health", "cg_crosshairHealth", BES_F_ADV),
	BES_CHK("Pulse on pickup", "cg_crosshairPulse", BES_F_ADV),
	BES_GRP("Hit reaction"),
	BES_FLG("Effects", "ch_crosshairAction", &f_ch_crosshairaction, 0),
	BES_HCL("Hit colors", "ch_crosshairActionColor", 0),
	BES_SLD_EX("Pulse scale", "ch_crosshairActionScale", 0.1f, 4.0f, 0.1f, BES_F_ADV, beui_traits_mathPercentage),
	BES_SLD_EX("Effect time", "ch_crosshairActionTime", 50.0f, 1000.0f, 10.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_millisecondUnits),
	BES_GRP("Decoration"),
	BES_SLD("Decoration", "ch_crosshairDecor", 0.0f, 34.0f, 1.0f, UIK_CVF_INT),
	BES_SLD("Size", "ch_crosshairDecorSize", 1.0f, 128.0f, 1.0f, UIK_CVF_INT),
	BES_CLR("Color", "ch_crosshairDecorColor", 0),
	BES_SLD_EX("Transparency", "ch_crosshairDecorOpaque", 0.0f, 1.0f, 0.05f, 0, beui_traits_mathPercentage),
	BES_CHK("Rotate 45 degrees", "ch_crosshairDecor45", 0),
	BES_GRP("Decoration hit reaction"),
	BES_FLG("Effects", "ch_crosshairDecorAction", &f_ch_crosshairdecoraction, 0),
	BES_HCL("Hit colors", "ch_crosshairDecorActionColor", 0),
	BES_SLD_EX("Pulse scale", "ch_crosshairDecorActionScale", 0.1f, 4.0f, 0.1f, BES_F_ADV, beui_traits_mathPercentage),
	BES_SLD_EX("Effect time", "ch_crosshairDecorActionTime", 50.0f, 1000.0f, 10.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_millisecondUnits),
	BES_GRP("Per weapon"),
	BES_SLD_EX("Gauntlet", "cg_drawCrosshairGauntlet", -1.0f, 80.0f, 1.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_negativeIsNone),
	BES_SLD_EX("Machinegun", "cg_drawCrosshairMachinegun", -1.0f, 80.0f, 1.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_negativeIsNone),
	BES_SLD_EX("Shotgun", "cg_drawCrosshairShotgun", -1.0f, 80.0f, 1.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_negativeIsNone),
	BES_SLD_EX("Grenade launcher", "cg_drawCrosshairGrenadeLauncher", -1.0f, 80.0f, 1.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_negativeIsNone),
	BES_SLD_EX("Rocket launcher", "cg_drawCrosshairRocketLauncher", -1.0f, 80.0f, 1.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_negativeIsNone),
	BES_SLD_EX("Lightning gun", "cg_drawCrosshairLightning", -1.0f, 80.0f, 1.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_negativeIsNone),
	BES_SLD_EX("Railgun", "cg_drawCrosshairRailgun", -1.0f, 80.0f, 1.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_negativeIsNone),
	BES_SLD_EX("Plasma gun", "cg_drawCrosshairPlasmagun", -1.0f, 80.0f, 1.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_negativeIsNone),
	BES_SLD_EX("BFG", "cg_drawCrosshairBFG", -1.0f, 80.0f, 1.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_negativeIsNone),
	BES_CHK("Hide while firing LG", "cg_lightningHideCrosshair", BES_F_ADV),
	BES_GRP("Position"),
	BES_SLD("Offset X", "cg_crosshairX", -128.0f, 128.0f, 1.0f, UIK_CVF_INT | BES_F_ADV),
	BES_SLD("Offset Y", "cg_crosshairY", -128.0f, 128.0f, 1.0f, UIK_CVF_INT | BES_F_ADV),
	BES_CHK("Aspect ratio fix", "cg_crosshairAspectRatioFix", BES_F_ADV),

	BES_CAT("HUD"),
	BES_GRP("SuperHUD"),
	BES_CHK("SuperHUD", "cg_shud", 0),
	BES_ACT("HUD config", "Choose...", BEUI_Act_HudConfig, 0),
	BES_CMB("Style", "cg_shudStyle", v_cg_shudstyle, n_cg_shudstyle, 0),
	BES_ACT("Window layout", "Open...", BEUI_Act_LayoutPreview, 0),
	BES_TXT("Config name", "ch_file", 64, BES_F_ADV),
	BES_FLG("Tracked weapons", "cg_shud_currentWeapons", &f_cg_shud_currentweapons, BES_F_ADV),
	BES_FNT("Config list font", "ui_shudListFont", BES_F_ADV),
	BES_GRP("On screen"),
	BES_CHK("2D HUD", "cg_draw2D", 0),
	BES_CMB("Timer", "cg_drawTimer", v_cg_drawtimer, n_cg_drawtimer, 0),
	BES_CHK("Timer counts down", "cg_countdownTimer", 0),
	BES_CMB("Speed", "ch_drawSpeed", v_ch_drawspeed, n_ch_drawspeed, 0),
	BES_CHK("Low ammo warning", "cg_drawAmmoWarning", 0),
	BES_CMB("Visual sounds (mutes the game)", "cg_visualSounds", v_cg_visualsounds, n_cg_visualsounds, 0),
	BES_FLG("Rewards", "cg_drawRewards", &f_cg_drawrewards, 0),
	BES_CHK("Classic medals", "cg_oldMedals", 0),
	BES_CMB("Unique color on portrait", "cg_drawUniqueColors", v_cg_drawuniquecolors, n_cg_drawuniquecolors, 0),
	BES_CHK("Real heads", "cg_drawRealHeads", 0),
	BES_CHK("Icons", "cg_drawIcons", BES_F_ADV),
	BES_CHK("3D icons", "cg_draw3dIcons", BES_F_ADV),
	BES_GRP("CGaz"),
	BES_CHK("CGaz HUD", "cg_cgaz", 0),
	BES_SLD("Vertical position", "cg_cgazY", 0.0f, 479.0f, 1.0f, BES_F_ADV),
	BES_SLD("Strip height", "cg_cgazHeight", 1.0f, 480.0f, 1.0f, BES_F_ADV),
	BES_SLD("Minimum speed", "cg_cgazMinSpeed", 0.0f, 2000.0f, 1.0f, BES_F_ADV),
	BES_SLD_EX("Opacity", "cg_cgazAlpha", 0.0f, 1.0f, 0.01f, BES_F_ADV, beui_traits_mathPercentage),
	BES_CLR("No acceleration color", "cg_cgazColorNoAccel", BES_F_ADV),
	BES_CLR("Partial acceleration color", "cg_cgazColorPartialAccel", BES_F_ADV),
	BES_CLR("Full acceleration color", "cg_cgazColorFullAccel", BES_F_ADV),
	BES_CLR("Turn zone color", "cg_cgazColorTurnZone", BES_F_ADV),
	BES_GRP("Health & Armor"),
	BES_FLG("Color levels", "cg_healthColorLevels", &f_cg_healthcolorlevels, 0),
	BES_CLR("High color", "cg_healthColor", 0),
	BES_CLR("Mid color", "cg_healthMidColor", 0),
	BES_SLD("Mid level", "cg_healthMid", 0.0f, 300.0f, 5.0f, UIK_CVF_INT),
	BES_CLR("Low color", "cg_healthLowColor", 0),
	BES_SLD("Low level", "cg_healthLow", 0.0f, 200.0f, 5.0f, UIK_CVF_INT),
	BES_FLG("Bar style", "cg_healthBarStyle", &f_cg_healthbarstyle, BES_F_ADV),
	BES_GRP("Damage numbers"),
	BES_FLG("Damage numbers", "cg_damagePlums", &f_cg_damageplums, 0),
	BES_CLR("Color", "cg_damagePlumsColor", 0),
	BES_SLD("Size", "cg_damagePlumSize", 2.0f, 32.0f, 0.5f, 0),
	BES_CHK("Score numbers", "cg_scorePlums", 0),
	BES_CMB("Digit style", "cg_numbersSet", v_cg_numbersset, n_cg_numbersset, 0),
	BES_SLD_EX("Stacking time", "cg_damagePlumsTimeout", 0.0f, 3000.0f, 50.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_millisecondUnits),
	BES_FLG("Weapons", "cg_damagePlumsWeapons", &f_cg_damageplumsweapons, BES_F_ADV),
	BES_GRP("Damage taken"),
	BES_CMB("Effect", "cg_damageDraw", v_cg_damagedraw, n_cg_damagedraw, 0),
	BES_FLG("Screen frame", "cg_damageDrawFrame", &f_cg_damagedrawframe, 0),
	BES_SLD("Frame thickness", "cg_damageFrameSize", 1.0f, 512.0f, 1.0f, UIK_CVF_INT),
	BES_SLD_EX("Frame opacity", "cg_damageFrameOpaque", 0.1f, 1.0f, 0.01f, 0, beui_traits_mathPercentage),
	BES_SLD_EX("Indicator opacity", "cg_damageIndicatorOpaque", 0.0f, 1.0f, 0.01f, BES_F_ADV, beui_traits_mathPercentage),
	BES_SLD_EX("Indicator scale", "cg_damageIndicatorScale", 0.0f, 2.0f, 0.05f, BES_F_ADV, beui_traits_mathPercentage),
	BES_GRP("Team overlay"),
	BES_CMB("Team overlay", "cg_drawTeamOverlay", v_cg_drawteamoverlay, n_cg_drawteamoverlay, 0),
	BES_CMB("Health", "cg_teamHealthBar", v_cg_teamhealthbar, n_cg_teamhealthbar, 0),
	BES_SLD("Location width", "cg_MaxlocationWidth", 0.0f, 64.0f, 1.0f, UIK_CVF_INT | UIK_CVF_LATCH | BES_F_ADV),
	BES_GRP("Chat"),
	BES_CMB("Console chat", "cg_chatEnable", v_cg_chatenable, n_cg_chatenable, 0),
	BES_CMB("HUD chat", "cg_shudChatEnable", v_cg_shudchatenable, n_cg_shudchatenable, 0),
	BES_CLR("Chat color", "cg_chatColor", BES_F_PALETTE),
	BES_CLR("Team chat color", "cg_teamChatColor", BES_F_PALETTE),
	BES_INV("Chat beep", "cg_noChatBeep", 0),
	BES_INV("Team chat beep", "cg_noTeamChatBeep", 0),
	BES_FLG("Hide server messages", "cg_ignoreServerMessages", &f_cg_ignoreservermessages, 0),
	BES_CHK("Team chat only", "ch_TeamchatOnly", BES_F_ADV),
	BES_CHK("Custom locations", "cg_customLoc", UIK_CVF_LATCH | BES_F_ADV),
	BES_CHK("Colored locations", "ch_ColorLocations", BES_F_ADV),
	BES_CHK("Hide locations in team chat", "ch_FilterLocationsTeamchat", BES_F_ADV),
	BES_GRP("Chat window"),
	BES_FLG("Chat window", "cg_chatWindow", &f_cg_chatwindow, 0),
	BES_RCT("Position & size", "chat", 0),
	BES_SLD_EX("Show time", "cg_chatWindowMessageTime", 0.0f, 15000.0f, 250.0f, UIK_CVF_INT, beui_traits_millisecondUnits),
	BES_CLR("Background color", "cg_chatWindowBgColor", 0),
	BES_SLD_EX("Background opacity", "cg_chatWindowBgOpaque", 0.0f, 1.0f, 0.01f, 0, beui_traits_mathPercentage),
	BES_FNT("Font", "cg_chatWindowfont", 0),
	BES_SZP("Font width", "cg_chatWindowFontSize", 0, 2.0f, 32.0f, 0.5f, BES_F_ADV),
	BES_SZP("Font height", "cg_chatWindowFontSize", 1, 2.0f, 32.0f, 0.5f, BES_F_ADV),
	BES_CMB("Favorite emoji keys", "cg_chatWindowNumLock", v_cg_chatwindownumlock, n_cg_chatwindownumlock, BES_F_ADV),
	BES_CLR("Emoji list background", "cg_emojiListBgColor", BES_F_ADV),
	BES_SLD_EX("Emoji list opacity", "cg_emojiListOpaque", 0.0f, 1.0f, 0.01f, BES_F_ADV, beui_traits_mathPercentage),
	BES_FNT("Emoji list font", "cg_emojiListfont", BES_F_ADV),
	BES_GRP("Messages"),
	BES_CMB("Center messages", "cg_drawCenterMessages", v_cg_drawcentermessages, n_cg_drawcentermessages, 0),
	BES_CHK("Kill feed", "ch_Obituaries", 0),
	BES_CHK("Kills in console", "cg_conObituaries", 0),
	BES_CHK("Frag message", "ch_fragMessage", 0),
	BES_FNT("Center messages font", "cg_centerMessagesFont", BES_F_ADV),
	BES_CHK("printui command", "cg_printui", BES_F_ADV),
	BES_TXT("printui template 1", "cg_printui_template", 64, BES_F_ADV),
	BES_TXT("printui template 2", "cg_printui_template2", 64, BES_F_ADV),
	BES_GRP("Scoreboard"),
	BES_FLG("Alternative scoreboard", "cg_scoreboardBE", &f_cg_scoreboardbe, 0),
	BES_TCL("Blue team colors", "cg_scoreboardBtColors", 0),
	BES_TCL("Red team colors", "cg_scoreboardRtColors", 0),
	BES_CLR("Spectators color", "cg_scoreboardSpecColor", 0),
	BES_CHK("Player IDs", "cg_scoreboardShowId", 0),
	BES_SLD_EX("Background opacity", "cg_scoreTransparency", 0.0f, 1.0f, 0.01f, 0, beui_traits_mathPercentage),
	BES_CMB("Powerups", "cg_scoreboardDrawPowerUps", v_cg_scoreboarddrawpowerups, n_cg_scoreboarddrawpowerups, 0),
	BES_CMB("Weapon accuracy", "cg_drawAccuracy", v_cg_drawaccuracy, n_cg_drawaccuracy, 0),
	BES_FNT("Font", "cg_scoreboardfont", BES_F_ADV),
	BES_CHK("Hide scoreboard (XQ3E)", "cg_hideScores", BES_F_ADV),
	BES_FNT("Accuracy font", "cg_accuracyfont", BES_F_ADV),
	BES_SZP("Accuracy font width", "cg_accuracyFontSize", 0, 2.0f, 32.0f, 0.5f, BES_F_ADV),
	BES_SZP("Accuracy font height", "cg_accuracyFontSize", 1, 2.0f, 32.0f, 0.5f, BES_F_ADV),
	BES_SLD("Accuracy icon size", "cg_accuracyIconSize", 4.0f, 64.0f, 1.0f, UIK_CVF_INT | BES_F_ADV),
	BES_GRP("Match stats"),
	BES_CHK("Show at match end", "cg_bestats_autoaction", 0),
	BES_CMB("Style", "cg_bestats_style", v_cg_bestats_style, n_cg_bestats_style, 0),
	BES_RCT("Position & size", "bestats", 0),
	BES_CLR("Background color", "cg_bestats_bgColor", 0),
	BES_SLD_EX("Background opacity", "cg_bestats_bgOpaque", 0.0f, 1.0f, 0.01f, 0, beui_traits_mathPercentage),
	BES_FNT("Font", "cg_bestats_font", BES_F_ADV),
	BES_SZP("Font width", "cg_bestats_textSize", 0, 2.0f, 32.0f, 0.5f, BES_F_ADV),
	BES_SZP("Font height", "cg_bestats_textSize", 1, 2.0f, 32.0f, 0.5f, BES_F_ADV),
	BES_SLD("Spacing", "cg_bestats_spacingAdjust", 0.5f, 2.0f, 0.05f, BES_F_ADV),
	BES_SLD("Width cutoff", "cg_bestats_widthCutoff", 0.0f, 320.0f, 1.0f, UIK_CVF_INT | BES_F_ADV),
	BES_GRP("Round stats"),
	BES_CHK("Show at round end", "cg_roundStats_autoaction", 0),
	BES_TXT("Position", "cg_roundStats_pos", 64, BES_F_ADV),
	BES_CLR("Background color", "cg_roundStats_bgColor", BES_F_ADV),
	BES_SLD_EX("Background opacity", "cg_roundStats_bgOpaque", 0.0f, 1.0f, 0.01f, BES_F_ADV, beui_traits_mathPercentage),
	BES_CLR("Border color", "cg_roundStats_borderColor", BES_F_ADV),
	BES_FNT("Font", "cg_roundStats_font", BES_F_ADV),
	BES_SZP("Font width", "cg_roundStats_textSize", 0, 2.0f, 32.0f, 0.5f, BES_F_ADV),
	BES_SZP("Font height", "cg_roundStats_textSize", 1, 2.0f, 32.0f, 0.5f, BES_F_ADV),
	BES_SLD("Spacing", "cg_roundStats_spacingAdjust", 0.5f, 4.0f, 0.05f, BES_F_ADV),
	BES_SLD("Width cutoff", "cg_roundStats_widthCutoff", 0.0f, 40.0f, 1.0f, UIK_CVF_INT | BES_F_ADV),
	BES_GRP("Text"),
	BES_FLG("Disable text effects", "cg_disableTextEffects", &f_cg_disabletexteffects, BES_F_ADV),
	BES_CHK("Sharp 2D icons", "cg_nomip", BES_F_ADV),
	BES_SZP("Font shadow X", "be_fontShadowOffset", 0, -0.25f, 0.25f, 0.01f, BES_F_ADV),
	BES_SZP("Font shadow Y", "be_fontShadowOffset", 1, -0.25f, 0.25f, 0.01f, BES_F_ADV),
	BES_SZP("TTF shadow X", "be_ttfShadowOffset", 0, -0.25f, 0.25f, 0.01f, BES_F_TTF | BES_F_ADV),
	BES_SZP("TTF shadow Y", "be_ttfShadowOffset", 1, -0.25f, 0.25f, 0.01f, BES_F_TTF | BES_F_ADV),
	BES_SLD("TTF vertical offset", "be_ttfFontOffset", -0.5f, 0.5f, 0.01f, BES_F_TTF | BES_F_ADV),
	BES_SLD_EX("TTF scale", "be_ttfScale", 0.25f, 2.0f, 0.05f, BES_F_TTF | BES_F_ADV, beui_traits_mathPercentage),
	BES_GRP("Classic HUD (SuperHUD off)"),
	BES_CHK("Status bar", "cg_drawStatus", BES_F_ADV),
	BES_CHK("FPS", "cg_drawFPS", BES_F_ADV),
	BES_CHK("Ping", "cg_drawPing", BES_F_ADV),
	BES_CMB("Lagometer", "cg_lagometer", v_cg_lagometer, n_cg_lagometer, BES_F_ADV),
	BES_CHK("Attacker", "cg_drawAttacker", BES_F_ADV),
	BES_SLD("Team chat lines", "cg_teamChatHeight", 1.0f, 8.0f, 1.0f, UIK_CVF_INT | BES_F_ADV),
	BES_SLD_EX("Team chat time", "cg_teamChatTime", 0.0f, 15000.0f, 250.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_millisecondUnits),
	BES_CHK("Reverse team chat", "ch_InverseTeamChat", BES_F_ADV),
	BES_GRP("Lagometer & Network stats"),
	BES_SLD_EX("Ping range", "cg_lagometerPingRange", 0.0f, 900.0f, 1.0f, BES_F_ADV, beui_traits_lagometerPingRange),
	BES_CHK("Enable grid", "cg_lagometerDrawGrid", BES_F_ADV),
	BES_SLD_EX("Grid density", "cg_lagometerDelimiterStep", 8.0f, 128.0f, 1.0f, BES_F_ADV, beui_traits_millisecondUnits),
	BES_CMB("Lagometer tab", "cg_lagometerTab", v_cg_lagometerTab, n_cg_lagometerTab, BES_F_ADV),
	BES_CAT("Visuals"),
	BES_GRP("Weapon in hand"),
	BES_FLG("Show weapon", "cg_drawGun", &f_cg_drawgun, 0),
	BES_CMB("Side", "cg_gunPos", v_cg_gunpos, n_cg_gunpos, 0),
	BES_CLR("Ghost color", "cg_gunColor", 0),
	BES_SLD_EX("Ghost opacity", "cg_gunOpaque", 0.0f, 1.0f, 0.01f, 0, beui_traits_mathPercentage),
	BES_CHK("Frag effect", "cg_fragEffect", 0),
	BES_SLD("Offset forward", "cg_gunX", -10.0f, 10.0f, 0.5f, BES_F_ADV),
	BES_SLD("Offset sideways", "cg_gunY", -10.0f, 10.0f, 0.5f, BES_F_ADV),
	BES_SLD("Offset up", "cg_gunZ", -10.0f, 10.0f, 0.5f, BES_F_ADV),
	BES_CHK("4:3 stretch fix", "cg_drawGunForceAspect", BES_F_ADV),
	BES_CLR("Frag effect color", "cg_fragEffectColor", BES_F_ADV),
	BES_SLD_EX("Frag effect time", "cg_fragEffectTime", 0.0f, 2000.0f, 50.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_millisecondUnits),
	BES_GRP("Bright weapons"),
	BES_FLG("Bright weapons", "cg_drawBrightWeapons", &f_cg_drawbrightweapons, 0),
	BES_SLD_EX("Opacity", "cg_brightWeaponsOpaque", 0.0f, 1.0f, 0.01f, 0, beui_traits_mathPercentage),
	BES_CMB("Style", "cg_brightWeaponsShader", v_cg_brightweaponsshader, n_cg_brightweaponsshader, 0),
	BES_BIC("Gauntlet color", "brightcolor_weapon_gauntlet", 0),
	BES_BIC("Machinegun color", "brightcolor_weapon_machinegun", 0),
	BES_BIC("Shotgun color", "brightcolor_weapon_shotgun", 0),
	BES_BIC("Grenade launcher color", "brightcolor_weapon_grenadelauncher", 0),
	BES_BIC("Rocket launcher color", "brightcolor_weapon_rocketlauncher", 0),
	BES_BIC("Lightning gun color", "brightcolor_weapon_lightning", 0),
	BES_BIC("Railgun color", "brightcolor_weapon_railgun", 0),
	BES_BIC("Plasma gun color", "brightcolor_weapon_plasmagun", 0),
	BES_BIC("BFG color", "brightcolor_weapon_bfg", 0),
	BES_GRP("Railgun"),
	BES_CMB("Trail style", "cg_altRail", v_cg_altrail, n_cg_altrail, 0),
	BES_CHK("Simple default trail", "cg_oldRail", 0),
	BES_SLD_EX("Trail time", "cg_railTrailTime", 0.0f, 3000.0f, 50.0f, UIK_CVF_INT, beui_traits_millisecondUnits),
	BES_CHK("Thick core", "cg_altRailBeefy", 0),
	BES_FLG("Chamber color", "cg_railCustomChamber", &f_cg_railcustomchamber, BES_F_ADV),
	BES_SLD("Rings radius", "cg_railRingsRadius", 0.0f, 16.0f, 0.1f, BES_F_ADV),
	BES_CMB("Rings rotation", "cg_railRingsRotation", v_cg_railringsrotation, n_cg_railringsrotation, BES_F_ADV),
	BES_SLD("Rings size", "cg_railRingsSize", 0.1f, 8.0f, 0.1f, BES_F_ADV),
	BES_SLD("Rings spacing", "cg_railRingsSpacing", 4.0f, 128.0f, 1.0f, UIK_CVF_INT | BES_F_ADV),
	BES_CHK("Static rings", "cg_railStaticRings", BES_F_ADV),
	BES_GRP("Lightning gun"),
	BES_INV("Lightning beam", "cg_lightningHide", 0),
	BES_CHK("Hit effect", "cg_lightningImpact", 0),
	BES_SLD_EX("Beam follows the crosshair", "cg_trueLightning", 0.0f, 1.0f, 0.05f, 0, beui_traits_mathPercentage),
	BES_SLD("Hit effect full size from", "cg_lightningImpactCap", 0.0f, 768.0f, 16.0f, UIK_CVF_INT | BES_F_ADV),
	BES_FLG("Burn trail", "cg_lightningTrail", &f_cg_lightningtrail, BES_F_ADV),
	BES_SLD_EX("Burn trail time", "cg_lightningTrailTime", 100.0f, 5000.0f, 100.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_millisecondUnits),
	BES_SLD("Burn trail width", "cg_lightningTrailWidth", 0.5f, 16.0f, 0.1f, BES_F_ADV),
	BES_GRP("Plasma & Grenades"),
	BES_CMB("Plasma style", "cg_altPlasma", v_cg_altplasma, n_cg_altplasma, 0),
	BES_CMB("Grenade style", "cg_altGrenades", v_cg_altgrenades, n_cg_altgrenades, 0),
	BES_GRP("Rockets & Smoke"),
	BES_CHK("New rocket", "cg_newRocket", 0),
	BES_INV("Projectile trails", "cg_noProjectileTrail", 0),
	BES_CMB("Smoke look", "cg_smokeNew", v_cg_smokenew, n_cg_smokenew, UIK_CVF_LATCH),
	BES_CHK("Shotgun smoke", "cg_smoke_sg", 0),
	BES_CHK("Bubbles in water", "cg_bubbleTrail", BES_F_ADV),
	BES_SLD("Rocket smoke density", "cg_smokedensity_rl", 0.0f, 200.0f, 5.0f, UIK_CVF_INT | BES_F_ADV),
	BES_SLD("Rocket smoke growth", "cg_smokegrowth_rl", 0.0f, 5.0f, 0.1f, BES_F_ADV),
	BES_SLD("Rocket smoke radius", "cg_smokeradius_rl", 0.0f, 128.0f, 1.0f, UIK_CVF_INT | BES_F_ADV),
	BES_SLD("Grenade smoke density", "cg_smokedensity_gl", 0.0f, 200.0f, 5.0f, UIK_CVF_INT | BES_F_ADV),
	BES_SLD("Grenade smoke growth", "cg_smokegrowth_gl", 0.0f, 5.0f, 0.1f, BES_F_ADV),
	BES_SLD("Grenade smoke radius", "cg_smokeradius_gl", 0.0f, 128.0f, 1.0f, UIK_CVF_INT | BES_F_ADV),
	BES_GRP("Lights"),
	BES_CHK("Muzzle flash", "cg_muzzleFlash", 0),
	BES_CHK("Dynamic lights", "r_dynamiclight", 0),
	BES_CLR("Gauntlet light", "cg_dlightGauntlet", BES_F_ADV),
	BES_CLR("Machinegun light", "cg_dlightMG", BES_F_ADV),
	BES_CLR("Shotgun light", "cg_dlightSG", BES_F_ADV),
	BES_CLR("Grenade launcher light", "cg_dlightGL", BES_F_ADV),
	BES_CLR("Rocket launcher light", "cg_dlightRL", BES_F_ADV),
	BES_CLR("Lightning gun light", "cg_dlightLG", BES_F_ADV),
	BES_CLR("Railgun light", "cg_dlightRG", BES_F_ADV),
	BES_CLR("Plasma gun light", "cg_dlightPG", BES_F_ADV),
	BES_CLR("BFG light", "cg_dlightBFG", BES_F_ADV),
	BES_BIC("Gauntlet flash color", "flashcolor_weapon_gauntlet", BES_F_ADV),
	BES_BIC("Machinegun flash color", "flashcolor_weapon_machinegun", BES_F_ADV),
	BES_BIC("Shotgun flash color", "flashcolor_weapon_shotgun", BES_F_ADV),
	BES_BIC("Grenade launcher flash color", "flashcolor_weapon_grenadelauncher", BES_F_ADV),
	BES_BIC("Rocket launcher flash color", "flashcolor_weapon_rocketlauncher", BES_F_ADV),
	BES_BIC("Lightning gun flash color", "flashcolor_weapon_lightning", BES_F_ADV),
	BES_BIC("Plasma gun flash color", "flashcolor_weapon_plasmagun", BES_F_ADV),
	BES_BIC("BFG flash color", "flashcolor_weapon_bfg", BES_F_ADV),
	BES_GRP("Explosions & Marks"),
	BES_INV("Explosions", "cg_noExplosions", 0),
	BES_CHK("Marks on walls", "cg_marks", 0),
	BES_SLD_EX("Shell casings time", "cg_brassTime", 0.0f, 10000.0f, 250.0f, UIK_CVF_INT, beui_traits_millisecondUnits),
	BES_CHK("Shotgun tracers", "cg_shotGunTracer", 0),
	BES_GRP("Blood"),
	BES_CHK("Blood", "com_blood", 0),
	BES_CHK("Old blood", "cg_oldBlood", 0),
	BES_CMB("Gibs", "cg_gibs", v_cg_gibs, n_cg_gibs, 0),
	BES_CHK("New gibs", "cg_newGibs", 0),
	BES_SLD_EX("Alternative blood", "cg_altBlood", 0.0f, 16.0f, 1.0f, UIK_CVF_INT, beui_traits_zeroIsOff),
	BES_CLR("Alternative blood color", "cg_altBloodColor", 0),
	BES_CHK("Black blood", "cg_blackBlood", 0),
	BES_GRP("Items"),
	BES_CMB("Simple items", "cg_simpleItems", v_cg_simpleitems, n_cg_simpleitems, 0),
	BES_SLD("Simple items size", "cg_simpleItemsRadius", 8.0f, 24.0f, 1.0f, UIK_CVF_INT),
	BES_CMB("Simple items bounce", "cg_simpleItemsBob", v_cg_simpleitemsbob, n_cg_simpleitemsbob, 0),
	BES_FLG("Item animation", "cg_itemFx", &f_cg_itemfx, 0),
	BES_CMB("Bright items", "cg_drawBrightItems", v_cg_drawbrightitems, n_cg_drawbrightitems, 0),
	BES_SLD_EX("Bright items opacity", "cg_brightItemsOpaque", 0.0f, 1.0f, 0.01f, 0, beui_traits_mathPercentage),
	BES_BIC("Bright armor shard", "brightcolor_item_armor_shard", BES_F_ADV),
	BES_BIC("Bright yellow armor", "brightcolor_item_armor_combat", BES_F_ADV),
	BES_BIC("Bright red armor", "brightcolor_item_armor_body", BES_F_ADV),
	BES_BIC("Bright green armor", "brightcolor_item_armor_jacket", BES_F_ADV),
	BES_BIC("Bright health +5", "brightcolor_item_health_small", BES_F_ADV),
	BES_BIC("Bright health +25", "brightcolor_item_health", BES_F_ADV),
	BES_BIC("Bright health +50", "brightcolor_item_health_large", BES_F_ADV),
	BES_BIC("Bright mega health", "brightcolor_item_health_mega", BES_F_ADV),
	BES_BIC("Bright shells", "brightcolor_ammo_shells", BES_F_ADV),
	BES_BIC("Bright bullets", "brightcolor_ammo_bullets", BES_F_ADV),
	BES_BIC("Bright grenades", "brightcolor_ammo_grenades", BES_F_ADV),
	BES_BIC("Bright cells", "brightcolor_ammo_cells", BES_F_ADV),
	BES_BIC("Bright lightning ammo", "brightcolor_ammo_lightning", BES_F_ADV),
	BES_BIC("Bright rockets", "brightcolor_ammo_rockets", BES_F_ADV),
	BES_BIC("Bright slugs", "brightcolor_ammo_slugs", BES_F_ADV),
	BES_BIC("Bright BFG ammo", "brightcolor_ammo_bfg", BES_F_ADV),
	BES_BIC("Bright teleporter", "brightcolor_holdable_teleporter", BES_F_ADV),
	BES_BIC("Bright medkit", "brightcolor_holdable_medkit", BES_F_ADV),
	BES_BIC("Bright quad damage", "brightcolor_item_quad", BES_F_ADV),
	BES_BIC("Bright battle suit", "brightcolor_item_enviro", BES_F_ADV),
	BES_BIC("Bright haste", "brightcolor_item_haste", BES_F_ADV),
	BES_BIC("Bright invisibility", "brightcolor_item_invis", BES_F_ADV),
	BES_BIC("Bright regeneration", "brightcolor_item_regen", BES_F_ADV),
	BES_BIC("Bright flight", "brightcolor_item_flight", BES_F_ADV),
	BES_BIC("Bright red flag", "brightcolor_team_CTF_redflag", BES_F_ADV),
	BES_BIC("Bright blue flag", "brightcolor_team_CTF_blueflag", BES_F_ADV),
	BES_FLG("Ghosts of taken items", "cg_shadowItems", &f_cg_shadowitems, 0),
	BES_GRP("CTF flags"),
	BES_FLG("Classic flags", "cg_oldFlags", &f_cg_oldflags, UIK_CVF_LATCH),
	BES_FLG("Flag markers", "cg_worldFlags", &f_cg_worldflags, 0),
	BES_GRP("Map"),
	BES_FLG("Spawn points", "cg_drawSpawns", &f_cg_drawspawns, 0),
	BES_CHK("Teleporter exits", "cg_drawTPexit", 0),
	BES_CHK("Teleport effect", "cg_teleportEffect", 0),
	BES_SLD_EX("Snow flakes count", "cg_snow", 0.0f, 4.0f, 1.0f, UIK_CVF_INT | UIK_CVF_LATCH, beui_traits_snow),
	BES_GRP("Display"),
	BES_CMB("Resolution", "r_mode", mode_values, mode_names, UIK_CVF_LATCH),
	BES_CHK("Fullscreen", "r_fullscreen", UIK_CVF_LATCH),
	BES_CHK("Vertical sync", "r_swapinterval", 0),
	BES_SLD("Max FPS", "com_maxfps", 30.0f, 1000.0f, 1.0f, UIK_CVF_INT),
	BES_SLD("Brightness", "r_gamma", 0.5f, 2.0f, 0.05f, 0),
	BES_CMB("Color depth", "r_colorbits", bits_values, bits_names, UIK_CVF_LATCH | BES_F_ADV),
	BES_GRP("Quality"),
	BES_CMB("Texture detail", "r_picmip", picmip_values, picmip_names, UIK_CVF_LATCH),
	BES_CMB("Texture filter", "r_textureMode", filter_values, filter_names, 0),
	BES_CMB("Geometric detail", "r_lodBias", lodbias_values, lodbias_names, UIK_CVF_LATCH),
	BES_INV("High quality sky", "r_fastsky", 0),
	BES_ACT("Apply video changes", "vid_restart", BEUI_Act_VidRestart, 0),
	BES_CMB("Texture quality", "r_texturebits", bits_values, bits_names, UIK_CVF_LATCH | BES_F_ADV),
	BES_CMB("Lighting", "r_vertexLight", lighting_values, lighting_names, UIK_CVF_LATCH | BES_F_ADV),
	BES_SLD("Curve distance detail", "r_lodCurveError", 0.0f, 10000.0f, 50.0f, UIK_CVF_INT | UIK_CVF_LATCH | BES_F_ADV),
	BES_SLD("Curve roughness", "r_subdivisions", 1.0f, 80.0f, 1.0f, UIK_CVF_INT | UIK_CVF_LATCH | BES_F_ADV),

	BES_CAT("Sound"),
	BES_GRP("Volume"),
	BES_SLD_EX("Effects volume", "s_volume", 0.0f, 1.0f, 0.05f, 0, beui_traits_mathPercentage),
	BES_SLD_EX("Music volume", "s_musicvolume", 0.0f, 1.0f, 0.05f, 0, beui_traits_mathPercentage),
	BES_CHK("Ambient sounds", "s_ambient", 0),
	BES_CMB("Sound quality", "s_khz", khz_values, khz_names, UIK_CVF_LATCH),
	BES_ACT("Apply sound changes", "snd_restart", BEUI_Act_SndRestart, 0),
	BES_GRP("Hits & Frags"),
	BES_CMB("Hit sounds", "cg_hitSounds", v_cg_hitsounds, n_cg_hitsounds, BES_F_SOUND),
	BES_CMB("Hit sound set", "cg_hitSoundsQC", v_cg_hitsoundsqc, n_cg_hitsoundsqc, UIK_CVF_LATCH | BES_F_SOUND),
	BES_CHK("Stacking", "cg_stackHitSounds", 0),
	BES_CHK("Damage taken sound", "cg_damageSound", 0),
	BES_CMB("Frag sound", "cg_fragSound", v_cg_fragsound, n_cg_fragsound, BES_F_SOUND),
	BES_INV("Lightning gun hit sound", "cg_lightningSilent", 0),
	BES_SLD_EX("Stacking time", "cg_stackHitSoundsTimeout", 0.0f, 3000.0f, 50.0f, UIK_CVF_INT | BES_F_ADV, beui_traits_millisecondUnits),
	BES_CHK("Lightning hit rate fix", "cg_lightningHitsoundRateFix", BES_F_ADV),
	BES_GRP("Announcer"),
	BES_CHK("Subtitles", "cg_announcerText", 0),
	BES_INV("Lead announcements", "cg_noLeadSounds", 0),
	BES_INV("Vote beep", "cg_noVoteBeep", 0),
	BES_CMB("Round countdown", "cg_roundSound", v_cg_roundsound, n_cg_roundsound, 0),
	BES_CMB("Freeze sound", "cg_freezeSoundFix", v_cg_freezesoundfix, n_cg_freezesoundfix, BES_F_ADV),
	BES_GRP("World"),
	BES_CMB("Footsteps", "cg_footsteps", v_cg_footsteps, n_cg_footsteps, UIK_CVF_LATCH),
	BES_CHK("Mute map sounds", "cg_muteWorldSounds", 0),
	BES_INV("No-item sound", "cg_noItemUseSound", 0),
	BES_FLG("Mute powerup countdown", "cg_mutePowerUpCountdown", &f_cg_mutepowerupcountdown, BES_F_ADV),

	BES_CAT("Menu"),
	BES_GRP("Colors"),
	BES_CLR("Theme color", "ui_themeColor", BES_F_LIVE),
	BES_CLR("Theme color 2", "ui_themeColor2", BES_F_LIVE),
	BES_CLR("Text color", "ui_textColor", BES_F_LIVE),
	BES_CLR("Selection color", "ui_selectionColor", BES_F_LIVE),
	BES_CLR("Banner color", "ui_bannerColor", BES_F_LIVE),
	BES_GRP("Look"),
	BES_CHK("New menu", "be_newMenu", UIK_CVF_LATCH),
	BES_FNT("Menu font", "be_newMenuFont", 0),
	BES_FNT("Main menu font", "be_mainMenuFont", 0),
	BES_CMB("Banner", "ui_banner", v_ui_banner, n_ui_banner, 0),
	BES_CMB("Background", "ui_menuBgStyle", v_ui_menubgstyle, n_ui_menubgstyle, 0),
	BES_SLD_EX("Darken background", "ui_menuDarken", 0.0f, 1.0f, 0.05f, 0, beui_traits_mathPercentage),
	BES_SLD("In-game blur", "ui_menuBlur", 0.0f, 64.0f, 1.0f, 0),
	BES_CHK("Favourite servers in main menu", "be_mainMenuFavs", 0),
	BES_CHK("Solo (single player) in main menu", "be_mainMenuSolo", 0),
	BES_CMB("Play opens", "be_browserStartTab", v_be_browserstarttab, n_be_browserstarttab, 0),
	BES_CHK("Server history", "be_browserHistory", 0),
	BES_CHK("Group server copies", "be_browserGroup", 0),
	BES_CHK("Fullscreen frames", "ui_framesFullscreen", BES_F_ADV),
	BES_CHK("Force gamma 1 in menus", "ui_forceGamma", BES_F_ADV),
	BES_CHK("Plain server names", "ui_serverNameThemeColor", UIK_CVF_LATCH | BES_F_ADV),
	BES_CHK("Team menu on join", "ui_autoTeamMenu", 0),
	BES_GRP("Main menu panels"),
	BES_CLR("Status border color", "ui_beStatusBorderColor", BES_F_ADV),
	BES_FNT("Status font", "ui_beStatusFont", BES_F_ADV),
	BES_TXT("Favourite server", "ui_favouriteServer", 64, BES_F_ADV),
	BES_CLR("Favourite server background", "ui_favouriteServerBgColor", BES_F_ADV),
	BES_SLD_EX("Favourite server opacity", "ui_favouriteServerBgOpaque", 0.0f, 1.0f, 0.01f, BES_F_ADV, beui_traits_mathPercentage),
	BES_FNT("Favourite server font", "ui_favouriteServerFont", BES_F_ADV),
	BES_GRP("Loading"),
	BES_CMB("Info detail", "be_infoDetail", v_be_infodetail, n_be_infodetail, BES_F_ADV),
	BES_FNT("Version font", "be_infoVersionFont", BES_F_ADV),
	BES_GRP("Restart"),
	BES_ACT("Restart UI", "vid_restart", BEUI_Act_VidRestart, 0),
	BES_ACT("Classic setup menu", "Open...", BEUI_Act_ClassicSetup, 0),
	BES_GRP("Mods"),
	BES_MODS("Installed mods"),
};

const int beui_numSettings = ARRAY_LEN(beui_settings);
