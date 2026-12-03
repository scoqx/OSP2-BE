// Copyright (C) 1999-2000 Id Software, Inc.
//
/*
=======================================================================

USER INTERFACE MAIN

=======================================================================
*/


#include "ui_local.h"
#include "../qcommon/be_font_shadow.h"


/*
================
vmMain

This is the only way control passes into the module.
This must be the very first function compiled into the .qvm file
================
*/
DLLEXPORT int vmMain(int command, int arg0, int arg1)
{
	if (command != UI_GETAPIVERSION && command != UI_INIT && BEUI_Active())
	{
		int result;

		if (BEUI_Dispatch(command, arg0, arg1, &result))
		{
			return result;
		}
	}

	switch (command)
	{
		case UI_GETAPIVERSION:
			return UI_API_VERSION;

		case UI_INIT:
			UI_Init();
			BEUI_Init();
			return 0;

		case UI_SHUTDOWN:
			UI_Shutdown();
			return 0;

		case UI_KEY_EVENT:
			UI_KeyEvent(arg0, arg1);
			return 0;

		case UI_MOUSE_EVENT:
			UI_MouseEvent(arg0, arg1);
			return 0;

		case UI_REFRESH:
			UI_Refresh(arg0);
			return 0;

		case UI_IS_FULLSCREEN:
			return UI_IsFullscreen();

		case UI_SET_ACTIVE_MENU:
			UI_SetActiveMenu(arg0);
			return 0;

		case UI_CONSOLE_COMMAND:
			return UI_ConsoleCommand(arg0);

		case UI_DRAW_CONNECT_SCREEN:
			UI_DrawConnectScreen(arg0);
			return 0;

		case UI_HASUNIQUECDKEY: // mod authors need to observe this
			return qtrue;       // change this to qfalse for mods!
	}

	return -1;
}


/*
================
cvars
================
*/

typedef struct
{
	vmCvar_t*    vmCvar;
	char*        cvarName;
	char*        defaultString;
	int         cvarFlags;
} cvarTable_t;

#define DECLARE_UI_CVAR
#include "ui_cvar.h"
#undef DECLARE_UI_CVAR

// bk001129 - made static to avoid aliasing.
static cvarTable_t      cvarTable[] =
{

#define UI_CVAR_LIST
#include "ui_cvar.h"
#undef UI_CVAR_LIST

};

// bk001129 - made static to avoid aliasing
static int cvarTableSize = sizeof(cvarTable) / sizeof(cvarTable[0]);


/*
=================
UI_ScanCustomConfigFiles

Scan beconfigs/ directory for CustomConfig_*.cfg files
and set uc_shudBindsList cvar with space-separated list of config names
=================
*/
static void UI_ScanCustomConfigFiles(void)
{
	char        filelist[8192];
	char*        fileptr;
	int         numfiles;
	int         len;
	char        filename[MAX_QPATH];
	char        bindsList[8192];
	int         bindsListLen;
	int         prefixLen;
	int         suffixLen;
	int         nameLen;
	char*        ext;
	int         i;
	int         j;

	bindsList[0] = '\0';
	bindsListLen = 0;
	prefixLen = 13; // length of "CustomConfig_"
	suffixLen = 4;  // length of ".cfg"

	numfiles = trap_FS_GetFileList("beconfigs", ".cfg", filelist, sizeof(filelist));
	if (numfiles > 0)
	{
		fileptr = filelist;
		for (i = 0; i < numfiles && bindsListLen < (int)sizeof(bindsList) - 64; i++)
		{
			// Debug: check if we're processing files correctly
			// Manual strlen for C89 compatibility
			len = 0;
			while (fileptr[len] != '\0')
			{
				len++;
			}

			if (len == 0)
			{
				fileptr++;
				continue;
			}

			if (len > 0 && len < MAX_QPATH)
			{
				Q_strncpyz(filename, fileptr, sizeof(filename));

				// Check if filename starts with "customConfig_" (case-insensitive)
				if (len >= prefixLen + suffixLen)
				{
					qboolean matchesPrefix;
					char c1;
					char c2;
					matchesPrefix = qtrue;
					for (j = 0; j < prefixLen; j++)
					{
						c1 = filename[j];
						c2 = "customConfig_"[j];
						// Convert to lowercase for comparison
						if (c1 >= 'A' && c1 <= 'Z')
						{
							c1 = c1 + ('a' - 'A');
						}
						if (c2 >= 'A' && c2 <= 'Z')
						{
							c2 = c2 + ('a' - 'A');
						}
						if (c1 != c2)
						{
							matchesPrefix = qfalse;
							break;
						}
					}

					// Check if filename ends with ".cfg"
					if (matchesPrefix)
					{
						ext = filename + len - suffixLen;
						if (ext[0] == '.' && ext[1] == 'c' && ext[2] == 'f' && ext[3] == 'g')
						{
							// Extract the name part (between "customConfig_" and ".cfg")
							nameLen = len - prefixLen - suffixLen;
							if (nameLen > 0 && nameLen <= 64)
							{
								// Add to list (separated by spaces)
								if (bindsListLen > 0)
								{
									bindsList[bindsListLen] = ' ';
									bindsListLen++;
								}
								// Copy name part (preserve case from filename)
								for (j = 0; j < nameLen; j++)
								{
									bindsList[bindsListLen + j] = filename[prefixLen + j];
								}
								/* First letter of each name to uppercase (engine may return lowercase) */
								if (nameLen > 0 && bindsList[bindsListLen] >= 'a' && bindsList[bindsListLen] <= 'z')
								{
									bindsList[bindsListLen] = bindsList[bindsListLen] - ('a' - 'A');
								}
								bindsListLen += nameLen;
								bindsList[bindsListLen] = '\0';
							}
						}
					}
				}
			}

			fileptr += len + 1;
		}
	}

	trap_Cvar_Set("uc_shudBindsList", bindsList);
}

