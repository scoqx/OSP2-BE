/*
===========================================================================
beui_serverlist.c - server list for the new browser

The engine keeps the lists and pings them (cls.globalServers[4096],
localServers, favoriteServers). This module only:
  - starts refreshes (globalservers / localservers / favourites sync),
  - drives LAN_UpdateVisiblePings while a refresh runs,
  - copies answered servers into a compact cache (re-reading an entry
    only when its ping changed),
  - builds the filtered + sorted index the table draws from.

Favourites live in cvars server1..server32 like the classic browser
(MAX_FAVORITESERVERS); the engine favourite list is synced from them.

History (be_browserHistory): the servers the player connected to, in
beconfigs/history.txt, one address per line, oldest first. The engine pings
arbitrary addresses only in its favourite list, so the History tab puts the
history there and the other tabs (and the main menu cards) put the
favourites back.
===========================================================================
*/

#include "../beui_local.h"

/* LAN traps present in ui_syscalls but not declared in ui_local.h */
void trap_LAN_MarkServerVisible(int source, int n, qboolean visible);
void trap_LAN_ResetPings(int n);
void trap_LAN_RemoveServer(int source, const char* addr);
int  trap_LAN_GetServerPing(int source, int n);

#define BSL_MAX_SERVERS       MAX_GLOBAL_SERVERS
#define BSL_REBUILD_MS        250
#define BSL_REFRESH_TIMEOUT   20000
#define BSL_SETTLE_MS         1500
#define BSL_HASH_SIZE         8192      /* power of 2, > 2 * BSL_MAX_SERVERS */
#define BSL_MAX_PICKS         64
#define BSL_HISTORY_FILE      "beconfigs/history.txt"

typedef struct
{
	beuiServer_t servers[BSL_MAX_SERVERS];  /* by engine index n */
	int          cachedPing[BSL_MAX_SERVERS];
	int          index[BSL_MAX_SERVERS];    /* filtered + sorted group heads, into servers[] */
	int          numIndex;

	/*
	Copies of one server (same name and mode, several addresses) are one row:
	a group. The members of group g are members[groupStart[g] .. + groupCount[g]],
	by ping; the head (the row, the copy Connect goes to) is the copy the player
	picked, else the favourite one with the lowest ping, else the lowest ping.
	Favourites / History tabs and be_browserGroup 0: every server is a group of its own.
	*/
	int          groupOf[BSL_MAX_SERVERS];  /* by engine index, -1: filtered out */
	int          groupStart[BSL_MAX_SERVERS];
	int          groupCount[BSL_MAX_SERVERS];
	int          members[BSL_MAX_SERVERS];
	int          numGroups;
	int          hash[BSL_HASH_SIZE];       /* group + 1, 0 - free */
	char         picks[BSL_MAX_PICKS][MAX_ADDRESSLENGTH_BEUI];   /* copies chosen in a group, newest last */
	int          numPicks;
	int          numEngine;                 /* last engine count, -1 waiting */
	int          numResponded;

	int          source;
	qboolean     refreshing;
	int          refreshStart;
	int          lastRebuild;
	qboolean     dirty;

	char         search[64];
	int          gametypeMask;              /* 0 = all */
	int          modMask;                   /* 1 << BEUI_MOD_*, 0 = all */
	qboolean     showEmpty;
	qboolean     showFull;
	int          maxPing;
	int          sortKey;
	qboolean     sortDesc;

	char         favourites[MAX_FAVORITESERVERS][MAX_ADDRESSLENGTH_BEUI];
	int          numFavourites;

	char         history[BEUI_HISTORY_MAX][MAX_ADDRESSLENGTH_BEUI];   /* oldest first */
	int          numHistory;
	qboolean     engineHistory;             /* the engine favourite list holds the history */
} beuiServerList_t;

static beuiServerList_t bsl;

/* --------------------------------------------------------------------- */
/* helpers                                                               */
/* --------------------------------------------------------------------- */

static int BSL_EngineSource(void)
{
	switch (bsl.source)
	{
		case BEUI_SRC_LAN:        return AS_LOCAL;
		case BEUI_SRC_FAVOURITES: return AS_FAVORITES;
		case BEUI_SRC_HISTORY:    return AS_FAVORITES;
		default:                  return AS_GLOBAL;
	}
}

/* Favourites / History: the player's own addresses, listed even when they do not answer */
static qboolean BSL_OwnList(void)
{
	return (bsl.source == BEUI_SRC_FAVOURITES || bsl.source == BEUI_SRC_HISTORY) ? qtrue : qfalse;
}

static qboolean BSL_Contains(const char* text, const char* pattern)
{
	int i, j;

	if (!*pattern)
	{
		return qtrue;
	}
	for (i = 0; text[i]; i++)
	{
		for (j = 0; pattern[j]; j++)
		{
			char a = text[i + j];
			char b = pattern[j];

			if (!a)
			{
				return qfalse;
			}
			if (a >= 'A' && a <= 'Z') a += 'a' - 'A';
			if (b >= 'A' && b <= 'Z') b += 'a' - 'A';
			if (a != b)
			{
				break;
			}
		}
		if (!pattern[j])
		{
			return qtrue;
		}
	}
	return qfalse;
}

