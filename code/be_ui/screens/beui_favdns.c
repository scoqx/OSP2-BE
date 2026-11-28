/*
===========================================================================
beui_favdns.c - is the address of a server a name or an IP

The engine looks names up (q3msk.ru) in the main thread. The connect screen
asks a server for its info only when that needs no DNS lookup.
===========================================================================
*/

#include "../beui_local.h"

/* qfalse: an IP address (or localhost), there is nothing to look up */
qboolean BEUI_FavDns_IsName(const char* addr)
{
	const char* p;
	int         colons = 0;

	if (!addr[0] || addr[0] == '[' || !Q_stricmp(addr, "localhost"))
	{
		return qfalse;
	}
	for (p = addr; *p; p++)
	{
		if (*p == ':')
		{
			colons++;
		}
	}
	if (colons > 1)
	{
		return qfalse;   /* IPv6 */
	}
	for (p = addr; *p && *p != ':'; p++)
	{
		if ((*p < '0' || *p > '9') && *p != '.')
		{
			return qtrue;
		}
	}
	return qfalse;
}

/* address as the engine writes it ("ip:port"); qfalse: a name */
qboolean BEUI_FavDns_Get(const char* addr, char* out, int size)
{
	out[0] = 0;
	if (!addr[0] || BEUI_FavDns_IsName(addr))
	{
		return qfalse;
	}
	Q_strncpyz(out, addr, size);
	if (addr[0] >= '0' && addr[0] <= '9' && !strchr(addr, ':'))
	{
		Q_strcat(out, size, ":27960");
	}
	return qtrue;
}
