/*
===========================================================================
beui_local.h - private header of the BE new menu (be_ui)
===========================================================================
*/

#ifndef BEUI_LOCAL_H
#define BEUI_LOCAL_H

#include "uikit/uikit.h"

/*
Vertical list of big text items (main menu, in-game menu).
Mouse hover / click, arrows, Tab, wheel, Enter.
*/
typedef struct
{
	const char* label;
	void (*action)(void);
} beuiListItem_t;

typedef struct
{
	const char*           title;     /* NULL - no title */
	const beuiListItem_t* items;
	int                   count;
	int                   cursor;
	float                 lastMouseX;
	float                 lastMouseY;
	qboolean              panel;     /* dark panel behind the items (in-game) */
	int                   x;         /* anchor x of the items */
	int                   top;       /* first item y; 0 - centered vertically */
	int                   spacing;   /* from item to item; 0 - as in the main menu */
	qboolean              alignLeft; /* qfalse - centered on x */
	qboolean              fadeIn;    /* panel and items take BEUI_InGameFade() */
} beuiList_t;

void     BEUI_ListReset(beuiList_t* list);
void     BEUI_ListDraw(beuiList_t* list);
int      BEUI_ListMaxWidth(const beuiList_t* list);
qboolean BEUI_ListKey(beuiList_t* list, int key, qboolean down);

/*
Screen layout (beui_preview.c). Virtual 640x480 like the rest of q3_ui, but
the edges follow the real screen: on 4:3 x0 = 20, x1 = 620; on wide screens
the content stretches to the sides. The model box is the same on the main
menu, the player screen and the model picker (260x360 on 4:3, wider on
wide screens).
*/
float    BEUI_X0(void);
float    BEUI_X1(void);
void     BEUI_DrawVersion(void);
float    BEUI_ModelX(void);
float    BEUI_ModelW(void);
#define  BEUI_MODEL_Y   110.0f
#define  BEUI_MODEL_H   360.0f
/* default turn of the preview models, degrees (0: facing the camera) */
#define  BEUI_PREVIEW_YAW  -25.0f

/* beui_preview.c: banner and player model previews */
typedef struct
{
	playerInfo_t pi;
	char         model[MAX_QPATH];
	qboolean     valid;
	float        yaw;          /* turned by dragging the model with the mouse */
	float        dragX;        /* cursor x of the last drag frame */
} beuiPreview_t;

typedef struct
{
	const char* modelCvar;         /* empty value falls back to "model" */
	const char* modelName;         /* "model/skin" given directly; wins over modelCvar */
	const char* colorsCvar;        /* cg_*ModelColors */
	const char* outlineColorCvar;  /* NULL: no outline */
	int         outlineSize;       /* 0 off, 1 thin, 2 medium */
	qboolean    shadow;            /* shadow mark as cg_shadows / cg_altShadow would draw it */
	const char* shadowColorCvar;   /* alt shadow color (enemy: cg_enemyAltShadowColor) */
	qboolean    frozen;            /* frozen look: cg_freezeShader, frozenColorCvar */
	const char* frozenColorCvar;
	qboolean    frozenColorSet;    /* use frozenColor instead of the cvar (live picker) */
	vec4_t      frozenColor;
	qboolean    platform;          /* floor disc under the feet (shows the shadow) */
	int         shell;             /* BEUI_SHELL_*: powerup shell over the model */
	qboolean    shellColorSet;     /* dye shader in shellColor; else the stock shader */
	vec4_t      shellColor;
	int         hitBox;            /* cg_drawHitBox mode, 0 none */
	const char* hitBoxColorCvar;   /* empty value: stock green */
	qboolean    xray;              /* cg_playerXray silhouette instead of the model */
	vec4_t      xrayColor;         /* team tint of the side */
	qboolean    xrayModelColors;   /* cg_playerXray bit 2: colors of colorsCvar */
	qboolean    xrayBrightWeapon;  /* cg_playerXray bit 4: bright weapon color */
	float       dragH;             /* height of the part that can be grabbed (0 - all): controls below it keep their clicks */
} beuiPreviewSpec_t;

