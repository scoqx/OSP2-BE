/*
===========================================================================
beui_connect.c - connection screen of the new menu, server errors

Until the game loads the screen is drawn here, after that by cgame with the same
panel (be_ui/shared/be_loadscreen.c). What is known about the server when the
player connects (server lists of the engine, then the getstatus answer) is shown
at once and does not change later: it goes to cgame through cvars.

Errors:
  - refused while connecting (server full, invalid password): the engine keeps
    trying; a UIKit screen with the buttons comes over the panel
  - dropped (com_errorMessage): a full screen instead of the classic error menu
===========================================================================
*/

#include "../beui_local.h"
#include "../shared/be_loadscreen.h"

int  trap_LAN_GetServerPing(int source, int n);
int  trap_RealTime(qtime_t* qtime);

#define BCN_STATUS_MS       4000      /* wait for the getstatus answer */
#define BCN_LIST_MAX        4096
#define BCN_TIPS_FILE       "ui/be_tips.txt"
#define BCN_TIPS_SIZE       12288
#define BCN_TIP_LAST        "ui_beTipLast"
#define BCN_PASSWORD_LEN    32
#define BCN_ERROR_FILE      "error.txt"

/* share of the bar before the game loads (cg_info.c goes on from 5%) */
#define BCN_P_CHALLENGE     0.01f
#define BCN_P_CONNECTION    0.02f
#define BCN_P_GAMESTATE     0.04f

static struct
{
	beLoadInfo_t info;
	qboolean     active;              /* info belongs to the current connection */
	connstate_t  lastState;
	char         statusAddr[64];      /* ip:port asked, empty: nothing */
	int          statusStart;
	int          statusDeadline;
	qboolean     drawn;               /* the connection screen of this frame is drawn */
	char         message[MAX_STRING_CHARS];
	char         step[MAX_STRING_CHARS];
	char         right[128];
	char         password[BCN_PASSWORD_LEN];
	qboolean     passwordFocus;
	char         historyAddr[MAX_ADDRESSLENGTH_BEUI];   /* seen connecting, not in the history yet */

	/* com_errorMessage screen */
	beLoadInfo_t errorInfo;
	char         errorText[2048];
	qboolean     errorRetry;
	qboolean     errorSaved;          /* written to BCN_ERROR_FILE */
} bcn;

/* too big for the QVM stack */
static char bcn_status[BIG_INFO_STRING];
static char bcn_statusInfo[BIG_INFO_STRING];

/* --------------------------------------------------------------------- */
/* primitives of the panel                                               */
/* --------------------------------------------------------------------- */

static const uikTextSize_t bcn_sizes[] = { UIK_TEXT_SMALL, UIK_TEXT_NORMAL, UIK_TEXT_LARGE };

float BEL_XMin(void)
{
	return uis.screenXmin;
}

float BEL_XMax(void)
{
	return uis.screenXmax;
}

float BEL_YMin(void)
{
	return uis.screenYmin;
}

float BEL_YMax(void)
{
	return uis.screenYmax;
}

int BEL_Milliseconds(void)
{
	return trap_Milliseconds();
}

void BEL_Panel(float x, float y, float w, float h, const float* fill, const float* border)
{
	UIK_RoundRect(UIK_RR_PANEL, x, y, w, h, fill, border);
}

void BEL_Fill(float x, float y, float w, float h, const float* color)
{
	UIK_FillRect(x, y, w, h, color);
}

void BEL_Image(qhandle_t shader, float x, float y, float w, float h, const float* color)
{
	UIK_Image(shader, x, y, w, h, color);
}

void BEL_Pill(float x, float y, float w, float h, const float* color)
{
	UIK_RoundRect(UIK_RR_PILL, x, y, w, h, color, NULL);
}

void BEL_Text(float x, float y, const char* text, belSize_t size, const float* color, int flags)
{
	UIK_Text(x, y, text, bcn_sizes[size], color, UIK_VCENTER | ((flags & BEL_RIGHT) ? UIK_ALIGN_RIGHT : 0) |
	         ((flags & BEL_SHADOW) ? UIK_SHADOW : 0));
}

float BEL_TextWidth(const char* text, belSize_t size)
{
	return UIK_TextWidth(text, bcn_sizes[size]);
}

/* --------------------------------------------------------------------- */
/* tips                                                                  */
/* --------------------------------------------------------------------- */

