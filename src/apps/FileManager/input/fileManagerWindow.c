#include "fileManagerInternal.h"
#include "state/veilState.h"
#include "services/x11/veilX11.h"
#include "ui/x11/veilUiInputX11.h"
#include "ui/x11/veilUiRibbonX11.h"

#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <stdio.h>
#include <string.h>

void fmSyncInputs(VeilState *state, FmApp *app)
{
	double nowSec = veilAnimNowSec();
	veilInputSetFocus(&app->pathInput, app->focus == FM_FOCUS_PATH, nowSec, state->config.reducedMotion);
	veilInputSetFocus(&app->filterInput, app->focus == FM_FOCUS_FILTER, nowSec, state->config.reducedMotion);
	veilInputSetFocus(&app->promptInput, app->focus == FM_FOCUS_PROMPT && app->promptKind != FM_PROMPT_DELETE, nowSec, state->config.reducedMotion);
}

void fmRequestRedraw(FmApp *app)
{
	if (app != NULL)
	{
		app->needsRedraw = true;
	}
}

bool fmHasActiveTooltip(const FmApp *app)
{
	if (app == NULL || app->contextMenu.open || app->infoModal.open)
	{
		return false;
	}
	if (app->hoveredPlaceRemove >= 0)
	{
		return true;
	}
	if (veilUiRibbonHoveredTooltip(&app->ribbon) != NULL)
	{
		return true;
	}
	return app->hoverControl == FM_HOVER_FAV ||
		app->hoverControl == FM_HOVER_FILTER_BTN ||
		app->hoverControl == FM_HOVER_NAV;
}

void fmNavigateToDir(VeilState *state, FmApp *app, const char *path, bool pushHistory)
{
	if (!fmModelLoadDir(&app->model, path, pushHistory))
	{
		snprintf(app->statusMessage, sizeof(app->statusMessage), corbanI18nGetCurrent("Cannot open folder: %s"), path);
		app->statusIsError = true;
		fmRequestRedraw(app);
		return;
	}
	app->statusMessage[0] = '\0';
	app->statusIsError = false;
	veilUiMenuClose(&app->contextMenu, state->config.reducedMotion);
	veilInputSetText(&app->pathInput, app->model.currentDir);
	fmAutocompleteClose(&app->autocomplete);
	veilScrollSetBounds(&app->scroll, 0.0);
	app->scroll.position = 0.0;
	app->scroll.target = 0.0;
	app->hoveredRow = -1;
	if (!state->config.reducedMotion)
	{
		app->dirTransition.value = 0.25;
		app->dirTransition.velocity = 0.0;
		app->dirTransition.target = 1.0;
	}
	fmUpdatePreview(app);
	fmRequestRedraw(app);
}

