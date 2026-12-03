// Copyright (C) 1999-2000 Id Software, Inc.
//
#ifndef __UI_LOCAL_H__
#define __UI_LOCAL_H__

#include "../game/q_shared.h"
#include "../cgame/tr_types.h"
//NOTE: include the ui_public.h from the new UI
#include "../ui/ui_public.h" // bk001205 - yes, do have to use this
//redefine to old API version
#undef UI_API_VERSION
#define UI_API_VERSION  4
#include "keycodes.h"

#include "../game/bg_public.h"
#include "ui_server_status.h"
#include "ui_beinfo_cfg.h"

typedef void (*voidfunc_f)(void);

// GRank status types
typedef int grank_status_t;
#define QGR_STATUS_NEW          0
#define QGR_STATUS_PENDING      1
#define QGR_STATUS_VALIDATING   2
#define QGR_STATUS_LEAVING      3
#define QGR_STATUS_NO_USER      4
#define QGR_STATUS_BAD_PASSWORD 5
#define QGR_STATUS_USER_EXISTS  6
#define QGR_STATUS_NO_MEMBERSHIP    7
#define QGR_STATUS_TIMEOUT      8
#define QGR_STATUS_INVALIDUSER  9
#define QGR_STATUS_ERROR        10
#define QGR_STATUS_SPECTATOR    11
#define QGR_STATUS_ACTIVE       12

#define EXTERN_UI_CVAR
#include "ui_cvar.h"
#undef EXTERN_UI_CVAR

//
// ui_qmenu.c
//

#define RCOLUMN_OFFSET          ( BIGCHAR_WIDTH )
#define LCOLUMN_OFFSET          (-BIGCHAR_WIDTH )

#define SLIDER_RANGE            10
#define MAX_EDIT_LINE           256

#define MAX_MENUDEPTH           8
#define MAX_MENUITEMS           512

#define MTYPE_NULL              0
#define MTYPE_SLIDER            1
#define MTYPE_ACTION            2
#define MTYPE_SPINCONTROL       3
#define MTYPE_FIELD             4
#define MTYPE_RADIOBUTTON       5
#define MTYPE_BITMAP            6
#define MTYPE_TEXT              7
#define MTYPE_SCROLLLIST        8
#define MTYPE_PTEXT             9
#define MTYPE_BTEXT             10

#define QMF_BLINK               0x00000001U
#define QMF_SMALLFONT           0x00000002U
#define QMF_LEFT_JUSTIFY        0x00000004U
#define QMF_CENTER_JUSTIFY      0x00000008U
#define QMF_RIGHT_JUSTIFY       0x00000010U
#define QMF_NUMBERSONLY         0x00000020U // edit field is only numbers
#define QMF_HIGHLIGHT           0x00000040U
#define QMF_HIGHLIGHT_IF_FOCUS  0x00000080U // steady focus
#define QMF_PULSEIFFOCUS        0x00000100U // pulse if focus
#define QMF_HASMOUSEFOCUS       0x00000200U
#define QMF_NOONOFFTEXT         0x00000400U
#define QMF_MOUSEONLY           0x00000800U // only mouse input allowed
#define QMF_HIDDEN              0x00001000U // skips drawing
#define QMF_GRAYED              0x00002000U // grays and disables
#define QMF_INACTIVE            0x00004000U // disables any input
#define QMF_NODEFAULTINIT       0x00008000U // skip default initialization
#define QMF_OWNERDRAW           0x00010000U
#define QMF_PULSE               0x00020000U
#define QMF_LOWERCASE           0x00040000U // edit field is all lower case
#define QMF_UPPERCASE           0x00080000U // edit field is all upper case
#define QMF_SILENT              0x00100000U

// callback notifications
#define QM_GOTFOCUS             1
#define QM_LOSTFOCUS            2
#define QM_ACTIVATED            3

typedef struct _tag_menuframework
{
	int cursor;
	int cursor_prev;

	int nitems;
	void* items[MAX_MENUITEMS];

	void (*draw)(void);
	sfxHandle_t (*key)(int key);

	qboolean    wrapAround;
	qboolean    fullscreen;
	qboolean    showlogo;
} menuframework_s;

typedef struct
{
	int type;
	const char* name;
	int id;
	int x, y;
	int left;
	int top;
	int right;
	int bottom;
	menuframework_s* parent;
	int menuPosition;
	unsigned flags;

	void (*callback)(void* self, int event);
	void (*statusbar)(void* self);
	void (*ownerdraw)(void* self);
	void (*dblclick)(void* self);
} menucommon_s;

typedef struct
{
	int     cursor;
	int     scroll;
	int     widthInChars;
	char    buffer[MAX_EDIT_LINE];
	int     maxchars;
	qboolean skipKey; // skip single key event
	int     mouse1time; // time of last mouse click for double-click detection
} mfield_t;

typedef struct
{
	menucommon_s    generic;
	mfield_t        field;
} menufield_s;