/* --------------------------------------------------------------------- */
/* favourites (cvars server1..server32)                                  */
/* --------------------------------------------------------------------- */

static void BSL_LoadFavourites(void)
{
	int i;

	bsl.numFavourites = 0;
	for (i = 0; i < MAX_FAVORITESERVERS; i++)
	{
		char adr[MAX_ADDRESSLENGTH_BEUI];

		trap_Cvar_VariableStringBuffer(va("server%d", i + 1), adr, sizeof(adr));
		if (!adr[0])
		{
			continue;
		}
		Q_strncpyz(bsl.favourites[bsl.numFavourites], adr, sizeof(bsl.favourites[0]));
		bsl.numFavourites++;
	}
}

void BEUI_SL_LoadFavourites(void)
{
	BSL_LoadFavourites();
}

static void BSL_SaveFavourites(void)
{
	int i;

	for (i = 0; i < MAX_FAVORITESERVERS; i++)
	{
		trap_Cvar_Set(va("server%d", i + 1), i < bsl.numFavourites ? bsl.favourites[i] : "");
	}
}

qboolean BEUI_SL_IsFavourite(const char* addr)
{
	int i;

	for (i = 0; i < bsl.numFavourites; i++)
	{
		if (!Q_stricmp(bsl.favourites[i], addr))
		{
			return qtrue;
		}
	}
	return qfalse;
}

static qboolean BSL_InList(char list[][MAX_ADDRESSLENGTH_BEUI], int count, const char* addr)
{
	int i;

	for (i = 0; i < count; i++)
	{
		if (!Q_stricmp(list[i], addr))
		{
			return qtrue;
		}
	}
	return qfalse;
}

/* engine favourite list := list (the favourites or the history) */
static void BSL_SyncEngineList(char list[][MAX_ADDRESSLENGTH_BEUI], int count)
{
	char adr[MAX_ADDRESSLENGTH_BEUI];
	int  n;
	int  i;

	n = trap_LAN_GetServerCount(AS_FAVORITES);
	for (i = n - 1; i >= 0; i--)
	{
		trap_LAN_GetServerAddressString(AS_FAVORITES, i, adr, sizeof(adr));
		if (adr[0] && !BSL_InList(list, count, adr))
		{
			trap_LAN_RemoveServer(AS_FAVORITES, adr);
		}
	}
	for (i = 0; i < count; i++)
	{
		trap_LAN_AddServer(AS_FAVORITES, list[i], list[i]);
	}
}

/* engine favourite list := cvars */
static void BSL_SyncEngineFavourites(void)
{
	BSL_SyncEngineList(bsl.favourites, bsl.numFavourites);
	bsl.engineHistory = qfalse;
}

static void BSL_SyncEngineHistory(void)
{
	BSL_SyncEngineList(bsl.history, bsl.numHistory);
	bsl.engineHistory = qtrue;
}

static void BSL_UpdateFavouriteFlags(void)
{
	int i;
	int n = bsl.numEngine > 0 ? bsl.numEngine : 0;

	for (i = 0; i < n; i++)
	{
		bsl.servers[i].favourite = BEUI_SL_IsFavourite(bsl.servers[i].addr);
	}
}

int BEUI_SL_FavouriteIndex(const char* addr)
{
	int i;

	for (i = 0; i < bsl.numFavourites; i++)
	{
		if (!Q_stricmp(bsl.favourites[i], addr))
		{
			return i;
		}
	}
	return -1;
}

/* drag in the Favourites tab: put addr before (or after) target, save server1.. */
void BEUI_SL_MoveFavourite(const char* addr, const char* target, qboolean after)
{
	char moved[MAX_ADDRESSLENGTH_BEUI];
	int  from = BEUI_SL_FavouriteIndex(addr);
	int  to;
	int  i;

	if (from < 0 || !target || !Q_stricmp(addr, target))
	{
		return;
	}
	Q_strncpyz(moved, bsl.favourites[from], sizeof(moved));
	for (i = from; i < bsl.numFavourites - 1; i++)
	{
		Q_strncpyz(bsl.favourites[i], bsl.favourites[i + 1], sizeof(bsl.favourites[0]));
	}
	bsl.numFavourites--;

	to = BEUI_SL_FavouriteIndex(target);
	if (to < 0)
	{
		to = bsl.numFavourites;
	}
	else if (after)
	{
		to++;
	}
	for (i = bsl.numFavourites; i > to; i--)
	{
		Q_strncpyz(bsl.favourites[i], bsl.favourites[i - 1], sizeof(bsl.favourites[0]));
	}
	Q_strncpyz(bsl.favourites[to], moved, sizeof(bsl.favourites[0]));
	bsl.numFavourites++;
	BSL_SaveFavourites();
	bsl.dirty = qtrue;
}

