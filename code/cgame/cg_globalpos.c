/*
===========================================================================
cg_globalpos.c

Team global WH positions: tinfo zone id + mapdata QLM1.

Copyright (c) 2026 diwoc
===========================================================================
*/

#include "cg_local.h"

/*
=================
CG_GlobalPosFriendMarkersAllowed

Team game with map tinfo locations. Playing clients always; spectators when
cg_drawFriend bit 4, cg_specMode 2, or follow with drawFriend mode (ally markers).
=================
*/
static qboolean CG_GlobalPosFriendMarkersAllowed(void)
{
	qboolean isSpec;

	if (!cg.snap || !cg.teamTinfoLocations || cgs.gametype < GT_TEAM)
	{
		return qfalse;
	}
	isSpec = CG_MARKER_VIEW_IS_SPECTATOR();
	if (isSpec)
	{
		if (CG_DrawFriendForSpecs() || cg_specMode.integer == 2)
		{
			return qtrue;
		}
		if (CG_DrawFriendMode() && (cg.snap->ps.pm_flags & PMF_FOLLOW) &&
		        cg.snap->ps.clientNum >= 0 && cg.snap->ps.clientNum < MAX_CLIENTS)
		{
			return qtrue;
		}
		return qfalse;
	}
	return qtrue;
}

/*
=================
CG_ClientHasDrawablePlayerEntity

True when a live/freeze ET_PLAYER is in the snapshot and CG_Player will draw it
(float sprites + HUD markers included). Team proxy is NOT drawable — it only
supplies origin for markers drawn separately.
=================
*/
static qboolean CG_ClientHasDrawablePlayerEntity(int clientNum)
{
	clientInfo_t* ci;
	centity_t* cent;

	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return qfalse;
	}

	ci = &cgs.clientinfo[clientNum];
	if (!ci->infoValid)
	{
		return qfalse;
	}
	if (!ci->legsModel && !ci->torsoModel && !ci->headModel)
	{
		return qfalse;
	}

	if (ci->isFrozenEnt)
	{
		if (ci->frozenEntity < 0 || ci->frozenEntity >= MAX_GENTITIES)
		{
			return qfalse;
		}
		cent = &cg_entities[ci->frozenEntity];
	}
	else
	{
		cent = &cg_entities[clientNum];
	}

	if (!cent->currentValid || cent->currentState.eType != ET_PLAYER)
	{
		return qfalse;
	}
	if (CG_IS_TEAM_PROXY(cent))
	{
		return qfalse;
	}

	return qtrue;
}

void CG_ClearTeamGlobalPosFrame(void)
{
	int i;

	cg.teamTinfoLocations = qfalse;
	cg.teamMarkerStackCacheTime = -1;
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		cgs.clientinfo[i].globalPos = qfalse;
	}
}

void CG_UpdateTeamGlobalPosFrame(void)
{
	int i;
	clientInfo_t* ci;
	qboolean isSpec;

	if (!cg.snap)
	{
		CG_ClearTeamGlobalPosFrame();
		return;
	}

	if (!CG_MapLocs_Count() || !CG_MapLocs_ServerHasLocationNames())
	{
		CG_ClearTeamGlobalPosFrame();
		return;
	}

	isSpec = CG_MARKER_VIEW_IS_SPECTATOR();

	cg.teamTinfoLocations = qtrue;

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		ci = &cgs.clientinfo[i];
		ci->globalPos = qfalse;

		if (!ci->infoValid)
		{
			continue;
		}
		/* Playing: allies only. Spectator: all non-spectator players. */
		if (!isSpec && CG_CACHED_IS_ENEMY_CI(ci))
		{
			continue;
		}
		if (ci->team == TEAM_SPECTATOR)
		{
			continue;
		}
		if (ci->location <= 0)
		{
			continue;
		}
		if (CG_ClientHasDrawablePlayerEntity(i))
		{
			continue;
		}
		if (ci->teamProxyEntity >= 0 && ci->teamProxyEntity < MAX_GENTITIES)
		{
			centity_t* proxyCent;

			proxyCent = &cg_entities[ci->teamProxyEntity];
			if (proxyCent->currentValid && CG_IS_TEAM_PROXY(proxyCent)
			        && proxyCent->currentState.otherEntityNum == i)
			{
				continue;
			}
		}
		if (CG_MapLocs_GetById(ci->location, ci->globalPosOrigin, NULL, 0))
		{
			ci->globalPos = qtrue;
		}
	}
}