typedef struct
{
	menucommon_s generic;

	float minvalue;
	float maxvalue;
	float curvalue;

	float range;
} menuslider_s;

typedef struct
{
	menucommon_s generic;

	int oldvalue;
	int curvalue;
	int numitems;
	int top;
	int scroll;
	int mouse1time;

	const char** itemnames;

	int width;
	int height;
	int columns;
	int seperation;
} menulist_s;

typedef struct
{
	menucommon_s generic;
} menuaction_s;

typedef struct
{
	menucommon_s generic;
	int curvalue;
} menuradiobutton_s;

typedef struct
{
	menucommon_s    generic;
	char*           focuspic;
	char*           errorpic;
	qhandle_t       shader;
	qhandle_t       focusshader;
	int             width;
	int             height;
	float*          focuscolor;
} menubitmap_s;

typedef struct
{
	menucommon_s    generic;
	char*           string;
	int             style;
	float*          color;
} menutext_s;

// voteflags serverinfo bitmask (RatMod CALL VOTE UI)
#define VF_map_restart  1
#define VF_nextmap      2
#define VF_map          4
#define VF_g_gametype   8
#define VF_clientkick   16
#define VF_g_doWarmup   32
#define VF_timelimit    64
#define VF_fraglimit    128
#define VF_custom       256
#define VF_shuffle      512
#define VF_promode      1024
#define VF_instagib     2048
#define VF_quad         4096
#define VF_freeze       8192
#define VF_aim          16384
#define VF_setnextmap   32768

#define MAX_MAPNAME_LENGTH 32
#define MAPPAGE_NUM 30

typedef struct {
	int pagenumber;
	char mapname[MAPPAGE_NUM][MAX_MAPNAME_LENGTH];
} t_mappage;

extern t_mappage mappage;

extern void         Menu_Cache(void);
extern void         Menu_Focus(menucommon_s* m);
extern void         Menu_AddItem(menuframework_s* menu, void* item);
extern void         Menu_AdjustCursor(menuframework_s* menu, int dir);
extern void         Menu_Draw(menuframework_s* menu);
extern void*         Menu_ItemAtCursor(menuframework_s* m);
extern sfxHandle_t  Menu_ActivateItem(menuframework_s* s, menucommon_s* item);
extern void         Menu_SetCursor(menuframework_s* s, int cursor);
extern void         Menu_SetCursorToItem(menuframework_s* m, void* ptr);
extern sfxHandle_t  Menu_DefaultKey(menuframework_s* s, int key);
extern void         Bitmap_Init(menubitmap_s* b);
extern void         Bitmap_Draw(menubitmap_s* b);
extern void         ScrollList_Draw(menulist_s* l);
extern sfxHandle_t  ScrollList_Key(menulist_s* l, int key);
extern sfxHandle_t  menu_in_sound;
extern sfxHandle_t  menu_move_sound;
extern sfxHandle_t  menu_out_sound;
extern sfxHandle_t  menu_buzz_sound;
extern sfxHandle_t  menu_null_sound;
extern sfxHandle_t  weaponChangeSound;
extern vec4_t       menu_text_color;
extern vec4_t       menu_grayed_color;
extern vec4_t       menu_dark_color;
extern vec4_t       menu_highlight_color;
extern vec4_t       menu_red_color;
extern vec4_t       menu_black_color;
extern vec4_t       menu_dim_color;
extern vec4_t       color_black;
extern vec4_t       color_white;
extern vec4_t       color_yellow;
extern vec4_t       color_blue;
extern vec4_t       color_orange;
extern vec4_t       color_red;
extern vec4_t       color_darkred;
extern vec4_t       color_dim;
extern vec4_t       name_color;
extern vec4_t       list_color;
extern vec4_t       listbar_color;
extern vec4_t       text_color_disabled;
extern vec4_t       text_color_normal;
extern vec4_t       text_color_highlight;

extern char* ui_medalNames[];
extern char* ui_medalPicNames[];
extern char* ui_medalSounds[];

//
// ui_main.c
//
extern void UI_VideoCheck(int time);

//
// ui_mfield.c
//
extern void         MField_Clear(mfield_t* edit);
extern void         MField_KeyDownEvent(mfield_t* edit, int key);
extern void         MField_CharEvent(mfield_t* edit, int ch);
extern void         MField_Draw(mfield_t* edit, int x, int y, int style, vec4_t color);
extern void         MenuField_Init(menufield_s* m);
extern void         MenuField_Draw(menufield_s* f);
extern sfxHandle_t  MenuField_Key(menufield_s* m, int* key);

//
// ui_menu.c
//
extern void MainMenu_Cache(void);
extern void UI_MainMenu(void);
extern void UI_InitThemeColors(void);
extern qboolean UI_ParseColorStr(const char* str, vec4_t out);
extern qboolean Osp2Be_ColorFromChar(char code, vec4_t out);
extern void UI_RegisterCvars(void);
const char* UI_CvarDefault(const char* name);
extern void UI_UpdateCvars(void);

