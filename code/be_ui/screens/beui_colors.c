/*
===========================================================================
beui_colors.c - reading and writing OSP2-BE color cvars as cgame reads them

cgame has two palettes of one-character codes; they differ in the digits:
  CG_ParseColorStr     0 black 7 white 8 orange 9 grey (g_color_table)
  CG_OSPColorFromChar  0 white 7 orange 8 purple 9 light blue

Single colors (cg_plasmaColor, ...): CG_ParseColorStr, a name, digit, letter,
hex, T/E. Some cvars differ, see BEUI_ColorFormat.
Composite colors keep N parts in one string, CG_OSPColorFromChar codes:
  N chars    - one color code per part ("444", "TTE")
  N*6 hex    - rrggbb per part
cg_playerModelColors has 3 parts (head body legs),
cg_playerRailColors has 2 (core rings).
T / E (my team / the other one): uppercase only, t / e are palette letters.
===========================================================================
*/

#include "../beui_local.h"

static qboolean BEUI_IsTeamCode(char c)
{
	return (c == 'T' || c == 'E') ? qtrue : qfalse;
}

static const char* BEUI_TeamCodeName(char c)
{
	return c == 'T' ? "Team" : "Enemy";
}

/*
T / E as cgame (CG_ParseColorStr) reads them: T the color of my team, E of the
other one. In the menu "my team" is cg_myTeam (1 red, 2 blue), else red, the
same as cgame when not in a team.
*/
qboolean BEUI_TeamCodeColor(char c, vec4_t out)
{
	char     value[MAX_CVAR_VALUE_STRING];
	int      my = (int)trap_Cvar_VariableValue("cg_myTeam") == 2 ? 2 : 1;
	qboolean red;

	if (!BEUI_IsTeamCode(c))
	{
		return qfalse;
	}
	red = ((c == 'T') == (my == 1)) ? qtrue : qfalse;
	trap_Cvar_VariableStringBuffer(red ? "cg_redTeamColor" : "cg_blueTeamColor", value, sizeof(value));
	if (!value[0] || !UI_ParseColorStr(value, out))
	{
		if (red)
		{
			Vector4Set(out, 1.0f, 0.0f, 0.0f, 1.0f);
		}
		else
		{
			Vector4Set(out, 0.0f, 0.0f, 1.0f, 1.0f);
		}
	}
	out[3] = 1.0f;
	return qtrue;
}

/* CG_OSPColorFromChar: model, rail and frozen colors, color1 / color2; white for anything else */
static void BEUI_OSPCodeColor(char code, vec4_t out)
{
	if (!Osp2Be_ColorFromChar(code, out))
	{
		Vector4Set(out, 1.0f, 1.0f, 1.0f, 1.0f);
	}
	out[3] = 1.0f;
}

/* the same, or T / E (CG_GetColorFromETCode) */
static void BEUI_PartCodeColor(char code, vec4_t out)
{
	if (!BEUI_TeamCodeColor(code, out))
	{
		BEUI_OSPCodeColor(code, out);
	}
}

/* CG_ParseColorStr */
qboolean BEUI_ParseColor(const char* str, vec4_t out)
{
	/* "gray" is known to the menu only */
	if (!str[0] || strlen(str) > 8 || !Q_stricmp(str, "gray"))
	{
		return qfalse;
	}
	if (!str[1] && BEUI_TeamCodeColor(str[0], out))
	{
		return qtrue;
	}
	if (!UI_ParseColorStr(str, out))
	{
		return qfalse;
	}
	out[3] = 1.0f;
	return qtrue;
}

int BEUI_ColorFormat(const char* cvar)
{
	if (!Q_stricmpn(cvar, "ui_", 3))
	{
		return BEUI_CLR_UI;
	}
	if (Q_stristr(cvar, "FrozenColor"))
	{
		return BEUI_CLR_OSP;
	}
	if (!Q_stricmp(cvar, "cg_chatColor") || !Q_stricmp(cvar, "cg_teamChatColor"))
	{
		return BEUI_CLR_CHAT;
	}
	if (!Q_stricmp(cvar, "cg_scoreboardSpecColor"))
	{
		return BEUI_CLR_LIST;
	}
	return BEUI_CLR_NORMAL;
}

static void BEUI_VecToHex(const vec4_t c, char out[7])
{
	static const char digits[] = "0123456789abcdef";
	int i;

	for (i = 0; i < 3; i++)
	{
		int v = (int)(c[i] * 255.0f + 0.5f);
		if (v < 0) v = 0;
		if (v > 255) v = 255;
		out[i * 2] = digits[(v >> 4) & 15];
		out[i * 2 + 1] = digits[v & 15];
	}
	out[6] = 0;
}

/* first 6 chars of src (no printf precision: plain copy) */
static void BEUI_Copy6(char out[7], const char* src)
{
	int i;

	for (i = 0; i < 6 && src[i]; i++)
	{
		out[i] = src[i];
	}
	out[i] = 0;
}

static qboolean BEUI_IsHex6(const char* s)
{
	int i;

	for (i = 0; i < 6; i++)
	{
		char c = s[i];

		if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
		{
			return qfalse;
		}
	}
	return qtrue;
}

