/*
===========================================================================
beui_favcards.c - first favourite servers as cards in the main menu

The first BEUI_FAVCARDS favourites (cvars server1..server32, same list as
the browser) are pinged through the engine favourite list and drawn as
cards: rounded outline, levelshot, name + ping / gametype + players / map.
A click connects.

The last answers are kept in archived cvars (ui_beFavCache1..3), so the cards
are on screen right away. They are pinged only once per game launch and again
after cgame shuts down (disconnect, demo end: cgame clears ui_beFavPinged),
or by hand: the reload icon over the panel.
===========================================================================
*/

#include "../beui_local.h"

void trap_LAN_MarkServerVisible(int source, int n, qboolean visible);
void trap_LAN_ResetPings(int n);
int  trap_LAN_GetServerPing(int source, int n);

#define BEUI_FAVCARDS          3
#define BFC_PING_MS            5000     /* give up waiting for answers */
#define BFC_RETRY_MS           1500     /* ask again when a card has no answer */
#define BFC_RETRIES            2
#define BFC_START_FRAMES       2        /* menu frames before the first ping */
#define BFC_GAP                6.0f
#define BFC_CARD_SHADER        "gfx/2d/hudres/rounded/menucard"
#define BFC_UNKNOWN_MAP        "menu/art/unknownmap"
#define BFC_STATUS_MS          3000     /* wait for the getstatus answer */
#define BFC_CACHE_CVAR         "ui_beFavCache%d"
#define BFC_PINGED_CVAR        "ui_beFavPinged"   /* 0 / missing: ping on the next open */

typedef struct
{
	char         addr[MAX_ADDRESSLENGTH_BEUI];
	beuiServer_t info;
	qboolean     answered;
	qhandle_t    shot;
	char         shotMap[32];

	/* serverstatus: best player (ffa / 1v1) or team scores */
	qboolean     statusWanted;
	int          statusDeadline;
	qboolean     haveStatus;
	char         topName[40];
	int          topScore;
	int          scoreRed;          /* -1: unknown */
	int          scoreBlue;
} beuiFavCard_t;

static struct
{
	beuiFavCard_t cards[BEUI_FAVCARDS];
	int           count;
	int           pingStart;
	qboolean      pinging;
	int           startFrames;       /* > 0: frames left before the ping starts */
	int           retryTime;
	int           retries;
	qhandle_t     frame;
	qhandle_t     unknownMap;
} bfc;

int BEUI_FavCards_Count(void)
{
	return bfc.count;
}

/* --------------------------------------------------------------------- */
/* cache                                                                 */
/* --------------------------------------------------------------------- */

/* info strings take no \ ; " */
static const char* BFC_Clean(const char* in)
{
	static char out[MAX_INFO_VALUE];
	int         i;

	for (i = 0; in[i] && i < (int)sizeof(out) - 1; i++)
	{
		out[i] = (in[i] == '\\' || in[i] == ';' || in[i] == '"') ? '_' : in[i];
	}
	out[i] = 0;
	return out;
}

static void BFC_SaveCard(int index)
{
	char                info[MAX_INFO_STRING];
	const beuiFavCard_t* card = &bfc.cards[index];
	const beuiServer_t* s = &card->info;

	info[0] = 0;
	if (s->valid)
	{
		Info_SetValueForKey(info, "a", BFC_Clean(card->addr));
		Info_SetValueForKey(info, "n", BFC_Clean(s->name));
		Info_SetValueForKey(info, "m", BFC_Clean(s->map));
		Info_SetValueForKey(info, "g", va("%d", s->gametype));
		Info_SetValueForKey(info, "c", va("%d", s->clients));
		Info_SetValueForKey(info, "x", va("%d", s->maxClients));
		Info_SetValueForKey(info, "p", va("%d", s->ping));
		if (card->haveStatus)
		{
			Info_SetValueForKey(info, "r", va("%d", card->scoreRed));
			Info_SetValueForKey(info, "b", va("%d", card->scoreBlue));
			if (card->topName[0])
			{
				Info_SetValueForKey(info, "t", BFC_Clean(card->topName));
				Info_SetValueForKey(info, "s", va("%d", card->topScore));
			}
		}
	}
	trap_Cvar_Set(va(BFC_CACHE_CVAR, index + 1), info);
}