/* next line of the file that is a tip, NULL: none */
static const char* BCN_NextTip(const char* p, char* out, int size)
{
	int len;

	while (*p)
	{
		len = 0;
		while (*p == ' ' || *p == '\t')
		{
			p++;
		}
		while (p[len] && p[len] != '\n' && p[len] != '\r')
		{
			len++;
		}
		if (len && !(p[0] == '/' && p[1] == '/'))
		{
			if (out)
			{
				Q_strncpyz(out, p, len + 1 < size ? len + 1 : size);
			}
			return p + len;
		}
		p += len;
		while (*p == '\n' || *p == '\r')
		{
			p++;
		}
	}
	return NULL;
}

/* a tip for the next loading, not the same as the last time */
static void BCN_PickTip(void)
{
	static char  text[BCN_TIPS_SIZE];
	char         tip[BEL_TIP_SIZE];
	fileHandle_t f;
	const char*  p;
	int          len;
	int          count;
	int          last;
	int          n;

	len = trap_FS_FOpenFile(BCN_TIPS_FILE, &f, FS_READ);
	if (!f)
	{
		return;
	}
	if (len > (int)sizeof(text) - 1)
	{
		len = sizeof(text) - 1;
	}
	if (len > 0)
	{
		trap_FS_Read(text, len, f);
	}
	text[len > 0 ? len : 0] = 0;
	trap_FS_FCloseFile(f);

	count = 0;
	for (p = BCN_NextTip(text, NULL, 0); p; p = BCN_NextTip(p, NULL, 0))
	{
		count++;
	}
	if (!count)
	{
		return;
	}

	/* the moment the player connects is random enough */
	n = (trap_Milliseconds() & 0x7fffffff) % count;
	last = (int)trap_Cvar_VariableValue(BCN_TIP_LAST) - 1;
	if (n == last)
	{
		n = (n + 1) % count;
	}
	trap_Cvar_SetValue(BCN_TIP_LAST, n + 1);

	p = text;
	tip[0] = 0;
	while (p && n-- >= 0)
	{
		p = BCN_NextTip(p, tip, sizeof(tip));
	}
	trap_Cvar_Set(BEL_CVAR_TIP, tip);
}

/* --------------------------------------------------------------------- */
/* server                                                                */
/* --------------------------------------------------------------------- */

static void BCN_Theme(beLoadInfo_t* li)
{
	VectorCopy(uis.themeColor2, li->accent);
	VectorCopy(uis.themeColor, li->title);
	VectorCopy(uis.textColor, li->text);
	BEUI_TeamBase(1, li->teamRed);
	BEUI_TeamBase(2, li->teamBlue);
}

/* theme colors for cgame (loading screen, demo player): accent title text selection */
void BEUI_PublishTheme(void)
{
	char accent[7];
	char title[7];
	char text[7];
	char select[7];

	BEUI_HexFromVec(uis.themeColor2, accent);
	BEUI_HexFromVec(uis.themeColor, title);
	BEUI_HexFromVec(uis.textColor, text);
	BEUI_HexFromVec(uis.selectColor, select);
	trap_Cvar_Set(BEL_CVAR_THEME, va("%s %s %s %s", accent, title, text, select));
}

static void BCN_Publish(void)
{
	static char buf[BEL_PACK_SIZE];

	BE_LoadPack(&bcn.info, buf, sizeof(buf));
	trap_Cvar_Set(BEL_CVAR_SERVER, buf);
	trap_Cvar_Set(BEL_CVAR_PLAYERS, bcn.info.names);
}

static void BCN_Clear(void)
{
	memset(&bcn.info, 0, sizeof(bcn.info));
	bcn.active = qfalse;
	bcn.statusAddr[0] = 0;
	bcn.historyAddr[0] = 0;
	trap_Cvar_Set(BEL_CVAR_SERVER, "");
	trap_Cvar_Set(BEL_CVAR_PLAYERS, "");
	trap_Cvar_Set(BEL_CVAR_TIP, "");
}

static void BCN_SetMap(beLoadInfo_t* li, const char* map)
{
	const char* arena;

	Q_strncpyz(li->map, map, sizeof(li->map));
	Q_CleanStr(li->map);
	Q_strlwr(li->map);
	li->mapTitle[0] = 0;
	arena = li->map[0] ? UI_GetArenaInfoByMap(li->map) : NULL;
	if (arena)
	{
		Q_strncpyz(li->mapTitle, Info_ValueForKey(arena, "longname"), sizeof(li->mapTitle));
		Q_CleanStr(li->mapTitle);
	}
}

