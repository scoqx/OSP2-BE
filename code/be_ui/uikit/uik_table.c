/*
===========================================================================
uik_table.c - table with sortable header and virtual rows

Only visible rows are drawn (cells through a callback), so thousands of
rows cost the same as a screenful. Selection by click and keys
(arrows, PgUp/PgDn, Home/End); double click or Enter "activates".
Scrolling: wheel (smooth), modern scrollbar (UIK_Scrollbar).
===========================================================================
*/

#include "uik_private.h"

#define UTB_HEADER_H     UIK_TABLE_HEADER_H
#define UTB_DBLCLICK_MS  400
#define UTB_WHEEL_ROWS   3
#define UTB_SCROLL_MS    80.0f

static float utb_Clamp(float v, float lo, float hi)
{
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

/* resolves column widths: fixed (>0) first, the rest is shared by flexible ones */
static void utb_Widths(const uikColumn_t* cols, int numCols, float total, float* out)
{
	float fixed = 0.0f;
	float weights = 0.0f;
	int   i;

	for (i = 0; i < numCols; i++)
	{
		if (cols[i].width > 0.0f)
		{
			fixed += cols[i].width;
		}
		else
		{
			weights += (cols[i].width < 0.0f) ? -cols[i].width : 1.0f;
		}
	}

	for (i = 0; i < numCols; i++)
	{
		if (cols[i].width > 0.0f)
		{
			out[i] = cols[i].width;
		}
		else
		{
			float wgt = (cols[i].width < 0.0f) ? -cols[i].width : 1.0f;
			out[i] = (weights > 0.0f && total > fixed) ? (total - fixed) * wgt / weights : 0.0f;
		}
	}
}

static void utb_SortArrow(float x, float cy, qboolean desc, const vec4_t color)
{
	int k;

	for (k = 0; k < 3; k++)
	{
		if (desc)
		{
			UIK_FillRect(x - k, cy - 1.0f + k, 1.0f + 2.0f * k, 1.0f, color);
		}
		else
		{
			UIK_FillRect(x - k, cy + 1.0f - k, 1.0f + 2.0f * k, 1.0f, color);
		}
	}
}

static void utb_EnsureVisible(uikTableState_t* st, const uikRect_t* body, float rowH)
{
	float top = st->selected * rowH;

	if (st->selected < 0)
	{
		return;
	}
	if (top < st->target)
	{
		st->target = top;
	}
	else if (top + rowH > st->target + body->h)
	{
		st->target = top + rowH - body->h;
	}
}

void UIK_Table(const char* idStr, const uikRect_t* r, const uikColumn_t* cols, int numCols,
               int rowCount, float rowH, uikCellFn_t drawCell, void* user, uikTableState_t* st)
{
	static vec4_t zebra = { 1.0f, 1.0f, 1.0f, 0.025f };
	static vec4_t headerBg = { 0.0f, 0.0f, 0.0f, 0.35f };
	float     widths[UIK_TABLE_MAX_COLS];
	uikRect_t header;
	uikRect_t body;
	uikRect_t cell;
	uikId_t   id;
	float     maxScroll;
	float     contentH;
	float     x;
	float     k;
	int       first;
	int       last;
	int       i;
	int       c;
	int       hoverRow;
	qboolean  keyboard;

	if (numCols > UIK_TABLE_MAX_COLS)
	{
		numCols = UIK_TABLE_MAX_COLS;
	}

	id = UIK_Id(idStr);
	st->activated = -1;
	st->clickedRow = -1;
	st->clickedCol = -1;
	st->sortChanged = qfalse;

	header.x = r->x;
	header.y = r->y;
	header.w = r->w - UIK_SCROLLBAR_SPACE;
	header.h = UTB_HEADER_H;
	body.x = r->x;
	body.y = r->y + UTB_HEADER_H;
	body.w = r->w;
	body.h = r->h - UTB_HEADER_H;

	utb_Widths(cols, numCols, header.w, widths);

	if (st->selected >= rowCount)
	{
		st->selected = rowCount - 1;
	}

	/* ---- header ---- */
	/* the tables sit on a rounded panel of the same rect: the top of that panel shape,
	   cut at the header line, so the corners are the panel's own */
	UIK_PushClip(r->x, header.y, r->w, header.h);
	UIK_RoundRect(UIK_RR_PANEL, r->x, r->y, r->w, r->h, headerBg, NULL);
	UIK_PopClip();
	x = header.x;
	UIK_PushId(idStr);
	for (c = 0; c < numCols; c++)
	{
		uikId_t hid;
		qboolean hhot;

		cell.x = x;
		cell.y = header.y;
		cell.w = widths[c];
		cell.h = header.h;
		x += widths[c];

		hid = UIK_Id(va("h%i", c));
		if (!(cols[c].flags & UIK_COL_NOSORT) && UIK_Click(hid, &cell))
		{
			if (st->sortColumn == c)
			{
				st->sortDesc = !st->sortDesc;
			}
			else
			{
				st->sortColumn = c;
				st->sortDesc = (cols[c].flags & UIK_COL_DESC_FIRST) ? qtrue : qfalse;
			}
			st->sortChanged = qtrue;
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		}
		hhot = UIK_IsHot(hid);

		if (cols[c].title && cols[c].title[0])
		{
			float tx;
			int   flags = UIK_VCENTER;
			const float* color = UIK_HOT(hhot || st->sortColumn == c, uik_theme.textDim);

			if (cols[c].flags & UIK_COL_RIGHT)
			{
				tx = cell.x + cell.w - 4.0f;
				flags |= UIK_ALIGN_RIGHT;
			}
			else if (cols[c].flags & UIK_COL_CENTER)
			{
				tx = cell.x + cell.w * 0.5f;
				flags |= UIK_ALIGN_CENTER;
			}
			else
			{
				tx = cell.x + 4.0f;
			}
			UIK_PushClip(cell.x, cell.y, cell.w, cell.h);
			UIK_Text(tx, cell.y + cell.h * 0.5f, cols[c].title, UIK_TEXT_SMALL, color, flags);
			UIK_PopClip();

			if (st->sortColumn == c)
			{
				float ax = (cols[c].flags & UIK_COL_RIGHT)
				           ? cell.x + cell.w - 8.0f - UIK_TextWidth(cols[c].title, UIK_TEXT_SMALL)
				           : cell.x + 8.0f + UIK_TextWidth(cols[c].title, UIK_TEXT_SMALL);
				utb_SortArrow(ax, cell.y + cell.h * 0.5f, st->sortDesc, uik_theme.accent);
			}
		}
	}
	UIK_PopId();

	/* ---- scrolling ---- */
	contentH = rowCount * rowH;
	maxScroll = contentH - body.h;
	if (maxScroll < 0.0f)
	{
		maxScroll = 0.0f;
	}

	if (UIK_Wheel() && UIK_MouseX() >= body.x && UIK_MouseX() < body.x + body.w &&
	        UIK_MouseY() >= body.y && UIK_MouseY() < body.y + body.h)
	{
		/* Ctrl + wheel: fast, a third of the view per notch */
		float rows = UIK_CtrlDown() ? (float)(int)(body.h / rowH / 3.0f) : (float)UTB_WHEEL_ROWS;

		if (rows < UTB_WHEEL_ROWS)
		{
			rows = UTB_WHEEL_ROWS;
		}
		st->target -= UIK_Wheel() * rows * rowH;
	}

	/* keyboard, unless a text field or another Tab stop has the focus */
	UIK_NavItemKeys(id, &body);
	keyboard = UIK_HasFocus(0) && UIK_NavOwnsKeys(id) && rowCount > 0;
	if (keyboard)
	{
		int page = (int)(body.h / rowH) - 1;
		int sel = st->selected;
		int step;

		if (page < 1)
		{
			page = 1;
		}
		/* Ctrl + arrows: jump like Ctrl + wheel */
		step = UIK_CtrlDown() ? (page / 3 > UTB_WHEEL_ROWS ? page / 3 : UTB_WHEEL_ROWS) : 1;
		if (UIK_KeyPressed(K_DOWNARROW) || UIK_KeyPressed(K_KP_DOWNARROW)) sel += step;
		if (UIK_KeyPressed(K_UPARROW) || UIK_KeyPressed(K_KP_UPARROW)) sel -= step;
		if (UIK_KeyPressed(K_PGDN) || UIK_KeyPressed(K_KP_PGDN)) sel += page;
		if (UIK_KeyPressed(K_PGUP) || UIK_KeyPressed(K_KP_PGUP)) sel -= page;
		if (UIK_KeyPressed(K_HOME) || UIK_KeyPressed(K_KP_HOME)) sel = 0;
		if (UIK_KeyPressed(K_END) || UIK_KeyPressed(K_KP_END)) sel = rowCount - 1;
		if (sel < 0) sel = 0;
		if (sel > rowCount - 1) sel = rowCount - 1;
		if (sel != st->selected)
		{
			st->selected = sel;
			utb_EnsureVisible(st, &body, rowH);
			trap_S_StartLocalSound(menu_move_sound, CHAN_LOCAL_SOUND);
		}
		if ((UIK_KeyPressed(K_ENTER) || UIK_KeyPressed(K_KP_ENTER)) && st->selected >= 0)
		{
			st->activated = st->selected;
		}
	}

	st->target = utb_Clamp(st->target, 0.0f, maxScroll);
	k = (float)uis.frametime / UTB_SCROLL_MS;
	if (k <= 0.0f || k > 1.0f || st->dragging)
	{
		k = 1.0f;
	}
	st->scroll += (st->target - st->scroll) * k;
	if (st->scroll - st->target < 0.5f && st->target - st->scroll < 0.5f)
	{
		st->scroll = st->target;
	}
	st->scroll = utb_Clamp(st->scroll, 0.0f, maxScroll);

	/* ---- mouse on rows ---- */
	hoverRow = -1;
	{
		uikRect_t rows = body;
		rows.w -= UIK_SCROLLBAR_SPACE;

		if (UIK_Hover(id, &rows))
		{
			int row = (int)((UIK_MouseY() - body.y + st->scroll) / rowH);
			if (row >= 0 && row < rowCount)
			{
				hoverRow = row;
			}
		}

		if (UIK_Press(id, &rows, 0) && hoverRow >= 0)
		{
			float mx = UIK_MouseX();

			st->selected = hoverRow;
			st->clickedRow = hoverRow;
			x = body.x;
			for (c = 0; c < numCols; c++)
			{
				if (mx >= x && mx < x + widths[c])
				{
					st->clickedCol = c;
					break;
				}
				x += widths[c];
			}

			if (st->lastPressRow == hoverRow && uis.realtime - st->lastPressTime < UTB_DBLCLICK_MS)
			{
				st->activated = hoverRow;
				st->lastPressRow = -1;
			}
			else
			{
				st->lastPressRow = hoverRow;
				st->lastPressTime = uis.realtime;
			}
			UIK_SetFocus(0);
		}
	}

	/* ---- rows ---- */
	first = (int)(st->scroll / rowH);
	last = (int)((st->scroll + body.h) / rowH) + 1;
	if (first < 0) first = 0;
	if (last > rowCount) last = rowCount;

	UIK_PushClip(body.x, body.y, body.w - UIK_SCROLLBAR_SPACE, body.h);
	for (i = first; i < last; i++)
	{
		float y = body.y + i * rowH - st->scroll;
		qboolean selected = (i == st->selected) ? qtrue : qfalse;

		if (selected)
		{
			UIK_SelectRow(body.x + 1.0f, y, body.w - UIK_SCROLLBAR_SPACE - 2.0f, rowH);
		}
		else if (i == hoverRow)
		{
			UIK_RoundRect(UIK_RR_ROW, body.x + 1.0f, y, body.w - UIK_SCROLLBAR_SPACE - 2.0f, rowH, uik_theme.rowHover, NULL);
		}
		else if (i & 1)
		{
			UIK_FillRect(body.x, y, body.w - UIK_SCROLLBAR_SPACE, rowH, zebra);
		}

		x = body.x;
		for (c = 0; c < numCols; c++)
		{
			cell.x = x;
			cell.y = y;
			cell.w = widths[c];
			cell.h = rowH;
			x += widths[c];

			UIK_PushClip(cell.x, cell.y, cell.w - 2.0f, cell.h);
			drawCell(i, c, &cell, selected, user);
			UIK_PopClip();
		}
	}
	UIK_PopClip();

	UIK_Scrollbar(id + 1, &body, contentH, &st->scroll, &st->target, &st->dragging, &st->dragOffset);
}

/* cell text helper: aligned like the column */
void UIK_TableCellText(const uikRect_t* cell, const char* text, const vec4_t color, int colFlags)
{
	int match = (colFlags & UIK_COL_MATCH) ? UIK_MATCH : 0;

	if (colFlags & UIK_COL_RIGHT)
	{
		UIK_Text(cell->x + cell->w - 4.0f, cell->y + cell->h * 0.5f, text, UIK_TEXT_SMALL, color, UIK_ALIGN_RIGHT | UIK_VCENTER | match);
	}
	else if (colFlags & UIK_COL_CENTER)
	{
		UIK_Text(cell->x + cell->w * 0.5f, cell->y + cell->h * 0.5f, text, UIK_TEXT_SMALL, color, UIK_ALIGN_CENTER | UIK_VCENTER | match);
	}
	else
	{
		UIK_Text(cell->x + 4.0f, cell->y + cell->h * 0.5f, text, UIK_TEXT_SMALL, color, UIK_VCENTER | match);
	}
}