//
// ui_credits.c
//
extern void UI_CreditMenu(void);
extern void UI_CreditMenu2(void);

#define UI_FOOTER_BE_LABEL "OSP2-BE (Black Edition), 2025-2026, diwoc"
#define UI_FOOTER_Q3_LABEL "Quake III Arena(c) 1999-2000, Id Software, Inc.  All Rights Reserved"
extern void UI_SuperHUDConfigMenu(void);

//
// ui_ospdrawtools.c
//
#define OSP_TEXT_CMD_MAX 2048

typedef enum
{
	OSP_TEXT_CMD_CHAR = 0,
	OSP_TEXT_CMD_STOP,
	OSP_TEXT_CMD_FADE,
	OSP_TEXT_CMD_TEXT_COLOR,
	OSP_TEXT_CMD_SHADOW_COLOR,
} text_command_type_t;

typedef struct
{
	text_command_type_t type;
	union
	{
		char character;
		float fade;
		vec4_t color;
	} value;
} text_command_t;

/* Font rendering flags */
enum
{
	DS_VBOTTOM      = 0,   /* vertical bottom is default */
	DS_HLEFT        = 0,   /* horizontal left is default */
	DS_SHADOW       = 0x1, /* draw shadow */
	DS_FORCE_COLOR  = 0x2, /* force color, ignore ^x */
	DS_PROPORTIONAL = 0x4, /* proportional font */
	DS_HCENTER      = 0x8, /* horizontal center */
	DS_HRIGHT       = 0x10,/* horizontal right */
	DS_VTOP         = 0x20,/* vertical top */
	DS_VCENTER      = 0x40,/* vertical center */
	DS_MAX_WIDTH_IS_CHARS = 0x80,/* flag for calculation */
};

extern void UI_LoadFonts(void);
extern void UI_FontSelect(int index);
extern qboolean UI_FontAvailable(int index);
extern qboolean UI_FontLoaded(int index);
extern int UI_FontIndexFromName(const char* name);
extern int UI_FontIndexFromCvar(vmCvar_t* cvar);
extern int UI_GetFontCount(void);
extern const char* UI_GetFontName(int index);
extern void UI_Fonts_f(void);
extern void UI_OSPDrawStringNew(float x, float y, const char* string, const vec4_t setColor,
                                vec4_t shadowColor,
                                float charWidth, float charHeight, int maxWidth, int flags,
                                vec4_t background, vec4_t border, vec4_t borderColor);
extern int UI_OSPTextFitLineWidth640(const char* lineStart, const char* lineEnd, float charWidth,
                                     int proportional, float maxWidth640);
extern float UI_OSPCharWidth640(char sym, float charWidth, float charHeight, int proportional);
extern float UI_OSPTextWidth640(const char* string, float charWidth, float charHeight);
/* text effects switched off while drawing (cg_disableTextEffects bits, same as cgame's CG_DTEF_*) */
#define UI_DTEF_PALETTE 1   /* ^0 - ^9 */
#define UI_DTEF_HEX     2   /* ^Xrrggbb ^xrrggbb */
#define UI_DTEF_BLINK   4   /* ^B ^b */
#define UI_DTEF_FLASH   8   /* ^F ^f */
#define UI_DTEF_RESET   16  /* ^N ^n */
extern int      ui_textEffectsMask;     /* 0: all effects, set around drawing of player names */
extern qboolean ui_textMeasureStable;   /* qtrue: ^F / ^f never hide text (width for layout) */
extern int UI_OSPTextCountWrappedLines640(const char* text, float charWidth, int proportional,
        float maxWidth640);
extern void UI_OSPDrawFrame(float x, float y, float w, float h, vec4_t borderSize, vec4_t color, qboolean inner);
extern text_command_t* UI_CompileText(const char* text);
extern void UI_CompiledTextDestroy(text_command_t* root);

//
// ui_ingame.c
//
extern void InGame_Cache(void);
extern void UI_InGameMenu(void);

//
// ui_votemenu.c
//
extern void UI_VoteMenuMenu(void);

//
// ui_votemenu_fraglimit.c
//
extern void UI_VoteFraglimitMenu(void);

//
// ui_votemenu_timelimit.c
//
extern void UI_VoteTimelimitMenu(void);

//
// ui_votemenu_gametype.c
//
extern void UI_VoteGametypeMenu(void);

//
// ui_votemenu_kick.c
//
extern void UI_VoteKickMenu(void);

//
// ui_votemenu_map.c
//
extern void UI_VoteMapMenu(void);
extern void UI_VoteSetNextMapMenu(void);
extern void UI_VoteMapMenuInternal(void);

//
// ui_votemenu_custom.c
//
extern void UI_VoteCustomMenu(void);

//
// ui_confirm.c
//
extern void ConfirmMenu_Cache(void);
extern void UI_ConfirmMenu(const char* question, void (*draw)(void), void (*action)(qboolean result));
extern void UI_ConfirmMenu_Style(const char* question, int style, void (*draw)(void), void (*action)(qboolean result));
extern void UI_Message(const char** lines);

