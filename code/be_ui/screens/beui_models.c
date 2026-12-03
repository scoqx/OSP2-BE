/*
===========================================================================
beui_models.c - model picker of the new menu

  MODEL  <what is chosen>
  models        | skins of the model     |   preview of model/skin
  (icon + name) | (icon tiles)           |   (as high as the lists)
  [BACK] [RELOAD MODELS]                     [ APPLY ]

Models come from models/players/<model>/icon_<skin>.tga, like the classic
picker. Click a skin to preview it, double click or APPLY to take it.
Leaving (BACK / Escape) with another model selected asks to save or discard.
Model-only mode (sound sets) lists models without skins.
===========================================================================
*/

#include "../beui_local.h"

#define BMD_MAX_MODELS   128
#define BMD_MAX_SKINS    32
#define BMD_NAME_LEN     32

#define BMD_LIST_X       BEUI_X0()
#define BMD_LIST_W       150.0f
#define BMD_SKINS_X      (BMD_LIST_X + BMD_LIST_W + 10.0f)
#define BMD_SKINS_W      (BEUI_ModelX() - 20.0f - BMD_SKINS_X)
#define BMD_TOP          56.0f
#define BMD_HEIGHT       376.0f
#define BMD_ROW_H        20.0f
#define BMD_TILE_W       54.0f
#define BMD_TILE_H       62.0f
/* preview: as high as the panels of the lists (they have 4 around), APPLY under it in line with BACK */
#define BMD_MODEL_Y      (BMD_TOP - 4.0f)
#define BMD_MODEL_H      (BMD_HEIGHT + 8.0f)
#define BMD_BUTTONS_Y    448.0f

typedef struct
{
	char      name[BMD_NAME_LEN];
	char      skins[BMD_MAX_SKINS][BMD_NAME_LEN];
	int       numSkins;
	int       defaultSkin;     /* index of "default", or 0 */
} bmdModel_t;

typedef struct
{
	bmdModel_t    models[BMD_MAX_MODELS];
	int           numModels;
	int           model;       /* selected */
	int           skin;
	int           startModel;  /* selection when opened: leaving with another one asks */
	int           startSkin;
	char          title[64];
	char          modelCvar[64];
	char          headCvar[64];
	char          colorsCvar[64];
	qboolean      modelOnly;
	uikPanel_t    listPanel;
	uikPanel_t    skinPanel;
	beuiPreview_t preview;
} beuiModelPicker_t;

static beuiModelPicker_t bmd;
static int               bmd_reloadAt;   /* rebuild the list at this time, 0 none */

/* --------------------------------------------------------------------- */

static void BMD_BuildList(void)
{
	char  dirlist[4096];
	char  filelist[4096];
	char  skin[MAX_QPATH];
	char* dirptr;
	char* fileptr;
	int   numdirs;
	int   numfiles;
	int   i;
	int   j;
	int   len;

	bmd.numModels = 0;
	numdirs = trap_FS_GetFileList("models/players", "/", dirlist, sizeof(dirlist));
	dirptr = dirlist;
	for (i = 0; i < numdirs && bmd.numModels < BMD_MAX_MODELS; i++, dirptr += len + 1)
	{
		bmdModel_t* m;

		len = strlen(dirptr);
		if (len && dirptr[len - 1] == '/')
		{
			dirptr[len - 1] = 0;
		}
		if (!dirptr[0] || !strcmp(dirptr, ".") || !strcmp(dirptr, ".."))
		{
			continue;
		}

		m = &bmd.models[bmd.numModels];
		memset(m, 0, sizeof(*m));
		Q_strncpyz(m->name, dirptr, sizeof(m->name));

		numfiles = trap_FS_GetFileList(va("models/players/%s", dirptr), "tga", filelist, sizeof(filelist));
		fileptr = filelist;
		for (j = 0; j < numfiles; j++, fileptr += strlen(fileptr) + 1)
		{
			COM_StripExtension(fileptr, skin, sizeof(skin));
			if (Q_stricmpn(skin, "icon_", 5) || m->numSkins >= BMD_MAX_SKINS)
			{
				continue;
			}
			Q_strncpyz(m->skins[m->numSkins], skin + 5, sizeof(m->skins[0]));
			if (!Q_stricmp(m->skins[m->numSkins], "default"))
			{
				m->defaultSkin = m->numSkins;
			}
			m->numSkins++;
		}

		if (m->numSkins)
		{
			bmd.numModels++;
		}
	}
}