/*
=================
CG_ClientMarkerFromProxy

True when the marker origin of this client comes from his team proxy (out of
PVS): no own player entity in the snapshot, a valid proxy. Drawn dimmed like
global pos, so a far ally is told apart.
=================
*/
qboolean CG_ClientMarkerFromProxy(int clientNum)
{
	clientInfo_t* ci;
	centity_t* cent;

	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return qfalse;
	}
	ci = &cgs.clientinfo[clientNum];
	if (ci->teamProxyEntity < 0 || ci->teamProxyEntity >= MAX_GENTITIES)
	{
		return qfalse;
	}
	cent = &cg_entities[ci->teamProxyEntity];
	if (!cent->currentValid || !CG_IS_TEAM_PROXY(cent) || cent->currentState.otherEntityNum != clientNum)
	{
		return qfalse;
	}
	if (ci->isFrozenEnt && ci->frozenEntity >= 0 && ci->frozenEntity < MAX_GENTITIES)
	{
		cent = &cg_entities[ci->frozenEntity];
		if (cent->currentValid && cent->currentState.eType == ET_PLAYER &&
		        cent->currentState.otherEntityNum == clientNum && !CG_IS_TEAM_PROXY(cent))
		{
			return qfalse;
		}
	}
	else if (!ci->isFrozenEnt)
	{
		cent = &cg_entities[clientNum];
		if (cent->currentValid && cent->currentState.eType == ET_PLAYER)
		{
			return qfalse;
		}
	}
	return qtrue;
}

qboolean CG_ClientTeamMarkerOrigin(int clientNum, vec3_t out)
{
	clientInfo_t* ci;
	centity_t* cent;

	if (!out || clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return qfalse;
	}

	ci = &cgs.clientinfo[clientNum];

	if (ci->isFrozenEnt)
	{
		if (ci->frozenEntity >= 0 && ci->frozenEntity < MAX_GENTITIES)
		{
			cent = &cg_entities[ci->frozenEntity];
			if (cent->currentValid && cent->currentState.eType == ET_PLAYER &&
			        cent->currentState.otherEntityNum == clientNum &&
			        !CG_IS_TEAM_PROXY(cent))
			{
				VectorCopy(cent->lerpOrigin, out);
				return qtrue;
			}
		}
	}
	else
	{
		cent = &cg_entities[clientNum];
		if (cent->currentValid && cent->currentState.eType == ET_PLAYER
		        && !CG_IS_TEAM_PROXY(cent))
		{
			VectorCopy(cent->lerpOrigin, out);
			return qtrue;
		}
	}

	if (ci->teamProxyEntity >= 0 && ci->teamProxyEntity < MAX_GENTITIES)
	{
		cent = &cg_entities[ci->teamProxyEntity];
		if (cent->currentValid && CG_IS_TEAM_PROXY(cent)
		        && cent->currentState.otherEntityNum == clientNum)
		{
			VectorCopy(cent->lerpOrigin, out);
			return qtrue;
		}
	}

	if (ci->globalPos)
	{
		VectorCopy(ci->globalPosOrigin, out);
		return qtrue;
	}

	return qfalse;
}

static qboolean CG_TeamMarkerSameStackPoint(const clientInfo_t* a, const vec3_t oa, const clientInfo_t* b, const vec3_t ob)
{
	if (a->globalPos && b->globalPos && a->location > 0 && a->location == b->location)
	{
		return qtrue;
	}
	return DistanceSquared(oa, ob) < (72.0f * 72.0f);
}

/*
=================
CG_TeamMarkerStackSortKey

Vertical stack order at one marker point (0 = bottom on screen):
  dead, then frozen, then alive.
=================
*/
static int CG_TeamMarkerStackSortKey(int clientNum)
{
	clientInfo_t* ci;
	centity_t* cent;
	qboolean dead;

	ci = &cgs.clientinfo[clientNum];

	if (CG_ClientMarkerIsFrozen(ci))
	{
		return 1;
	}

	if (ci->globalPos)
	{
		dead = (ci->health <= 0);
	}
	else
	{
		cent = &cg_entities[clientNum];
		if (cent->currentValid && cent->currentState.eType == ET_PLAYER &&
		        (cent->currentState.eFlags & EF_DEAD))
		{
			dead = qtrue;
		}
		else
		{
			dead = (ci->health <= 0);
		}
	}

	if (dead)
	{
		return 0;
	}
	return 2;
}