/* server lists of the engine, without asking anybody */
static void BCN_FromLists(beLoadInfo_t* li, const char* ip)
{
	static const int sources[] = { AS_FAVORITES, AS_LOCAL, AS_GLOBAL };
	char             adr[64];
	beuiServer_t     s;
	int              k;
	int              i;
	int              n;

	for (k = 0; k < ARRAY_LEN(sources); k++)
	{
		n = trap_LAN_GetServerCount(sources[k]);
		if (n > BCN_LIST_MAX)
		{
			n = BCN_LIST_MAX;
		}
		for (i = 0; i < n; i++)
		{
			trap_LAN_GetServerAddressString(sources[k], i, adr, sizeof(adr));
			if (Q_stricmp(adr, ip))
			{
				continue;
			}
			if (trap_LAN_GetServerPing(sources[k], i) <= 0)
			{
				break;   /* listed, but never answered */
			}
			BEUI_SL_ReadInfo(sources[k], i, &s);
			if (s.name[0] && !li->host[0])
			{
				Q_strncpyz(li->host, s.name, sizeof(li->host));
			}
			if (s.map[0])
			{
				BCN_SetMap(li, s.map);
			}
			Q_strncpyz(li->mod, s.game, sizeof(li->mod));
			li->gametype = s.gametype;
			li->players = s.clients;
			li->maxPlayers = s.maxClients;
			li->ping = s.ping;
			li->needPass = s.needPass;
			return;
		}
	}
}

static void BCN_StatusInt(const char* key, int* out)
{
	const char* v = Info_ValueForKey(bcn_statusInfo, key);

	if (v[0])
	{
		*out = atoi(v);
	}
}

/* n is in a list of numbers separated by spaces */
static qboolean BCN_InList(const char* list, int n)
{
	while (*list)
	{
		while (*list == ' ')
		{
			list++;
		}
		if (*list && atoi(list) == n)
		{
			return qtrue;
		}
		while (*list && *list != ' ')
		{
			list++;
		}
	}
	return qfalse;
}

/* \key\value...\\<score> <ping> "<name>"\... (see beui_servers.c) */
static void BCN_ParseStatus(beLoadInfo_t* li, const char* status)
{
	const char* p = status;
	const char* v;
	const char* end;
	const char* q;
	const char* red;
	char        name[64];
	char        redList[128];
	char        blue[128];
	int         count;
	int         len;
	int         i;

	while (*p == '\\' && p[1] && p[1] != '\\')
	{
		p = strchr(p + 1, '\\');
		if (!p || !(p = strchr(p + 1, '\\')))
		{
			p = status + strlen(status);
			break;
		}
	}
	len = (int)(p - status);
	if (len >= (int)sizeof(bcn_statusInfo))
	{
		len = sizeof(bcn_statusInfo) - 1;
	}
	memcpy(bcn_statusInfo, status, len);
	bcn_statusInfo[len] = 0;

	v = Info_ValueForKey(bcn_statusInfo, "sv_hostname");
	if (v[0])
	{
		Q_strncpyz(li->host, v, sizeof(li->host));
	}
	v = Info_ValueForKey(bcn_statusInfo, "mapname");
	if (v[0])
	{
		Q_strncpyz(name, v, sizeof(name));
		BCN_SetMap(li, name);
	}
	v = Info_ValueForKey(bcn_statusInfo, "gamename");
	if (v[0])
	{
		Q_strncpyz(li->mod, v, sizeof(li->mod));
	}
	BCN_StatusInt("g_gametype", &li->gametype);
	BCN_StatusInt("timelimit", &li->timelimit);
	BCN_StatusInt("fraglimit", &li->fraglimit);
	BCN_StatusInt("capturelimit", &li->capturelimit);
	BCN_StatusInt("sv_maxclients", &li->maxPlayers);
	v = Info_ValueForKey(bcn_statusInfo, "g_needpass");
	if (v[0])
	{
		li->needPass = atoi(v) ? qtrue : qfalse;
	}

	/* teams: numbers of the players of this answer, from 1 (as beui_servers.c reads them) */
	red = Info_ValueForKey(bcn_statusInfo, "Players_Red");
	Q_strncpyz(blue, Info_ValueForKey(bcn_statusInfo, "Players_Blue"), sizeof(blue));
	Q_strncpyz(redList, red, sizeof(redList));
	li->teams = (li->gametype >= GT_TEAM && (redList[0] || blue[0])) ? qtrue : qfalse;
	BCN_StatusInt("Score_Red", &li->scoreRed);
	BCN_StatusInt("Score_Blue", &li->scoreBlue);

	li->names[0] = 0;
	count = 0;
	if (p[0] == '\\' && p[1] == '\\')
	{
		p += 2;
		while (*p)
		{
			end = strchr(p, '\\');
			if (!end)
			{
				end = p + strlen(p);
			}
			q = strchr(p, '"');
			if (q && q < end)
			{
				q++;
				for (i = 0; q + i < end && q[i] != '"' && i < (int)sizeof(name) - 1; i++)
				{
					name[i] = q[i];
				}
				name[i] = 0;
				count++;
				BE_LoadAddName(li, name, !li->teams ? BEL_TEAM_NONE : BCN_InList(redList, count) ? BEL_TEAM_RED :
				               BCN_InList(blue, count) ? BEL_TEAM_BLUE : BEL_TEAM_NONE);
			}
			if (!*end)
			{
				break;
			}
			p = end + 1;
		}
	}
	li->players = count;
}