qboolean BEUI_SL_ToggleFavourite(const char* addr)
{
	int i;

	if (!addr || !addr[0])
	{
		return qfalse;
	}

	for (i = 0; i < bsl.numFavourites; i++)
	{
		if (!Q_stricmp(bsl.favourites[i], addr))
		{
			/* remove, keep the order of the rest */
			for (; i < bsl.numFavourites - 1; i++)
			{
				Q_strncpyz(bsl.favourites[i], bsl.favourites[i + 1], sizeof(bsl.favourites[0]));
			}
			bsl.numFavourites--;
			BSL_SaveFavourites();
			if (bsl.source != BEUI_SRC_HISTORY)   /* there the engine list is the history */
			{
				trap_LAN_RemoveServer(AS_FAVORITES, addr);
			}
			BSL_UpdateFavouriteFlags();
			bsl.dirty = qtrue;
			return qfalse;
		}
	}

	if (bsl.numFavourites >= MAX_FAVORITESERVERS)
	{
		Com_Printf("^3Favourites are full (%d servers)\n", MAX_FAVORITESERVERS);
		return qfalse;
	}
	Q_strncpyz(bsl.favourites[bsl.numFavourites], addr, sizeof(bsl.favourites[0]));
	bsl.numFavourites++;
	BSL_SaveFavourites();
	if (bsl.source != BEUI_SRC_HISTORY)
	{
		trap_LAN_AddServer(AS_FAVORITES, addr, addr);
	}
	BSL_UpdateFavouriteFlags();
	bsl.dirty = qtrue;
	return qtrue;
}

/* --------------------------------------------------------------------- */
/* cache                                                                 */
/* --------------------------------------------------------------------- */

void BEUI_SL_ReadInfo(int src, int n, beuiServer_t* s)
{
	char          info[MAX_STRING_CHARS];
	const char*   v;

	trap_LAN_GetServerInfo(src, n, info, sizeof(info));
	memset(s, 0, sizeof(*s));

	trap_LAN_GetServerAddressString(src, n, s->addr, sizeof(s->addr));
	Q_strncpyz(s->name, Info_ValueForKey(info, "hostname"), sizeof(s->name));
	Q_strncpyz(s->nameClean, s->name, sizeof(s->nameClean));
	Q_CleanStr(s->nameClean);
	if (!s->nameClean[0])
	{
		Q_strncpyz(s->nameClean, s->addr, sizeof(s->nameClean));
	}
	Q_strncpyz(s->map, Info_ValueForKey(info, "mapname"), sizeof(s->map));
	Q_CleanStr(s->map);
	Q_strlwr(s->map);

	v = Info_ValueForKey(info, "game");
	Q_strncpyz(s->game, *v ? v : "baseq3", sizeof(s->game));

	s->gametype = atoi(Info_ValueForKey(info, "gametype"));
	s->clients = atoi(Info_ValueForKey(info, "clients"));
	s->maxClients = atoi(Info_ValueForKey(info, "sv_maxclients"));
	s->humans = atoi(Info_ValueForKey(info, "g_humanplayers"));
	s->needPass = atoi(Info_ValueForKey(info, "g_needpass")) ? qtrue : qfalse;
	s->punkbuster = atoi(Info_ValueForKey(info, "punkbuster")) ? qtrue : qfalse;
	s->ping = trap_LAN_GetServerPing(src, n);
	s->favourite = BEUI_SL_IsFavourite(s->addr);
	s->valid = qtrue;
}

static void BSL_ReadServer(int src, int n)
{
	beuiServer_t* s = &bsl.servers[n];

	BEUI_SL_ReadInfo(src, n, s);
	bsl.cachedPing[n] = s->ping;
}

static int QDECL BSL_Compare(const void* a, const void* b)
{
	const beuiServer_t* s1 = &bsl.servers[*(const int*)a];
	const beuiServer_t* s2 = &bsl.servers[*(const int*)b];
	int r = 0;

	switch (bsl.sortKey)
	{
		case BEUI_SORT_FAVOURITE:
			/* Favourites: server1.. order (drag to change); History: oldest first;
			   elsewhere favourites first */
			if (bsl.source == BEUI_SRC_FAVOURITES)
			{
				r = BEUI_SL_FavouriteIndex(s1->addr) - BEUI_SL_FavouriteIndex(s2->addr);
			}
			else if (bsl.source == BEUI_SRC_HISTORY)
			{
				r = BEUI_SL_HistoryIndex(s1->addr) - BEUI_SL_HistoryIndex(s2->addr);
			}
			else
			{
				r = (s2->favourite ? 1 : 0) - (s1->favourite ? 1 : 0);
			}
			break;
		case BEUI_SORT_NAME:
			r = Q_stricmp(s1->nameClean, s2->nameClean);
			break;
		case BEUI_SORT_MAP:
			r = Q_stricmp(s1->map, s2->map);
			break;
		case BEUI_SORT_GAMETYPE:
			r = s1->gametype - s2->gametype;
			break;
		case BEUI_SORT_PLAYERS:
			r = s1->clients - s2->clients;
			break;
		case BEUI_SORT_MOD:
			r = Q_stricmp(s1->game, s2->game);
			break;
		case BEUI_SORT_PING:
		default:
			r = s1->ping - s2->ping;
			break;
	}

	if (!r)
	{
		/* stable-ish fallback: ping, then name */
		r = s1->ping - s2->ping;
		if (!r)
		{
			r = Q_stricmp(s1->nameClean, s2->nameClean);
		}
		return r;
	}
	return bsl.sortDesc ? -r : r;
}

