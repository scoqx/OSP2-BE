// OSP2-BE server additions (ported from ruthless): beinfo client command and
// team proxy entities.

#include "g_local.h"

/*
=================
G_BE_Cmd_Beinfo_f

"beinfo a0 .. a7" from an OSP2-BE client (sent once CS_OSP2BE_SUPPORTED is 1).
Only BE_INFO_TEAM_PROXY is used here; the other fields are stored for later.
Missing arguments are 0.
=================
*/
void G_BE_Cmd_Beinfo_f( gentity_t *ent ) {
	char	arg[MAX_TOKEN_CHARS];
	int		i, argc;

	if ( !ent->client ) {
		return;
	}
	argc = trap_Argc();
	for ( i = 0; i < BE_INFO_NUM; i++ ) {
		if ( i + 1 < argc ) {
			trap_Argv( i + 1, arg, sizeof( arg ) );
			ent->client->pers.beInfo[i] = atoi( arg );
		} else {
			ent->client->pers.beInfo[i] = 0;
		}
	}
}

/*
=================
G_BE_SetSupportedConfigstring

CS_OSP2BE_SUPPORTED tells OSP2-BE clients to send beinfo.
=================
*/
void G_BE_SetSupportedConfigstring( void ) {
	trap_SetConfigstring( CS_OSP2BE_SUPPORTED, "1" );
}

/*
==============================================================================

Team proxy: lean ET_PLAYER entities with the position of a teammate the viewer
cannot see (out of PVS), for the OSP2-BE team indicator / friends wallhack.
Format matches ruthless (s.otherEntityNum = owner, s.otherEntityNum2 =
TEAM_PROXY_MARKER, EF_NODRAW), so the client draws it as it does there.

Recipients are chosen with SVF_CLIENTMASK | SVF_BROADCAST: needs maxclients <= 32
(the engine drops the map when a client >= 32 meets a masked entity) and an
engine that knows SVF_CLIENTMASK (id's 1.32 ignores it and would broadcast the
entity to everyone, enemies included).

==============================================================================
*/

static gentity_t	*teamProxies[MAX_CLIENTS];
static int			teamProxyEngine = -1;	// -1 unknown, 0 no SVF_CLIENTMASK, 1 ok

/*
=================
G_TeamProxy_EngineOk

The id builds report "Q3 1.32", "Q3 1.32b", "Q3 1.32c" (or older); Quake3e and
its forks "Q3 1.32e"; ioq3 / qalive their own names. All but id's have
SVF_CLIENTMASK.
=================
*/
static qboolean G_TeamProxy_EngineOk( void ) {
	char	version[MAX_CVAR_VALUE_STRING];

	if ( teamProxyEngine < 0 ) {
		trap_Cvar_VariableStringBuffer( "version", version, sizeof( version ) );
		teamProxyEngine = 1;
		if ( !Q_strncmp( version, "Q3 ", 3 ) ) {
			if ( Q_strncmp( version + 3, "1.32", 4 )
				|| version[7] < 'e' || version[7] > 'z' ) {
				teamProxyEngine = 0;
				G_Printf( "g_teamProxy: engine \"%s\" has no SVF_CLIENTMASK, team proxy disabled\n", version );
			}
		}
	}
	return teamProxyEngine ? qtrue : qfalse;
}

// G_InitGame: g_entities was cleared, forget the old pointers
void G_TeamProxy_Init( void ) {
	memset( teamProxies, 0, sizeof( teamProxies ) );
}

void G_TeamProxy_Free( int clientNum ) {
	gentity_t	*proxy;

	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
		return;
	}
	proxy = teamProxies[clientNum];
	if ( !proxy ) {
		return;
	}
	teamProxies[clientNum] = NULL;
	if ( proxy->inuse && proxy->parent == g_entities + clientNum ) {
		G_FreeEntity( proxy );
	}
}

/*
=================
G_TeamProxy_OwnerActive

A living team player, or a frozen one (then his body's origin).
=================
*/
static qboolean G_TeamProxy_OwnerActive( gentity_t *player, vec3_t origin ) {
	gclient_t	*client;
	team_t		team;

	client = player->client;
	if ( !client || client->pers.connected != CON_CONNECTED || is_spectator( client ) ) {
		return qfalse;
	}
	team = client->sess.sessionTeam;
	if ( g_gametype.integer < GT_TEAM ) {
		if ( team != TEAM_FREE ) {
			return qfalse;
		}
	} else if ( team != TEAM_RED && team != TEAM_BLUE ) {
		return qfalse;
	}

	if ( player->frozen && player->target_ent && player->target_ent->inuse ) {
		VectorCopy( player->target_ent->r.currentOrigin, origin );
		return qtrue;
	}

	if ( player->health <= 0 || client->ps.stats[STAT_HEALTH] <= 0 ) {
		return qfalse;
	}
	VectorCopy( client->ps.origin, origin );
	return qtrue;
}

