/*
===========================================================================
beui_solo.c - SOLO: single player against bots

  SOLO  [ Campaign | Skirmish ]
               <   TIER 2   >
                 o o == . . . .          (a dot for every tier)
      [map]    [map]    [map]    [map]   (won: skull of its skill on the shot)
             Q3DM5  The Forgotten Place
        [You]  VS  [bot] [bot] [bot]
     [skull]  [skull]  [skull]  [skull]  [skull]
      (6 medals with counts)
  [BACK] [RESET]                                   [FIGHT]

Tier: the arrows, a dot, left / right or the wheel. Map: click, up / down.

Campaign is the Quake 3 single player game of the classic menu (ui_splevel.c):
the same tiers, the same progress (g_spScores*, g_spAwards) and the same start
(UI_SPArena_Start), only drawn with the kit. The match is played on OSP's
qagame as g_gametype 2; the classic post game screen follows it and its
"levelselect" brings this screen back (BEUI_OpenSoloLevelSelect).

Skirmish is the create server screen without the title, server name and pure
(BEUI_CreateServerSolo*): a local game with bots and the OSP modes. It loads
its map list on the first switch to the tab only.

Shown in the main menu while be_mainMenuSolo is 1.
===========================================================================
*/

#include "../beui_local.h"

#define BSO_TITLE_Y      18.0f
#define BSO_TOP          46.0f
#define BSO_CARD_GAP     14.0f
#define BSO_CARD_TEXT_H  16.0f
#define BSO_CARD_MAX_W   150.0f
#define BSO_PORTRAIT     56.0f
#define BSO_ARROW_W      22.0f
#define BSO_SKILL_Y      338.0f
#define BSO_SKILL_H      40.0f
#define BSO_SKILL_MAX_W  110.0f
#define BSO_AWARDS_Y     390.0f
#define BSO_FOOTER_Y     448.0f
#define BSO_MEDAL        30.0f
#define BSO_MAX_BOTS     7

#define BSO_TAB_CAMPAIGN 0
#define BSO_TAB_SKIRMISH 1

static const char* const bso_tabNames[] = { "Campaign", "Skirmish" };
static const char* const bso_skillNames[] =
{
	"I Can Win", "Bring It On", "Hurt Me Plenty", "Hardcore", "Nightmare!"
};
static const char* const bso_awardNames[6] =
{
	"Accuracy", "Impressive", "Excellent", "Gauntlet", "Frags", "Perfect"
};

typedef struct
{
	int         tab;
	qboolean    skirmishReady;   /* create server state loaded */

	/* tiers as ui_splevel.c counts them: training -1, final = number of tiers */
	int         trainingTier;
	int         finalTier;
	int         minTier;
	int         maxTier;
	int         currentSet;      /* tier the player is in */
	int         currentGame;
	int         trainingLevel;

	int         tier;            /* shown */
	int         arena;           /* chosen in it */
	int         numMaps;
	const char* infos[ARENAS_PER_TIER];
	char        names[ARENAS_PER_TIER][16];
	qhandle_t   shots[ARENAS_PER_TIER];
	int         scores[ARENAS_PER_TIER];   /* place, 0 - not played */
	int         skills[ARENAS_PER_TIER];

	int         numBots;
	qhandle_t   botIcons[BSO_MAX_BOTS];
	char        botNames[BSO_MAX_BOTS][16];

	int         awards[6];
	qhandle_t   medals[6];
	qhandle_t   skillIcons[5];   /* menu/art/skill1..5 of Quake 3, 0 if missing */
	sfxHandle_t nightmareSound;
	qhandle_t   unknownMap;
	int         startTime;
} beuiSolo_t;

static beuiSolo_t bso;
#define BSO_TAB_CVAR "ui_soloTab"   /* archived: tab opened last */
static int        bso_lastTab;   /* kept between openings */

/* --------------------------------------------------------------------- */
/* campaign data                                                         */
/* --------------------------------------------------------------------- */

static qboolean BSO_Locked(int tier)
{
	return tier > bso.currentSet ? qtrue : qfalse;
}

static qboolean BSO_Special(int tier)
{
	return (tier == bso.trainingTier || tier == bso.finalTier) ? qtrue : qfalse;
}

