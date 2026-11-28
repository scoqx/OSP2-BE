/*
===========================================================================
beui_ttwheel.c - team task wheel editor (Settings > Team tasks > Wheel items, SET)

A window over the settings (UIK_ModalOpen), the settings stay visible behind it.
The wheel is drawn as the game draws it.

  click a slot      - the list of tasks (icon and name) opens next to it;
                      a task from another slot swaps with this one, or moves
                      here when this slot is empty
  square in corner  - empties the slot (shown over the slot under the mouse)
  Slots             - 4 to 10 slots; new slots are empty
  CLEAR             - all slots empty

SAVE writes cg_teamTaskWheelSet, "-" is an empty slot ("smart - attack ...").
BACK / Escape drop the changes, DEFAULT loads the default set. With bit 2 of
cg_teamTaskWheel the first slot is the center of the wheel, as in the game.
===========================================================================
*/

#include "../beui_local.h"

#define BTW_MAX         10      /* MAX_SELWHEEL_ELEMENTS in cgame */
#define BTW_MIN         4
#define BTW_EMPTY       (-1)
#define BTW_DEFAULT     "defence here medic smart yes no warn pickup thanks"

#define BTW_W           340.0f
#define BTW_H           340.0f
#define BTW_X           (320.0f - BTW_W * 0.5f)
#define BTW_Y           (240.0f - BTW_H * 0.5f)
#define BTW_PAD         14.0f
#define BTW_HEAD_H      26.0f

#define BTW_WHEEL_CX    320.0f
#define BTW_WHEEL_CY    (BTW_Y + 168.0f)
#define BTW_WHEEL_R     94.0f
#define BTW_SLOT        38.0f
#define BTW_CLEAR_S     10.0f   /* the square that empties a slot */

#define BTW_ROW_H       18.0f   /* rows of the lists */
#define BTW_LIST_W      118.0f
#define BTW_COUNT_W     44.0f

#define BTW_START_ANGLE (M_PI * 1.5f)   /* as SELWHEEL_START_ANGLE in cgame */

typedef struct
{
	const char* name;       /* token in cg_teamTaskWheelSet */
	const char* label;
	const char* shader;
	float       tint[3];
} btwTask_t;

static const btwTask_t btw_tasks[] =
{
	{ "smart",    "Smart",    "teamTasks_smart",         { 1.0f, 1.0f, 1.0f } },
	{ "attack",   "Attack",   "teamTasks_attack",        { 1.0f, 1.0f, 1.0f } },
	{ "defence",  "Defence",  "teamTasks_defence",       { 1.0f, 1.0f, 1.0f } },
	{ "watch",    "Watch",    "teamTasks_watch",         { 1.0f, 1.0f, 1.0f } },
	{ "location", "Location", "teamTasks_location",      { 1.0f, 1.0f, 1.0f } },
	{ "here",     "Here",     "teamTasks_location",      { 1.0f, 1.0f, 1.0f } },
	{ "warn",     "Caution",  "teamTasks_warning",       { 1.0f, 1.0f, 1.0f } },
	{ "medic",    "Medic",    "teamTasks_medic",         { 1.0f, 1.0f, 1.0f } },
	{ "yes",      "Yes",      "teamTasks_yes",           { 0.7f, 1.0f, 0.7f } },
	{ "no",       "No",       "teamTasks_no",            { 1.0f, 0.7f, 0.7f } },
	{ "thanks",   "Thanks!",  "teamTasks_thanks",        { 1.0f, 1.0f, 1.0f } },
	{ "pickup",   "Pickup",   "teamTasks_pickupEmpty",   { 1.0f, 1.0f, 1.0f } }
};

#define BTW_NUM_TASKS ((int)ARRAY_LEN(btw_tasks))

typedef enum
{
	BTW_LIST_NONE,
	BTW_LIST_TASKS,     /* tasks for btw.listSlot */
	BTW_LIST_COUNT      /* number of slots */
} btwList_t;

