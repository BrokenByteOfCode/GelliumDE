#include "fileManagerInternal.h"
#include "state/veilState.h"
#include "ui/x11/veilUiInputX11.h"

#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <stdio.h>
#include <string.h>

static void handlePathFocusKey(VeilState *state, FmApp *app, XKeyEvent *kev, KeySym sym, double nowSec)
{
	if (sym == XK_Tab)
	{
		if (!app->autocomplete.open)
		{
			fmAutocompleteUpdate(&app->autocomplete, app->pathInput.text, app->model.showHidden);
		}
		char completed[FM_PATH_MAX];
		if (fmAutocompleteApplyCommon(&app->autocomplete, app->pathInput.text, completed, sizeof(completed)))
		{
			veilInputSetText(&app->pathInput, completed);
			fmAutocompleteUpdate(&app->autocomplete, app->pathInput.text, app->model.showHidden);
			fmRequestRedraw(app);
		}
		return;
	}
	if (sym == XK_Down || sym == XK_Up)
	{
		if (!app->autocomplete.open || app->autocomplete.count <= 0)
		{
			fmAutocompleteUpdate(&app->autocomplete, app->pathInput.text, app->model.showHidden);
		}
		else
		{
			fmAutocompleteMoveSelection(&app->autocomplete, sym == XK_Down ? 1 : -1);
		}
		fmRequestRedraw(app);
		return;
	}
	if (sym == XK_Right && app->pathInput.cursor == app->pathInput.length && app->pathInput.selAnchor == app->pathInput.cursor)
	{
		if (!app->autocomplete.open || app->autocomplete.count <= 0)
		{
			fmAutocompleteUpdate(&app->autocomplete, app->pathInput.text, app->model.showHidden);
		}
		const char *lastSlash = strrchr(app->pathInput.text, '/');
		bool hasPrefix = (lastSlash != NULL && lastSlash[1] != '\0');
		char completed[FM_PATH_MAX];
		bool isDir = false;
		if (app->autocomplete.open && app->autocomplete.count > 0 &&
			(app->autocomplete.selectedIndex >= 0 || hasPrefix) &&
			fmAutocompleteApplySelection(&app->autocomplete, completed, sizeof(completed), &isDir))
		{
			veilInputSetText(&app->pathInput, completed);
			if (isDir)
			{
				fmAutocompleteUpdate(&app->autocomplete, app->pathInput.text, app->model.showHidden);
			}
			else
			{
				fmAutocompleteClose(&app->autocomplete);
			}
			fmRequestRedraw(app);
			return;
		}
	}

	VeilInputAction act = veilInputX11HandleKeyEvent(state->display, app->win, &app->pathInput, kev, nowSec);
	if (act == VEIL_INPUT_ACTION_CANCEL)
	{
		if (app->autocomplete.open)
		{
			fmAutocompleteClose(&app->autocomplete);
		}
		else
		{
			veilInputSetText(&app->pathInput, app->model.currentDir);
			app->focus = FM_FOCUS_LIST;
			fmSyncInputs(state, app);
		}
		fmRequestRedraw(app);
		return;
	}
	if (act == VEIL_INPUT_ACTION_SUBMIT)
	{
		const char *target = app->pathInput.text;
		char completed[FM_PATH_MAX];
		bool isDir = false;
		if (app->autocomplete.open && app->autocomplete.selectedIndex >= 0 &&
			fmAutocompleteApplySelection(&app->autocomplete, completed, sizeof(completed), &isDir) && isDir)
		{
			target = completed;
		}
		app->focus = FM_FOCUS_LIST;
		fmSyncInputs(state, app);
		fmNavigateToDir(state, app, target, true);
		return;
	}

	fmAutocompleteUpdate(&app->autocomplete, app->pathInput.text, app->model.showHidden);
	fmRequestRedraw(app);
}

