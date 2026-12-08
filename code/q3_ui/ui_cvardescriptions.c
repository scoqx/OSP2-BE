#include "ui_local.h"

typedef struct
{
	const char* cvarName;
	const char* description;
} uiCvarDescriptionTable_t;

static uiCvarDescriptionTable_t uiCvarDescriptionTable[] =
{
	{ "ui_menuBgStyle", "Menu background.\n  ^20^7 - main menu picture only in the main menu, other menus without it\n  ^21^7 - main menu picture in all menus" },
	{ "ui_menuDarken", "Darken menu background overlay. ^20^7 - none, up to ^21^7 - fully dark" },
	{ "ui_menuBlur", "Blur game background behind in-game menu. ^20^7 - off, ^21^7..^264^7 - blur radius in pixels (needs Quake3e with blur support and \\r_fbo 1)" },
	{ "ui_forceGamma", "Force ^3r_gamma^7 to ^21^7 while in menus. Set ^20^7 to disable." },
	{ "ui_themeColor", "Main menu color: menu items, titles, category headers and setting values.\n \"^2color^7\" - color name, digit or hex" },
	{ "ui_themeColor2", "Secondary menu color: checkboxes, sliders, buttons, frames and the main menu background.\n \"^2color^7\" - color name, digit or hex" },
	{ "ui_selectionColor", "Menu selection color: hovered, pressed and selected items, the current tab.\n \"^2color^7\" - color name, digit or hex" },
	{ "ui_textColor", "Text color of setting names, tabs and lists in the BE new menu.\n \"^2color^7\" - color name, digit or hex" },
	{ "ui_serverNameThemeColor", "Server browser hostname colors.\n  ^20^7 - keep color codes from hostname\n  ^21^7 - strip color codes (use theme color)" },
	{ "ui_shudListFont", "Font for the SuperHUD config file list in the in-game menu. Font index; use ^3/fonts^7 to list available fonts." },
	{ "be_mainMenuFont", "Font of the main menu items in the BE new menu. Font index; use ^3/fonts^7 to list available fonts." },
	{ "be_mainMenuFavs", "Show the first 3 favourite servers as cards in the BE new main menu. ^20^7 / ^21^7" },
	{ "be_mainMenuSolo", "Show the SOLO item (single player against bots) in the BE new main menu. ^20^7 / ^21^7" },
	{ "ui_framesFullscreen", "Menu frame layout.\n  ^20^7 - classic framed layout\n  ^21^7 - fullscreen frames" },
	{ "ui_banner", "Main menu banner.\n  ^20^7 - disabled\n  ^21^7 - default\n  ^22^7 - alternative (supports ^3ui_bannerColor^7)" },
	{ "ui_bannerColor", "Alternative banner color.\n \"^2color^7\" - color name, digit or hex" },
	{ "ui_pallete_type", "Color picker palette mode index. Set from the in-menu color picker." },
	{ "ui_beStatusFont", "Font for the main menu BE status bar and changelog panel. Font index; use ^3/fonts^7 to list available fonts." },
	{ "ui_beStatusBorderColor", "Border color for the main menu BE status bar and changelog panel. Clear cvar to hide borders.\n \"^2color^7\" - color name, digit or hex" },
	{ "ui_favouriteServerFont", "Font for the main menu favourite server panel. Font index; use ^3/fonts^7 to list available fonts." },
	{ "ui_favouriteServerBgColor", "Background color for the main menu favourite server panel. Clear cvar to disable background.\n \"^2color^7\" - color name, digit or hex" },
	{ "ui_favouriteServerBgOpaque", "Background opacity for the main menu favourite server panel. Requires ^3ui_favouriteServerBgColor^7.\n  ^20.0^7 - ^21.0^7" },
	{ "ui_demoCard", "New menu, DEMOS: card of the selected demo (levelshot, mode, duration, players and scores).\n  ^20^7 - off\n  ^21^7 - on" },
	{ "ui_demoScan", "New menu, DEMOS: read the selected demo in the background to fill its card.\n  ^20^7 - off: only the file name and size\n  ^21^7 - on" },
	{ "ui_demoSort", "DEMOS: sort of the demo list. By date the demos are split by day; the date is taken from the demo name as XQ3E writes it.\n  ^20^7 - unsorted\n  ^21^7 - name A-Z\n  ^22^7 - name Z-A\n  ^23^7 - newest first\n  ^24^7 - oldest first" },
	{ "ui_demoDateFilter", "New menu, DEMOS: show only the demos of a period, by the date in the demo name.\n  ^20^7 - all demos\n  ^21^7 - today\n  ^22^7 - yesterday\n  ^23^7 - last 7 days\n  ^24^7 - last 30 days" },
	{ "ui_demoSource", "New menu, DEMOS: hide demos by the server in the demo name, bit mask.\n  ^20^7 - all shown\n  ^21^7 - hide internet demos (without localhost)\n  ^22^7 - hide localhost demos (the local game)" },
	{ "be_newMenu", "Menu system. Applies after ^3vid_restart^7.\n  ^20^7 - classic menu\n  ^21^7 - BE new menu (preview)" },
	{ "be_newMenuFont", "Font of the BE new menu. Font index; use ^3/fonts^7 to list available fonts." },
	{ "be_menuOverrides", "New menu: keep settings changed in the menu over ^3autoexec.cfg^7. Changed settings are saved to ^3beconfigs/menu.cfg^7 and executed on every menu start.\n  ^20^7 - off\n  ^21^7 - on" },
	{ "be_browserSource", "New menu server browser list.\n  ^20^7 - Internet\n  ^21^7 - LAN\n  ^22^7 - Favourites" },
	{ "be_browserGametypes", "New menu server browser gametype filter, bit mask of gametypes. ^20^7 - all" },
	{ "be_browserEmpty", "New menu server browser: show empty servers. ^20^7 / ^21^7" },
	{ "be_browserGroup", "New menu server browser: copies of one server (same name, mode and map) are one row; the arrow next to the name shows the pings of the copies to choose from. ^20^7 / ^21^7" },
	{ "be_browserMods", "New menu server browser mod filter, bit mask: ^21^7 baseq3, ^22^7 osp, ^24^7 cpma, ^28^7 other. ^20^7 - all" },
	{ "be_browserFull", "New menu server browser: show full servers. ^20^7 / ^21^7" },
	{ "be_browserSort", "New menu server browser sort column (Internet / LAN).\n  ^20^7 favourites first, ^21^7 name, ^22^7 map, ^23^7 mode, ^24^7 players, ^25^7 ping, ^26^7 mod" },
	{ "be_browserFavSort", "New menu server browser sort column in Favourites.\n  ^20^7 order (server1, server2, ... - drag rows by the grip to change it), ^21^7 name, ^22^7 map, ^23^7 mode, ^24^7 players, ^25^7 ping, ^26^7 mod" },
	{ "be_browserFavSortDesc", "New menu server browser: sort descending in Favourites. ^20^7 / ^21^7" },
	{ "be_browserHistory", "New menu server browser: remember the servers you connect to (the last 32, in ^3beconfigs/history.txt^7) and show them in the History tab. Turning it off keeps the file. ^20^7 / ^21^7" },
	{ "be_browserHistSort", "New menu server browser sort column in History.\n  ^20^7 order (oldest first), ^21^7 name, ^22^7 map, ^23^7 mode, ^24^7 players, ^25^7 ping, ^26^7 mod" },
	{ "be_browserHistSortDesc", "New menu server browser: sort descending in History (with order: the newest first). ^20^7 / ^21^7" },
	{ "be_browserSortDesc", "New menu server browser: sort descending. ^20^7 / ^21^7" },
	{ "ui_xhairPreviewBg", "Background of the crosshair preview in the new menu. ^20^7 - plain, ^21^7.. - gfx/be_ui/crosshair_bg#" },
	{ "ui_layoutHidden", "HUD windows hidden in the new menu layout editor, bit mask: ^21^7 BE Stats, ^22^7 chat window. ^20^7 - all shown" },
	{ "be_menuRemember", "New menu: remember the place in ^3Settings^7 and ^3Player^7 (scroll, tab, opened categories) and the ^3All maps^7 chip of the local game after the game is restarted. The settings of the local game are always kept.\n  ^20^7 - only until the game is closed\n  ^21^7 - also after a restart" },
	{ "be_settingsAdvanced", "Settings of the BE new menu.\n  ^20^7 - basic settings\n  ^21^7 - all settings" },
	{ "be_browserMaxPing", "New menu server browser: hide servers with a higher ping. ^250^7 - ^2999^7" },
	{ "be_browserStartTab", "New menu: list opened by PLAY.\n  ^20^7 - the last one used\n  ^21^7 - Internet\n  ^22^7 - LAN\n  ^23^7 - Favourites\n  ^24^7 - History" },
	{ "ui_autoTeamMenu", "Open the team selection menu once when you join a server and stay a spectator (team modes only).\n  ^20^7 - off\n  ^21^7 - on" },
};

static const int uiCvarDescriptionTableSize = sizeof(uiCvarDescriptionTable) / sizeof(uiCvarDescriptionTable[0]);

void UI_RegisterCvarDescriptions(void)
{
	int i;

	for (i = 0; i < uiCvarDescriptionTableSize; i++)
	{
		if (uiCvarDescriptionTable[i].description && uiCvarDescriptionTable[i].description[0])
		{
			UI_SetCvarDescription(uiCvarDescriptionTable[i].cvarName, uiCvarDescriptionTable[i].description);
		}
	}
}