//
// ui_setup.c
//
extern void UI_SetupMenu_Cache(void);
extern void UI_SetupMenu(void);
extern void UI_OtherMenu(void);

//
// ui_team.c
//
extern void UI_TeamMainMenu(void);
extern void TeamMain_Cache(void);

void UI_ServerStatus_Secheck2Begin(const char* target);
void UI_ServerStatus_Secheck2BeginDual(const char* target, const char* targetAlt);

//
// ui_favourite_server.c
//
void UI_FavouriteServer_FetchOnMainMenu(void);
void UI_FavouriteServer_CheckCvarChanged(void);
void UI_FavouriteServer_Tick(void);
void UI_FavouriteServer_PingPoll(void);
void UI_FavouriteServer_LanJobBegin(const char* target);
qboolean UI_FavouriteServer_LanJobTick(void);
void UI_FavouriteServer_LanJobTimeout(void);
void UI_FavouriteServer_NotifyLanJobComplete(void);
void UI_FavouriteServer_IssueStatus(void);
void UI_FavouriteServer_IssuePingCmd(void);
void UI_FavouriteServer_Draw(void);
qboolean UI_FavouriteServer_HandleKey(int key);
float UI_FavouriteServer_GetMenuShift(void);
qboolean UI_FavouriteServer_IsVisible(void);
qboolean UI_FavouriteServer_IsExpanded(void);
qboolean UI_FavouriteServer_IsModal(void);
void UI_FavouriteServer_OnMainMenuDraw(void);

//
// ui_connect.c
//
extern void UI_DrawConnectScreen(qboolean overlay);

//
// ui_controls2.c
//
extern void UI_ControlsMenu(void);
extern void Controls_Cache(void);

//
// ui_demo2.c
//
extern void UI_DemosMenu(void);
extern void Demos_Cache(void);

//
// ui_cinematics.c
//
extern void UI_CinematicsMenu(void);
extern void UI_CinematicsMenu_f(void);
extern void UI_CinematicsMenu_Cache(void);

//
// ui_mods.c
//
extern void UI_ModsMenu(void);
extern void UI_ModsMenu_Cache(void);

//
// ui_advanced.c
//
extern void UI_AdvancedMenu(void);
extern void Advanced_Cache(void);

//
// ui_cdkey.c
//
extern void UI_CDKeyMenu(void);
extern void UI_CDKeyMenu_Cache(void);
extern void UI_CDKeyMenu_f(void);

//
// ui_playermodel.c
//
typedef void (*playerModelApplyCallback_t)(const char* modelValue, const char* headValue, void* userData);

extern void UI_PlayerModelMenuForCvar(const char* modelCvar, const char* headModelCvar);
extern void UI_PlayerModelMenu(void);
extern void UI_PlayerModelMenu_WithValues(const char* modelValue, const char* headValue, qboolean useTeamModel, qboolean isTeamFriendly, playerModelApplyCallback_t callback, void* userData);
extern void PlayerModel_Cache(void);

//
// ui_playersettings.c
//
extern void UI_PlayerSettingsMenu(void);
extern void PlayerSettings_Cache(void);

//
// ui_preferences.c
//
extern void UI_PreferencesMenu(void);
extern void Preferences_Cache(void);
// extern void UI_CrosshairMenu( void );

//
// ui_specifyleague.c
//
extern void UI_SpecifyLeagueMenu(void);
extern void SpecifyLeague_Cache(void);

//
// ui_specifyserver.c
//
extern void UI_SpecifyServerMenu(void);
extern void SpecifyServer_Cache(void);

//
// ui_servers2.c
//
#define MAX_FAVORITESERVERS 32

extern void UI_ArenaServersMenu(void);
extern qboolean UI_ArenaServers_IsRefreshing(void);
extern void ArenaServers_Cache(void);

//
// ui_startserver.c
//
extern void UI_StartServerMenu(qboolean multiplayer);
extern void StartServer_Cache(void);
extern void ServerOptions_Cache(void);
extern void UI_BotSelectMenu(char* bot);
extern void UI_BotSelectMenu_Cache(void);

//
// ui_serverinfo.c
//
extern void UI_ServerInfoMenu(void);
extern void ServerInfo_Cache(void);

//
// ui_video.c
//
extern void UI_GraphicsOptionsMenu(void);
extern void GraphicsOptions_Cache(void);
extern void DriverInfo_Cache(void);

//
// ui_players.c
//

//FIXME ripped from cg_local.h
typedef struct
{
	int         oldFrame;
	int         oldFrameTime;       // time when ->oldFrame was exactly on

	int         frame;
	int         frameTime;          // time when ->frame will be exactly on

	float       backlerp;

	float       yawAngle;
	qboolean    yawing;
	float       pitchAngle;
	qboolean    pitching;

	int         animationNumber;    // may include ANIM_TOGGLEBIT
	animation_t* animation;
	int         animationTime;      // time when the first frame of the animation will be exact
} lerpFrame_t;

