#ifdef EXTERN_UI_CVAR
#define UI_CVAR( vmCvar, cvarName, defaultString, cvarFlags ) extern vmCvar_t vmCvar;
#endif

#ifdef DECLARE_UI_CVAR
#define UI_CVAR( vmCvar, cvarName, defaultString, cvarFlags ) vmCvar_t vmCvar;
#endif

#ifdef UI_CVAR_LIST
#define UI_CVAR( vmCvar, cvarName, defaultString, cvarFlags ) { & vmCvar, cvarName, defaultString, cvarFlags },
#endif

UI_CVAR(ui_ffa_fraglimit, "ui_ffa_fraglimit", "20", CVAR_ARCHIVE)
UI_CVAR(ui_ffa_timelimit, "ui_ffa_timelimit", "0", CVAR_ARCHIVE)

UI_CVAR(ui_tourney_fraglimit, "ui_tourney_fraglimit", "0", CVAR_ARCHIVE)
UI_CVAR(ui_tourney_timelimit, "ui_tourney_timelimit", "15", CVAR_ARCHIVE)

UI_CVAR(ui_team_fraglimit, "ui_team_fraglimit", "0", CVAR_ARCHIVE)
UI_CVAR(ui_team_timelimit, "ui_team_timelimit", "20", CVAR_ARCHIVE)
UI_CVAR(ui_team_friendly, "ui_team_friendly",  "1", CVAR_ARCHIVE)

UI_CVAR(ui_ctf_capturelimit, "ui_ctf_capturelimit", "8", CVAR_ARCHIVE)
UI_CVAR(ui_ctf_timelimit, "ui_ctf_timelimit", "30", CVAR_ARCHIVE)
UI_CVAR(ui_ctf_friendly, "ui_ctf_friendly",  "0", CVAR_ARCHIVE)

/* OSP Clan Arena and Freeze Tag, defaults from the OSP 1.03a mode table */
UI_CVAR(ui_ca_roundlimit, "ui_ca_roundlimit", "7", CVAR_ARCHIVE)
UI_CVAR(ui_ca_timelimit, "ui_ca_timelimit", "0", CVAR_ARCHIVE)
UI_CVAR(ui_ca_friendly, "ui_ca_friendly",  "0", CVAR_ARCHIVE)

UI_CVAR(ui_ft_fraglimit, "ui_ft_fraglimit", "0", CVAR_ARCHIVE)
UI_CVAR(ui_ft_timelimit, "ui_ft_timelimit", "20", CVAR_ARCHIVE)
UI_CVAR(ui_ft_friendly, "ui_ft_friendly",  "1", CVAR_ARCHIVE)

UI_CVAR(ui_arenasFile, "g_arenasFile", "", CVAR_INIT | CVAR_ROM)
UI_CVAR(ui_botsFile, "g_botsFile", "", CVAR_ARCHIVE | CVAR_LATCH)
UI_CVAR(ui_spScores1, "g_spScores1", "", CVAR_ARCHIVE)
UI_CVAR(ui_spScores2, "g_spScores2", "", CVAR_ARCHIVE)
UI_CVAR(ui_spScores3, "g_spScores3", "", CVAR_ARCHIVE)
UI_CVAR(ui_spScores4, "g_spScores4", "", CVAR_ARCHIVE)
UI_CVAR(ui_spScores5, "g_spScores5", "", CVAR_ARCHIVE)
UI_CVAR(ui_spAwards, "g_spAwards", "", CVAR_ARCHIVE)
UI_CVAR(ui_spVideos, "g_spVideos", "", CVAR_ARCHIVE)
UI_CVAR(ui_spSkill, "g_spSkill", "2", CVAR_ARCHIVE | CVAR_LATCH)

UI_CVAR(ui_spSelection, "ui_spSelection", "", CVAR_ROM)

UI_CVAR(ui_browserMaster, "ui_browserMaster", "0", CVAR_ARCHIVE)
UI_CVAR(ui_browserGameType, "ui_browserGameType", "0", CVAR_ARCHIVE)
UI_CVAR(ui_browserSortKey, "ui_browserSortKey", "4", CVAR_ARCHIVE)
UI_CVAR(ui_browserShowFull, "ui_browserShowFull", "1", CVAR_ARCHIVE)
UI_CVAR(ui_browserShowEmpty, "ui_browserShowEmpty", "1", CVAR_ARCHIVE)

