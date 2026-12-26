#include "canOpenerInternal.h"
#include "state/veilState.h"
#include "services/x11/veilX11.h"
#include "ui/x11/veilUiInputX11.h"

#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <string.h>

void canOpenerWindowInit(VeilState *state, CanOpenerApp *app)
{
	app->winW = CO_DEFAULT_W;
	app->winH = CO_DEFAULT_H;
	app->running = true;
	app->accepted = false;
	app->hoveredPlace = -1;
	app->hoveredRow = -1;
	app->hoveredBtn = -1;
	app->hoveredNewFolderBtn = -1;
	app->lastClickIdx = -1;
	app->lastCursor = VEIL_CURSOR_DEFAULT;

	veilUiMenuInit(&app->contextMenu);
	veilScrollInit(&app->scroll, 0.22);
	veilSpringInit(&app->mobilePlacesSlide, 0.0, 460.0, 44.0);
	veilSpringInit(&app->hiddenSwitchAnim, app->model.showHidden ? 1.0 : 0.0, 480.0, 44.0);
	veilSpringInit(&app->newFolderSlide, 0.0, 460.0, 42.0);

	veilInputInit(&app->pathInput, VEIL_INPUT_STYLE_FIELD, corbanI18nGetCurrent("/path/to/folder"));
	app->pathInput.monospace = true;
	app->pathInput.fontSize = 11.5;
	app->pathInput.maxLength = CAN_OPENER_PATH_MAX - 1;
	veilInputSetText(&app->pathInput, app->model.currentDir);

	veilInputInit(&app->nameInput, VEIL_INPUT_STYLE_FIELD, corbanI18nGetCurrent("Enter file name..."));
	app->nameInput.fontSize = 12.5;
	app->nameInput.maxLength = CAN_OPENER_NAME_MAX - 1;

	veilInputInit(&app->newFolderInput, VEIL_INPUT_STYLE_FIELD, corbanI18nGetCurrent("New folder name..."));
	app->newFolderInput.fontSize = 12.0;
	app->newFolderInput.maxLength = CAN_OPENER_NAME_MAX - 1;

	if (state->renderer != NULL)
	{
		VeilFont *font = veilRendererGetFont(state->renderer);
		veilInputSetFont(&app->pathInput, font, state->tokens.monoFamily);
		veilInputSetFont(&app->nameInput, font, state->tokens.fontFamily);
		veilInputSetFont(&app->newFolderInput, font, state->tokens.fontFamily);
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
	app->hiddenSwitchAnim.target = app->model.showHidden ? 1.0 : 0.0;
	app->newFolderSlide.target = app->newFolderOpen ? 1.0 : 0.0;

	bool active = veilScrollUpdate(&app->scroll, dt, reduced);
	active |= veilSpringStep(&app->mobilePlacesSlide, dt, reduced);
	active |= veilSpringStep(&app->hiddenSwitchAnim, dt, reduced);
	active |= veilSpringStep(&app->newFolderSlide, dt, reduced);
	active |= veilUiMenuUpdate(&app->contextMenu, dt, reduced);
	active |= veilInputUpdate(&app->pathInput, dt, reduced, nowSec);
	active |= veilInputUpdate(&app->nameInput, dt, reduced, nowSec);
	active |= veilInputUpdate(&app->newFolderInput, dt, reduced, nowSec);
	return active;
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
	double s = (state && state->uiScale > 0.1) ? state->uiScale : 1.0;
	double mx = (double)ev->xbutton.x / s;
	double my = (double)ev->xbutton.y / s;
	double nowSec = veilAnimNowSec();
	app->lastEventTime = ev->xbutton.time;

	if (ev->xbutton.button == 8)
	{
		navigateBack(state, app);
		return;
	}
	if (ev->xbutton.button == Button4 || ev->xbutton.button == Button5)
	{
		if (app->contextMenu.open)
		{
			veilUiMenuClose(&app->contextMenu, state->config.reducedMotion);
		}
		double totalH = (double)app->model.entryCount * CO_ROW_H;
		double maxS = totalH - lay.listRect.h;
		veilScrollSetBounds(&app->scroll, maxS > 0.0 ? maxS : 0.0);
		int dir = ev->xbutton.button == Button4 ? -1 : 1;
		if (veilScrollWheel(&app->scroll, dir, CO_ROW_H * 2.0, nowSec) && state->config.reducedMotion)
		{
			veilScrollUpdate(&app->scroll, 0.0, true);
			canOpenerRender(state, app);
		}
		return;
	}
	if (ev->xbutton.button == Button3)
	{
		if (app->contextMenu.open)
		{
			int actionId = -1;
			VeilUiMenuMouseResult res = veilUiMenuHandleMouseDown(&app->contextMenu, mx, my, state->config.reducedMotion, &actionId);
			if (res == VEIL_MENU_MOUSE_OUTSIDE_DISMISSED)
			{
				canOpenerOpenContextMenuAt(state, app, mx, my, false);
			}
			else
			{
				canOpenerRender(state, app);
			}
		}
		else
		{
			canOpenerOpenContextMenuAt(state, app, mx, my, false);
		}
		return;
	}
	if (ev->xbutton.button != Button1)
	{
		return;
	}

	if (!app->contextMenu.open &&
		(mx <= 20.0 || mx >= (double)app->winW - 20.0) &&
		!veilUiRectContains(lay.navBtn, mx, my) &&
		canGoBack(app))
	{
		app->backGestureActive = true;
		app->backGestureEdge = (mx <= 20.0) ? -1 : 1;
		app->backGestureStartX = mx;
		app->backGestureStartY = my;
		app->backGestureProgress = 0.0;
		return;
	}

	canOpenerHandleLeftClick(state, app, &ev->xbutton, mx, my, nowSec);
}

void canOpenerWindowHandleEvent(VeilState *state, CanOpenerApp *app, const XEvent *ev)
{
	double nowSec = veilAnimNowSec();
	VeilInput *activeIn = NULL;
	if (app->focus == CO_FOCUS_PATH) { activeIn = &app->pathInput; }
	else if (app->focus == CO_FOCUS_NAME) { activeIn = &app->nameInput; }
	else if (app->focus == CO_FOCUS_NEW_FOLDER && app->newFolderOpen) { activeIn = &app->newFolderInput; }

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
		if (logW < 1) { logW = 1; }
		if (logH < 1) { logH = 1; }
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
	else if (ev->type == LeaveNotify)
	{
		app->hoveredPlace = -1;
		app->hoveredRow = -1;
		app->hoveredBtn = -1;
		app->hoveredNewFolderBtn = -1;
		app->hoveredHidden = false;
		app->hoveredUp = false;
		app->hoveredNavBtn = false;
		canOpenerRender(state, app);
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
		veilInputMouseUp(&app->newFolderInput);
	}
	else if (ev->type == MotionNotify)
	{
		double s = (state && state->uiScale > 0.1) ? state->uiScale : 1.0;
		double mx = (double)ev->xmotion.x / s;
		double my = (double)ev->xmotion.y / s;
		if (app->backGestureActive)
		{
			double delta = (app->backGestureEdge < 0) ? (mx - app->backGestureStartX) : (app->backGestureStartX - mx);
			app->backGestureProgress = veilClamp(delta / 72.0, 0.0, 1.0);
			canOpenerRender(state, app);
			return;
		}
		canOpenerUpdateHoverAndCursor(state, app, mx, my);
	}
	else if (ev->type == ButtonPress)
	{
		handleButtonPress(state, app, ev);
	}
}