static qboolean BEUI_Hex6ToColor(const char* hex, vec4_t out)
{
	char buf[8];

	BEUI_Copy6(buf, hex);
	return BEUI_IsHex6(buf) && UI_ParseColorStr(buf, out);
}

/* --------------------------------------------------------------------- */

/* text color code of a chat cvar: its first character; 0 if it gives no color */
static char BEUI_ChatCode(const char* value)
{
	char c = value[0];

	if (c >= 'A' && c <= 'Z')
	{
		c += 'a' - 'A';
	}
	/* ^b ^f ^n ^x are text effects */
	if (!c || !strchr(UIK_CHAT_CODES, c))
	{
		return '\0';
	}
	return c;
}

qboolean BEUI_ColorGet(const char* cvar, vec4_t out, char* text, int textSize)
{
	char     value[MAX_CVAR_VALUE_STRING];
	char     code[2];
	char*    p;
	qboolean ok = qfalse;
	int      format = BEUI_ColorFormat(cvar);

	trap_Cvar_VariableStringBuffer(cvar, value, sizeof(value));
	if (!value[0])
	{
		Q_strncpyz(text, "Default", textSize);
		return qfalse;
	}

	switch (format)
	{
		case BEUI_CLR_UI:
			ok = UI_ParseColorStr(value, out);
			break;

		case BEUI_CLR_OSP:
			/* one OSP code, else as usual */
			if (!value[1])
			{
				BEUI_PartCodeColor(value[0], out);
				ok = qtrue;
			}
			else
			{
				ok = BEUI_ParseColor(value, out);
			}
			break;

		case BEUI_CLR_CHAT:
			code[0] = BEUI_ChatCode(value);
			code[1] = '\0';
			if (code[0] && UI_ParseColorStr(code, out))
			{
				Q_strncpyz(value, code, sizeof(value));
				ok = qtrue;
			}
			break;

		case BEUI_CLR_LIST:
			/* the first color is the one drawn */
			for (p = value; *p && *p != ' ' && *p != '\t'; p++)
			{
			}
			*p = '\0';
			ok = BEUI_ParseColor(value, out);
			break;

		default:
			ok = BEUI_ParseColor(value, out);
			break;
	}

	if (!ok)
	{
		Q_strncpyz(text, va("? %s", value), textSize);
		return qfalse;
	}
	out[3] = 1.0f;
	if (!value[1] && BEUI_IsTeamCode(value[0]) && format != BEUI_CLR_UI)
	{
		Q_strncpyz(text, BEUI_TeamCodeName(value[0]), textSize);
	}
	else
	{
		Q_strncpyz(text, value, textSize);
	}
	return qtrue;
}

/* a palette code is stored as is ("4"), anything else as "#rrggbb" (OSP format: "rrggbb", older cgame reads it too) */
void BEUI_ColorSet(const char* cvar, const char* hex6, char code)
{
	char value[16];
	char old[MAX_CVAR_VALUE_STRING];
	int  format = BEUI_ColorFormat(cvar);

	if (code)
	{
		value[0] = code;
		value[1] = 0;
	}
	else
	{
		Com_sprintf(value, sizeof(value), "%s%s", format == BEUI_CLR_OSP ? "" : "#", hex6);
		Q_strlwr(value);
	}

	if (format == BEUI_CLR_LIST)
	{
		const char* tail = old;

		/* the other colors of the list stay */
		trap_Cvar_VariableStringBuffer(cvar, old, sizeof(old));
		while (*tail && *tail != ' ' && *tail != '\t')
		{
			tail++;
		}
		UIK_CvarSet(cvar, va("%s%s", value, tail));
		return;
	}
	UIK_CvarSet(cvar, value);
}

qboolean BEUI_ColorPartGet(const char* cvar, int parts, int part, vec4_t out, char* text, int textSize)
{
	char value[MAX_CVAR_VALUE_STRING];
	int  len;

	trap_Cvar_VariableStringBuffer(cvar, value, sizeof(value));
	len = strlen(value);

	if (len == parts)
	{
		char code = value[part];

		BEUI_PartCodeColor(code, out);
		if (BEUI_IsTeamCode(code))
		{
			Q_strncpyz(text, BEUI_TeamCodeName(code), textSize);
		}
		else
		{
			Com_sprintf(text, textSize, "%c", code);
		}
		return qtrue;
	}
	if (len == parts * 6 && BEUI_Hex6ToColor(&value[part * 6], out))
	{
		char h[7];

		BEUI_Copy6(h, &value[part * 6]);
		Com_sprintf(text, textSize, "#%s", h);
		out[3] = 1.0f;
		return qtrue;
	}

	Q_strncpyz(text, "Default", textSize);
	return qfalse;
}