static void BMD_SelectCurrent(void)
{
	char  value[MAX_QPATH];
	char* slash;
	int   i;
	int   j;

	trap_Cvar_VariableStringBuffer(bmd.modelCvar, value, sizeof(value));
	if (!value[0])
	{
		trap_Cvar_VariableStringBuffer("model", value, sizeof(value));
	}
	slash = strchr(value, '/');
	if (slash)
	{
		*slash++ = 0;
	}

	bmd.model = 0;
	bmd.skin = bmd.numModels ? bmd.models[0].defaultSkin : 0;
	for (i = 0; i < bmd.numModels; i++)
	{
		if (Q_stricmp(bmd.models[i].name, value))
		{
			continue;
		}
		bmd.model = i;
		bmd.skin = bmd.models[i].defaultSkin;
		for (j = 0; slash && j < bmd.models[i].numSkins; j++)
		{
			if (!Q_stricmp(bmd.models[i].skins[j], slash))
			{
				bmd.skin = j;
			}
		}
		break;
	}
	bmd.startModel = bmd.model;
	bmd.startSkin = bmd.skin;
}

static qhandle_t BMD_Icon(int model, int skin)
{
	const bmdModel_t* m = &bmd.models[model];
	return trap_R_RegisterShaderNoMip(va("models/players/%s/icon_%s", m->name, m->skins[skin]));
}

static void BMD_Apply(void)
{
	const bmdModel_t* m;
	char value[MAX_QPATH];

	if (bmd.model < 0 || bmd.model >= bmd.numModels)
	{
		return;
	}
	m = &bmd.models[bmd.model];
	if (bmd.modelOnly)
	{
		Q_strncpyz(value, m->name, sizeof(value));
	}
	else
	{
		Com_sprintf(value, sizeof(value), "%s/%s", m->name, m->skins[bmd.skin]);
	}
	UIK_CvarSet(bmd.modelCvar, value);
	if (!Q_stricmp(bmd.modelCvar, "cg_teamModel"))
	{
		BEUI_TeamModelChosen();
	}
	if (bmd.headCvar[0])
	{
		UIK_CvarSet(bmd.headCvar, value);
	}
	trap_S_StartLocalSound(menu_in_sound, CHAN_LOCAL_SOUND);
	UIK_PopScreen();
}

/* another model / skin selected than when the picker was opened */
static qboolean BMD_Changed(void)
{
	if (!bmd.numModels)
	{
		return qfalse;
	}
	if (bmd.model != bmd.startModel)
	{
		return qtrue;
	}
	return (!bmd.modelOnly && bmd.skin != bmd.startSkin) ? qtrue : qfalse;
}

static void BMD_LeaveAnswer(qboolean save)
{
	if (save)
	{
		BMD_Apply();
	}
	else
	{
		UIK_PopScreen();
	}
}

/* BACK / Escape: not applied changes ask first */
static void BMD_Leave(void)
{
	if (!BMD_Changed())
	{
		UIK_PopScreen();
		return;
	}
	UIK_ConfirmOpenEx("The selection is not applied.\nSAVE CHANGES?","SAVE", "DISCARD", BMD_LeaveAnswer, qtrue);
}

static qboolean BMD_Key(int key, qboolean down)
{
	if (down && key == K_ESCAPE && BMD_Changed())
	{
		BMD_Leave();
		return qtrue;
	}
	return qfalse;
}

/* --------------------------------------------------------------------- */

