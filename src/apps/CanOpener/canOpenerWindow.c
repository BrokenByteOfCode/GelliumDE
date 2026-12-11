#include "canOpenerInternal.h"
#include "services/x11/veilX11.h"
#include "ui/x11/veilUiInputX11.h"

#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool pointIn(VeilRect r, double mx, double my)
{
	return mx >= r.x && mx <= r.x + r.w && my >= r.y && my <= r.y + r.h;
}

void canOpenerSyncInputs(VeilState *state, CanOpenerApp *app)
{
	double nowSec = veilAnimNowSec();
	veilInputSetFocus(&app->pathInput, app->focus == CO_FOCUS_PATH, nowSec, state->config.reducedMotion);
	veilInputSetFocus(&app->nameInput, app->focus == CO_FOCUS_NAME, nowSec, state->config.reducedMotion);
}

void canOpenerNavigateToDir(VeilState *state, CanOpenerApp *app, const char *path)
{
	if (!canOpenerModelLoadDir(&app->model, path))
	{
		snprintf(app->statusMessage, sizeof(app->statusMessage), corbanI18nGetCurrent("Cannot open folder: %s"), path);
		return;
	}
	app->statusMessage[0] = '\0';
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
			snprintf(app->statusMessage, sizeof(app->statusMessage), "%s", corbanI18nGetCurrent("Enter a valid filename without '/'."));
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

void canOpenerWindowInit(VeilState *state, CanOpenerApp *app)
{
	app->winW = CO_DEFAULT_W;
	app->winH = CO_DEFAULT_H;
	app->running = true;
	app->accepted = false;
	app->hoveredPlace = -1;
	app->hoveredRow = -1;
	app->hoveredBtn = -1;
	app->lastClickIdx = -1;
	app->lastCursor = VEIL_CURSOR_DEFAULT;
	veilScrollInit(&app->scroll, 0.22);
	veilSpringInit(&app->mobilePlacesSlide, 0.0, 460.0, 44.0);

	veilInputInit(&app->pathInput, VEIL_INPUT_STYLE_FIELD, "/path/to/folder");
	app->pathInput.monospace = true;
	app->pathInput.fontSize = 11.5;
	app->pathInput.maxLength = CAN_OPENER_PATH_MAX - 1;
	veilInputSetText(&app->pathInput, app->model.currentDir);

	veilInputInit(&app->nameInput, VEIL_INPUT_STYLE_FIELD, corbanI18nGetCurrent("Enter file name..."));
	app->nameInput.fontSize = 12.5;
	app->nameInput.maxLength = CAN_OPENER_NAME_MAX - 1;

	if (state->renderer != NULL)
	{
		VeilFont *font = veilRendererGetFont(state->renderer);
		veilInputSetFont(&app->pathInput, font, state->tokens.monoFamily);
		veilInputSetFont(&app->nameInput, font, state->tokens.fontFamily);
	}

	double s = (state && state->uiScale > 0.1) ? state->uiScale : 1.0;
	int physBarH = (int)((double)state->config.barHeight * s + 0.5);
	int x = 120;
	int y = 90;
	if (state->monitorCount > 0)
	{
		int monIdx = state->primaryMonitorIndex >= 0 && state->primaryMonitorIndex < state->monitorCount ? state->primaryMonitorIndex : 0;
		const VeilMonitor *mon = &state->monitors[monIdx];
		int logMonW = (int)((double)mon->width / s + 0.5);
		int logMonH = (int)((double)mon->height / s + 0.5);
		if (logMonW - 24 < app->winW)
		{
			app->winW = logMonW - 24 > CO_MIN_W ? logMonW - 24 : CO_MIN_W;
		}
		if (logMonH - state->config.barHeight - 48 < app->winH)
		{
			int availH = logMonH - state->config.barHeight - 48;
			app->winH = availH > CO_MIN_H ? availH : CO_MIN_H;
		}
		int physW = (int)((double)app->winW * s + 0.5);
		int physH = (int)((double)app->winH * s + 0.5);
		x = mon->x + (mon->width - physW) / 2;
		y = mon->y + (mon->height - physH) / 2;
		if (x < mon->x + 8)
		{
			x = mon->x + 8;
		}
		if (y < mon->y + physBarH + 8)
		{
			y = mon->y + physBarH + 8;
		}
	}

	int physW = (int)((double)app->winW * s + 0.5);
	int physH = (int)((double)app->winH * s + 0.5);
	long mask = ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | LeaveWindowMask | KeyPressMask | FocusChangeMask | StructureNotifyMask;
	app->win = veilX11CreateArgbWindow(state, x, y, physW, physH, false, VEIL_WINTYPE_NORMAL, "gellium-canopener", app->model.title, mask);

	app->wmDelete = XInternAtom(state->display, "WM_DELETE_WINDOW", False);
	app->wmSyncRequest = XInternAtom(state->display, "_NET_WM_SYNC_REQUEST", False);
	int syncEv = 0;
	int syncErr = 0;
	app->hasSync = XSyncQueryExtension(state->display, &syncEv, &syncErr) != 0;
	if (app->hasSync)
	{
		int maj = 0;
		int min = 0;
		app->hasSync = XSyncInitialize(state->display, &maj, &min) != 0;
	}
	if (app->hasSync)
	{
		XSyncValue zero;
		XSyncIntToValue(&zero, 0);
		app->syncCounter = XSyncCreateCounter(state->display, zero);
	}
	if (app->syncCounter != None)
	{
		Atom protos[2] = { app->wmDelete, app->wmSyncRequest };
		XSetWMProtocols(state->display, app->win, protos, 2);
		Atom counterAtom = XInternAtom(state->display, "_NET_WM_SYNC_REQUEST_COUNTER", False);
		unsigned long counterId = (unsigned long)app->syncCounter;
		XChangeProperty(state->display, app->win, counterAtom, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)&counterId, 1);
	}
	else
	{
		XSetWMProtocols(state->display, app->win, &app->wmDelete, 1);
	}

	XSizeHints hints;
	memset(&hints, 0, sizeof(hints));
	hints.flags = PMinSize | PPosition;
	hints.min_width = (int)((double)CO_MIN_W * s + 0.5);
	hints.min_height = (int)((double)CO_MIN_H * s + 0.5);
	hints.x = x;
	hints.y = y;
	XSetWMNormalHints(state->display, app->win, &hints);

	if (state->renderer != NULL)
	{
		app->target = veilRenderTargetCreate(state->renderer, app->win, state->argbVisual, 32, physW, physH);
	}

	app->focus = (app->model.mode == CAN_OPENER_MODE_SAVE) ? CO_FOCUS_NAME : CO_FOCUS_LIST;
	canOpenerSyncInputs(state, app);
	canOpenerUpdatePreview(app);
	XMapRaised(state->display, app->win);
	XSetInputFocus(state->display, app->win, RevertToPointerRoot, CurrentTime);
	canOpenerRender(state, app);
}