#define BEUI_SHELL_NONE       0
#define BEUI_SHELL_QUAD       1
#define BEUI_SHELL_BATTLESUIT 2

void     BEUI_BannerCache(void);
void     BEUI_DrawBanner(void);
void     BEUI_PreviewReset(beuiPreview_t* p);
void     BEUI_PreviewDraw(beuiPreview_t* p, const beuiPreviewSpec_t* spec, float x, float y, float w, float h);
qboolean BEUI_PreviewColorCvar(const char* cvar, vec4_t out);
void     BEUI_PlayerPreviewReset(void);
void     BEUI_DrawPlayerPreview(float x, float y, float w, float h);

/* beui_fxpreview.c: weapon effects in first person (player screen) */
#define BEUI_FX_NONE     0
#define BEUI_FX_LG       1
#define BEUI_FX_RAIL     2
#define BEUI_FX_PLASMA   3
#define BEUI_FX_GRENADE  4
#define BEUI_FX_YOU      0   /* sides as the player screen tabs */
#define BEUI_FX_TEAM     1
#define BEUI_FX_ENEMY    2
#define BEUI_FX_SIDES    3
void     BEUI_FxPreviewSet(int kind, int side);
int      BEUI_FxPreviewKind(void);
void     BEUI_FxPreviewDraw(float x, float y, float w, float h);
/* the color being picked for cvar (part of a two-part cvar, -1 whole), shown
   at once instead of the cvar value; cvar NULL: none */
void     BEUI_FxPreviewLive(const char* cvar, int part, const vec4_t color);

/* beui_settings.c */
void     BEUI_OpenSettings(void);
void     BEUI_OpenSettingsAt(const char* group);   /* scrolled to a group, by its label */
void     BEUI_SettingsSaveState(void);   /* before the ui VM shuts down */

/* beui_player.c */
void     BEUI_PlayerSavePos(void);       /* before the ui VM shuts down */

/* beui_main.c: place of a screen. Always in a temp cvar (over a restart of the
   ui VM), and also in an archived one (over a restart of the game) while
   be_menuRemember is 1; with 0 the archived one is cleared */
void     BEUI_PosSave(const char* tempCvar, const char* archCvar, const char* value, const char* archValue);
void     BEUI_PosLoad(const char* tempCvar, const char* archCvar, char* buf, int size);
qboolean BEUI_PosSaveDue(int* last);     /* a moment passed since *last: save now */

/* beui_overrides.c: menu settings kept over autoexec.cfg (be_menuOverrides) */
void     BEUI_OverridesInit(void);       /* hook + exec beconfigs/menu.cfg */
void     BEUI_OverridesFrame(void);      /* writes the file a moment after a change */
void     BEUI_OverridesFlush(void);
int      BEUI_OverridesCount(void);
void     BEUI_OverridesReset(void);
void     BEUI_OverridesHint(void);       /* asks once when autoexec.cfg exists and beconfigs/menu.cfg does not */
const char* BEUI_OverridesKept(const char* name);   /* value of the cvar in beconfigs/menu.cfg, NULL - none */
void     BEUI_OverridesKeep(const char* name, const char* value);   /* into beconfigs/menu.cfg when autoexec.cfg exists */
/* state of the menu also into beconfigs/menu.cfg with be_menuOverrides 1 (autoexec.cfg may
   clear all the cvars), written a moment later; BEUI_StoreGet: the cvar, the file when it is empty */
void     BEUI_OverridesStore(const char* name, const char* value);
void     BEUI_StoreGet(const char* name, char* buf, int size);
void     BEUI_GroupTitleColor(vec4_t out);
void     BEUI_DrawGroupTitle(const char* label, const uikRect_t* r);   /* group titles: darker theme color */

/* beui_cvar_desc.c (generated): long description of a cvar, NULL if none */
const char* BEUI_CvarDescription(const char* cvar);
/* registers cgame cvars missing from the config with their defaults */
void        BEUI_RegisterCgameDefaults(void);
/* default of a cvar: cgame ones, engine ones of the settings rows (Quake3e), ui ones; NULL - not known */
const char* BEUI_CvarDefault(const char* cvar);
const char* BEUI_CvarLatchedDefault(const char* cvar);   /* UIK latched hook */

