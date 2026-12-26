#include "canOpenerInternal.h"
#include "state/veilState.h"
#include "ui/x11/veilUiInputX11.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

typedef enum
{
	CO_CTX_OPEN = 1,
	CO_CTX_SELECT_DIR,
	CO_CTX_COPY_PATH,
	CO_CTX_NEW_FOLDER,
	CO_CTX_TOGGLE_HIDDEN,
	CO_CTX_REFRESH,
	CO_CTX_FILTER_BASE = 100
} CanOpenerContextAction;

void canOpenerOpenContextMenuAt(VeilState *state, CanOpenerApp *app, double mx, double my, bool fromKeyboard)
{
	CanOpenerLayout lay = canOpenerComputeLayout(app);
	int idx = -1;
	double anchorX = mx;
	double anchorY = my;

	if (fromKeyboard)
	{
		idx = app->model.focusedIndex;
		if (idx >= 0 && idx < app->model.entryCount)
		{
			anchorX = lay.listRect.x + 120.0;
			anchorY = lay.listRect.y + 2.0 + (double)idx * CO_ROW_H - app->scroll.position + CO_ROW_H * 0.8;
		}
		else
		{
			anchorX = lay.listRect.x + 24.0;
			anchorY = lay.listRect.y + 24.0;
		}
	}
	else
	{
		if (!veilUiRectContains(lay.listRect, mx, my))
		{
			return;
		}
		double ly = (my - lay.listRect.y - 2.0) + app->scroll.position;
		int hit = (int)floor(ly / CO_ROW_H);
		if (hit >= 0 && hit < app->model.entryCount)
		{
			idx = hit;
		}
	}

	app->focus = CO_FOCUS_LIST;
	canOpenerSyncInputs(state, app);
	veilUiMenuClear(&app->contextMenu);

	if (idx >= 0 && idx < app->model.entryCount)
	{
		if (!app->model.entries[idx].selected)
		{
			canOpenerModelSelectOnly(&app->model, idx);
			canOpenerUpdatePreview(app);
			if (app->model.mode == CAN_OPENER_MODE_SAVE && !app->model.entries[idx].isDir)
			{
				veilInputSetText(&app->nameInput, app->model.entries[idx].name);
			}
		}
		else
		{
			app->model.focusedIndex = idx;
		}

		const CanOpenerEntry *target = &app->model.entries[idx];
		snprintf(app->contextTargetPath, sizeof(app->contextTargetPath), "%s", target->fullPath);
		app->contextTargetIsDir = target->isDir;

		if (target->isDir)
		{
			veilUiMenuAddItemWithIcon(&app->contextMenu, CO_CTX_OPEN, "Open", "Enter", VEIL_ICON_FOLDER, true, true, false, VEIL_MENU_STYLE_DEFAULT);
			if (app->model.mode == CAN_OPENER_MODE_DIR)
			{
				veilUiMenuAddItemWithIcon(&app->contextMenu, CO_CTX_SELECT_DIR, "Select Folder", NULL, VEIL_ICON_CHECK, true, true, false, VEIL_MENU_STYLE_ACCENT);
			}
		}
		else
		{
			const char *actLabel = (app->model.mode == CAN_OPENER_MODE_SAVE) ? "Select" : "Open";
			veilUiMenuAddItemWithIcon(&app->contextMenu, CO_CTX_OPEN, actLabel, "Enter", VEIL_ICON_CHECK, true, true, false, VEIL_MENU_STYLE_ACCENT);
		}
		veilUiMenuAddSeparator(&app->contextMenu);
		veilUiMenuAddItemWithIcon(&app->contextMenu, CO_CTX_COPY_PATH, "Copy Path", NULL, VEIL_ICON_COPY, true, true, false, VEIL_MENU_STYLE_DEFAULT);
		veilUiMenuAddItemWithIcon(&app->contextMenu, CO_CTX_TOGGLE_HIDDEN, "Toggle Hidden Files", "Ctrl+H", VEIL_ICON_EYE, true, true, app->model.showHidden, VEIL_MENU_STYLE_DEFAULT);
		veilUiMenuAddItemWithIcon(&app->contextMenu, CO_CTX_REFRESH, "Refresh", "F5", VEIL_ICON_REFRESH, true, true, false, VEIL_MENU_STYLE_DEFAULT);
	}
	else
	{
		snprintf(app->contextTargetPath, sizeof(app->contextTargetPath), "%s", app->model.currentDir);
		app->contextTargetIsDir = true;

		if (app->model.mode == CAN_OPENER_MODE_SAVE || app->model.mode == CAN_OPENER_MODE_DIR)
		{
			veilUiMenuAddItemWithIcon(&app->contextMenu, CO_CTX_NEW_FOLDER, "New Folder", NULL, VEIL_ICON_PLUS, true, true, false, VEIL_MENU_STYLE_DEFAULT);
			veilUiMenuAddSeparator(&app->contextMenu);
		}
		veilUiMenuAddItemWithIcon(&app->contextMenu, CO_CTX_TOGGLE_HIDDEN, "Toggle Hidden Files", "Ctrl+H", VEIL_ICON_EYE, true, true, app->model.showHidden, VEIL_MENU_STYLE_DEFAULT);
		veilUiMenuAddItemWithIcon(&app->contextMenu, CO_CTX_REFRESH, "Refresh", "F5", VEIL_ICON_REFRESH, true, true, false, VEIL_MENU_STYLE_DEFAULT);
	}

	veilUiMenuOpen(&app->contextMenu, NULL, &state->tokens, anchorX, anchorY, (double)app->winW, (double)app->winH, state->config.reducedMotion);
	canOpenerRender(state, app);
}

