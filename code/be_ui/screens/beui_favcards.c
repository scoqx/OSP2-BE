/*
===========================================================================
beui_favcards.c - first favourite servers as cards in the main menu

The first BEUI_FAVCARDS favourites (cvars server1..server32, same list as
the browser) are pinged through the engine favourite list and drawn as
cards: rounded outline, levelshot, name + ping / gametype + players / map.
A click connects; the arrow under the player count drops the card down with
the players of the server (by team, asked again while it is open).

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


/* status answers: read the same way as in the browser */
static beuiSrvStatus_t bfc_status;

/* best player / team scores of the card from a status answer */
static void BFC_ApplyStatus(beuiFavCard_t* card, const beuiSrvStatus_t* st)
{
	int top = BEUI_Status_Top(st);

	card->haveStatus = qtrue;
	card->scoreRed = st->teamScore[BEUI_TEAM_RED];
	card->scoreBlue = st->teamScore[BEUI_TEAM_BLUE];
	card->topName[0] = 0;
	if (top >= 0)
	{
		Q_strncpyz(card->topName, st->players[top].name, sizeof(card->topName));
		card->topScore = st->players[top].score;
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
			BEUI_Status_Parse(&bfc_status, status);
			BFC_ApplyStatus(card, &bfc_status);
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


/* --------------------------------------------------------------------- */
/* players: the arrow under the player count drops the card down         */
/* --------------------------------------------------------------------- */

/*
The open card grows down over the cards under it and lists the players by
team as in the browser (only the players: the rest is on the card). Asked
when it opens and again every few seconds while it stays open; the answer
also updates the card (players, map, best player / scores). The arrow
again, a press outside or Escape folds it.

The open card takes its clicks in the cards pass (before the menu list,
the model and the footer: the first widget pressed wins) and is drawn by
BEUI_FavCards_DrawOpen after all of them, on top.
*/

#define BFP_STATUS_MS   3000     /* wait for the answer */
#define BFP_REFRESH_MS  5000     /* ask again while the card is open */
#define BFP_PAD         5.0f
#define BFP_BOTTOM      474.0f   /* the open part ends above this */
#define BFP_BG_TINT     0.06f    /* fill under the players: the menu panel color (theme color * this) */
#define BFP_BG_ALPHA    0.9f
#define BFP_OPEN_MS     90.0f    /* the open part goes to its height with this time constant */
#define BFC_ARROW_W     34.0f
#define BFC_ARROW_ICON  9.0f

/* rows t1..t2 of the card frame picture */
static void BFC_FramePart(float x, float y, float w, float h, float t1, float t2, const float* color)
{
	if (h <= 0.0f)
	{
		return;
	}
	UI_AdjustFrom640(&x, &y, &w, &h);
	trap_R_SetColor(color);
	UI_OSPDrawPic(x, y, w, h, 0.0f, t1, 1.0f, t2, bfc.frame);
	trap_R_SetColor(NULL);
}

static struct
{
	qboolean        open;
	char            addr[MAX_ADDRESSLENGTH_BEUI];
	beuiSrvStatus_t status;
	qboolean        have;          /* status holds an answer */
	qboolean        waiting;
	qboolean        failed;        /* the last request got no answer */
	int             deadline;
	int             nextAt;        /* next request */

	/* this frame: set by the cards pass for BEUI_FavCards_DrawOpen */
	int             drawIndex;     /* -1: nothing to draw */
	uikRect_t       card;
	float           extH;          /* height of the players part under the card, as drawn now */
	float           targetH;       /* its full height (the players are laid out for it) */
	float           curH;          /* animated height: grows to targetH */
	int             animTime;      /* uis.realtime of the last step */
} bfp;

static beuiFavCard_t* BFP_Card(int* index)
{
	int i;

	for (i = 0; i < bfc.count; i++)
	{
		if (!Q_stricmp(bfc.cards[i].addr, bfp.addr))
		{
			*index = i;
			return &bfc.cards[i];
		}
	}
	return NULL;
}

/* a free engine slot for this address, then getstatus is sent (no console
   print as with the serverstatus command; the same as the connect screen) */
static void BFP_Request(void)
{
	static char status[BIG_INFO_STRING];

	trap_LAN_ServerStatus(NULL, NULL, 0);
	trap_LAN_ServerStatus(bfp.addr, status, sizeof(status));
	bfp.waiting = qtrue;
	bfp.deadline = uis.realtime + BFP_STATUS_MS;
}

static void BFP_Frame(void)
{
	static char    status[BIG_INFO_STRING];
	beuiFavCard_t* card;
	int            index;

	if (!bfp.open)
	{
		return;
	}
	/* uis.realtime starts from 0 again when the UI is reloaded */
	if (bfp.nextAt > uis.realtime + BFP_REFRESH_MS || bfp.deadline > uis.realtime + BFP_STATUS_MS)
	{
		bfp.nextAt = uis.realtime;
		bfp.waiting = qfalse;
	}
	if (!bfp.waiting)
	{
		if (uis.realtime >= bfp.nextAt)
		{
			BFP_Request();
		}
		return;
	}
	if (uis.realtime > bfp.deadline)
	{
		bfp.waiting = qfalse;
		bfp.failed = qtrue;   /* an older answer stays on screen */
		bfp.nextAt = uis.realtime + BFP_REFRESH_MS;
		return;
	}
	if (!trap_LAN_ServerStatus(bfp.addr, status, sizeof(status)))
	{
		return;
	}
	BEUI_Status_Parse(&bfp.status, status);
	bfp.have = qtrue;
	bfp.failed = qfalse;
	bfp.waiting = qfalse;
	bfp.nextAt = uis.realtime + BFP_REFRESH_MS;

	card = BFP_Card(&index);
	if (card)
	{
		BFC_ApplyStatus(card, &bfp.status);
		if (card->info.valid)
		{
			card->info.clients = bfp.status.numPlayers;
			if (bfp.status.map[0])
			{
				Q_strncpyz(card->info.map, bfp.status.map, sizeof(card->info.map));
			}
			if (bfp.status.maxClients > 0)
			{
				card->info.maxClients = bfp.status.maxClients;
			}
		}
		BFC_SaveCard(index);
	}
}

static qboolean BFP_IsOpen(const beuiFavCard_t* card)
{
	return (bfp.open && !Q_stricmp(bfp.addr, card->addr)) ? qtrue : qfalse;
}

static void BFP_Toggle(const beuiFavCard_t* card)
{
	if (BFP_IsOpen(card))
	{
		bfp.open = qfalse;
		trap_S_StartLocalSound(menu_out_sound, CHAN_LOCAL_SOUND);
		return;
	}
	if (bfp.curH > 0.0f && !Q_stricmp(bfp.addr, card->addr))
	{
		/* still folding: grows back from where it is */
		bfp.open = qtrue;
		bfp.animTime = uis.realtime;
		trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		return;
	}
	memset(&bfp, 0, sizeof(bfp));
	bfp.drawIndex = -1;
	bfp.open = qtrue;
	bfp.animTime = uis.realtime;
	Q_strncpyz(bfp.addr, card->addr, sizeof(bfp.addr));
	BFP_Request();
	trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
}

/* qtrue if a card was open */
qboolean BEUI_FavCards_Fold(qboolean sound)
{
	if (!bfp.open)
	{
		return qfalse;
	}
	bfp.open = qfalse;   /* folds smoothly (BFP_AnimHeight down to 0) */
	if (sound)
	{
		trap_S_StartLocalSound(menu_out_sound, CHAN_LOCAL_SOUND);
	}
	return qtrue;
}

/* at once, no folding animation: the menu is left for another screen */
void BEUI_FavCards_Close(void)
{
	bfp.open = qfalse;
	bfp.curH = 0.0f;
	bfp.drawIndex = -1;
}

static const char* BFP_Message(void)
{
	if (!bfp.have)
	{
		return bfp.failed ? "no answer" : "...";
	}
	if (!bfp.status.numPlayers)
	{
		return "empty";
	}
	return NULL;
}

/* players part under a card whose bottom is at y */
static float BFP_ExtHeight(float y)
{
	float h = BFP_PAD * 2.0f + (BFP_Message() ? 12.0f : BEUI_Status_PlayersHeight(&bfp.status));

	if (y + h > BFP_BOTTOM)
	{
		h = BFP_BOTTOM - y;
	}
	return h;
}

/* height of the open part this frame: goes smoothly to target (opening, and
   when the answer comes with more rows than "...") */
static float BFP_AnimHeight(float target)
{
	float dt = (float)(uis.realtime - bfp.animTime);
	float k;

	bfp.animTime = uis.realtime;
	if (dt < 0.0f || dt > 200.0f)
	{
		dt = 16.0f;   /* UI reloaded or a long frame: one usual step */
	}
	k = dt / (BFP_OPEN_MS + dt);
	bfp.curH += (target - bfp.curH) * k;
	if (bfp.curH > target - 0.5f && bfp.curH < target + 0.5f)
	{
		bfp.curH = target;
	}
	if (target > 0.0f && bfp.curH < 1.0f)
	{
		bfp.curH = 1.0f;   /* > 0: drawn open from the first frame */
	}
	else if (target <= 0.0f && bfp.curH < 1.0f)
	{
		bfp.curH = 0.0f;   /* folded */
	}
	return bfp.curH;
}

/* --------------------------------------------------------------------- */
/* cards                                                                 */
/* --------------------------------------------------------------------- */

typedef struct
{
	uikRect_t shot;
	uikRect_t arrow;
	float     tx;
	float     tw;
	float     lineH;
	uikId_t   id;
	uikId_t   arrowId;
} bfcLayout_t;

static void BFC_Layout(int index, const uikRect_t* r, bfcLayout_t* l)
{
	/* levelshot, 4:3 */
	l->shot.h = r->h - 8.0f;
	l->shot.w = l->shot.h * 4.0f / 3.0f;
	l->shot.x = r->x + 4.0f;
	l->shot.y = r->y + 4.0f;

	/* three lines */
	l->tx = l->shot.x + l->shot.w + 6.0f;
	l->tw = r->x + r->w - 6.0f - l->tx;
	l->lineH = l->shot.h / 3.0f;

	/* players arrow: line 3, under the player count */
	l->arrow.w = BFC_ARROW_W;
	l->arrow.h = l->lineH + 2.0f;
	l->arrow.x = l->tx + l->tw - l->arrow.w;
	l->arrow.y = l->shot.y + l->lineH * 2.5f - l->arrow.h * 0.5f;

	l->id = UIK_Id(va("favcard%d", index));
	l->arrowId = UIK_Id(va("favarrow%d", index));
}

/* mouse only (the main menu list owns the keyboard there). The arrow is taken
   before the card (the first widget pressed wins), else it would connect */
static void BFC_CardInput(beuiFavCard_t* card, const uikRect_t* r, const bfcLayout_t* l)
{
	if (UIK_Click(l->arrowId, &l->arrow))
	{
		BFP_Toggle(card);
	}
	if (UIK_Click(l->id, r))
	{
		trap_S_StartLocalSound(menu_in_sound, CHAN_LOCAL_SOUND);
		trap_Cmd_ExecuteText(EXEC_APPEND, va("connect %s\n", card->addr));
	}
}

/* corner radius of the card picture (menucard.tga: 16 px of 1024 x 184) */
#define BFC_FRAME_RAD_S (16.0f / 1024.0f)
#define BFC_FRAME_RAD_T (16.0f / 184.0f)

/*
Under the players of the open card r: from the card bottom to the frame bottom,
the bottom corners rounded as the frame. One rect per corner row and one for
the rest: none overlap, so the alpha is the same everywhere.
*/
static void BFC_FillUnder(const uikRect_t* r, float extH)
{
	const float radX = r->w * BFC_FRAME_RAD_S;
	const float radY = r->h * BFC_FRAME_RAD_T;
	const float top = r->y + r->h;
	const float bottom = top + extH - 1.0f;                 /* the frame ends at top + extH */
	const float body = (bottom - radY > top) ? bottom - radY : top;   /* corner rows start here */
	vec4_t      c;
	float       y;

	c[0] = uis.themeColor2[0] * BFP_BG_TINT;
	c[1] = uis.themeColor2[1] * BFP_BG_TINT;
	c[2] = uis.themeColor2[2] * BFP_BG_TINT;
	c[3] = BFP_BG_ALPHA;

	UIK_FillRect(r->x + 1.0f, top, r->w - 2.0f, body - top, c);
	for (y = body; y < bottom; y += 1.0f)
	{
		float h = (y + 1.0f > bottom) ? bottom - y : 1.0f;
		float d = (y + h * 0.5f - body) / radY;               /* 0 at the corner top, 1 at the bottom */
		float inset;

		if (d > 1.0f)
		{
			d = 1.0f;
		}
		inset = radX * (1.0f - (float)sqrt(1.0f - d * d));
		if (inset < 1.0f)
		{
			inset = 1.0f;
		}
		UIK_FillRect(r->x + inset, y, r->w - inset * 2.0f, h, c);
	}
}

/* mouse over the open card or its players (this frame) */
static qboolean BFP_UnderOpen(void)
{
	const float mx = UIK_MouseX();
	const float my = UIK_MouseY();

	return (mx >= bfp.card.x && mx < bfp.card.x + bfp.card.w &&
	        my >= bfp.card.y && my < bfp.card.y + bfp.card.h + bfp.extH) ? qtrue : qfalse;
}

/* extH > 0: the card is open, the players under it */
static void BFC_CardPaint(beuiFavCard_t* card, const uikRect_t* r, const bfcLayout_t* l, float extH)
{
	const beuiServer_t* s = &card->info;
	const float         tx = l->tx;
	const float         tw = l->tw;
	const float         lineH = l->lineH;
	const uikRect_t*    shot = &l->shot;
	const uikRect_t*    arrow = &l->arrow;
	qboolean            hot;
	qboolean            arrowHot;
	vec4_t              pingColor;
	const char*         status;

	/* hovered again after the card (and, for the open one, after what is under it):
	   the arrow under the mouse, not the card */
	UIK_Hover(l->id, r);
	UIK_Hover(l->arrowId, arrow);
	hot = UIK_IsHot(l->id) || UIK_IsActive(l->id);
	arrowHot = UIK_IsHot(l->arrowId) || UIK_IsActive(l->arrowId);

	if (extH > 0.0f)
	{
		/* the card frame grown down round its players: the top and bottom halves of
		   the picture as on a closed card (the same corners), its middle row stretched
		   between them; the same color as closed. Under the players (not under the
		   card) the menu panel color, over the cards and the footer under it */
		const float  half = r->h * 0.5f;
		const float* fc = UIK_HOT(hot, uik_theme.accent);

		BFC_FillUnder(r, extH);

		BFC_FramePart(r->x, r->y, r->w, half, 0.0f, 0.5f, fc);
		BFC_FramePart(r->x, r->y + half, r->w, extH, 0.5f, 0.5f, fc);
		BFC_FramePart(r->x, r->y + half + extH, r->w, half, 0.5f, 1.0f, fc);
	}
	else
	{
		UIK_Image(bfc.frame, r->x, r->y, r->w, r->h, UIK_HOT(hot, uik_theme.accent));
	}

	if (s->valid && Q_stricmp(card->shotMap, s->map))
	{
		Q_strncpyz(card->shotMap, s->map, sizeof(card->shotMap));
		card->shot = trap_R_RegisterShaderNoMip(va("levelshots/%s", s->map));
	}
	UIK_Image(card->shot ? card->shot : bfc.unknownMap, shot->x, shot->y, shot->w, shot->h, NULL);

	UIK_PushClip(tx, r->y, tw, r->h);
	if (s->valid)
	{
		/* line 1: name, ping on the right */
		const char* pl = va("%d ms", s->ping);
		float       pw = UIK_TextWidth(pl, UIK_TEXT_SMALL);

		BEUI_PingColor(s->ping, pingColor);
		UIK_Text(tx + tw, shot->y + lineH * 0.5f, pl, UIK_TEXT_SMALL, pingColor, UIK_ALIGN_RIGHT | UIK_VCENTER);
		UIK_PushClip(tx, r->y, tw - pw - 6.0f, r->h);
		UIK_Text(tx, shot->y + lineH * 0.5f, s->name, UIK_TEXT_LARGE, UIK_HOT(hot, colorWhite), UIK_VCENTER | UIK_SHADOW);
		UIK_PopClip();

		/* line 2: gametype left, best player / team scores centered, players right */
		{
			float       y2 = shot->y + lineH * 1.5f;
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

		/* line 3: map, the players arrow on the right */
		UIK_PushClip(tx, r->y, arrow->x - 4.0f - tx, r->h);
		UIK_Text(tx, shot->y + lineH * 2.5f, s->map, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
		UIK_PopClip();
	}
	else
	{
		UIK_Text(tx, shot->y + lineH * 0.5f, card->addr, UIK_TEXT_LARGE, UIK_HOT(hot, colorWhite), UIK_VCENTER | UIK_SHADOW);
		status = BEUI_FavCards_Pinging() ? "pinging..." : "no answer";
		UIK_Text(tx, shot->y + lineH * 1.5f, status, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
	}
	UIK_PopClip();

	/* ui_themeColor2, ui_selectionColor under the mouse */
	if (arrowHot || extH > 0.0f)
	{
		UIK_RoundRect(UIK_RR_ROW, arrow->x, arrow->y, arrow->w, arrow->h, uik_theme.fieldBg, arrowHot ? UIK_EDGE(qtrue) : NULL);
	}
	UIK_Icon(extH > 0.0f ? UIK_ICON_CHEVRON_UP : UIK_ICON_CHEVRON_DOWN,
	         arrow->x + (arrow->w - BFC_ARROW_ICON) * 0.5f, arrow->y + (arrow->h - BFC_ARROW_ICON) * 0.5f,
	         BFC_ARROW_ICON, BFC_ARROW_ICON, UIK_HOT(arrowHot, uik_theme.accent));
	/* not for an arrow hidden under the open card */
	if (extH > 0.0f || bfp.drawIndex < 0 || !BFP_UnderOpen())
	{
		UIK_TooltipArea(arrow, extH > 0.0f ? "Hide the players" : "Players on this server");
	}

	/* the players, under a line */
	if (extH > 0.0f)
	{
		const float px = r->x + 8.0f;
		const float pw = r->w - 16.0f;
		const float py = r->y + r->h;
		const char* msg = BFP_Message();

		UIK_FillRect(px, py, pw, 1.0f, uik_theme.panelBorder);
		UIK_PushClip(r->x, py, r->w, extH);
		if (msg)
		{
			UIK_Text(px, py + BFP_PAD + 6.0f, msg, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);
		}
		else
		{
			/* room for the "+N more" line under the rows */
			/* laid out for the full height; while it grows the names fade in at its edge */
			BEUI_Status_DrawPlayers(&bfp.status, px, py + BFP_PAD, pw, py + bfp.targetH - BFP_PAD - 11.0f,
			                        extH < bfp.targetH ? py + extH : 0.0f);
		}
		UIK_PopClip();
	}
}

/* arrows of the closed cards drawn this frame: hovered again after the model
   (its drag area reaches the right of the cards and would take the hover) */
static uikRect_t bfcArrowRect[BEUI_FAVCARDS];
static uikId_t   bfcArrowId[BEUI_FAVCARDS];
static int       bfcArrowCount;

void BEUI_FavCards_HoverArrows(void)
{
	int i;

	for (i = 0; i < bfcArrowCount; i++)
	{
		UIK_Hover(bfcArrowId[i], &bfcArrowRect[i]);
	}
	bfcArrowCount = 0;
}

void BEUI_FavCards_Draw(float x, float y, float w, float h)
{
	uikRect_t   r;
	bfcLayout_t l;
	int         open = -1;
	int         i;

	bfp.drawIndex = -1;
	bfcArrowCount = 0;
	BFC_Frame();
	BFP_Frame();
	if (!bfc.count)
	{
		bfp.open = qfalse;
		return;
	}

	r.x = x;
	r.w = w;
	r.h = (h - BFC_GAP * (BEUI_FAVCARDS - 1)) / BEUI_FAVCARDS;

	if ((bfp.open || bfp.curH > 0.0f) && BFP_Card(&open))
	{
		uikRect_t ext;

		r.y = y + open * (r.h + BFC_GAP);
		ext.x = r.x;
		ext.y = r.y + r.h;
		ext.w = r.w;
		if (bfp.open)
		{
			bfp.targetH = BFP_ExtHeight(ext.y);
		}
		/* folding: down to 0, the players keep their layout */
		ext.h = BFP_AnimHeight(bfp.open ? bfp.targetH : 0.0f);

		if (!bfp.open)
		{
			if (ext.h <= 0.0f)
			{
				open = -1;   /* folded: drawn as the others */
			}
			else
			{
				BFC_Layout(open, &r, &l);
				BFC_CardInput(&bfc.cards[open], &r, &l);
				bfp.drawIndex = open;
				bfp.card = r;
				bfp.extH = ext.h;
			}
		}
		/* a press outside the open card folds it */
		else if (UIK_MousePressed(0) &&
		        (UIK_MouseX() < r.x || UIK_MouseX() >= r.x + r.w || UIK_MouseY() < r.y || UIK_MouseY() >= ext.y + ext.h))
		{
			bfp.open = qfalse;
			bfp.drawIndex = open;
			bfp.card = r;
			bfp.extH = ext.h;
		}
		else
		{
			/* the open card first; its players part takes the presses over the cards under it */
			BFC_Layout(open, &r, &l);
			BFC_CardInput(&bfc.cards[open], &r, &l);
			UIK_Click(UIK_Id("favplayers"), &ext);
			bfp.drawIndex = open;
			bfp.card = r;
			bfp.extH = ext.h;
		}
	}
	else
	{
		bfp.open = qfalse;
		bfp.curH = 0.0f;
		open = -1;
	}

	for (i = 0; i < bfc.count; i++)
	{
		r.y = y + i * (r.h + BFC_GAP);
		/* the open one is drawn later, over the others */
		if (i == open)
		{
			continue;
		}
		BFC_Layout(i, &r, &l);
		BFC_CardInput(&bfc.cards[i], &r, &l);
		BFC_CardPaint(&bfc.cards[i], &r, &l, 0.0f);
		if (bfcArrowCount < BEUI_FAVCARDS)
		{
			bfcArrowRect[bfcArrowCount] = l.arrow;
			bfcArrowId[bfcArrowCount] = l.arrowId;
			bfcArrowCount++;
		}
	}
}

/* the open card with its players, over everything of the menu */
void BEUI_FavCards_DrawOpen(void)
{
	bfcLayout_t l;

	if (bfp.drawIndex < 0 || bfp.drawIndex >= bfc.count)
	{
		return;
	}
	/* folded by its arrow this frame: drawn as the others */
	BFC_Layout(bfp.drawIndex, &bfp.card, &l);
	if (bfp.extH > 0.0f)
	{
		uikRect_t ext;

		/* hovered last: not a card hidden under it */
		ext.x = bfp.card.x;
		ext.y = bfp.card.y + bfp.card.h;
		ext.w = bfp.card.w;
		ext.h = bfp.extH;
		UIK_Hover(UIK_Id("favplayers"), &ext);
	}
	BFC_CardPaint(&bfc.cards[bfp.drawIndex], &bfp.card, &l, bfp.extH);
	bfp.drawIndex = -1;
}
