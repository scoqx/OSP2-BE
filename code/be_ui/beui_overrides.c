/*
===========================================================================
beui_overrides.c - menu settings that survive autoexec.cfg (be_menuOverrides)

The engine runs default.cfg, q3config.cfg and then autoexec.cfg, so whatever
autoexec.cfg sets wins over what the player chose in the menu. With
be_menuOverrides 1 every cvar the menu changes (UIK_CvarSet hook) is kept in
beconfigs/menu.cfg, and the file is executed on every start of the ui VM,
which comes after autoexec.cfg. Only cvars touched in the menu are written;
latched ones are written as set and apply on the next restart.
Key bindings of the bind rows (UIK_KeySetBinding hook) are kept the same way:
"bind KEY "command"" / "unbind KEY".
===========================================================================
*/

#include "beui_local.h"

#define BOV_FILE        "beconfigs/menu.cfg"
#define BOV_MAX         256
#define BOV_NAME_LEN    64
#define BOV_BINDS       256   /* one per key */
#define BOV_KEY_LEN     32
#define BOV_FLUSH_DELAY 500   /* ms after the last change: sliders are dragged */

typedef struct
{
	char name[BOV_NAME_LEN];
	char value[MAX_CVAR_VALUE_STRING];
	qboolean reset;   /* reset to the default in the menu: "reset name" */
} bovEntry_t;

typedef struct
{
	char key[BOV_KEY_LEN];          /* key name as the engine prints it */
	char command[MAX_CVAR_VALUE_STRING];   /* "" - unbound */
} bovBind_t;

static bovEntry_t bov_entries[BOV_MAX];
static int        bov_count;
static bovBind_t  bov_binds[BOV_BINDS];
static int        bov_bindCount;
static qboolean   bov_loaded;
static qboolean   bov_dirty;
static int        bov_changeTime;
static int        bov_fileMode;    /* be_menuOverrides the file was written with, -1 none */
static qboolean   bov_dropped;     /* the file had a cvar BOV_Skip keeps out: write it again */
static qboolean   bov_asked;       /* the autoexec.cfg question was answered (BEUI_OverridesHint) */

#define BOV_MODE_TAG    "// be_menuOverrides "
#define BOV_ASKED_TAG   "// be_menuAsked"
#define BOV_KEEP_FLAG   "ui_defaultModelSet"   /* kept by BEUI_OverridesKeep, not asked about */

/* written by the menu, but not a setting of the player.
   be_newMenu: the classic menu switches it too and does not write the file, so a kept value
   would undo that switch on the next start */
static qboolean BOV_Skip(const char* name)
{
	static const char* prefixes[] = { "be_menuOverrides", "ui_cs_", "ui_she", "sv_", "g_" };
	static const char* names[] = { "be_newMenu", "fs_game", "cl_paused", "password", "com_errorMessage", "ui_beKillcamFont" };
	int i;

	for (i = 0; i < (int)ARRAY_LEN(prefixes); i++)
	{
		if (!Q_stricmpn(name, prefixes[i], (int)strlen(prefixes[i])))
		{
			return qtrue;
		}
	}
	for (i = 0; i < (int)ARRAY_LEN(names); i++)
	{
		if (!Q_stricmp(name, names[i]))
		{
			return qtrue;
		}
	}
	return qfalse;
}

/* a player name with nothing visible: color codes and control characters only */
static qboolean BOV_EmptyName(const char* s)
{
	while (*s)
	{
		if (Q_IsColorString(s))
		{
			s += 2;
			continue;
		}
		if (*(const unsigned char*)s > ' ')
		{
			return qfalse;
		}
		s++;
	}
	return qtrue;
}