static const char* BSO_TierName(int tier)
{
	if (tier == bso.trainingTier)
	{
		return "Training";
	}
	if (tier == bso.finalTier)
	{
		return "Final";
	}
	return va("Tier %d", tier + 1);
}

/* the player's tier and game, as UI_SPLevelMenu finds them */
static void BSO_ReadProgress(void)
{
	const char* info;
	int         level;

	bso.trainingTier = -1;
	info = UI_GetSpecialArenaInfo("training");
	if (info)
	{
		bso.minTier = bso.trainingTier;
		bso.trainingLevel = atoi(Info_ValueForKey(info, "num"));
	}
	else
	{
		bso.minTier = 0;
		bso.trainingLevel = -2;
	}

	bso.finalTier = UI_GetNumSPTiers();
	if (UI_GetSpecialArenaInfo("final"))
	{
		bso.maxTier = bso.finalTier;
	}
	else
	{
		bso.maxTier = bso.finalTier - 1;
		if (bso.maxTier < bso.minTier)
		{
			bso.maxTier = bso.minTier;
		}
	}

	level = UI_GetCurrentGame();
	if (level == -1)
	{
		level = UI_GetNumSPArenas() - 1;
		if (bso.maxTier == bso.finalTier)
		{
			level++;
		}
	}
	if (level == bso.trainingLevel)
	{
		bso.currentSet = -1;
		bso.currentGame = 0;
	}
	else
	{
		bso.currentSet = level / ARENAS_PER_TIER;
		bso.currentGame = level % ARENAS_PER_TIER;
	}
}

static void BSO_SetBots(void)
{
	char        bots[MAX_INFO_STRING];
	const char* botInfo;
	char*       p;
	char*       bot;

	bso.numBots = 0;
	if (bso.arena < 0 || bso.arena >= bso.numMaps || !bso.infos[bso.arena])
	{
		return;
	}

	Q_strncpyz(bots, Info_ValueForKey(bso.infos[bso.arena], "bots"), sizeof(bots));
	p = bots;
	while (*p && bso.numBots < BSO_MAX_BOTS)
	{
		while (*p == ' ')
		{
			p++;
		}
		if (!*p)
		{
			break;
		}
		bot = p;
		while (*p && *p != ' ')
		{
			p++;
		}
		if (*p)
		{
			*p++ = 0;
		}

		botInfo = UI_GetBotInfoByName(bot);
		if (botInfo)
		{
			bso.botIcons[bso.numBots] = BEUI_ModelIcon(Info_ValueForKey(botInfo, "model"));
			Q_strncpyz(bso.botNames[bso.numBots], Info_ValueForKey(botInfo, "name"), sizeof(bso.botNames[0]));
		}
		else
		{
			bso.botIcons[bso.numBots] = 0;
			Q_strncpyz(bso.botNames[bso.numBots], bot, sizeof(bso.botNames[0]));
		}
		Q_CleanStr(bso.botNames[bso.numBots]);
		bso.numBots++;
	}
}

static void BSO_SetMap(int n, int level, const char* info)
{
	char map[MAX_QPATH];

	bso.infos[n] = info;
	Q_strncpyz(map, Info_ValueForKey(info, "map"), sizeof(map));
	Q_strncpyz(bso.names[n], map, sizeof(bso.names[n]));
	Q_strupr(bso.names[n]);
	bso.shots[n] = trap_R_RegisterShaderNoMip(va("levelshots/%s", map));
	if (!bso.shots[n])
	{
		bso.shots[n] = bso.unknownMap;
	}
	UI_GetBestScore(level, &bso.scores[n], &bso.skills[n]);
}

