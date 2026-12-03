/*
===========================================================================
uik_confirm.c - yes / no question in the style of the new menu

A modal box over the current UIKit screen (like the color picker): the
screen stays visible, shaded. YES / Enter / Y answer yes, NO / Escape / N /
a click outside answer no; the callback gets the answer after the box closed.
"Detail\nQuestion": the part before \n is a line of normal text under the question.
UIK_ConfirmOpenEx: own button labels; cancelable - Escape / a click outside
only close the box, the callback is not called (you stay where you were).
===========================================================================
*/

#include "uik_private.h"

#define UCF_W  280.0f
#define UCF_H  72.0f

typedef struct
{
	qboolean active;
	char     question[160];
	char     yesLabel[32];
	char     noLabel[32];
	qboolean cancelable;
	void     (*action)(qboolean yes);
	int      openTime;
} uikConfirm_t;

static uikConfirm_t ucf;

void UIK_ConfirmOpenEx(const char* question, const char* yesLabel, const char* noLabel,
                       void (*action)(qboolean yes), qboolean cancelable)
{
	memset(&ucf, 0, sizeof(ucf));
	ucf.active = qtrue;
	Q_strncpyz(ucf.question, question ? question : "Are you sure?", sizeof(ucf.question));
	Q_strncpyz(ucf.yesLabel, yesLabel ? yesLabel : "YES", sizeof(ucf.yesLabel));
	Q_strncpyz(ucf.noLabel, noLabel ? noLabel : "NO", sizeof(ucf.noLabel));
	ucf.cancelable = cancelable;
	ucf.action = action;
	ucf.openTime = uis.realtime;
	UIK_SetFocus(0);
}

void UIK_ConfirmOpen(const char* question, void (*action)(qboolean yes))
{
	UIK_ConfirmOpenEx(question, NULL, NULL, action, qfalse);
}

qboolean UIK_ConfirmActive(void)
{
	return ucf.active;
}

void UIK_ConfirmReset(void)
{
	ucf.active = qfalse;
}

static void ucf_Close(qboolean yes)
{
	void (*action)(qboolean) = ucf.action;

	ucf.active = qfalse;
	trap_S_StartLocalSound(yes ? menu_in_sound : menu_out_sound, CHAN_LOCAL_SOUND);
	if (action)
	{
		action(yes);
	}
}

/* Escape / a click outside: no, or just close a cancelable box */
static void ucf_Dismiss(void)
{
	if (ucf.cancelable)
	{
		ucf.active = qfalse;
		trap_S_StartLocalSound(menu_out_sound, CHAN_LOCAL_SOUND);
		return;
	}
	ucf_Close(qfalse);
}

qboolean UIK_ConfirmKey(int key, qboolean down)
{
	if (!ucf.active)
	{
		return qfalse;
	}
	if (down)
	{
		switch (key)
		{
			case K_ESCAPE:
				ucf_Dismiss();
				break;
			case 'n':
			case 'N':
				ucf_Close(qfalse);
				break;
			case K_ENTER:
			case K_KP_ENTER:
			case 'y':
			case 'Y':
				ucf_Close(qtrue);
				break;
			default:
				break;
		}
	}
	/* modal: nothing reaches the screen below */
	return qtrue;
}