typedef struct
{
	int       slots[BTW_MAX];   /* index in btw_tasks or BTW_EMPTY */
	int       count;
	btwList_t list;             /* open list */
	int       listSlot;
	uikRect_t listAnchor;       /* what opened it */
	int       listTime;
	qhandle_t shaders[ARRAY_LEN(btw_tasks)];
	qhandle_t circle;
	qboolean  loaded;
} beuiTTWheel_t;

static beuiTTWheel_t btw;

/* --------------------------------------------------------------------- */

static void BTW_Register(void)
{
	int i;

	if (btw.loaded)
	{
		return;
	}
	for (i = 0; i < BTW_NUM_TASKS; i++)
	{
		btw.shaders[i] = trap_R_RegisterShaderNoMip(btw_tasks[i].shader);
	}
	btw.circle = trap_R_RegisterShaderNoMip("teamTasks_circle");
	btw.loaded = qtrue;
}

/* "attack", "tAttack", "position": index in btw_tasks, -1 unknown */
static int BTW_FindTask(const char* token)
{
	int i;

	if (!Q_stricmp(token, "position") || !Q_stricmp(token, "tPosition"))
	{
		token = "location";
	}
	for (i = 0; i < BTW_NUM_TASKS; i++)
	{
		if (!Q_stricmp(token, btw_tasks[i].name) ||
		        ((token[0] == 't' || token[0] == 'T') && !Q_stricmp(token + 1, btw_tasks[i].name)))
		{
			return i;
		}
	}
	return -1;
}

/* slot that holds the task, -1 none */
static int BTW_SlotOf(const int* slots, int count, int task)
{
	int i;

	for (i = 0; i < count; i++)
	{
		if (slots[i] == task)
		{
			return i;
		}
	}
	return -1;
}

/* tokens -> slots ("-" empty); unknown names and repeats are dropped; returns the count */
static int BTW_Parse(const char* str, int* slots)
{
	char  buf[MAX_CVAR_VALUE_STRING];
	char* p;
	char* token;
	int   count = 0;
	int   task;

	Q_strncpyz(buf, str, sizeof(buf));
	p = buf;
	while (*p && count < BTW_MAX)
	{
		while (*p == ' ' || *p == '\t')
		{
			p++;
		}
		if (!*p)
		{
			break;
		}
		token = p;
		while (*p && *p != ' ' && *p != '\t')
		{
			p++;
		}
		if (*p)
		{
			*p++ = 0;
		}
		if (!strcmp(token, "-"))
		{
			slots[count++] = BTW_EMPTY;
			continue;
		}
		task = BTW_FindTask(token);
		if (task >= 0 && BTW_SlotOf(slots, count, task) < 0)
		{
			slots[count++] = task;
		}
	}
	return count;
}

/* slots of the cvar; an empty cvar is the default set (the game does the same) */
static int BTW_ParseCvar(int* slots)
{
	char value[MAX_CVAR_VALUE_STRING];

	trap_Cvar_VariableStringBuffer("cg_teamTaskWheelSet", value, sizeof(value));
	return BTW_Parse(value[0] ? value : BTW_DEFAULT, slots);
}

/* new slots are empty */
static void BTW_SetCount(int count)
{
	if (count < BTW_MIN)
	{
		count = BTW_MIN;
	}
	if (count > BTW_MAX)
	{
		count = BTW_MAX;
	}
	while (btw.count < count)
	{
		btw.slots[btw.count++] = BTW_EMPTY;
	}
	btw.count = count;
}

static void BTW_Load(const char* str)
{
	btw.count = str ? BTW_Parse(str, btw.slots) : BTW_ParseCvar(btw.slots);
	BTW_SetCount(btw.count);
	btw.list = BTW_LIST_NONE;
}

static void BTW_Clear(void)
{
	int i;

	for (i = 0; i < btw.count; i++)
	{
		btw.slots[i] = BTW_EMPTY;
	}
}