/* the maps of bso.tier; the choice is kept in ui_spSelection as the classic menu does */
static void BSO_SetTier(int tier)
{
	const char* info;
	int         n;

	bso.tier = (int)Com_Clamp(bso.minTier, bso.maxTier, tier);
	memset(bso.infos, 0, sizeof(bso.infos));
	bso.numMaps = 0;

	if (BSO_Special(bso.tier))
	{
		info = UI_GetSpecialArenaInfo(bso.tier == bso.trainingTier ? "training" : "final");
		if (info)
		{
			BSO_SetMap(0, atoi(Info_ValueForKey(info, "num")), info);
			bso.numMaps = 1;
		}
		bso.arena = 0;
	}
	else
	{
		for (n = 0; n < ARENAS_PER_TIER; n++)
		{
			info = UI_GetArenaInfoByNumber(bso.tier * ARENAS_PER_TIER + n);
			if (!info)
			{
				break;
			}
			BSO_SetMap(n, bso.tier * ARENAS_PER_TIER + n, info);
			bso.numMaps++;
		}
		if (bso.arena < 0 || bso.arena >= bso.numMaps)
		{
			bso.arena = 0;
		}
	}

	if (!BSO_Locked(bso.tier))
	{
		trap_Cvar_SetValue("ui_spSelection", bso.tier * ARENAS_PER_TIER + bso.arena);
	}
	BSO_SetBots();
}

static void BSO_SelectArena(int arena)
{
	if (arena < 0 || arena >= bso.numMaps || arena == bso.arena)
	{
		return;
	}
	bso.arena = arena;
	if (!BSO_Locked(bso.tier))
	{
		trap_Cvar_SetValue("ui_spSelection", bso.tier * ARENAS_PER_TIER + bso.arena);
	}
	BSO_SetBots();
}

static void BSO_LoadCampaign(void)
{
	char buf[MAX_CVAR_VALUE_STRING];
	int  n;
	int  i;

	BSO_ReadProgress();

	for (i = 0; i < 6; i++)
	{
		bso.awards[i] = UI_GetAwardLevel(i);
	}
	bso.awards[AWARD_FRAGS] = 100 * (bso.awards[AWARD_FRAGS] / 100);

	/* the last choice, else where the player is */
	trap_Cvar_VariableStringBuffer("ui_spSelection", buf, sizeof(buf));
	if (buf[0])
	{
		n = atoi(buf);
		bso.arena = n < 0 ? 0 : n % ARENAS_PER_TIER;
		BSO_SetTier(n < 0 ? bso.trainingTier : n / ARENAS_PER_TIER);
	}
	else
	{
		bso.arena = bso.currentGame;
		BSO_SetTier(bso.currentSet);
	}
}

static int BSO_Skill(void)
{
	return (int)Com_Clamp(1, 5, trap_Cvar_VariableValue("g_spSkill"));
}

static void BSO_Fight(void)
{
	if (bso.arena < 0 || bso.arena >= bso.numMaps || BSO_Locked(bso.tier) ||
	        (bso.startTime && uis.realtime - bso.startTime < 3000))
	{
		return;
	}
	bso.startTime = uis.realtime;
	trap_S_StartLocalSound(menu_in_sound, CHAN_LOCAL_SOUND);
	UI_SPArena_Start(bso.infos[bso.arena]);
}

static void BSO_ResetAction(qboolean yes)
{
	if (!yes)
	{
		return;
	}
	UI_NewGame();
	trap_Cvar_SetValue("ui_spSelection", -4);
	BSO_LoadCampaign();
}

/* --------------------------------------------------------------------- */
/* campaign drawing                                                      */
/* --------------------------------------------------------------------- */

static void BSO_GoTier(int tier)
{
	if (tier < bso.minTier || tier > bso.maxTier || tier == bso.tier)
	{
		return;
	}
	trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
	BSO_SetTier(tier);
}

/* skull of a skill, 1..5; 0 if the pak has none */
static qhandle_t BSO_SkillIcon(int skill)
{
	return bso.skillIcons[(int)Com_Clamp(1, 5, skill) - 1];
}

/* tall rounded arrow beside the maps, as the arrows of the classic level menu
   (dir 1 - previous tier, -1 - next); not shown at the ends */
