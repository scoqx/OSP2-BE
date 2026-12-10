# -*- coding: utf-8 -*-
"""Hand-checked placement of cvars (name lowercased -> (category, subcategory)).
Applied after the hidden filter, before the name rules in classify_cvars.py."""

GAMEPLAY = "Игра"
PLAYERS = "Players"
XHAIR = "Прицел"
HUD = "HUD"
CHAT = "HUD"
SOUND = "Звук"
WEAP = "Оружие и эффекты"
ITEMS = "Оружие и эффекты"
CAM = "Камера и управление"
NET = GAMEPLAY
SCORE = "HUD"
MARKERS = "Players"
SPEC = CAM
AUTO = GAMEPLAY
UI = "Интерфейс и меню"

P_ALL = "Все игроки"
P_ME = "Свои (вы)"
P_TEAM = "Союзники (team)"
P_ENEMY = "Противники (enemy)"


def _put(table, cat, sub, names):
    for n in names.split():
        table[n.lower()] = (cat, sub)


OVERRIDES = {}

# ---- Геймплей ----
_put(OVERRIDES, GAMEPLAY, "Общее", "be_enabled")
_put(OVERRIDES, GAMEPLAY, "Общее", "cg_respawnWeapon cg_autoswitch cg_ammoCheck")
_put(OVERRIDES, GAMEPLAY, "Общее", "handicap cg_autoHop cg_noTaunt")

# ---- Players ----
_put(OVERRIDES, PLAYERS, P_ALL, """
    cg_drawOutline cg_shadows cg_altShadow cg_altShadowColor cg_forceModel cg_swapSkins
    cg_spectOrigModel cg_showPlayerLean cg_enableBreath cg_playerXray
    cg_killerGhost cg_freezeShader
    cg_quadDamageColor cg_battleSuitColor cg_redTeamColor cg_blueTeamColor""")
_put(OVERRIDES, PLAYERS, P_ALL, "cg_deadBodyBlack cg_deadBodyFilter cg_deadBodyInvisible")
_put(OVERRIDES, PLAYERS, P_ALL, "cg_giveName cg_playersID cg_playersXID")
_put(OVERRIDES, PLAYERS, P_ME, """
    cg_playerModelColors cg_playerFrozenColor cg_myTeam cg_mySound cg_myFootsteps cg_muteMyJump""")
_put(OVERRIDES, PLAYERS, P_TEAM, """
    cg_teamModel cg_teamModelFilter cg_teamModelColors cg_teamColors cg_teamOutlineColor cg_teamOutlineSize
    cg_teamFrozenColor cg_teamSound cg_teamFootsteps cg_markTeam cg_markTeamColor""")
_put(OVERRIDES, PLAYERS, P_ENEMY, """
    cg_enemyModel cg_enemyModelColors cg_enemyModelColorsUnique cg_enemyColors cg_uniqueColorTable
    cg_enemyOutlineColor cg_enemyOutlineColorUnique cg_enemyOutlineSize cg_enemyFrozenColor
    cg_enemyAltShadowColor cg_enemySound cg_enemyFootsteps cg_enemyQuadDamageColor cg_enemyBattleSuitColor
    cg_drawHitBox""")

# ---- Прицел ----
_put(OVERRIDES, XHAIR, "Прицел", """
    cg_drawCrosshair cg_crosshairSize ch_crosshairColor ch_crosshairOpaque ch_crosshair45
    ch_crosshairAutoScale cg_crosshairHealth cg_crosshairPulse""")
_put(OVERRIDES, XHAIR, "Реакция на попадание", """
    ch_crosshairAction ch_crosshairActionScale ch_crosshairActionTime ch_crosshairActionColor
    ch_crosshairActionColorLow ch_crosshairActionColorMid ch_crosshairActionColorHigh""")
_put(OVERRIDES, XHAIR, "Декор", """
    ch_crosshairDecor ch_crosshairDecorSize ch_crosshairDecorColor ch_crosshairDecorOpaque ch_crosshairDecor45""")