/* a new connection begins */
static void BCN_Begin(const char* servername)
{
	char ip[64];

	BCN_PickTip();
	BEUI_PublishTheme();
	BE_LoadInit(&bcn.info);
	Q_strncpyz(bcn.info.addr, servername, sizeof(bcn.info.addr));
	bcn.info.startTime = trap_Milliseconds();
	trap_Cvar_VariableStringBuffer(BEL_CVAR_TIP, bcn.info.tip, sizeof(bcn.info.tip));
	bcn.active = qtrue;
	bcn.password[0] = 0;
	bcn.passwordFocus = qtrue;
	bcn.statusAddr[0] = 0;

	if (!Q_stricmp(servername, "localhost"))
	{
		/* cgame fills everything */
		bcn.info.addr[0] = 0;
		Q_strncpyz(bcn.info.host, "Local game", sizeof(bcn.info.host));
		return;
	}

	/* a name that is not known yet would make the game wait for DNS */
	if (BEUI_FavDns_Get(servername, ip, sizeof(ip)))
	{
		BCN_FromLists(&bcn.info, ip);
		/* a free slot of the engine for this address, then getstatus is sent */
		trap_LAN_ServerStatus(NULL, NULL, 0);
		trap_LAN_ServerStatus(ip, bcn_status, sizeof(bcn_status));
		Q_strncpyz(bcn.statusAddr, ip, sizeof(bcn.statusAddr));
		bcn.statusStart = trap_Milliseconds();
		bcn.statusDeadline = bcn.statusStart + BCN_STATUS_MS;
	}
	BCN_Publish();
}

static void BCN_StatusFrame(void)
{
	int now;

	if (!bcn.statusAddr[0])
	{
		return;
	}
	now = trap_Milliseconds();
	if (now > bcn.statusDeadline)
	{
		bcn.statusAddr[0] = 0;
		return;
	}
	if (trap_LAN_ServerStatus(bcn.statusAddr, bcn_status, sizeof(bcn_status)))
	{
		bcn.statusAddr[0] = 0;
		BCN_ParseStatus(&bcn.info, bcn_status);
		if (bcn.info.ping <= 0)
		{
			bcn.info.ping = now - bcn.statusStart;
		}
		BCN_Publish();
	}
}

/* the ui was restarted in the middle (downloads with another mod): take the server back */
static void BCN_Restore(const char* servername)
{
	static char buf[BEL_PACK_SIZE];

	BE_LoadInit(&bcn.info);
	trap_Cvar_VariableStringBuffer(BEL_CVAR_SERVER, buf, sizeof(buf));
	BE_LoadUnpack(&bcn.info, buf);
	trap_Cvar_VariableStringBuffer(BEL_CVAR_PLAYERS, bcn.info.names, sizeof(bcn.info.names));
	if (!bcn.info.addr[0] && Q_stricmp(servername, "localhost"))
	{
		Q_strncpyz(bcn.info.host, servername, sizeof(bcn.info.host));
	}
	trap_Cvar_VariableStringBuffer(BEL_CVAR_TIP, bcn.info.tip, sizeof(bcn.info.tip));
	bcn.active = qtrue;
}

/* the ui starts while connected: cgame will need a tip and the colors */
void BEUI_ConnectInit(void)
{
	uiClientState_t cs;
	char            tip[8];

	memset(&bcn, 0, sizeof(bcn));
	trap_GetClientState(&cs);
	if (cs.connState < CA_CONNECTED)
	{
		return;
	}
	BEUI_PublishTheme();
	trap_Cvar_VariableStringBuffer(BEL_CVAR_TIP, tip, sizeof(tip));
	if (!tip[0])
	{
		BCN_PickTip();
	}
}

/* the main menu opens: no connection any more */
void BEUI_ConnectClear(void)
{
	BCN_Clear();
}

/* --------------------------------------------------------------------- */
/* connection screen                                                     */
/* --------------------------------------------------------------------- */

