/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Foobar; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
//
// cg_scoreboard -- draw the scoreboard on top of the game screen
#include "cg_local.h"

vec4_t scoreboard_rtColor = {1, 0, 0, 1};
vec4_t scoreboard_btColor = {0, 0, 1, 1};

// Scoreboard color flags (bitflags: 0=none, 1=body/header, 2=title, 3=both)
int customScoreboardColorIsSet_red;
int customScoreboardColorIsSet_blue;
int customScoreboardColorIsSet_spec;

vec4_t scoreboard_rtColorBody = {1, 0, 0, 1};
vec4_t scoreboard_btColorBody = {0, 0, 1, 1};
vec4_t scoreboard_rtColorHeader = {1, 0, 0, 1};
vec4_t scoreboard_btColorHeader = {0, 0, 1, 1};
vec4_t scoreboard_rtColorTitle = {1, 0, 0, 1};
vec4_t scoreboard_btColorTitle = {0, 0, 1, 1};
vec4_t scoreboard_specColorTitle = {0.66, 0.66, 0.66, 1};
vec4_t scoreboard_specColor = {0.66, 0.66, 0.66, 1};

#define SCOREBOARD_X        (0)

#define SB_HEADER           86
#define SB_TOP              (SB_HEADER+32)

// Where the status bar starts, so we don't overwrite it
#define SB_STATUSBAR        420

#define SB_NORMAL_HEIGHT    40
#define SB_INTER_HEIGHT     16 // interleaved height

#define SB_MAXCLIENTS_NORMAL  ((SB_STATUSBAR - SB_TOP) / SB_NORMAL_HEIGHT)
#define SB_MAXCLIENTS_INTER   ((SB_STATUSBAR - SB_TOP) / SB_INTER_HEIGHT - 1)

// Used when interleaved



#define SB_LEFT_BOTICON_X   (SCOREBOARD_X+0)
#define SB_LEFT_HEAD_X      (SCOREBOARD_X+32)
#define SB_RIGHT_BOTICON_X  (SCOREBOARD_X+64)
#define SB_RIGHT_HEAD_X     (SCOREBOARD_X+96)
// Normal
#define SB_BOTICON_X        (SCOREBOARD_X+32)
#define SB_HEAD_X           (SCOREBOARD_X+64)

#define SB_SCORELINE_X      80

#define SB_RATING_WIDTH     (6 * BIGCHAR_WIDTH) // width 6
#define SB_SCORE_X          (SB_SCORELINE_X + BIGCHAR_WIDTH) // width 6
#define SB_RATING_X         (SB_SCORELINE_X + 6 * BIGCHAR_WIDTH) // width 6
#define SB_PING_X           (SB_SCORELINE_X + 12 * BIGCHAR_WIDTH + 8) // width 5
#define SB_TIME_X           (SB_SCORELINE_X + 17 * BIGCHAR_WIDTH + 8) // width 5
#define SB_NAME_X           (SB_SCORELINE_X + 22 * BIGCHAR_WIDTH) // width 15

/*
=================
CG_ScoreboardDrawClientPowerups

Non-flag scoreboard powerups. Mode 1/2: colored frames; mode 3: icons.
Frames: allies only when playing; everyone when local spectator.
Icons (mode 3): same as frames, but in non-team modes only for a local spectator
(a player never loses his own id).
Returns qtrue in mode 3 when a powerup icon was drawn (replaces player id).
CTF flag models are drawn separately and are not gated here.
================
*/
static qboolean CG_ScoreboardDrawClientPowerups(int frameX, int y, float frameW,
        float iconX, float iconY, float iconW, float iconH,
        const clientInfo_t* ci)
{
	const clientInfo_t* localCi;
	int powerupMode;
	int powerups;
	int clientNum;
	qboolean showPowerups;
	qboolean drewIcon;

	powerupMode = cg_scoreboardDrawPowerUps.integer;
	if (powerupMode == 0)
	{
		return qfalse;
	}

	if (CG_IS_LOCAL_CLIENT_SPECTATOR())
	{
		showPowerups = qtrue;
	}
	else
	{
		localCi = &cgs.clientinfo[cg.clientNum];
		if (CG_OSPIsGameTypeCA(cgs.gametype))
		{
			showPowerups = (localCi->rt == ci->rt);
		}
		else if (cgs.gametype >= GT_TEAM)
		{
			showPowerups = (localCi->team == ci->team);
		}
		else
		{
			showPowerups = (ci == localCi);
		}
	}

	if (!showPowerups)
	{
		return qfalse;
	}

	powerups = ci->powerups;
	clientNum = (int)(ci - cgs.clientinfo);
	drewIcon = qfalse;

	if (powerupMode == 1 || powerupMode == 2)
	{
		vec4_t borderSize;
		qboolean drawAny = qfalse;
		float x1 = (float)frameX + 8.0f;
		float y1 = (float)y;
		float w1 = frameW;
		float h1 = 17.0f;

		if (powerupMode == 2)
		{
			Vector4Set(borderSize, 2, 0, 0, 0);
		}
		else
		{
			Vector4Copy(defaultBorderSize, borderSize);
		}

		CG_AdjustFrom640(&x1, &y1, &w1, &h1);

		if (powerups & (1 << PW_QUAD))
		{
			drawAny = qtrue;
			CG_OSPDrawFrame(x1, y1, w1, h1, borderSize, colorCyan, qtrue);
		}

		if ((powerups & (1 << PW_BATTLESUIT)) && !CG_HIDE_ALLY_BATTLESUIT_UI(ci))
		{
			x1 += borderSize[0];
			y1 += borderSize[1];
			w1 -= borderSize[0] + borderSize[2];
			h1 -= borderSize[1] + borderSize[3];
			drawAny = qtrue;
			CG_OSPDrawFrame(x1, y1, w1, h1, borderSize, colorOrange, qtrue);
		}

		if (powerups & (1 << PW_HASTE))
		{
			x1 += borderSize[0];
			y1 += borderSize[1];
			w1 -= borderSize[0] + borderSize[2];
			h1 -= borderSize[1] + borderSize[3];
			drawAny = qtrue;
			CG_OSPDrawFrame(x1, y1, w1, h1, borderSize, colorYellow, qtrue);
		}

		if (powerups & (1 << PW_INVIS))
		{
			x1 += borderSize[0];
			y1 += borderSize[1];
			w1 -= borderSize[0] + borderSize[2];
			h1 -= borderSize[1] + borderSize[3];
			drawAny = qtrue;
			CG_OSPDrawFrame(x1, y1, w1, h1, borderSize, colorWhite, qtrue);
		}

		if (powerups & (1 << PW_REGEN))
		{
			x1 += borderSize[0];
			y1 += borderSize[1];
			w1 -= borderSize[0] + borderSize[2];
			h1 -= borderSize[1] + borderSize[3];
			drawAny = qtrue;
			CG_OSPDrawFrame(x1, y1, w1, h1, borderSize, colorRed, qtrue);
		}

		if (powerups & (1 << PW_FLIGHT))
		{
			x1 += borderSize[0];
			y1 += borderSize[1];
			w1 -= borderSize[0] + borderSize[2];
			h1 -= borderSize[1] + borderSize[3];
			drawAny = qtrue;
			CG_OSPDrawFrame(x1, y1, w1, h1, borderSize, colorMagenta, qtrue);
		}

		(void)drawAny;
	}
	else if (powerupMode == 3 && (CG_IS_LOCAL_CLIENT_SPECTATOR() || cgs.gametype >= GT_TEAM))
	{
		/* icons replace the player id: in non-team modes (FFA, 1v1, SP) only for spectators */
		if (powerups & (1 << PW_QUAD))
		{
			CG_DrawClientPowerupIconOld(iconX, iconY, iconW, iconH, PW_QUAD, clientNum);
			drewIcon = qtrue;
		}
		if ((powerups & (1 << PW_BATTLESUIT)) && !CG_HIDE_ALLY_BATTLESUIT_UI(ci))
		{
			CG_DrawClientPowerupIconOld(iconX, iconY, iconW, iconH, PW_BATTLESUIT, clientNum);
			drewIcon = qtrue;
		}
		if (powerups & (1 << PW_HASTE))
		{
			CG_OSPDrawPic(iconX, iconY, iconW, iconH, cgs.media.hasteIcon);
			drewIcon = qtrue;
		}
		if (powerups & (1 << PW_INVIS))
		{
			CG_OSPDrawPic(iconX, iconY, iconW, iconH, cgs.media.invisIcon);
			drewIcon = qtrue;
		}
		if (powerups & (1 << PW_REGEN))
		{
			CG_OSPDrawPic(iconX, iconY, iconW, iconH, cgs.media.regenIcon);
			drewIcon = qtrue;
		}
		if (powerups & (1 << PW_FLIGHT))
		{
			CG_OSPDrawPic(iconX, iconY, iconW, iconH, cgs.media.flightIcon);
			drewIcon = qtrue;
		}
	}

	return drewIcon;
}

// The new and improved score board
//
// In cases where the number of clients is high, the score board heads are interleaved
// here's the layout

//
//	0   32   80  112  144   240  320  400   <-- pixel position
//  bot head bot head score ping time name
//
//  wins/losses are drawn on bot icon now

qboolean localClient = 0; // true if local client has been displayed


int sumScoresBlue;
int sumScoresRed;
int sumPingBlue;
int sumPingRed;
int sumThawsBlue;
int sumThawsRed;

void CG_ScoreboardAccuracyStatsRefresh(void)
{
	if (!cg_drawAccuracy.integer || !cg.scoreBoardShowing)
	{
		return;
	}

	if (cg.intermissionStarted)
	{
		if (!cg.statsRequestSentInIntermission && CG_TrySendStatsRequest())
		{
			cg.statsRequestSentInIntermission = qtrue;
		}
	}
	else if ((!CG_IS_DEAD() || (cg.snap && cg.snap->ps.clientNum != cg.clientNum)) &&
	         cg.statsRequestTime + 2500 < cg.time)
	{
		cg.statsRequestTime = cg.time;
		CG_TrySendStatsRequest();
	}
}

