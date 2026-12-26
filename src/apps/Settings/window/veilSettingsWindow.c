#include "veilSettingsInternal.h"
#include "state/veilState.h"
#include "veilSettingsSearch.h"
#include "veilSettingsAbout.h"
#include "veilSettingsDisplays.h"
#include "veilSettingsKeyboard.h"
#include "veilSettingsPower.h"
#include "veilSettingsSound.h"
#include "veilSettingsNetwork.h"
#include "services/x11/veilX11.h"
#include "ui/x11/veilUiInputX11.h"

#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

bool veilSettingsIsOpen(void)
{
	return veilSettingsRuntime()->open;
}

bool veilSettingsUpdate(VeilState *state, double dt)
{
	VeilSettingsRuntime *r = veilSettingsRuntime();
	if (!r->open)
	{
		return false;
	}

	bool active = veilSettingsUpdateSprings(state, dt);
	if (veilTokensStepTransition(&r->themeFrom, &r->themeTarget, &state->tokens, &r->themeAnimProgress, dt, state->config.reducedMotion))
	{
		active = true;
	}
	active |= veilSettingsSearchUpdate(state, dt);
	active |= veilSettingsPollWallpaperPicker(state);
	active |= veilScrollUpdate(&r->pageScroll, dt, state->config.reducedMotion);
	double nowSec = veilAnimNowSec();
	bool reduced = state->config.reducedMotion;
	if (r->tab == TAB_SHORTCUTS)
	{
		if (r->customForm.open)
		{
			active |= veilInputUpdate(&r->customForm.labelInput, dt, reduced, nowSec);
			active |= veilInputUpdate(&r->customForm.cmdInput, dt, reduced, nowSec);
		}
		else
		{
			active |= veilScrollUpdate(&r->shortcutScroll, dt, reduced);
			active |= veilSettingsKeyboardUpdate(state, dt);
			active |= veilSettingsShortcutsUpdate(state, dt);
			VeilInput *kbdIn = veilSettingsKeyboardActiveInput();
			if (kbdIn != NULL)
			{
				active |= veilInputUpdate(kbdIn, dt, reduced, nowSec);
			}
			VeilInput *scIn = veilSettingsShortcutsSearchInput();
			if (scIn != NULL)
			{
				active |= veilInputUpdate(scIn, dt, reduced, nowSec);
			}
		}
	}
	active |= veilSettingsDisplaysUpdate(state, dt);
	active |= veilSettingsPowerUpdate(state, dt);
	if (r->tab == TAB_SOUND)
	{
		active |= veilSettingsSoundUpdate(state, dt);
	}
	if (r->tab == TAB_NETWORK)
	{
		active |= veilSettingsNetworkUpdate(state, dt);
	}
	if (r->tab == TAB_LANGUAGE)
	{
		active |= veilSettingsLanguageUpdate(state, dt);
	}
	if (r->tab == TAB_ABOUT)
	{
		active |= veilSettingsAboutUpdate(dt, reduced);
	}
	return active;
}

void veilSettingsClose(VeilState *state)
{
	VeilSettingsRuntime *r = veilSettingsRuntime();
	if (!r->open)
	{
		return;
	}

	r->open = false;
	r->drag = DRAG_NONE;
	r->recordingShortcut = -1;
	r->pendingSync = false;
	veilSettingsDisplaysReset();
	veilSettingsKeyboardReset();
	veilSettingsShortcutsReset();
	veilSettingsLanguageReset();
	veilSettingsPowerReset();
	veilSettingsSoundReset();
	veilSettingsNetworkReset();
	veilSettingsAboutReset();

	if (r->win != None && state->display != NULL)
	{
		Atom propAtom = XInternAtom(state->display, "_GELLIUM_SETTINGS_WIN", False);
		XDeleteProperty(state->display, state->root, propAtom);
		XUnmapWindow(state->display, r->win);
		XFlush(state->display);
	}
}

