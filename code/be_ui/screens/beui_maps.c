/*
===========================================================================
beui_maps.c - list of maps with their types and levelshots

Either our own maps (bsp files of maps/ with the types of the .arena files) or
a list given by the caller (maps a server offers for a vote).
Levelshots are loaded a few per frame, so scrolling a long list does not stop
the menu: call BEUI_Maps_Frame once a frame.
===========================================================================
*/

#include "../beui_local.h"

#define BMP_MAX          1536
#define BMP_SHOTS_FRAME  2

static beuiMap_t bmp_maps[BMP_MAX];
static int       bmp_count;
static int       bmp_shotsLeft;
static qhandle_t bmp_unknown;

static int QDECL BMP_Compare(const void* a, const void* b)
{
	return Q_stricmp(((const beuiMap_t*)a)->name, ((const beuiMap_t*)b)->name);
}

static int BMP_Types(const char* type)
{
	int types = 0;

	/* no type: an ffa map */
	if (!type[0] || strstr(type, "ffa"))
	{
		types |= BEUI_MAP_FFA;
	}
	if (strstr(type, "tourney"))
	{
		types |= BEUI_MAP_TOURNEY;
	}
	if (strstr(type, "team"))
	{
		types |= BEUI_MAP_TEAM;
	}
	if (strstr(type, "ctf"))
	{
		types |= BEUI_MAP_CTF;
	}
	return types;
}

void BEUI_Maps_Clear(void)
{
	bmp_count = 0;
	bmp_unknown = trap_R_RegisterShaderNoMip("menu/art/unknownmap");
}

void BEUI_Maps_Add(const char* name)
{
	beuiMap_t* m;

	if (!name[0] || strlen(name) >= sizeof(bmp_maps[0].name) || bmp_count >= BMP_MAX)
	{
		return;
	}
	m = &bmp_maps[bmp_count++];
	memset(m, 0, sizeof(*m));
	Q_strncpyz(m->name, name, sizeof(m->name));
	m->arena = -1;
}

/* after the last Add: sorts, drops the repeated ones, fills the types */
void BEUI_Maps_Finish(void)
{
	const char* info;
	int         n;
	int         i;
	int         m;

	if (bmp_count > 1)
	{
		qsort(bmp_maps, bmp_count, sizeof(bmp_maps[0]), BMP_Compare);
	}
	n = 0;
	for (i = 0; i < bmp_count; i++)
	{
		if (n && !Q_stricmp(bmp_maps[n - 1].name, bmp_maps[i].name))
		{
			continue;
		}
		if (n != i)
		{
			bmp_maps[n] = bmp_maps[i];
		}
		n++;
	}
	bmp_count = n;

	n = UI_GetNumArenas();
	for (i = 0; i < n; i++)
	{
		info = UI_GetArenaInfoByIndex(i);
		if (!info)
		{
			continue;
		}
		m = BEUI_Maps_Find(Info_ValueForKey(info, "map"));
		if (m >= 0)
		{
			bmp_maps[m].types |= BMP_Types(Info_ValueForKey(info, "type"));
			bmp_maps[m].arena = i;
		}
	}
}

/* our own maps */
void BEUI_Maps_LoadLocal(void)
{
	static char     list[32768];
	uiClientState_t cs;
	char            name[MAX_QPATH];
	const char*     info;
	char*           s;
	int             numFiles;
	int             n;
	int             i;
	int             len;

	BEUI_Maps_Clear();
	numFiles = trap_FS_GetFileList("maps", ".bsp", list, sizeof(list));
	s = list;
	for (i = 0; i < numFiles; i++, s += len + 1)
	{
		len = (int)strlen(s);
		COM_StripExtension(s, name, sizeof(name));
		BEUI_Maps_Add(name);
	}

	/* on a pure server only the files it uses are listed: the .arena files know more */
	trap_GetClientState(&cs);
	if (!numFiles || cs.connState >= CA_CONNECTED)
	{
		n = UI_GetNumArenas();
		for (i = 0; i < n; i++)
		{
			info = UI_GetArenaInfoByIndex(i);
			if (info)
			{
				BEUI_Maps_Add(Info_ValueForKey(info, "map"));
			}
		}
	}
	BEUI_Maps_Finish();
}

int BEUI_Maps_Count(void)
{
	return bmp_count;
}

const beuiMap_t* BEUI_Maps_Get(int i)
{
	return (i >= 0 && i < bmp_count) ? &bmp_maps[i] : NULL;
}

/* -1: not in the list */
int BEUI_Maps_Find(const char* name)
{
	int lo = 0;
	int hi = bmp_count - 1;

	while (lo <= hi)
	{
		int mid = (lo + hi) / 2;
		int cmp = Q_stricmp(name, bmp_maps[mid].name);

		if (!cmp)
		{
			return mid;
		}
		if (cmp < 0)
		{
			hi = mid - 1;
		}
		else
		{
			lo = mid + 1;
		}
	}
	return -1;
}

void BEUI_Maps_Frame(void)
{
	bmp_shotsLeft = BMP_SHOTS_FRAME;
}

/* levelshot, or the "unknown map" picture */
qhandle_t BEUI_Maps_Shot(int i)
{
	beuiMap_t* m;

	if (i < 0 || i >= bmp_count)
	{
		return bmp_unknown;
	}
	m = &bmp_maps[i];
	if (!m->shotDone && bmp_shotsLeft > 0)
	{
		bmp_shotsLeft--;
		m->shotDone = qtrue;
		m->shot = trap_R_RegisterShaderNoMip(va("levelshots/%s", m->name));
	}
	return m->shot ? m->shot : bmp_unknown;
}

/* map types that suit a gametype (Q3 / OSP numbers) */
int BEUI_Maps_TypesFor(int gametype)
{
	switch (gametype)
	{
		case GT_FFA:
		case GT_SINGLE_PLAYER:
			return BEUI_MAP_FFA;
		case GT_TOURNAMENT:
			return BEUI_MAP_TOURNEY;
		case GT_CTF:
			return BEUI_MAP_CTF;
		default:
			return BEUI_MAP_TEAM | BEUI_MAP_FFA;
	}
}