void canOpenerWindowDestroy(VeilState *state, CanOpenerApp *app)
{
	if (app->previewImg != NULL)
	{
		veilImageDestroy(app->previewImg);
		app->previewImg = NULL;
	}
	if (app->target != NULL)
	{
		veilRenderTargetDestroy(app->target);
		app->target = NULL;
	}
	if (app->syncCounter != None && state->display != NULL)
	{
		XSyncDestroyCounter(state->display, app->syncCounter);
		app->syncCounter = None;
	}
	if (app->win != None)
	{
		veilInputX11ForgetWindow(app->win);
		if (state->display != NULL)
		{
			XDestroyWindow(state->display, app->win);
		}
		app->win = None;
	}
}

bool canOpenerWindowUpdate(VeilState *state, CanOpenerApp *app, double dt)
{
	bool reduced = state->config.reducedMotion;
	double nowSec = veilAnimNowSec();
	app->mobilePlacesSlide.target = app->mobileShowPlaces ? 1.0 : 0.0;
	bool active = veilScrollUpdate(&app->scroll, dt, reduced);
	active |= veilSpringStep(&app->mobilePlacesSlide, dt, reduced);
	active |= veilInputUpdate(&app->pathInput, dt, reduced, nowSec);
	active |= veilInputUpdate(&app->nameInput, dt, reduced, nowSec);
	return active;
}