void veilSettingsOpen(VeilState *state, int monitorIndex)
{
	if (state->monitorCount <= 0)
	{
		return;
	}

	if (monitorIndex < 0 || monitorIndex >= state->monitorCount)
	{
		monitorIndex = state->primaryMonitorIndex;
	}
	if (monitorIndex < 0 || monitorIndex >= state->monitorCount)
	{
		monitorIndex = 0;
	}

	double s = state->uiScale > 0.1 ? state->uiScale : 1.0;
	const VeilMonitor *mon = &state->monitors[monitorIndex];
	int targetW = SET_DEFAULT_W;
	int targetH = SET_DEFAULT_H;
	int maxLogW = (int)llround((double)(mon->width - 32) / s);
	int maxLogH = (int)llround((double)(mon->height - 48) / s) - state->config.barHeight;
	if (maxLogW < targetW)
	{
		targetW = maxLogW > SET_MIN_W ? maxLogW : SET_MIN_W;
	}
	if (maxLogH < targetH)
	{
		targetH = maxLogH > SET_MIN_H ? maxLogH : SET_MIN_H;
	}
	int physW = (int)llround((double)targetW * s);
	int physH = (int)llround((double)targetH * s);

	int x = mon->x + (mon->width - physW) / 2;
	int y = mon->y + (mon->height - physH) / 2;
	if (x < mon->x + 8)
	{
		x = mon->x + 8;
	}
	if (y < mon->y + (int)llround((double)state->config.barHeight * s) + 8)
	{
		y = mon->y + (int)llround((double)state->config.barHeight * s) + 8;
	}

	VeilSettingsRuntime *r = veilSettingsRuntime();
	if (r->win == None)
	{
		r->winW = targetW;
		r->winH = targetH;
		long mask = ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | LeaveWindowMask | KeyPressMask | FocusChangeMask | StructureNotifyMask;
		r->win = veilX11CreateArgbWindow(
			state,
			x,
			y,
			physW,
			physH,
			false,
			VEIL_WINTYPE_NORMAL,
			"veilSettings",
			"Gellium Settings",
			mask
		);
		veilSettingsSetWindowIcon(state->display, r->win, state->tokens.accent);

		r->wmDelete = XInternAtom(state->display, "WM_DELETE_WINDOW", False);
		r->wmSyncRequest = XInternAtom(state->display, "_NET_WM_SYNC_REQUEST", False);
		int syncEv = 0;
		int syncErr = 0;
		r->hasSync = XSyncQueryExtension(state->display, &syncEv, &syncErr) != 0;
		if (r->hasSync)
		{
			int syncMaj = 0;
			int syncMin = 0;
			r->hasSync = XSyncInitialize(state->display, &syncMaj, &syncMin) != 0;
		}
		if (r->hasSync)
		{
			XSyncValue zero;
			XSyncIntToValue(&zero, 0);
			r->syncCounter = XSyncCreateCounter(state->display, zero);
		}
		if (r->syncCounter != None)
		{
			Atom protos[2] = { r->wmDelete, r->wmSyncRequest };
			XSetWMProtocols(state->display, r->win, protos, 2);
			Atom counterAtom = XInternAtom(state->display, "_NET_WM_SYNC_REQUEST_COUNTER", False);
			unsigned long counterId = (unsigned long)r->syncCounter;
			XChangeProperty(state->display, r->win, counterAtom, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)&counterId, 1);
		}
		else
		{
			XSetWMProtocols(state->display, r->win, &r->wmDelete, 1);
		}

		XSizeHints hints;
		memset(&hints, 0, sizeof(hints));
		hints.flags = PMinSize | PPosition;
		hints.min_width = (int)llround((double)SET_MIN_W * s);
		hints.min_height = (int)llround((double)SET_MIN_H * s);
		hints.x = x;
		hints.y = y;
		XSetWMNormalHints(state->display, r->win, &hints);

		if (state->renderer != NULL)
		{
			r->target = veilRenderTargetCreate(state->renderer, r->win, state->argbVisual, 32, physW, physH);
		}
	}
	else
	{
		XMoveWindow(state->display, r->win, x, y);
	}

	if (r->win != None && state->display != NULL)
	{
		Atom propAtom = XInternAtom(state->display, "_GELLIUM_SETTINGS_WIN", False);
		XChangeProperty(state->display, state->root, propAtom, XA_WINDOW, 32, PropModeReplace, (const unsigned char *)&r->win, 1);
	}

	veilSettingsTabsInitCustomForm(state, &r->customForm);
	veilSettingsSyncAnimImmediate(state);
	veilSettingsDisplaysRefresh(state);
	if (r->tab == TAB_SOUND)
	{
		veilSettingsSoundRefresh(state);
	}
	if (r->tab == TAB_NETWORK)
	{
		veilSettingsNetworkRefresh(state);
	}
	veilSettingsKeyboardReset();
	veilSettingsShortcutsReset();
	veilSettingsAboutReset();
	r->recordingShortcut = -1;
	r->open = true;
	XMapRaised(state->display, r->win);
	XSetInputFocus(state->display, r->win, RevertToPointerRoot, CurrentTime);
	veilSettingsRender(state);
}