/* value NULL: the cvar was reset to its default */
static void BOV_Put(const char* name, const char* value)
{
	int i;

	if (!name[0] || strlen(name) >= BOV_NAME_LEN)
	{
		return;
	}
	if (BOV_Skip(name))
	{
		bov_dropped = qtrue;
		return;
	}
	for (i = 0; i < bov_count; i++)
	{
		if (!Q_stricmp(bov_entries[i].name, name))
		{
			break;
		}
	}
	/* an empty name kept in the file would wipe the name on every ui start, and the server
	   drops a player with an empty name ("Failed filter check"): forget the entry instead */
	if (!Q_stricmp(name, "name") && value && BOV_EmptyName(value))
	{
		if (i < bov_count)
		{
			bov_count--;
			if (i < bov_count)
			{
				memmove(&bov_entries[i], &bov_entries[i + 1], (bov_count - i) * sizeof(bov_entries[0]));
			}
		}
		bov_dropped = qtrue;
		return;
	}
	if (i == bov_count)
	{
		if (bov_count == BOV_MAX)
		{
			return;
		}
		bov_count++;
		Q_strncpyz(bov_entries[i].name, name, sizeof(bov_entries[i].name));
	}
	bov_entries[i].reset = value ? qfalse : qtrue;
	Q_strncpyz(bov_entries[i].value, value ? value : "", sizeof(bov_entries[i].value));
}

static void BOV_PutBind(const char* key, const char* command)
{
	int i;

	if (!key[0] || strlen(key) >= BOV_KEY_LEN || strchr(key, '"'))
	{
		return;
	}
	for (i = 0; i < bov_bindCount; i++)
	{
		if (!Q_stricmp(bov_binds[i].key, key))
		{
			break;
		}
	}
	if (i == bov_bindCount)
	{
		if (bov_bindCount == BOV_BINDS)
		{
			return;
		}
		bov_bindCount++;
		Q_strncpyz(bov_binds[i].key, key, sizeof(bov_binds[i].key));
	}
	Q_strncpyz(bov_binds[i].command, command, sizeof(bov_binds[i].command));
}

/* a quote in a value would end the string: the engine config writer drops them too */
static const char* BOV_Quoted(const char* text)
{
	static char out[MAX_CVAR_VALUE_STRING];
	char*       s;

	Q_strncpyz(out, text, sizeof(out));
	for (s = out; *s; s++)
	{
		if (*s == '"')
		{
			*s = '\'';
		}
	}
	return out;
}

/* lines "seta name "value"", "reset name", "bind KEY "command"", "unbind KEY" into the tables */
static void BOV_Load(void)
{
	static char  buf[BOV_MAX * (BOV_NAME_LEN + MAX_CVAR_VALUE_STRING + 16) +
	                 BOV_BINDS * (BOV_KEY_LEN + MAX_CVAR_VALUE_STRING + 16)];
	fileHandle_t f;
	int          len;
	char*        p;
	char*        tok;
	char         name[BOV_NAME_LEN];

	bov_loaded = qtrue;
	bov_count = 0;
	bov_bindCount = 0;
	bov_fileMode = -1;
	bov_dropped = qfalse;
	bov_asked = qfalse;

	len = trap_FS_FOpenFile(BOV_FILE, &f, FS_READ);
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

	/* the first line keeps the mode: the file, not q3config.cfg, decides the checkbox */
	p = strstr(buf, BOV_MODE_TAG);
	if (p)
	{
		bov_fileMode = atoi(p + strlen(BOV_MODE_TAG)) ? 1 : 0;
	}
	bov_asked = strstr(buf, BOV_ASKED_TAG) ? qtrue : qfalse;

	p = buf;
	for (;;)
	{
		tok = COM_ParseExt(&p, qtrue);
		if (!tok[0])
		{
			break;
		}
		if (!Q_stricmp(tok, "unbind"))
		{
			tok = COM_ParseExt(&p, qfalse);
			if (tok[0])
			{
				BOV_PutBind(tok, "");
			}
			SkipRestOfLine(&p);
			continue;
		}
		if (!Q_stricmp(tok, "bind"))
		{
			tok = COM_ParseExt(&p, qfalse);
			if (tok[0])
			{
				Q_strncpyz(name, tok, sizeof(name));
				tok = COM_ParseExt(&p, qfalse);
				BOV_PutBind(name, tok);
			}
			SkipRestOfLine(&p);
			continue;
		}
		if (!Q_stricmp(tok, "reset"))
		{
			tok = COM_ParseExt(&p, qfalse);
			if (tok[0])
			{
				BOV_Put(tok, NULL);
			}
			SkipRestOfLine(&p);
			continue;
		}
		if (Q_stricmp(tok, "seta") && Q_stricmp(tok, "set"))
		{
			SkipRestOfLine(&p);
			continue;
		}
		tok = COM_ParseExt(&p, qfalse);
		if (!tok[0])
		{
			continue;
		}
		Q_strncpyz(name, tok, sizeof(name));
		tok = COM_ParseExt(&p, qfalse);
		BOV_Put(name, tok);
		SkipRestOfLine(&p);
	}
}

