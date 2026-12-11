#include "fileManagerInternal.h"
#include "utils/veilExec.h"

#include <stdio.h>
#include <string.h>

static bool pointIn(VeilRect r, double mx, double my)
{
	return r.w > 0.0 && r.h > 0.0 && mx >= r.x && mx <= r.x + r.w && my >= r.y && my <= r.y + r.h;
}

static void setStatus(FmApp *app, const char *msg, bool isError)
{
	if (msg == NULL)
	{
		app->statusMessage[0] = '\0';
		app->statusIsError = false;
		return;
	}
	snprintf(app->statusMessage, sizeof(app->statusMessage), "%s", msg);
	app->statusIsError = isError;
}

void fmUpdatePreview(FmApp *app)
{
	if (app == NULL)
	{
		return;
	}
	const char *targetPath = "";
	const FmEntry *focused = fmModelFocusedEntry(&app->model);
	if (focused != NULL && !focused->isDir && fmIsImageFile(focused->name))
	{
		targetPath = focused->fullPath;
	}
	if (strcmp(app->previewPath, targetPath) == 0)
	{
		return;
	}
	if (app->previewImg != NULL)
	{
		veilImageDestroy(app->previewImg);
		app->previewImg = NULL;
	}
	snprintf(app->previewPath, sizeof(app->previewPath), "%s", targetPath);
	if (targetPath[0] != '\0')
	{
		app->previewImg = veilImageLoadFile(targetPath);
	}
}

void fmOpenFocusedOrEntry(VeilState *state, FmApp *app, int visibleIdx)
{
	if (visibleIdx < 0 || visibleIdx >= app->model.visibleCount)
	{
		return;
	}
	const FmEntry *e = &app->model.entries[app->model.visibleIndices[visibleIdx]];
	if (e->isDir)
	{
		char nextDir[FM_PATH_MAX];
		snprintf(nextDir, sizeof(nextDir), "%s", e->fullPath);
		fmNavigateToDir(state, app, nextDir, true);
		return;
	}
	char pathCopy[FM_PATH_MAX];
	snprintf(pathCopy, sizeof(pathCopy), "%s", e->fullPath);
	char *const argv[3] = { "xdg-open", pathCopy, NULL };
	veilExecSpawnArgv(argv);
}

void fmStartPrompt(VeilState *state, FmApp *app, FmPromptKind kind)
{
	if (kind == FM_PROMPT_RENAME)
	{
		if (fmModelSelectedCount(&app->model) != 1)
		{
			return;
		}
		const FmEntry *focused = fmModelFocusedEntry(&app->model);
		if (focused == NULL)
		{
			return;
		}
		snprintf(app->promptTargetPath, sizeof(app->promptTargetPath), "%s", focused->fullPath);
		veilInputSetText(&app->promptInput, focused->name);
		snprintf(app->promptInput.placeholder, sizeof(app->promptInput.placeholder), "%s", corbanI18nGetCurrent("New name..."));
	}
	else if (kind == FM_PROMPT_MKDIR)
	{
		app->promptTargetPath[0] = '\0';
		veilInputSetText(&app->promptInput, "");
		snprintf(app->promptInput.placeholder, sizeof(app->promptInput.placeholder), "%s", corbanI18nGetCurrent("New folder name..."));
	}
	else if (kind == FM_PROMPT_DELETE)
	{
		if (fmModelSelectedCount(&app->model) == 0)
		{
			return;
		}
		app->promptTargetPath[0] = '\0';
		app->deleteFocusBtn = 0;
	}
	app->promptKind = kind;
	app->focus = FM_FOCUS_PROMPT;
	fmSyncInputs(state, app);
	fmRender(state, app);
}

void fmCancelPrompt(VeilState *state, FmApp *app)
{
	app->promptKind = FM_PROMPT_NONE;
	app->promptTargetPath[0] = '\0';
	app->focus = FM_FOCUS_LIST;
	fmSyncInputs(state, app);
	fmRender(state, app);
}