void fmWindowInit(VeilState *state, FmApp *app)
{
	app->winW = FM_DEFAULT_W;
	app->winH = FM_DEFAULT_H;
	app->running = true;
	app->hoveredPlace = -1;
	app->hoveredPlaceRemove = -1;
	app->hoveredRow = -1;
	app->hoveredAcRow = -1;
	app->hoveredInspectorAction = -1;
	app->inspectorVisible = true;
	app->lastClickIdx = -1;
	app->lastCursor = VEIL_CURSOR_DEFAULT;

	fmAutocompleteInit(&app->autocomplete);
	veilUiMenuInit(&app->contextMenu);
	fmRibbonInit(app);
	fmRibbonSync(state, app);
	fmInfoSessionInit(&app->infoModal.session);
	veilScrollInit(&app->scroll, 0.22);
	veilSpringInit(&app->mobilePlacesSlide, 0.0, 460.0, 44.0);
	veilSpringInit(&app->previewSlide, 0.0, 420.0, 40.0);
	veilSpringInit(&app->autocompleteSlide, 0.0, 520.0, 46.0);
	veilSpringInit(&app->promptSlide, 0.0, 460.0, 42.0);
	veilSpringInit(&app->filterSlide, 0.0, 460.0, 42.0);
	veilSpringInit(&app->viewModeAnim, 0.0, 480.0, 44.0);
	veilSpringInit(&app->dirTransition, 1.0, 380.0, 38.0);

	veilInputInit(&app->pathInput, VEIL_INPUT_STYLE_FIELD, corbanI18nGetCurrent("/path/to/folder"));
	app->pathInput.monospace = true;
	app->pathInput.fontSize = 11.5;
	app->pathInput.maxLength = FM_PATH_MAX - 1;
	veilInputSetText(&app->pathInput, app->model.currentDir);

	veilInputInit(&app->filterInput, VEIL_INPUT_STYLE_FIELD, corbanI18nGetCurrent("Filter items..."));
	app->filterInput.fontSize = 12.0;
	app->filterInput.maxLength = sizeof(app->model.filterQuery) - 1;

	veilInputInit(&app->promptInput, VEIL_INPUT_STYLE_FIELD, corbanI18nGetCurrent("Enter name..."));
	app->promptInput.fontSize = 12.0;
	app->promptInput.maxLength = FM_NAME_MAX - 1;

	if (state->renderer != NULL)
	{
		VeilFont *font = veilRendererGetFont(state->renderer);
		veilInputSetFont(&app->pathInput, font, state->tokens.monoFamily);
		veilInputSetFont(&app->filterInput, font, state->tokens.fontFamily);
		veilInputSetFont(&app->promptInput, font, state->tokens.fontFamily);
	}

	double s = (state && state->uiScale > 0.1) ? state->uiScale : 1.0;
	int physBarH = (int)((double)state->config.barHeight * s + 0.5);
	int x = 100;
	int y = 80;
	if (state->monitorCount > 0)
	{
		int monIdx = state->primaryMonitorIndex >= 0 && state->primaryMonitorIndex < state->monitorCount ? state->primaryMonitorIndex : 0;
		const VeilMonitor *mon = &state->monitors[monIdx];
		int logMonW = (int)((double)mon->width / s + 0.5);
		int logMonH = (int)((double)mon->height / s + 0.5);
		if (logMonW - 24 < app->winW)
		{
			app->winW = logMonW - 24 > FM_MIN_W ? logMonW - 24 : FM_MIN_W;
		}
		if (logMonH - state->config.barHeight - 48 < app->winH)
		{
			int availH = logMonH - state->config.barHeight - 48;
			app->winH = availH > FM_MIN_H ? availH : FM_MIN_H;
		}
		int physW = (int)((double)app->winW * s + 0.5);
		int physH = (int)((double)app->winH * s + 0.5);
		x = mon->x + (mon->width - physW) / 2;
		y = mon->y + (mon->height - physH) / 2;
		if (x < mon->x + 8) { x = mon->x + 8; }
		if (y < mon->y + physBarH + 8) { y = mon->y + physBarH + 8; }
	}

	int physW = (int)((double)app->winW * s + 0.5);
	int physH = (int)((double)app->winH * s + 0.5);
	long mask = ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | LeaveWindowMask | KeyPressMask | FocusChangeMask | StructureNotifyMask;
	app->win = veilX11CreateArgbWindow(state, x, y, physW, physH, false, VEIL_WINTYPE_NORMAL, "gellium-file-manager", corbanI18nGetCurrent("File Manager"), mask);
	if (app->win == None)
	{
		app->running = false;
		return;
	}
	XClassHint fmClassHint;
	fmClassHint.res_name = (char *)"gellium-file-manager";
	fmClassHint.res_class = (char *)"gellium-file-manager";
	XSetClassHint(state->display, app->win, &fmClassHint);
	fmSetWindowIcon(state->display, app->win, state->tokens.accent);
	fmRibbonSync(state, app);
	veilUiRibbonX11Sync(state->display, state->root, app->win, &app->ribbon);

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
	hints.min_width = (int)((double)FM_MIN_W * s + 0.5);
	hints.min_height = (int)((double)FM_MIN_H * s + 0.5);
	hints.x = x;
	hints.y = y;
	XSetWMNormalHints(state->display, app->win, &hints);

	if (state->renderer != NULL)
	{
		app->target = veilRenderTargetCreate(state->renderer, app->win, state->argbVisual, 32, physW, physH);
		if (app->target == NULL)
		{
			app->running = false;
			return;
		}
	}

	app->focus = FM_FOCUS_LIST;
	fmDragInit(state, app);
	fmSyncInputs(state, app);
	fmUpdatePreview(app);
	XMapRaised(state->display, app->win);
	XSetInputFocus(state->display, app->win, RevertToPointerRoot, CurrentTime);
	fmRender(state, app);
}