static void BOV_Write(void)
{
	fileHandle_t f;
	const char*  line;
	int          i;

	bov_dirty = qfalse;
	trap_FS_FOpenFile(BOV_FILE, &f, FS_WRITE);
	if (!f)
	{
		return;
	}
	trap_Cvar_Update(&be_menuOverrides);
	bov_fileMode = be_menuOverrides.integer ? 1 : 0;
	line = va(BOV_MODE_TAG "%i\n", bov_fileMode);
	trap_FS_Write(line, (int)strlen(line), f);
	line = "// OSP2-BE extended menu config: settings changed in the menu, executed after autoexec.cfg\n";
	trap_FS_Write(line, (int)strlen(line), f);
	if (bov_asked || bov_fileMode)
	{
		bov_asked = qtrue;
		line = BOV_ASKED_TAG "\n";
		trap_FS_Write(line, (int)strlen(line), f);
	}
	for (i = 0; i < bov_count; i++)
	{
		if (bov_entries[i].reset)
		{
			line = va("reset %s\n", bov_entries[i].name);
		}
		else
		{
			line = va("seta %s \"%s\"\n", bov_entries[i].name, BOV_Quoted(bov_entries[i].value));
		}
		trap_FS_Write(line, (int)strlen(line), f);
	}
	for (i = 0; i < bov_bindCount; i++)
	{
		if (bov_binds[i].command[0])
		{
			line = va("bind \"%s\" \"%s\"\n", bov_binds[i].key, BOV_Quoted(bov_binds[i].command));
		}
		else
		{
			line = va("unbind \"%s\"\n", bov_binds[i].key);
		}
		trap_FS_Write(line, (int)strlen(line), f);
	}
	trap_FS_FCloseFile(f);
}

static void BOV_Record(const char* name, const char* value)
{
	/* the checkbox may have been clicked this very frame */
	trap_Cvar_Update(&be_menuOverrides);
	if (!be_menuOverrides.integer && Q_stricmp(name, "be_menuOverrides"))
	{
		return;
	}
	/* the mode itself is not an entry (BOV_Skip): it only rewrites the first line */
	if (!bov_loaded)
	{
		BOV_Load();
	}
	BOV_Put(name, value);
	bov_dirty = qtrue;
	bov_changeTime = uis.realtime;
}

static void BOV_RecordBind(int key, const char* command)
{
	char name[BOV_KEY_LEN];

	trap_Cvar_Update(&be_menuOverrides);
	if (!be_menuOverrides.integer || key < 0)
	{
		return;
	}
	trap_Key_KeynumToStringBuf(key, name, sizeof(name));
	if (!name[0])
	{
		return;
	}
	if (!bov_loaded)
	{
		BOV_Load();
	}
	BOV_PutBind(name, command);
	bov_dirty = qtrue;
	bov_changeTime = uis.realtime;
}

void BEUI_OverridesInit(void)
{
	bov_loaded = qfalse;
	bov_dirty = qfalse;
	bov_count = 0;
	bov_bindCount = 0;
	bov_fileMode = -1;
	UIK_SetCvarHook(BOV_Record);
	UIK_SetBindHook(BOV_RecordBind);

	BOV_Load();
	/* q3config.cfg / autoexec.cfg may have lost the mode: the file knows */
	if (bov_fileMode >= 0 && bov_fileMode != be_menuOverrides.integer)
	{
		trap_Cvar_Set("be_menuOverrides", bov_fileMode ? "1" : "0");
		trap_Cvar_Update(&be_menuOverrides);
	}
	/* an old file with be_newMenu etc.: drop those lines before the file is executed */
	if (bov_dropped)
	{
		BOV_Write();
	}
	if (be_menuOverrides.integer && (bov_count || bov_bindCount))
	{
		trap_Cmd_ExecuteText(EXEC_APPEND, "exec " BOV_FILE "\n");
	}
}

void BEUI_OverridesFrame(void)
{
	if (bov_dirty && uis.realtime - bov_changeTime >= BOV_FLUSH_DELAY)
	{
		BOV_Write();
	}
}

void BEUI_OverridesFlush(void)
{
	if (bov_dirty)
	{
		BOV_Write();
	}
}