/*
=================
CG_FillTeamMarkerStackIndex

Allies sharing a tinfo zone or the same world origin get 0,1,2…
sorted dead / frozen / alive (0 = lowest on screen), then clientNum.
=================
*/
static void CG_FillTeamMarkerStackIndex(int stackIndex[MAX_CLIENTS], int stackGroupSize[MAX_CLIENTS], qboolean gameModeNotSpectator)
{
	vec3_t origins[MAX_CLIENTS];
	int sortKey[MAX_CLIENTS];
	int active[MAX_CLIENTS];
	int nActive;
	int i;
	int k;
	int ii;
	int jj;
	int ci;
	int cj;

	memset(stackIndex, 0, MAX_CLIENTS * sizeof(stackIndex[0]));
	if (stackGroupSize)
	{
		memset(stackGroupSize, 0, MAX_CLIENTS * sizeof(stackGroupSize[0]));
	}

	if (!cg.snap)
	{
		return;
	}

	nActive = 0;
	for (k = 0; k < cg.numValidClients; k++)
	{
		clientInfo_t* info;

		i = cg.validClients[k];
		if (i == cg.snap->ps.clientNum)
		{
			continue;
		}

		info = &cgs.clientinfo[i];
		if (gameModeNotSpectator && CG_CACHED_IS_ENEMY_CI(info))
		{
			continue;
		}
		if (info->team == TEAM_SPECTATOR)
		{
			continue;
		}
		if (!CG_ClientTeamMarkerOrigin(i, origins[i]))
		{
			continue;
		}
		sortKey[i] = CG_TeamMarkerStackSortKey(i);
		active[nActive++] = i;
	}

	/* Over the active clients only, instead of all 64x64 slots. */
	for (ii = 0; ii < nActive; ii++)
	{
		ci = active[ii];
		for (jj = 0; jj < nActive; jj++)
		{
			cj = active[jj];
			if (!CG_TeamMarkerSameStackPoint(&cgs.clientinfo[ci], origins[ci], &cgs.clientinfo[cj], origins[cj]))
			{
				continue;
			}
			if (stackGroupSize)
			{
				stackGroupSize[ci]++;
			}
			if (cj == ci)
			{
				continue;
			}
			if (sortKey[cj] < sortKey[ci] || (sortKey[cj] == sortKey[ci] && cj < ci))
			{
				stackIndex[ci]++;
			}
		}
	}
}

int CG_TeamMarkerStackEffectiveSize(int clientNum)
{
	int           n;
	vec3_t        origin;
	clientInfo_t* ci;
	int           i;
	vec3_t        dropOrigin;
	int           drops[2];
	int           dropCount;

	if (clientNum < 0 || clientNum >= MAX_CLIENTS)
	{
		return 0;
	}

	n = cg.teamMarkerStackGroupSize[clientNum];
	if (n < 1)
	{
		return n;
	}

	ci = &cgs.clientinfo[clientNum];
	if (!ci->infoValid || !CG_ClientTeamMarkerOrigin(clientNum, origin))
	{
		return n;
	}

	dropCount = CG_WorldFlags_GetStackDropClients(drops);
	for (i = 0; i < dropCount; i++)
	{
		const clientInfo_t* dropCi = &cgs.clientinfo[drops[i]];

		if (!dropCi->infoValid)
		{
			continue;
		}
		if (!CG_ClientTeamMarkerOrigin(drops[i], dropOrigin))
		{
			if (!dropCi->globalPos)
			{
				continue;
			}
			VectorCopy(dropCi->globalPosOrigin, dropOrigin);
		}
		if (CG_TeamMarkerSameStackPoint(ci, origin, dropCi, dropOrigin))
		{
			return n + 1;
		}
	}

	return n;
}

#define TEAM_MARKER_STACK_REFRESH_MS 16