static void BCN_Size(char* buf, int size, int bytes)
{
	if (bytes >= 1024 * 1024)
	{
		Com_sprintf(buf, size, "%d.%d MB", bytes / (1024 * 1024), (bytes % (1024 * 1024)) / 104858);
	}
	else
	{
		Com_sprintf(buf, size, "%d KB", bytes / 1024);
	}
}

static void BCN_Download(const char* name)
{
	char total[32];
	char done[32];
	char rateText[32];
	int  size = (int)trap_Cvar_VariableValue("cl_downloadSize");
	int  count = (int)trap_Cvar_VariableValue("cl_downloadCount");
	int  start = (int)trap_Cvar_VariableValue("cl_downloadTime");
	int  sec = (uis.realtime - start) / 1000;
	int  rate = (start && sec > 0) ? count / sec : 0;

	bcn.info.stage = "DOWNLOADING";
	Com_sprintf(bcn.step, sizeof(bcn.step), "%s", name);
	BCN_Size(done, sizeof(done), count);
	bcn.right[0] = 0;
	bcn.info.progress = 0.0f;
	if (size > 0)
	{
		BCN_Size(total, sizeof(total), size);
		bcn.info.progress = Com_Clamp(0.0f, 1.0f, (float)count / (float)size);
		Com_sprintf(bcn.right, sizeof(bcn.right), "%s / %s", done, total);
	}
	else
	{
		Q_strncpyz(bcn.right, done, sizeof(bcn.right));
	}
	if (rate > 0)
	{
		BCN_Size(rateText, sizeof(rateText), rate);
		Q_strcat(bcn.right, sizeof(bcn.right), va("   %s/s", rateText));
		if (size > count)
		{
			int left = (size - count) / rate;

			Q_strcat(bcn.right, sizeof(bcn.right),
			         left >= 60 ? va("   %d min %d sec left", left / 60, left % 60) : va("   %d sec left", left));
		}
	}
	if (size > 0)
	{
		Q_strcat(bcn.right, sizeof(bcn.right), va("   %d%%", (int)(bcn.info.progress * 100.0f)));
	}
	bcn.info.right = bcn.right;
}

static void BCN_DrawDarken(void)
{
	vec4_t c;

	if (ui_menuDarken.value <= 0.0f)
	{
		return;
	}
	Vector4Set(c, 0.0f, 0.0f, 0.0f, ui_menuDarken.value > 1.0f ? 1.0f : ui_menuDarken.value);
	trap_R_SetColor(c);
	trap_R_DrawStretchPic(0, 0, (float)uis.glconfig.vidWidth, (float)uis.glconfig.vidHeight, 0, 0, 1, 1, uis.whiteShader);
	trap_R_SetColor(NULL);
}

/* the menu picture, cgame goes on with the same */
static void BCN_DrawBackground(void)
{
	float     w = (float)uis.glconfig.vidWidth;
	float     h = (float)uis.glconfig.vidHeight;
	qhandle_t detail;

	trap_R_SetColor(NULL);
	UI_DrawMenuBackground(qtrue);
	/* second layer, the same as on the cgame loading screen */
	detail = trap_R_RegisterShaderNoMip("gfx/be_ui/loadoverlay");
	if (detail)
	{
		trap_R_DrawStretchPic(0, 0, w, h, 0, 0, 1, 1, detail);
	}
	BCN_DrawDarken();

	if (be_infoDetail.integer)
	{
		detail = trap_R_RegisterShaderNoMip("levelShotDetail");
		if (detail && be_infoDetail.integer == 2)
		{
			trap_R_DrawStretchPic(0, 0, w, h, 0, 0, 1, 1, detail);
		}
		else if (detail)
		{
			trap_R_DrawStretchPic(0, 0, w, h, 0, 0, 2.5f, 2, detail);
		}
	}
}

static void BCN_OpenRefused(void);
static qboolean BCN_RefusedOpen(void);