static void BTW_Save(void)
{
	char buf[MAX_CVAR_VALUE_STRING];
	int  i;

	buf[0] = 0;
	for (i = 0; i < btw.count; i++)
	{
		if (i)
		{
			Q_strcat(buf, sizeof(buf), " ");
		}
		Q_strcat(buf, sizeof(buf), btw.slots[i] == BTW_EMPTY ? "-" : btw_tasks[btw.slots[i]].name);
	}
	UIK_CvarSet("cg_teamTaskWheelSet", buf);
}

/* the task into slot: from another slot it swaps, or moves when this slot is empty */
static void BTW_Assign(int slot, int task)
{
	int from = BTW_SlotOf(btw.slots, btw.count, task);

	if (from == slot)
	{
		return;
	}
	if (from >= 0)
	{
		btw.slots[from] = btw.slots[slot];   /* BTW_EMPTY when this slot is empty */
	}
	btw.slots[slot] = task;
}

static qboolean BTW_HasCenter(void)
{
	return ((int)trap_Cvar_VariableValue("cg_teamTaskWheel") & 2) ? qtrue : qfalse;
}

/* slot position, the same order as CG_GetSelwheelIconAngle */
static void BTW_SlotPos(int index, int count, qboolean center, float* x, float* y)
{
	float step;
	float angle;

	if (center && index == 0)
	{
		*x = BTW_WHEEL_CX;
		*y = BTW_WHEEL_CY;
		return;
	}
	if (center && count > 1)
	{
		step = 2.0f * M_PI / (float)(count - 1);
		angle = BTW_START_ANGLE + step * (float)(index - 1);
	}
	else
	{
		step = 2.0f * M_PI / (float)count;
		angle = BTW_START_ANGLE + step * (float)index;
	}
	*x = BTW_WHEEL_CX + cos(angle) * BTW_WHEEL_R;
	*y = BTW_WHEEL_CY - sin(angle) * BTW_WHEEL_R;
}

static const char* BTW_SlotName(int slot, qboolean center)
{
	if (center)
	{
		return slot == 0 ? "C" : va("%d", slot);
	}
	return va("%d", slot + 1);
}

static void BTW_TaskColor(int task, float alpha, vec4_t out)
{
	Vector4Set(out, btw_tasks[task].tint[0], btw_tasks[task].tint[1], btw_tasks[task].tint[2], alpha);
}

/* the icon of a task; smart is the icon of cg_teamTaskSmartDefault with the smart
   mark in the right top corner, as the game draws it in the wheel */
static void BTW_DrawTask(int task, float x, float y, float s, float alpha)
{
	vec4_t c;
	int    shown = task;

	if (!strcmp(btw_tasks[task].name, "smart"))
	{
		char def[64];

		trap_Cvar_VariableStringBuffer("cg_teamTaskSmartDefault", def, sizeof(def));
		shown = BTW_FindTask(def);
		if (shown < 0 || !strcmp(btw_tasks[shown].name, "smart"))
		{
			shown = BTW_FindTask("location");
		}
	}
	BTW_TaskColor(shown, alpha, c);
	UIK_Image(btw.shaders[shown], x, y, s, s, c);
	if (shown != task)
	{
		float m = s * 0.4f;

		Vector4Set(c, 1.0f, 1.0f, 1.0f, alpha);
		UIK_Image(btw.shaders[task], x + s - m, y, m, m, c);
	}
}

static qboolean BTW_PointIn(const uikRect_t* r, float x, float y)
{
	return (x >= r->x && x <= r->x + r->w && y >= r->y && y <= r->y + r->h) ? qtrue : qfalse;
}

static void BTW_OpenList(btwList_t list, int slot, const uikRect_t* anchor)
{
	btw.list = list;
	btw.listSlot = slot;
	btw.listAnchor = *anchor;
	btw.listTime = uis.realtime;
	trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
}

/* --------------------------------------------------------------------- */
/* lists                                                                 */
/* --------------------------------------------------------------------- */