void UIK_ConfirmDraw(void)
{
	static vec4_t shade = { 0.0f, 0.0f, 0.0f, 0.6f };
	static vec4_t bg = { 0.0f, 0.0f, 0.0f, 0.6f }; /* same as the in-game menu panel */
	uikRect_t box;
	uikRect_t b;
	vec4_t    head;
	uiClientState_t cstate;
	char      detail[160];
	char*     nlPos;
	const char* question = ucf.question;
	float     w;

	if (!ucf.active)
	{
		return;
	}

	detail[0] = 0;
	nlPos = strchr(ucf.question, '\n');
	if (nlPos)
	{
		Q_strncpyz(detail, ucf.question, (int)(nlPos - ucf.question) + 1);
		question = nlPos + 1;
	}

	UIK_SetInputBlocked(qfalse);
	UIK_PushId("confirm");

	box.w = UCF_W;
	w = UIK_TextWidth(question, UIK_TEXT_LARGE) + 24.0f;
	if (w > box.w)
	{
		box.w = w;
	}
	if (detail[0])
	{
		w = UIK_TextWidth(detail, UIK_TEXT_NORMAL) + 24.0f;
		if (w > box.w)
		{
			box.w = w;
		}
	}
	if (box.w > 600.0f)
	{
		box.w = 600.0f;
	}
	box.h = detail[0] ? UCF_H + 18.0f : UCF_H;
	box.x = 320.0f - box.w * 0.5f;
	box.y = 240.0f - box.h * 0.5f;

	/* background: in game it is already the blurred game (the menu under the box is hidden);
	   in the main menu blur it the same way; without blur support shade as before */
	trap_GetClientState(&cstate);
	if (UI_BlurAvailable())
	{
		if (cstate.connState != CA_ACTIVE)
		{
			UI_DrawBlur(0.0f, 0.0f, (float)uis.glconfig.vidWidth, (float)uis.glconfig.vidHeight, 0.0f, 0.0f, 1.0f, 1.0f, 0,
			            ui_menuBlur.value > 64.0f ? 64.0f : ui_menuBlur.value, 1.0f);
		}
		/* glass box like the in-game menu panel */
		UIK_RoundBlur(UIK_RR_PANEL, box.x, box.y, box.w, box.h, ui_menuBlur.value * 2.0f, 1.0f);
	}
	else
	{
		UIK_FillRect(uis.screenXmin, 0.0f, uis.screenXmax - uis.screenXmin, 480.0f, shade);
	}
	UIK_RoundRect(UIK_RR_PANEL, box.x, box.y, box.w, box.h, bg, NULL);
	Vector4Set(head, uik_theme.accent[0], uik_theme.accent[1], uik_theme.accent[2], 0.15f);
	UIK_RoundRect(UIK_RR_LIST, box.x + 3.0f, box.y + 3.0f, box.w - 6.0f, 23.0f, head, NULL);
	UIK_RoundRect(UIK_RR_PANEL, box.x, box.y, box.w, box.h, NULL, uik_theme.panelBorder);

	UIK_Text(box.x + box.w * 0.5f, box.y + 13.0f, question, UIK_TEXT_LARGE, uik_theme.title,
	         UIK_ALIGN_CENTER | UIK_VCENTER | UIK_SHADOW);
	if (detail[0])
	{
		UIK_Text(box.x + box.w * 0.5f, box.y + 38.0f, detail, UIK_TEXT_NORMAL, uik_theme.text,
		         UIK_ALIGN_CENTER | UIK_VCENTER);
	}

	b.w = 96.0f;
	b.h = 22.0f;
	b.y = box.y + box.h - b.h - 14.0f;
	b.x = box.x + box.w * 0.5f - b.w - 6.0f;
	if (UIK_Button(ucf.yesLabel, &b, UIK_TEXT_LARGE))
	{
		UIK_PopId();
		ucf_Close(qtrue);
		return;
	}
	b.x = box.x + box.w * 0.5f + 6.0f;
	if (UIK_Button(ucf.noLabel, &b, UIK_TEXT_LARGE))
	{
		UIK_PopId();
		ucf_Close(qfalse);
		return;
	}

	/* a click outside the box: no / close (not the click that opened it) */
	if (UIK_MousePressed(0) && uis.realtime - ucf.openTime > 100 &&
	        (UIK_MouseX() < box.x || UIK_MouseX() > box.x + box.w ||
	         UIK_MouseY() < box.y || UIK_MouseY() > box.y + box.h))
	{
		UIK_PopId();
		ucf_Dismiss();
		return;
	}

	UIK_PopId();
}