static void handleFilterFocusKey(VeilState *state, FmApp *app, XKeyEvent *kev, KeySym sym, double nowSec)
{
	if (sym == XK_Tab)
	{
		app->focus = FM_FOCUS_LIST;
		fmSyncInputs(state, app);
		fmRequestRedraw(app);
		return;
	}
	VeilInputAction act = veilInputX11HandleKeyEvent(state->display, app->win, &app->filterInput, kev, nowSec);
	if (act == VEIL_INPUT_ACTION_CANCEL)
	{
		app->filterVisible = false;
		app->model.filterQuery[0] = '\0';
		veilInputSetText(&app->filterInput, "");
		fmModelApplyFilterAndSort(&app->model);
		app->focus = FM_FOCUS_LIST;
		fmSyncInputs(state, app);
		fmRequestRedraw(app);
		return;
	}
	if (act == VEIL_INPUT_ACTION_SUBMIT)
	{
		app->focus = FM_FOCUS_LIST;
		fmSyncInputs(state, app);
		fmRequestRedraw(app);
		return;
	}
	snprintf(app->model.filterQuery, sizeof(app->model.filterQuery), "%s", app->filterInput.text);
	fmModelApplyFilterAndSort(&app->model);
	app->scroll.position = 0.0;
	app->scroll.target = 0.0;
	fmUpdatePreview(app);
	fmRequestRedraw(app);
}

static void handlePromptFocusKey(VeilState *state, FmApp *app, XKeyEvent *kev, KeySym sym, double nowSec)
{
	if (app->promptKind == FM_PROMPT_DELETE)
	{
		if (sym == XK_Tab || sym == XK_Left || sym == XK_Right)
		{
			app->deleteFocusBtn = (app->deleteFocusBtn == 0) ? 1 : 0;
			fmRequestRedraw(app);
		}
		else if (sym == XK_Return || sym == XK_KP_Enter)
		{
			if (app->deleteFocusBtn == 0)
			{
				fmConfirmPrompt(state, app);
			}
			else
			{
				fmCancelPrompt(state, app);
			}
		}
		else if (sym == XK_Escape)
		{
			fmCancelPrompt(state, app);
		}
		return;
	}
	VeilInputAction act = veilInputX11HandleKeyEvent(state->display, app->win, &app->promptInput, kev, nowSec);
	if (act == VEIL_INPUT_ACTION_CANCEL)
	{
		fmCancelPrompt(state, app);
		return;
	}
	if (act == VEIL_INPUT_ACTION_SUBMIT)
	{
		fmConfirmPrompt(state, app);
		return;
	}
	fmRequestRedraw(app);
}