/* rect of the open list: beside the anchor, inside the screen */
static void BTW_ListRect(int rows, float w, qboolean below, uikRect_t* out)
{
	const uikRect_t* a = &btw.listAnchor;

	out->w = w;
	out->h = (float)rows * BTW_ROW_H + 6.0f;
	if (below)
	{
		out->x = a->x + a->w - w;
		out->y = a->y + a->h + 2.0f;
	}
	else
	{
		/* right of the slot, or left of it near the right edge */
		out->x = a->x + a->w + 4.0f;
		if (out->x + w > uis.screenXmax - 4.0f)
		{
			out->x = a->x - w - 4.0f;
		}
		out->y = a->y + a->h * 0.5f - out->h * 0.5f;
	}
	if (out->y + out->h > 476.0f)
	{
		out->y = 476.0f - out->h;
	}
	if (out->y < 4.0f)
	{
		out->y = 4.0f;
	}
}

/* one row of a list; qtrue on click */
static qboolean BTW_ListRow(int n, const uikRect_t* list, qboolean current, uikRect_t* row)
{
	uikId_t  id;
	qboolean clicked;
	qboolean hot;

	row->x = list->x + 3.0f;
	row->y = list->y + 3.0f + (float)n * BTW_ROW_H;
	row->w = list->w - 6.0f;
	row->h = BTW_ROW_H;

	UIK_PushIdInt(n);
	id = UIK_Id("row");
	UIK_PopId();
	clicked = UIK_Click(id, row);
	hot = UIK_IsHot(id);
	if (current || hot)
	{
		UIK_RoundRect(UIK_RR_DDROW, row->x, row->y, row->w, row->h,
		              current ? uik_theme.accentBg : uik_theme.rowHover, NULL);
	}
	return clicked;
}

static void BTW_DrawTaskList(qboolean center)
{
	uikRect_t list;
	uikRect_t row;
	int       cur = btw.slots[btw.listSlot];
	int       i;

	BTW_ListRect(BTW_NUM_TASKS, BTW_LIST_W, qfalse, &list);
	UIK_RoundRect(UIK_RR_LIST, list.x, list.y, list.w, list.h, uik_theme.panelBg, uik_theme.panelBorder);

	UIK_PushId("tasks");
	for (i = 0; i < BTW_NUM_TASKS; i++)
	{
		int  from = BTW_SlotOf(btw.slots, btw.count, i);
		const float* text = (i == cur) ? uik_theme.highlight : uik_theme.text;

		if (BTW_ListRow(i, &list, i == cur, &row))
		{
			BTW_Assign(btw.listSlot, i);
			btw.list = BTW_LIST_NONE;
			trap_S_StartLocalSound(menu_in_sound, CHAN_LOCAL_SOUND);
		}
		BTW_DrawTask(i, row.x + 3.0f, row.y + 2.0f, 14.0f, 1.0f);
		UIK_Text(row.x + 22.0f, row.y + row.h * 0.5f, btw_tasks[i].label, UIK_TEXT_NORMAL, text, UIK_VCENTER);
		/* in another slot: its number, picking swaps / moves it */
		if (from >= 0 && i != cur)
		{
			UIK_Text(row.x + row.w - 4.0f, row.y + row.h * 0.5f, BTW_SlotName(from, center), UIK_TEXT_SMALL,
			         uik_theme.textDim, UIK_ALIGN_RIGHT | UIK_VCENTER);
		}
	}
	UIK_PopId();

	if (UIK_MousePressed(0) && uis.realtime - btw.listTime > 100 && !BTW_PointIn(&list, UIK_MouseX(), UIK_MouseY()))
	{
		btw.list = BTW_LIST_NONE;
	}
}