/*
=================
CG_DrawScoreboard
=================
*/
void CG_DrawClientScore(int y, score_t* score, float* color, float fade, qboolean largeFormat)
{
	char    string[1024];
	vec3_t  headAngles;
	clientInfo_t*    ci;
	int iconx, headx;

	if (score->client < 0 || score->client >= cgs.maxclients)
	{
		Com_Printf("Bad score->client: %i\n", score->client);
		return;
	}

	ci = &cgs.clientinfo[score->client];

	iconx = SB_BOTICON_X + BIGCHAR_WIDTH; //48
	headx = SB_HEAD_X + BIGCHAR_WIDTH; // 80

	// draw the handicap or bot skill marker (unless player has flag)
	if (ci->powerups & (1 << PW_NEUTRALFLAG))
	{
		if (largeFormat)
		{
			CG_DrawFlagModel(iconx, y - (32 - BIGCHAR_HEIGHT) / 2, 32, 32, TEAM_FREE, qfalse);
		}
		else
		{
			CG_DrawFlagModel(iconx, y, 16, 16, TEAM_FREE, qfalse);
		}
	}
	else if (ci->powerups & (1 << PW_REDFLAG))
	{
		if (largeFormat)
		{
			CG_DrawFlagModel(iconx, y - (32 - BIGCHAR_HEIGHT) / 2, 32, 32, TEAM_RED, qfalse);
		}
		else
		{
			CG_DrawFlagModel(iconx, y, 16, 16, TEAM_RED, qfalse);
		}
	}
	else if (ci->powerups & (1 << PW_BLUEFLAG))
	{
		if (largeFormat)
		{
			CG_DrawFlagModel(iconx, y - (32 - BIGCHAR_HEIGHT) / 2, 32, 32, TEAM_BLUE, qfalse);
		}
		else
		{
			CG_DrawFlagModel(iconx, y, 16, 16, TEAM_BLUE, qfalse);
		}
	}
	else
	{
		if (ci->botSkill > 0 && ci->botSkill <= 5)
		{
			if (cg_drawIcons.integer)
			{
				if (largeFormat)
				{
					CG_DrawPicOld(iconx, y - (32 - BIGCHAR_HEIGHT) / 2, 32, 32, cgs.media.botSkillShaders[ ci->botSkill - 1 ]);
				}
				else
				{
					CG_DrawPicOld(iconx, y, 16, 16, cgs.media.botSkillShaders[ ci->botSkill - 1 ]);
				}
			}
		}
		else if (ci->handicap < 100)
		{
			Com_sprintf(string, sizeof(string), "%i", ci->handicap);
			if (cgs.gametype == GT_TOURNAMENT)
				CG_DrawSmallStringColor(iconx, y, string, color, DS_HLEFT | DS_VCENTER, 2);
			else
				CG_DrawSmallStringColor(iconx, y, string, color, DS_HLEFT, 2);
		}

		// draw the wins / losses
		if (cgs.gametype == GT_TOURNAMENT)
		{
			int score_x = iconx;
			if (cg_scoreboardShowId.integer)
				score_x -= 32;

			Com_sprintf(string, sizeof(string), "%i/%i", ci->wins, ci->losses);
			if (ci->handicap < 100 && !ci->botSkill)
			{
				CG_DrawSmallStringColor(score_x, y, string, color, DS_HLEFT | DS_VCENTER, 2);
			}
			else
			{
				CG_DrawSmallStringColor(score_x, y, string, color, DS_HLEFT, 2);
			}
		}

	}

	// draw the face
	VectorClear(headAngles);

	headAngles[YAW] = 180;

	if (score->client == cg.snap->ps.clientNum)
	{
		headAngles[YAW] = (float)cg.time / 14 + 180;
	}
	else
	{
		headAngles[YAW] = 180;
	}

	if (largeFormat)
	{
		CG_DrawHead(headx, y - (float)(ICON_SIZE - BIGCHAR_HEIGHT) / 2, ICON_SIZE, ICON_SIZE, score->client, headAngles);
	}
	else
	{
		CG_DrawHead(headx, y, 16, 16, score->client, headAngles);
	}
	// draw the score line
	if (score->ping == -1)
	{
		Com_sprintf(string, sizeof(string), "^2 connecting^7    ");
	}
	else if (ci->st)
	{
		Com_sprintf(string, 1024, " %s.COACH^7 %3i %4i", ci->st == 1 ? "^1R" : "^2B", score->ping, score->time);
	}
	else if (ci->team == TEAM_6 || ci->team == TEAM_7)
	{
		Com_sprintf(string, 1024, " %s.SPEC^7%3i %4i", ci->team == TEAM_6 ? "^1R" : "^2B", score->ping, score->time);
	}
	else if (ci->team == TEAM_SPECTATOR && !CG_OSPIsGameTypeCA(cgs.gametype))
	{
		Com_sprintf(string, sizeof(string), "^5 SPECT^7 %3i %4i", score->ping, score->time);
	}
	else
	{
		Com_sprintf(string, sizeof(string), "^7%5i %4i %4i", score->score, score->ping, score->time);
	}

	// highlight your position
	if (score->client == cg.snap->ps.clientNum)
	{
		float   hcolor[4];
		int     rank;

		localClient = qtrue;

		if (cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR
		        || cgs.gametype >= GT_TEAM)
		{
			rank = -1;
		}
		else
		{
			rank = cg.snap->ps.persistant[PERS_RANK] & ~RANK_TIED_FLAG;
		}
		if (rank == 0)
		{
			hcolor[0] = 0;
			hcolor[1] = 0;
			hcolor[2] = 0.7f;
		}
		else if (rank == 1)
		{
			hcolor[0] = 0.7f;
			hcolor[1] = 0;
			hcolor[2] = 0;
		}
		else if (rank == 2)
		{
			hcolor[0] = 0.7f;
			hcolor[1] = 0.7f;
			hcolor[2] = 0;
		}
		else
		{
			hcolor[0] = 0.7f;
			hcolor[1] = 0.7f;
			hcolor[2] = 0.7f;
		}

		hcolor[3] = fade * 0.7;
		CG_FillRect(SB_SCORELINE_X + BIGCHAR_WIDTH + (SB_RATING_WIDTH / 2.0), y,
		            640 - SB_SCORELINE_X - BIGCHAR_WIDTH, BIGCHAR_HEIGHT + 1, hcolor);
		// 640 - 80 - 16 = 544 - 384 = 256
		// 128 + 16 * 16 = 384
	}
	if (cg_scoreboardShowId.integer)
	{
		int idX = 20 + ICON_SIZE + 8;
		char playerID[MAX_QPATH];
		Com_sprintf(playerID, sizeof(playerID), "%i", score->client);
		CG_FontSelect(0);
		CG_OSPDrawString(idX, y + 2, playerID, colorWhite, 14, 14, SCREEN_WIDTH, DS_HRIGHT | DS_SHADOW | DS_PROPORTIONAL, NULL);
	}

	CG_FontSelect(0);
	CG_OSPDrawString(128, y, string, color, 16, 16, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);

	CG_FontSelect(2);
	CG_OSPDrawString(128 + 16 * 16, y, ci->name, color, 16, 16, 256, DS_HLEFT | DS_SHADOW | DS_PROPORTIONAL, NULL);

	// add the "ready" marker for intermission exiting
	if (cg.warmup == 0 && cg.predictedPlayerState.pm_type != PM_INTERMISSION)
	{
		return;
	}
	if (cg.snap->ps.stats[ STAT_CLIENTS_READY ] & (1 << score->client))
	{
		CG_DrawBigString(iconx, y, "^3READY", 1.0f, DS_HLEFT | DS_SHADOW, 0);
	}
}

