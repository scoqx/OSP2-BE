/*
===========================================================================
beui_srvstatus.c - serverstatus answer of one server: players and teams

Shared by the server browser (side panel) and the favourite cards of the
main menu (players window): parse the getstatus answer, draw the players
as the team columns of the demo card.
===========================================================================
*/

#include "../beui_local.h"

/*
Players_Red / Players_Blue: space separated numbers of the players in the
order of the player list of this same answer, counted from 1.
Score_Red / Score_Blue: team scores.
*/
static void BSS_ParseTeams(beuiSrvStatus_t* st, const char* status, int infoLen)
{
	static char info[BIG_INFO_STRING];
	const char* v;

	if (infoLen >= (int)sizeof(info))
	{
		infoLen = sizeof(info) - 1;
	}
	memcpy(info, status, infoLen);
	info[infoLen] = 0;

	st->teamMode = qfalse;
	st->teamScore[BEUI_TEAM_RED] = st->teamScore[BEUI_TEAM_BLUE] = -1;
	st->teamIds[BEUI_TEAM_RED][0] = st->teamIds[BEUI_TEAM_BLUE][0] = 0;
	st->timelimit = atoi(Info_ValueForKey(info, "timelimit"));
	st->fraglimit = atoi(Info_ValueForKey(info, "fraglimit"));
	st->capturelimit = atoi(Info_ValueForKey(info, "capturelimit"));
	Q_strncpyz(st->hostname, Info_ValueForKey(info, "sv_hostname"), sizeof(st->hostname));
	Q_strncpyz(st->map, Info_ValueForKey(info, "mapname"), sizeof(st->map));
	st->maxClients = atoi(Info_ValueForKey(info, "sv_maxclients"));

	if (atoi(Info_ValueForKey(info, "g_gametype")) < GT_TEAM)
	{
		return;
	}
	Q_strncpyz(st->teamIds[BEUI_TEAM_RED], Info_ValueForKey(info, "Players_Red"), sizeof(st->teamIds[0]));
	Q_strncpyz(st->teamIds[BEUI_TEAM_BLUE], Info_ValueForKey(info, "Players_Blue"), sizeof(st->teamIds[0]));
	v = Info_ValueForKey(info, "Score_Red");
	if (v[0])
	{
		st->teamScore[BEUI_TEAM_RED] = atoi(v);
	}
	v = Info_ValueForKey(info, "Score_Blue");
	if (v[0])
	{
		st->teamScore[BEUI_TEAM_BLUE] = atoi(v);
	}
	st->teamMode = (st->teamIds[BEUI_TEAM_RED][0] || st->teamIds[BEUI_TEAM_BLUE][0]) ? qtrue : qfalse;
}

static void BSS_AssignTeams(beuiSrvStatus_t* st)
{
	int team;
	int i;

	for (i = 0; i < st->numPlayers; i++)
	{
		st->players[i].team = BEUI_TEAM_NONE;
	}
	if (!st->teamMode)
	{
		return;
	}
	for (team = BEUI_TEAM_RED; team <= BEUI_TEAM_BLUE; team++)
	{
		const char* p = st->teamIds[team];

		while (*p)
		{
			int n;

			while (*p == ' ')
			{
				p++;
			}
			if (!*p)
			{
				break;
			}
			n = atoi(p) - 1;
			if (n >= 0 && n < st->numPlayers)
			{
				st->players[n].team = team;
			}
			while (*p && *p != ' ')
			{
				p++;
			}
		}
	}
}