void fmWindowDestroy(VeilState *state, FmApp *app)
{
	fmDragDestroy(app);
	fmInfoSessionStop(&app->infoModal.session);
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

bool fmWindowUpdate(VeilState *state, FmApp *app, double dt)
{
	bool reduced = state->config.reducedMotion;
	double nowSec = veilAnimNowSec();

	app->mobilePlacesSlide.target = app->mobileShowPlaces ? 1.0 : 0.0;
	app->autocompleteSlide.target = (app->focus == FM_FOCUS_PATH && app->autocomplete.open && app->autocomplete.count > 0) ? 1.0 : 0.0;
	app->promptSlide.target = (app->promptKind != FM_PROMPT_NONE) ? 1.0 : 0.0;
	app->filterSlide.target = app->filterVisible ? 1.0 : 0.0;
	app->viewModeAnim.target = (app->model.viewMode == FM_VIEW_GRID) ? 1.0 : 0.0;
	app->dirTransition.target = 1.0;

	bool active = veilScrollUpdate(&app->scroll, dt, reduced);
	active |= veilSpringStep(&app->mobilePlacesSlide, dt, reduced);
	active |= veilSpringStep(&app->autocompleteSlide, dt, reduced);
	active |= veilSpringStep(&app->promptSlide, dt, reduced);
	active |= veilSpringStep(&app->filterSlide, dt, reduced);
	active |= veilSpringStep(&app->viewModeAnim, dt, reduced);
	active |= veilSpringStep(&app->dirTransition, dt, reduced);
	active |= veilUiMenuUpdate(&app->contextMenu, dt, reduced);
	if (!app->ribbon.wmManagedStrip)
	{
		veilUiRibbonSyncStripAnimTargets(&app->ribbon, (double)app->winW, VEIL_RIBBON_STRIP_H, 0.0, reduced);
	}
	active |= veilUiRibbonUpdate(&app->ribbon, dt, reduced);
	active |= veilInputUpdate(&app->pathInput, dt, reduced, nowSec);
	active |= veilInputUpdate(&app->filterInput, dt, reduced, nowSec);
	active |= veilInputUpdate(&app->promptInput, dt, reduced, nowSec);
	active |= fmDragUpdate(state, app, dt);
	return active;
}

void fmWindowHandleEvent(VeilState *state, FmApp *app, const XEvent *ev)
{
	double s = (state && state->uiScale > 0.1) ? state->uiScale : 1.0;
	double nowSec = veilAnimNowSec();

	VeilInput *activeIn = NULL;
	if (app->focus == FM_FOCUS_PATH) { activeIn = &app->pathInput; }
	else if (app->focus == FM_FOCUS_FILTER) { activeIn = &app->filterInput; }
	else if (app->focus == FM_FOCUS_PROMPT && app->promptKind != FM_PROMPT_DELETE) { activeIn = &app->promptInput; }

	bool pasteChanged = false;
	if (fmDragHandleEvent(state, app, ev))
	{
		return;
	}
	if (veilInputX11HandleSelectionEvent(state->display, ev, activeIn, nowSec, &pasteChanged))
	{
		if (pasteChanged)
		{
			if (app->focus == FM_FOCUS_PATH)
			{
				fmAutocompleteUpdate(&app->autocomplete, app->pathInput.text, app->model.showHidden);
			}
			else if (app->focus == FM_FOCUS_FILTER)
			{
				snprintf(app->model.filterQuery, sizeof(app->model.filterQuery), "%.127s", app->filterInput.text);
				fmModelApplyFilterAndSort(&app->model);
			}
			fmRender(state, app);
		}
		return;
	}

	if (!veilX11EventMatchesWindow(ev, app->win))
	{
		return;
	}

	switch (ev->type)
	{
		case ClientMessage:
		{
			int rEvKind = 0;
			int rEvVal = 0;
			if (veilUiRibbonX11HandleClientMessage(&app->ribbon, state->display, &ev->xclient, state->config.reducedMotion, &rEvKind, &rEvVal))
			{
				if (rEvKind == VEIL_RIBBON_EV_QUICK && rEvVal > 0)
				{
					fmRibbonExecuteAction(state, app, rEvVal, CurrentTime);
				}
				else if (rEvKind == VEIL_RIBBON_EV_TAB || rEvKind == VEIL_RIBBON_EV_COLLAPSE)
				{
					FmLayout lay = fmComputeLayout(app);
					double maxScroll = fmTotalContentHeight(app, &lay) - lay.listRect.h;
					veilScrollSetBounds(&app->scroll, maxScroll > 0.0 ? maxScroll : 0.0);
					veilUiRibbonX11Sync(state->display, state->root, app->win, &app->ribbon);
				}
				fmRequestRedraw(app);
				break;
			}
			if ((Atom)ev->xclient.data.l[0] == app->wmDelete)
			{
				app->running = false;
			}
			else if ((Atom)ev->xclient.data.l[0] == app->wmSyncRequest && app->hasSync)
			{
				app->pendingSync = true;
				XSyncIntsToValue(&app->pendingSyncVal, (unsigned int)ev->xclient.data.l[2], (int)ev->xclient.data.l[3]);
			}
			break;
		}
		case Expose:
			if (ev->xexpose.count == 0)
			{
				fmRequestRedraw(app);
			}
			break;
		case ConfigureNotify:
		{
			if (ev->xconfigure.window != app->win)
			{
				break;
			}
			int nw = ev->xconfigure.width;
			int nh = ev->xconfigure.height;
			XEvent next;
			while (XCheckTypedWindowEvent(state->display, app->win, ConfigureNotify, &next))
			{
				nw = next.xconfigure.width;
				nh = next.xconfigure.height;
			}
			int nextW = (int)((double)nw / s + 0.5);
			int nextH = (int)((double)nh / s + 0.5);
			if (nextW < 1) { nextW = 1; }
			if (nextH < 1) { nextH = 1; }
			bool sizeChanged = false;
			if (nw > 0 && nh > 0)
			{
				sizeChanged = (nextW != app->winW || nextH != app->winH);
				app->winW = nextW;
				app->winH = nextH;
				if (app->target != NULL)
				{
					veilRenderTargetResize(app->target, nw, nh);
				}
				if (sizeChanged)
				{
					FmLayout lay = fmComputeLayout(app);
					double maxScroll = fmTotalContentHeight(app, &lay) - lay.listRect.h;
					veilScrollSetBounds(&app->scroll, maxScroll > 0.0 ? maxScroll : 0.0);
					fmRequestRedraw(app);
				}
			}
			if (app->pendingSync && app->syncCounter != None)
			{
				fmRender(state, app);
				app->needsRedraw = false;
				XSyncSetCounter(state->display, app->syncCounter, app->pendingSyncVal);
				XFlush(state->display);
				app->pendingSync = false;
			}
			break;
		}
		case MotionNotify:
		{
			XEvent latest = *ev;
			while (XCheckTypedWindowEvent(state->display, app->win, MotionNotify, &latest))
			{
			}
			double mx = (double)latest.xmotion.x / s;
			double my = (double)latest.xmotion.y / s;
			if (fmDragHandleMotion(state, app, &latest.xmotion, mx, my))
			{
				break;
			}
			FmLayout lay = fmComputeLayout(app);
			if (app->pathInput.dragging)
			{
				veilInputMouseMove(&app->pathInput, lay.pathRect, mx, my);
				fmRequestRedraw(app);
			}
			else if (app->filterInput.dragging)
			{
				veilInputMouseMove(&app->filterInput, lay.filterBarRect, mx, my);
				fmRequestRedraw(app);
			}
			else if (app->promptInput.dragging)
			{
				veilInputMouseMove(&app->promptInput, lay.promptInputRect, mx, my);
				fmRequestRedraw(app);
			}
			else
			{
				FmHoverControl prevControl = app->hoverControl;
				int prevPlace = app->hoveredPlace;
				int prevPlaceRemove = app->hoveredPlaceRemove;
				int prevRow = app->hoveredRow;
				int prevAcRow = app->hoveredAcRow;
				int prevMenuHover = app->contextMenu.hoveredIndex;
				int prevInfoHover = app->infoModal.hoveredBtn;
				int prevInspectorAction = app->hoveredInspectorAction;
				VeilUiRibbonHitKind prevRibbonKind = app->ribbon.hoveredKind;
				int prevRibbonIdx = app->ribbon.hoveredIndex;
				bool hadTooltip = fmHasActiveTooltip(app);

				fmUpdateHoverAndCursor(state, app, mx, my);

				bool hoverChanged = (app->hoverControl != prevControl) ||
					(app->hoveredPlace != prevPlace) ||
					(app->hoveredPlaceRemove != prevPlaceRemove) ||
					(app->hoveredRow != prevRow) ||
					(app->hoveredAcRow != prevAcRow) ||
					(app->contextMenu.hoveredIndex != prevMenuHover) ||
					(app->infoModal.hoveredBtn != prevInfoHover) ||
					(app->hoveredInspectorAction != prevInspectorAction) ||
					(app->ribbon.hoveredKind != prevRibbonKind) ||
					(app->ribbon.hoveredIndex != prevRibbonIdx) ||
					hadTooltip ||
					fmHasActiveTooltip(app);
				if (hoverChanged)
				{
					fmRequestRedraw(app);
				}
			}
			break;
		}
		case LeaveNotify:
			app->hoverControl = FM_HOVER_NONE;
			app->hoveredPlace = -1;
			app->hoveredPlaceRemove = -1;
			app->hoveredRow = -1;
			app->hoveredAcRow = -1;
			app->hoveredInspectorAction = -1;
			app->ribbon.hoveredKind = VEIL_RIBBON_HIT_NONE;
			app->ribbon.hoveredIndex = -1;
			app->infoModal.hoveredBtn = 0;
			fmRequestRedraw(app);
			break;
		case ButtonPress:
		{
			double mx = (double)ev->xbutton.x / s;
			double my = (double)ev->xbutton.y / s;
			app->lastEventTime = ev->xbutton.time;
			if (ev->xbutton.button == Button4 || ev->xbutton.button == Button5)
			{
				if (app->contextMenu.open)
				{
					veilUiMenuClose(&app->contextMenu, state->config.reducedMotion);
				}
				FmLayout lay = fmComputeLayout(app);
				double maxScroll = fmTotalContentHeight(app, &lay) - lay.listRect.h;
				veilScrollSetBounds(&app->scroll, maxScroll > 0.0 ? maxScroll : 0.0);
				int dir = (ev->xbutton.button == Button4) ? -1 : 1;
				veilScrollWheel(&app->scroll, dir, 48.0, nowSec);
				if (state->config.reducedMotion)
				{
					veilScrollUpdate(&app->scroll, 0.0, true);
				}
				fmRequestRedraw(app);
			}
			else if (ev->xbutton.button == Button1)
			{
				fmUpdateHoverAndCursor(state, app, mx, my);
				fmHandleLeftClick(state, app, &ev->xbutton, mx, my, nowSec);
			}
			else if (ev->xbutton.button == Button3)
			{
				if (app->infoModal.open)
				{
					fmInfoModalClose(app);
					break;
				}
				if (app->contextMenu.open)
				{
					int actionId = -1;
					VeilUiMenuMouseResult res = veilUiMenuHandleMouseDown(&app->contextMenu, mx, my, state->config.reducedMotion, &actionId);
					if (res == VEIL_MENU_MOUSE_OUTSIDE_DISMISSED)
					{
						fmOpenContextMenuAt(state, app, mx, my, false);
					}
					else
					{
						fmRequestRedraw(app);
					}
				}
				else
				{
					fmOpenContextMenuAt(state, app, mx, my, false);
				}
			}
			else if (ev->xbutton.button == 8 && fmModelGoBack(&app->model))
			{
				veilInputSetText(&app->pathInput, app->model.currentDir);
				fmUpdatePreview(app);
				fmRequestRedraw(app);
			}
			else if (ev->xbutton.button == 9 && fmModelGoForward(&app->model))
			{
				veilInputSetText(&app->pathInput, app->model.currentDir);
				fmUpdatePreview(app);
				fmRequestRedraw(app);
			}
			break;
		}
		case ButtonRelease:
			if (ev->xbutton.button == Button1)
			{
				fmDragHandleRelease(state, app, &ev->xbutton);
			}
			veilInputMouseUp(&app->pathInput);
			veilInputMouseUp(&app->filterInput);
			veilInputMouseUp(&app->promptInput);
			break;
		case KeyPress:
			fmHandleKey(state, app, ev);
			break;
		default:
			break;
	}
}