UI_CVAR(ui_brassTime, "cg_brassTime", "2500", CVAR_ARCHIVE)
UI_CVAR(ui_drawCrosshair, "cg_drawCrosshair", "4", CVAR_ARCHIVE)
UI_CVAR(ui_drawCrosshairNames, "cg_drawCrosshairNames", "1", CVAR_ARCHIVE)
UI_CVAR(ui_marks, "cg_marks", "1", CVAR_ARCHIVE)

UI_CVAR(ui_pallete_type, "ui_pallete_type", "0", CVAR_ARCHIVE)

UI_CVAR(ui_server1, "server1", "", CVAR_ARCHIVE)
UI_CVAR(ui_server2, "server2", "", CVAR_ARCHIVE)
UI_CVAR(ui_server3, "server3", "", CVAR_ARCHIVE)
UI_CVAR(ui_server4, "server4", "", CVAR_ARCHIVE)
UI_CVAR(ui_server5, "server5", "", CVAR_ARCHIVE)
UI_CVAR(ui_server6, "server6", "", CVAR_ARCHIVE)
UI_CVAR(ui_server7, "server7", "", CVAR_ARCHIVE)
UI_CVAR(ui_server8, "server8", "", CVAR_ARCHIVE)
UI_CVAR(ui_server9, "server9", "", CVAR_ARCHIVE)
UI_CVAR(ui_server10, "server10", "", CVAR_ARCHIVE)
UI_CVAR(ui_server11, "server11", "", CVAR_ARCHIVE)
UI_CVAR(ui_server12, "server12", "", CVAR_ARCHIVE)
UI_CVAR(ui_server13, "server13", "", CVAR_ARCHIVE)
UI_CVAR(ui_server14, "server14", "", CVAR_ARCHIVE)
UI_CVAR(ui_server15, "server15", "", CVAR_ARCHIVE)
UI_CVAR(ui_server16, "server16", "", CVAR_ARCHIVE)
UI_CVAR(ui_server17, "server17", "", CVAR_ARCHIVE)
UI_CVAR(ui_server18, "server18", "", CVAR_ARCHIVE)
UI_CVAR(ui_server19, "server19", "", CVAR_ARCHIVE)
UI_CVAR(ui_server20, "server20", "", CVAR_ARCHIVE)
UI_CVAR(ui_server21, "server21", "", CVAR_ARCHIVE)
UI_CVAR(ui_server22, "server22", "", CVAR_ARCHIVE)
UI_CVAR(ui_server23, "server23", "", CVAR_ARCHIVE)
UI_CVAR(ui_server24, "server24", "", CVAR_ARCHIVE)
UI_CVAR(ui_server25, "server25", "", CVAR_ARCHIVE)
UI_CVAR(ui_server26, "server26", "", CVAR_ARCHIVE)
UI_CVAR(ui_server27, "server27", "", CVAR_ARCHIVE)
UI_CVAR(ui_server28, "server28", "", CVAR_ARCHIVE)
UI_CVAR(ui_server29, "server29", "", CVAR_ARCHIVE)
UI_CVAR(ui_server30, "server30", "", CVAR_ARCHIVE)
UI_CVAR(ui_server31, "server31", "", CVAR_ARCHIVE)
UI_CVAR(ui_server32, "server32", "", CVAR_ARCHIVE)

UI_CVAR(ui_cdkeychecked, "ui_cdkeychecked", "1", CVAR_ROM)

UI_CVAR(ui_lastDemo, "ui_lastDemo", "", CVAR_ARCHIVE | CVAR_NOTABCOMPLETE)
UI_CVAR(ui_demoCard, "ui_demoCard", "1", CVAR_ARCHIVE)
UI_CVAR(ui_demoScan, "ui_demoScan", "1", CVAR_ARCHIVE)
UI_CVAR(ui_demoSort, "ui_demoSort", "3", CVAR_ARCHIVE)
UI_CVAR(ui_demoDateFilter, "ui_demoDateFilter", "0", CVAR_ARCHIVE)
UI_CVAR(ui_demoSource, "ui_demoSource", "0", CVAR_ARCHIVE)
UI_CVAR(ui_beDemo, "ui_beDemo", "", CVAR_TEMP | CVAR_NOTABCOMPLETE)