typedef struct
{
	// model info
	qhandle_t       legsModel;
	qhandle_t       legsSkin;
	lerpFrame_t     legs;

	qhandle_t       torsoModel;
	qhandle_t       torsoSkin;
	lerpFrame_t     torso;

	qhandle_t       headModel;
	qhandle_t       headSkin;

	animation_t     animations[MAX_ANIMATIONS];

	qhandle_t       weaponModel;
	qhandle_t       barrelModel;
	qhandle_t       flashModel;
	vec3_t          flashDlightColor;
	int             muzzleFlashTime;

	// currently in use drawing parms
	vec3_t          viewAngles;
	vec3_t          moveAngles;
	weapon_t        currentWeapon;
	int             legsAnim;
	int             torsoAnim;

	// animation vars
	weapon_t        weapon;
	weapon_t        lastWeapon;
	weapon_t        pendingWeapon;
	int             weaponTimer;
	int             pendingLegsAnim;
	int             torsoAnimationTimer;

	int             pendingTorsoAnim;
	int             legsAnimationTimer;

	qboolean        chat;
	qboolean        newModel;

	qboolean        barrelSpinning;
	float           barrelAngle;
	int             barrelTime;

	int             realWeapon;

	// preview customization (UI only)
	qboolean        useCustomSkinColors;
	vec4_t          customHeadColor;
	vec4_t          customTorsoColor;
	vec4_t          customLegsColor;
	qboolean        useCustomWeaponColor;
	vec4_t          customWeaponColor;
	qboolean        useCandleWeapon;

	qboolean        useOutline;
	vec4_t          outlineColor;
	qhandle_t       outlineShader;
	qboolean        freezeActive;
	vec4_t          freezeColor;
	qhandle_t       freezeShader;

	/* shadow mark under the feet (BE new menu player preview) */
	qboolean        drawShadow;
	qhandle_t       shadowShader;
	vec4_t          shadowColor;
	qboolean        shadowStatic;   /* cg_shadows -1: not turned with the legs */

	/* BE new menu player preview: floor under the feet, so the shadow shows */
	qboolean        drawPlatform;
	/* powerup shell (quad / battle suit) over body and gun; color for the dye shaders */
	qboolean        shellActive;
	qhandle_t       shellShader;
	vec4_t          shellColor;
	/* cg_drawHitBox box around the model: edge (top/bottom) and side shaders */
	qboolean        hitBoxActive;
	qhandle_t       hitBoxEdgeShader;
	qhandle_t       hitBoxSideShader;
	vec4_t          hitBoxColor;
	/* cg_playerXray silhouette instead of the model (specXrayOccluded), colors per part */
	qboolean        xrayActive;
	qhandle_t       xrayShader;
	byte            xrayLegs[4];
	byte            xrayTorso[4];
	byte            xrayHead[4];
	byte            xrayWeapon[4];
} playerInfo_t;

void UI_DrawPlayer(float x, float y, float w, float h, playerInfo_t* pi, int time);
void UI_PlayerInfo_SetModel(playerInfo_t* pi, const char* model);
void UI_PlayerInfo_SetInfo(playerInfo_t* pi, int legsAnim, int torsoAnim, vec3_t viewAngles, vec3_t moveAngles, weapon_t weaponNum, qboolean chat);
qboolean UI_RegisterClientModelname(playerInfo_t* pi, const char* modelSkinName);

//
// ui_atoms.c
//
typedef struct
{
	int                 frametime;
	int                 realtime;
	float               cursorx;
	float               cursory;
	int                 menusp;
	menuframework_s*    activemenu;
	menuframework_s*    stack[MAX_MENUDEPTH];
	glconfig_t          glconfig;
	qboolean            debug;
	qhandle_t           whiteShader;
	qhandle_t           menuBackShader;
	qhandle_t           menuBackNoLogoShader;
	qhandle_t           charset;
	qhandle_t           charsetProp;
	qhandle_t           charsetPropGlow;
	// qhandle_t            charsetPropB; // Red can't be colored. Vanilla
	qhandle_t           charsetPropBNew; // White can be colored
	qhandle_t           cursor;
	qhandle_t           rb_on;
	qhandle_t           rb_off;

	float               scale;
	float               biasX;
	float               biasY;

	float               cursorScaleR;       // clamped 1/scale for mouse

	float               screenXmin;
	float               screenXmax;

	float               screenYmin;
	float               screenYmax;

	qboolean            demoversion;
	qboolean            firstdraw;
	int                 lastVideoCheck;

	vec4_t              themeColor;
	vec4_t              themeColor2;
	vec4_t              selectColor;
	vec4_t              bannerColor;
	vec4_t              textColor;      /* ui_textColor: BE new menu labels */
	int                 menuBgStyle;
	int                 menuBgStyleModCount;
	qboolean            engineFontAtlas;
} uiStatic_t;

