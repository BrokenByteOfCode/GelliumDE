#include "fileManagerInternal.h"
#include "state/veilState.h"
#include "ui/x11/veilUiInputX11.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum
{
	FM_RIB_BACK = 1,
	FM_RIB_FWD,
	FM_RIB_UP,
	FM_RIB_REFRESH,
	FM_RIB_NEW_FOLDER,
	FM_RIB_RENAME,
	FM_RIB_DELETE,
	FM_RIB_COPY,
	FM_RIB_CUT,
	FM_RIB_PASTE,
	FM_RIB_COPY_PATH,
	FM_RIB_SELECT_ALL,
	FM_RIB_INFO,
	FM_RIB_VIEW_LIST,
	FM_RIB_VIEW_GRID,
	FM_RIB_TOGGLE_INSPECTOR,
	FM_RIB_TOGGLE_HIDDEN,
	FM_RIB_TOGGLE_FILTER,
	FM_RIB_SORT_NAME,
	FM_RIB_SORT_SIZE,
	FM_RIB_SORT_DATE,
	FM_RIB_GO_HOME,
	FM_RIB_TOGGLE_FAV,
	FM_RIB_OPEN_TERMINAL,
	FM_RIB_FOLDER_INFO,
	FM_RIB_OPEN_ITEM
} FmRibbonActionId;

void fmRibbonInit(FmApp *app)
{
	if (app == NULL)
	{
		return;
	}
	veilUiRibbonInit(&app->ribbon, "File Manager");
	veilUiRibbonAddTab(&app->ribbon, "Home");
	veilUiRibbonAddTab(&app->ribbon, "View");
	veilUiRibbonAddTab(&app->ribbon, "Folder");
}