UI_CVAR(cl_reconnectArgs, "cl_reconnectArgs", "", CVAR_ARCHIVE_ND | CVAR_NOTABCOMPLETE | CVAR_NORESTART)
// UC - UI -> CGAME
UI_CVAR(uc_sensitivity, "uc_sensitivity", "5.0", CVAR_ARCHIVE | CVAR_NOTABCOMPLETE)
UI_CVAR(uc_shudBindsList, "uc_shudBindsList", "", CVAR_ARCHIVE | CVAR_NOTABCOMPLETE)

UI_CVAR(ui_beStatusFont, "ui_beStatusFont", "19", CVAR_ARCHIVE)
UI_CVAR(ui_beStatusBorderColor, "ui_beStatusBorderColor", "White", CVAR_ARCHIVE)
UI_CVAR(ui_beStatusChecked, "ui_beStatusChecked", "0", CVAR_TEMP | CVAR_NOTABCOMPLETE | CVAR_NORESTART)

UI_CVAR(ui_favouriteServer, "ui_favouriteServer", "", CVAR_ARCHIVE)
UI_CVAR(ui_favouriteServerFont, "ui_favouriteServerFont", "19", CVAR_ARCHIVE)
UI_CVAR(ui_favouriteServerBgColor, "ui_favouriteServerBgColor", "0", CVAR_ARCHIVE)
UI_CVAR(ui_favouriteServerBgOpaque, "ui_favouriteServerBgOpaque", "0.25", CVAR_ARCHIVE)

UI_CVAR(ui_menuBgStyle, "ui_menuBgStyle", "1", CVAR_ARCHIVE)
UI_CVAR(ui_menuDarken, "ui_menuDarken", "0", CVAR_ARCHIVE)
UI_CVAR(ui_menuBlur, "ui_menuBlur", "8", CVAR_ARCHIVE)
UI_CVAR(ui_forceGamma, "ui_forceGamma", "0", CVAR_ARCHIVE)
UI_CVAR(uc_gamma, "uc_gamma", "1", CVAR_ARCHIVE | CVAR_NOTABCOMPLETE)
UI_CVAR(ui_themeColor, "ui_themeColor", "F0F2F5", CVAR_ARCHIVE)
UI_CVAR(ui_themeColor2, "ui_themeColor2", "717984", CVAR_ARCHIVE)
UI_CVAR(ui_selectionColor, "ui_selectionColor", "7A7A7A", CVAR_ARCHIVE)
UI_CVAR(ui_textColor, "ui_textColor", "EFF4FA", CVAR_ARCHIVE)
UI_CVAR(ui_serverNameThemeColor, "ui_serverNameThemeColor", "0", CVAR_ARCHIVE | CVAR_LATCH)
UI_CVAR(ui_shudListFont, "ui_shudListFont", "19", CVAR_ARCHIVE)
UI_CVAR(ui_framesFullscreen, "ui_framesFullscreen", "0", CVAR_ARCHIVE)
UI_CVAR(ui_banner, "ui_banner", "2", CVAR_ARCHIVE)
UI_CVAR(ui_bannerColor, "ui_bannerColor", "7", CVAR_ARCHIVE)
UI_CVAR(be_infoVersionFont, "be_infoVersionFont", "19", CVAR_ARCHIVE)
UI_CVAR(be_infoDetail, "be_infoDetail", "1", CVAR_ARCHIVE)