void fmConfirmPrompt(VeilState *state, FmApp *app)
{
	if (app->promptKind == FM_PROMPT_MKDIR)
	{
		char created[FM_PATH_MAX];
		if (!fmCreateDir(app->model.currentDir, app->promptInput.text, created, sizeof(created)))
		{
			setStatus(app, corbanI18nGetCurrent("Could not create folder."), true);
			fmRender(state, app);
			return;
		}
		setStatus(app, NULL, false);
		fmModelRefresh(&app->model);
	}
	else if (app->promptKind == FM_PROMPT_RENAME)
	{
		char renamed[FM_PATH_MAX];
		if (!fmRenameEntry(app->promptTargetPath, app->promptInput.text, renamed, sizeof(renamed)))
		{
			setStatus(app, corbanI18nGetCurrent("Could not rename item."), true);
			fmRender(state, app);
			return;
		}
		setStatus(app, NULL, false);
		fmModelRefresh(&app->model);
	}
	else if (app->promptKind == FM_PROMPT_DELETE)
	{
		int failed = 0;
		for (int v = 0; v < app->model.visibleCount; v++)
		{
			const FmEntry *e = &app->model.entries[app->model.visibleIndices[v]];
			if (e->selected && !fmDeletePath(e->fullPath))
			{
				failed++;
			}
		}
		fmModelRefresh(&app->model);
		fmUpdatePreview(app);
		if (failed > 0)
		{
			setStatus(app, corbanI18nGetCurrent("Some items could not be deleted."), true);
		}
		else
		{
			setStatus(app, NULL, false);
		}
	}
	fmCancelPrompt(state, app);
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

	int selCount = fmModelSelectedCount(&app->model);
	bool hasClip = app->model.clipboardOp != FM_CLIP_NONE && app->model.clipboardCount > 0;
	bool canBack = fmModelCanGoBack(&app->model);
	bool canFwd = fmModelCanGoForward(&app->model);
	bool canUp = strcmp(app->model.currentDir, "/") != 0;

	bool placesOpen = !lay.mobile || app->mobileShowPlaces;
	if (placesOpen && mx < lay.sidebarW && my < (double)app->winH - lay.footerH)
	{
		if (lay.mobile && pointIn(lay.navBtn, mx, my))
		{
			app->hoverControl = FM_HOVER_NAV;
		}
		else if (pointIn(lay.hiddenRect, mx, my))
		{
			app->hoverControl = FM_HOVER_HIDDEN;
		}
		else
		{
			double placesTop = lay.mobile ? 58.0 : 44.0;
			double maxPlacesH = lay.hiddenRect.y - placesTop - 8.0;
			int maxVisiblePlaces = (int)(maxPlacesH / 34.0);
			int count = app->model.places.count < maxVisiblePlaces ? app->model.places.count : maxVisiblePlaces;
			int idx = (int)((my - placesTop) / 34.0);
			if (idx >= 0 && idx < count && my >= placesTop && my < placesTop + (double)count * 34.0)
			{
				app->hoveredPlace = idx;
				double py = placesTop + (double)idx * 34.0;
				if (!app->model.places.items[idx].isSystem && mx >= lay.sidebarW - 36.0 && mx <= lay.sidebarW - 14.0 && my >= py + 4.0 && my <= py + 24.0)
				{
					app->hoveredPlaceRemove = idx;
				}
			}
		}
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
			setStatus(app, corbanI18nGetCurrent("Could not update Places."), true);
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
				setStatus(app, corbanI18nGetCurrent(added ? "Added to Places." : "Removed from Places."), false);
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
			setStatus(app, corbanI18nGetCurrent("Copied to clipboard."), false);
			fmRender(state, app);
			return;
		case FM_HOVER_CUT:
			fmClipboardSetFromSelection(&app->model, FM_CLIP_CUT);
			setStatus(app, corbanI18nGetCurrent("Cut to clipboard."), false);
			fmRender(state, app);
			return;
		case FM_HOVER_PASTE:
		{
			int failed = 0;
			int pasted = fmClipboardPaste(&app->model, &failed);
			if (failed > 0)
			{
				setStatus(app, corbanI18nGetCurrent("Some items could not be pasted."), true);
			}
			else if (pasted > 0)
			{
				setStatus(app, corbanI18nGetCurrent("Pasted items."), false);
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