/*
Writes one part.
A palette code keeps the short form ("4T7") when the other parts are
codes too, or unset (they become 'y', white).
Otherwise all parts go hex: codes are converted, T/E become the color
they stand for now, unset parts become white.
*/
void BEUI_ColorPartSet(const char* cvar, int parts, int part, const char* hex6, char code)
{
	char value[MAX_CVAR_VALUE_STRING];
	char result[MAX_CVAR_VALUE_STRING];
	int  len;
	int  i;

	trap_Cvar_VariableStringBuffer(cvar, value, sizeof(value));
	len = strlen(value);

	if (code && (len == parts || len == 0))
	{
		for (i = 0; i < parts; i++)
		{
			result[i] = (i == part) ? code : (len == parts ? value[i] : 'y');
		}
		result[parts] = 0;
		UIK_CvarSet(cvar, result);
		return;
	}
	BEUI_ColorPartSetHex(cvar, parts, part, hex6, NULL);
}

/*
What the game shows for an unset cg_playerRailColors: color1 (its first code,
0 keeps white) and color2 (the first code, yellow when empty).
*/
void BEUI_OwnRailColors(vec4_t core, vec4_t rings)
{
	char color1[MAX_CVAR_VALUE_STRING];
	char color2[MAX_CVAR_VALUE_STRING];

	Vector4Set(core, 1.0f, 1.0f, 1.0f, 1.0f);
	Vector4Set(rings, 1.0f, 1.0f, 1.0f, 1.0f);
	trap_Cvar_VariableStringBuffer("color1", color1, sizeof(color1));
	trap_Cvar_VariableStringBuffer("color2", color2, sizeof(color2));
	if (!color1[0])
	{
		return;
	}
	if (color1[0] != '0')
	{
		BEUI_OSPCodeColor(color1[0], core);
	}
	if (color2[0])
	{
		BEUI_OSPCodeColor(color2[0], rings);
	}
	else
	{
		Vector4Set(rings, 1.0f, 1.0f, 0.0f, 1.0f);
	}
}

/*
Head, body and legs of cg_playerModelColors / cg_teamModelColors /
cg_enemyModelColors. Unset, as CG_RebuildPlayerColors: you - color1 (rail head
body legs) or green; the others - cg_teamColors / cg_enemyColors (rail head
body legs, or head body legs). qfalse: the game takes the color of the team.
*/
qboolean BEUI_ModelColorsGet(const char* cvar, vec4_t* out)
{
	char     value[MAX_CVAR_VALUE_STRING];
	char     text[64];
	qboolean own = Q_stricmp(cvar, "cg_playerModelColors") ? qfalse : qtrue;
	int      len;
	int      first;
	int      i;

	trap_Cvar_VariableStringBuffer(cvar, value, sizeof(value));
	len = strlen(value);
	if (len == 3 || len == 18)
	{
		for (i = 0; i < 3; i++)
		{
			if (!BEUI_ColorPartGet(cvar, 3, i, out[i], text, sizeof(text)))
			{
				Vector4Set(out[i], 1.0f, 1.0f, 1.0f, 1.0f);
			}
		}
		return qtrue;
	}

	if (own)
	{
		trap_Cvar_VariableStringBuffer("color1", value, sizeof(value));
	}
	else
	{
		trap_Cvar_VariableStringBuffer(Q_stricmp(cvar, "cg_enemyModelColors") ? "cg_teamColors" : "cg_enemyColors",
		                               value, sizeof(value));
	}
	len = strlen(value);
	first = len >= 4 ? 1 : ((len == 3 && !own) ? 0 : -1);
	if (first < 0)
	{
		for (i = 0; i < 3; i++)
		{
			Vector4Set(out[i], 0.0f, 1.0f, 0.0f, 1.0f);
		}
		return own;
	}
	for (i = 0; i < 3; i++)
	{
		if (own)
		{
			BEUI_OSPCodeColor(value[first + i], out[i]);
		}
		else
		{
			BEUI_PartCodeColor(value[first + i], out[i]);
		}
	}
	return qtrue;
}

void BEUI_HexFromVec(const vec4_t c, char out[7])
{
	BEUI_VecToHex(c, out);
}

void BEUI_ColorPartSetHex(const char* cvar, int parts, int part, const char* hex6, vec4_t* fallbacks)
{
	char   value[MAX_CVAR_VALUE_STRING];
	char   result[MAX_CVAR_VALUE_STRING];
	char   text[64];
	char   hex[7];
	vec4_t c;
	int    len;
	int    i;

	trap_Cvar_VariableStringBuffer(cvar, value, sizeof(value));
	len = strlen(value);
	result[0] = 0;
	for (i = 0; i < parts; i++)
	{
		if (i == part)
		{
			BEUI_Copy6(hex, hex6[0] == '#' ? hex6 + 1 : hex6);
		}
		else if (len == parts * 6 && BEUI_IsHex6(&value[i * 6]))
		{
			BEUI_Copy6(hex, &value[i * 6]);   /* already hex: keep it as is */
		}
		else if (BEUI_ColorPartGet(cvar, parts, i, c, text, sizeof(text)))
		{
			BEUI_VecToHex(c, hex);
		}
		else if (fallbacks)
		{
			BEUI_VecToHex(fallbacks[i], hex);
		}
		else
		{
			Q_strncpyz(hex, "ffffff", sizeof(hex));
		}
		Q_strcat(result, sizeof(result), hex);
	}

	Q_strlwr(result);
	UIK_CvarSet(cvar, result);
}