_put(OVERRIDES, XHAIR, "Реакция декора на попадание", """
    ch_crosshairDecorAction ch_crosshairDecorActionScale ch_crosshairDecorActionTime ch_crosshairDecorActionColor
    ch_crosshairDecorActionColorLow ch_crosshairDecorActionColorMid ch_crosshairDecorActionColorHigh""")
_put(OVERRIDES, XHAIR, "По оружию", """
    cg_drawCrosshairGauntlet cg_drawCrosshairMachinegun cg_drawCrosshairShotgun cg_drawCrosshairGrenadeLauncher
    cg_drawCrosshairRocketLauncher cg_drawCrosshairLightning cg_drawCrosshairRailgun cg_drawCrosshairPlasmagun
    cg_drawCrosshairBFG cg_lightningHideCrosshair""")
# shared by the crosshair and the decoration: last in the category
_put(OVERRIDES, XHAIR, "Позиция", "cg_crosshairX cg_crosshairY cg_crosshairAspectRatioFix")

# ---- HUD: everything drawn in 2D over the game ----
_put(OVERRIDES, HUD, "SuperHUD", "cg_shud cg_shud_currentWeapons cg_shudChatEnable cg_shudStyle ch_file ui_shudListFont")
_put(OVERRIDES, HUD, "Элементы экрана", """
    cg_draw2D cg_drawStatus cg_drawFPS cg_drawPing cg_lagometer cg_drawAttacker
    cg_drawAmmoWarning cg_drawIcons cg_draw3dIcons cg_drawRealHeads cg_drawUniqueColors cg_drawTimer cg_countdownTimer
    ch_drawSpeed cg_visualSounds""")
_put(OVERRIDES, HUD, "CGaz", """
    cg_cgaz cg_cgazY cg_cgazHeight cg_cgazMinSpeed cg_cgazAlpha
    cg_cgazColorNoAccel cg_cgazColorPartialAccel cg_cgazColorFullAccel cg_cgazColorTurnZone""")
_put(OVERRIDES, HUD, "Здоровье и броня", """
    cg_healthBarStyle cg_healthColor cg_healthColorLevels cg_healthLow cg_healthLowColor cg_healthMid cg_healthMidColor""")
_put(OVERRIDES, HUD, "Элементы экрана", "cg_drawRewards cg_oldMedals")
_put(OVERRIDES, HUD, "Сообщения", """
    cg_drawCenterMessages cg_centerMessagesFont ch_Obituaries cg_conObituaries ch_fragMessage
    cg_printui cg_printui_template cg_printui_template2""")
_put(OVERRIDES, HUD, "Team overlay", "cg_drawTeamOverlay cg_teamHealthBar cg_MaxlocationWidth")
_put(OVERRIDES, HUD, "Статистика", """
    cg_bestats_autoaction cg_bestats_style cg_bestats_font cg_bestats_textSize cg_bestats_bgColor cg_bestats_bgOpaque
    cg_bestats_pos cg_bestats_spacingAdjust cg_bestats_widthCutoff""")
_put(OVERRIDES, HUD, "Статистика", """
    cg_roundStats_autoaction cg_roundStats_font cg_roundStats_textSize cg_roundStats_bgColor cg_roundStats_bgOpaque
    cg_roundStats_borderColor cg_roundStats_pos cg_roundStats_spacingAdjust cg_roundStats_widthCutoff""")
_put(OVERRIDES, HUD, "Урон и цифры", """
    cg_damagePlums cg_damagePlumsColor cg_damagePlumSize cg_damagePlumsTimeout cg_damagePlumsWeapons cg_scorePlums
    cg_damageDraw cg_damageDrawFrame cg_damageFrameOpaque cg_damageFrameSize
    cg_damageIndicatorOpaque cg_damageIndicatorScale""")
# fonts of the whole game: HUD and menu
_put(OVERRIDES, HUD, "Шрифты и текст", """
    cg_numbersSet cg_nomip cg_disableTextEffects be_fontShadowOffset be_ttfShadowOffset be_ttfFontOffset be_ttfScale""")
_put(OVERRIDES, HUD, "Элементы экрана", "cg_enableOSPHUD ch_3waveFont")