void fmRibbonSync(const VeilState *state, FmApp *app)
{
	(void)state;
	if (app == NULL)
	{
		return;
	}
	bool canBack = fmModelCanGoBack(&app->model);
	bool canFwd = fmModelCanGoForward(&app->model);
	bool canUp = strcmp(app->model.currentDir, "/") != 0;
	int selCount = fmModelSelectedCount(&app->model);
	bool hasClip = app->model.clipboardOp != FM_CLIP_NONE && app->model.clipboardCount > 0;
	bool isFav = fmModelIsFavourite(&app->model, app->model.currentDir);

	veilUiRibbonClearQuick(&app->ribbon);
	veilUiRibbonAddQuick(&app->ribbon, FM_RIB_BACK, VEIL_ICON_ARROW_LEFT, "Back", canBack, false);
	veilUiRibbonAddQuick(&app->ribbon, FM_RIB_FWD, VEIL_ICON_ARROW_RIGHT, "Forward", canFwd, false);
	veilUiRibbonAddQuick(&app->ribbon, FM_RIB_UP, VEIL_ICON_CHEVRON_UP, "Up", canUp, false);
	veilUiRibbonAddQuick(&app->ribbon, FM_RIB_REFRESH, VEIL_ICON_REFRESH, "Refresh", true, false);

	veilUiRibbonClearTabItems(&app->ribbon, 0);
	veilUiRibbonAddItem(&app->ribbon, 0, FM_RIB_NEW_FOLDER, VEIL_ICON_FOLDER_PLUS, "New Folder", true, false, false, false);
	veilUiRibbonAddItem(&app->ribbon, 0, FM_RIB_RENAME, VEIL_ICON_EDIT, "Rename", selCount == 1, false, false, false);
	veilUiRibbonAddItem(&app->ribbon, 0, FM_RIB_DELETE, VEIL_ICON_TRASH, "Delete", selCount > 0, false, true, false);
	veilUiRibbonAddItem(&app->ribbon, 0, FM_RIB_COPY, VEIL_ICON_COPY, "Copy", selCount > 0, false, false, true);
	veilUiRibbonAddItem(&app->ribbon, 0, FM_RIB_CUT, VEIL_ICON_CUT, "Cut", selCount > 0, false, false, false);
	veilUiRibbonAddItem(&app->ribbon, 0, FM_RIB_PASTE, VEIL_ICON_PASTE, "Paste", hasClip, false, false, false);
	veilUiRibbonAddItem(&app->ribbon, 0, FM_RIB_COPY_PATH, VEIL_ICON_LINK, "Copy Path", selCount == 1, false, false, false);
	veilUiRibbonAddItem(&app->ribbon, 0, FM_RIB_SELECT_ALL, VEIL_ICON_SELECT_ALL, "Select All", app->model.visibleCount > 0, false, false, true);
	veilUiRibbonAddItem(&app->ribbon, 0, FM_RIB_INFO, VEIL_ICON_INFO, "Information", true, false, false, false);

	veilUiRibbonClearTabItems(&app->ribbon, 1);
	veilUiRibbonAddItem(&app->ribbon, 1, FM_RIB_VIEW_LIST, VEIL_ICON_LIST, "List", true, app->model.viewMode == FM_VIEW_LIST, false, false);
	veilUiRibbonAddItem(&app->ribbon, 1, FM_RIB_VIEW_GRID, VEIL_ICON_GRID, "Grid", true, app->model.viewMode == FM_VIEW_GRID, false, false);
	veilUiRibbonAddItem(&app->ribbon, 1, FM_RIB_TOGGLE_INSPECTOR, VEIL_ICON_PANEL_RIGHT, "Inspector", true, app->inspectorVisible, false, true);
	veilUiRibbonAddItem(&app->ribbon, 1, FM_RIB_TOGGLE_HIDDEN, VEIL_ICON_EYE, "Show Hidden", true, app->model.showHidden, false, false);
	veilUiRibbonAddItem(&app->ribbon, 1, FM_RIB_TOGGLE_FILTER, VEIL_ICON_SEARCH, "Filter", true, app->filterVisible, false, false);
	VeilIconKind dirIcon = app->model.sortAscending ? VEIL_ICON_SORT_ASC : VEIL_ICON_SORT_DESC;
	veilUiRibbonAddItem(&app->ribbon, 1, FM_RIB_SORT_NAME, app->model.sortField == FM_SORT_NAME ? dirIcon : VEIL_ICON_SORT, "Name", true, app->model.sortField == FM_SORT_NAME, false, true);
	veilUiRibbonAddItem(&app->ribbon, 1, FM_RIB_SORT_SIZE, app->model.sortField == FM_SORT_SIZE ? dirIcon : VEIL_ICON_SORT, "Size", true, app->model.sortField == FM_SORT_SIZE, false, false);
	veilUiRibbonAddItem(&app->ribbon, 1, FM_RIB_SORT_DATE, app->model.sortField == FM_SORT_MODIFIED ? dirIcon : VEIL_ICON_SORT, "Modified", true, app->model.sortField == FM_SORT_MODIFIED, false, false);

	veilUiRibbonClearTabItems(&app->ribbon, 2);
	veilUiRibbonAddItem(&app->ribbon, 2, FM_RIB_GO_HOME, VEIL_ICON_HOME, "Home", true, false, false, false);
	veilUiRibbonAddItem(&app->ribbon, 2, FM_RIB_TOGGLE_FAV, isFav ? VEIL_ICON_STAR_FILLED : VEIL_ICON_STAR, "Places", true, isFav, false, false);
	veilUiRibbonAddItem(&app->ribbon, 2, FM_RIB_OPEN_TERMINAL, VEIL_ICON_TERMINAL, "Terminal", true, false, false, true);
	veilUiRibbonAddItem(&app->ribbon, 2, FM_RIB_FOLDER_INFO, VEIL_ICON_INFO, "Folder Info", true, false, false, false);
	veilUiRibbonAddItem(&app->ribbon, 2, FM_RIB_REFRESH, VEIL_ICON_REFRESH, "Refresh", true, false, false, false);
}

static void toggleSort(FmApp *app, FmSortField field)
{
	if (app->model.sortField == field)
	{
		app->model.sortAscending = !app->model.sortAscending;
	}
	else
	{
		app->model.sortField = field;
		app->model.sortAscending = true;
	}
	fmModelApplyFilterAndSort(&app->model);
	fmRequestRedraw(app);
}