qboolean UI_OSPCharHexToInt(char c, int* out);
qboolean UI_Hex16GetColor(const char* str, float* color);

extern void         UI_Init(void);
extern void         UI_Shutdown(void);
extern void         UI_KeyEvent(int key, int down);
extern void         UI_MouseEvent(int dx, int dy);
extern void         UI_Refresh(int realtime);
extern qboolean     UI_ConsoleCommand(int realTime);
extern float        UI_ClampCvar(float min, float max, float value);
extern void         UI_DrawNamedPic(float x, float y, float width, float height, const char* picname);
extern void         UI_DrawHandlePic(float x, float y, float w, float h, qhandle_t hShader);
extern void         UI_FillRect(float x, float y, float width, float height, const float* color);
extern void         UI_DrawRect(float x, float y, float width, float height, const float* color);
extern void         UI_UpdateScreen(void);
extern void         UI_LANJobsTick(void);
extern void         UI_LANJob_RequestFavouriteServer(const char* target);
extern void         UI_LANJob_CancelQueuedFavourite(void);
extern void         UI_SetColor(const float* rgba);
extern void         UI_LerpColor(vec4_t a, vec4_t b, vec4_t c, float t);
extern void         UI_DrawBannerString(int x, int y, const char* str, int style, vec4_t color);
extern float        UI_ProportionalSizeScale(int style);
extern void         UI_DrawProportionalString(int x, int y, const char* str, int style, vec4_t color);
extern void         UI_DrawProportionalString_AutoWrapped(int x, int ystart, int xmax, int ystep, const char* str, int style, vec4_t color);
extern int          UI_ProportionalStringWidth(const char* str);
extern void         UI_DrawString(int x, int y, const char* str, int style, vec4_t color);
extern void         UI_DrawStringRaw(int x, int y, const char* str, int style, vec4_t color);
extern void         UI_DrawStringServerBrowser(int x, int y, const char* str, int style, vec4_t color);
extern void         UI_DrawChar(int x, int y, int ch, int style, vec4_t color);
extern qboolean     UI_CursorInRect(int x, int y, int width, int height);
extern void         UI_AdjustFrom640(float* x, float* y, float* w, float* h);
extern void         UI_DrawTextBox(int x, int y, int width, int lines);
extern qboolean     UI_IsFullscreen(void);
extern void         UI_SetActiveMenu(uiMenuCommand_t menu);
extern void         UI_PushMenu(menuframework_s* menu);
extern void         UI_PopMenu(void);
extern void         UI_ForceMenuOff(void);
extern void         UI_DrawMenuBackground(qboolean usePrimaryPicture);
extern char*         UI_Argv(int arg);
extern char*         UI_Cvar_VariableString(const char* var_name);
extern void         UI_Refresh(int time);
extern void         UI_StartDemoLoop(void);
extern qboolean     m_entersound;
extern uiStatic_t   uis;

//
// ui_spLevel.c
//
void UI_SPLevelMenu_Cache(void);
void UI_SPLevelMenu(void);
void UI_SPLevelMenu_f(void);
void UI_SPLevelMenu_ReInit(void);

//
// ui_spArena.c
//
void UI_SPArena_Start(const char* arenaInfo);

//
// ui_spPostgame.c
//
void UI_SPPostgameMenu_Cache(void);
void UI_SPPostgameMenu_f(void);

//
// ui_spSkill.c
//
void UI_SPSkillMenu(const char* arenaInfo);
void UI_SPSkillMenu_Cache(void);