# ---- Чат и сообщения: chat logic only (look of the chat window is in HUD) ----
_put(OVERRIDES, CHAT, "Чат", """
    cg_chatEnable cg_chatColor cg_teamChatColor cg_teamChatHeight cg_teamChatTime
    ch_InverseTeamChat ch_TeamchatOnly cg_noChatBeep cg_noTeamChatBeep cg_ignoreServerMessages""")
_put(OVERRIDES, CHAT, "Чат", "cg_customLoc ch_ColorLocations ch_FilterLocationsTeamchat")

# ---- Звук ----
_put(OVERRIDES, SOUND, "Громкость", "s_volume s_ambient")
_put(OVERRIDES, SOUND, "Попадания и фраги", """
    cg_hitSounds cg_hitSoundsQC cg_stackHitSounds cg_stackHitSoundsTimeout cg_damageSound cg_fragSound
    cg_lightningHitsoundRateFix cg_lightningSilent""")
_put(OVERRIDES, SOUND, "Диктор и голос", "cg_announcerText cg_noLeadSounds cg_noVoteBeep cg_roundSound cg_freezeSoundFix")
_put(OVERRIDES, SOUND, "Мир и шаги", "cg_footsteps cg_muteWorldSounds cg_noItemUseSound cg_mutePowerUpCountdown")

# ---- Оружие и эффекты ----
_put(OVERRIDES, WEAP, "Оружие от первого лица", """
    cg_drawGun cg_drawGunForceAspect cg_gunColor cg_gunOpaque cg_gunPos cg_gunX cg_gunY cg_gunZ
    cg_fragEffect cg_fragEffectColor cg_fragEffectTime""")
_put(OVERRIDES, WEAP, "Оружие от первого лица", "cg_drawBrightWeapons cg_brightWeaponsOpaque cg_brightWeaponsShader")
_put(OVERRIDES, WEAP, "Railgun", """
    cg_altRail cg_altRailBeefy cg_oldRail cg_railTrailTime cg_railCustomChamber cg_railRingsRadius
    cg_railRingsRotation cg_railRingsSize cg_railRingsSpacing cg_railStaticRings
    cg_teamRails cg_playerRailColors cg_teamRailColors cg_enemyRailColors""")
_put(OVERRIDES, WEAP, "Lightning gun", """
    cg_altLightning cg_teamAltLightning cg_enemyAltLightning cg_altLightningColor cg_teamLightningColor
    cg_enemyLightningColor cg_lightningHide cg_lightningImpact cg_lightningImpactCap cg_trueLightning
    cg_lightningTrail cg_lightningTrailTime cg_lightningTrailWidth""")
_put(OVERRIDES, WEAP, "Plasma и гранаты", """
    cg_altPlasma cg_plasmaColor cg_enemyPlasmaColor cg_altGrenades cg_altGrenadesColor cg_enemyGrenadesColor""")
_put(OVERRIDES, WEAP, "Ракеты и дым", """
    cg_newRocket cg_noProjectileTrail cg_bubbleTrail cg_smokeNew cg_smoke_sg cg_smokedensity_gl cg_smokedensity_rl
    cg_smokegrowth_gl cg_smokegrowth_rl cg_smokeradius_gl cg_smokeradius_rl""")
_put(OVERRIDES, WEAP, "Свет и вспышки", """
    cg_muzzleFlash cg_dlightBFG cg_dlightGauntlet cg_dlightGL cg_dlightLG cg_dlightMG cg_dlightPG
    cg_dlightRG cg_dlightRL cg_dlightSG""")
_put(OVERRIDES, WEAP, "Взрывы, кровь и следы", "cg_noExplosions cg_marks cg_brassTime cg_shotGunTracer")
_put(OVERRIDES, WEAP, "Взрывы, кровь и следы", "cg_altBlood cg_altBloodColor cg_blackBlood cg_gibs com_blood")

# ---- Предметы и карта ----
_put(OVERRIDES, ITEMS, "Предметы", """
    cg_simpleItems cg_simpleItemsBob cg_simpleItemsRadius cg_itemFx cg_shadowItems
    cg_drawBrightItems cg_brightItemsOpaque""")