static void BMD_DrawModels(void)
{
	uikRect_t r;
	uikId_t   id;
	int       i;

	UIK_RoundRect(UIK_RR_PANEL, BMD_LIST_X - 4.0f, BMD_TOP - 4.0f, BMD_LIST_W + 8.0f, BMD_HEIGHT + 8.0f, uik_theme.panelBg, NULL);
	UIK_BeginPanel(&bmd.listPanel, "models", BMD_LIST_X, BMD_TOP, BMD_LIST_W, BMD_HEIGHT);
	UIK_PushId("models");
	for (i = 0; i < bmd.numModels; i++)
	{
		const bmdModel_t* m = &bmd.models[i];
		qboolean sel = (i == bmd.model) ? qtrue : qfalse;
		qboolean hot;

		r = UIK_PanelRow(&bmd.listPanel, BMD_ROW_H);
		if (!UIK_PanelRowVisible(&bmd.listPanel, &r))
		{
			continue;
		}

		id = UIK_Id(m->name);
		/* as a Windows list: the row the keyboard moves to is selected */
		if ((UIK_ClickNav(id, &r) || UIK_NavFocused(id)) && !sel)
		{
			bmd.model = i;
			bmd.skin = m->defaultSkin;
			bmd.skinPanel.scroll = bmd.skinPanel.target = 0.0f;
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
			sel = qtrue;
		}
		if (sel)
		{
			UIK_NavSelected(id);   /* Tab comes back to it */
		}
		hot = UIK_IsHotNav(id);

		if (sel)
		{
			UIK_SelectRow(r.x, r.y, r.w, r.h);
		}
		else if (hot)
		{
			UIK_RoundRect(UIK_RR_ROW, r.x, r.y, r.w, r.h, uik_theme.rowHover, NULL);
		}
		if (UIK_NavFocused(id))
		{
			UIK_RoundRect(UIK_RR_ROW, r.x, r.y, r.w, r.h, NULL, uik_theme.highlight);   /* keyboard focus */
		}
		UIK_Image(BMD_Icon(i, m->defaultSkin), r.x + 2.0f, r.y + 2.0f, 16.0f, 16.0f, NULL);
		UIK_Text(r.x + 24.0f, r.y + r.h * 0.5f, m->name, UIK_TEXT_NORMAL,
		         UIK_HOT(sel || hot, uik_theme.text), UIK_VCENTER);
		if (!bmd.modelOnly)
		{
			UIK_Text(r.x + r.w - 4.0f, r.y + r.h * 0.5f, va("%d", m->numSkins), UIK_TEXT_SMALL,
			         uik_theme.textDim, UIK_ALIGN_RIGHT | UIK_VCENTER);
		}
	}
	UIK_PopId();
	UIK_EndPanel(&bmd.listPanel);
}