/*
=================
CG_BEDrawClientScore
=================
*/
void CG_BEDrawClientScore(int y, score_t* score, float* color, float fade, qboolean largeFormat)
{
	char string[1024], string2[1024], string3[1024];
	vec3_t headAngles;
	clientInfo_t* ci;
	int iconx, headx;
	float bWidth = 14;
	float bHeight = 16;
	int font = cgFontIndices.scoreboard;
	int proportional = (cg_scoreboardBE.integer & 1) ? DS_PROPORTIONAL : 0;

	if (score->client < 0 || score->client >= cgs.maxclients)
	{
		Com_Printf("Bad score->client: %i\n", score->client);
		return;
	}
	ci = &cgs.clientinfo[score->client];

	iconx = SB_BOTICON_X + BIGCHAR_WIDTH;
	headx = SB_HEAD_X + BIGCHAR_WIDTH;

	if (ci->powerups & (1 << PW_NEUTRALFLAG) ||
	        ci->powerups & (1 << PW_REDFLAG) ||
	        ci->powerups & (1 << PW_BLUEFLAG))
	{
		int team = TEAM_FREE;
		if (ci->powerups & (1 << PW_REDFLAG))
		{
			team = TEAM_RED;
		}
		else if (ci->powerups & (1 << PW_BLUEFLAG))
		{
			team = TEAM_BLUE;
		}
		if (largeFormat)
		{
			CG_DrawFlagModel(iconx, y - (32 - bHeight) / 2, 32, 32, team, qfalse);
		}
		else
		{
			CG_DrawFlagModel(iconx, y, 16, 16, team, qfalse);
		}
	}
	else
	{
		if (ci->botSkill > 0 && ci->botSkill <= 5)
		{
			if (cg_drawIcons.integer)
			{
				if (largeFormat)
				{
					CG_DrawPicOld(iconx, y - (32 - bHeight) / 2, 32, 32, cgs.media.botSkillShaders[ci->botSkill - 1]);
				}
				else
				{
					CG_DrawPicOld(iconx, y, 16, 16, cgs.media.botSkillShaders[ci->botSkill - 1]);
				}
			}
		}
		else if (ci->handicap < 100)
		{
			Com_sprintf(string, sizeof(string), "%i", ci->handicap);
			if (cgs.gametype == GT_TOURNAMENT)
				CG_OSPDrawStringNew(iconx - 10, y + 1, string, color, colorBlack, bWidth, bHeight, SCREEN_WIDTH, DS_HCENTER | proportional, font, NULL, NULL, NULL);
			else
				CG_OSPDrawStringNew(iconx - 10, y + 1, string, color, colorBlack, bWidth, bHeight, SCREEN_WIDTH, DS_SHADOW | proportional, font, NULL, NULL, NULL);
		}

		if (cgs.gametype == GT_TOURNAMENT)
		{
			int score_x = iconx;
			if (cg_scoreboardShowId.integer)
				score_x -= 32;

			Com_sprintf(string, sizeof(string), "%i/%i", ci->wins, ci->losses);
			if (ci->handicap < 100 && !ci->botSkill)
				CG_OSPDrawStringNew(score_x, y, string, color, colorBlack, bWidth, bHeight, SCREEN_WIDTH, DS_SHADOW | DS_HCENTER | proportional, font, NULL, NULL, NULL);
			else
				CG_OSPDrawStringNew(score_x, y, string, color, colorBlack, bWidth, bHeight, SCREEN_WIDTH, DS_SHADOW | proportional, font, NULL, NULL, NULL);
		}
	}

	VectorClear(headAngles);
	headAngles[YAW] = (score->client == cg.snap->ps.clientNum)
	                  ? ((float)cg.time / 14 + 180) : 180;

	if (largeFormat)
		CG_DrawHead(headx, y - (float)(ICON_SIZE - BIGCHAR_HEIGHT) / 2, ICON_SIZE, ICON_SIZE, score->client, headAngles);
	else
		CG_DrawHead(headx, y, 16, 16, score->client, headAngles);

	if (score->ping == -1)
	{
		Com_sprintf(string, sizeof(string), "^2 connecting^7    ");
	}
	else if (ci->st)
	{
		Com_sprintf(string, sizeof(string), " %s.COACH^7", (ci->st == 1 ? "^1R" : "^2B"));
		Com_sprintf(string2, sizeof(string2), "%i", score->ping);
		Com_sprintf(string3, sizeof(string3), "%i", score->time);
	}
	else if (ci->team == TEAM_6 || ci->team == TEAM_7)
	{
		Com_sprintf(string, sizeof(string), " %s.SPEC^7", (ci->team == TEAM_6 ? "^1R" : "^2B"));
		Com_sprintf(string2, sizeof(string2), "%i", score->ping);
		Com_sprintf(string3, sizeof(string3), "%i", score->time);
	}
	else if (ci->team == TEAM_SPECTATOR && !CG_OSPIsGameTypeCA(cgs.gametype))
	{
		Com_sprintf(string, sizeof(string), "^5 SPECT^7");
		Com_sprintf(string2, sizeof(string2), "%i", score->ping);
		Com_sprintf(string3, sizeof(string3), "%i", score->time);
	}
	else
	{
		Com_sprintf(string, sizeof(string), "^7%i", score->score);
		Com_sprintf(string2, sizeof(string2), "%i", score->ping);
		Com_sprintf(string3, sizeof(string3), "%i", score->time);
	}


	if (score->client == cg.snap->ps.clientNum)
	{
		float hcolor[4];
		int rank;

		localClient = qtrue;
		if (cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR || cgs.gametype >= GT_TEAM)
			rank = -1;
		else
			rank = cg.snap->ps.persistant[PERS_RANK] & ~RANK_TIED_FLAG;

		switch (rank)
		{
			case 0:
				hcolor[0] = 0;
				hcolor[1] = 0;
				hcolor[2] = 0.7f;
				break;
			case 1:
				hcolor[0] = 0.7f;
				hcolor[1] = 0;
				hcolor[2] = 0;
				break;
			case 2:
				hcolor[0] = 0.7f;
				hcolor[1] = 0.7f;
				hcolor[2] = 0;
				break;
			default:
				hcolor[0] = 0.7f;
				hcolor[1] = 0.7f;
				hcolor[2] = 0.7f;
				break;
		}
		hcolor[3] = fade * 0.7;
		CG_FillRect(SB_SCORELINE_X + BIGCHAR_WIDTH + (SB_RATING_WIDTH / 2.0), y,
		            640 - SB_SCORELINE_X - bWidth, bHeight + 1, hcolor);
	}

	if (CG_ScoreboardDrawClientPowerups(
	            (int)(SB_SCORELINE_X + BIGCHAR_WIDTH + (SB_RATING_WIDTH / 2.0f) - 8.0f),
	            y, 640.0f - SB_SCORELINE_X - bWidth,
	            (float)(iconx + 2), y + 4.0f, 10.0f, 10.0f, ci))
	{
		/* powerup icon drawn in place of player id */
	}
	else if (cg_scoreboardShowId.integer)
	{
		int idX = 20 + ICON_SIZE + 8;
		char playerID[MAX_QPATH];
		Com_sprintf(playerID, sizeof(playerID), "%i", score->client);
		CG_OSPDrawStringNew(idX, y + 2, playerID, color, colorBlack, bWidth - 2, bHeight - 2, SCREEN_WIDTH,
		                    DS_SHADOW | DS_HRIGHT | proportional, font, NULL, NULL, NULL);
	}

	CG_OSPDrawStringNew(206, y, string, color, colorBlack, bWidth, bHeight, SCREEN_WIDTH,
	                    DS_HRIGHT | DS_SHADOW | proportional, font, NULL, NULL, NULL);
	CG_OSPDrawStringNew(286, y, string2, color, colorBlack, bWidth, bHeight, SCREEN_WIDTH,
	                    DS_HRIGHT | DS_SHADOW | proportional, font, NULL, NULL, NULL);
	CG_OSPDrawStringNew(366, y, string3, color, colorBlack, bWidth, bHeight, SCREEN_WIDTH,
	                    DS_HRIGHT | DS_SHADOW | proportional, font, NULL, NULL, NULL);

	CG_OSPDrawStringNew(128 + 4 + 16 * 16, y, ci->name, color, colorBlack, bWidth, bHeight, 256,
	                    DS_SHADOW | proportional, font, NULL, NULL, NULL);


	if (cg.warmup != 0 || cg.predictedPlayerState.pm_type == PM_INTERMISSION)
	{
		if (cg.snap->ps.stats[STAT_CLIENTS_READY] & (1 << score->client))
		{
			const vec4_t readyColor = { 0.5f, 0.5f, 0.5f, 0.5f };
			CG_OSPDrawStringNew(iconx, y, "^3READY", readyColor, colorBlack, bWidth, bHeight, 256,
			                    DS_SHADOW | proportional, font, NULL, NULL, NULL);
		}
	}
}


void CG_DrawClientScoreNew(int y, score_t* score, float* color, float fade, qboolean largeFormat)
{
	if (cg_scoreboardBE.integer)
		CG_BEDrawClientScore(y, score, color, fade, largeFormat);
	else
		CG_DrawClientScore(y, score, color, fade, largeFormat);
}

/*
=================
CG_TeamScoreboard
isn't for team. Uses only for single player modes
=================
*/
int CG_TeamScoreboard(int y, team_t team, float fade, int maxClients, int lineHeight)
{
	int     i;
	score_t* score;
	vec4_t   color1;
	int     count;
	clientInfo_t*    ci;

	qboolean isGametypeCA;
	qboolean isTeamSpectator;
	isTeamSpectator = team == TEAM_SPECTATOR;

	color1[0] = color1[1] = color1[2] = 1.0;
	color1[3] = fade;

	isGametypeCA = cgs.gametype == GT_CA;

	count = 0;
	for (i = 0 ; i < cg.numScores && count < maxClients ; i++)
	{
		score = &cg.scores[i];
		ci = &cgs.clientinfo[score->client];
		if (team == ci->team || (isGametypeCA && ci->rt == team))
		{
			qboolean isClientReady;

			isClientReady = (cg.snap->ps.stats[STAT_CLIENTS_READY] & (1 << score->client)) != 0;

			if ((!isGametypeCA && !isClientReady) || (isGametypeCA && !isTeamSpectator))
			{
				CG_DrawClientScoreNew(y + lineHeight * count, score, color1, fade, lineHeight == 40);
			}
			else if ((!isGametypeCA && isClientReady) || (isGametypeCA && isTeamSpectator))
			{
				vec4_t   color2 = { 0.2f, 0.2f, 0.2f, 0.5f };
				CG_DrawClientScoreNew(y + lineHeight * count, score, color2, fade, lineHeight == 40);
			}
			++count;
		}
	}
	return count;
}

/*
=================
CG_DrawScoreboard

Draw the normal in-game scoreboard
=================
*/
qboolean CG_DrawOldScoreboard(void)
{
	int     y, i, n1, n2;
	float   fade;
	float*   fadeColor;
	vec4_t  drawColor;
	char*    s;
	int maxClients;
	int lineHeight;
	int topBorderSize, bottomBorderSize;
	int font = cgFontIndices.scoreboard;

	if (cg_hideScores.integer)
	{
		return qfalse;
	}

	// don't draw amuthing if the menu or console is up
	if (cg_paused.integer)
	{
		return qfalse;
	}

	if (cgs.gametype == GT_SINGLE_PLAYER && cg.predictedPlayerState.pm_type == PM_INTERMISSION)
	{
		return qfalse;
	}

	if (cg.warmup && !cg.showScores && cg.predictedPlayerState.pm_type != PM_INTERMISSION)
	{
		return qfalse;
	}

	if (cg.showScores || CG_SCORES_DEAD_AUTO() ||
	        cg.predictedPlayerState.pm_type == PM_INTERMISSION)
	{
		fade = cg_scoreTransparency.value;
		fadeColor = colorWhite;
	}
	else
	{
		fadeColor = CG_FadeColor(cg.scoreFadeTime, FADE_TIME);

		if (!fadeColor)
		{
			// next time scoreboard comes up, don't print killer
			cg.killerName[0] = 0;
			return qfalse;
		}
		fade = *fadeColor;
	}

	Vector4Copy(cgs.beRedTeamColor, scoreboard_rtColor);
	Vector4Copy(cgs.beBlueTeamColor, scoreboard_btColor);

	Vector4Set(drawColor, 1.0f, 1.0f, 1.0f, fade);

	if (cg.demoPlayback != 0)
	{
		CG_OSPDrawStringNew(SCREEN_WIDTH / 2.0f, 40, "^3Demo Playback", drawColor, colorBlack, BIGCHAR_WIDTH_WS, BIGCHAR_HEIGHT_WS, SCREEN_WIDTH, DS_HCENTER | DS_PROPORTIONAL | DS_SHADOW, font, NULL, NULL, NULL);
	}
	// fragged by ... line
	else if (cg.killerName[0] && !(cg_scoreboardBE.integer & 32))
	{
		s = va("Fragged by %s", cg.killerName);
		CG_OSPDrawStringNew(SCREEN_WIDTH / 2.0f, 40, s, drawColor, colorBlack, BIGCHAR_WIDTH_WS, BIGCHAR_HEIGHT_WS, SCREEN_WIDTH, DS_HCENTER | DS_PROPORTIONAL | DS_SHADOW, font, NULL, NULL, NULL);
	}

	// current rank
	if (cgs.gametype < GT_TEAM)
	{
		if (!(cg_scoreboardBE.integer & 64) &&
		        cg.snap->ps.persistant[PERS_TEAM] != TEAM_SPECTATOR)
		{
			s = va("%s place with %i",
			       CG_PlaceString(cg.snap->ps.persistant[PERS_RANK] + 1),
			       cg.snap->ps.persistant[PERS_SCORE]);
			CG_OSPDrawStringNew(SCREEN_WIDTH / 2.0f, 60, s, drawColor, colorBlack, BIGCHAR_WIDTH_WS, BIGCHAR_HEIGHT_WS, SCREEN_WIDTH, DS_HCENTER | DS_PROPORTIONAL | DS_SHADOW, font, NULL, NULL, NULL);
		}
	}
	else
	{
		if (cg.teamScores[0] == cg.teamScores[1])
		{
			s = va("Teams are tied at %i", cg.teamScores[0]);
		}
		else if (cg.teamScores[0] >= cg.teamScores[1])
		{
			s = va("Red leads %i to %i", cg.teamScores[0], cg.teamScores[1]);
		}
		else
		{
			s = va("Blue leads %i to %i", cg.teamScores[1], cg.teamScores[0]);
		}

		CG_DrawBigString(SCREEN_WIDTH / 2.0f, 60, s, fade, DS_HCENTER | DS_PROPORTIONAL | DS_SHADOW, font);
	}

	// scoreboard
	y = SB_HEADER;

	CG_DrawPicOld(SB_SCORE_X + (SB_RATING_WIDTH / 2.0), y, 64, 32, cgs.media.scoreboardScore);
	CG_DrawPicOld(SB_PING_X - (SB_RATING_WIDTH / 2.0), y, 64, 32, cgs.media.scoreboardPing);
	CG_DrawPicOld(SB_TIME_X - (SB_RATING_WIDTH / 2.0), y, 64, 32, cgs.media.scoreboardTime);
	CG_DrawPicOld(SB_NAME_X - (SB_RATING_WIDTH / 2.0), y, 64, 32, cgs.media.scoreboardName);

	y = SB_TOP;

	// If there are more than SB_MAXCLIENTS_NORMAL, use the interleaved scores
	if (cg.numScores > SB_MAXCLIENTS_NORMAL)
	{
		maxClients = SB_MAXCLIENTS_INTER;
		lineHeight = SB_INTER_HEIGHT;
		topBorderSize = 8;
		bottomBorderSize = 16;
	}
	else
	{
		maxClients = SB_MAXCLIENTS_NORMAL;
		lineHeight = SB_NORMAL_HEIGHT;
		topBorderSize = 16;
		bottomBorderSize = 16;
	}

	localClient = qfalse;

	if (cgs.gametype >= GT_TEAM)
	{
		//
		// teamplay scoreboard
		//
		y += lineHeight / 2;

		if (cg.teamScores[0] >= cg.teamScores[1])
		{
			n1 = CG_TeamScoreboard(y, TEAM_RED, fade, maxClients, lineHeight);
			CG_DrawTeamBackground(0, y - topBorderSize, 640, n1 * lineHeight + bottomBorderSize, 0.33f, TEAM_RED);
			y += (n1 * lineHeight) + BIGCHAR_HEIGHT;
			maxClients -= n1;
			n2 = CG_TeamScoreboard(y, TEAM_BLUE, fade, maxClients, lineHeight);
			CG_DrawTeamBackground(0, y - topBorderSize, 640, n2 * lineHeight + bottomBorderSize, 0.33f, TEAM_BLUE);
			y += (n2 * lineHeight) + BIGCHAR_HEIGHT;
			maxClients -= n2;
		}
		else
		{
			n1 = CG_TeamScoreboard(y, TEAM_BLUE, fade, maxClients, lineHeight);
			CG_DrawTeamBackground(0, y - topBorderSize, 640, n1 * lineHeight + bottomBorderSize, 0.33f, TEAM_BLUE);
			y += (n1 * lineHeight) + BIGCHAR_HEIGHT;
			maxClients -= n1;
			n2 = CG_TeamScoreboard(y, TEAM_RED, fade, maxClients, lineHeight);
			CG_DrawTeamBackground(0, y - topBorderSize, 640, n2 * lineHeight + bottomBorderSize, 0.33f, TEAM_RED);
			y += (n2 * lineHeight) + BIGCHAR_HEIGHT;
			maxClients -= n2;

		}

		n1 = CG_TeamScoreboard(y, TEAM_6, fade, maxClients, lineHeight);
		y += n1 * lineHeight + BIGCHAR_HEIGHT;
		n1 = CG_TeamScoreboard(y, TEAM_7, fade, maxClients, lineHeight);
		y += n1 * lineHeight + BIGCHAR_HEIGHT;
		n1 = CG_TeamScoreboard(y, TEAM_SPECTATOR, fade, maxClients, lineHeight);
		y += n1 * lineHeight + BIGCHAR_HEIGHT;
	}
	else
	{
		//
		// free for all scoreboard
		//
		n1 = CG_TeamScoreboard(y, TEAM_FREE, fade, maxClients, lineHeight);
		y += (n1 * lineHeight) + BIGCHAR_HEIGHT;
		n2 = CG_TeamScoreboard(y, TEAM_SPECTATOR, fade, maxClients - n1, lineHeight);
		y += (n2 * lineHeight) + BIGCHAR_HEIGHT;
	}

	if (!localClient)
	{
		// draw local client at the bottom
		for (i = 0 ; i < cg.numScores ; i++)
		{
			if (cg.scores[i].client == cg.snap->ps.clientNum)
			{
				CG_DrawClientScoreNew(y, &cg.scores[i], fadeColor, fade, lineHeight == SB_NORMAL_HEIGHT);
				break;
			}
		}
	}
	return qtrue;
}