_put(OVERRIDES, ITEMS, "Предметы", "cg_oldFlags cg_worldFlags")
_put(OVERRIDES, ITEMS, "Карта", "cg_drawSpawns cg_drawTPexit cg_teleportEffect cg_snow")
_put(OVERRIDES, ITEMS, "Карта", "r_lodCurveError r_subdivisions")

# ---- Камера и управление ----
_put(OVERRIDES, CAM, "Обзор", "cg_fov cg_viewsize cg_underwaterFovWarp")
_put(OVERRIDES, CAM, "Зум", "cg_zoomfov cg_zoomTime cg_zoomAutoReset")
_put(OVERRIDES, CAM, "Покачивание и тряска", "cg_bobpitch cg_bobroll cg_bobup cg_runpitch cg_runroll cg_damageKick cg_fallKick")
_put(OVERRIDES, CAM, "Третье лицо и killcam", "cg_thirdPerson cg_cameraOrbitDelay cg_killcam")
_put(OVERRIDES, CAM, "Мышь", "m_pitch cg_oversampleMouse cg_zoomSensitivityAuto cg_zoomSensitivityMultiplier")

# ---- Сеть и предсказание ----
_put(OVERRIDES, NET, "Предсказание", """
    cg_nopredict cg_optimizePrediction cg_predictHitscan cg_predictItems cg_predictStepOffset
    cg_errordecay cg_smoothDucking cg_projectileNudge cg_predictKnockback cg_delag""")
_put(OVERRIDES, NET, "Сглаживание игроков", "cg_smoothClients cg_enhancedInterpolation cg_entityOverpolate cg_smoothTime")
_put(OVERRIDES, NET, "Клиент", "cl_maxpackets cl_timenudge com_maxfps pmove_fixed pmove_msec")

# ---- Табло и статистика ----
_put(OVERRIDES, SCORE, "Табло", """
    cg_scoreboardBE cg_q3compScoreboard cg_scoreboardBtColors cg_scoreboardRtColors cg_scoreboardSpecColor
    cg_scoreboardfont cg_scoreboardShowId cg_scoreTransparency cg_scoreboardDrawPowerUps cg_hideScores cg_drawAccuracy
    cg_accuracyfont cg_accuracyFontSize cg_accuracyIconSize""")

# ---- Метки в мире: 3D overlays over players and the map ----
_put(OVERRIDES, MARKERS, "Метки союзников", """
    cg_drawFriend cg_drawHudMarkers cg_friendHudMarkerMaxDist cg_friendHudMarkerMaxScale
    cg_friendHudMarkerMinScale cg_friendHudMarkerSize cg_friendsWallhack cg_friendsWallhackFrozen cg_teamFrozenFoe""")
_put(OVERRIDES, MARKERS, "Индикатор над союзником", """
    cg_teamIndicator cg_teamIndicatorAdjust cg_teamIndicatorBgColor cg_teamIndicatorBgOpaque cg_teamIndicatorColor
    cg_teamIndicatorFade cg_teamIndicatorFadeRadius cg_teamIndicatorfont cg_teamIndicatorFontSize
    cg_teamIndicatorMaxLength cg_teamIndicatorOffset cg_teamIndicatorOpaque""")
_put(OVERRIDES, MARKERS, "Командные задачи", """
    cg_teamTask cg_teamTaskFade cg_teamTaskFadeRadius cg_teamTaskfont cg_teamTaskHudMarkerMaxDist
    cg_teamTaskHudMarkerMaxScale cg_teamTaskHudMarkerMinScale cg_teamTaskHudMarkerSize cg_teamTaskIconMinSize
    cg_teamTaskMarkTime cg_teamTaskOpaque cg_teamTaskScale cg_teamTaskSentPos cg_teamTaskSmartDefault
    cg_teamTaskThemeColor cg_teamTaskNewSounds""")