/*
=================
UI_RegisterCvars
=================
*/
void UI_RegisterCvars(void)
{
	int         i;
	cvarTable_t* cv;
	float       sensitivityValue;

	for (i = 0, cv = cvarTable ; i < cvarTableSize ; i++, cv++)
	{
		trap_Cvar_Register(cv->vmCvar, cv->cvarName, cv->defaultString, cv->cvarFlags);
	}

	// Save current sensitivity value to uc_sensitivity
	sensitivityValue = trap_Cvar_VariableValue("sensitivity");
	if (sensitivityValue < 0.0f)
	{
		sensitivityValue = 0.0f;
	}
	trap_Cvar_SetValue("uc_sensitivity", sensitivityValue);

	/* uc_gamma: when ui_forceGamma 1, save r_gamma at UI start; when 0 we don't write */
	if (trap_Cvar_VariableValue("ui_forceGamma"))
	{
		float rg = trap_Cvar_VariableValue("r_gamma");
		if (rg < 0.99f || rg > 1.01f)
		{
			trap_Cvar_SetValue("uc_gamma", rg);
		}
	}

	// Scan beconfigs/ directory for customConfig_*.cfg files
	UI_ScanCustomConfigFiles();

	BeFontShadow_UpdateBitmap(be_fontShadowOffset.string);
	BeFontShadow_UpdateTtf(be_ttfShadowOffset.string);
}

/* default of a ui cvar, NULL if it is not one */
const char* UI_CvarDefault(const char* name)
{
	int i;

	for (i = 0; i < cvarTableSize; i++)
	{
		if (!Q_stricmp(cvarTable[i].cvarName, name))
		{
			return cvarTable[i].defaultString;
		}
	}
	return NULL;
}

/*
=================
UI_UpdateCvars
=================
*/
void UI_UpdateCvars(void)
{
	int         i;
	cvarTable_t* cv;

	for (i = 0, cv = cvarTable ; i < cvarTableSize ; i++, cv++)
	{
		trap_Cvar_Update(cv->vmCvar);
	}
}


/*
=================
UI_VideoCheck
=================
*/
void UI_VideoCheck(int time)
{
	if (abs(time - uis.lastVideoCheck) > 1000)
	{

		int oldWidth, oldHeight;
		oldWidth = uis.glconfig.vidWidth;
		oldHeight = uis.glconfig.vidHeight;

		trap_GetGlconfig(&uis.glconfig);

		if (uis.glconfig.vidWidth != oldWidth || uis.glconfig.vidHeight != oldHeight)
		{
			uis.biasY = 0.0;
			uis.biasX = 0.0;
			// for 640x480 virtualized screen
			if (uis.glconfig.vidWidth * 480 > uis.glconfig.vidHeight * 640)
			{
				// wide screen, scale by height
				uis.scale = uis.glconfig.vidHeight * (1.0 / 480.0);
				uis.biasX = 0.5 * (uis.glconfig.vidWidth - (uis.glconfig.vidHeight * (640.0 / 480.0)));
			}
			else
			{
				// no wide screen, scale by width
				uis.scale = uis.glconfig.vidWidth * (1.0 / 640.0);
				uis.biasY = 0.5 * (uis.glconfig.vidHeight - (uis.glconfig.vidWidth * (480.0 / 640)));
			}

			uis.screenXmin = 0.0 - (uis.biasX / uis.scale);
			uis.screenXmax = 640.0 + (uis.biasX / uis.scale);

			uis.screenYmin = 0.0 - (uis.biasY / uis.scale);
			uis.screenYmax = 480.0 + (uis.biasY / uis.scale);

			uis.cursorScaleR = 1.0 / uis.scale;
			if (uis.cursorScaleR < 0.5)
			{
				uis.cursorScaleR = 0.5;
			}
		}

		uis.lastVideoCheck = time;
	}
}