UI_CVAR(be_fontShadowOffset, "be_fontShadowOffset", "0.1 0.1", CVAR_ARCHIVE)
UI_CVAR(be_ttfShadowOffset, "be_ttfShadowOffset", "0.1 0.1", CVAR_ARCHIVE)
UI_CVAR(be_ttfScale, "be_ttfScale", "1", CVAR_ARCHIVE)
UI_CVAR(be_ttfFontOffset, "be_ttfFontOffset", "0", CVAR_ARCHIVE)
UI_CVAR(be_newMenu, "be_newMenu", "1", CVAR_ARCHIVE | CVAR_LATCH)
UI_CVAR(be_newMenuFont, "be_newMenuFont", "55", CVAR_ARCHIVE)
UI_CVAR(be_menuOverrides, "be_menuOverrides", "0", CVAR_ARCHIVE)
UI_CVAR(be_menuRemember, "be_menuRemember", "1", CVAR_ARCHIVE)
UI_CVAR(be_mainMenuFont, "be_mainMenuFont", "55", CVAR_ARCHIVE)
UI_CVAR(be_mainMenuFavs, "be_mainMenuFavs", "1", CVAR_ARCHIVE)
UI_CVAR(be_mainMenuSolo, "be_mainMenuSolo", "1", CVAR_ARCHIVE)
UI_CVAR(be_browserSource, "be_browserSource", "0", CVAR_ARCHIVE)
UI_CVAR(be_browserGametypes, "be_browserGametypes", "0", CVAR_ARCHIVE)
UI_CVAR(be_browserEmpty, "be_browserEmpty", "1", CVAR_ARCHIVE)
UI_CVAR(be_browserFull, "be_browserFull", "1", CVAR_ARCHIVE)
UI_CVAR(be_browserMods, "be_browserMods", "0", CVAR_ARCHIVE)
UI_CVAR(be_browserGroup, "be_browserGroup", "1", CVAR_ARCHIVE)
UI_CVAR(be_browserSort, "be_browserSort", "5", CVAR_ARCHIVE)
UI_CVAR(be_browserSortDesc, "be_browserSortDesc", "0", CVAR_ARCHIVE)
UI_CVAR(be_browserFavSort, "be_browserFavSort", "0", CVAR_ARCHIVE)
UI_CVAR(be_browserFavSortDesc, "be_browserFavSortDesc", "0", CVAR_ARCHIVE)
UI_CVAR(be_browserHistory, "be_browserHistory", "1", CVAR_ARCHIVE)
UI_CVAR(be_browserHistSort, "be_browserHistSort", "0", CVAR_ARCHIVE)
UI_CVAR(be_browserHistSortDesc, "be_browserHistSortDesc", "1", CVAR_ARCHIVE)
UI_CVAR(ui_xhairPreviewBg, "ui_xhairPreviewBg", "1", CVAR_ARCHIVE)
UI_CVAR(ui_layoutHidden, "ui_layoutHidden", "0", CVAR_ARCHIVE)
UI_CVAR(be_settingsAdvanced, "be_settingsAdvanced", "0", CVAR_ARCHIVE)
UI_CVAR(be_browserMaxPing, "be_browserMaxPing", "800", CVAR_ARCHIVE)
UI_CVAR(be_browserStartTab, "be_browserStartTab", "0", CVAR_ARCHIVE)

UI_CVAR(ui_mappage_pagenum, "ui_mappage_pagenum", "0", CVAR_ROM)
UI_CVAR(ui_mappage_nmaps, "ui_mappage_nmaps", "10", CVAR_ROM)
UI_CVAR(ui_mappage_page0, "ui_mappage_page0", "", CVAR_ROM)
UI_CVAR(ui_mappage_page1, "ui_mappage_page1", "", CVAR_ROM)
UI_CVAR(ui_mappage_page2, "ui_mappage_page2", "", CVAR_ROM)
UI_CVAR(ui_mappage_page3, "ui_mappage_page3", "", CVAR_ROM)
UI_CVAR(ui_mappage_page4, "ui_mappage_page4", "", CVAR_ROM)
UI_CVAR(ui_mappage_page5, "ui_mappage_page5", "", CVAR_ROM)
UI_CVAR(ui_autoTeamMenu, "ui_autoTeamMenu", "1", CVAR_ARCHIVE)
UI_CVAR(ui_teamMenuDone, "ui_teamMenuDone", "0", CVAR_TEMP)

#undef UI_CVAR