int BEUI_OverridesCount(void)
{
	if (!bov_loaded)
	{
		BOV_Load();
	}
	return bov_count + bov_bindCount;
}

/* forget all of them; cvars and binds keep their values until autoexec.cfg runs again */
void BEUI_OverridesReset(void)
{
	qboolean keepFlag = BEUI_OverridesKept(BOV_KEEP_FLAG) ? qtrue : qfalse;

	bov_loaded = qtrue;
	bov_count = 0;
	bov_bindCount = 0;
	if (keepFlag)
	{
		BOV_Put(BOV_KEEP_FLAG, "1");
	}
	BOV_Write();
}

/*
autoexec.cfg found and the mode is off: ask once. The answer is the file itself:
once beconfigs/menu.cfg exists (even with no settings in it) the question is not asked again,
whatever q3config.cfg / autoexec.cfg do. Called when the main menu opens.
*/
static void BOV_HintAnswer(qboolean yes)
{
	if (yes)
	{
		UIK_CvarSet("be_menuOverrides", "1");
	}
	if (!bov_loaded)
	{
		BOV_Load();
	}
	bov_asked = qtrue;
	BOV_Write();
}

static int BOV_FileLength(const char* name)
{
	fileHandle_t f;
	int          len;

	len = trap_FS_FOpenFile(name, &f, FS_READ);
	if (!f)
	{
		return -1;
	}
	trap_FS_FCloseFile(f);
	return len;
}

void BEUI_OverridesHint(void)
{
	trap_Cvar_Update(&be_menuOverrides);
	if (be_menuOverrides.integer || UIK_ConfirmActive())
	{
		return;
	}
	if (BOV_FileLength("autoexec.cfg") <= 0)
	{
		return;
	}
	/* a file written only for BEUI_OverridesKeep does not answer the question;
	   an older file without the tag does */
	if (BOV_FileLength(BOV_FILE) >= 0 && (bov_asked || !BEUI_OverridesKept(BOV_KEEP_FLAG)))
	{
		return;
	}
	UIK_ConfirmOpen("autoexec.cfg overwrites menu settings on every start.\nSave menu changes?", BOV_HintAnswer);
}

const char* BEUI_OverridesKept(const char* name)
{
	int i;

	if (!bov_loaded)
	{
		BOV_Load();
	}
	for (i = 0; i < bov_count; i++)
	{
		if (!Q_stricmp(bov_entries[i].name, name))
		{
			return bov_entries[i].reset ? NULL : bov_entries[i].value;
		}
	}
	return NULL;
}

/*
A cvar autoexec.cfg must not take back, kept whatever be_menuOverrides is.
Read back with BEUI_OverridesKept: without be_menuOverrides the file is not executed.
*/
void BEUI_OverridesKeep(const char* name, const char* value)
{
	if (BOV_FileLength("autoexec.cfg") <= 0)
	{
		return;
	}
	if (!bov_loaded)
	{
		BOV_Load();
	}
	BOV_Put(name, value);
	BOV_Write();
}

/*
State of the menu (places of the screens, the local game) kept in the file too with
be_menuOverrides 1, like the settings: some autoexec.cfg clear all the cvars on every
start, and the archived ones are gone then. Written a moment after a change
(BEUI_OverridesFrame) and when the ui VM shuts down; read back with
BEUI_OverridesKept when the cvar is empty.
*/
void BEUI_OverridesStore(const char* name, const char* value)
{
	const char* kept;

	trap_Cvar_Update(&be_menuOverrides);
	if (!be_menuOverrides.integer)
	{
		return;
	}
	if (!bov_loaded)
	{
		BOV_Load();
	}
	kept = BEUI_OverridesKept(name);
	if (kept ? !strcmp(kept, value) : !value[0])
	{
		return;
	}
	BOV_Put(name, value);
	bov_dirty = qtrue;
	bov_changeTime = uis.realtime;
}

void BEUI_StoreGet(const char* name, char* buf, int size)
{
	const char* kept;

	trap_Cvar_VariableStringBuffer(name, buf, size);
	trap_Cvar_Update(&be_menuOverrides);
	if (!buf[0] && be_menuOverrides.integer)
	{
		kept = BEUI_OverridesKept(name);
		if (kept)
		{
			Q_strncpyz(buf, kept, size);
		}
	}
}