//================================================================================

/*
================
CG_CenterGiantLine
================
*/
void CG_CenterGiantLine(float y, const char* string)
{
	float       x;
	vec4_t      color;

	color[0] = 1;
	color[1] = 1;
	color[2] = 1;
	color[3] = 1;

	x = 0.5 * (640 - GIANT_WIDTH * CG_DrawStrlen(string));

	CG_DrawStringExt(x, y, string, color, qtrue, qtrue, GIANT_WIDTH, GIANT_HEIGHT, 0);
}

/*
=================
CG_DrawTourneyScoreboard

Draw the oversize scoreboard for tournements
=================
*/
void CG_DrawOldTourneyScoreboard(void)
{
	const char*      s;
	vec4_t          color;
	int             min, tens, ones;
	clientInfo_t*    ci;
	int             y;
	int             i;

	if (cg_hideScores.integer)
	{
		return ;
	}

	// request more scores regularly
	if (cg.scoresRequestTime + 2000 < cg.time)
	{
		cg.scoresRequestTime = cg.time;
		if (!cg.demoPlayback)
			trap_SendClientCommand("score");
	}
	// getdstatus (dead in freeze, q3msk only) when we did not send score this frame — same 2s cycle; 600 ms min; not during intermission
	else if (!cg.demoPlayback && !cg.intermissionStarted)
		CG_TrySendDstatusRequest();

	color[0] = 1;
	color[1] = 1;
	color[2] = 1;
	color[3] = 1;

	// draw the dialog background
	color[0] = color[1] = color[2] = 0;
	color[3] = 1;
	CG_FillRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, color);

	// print the mesage of the day
	s = CG_ConfigString(CS_MOTD);
	if (!s[0])
	{
		s = "Scoreboard";
	}

	// print optional title
	CG_CenterGiantLine(8, s);

	// print server time
	ones = cg.time / 1000;
	min = ones / 60;
	ones %= 60;
	tens = ones / 10;
	ones %= 10;
	s = va("%i:%i%i", min, tens, ones);

	CG_CenterGiantLine(64, s);


	// print the two scores

	y = 160;
	if (cgs.gametype >= GT_TEAM)
	{
		//
		// teamplay scoreboard
		//
		CG_DrawStringExt(8, y, "Red Team", color, qtrue, qtrue, GIANT_WIDTH, GIANT_HEIGHT, 0);
		s = va("%i", cg.teamScores[0]);
		CG_DrawStringExt(632 - GIANT_WIDTH * strlen(s), y, s, color, qtrue, qtrue, GIANT_WIDTH, GIANT_HEIGHT, 0);

		y += 64;

		CG_DrawStringExt(8, y, "Blue Team", color, qtrue, qtrue, GIANT_WIDTH, GIANT_HEIGHT, 0);
		s = va("%i", cg.teamScores[1]);
		CG_DrawStringExt(632 - GIANT_WIDTH * strlen(s), y, s, color, qtrue, qtrue, GIANT_WIDTH, GIANT_HEIGHT, 0);
	}
	else
	{
		//
		// free for all scoreboard
		//
		for (i = 0 ; i < MAX_CLIENTS ; i++)
		{
			ci = &cgs.clientinfo[i];
			if (!ci->infoValid)
			{
				continue;
			}
			if (ci->team != TEAM_FREE)
			{
				continue;
			}

			CG_DrawStringExt(8, y, ci->name, color, qtrue, qtrue, GIANT_WIDTH, GIANT_HEIGHT, 0);
			s = va("%i", ci->score);
			CG_DrawStringExt(632 - GIANT_WIDTH * strlen(s), y, s, color, qtrue, qtrue, GIANT_WIDTH, GIANT_HEIGHT, 0);
			y += 64;
		}
	}

	cg.scoreBoardShowing = qtrue;
	if (cg_drawAccuracy.integer)
	{
		CG_DrawWeaponStatsWrapper();
	}
	CG_ScoreboardAccuracyStatsRefresh();
}

static void CG_ScoreboardDrawTeamTaskSupportIcon(float headX, float headY, int clientNum)
{
	static const vec4_t teamTaskSupportColor = { 0.0f, 1.0f, 0.0f, 1.0f };
	clientInfo_t* ci;

	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return;
	}

	ci = &cgs.clientinfo[clientNum];
	if (!CG_IS_LOCAL_CLIENT_SPECTATOR() && CG_IS_ENEMY_SIMPLE(ci))
	{
		return;
	}

	if (!cgs.media.circleShader || !CG_ClientSupportsTeamTask(clientNum))
	{
		return;
	}

	trap_R_SetColor(teamTaskSupportColor);
	CG_OSPDrawPic(headX + 1, headY + 2, 3.0f, 3.0f, cgs.media.circleShader);
	trap_R_SetColor(NULL);
}