void CG_EnsureTeamMarkerStackCache(qboolean gameModeNotSpectator)
{
	/* The layout only says who stands together: it can wait a few frames. Time going back means a killcam. */
	if (cg.time >= cg.teamMarkerStackCacheTime && cg.time - cg.teamMarkerStackCacheTime < TEAM_MARKER_STACK_REFRESH_MS &&
	        cg.teamMarkerStackCacheAlliesOnly == gameModeNotSpectator)
	{
		return;
	}

	CG_FillTeamMarkerStackIndex(cg.teamMarkerStackIndex, cg.teamMarkerStackGroupSize, gameModeNotSpectator);
	cg.teamMarkerStackCacheTime = cg.time;
	cg.teamMarkerStackCacheAlliesOnly = gameModeNotSpectator;
}

/*
followTeamFilter: only clients of this team, or TEAM_SPECTATOR for no such limit.
useEnemyFilter: when there is no followTeamFilter, drop enemies.
*/
static void CG_GlobalPosFriendFloatSpritePick(int clientNum, clientInfo_t* ci, qboolean* wantShow,
        qhandle_t* friendShader, float** friendColor, qboolean useTeamFoeWh, qboolean useTeamFrozen,
        int followTeamFilter, qboolean useEnemyFilter, int drawMode, qboolean isCA)
{
	qboolean isFrozenTinfo;
	int otherTeam;

	*wantShow = qfalse;
	*friendShader = 0;
	*friendColor = NULL;

	if (CG_ClientHasDrawablePlayerEntity(clientNum))
	{
		return;
	}

	if (!ci->globalPos)
	{
		return;
	}
	if (ci->infoValid && ci->team == TEAM_SPECTATOR)
	{
		return;
	}
	if (ci->infoValid && followTeamFilter != TEAM_SPECTATOR)
	{
		otherTeam = isCA ? ci->rt : ci->team;
		if (otherTeam != followTeamFilter)
		{
			return;
		}
	}
	else if (ci->infoValid && useEnemyFilter && CG_CACHED_IS_ENEMY_CI(ci))
	{
		return;
	}

	isFrozenTinfo = CG_ClientInfoIsFreezeTinfoFrozen(ci);
	if ((ci->health <= 0 && !isFrozenTinfo) ||
	        (cg.teamMarkers.drawTeamTasks && cg.teamMarkers.clientHasOverhead[clientNum]))
	{
		return;
	}

	if (isFrozenTinfo)
	{
		if (!cg.teamMarkers.clientHasFrozenAllyMarkNear[clientNum] &&
		        (drawMode == 2 || cg_teamFrozenFoe.integer || drawMode == 1))
		{
			if (!useTeamFrozen && cg_teamFrozenFoe.integer)
			{
				*friendShader = cgs.media.frozenFoeTagShader;
			}
			else if (useTeamFoeWh && (cg_friendsWallhack.integer & 1) &&
			         cg_friendsWallhackFrozen.integer && useTeamFrozen)
			{
				*friendShader = cg_friendsWallhackFrozen.integer ?
				                cgs.media.frozenFoeTagShaderWallhack : cgs.media.frozenFoeTagShader;
			}
			else
			{
				*friendShader = cgs.media.frozenFoeTagShader;
			}
		}
	}
	else if (drawMode != 2)
	{
		*friendShader = (useTeamFoeWh && (cg_friendsWallhack.integer & 1)) ?
		                cgs.media.friendShaderWallhack : cgs.media.friendShader;
		*friendColor = ((cg_healthColorLevels.integer & 2) || ci->health <= 0) ?
		               NULL : (float*)cg.healthColorByClient[clientNum];
	}

	*wantShow = (*friendShader != 0);
}

/*
Spectators who see only the followed player's team. Returns qfalse when nobody can be shown,
and leaves followTeam alone when there is no such limit.
*/
static qboolean CG_GlobalPosFollowTeamForSpec(qboolean isCA, int* followTeam)
{
	const qboolean following = (cg.snap->ps.pm_flags & PMF_FOLLOW) &&
	                           cg.snap->ps.clientNum >= 0 && cg.snap->ps.clientNum < MAX_CLIENTS;
	const clientInfo_t* followCi;

	if (cg_specMode.integer == 2 ? !following : CG_DrawFriendForSpecs())
	{
		return qtrue;
	}
	if (!following)
	{
		return qfalse;
	}
	followCi = &cgs.clientinfo[cg.snap->ps.clientNum];
	if (!followCi->infoValid)
	{
		return qfalse;
	}
	*followTeam = isCA ? followCi->rt : followCi->team;
	return *followTeam != TEAM_SPECTATOR;
}