static void BFC_SaveAll(void)
{
	int i;

	for (i = 0; i < BEUI_FAVCARDS; i++)
	{
		if (i < bfc.count)
		{
			BFC_SaveCard(i);
		}
		else
		{
			trap_Cvar_Set(va(BFC_CACHE_CVAR, i + 1), "");
		}
	}
}

/* card->addr set: take its last answer from any cache slot */
static void BFC_LoadCard(beuiFavCard_t* card)
{
	char         info[MAX_INFO_STRING];
	beuiServer_t* s = &card->info;
	const char*  v;
	int          i;

	for (i = 0; i < BEUI_FAVCARDS; i++)
	{
		trap_Cvar_VariableStringBuffer(va(BFC_CACHE_CVAR, i + 1), info, sizeof(info));
		if (info[0] && !Q_stricmp(Info_ValueForKey(info, "a"), card->addr))
		{
			break;
		}
	}
	if (i == BEUI_FAVCARDS)
	{
		return;
	}

	Q_strncpyz(s->addr, card->addr, sizeof(s->addr));
	Q_strncpyz(s->name, Info_ValueForKey(info, "n"), sizeof(s->name));
	Q_strncpyz(s->nameClean, s->name, sizeof(s->nameClean));
	Q_CleanStr(s->nameClean);
	Q_strncpyz(s->map, Info_ValueForKey(info, "m"), sizeof(s->map));
	s->gametype = atoi(Info_ValueForKey(info, "g"));
	s->clients = atoi(Info_ValueForKey(info, "c"));
	s->maxClients = atoi(Info_ValueForKey(info, "x"));
	s->ping = atoi(Info_ValueForKey(info, "p"));
	s->favourite = qtrue;
	s->valid = qtrue;

	v = Info_ValueForKey(info, "r");
	card->haveStatus = v[0] ? qtrue : qfalse;
	card->scoreRed = v[0] ? atoi(v) : -1;
	v = Info_ValueForKey(info, "b");
	card->scoreBlue = v[0] ? atoi(v) : -1;
	Q_strncpyz(card->topName, Info_ValueForKey(info, "t"), sizeof(card->topName));
	card->topScore = atoi(Info_ValueForKey(info, "s"));
}

/* --------------------------------------------------------------------- */
/* ping                                                                  */
/* --------------------------------------------------------------------- */

static void BFC_StartPing(void)
{
	int n;
	int i;

	trap_LAN_ResetPings(AS_FAVORITES);
	n = trap_LAN_GetServerCount(AS_FAVORITES);
	for (i = 0; i < n; i++)
	{
		trap_LAN_MarkServerVisible(AS_FAVORITES, i, qtrue);
	}
	bfc.pingStart = uis.realtime;
	bfc.retryTime = uis.realtime + BFC_RETRY_MS;
	bfc.retries = 0;
	bfc.pinging = qtrue;
	for (i = 0; i < bfc.count; i++)
	{
		bfc.cards[i].answered = qfalse;   /* keeps the old info on screen */
		bfc.cards[i].haveStatus = qfalse;
	}
}

/* re-read the first favourites (ping: and ask them again); cards whose address
   did not change keep their info on screen until the new answer, new ones
   take it from the cache */
