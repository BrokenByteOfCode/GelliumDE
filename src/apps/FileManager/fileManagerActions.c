#include "fileManagerInternal.h"

#include <stdio.h>
#include <string.h>

static bool pointIn(VeilRect r, double mx, double my)
{
	return r.w > 0.0 && r.h > 0.0 && mx >= r.x && mx <= r.x + r.w && my >= r.y && my <= r.y + r.h;
}

void fmUpdateHoverAndCursor(VeilState *state, FmApp *app, double mx, double my)
{
	FmLayout lay = fmComputeLayout(app);
	app->hoverControl = FM_HOVER_NONE;
	app->hoverX = mx;
	app->hoverY = my;
	app->hoveredPlace = -1;
	app->hoveredPlaceRemove = -1;
	app->hoveredRow = -1;
	app->hoveredAcRow = -1;

	if (app->contextMenu.open)
	{
		veilUiMenuMoveHover(&app->contextMenu, mx, my);
		VeilCursorKind next = (veilUiMenuHitTest(&app->contextMenu, mx, my) >= 0) ? VEIL_CURSOR_HAND : VEIL_CURSOR_DEFAULT;
		if (next != app->lastCursor)
		{
			app->lastCursor = next;
			veilX11SetWindowCursor(state, app->win, next);
		}
		return;
	}

	int selCount = fmModelSelectedCount(&app->model);
	bool hasClip = app->model.clipboardOp != FM_CLIP_NONE && app->model.clipboardCount > 0;
	bool canBack = fmModelCanGoBack(&app->model);
	bool canFwd = fmModelCanGoForward(&app->model);
	bool canUp = strcmp(app->model.currentDir, "/") != 0;

	int placeIdx = -1;
	VeilUiPlacesHitKind railHit = veilUiPlacesRailHitTest(
		lay.sidebarW,
		lay.footerH,
		lay.mobile,
		app->mobileShowPlaces,
		lay.navBtn,
		lay.hiddenRect,
		&app->model.places,
		true,
		mx,
		my,
		&placeIdx
	);
	if (railHit == VEIL_PLACES_HIT_NAV)
	{
		app->hoverControl = FM_HOVER_NAV;
	}
	else if (railHit == VEIL_PLACES_HIT_HIDDEN)
	{
		app->hoverControl = FM_HOVER_HIDDEN;
	}
	else if (railHit == VEIL_PLACES_HIT_REMOVE)
	{
		app->hoveredPlace = placeIdx;
		app->hoveredPlaceRemove = placeIdx;
	}
	else if (railHit == VEIL_PLACES_HIT_PLACE)
	{
		app->hoveredPlace = placeIdx;
	}
	else if (app->autocomplete.open && app->autocomplete.count > 0 && pointIn(lay.autocompleteRect, mx, my))
	{
		int row = (int)((my - lay.autocompleteRect.y - 4.0) / FM_AC_ROW_H);
		if (row >= 0 && row < app->autocomplete.count && row < 8)
		{
			app->hoveredAcRow = row;
		}
	}
	else if (lay.mobile && pointIn(lay.navBtn, mx, my))
	{
		app->hoverControl = FM_HOVER_NAV;
	}
	else if (canBack && pointIn(lay.backBtn, mx, my)) { app->hoverControl = FM_HOVER_BACK; }
	else if (canFwd && pointIn(lay.fwdBtn, mx, my)) { app->hoverControl = FM_HOVER_FWD; }
	else if (canUp && pointIn(lay.upBtn, mx, my)) { app->hoverControl = FM_HOVER_UP; }
	else if (pointIn(lay.favBtn, mx, my)) { app->hoverControl = FM_HOVER_FAV; }
	else if (pointIn(lay.filterBtn, mx, my)) { app->hoverControl = FM_HOVER_FILTER_BTN; }
	else if (pointIn(lay.newFolderBtn, mx, my)) { app->hoverControl = FM_HOVER_NEW_FOLDER; }
	else if (selCount == 1 && pointIn(lay.renameBtn, mx, my)) { app->hoverControl = FM_HOVER_RENAME; }
	else if (selCount > 0 && pointIn(lay.copyBtn, mx, my)) { app->hoverControl = FM_HOVER_COPY; }
	else if (selCount > 0 && pointIn(lay.cutBtn, mx, my)) { app->hoverControl = FM_HOVER_CUT; }
	else if (hasClip && pointIn(lay.pasteBtn, mx, my)) { app->hoverControl = FM_HOVER_PASTE; }
	else if (selCount > 0 && pointIn(lay.deleteBtn, mx, my)) { app->hoverControl = FM_HOVER_DELETE; }
	else if (pointIn(lay.viewToggleRect, mx, my))
	{
		int seg = veilUiSegmentedIndexFromX(lay.viewToggleRect.x, lay.viewToggleRect.w, 2, mx);
		app->hoverControl = (seg == 1) ? FM_HOVER_VIEW_GRID : FM_HOVER_VIEW_LIST;
	}
	else if (app->promptKind != FM_PROMPT_NONE && pointIn(lay.promptOkBtn, mx, my)) { app->hoverControl = FM_HOVER_PROMPT_OK; }
	else if (app->promptKind != FM_PROMPT_NONE && pointIn(lay.promptCancelBtn, mx, my)) { app->hoverControl = FM_HOVER_PROMPT_CANCEL; }
	else if (pointIn(lay.sortNameRect, mx, my)) { app->hoverControl = FM_HOVER_SORT_NAME; }
	else if (lay.showSizeCol && pointIn(lay.sortSizeRect, mx, my)) { app->hoverControl = FM_HOVER_SORT_SIZE; }
	else if (lay.showDateCol && pointIn(lay.sortDateRect, mx, my)) { app->hoverControl = FM_HOVER_SORT_DATE; }
	else
	{
		app->hoveredRow = fmHitTestEntry(app, &lay, mx, my);
	}

	VeilCursorKind next = VEIL_CURSOR_DEFAULT;
	if (app->pathInput.dragging || app->filterInput.dragging || app->promptInput.dragging)
	{
		next = VEIL_CURSOR_TEXT;
	}
	else if (pointIn(lay.pathRect, mx, my))
	{
		next = (veilInputCursorKindAt(&app->pathInput, lay.pathRect, mx, my) == 1) ? VEIL_CURSOR_HAND : VEIL_CURSOR_TEXT;
	}
	else if (app->filterVisible && pointIn(lay.filterBarRect, mx, my))
	{
		next = (veilInputCursorKindAt(&app->filterInput, lay.filterBarRect, mx, my) == 1) ? VEIL_CURSOR_HAND : VEIL_CURSOR_TEXT;
	}
	else if (app->promptKind != FM_PROMPT_NONE && app->promptKind != FM_PROMPT_DELETE && pointIn(lay.promptInputRect, mx, my))
	{
		next = (veilInputCursorKindAt(&app->promptInput, lay.promptInputRect, mx, my) == 1) ? VEIL_CURSOR_HAND : VEIL_CURSOR_TEXT;
	}
	else if (app->hoverControl != FM_HOVER_NONE || app->hoveredPlace >= 0 || app->hoveredRow >= 0 || app->hoveredAcRow >= 0)
	{
		next = VEIL_CURSOR_HAND;
	}

	if (next != app->lastCursor)
	{
		app->lastCursor = next;
		veilX11SetWindowCursor(state, app->win, next);
	}
}

