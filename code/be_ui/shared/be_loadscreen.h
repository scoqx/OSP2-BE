/*
===========================================================================
be_loadscreen.h - connection / loading screen of the BE new menu

The same screen is drawn by ui (until the game starts to load, and for errors)
and by cgame (loading, fade into the game). be_loadscreen.c is compiled into
both; the BEL_* primitives are in beui_connect.c (ui) and cg_loadscreen.c (cgame).

What is known about the server when the player connects goes to cgame through
cvars: the ui VM is restarted between the two.
===========================================================================
*/

#ifndef BE_LOADSCREEN_H
#define BE_LOADSCREEN_H

/* not archived, written by ui, cleared by cgame when the game has started */
#define BEL_CVAR_SERVER   "ui_beConn"          /* BE_LoadPack */
#define BEL_CVAR_PLAYERS  "ui_beConnPlayers"   /* BEL_TEAM_* and the name, tab separated */
#define BEL_CVAR_TIP      "ui_beTip"
#define BEL_CVAR_THEME    "ui_beConnTheme"     /* rrggbb x4: accent title text selection */

#define BEL_NAMES_SIZE    768
#define BEL_PACK_SIZE     768
#define BEL_TIP_SIZE      256

typedef struct
{
	/* server; -1 / "" : not known */
	char        addr[64];
	char        host[96];
	char        map[64];
	char        mapTitle[96];
	char        mod[32];
	int         gametype;
	int         timelimit;
	int         fraglimit;
	int         capturelimit;
	int         players;
	int         maxPlayers;
	int         ping;
	qboolean    teams;                 /* the server told who is in which team (Players_Red / Players_Blue) */
	int         scoreRed;              /* -1: not known */
	int         scoreBlue;
	qboolean    needPass;
	qboolean    cheatsEnabled;         /* from the server systeminfo when loading the map */
	int         startTime;             /* trap_Milliseconds when the connection began, 0 - none */
	char        names[BEL_NAMES_SIZE];

	char        tip[BEL_TIP_SIZE];

	/* state */
	const char* stage;
	const char* step;
	const char* message;               /* error: shown instead of the table and the bar */
	float       progress;              /* 0..1, < 0: no bar */
	const char* right;                 /* right end of the step line, NULL: percent and time */

	vec3_t      accent;
	vec3_t      title;
	vec3_t      text;
	vec3_t      teamRed;               /* cg_redTeamColor / cg_blueTeamColor, each VM reads them itself */
	vec3_t      teamBlue;
} beLoadInfo_t;

typedef struct
{
	float x, y, w, h;
} beLoadRect_t;

typedef enum
{
	BEL_SMALL,     /* 6x9 */
	BEL_NORMAL,    /* 7x11 */
	BEL_LARGE      /* 9x13 */
} belSize_t;

/* text flags */
#define BEL_LEFT    0
#define BEL_RIGHT   1
#define BEL_SHADOW  2

/* primitives of the VM: 640x480 scaled evenly, edges of the real screen */
float       BEL_XMin(void);
float       BEL_XMax(void);
float       BEL_YMin(void);
float       BEL_YMax(void);
void        BEL_Panel(float x, float y, float w, float h, const float* fill, const float* border);   /* border may be NULL */
void        BEL_Fill(float x, float y, float w, float h, const float* color);
void        BEL_Image(qhandle_t shader, float x, float y, float w, float h, const float* color);
void        BEL_Pill(float x, float y, float w, float h, const float* color);
/* y: vertical center */
void        BEL_Text(float x, float y, const char* text, belSize_t size, const float* color, int flags);
float       BEL_TextWidth(const char* text, belSize_t size);
int         BEL_Milliseconds(void);

void        BE_LoadInit(beLoadInfo_t* li);
void        BE_LoadPack(const beLoadInfo_t* li, char* buf, int size);
void        BE_LoadUnpack(beLoadInfo_t* li, const char* buf);
void        BE_LoadTheme(beLoadInfo_t* li, const char* str);
/* "rrggbb" into out (kept when it is not a color); returns the text after it and a space */
const char* BE_ParseHexColor(const char* str, vec3_t out);
/* name without tabs is added to the list */
/* team of a name in li->names: its first character */
#define BEL_TEAM_NONE  '0'
#define BEL_TEAM_RED   '1'
#define BEL_TEAM_BLUE  '2'
void        BE_LoadAddName(beLoadInfo_t* li, const char* name, char team);
const char* BE_LoadGametype(int gametype);

/*
Team colors of the menu and the game from the player's team color, the hue kept:
text at full brightness and toward white (readable), bg a darker tint of alpha
bgAlpha. Black has no hue: gray text, dark bg.
*/
void        BE_TeamColorsFrom(const float* base, float bgAlpha, vec4_t text, vec4_t bg);

void        BE_LoadPanelRect(beLoadRect_t* r);
void        BE_LoadButtonsRect(const beLoadInfo_t* li, beLoadRect_t* r);   /* row for the buttons of an error */
void        BE_LoadScreenDraw(const beLoadInfo_t* li, float alpha);

#endif