/* beui_crosshair.c: crosshair preview with simulated hits; row height
   BEUI_XHAIR_PREVIEW_H, returns qtrue when the PIN / UNPIN button is clicked */
#define  BEUI_XHAIR_PREVIEW_H 160.0f
qboolean BEUI_DrawCrosshairPreview(const uikRect_t* r, qboolean pinned);

/*
beui_layout.c: HUD layout editor / preview. Each HUD window (BE Stats, chat...)
is a titled frame: drag the title to move, the corner to resize.
elemId NULL: preview only, nothing selected for editing.
*/
void        BEUI_OpenLayoutEditor(const char* elemId);
/* units of the HUD (640x480 over the whole screen) and of the menu */
void        BEUI_HudToUi(const uikRect_t* in, uikRect_t* out);
void        BEUI_UiToHud(float x, float y, float* outX, float* outY);

/* beui_shud_edit.c: editor of the active SuperHUD config (in-game); NULL or why it can not open */
const char* BEUI_OpenShudEdit(void);
const char* BEUI_LayoutRectText(const char* elemId);   /* "x y w h" in HUD 640x480 */
const char* BEUI_LayoutCvars(const char* elemId);      /* cvars the element writes, for search */
const char* BEUI_LayoutMainCvar(const char* elemId);   /* cvar whose description is the tooltip */

/* beui_player.c */
void     BEUI_OpenPlayer(void);
void     BEUI_TeamModelChosen(void);   /* cg_teamModel was chosen: own models of teammates go off */

/* beui_models.c: model/skin picker; modelOnly: just the model name (sound sets) */
void     BEUI_OpenModelPicker(const char* title, const char* modelCvar, const char* headCvar,
                              const char* colorsCvar, qboolean modelOnly);
/* after BEUI_OpenModelPicker: the preview shows this side's outline (cg_drawOutline bit) */
void     BEUI_ModelPickerOutline(const char* colorCvar, const char* sizeCvar, int modeBit);

/* beui_servers.c */
void     BEUI_OpenServers(void);

/* beui_serverinfo.c: settings of the current server (in-game) */
void     BEUI_OpenServerInfo(void);

/* beui_connect.c: connection screen, server errors */
void     BEUI_ConnectInit(void);
void     BEUI_PublishTheme(void);      /* BEL_CVAR_THEME for cgame */
void     BEUI_ConnectClear(void);
void     BEUI_ConnectDraw(qboolean overlay);
qboolean BEUI_ConnectSkipRefresh(void);

/* beui_demos.c */
void     BEUI_OpenDemos(void);

/* beui_superhud.c: SuperHUD config picker (in-game) */
void     BEUI_OpenSuperHud(void);

/* beui_bots.c: add / remove bots of the local game (in-game) */
void     BEUI_OpenBots(void);

/* beui_team.c: join a team / spectate (in-game) */
void     BEUI_OpenTeam(void);
/* beui_ttwheel.c: team task wheel editor (cg_teamTaskWheelSet) */
void     BEUI_OpenTeamTaskWheel(void);
void     BEUI_DrawTeamTaskWheelIcons(const uikRect_t* r);

/* beui_vote.c: call a vote (in-game) */
void     BEUI_OpenVote(void);
qboolean BEUI_VoteSupported(void);

/* beui_maps.c: list of maps (our own or given by the caller), sorted by name */
#define BEUI_MAP_FFA      1
#define BEUI_MAP_TOURNEY  2
#define BEUI_MAP_TEAM     4
#define BEUI_MAP_CTF      8

typedef struct
{
	char      name[32];
	int       types;       /* BEUI_MAP_*, 0 - unknown */
	int       arena;       /* index of its arena info, -1 none */
	qhandle_t shot;
	qboolean  shotDone;
} beuiMap_t;