void fmRibbonExecuteAction(VeilState *state, FmApp *app, int actionId, Time evTime)
{
	switch ((FmRibbonActionId)actionId)
	{
		case FM_RIB_BACK:
			if (fmModelGoBack(&app->model))
			{
				veilInputSetText(&app->pathInput, app->model.currentDir);
				app->scroll.position = 0.0;
				app->scroll.target = 0.0;
				fmUpdatePreview(app);
				fmRequestRedraw(app);
			}
			break;
		case FM_RIB_FWD:
			if (fmModelGoForward(&app->model))
			{
				veilInputSetText(&app->pathInput, app->model.currentDir);
				app->scroll.position = 0.0;
				app->scroll.target = 0.0;
				fmUpdatePreview(app);
				fmRequestRedraw(app);
			}
			break;
		case FM_RIB_UP:
			if (fmModelGoParent(&app->model))
			{
				veilInputSetText(&app->pathInput, app->model.currentDir);
				app->scroll.position = 0.0;
				app->scroll.target = 0.0;
				fmUpdatePreview(app);
				fmRequestRedraw(app);
			}
			break;
		case FM_RIB_REFRESH:
			fmModelRefresh(&app->model);
			fmUpdatePreview(app);
			fmSetStatus(app, corbanI18nGetCurrent("Folder refreshed."), false);
			fmRequestRedraw(app);
			break;
		case FM_RIB_NEW_FOLDER:
			fmStartPrompt(state, app, FM_PROMPT_MKDIR);
			break;
		case FM_RIB_RENAME:
			fmStartPrompt(state, app, FM_PROMPT_RENAME);
			break;
		case FM_RIB_DELETE:
			fmStartPrompt(state, app, FM_PROMPT_DELETE);
			break;
		case FM_RIB_COPY:
			fmClipboardSetFromSelection(&app->model, FM_CLIP_COPY);
			fmSetStatus(app, corbanI18nGetCurrent("Copied to clipboard."), false);
			fmRequestRedraw(app);
			break;
		case FM_RIB_CUT:
			fmClipboardSetFromSelection(&app->model, FM_CLIP_CUT);
			fmSetStatus(app, corbanI18nGetCurrent("Cut to clipboard."), false);
			fmRequestRedraw(app);
			break;
		case FM_RIB_PASTE:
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
			fmRequestRedraw(app);
			break;
		}
		case FM_RIB_COPY_PATH:
		{
			const FmEntry *focused = fmModelFocusedEntry(&app->model);
			const char *p = focused != NULL ? focused->fullPath : app->model.currentDir;
			veilInputX11SetClipboard(state->display, app->win, p, evTime);
			fmSetStatus(app, corbanI18nGetCurrent("Copied path to clipboard."), false);
			fmRequestRedraw(app);
			break;
		}
		case FM_RIB_SELECT_ALL:
			fmModelSelectAll(&app->model);
			fmRequestRedraw(app);
			break;
		case FM_RIB_INFO:
			fmInfoModalOpenForSelection(state, app);
			break;
		case FM_RIB_FOLDER_INFO:
			fmInfoModalOpenForPath(state, app, app->model.currentDir);
			break;
		case FM_RIB_VIEW_LIST:
			app->model.viewMode = FM_VIEW_LIST;
			fmRequestRedraw(app);
			break;
		case FM_RIB_VIEW_GRID:
			app->model.viewMode = FM_VIEW_GRID;
			fmRequestRedraw(app);
			break;
		case FM_RIB_TOGGLE_INSPECTOR:
			app->inspectorVisible = !app->inspectorVisible;
			fmRequestRedraw(app);
			break;
		case FM_RIB_TOGGLE_HIDDEN:
			app->model.showHidden = !app->model.showHidden;
			fmModelApplyFilterAndSort(&app->model);
			fmUpdatePreview(app);
			fmRequestRedraw(app);
			break;
		case FM_RIB_TOGGLE_FILTER:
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
			fmRequestRedraw(app);
			break;
		case FM_RIB_SORT_NAME:
			toggleSort(app, FM_SORT_NAME);
			break;
		case FM_RIB_SORT_SIZE:
			toggleSort(app, FM_SORT_SIZE);
			break;
		case FM_RIB_SORT_DATE:
			toggleSort(app, FM_SORT_MODIFIED);
			break;
		case FM_RIB_GO_HOME:
		{
			const char *home = getenv("HOME");
			fmNavigateToDir(state, app, (home != NULL && home[0] != '\0') ? home : "/", true);
			break;
		}
		case FM_RIB_TOGGLE_FAV:
		{
			bool added = false;
			if (fmModelToggleFavourite(&app->model, app->model.currentDir, &added))
			{
				fmSetStatus(app, corbanI18nGetCurrent(added ? "Added to Places." : "Removed from Places."), false);
				fmRequestRedraw(app);
			}
			break;
		}
		case FM_RIB_OPEN_TERMINAL:
			if (!fmOpenTerminalInDir(state, app->model.currentDir))
			{
				fmSetStatus(app, corbanI18nGetCurrent("No terminal emulator found."), true);
				fmRequestRedraw(app);
			}
			break;
		case FM_RIB_OPEN_ITEM:
			if (app->model.focusedVisibleIndex >= 0)
			{
				fmOpenFocusedOrEntry(state, app, app->model.focusedVisibleIndex);
			}
			break;
	}
}