/* "game" of the serverinfo: empty / baseq3, osp*, cpma*, anything else */
int BEUI_SL_ModOf(const char* game)
{
	if (!game[0] || !Q_stricmp(game, "baseq3"))
	{
		return BEUI_MOD_BASEQ3;
	}
	if (!Q_stricmpn(game, "osp", 3))
	{
		return BEUI_MOD_OSP;
	}
	if (!Q_stricmpn(game, "cpma", 4))
	{
		return BEUI_MOD_CPMA;
	}
	return BEUI_MOD_OTHER;
}

static qboolean BSL_Passes(const beuiServer_t* s)
{
	qboolean favourites = BSL_OwnList();

	if (!s->valid)
	{
		return qfalse;
	}
	/* favourites and history are listed even when they do not answer */
	if (!favourites)
	{
		if (s->ping <= 0)
		{
			return qfalse;
		}
		if (s->ping > bsl.maxPing)
		{
			return qfalse;
		}
		if (!Q_stricmp(s->game, "q3ut4") || s->punkbuster)
		{
			return qfalse;
		}
	}
	if (bsl.modMask && !(bsl.modMask & (1 << BEUI_SL_ModOf(s->game))))
	{
		return qfalse;
	}
	if (bsl.gametypeMask && !(bsl.gametypeMask & (1 << s->gametype)))
	{
		return qfalse;
	}
	if (!bsl.showEmpty && s->clients == 0 && !favourites)
	{
		return qfalse;
	}
	if (!bsl.showFull && s->maxClients > 0 && s->clients >= s->maxClients && !favourites)
	{
		return qfalse;
	}
	if (bsl.search[0] &&
	        !BSL_Contains(s->nameClean, bsl.search) &&
	        !BSL_Contains(s->map, bsl.search) &&
	        !BSL_Contains(s->addr, bsl.search) &&
	        !BSL_Contains(s->game, bsl.search))
	{
		return qfalse;
	}
	return qtrue;
}

/* --------------------------------------------------------------------- */
/* copies of one server                                                  */
/* --------------------------------------------------------------------- */

static int BSL_PickIndex(const char* addr)
{
	int i;

	for (i = 0; i < bsl.numPicks; i++)
	{
		if (!Q_stricmp(bsl.picks[i], addr))
		{
			return i;
		}
	}
	return -1;
}

static void BSL_RemovePick(int i)
{
	for (; i < bsl.numPicks - 1; i++)
	{
		Q_strncpyz(bsl.picks[i], bsl.picks[i + 1], sizeof(bsl.picks[0]));
	}
	bsl.numPicks--;
}

/* name (no colors, any case), mode and map */
static unsigned BSL_GroupHash(const beuiServer_t* s)
{
	unsigned    h = 5381u + (unsigned)s->gametype * 31u;
	const char* p;

	for (p = s->nameClean; *p; p++)
	{
		char c = *p;

		if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
		h = h * 33u + (unsigned char)c;
	}
	h = h * 33u + '/';
	for (p = s->map; *p; p++)
	{
		h = h * 33u + (unsigned char)*p;   /* map is lowercase already */
	}
	return h;
}

static qboolean BSL_SameGroup(const beuiServer_t* a, const beuiServer_t* b)
{
	return (a->gametype == b->gametype && !Q_stricmp(a->nameClean, b->nameClean) &&
	        !strcmp(a->map, b->map)) ? qtrue : qfalse;
}

/* the servers that pass the filters, as groups; bsl.index := one head per group (unsorted) */
static void BSL_Group(int n)
{
	qboolean group = (be_browserGroup.integer && !BSL_OwnList()) ? qtrue : qfalse;
	int      g;
	int      i;
	int      k;

	bsl.numGroups = 0;
	if (group)
	{
		memset(bsl.hash, 0, sizeof(bsl.hash));
	}

	/* 1: group of every passing server */
	for (i = 0; i < n; i++)
	{
		const beuiServer_t* s = &bsl.servers[i];

		bsl.groupOf[i] = -1;
		if (!BSL_Passes(s))
		{
			continue;
		}
		g = -1;
		if (group)
		{
			unsigned h = BSL_GroupHash(s) & (BSL_HASH_SIZE - 1);

			while (bsl.hash[h])
			{
				int other = bsl.hash[h] - 1;

				if (BSL_SameGroup(s, &bsl.servers[bsl.members[other]]))
				{
					g = other;
					break;
				}
				h = (h + 1) & (BSL_HASH_SIZE - 1);
			}
			if (g < 0)
			{
				bsl.hash[h] = bsl.numGroups + 1;
			}
		}
		if (g < 0)
		{
			/* new group: members[g] holds its first server until step 2 */
			g = bsl.numGroups++;
			bsl.groupCount[g] = 0;
			bsl.members[g] = i;
		}
		bsl.groupOf[i] = g;
		bsl.groupCount[g]++;
	}

	/* 2: members of each group side by side */
	k = 0;
	for (g = 0; g < bsl.numGroups; g++)
	{
		bsl.groupStart[g] = k;
		k += bsl.groupCount[g];
		bsl.groupCount[g] = 0;
	}
	for (i = 0; i < n; i++)
	{
		g = bsl.groupOf[i];
		if (g >= 0)
		{
			bsl.members[bsl.groupStart[g] + bsl.groupCount[g]++] = i;
		}
	}

	/* 3: by ping (no answer last), head */
	bsl.numIndex = 0;
	for (g = 0; g < bsl.numGroups; g++)
	{
		int* m = &bsl.members[bsl.groupStart[g]];
		int  count = bsl.groupCount[g];
		int  head = -1;
		int  headPick = -1;

		for (i = 1; i < count; i++)
		{
			int v = m[i];
			int pv = bsl.servers[v].ping > 0 ? bsl.servers[v].ping : 99999;

			for (k = i - 1; k >= 0; k--)
			{
				int pk = bsl.servers[m[k]].ping > 0 ? bsl.servers[m[k]].ping : 99999;

				if (pk <= pv)
				{
					break;
				}
				m[k + 1] = m[k];
			}
			m[k + 1] = v;
		}

		if (count > 1)
		{
			/* the newest pick wins */
			for (i = 0; i < count; i++)
			{
				int p = BSL_PickIndex(bsl.servers[m[i]].addr);

				if (p > headPick)
				{
					headPick = p;
					head = m[i];
				}
			}
			for (i = 0; head < 0 && i < count; i++)
			{
				if (bsl.servers[m[i]].favourite)
				{
					head = m[i];
				}
			}
		}
		bsl.index[bsl.numIndex++] = head >= 0 ? head : m[0];
	}
}