static void updateCursor(VeilState *state, CanOpenerApp *app, double mx, double my)
{
	CanOpenerLayout lay = canOpenerComputeLayout(app);
	VeilCursorKind next = VEIL_CURSOR_DEFAULT;

	if (app->pathInput.dragging || app->nameInput.dragging)
	{
		next = VEIL_CURSOR_TEXT;
	}
	else if (pointIn(lay.pathRect, mx, my))
	{
		int c = veilInputCursorKindAt(&app->pathInput, lay.pathRect, mx, my);
		next = (c == 1) ? VEIL_CURSOR_HAND : VEIL_CURSOR_TEXT;
	}
	else if (app->model.mode == CAN_OPENER_MODE_SAVE && pointIn(lay.nameRect, mx, my))
	{
		int c = veilInputCursorKindAt(&app->nameInput, lay.nameRect, mx, my);
		next = (c == 1) ? VEIL_CURSOR_HAND : VEIL_CURSOR_TEXT;
	}
	else if (app->hoveredPlace >= 0 || app->hoveredRow >= 0 || app->hoveredBtn >= 0 || app->hoveredHidden || app->hoveredUp || app->hoveredNavBtn)
	{
		next = VEIL_CURSOR_HAND;
	}

	if (next != app->lastCursor)
	{
		app->lastCursor = next;
		veilX11SetWindowCursor(state, app->win, next);
	}
}

static bool canGoBack(const CanOpenerApp *app)
{
	if (app->winW < 540 && app->mobileShowPlaces)
	{
		return true;
	}
	return strcmp(app->model.currentDir, "/") != 0;
}

static bool navigateBack(VeilState *state, CanOpenerApp *app)
{
	if (app->winW < 540 && app->mobileShowPlaces)
	{
		app->mobileShowPlaces = false;
		canOpenerWindowUpdate(state, app, 0.008);
		canOpenerRender(state, app);
		return true;
	}
	if (canOpenerModelGoParent(&app->model))
	{
		veilInputSetText(&app->pathInput, app->model.currentDir);
		app->scroll.position = 0.0;
		app->scroll.target = 0.0;
		canOpenerUpdatePreview(app);
		canOpenerRender(state, app);
		return true;
	}
	return false;
}

