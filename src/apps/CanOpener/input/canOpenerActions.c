#include "canOpenerInternal.h"
#include "state/veilState.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

void canOpenerSetStatus(CanOpenerApp *app, const char *msg, bool isError)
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

void canOpenerSyncInputs(VeilState *state, CanOpenerApp *app)
{
	double nowSec = veilAnimNowSec();
	veilInputSetFocus(&app->pathInput, app->focus == CO_FOCUS_PATH, nowSec, state->config.reducedMotion);
	veilInputSetFocus(&app->nameInput, app->focus == CO_FOCUS_NAME, nowSec, state->config.reducedMotion);
	veilInputSetFocus(&app->newFolderInput, app->focus == CO_FOCUS_NEW_FOLDER && app->newFolderOpen, nowSec, state->config.reducedMotion);
}

void canOpenerNavigateToDir(VeilState *state, CanOpenerApp *app, const char *path)
{
	veilUiMenuClose(&app->contextMenu, state->config.reducedMotion);
	if (!canOpenerModelLoadDir(&app->model, path))
	{
		char msg[160];
		snprintf(msg, sizeof(msg), corbanI18nGetCurrent("Cannot open folder: %s"), path);
		canOpenerSetStatus(app, msg, true);
		canOpenerRender(state, app);
		return;
	}
	canOpenerSetStatus(app, NULL, false);
	veilInputSetText(&app->pathInput, app->model.currentDir);
	veilScrollSetBounds(&app->scroll, 0.0);
	app->scroll.position = 0.0;
	app->scroll.target = 0.0;
	app->hoveredRow = -1;
	canOpenerUpdatePreview(app);
	canOpenerRender(state, app);
}

void canOpenerConfirm(CanOpenerApp *app)
{
	if (app->model.mode == CAN_OPENER_MODE_SAVE)
	{
		if (!canOpenerValidateSaveName(app->nameInput.text))
		{
			canOpenerSetStatus(app, corbanI18nGetCurrent("Enter a valid filename without '/'."), true);
			return;
		}
		app->accepted = true;
		app->running = false;
		return;
	}

	if (app->model.mode == CAN_OPENER_MODE_DIR)
	{
		app->accepted = true;
		app->running = false;
		return;
	}

	int selIdx = -1;
	int selCount = 0;
	for (int i = 0; i < app->model.entryCount; i++)
	{
		if (app->model.entries[i].selected)
		{
			selIdx = i;
			selCount++;
		}
	}
	if (selCount == 1 && selIdx >= 0 && app->model.entries[selIdx].isDir)
	{
		return;
	}
	if (selCount > 0)
	{
		app->accepted = true;
		app->running = false;
	}
}

void canOpenerStartNewFolder(VeilState *state, CanOpenerApp *app)
{
	app->newFolderOpen = true;
	app->hoveredNewFolderBtn = -1;
	veilInputSetText(&app->newFolderInput, "");
	app->focus = CO_FOCUS_NEW_FOLDER;
	canOpenerSyncInputs(state, app);
	if (state->config.reducedMotion)
	{
		app->newFolderSlide.value = 1.0;
		app->newFolderSlide.target = 1.0;
		app->newFolderSlide.velocity = 0.0;
	}
	canOpenerRender(state, app);
}

void canOpenerCancelNewFolder(VeilState *state, CanOpenerApp *app)
{
	app->newFolderOpen = false;
	app->hoveredNewFolderBtn = -1;
	app->focus = (app->model.mode == CAN_OPENER_MODE_SAVE) ? CO_FOCUS_NAME : CO_FOCUS_LIST;
	canOpenerSyncInputs(state, app);
	if (state->config.reducedMotion)
	{
		app->newFolderSlide.value = 0.0;
		app->newFolderSlide.target = 0.0;
		app->newFolderSlide.velocity = 0.0;
	}
	canOpenerRender(state, app);
}