void BEUI_FavCards_Refresh(qboolean ping)
{
	beuiFavCard_t old[BEUI_FAVCARDS];
	int           oldCount = bfc.count;
	int           i;
	int           k;

	memcpy(old, bfc.cards, sizeof(old));
	memset(bfc.cards, 0, sizeof(bfc.cards));
	bfc.count = 0;
	for (i = 0; i < MAX_FAVORITESERVERS && bfc.count < BEUI_FAVCARDS; i++)
	{
		char adr[MAX_ADDRESSLENGTH_BEUI];

		trap_Cvar_VariableStringBuffer(va("server%d", i + 1), adr, sizeof(adr));
		if (!adr[0])
		{
			continue;
		}
		for (k = 0; k < oldCount; k++)
		{
			if (!Q_stricmp(old[k].addr, adr))
			{
				bfc.cards[bfc.count] = old[k];
				break;
			}
		}
		Q_strncpyz(bfc.cards[bfc.count].addr, adr, sizeof(adr));
		if (k == oldCount)
		{
			BFC_LoadCard(&bfc.cards[bfc.count]);
		}
		/* a favourite never answered yet: ask it anyway */
		if (!bfc.cards[bfc.count].info.valid)
		{
			ping = qtrue;
		}
		bfc.count++;
	}

	BFC_SaveAll();
	if (!ping)
	{
		return;
	}
	bfc.pinging = qfalse;
	bfc.startFrames = 0;
	if (bfc.count)
	{
		BEUI_SL_SyncFavourites();
		/* not now: right after a disconnect the UI was just loaded, uis.realtime is
		   still 0 and the first frames are slow (BFC_Frame starts the ping) */
		bfc.startFrames = BFC_START_FRAMES;
	}
}

void BEUI_FavCards_Open(void)
{
	bfc.frame = trap_R_RegisterShaderNoMip(BFC_CARD_SHADER);
	bfc.unknownMap = trap_R_RegisterShaderNoMip(BFC_UNKNOWN_MAP);
	/* once per launch and after cgame (it clears the cvar), not on vid_restart in the menu */
	if (trap_Cvar_VariableValue(BFC_PINGED_CVAR) != 0.0f)
	{
		BEUI_FavCards_Refresh(qfalse);
		return;
	}
	trap_Cvar_Set(BFC_PINGED_CVAR, "1");
	BEUI_FavCards_Refresh(qtrue);
}

qboolean BEUI_FavCards_Pinging(void)
{
	return (bfc.pinging || bfc.startFrames > 0) ? qtrue : qfalse;
}


/* status line: \key\value...\\<score> <ping> "<name>"\... (see beui_servers.c) */
static void BFC_ParseStatus(beuiFavCard_t* card, const char* status)
{
	static char info[BIG_INFO_STRING];
	const char* p = status;
	const char* v;
	int         len;

	card->haveStatus = qtrue;
	card->topName[0] = 0;
	card->scoreRed = card->scoreBlue = -1;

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
	if (len >= (int)sizeof(info))
	{
		len = sizeof(info) - 1;
	}
	memcpy(info, status, len);
	info[len] = 0;
	v = Info_ValueForKey(info, "Score_Red");
	if (v[0])
	{
		card->scoreRed = atoi(v);
	}
	v = Info_ValueForKey(info, "Score_Blue");
	if (v[0])
	{
		card->scoreBlue = atoi(v);
	}

	if (p[0] != '\\' || p[1] != '\\')
	{
		return;
	}
	p += 2;
	while (*p)
	{
		const char* end = strchr(p, '\\');
		const char* q;
		int         score;
		int         i;

		if (!end)
		{
			end = p + strlen(p);
		}
		score = atoi(p);
		q = strchr(p, '"');
		if (q && q < end && (!card->topName[0] || score > card->topScore))
		{
			q++;
			for (i = 0; q + i < end && q[i] != '"' && i < (int)sizeof(card->topName) - 1; i++)
			{
				card->topName[i] = q[i];
			}
			card->topName[i] = 0;
			card->topScore = score;
		}
		if (!*end)
		{
			break;
		}
		p = end + 1;
	}
}

static void BFC_StatusFrame(void)
{
	static char status[BIG_INFO_STRING];
	int i;

	for (i = 0; i < bfc.count; i++)
	{
		beuiFavCard_t* card = &bfc.cards[i];

		if (!card->statusWanted)
		{
			continue;
		}
		if (uis.realtime > card->statusDeadline)
		{
			card->statusWanted = qfalse;
		}
		else if (trap_LAN_ServerStatus(card->addr, status, sizeof(status)))
		{
			BFC_ParseStatus(card, status);
			card->statusWanted = qfalse;
			BFC_SaveCard(i);
		}
	}
}