/* returns qtrue when a double click applied the skin and closed the screen */
static qboolean BMD_DrawSkins(void)
{
	const bmdModel_t* m;
	uikRect_t row;
	uikRect_t tile;
	uikId_t   id;
	int       cols;
	int       i;

	UIK_RoundRect(UIK_RR_PANEL, BMD_SKINS_X - 4.0f, BMD_TOP - 4.0f, BMD_SKINS_W + 8.0f, BMD_HEIGHT + 8.0f, uik_theme.panelBg, NULL);
	if (bmd.model < 0 || bmd.model >= bmd.numModels)
	{
		return qfalse;
	}
	m = &bmd.models[bmd.model];

	if (bmd.modelOnly)
	{
		UIK_Text(BMD_SKINS_X + 6.0f, BMD_TOP + 10.0f, m->name, UIK_TEXT_LARGE, uik_theme.title, UIK_VCENTER);
		UIK_Text(BMD_SKINS_X + 6.0f, BMD_TOP + 28.0f, "Sounds of this model are used.", UIK_TEXT_SMALL,
		         uik_theme.textDim, UIK_VCENTER);
		return qfalse;
	}

	cols = (int)((BMD_SKINS_W - 8.0f) / BMD_TILE_W);
	if (cols < 1)
	{
		cols = 1;
	}

	UIK_BeginPanel(&bmd.skinPanel, "skins", BMD_SKINS_X, BMD_TOP, BMD_SKINS_W, BMD_HEIGHT);
	UIK_PushId(m->name);
	row.x = row.y = row.w = row.h = 0.0f;
	for (i = 0; i < m->numSkins; i++)
	{
		qboolean sel = (i == bmd.skin) ? qtrue : qfalse;
		qboolean hot;

		if (i % cols == 0)
		{
			row = UIK_PanelRow(&bmd.skinPanel, BMD_TILE_H);
		}
		tile.x = row.x + (i % cols) * BMD_TILE_W;
		tile.y = row.y;
		tile.w = BMD_TILE_W - 2.0f;
		tile.h = BMD_TILE_H - 2.0f;
		if (!UIK_PanelRowVisible(&bmd.skinPanel, &tile))
		{
			continue;
		}

		id = UIK_Id(m->skins[i]);
		if (UIK_ClickNav(id, &tile))
		{
			/* Enter on a focused skin applies it, as a double click */
			qboolean dbl = UIK_LastClickDouble() || (UIK_NavFocused(id) && !UIK_IsActive(id));

			bmd.skin = i;
			sel = qtrue;
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
			if (dbl)
			{
				UIK_PopId();
				UIK_EndPanel(&bmd.skinPanel);
				BMD_Apply();
				return qtrue;
			}
		}
		else if (UIK_NavFocused(id) && !sel)
		{
			/* the tile the keyboard moves to is selected */
			bmd.skin = i;
			sel = qtrue;
		}
		if (sel)
		{
			UIK_NavSelected(id);
		}
		hot = UIK_IsHotNav(id);

		UIK_RoundRect(UIK_RR_LIST, tile.x, tile.y, tile.w, tile.h, UIK_FADE(hot, uik_theme.fieldBg, uik_theme.rowHover), NULL);
		if (sel || hot)
		{
			UIK_RoundRect(UIK_RR_LIST, tile.x, tile.y, tile.w, tile.h, NULL, uik_theme.highlight);
		}
		if (UIK_NavFocused(id))
		{
			/* keyboard focus: a second frame inside */
			UIK_RoundRect(UIK_RR_LIST, tile.x + 2.0f, tile.y + 2.0f, tile.w - 4.0f, tile.h - 4.0f, NULL, uik_theme.highlight);
		}
		UIK_Image(BMD_Icon(bmd.model, i), tile.x + (tile.w - 44.0f) * 0.5f, tile.y + 3.0f, 44.0f, 44.0f, NULL);
		UIK_PushClip(tile.x + 1.0f, tile.y, tile.w - 2.0f, tile.h);
		UIK_Text(tile.x + tile.w * 0.5f, tile.y + tile.h - 7.0f, m->skins[i], UIK_TEXT_SMALL,
		         UIK_HOT(sel || hot, uik_theme.text), UIK_ALIGN_CENTER | UIK_VCENTER);
		UIK_PopClip();
	}
	UIK_PopId();
	UIK_EndPanel(&bmd.skinPanel);
	return qfalse;
}

static char bmd_outlineColor[64];
static char bmd_outlineSize[64];
static int  bmd_outlineBit;