void fmHandleLeftClick(VeilState *state, FmApp *app, const XButtonEvent *bev, double mx, double my, double nowSec)
{
	if (app->contextMenu.open)
	{
		int actionId = -1;
		VeilUiMenuMouseResult res = veilUiMenuHandleMouseDown(&app->contextMenu, mx, my, state->config.reducedMotion, &actionId);
		if (res == VEIL_MENU_MOUSE_ACTIVATED && actionId > 0)
		{
			fmExecuteContextMenuAction(state, app, actionId, bev->time);
			return;
		}
		fmUpdateHoverAndCursor(state, app, mx, my);
		fmRender(state, app);
		return;
	}

	FmLayout lay = fmComputeLayout(app);

	if (app->autocomplete.open && app->autocomplete.count > 0 && pointIn(lay.autocompleteRect, mx, my))
	{
		int row = (int)((my - lay.autocompleteRect.y - 4.0) / FM_AC_ROW_H);
		if (row >= 0 && row < app->autocomplete.count && row < 8)
		{
			app->autocomplete.selectedIndex = row;
			char completed[FM_PATH_MAX];
			bool isDir = false;
			if (fmAutocompleteApplySelection(&app->autocomplete, completed, sizeof(completed), &isDir))
			{
				if (isDir)
				{
					fmNavigateToDir(state, app, completed, true);
				}
				else
				{
					veilInputSetText(&app->pathInput, completed);
					fmAutocompleteClose(&app->autocomplete);
				}
				fmRender(state, app);
			}
		}
		return;
	}

	if (pointIn(lay.pathRect, mx, my))
	{
		app->focus = FM_FOCUS_PATH;
		fmSyncInputs(state, app);
		bool cleared = false;
		veilInputMouseDown(&app->pathInput, lay.pathRect, mx, my, (bev->state & ShiftMask) != 0, nowSec, state->config.reducedMotion, &cleared);
		fmAutocompleteUpdate(&app->autocomplete, app->pathInput.text, app->model.showHidden);
		fmRender(state, app);
		return;
	}

	if (app->filterVisible && pointIn(lay.filterBarRect, mx, my))
	{
		app->focus = FM_FOCUS_FILTER;
		fmSyncInputs(state, app);
		bool cleared = false;
		veilInputMouseDown(&app->filterInput, lay.filterBarRect, mx, my, (bev->state & ShiftMask) != 0, nowSec, state->config.reducedMotion, &cleared);
		if (cleared)
		{
			app->model.filterQuery[0] = '\0';
			fmModelApplyFilterAndSort(&app->model);
		}
		fmRender(state, app);
		return;
	}

	if (app->promptKind != FM_PROMPT_NONE && app->promptKind != FM_PROMPT_DELETE && pointIn(lay.promptInputRect, mx, my))
	{
		app->focus = FM_FOCUS_PROMPT;
		fmSyncInputs(state, app);
		bool cleared = false;
		veilInputMouseDown(&app->promptInput, lay.promptInputRect, mx, my, (bev->state & ShiftMask) != 0, nowSec, state->config.reducedMotion, &cleared);
		fmRender(state, app);
		return;
	}

	if (app->focus == FM_FOCUS_PATH)
	{
		fmAutocompleteClose(&app->autocomplete);
	}

	if (app->hoveredPlaceRemove >= 0 && app->hoveredPlaceRemove < app->model.places.count)
	{
		bool added = false;
		if (!fmModelToggleFavourite(&app->model, app->model.places.items[app->hoveredPlaceRemove].path, &added))
		{
			fmSetStatus(app, corbanI18nGetCurrent("Could not update Places."), true);
		}
		fmRender(state, app);
		return;
	}

	if (app->hoveredPlace >= 0 && app->hoveredPlace < app->model.places.count)
	{
		app->mobileShowPlaces = false;
		app->focus = FM_FOCUS_LIST;
		fmSyncInputs(state, app);
		fmNavigateToDir(state, app, app->model.places.items[app->hoveredPlace].path, true);
		return;
	}

	switch (app->hoverControl)
	{
		case FM_HOVER_NAV:
			app->mobileShowPlaces = !app->mobileShowPlaces;
			fmRender(state, app);
			return;
		case FM_HOVER_BACK:
			if (fmModelGoBack(&app->model))
			{
				veilInputSetText(&app->pathInput, app->model.currentDir);
				app->scroll.position = 0.0;
				app->scroll.target = 0.0;
				fmUpdatePreview(app);
				fmRender(state, app);
			}
			return;
		case FM_HOVER_FWD:
			if (fmModelGoForward(&app->model))
			{
				veilInputSetText(&app->pathInput, app->model.currentDir);
				app->scroll.position = 0.0;
				app->scroll.target = 0.0;
				fmUpdatePreview(app);
				fmRender(state, app);
			}
			return;
		case FM_HOVER_UP:
			if (fmModelGoParent(&app->model))
			{
				veilInputSetText(&app->pathInput, app->model.currentDir);
				app->scroll.position = 0.0;
				app->scroll.target = 0.0;
				fmUpdatePreview(app);
				fmRender(state, app);
			}
			return;
		case FM_HOVER_FAV:
		{
			bool added = false;
			if (fmModelToggleFavourite(&app->model, app->model.currentDir, &added))
			{
				fmSetStatus(app, corbanI18nGetCurrent(added ? "Added to Places." : "Removed from Places."), false);
				fmRender(state, app);
			}
			return;
		}
		case FM_HOVER_FILTER_BTN:
			app->filterVisible = !app->filterVisible;
			if (app->filterVisible)
			{
				app->focus = FM_FOCUS_FILTER;
			}
			else
			{
				app->model.filterQuery[0] = '\0';
				veilInputSetText(&app->filterInput, "");
				fmModelApplyFilterAndSort(&app->model);
				app->focus = FM_FOCUS_LIST;
			}
			fmSyncInputs(state, app);
			fmRender(state, app);
			return;
		case FM_HOVER_NEW_FOLDER:
			fmStartPrompt(state, app, FM_PROMPT_MKDIR);
			return;
		case FM_HOVER_RENAME:
			fmStartPrompt(state, app, FM_PROMPT_RENAME);
			return;
		case FM_HOVER_COPY:
			fmClipboardSetFromSelection(&app->model, FM_CLIP_COPY);
			fmSetStatus(app, corbanI18nGetCurrent("Copied to clipboard."), false);
			fmRender(state, app);
			return;
		case FM_HOVER_CUT:
			fmClipboardSetFromSelection(&app->model, FM_CLIP_CUT);
			fmSetStatus(app, corbanI18nGetCurrent("Cut to clipboard."), false);
			fmRender(state, app);
			return;
		case FM_HOVER_PASTE:
		{
			int failed = 0;
			int pasted = fmClipboardPaste(&app->model, &failed);
			if (failed > 0)
			{
				fmSetStatus(app, corbanI18nGetCurrent("Some items could not be pasted."), true);
			}
			else if (pasted > 0)
			{
				fmSetStatus(app, corbanI18nGetCurrent("Pasted items."), false);
			}
			fmRender(state, app);
			return;
		}
		case FM_HOVER_DELETE:
			fmStartPrompt(state, app, FM_PROMPT_DELETE);
			return;
		case FM_HOVER_VIEW_LIST:
			app->model.viewMode = FM_VIEW_LIST;
			fmRender(state, app);
			return;
		case FM_HOVER_VIEW_GRID:
			app->model.viewMode = FM_VIEW_GRID;
			fmRender(state, app);
			return;
		case FM_HOVER_SORT_NAME:
		case FM_HOVER_SORT_SIZE:
		case FM_HOVER_SORT_DATE:
		{
			FmSortField f = (app->hoverControl == FM_HOVER_SORT_SIZE) ? FM_SORT_SIZE : (app->hoverControl == FM_HOVER_SORT_DATE ? FM_SORT_MODIFIED : FM_SORT_NAME);
			if (app->model.sortField == f)
			{
				app->model.sortAscending = !app->model.sortAscending;
			}
			else
			{
				app->model.sortField = f;
				app->model.sortAscending = true;
			}
			fmModelApplyFilterAndSort(&app->model);
			fmRender(state, app);
			return;
		}
		case FM_HOVER_HIDDEN:
			app->model.showHidden = !app->model.showHidden;
			fmModelApplyFilterAndSort(&app->model);
			fmUpdatePreview(app);
			fmRender(state, app);
			return;
		case FM_HOVER_PROMPT_OK:
			fmConfirmPrompt(state, app);
			return;
		case FM_HOVER_PROMPT_CANCEL:
			fmCancelPrompt(state, app);
			return;
		default:
			break;
	}

	int idx = fmHitTestEntry(app, &lay, mx, my);
	app->focus = FM_FOCUS_LIST;
	fmSyncInputs(state, app);
	if (idx >= 0)
	{
		bool ctrl = (bev->state & ControlMask) != 0;
		bool shift = (bev->state & ShiftMask) != 0;
		fmModelToggleSelect(&app->model, idx, shift, ctrl);
		fmUpdatePreview(app);
		if (!ctrl && !shift && app->lastClickIdx == idx && (nowSec - app->lastClickTime) < 0.35)
		{
			app->lastClickIdx = -1;
			fmOpenFocusedOrEntry(state, app, idx);
			return;
		}
		app->lastClickIdx = idx;
		app->lastClickTime = nowSec;
	}
	else if (pointIn(lay.listRect, mx, my))
	{
		fmModelClearSelection(&app->model);
		fmUpdatePreview(app);
	}
	fmRender(state, app);
}