static void BFC_Frame(void)
{
	char adr[MAX_ADDRESSLENGTH_BEUI];
	int  n;
	int  i;
	int  c;

	if (!bfc.count)
	{
		return;
	}

	BFC_StatusFrame();

	if (bfc.startFrames > 0)
	{
		if (--bfc.startFrames == 0)
		{
			BFC_StartPing();
		}
		return;
	}

	if (!bfc.pinging)
	{
		return;
	}

	trap_LAN_UpdateVisiblePings(AS_FAVORITES);

	n = trap_LAN_GetServerCount(AS_FAVORITES);
	for (i = 0; i < n; i++)
	{
		if (trap_LAN_GetServerPing(AS_FAVORITES, i) <= 0)
		{
			continue;
		}
		trap_LAN_GetServerAddressString(AS_FAVORITES, i, adr, sizeof(adr));
		for (c = 0; c < bfc.count; c++)
		{
			if (!Q_stricmp(adr, bfc.cards[c].addr))
			{
				beuiFavCard_t* card = &bfc.cards[c];

				if (card->answered)
				{
					continue;     /* already read in this round */
				}
				BEUI_SL_ReadInfo(AS_FAVORITES, i, &card->info);
				card->answered = qtrue;
				if (card->info.clients > 0 && !card->statusWanted)
				{
					card->statusWanted = qtrue;
					card->statusDeadline = uis.realtime + BFC_STATUS_MS;
					trap_Cmd_ExecuteText(EXEC_NOW, va("serverstatus %s\n", card->addr));
				}
				else if (card->info.clients <= 0)
				{
					card->haveStatus = qfalse;
					card->topName[0] = 0;
				}
				BFC_SaveCard(c);
			}
		}
	}

	/* a lost packet is not sent again by the engine (ping 0): reset and ask once more */
	if (bfc.retries < BFC_RETRIES && uis.realtime > bfc.retryTime)
	{
		for (c = 0; c < bfc.count; c++)
		{
			if (!bfc.cards[c].answered)
			{
				trap_LAN_ResetPings(AS_FAVORITES);
				break;
			}
		}
		bfc.retries++;
		bfc.retryTime = uis.realtime + BFC_RETRY_MS;
	}

	/* give up waiting */
	if (uis.realtime - bfc.pingStart > BFC_PING_MS)
	{
		bfc.pinging = qfalse;
	}
}