/*
The engine (CL_ServerStatusResponse) puts everything on one line:
  \key\value...\key\value  +  "\"  +  "\<score> <ping> "<name>"" per player
The infostring is walked pair by pair (a value may be empty, so a plain
search for a double backslash is not enough); the players start where a
key is empty. Names can not hold a backslash (the engine strips it).
*/
void BEUI_Status_Parse(beuiSrvStatus_t* st, const char* status)
{
	const char* p = status;

	st->numPlayers = 0;
	st->teamMode = qfalse;
	st->teamScore[BEUI_TEAM_RED] = st->teamScore[BEUI_TEAM_BLUE] = -1;
	st->hostname[0] = st->map[0] = 0;
	st->maxClients = 0;

	/* skip key/value pairs */
	while (*p == '\\')
	{
		if (p[1] == '\\' || !p[1])
		{
			break;      /* empty key: end of the infostring */
		}
		p = strchr(p + 1, '\\');          /* end of the key */
		if (!p)
		{
			return;
		}
		p = strchr(p + 1, '\\');          /* end of the value */
		if (!p)
		{
			BSS_ParseTeams(st, status, (int)strlen(status));
			return;     /* no players */
		}
	}
	if (p[0] != '\\' || p[1] != '\\')
	{
		return;
	}
	BSS_ParseTeams(st, status, (int)(p - status));
	p += 2;
	while (*p && st->numPlayers < BEUI_STATUS_MAX_PLAYERS)
	{
		beuiStatusPlayer_t* pl = &st->players[st->numPlayers];
		const char* end = strchr(p, '\\');
		const char* q;
		int         i;

		if (!end)
		{
			end = p + strlen(p);
		}

		pl->score = atoi(p);
		q = p;
		while (q < end && *q != ' ')
		{
			q++;
		}
		pl->ping = (q < end) ? atoi(q + 1) : 0;

		pl->name[0] = 0;
		q = strchr(p, '"');
		if (q && q < end)
		{
			q++;
			for (i = 0; q + i < end && q[i] != '"' && i < (int)sizeof(pl->name) - 1; i++)
			{
				pl->name[i] = q[i];
			}
			pl->name[i] = 0;
			st->numPlayers++;
		}

		if (!*end)
		{
			break;
		}
		p = end + 1;
	}
	BSS_AssignTeams(st);
}

/* best player by score (-1: nobody) */
int BEUI_Status_Top(const beuiSrvStatus_t* st)
{
	int best = -1;
	int i;

	for (i = 0; i < st->numPlayers; i++)
	{
		if (best < 0 || st->players[i].score > st->players[best].score)
		{
			best = i;
		}
	}
	return best;
}

/* "20 min" / "8 caps" / "30 frags" / "none" */
void BEUI_Status_Limit(const beuiSrvStatus_t* st, int gametype, char* out, int size)
{
	if (st->timelimit > 0)
	{
		Com_sprintf(out, size, "%d min", st->timelimit);
	}
	else if (gametype >= GT_CTF && st->capturelimit > 0)
	{
		Com_sprintf(out, size, "%d caps", st->capturelimit);
	}
	else if (st->fraglimit > 0)
	{
		Com_sprintf(out, size, "%d frags", st->fraglimit);
	}
	else
	{
		Q_strncpyz(out, "none", size);
	}
}

/* --------------------------------------------------------------------- */
/* drawing                                                               */
/* --------------------------------------------------------------------- */

/* rows appearing with a growing panel: a row fades in while its edge (revealY)
   goes over it, one row height; revealY <= 0: all shown */
static float bss_revealY;

static float BSS_RowAlpha(float rowY)
{
	float a;

	if (bss_revealY <= 0.0f)
	{
		return 1.0f;
	}
	a = (bss_revealY - rowY) / BEUI_TEAM_ROW_H;
	return a < 0.0f ? 0.0f : (a > 1.0f ? 1.0f : a);
}

/* players of a team (or all: team < 0), by score, while they fit above bottom */
static const beuiSrvStatus_t* bss_sort;
static int                    bss_order[BEUI_STATUS_MAX_PLAYERS];

static int QDECL BSS_ScoreCompare(const void* a, const void* b)
{
	const int ia = *(const int*)a;
	const int ib = *(const int*)b;

	if (bss_sort->players[ia].score != bss_sort->players[ib].score)
	{
		return bss_sort->players[ib].score - bss_sort->players[ia].score;
	}
	return ia - ib;
}