void             BEUI_Maps_LoadLocal(void);
void             BEUI_Maps_Clear(void);
void             BEUI_Maps_Add(const char* name);
void             BEUI_Maps_Finish(void);
int              BEUI_Maps_Count(void);
const beuiMap_t* BEUI_Maps_Get(int i);
int              BEUI_Maps_Find(const char* name);
void             BEUI_Maps_Frame(void);              /* once a frame: levelshots are loaded a few at a time */
qhandle_t        BEUI_Maps_Shot(int i);
int              BEUI_Maps_TypesFor(int gametype);

/* bots chosen before the game (create server); the same screen picks them */
#define BEUI_MAX_BOTPICKS  32

typedef struct
{
	char key[32];          /* "name" of bots.txt: what addbot takes */
	char name[32];         /* name in the game, no color codes */
	char model[MAX_QPATH];
	int  skill;            /* 1..5 */
	int  team;             /* 0 auto, 1 red, 2 blue */
} beuiBotPick_t;

typedef struct
{
	beuiBotPick_t bots[BEUI_MAX_BOTPICKS];
	int           count;
	int           max;     /* free slots */
	qboolean      teams;   /* a team game */
} beuiBotPicks_t;

void      BEUI_OpenBotPicker(beuiBotPicks_t* picks);
void      BEUI_BotListLoad(void);                           /* before the two below */
qboolean  BEUI_BotPickFill(beuiBotPick_t* pick);            /* name and model by key; qfalse: no such bot */
qboolean  BEUI_BotPickRandom(beuiBotPicks_t* picks);
qhandle_t BEUI_ModelIcon(const char* modelAndSkin);

/* beui_createserver.c */
void     BEUI_OpenCreateServer(void);
/* the same screen as the Skirmish tab of SOLO: no title, no server name, no pure */
void     BEUI_CreateServerSoloInit(void);
void     BEUI_CreateServerSoloDraw(void);
void     BEUI_CreateServerSoloShutdown(void);

/* beui_solo.c: SOLO, single player against bots (Campaign / Skirmish) */
void     BEUI_OpenSolo(void);

/* beui_serverlist.c: engine-cached server lists, filters, favourites */
#define MAX_ADDRESSLENGTH_BEUI  64

#define BEUI_SRC_INTERNET       0
#define BEUI_SRC_LAN            1
#define BEUI_SRC_FAVOURITES     2
#define BEUI_SRC_HISTORY        3   /* be_browserHistory 1 only: always the last tab */
#define BEUI_SRC_COUNT          4

#define BEUI_HISTORY_MAX        32  /* servers kept in beconfigs/history.txt */

#define BEUI_SORT_FAVOURITE     0
#define BEUI_SORT_NAME          1
#define BEUI_SORT_MAP           2
#define BEUI_SORT_GAMETYPE      3
#define BEUI_SORT_PLAYERS       4
#define BEUI_SORT_PING          5
#define BEUI_SORT_MOD           6

/* mods for the mod filter (bit = 1 << BEUI_MOD_*) */
#define BEUI_MOD_BASEQ3         0
#define BEUI_MOD_OSP            1
#define BEUI_MOD_CPMA           2
#define BEUI_MOD_OTHER          3
#define BEUI_MOD_COUNT          4

typedef struct
{
	char     addr[MAX_ADDRESSLENGTH_BEUI];
	char     name[64];        /* with color codes */
	char     nameClean[64];
	char     map[32];
	char     game[16];
	int      gametype;
	int      clients;
	int      maxClients;
	int      humans;
	int      ping;            /* <= 0: no answer (yet) */
	qboolean needPass;
	qboolean punkbuster;
	qboolean favourite;
	qboolean valid;
} beuiServer_t;