/*
=================
G_TeamProxy_ViewerWants

Opted-in OSP2-BE clients: teammates in team games, spectators in every mode
(never living players in FFA).
=================
*/
static qboolean G_TeamProxy_ViewerWants( gentity_t *viewer, gentity_t *owner ) {
	team_t	team;

	if ( viewer == owner || !viewer->client
		|| viewer->client->pers.connected != CON_CONNECTED
		|| !viewer->client->pers.beInfo[BE_INFO_TEAM_PROXY] ) {
		return qfalse;
	}
	team = viewer->client->sess.sessionTeam;
	if ( team == TEAM_SPECTATOR ) {
		return qtrue;
	}
	if ( g_gametype.integer < GT_TEAM ) {
		return qfalse;
	}
	return ( team == owner->client->sess.sessionTeam ) ? qtrue : qfalse;
}

static void G_TeamProxy_Update( gentity_t *player ) {
	gentity_t	*proxy, *viewer;
	vec3_t		origin, viewOrigin;
	int			clientNum, mask, i;

	clientNum = player - g_entities;
	if ( !G_TeamProxy_OwnerActive( player, origin ) ) {
		G_TeamProxy_Free( clientNum );
		return;
	}

	mask = 0;
	for ( i = 0; i < level.maxclients; i++ ) {
		viewer = g_entities + i;
		if ( !G_TeamProxy_ViewerWants( viewer, player ) ) {
			continue;
		}
		VectorCopy( viewer->client->ps.origin, viewOrigin );
		viewOrigin[2] += viewer->client->ps.viewheight;
		if ( trap_InPVS( viewOrigin, origin ) ) {
			continue;	// the real player entity reaches him
		}
		mask |= ( 1 << i );
	}

	proxy = teamProxies[clientNum];
	if ( !mask ) {
		if ( proxy ) {
			trap_UnlinkEntity( proxy );
			proxy->r.svFlags = SVF_NOCLIENT;
			proxy->r.singleClient = 0;
		}
		return;
	}

	if ( !proxy ) {
		proxy = G_Spawn();
		if ( !proxy ) {
			return;
		}
		proxy->classname = "teamproxy";
		proxy->parent = player;
		proxy->r.contents = 0;
		proxy->clipmask = 0;
		proxy->takedamage = qfalse;
		VectorClear( proxy->r.mins );
		VectorClear( proxy->r.maxs );
		memset( &proxy->s, 0, sizeof( proxy->s ) );
		teamProxies[clientNum] = proxy;
	}

	// lean state; TR_INTERPOLATE so cgame lerps it like a player
	proxy->s.eType = ET_PLAYER;
	proxy->s.number = proxy - g_entities;
	proxy->s.clientNum = clientNum;
	proxy->s.otherEntityNum = clientNum;
	proxy->s.otherEntityNum2 = TEAM_PROXY_MARKER;
	proxy->s.eFlags = EF_NODRAW;
	proxy->s.weapon = WP_NONE;
	proxy->s.pos.trType = TR_INTERPOLATE;
	VectorCopy( origin, proxy->s.pos.trBase );
	SnapVector( proxy->s.pos.trBase );
	VectorCopy( origin, proxy->r.currentOrigin );
	proxy->s.apos.trType = TR_INTERPOLATE;
	VectorCopy( player->client->ps.viewangles, proxy->s.apos.trBase );

	proxy->r.svFlags = SVF_CLIENTMASK | SVF_BROADCAST;
	proxy->r.singleClient = mask;
	trap_LinkEntity( proxy );
}

/*
=================
G_TeamProxy_RunFrame

Called once per server frame after the clients' end frame.
=================
*/
void G_TeamProxy_RunFrame( void ) {
	int		i;
	qboolean	on;

	on = g_teamProxy.integer && level.maxclients <= 32 && !level.intermissiontime
		&& G_TeamProxy_EngineOk();

	for ( i = 0; i < level.maxclients; i++ ) {
		if ( !on || !g_entities[i].inuse ) {
			G_TeamProxy_Free( i );
			continue;
		}
		G_TeamProxy_Update( g_entities + i );
	}
}