static void BSL_Rebuild(void)
{
	int src = BSL_EngineSource();
	int n;
	int i;

	n = trap_LAN_GetServerCount(src);
	if (n > BSL_MAX_SERVERS)
	{
		n = BSL_MAX_SERVERS;
	}

	if (n < bsl.numEngine)
	{
		/* the list shrank (new master answer): re-read everything;
		   growing lists keep their indices, only new entries are read */
		for (i = 0; i < BSL_MAX_SERVERS; i++)
		{
			bsl.cachedPing[i] = -2;
		}
	}
	bsl.numEngine = n;

	bsl.numResponded = 0;
	for (i = 0; i < n; i++)
	{
		int ping = trap_LAN_GetServerPing(src, i);

		if (ping != bsl.cachedPing[i])
		{
			BSL_ReadServer(src, i);
		}
		if (bsl.servers[i].ping > 0)
		{
			bsl.numResponded++;
		}
	}

	BSL_Group(n);
	qsort(bsl.index, bsl.numIndex, sizeof(bsl.index[0]), BSL_Compare);

	bsl.lastRebuild = uis.realtime;
	bsl.dirty = qfalse;
}

/* forget everything cached (source switch, screen open, new refresh) */
static void BSL_ResetCache(void)
{
	int i;

	for (i = 0; i < BSL_MAX_SERVERS; i++)
	{
		bsl.servers[i].valid = qfalse;
		bsl.cachedPing[i] = -2;
	}
	bsl.numEngine = -2;
	bsl.numIndex = 0;
	bsl.numResponded = 0;
}

void BEUI_SL_SyncFavourites(void)
{
	BSL_LoadFavourites();
	BSL_SyncEngineFavourites();
}

/* --------------------------------------------------------------------- */
/* history (beconfigs/history.txt)                                       */
/* --------------------------------------------------------------------- */

qboolean BEUI_SL_HistoryEnabled(void)
{
	trap_Cvar_Update(&be_browserHistory);
	return be_browserHistory.integer ? qtrue : qfalse;
}

/* tabs shown: History only while it is on */
int BEUI_SL_NumSources(void)
{
	return BEUI_SL_HistoryEnabled() ? BEUI_SRC_COUNT : BEUI_SRC_HISTORY;
}

/* drop entry i, keep the order of the rest */
static void BSL_HistoryRemoveAt(int i)
{
	for (; i < bsl.numHistory - 1; i++)
	{
		Q_strncpyz(bsl.history[i], bsl.history[i + 1], sizeof(bsl.history[0]));
	}
	bsl.numHistory--;
}

/* append (the oldest dropped when full); an address already there moves to the end */
static void BSL_HistoryPut(const char* addr)
{
	int i = BEUI_SL_HistoryIndex(addr);

	if (i >= 0)
	{
		BSL_HistoryRemoveAt(i);
	}
	if (bsl.numHistory >= BEUI_HISTORY_MAX)
	{
		BSL_HistoryRemoveAt(0);
	}
	Q_strncpyz(bsl.history[bsl.numHistory++], addr, sizeof(bsl.history[0]));
}

static void BSL_LoadHistory(void)
{
	static char  buf[BEUI_HISTORY_MAX * 4 * MAX_ADDRESSLENGTH_BEUI];
	fileHandle_t f;
	int          len;
	char*        p;
	char*        tok;

	bsl.numHistory = 0;
	len = trap_FS_FOpenFile(BSL_HISTORY_FILE, &f, FS_READ);
	if (!f)
	{
		return;
	}
	if (len <= 0 || len >= (int)sizeof(buf))
	{
		trap_FS_FCloseFile(f);
		return;
	}
	trap_FS_Read(buf, len, f);
	trap_FS_FCloseFile(f);
	buf[len] = 0;

	/* oldest first: the last BEUI_HISTORY_MAX of them stay */
	p = buf;
	for (;;)
	{
		tok = COM_ParseExt(&p, qtrue);
		if (!tok[0])
		{
			break;
		}
		if (strlen(tok) < MAX_ADDRESSLENGTH_BEUI)
		{
			BSL_HistoryPut(tok);
		}
	}
}