void canOpenerOpenFilterMenu(VeilState *state, CanOpenerApp *app)
{
	if (app->model.filterCount <= 1)
	{
		return;
	}
	CanOpenerLayout lay = canOpenerComputeLayout(app);
	if (lay.filterBtn.w <= 24.0)
	{
		return;
	}
	veilUiMenuClear(&app->contextMenu);
	for (int i = 0; i < app->model.filterCount; i++)
	{
		bool checked = (i == app->model.activeFilter);
		veilUiMenuAddItemWithIcon(&app->contextMenu, CO_CTX_FILTER_BASE + i, app->model.filters[i].label, NULL, VEIL_ICON_CHECK, true, true, checked, checked ? VEIL_MENU_STYLE_ACCENT : VEIL_MENU_STYLE_DEFAULT);
	}
	veilUiMenuOpen(&app->contextMenu, NULL, &state->tokens, lay.filterBtn.x, lay.filterBtn.y - 4.0, (double)app->winW, (double)app->winH, state->config.reducedMotion);
	canOpenerRender(state, app);
}

void canOpenerExecuteContextMenuAction(VeilState *state, CanOpenerApp *app, int actionId, Time evTime)
{
	if (actionId >= CO_CTX_FILTER_BASE && actionId < CO_CTX_FILTER_BASE + app->model.filterCount)
	{
		canOpenerModelSetActiveFilter(&app->model, actionId - CO_CTX_FILTER_BASE);
		canOpenerNavigateToDir(state, app, app->model.currentDir);
		return;
	}
	switch ((CanOpenerContextAction)actionId)
	{
		case CO_CTX_OPEN:
			if (app->contextTargetIsDir)
			{
				char nextDir[CAN_OPENER_PATH_MAX];
				snprintf(nextDir, sizeof(nextDir), "%s", app->contextTargetPath);
				canOpenerNavigateToDir(state, app, nextDir);
			}
			else if (app->model.mode == CAN_OPENER_MODE_SAVE)
			{
				const char *base = strrchr(app->contextTargetPath, '/');
				base = (base != NULL) ? base + 1 : app->contextTargetPath;
				veilInputSetText(&app->nameInput, base);
				app->focus = CO_FOCUS_NAME;
				canOpenerSyncInputs(state, app);
				canOpenerRender(state, app);
			}
			else
			{
				canOpenerConfirm(app);
				canOpenerRender(state, app);
			}
			break;
		case CO_CTX_SELECT_DIR:
			canOpenerConfirm(app);
			canOpenerRender(state, app);
			break;
		case CO_CTX_COPY_PATH:
			veilInputX11SetClipboard(state->display, app->win, app->contextTargetPath, evTime);
			canOpenerSetStatus(app, corbanI18nGetCurrent("Copied path to clipboard."), false);
			canOpenerRender(state, app);
			break;
		case CO_CTX_NEW_FOLDER:
			canOpenerStartNewFolder(state, app);
			break;
		case CO_CTX_TOGGLE_HIDDEN:
			app->model.showHidden = !app->model.showHidden;
			canOpenerNavigateToDir(state, app, app->model.currentDir);
			break;
		case CO_CTX_REFRESH:
			canOpenerNavigateToDir(state, app, app->model.currentDir);
			canOpenerSetStatus(app, corbanI18nGetCurrent("Folder refreshed."), false);
			canOpenerRender(state, app);
			break;
		default:
			break;
	}
}