void CG_OSPDrawClientScore(int x, int y, const score_t* score, const float* color, float fade)
{
	char string[1024];
	clientInfo_t* ci;
	vec3_t  headAngles;

	if (score->client < 0 || score->client >= cgs.maxclients)
	{
		Com_Printf("Bad score->client: %i\n", score->client);
		return;
	}

	ci = &cgs.clientinfo[score->client];

	if (score->client == cg.snap->ps.clientNum)
	{
		vec4_t ourColor;
		localClient = qtrue;
		ourColor[0] = 0.7f;
		ourColor[1] = 0.7f;
		ourColor[2] = 0.7f;
		ourColor[3] = 0.2f * fade;
		CG_FillRect(x + 8, y, 304.0f, 17.0f, ourColor);
	}
	if (ci->powerups & (1 << PW_REDFLAG))
	{
		CG_DrawFlagModel(x + 4, y, 16.0f, 16.0f, TEAM_RED, qfalse);
	}
	else if (ci->powerups & (1 << PW_BLUEFLAG))
	{
		CG_DrawFlagModel(x + 4, y, 16.0f, 16.0f, TEAM_BLUE, qfalse);
	}
	trap_R_SetColor(NULL);

	if (cg_scoreboardShowId.integer)
	{
		Com_sprintf(string, 1024, "%i", score->client);
		CG_OSPDrawString(x + 20, y + 4, string, colorWhite, 6, 10, SCREEN_WIDTH, DS_HRIGHT | DS_SHADOW, NULL);
	}
	VectorClear(headAngles);
	headAngles[1] = 180.0f;
	CG_DrawHead(x + 22, y, 16.0f, 16.0f, score->client, headAngles);

	if (!cg.warmup && cgs.gametype == GT_TEAM && cgs.osp.gameTypeFreeze && cg.snap->ps.stats[ STAT_CLIENTS_READY ] & (1 << score->client))
	{
		CG_OSPDrawPic(x + 22, y, 16.0f, 16.0f, cgs.media.frozenFoeTagShader);
	}

	CG_ScoreboardDrawTeamTaskSupportIcon(x + 22.0f, y, score->client);

	if (score->ping == -1)
	{
		Com_sprintf(string, 1024, " ^2connecting^7      %s", ci->name);
		CG_OSPDrawString(x + 34, y + 2, string, colorWhite, 8, 12, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
	}
	else
	{
		int pingColor = 1;
		if (score->ping < 40)
		{
			pingColor = 7;
		}
		else if (score->ping < 70)
		{
			pingColor = 2;
		}
		else if (score->ping < 100)
		{
			pingColor = 3;
		}
		else if (score->ping < 200)
		{
			pingColor = 8;
		}
		else if (score->ping < 400)
		{
			pingColor = 6;
		}
		Com_sprintf(string, 1024, "%3i", score->score);
		CG_OSPDrawString(x + 46, y, string, color, 12, 16, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
		if (cgs.gametype == GT_TEAM)
		{
			if (cgs.osp.gameTypeFreeze)
			{
				Com_sprintf(string, 1024, "%3i", score->scoreFlags);
			}
			else
			{
				Com_sprintf(string, 1024, "^%i%3i", score->scoreFlags < 0 ? 3 : 7, score->scoreFlags);
			}
			CG_OSPDrawString(x + 90, y + 4, string, color, 8, 12, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
		}
		else
		{
			CG_OSPDrawString(x + 90, y + 4, " 0", color, 8, 12, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
		}
		Com_sprintf(string, 1024, "^%i%3i", pingColor, score->ping);
		CG_OSPDrawString(x + 118, y, string, color, 12, 16, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
		Com_sprintf(string, 1024, "%3i", score->time);
		CG_OSPDrawString(x + 150, y, string, color, 12, 16, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
		Com_sprintf(string, 1024, "%s", &ci->name);
		CG_OSPDrawString(x + 202, y + 4, string, color, 8, 12, 102, DS_HLEFT | DS_SHADOW, NULL);

	}
	if (cgs.clientinfo[score->client].st)
	{
		char* tmp;
		tmp = va(" ^B%sCoach", cgs.clientinfo[0].st == TEAM_RED ? "^1" : "^4");
		CG_OSPDrawString(x, y, tmp, color, 8, 12, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
	}
	if (!cg.warmup && cg.predictedPlayerState.pm_type != PM_INTERMISSION)
	{
		return;
	}
	if (cg.snap->ps.stats[ STAT_CLIENTS_READY ] & (1 << score->client))
	{
		CG_OSPDrawString(x, y, " ^B^3READY", colorWhite, 8, 12, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
	}
	return;
}


void CG_BEDrawTeamClientScore(int x, int y, const score_t* score, const float* color, float fade)
{
	char string[1024];
	float lWidth = 6, lHeight = 10;
	float mWidth = 8, mHeight = 12;
	float bWidth = 12, bHeight = 16;
	clientInfo_t* ci;
	vec3_t  headAngles;
	int font = cgFontIndices.scoreboard;
	int proportional = 0;

	if (score->client < 0 || score->client >= cgs.maxclients)
	{
		Com_Printf("Bad score->client: %i\n", score->client);
		return;
	}

	ci = &cgs.clientinfo[score->client];
	if (score->client == cg.snap->ps.clientNum)
	{
		vec4_t ourColor;
		localClient = qtrue;
		ourColor[0] = 0.7f;
		ourColor[1] = 0.7f;
		ourColor[2] = 0.7f;
		ourColor[3] = 0.2f * fade;
		CG_FillRect(x + 8, y, 304.0f, 17.0f, ourColor);
	}
	if (ci->powerups & (1 << PW_REDFLAG))
	{
		CG_DrawFlagModel(x + 4, y, 16.0f, 16.0f, TEAM_RED, qfalse);
	}
	else if (ci->powerups & (1 << PW_BLUEFLAG))
	{
		CG_DrawFlagModel(x + 4, y, 16.0f, 16.0f, TEAM_BLUE, qfalse);
	}
	trap_R_SetColor(NULL);

	if (cg_scoreboardBE.integer & 1)
	{
		proportional = DS_PROPORTIONAL;
	}

	if (CG_ScoreboardDrawClientPowerups(x, y, 304.0f, (float)x + 10.0f, y + 4.0f, 10.0f, 10.0f, ci))
	{
		/* powerup icon drawn in place of player id */
	}
	else if (cg_scoreboardShowId.integer)
	{
		CG_FormatInt(string, sizeof(string), score->client);
		CG_OSPDrawStringNew(x + 20, y + 4, string, colorWhite, colorBlack, lWidth, lHeight, SCREEN_WIDTH, DS_HRIGHT | proportional | DS_SHADOW, font, NULL, NULL, NULL);
	}
	VectorClear(headAngles);
	headAngles[1] = 180.0f;
	CG_DrawHead(x + 22, y, 16.0f, 16.0f, score->client, headAngles);

	if (!cg.warmup && cgs.gametype == GT_TEAM && cgs.osp.gameTypeFreeze)
	{
		qboolean isFrozen;

		if (cgs.q3msk)
		{
			isFrozen = CG_GetDeadInFreeze(score->client);
		}
		else
		{
			isFrozen = (cg.snap->ps.stats[STAT_CLIENTS_READY] & (1 << score->client)) != 0;
		}

		if (isFrozen)
		{
			CG_OSPDrawPic(x + 22, y, 16.0f, 16.0f, cgs.media.frozenFoeTagShader);
		}
	}

	CG_ScoreboardDrawTeamTaskSupportIcon(x + 22.0f, y, score->client);

	if (score->ping == -1)
	{
		Com_sprintf(string, 1024, " ^2connecting^7      %s", ci->name);
		CG_OSPDrawStringNew(x + 34, y + 2, string, colorWhite, colorBlack, mWidth, mHeight, SCREEN_WIDTH, DS_HLEFT | proportional | DS_SHADOW, font, NULL, NULL, NULL);
	}
	else
	{
		int pingColor = 1;
		if (score->ping < 40)
		{
			pingColor = 7;
		}
		else if (score->ping < 70)
		{
			pingColor = 2;
		}
		else if (score->ping < 100)
		{
			pingColor = 3;
		}
		else if (score->ping < 200)
		{
			pingColor = 8;
		}
		else if (score->ping < 400)
		{
			pingColor = 6;
		}
		Com_sprintf(string, 1024, "%3i", score->score);
		CG_OSPDrawStringNew(x + 80, y, string, color, colorBlack, bWidth, bHeight, SCREEN_WIDTH, DS_HRIGHT | proportional | DS_SHADOW, font, NULL, NULL, NULL);
		if (cgs.gametype == GT_TEAM)
		{
			if (cgs.osp.gameTypeFreeze)
			{
				CG_FormatInt(string, sizeof(string), score->scoreFlags);
			}
			else
			{
				Com_sprintf(string, 1024, "^%i%3i", score->scoreFlags < 0 ? 3 : 7, score->scoreFlags);
			}
			CG_OSPDrawStringNew(x + 112, y + 4, string, color, colorBlack, mWidth, mHeight, SCREEN_WIDTH, DS_HRIGHT | proportional | DS_SHADOW, font, NULL, NULL, NULL);
		}
		else
		{
			CG_OSPDrawStringNew(x + 112, y + 4, "0", color, colorBlack, mWidth, mHeight, SCREEN_WIDTH, DS_HRIGHT | proportional | DS_SHADOW, font, NULL, NULL, NULL);
		}
		Com_sprintf(string, 1024, "^%i%3i", pingColor, score->ping);
		CG_OSPDrawStringNew(x + 152, y, string, color, colorBlack, bWidth, bHeight, SCREEN_WIDTH, DS_HRIGHT | proportional | DS_SHADOW, font, NULL, NULL, NULL);

		CG_FormatInt(string, sizeof(string), score->time);
		CG_OSPDrawStringNew(x + 184, y, string, color, colorBlack, bWidth, bHeight, SCREEN_WIDTH, DS_HRIGHT | proportional | DS_SHADOW, font, NULL, NULL, NULL);

		Com_sprintf(string, 1024, "%s", &ci->name);
		CG_OSPDrawStringNew(x + 202, y + 4, string, color, colorBlack, mWidth, mHeight, 102, DS_HLEFT | proportional | DS_SHADOW, font, NULL, NULL, NULL);

	}
	if (cgs.clientinfo[score->client].st)
	{
		char* tmp;
		tmp = va(" ^B%sCoach", cgs.clientinfo[0].st == TEAM_RED ? "^1" : "^4");
		CG_OSPDrawStringNew(x, y, tmp, color, colorBlack, mWidth, mHeight, SCREEN_WIDTH, DS_HLEFT | proportional | DS_SHADOW, font, NULL, NULL, NULL);
	}
	if (!cg.warmup && cg.predictedPlayerState.pm_type != PM_INTERMISSION)
	{
		return;
	}
	if (cg.snap->ps.stats[ STAT_CLIENTS_READY ] & (1 << score->client))
	{
		CG_OSPDrawStringNew(x + 30, y, "^B^3READY", colorWhite, colorBlack, mWidth, mHeight, SCREEN_WIDTH, DS_HCENTER | proportional | DS_SHADOW, font, NULL, NULL, NULL);
	}
	return;
}

void CG_OSPDrawClientScoreNew(int x, int y, const score_t* score, const float* color, float fade)
{
	if (cg_scoreboardBE.integer)
		CG_BEDrawTeamClientScore(x, y, score, color, fade);
	else
		CG_OSPDrawClientScore(x, y, score, color, fade);
}


int CG_OSPDrawTeamScores(int x, int y, int team, float fade, int maxScores)
{
	int i;
	int maxClients;
	qboolean isCAGame;
	int scoresPrinted = 0;
	clientInfo_t* ci;
	score_t* score;
	vec4_t color = { 1.0f, 1.0f, 1.0f, 1.0f };
	const vec4_t readyColor = { 0.5f, 0.5f, 0.5f, 0.5f };
	color[3] = fade;
	isCAGame = CG_OSPIsGameTypeCA(cgs.gametype);

	// In demo mode, use the actual number of scores available
	maxClients = cg.demoPlayback ? cg.numScores : cg.realNumClients;
	for (i = 0, scoresPrinted = 0; i < maxClients && scoresPrinted < maxScores; ++i)
	{
		score = &cg.scores[i];
		ci = &cgs.clientinfo[score->client];

		// In demo mode, if clientinfo is not valid, skip this entry
		if (cg.demoPlayback && !ci->infoValid)
		{
			continue;
		}

		if (ci->team != team && ci->rt != team)
		{
			continue;
		}

		if (team == TEAM_RED)
		{
			sumPingRed += score->ping;
			sumScoresRed += score->score;
			sumThawsRed += score->scoreFlags;
		}
		else if (team == TEAM_BLUE)
		{
			sumPingBlue += score->ping;
			sumScoresBlue += score->score;
			sumThawsBlue += score->scoreFlags;
		}

		if (team == TEAM_SPECTATOR && ci->rt == TEAM_SPECTATOR)
		{
			int tmp = scoresPrinted / 2;
			if (scoresPrinted % 2 == 0)
			{
				CG_OSPDrawClientScoreNew(x, y + 18 * tmp - 18, score, color, fade);
			}
			else
			{
				CG_OSPDrawClientScoreNew(x + 320, y + 18 * tmp - 18, score, color, fade);
			}
			++scoresPrinted;
		}
		else
		{
			qboolean isReady;
			if (!cg.warmup && cg.predictedPlayerState.pm_type != PM_INTERMISSION &&
			        cgs.gametype == GT_TEAM && cgs.osp.gameTypeFreeze)
			{
				if (cgs.q3msk)
				{
					isReady = CG_GetDeadInFreeze(score->client);
				}
				else
				{
					isReady = (cg.snap->ps.stats[STAT_CLIENTS_READY] & (1 << score->client)) != 0;
				}
			}
			else
			{
				isReady = (cg.snap->ps.stats[STAT_CLIENTS_READY] & (1 << score->client)) != 0;
			}

			if (!isCAGame)
			{
				if (ci->team == team)
				{
					if (!isReady)
					{
						CG_OSPDrawClientScoreNew(x, y + 18 * scoresPrinted++, score, color, fade);
					}
					else
					{
						CG_OSPDrawClientScoreNew(x, y + 18 * scoresPrinted++, score, readyColor, fade);
					}
				}
			}
			else if (team != TEAM_SPECTATOR)
			{
				// draw red/blue teams in CA
				if (ci->team != TEAM_SPECTATOR)
				{
					CG_OSPDrawClientScoreNew(x, y + 18 * scoresPrinted++, score, color, fade);
				}
				else
				{
					CG_OSPDrawClientScoreNew(x, y + 18 * scoresPrinted++, score, readyColor, fade);
				}
			}
			else if (ci->rt == TEAM_SPECTATOR) // redundant but left for clarity
			{
				if (isReady)
				{
					CG_OSPDrawClientScoreNew(x, y + 18 * scoresPrinted++, score, readyColor, fade);
				}
				else
				{
					CG_OSPDrawClientScoreNew(x, y + 18 * scoresPrinted++, score, color, fade);
				}
			}
		}
	}

	return scoresPrinted;
}


qboolean CG_OSPDrawScoretable(void)
{
	vec4_t* color;
	vec4_t colorRect;
	int drewRed;
	int drewBlue;
	int drewSpect;
	int y;
	sumScoresBlue = 0;
	sumScoresRed = 0;
	sumPingBlue = 0;
	sumPingRed = 0;
	sumThawsBlue = 0;
	sumThawsRed = 0;

	if (cg_hideScores.integer)
	{
		return qfalse;
	}

	if (cg_paused.integer)
	{
		return qfalse;
	}
	if ((cgs.gametype == GT_SINGLE_PLAYER) && (cg.predictedPlayerState.pm_type == PM_INTERMISSION))
	{
		return qfalse;
	}
	if (cg.warmup && !cg.showScores && cg.predictedPlayerState.pm_type != PM_INTERMISSION)
	{
		return qfalse;
	}
	if (!cg.showScores && !CG_SCORES_DEAD_AUTO() && cg.predictedPlayerState.pm_type != PM_INTERMISSION)
	{
		color = (vec4_t*)CG_FadeColor(cg.scoreFadeTime, 0xc8);
	}
	else
	{
		color = &colorWhite;
	}

	if (color == NULL)
	{
		cg.killerName[0] = 0;
		return qfalse;
	}

	Vector4Copy(cgs.beRedTeamColor, scoreboard_rtColor);
	Vector4Copy(cgs.beBlueTeamColor, scoreboard_btColor);

	y = 40;
	if (cg.demoPlayback)
	{
		CG_OSPDrawStringNew(SCREEN_WIDTH / 2.0f, 40, "^3Demo Playback", colorWhite, colorBlack, 8, 12, SCREEN_WIDTH, DS_HCENTER | DS_PROPORTIONAL | DS_SHADOW, cgFontIndices.scoreboard, NULL, NULL, NULL);
		// CG_DrawBigString(SCREEN_WIDTH / 2.0f, y, "^3Demo Playback", *color[0], DS_HCENTER | DS_PROPORTIONAL | DS_SHADOW, 2);
	}
	else if (cg.killerName[0])
	{
		CG_OSPDrawStringNew(SCREEN_WIDTH / 2.0f, y, va("Fragged by %s", cg.killerName), colorWhite, colorBlack, 8, 12, SCREEN_WIDTH, DS_HCENTER | DS_PROPORTIONAL | DS_SHADOW, cgFontIndices.scoreboard, NULL, NULL, NULL);
		//      CG_DrawBigString(SCREEN_WIDTH / 2.0f, y, va("Fragged by %s", cg.killerName), *color[0], DS_HCENTER | DS_PROPORTIONAL | DS_SHADOW, 2);
	}


	y = 64;

	CG_OSPAdjustTeamColor(scoreboard_rtColor, colorRect);
	CG_FillRect(8.0f, (float)y, 304.0f, 48.0f, colorRect);

	CG_OSPAdjustTeamColor(scoreboard_btColor, colorRect);
	CG_FillRect(328.0f, (float)y, 304.0f, 48.0f, colorRect);

	CG_OSPDrawField(8, y, cg.teamScores[0]);
	trap_R_SetColor(NULL);
	CG_OSPDrawField(328, y, cg.teamScores[1]);
	trap_R_SetColor(NULL);
	y = 116;

	CG_FontSelect(0);

	{
		char* tmpStr;
		char* tmpArgStr;
		if (cgs.gametype == GT_TEAM)
		{
			if (cgs.osp.gameTypeFreeze)
			{
				tmpArgStr = "THW";
			}
			else if (cgs.killConfirmMode)
			{
				tmpArgStr = "CFM";
			}
			else
			{
				tmpArgStr = "NET";
			}
		}
		else
		{
			tmpArgStr = "PL ";
		}
		tmpStr = va("^1Score %s Ping Min  Name", tmpArgStr);
		CG_OSPDrawString(40, y, tmpStr, colorWhite, 8, 12, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
	}

	{
		char* tmpStr;
		char* tmpArgStr;
		if (cgs.gametype == 0x3)
		{
			if (cgs.osp.gameTypeFreeze != 0)
			{
				tmpArgStr = "THW";
			}
			else if (cgs.killConfirmMode)
			{
				tmpArgStr = "CFM";
			}
			else
			{
				tmpArgStr = "NET";
			}
		}
		else
		{
			tmpArgStr = "PL ";
		}
		tmpStr = va("^4Score %s Ping Min  Name", tmpArgStr);
		CG_OSPDrawString(360, y, tmpStr, colorWhite, 8, 12, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
	}

	y = 140;
	drewRed = CG_OSPDrawTeamScores(0, y, TEAM_RED, *color[0], 12);
	drewBlue = CG_OSPDrawTeamScores(320, y, TEAM_BLUE, *color[0], 12);

	if (drewRed)
	{
		char string[128];
		char* tmpStr;
		if (cgs.gametype >= GT_CTF)
		{
			tmpStr = va("^1Points  Players  AvgPing");
			CG_OSPDrawString(116, 64, tmpStr, colorWhite, 8, 16, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
			Com_sprintf(string, 128, "^3%3i^7  %2i  %3i", sumScoresRed, drewRed, sumPingRed / drewRed);
			CG_OSPDrawString(116, 80, string, colorWhite, 16, 20, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
		}
		else
		{
			if (cgs.gametype == GT_TEAM && !CG_OSPIsGameTypeFreeze() && !cgs.killConfirmMode) // regular TDM
			{
				tmpStr = va("^1Players  AvgPing");
				CG_OSPDrawString(104, 64, tmpStr, colorWhite, 8, 16, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
				Com_sprintf(string, 128, " %2i  %3i", drewRed, sumPingRed / drewRed);
				CG_OSPDrawString(88, 80, string, colorWhite, 16, 20, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
			}
			else if (CG_OSPIsGameTypeFreeze()) // Freeze Tag
			{
				tmpStr = va("^1Scores   Thaws Players");
				CG_OSPDrawString(80, 64, tmpStr, colorWhite, 8, 16, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
				Com_sprintf(string, 128, " %3i %3i  %2i", sumScoresRed, sumThawsRed, drewRed);
				CG_OSPDrawString(64, 80, string, colorWhite, 16, 20, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
			}
			else if (cgs.killConfirmMode) // Kill Confirm
			{
				tmpStr = va("^1Scores    CFM Players");
				CG_OSPDrawString(80, 64, tmpStr, colorWhite, 8, 16, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
				Com_sprintf(string, 128, " %3i %3i  %2i", sumScoresRed, sumThawsRed, drewRed);
				CG_OSPDrawString(64, 80, string, colorWhite, 16, 20, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
			}
		}
	}

	if (drewBlue)
	{
		char string[128];
		char* tmpStr;
		if (cgs.gametype >= GT_CTF)
		{
			tmpStr = va("^4Points  Players  AvgPing");
			CG_OSPDrawString(436, 64, tmpStr, colorWhite, 8, 16, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
			Com_sprintf(string, 128, "^3%3i^7  %2i  %3i", sumScoresBlue, drewBlue, sumPingBlue / drewBlue);
			CG_OSPDrawString(436, 80, string, colorWhite, 16, 20, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
		}
		else if (cgs.gametype == GT_TEAM && !CG_OSPIsGameTypeFreeze() && !cgs.killConfirmMode) // regular TDM
		{
			tmpStr = va("^4Players  AvgPing");
			CG_OSPDrawString(424, 64, tmpStr, colorWhite, 8, 16, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
			Com_sprintf(string, 128, " %2i  %3i", drewBlue, sumPingBlue / drewBlue);
			CG_OSPDrawString(408, 80, string, colorWhite, 16, 20, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
		}
		else if (CG_OSPIsGameTypeFreeze()) // Freeze Tag
		{
			tmpStr = va("^4Scores   Thaws Players");
			CG_OSPDrawString(400, 64, tmpStr, colorWhite, 8, 16, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
			Com_sprintf(string, 128, " %3i %3i  %2i", sumScoresBlue, sumThawsBlue, drewBlue);
			CG_OSPDrawString(384, 80, string, colorWhite, 16, 20, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
		}
		else if (cgs.killConfirmMode) // Kill Confirm
		{
			tmpStr = va("^4Scores    CFM Players");
			CG_OSPDrawString(400, 64, tmpStr, colorWhite, 8, 16, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
			Com_sprintf(string, 128, " %3i %3i  %2i", sumScoresBlue, sumThawsBlue, drewBlue);
			CG_OSPDrawString(384, 80, string, colorWhite, 16, 20, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
		}
	}




	{
		int max;

		max = drewRed < drewBlue ? drewBlue : drewRed;
		y += 18 * max + 18;

		drewRed  = CG_OSPDrawTeamScores(0, y, TEAM_6, *color[0], 8);
		drewBlue = CG_OSPDrawTeamScores(320, y, TEAM_7, *color[0], 8);
	}

	if (drewRed != 0)
	{
		CG_OSPDrawString(60, y - 14, "^1Blue Team Spectator", colorWhite, 8, 12, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
	}
	if (drewBlue != 0)
	{
		CG_OSPDrawString(380, y - 14, "^4Blue Team Spectator", colorWhite, 8, 12, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW, NULL);
	}

	{
		int max;
		vec4_t bgColor;

		max = drewRed < drewBlue ? drewBlue : drewRed;

		y = y + 18 * max + 36;

		CG_OSPAdjustTeamColor(scoreboard_rtColor, bgColor);
		CG_FillRect(8.0f, 112.0f, 304.0f, (float)y - 148, bgColor);

		CG_OSPAdjustTeamColor(scoreboard_btColor, bgColor);
		CG_FillRect(328.0f, 112.0f, 304.0f, (float)y - 148, bgColor);

		drewSpect = CG_OSPDrawTeamScores(0, y, TEAM_SPECTATOR, *color[0], 24);

		if (drewSpect)
		{
			CG_OSPDrawString(SCREEN_WIDTH / 2.0f, y - 32, "Spectator", colorWhite,
			                 8, 12, SCREEN_WIDTH, DS_HCENTER | DS_SHADOW, NULL);

			if ((customScoreboardColorIsSet_spec & 1) == 0)
			{
				bgColor[0] = bgColor[1] = bgColor[2] = 0.5f;
			}
			else
			{
				Vector4Copy(scoreboard_specColor, bgColor);
			}
			bgColor[3] = 0.15f;

			CG_FillRect(8.0f, (float)(y - 34), 624.0f, (float)(9 * drewSpect + 29), bgColor);
		}
	}

	return qtrue;
}

/*
=================
CG_ScoreboardShouldSwapOverlays

cg_myTeam 1/2 may move Rt/Bt overlays to the opposite column.
Free spectator without spectPOV keeps default left=RED / right=BLUE.
CA uses clientinfo.rt (same as CG_UpdateMyTeam).
=================
*/
static qboolean CG_ScoreboardShouldSwapOverlays(void)
{
	const clientInfo_t* localCi;
	team_t ourTeam;
	qboolean isFreeSpectator;

	if (cg.clientNum < 0 || cg.clientNum >= MAX_CLIENTS)
		return qfalse;

	localCi = &cgs.clientinfo[cg.clientNum];
	ourTeam = CG_OSPIsGameTypeCA(cgs.gametype) ? localCi->rt : localCi->team;
	isFreeSpectator = (ourTeam == TEAM_SPECTATOR && !cg_spectPOV.integer);

	return !isFreeSpectator &&
	       ((cg_myTeam.integer == 1 && cgs.beMyTeam == TEAM_BLUE) ||
	        (cg_myTeam.integer == 2 && cgs.beMyTeam == TEAM_RED));
}

void SetScoreboardColors(vec4_t* rtColorHeader, vec4_t* rtColorBody, vec4_t* btColorHeader, vec4_t* btColorBody)
{
	/* Base is effective team colors (scoreboard_rtColor/btColor = beRed/beBlue).
	   If cg_scoreboardRtColors/BtColors are set, they override header/body.
	   cg_myTeam remapping is already applied when filling cgs.beRedTeamColor / cgs.beBlueTeamColor.

	   Here we only decide, for SCOREBOARD COLUMNS, where to apply Rt/Bt overlays:
	   - without cg_myTeam: Rt -> left column (RED), Bt -> right (BLUE)
	   - cg_myTeam 1/2: Rt/Bt may follow my team and swap sides. */

	vec4_t leftHeader, leftBody;
	vec4_t rightHeader, rightBody;
	const qboolean swapOverlays = CG_ScoreboardShouldSwapOverlays();

	/* Base: current effective team colors per column: left RED, right BLUE */
	Vector4Copy(scoreboard_rtColor, leftHeader);
	Vector4Copy(scoreboard_rtColor, leftBody);
	Vector4Copy(scoreboard_btColor, rightHeader);
	Vector4Copy(scoreboard_btColor, rightBody);

	if (!swapOverlays)
	{
		/* Default: Rt overlay on left (RED), Bt on right (BLUE) */
		if ((customScoreboardColorIsSet_red & 1) != 0)
		{
			Vector4Copy(scoreboard_rtColorHeader, leftHeader);
			Vector4Copy(scoreboard_rtColorBody, leftBody);
		}
		if ((customScoreboardColorIsSet_blue & 1) != 0)
		{
			Vector4Copy(scoreboard_btColorHeader, rightHeader);
			Vector4Copy(scoreboard_btColorBody, rightBody);
		}
	}
	else
	{
		/* cg_myTeam 1/2: Rt overlay follows my team and may end up on the right;
		   Bt overlay moves to the opposite column. */
		if ((customScoreboardColorIsSet_red & 1) != 0)
		{
			Vector4Copy(scoreboard_rtColorHeader, rightHeader);
			Vector4Copy(scoreboard_rtColorBody, rightBody);
		}
		if ((customScoreboardColorIsSet_blue & 1) != 0)
		{
			Vector4Copy(scoreboard_btColorHeader, leftHeader);
			Vector4Copy(scoreboard_btColorBody, leftBody);
		}
	}

	Vector4Copy(leftHeader, *rtColorHeader);
	Vector4Copy(leftBody, *rtColorBody);
	Vector4Copy(rightHeader, *btColorHeader);
	Vector4Copy(rightBody, *btColorBody);
}

int proportional = 0;
float bWidth = 16, bHeight = 16;
float bWidth2 = 16, bHeight2 = 20;
float mWidth = 8, mHeight = 12;
float mWidth2 = 8, mHeight2 = 16;
float leftX = 40, rightX = 360;
float pos1X = 40;
float pos2X = 72;
float pos3X = 112;
float pos4X = 144;
float pos5X = 162;
float titlePos1X = 48;
float titlePos2X = 112;
float titlePos3X = 176;
float row1Y = 64;
float row2Y = 80;

static void CG_OSPDrawTeamSummary(
    float baseX,
    int drewPlayers,
    int sumScores,
    int sumThaws,
    int sumPing,
    const vec4_t titleColor,
    int font)
{
	const char* labels[3];
	char values[3][128];
	float posX[3];
	int i, count = 0;
	vec4_t curColor;
	int proportional = (cg_scoreboardBE.integer & 1) ? DS_PROPORTIONAL : 0;


	if (cgs.gametype >= GT_CTF)
	{
		labels[count] = "Points";
		Com_sprintf(values[count], sizeof(values[count]), "%i^7", sumScores);
		posX[count] = titlePos1X;
		count++;

		labels[count] = "Players";
		Com_sprintf(values[count], sizeof(values[count]), "%i", drewPlayers);
		posX[count] = titlePos2X;
		count++;

		labels[count] = "AvgPing";
		Com_sprintf(values[count], sizeof(values[count]), "%i", sumPing / drewPlayers);
		posX[count] = titlePos3X;
		count++;
	}
	else if (cgs.gametype == GT_TEAM && !CG_OSPIsGameTypeFreeze() && !cgs.killConfirmMode)
	{
		labels[count] = "Players";
		Com_sprintf(values[count], sizeof(values[count]), "%i", drewPlayers);
		posX[count] = titlePos2X;
		count++;

		labels[count] = "AvgPing";
		Com_sprintf(values[count], sizeof(values[count]), "%i", sumPing / drewPlayers);
		posX[count] = titlePos3X;
		count++;
	}
	else if (CG_OSPIsGameTypeFreeze() || cgs.killConfirmMode)
	{
		labels[count] = "Scores";
		Com_sprintf(values[count], sizeof(values[count]), "%i", sumScores);
		posX[count] = titlePos1X;
		count++;

		labels[count] = cgs.killConfirmMode ? "CFM" : "Thaws";
		Com_sprintf(values[count], sizeof(values[count]), "%i", sumThaws);
		posX[count] = titlePos2X;
		count++;

		labels[count] = "Players";
		Com_sprintf(values[count], sizeof(values[count]), "%i", drewPlayers);
		posX[count] = titlePos3X;
		count++;
	}

	for (i = 0; i < count; i++)
	{

		if (cg_scoreboardBE.integer & 4)
		{
			Vector4Copy(colorWhite, curColor);
		}
		else
		{
			if (cg_scoreboardBE.integer & 8)
				Vector4Copy(titleColor, curColor);
			else
			{
				if (i == 0)
					Vector4Copy(titleColor, curColor);
				else
					Vector4Copy(colorWhite, curColor);
			}
		}

		CG_OSPDrawStringNew(baseX + posX[i], row1Y, labels[i], curColor, colorBlack,
		                    mWidth2, mHeight2, SCREEN_WIDTH,
		                    DS_HRIGHT | DS_SHADOW | proportional, font, NULL, NULL, NULL);

		CG_OSPDrawStringNew(baseX + posX[i], row2Y, values[i], colorWhite, colorBlack,
		                    bWidth2, bHeight2, SCREEN_WIDTH,
		                    DS_HRIGHT | DS_SHADOW | proportional, font, NULL, NULL, NULL);
	}
}


void CG_OSPDrawScoreHeader(float baseX, float y, vec4_t colorBody, vec4_t colorBlack, int mWidth, int mHeight, int screenWidth, int proportional, int font)
{
	const char* label1 = "Score";
	const char* label2 = (cgs.gametype == GT_TEAM)
	                     ? (cgs.osp.gameTypeFreeze ? "THW" : (cgs.killConfirmMode ? "CFM" : "NET"))
	                     : "PL";
	const char* label3 = "Ping";
	const char* label4 = "Min";
	const char* label5 = "Name";

	vec4_t headerColor1, headerColor2, headerColor3, headerColor4, headerColor5;

	if (cg_scoreboardBE.integer & 8)
	{
		Vector4Copy(colorBody, headerColor1);
		Vector4Copy(colorBody, headerColor2);
		Vector4Copy(colorBody, headerColor3);
		Vector4Copy(colorBody, headerColor4);
		Vector4Copy(colorBody, headerColor5);
	}
	else if (cg_scoreboardBE.integer & 4)
	{
		Vector4Copy(colorWhite, headerColor1);
		Vector4Copy(colorWhite, headerColor2);
		Vector4Copy(colorWhite, headerColor3);
		Vector4Copy(colorWhite, headerColor4);
		Vector4Copy(colorWhite, headerColor5);
	}
	else
	{
		Vector4Copy(colorBody, headerColor1);
		Vector4Copy(colorWhite, headerColor2);
		Vector4Copy(colorWhite, headerColor3);
		Vector4Copy(colorWhite, headerColor4);
		Vector4Copy(colorWhite, headerColor5);
	}

	CG_OSPDrawStringNew(baseX + pos1X, y, label1, headerColor1, colorBlack, mWidth, mHeight, screenWidth,
	                    DS_HRIGHT | proportional | DS_SHADOW, font, NULL, NULL, NULL);
	CG_OSPDrawStringNew(baseX + pos2X, y, label2, headerColor2, colorBlack, mWidth, mHeight, screenWidth,
	                    DS_HRIGHT | proportional | DS_SHADOW, font, NULL, NULL, NULL);
	CG_OSPDrawStringNew(baseX + pos3X, y, label3, headerColor3, colorBlack, mWidth, mHeight, screenWidth,
	                    DS_HRIGHT | proportional | DS_SHADOW, font, NULL, NULL, NULL);
	CG_OSPDrawStringNew(baseX + pos4X, y, label4, headerColor4, colorBlack, mWidth, mHeight, screenWidth,
	                    DS_HRIGHT | proportional | DS_SHADOW, font, NULL, NULL, NULL);
	CG_OSPDrawStringNew(baseX + pos5X, y, label5, headerColor5, colorBlack, mWidth, mHeight, screenWidth,
	                    DS_HLEFT | proportional | DS_SHADOW, font, NULL, NULL, NULL);
}


qboolean CG_BEDrawTeamScoretable(void)
{
	vec4_t* color;
	vec4_t colorRect;
	vec4_t rtColorHeader, rtColorBody;
	vec4_t btColorHeader, btColorBody;
	vec4_t leftTitleColor, rightTitleColor;
	int drewRed;
	int drewBlue;
	int drewSpect;
	int y;
	int font = cgFontIndices.scoreboard;

	sumScoresBlue = 0;
	sumScoresRed = 0;
	sumPingBlue = 0;
	sumPingRed = 0;
	sumThawsBlue = 0;
	sumThawsRed = 0;

	if (cg_hideScores.integer)
	{
		return qfalse;
	}

	if (cg_paused.integer)
	{
		return qfalse;
	}

	if ((cgs.gametype == GT_SINGLE_PLAYER) && (cg.predictedPlayerState.pm_type == PM_INTERMISSION))
	{
		return qfalse;
	}

	if (cg.warmup && !cg.showScores && cg.predictedPlayerState.pm_type != PM_INTERMISSION)
	{
		return qfalse;
	}

	if (!cg.showScores && !CG_SCORES_DEAD_AUTO() && cg.predictedPlayerState.pm_type != PM_INTERMISSION)
	{
		color = (vec4_t*)CG_FadeColor(cg.scoreFadeTime, 0xc8);
	}
	else
	{
		color = &colorWhite;
	}

	if (color == NULL)
	{
		cg.killerName[0] = 0;
		return qfalse;
	}

	y = 40;

	if (cg_scoreboardBE.integer & 1)
	{
		proportional = DS_PROPORTIONAL;
	}
	else
	{
		proportional = 0;
	}

	if (cg.demoPlayback)
	{
		CG_OSPDrawStringNew(SCREEN_WIDTH / 2.0f, y, "^3Demo Playback", *color, colorBlack, bWidth, bHeight, SCREEN_WIDTH, DS_HCENTER | proportional | DS_SHADOW, font, NULL, NULL, NULL);
	}
	else if (cg.killerName[0] && !(cg_scoreboardBE.integer & 32))
	{
		CG_OSPDrawStringNew(SCREEN_WIDTH / 2.0f, y, va("Fragged by %s", cg.killerName), *color, colorBlack, mWidth, bHeight, SCREEN_WIDTH, DS_HCENTER | proportional | DS_SHADOW, font, NULL, NULL, NULL);
	}

	Vector4Copy(cgs.beRedTeamColor, scoreboard_rtColor);
	Vector4Copy(cgs.beBlueTeamColor, scoreboard_btColor);
	CG_RefreshScoreboardTeamColors();

	SetScoreboardColors(&rtColorHeader, &rtColorBody, &btColorHeader, &btColorBody);

	/* Title colors: per-team overrides if set, otherwise follow COLUMN body color.
	   Rt/Bt title overlays must follow my team too when cg_myTeam is 1/2. */
	{
		const qboolean swapOverlays = CG_ScoreboardShouldSwapOverlays();

		if (!swapOverlays)
		{
			/* Rt title on left column, Bt title on right */
			if ((customScoreboardColorIsSet_red & 2) != 0)
				Vector4Copy(scoreboard_rtColorTitle, leftTitleColor);
			else
				Vector4Copy(rtColorBody, leftTitleColor);

			if ((customScoreboardColorIsSet_blue & 2) != 0)
				Vector4Copy(scoreboard_btColorTitle, rightTitleColor);
			else
				Vector4Copy(btColorBody, rightTitleColor);
		}
		else
		{
			/* cg_myTeam 1/2: Rt title moves to my team's column,
			   Bt title to the opposite; fallback still from column body color. */
			if ((customScoreboardColorIsSet_blue & 2) != 0)
				Vector4Copy(scoreboard_btColorTitle, leftTitleColor);
			else
				Vector4Copy(rtColorBody, leftTitleColor);

			if ((customScoreboardColorIsSet_red & 2) != 0)
				Vector4Copy(scoreboard_rtColorTitle, rightTitleColor);
			else
				Vector4Copy(btColorBody, rightTitleColor);
		}
	}

	// Header background
	y = 64;

	CG_OSPAdjustTeamColor(rtColorHeader, colorRect);
	colorRect[3] *= 1.5;
	CG_FillRect(8.0f, (float)y, 304.0f, 48.0f, colorRect);

	CG_OSPAdjustTeamColor(btColorHeader, colorRect);
	colorRect[3] *= 1.5;
	CG_FillRect(328.0f, (float)y, 304.0f, 48.0f, colorRect);

	// main team scores
	if (!(cg_scoreboardBE.integer & 16))
	{
		if (cg_scoreboardBE.integer & 2)
		{
			CG_OSPDrawField(8, y, cg.teamScores[0]);
			trap_R_SetColor(NULL);
			CG_OSPDrawField(328, y, cg.teamScores[1]);
			trap_R_SetColor(NULL);
		}
		else
		{
			CG_OSPDrawStringNew(leftX - 32, 87, va("%d", cg.teamScores[0]), colorWhite, colorBlack, 42, 60, SCREEN_WIDTH, DS_HLEFT | proportional | DS_SHADOW | DS_VCENTER, font, NULL, NULL, NULL);
			CG_OSPDrawStringNew(rightX - 32, 87, va("%d", cg.teamScores[1]), colorWhite, colorBlack, 42, 60, SCREEN_WIDTH, DS_HLEFT | proportional | DS_SHADOW | DS_VCENTER, font, NULL, NULL, NULL);
		}
	}
	y = 116;
	// Header text
	CG_OSPDrawScoreHeader(leftX, y, leftTitleColor, colorBlack, mWidth, mHeight, SCREEN_WIDTH, proportional, font);
	CG_OSPDrawScoreHeader(rightX, y, rightTitleColor, colorBlack, mWidth, mHeight, SCREEN_WIDTH, proportional, font);

	y = 140;
	// Team score lines
	drewRed = CG_OSPDrawTeamScores(0, y, TEAM_RED, *color[0], 32);
	drewBlue = CG_OSPDrawTeamScores(320, y, TEAM_BLUE, *color[0], 32);

	if (drewRed)
	{
		float baseX = (cgs.gametype >= GT_CTF) ? (leftX + 76) :
		              (cgs.gametype == GT_TEAM && !CG_OSPIsGameTypeFreeze()) ? (leftX + 64) :
		              (CG_OSPIsGameTypeFreeze()) ? (leftX + 40) : leftX;
		CG_OSPDrawTeamSummary(baseX, drewRed, sumScoresRed, sumThawsRed, sumPingRed, leftTitleColor, font);
	}

	if (drewBlue)
	{
		float baseX = (cgs.gametype >= GT_CTF) ? (rightX + 76) :
		              (cgs.gametype == GT_TEAM && !CG_OSPIsGameTypeFreeze()) ? (rightX + 64) :
		              (CG_OSPIsGameTypeFreeze()) ? (rightX + 40) : rightX;
		CG_OSPDrawTeamSummary(baseX, drewBlue, sumScoresBlue, sumThawsBlue, sumPingBlue, rightTitleColor, font);
	}

	{
		int max = (drewRed < drewBlue) ? drewBlue : drewRed;
		y += 18 * max + 18;

		drewRed = CG_OSPDrawTeamScores(0, y, TEAM_6, *color[0], 32);
		drewBlue = CG_OSPDrawTeamScores(320, y, TEAM_7, *color[0], 32);
	}

	if (drewRed || drewBlue)
	{
		const char* label1 = NULL;
		const char* label2 = "Team";
		const char* label3 = "Spectator";

		if (drewRed)
		{
			label1 = "Red";
			CG_OSPDrawStringNew(leftX + 20, y - 14, label1, rtColorHeader, colorBlack,
			                    mWidth, mHeight, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW | proportional, font, NULL, NULL, NULL);
			CG_OSPDrawStringNew(leftX + 60, y - 14, label2, colorWhite, colorBlack,
			                    mWidth, mHeight, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW | proportional, font, NULL, NULL, NULL);
			CG_OSPDrawStringNew(leftX + 100, y - 14, label3, colorWhite, colorBlack,
			                    mWidth, mHeight, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW | proportional, font, NULL, NULL, NULL);
		}

		if (drewBlue)
		{
			label1 = "Blue";
			CG_OSPDrawStringNew(rightX + 20, y - 14, label1, btColorHeader, colorBlack,
			                    mWidth, mHeight, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW | proportional, font, NULL, NULL, NULL);
			CG_OSPDrawStringNew(rightX + 60, y - 14, label2, colorWhite, colorBlack,
			                    mWidth, mHeight, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW | proportional, font, NULL, NULL, NULL);
			CG_OSPDrawStringNew(rightX + 100, y - 14, label3, colorWhite, colorBlack,
			                    mWidth, mHeight, SCREEN_WIDTH, DS_HLEFT | DS_SHADOW | proportional, font, NULL, NULL, NULL);
		}
	}

	// BODY
	{
		int max = (drewRed > drewBlue) ? drewRed : drewBlue;
		vec4_t bgColor;

		y += 18 * max + 36;

		CG_OSPAdjustTeamColor(rtColorBody, bgColor);
		CG_FillRect(8.0f, 112.0f, 304.0f, (float)(y - 148), bgColor);

		CG_OSPAdjustTeamColor(btColorBody, bgColor);
		CG_FillRect(328.0f, 112.0f, 304.0f, (float)(y - 148), bgColor);

		drewSpect = CG_OSPDrawTeamScores(0, y, TEAM_SPECTATOR, *color[0], 24);

		if (drewSpect)
		{
			CG_OSPDrawStringNew(SCREEN_WIDTH / 2.0f, y - 32, "Spectator", colorWhite, colorBlack,
			                    mWidth, mHeight, SCREEN_WIDTH, DS_HCENTER | DS_SHADOW | proportional, font, NULL, NULL, NULL);

			if ((customScoreboardColorIsSet_spec & 1) == 0)
			{
				bgColor[0] = bgColor[1] = bgColor[2] = 0.5f;
			}
			else
			{
				Vector4Copy(scoreboard_specColor, bgColor);
			}
			bgColor[3] = 0.15f;

			CG_FillRect(8.0f, (float)(y - 34), 624.0f, (float)(9 * drewSpect + 29), bgColor);
		}
	}

	return qtrue;
}