void BEUI_ConnectDraw(qboolean overlay)
{
	uiClientState_t cs;
	char            download[MAX_QPATH];
	beLoadInfo_t*   li = &bcn.info;
	int             len;

	trap_GetClientState(&cs);

	/*
	History: a server is written once it lets us in (CONNECTING / CHALLENGING, then
	CONNECTED or later with the same name). Demos start at CONNECTED with the demo
	name, the local game is "localhost": neither gets in.
	*/
	if (cs.connState >= CA_CONNECTING && cs.connState < CA_CONNECTED)
	{
		Q_strncpyz(bcn.historyAddr, cs.servername, sizeof(bcn.historyAddr));
	}
	else if (cs.connState >= CA_CONNECTED && bcn.historyAddr[0])
	{
		if (!Q_stricmp(bcn.historyAddr, cs.servername))
		{
			BEUI_SL_AddHistory(cs.servername);
		}
		bcn.historyAddr[0] = 0;
	}

	/* connected after all */
	if (cs.connState >= CA_CONNECTED && BCN_RefusedOpen())
	{
		UI_ForceMenuOff();
	}
	bcn.drawn = qtrue;
	if (overlay || cs.connState >= CA_LOADING)
	{
		return;   /* all of it is drawn by cgame */
	}

	UI_VideoCheck(trap_Milliseconds());
	UI_UpdateCvars();
	UI_InitThemeColors();
	UIK_ThemeUpdate();

	/* CONNECTING after a later state, or another server */
	if (cs.connState < CA_CONNECTED)
	{
		char* addr = !Q_stricmp(cs.servername, "localhost") ? "" : cs.servername;

		if (!bcn.active || bcn.lastState >= CA_CONNECTED ||
		        Q_stricmpn(li->addr, addr, sizeof(li->addr) - 1))
		{
			BCN_Begin(cs.servername);
		}
	}
	else if (!bcn.active)
	{
		BCN_Restore(cs.servername);
	}
	bcn.lastState = cs.connState;

	BCN_StatusFrame();
	BCN_Theme(li);

	bcn.message[0] = 0;
	if (cs.connState < CA_CONNECTED)
	{
		Q_strncpyz(bcn.message, cs.messageString, sizeof(bcn.message));
		len = strlen(bcn.message);
		while (len > 0 && (bcn.message[len - 1] <= ' '))
		{
			bcn.message[--len] = 0;
		}
	}

	li->right = NULL;
	li->message = NULL;
	li->stage = "CONNECTING";
	li->progress = 0.0f;
	bcn.step[0] = 0;
	switch (cs.connState)
	{
		case CA_CONNECTING:
			li->progress = BCN_P_CHALLENGE;
			Com_sprintf(bcn.step, sizeof(bcn.step), "Awaiting challenge... %d", cs.connectPacketCount);
			break;
		case CA_CHALLENGING:
			li->progress = BCN_P_CONNECTION;
			Com_sprintf(bcn.step, sizeof(bcn.step), "Awaiting connection... %d", cs.connectPacketCount);
			break;
		case CA_CONNECTED:
			trap_Cvar_VariableStringBuffer("cl_downloadName", download, sizeof(download));
			if (download[0])
			{
				BCN_Download(download);
			}
			else
			{
				li->progress = BCN_P_GAMESTATE;
				Q_strncpyz(bcn.step, "Awaiting gamestate...", sizeof(bcn.step));
			}
			break;
		default:
			break;
	}
	if (bcn.message[0])
	{
		li->message = bcn.message;
		li->stage = "CONNECTION REFUSED";
		Com_sprintf(bcn.step, sizeof(bcn.step), "Trying again... %d", cs.connectPacketCount);
	}
	li->step = bcn.step;

	BCN_DrawBackground();
	BE_LoadScreenDraw(li, 1.0f);

	if (bcn.message[0] && !BCN_RefusedOpen())
	{
		BCN_OpenRefused();
	}
	else if (!bcn.message[0] && BCN_RefusedOpen())
	{
		UI_ForceMenuOff();
	}
}

/*
While the refused screen has the keys the engine refreshes the ui twice a frame:
before the connection screen, which would cover it, and after. Only the second
one counts, the first one would also take the input.
*/
qboolean BEUI_ConnectSkipRefresh(void)
{
	if (!BCN_RefusedOpen())
	{
		return qfalse;
	}
	if (bcn.drawn)
	{
		bcn.drawn = qfalse;
		return qfalse;
	}
	return qtrue;
}

/* --------------------------------------------------------------------- */
/* refused: buttons over the panel                                       */
/* --------------------------------------------------------------------- */

#define BCN_BTN_W   88.0f
#define BCN_BTN_GAP 8.0f

static void BCN_ButtonRect(const beLoadInfo_t* li, uikRect_t* r)
{
	beLoadRect_t p;

	BE_LoadButtonsRect(li, &p);
	r->x = p.x;
	r->y = p.y;
	r->w = BCN_BTN_W;
	r->h = p.h;
}

static void BCN_Reconnect(void)
{
	bcn.active = qfalse;   /* a new connection for BEUI_ConnectDraw */
	UI_ForceMenuOff();
	trap_Cmd_ExecuteText(EXEC_APPEND, "reconnect\n");
}