static void handleConfigureNotify(VeilState *state, const XEvent *ev)
{
	VeilSettingsRuntime *r = veilSettingsRuntime();
	int nw = ev->xconfigure.width;
	int nh = ev->xconfigure.height;
	XEvent next;
	while (XCheckTypedWindowEvent(state->display, r->win, ConfigureNotify, &next))
	{
		nw = next.xconfigure.width;
		nh = next.xconfigure.height;
	}

	double s = state->uiScale > 0.1 ? state->uiScale : 1.0;
	int logW = (int)llround((double)nw / s);
	int logH = (int)llround((double)nh / s);
	bool resized = (nw > 0 && nh > 0 && (logW != r->winW || logH != r->winH));
	if (resized)
	{
		r->winW = logW;
		r->winH = logH;
		if (r->target != NULL)
		{
			veilRenderTargetResize(r->target, nw, nh);
		}
		double cxR = 0.0;
		double cwR = 0.0;
		veilSettingsComputeContentArea(&cxR, &cwR);
		if (r->customForm.open)
		{
			double fwR = cwR - 32.0;
			VeilRect p = veilSettingsShortcutsPopupRect(cxR, cwR, (double)r->winH);
			double cardY = p.y + 98.0;
			veilInputSetBounds(&r->customForm.labelInput, (VeilRect){ cxR + 16.0, cardY + 58.0, fwR, 34.0 });
			veilInputSetBounds(&r->customForm.cmdInput, (VeilRect){ cxR + 16.0, cardY + 120.0, fwR, 34.0 });
		}
		veilSettingsRender(state);
		while (XCheckTypedWindowEvent(state->display, r->win, Expose, &next))
		{
		}
	}

	if (r->pendingSync && r->syncCounter != None)
	{
		if (!resized)
		{
			veilSettingsRender(state);
		}
		XSyncSetCounter(state->display, r->syncCounter, r->pendingSyncVal);
		XFlush(state->display);
		r->pendingSync = false;
	}
}