void     BEUI_SL_Open(void);
void     BEUI_SL_Frame(void);
void     BEUI_SL_Refresh(void);
void     BEUI_SL_Stop(void);
void     BEUI_SL_SetSource(int source);
int      BEUI_SL_Source(void);
void     BEUI_SL_SetSearch(const char* search);
void     BEUI_SL_SetFilters(int gametypeMask, qboolean showEmpty, qboolean showFull, int maxPing);
void     BEUI_SL_GetFilters(int* gametypeMask, qboolean* showEmpty, qboolean* showFull, int* maxPing, int* sortKey, qboolean* sortDesc);
void     BEUI_SL_SetSort(int key, qboolean desc);
void     BEUI_SL_ReadInfo(int src, int n, beuiServer_t* out);
void     BEUI_SL_SyncFavourites(void);          /* engine favourites := server1..32 */
const char* BEUI_GametypeName(int gametype);
const char* BEUI_GametypeNameFreeze(int gametype, int freeze);   /* freeze: CS_OSP_FREEZE_GAME_TYPE of the server we are on */
void     BEUI_PingColor(int ping, vec4_t out);
void     BEUI_TeamColors(int team, vec4_t text, vec4_t bg);   /* team 1 red, 2 blue */
void     BEUI_TeamBase(int team, vec3_t out);                 /* the player's cg_redTeamColor / cg_blueTeamColor */
/* team columns: demo card, server browser */
#define  BEUI_TEAM_HEAD_H 13.0f
#define  BEUI_TEAM_ROW_H  11.0f
void     BEUI_TeamHeader(int team, int score, float x, float y, float w);
void     BEUI_TeamRowAlpha(float alpha);   /* of the next BEUI_TeamRow calls; 1 again when done */
void     BEUI_TeamRow(float x, float y, float w, qhandle_t icon, const char* name, const char* score, qboolean scored,
                      const char* extra, const float* extraColor, qboolean own);
/* cards (demo, server): picture 4:3 with three lines, then three tiles */
#define  BEUI_CARD_SHOT_W 80.0f
#define  BEUI_CARD_SHOT_H 60.0f
#define  BEUI_CARD_TILE_H 26.0f
typedef struct
{
	const char*  label;
	const char*  value;
	const float* color;    /* NULL: the value color */
} beuiCardTile_t;
float    BEUI_CardHead(qhandle_t shot, const char* title, const char* line2, const char* line3, const char* line4,
                       float x, float y, float w);
void     BEUI_CardTitlePos(float x, float y, float w, float* tx, float* ty, float* tw);
float    BEUI_CardTiles(const beuiCardTile_t* tiles, int n, float x, float y, float w);
/* serverstatus answer of one server (beui_srvstatus.c): browser side panel, main menu players window */
#define  BEUI_STATUS_MAX_PLAYERS 32
#define  BEUI_TEAM_NONE  0   /* spectator / free */
#define  BEUI_TEAM_RED   1
#define  BEUI_TEAM_BLUE  2
typedef struct
{
	char name[40];
	int  score;
	int  ping;
	int  team;     /* BEUI_TEAM_* (team modes) */
} beuiStatusPlayer_t;
typedef struct
{
	beuiStatusPlayer_t players[BEUI_STATUS_MAX_PLAYERS];
	int                numPlayers;
	qboolean           teamMode;        /* players grouped RED / BLUE */
	int                teamScore[3];    /* by BEUI_TEAM_*; -1 unknown */
	int                timelimit;
	int                fraglimit;
	int                capturelimit;
	char               hostname[64];    /* sv_hostname, mapname, sv_maxclients of the answer ("" / 0: none) */
	char               map[32];
	int                maxClients;
	char               teamIds[3][128]; /* Players_Red / Players_Blue of the answer */
} beuiSrvStatus_t;
void     BEUI_Status_Parse(beuiSrvStatus_t* st, const char* status);
int      BEUI_Status_Top(const beuiSrvStatus_t* st);
void     BEUI_Status_Limit(const beuiSrvStatus_t* st, int gametype, char* out, int size);
float    BEUI_Status_PlayersHeight(const beuiSrvStatus_t* st);
/* revealY: edge of a growing panel, the rows fade in as it goes over them; 0: all shown */
float    BEUI_Status_DrawPlayers(const beuiSrvStatus_t* st, float x, float y, float w, float bottom, float revealY);
void     BEUI_FavCards_Open(void);
void     BEUI_FavCards_Refresh(qboolean ping);
qboolean BEUI_FavCards_Pinging(void);
void     BEUI_FavCards_Draw(float x, float y, float w, float h);
int      BEUI_FavCards_Count(void);
void     BEUI_FavCards_HoverArrows(void);         /* closed card arrows hovered again, after the model */
void     BEUI_FavCards_DrawOpen(void);           /* the open card over the menu: after everything */
qboolean BEUI_FavCards_Fold(qboolean sound);      /* qtrue if a card was open */
void     BEUI_FavCards_Close(void);               /* at once, no animation: leaving the menu */
int      BEUI_SL_ModOf(const char* game);         /* BEUI_MOD_* */
int      BEUI_SL_ModFilter(void);                 /* mask, 0 = all */
void     BEUI_SL_SetModFilter(int mask);
int      BEUI_SL_MaxPing(void);
qboolean BEUI_SL_Refreshing(void);
int      BEUI_SL_NumShown(void);
int      BEUI_SL_NumResponded(void);
int      BEUI_SL_NumTotal(void);
const beuiServer_t* BEUI_SL_Get(int i);
int      BEUI_SL_Find(const char* addr);
/* copies of one server (same name, mode, map) are one row, see beui_serverlist.c */
int      BEUI_SL_GroupSize(int i);
const beuiServer_t* BEUI_SL_GroupMember(int i, int k);   /* k: 0.. by ping */
qboolean BEUI_SL_GroupHasFavourite(int i);
void     BEUI_SL_PickInGroup(int i, const char* addr);
void     BEUI_SL_LoadFavourites(void);          /* server1..32, without opening the browser */
qboolean BEUI_SL_IsFavourite(const char* addr);
qboolean BEUI_SL_ToggleFavourite(const char* addr);   /* qtrue if now a favourite */
int      BEUI_SL_FavouriteIndex(const char* addr);     /* 0.. in server1.., -1 if not one */
void     BEUI_SL_MoveFavourite(const char* addr, const char* target, qboolean after);
qboolean BEUI_SL_HistoryEnabled(void);         /* be_browserHistory */
int      BEUI_SL_NumSources(void);             /* tabs shown: without History when it is off */
void     BEUI_SL_AddHistory(const char* addr); /* connected: the newest entry of beconfigs/history.txt */
int      BEUI_SL_HistoryIndex(const char* addr);   /* 0.. oldest first, -1 if not there */
int      BEUI_SL_NumHistory(void);
void     BEUI_SL_ClearHistory(void);