static void BCN_Disconnect(void)
{
	UI_ForceMenuOff();
	trap_Cmd_ExecuteText(EXEC_APPEND, "disconnect\n");
}

static qboolean BCN_WantsPassword(void)
{
	return Q_stristr(bcn.message, "password") ? qtrue : qfalse;
}

static void BCN_RefusedInit(void)
{
	bcn.passwordFocus = qtrue;
}

static void BCN_RefusedDraw(void)
{
	uikRect_t r;
	qboolean  password;
	qboolean  enter;

	if (!bcn.message[0])
	{
		return;
	}
	password = BCN_WantsPassword();
	BCN_ButtonRect(&bcn.info, &r);
	if (password)
	{
		uikId_t id = UIK_Id("password");

		if (bcn.passwordFocus)
		{
			bcn.passwordFocus = qfalse;
			UIK_SetFocus(id);
		}
		enter = (UIK_HasFocus(id) && (UIK_KeyPressed(K_ENTER) || UIK_KeyPressed(K_KP_ENTER))) ? qtrue : qfalse;
		r.w = 112.0f;
		UIK_TextField("password", bcn.password, sizeof(bcn.password), &r, "Password");
		r.x += r.w + BCN_BTN_GAP;
		r.w = BCN_BTN_W;
		if (UIK_Button("CONNECT", &r, UIK_TEXT_NORMAL) || enter)
		{
			trap_Cvar_Set("password", bcn.password);
			BCN_Reconnect();
			return;
		}
	}
	else if (UIK_Button("RETRY", &r, UIK_TEXT_NORMAL))
	{
		BCN_Reconnect();
		return;
	}
	r.x += r.w + BCN_BTN_GAP;
	if (UIK_Button("BACK", &r, UIK_TEXT_NORMAL))
	{
		BCN_Disconnect();
	}
}

static qboolean BCN_RefusedKey(int key, qboolean down)
{
	if (key == K_ESCAPE)
	{
		if (down)
		{
			BCN_Disconnect();
		}
		return qtrue;
	}
	return qfalse;
}

static const uikScreen_t bcn_refusedScreen =
{
	"refused",
	BCN_RefusedInit,
	BCN_RefusedDraw,
	NULL,
	BCN_RefusedKey,
	0
};

static qboolean BCN_RefusedOpen(void)
{
	return (UIK_ActiveScreen() == &bcn_refusedScreen && (trap_Key_GetCatcher() & KEYCATCH_UI)) ? qtrue : qfalse;
}

static void BCN_OpenRefused(void)
{
	uis.cursorx = 320.0f;
	uis.cursory = 300.0f;
	/* the console may be open */
	trap_Key_SetCatcher(trap_Key_GetCatcher() | KEYCATCH_UI);
	UIK_PushScreen(&bcn_refusedScreen, qtrue);
}

/* --------------------------------------------------------------------- */
/* com_errorMessage                                                      */
/* --------------------------------------------------------------------- */

static void BCN_ErrorBack(void)
{
	trap_Cvar_Set("com_errorMessage", "");
	UI_MainMenu();
}

/* the error as it is shown, with the time and the server, to send to somebody */
static void BCN_ErrorWrite(void)
{
	static char  buf[4096];
	static char  clean[sizeof(bcn.errorText)];
	char         version[MAX_CVAR_VALUE_STRING];
	char         game[MAX_CVAR_VALUE_STRING];
	qtime_t      t;
	fileHandle_t f;

	trap_RealTime(&t);
	trap_Cvar_VariableStringBuffer("version", version, sizeof(version));
	trap_Cvar_VariableStringBuffer("fs_game", game, sizeof(game));
	Q_strncpyz(clean, bcn.errorText, sizeof(clean));
	Q_CleanStr(clean);

	Com_sprintf(buf, sizeof(buf),
	            "%s\r\n\r\n"
	            "Time:    %04d-%02d-%02d %02d:%02d:%02d\r\n"
	            "Server:  %s\r\n"
	            "Map:     %s\r\n"
	            "Game:    %s\r\n"
	            "OSP2-BE: %s\r\n"
	            "Version: %s\r\n",
	            clean,
	            t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec,
	            bcn.errorInfo.addr[0] ? bcn.errorInfo.addr : "-",
	            bcn.errorInfo.map[0] ? bcn.errorInfo.map : "-",
	            game[0] ? game : "baseq3",
	            XSTRINGIFY(OSP_VERSION),
	            version);

	trap_FS_FOpenFile(BCN_ERROR_FILE, &f, FS_WRITE);
	if (!f)
	{
		Com_Printf("^1Could not write %s\n", BCN_ERROR_FILE);
		return;
	}
	trap_FS_Write(buf, strlen(buf), f);
	trap_FS_FCloseFile(f);
	bcn.errorSaved = qtrue;
	Com_Printf("The error is written to %s/%s\n", game[0] ? game : "baseq3", BCN_ERROR_FILE);
}