static void handleMotionNotify(VeilState *state, const XEvent *ev)
{
	VeilSettingsRuntime *r = veilSettingsRuntime();
	XMotionEvent mev = ev->xmotion;
	XEvent next;
	while (XCheckTypedWindowEvent(state->display, r->win, MotionNotify, &next))
	{
		mev = next.xmotion;
	}

	double s = (state && state->uiScale > 0.1) ? state->uiScale : 1.0;
	double mx = (double)mev.x / s;
	double my = (double)mev.y / s;

	if (r->backGestureActive)
	{
		double delta = (r->backGestureEdge < 0) ? (mx - r->backGestureStartX) : (r->backGestureStartX - mx);
		r->backGestureProgress = veilClamp(delta / 72.0, 0.0, 1.0);
		veilSettingsRender(state);
		return;
	}

	if (r->drag != DRAG_NONE)
	{
		veilSettingsApplyDrag(state, mx);
		veilSettingsUpdateCursor(state, mx, my);
		return;
	}

	bool needRedraw = false;
	bool kbdOverlay = (r->tab == TAB_SHORTCUTS && (veilSettingsKeyboardHasOpenPicker() || veilSettingsKeyboardInShortcutsView()));
	int prevSidebar = r->hoveredSidebarTab;
	int nextSidebar = -1;
	double sbW = veilSettingsSidebarWidth();
	if (!kbdOverlay && mx < sbW)
	{
		needRedraw |= veilSettingsSearchMouseMove(state, 10.0, 56.0, sbW - 20.0, (double)r->winH - 110.0, mx, my);
		if (!veilSettingsSearchHasQuery())
		{
			for (int i = 0; i < SETTINGS_TAB_COUNT; i++)
			{
				double ty = veilSettingsSidebarTabY(i, r->winH);
				if (mx >= 10.0 && mx <= sbW - 10.0 && my >= ty && my <= ty + 34.0)
				{
					nextSidebar = i;
					break;
				}
			}
		}
	}
	r->hoveredSidebarTab = nextSidebar;
	bool prevMobBtn = r->hoveredMobileNavBtn;
	r->hoveredMobileNavBtn = veilUiRectContains(veilSettingsMobileNavBtnRect(), mx, my);
	needRedraw |= (prevSidebar != nextSidebar) || (prevMobBtn != r->hoveredMobileNavBtn);

	if (veilSettingsIsMobileLayout() && r->mobileShowNav)
	{
		if (needRedraw)
		{
			veilSettingsRender(state);
		}
		veilSettingsUpdateCursor(state, mx, my);
		return;
	}

	double localY = my - veilSettingsContentOffsetY();
	double ch = veilSettingsContentHeight();

	if (r->tab == TAB_DISPLAYS)
	{
		double cx = 0.0;
		double cw = 0.0;
		veilSettingsComputeContentArea(&cx, &cw);
		needRedraw |= veilSettingsDisplaysMouseMove(state, cx, cw, ch, mx, localY);
	}
	else if (r->tab == TAB_POWER)
	{
		double cx = 0.0;
		double cw = 0.0;
		veilSettingsComputeContentArea(&cx, &cw);
		needRedraw |= veilSettingsPowerMouseMove(state, cx, cw, ch, mx, localY);
	}
	else if (r->tab == TAB_SOUND)
	{
		double cx = 0.0;
		double cw = 0.0;
		veilSettingsComputeContentArea(&cx, &cw);
		needRedraw |= veilSettingsSoundMouseMove(state, cx, cw, ch, mx, localY);
	}
	else if (r->tab == TAB_NETWORK)
	{
		double cx = 0.0;
		double cw = 0.0;
		veilSettingsComputeContentArea(&cx, &cw);
		needRedraw |= veilSettingsNetworkMouseMove(state, cx, cw, ch, mx, localY);
	}
	else if (r->tab == TAB_WALLPAPER)
	{
		double cx = 0.0;
		double cw = 0.0;
		veilSettingsComputeContentArea(&cx, &cw);
		int prevWp = r->hoveredWallpaperItem;
		int nextWp = veilSettingsWallpaperHoverAt(state, cx, cw, mx, localY);
		r->hoveredWallpaperItem = nextWp;
		needRedraw |= (prevWp != nextWp);
	}
	else if (r->tab == TAB_SHORTCUTS)
	{
		double cx = 0.0;
		double cw = 0.0;
		veilSettingsComputeContentArea(&cx, &cw);
		if (!veilSettingsKeyboardInShortcutsView())
		{
			needRedraw |= veilSettingsKeyboardMouseMove(state, cx, cw, ch, mx, localY);
		}
		else
		{
			needRedraw |= veilSettingsShortcutsMouseMove(state, cx, cw, ch, mx, localY, r->shortcutScroll.position, &r->customForm);
		}
	}
	else if (r->tab == TAB_LANGUAGE)
	{
		double cx = 0.0;
		double cw = 0.0;
		veilSettingsComputeContentArea(&cx, &cw);
		needRedraw |= veilSettingsLanguageMouseMove(cx, cw, ch, mx, localY);
	}
	else if (r->tab == TAB_APPEARANCE)
	{
		double cx = 0.0;
		double cw = 0.0;
		veilSettingsComputeContentArea(&cx, &cw);
		needRedraw |= veilSettingsAppearanceMouseMove(cx, cw, ch, mx, localY, r->pageScroll.position);
	}
	else if (r->tab == TAB_DOCK)
	{
		double cx = 0.0;
		double cw = 0.0;
		veilSettingsComputeContentArea(&cx, &cw);
		needRedraw |= veilSettingsDockMouseMove(cx, cw, ch, mx, localY, r->pageScroll.position);
	}
	else if (r->tab == TAB_WINDOWS)
	{
		double cx = 0.0;
		double cw = 0.0;
		veilSettingsComputeContentArea(&cx, &cw);
		needRedraw |= veilSettingsWindowsMouseMove(cx, cw, ch, mx, localY, r->pageScroll.position);
	}
	else if (r->tab == TAB_ABOUT)
	{
		needRedraw |= veilSettingsAboutMouseMove(mx, localY);
	}

	if (needRedraw)
	{
		veilSettingsRender(state);
	}

	veilSettingsUpdateCursor(state, mx, my);
}