static void BSL_SaveHistory(void)
{
	fileHandle_t f;
	int          i;

	trap_FS_FOpenFile(BSL_HISTORY_FILE, &f, FS_WRITE);
	if (!f)
	{
		return;
	}
	for (i = 0; i < bsl.numHistory; i++)
	{
		const char* line = va("%s\n", bsl.history[i]);

		trap_FS_Write(line, (int)strlen(line), f);
	}
	trap_FS_FCloseFile(f);
}

/* 0.. oldest first, -1 if not there */
int BEUI_SL_HistoryIndex(const char* addr)
{
	int i;

	for (i = 0; i < bsl.numHistory; i++)
	{
		if (!Q_stricmp(bsl.history[i], addr))
		{
			return i;
		}
	}
	return -1;
}

int BEUI_SL_NumHistory(void)
{
	return bsl.numHistory;
}

/* connected to addr (connect screen): it becomes the newest entry; the file is
   written at once, the ui is restarted when the map loads */
void BEUI_SL_AddHistory(const char* addr)
{
	char adr[MAX_ADDRESSLENGTH_BEUI];

	if (!addr || !addr[0] || !Q_stricmp(addr, "localhost") || !BEUI_SL_HistoryEnabled())
	{
		return;
	}
	/* an IP as the engine writes it (ip:port), so it matches the lists; a name as typed */
	if (!BEUI_FavDns_Get(addr, adr, sizeof(adr)))
	{
		Q_strncpyz(adr, addr, sizeof(adr));
	}
	if (strchr(adr, ' ') || strchr(adr, '"'))
	{
		return;
	}
	BSL_LoadHistory();
	BSL_HistoryPut(adr);
	BSL_SaveHistory();
	bsl.dirty = qtrue;
}

void BEUI_SL_ClearHistory(void)
{
	bsl.numHistory = 0;
	BSL_SaveHistory();
	if (bsl.source == BEUI_SRC_HISTORY)
	{
		BSL_SyncEngineHistory();
		bsl.refreshing = qfalse;
		BSL_ResetCache();
		BSL_Rebuild();
	}
}

/* --------------------------------------------------------------------- */
/* display helpers (browser, main menu cards)                            */
/* --------------------------------------------------------------------- */

const char* BEUI_GametypeName(int gt)
{
	switch (gt)
	{
		case GT_FFA:          return "FFA";
		case GT_TOURNAMENT:   return "1v1";
		case GT_SINGLE_PLAYER:return "SP";
		case GT_TEAM:         return "TDM";
		case GT_CTF:          return "CTF";
		case GT_CA:           return "CA";
	}
	return va("GT%d", gt);
}

/* freeze is a mode of its own for the player: Freezetag (TDM), Freeze CTF */
const char* BEUI_GametypeNameFreeze(int gt, int freeze)
{
	if (freeze && gt == GT_TEAM)
	{
		return "Freezetag";
	}
	if (freeze && gt == GT_CTF)
	{
		return "Freeze CTF";
	}
	return BEUI_GametypeName(gt);
}

void BEUI_PingColor(int ping, vec4_t out)
{
	if (ping <= 0)
	{
		Vector4Copy(uik_theme.textDim, out);
	}
	else if (ping < 60)
	{
		Vector4Set(out, 0.45f, 1.0f, 0.45f, 1.0f);
	}
	else if (ping < 120)
	{
		Vector4Set(out, 1.0f, 0.9f, 0.35f, 1.0f);
	}
	else
	{
		Vector4Set(out, 1.0f, 0.4f, 0.35f, 1.0f);
	}
}

/* --------------------------------------------------------------------- */
/* refresh                                                               */
/* --------------------------------------------------------------------- */

void BEUI_SL_Refresh(void)
{
	char protocol[24];

	bsl.refreshing = qtrue;
	bsl.refreshStart = uis.realtime;
	BSL_ResetCache();

	switch (bsl.source)
	{
		case BEUI_SRC_LAN:
			trap_Cmd_ExecuteText(EXEC_APPEND, "localservers\n");
			break;

		case BEUI_SRC_FAVOURITES:
			BSL_LoadFavourites();
			BSL_SyncEngineFavourites();
			trap_LAN_ResetPings(AS_FAVORITES);
			break;

		case BEUI_SRC_HISTORY:
			BSL_LoadFavourites();   /* the stars */
			BSL_LoadHistory();
			BSL_SyncEngineHistory();
			trap_LAN_ResetPings(AS_FAVORITES);
			break;

		default:
			protocol[0] = '\0';
			trap_Cvar_VariableStringBuffer("debug_protocol", protocol, sizeof(protocol));
			if (!protocol[0])
			{
				Com_sprintf(protocol, sizeof(protocol), "%d", (int)trap_Cvar_VariableValue("protocol"));
			}
			trap_Cmd_ExecuteText(EXEC_APPEND, va("globalservers 0 %s full empty\n", protocol));
			break;
	}
}