static void CG_AddStackDropFlagSprites(qboolean isSpec)
{
	int drops[2];
	int dropCount;
	int i;

	dropCount = CG_WorldFlags_GetStackDropClients(drops);
	for (i = 0; i < dropCount; i++)
	{
		const int clientNum = drops[i];
		clientInfo_t* ci = &cgs.clientinfo[clientNum];
		vec3_t spriteOrigin;
		vec4_t dropColor;
		int n;

		if (clientNum == cg.snap->ps.clientNum || !ci->globalPos)
		{
			continue;
		}
		if (ci->infoValid && (ci->team == TEAM_SPECTATOR || (!isSpec && CG_CACHED_IS_ENEMY_CI(ci))))
		{
			continue;
		}

		VectorCopy(ci->globalPosOrigin, spriteOrigin);
		n = CG_TeamMarkerStackEffectiveSize(clientNum);
		if (n > 1)
		{
			const float step = 0.6f * (CG_FloatSpriteRadiusAtDist(ci->globalPosOrigin,
			                           cg_floatSpriteMinSize.value, cg_floatSpriteMaxDist.integer, 0.0f) * 2.0f);

			spriteOrigin[2] += (n - 1) * (step * 0.5f);
		}
		CG_WorldFlags_GetStackDropFlagColor(clientNum, dropColor);
		CG_AddFloatSpriteAtOriginParams(spriteOrigin, clientNum, cgs.media.teamTasksFlag, dropColor,
		                                cg_floatSpriteMinSize.value, cg_floatSpriteMaxDist.integer,
		                                GLOBAL_POS_DRAW_ALPHA, 0.0f);
	}
}

void CG_AddGlobalPosFriendFloatSprites(void)
{
	int i;
	int k;
	clientInfo_t* ci;
	qboolean      useTeamFoeWh;
	qboolean      useTeamFrozen;
	qboolean      wantShow;
	qboolean      isSpec;
	qhandle_t     friendShader;
	float*        friendColor;
	vec3_t        spriteOrigin;
	int           followTeamFilter;
	qboolean      useEnemyFilter;
	qboolean      isCA;
	int           drawMode;
	qboolean      drawFriends;

	if (!CG_DrawFriendMode() || !CG_GlobalPosFriendMarkersAllowed())
	{
		return;
	}

	isSpec = CG_MARKER_VIEW_IS_SPECTATOR();
	useTeamFoeWh = CG_BE_FEATURE_ENABLED(CG_BE_TEAM_FOE_WH);
	useTeamFrozen = CG_BE_FEATURE_ENABLED(CG_BE_TEAM_FROZEN);

	CG_EnsureTeamMarkerStackCache(!isSpec);

	followTeamFilter = TEAM_SPECTATOR;
	useEnemyFilter = !isSpec;
	isCA = CG_OSPIsGameTypeCA(cgs.gametype);
	drawMode = CG_DrawFriendMode();
	drawFriends = !isSpec || CG_GlobalPosFollowTeamForSpec(isCA, &followTeamFilter);

	CG_AddStackDropFlagSprites(isSpec);

	if (!drawFriends)
	{
		return;
	}

	for (k = 0; k < cg.numValidClients; k++)
	{
		int n;
		int idx;
		float step;

		i = cg.validClients[k];
		ci = &cgs.clientinfo[i];
		if (i == cg.snap->ps.clientNum || !ci->globalPos)
		{
			continue;
		}

		CG_GlobalPosFriendFloatSpritePick(i, ci, &wantShow, &friendShader, &friendColor,
		                                  useTeamFoeWh, useTeamFrozen, followTeamFilter,
		                                  useEnemyFilter, drawMode, isCA);
		if (!wantShow)
		{
			continue;
		}

		VectorCopy(ci->globalPosOrigin, spriteOrigin);
		n = CG_TeamMarkerStackEffectiveSize(i);
		if (n > 1)
		{
			idx = cg.teamMarkerStackIndex[i];
			step = 0.6f * (CG_FloatSpriteRadiusAtDist(ci->globalPosOrigin,
			               cg_floatSpriteMinSize.value, cg_floatSpriteMaxDist.integer, 0.0f) * 2.0f);
			spriteOrigin[2] += (idx * 2 - (n - 1)) * (step * 0.5f);
		}

		CG_AddFloatSpriteAtOriginParams(spriteOrigin, i, friendShader, friendColor,
		                                cg_floatSpriteMinSize.value, cg_floatSpriteMaxDist.integer,
		                                GLOBAL_POS_DRAW_ALPHA, 0.0f);
	}
}