void fmHandleKey(VeilState *state, FmApp *app, const XEvent *ev)
{
	XKeyEvent kev = ev->xkey;
	KeySym sym = XLookupKeysym(&kev, 0);
	double nowSec = veilAnimNowSec();
	bool ctrl = (kev.state & ControlMask) != 0;
	bool alt = (kev.state & Mod1Mask) != 0;
	bool shift = (kev.state & ShiftMask) != 0;

	if (app->infoModal.open)
	{
		fmInfoModalHandleKey(state, app, sym, kev.time);
		return;
	}

	if (sym == XK_Escape && (app->dragSession.phase == HANDLER_PHASE_DRAGGING || app->dragSession.phase == HANDLER_PHASE_ARMED))
	{
		fmDragCancel(state, app);
		return;
	}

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
			fmExecuteContextMenuAction(state, app, actionId, kev.time);
			return;
		}
		if (handled)
		{
			fmRequestRedraw(app);
			return;
		}
	}

	if (ctrl && (sym == XK_l || sym == XK_L))
	{
		app->focus = FM_FOCUS_PATH;
		fmSyncInputs(state, app);
		fmAutocompleteUpdate(&app->autocomplete, app->pathInput.text, app->model.showHidden);
		fmRequestRedraw(app);
		return;
	}
	if (ctrl && (sym == XK_f || sym == XK_F))
	{
		app->filterVisible = true;
		app->focus = FM_FOCUS_FILTER;
		fmSyncInputs(state, app);
		fmRequestRedraw(app);
		return;
	}
	if (ctrl && (sym == XK_h || sym == XK_H))
	{
		app->model.showHidden = !app->model.showHidden;
		fmModelApplyFilterAndSort(&app->model);
		fmUpdatePreview(app);
		fmRequestRedraw(app);
		return;
	}
	if (ctrl && (sym == XK_d || sym == XK_D))
	{
		bool added = false;
		if (fmModelToggleFavourite(&app->model, app->model.currentDir, &added))
		{
			snprintf(app->statusMessage, sizeof(app->statusMessage), "%s", corbanI18nGetCurrent(added ? "Added to Places." : "Removed from Places."));
			app->statusIsError = false;
			fmRequestRedraw(app);
		}
		return;
	}
	if (ctrl && (sym == XK_r || sym == XK_R))
	{
		fmModelRefresh(&app->model);
		fmUpdatePreview(app);
		fmRequestRedraw(app);
		return;
	}
	if (sym == XK_F5)
	{
		fmModelRefresh(&app->model);
		fmUpdatePreview(app);
		fmRequestRedraw(app);
		return;
	}

	if (app->focus == FM_FOCUS_PATH)
	{
		handlePathFocusKey(state, app, &kev, sym, nowSec);
		return;
	}
	if (app->focus == FM_FOCUS_FILTER)
	{
		handleFilterFocusKey(state, app, &kev, sym, nowSec);
		return;
	}
	if (app->focus == FM_FOCUS_PROMPT)
	{
		handlePromptFocusKey(state, app, &kev, sym, nowSec);
		return;
	}

	if (ctrl && (sym == XK_n || sym == XK_N))
	{
		fmStartPrompt(state, app, FM_PROMPT_MKDIR);
		return;
	}
	if (ctrl && (sym == XK_a || sym == XK_A))
	{
		fmModelSelectAll(&app->model);
		fmRequestRedraw(app);
		return;
	}
	if (ctrl && (sym == XK_c || sym == XK_C))
	{
		fmClipboardSetFromSelection(&app->model, FM_CLIP_COPY);
		snprintf(app->statusMessage, sizeof(app->statusMessage), "%s", corbanI18nGetCurrent("Copied to clipboard."));
		app->statusIsError = false;
		fmRequestRedraw(app);
		return;
	}
	if (ctrl && (sym == XK_x || sym == XK_X))
	{
		fmClipboardSetFromSelection(&app->model, FM_CLIP_CUT);
		snprintf(app->statusMessage, sizeof(app->statusMessage), "%s", corbanI18nGetCurrent("Cut to clipboard."));
		app->statusIsError = false;
		fmRequestRedraw(app);
		return;
	}
	if (ctrl && (sym == XK_v || sym == XK_V))
	{
		int failed = 0;
		int pasted = fmClipboardPaste(&app->model, &failed);
		if (failed > 0)
		{
			snprintf(app->statusMessage, sizeof(app->statusMessage), "%s", corbanI18nGetCurrent("Some items could not be pasted."));
			app->statusIsError = true;
		}
		else if (pasted > 0)
		{
			snprintf(app->statusMessage, sizeof(app->statusMessage), "%s", corbanI18nGetCurrent("Pasted items."));
			app->statusIsError = false;
		}
		fmRequestRedraw(app);
		return;
	}
	if (sym == XK_F2)
	{
		fmStartPrompt(state, app, FM_PROMPT_RENAME);
		return;
	}
	if (sym == XK_Delete)
	{
		fmStartPrompt(state, app, FM_PROMPT_DELETE);
		return;
	}
	if (alt && sym == XK_Left)
	{
		if (fmModelGoBack(&app->model))
		{
			veilInputSetText(&app->pathInput, app->model.currentDir);
			fmUpdatePreview(app);
			fmRequestRedraw(app);
		}
		return;
	}
	if (alt && sym == XK_Right)
	{
		if (fmModelGoForward(&app->model))
		{
			veilInputSetText(&app->pathInput, app->model.currentDir);
			fmUpdatePreview(app);
			fmRequestRedraw(app);
		}
		return;
	}
	if (sym == XK_BackSpace || (alt && sym == XK_Up))
	{
		if (fmModelGoParent(&app->model))
		{
			veilInputSetText(&app->pathInput, app->model.currentDir);
			app->scroll.position = 0.0;
			app->scroll.target = 0.0;
			fmUpdatePreview(app);
			fmRequestRedraw(app);
		}
		return;
	}
	if (sym == XK_Tab)
	{
		app->focus = FM_FOCUS_PATH;
		fmSyncInputs(state, app);
		fmAutocompleteUpdate(&app->autocomplete, app->pathInput.text, app->model.showHidden);
		fmRequestRedraw(app);
		return;
	}
	if (sym == XK_Escape)
	{
		if (app->mobileShowPlaces)
		{
			app->mobileShowPlaces = false;
			fmRequestRedraw(app);
		}
		else if (app->filterVisible)
		{
			app->filterVisible = false;
			app->model.filterQuery[0] = '\0';
			veilInputSetText(&app->filterInput, "");
			fmModelApplyFilterAndSort(&app->model);
			fmRequestRedraw(app);
		}
		else
		{
			fmModelClearSelection(&app->model);
			fmUpdatePreview(app);
			fmRequestRedraw(app);
		}
		return;
	}

	if (app->model.viewMode == FM_VIEW_LIST && sym == XK_Left)
	{
		if (fmModelGoParent(&app->model))
		{
			veilInputSetText(&app->pathInput, app->model.currentDir);
			app->scroll.position = 0.0;
			app->scroll.target = 0.0;
			fmUpdatePreview(app);
			fmRequestRedraw(app);
		}
		return;
	}
	if (app->model.viewMode == FM_VIEW_LIST && sym == XK_Right)
	{
		const FmEntry *focused = fmModelFocusedEntry(&app->model);
		if (focused != NULL && focused->isDir)
		{
			fmOpenFocusedOrEntry(state, app, app->model.focusedVisibleIndex);
		}
		return;
	}

	if (sym == XK_Up || sym == XK_Down || sym == XK_Left || sym == XK_Right ||
		sym == XK_Page_Up || sym == XK_Page_Down || sym == XK_Home || sym == XK_End)
	{
		if (app->model.visibleCount == 0)
		{
			return;
		}
		FmLayout lay = fmComputeLayout(app);
		int step = (app->model.viewMode == FM_VIEW_GRID) ? lay.gridCols : 1;
		int idx = app->model.focusedVisibleIndex < 0 ? 0 : app->model.focusedVisibleIndex;
		if (sym == XK_Up) { idx -= step; }
		else if (sym == XK_Down) { idx += step; }
		else if (sym == XK_Left && app->model.viewMode == FM_VIEW_GRID) { idx -= 1; }
		else if (sym == XK_Right && app->model.viewMode == FM_VIEW_GRID) { idx += 1; }
		else if (sym == XK_Page_Up) { idx -= 8; }
		else if (sym == XK_Page_Down) { idx += 8; }
		else if (sym == XK_Home) { idx = 0; }
		else if (sym == XK_End) { idx = app->model.visibleCount - 1; }

		if (idx < 0) { idx = 0; }
		if (idx >= app->model.visibleCount) { idx = app->model.visibleCount - 1; }
		fmModelSelectOnly(&app->model, idx);
		fmUpdatePreview(app);
		fmEnsureVisible(app, idx, state->config.reducedMotion);
		fmRequestRedraw(app);
		return;
	}

	if (sym == XK_Menu || (sym == XK_F10 && shift))
	{
		fmOpenContextMenuAt(state, app, 0.0, 0.0, true);
		return;
	}
	if (alt && (sym == XK_Return || sym == XK_KP_Enter))
	{
		fmInfoModalOpenForSelection(state, app);
		return;
	}
	if (sym == XK_Return || sym == XK_KP_Enter)
	{
		if (app->model.focusedVisibleIndex >= 0)
		{
			fmOpenFocusedOrEntry(state, app, app->model.focusedVisibleIndex);
		}
	}
}