void BEUI_SL_Frame(void)
{
	if (bsl.refreshing)
	{
		int src = BSL_EngineSource();
		int n = trap_LAN_GetServerCount(src);
		qboolean pinging = qfalse;

		if (n > 0)
		{
			int i;

			/* new entries arrive with ping -1; make sure the engine pings them */
			for (i = (bsl.numEngine > 0 ? bsl.numEngine : 0); i < n && i < BSL_MAX_SERVERS; i++)
			{
				trap_LAN_MarkServerVisible(src, i, qtrue);
			}
			pinging = trap_LAN_UpdateVisiblePings(src);
		}

		if ((!pinging && n >= 0 && uis.realtime - bsl.refreshStart > BSL_SETTLE_MS) ||
		        uis.realtime - bsl.refreshStart > BSL_REFRESH_TIMEOUT)
		{
			bsl.refreshing = qfalse;
			bsl.dirty = qtrue;
		}
	}

	if (bsl.dirty || (bsl.refreshing && uis.realtime - bsl.lastRebuild > BSL_REBUILD_MS))
	{
		BSL_Rebuild();
	}
}

/* --------------------------------------------------------------------- */
/* public                                                                */
/* --------------------------------------------------------------------- */

/* Favourites and History keep their own sort (default: order), Internet / LAN share one */
static const char* BSL_SortCvar(qboolean desc)
{
	switch (bsl.source)
	{
		case BEUI_SRC_FAVOURITES: return desc ? "be_browserFavSortDesc" : "be_browserFavSort";
		case BEUI_SRC_HISTORY:    return desc ? "be_browserHistSortDesc" : "be_browserHistSort";
	}
	return desc ? "be_browserSortDesc" : "be_browserSort";
}

static void BSL_LoadSort(void)
{
	bsl.sortKey = (int)trap_Cvar_VariableValue(BSL_SortCvar(qfalse));
	bsl.sortDesc = trap_Cvar_VariableValue(BSL_SortCvar(qtrue)) ? qtrue : qfalse;
}

void BEUI_SL_Open(void)
{
	/* PLAY opens the list chosen in the settings, 0: the last one used
	   (not the player's choice: not kept in menu.cfg, so trap_ and not UIK_) */
	if (be_browserStartTab.integer >= 1 && be_browserStartTab.integer <= BEUI_SRC_COUNT &&
	        be_browserStartTab.integer - 1 != be_browserSource.integer)
	{
		trap_Cvar_SetValue("be_browserSource", be_browserStartTab.integer - 1);
		trap_Cvar_Update(&be_browserSource);
	}
	bsl.source = be_browserSource.integer;
	if (bsl.source < 0 || bsl.source >= BEUI_SL_NumSources())
	{
		bsl.source = BEUI_SRC_INTERNET;
	}
	bsl.gametypeMask = be_browserGametypes.integer;
	bsl.modMask = be_browserMods.integer;
	bsl.showEmpty = be_browserEmpty.integer ? qtrue : qfalse;
	bsl.showFull = be_browserFull.integer ? qtrue : qfalse;
	BSL_LoadSort();
	bsl.maxPing = BEUI_SL_MaxPing();
	trap_Cvar_SetValue("cl_maxPing", bsl.maxPing);   /* autoexec.cfg may have set another one */
	bsl.refreshing = qfalse;
	BSL_ResetCache();

	BSL_LoadFavourites();
	if (bsl.source == BEUI_SRC_HISTORY)
	{
		BSL_LoadHistory();
		BSL_SyncEngineHistory();
	}
	else if (bsl.source == BEUI_SRC_FAVOURITES || bsl.engineHistory)
	{
		BSL_SyncEngineFavourites();
	}

	/* show the cached list; refresh only when there is nothing */
	BSL_Rebuild();
	if (trap_LAN_GetServerCount(BSL_EngineSource()) <= 0 || BSL_OwnList())
	{
		BEUI_SL_Refresh();
	}
}

void BEUI_SL_SetSource(int source)
{
	if (source == bsl.source || source < 0 || source >= BEUI_SL_NumSources())
	{
		return;
	}
	if (bsl.engineHistory)
	{
		/* the engine list goes back to the favourites (main menu cards, classic browser) */
		BSL_LoadFavourites();
		BSL_SyncEngineFavourites();
	}
	bsl.source = source;
	UIK_CvarSetValue("be_browserSource", source);
	BSL_LoadSort();
	bsl.refreshing = qfalse;
	BSL_ResetCache();

	if (BSL_OwnList())
	{
		BEUI_SL_Refresh();
		return;
	}

	BSL_Rebuild();
	if (trap_LAN_GetServerCount(BSL_EngineSource()) <= 0)
	{
		BEUI_SL_Refresh();
	}
}

int BEUI_SL_Source(void)
{
	return bsl.source;
}

void BEUI_SL_SetSearch(const char* search)
{
	Q_strncpyz(bsl.search, search, sizeof(bsl.search));
	bsl.dirty = qtrue;
}

void BEUI_SL_SetFilters(int gametypeMask, qboolean showEmpty, qboolean showFull, int maxPing)
{
	if (gametypeMask != bsl.gametypeMask || showEmpty != bsl.showEmpty ||
	        showFull != bsl.showFull || maxPing != bsl.maxPing)
	{
		bsl.gametypeMask = gametypeMask;
		bsl.showEmpty = showEmpty;
		bsl.showFull = showFull;
		bsl.maxPing = maxPing;
		UIK_CvarSetValue("be_browserGametypes", gametypeMask);
		UIK_CvarSetValue("be_browserEmpty", showEmpty);
		UIK_CvarSetValue("be_browserFull", showFull);
		UIK_CvarSetValue("be_browserMaxPing", maxPing);
		trap_Cvar_SetValue("cl_maxPing", maxPing);   /* the engine stops waiting for answers there */
		bsl.dirty = qtrue;
	}
}