void CG_DrawGlobalPosFriendHudMarkers(void)
{
	int i;
	int k;
	clientInfo_t* ci;
	qboolean useTeamFrozen;
	qboolean useTeamFoeWh;
	qboolean isSpec;

	if (!CG_GlobalPosFriendMarkersAllowed())
	{
		return;
	}

	isSpec = CG_MARKER_VIEW_IS_SPECTATOR();
	useTeamFrozen = CG_BE_FEATURE_ENABLED(CG_BE_TEAM_FROZEN);
	useTeamFoeWh = CG_BE_FEATURE_ENABLED(CG_BE_TEAM_FOE_WH);

	{
		CG_EnsureTeamMarkerStackCache(!isSpec);

		for (k = 0; k < cg.numValidClients; k++)
		{
			int angle;
			int n;
			int idx;
			qboolean isFrozenTinfo;

			i = cg.validClients[k];
			ci = &cgs.clientinfo[i];
			if (!cg.snap || i == cg.snap->ps.clientNum || !ci->globalPos)
			{
				continue;
			}
			if (CG_ClientHasDrawablePlayerEntity(i))
			{
				continue;
			}
			if (ci->infoValid && ci->team == TEAM_SPECTATOR)
			{
				continue;
			}
			if (ci->infoValid && isSpec)
			{
				if (cg_specMode.integer == 2)
				{
					if ((cg.snap->ps.pm_flags & PMF_FOLLOW) &&
					        cg.snap->ps.clientNum >= 0 && cg.snap->ps.clientNum < MAX_CLIENTS)
					{
						clientInfo_t* followCi;
						int followTeam;
						int otherTeam;
						qboolean isCA;

						followCi = &cgs.clientinfo[cg.snap->ps.clientNum];
						if (!followCi->infoValid)
						{
							continue;
						}
						isCA = CG_OSPIsGameTypeCA(cgs.gametype);
						followTeam = isCA ? followCi->rt : followCi->team;
						otherTeam = isCA ? ci->rt : ci->team;
						if (followTeam == TEAM_SPECTATOR || otherTeam != followTeam)
						{
							continue;
						}
					}
				}
				else if (!CG_DrawFriendForSpecs())
				{
					clientInfo_t* followCi;
					int followTeam;
					int otherTeam;
					qboolean isCA;

					if (!(cg.snap->ps.pm_flags & PMF_FOLLOW) ||
					        cg.snap->ps.clientNum < 0 || cg.snap->ps.clientNum >= MAX_CLIENTS)
					{
						continue;
					}
					followCi = &cgs.clientinfo[cg.snap->ps.clientNum];
					if (!followCi->infoValid)
					{
						continue;
					}
					isCA = CG_OSPIsGameTypeCA(cgs.gametype);
					followTeam = isCA ? followCi->rt : followCi->team;
					otherTeam = isCA ? ci->rt : ci->team;
					if (followTeam == TEAM_SPECTATOR || otherTeam != followTeam)
					{
						continue;
					}
				}
			}
			else if (ci->infoValid && CG_CACHED_IS_ENEMY_CI(ci))
			{
				continue;
			}

			isFrozenTinfo = CG_ClientInfoIsFreezeTinfoFrozen(ci);
			if (ci->health <= 0 && !isFrozenTinfo)
			{
				continue;
			}

			n = CG_TeamMarkerStackEffectiveSize(i);
			idx = cg.teamMarkerStackIndex[i];
			if (n > 1)
			{
				angle = 270 + (idx * 2 - (n - 1)) * 7;
			}
			else
			{
				angle = 270;
			}
			CG_FriendHudMarkerAtOriginExt(ci->globalPosOrigin, ci, i, isFrozenTinfo, useTeamFrozen, useTeamFoeWh, angle, GLOBAL_POS_DRAW_ALPHA, qfalse);
		}
	}
}