static qboolean BSO_Arrow(const char* idStr, float x, float y, float h, int dir, qboolean enabled)
{
	uikRect_t r;
	uikId_t   id = UIK_Id(idStr);
	qboolean  clicked;
	qboolean  hot;

	if (!enabled)
	{
		return qfalse;
	}
	r.x = x;
	r.y = y;
	r.w = BSO_ARROW_W;
	r.h = h;
	clicked = UIK_ClickNav(id, &r);
	hot = UIK_IsHotNav(id) || UIK_IsActive(id);
	/* no frame: a soft pill shows under the mouse only */
	if (hot)
	{
		UIK_RoundRect(UIK_RR_VPILL, r.x, r.y, r.w, r.h, uik_theme.rowHover, NULL);
	}
	UIK_Text(x + r.w * 0.5f - dir * 0.5f, y + h * 0.5f - 1.0f, dir > 0 ? "<" : ">", UIK_TEXT_TITLE,
	         UIK_HOT(hot, uik_theme.title), UIK_ALIGN_CENTER | UIK_VCENTER);
	UIK_TooltipArea(&r, BSO_TierName(bso.tier - dir));
	return clicked;
}

/* TIER 2 with arrows and a dot for every tier; returns the bottom */
static float BSO_DrawTierSwitch(float y)
{
	char upper[32];

	Q_strncpyz(upper, BSO_TierName(bso.tier), sizeof(upper));
	Q_strupr(upper);
	UIK_Text((BEUI_X0() + BEUI_X1()) * 0.5f, y + 12.0f, upper, UIK_TEXT_TITLE,
	         BSO_Locked(bso.tier) ? uik_theme.textDim : uik_theme.title, UIK_ALIGN_CENTER | UIK_VCENTER | UIK_SHADOW);
	return y + 32.0f;
}

/* four cards over the width; the skull of the won skill on the levelshot */
static float BSO_DrawMaps(float y)
{
	static const vec4_t dimShot = { 0.35f, 0.35f, 0.35f, 1.0f };
	static const vec4_t strip   = { 0.0f, 0.0f, 0.0f, 0.65f };
	qboolean locked = BSO_Locked(bso.tier);
	/* room for the arrows on both sides */
	float    w = BEUI_X1() - BEUI_X0() - 2.0f * (BSO_ARROW_W + BSO_CARD_GAP);
	float    cardW = (w - BSO_CARD_GAP * (ARENAS_PER_TIER - 1)) / ARENAS_PER_TIER;
	float    shotH;
	float    rowW;
	float    mid = (BEUI_X0() + BEUI_X1()) * 0.5f;
	float    x;
	int      n;

	if (cardW > BSO_CARD_MAX_W)
	{
		cardW = BSO_CARD_MAX_W;
	}
	shotH = cardW * 0.75f;

	/* < and > right by the cards of this tier (one card: close to it) */
	rowW = bso.numMaps * cardW + (bso.numMaps > 0 ? bso.numMaps - 1 : 0) * BSO_CARD_GAP;
	if (BSO_Arrow("tierprev", mid - rowW * 0.5f - BSO_CARD_GAP - BSO_ARROW_W, y, shotH + BSO_CARD_TEXT_H, 1,
	              bso.tier > bso.minTier))
	{
		BSO_GoTier(bso.tier - 1);
	}
	if (BSO_Arrow("tiernext", mid + rowW * 0.5f + BSO_CARD_GAP, y, shotH + BSO_CARD_TEXT_H, -1,
	              bso.tier < bso.maxTier))
	{
		BSO_GoTier(bso.tier + 1);
	}

	/* the row centered: one card (training, final) or four */
	x = mid - (bso.numMaps * cardW + (bso.numMaps - 1) * BSO_CARD_GAP) * 0.5f;

	UIK_PushId("maps");
	for (n = 0; n < bso.numMaps; n++)
	{
		uikRect_t r;
		uikId_t   id;
		qboolean  hot;
		qhandle_t skull;
		float     cx = x + n * (cardW + BSO_CARD_GAP);

		r.x = cx;
		r.y = y;
		r.w = cardW;
		r.h = shotH + BSO_CARD_TEXT_H;

		UIK_PushIdInt(n);
		id = UIK_Id("card");
		UIK_PopId();
		if (UIK_ClickNav(id, &r))
		{
			if (n != bso.arena)
			{
				trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
				BSO_SelectArena(n);
			}
			else if (UIK_LastClickDouble())
			{
				BSO_Fight();
			}
		}
		hot = UIK_IsHotNav(id);

		UIK_Image(bso.shots[n], cx, y, cardW, shotH, locked ? dimShot : NULL);
		UIK_FillRect(cx, y + shotH, cardW, BSO_CARD_TEXT_H, strip);
		UIK_Text(cx + cardW * 0.5f, y + shotH + BSO_CARD_TEXT_H * 0.5f, bso.names[n], UIK_TEXT_SMALL,
		         locked ? uik_theme.textDim : (n == bso.arena ? uik_theme.highlight : uik_theme.text),
		         UIK_ALIGN_CENTER | UIK_VCENTER);
		/* won: the skull of its skill, nothing else */
		skull = (!locked && bso.scores[n] == 1) ? BSO_SkillIcon(bso.skills[n]) : 0;
		if (skull)
		{
			UIK_Image(skull, cx + cardW - 26.0f, y + 4.0f, 22.0f, 22.0f, NULL);
		}
		else if (!locked && bso.scores[n] == 1)
		{
			UIK_Icon(UIK_ICON_CHECK, cx + cardW - 15.0f, y + 7.0f, 8.0f, 8.0f, uik_theme.accent);
		}
		/* no frame at rest: the chosen card gets a rounded outline around it, a hovered one a faint one */
		if (n == bso.arena && !locked)
		{
			UIK_RoundRect(UIK_RR_PANEL, cx - 4.0f, y - 4.0f, cardW + 8.0f, r.h + 8.0f, NULL, uik_theme.highlight);
		}
		else
		{
			UIK_RoundRect(UIK_RR_PANEL, cx - 4.0f, y - 4.0f, cardW + 8.0f, r.h + 8.0f, NULL, UIK_EDGE(hot));
		}
	}
	UIK_PopId();

	if (locked)
	{
		float mx = (BEUI_X0() + BEUI_X1()) * 0.5f;
		float my = y + shotH * 0.5f;

		UIK_Text(mx, my - 8.0f, "LOCKED", UIK_TEXT_TITLE, uik_theme.title, UIK_ALIGN_CENTER | UIK_VCENTER | UIK_SHADOW);
		UIK_Text(mx, my + 14.0f, va("Win every map of %s to open it", BSO_TierName(bso.currentSet)),
		         UIK_TEXT_NORMAL, uik_theme.text, UIK_ALIGN_CENTER | UIK_VCENTER | UIK_SHADOW);
	}
	return y + shotH + BSO_CARD_TEXT_H;
}