static void BTW_DrawCountList(void)
{
	uikRect_t list;
	uikRect_t row;
	int       rows = BTW_MAX - BTW_MIN + 1;
	int       i;

	BTW_ListRect(rows, BTW_COUNT_W, qtrue, &list);
	UIK_RoundRect(UIK_RR_LIST, list.x, list.y, list.w, list.h, uik_theme.panelBg, uik_theme.panelBorder);

	UIK_PushId("counts");
	for (i = 0; i < rows; i++)
	{
		int n = BTW_MIN + i;

		if (BTW_ListRow(i, &list, n == btw.count, &row))
		{
			BTW_SetCount(n);
			btw.list = BTW_LIST_NONE;
			trap_S_StartLocalSound(menu_in_sound, CHAN_LOCAL_SOUND);
		}
		UIK_Text(row.x + row.w * 0.5f, row.y + row.h * 0.5f, va("%d", n), UIK_TEXT_NORMAL,
		         n == btw.count ? uik_theme.highlight : uik_theme.text, UIK_ALIGN_CENTER | UIK_VCENTER);
	}
	UIK_PopId();

	if (UIK_MousePressed(0) && uis.realtime - btw.listTime > 100 && !BTW_PointIn(&list, UIK_MouseX(), UIK_MouseY()))
	{
		btw.list = BTW_LIST_NONE;
	}
}

/* --------------------------------------------------------------------- */
/* window                                                                */
/* --------------------------------------------------------------------- */