//
// ui_syscalls.c
//
void            trap_Print(const char* string);
void            trap_Error(const char* string);
int             trap_Milliseconds(void);
int             trap_RealTime(qtime_t* qtime);
void            trap_Cvar_Register(vmCvar_t* vmCvar, const char* varName, const char* defaultValue, int flags);
void            trap_Cvar_Update(vmCvar_t* vmCvar);
void            trap_Cvar_Set(const char* var_name, const char* value);
float           trap_Cvar_VariableValue(const char* var_name);
void            trap_Cvar_VariableStringBuffer(const char* var_name, char* buffer, int bufsize);
void            trap_Cvar_SetValue(const char* var_name, float value);
void            trap_Cvar_Reset(const char* name);
void            trap_Cvar_Create(const char* var_name, const char* var_value, int flags);
void            trap_Cvar_InfoStringBuffer(int bit, char* buffer, int bufsize);
int             trap_Argc(void);
void            trap_Argv(int n, char* buffer, int bufferLength);
void            trap_Cmd_ExecuteText(int exec_when, const char* text);   // don't use EXEC_NOW!
int             trap_FS_FOpenFile(const char* qpath, fileHandle_t* f, fsMode_t mode);
void            trap_FS_Read(void* buffer, int len, fileHandle_t f);
void            trap_FS_Write(const void* buffer, int len, fileHandle_t f);
void            trap_FS_FCloseFile(fileHandle_t f);
int             trap_FS_GetFileList(const char* path, const char* extension, char* listbuf, int bufsize);
int             trap_FS_Seek(fileHandle_t f, long offset, fsOrigin_t origin);
qhandle_t       trap_R_RegisterModel(const char* name);
qhandle_t       trap_R_RegisterSkin(const char* name);
qhandle_t       trap_R_RegisterShaderNoMip(const char* name);
void            trap_R_ClearScene(void);
void            trap_R_AddRefEntityToScene(const refEntity_t* re);
void            trap_R_AddPolyToScene(qhandle_t hShader, int numVerts, const polyVert_t* verts);
void            trap_R_AddLightToScene(const vec3_t org, float intensity, float r, float g, float b);
void            trap_R_RenderScene(const refdef_t* fd);
void            trap_R_SetColor(const float* rgba);
void            trap_R_DrawStretchPic(float x, float y, float w, float h, float s1, float t1, float s2, float t2, qhandle_t hShader);
void            trap_UpdateScreen(void);
int             trap_CM_LerpTag(orientation_t* tag, clipHandle_t mod, int startFrame, int endFrame, float frac, const char* tagName);
void            trap_S_StartLocalSound(sfxHandle_t sfx, int channelNum);
sfxHandle_t trap_S_RegisterSound(const char* sample, qboolean compressed);
void            trap_Key_KeynumToStringBuf(int keynum, char* buf, int buflen);
void            trap_Key_GetBindingBuf(int keynum, char* buf, int buflen);
void            trap_Key_SetBinding(int keynum, const char* binding);
qboolean        trap_Key_IsDown(int keynum);
qboolean        trap_Key_GetOverstrikeMode(void);
void            trap_Key_SetOverstrikeMode(qboolean state);
void            trap_Key_ClearStates(void);
int             trap_Key_GetCatcher(void);
void            trap_Key_SetCatcher(int catcher);
void            trap_GetClipboardData(char* buf, int bufsize);
void            trap_GetClientState(uiClientState_t* state);
void            trap_GetGlconfig(glconfig_t* glconfig);
int             trap_GetConfigString(int index, char* buff, int buffsize);
int             trap_LAN_GetServerCount(int source);
void            trap_LAN_GetServerAddressString(int source, int n, char* buf, int buflen);
void            trap_LAN_GetServerInfo(int source, int n, char* buf, int buflen);
int             trap_LAN_AddServer(int source, const char* name, const char* addr);
qboolean        trap_LAN_UpdateVisiblePings(int source);
int             trap_LAN_GetPingQueueCount(void);
void            trap_LAN_SaveCachedServers(void);
void            trap_LAN_LoadCachedServers(void);
int             trap_LAN_ServerStatus(const char* serverAddress, char* serverStatus, int maxLen);
void            trap_LAN_ClearPing(int n);
void            trap_LAN_GetPing(int n, char* buf, int buflen, int* pingtime);
void            trap_LAN_GetPingInfo(int n, char* buf, int buflen);
int             trap_MemoryRemaining(void);
void            trap_GetCDKey(char* buf, int buflen);
void            trap_SetCDKey(char* buf);

qboolean        trap_VerifyCDKey(const char* key, const char* chksum);  // bk001208 - RC4

void            trap_SetPbClStatus(int status);
void            trap_CL_UI_RankUserLogin(const char* name, const char* password);
int             trap_CL_UI_RankGetLeauges(const char* playername);
void            trap_CL_UI_RankUserCreate(const char* name, const char* password);
void            trap_CL_UI_RankUserReset(void);
void            trap_CL_UI_RankUserRequestLogout(void);

#ifndef Q3_VM
int             trap_UI_GetValue_Q3E(int cmd, char* value, int valueSize, const char* key);
int             trap_UI_RegisterFontAtlas_Q3E(int cmd, const char* faceName, int pointSize, const char* alphabet, fontAtlasInfo_t* out);
int             trap_UI_SetDescription_Q3E(int cmd, const char* name, const char* description);
int             trap_UI_DrawBlurPic_Q3E(int cmd, float x, float y, float w, float h, float s1, float t1, float s2, float t2, qhandle_t hShader, float radius, float alpha);
qboolean        UI_BlurAvailable(void);
qboolean        UI_DrawBlur(float x, float y, float w, float h, float s1, float t1, float s2, float t2, qhandle_t hShader, float radius, float alpha);
#endif

void            UI_SetCvarDescription(const char* name, const char* description);
void            UI_RegisterCvarDescriptions(void);

//
// ui_addbots.c
//
void UI_AddBots_Cache(void);
void UI_AddBotsMenu(void);

//
// ui_removebots.c
//
void UI_RemoveBots_Cache(void);
void UI_RemoveBotsMenu(void);

//
// ui_teamorders.c
//
extern void UI_TeamOrdersMenu(void);
extern void UI_TeamOrdersMenu_f(void);
extern void UI_TeamOrdersMenu_Cache(void);