/* beui_favdns.c: IP address of a server without a DNS lookup (connect screen) */
qboolean BEUI_FavDns_IsName(const char* addr);
qboolean BEUI_FavDns_Get(const char* addr, char* out, int size);

/* beui_colors.c: OSP2-BE color cvars (see the file for formats) */
#define BEUI_CLR_NORMAL  0    /* CG_ParseColorStr: name, code, hex, T / E */
#define BEUI_CLR_OSP     1    /* frozen: one OSP code, else as NORMAL */
#define BEUI_CLR_CHAT    2    /* one text color code */
#define BEUI_CLR_LIST    3    /* colors separated by spaces, the first one counts */
#define BEUI_CLR_UI      4    /* ui_*: UI_ParseColorStr */
int      BEUI_ColorFormat(const char* cvar);
qboolean BEUI_ParseColor(const char* str, vec4_t out);   /* CG_ParseColorStr */
void     BEUI_OwnRailColors(vec4_t core, vec4_t rings);
qboolean BEUI_ModelColorsGet(const char* cvar, vec4_t* out);   /* head body legs */
qboolean BEUI_ColorGet(const char* cvar, vec4_t out, char* text, int textSize);
qboolean BEUI_TeamCodeColor(char c, vec4_t out);   /* T / E as cgame resolves them */
void     BEUI_ColorSet(const char* cvar, const char* hex6, char code);
qboolean BEUI_ColorPartGet(const char* cvar, int parts, int part, vec4_t out, char* text, int textSize);
void     BEUI_ColorPartSet(const char* cvar, int parts, int part, const char* hex6, char code);
/* writes one part, always as parts*6 hex; the other parts keep their current color (codes and T/E converted), unset ones get fallbacks[i] */
void     BEUI_ColorPartSetHex(const char* cvar, int parts, int part, const char* hex6, vec4_t* fallbacks);
void     BEUI_HexFromVec(const vec4_t c, char out[7]);

#endif