static void BCN_ErrorDraw(void)
{
	uikRect_t    r;
	beLoadRect_t area;
	const char*  label;
	float        right;
	float        startX;

	BCN_Theme(&bcn.errorInfo);
	BE_LoadScreenDraw(&bcn.errorInfo, 1.0f);

	BE_LoadButtonsRect(&bcn.errorInfo, &area);
	right = area.x + area.w;
	BCN_ButtonRect(&bcn.errorInfo, &r);
	startX = r.x;
	if (bcn.errorRetry)
	{
		if (UIK_Button("RETRY", &r, UIK_TEXT_NORMAL))
		{
			trap_Cvar_Set("com_errorMessage", "");
			trap_Cmd_ExecuteText(EXEC_APPEND, "reconnect\n");
			return;
		}
		r.x += r.w + BCN_BTN_GAP;
	}
	if (UIK_Button("BACK", &r, UIK_TEXT_NORMAL))
	{
		BCN_ErrorBack();
		return;
	}
	r.x += r.w + BCN_BTN_GAP;
	label = bcn.errorSaved ? "SAVED TO " BCN_ERROR_FILE : "WRITE ERROR TO " BCN_ERROR_FILE;
	r.w = UIK_TextWidth(label, UIK_TEXT_NORMAL) + 24.0f;
	if (r.x + r.w > right)
	{
		/* a narrow panel (map column, RETRY): a short label, else a row above */
		label = bcn.errorSaved ? "SAVED" : "SAVE " BCN_ERROR_FILE;
		r.w = UIK_TextWidth(label, UIK_TEXT_NORMAL) + 24.0f;
		if (r.x + r.w > right)
		{
			r.x = startX;
			r.y -= r.h + BCN_BTN_GAP;
			if (r.x + r.w > right)
			{
				r.w = right - r.x;
			}
		}
	}
	if (UIK_Button(label, &r, UIK_TEXT_NORMAL))
	{
		BCN_ErrorWrite();
	}
}

static qboolean BCN_ErrorKey(int key, qboolean down)
{
	/* Enter on a button chosen with the keyboard is the button's */
	if (key == K_ESCAPE || ((key == K_ENTER || key == K_KP_ENTER) && !UIK_NavActive()))
	{
		if (down)
		{
			trap_S_StartLocalSound(menu_out_sound, CHAN_LOCAL_SOUND);
			BCN_ErrorBack();
		}
		return qtrue;
	}
	return qfalse;
}

static const uikScreen_t bcn_errorScreen =
{
	"error",
	NULL,
	BCN_ErrorDraw,
	NULL,
	BCN_ErrorKey,
	UIK_SCR_FULLSCREEN | UIK_SCR_SHOWLOGO
};

void BEUI_OpenError(const char* message)
{
	uiClientState_t cs;
	beLoadInfo_t*   li = &bcn.errorInfo;
	char            args[MAX_CVAR_VALUE_STRING];
	char            ip[64];
	qboolean        dropped;

	BCN_Clear();
	BE_LoadInit(li);
	Q_strncpyz(bcn.errorText, message, sizeof(bcn.errorText));
	li->message = bcn.errorText;
	bcn.errorSaved = qfalse;

	dropped = (Q_stristr(message, "disconnect") || Q_stristr(message, "timed out") ||
	           Q_stristr(message, "kicked") || Q_stristr(message, "banned")) ? qtrue : qfalse;
	li->stage = dropped ? "DISCONNECTED" : "ERROR";

	/* the server this came from; a local game has nothing to reconnect to */
	trap_GetClientState(&cs);
	trap_Cvar_VariableStringBuffer("cl_reconnectArgs", args, sizeof(args));
	bcn.errorRetry = (cs.servername[0] && args[0] && Q_stricmp(cs.servername, "localhost") &&
	                  Q_stricmp(args, "localhost")) ? qtrue : qfalse;
	if (bcn.errorRetry)
	{
		Q_strncpyz(li->addr, cs.servername, sizeof(li->addr));
		if (BEUI_FavDns_Get(cs.servername, ip, sizeof(ip)))
		{
			BCN_FromLists(li, ip);
		}
	}

	trap_Key_SetCatcher(KEYCATCH_UI);
	UIK_PushScreen(&bcn_errorScreen, qtrue);
}