void canOpenerConfirmNewFolder(VeilState *state, CanOpenerApp *app)
{
	char createdPath[CAN_OPENER_PATH_MAX];
	if (!canOpenerCreateDir(app->model.currentDir, app->newFolderInput.text, createdPath, sizeof(createdPath)))
	{
		canOpenerSetStatus(app, corbanI18nGetCurrent("Could not create folder."), true);
		canOpenerRender(state, app);
		return;
	}
	app->newFolderOpen = false;
	app->hoveredNewFolderBtn = -1;
	app->focus = CO_FOCUS_LIST;
	canOpenerSyncInputs(state, app);
	canOpenerNavigateToDir(state, app, createdPath);
}

void canOpenerUpdateHoverAndCursor(VeilState *state, CanOpenerApp *app, double mx, double my)
{
	CanOpenerLayout lay = canOpenerComputeLayout(app);

	if (app->contextMenu.open)
	{
		bool menuHoverChanged = veilUiMenuMoveHover(&app->contextMenu, mx, my);
		VeilCursorKind next = (veilUiMenuHitTest(&app->contextMenu, mx, my) >= 0) ? VEIL_CURSOR_HAND : VEIL_CURSOR_DEFAULT;
		if (next != app->lastCursor)
		{
			app->lastCursor = next;
			veilX11SetWindowCursor(state, app->win, next);
		}
		if (menuHoverChanged)
		{
			canOpenerRender(state, app);
		}
		return;
	}

	int prevPlace = app->hoveredPlace;
	int prevRow = app->hoveredRow;
	int prevBtn = app->hoveredBtn;
	int prevNfBtn = app->hoveredNewFolderBtn;
	bool prevFilter = app->hoveredFilter;
	bool prevHid = app->hoveredHidden;
	bool prevUp = app->hoveredUp;
	bool prevNav = app->hoveredNavBtn;

	app->hoveredPlace = -1;
	app->hoveredRow = -1;
	app->hoveredBtn = -1;
	app->hoveredNewFolderBtn = -1;
	app->hoveredFilter = false;
	app->hoveredHidden = false;
	app->hoveredUp = false;
	app->hoveredNavBtn = false;

	int placeIdx = -1;
	VeilUiPlacesHitKind railHit = veilUiPlacesRailHitTest(
		lay.sidebarW,
		lay.footerH,
		lay.mobile,
		app->mobileShowPlaces,
		lay.navBtn,
		lay.hiddenRect,
		&app->model.placesList,
		false,
		mx,
		my,
		&placeIdx
	);
	if (railHit == VEIL_PLACES_HIT_NAV)
	{
		app->hoveredNavBtn = true;
	}
	else if (railHit == VEIL_PLACES_HIT_HIDDEN)
	{
		app->hoveredHidden = true;
	}
	else if (railHit == VEIL_PLACES_HIT_PLACE)
	{
		app->hoveredPlace = placeIdx;
	}
	else
	{
		app->hoveredNavBtn = lay.mobile && veilUiRectContains(lay.navBtn, mx, my);
		app->hoveredUp = veilUiRectContains(lay.upBtn, mx, my);
		if (app->newFolderOpen)
		{
			if (veilUiRectContains(lay.newFolderOkBtn, mx, my))
			{
				app->hoveredNewFolderBtn = 0;
			}
			else if (veilUiRectContains(lay.newFolderCancelBtn, mx, my))
			{
				app->hoveredNewFolderBtn = 1;
			}
		}
		if (veilUiRectContains(lay.listRect, mx, my))
		{
			double ly = (my - lay.listRect.y - 2.0) + app->scroll.position;
			int idx = (int)floor(ly / CO_ROW_H);
			if (idx >= 0 && idx < app->model.entryCount)
			{
				app->hoveredRow = idx;
			}
		}
		if (lay.filterBtn.w > 24.0 && app->model.filterCount > 1 && veilUiRectContains(lay.filterBtn, mx, my))
		{
			app->hoveredFilter = true;
		}
		if (veilUiRectContains(lay.cancelBtn, mx, my))
		{
			app->hoveredBtn = 0;
		}
		else if (veilUiRectContains(lay.acceptBtn, mx, my))
		{
			app->hoveredBtn = 1;
		}
	}

	bool changed = veilInputMouseMove(&app->pathInput, lay.pathRect, mx, my);
	if (app->model.mode == CAN_OPENER_MODE_SAVE)
	{
		changed |= veilInputMouseMove(&app->nameInput, lay.nameRect, mx, my);
	}
	if (app->newFolderOpen)
	{
		changed |= veilInputMouseMove(&app->newFolderInput, lay.newFolderInputRect, mx, my);
	}
	if (changed || prevPlace != app->hoveredPlace || prevRow != app->hoveredRow ||
		prevBtn != app->hoveredBtn || prevNfBtn != app->hoveredNewFolderBtn || prevFilter != app->hoveredFilter ||
		prevHid != app->hoveredHidden || prevUp != app->hoveredUp || prevNav != app->hoveredNavBtn)
	{
		canOpenerRender(state, app);
	}

	VeilCursorKind next = VEIL_CURSOR_DEFAULT;
	if (app->pathInput.dragging || app->nameInput.dragging || app->newFolderInput.dragging)
	{
		next = VEIL_CURSOR_TEXT;
	}
	else if (veilUiRectContains(lay.pathRect, mx, my))
	{
		next = (veilInputCursorKindAt(&app->pathInput, lay.pathRect, mx, my) == 1) ? VEIL_CURSOR_HAND : VEIL_CURSOR_TEXT;
	}
	else if (app->model.mode == CAN_OPENER_MODE_SAVE && veilUiRectContains(lay.nameRect, mx, my))
	{
		next = (veilInputCursorKindAt(&app->nameInput, lay.nameRect, mx, my) == 1) ? VEIL_CURSOR_HAND : VEIL_CURSOR_TEXT;
	}
	else if (app->newFolderOpen && veilUiRectContains(lay.newFolderInputRect, mx, my))
	{
		next = (veilInputCursorKindAt(&app->newFolderInput, lay.newFolderInputRect, mx, my) == 1) ? VEIL_CURSOR_HAND : VEIL_CURSOR_TEXT;
	}
	else if (app->hoveredPlace >= 0 || app->hoveredRow >= 0 || app->hoveredBtn >= 0 ||
		app->hoveredNewFolderBtn >= 0 || app->hoveredFilter || app->hoveredHidden || app->hoveredUp || app->hoveredNavBtn)
	{
		next = VEIL_CURSOR_HAND;
	}

	if (next != app->lastCursor)
	{
		app->lastCursor = next;
		veilX11SetWindowCursor(state, app->win, next);
	}
}