static bool handleButtonPress(VeilState *state, const XEvent *ev, double nowSec)
{
	VeilSettingsRuntime *r = veilSettingsRuntime();
	double s = (state && state->uiScale > 0.1) ? state->uiScale : 1.0;
	double mx = (double)ev->xbutton.x / s;
	double my = (double)ev->xbutton.y / s;

	if ((r->tab == TAB_APPEARANCE || r->tab == TAB_DOCK || r->tab == TAB_WINDOWS) && (ev->xbutton.button == Button4 || ev->xbutton.button == Button5))
	{
		double ch = veilSettingsContentHeight();
		double maxS = 0.0;
		if (r->tab == TAB_APPEARANCE)
		{
			maxS = veilSettingsAppearanceMaxScroll(ch);
		}
		else if (r->tab == TAB_DOCK)
		{
			maxS = veilSettingsDockMaxScroll(ch);
		}
		else
		{
			maxS = veilSettingsWindowsMaxScroll(ch);
		}
		veilScrollSetBounds(&r->pageScroll, maxS);
		int dir = ev->xbutton.button == Button4 ? -1 : 1;
		if (veilScrollWheel(&r->pageScroll, dir, 48.0, nowSec) && state->config.reducedMotion)
		{
			veilSettingsRender(state);
		}
		return true;
	}

	if (r->tab == TAB_DISPLAYS && (ev->xbutton.button == Button4 || ev->xbutton.button == Button5))
	{
		int delta = ev->xbutton.button == Button4 ? -1 : 1;
		double cx = 0.0;
		double cw = 0.0;
		veilSettingsComputeContentArea(&cx, &cw);
		if (veilSettingsDisplaysScroll(state, cx, cw, (double)r->winH, mx, my, delta))
		{
			veilSettingsRender(state);
		}
		veilSettingsUpdateCursor(state, mx, my);
		return true;
	}

	if (r->tab == TAB_DISPLAYS && ev->xbutton.button == Button2)
	{
		double cx = 0.0;
		double cw = 0.0;
		veilSettingsComputeContentArea(&cx, &cw);
		int dummyDrag = 0;
		if (veilSettingsDisplaysMouseDown(state, cx, cw, (double)r->winH, mx, my, Button2, &dummyDrag))
		{
			veilSettingsRender(state);
			veilSettingsUpdateCursor(state, mx, my);
		}
		return true;
	}

	if (r->tab == TAB_ABOUT && (ev->xbutton.button == Button4 || ev->xbutton.button == Button5))
	{
		double cx = 0.0;
		double cw = 0.0;
		veilSettingsComputeContentArea(&cx, &cw);
		if (mx >= cx)
		{
			int delta = ev->xbutton.button == Button4 ? -1 : 1;
			if (veilSettingsAboutWheel(delta, mx, my) && state->config.reducedMotion)
			{
				veilSettingsAboutUpdate(0.0, true);
				veilSettingsRender(state);
			}
			veilSettingsUpdateCursor(state, mx, my);
			return true;
		}
	}

	if (r->tab == TAB_SHORTCUTS && !r->customForm.open && (ev->xbutton.button == Button4 || ev->xbutton.button == Button5))
	{
		int dir = ev->xbutton.button == Button4 ? -1 : 1;
		if (veilSettingsShortcutsScroll(state, (double)r->winH, dir, &r->shortcutScroll) && state->config.reducedMotion)
		{
			veilSettingsRender(state);
		}
		return true;
	}

	if (r->tab == TAB_LANGUAGE && (ev->xbutton.button == Button4 || ev->xbutton.button == Button5))
	{
		int dir = ev->xbutton.button == Button4 ? -1 : 1;
		if (veilSettingsLanguageScroll(state, (double)r->winH, dir) && state->config.reducedMotion)
		{
			veilSettingsRender(state);
		}
		return true;
	}

	if (r->tab == TAB_SOUND && (ev->xbutton.button == Button4 || ev->xbutton.button == Button5))
	{
		int dir = ev->xbutton.button == Button4 ? -1 : 1;
		if (veilSettingsSoundScroll(state, (double)r->winH, dir) && state->config.reducedMotion)
		{
			veilSettingsRender(state);
		}
		return true;
	}

	if (r->tab == TAB_NETWORK && (ev->xbutton.button == Button4 || ev->xbutton.button == Button5))
	{
		int dir = ev->xbutton.button == Button4 ? -1 : 1;
		if (veilSettingsNetworkScroll(state, (double)r->winH, dir) && state->config.reducedMotion)
		{
			veilSettingsRender(state);
		}
		return true;
	}

	if (ev->xbutton.button == 8)
	{
		if (veilSettingsNavigateBack(state))
		{
			veilSettingsRender(state);
			veilSettingsUpdateCursor(state, mx, my);
		}
		return true;
	}

	if (ev->xbutton.button != Button1)
	{
		return true;
	}

	double sbW = veilSettingsSidebarWidth();

	if (veilSettingsIsMobileLayout() && !r->mobileShowNav && my < 48.0)
	{
		if (veilUiRectContains(veilSettingsMobileNavBtnRect(), mx, my))
		{
			if (veilSettingsNavigateBack(state))
			{
				veilSettingsRender(state);
				veilSettingsUpdateCursor(state, mx, my);
			}
		}
		return true;
	}

	if ((mx <= 20.0 || mx >= (double)r->winW - 20.0) && veilSettingsCanNavigateBack())
	{
		r->backGestureActive = true;
		r->backGestureEdge = (mx <= 20.0) ? -1 : 1;
		r->backGestureStartX = mx;
		r->backGestureStartY = my;
		r->backGestureProgress = 0.0;
		return true;
	}

	if (r->tab == TAB_SHORTCUTS && (veilSettingsKeyboardHasOpenPicker() || veilSettingsKeyboardInShortcutsView()))
	{
		bool shiftHeld = (ev->xbutton.state & ShiftMask) != 0;
		double localY = my - veilSettingsContentOffsetY();
		veilSettingsHandleContentClick(state, mx, localY, shiftHeld);
		veilSettingsUpdate(state, 0.008);
		veilSettingsRender(state);
		veilSettingsUpdateCursor(state, mx, my);
		return true;
	}

	if (mx < sbW)
	{
		SettingsTab searchTab = r->tab;
		if (veilSettingsSearchMouseDown(state, 10.0, 56.0, sbW - 20.0, (double)r->winH - 110.0, mx, my, (ev->xbutton.state & ShiftMask) != 0, &searchTab))
		{
			if (searchTab != r->tab)
			{
				r->tab = searchTab;
				r->mobileShowNav = false;
				r->hoveredSidebarTab = -1;
				r->recordingShortcut = -1;
				veilScrollInit(&r->pageScroll, 0.22);
				veilSettingsTabsInitCustomForm(state, &r->customForm);
				veilSettingsDisplaysReset();
				veilSettingsKeyboardReset();
				veilSettingsShortcutsReset();
				veilSettingsLanguageReset();
				veilSettingsPowerReset();
				veilSettingsSoundReset();
	veilSettingsNetworkReset();
				veilSettingsAboutReset();
				if (r->tab == TAB_DISPLAYS)
				{
					veilSettingsDisplaysRefresh(state);
				}
				else if (r->tab == TAB_SOUND)
				{
					veilSettingsSoundRefresh(state);
				}
				else if (r->tab == TAB_NETWORK)
				{
					veilSettingsNetworkRefresh(state);
				}
				else if (r->tab == TAB_LANGUAGE)
				{
					veilSettingsLanguageRefresh();
				}
			}
			veilSettingsUpdate(state, 0.008);
			veilSettingsRender(state);
			veilSettingsUpdateCursor(state, mx, my);
			return true;
		}
		if (veilSettingsSearchHasQuery())
		{
			return true;
		}
		for (int i = 0; i < SETTINGS_TAB_COUNT; i++)
		{
			double ty = veilSettingsSidebarTabY(i, r->winH);
			if (mx >= 10.0 && mx <= sbW - 10.0 && my >= ty && my <= ty + 34.0)
			{
				r->tab = (SettingsTab)i;
				r->mobileShowNav = false;
				r->hoveredSidebarTab = -1;
				r->recordingShortcut = -1;
				veilScrollInit(&r->pageScroll, 0.22);
				veilSettingsTabsInitCustomForm(state, &r->customForm);
				veilSettingsDisplaysReset();
				veilSettingsKeyboardReset();
				veilSettingsShortcutsReset();
				veilSettingsLanguageReset();
				veilSettingsPowerReset();
				veilSettingsSoundReset();
	veilSettingsNetworkReset();
				veilSettingsAboutReset();
				if (r->tab == TAB_DISPLAYS)
				{
					veilSettingsDisplaysRefresh(state);
				}
				else if (r->tab == TAB_SOUND)
				{
					veilSettingsSoundRefresh(state);
				}
				else if (r->tab == TAB_NETWORK)
				{
					veilSettingsNetworkRefresh(state);
				}
				else if (r->tab == TAB_LANGUAGE)
				{
					veilSettingsLanguageRefresh();
				}
				veilSettingsUpdate(state, 0.008);
				veilSettingsRender(state);
				veilSettingsUpdateCursor(state, mx, my);
				return true;
			}
		}
		return true;
	}

	veilSettingsHandleContentClick(state, mx, my, (ev->xbutton.state & ShiftMask) != 0);
	veilSettingsUpdate(state, 0.008);
	veilSettingsRender(state);
	veilSettingsUpdateCursor(state, mx, my);
	return true;
}