_put(OVERRIDES, MARKERS, "Командные задачи", "cg_teamTaskWheel cg_teamTaskWheelScale cg_teamTaskWheelSet cg_teamTaskWheelSensitivity")
_put(OVERRIDES, MARKERS, "Метки союзников", "cg_kcEnemyColor cg_kcTeamColor")
_put(OVERRIDES, MARKERS, "Метки союзников", "cg_drawCrosshairNames cg_oldFloatSprites cg_floatSpriteMaxDist cg_floatSpriteMinSize")

# ---- Наблюдение и демо ----
_put(OVERRIDES, SPEC, "Наблюдение", """
    cg_autoFollow cg_followkiller cg_followpowerup cg_followviewcam cg_specMode cg_spectGlow cg_spectPOV""")
_put(OVERRIDES, SPEC, "Демо и скриншоты", "cg_autoAction cg_NoMOTDDisplayDuringDemo cg_useScreenShotJPEG ch_recordMessage")

# ---- Интерфейс и меню: the menu only ----
_put(OVERRIDES, UI, "Тема", """
    be_newMenu be_newMenuFont be_mainMenuFont be_mainMenuFavs be_mainMenuSolo ui_banner ui_bannerColor ui_themeColor ui_themeColor2 ui_selectionColor ui_textColor ui_menuBgStyle ui_menuDarken ui_menuBlur
    ui_framesFullscreen ui_forceGamma ui_serverNameThemeColor""")
_put(OVERRIDES, UI, "Главное меню: статус и избранный сервер", """
    ui_beStatusBorderColor ui_beStatusFont ui_favouriteServer ui_favouriteServerBgColor
    ui_favouriteServerBgOpaque ui_favouriteServerFont""")
_put(OVERRIDES, UI, "Загрузка и подключение", "be_infoDetail be_infoVersionFont")

# read only by the new menu (be_ui is not scanned for usage)
FORCE_USED = {"be_newmenufont", "be_mainmenufont", "be_mainmenufavs", "be_mainmenusolo",
              "cg_hitsoundsqc", "cg_smokenew", "cg_oldfloatsprites"}    # read only in cg_main.c

# internal / debug that slipped through the generic filter
HIDE_EXTRA = {
    "cg_stats": "Служебное",
    "ui_laststatus": "Внутреннее состояние меню",
    "ui_lastdemo": "Внутреннее состояние меню",
    "ui_bedemo": "Внутреннее состояние меню",
    "cg_demoview": "Ставится кнопкой View панели демо",
    "timescale": "Служебное",
    "ui_bestatuschecked": "Внутреннее состояние меню",
    "cg_chatwindowfavemojis": "Внутреннее состояние меню",
    "cg_drawsnapshot": "Убрано из меню",
    "r_znear": "Убрано из меню",
    "cg_respawnweapon": "Убрано из меню",
    "cg_autohop": "Убрано из меню",
    "pmove_fixed": "Убрано из меню",
    "cg_killerghost": "Убрано из меню",
    "cg_kcenemycolor": "Убрано из меню",
    "cg_kcteamcolor": "Убрано из меню",
    "cg_enableosphud": "Убрано из меню",
    "ch_3wavefont": "Убрано из меню",
    "cg_q3compscoreboard": "Убрано из меню",
}

CAT_ORDER = [GAMEPLAY, PLAYERS, XHAIR, HUD, WEAP, CAM, SOUND, UI]

# categories produced by the name rules in classify_cvars.py -> merged category
CAT_MERGE = {"Автоматизация": GAMEPLAY}

SUB_ORDER = {
    PLAYERS: [P_ALL, P_ME, P_TEAM, P_ENEMY, "Метки союзников", "Индикатор над союзником", "Командные задачи"],
    GAMEPLAY: ["Общее", "Предсказание", "Сглаживание игроков", "Клиент", "Команды по событиям"],
    HUD: ["SuperHUD", "Элементы экрана", "Здоровье и броня", "Сообщения", "Чат", "Окно чата", "Team overlay",
          "Табло", "Статистика", "Урон и цифры", "Шрифты и текст"],
    UI: ["Тема"],
    XHAIR: ["Прицел", "Реакция на попадание", "Декор", "Реакция декора на попадание", "По оружию", "Позиция"],
}