void canOpenerHandleLeftClick(VeilState *state, CanOpenerApp *app, const XButtonEvent *bev, double mx, double my, double nowSec)
{
	if (app->contextMenu.open)
	{
		int actionId = -1;
		VeilUiMenuMouseResult res = veilUiMenuHandleMouseDown(&app->contextMenu, mx, my, state->config.reducedMotion, &actionId);
		if (res == VEIL_MENU_MOUSE_ACTIVATED && actionId > 0)
		{
			canOpenerExecuteContextMenuAction(state, app, actionId, bev->time);
			return;
		}
		canOpenerUpdateHoverAndCursor(state, app, mx, my);
		canOpenerRender(state, app);
		return;
	}

	CanOpenerLayout lay = canOpenerComputeLayout(app);
	bool shift = (bev->state & ShiftMask) != 0;
	bool multiMod = ((bev->state & ControlMask) != 0) || shift;

	bool cleared = false;
	if (veilInputMouseDown(&app->pathInput, lay.pathRect, mx, my, shift, nowSec, state->config.reducedMotion, &cleared))
	{
		app->focus = CO_FOCUS_PATH;
		canOpenerSyncInputs(state, app);
		canOpenerRender(state, app);
		return;
	}
	if (app->model.mode == CAN_OPENER_MODE_SAVE &&
		veilInputMouseDown(&app->nameInput, lay.nameRect, mx, my, shift, nowSec, state->config.reducedMotion, &cleared))
	{
		app->focus = CO_FOCUS_NAME;
		canOpenerSyncInputs(state, app);
		canOpenerRender(state, app);
		return;
	}
	if (app->newFolderOpen &&
		veilInputMouseDown(&app->newFolderInput, lay.newFolderInputRect, mx, my, shift, nowSec, state->config.reducedMotion, &cleared))
	{
		app->focus = CO_FOCUS_NEW_FOLDER;
		canOpenerSyncInputs(state, app);
		canOpenerRender(state, app);
		return;
	}

	if (app->newFolderOpen)
	{
		if (veilUiRectContains(lay.newFolderOkBtn, mx, my))
		{
			canOpenerConfirmNewFolder(state, app);
			return;
		}
		if (veilUiRectContains(lay.newFolderCancelBtn, mx, my))
		{
			canOpenerCancelNewFolder(state, app);
			return;
		}
	}

	app->focus = CO_FOCUS_LIST;
	canOpenerSyncInputs(state, app);

	if (veilUiRectContains(lay.upBtn, mx, my))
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

	if (lay.filterBtn.w > 24.0 && app->model.filterCount > 1 && veilUiRectContains(lay.filterBtn, mx, my))
	{
		canOpenerOpenFilterMenu(state, app);
		return;
	}
	if (veilUiRectContains(lay.cancelBtn, mx, my))
	{
		app->accepted = false;
		app->running = false;
		return;
	}
	if (veilUiRectContains(lay.acceptBtn, mx, my))
	{
		canOpenerConfirm(app);
		canOpenerRender(state, app);
		return;
	}

	int placeIdx = -1;
	VeilUiPlacesHitKind railHit = veilUiPlacesRailHitTest(
		lay.sidebarW,
		lay.footerH,
		lay.mobile,
		app->mobileShowPlaces,
		lay.navBtn,
		lay.hiddenRect,
		&app->model.placesList,
		false,
		mx,
		my,
		&placeIdx
	);
	if (railHit == VEIL_PLACES_HIT_NAV || (lay.mobile && veilUiRectContains(lay.navBtn, mx, my)))
	{
		app->mobileShowPlaces = !app->mobileShowPlaces;
		canOpenerWindowUpdate(state, app, 0.008);
		canOpenerRender(state, app);
		canOpenerUpdateHoverAndCursor(state, app, mx, my);
		return;
	}
	if (railHit == VEIL_PLACES_HIT_HIDDEN)
	{
		app->model.showHidden = !app->model.showHidden;
		canOpenerNavigateToDir(state, app, app->model.currentDir);
		return;
	}
	if (railHit == VEIL_PLACES_HIT_PLACE && placeIdx >= 0 && placeIdx < app->model.placesList.count)
	{
		app->mobileShowPlaces = false;
		canOpenerWindowUpdate(state, app, 0.008);
		canOpenerNavigateToDir(state, app, app->model.placesList.items[placeIdx].path);
		return;
	}
	if (lay.mobile && app->mobileShowPlaces)
	{
		return;
	}

	if (veilUiRectContains(lay.listRect, mx, my))
	{
		double ly = (my - lay.listRect.y - 2.0) + app->scroll.position;
		int idx = (int)floor(ly / CO_ROW_H);
		if (idx >= 0 && idx < app->model.entryCount)
		{
			bool isDouble = (idx == app->lastClickIdx && (nowSec - app->lastClickTime) < 0.38);
			app->lastClickIdx = idx;
			app->lastClickTime = nowSec;
			canOpenerModelToggleSelect(&app->model, idx, multiMod);
			canOpenerUpdatePreview(app);
			if (app->model.mode == CAN_OPENER_MODE_SAVE && !app->model.entries[idx].isDir)
			{
				veilInputSetText(&app->nameInput, app->model.entries[idx].name);
			}
			if (isDouble)
			{
				if (app->model.entries[idx].isDir)
				{
					char nextDir[CAN_OPENER_PATH_MAX];
					snprintf(nextDir, sizeof(nextDir), "%s", app->model.entries[idx].fullPath);
					canOpenerNavigateToDir(state, app, nextDir);
					return;
				}
				if (app->model.mode == CAN_OPENER_MODE_OPEN || app->model.mode == CAN_OPENER_MODE_SAVE)
				{
					canOpenerConfirm(app);
				}
			}
			canOpenerRender(state, app);
		}
	}
}