/* map name and long name, centered */
static float BSO_DrawMapName(float y)
{
	const char* info;
	char        line[MAX_INFO_VALUE];
	char        map[32];

	if (BSO_Locked(bso.tier) || bso.arena < 0 || bso.arena >= bso.numMaps)
	{
		return y;
	}
	info = bso.infos[bso.arena];
	Q_strncpyz(map, Info_ValueForKey(info, "map"), sizeof(map));
	Q_strupr(map);
	/* the long name alone; the file name only when the arena has none */
	Q_strncpyz(line, Info_ValueForKey(info, "longname"), sizeof(line));
	if (!line[0])
	{
		Q_strncpyz(line, map, sizeof(line));
	}
	UIK_Text((BEUI_X0() + BEUI_X1()) * 0.5f, y + 9.0f, line, UIK_TEXT_MEDIUM, uik_theme.title,
	         UIK_ALIGN_CENTER | UIK_VCENTER | UIK_SHADOW);
	return y + 20.0f;
}

static void BSO_Portrait(float x, float y, qhandle_t icon, const char* name, qboolean you)
{
	const float pad = 6.0f;   /* the square icon stays inside the round corners */

	/* rounded plate; the player's own one tinted with the accent */
	UIK_RoundRect(UIK_RR_PANEL, x, y, BSO_PORTRAIT, BSO_PORTRAIT, uik_theme.fieldBg,
	              you ? uik_theme.accent : NULL);
	if (icon)
	{
		UIK_Image(icon, x + pad, y + pad, BSO_PORTRAIT - pad * 2.0f, BSO_PORTRAIT - pad * 2.0f, NULL);
	}
	else
	{
		UIK_Text(x + BSO_PORTRAIT * 0.5f, y + BSO_PORTRAIT * 0.5f, "?", UIK_TEXT_TITLE, uik_theme.textDim,
		         UIK_ALIGN_CENTER | UIK_VCENTER);
	}
	UIK_PushClip(x - 10.0f, y + BSO_PORTRAIT, BSO_PORTRAIT + 20.0f, 16.0f);
	UIK_Text(x + BSO_PORTRAIT * 0.5f, y + BSO_PORTRAIT + 8.0f, name, UIK_TEXT_NORMAL,
	         you ? uik_theme.highlight : uik_theme.text, UIK_ALIGN_CENTER | UIK_VCENTER);
	UIK_PopClip();
}