//
// ui_loadconfig.c
//
void UI_LoadConfig_Cache(void);
void UI_LoadConfigMenu(void);

//
// ui_saveconfig.c
//
void UI_SaveConfigMenu_Cache(void);
void UI_SaveConfigMenu(void);

//
// ui_display.c
//
void UI_DisplayOptionsMenu_Cache(void);
void UI_DisplayOptionsMenu(void);

//
// ui_sound.c
//
void UI_SoundOptionsMenu_Cache(void);
void UI_SoundOptionsMenu(void);

//
// ui_network.c
//
void UI_NetworkOptionsMenu_Cache(void);
void UI_NetworkOptionsMenu(void);

//
// ui_gameinfo.c
//
typedef enum
{
	AWARD_ACCURACY,
	AWARD_IMPRESSIVE,
	AWARD_EXCELLENT,
	AWARD_GAUNTLET,
	AWARD_FRAGS,
	AWARD_PERFECT
} awardType_t;

const char* UI_GetArenaInfoByNumber(int num);
const char* UI_GetArenaInfoByIndex(int index);
const char* UI_GetArenaInfoByMap(const char* map);
const char* UI_GetSpecialArenaInfo(const char* tag);
int UI_GetNumArenas(void);
int UI_GetNumSPArenas(void);
int UI_GetNumSPTiers(void);

char* UI_GetBotInfoByNumber(int num);
char* UI_GetBotInfoByName(const char* name);
int UI_GetNumBots(void);

void UI_GetBestScore(int level, int* score, int* skill);
void UI_SetBestScore(int level, int score);
int UI_TierCompleted(int levelWon);
qboolean UI_ShowTierVideo(int tier);
qboolean UI_CanShowTierVideo(int tier);
int  UI_GetCurrentGame(void);
void UI_NewGame(void);
void UI_LogAwardData(int award, int data);
int UI_GetAwardLevel(int award);

void UI_SPUnlock_f(void);
void UI_SPUnlockMedals_f(void);

void UI_InitGameinfo(void);

//GRank

//
// ui_rankings.c
//
void Rankings_DrawText(void* self);
void Rankings_DrawName(void* self);
void Rankings_DrawPassword(void* self);
void Rankings_Cache(void);
void UI_RankingsMenu(void);

//
// ui_login.c
//
void Login_Cache(void);
void UI_LoginMenu(void);

//
// ui_signup.c
//
void Signup_Cache(void);
void UI_SignupMenu(void);

//
// ui_rankstatus.c
//
void RankStatus_Cache(void);
void UI_RankStatusMenu(void);

//
// ui_framesFullscreen
//
#define FRAME_L_X (ui_framesFullscreen.integer ? 0 : 0)
#define FRAME_L_Y (ui_framesFullscreen.integer ? 0 : 78)
#define FRAME_L_W (ui_framesFullscreen.integer ? 640 : 256)
#define FRAME_L_H (ui_framesFullscreen.integer ? 480 : 329)
#define FRAME_R_X (ui_framesFullscreen.integer ? 0 : 376)
#define FRAME_R_Y (ui_framesFullscreen.integer ? 0 : 76)
#define FRAME_R_W (ui_framesFullscreen.integer ? 640 : 256)
#define FRAME_R_H (ui_framesFullscreen.integer ? 480 : 334)

#define FRAME_L_X_OPTIONS (ui_framesFullscreen.integer ? 0 : 8)
#define FRAME_L_Y_OPTIONS (ui_framesFullscreen.integer ? 0 : 76)
#define FRAME_L_W_OPTIONS (ui_framesFullscreen.integer ? 640 : 256)
#define FRAME_L_H_OPTIONS (ui_framesFullscreen.integer ? 480 : 334)

#define FRAME_INGAME_X (ui_framesFullscreen.integer ? 0 : 87)   /* 320-233 */
#define FRAME_INGAME_Y (ui_framesFullscreen.integer ? 0 : 74)   /* 240-166 */
#define FRAME_INGAME_W (ui_framesFullscreen.integer ? 640 : 466)
#define FRAME_INGAME_H (ui_framesFullscreen.integer ? 480 : 332)

#define FRAME_CONFIRM_X (ui_framesFullscreen.integer ? 0 : 142)
#define FRAME_CONFIRM_Y (ui_framesFullscreen.integer ? 0 : 118)
#define FRAME_CONFIRM_W (ui_framesFullscreen.integer ? 640 : 359)
#define FRAME_CONFIRM_H (ui_framesFullscreen.integer ? 480 : 256)

//
// ui_ospdrawtools.c: optional clip for the low-level pic call (pixels)
//
void UI_OSPDrawPic(float x, float y, float w, float h, float s1, float t1, float s2, float t2, qhandle_t hShader);
void UI_SetDrawClip(float x0, float y0, float x1, float y1);
void UI_ClearDrawClip(void);

//
// be_ui: BE new menu (be_newMenu)
//
#include "../be_ui/beui_public.h"
#endif