static float BSS_PlayerRows(const beuiSrvStatus_t* st, int team, float x, float y, float w, float bottom, int* hidden)
{
	int i, n = 0;

	for (i = 0; i < st->numPlayers; i++)
	{
		if (team < 0 || st->players[i].team == team)
		{
			bss_order[n++] = i;
		}
	}
	bss_sort = st;
	qsort(bss_order, n, sizeof(bss_order[0]), BSS_ScoreCompare);
	for (i = 0; i < n; i++)
	{
		const beuiStatusPlayer_t* pl = &st->players[bss_order[i]];
		char   score[16];
		char   ping[16];
		vec4_t pc;

		if (y + BEUI_TEAM_ROW_H > bottom)
		{
			*hidden += n - i;
			break;
		}
		Com_sprintf(score, sizeof(score), "%d", pl->score);
		if (pl->ping)
		{
			Com_sprintf(ping, sizeof(ping), "%d", pl->ping);
		}
		else
		{
			Q_strncpyz(ping, "bot", sizeof(ping));
		}
		BEUI_PingColor(pl->ping, pc);
		pc[3] *= 0.75f;
		BEUI_TeamRowAlpha(BSS_RowAlpha(y));
		BEUI_TeamRow(x, y, w, 0, pl->name, score, qtrue, ping, pc, qfalse);
		BEUI_TeamRowAlpha(1.0f);
		y += BEUI_TEAM_ROW_H;
	}
	return y;
}

/* rows a team column (or the one list) takes */
static int BSS_Count(const beuiSrvStatus_t* st, int team)
{
	int i, n = 0;

	for (i = 0; i < st->numPlayers; i++)
	{
		if (team < 0 || st->players[i].team == team)
		{
			n++;
		}
	}
	return n;
}

/* height BEUI_Status_DrawPlayers needs to show everybody */
float BEUI_Status_PlayersHeight(const beuiSrvStatus_t* st)
{
	float h;
	int   rows;
	int   spectators = 0;

	if (st->teamMode)
	{
		int r = BSS_Count(st, BEUI_TEAM_RED);
		int b = BSS_Count(st, BEUI_TEAM_BLUE);

		rows = r > b ? r : b;
		spectators = BSS_Count(st, BEUI_TEAM_NONE);
		h = BEUI_TEAM_HEAD_H + 2.0f + rows * BEUI_TEAM_ROW_H;
	}
	else
	{
		h = 14.0f + st->numPlayers * BEUI_TEAM_ROW_H;
	}
	if (spectators)
	{
		h += 11.0f;
	}
	return h;
}

/*
Team columns RED / BLUE with their scores (team modes), else one PLAYERS
list; "+N more" for the rows under bottom, the spectators of team modes.
Returns the y under what was drawn.
*/
float BEUI_Status_DrawPlayers(const beuiSrvStatus_t* st, float x, float y, float w, float bottom, float revealY)
{
	int hidden = 0;
	int spectators = 0;

	bss_revealY = revealY;

	if (st->teamMode)
	{
		const float cw = (w - 6.0f) * 0.5f;
		float       yr, yb;

		BEUI_TeamHeader(BEUI_TEAM_RED, st->teamScore[BEUI_TEAM_RED], x, y, cw);
		BEUI_TeamHeader(BEUI_TEAM_BLUE, st->teamScore[BEUI_TEAM_BLUE], x + cw + 6.0f, y, cw);
		yr = BSS_PlayerRows(st, BEUI_TEAM_RED, x, y + BEUI_TEAM_HEAD_H + 2.0f, cw, bottom, &hidden);
		yb = BSS_PlayerRows(st, BEUI_TEAM_BLUE, x + cw + 6.0f, y + BEUI_TEAM_HEAD_H + 2.0f, cw, bottom, &hidden);
		y = yr > yb ? yr : yb;
		spectators = BSS_Count(st, BEUI_TEAM_NONE);
	}
	else
	{
		uikRect_t tr;

		tr.x = x;
		tr.y = y;
		tr.w = w;
		tr.h = 12.0f;
		BEUI_DrawGroupTitle("PLAYERS", &tr);
		y = BSS_PlayerRows(st, -1, x, y + 14.0f, w, bottom, &hidden);
	}
	if (hidden || spectators)
	{
		char   more[64];
		vec4_t mc;

		more[0] = 0;
		if (hidden)
		{
			Q_strcat(more, sizeof(more), va("+%d more   ", hidden));
		}
		if (spectators)
		{
			Q_strcat(more, sizeof(more), va("%d spectator%s", spectators, spectators > 1 ? "s" : ""));
		}
		Vector4Copy(uik_theme.textDim, mc);
		mc[3] *= BSS_RowAlpha(y);
		UIK_Text(x, y + 6.0f, more, UIK_TEXT_SMALL, mc, UIK_VCENTER);
		y += 11.0f;
	}
	return y;
}