/* You  VS  the bots of the map */
static float BSO_DrawLineup(float y)
{
	char  name[MAX_NAME_LENGTH];
	char  model[MAX_QPATH];
	float step = BSO_PORTRAIT + 14.0f;
	float vsW = 44.0f;
	float total;
	float x;
	int   n;

	if (BSO_Locked(bso.tier) || !bso.numBots)
	{
		return y;
	}
	total = step + vsW + bso.numBots * step - 14.0f;
	x = (BEUI_X0() + BEUI_X1()) * 0.5f - total * 0.5f;

	trap_Cvar_VariableStringBuffer("name", name, sizeof(name));
	Q_CleanStr(name);
	trap_Cvar_VariableStringBuffer("model", model, sizeof(model));
	BSO_Portrait(x, y, BEUI_ModelIcon(model), name, qtrue);
	x += step;
	UIK_Text(x + vsW * 0.5f - 7.0f, y + BSO_PORTRAIT * 0.5f, "VS", UIK_TEXT_TITLE, uik_theme.title,
	         UIK_ALIGN_CENTER | UIK_VCENTER | UIK_SHADOW);
	x += vsW;
	for (n = 0; n < bso.numBots; n++, x += step)
	{
		BSO_Portrait(x, y, bso.botIcons[n], bso.botNames[n], qfalse);
	}
	return y + BSO_PORTRAIT + 18.0f;
}

/* five buttons with the skulls; the chosen one framed. Nightmare! speaks */
static float BSO_DrawSkill(float y)
{
	float w = BEUI_X1() - BEUI_X0();
	float bw = (w - 4.0f * 6.0f) / 5.0f;
	float x;
	int   skill = BSO_Skill();
	int   s;

	if (bw > BSO_SKILL_MAX_W)
	{
		bw = BSO_SKILL_MAX_W;
	}
	x = (BEUI_X0() + BEUI_X1()) * 0.5f - (bw * 5.0f + 24.0f) * 0.5f;

	UIK_PushId("skill");
	for (s = 1; s <= 5; s++, x += bw + 6.0f)
	{
		uikRect_t r;
		uikId_t   id;
		qboolean  on = (s == skill) ? qtrue : qfalse;
		qboolean  hot;
		qhandle_t icon = BSO_SkillIcon(s);
		static const vec4_t dim = { 1.0f, 1.0f, 1.0f, 0.35f };

		r.x = x;
		r.y = y;
		r.w = bw;
		r.h = BSO_SKILL_H;
		UIK_PushIdInt(s);
		id = UIK_Id("btn");
		UIK_PopId();
		if (UIK_ClickNav(id, &r) && !on)
		{
			trap_Cvar_SetValue("g_spSkill", s);
			trap_S_StartLocalSound(s == 5 ? bso.nightmareSound : menu_move_sound, CHAN_ANNOUNCER);
			on = qtrue;
		}
		hot = UIK_IsHotNav(id);

		UIK_RoundRect(UIK_RR_FIELD, r.x, r.y, r.w, r.h, hot ? uik_theme.rowHover : uik_theme.fieldBg,
		              on ? uik_theme.highlight : NULL);
		if (icon)
		{
			UIK_Image(icon, x + bw * 0.5f - 12.0f, y + 4.0f, 24.0f, 24.0f, on || hot ? NULL : dim);
		}
		else
		{
			UIK_Text(x + bw * 0.5f, y + 16.0f, va("%d", s), UIK_TEXT_LARGE, on ? uik_theme.highlight : uik_theme.textDim,
			         UIK_ALIGN_CENTER | UIK_VCENTER);
		}
		UIK_Text(x + bw * 0.5f, y + BSO_SKILL_H - 9.0f, bso_skillNames[s - 1], UIK_TEXT_SMALL,
		         on ? uik_theme.highlight : UIK_HOT(hot, uik_theme.textDim), UIK_ALIGN_CENTER | UIK_VCENTER);
	}
	UIK_PopId();
	return y + BSO_SKILL_H;
}