static void handleButtonPress(VeilState *state, CanOpenerApp *app, const XEvent *ev)
{
	CanOpenerLayout lay = canOpenerComputeLayout(app);
	if (ev->xbutton.button == 8)
	{
		navigateBack(state, app);
		return;
	}
	if (ev->xbutton.button == Button4 || ev->xbutton.button == Button5)
	{
		double totalH = (double)app->model.entryCount * CO_ROW_H;
		double maxS = totalH - lay.listRect.h;
		veilScrollSetBounds(&app->scroll, maxS > 0.0 ? maxS : 0.0);
		int dir = ev->xbutton.button == Button4 ? -1 : 1;
		if (veilScrollWheel(&app->scroll, dir, CO_ROW_H * 2.0, veilAnimNowSec()) && state->config.reducedMotion)
		{
			veilScrollUpdate(&app->scroll, 0.0, true);
			canOpenerRender(state, app);
		}
		return;
	}
	if (ev->xbutton.button != Button1)
	{
		return;
	}

	double s = (state && state->uiScale > 0.1) ? state->uiScale : 1.0;
	double mx = (double)ev->xbutton.x / s;
	double my = (double)ev->xbutton.y / s;
	double nowSec = veilAnimNowSec();
	bool shift = (ev->xbutton.state & ShiftMask) != 0;
	bool multiMod = ((ev->xbutton.state & ControlMask) != 0) || shift;

	if ((mx <= 20.0 || mx >= (double)app->winW - 20.0) && !pointIn(lay.navBtn, mx, my) && canGoBack(app))
	{
		app->backGestureActive = true;
		app->backGestureEdge = (mx <= 20.0) ? -1 : 1;
		app->backGestureStartX = mx;
		app->backGestureStartY = my;
		app->backGestureProgress = 0.0;
		return;
	}

	bool cleared = false;
	if (veilInputMouseDown(&app->pathInput, lay.pathRect, mx, my, shift, nowSec, state->config.reducedMotion, &cleared))
	{
		app->focus = CO_FOCUS_PATH;
		canOpenerSyncInputs(state, app);
		canOpenerRender(state, app);
		return;
	}
	if (app->model.mode == CAN_OPENER_MODE_SAVE && veilInputMouseDown(&app->nameInput, lay.nameRect, mx, my, shift, nowSec, state->config.reducedMotion, &cleared))
	{
		app->focus = CO_FOCUS_NAME;
		canOpenerSyncInputs(state, app);
		canOpenerRender(state, app);
		return;
	}

	app->focus = CO_FOCUS_LIST;
	canOpenerSyncInputs(state, app);

	if (pointIn(lay.upBtn, mx, my))
	{
		if (canOpenerModelGoParent(&app->model))
		{
			veilInputSetText(&app->pathInput, app->model.currentDir);
			app->scroll.position = 0.0;
			app->scroll.target = 0.0;
			canOpenerRender(state, app);
		}
		return;
	}
	if (pointIn(lay.hiddenRect, mx, my))
	{
		app->model.showHidden = !app->model.showHidden;
		canOpenerNavigateToDir(state, app, app->model.currentDir);
		return;
	}
	if (pointIn(lay.navBtn, mx, my))
	{
		app->mobileShowPlaces = !app->mobileShowPlaces;
		canOpenerWindowUpdate(state, app, 0.008);
		canOpenerRender(state, app);
		updateCursor(state, app, mx, my);
		return;
	}

	if (pointIn(lay.cancelBtn, mx, my))
	{
		app->accepted = false;
		app->running = false;
		return;
	}
	if (pointIn(lay.acceptBtn, mx, my))
	{
		canOpenerConfirm(app);
		canOpenerRender(state, app);
		return;
	}

	if (lay.mobile && app->mobileShowPlaces)
	{
		for (int i = 0; i < app->model.placeCount; i++)
		{
			double py = 60.0 + (double)i * 36.0;
			if (mx >= 10.0 && mx <= lay.sidebarW - 10.0 && my >= py && my <= py + 30.0)
			{
				app->mobileShowPlaces = false;
				canOpenerWindowUpdate(state, app, 0.008);
				canOpenerNavigateToDir(state, app, app->model.places[i].path);
				return;
			}
		}
		return;
	}

	if (!lay.mobile && lay.sidebarW > 0.0 && mx >= 10.0 && mx <= lay.sidebarW - 10.0)
	{
		double placesTop = lay.mobile ? 60.0 : 46.0;
		for (int i = 0; i < app->model.placeCount; i++)
		{
			double py = placesTop + (double)i * 36.0;
			if (my >= py && my <= py + 30.0)
			{
				app->mobileShowPlaces = false;
				canOpenerNavigateToDir(state, app, app->model.places[i].path);
				return;
			}
		}
	}

	if (pointIn(lay.listRect, mx, my))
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

void canOpenerWindowHandleEvent(VeilState *state, CanOpenerApp *app, const XEvent *ev)
{
	double nowSec = veilAnimNowSec();
	VeilInput *activeIn = app->focus == CO_FOCUS_PATH ? &app->pathInput : (app->focus == CO_FOCUS_NAME ? &app->nameInput : NULL);
	bool pasteChanged = false;
	if (veilInputX11HandleSelectionEvent(state->display, ev, activeIn, nowSec, &pasteChanged))
	{
		if (pasteChanged)
		{
			canOpenerRender(state, app);
		}
		return;
	}
	if (!veilX11EventMatchesWindow(ev, app->win))
	{
		return;
	}

	if (ev->type == ConfigureNotify)
	{
		double s = (state && state->uiScale > 0.1) ? state->uiScale : 1.0;
		int nw = ev->xconfigure.width;
		int nh = ev->xconfigure.height;
		int logW = (int)((double)nw / s + 0.5);
		int logH = (int)((double)nh / s + 0.5);
		if (logW < 1)
		{
			logW = 1;
		}
		if (logH < 1)
		{
			logH = 1;
		}
		if (nw > 0 && nh > 0 && (logW != app->winW || logH != app->winH))
		{
			app->winW = logW;
			app->winH = logH;
			if (app->target != NULL)
			{
				veilRenderTargetResize(app->target, nw, nh);
			}
			canOpenerRender(state, app);
		}
		if (app->pendingSync && app->syncCounter != None)
		{
			XSyncSetCounter(state->display, app->syncCounter, app->pendingSyncVal);
			XFlush(state->display);
			app->pendingSync = false;
		}
	}
	else if (ev->type == ClientMessage && (Atom)ev->xclient.data.l[0] == app->wmSyncRequest)
	{
		XSyncIntsToValue(&app->pendingSyncVal, (unsigned int)ev->xclient.data.l[2], (int)ev->xclient.data.l[3]);
		app->pendingSync = true;
	}
	else if (ev->type == ClientMessage && (Atom)ev->xclient.data.l[0] == app->wmDelete)
	{
		app->accepted = false;
		app->running = false;
	}
	else if (ev->type == Expose && ev->xexpose.count == 0)
	{
		canOpenerRender(state, app);
	}
	else if (ev->type == KeyPress)
	{
		canOpenerHandleKey(state, app, ev);
	}
	else if (ev->type == ButtonRelease && ev->xbutton.button == Button1)
	{
		if (app->backGestureActive)
		{
			bool trigger = app->backGestureProgress >= 0.75;
			app->backGestureActive = false;
			app->backGestureProgress = 0.0;
			if (trigger)
			{
				navigateBack(state, app);
			}
			else
			{
				canOpenerRender(state, app);
			}
			return;
		}
		veilInputMouseUp(&app->pathInput);
		veilInputMouseUp(&app->nameInput);
	}
	else if (ev->type == MotionNotify)
	{
		CanOpenerLayout lay = canOpenerComputeLayout(app);
		double s = (state && state->uiScale > 0.1) ? state->uiScale : 1.0;
		double mx = (double)ev->xmotion.x / s;
		double my = (double)ev->xmotion.y / s;
		if (app->backGestureActive)
		{
			double delta = (app->backGestureEdge < 0) ? (mx - app->backGestureStartX) : (app->backGestureStartX - mx);
			double p = delta / 72.0;
			if (p < 0.0)
			{
				p = 0.0;
			}
			if (p > 1.0)
			{
				p = 1.0;
			}
			app->backGestureProgress = p;
			canOpenerRender(state, app);
			return;
		}
		int prevPlace = app->hoveredPlace;
		int prevRow = app->hoveredRow;
		int prevBtn = app->hoveredBtn;
		bool prevHid = app->hoveredHidden;
		bool prevUp = app->hoveredUp;
		bool prevNav = app->hoveredNavBtn;

		app->hoveredPlace = -1;
		app->hoveredRow = -1;
		app->hoveredBtn = -1;
		app->hoveredHidden = pointIn(lay.hiddenRect, mx, my);
		app->hoveredUp = pointIn(lay.upBtn, mx, my);
		app->hoveredNavBtn = pointIn(lay.navBtn, mx, my);

		if (lay.mobile && app->mobileShowPlaces)
	{
		for (int i = 0; i < app->model.placeCount; i++)
		{
			double py = 60.0 + (double)i * 36.0;
			if (mx >= 10.0 && mx <= lay.sidebarW - 10.0 && my >= py && my <= py + 30.0)
			{
				app->mobileShowPlaces = false;
				canOpenerWindowUpdate(state, app, 0.008);
				canOpenerNavigateToDir(state, app, app->model.places[i].path);
				return;
			}
		}
		return;
	}

	if (!lay.mobile && lay.sidebarW > 0.0 && mx >= 10.0 && mx <= lay.sidebarW - 10.0)
		{
			double placesTop = lay.mobile ? 60.0 : 46.0;
			for (int i = 0; i < app->model.placeCount; i++)
			{
				double py = placesTop + (double)i * 36.0;
				if (my >= py && my <= py + 30.0)
				{
					app->hoveredPlace = i;
					break;
				}
			}
		}
		if (pointIn(lay.listRect, mx, my))
		{
			double ly = (my - lay.listRect.y - 2.0) + app->scroll.position;
			int idx = (int)floor(ly / CO_ROW_H);
			if (idx >= 0 && idx < app->model.entryCount)
			{
				app->hoveredRow = idx;
			}
		}
		if (pointIn(lay.cancelBtn, mx, my))
		{
			app->hoveredBtn = 0;
		}
		else if (pointIn(lay.acceptBtn, mx, my))
		{
			app->hoveredBtn = 1;
		}

		bool changed = veilInputMouseMove(&app->pathInput, lay.pathRect, mx, my);
		if (app->model.mode == CAN_OPENER_MODE_SAVE)
		{
			changed |= veilInputMouseMove(&app->nameInput, lay.nameRect, mx, my);
		}
		if (changed || prevPlace != app->hoveredPlace || prevRow != app->hoveredRow || prevBtn != app->hoveredBtn || prevHid != app->hoveredHidden || prevUp != app->hoveredUp || prevNav != app->hoveredNavBtn)
		{
			canOpenerRender(state, app);
		}
		updateCursor(state, app, mx, my);
	}
	else if (ev->type == ButtonPress)
	{
		handleButtonPress(state, app, ev);
	}
}