static void BFC_DrawCard(beuiFavCard_t* card, int index, const uikRect_t* r)
{
	const beuiServer_t* s = &card->info;
	uikRect_t   shot;
	uikId_t     id;
	qboolean    hot;
	float       tx;
	float       tw;
	float       lineH;
	vec4_t      pingColor;
	const char* status;

	id = UIK_Id(va("favcard%d", index));
	/* mouse only: the main menu list owns the arrows there */
	if (UIK_Click(id, r))
	{
		trap_S_StartLocalSound(menu_in_sound, CHAN_LOCAL_SOUND);
		trap_Cmd_ExecuteText(EXEC_APPEND, va("connect %s\n", card->addr));
	}
	hot = UIK_IsHot(id) || UIK_IsActive(id);

	UIK_Image(bfc.frame, r->x, r->y, r->w, r->h, UIK_HOT(hot, uik_theme.accent));

	/* levelshot, 4:3 */
	shot.h = r->h - 8.0f;
	shot.w = shot.h * 4.0f / 3.0f;
	shot.x = r->x + 4.0f;
	shot.y = r->y + 4.0f;
	if (s->valid && Q_stricmp(card->shotMap, s->map))
	{
		Q_strncpyz(card->shotMap, s->map, sizeof(card->shotMap));
		card->shot = trap_R_RegisterShaderNoMip(va("levelshots/%s", s->map));
	}
	UIK_Image(card->shot ? card->shot : bfc.unknownMap, shot.x, shot.y, shot.w, shot.h, NULL);

	/* three lines */
	tx = shot.x + shot.w + 6.0f;
	tw = r->x + r->w - 6.0f - tx;
	lineH = shot.h / 3.0f;

	UIK_PushClip(tx, r->y, tw, r->h);
	if (s->valid)
	{
		/* line 1: name, ping on the right */
		const char* pl = va("%d ms", s->ping);
		float       pw = UIK_TextWidth(pl, UIK_TEXT_SMALL);

		BEUI_PingColor(s->ping, pingColor);
		UIK_Text(tx + tw, shot.y + lineH * 0.5f, pl, UIK_TEXT_SMALL, pingColor, UIK_ALIGN_RIGHT | UIK_VCENTER);
		UIK_PushClip(tx, r->y, tw - pw - 6.0f, r->h);
		UIK_Text(tx, shot.y + lineH * 0.5f, s->name, UIK_TEXT_LARGE, UIK_HOT(hot, colorWhite), UIK_VCENTER | UIK_SHADOW);
		UIK_PopClip();

		/* line 2: gametype left, best player / team scores centered, players right */
		{
			float       y2 = shot.y + lineH * 1.5f;
			float       cx = tx + tw * 0.5f;
			const char* t;

			UIK_Text(tx, y2, BEUI_GametypeName(s->gametype), UIK_TEXT_SMALL, uik_theme.value, UIK_VCENTER);
			UIK_Text(tx + tw, y2, va("%d/%d", s->clients, s->maxClients), UIK_TEXT_SMALL, uik_theme.value, UIK_ALIGN_RIGHT | UIK_VCENTER);

			if (card->haveStatus && s->gametype >= GT_TEAM && card->scoreRed >= 0 && card->scoreBlue >= 0)
			{
				vec4_t      tc;
				vec4_t      bg;
				const char* red = va("%d ", card->scoreRed);
				float       redW = UIK_TextWidth(red, UIK_TEXT_SMALL);
				float       sepW = UIK_TextWidth("/", UIK_TEXT_SMALL);
				float       x2;

				/* the slash on the center */
				x2 = cx - sepW * 0.5f - redW;
				BEUI_TeamColors(1, tc, bg);
				UIK_Text(x2, y2, red, UIK_TEXT_SMALL, tc, UIK_VCENTER);
				UIK_Text(cx, y2, "/", UIK_TEXT_SMALL, uik_theme.value, UIK_ALIGN_CENTER | UIK_VCENTER);
				BEUI_TeamColors(2, tc, bg);
				t = va(" %d", card->scoreBlue);
				UIK_Text(cx + sepW * 0.5f, y2, t, UIK_TEXT_SMALL, tc, UIK_VCENTER);
			}
			else if (card->haveStatus && s->gametype < GT_TEAM && card->topName[0])
			{
				UIK_Text(cx, y2, va("%s^7 %d", card->topName, card->topScore), UIK_TEXT_SMALL, colorWhite,
				         UIK_ALIGN_CENTER | UIK_VCENTER);
			}
		}

		/* line 3: map */
		UIK_Text(tx, shot.y + lineH * 2.5f, s->map, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	}
	else
	{
		UIK_Text(tx, shot.y + lineH * 0.5f, card->addr, UIK_TEXT_LARGE, UIK_HOT(hot, colorWhite), UIK_VCENTER | UIK_SHADOW);
		status = BEUI_FavCards_Pinging() ? "pinging..." : "no answer";
		UIK_Text(tx, shot.y + lineH * 1.5f, status, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	}
	UIK_PopClip();
}

void BEUI_FavCards_Draw(float x, float y, float w, float h)
{
	uikRect_t r;
	int       i;

	BFC_Frame();
	if (!bfc.count)
	{
		return;
	}

	r.x = x;
	r.w = w;
	r.h = (h - BFC_GAP * (BEUI_FAVCARDS - 1)) / BEUI_FAVCARDS;
	for (i = 0; i < bfc.count; i++)
	{
		r.y = y + i * (r.h + BFC_GAP);
		BFC_DrawCard(&bfc.cards[i], i, &r);
	}
}