/* the six medals in a row, centered */
static void BSO_DrawAwards(float y)
{
	static const vec4_t dim = { 1.0f, 1.0f, 1.0f, 0.25f };
	float step = BSO_MEDAL + 40.0f;
	float x = (BEUI_X0() + BEUI_X1()) * 0.5f - step * 3.0f;
	int   n;

	for (n = 0; n < 6; n++, x += step)
	{
		uikRect_t   r;
		int         v = bso.awards[n];
		const char* count;

		UIK_Image(bso.medals[n], x + (step - BSO_MEDAL) * 0.5f, y, BSO_MEDAL, BSO_MEDAL, v > 0 ? NULL : dim);
		if (v >= 1000000)
		{
			count = va("%dm", v / 1000000);
		}
		else if (v >= 1000)
		{
			count = va("%dk", v / 1000);
		}
		else
		{
			count = va("%d", v);
		}
		UIK_Text(x + step * 0.5f, y + BSO_MEDAL + 7.0f, count, UIK_TEXT_SMALL,
		         v > 0 ? uik_theme.value : uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
		r.x = x;
		r.y = y;
		r.w = step;
		r.h = BSO_MEDAL + 14.0f;
		UIK_TooltipArea(&r, bso_awardNames[n]);
	}
}

static void BSO_DrawCampaignFooter(void)
{
	uikRect_t r;

	r.y = BSO_FOOTER_Y;
	r.h = 20.0f;
	r.w = 80.0f;
	r.x = BEUI_X0() - 4.0f;
	if (UIK_Button("BACK", &r, UIK_TEXT_LARGE))
	{
		UIK_PopScreen();
		return;
	}
	r.x += r.w + 8.0f;
	if (UIK_Button("RESET", &r, UIK_TEXT_LARGE))
	{
		UIK_ConfirmOpen("RESET CAMPAIGN PROGRESS?", BSO_ResetAction);
	}
	UIK_TooltipArea(&r, "Clears the single player progress, scores and awards. Start over from the beginning.");

	r.w = 120.0f;
	r.x = BEUI_X1() + 4.0f - r.w;
	if (UIK_Button("FIGHT", &r, UIK_TEXT_LARGE))
	{
		BSO_Fight();
	}
	if (BSO_Locked(bso.tier))
	{
		UIK_TooltipArea(&r, "This tier is locked.");
	}
}

static void BSO_DrawCampaign(void)
{
	float    y = BSO_TOP;
	qboolean keys = (UIK_HasFocus(0) && !UIK_NavActive()) ? qtrue : qfalse;
	int      wheel = UIK_Wheel();

	/* keys: left / right and the wheel the tier, up / down the map, Enter fights */
	if (keys && (UIK_KeyPressed(K_LEFTARROW) || UIK_KeyPressed(K_KP_LEFTARROW)))
	{
		BSO_GoTier(bso.tier - 1);
	}
	if (keys && (UIK_KeyPressed(K_RIGHTARROW) || UIK_KeyPressed(K_KP_RIGHTARROW)))
	{
		BSO_GoTier(bso.tier + 1);
	}
	if (keys && (UIK_KeyPressed(K_UPARROW) || UIK_KeyPressed(K_KP_UPARROW)))
	{
		BSO_SelectArena(bso.arena - 1);
	}
	if (keys && (UIK_KeyPressed(K_DOWNARROW) || UIK_KeyPressed(K_KP_DOWNARROW)))
	{
		BSO_SelectArena(bso.arena + 1);
	}
	if (keys && (UIK_KeyPressed(K_ENTER) || UIK_KeyPressed(K_KP_ENTER)))
	{
		BSO_Fight();
	}
	if (wheel)
	{
		BSO_GoTier(bso.tier + (wheel > 0 ? -1 : 1));
	}

	y = BSO_DrawTierSwitch(y);
	y = BSO_DrawMaps(y + 4.0f) + 8.0f;
	y = BSO_DrawMapName(y) + 10.0f;
	BSO_DrawLineup(y);
	BSO_DrawSkill(BSO_SKILL_Y);
	BSO_DrawAwards(BSO_AWARDS_Y);

	BSO_DrawCampaignFooter();
}

/* --------------------------------------------------------------------- */
/* screen                                                                */
/* --------------------------------------------------------------------- */

static void BSO_SetTab(int tab)
{
	bso.tab = tab;
	bso_lastTab = tab;
	UIK_CvarSet(BSO_TAB_CVAR, va("%i", tab));   /* also kept in beconfigs/menu.cfg */
	if (tab == BSO_TAB_SKIRMISH && !bso.skirmishReady)
	{
		BEUI_CreateServerSoloInit();
		bso.skirmishReady = qtrue;
	}
}

static void BSO_DrawHeader(void)
{
	uikRect_t r;
	int       tab = bso.tab;
	float     x0 = BEUI_X0();

	UIK_Text(x0, BSO_TITLE_Y, "SOLO", UIK_TEXT_TITLE, uik_theme.title, UIK_SHADOW | UIK_VCENTER);
	r.x = x0 + UIK_TextWidth("SOLO", UIK_TEXT_TITLE) + 16.0f;
	r.w = 170.0f;
	r.h = 16.0f;
	r.y = BSO_TITLE_Y - r.h * 0.5f;
	if (UIK_Segmented("tab", bso_tabNames, ARRAY_LEN(bso_tabNames), &tab, &r))
	{
		BSO_SetTab(tab);
	}
}

static void BSO_Init(void)
{
	int i;

	memset(&bso, 0, sizeof(bso));
	bso.unknownMap = trap_R_RegisterShaderNoMip("menu/art/unknownmap");
	for (i = 0; i < 6; i++)
	{
		bso.medals[i] = trap_R_RegisterShaderNoMip(ui_medalPicNames[i]);
	}
	for (i = 0; i < 5; i++)
	{
		bso.skillIcons[i] = trap_R_RegisterShaderNoMip(va("menu/art/skill%d", i + 1));
	}
	bso.nightmareSound = trap_S_RegisterSound("sound/misc/nightmare.wav", qfalse);
	/* as the classic level menu: a skill out of 1..5 becomes 2 */
	i = (int)trap_Cvar_VariableValue("g_spSkill");
	if (i < 1 || i > 5)
	{
		trap_Cvar_Set("g_spSkill", "2");
	}
	BSO_LoadCampaign();
	/* the tab opened last, kept in the config between game starts */
	trap_Cvar_Register(NULL, BSO_TAB_CVAR, "0", CVAR_ARCHIVE);
	bso_lastTab = (int)trap_Cvar_VariableValue(BSO_TAB_CVAR) == BSO_TAB_SKIRMISH ? BSO_TAB_SKIRMISH : BSO_TAB_CAMPAIGN;
	BSO_SetTab(bso_lastTab);
}

static void BSO_Draw(void)
{
	BSO_DrawHeader();
	if (bso.tab == BSO_TAB_SKIRMISH)
	{
		BEUI_CreateServerSoloDraw();
	}
	else
	{
		BSO_DrawCampaign();
	}
}

static void BSO_Shutdown(void)
{
	if (bso.skirmishReady)
	{
		BEUI_CreateServerSoloShutdown();
		bso.skirmishReady = qfalse;
	}
}

static const uikScreen_t beui_soloScreen =
{
	"solo",
	BSO_Init,
	BSO_Draw,
	BSO_Shutdown,
	NULL,
	UIK_SCR_FULLSCREEN
};

void BEUI_OpenSolo(void)
{
	UIK_PushScreen(&beui_soloScreen, qfalse);
}

/* "levelselect" after a single player match (post game screen, MENU) */
void BEUI_OpenSoloLevelSelect(void)
{
	trap_Cvar_Register(NULL, BSO_TAB_CVAR, "0", CVAR_ARCHIVE);
	UIK_CvarSet(BSO_TAB_CVAR, va("%i", BSO_TAB_CAMPAIGN));
	BEUI_OpenMainMenu();
	BEUI_OpenSolo();
}
