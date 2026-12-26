#include "canOpenerInternal.h"
#include "state/veilState.h"
#include "ui/x11/veilUiInputX11.h"

#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <stdio.h>

void canOpenerHandleKey(VeilState *state, CanOpenerApp *app, const XEvent *ev)
{
	XKeyEvent kev = ev->xkey;
	KeySym sym = XLookupKeysym(&kev, 0);
	double nowSec = veilAnimNowSec();
	bool ctrl = (kev.state & ControlMask) != 0;
	bool shift = (kev.state & ShiftMask) != 0;

	if (app->contextMenu.open)
	{
		int actionId = -1;
		bool handled = false;
		if (sym == XK_Escape)
		{
			handled = veilUiMenuHandleKey(&app->contextMenu, VEIL_MENU_KEY_ESCAPE, state->config.reducedMotion, &actionId);
		}
		else if (sym == XK_Up)
		{
			handled = veilUiMenuHandleKey(&app->contextMenu, VEIL_MENU_KEY_UP, state->config.reducedMotion, &actionId);
		}
		else if (sym == XK_Down)
		{
			handled = veilUiMenuHandleKey(&app->contextMenu, VEIL_MENU_KEY_DOWN, state->config.reducedMotion, &actionId);
		}
		else if (sym == XK_Home)
		{
			handled = veilUiMenuHandleKey(&app->contextMenu, VEIL_MENU_KEY_HOME, state->config.reducedMotion, &actionId);
		}
		else if (sym == XK_End)
		{
			handled = veilUiMenuHandleKey(&app->contextMenu, VEIL_MENU_KEY_END, state->config.reducedMotion, &actionId);
		}
		else if (sym == XK_Return || sym == XK_KP_Enter)
		{
			handled = veilUiMenuHandleKey(&app->contextMenu, VEIL_MENU_KEY_ENTER, state->config.reducedMotion, &actionId);
		}
		if (actionId > 0)
		{
			canOpenerExecuteContextMenuAction(state, app, actionId, kev.time);
			return;
		}
		if (handled)
		{
			canOpenerRender(state, app);
			return;
		}
	}

	if (ctrl && (sym == XK_l || sym == XK_L))
	{
		app->focus = CO_FOCUS_PATH;
		canOpenerSyncInputs(state, app);
		canOpenerRender(state, app);
		return;
	}
	if (ctrl && (sym == XK_h || sym == XK_H))
	{
		app->model.showHidden = !app->model.showHidden;
		canOpenerNavigateToDir(state, app, app->model.currentDir);
		return;
	}
	if (ctrl && (sym == XK_d || sym == XK_D))
	{
		if (canOpenerModelToggleFavourite(&app->model, app->model.currentDir))
		{
			canOpenerRender(state, app);
		}
		return;
	}
	if (sym == XK_F5 || (ctrl && (sym == XK_r || sym == XK_R)))
	{
		canOpenerNavigateToDir(state, app, app->model.currentDir);
		return;
	}

	if (sym == XK_Tab)
	{
		if (app->newFolderOpen)
		{
			app->focus = (app->focus == CO_FOCUS_NEW_FOLDER) ? CO_FOCUS_LIST : CO_FOCUS_NEW_FOLDER;
		}
		else if (app->model.mode == CAN_OPENER_MODE_SAVE)
		{
			app->focus = (CanOpenerFocus)(((int)app->focus + 1) % 3);
		}
		else
		{
			app->focus = (app->focus == CO_FOCUS_LIST) ? CO_FOCUS_PATH : CO_FOCUS_LIST;
		}
		canOpenerSyncInputs(state, app);
		canOpenerRender(state, app);
		return;
	}

	if (app->focus == CO_FOCUS_NEW_FOLDER && app->newFolderOpen)
	{
		VeilInputAction act = veilInputX11HandleKeyEvent(state->display, app->win, &app->newFolderInput, &kev, nowSec);
		if (act == VEIL_INPUT_ACTION_CANCEL)
		{
			canOpenerCancelNewFolder(state, app);
			return;
		}
		if (act == VEIL_INPUT_ACTION_SUBMIT)
		{
			canOpenerConfirmNewFolder(state, app);
			return;
		}
		canOpenerRender(state, app);
		return;
	}

	if (app->focus == CO_FOCUS_PATH)
	{
		VeilInputAction act = veilInputX11HandleKeyEvent(state->display, app->win, &app->pathInput, &kev, nowSec);
		if (act == VEIL_INPUT_ACTION_CANCEL)
		{
			veilInputSetText(&app->pathInput, app->model.currentDir);
			app->focus = CO_FOCUS_LIST;
			canOpenerSyncInputs(state, app);
		}
		else if (act == VEIL_INPUT_ACTION_SUBMIT)
		{
			app->focus = CO_FOCUS_LIST;
			canOpenerSyncInputs(state, app);
			canOpenerNavigateToDir(state, app, app->pathInput.text);
			return;
		}
		canOpenerRender(state, app);
		return;
	}

	if (app->focus == CO_FOCUS_NAME && app->model.mode == CAN_OPENER_MODE_SAVE)
	{
		VeilInputAction act = veilInputX11HandleKeyEvent(state->display, app->win, &app->nameInput, &kev, nowSec);
		if (act == VEIL_INPUT_ACTION_CANCEL)
		{
			app->focus = CO_FOCUS_LIST;
			canOpenerSyncInputs(state, app);
		}
		else if (act == VEIL_INPUT_ACTION_SUBMIT)
		{
			canOpenerConfirm(app);
		}
		canOpenerRender(state, app);
		return;
	}

	if (sym == XK_Menu || (sym == XK_F10 && shift))
	{
		canOpenerOpenContextMenuAt(state, app, 0.0, 0.0, true);
		return;
	}

	if (sym == XK_Escape)
	{
		if (app->newFolderOpen)
		{
			canOpenerCancelNewFolder(state, app);
			return;
		}
		if (app->mobileShowPlaces)
		{
			app->mobileShowPlaces = false;
			canOpenerRender(state, app);
			return;
		}
		app->accepted = false;
		app->running = false;
		return;
	}
	if (sym == XK_BackSpace)
	{
		if (canOpenerModelGoParent(&app->model))
		{
			veilInputSetText(&app->pathInput, app->model.currentDir);
			app->scroll.position = 0.0;
			app->scroll.target = 0.0;
			canOpenerUpdatePreview(app);
			canOpenerRender(state, app);
		}
		return;
	}
	if (sym == XK_Up || sym == XK_Down || sym == XK_Page_Up || sym == XK_Page_Down || sym == XK_Home || sym == XK_End)
	{
		if (app->model.entryCount == 0)
		{
			return;
		}
		int idx = app->model.focusedIndex < 0 ? 0 : app->model.focusedIndex;
		if (sym == XK_Up)
		{
			idx = idx > 0 ? idx - 1 : 0;
		}
		else if (sym == XK_Down)
		{
			idx = idx + 1 < app->model.entryCount ? idx + 1 : app->model.entryCount - 1;
		}
		else if (sym == XK_Page_Up)
		{
			idx = idx > 8 ? idx - 8 : 0;
		}
		else if (sym == XK_Page_Down)
		{
			idx = idx + 8 < app->model.entryCount ? idx + 8 : app->model.entryCount - 1;
		}
		else if (sym == XK_Home)
		{
			idx = 0;
		}
		else if (sym == XK_End)
		{
			idx = app->model.entryCount - 1;
		}
		canOpenerModelSelectOnly(&app->model, idx);
		canOpenerUpdatePreview(app);
		if (app->model.mode == CAN_OPENER_MODE_SAVE && !app->model.entries[idx].isDir)
		{
			veilInputSetText(&app->nameInput, app->model.entries[idx].name);
		}
		canOpenerEnsureVisible(app, idx, state->config.reducedMotion);
		canOpenerRender(state, app);
		return;
	}
	if (sym == XK_Return || sym == XK_KP_Enter)
	{
		int idx = app->model.focusedIndex;
		if (idx >= 0 && idx < app->model.entryCount && app->model.entries[idx].isDir)
		{
			char nextDir[CAN_OPENER_PATH_MAX];
			snprintf(nextDir, sizeof(nextDir), "%s", app->model.entries[idx].fullPath);
			canOpenerNavigateToDir(state, app, nextDir);
			return;
		}
		canOpenerConfirm(app);
		canOpenerRender(state, app);
	}
}