int fmBuildInspectorActions(const FmApp *app, VeilUiInspectorAction *out, int maxCount)
{
	if (app == NULL || out == NULL || maxCount <= 0)
	{
		return 0;
	}
	int selCount = fmModelSelectedCount(&app->model);
	const FmEntry *focused = fmModelFocusedEntry(&app->model);
	int n = 0;

	if (selCount == 1 && focused != NULL)
	{
		out[n++] = (VeilUiInspectorAction){ FM_RIB_OPEN_ITEM, focused->isDir ? VEIL_ICON_FOLDER : VEIL_ICON_ARROW_RIGHT, "Open", true, false, false };
		out[n++] = (VeilUiInspectorAction){ FM_RIB_INFO, VEIL_ICON_INFO, "Information", true, false, false };
		out[n++] = (VeilUiInspectorAction){ FM_RIB_RENAME, VEIL_ICON_EDIT, "Rename", true, false, false };
		out[n++] = (VeilUiInspectorAction){ FM_RIB_COPY, VEIL_ICON_COPY, "Copy", true, false, false };
		out[n++] = (VeilUiInspectorAction){ FM_RIB_COPY_PATH, VEIL_ICON_LINK, "Copy Path", true, false, false };
		out[n++] = (VeilUiInspectorAction){ FM_RIB_DELETE, VEIL_ICON_TRASH, "Delete", true, false, true };
		return n;
	}
	if (selCount > 1)
	{
		out[n++] = (VeilUiInspectorAction){ FM_RIB_INFO, VEIL_ICON_INFO, "Information", true, false, false };
		out[n++] = (VeilUiInspectorAction){ FM_RIB_COPY, VEIL_ICON_COPY, "Copy", true, false, false };
		out[n++] = (VeilUiInspectorAction){ FM_RIB_CUT, VEIL_ICON_CUT, "Cut", true, false, false };
		out[n++] = (VeilUiInspectorAction){ FM_RIB_DELETE, VEIL_ICON_TRASH, "Delete", true, false, true };
		return n;
	}

	bool isFav = fmModelIsFavourite(&app->model, app->model.currentDir);
	out[n++] = (VeilUiInspectorAction){ FM_RIB_NEW_FOLDER, VEIL_ICON_FOLDER_PLUS, "New Folder", true, false, false };
	out[n++] = (VeilUiInspectorAction){ FM_RIB_FOLDER_INFO, VEIL_ICON_INFO, "Information", true, false, false };
	out[n++] = (VeilUiInspectorAction){ FM_RIB_OPEN_TERMINAL, VEIL_ICON_TERMINAL, "Open Terminal Here", true, false, false };
	out[n++] = (VeilUiInspectorAction){ FM_RIB_REFRESH, VEIL_ICON_REFRESH, "Refresh", true, false, false };
	out[n++] = (VeilUiInspectorAction){ FM_RIB_TOGGLE_FAV, isFav ? VEIL_ICON_STAR_FILLED : VEIL_ICON_STAR, "Toggle Favourite", true, isFav, false };
	return n;
}

void fmExecuteInspectorAction(VeilState *state, FmApp *app, int actionId, Time evTime)
{
	fmRibbonExecuteAction(state, app, actionId, evTime);
}