static void BMD_Draw(void)
{
	beuiPreviewSpec_t spec;
	uikRect_t         r;
	char              model[MAX_QPATH];

	UIK_Text(BMD_LIST_X, 18.0f, bmd.modelOnly ? "SOUND MODEL" : "MODEL", UIK_TEXT_TITLE, uik_theme.title, UIK_SHADOW | UIK_VCENTER);
	UIK_Text(BMD_LIST_X + 4.0f, 40.0f, bmd.title, UIK_TEXT_SMALL, uik_theme.textDim, UIK_VCENTER);

	if (!bmd.numModels)
	{
		UIK_Text(320.0f, 240.0f, "No player models found", UIK_TEXT_LARGE, uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
	}
	else
	{
		BMD_DrawModels();
		if (BMD_DrawSkins())
		{
			return;
		}

		/* preview beside the lists */
		memset(&spec, 0, sizeof(spec));
		Com_sprintf(model, sizeof(model), "%s/%s", bmd.models[bmd.model].name,
		            bmd.models[bmd.model].skins[bmd.modelOnly ? bmd.models[bmd.model].defaultSkin : bmd.skin]);
		spec.modelName = model;
		spec.colorsCvar = bmd.colorsCvar[0] ? bmd.colorsCvar : NULL;
		spec.platform = qtrue;
		if (bmd_outlineBit && bmd_outlineColor[0] &&
		        ((int)trap_Cvar_VariableValue("cg_drawOutline") & bmd_outlineBit))
		{
			spec.outlineColorCvar = bmd_outlineColor;
			spec.outlineSize = (int)trap_Cvar_VariableValue(bmd_outlineSize);
		}
		BEUI_PreviewDraw(&bmd.preview, &spec, BEUI_ModelX(), BMD_MODEL_Y, BEUI_ModelW(), BMD_MODEL_H);
		UIK_Text(BEUI_ModelX() + BEUI_ModelW() * 0.5f, BMD_MODEL_Y + 12.0f, bmd.modelOnly ? bmd.models[bmd.model].name : model,
		         UIK_TEXT_NORMAL, colorWhite, UIK_ALIGN_CENTER | UIK_VCENTER);

		/* apply under the preview, with the other buttons at the bottom */
		r.x = BEUI_ModelX();
		r.y = BMD_BUTTONS_Y;
		r.w = BEUI_ModelW();
		r.h = 20.0f;
		if (UIK_Button("APPLY", &r, UIK_TEXT_NORMAL))
		{
			BMD_Apply();
			return;
		}
		if (!UIK_ConfirmActive() && (UIK_KeyPressed(K_ENTER) || UIK_KeyPressed(K_KP_ENTER)))
		{
			BMD_Apply();
			return;
		}
	}

	r.x = BMD_LIST_X - 4.0f;
	r.y = 448.0f;
	r.w = 80.0f;
	r.h = 20.0f;
	if (UIK_Button("BACK", &r, UIK_TEXT_LARGE))
	{
		BMD_Leave();
		return;
	}

	/*
	RELOAD: new model folders are seen at once, a new pk3 only after the file
	system is restarted (fs_restart); that is done only while not connected,
	in a game the server's pak list must stay as it is.
	*/
	r.x += r.w + 6.0f;
	r.w = 110.0f;
	if (UIK_Button("RELOAD MODELS", &r, UIK_TEXT_NORMAL))
	{
		uiClientState_t cs;

		trap_GetClientState(&cs);
		if (cs.connState < CA_CONNECTING)
		{
			trap_Cmd_ExecuteText(EXEC_APPEND, "fs_restart\n");
		}
		bmd_reloadAt = uis.realtime + 100;
	}
	UIK_TooltipArea(&r, "Read the player models again (after adding a model folder or a pk3).");

	if (bmd_reloadAt && uis.realtime >= bmd_reloadAt)
	{
		bmd_reloadAt = 0;
		BEUI_PreviewReset(&bmd.preview);
		BMD_BuildList();
		BMD_SelectCurrent();
	}
}

static void BMD_Init(void)
{
	BEUI_PreviewReset(&bmd.preview);
	memset(&bmd.listPanel, 0, sizeof(bmd.listPanel));
	memset(&bmd.skinPanel, 0, sizeof(bmd.skinPanel));
	BMD_BuildList();
	BMD_SelectCurrent();
	/* show the selected model in the list */
	bmd.listPanel.target = bmd.listPanel.scroll = (bmd.model - 6) * BMD_ROW_H > 0 ? (bmd.model - 6) * BMD_ROW_H : 0.0f;
}

static const uikScreen_t beui_modelsScreen =
{
	"models",
	BMD_Init,
	BMD_Draw,
	NULL,
	BMD_Key,
	UIK_SCR_FULLSCREEN
};



void BEUI_ModelPickerOutline(const char* colorCvar, const char* sizeCvar, int modeBit)
{
	Q_strncpyz(bmd_outlineColor, colorCvar ? colorCvar : "", sizeof(bmd_outlineColor));
	Q_strncpyz(bmd_outlineSize, sizeCvar ? sizeCvar : "", sizeof(bmd_outlineSize));
	bmd_outlineBit = modeBit;
}

void BEUI_OpenModelPicker(const char* title, const char* modelCvar, const char* headCvar,
                          const char* colorsCvar, qboolean modelOnly)
{
	BEUI_ModelPickerOutline(NULL, NULL, 0);
	Q_strncpyz(bmd.title, title ? title : "", sizeof(bmd.title));
	Q_strncpyz(bmd.modelCvar, modelCvar ? modelCvar : "model", sizeof(bmd.modelCvar));
	Q_strncpyz(bmd.headCvar, headCvar ? headCvar : "", sizeof(bmd.headCvar));
	Q_strncpyz(bmd.colorsCvar, colorsCvar ? colorsCvar : "", sizeof(bmd.colorsCvar));
	bmd.modelOnly = modelOnly;
	UIK_PushScreen(&beui_modelsScreen, qfalse);
}