int BEUI_SL_ModFilter(void)
{
	return bsl.modMask;
}

void BEUI_SL_SetModFilter(int mask)
{
	if (mask != bsl.modMask)
	{
		bsl.modMask = mask;
		UIK_CvarSetValue("be_browserMods", mask);
		bsl.dirty = qtrue;
	}
}

void BEUI_SL_SetSort(int key, qboolean desc)
{
	if (key != bsl.sortKey || desc != bsl.sortDesc)
	{
		bsl.sortKey = key;
		bsl.sortDesc = desc;
		UIK_CvarSetValue(BSL_SortCvar(qfalse), key);
		UIK_CvarSetValue(BSL_SortCvar(qtrue), desc);
		bsl.dirty = qtrue;
	}
}

void BEUI_SL_GetFilters(int* gametypeMask, qboolean* showEmpty, qboolean* showFull, int* maxPing, int* sortKey, qboolean* sortDesc)
{
	*gametypeMask = bsl.gametypeMask;
	*showEmpty = bsl.showEmpty;
	*showFull = bsl.showFull;
	*maxPing = bsl.maxPing;
	*sortKey = bsl.sortKey;
	*sortDesc = bsl.sortDesc;
}

int BEUI_SL_MaxPing(void)
{
	int maxPing = (int)trap_Cvar_VariableValue("be_browserMaxPing");

	if (maxPing < 50)
	{
		maxPing = 50;
	}
	if (maxPing > 999)
	{
		maxPing = 999;
	}
	return maxPing;
}

void BEUI_SL_Stop(void)
{
	bsl.refreshing = qfalse;
	bsl.dirty = qtrue;
}

qboolean BEUI_SL_Refreshing(void)
{
	return bsl.refreshing;
}

int BEUI_SL_NumShown(void)
{
	return bsl.numIndex;
}

int BEUI_SL_NumResponded(void)
{
	return bsl.numResponded;
}

int BEUI_SL_NumTotal(void)
{
	return bsl.numEngine > 0 ? bsl.numEngine : 0;
}

const beuiServer_t* BEUI_SL_Get(int i)
{
	if (i < 0 || i >= bsl.numIndex)
	{
		return NULL;
	}
	return &bsl.servers[bsl.index[i]];
}

/* row of addr: its own row, or the row of its group (a copy that is not the head) */
int BEUI_SL_Find(const char* addr)
{
	int i;
	int k;

	for (i = 0; i < bsl.numIndex; i++)
	{
		if (!Q_stricmp(bsl.servers[bsl.index[i]].addr, addr))
		{
			return i;
		}
	}
	for (i = 0; i < bsl.numIndex; i++)
	{
		int g = bsl.groupOf[bsl.index[i]];

		if (g < 0 || bsl.groupCount[g] < 2)
		{
			continue;
		}
		for (k = 0; k < bsl.groupCount[g]; k++)
		{
			if (!Q_stricmp(bsl.servers[bsl.members[bsl.groupStart[g] + k]].addr, addr))
			{
				return i;
			}
		}
	}
	return -1;
}

/* copies in the group of row i (1: a server of its own) */
int BEUI_SL_GroupSize(int i)
{
	if (i < 0 || i >= bsl.numIndex || bsl.groupOf[bsl.index[i]] < 0)
	{
		return 0;
	}
	return bsl.groupCount[bsl.groupOf[bsl.index[i]]];
}

/* copy k (by ping) of the group of row i */
const beuiServer_t* BEUI_SL_GroupMember(int i, int k)
{
	int g;

	if (k < 0 || k >= BEUI_SL_GroupSize(i))
	{
		return NULL;
	}
	g = bsl.groupOf[bsl.index[i]];
	return &bsl.servers[bsl.members[bsl.groupStart[g] + k]];
}

/* some copy of the group of row i is a favourite */
qboolean BEUI_SL_GroupHasFavourite(int i)
{
	int n = BEUI_SL_GroupSize(i);
	int k;

	for (k = 0; k < n; k++)
	{
		if (BEUI_SL_GroupMember(i, k)->favourite)
		{
			return qtrue;
		}
	}
	return qfalse;
}

/* the player chose copy addr of the group of row i: it becomes the row (until the game restarts) */
void BEUI_SL_PickInGroup(int i, const char* addr)
{
	int n = BEUI_SL_GroupSize(i);
	int k;
	int p;

	/* one pick per group: forget the older ones of its copies */
	for (k = 0; k < n; k++)
	{
		p = BSL_PickIndex(BEUI_SL_GroupMember(i, k)->addr);
		if (p >= 0)
		{
			BSL_RemovePick(p);
		}
	}
	if (bsl.numPicks >= BSL_MAX_PICKS)
	{
		BSL_RemovePick(0);
	}
	Q_strncpyz(bsl.picks[bsl.numPicks++], addr, sizeof(bsl.picks[0]));
	BSL_Rebuild();
}