static void BTW_DrawWheel(qboolean center)
{
	static const vec4_t ring = { 1.0f, 1.0f, 1.0f, 0.07f };
	int i;

	/* the ring the icons sit on */
	UIK_Image(btw.circle, BTW_WHEEL_CX - BTW_WHEEL_R, BTW_WHEEL_CY - BTW_WHEEL_R,
	          BTW_WHEEL_R * 2.0f, BTW_WHEEL_R * 2.0f, ring);

	for (i = 0; i < btw.count; i++)
	{
		uikRect_t r;
		uikRect_t x;
		uikId_t   id;
		uikId_t   xid;
		qboolean  open = (btw.list == BTW_LIST_TASKS && btw.listSlot == i) ? qtrue : qfalse;
		qboolean  empty = (btw.slots[i] == BTW_EMPTY) ? qtrue : qfalse;
		qboolean  hot;
		float     cx;
		float     cy;
		float     s;

		BTW_SlotPos(i, btw.count, center, &cx, &cy);
		r.x = cx - BTW_SLOT * 0.5f;
		r.y = cy - BTW_SLOT * 0.5f;
		r.w = BTW_SLOT;
		r.h = BTW_SLOT;
		x.x = r.x + r.w - BTW_CLEAR_S - 2.0f;
		x.y = r.y + 2.0f;
		x.w = BTW_CLEAR_S;
		x.h = BTW_CLEAR_S;

		UIK_PushIdInt(i);
		id = UIK_Id("slot");
		xid = UIK_Id("clear");
		UIK_PopId();

		/* the corner square first: it sits on the slot */
		if (!empty && UIK_Click(xid, &x))
		{
			btw.slots[i] = BTW_EMPTY;
			empty = qtrue;
			trap_S_StartLocalSound(menu_out_sound, CHAN_LOCAL_SOUND);
		}
		else if (UIK_Click(id, &r))
		{
			BTW_OpenList(BTW_LIST_TASKS, i, &r);
			open = qtrue;
		}
		hot = (UIK_IsHot(id) || UIK_IsHot(xid)) ? qtrue : qfalse;

		UIK_RoundRect(UIK_RR_BUTTON, r.x, r.y, r.w, r.h,
		              open ? uik_theme.accentBg : (hot ? uik_theme.buttonHotBg : uik_theme.fieldBg),
		              open ? uik_theme.highlight : UIK_EDGE(hot));

		if (empty)
		{
			UIK_Text(cx, cy, "+", UIK_TEXT_LARGE, hot ? uik_theme.highlight : uik_theme.textDim,
			         UIK_ALIGN_CENTER | UIK_VCENTER);
		}
		else
		{
			s = BTW_SLOT - 10.0f;
			BTW_DrawTask(btw.slots[i], cx - s * 0.5f, cy - s * 0.5f, s, (open || hot) ? 1.0f : 0.85f);
		}

		/* the square that empties the slot: over the slot under the mouse */
		if (!empty && hot)
		{
			UIK_RoundRect(UIK_RR_BOX, x.x, x.y, x.w, x.h,
			              UIK_IsHot(xid) ? uik_theme.buttonHotBg : uik_theme.fieldBg, UIK_EDGE(UIK_IsHot(xid)));
			UIK_Text(x.x + x.w * 0.5f, x.y + x.h * 0.5f, "x", UIK_TEXT_SMALL,
			         UIK_IsHot(xid) ? uik_theme.highlight : uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
			UIK_TooltipArea(&x, "Empty the slot.");
		}

		/* number of the slot, in the corner */
		UIK_Text(r.x + 3.0f, r.y + 7.0f, BTW_SlotName(i, center), UIK_TEXT_SMALL,
		         open ? uik_theme.highlight : uik_theme.textDim, UIK_VCENTER);
	}
}

static void BTW_DrawHead(void)
{
	uikRect_t r;
	uikId_t   id;
	qboolean  open = (btw.list == BTW_LIST_COUNT) ? qtrue : qfalse;
	qboolean  hot;
	vec4_t    head;
	float     cy = BTW_Y + 3.0f + BTW_HEAD_H * 0.5f;

	Vector4Set(head, uik_theme.accent[0], uik_theme.accent[1], uik_theme.accent[2], 0.15f);
	UIK_RoundRect(UIK_RR_LIST, BTW_X + 3.0f, BTW_Y + 3.0f, BTW_W - 6.0f, BTW_HEAD_H, head, NULL);
	UIK_Text(BTW_X + BTW_PAD, cy, "TASK WHEEL", UIK_TEXT_LARGE, uik_theme.title, UIK_VCENTER | UIK_SHADOW);

	/* number of slots: a dropdown */
	r.w = BTW_COUNT_W;
	r.h = 16.0f;
	r.x = BTW_X + BTW_W - BTW_PAD - r.w;
	r.y = cy - r.h * 0.5f;
	id = UIK_Id("count");
	if (UIK_Click(id, &r))
	{
		if (open)
		{
			btw.list = BTW_LIST_NONE;
		}
		else
		{
			BTW_OpenList(BTW_LIST_COUNT, 0, &r);
		}
	}
	hot = UIK_IsHot(id);
	UIK_RoundRect(UIK_RR_FIELD, r.x, r.y, r.w, r.h, uik_theme.fieldBg, (open || hot) ? uik_theme.highlight : NULL);
	UIK_Text(r.x + 8.0f, r.y + r.h * 0.5f, va("%d", btw.count), UIK_TEXT_NORMAL, uik_theme.value, UIK_VCENTER);
	UIK_Icon(open ? UIK_ICON_CHEVRON_UP : UIK_ICON_CHEVRON_DOWN, r.x + r.w - 13.0f, r.y + 4.0f, 8.0f, 8.0f,
	         hot ? uik_theme.highlight : uik_theme.textDim);
	UIK_Text(r.x - 6.0f, cy, "Slots", UIK_TEXT_NORMAL, uik_theme.text, UIK_ALIGN_RIGHT | UIK_VCENTER);
}

static qboolean BTW_Footer(void)
{
	uikRect_t r;
	float     gap = 8.0f;

	r.w = (BTW_W - 2.0f * BTW_PAD - 3.0f * gap) * 0.25f;
	r.h = 20.0f;
	r.x = BTW_X + BTW_PAD;
	r.y = BTW_Y + BTW_H - 32.0f;
	if (UIK_Button("BACK", &r, UIK_TEXT_LARGE))
	{
		UIK_ModalClose();
		return qtrue;
	}
	r.x += r.w + gap;
	if (UIK_Button("CLEAR", &r, UIK_TEXT_LARGE))
	{
		BTW_Clear();
	}
	UIK_TooltipArea(&r, "Empties all slots.");
	r.x += r.w + gap;
	if (UIK_Button("DEFAULT", &r, UIK_TEXT_LARGE))
	{
		BTW_Load(BTW_DEFAULT);
	}
	UIK_TooltipArea(&r, "Loads the default set. SAVE writes it.");
	r.x += r.w + gap;
	if (UIK_Button("SAVE", &r, UIK_TEXT_LARGE))
	{
		BTW_Save();
		UIK_ModalClose();
		return qtrue;
	}
	return qfalse;
}

static void BTW_Draw(void)
{
	static const vec4_t shade = { 0.0f, 0.0f, 0.0f, 0.45f };
	static const vec4_t bg = { 0.02f, 0.02f, 0.03f, 0.88f };
	qboolean center = BTW_HasCenter();

	UIK_NavModalBegin();
	UIK_PushId("ttwheel");

	/* the settings stay visible, shaded; the window is darker than the menu panels */
	UIK_FillRect(uis.screenXmin, 0.0f, uis.screenXmax - uis.screenXmin, 480.0f, shade);
	if (UI_BlurAvailable())
	{
		UIK_RoundBlur(UIK_RR_PANEL, BTW_X, BTW_Y, BTW_W, BTW_H, ui_menuBlur.value * 2.0f, 1.0f);
	}
	UIK_RoundRect(UIK_RR_PANEL, BTW_X, BTW_Y, BTW_W, BTW_H, bg, uik_theme.panelBorder);

	/* an open list takes the mouse: nothing under it reacts */
	UIK_SetInputBlocked(btw.list != BTW_LIST_NONE ? qtrue : qfalse);
	BTW_DrawHead();
	BTW_DrawWheel(center);
	UIK_Text(BTW_WHEEL_CX, BTW_WHEEL_CY + BTW_WHEEL_R + 32.0f,
	         center ? "First slot is the center (bit 2 of Task wheel)" : "Click a slot to choose its task",
	         UIK_TEXT_SMALL, uik_theme.textDim, UIK_ALIGN_CENTER | UIK_VCENTER);
	if (BTW_Footer())
	{
		UIK_PopId();
		return;
	}

	UIK_SetInputBlocked(qfalse);
	if (btw.list == BTW_LIST_TASKS)
	{
		BTW_DrawTaskList(center);
	}
	else if (btw.list == BTW_LIST_COUNT)
	{
		BTW_DrawCountList();
	}
	UIK_PopId();
}

static qboolean BTW_Key(int key, qboolean down)
{
	if (down && key == K_ESCAPE)
	{
		if (btw.list != BTW_LIST_NONE)
		{
			btw.list = BTW_LIST_NONE;
		}
		else
		{
			UIK_ModalClose();
			trap_S_StartLocalSound(menu_out_sound, CHAN_LOCAL_SOUND);
		}
	}
	return qtrue;
}

void BEUI_OpenTeamTaskWheel(void)
{
	BTW_Register();
	BTW_Load(NULL);
	UIK_ModalOpen(BTW_Draw, BTW_Key);
	trap_S_StartLocalSound(menu_in_sound, CHAN_LOCAL_SOUND);
}

/* settings row: the icons of the set right before the SET button */
void BEUI_DrawTeamTaskWheelIcons(const uikRect_t* r)
{
	static const vec4_t dim = { 1.0f, 1.0f, 1.0f, 0.25f };
	int    slots[BTW_MAX];
	int    count;
	int    i;
	float  s = 12.0f;
	float  x;

	BTW_Register();
	count = BTW_ParseCvar(slots);
	x = r->x + r->w - 4.0f - 50.0f - 8.0f - (float)count * (s + 2.0f);
	for (i = 0; i < count; i++)
	{
		if (slots[i] == BTW_EMPTY)
		{
			UIK_FillRect(x + s * 0.5f - 1.5f, r->y + r->h * 0.5f - 1.5f, 3.0f, 3.0f, dim);
		}
		else
		{
			BTW_DrawTask(slots[i], x, r->y + (r->h - s) * 0.5f, s, 1.0f);
		}
		x += s + 2.0f;
	}
}