#ifdef __GNUC__
__attribute__((unused))
#endif
static void trap_Cvar_SetDescription_local(const char* name, const char* description)
{
	(void)name;
	(void)description;
}

typedef void (setCvarDescription_t)(const char* name, const char* description);
typedef qboolean(trap_GetValue_t)(char* value, int valueSize, const char* key);

#ifdef Q3_VM

void UI_SetCvarDescription(const char* name, const char* description)
{
	static setCvarDescription_t* setDescription = NULL;

	if (!setDescription)
	{
		int addr;
		char  value[MAX_CVAR_VALUE_STRING];
		trap_GetValue_t* trap_GetValue;

		setDescription = trap_Cvar_SetDescription_local;
		trap_Cvar_VariableStringBuffer("//trap_GetValue", value, sizeof(value));

		if (value[0])
		{
			addr = atoi(value);

			addr = ~addr;

			trap_GetValue = (trap_GetValue_t*)(addr);

			if (trap_GetValue(value, sizeof(value), "trap_Cvar_SetDescription_Q3E"))
			{
				addr = atoi(value);

				addr = ~addr;

				setDescription = (setCvarDescription_t*)addr;
			}
		}
	}

	setDescription(name, description);
}

#else

void UI_SetCvarDescription(const char* name, const char* description)
{
	static int setDescriptionFuncId = 0;

	if (!setDescriptionFuncId)
	{
		int getValueFuncId;
		char  value[MAX_CVAR_VALUE_STRING];

		setDescriptionFuncId = -1;

		trap_Cvar_VariableStringBuffer("//trap_GetValue", value, sizeof(value));

		if (value[0])
		{
			getValueFuncId = atoi(value);

			if (trap_UI_GetValue_Q3E(getValueFuncId, value, sizeof(value), "trap_Cvar_SetDescription_Q3E"))
			{
				setDescriptionFuncId = atoi(value);
			}
		}
	}

	if (setDescriptionFuncId == -1)
	{
		return;
	}

	trap_UI_SetDescription_Q3E(setDescriptionFuncId, name, description);
}

#endif

/*
=================
UI_DrawBlur

Quake3e extension: blurs already rendered frame inside x,y,w,h (screen pixels).
hShader alpha (s/t like trap_R_DrawStretchPic) gives the shape, 0 - rectangle.
Returns qfalse when the engine does not support it.
=================
*/
#ifdef Q3_VM
typedef void (drawBlurPic_t)(float x, float y, float w, float h, float s1, float t1, float s2, float t2, qhandle_t hShader, float radius, float alpha);
#endif

static int UI_BlurFuncId(void)
{
	static int blurFuncId = 0; // 0 - not queried, -1 - unsupported

	if (!blurFuncId)
	{
		char value[MAX_CVAR_VALUE_STRING];

		blurFuncId = -1;
		trap_Cvar_VariableStringBuffer("//trap_GetValue", value, sizeof(value));

		if (value[0])
		{
#ifdef Q3_VM
			trap_GetValue_t* trap_GetValue = (trap_GetValue_t*)(~atoi(value));

			if (trap_GetValue(value, sizeof(value), "trap_R_DrawBlurPic_Q3E"))
			{
				blurFuncId = atoi(value);
			}
#else
			if (trap_UI_GetValue_Q3E(atoi(value), value, sizeof(value), "trap_R_DrawBlurPic_Q3E"))
			{
				blurFuncId = atoi(value);
			}
#endif
		}
	}

	return blurFuncId;
}

/* menus may show the blurred game instead of their background: engine support, r_fbo and ui_menuBlur */
qboolean UI_BlurAvailable(void)
{
	return (ui_menuBlur.value > 0.0f && trap_Cvar_VariableValue("r_fbo") != 0.0f && UI_BlurFuncId() > 0) ? qtrue : qfalse;
}

qboolean UI_DrawBlur(float x, float y, float w, float h, float s1, float t1, float s2, float t2, qhandle_t hShader, float radius, float alpha)
{
	int blurFuncId = UI_BlurFuncId();

	if (blurFuncId <= 0)
	{
		return qfalse;
	}

#ifdef Q3_VM
	((drawBlurPic_t*)(~blurFuncId))(x, y, w, h, s1, t1, s2, t2, hShader, radius, alpha);
#else
	trap_UI_DrawBlurPic_Q3E(blurFuncId, x, y, w, h, s1, t1, s2, t2, hShader, radius, alpha);
#endif
	return qtrue;
}