Window veilSettingsWindow(void)
{
	return veilSettingsRuntime()->win;
}

bool veilSettingsHandleEvent(VeilState *state, const XEvent *ev)
{
	VeilSettingsRuntime *r = veilSettingsRuntime();
	double nowSec = veilAnimNowSec();
	VeilInput *activeInput = NULL;
	if (r->open)
	{
		activeInput = veilSettingsSearchActiveInput();
		if (activeInput == NULL && r->tab == TAB_SHORTCUTS)
		{
			activeInput = veilSettingsTabsActiveCustomInput(&r->customForm);
			if (activeInput == NULL)
			{
				activeInput = veilSettingsKeyboardActiveInput();
			}
			if (activeInput == NULL && veilSettingsKeyboardInShortcutsView())
			{
				activeInput = veilSettingsShortcutsSearchInput();
			}
		}
	}

	bool pasteChanged = false;
	if (veilInputX11HandleSelectionEvent(state->display, ev, activeInput, nowSec, &pasteChanged))
	{
		if (pasteChanged && r->open)
		{
			veilSettingsRender(state);
		}
		return true;
	}

	if (!r->open || !veilX11EventMatchesWindow(ev, r->win))
	{
		return false;
	}

	if (ev->type == ConfigureNotify)
	{
		handleConfigureNotify(state, ev);
		return true;
	}
	if (ev->type == ClientMessage && (Atom)ev->xclient.data.l[0] == r->wmSyncRequest)
	{
		XSyncIntsToValue(&r->pendingSyncVal, (unsigned int)ev->xclient.data.l[2], (int)ev->xclient.data.l[3]);
		r->pendingSync = true;
		return true;
	}
	if (ev->type == ClientMessage && (Atom)ev->xclient.data.l[0] == r->wmDelete)
	{
		veilSettingsClose(state);
		return true;
	}
	if (ev->type == Expose && ev->xexpose.count == 0)
	{
		veilSettingsRender(state);
		if (r->pendingSync && r->syncCounter != None)
		{
			XSyncSetCounter(state->display, r->syncCounter, r->pendingSyncVal);
			XFlush(state->display);
			r->pendingSync = false;
		}
		return true;
	}
	if (ev->type == FocusOut && ev->xfocus.mode == NotifyNormal)
	{
		if (r->customForm.open)
		{
			r->customForm.activeField = VEIL_CS_FIELD_NONE;
			veilInputSetFocus(&r->customForm.labelInput, false, nowSec, state->config.reducedMotion);
			veilInputSetFocus(&r->customForm.cmdInput, false, nowSec, state->config.reducedMotion);
		}
		veilSettingsRender(state);
		return true;
	}
	if (ev->type == KeyPress)
	{
		return veilSettingsHandleKeyPress(state, ev);
	}
	if (ev->type == ButtonRelease && (ev->xbutton.button == Button1 || ev->xbutton.button == Button2))
	{
		double s = (state && state->uiScale > 0.1) ? state->uiScale : 1.0;
		double bx = (double)ev->xbutton.x / s;
		double by = (double)ev->xbutton.y / s;
		if (ev->xbutton.button == Button1 && r->backGestureActive)
		{
			bool trigger = r->backGestureProgress >= 0.75;
			r->backGestureActive = false;
			r->backGestureProgress = 0.0;
			if (trigger)
			{
				veilSettingsNavigateBack(state);
			}
			veilSettingsRender(state);
			veilSettingsUpdateCursor(state, bx, by);
			return true;
		}
		if (ev->xbutton.button == Button1)
		{
			veilSettingsSearchMouseUp();
			veilSettingsShortcutsMouseUp(&r->customForm);
			veilSettingsKeyboardMouseUp(state);
			if (r->tab == TAB_SOUND)
			{
				veilSettingsSoundMouseUp(state);
			}
			if (r->tab == TAB_NETWORK)
			{
				veilSettingsNetworkMouseUp(state);
			}
		}
		if (r->tab == TAB_DISPLAYS)
		{
			double cx = 0.0;
			double cw = 0.0;
			veilSettingsComputeContentArea(&cx, &cw);
			if (veilSettingsDisplaysMouseUp(state, cx, cw, (double)r->winH, bx))
			{
				veilSettingsUpdate(state, 0.008);
				veilSettingsRender(state);
			}
		}
		if (ev->xbutton.button == Button1 && r->drag != DRAG_NONE)
		{
			veilSettingsFinishDrag(state, bx);
		}
		veilSettingsUpdateCursor(state, bx, by);
		return true;
	}
	if (ev->type == LeaveNotify)
	{
		bool redraw = (r->hoveredSidebarTab >= 0 || r->hoveredWallpaperItem >= 0);
		r->hoveredSidebarTab = -1;
		r->hoveredWallpaperItem = -1;
		if (r->drag == DRAG_NONE && r->lastCursor != VEIL_CURSOR_DEFAULT)
		{
			r->lastCursor = VEIL_CURSOR_DEFAULT;
			veilX11SetWindowCursor(state, r->win, VEIL_CURSOR_DEFAULT);
		}
		if (redraw)
		{
			veilSettingsRender(state);
		}
		return true;
	}
	if (ev->type == MotionNotify)
	{
		handleMotionNotify(state, ev);
		return true;
	}
	if (ev->type == ButtonPress)
	{
		return handleButtonPress(state, ev, nowSec);
	}

	return true;
}

void veilSettingsDestroy(VeilState *state)
{
	VeilSettingsRuntime *r = veilSettingsRuntime();
	veilSettingsClose(state);
	veilSettingsCleanupWallpaperPicker();
	veilSettingsWallpaperCleanup();
	veilSettingsSoundShutdown();
	veilSettingsNetworkShutdown();
	if (r->target != NULL)
	{
		veilRenderTargetDestroy(r->target);
		r->target = NULL;
	}
	if (r->syncCounter != None && state->display != NULL)
	{
		XSyncDestroyCounter(state->display, r->syncCounter);
		r->syncCounter = None;
	}
	r->pendingSync = false;
	if (r->win != None)
	{
		veilInputX11ForgetWindow(r->win);
		if (state->display != NULL)
		{
			XDestroyWindow(state->display, r->win);
		}
		r->win = None;
	}
}
