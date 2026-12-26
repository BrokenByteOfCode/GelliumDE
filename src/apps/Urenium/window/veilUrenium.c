#define _POSIX_C_SOURCE 200809L

#include "veilUreniumInternal.h"
#include "state/veilState.h"
#include "services/apps/veilApps.h"
#include "services/x11/veilX11.h"
#include "ui/veilUi.h"

#include <X11/Xatom.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static UreniumWin gHomes[URENIUM_MAX_MONITORS];
static int gHomeCount = 0;
static UreniumShared gShared;

static void toggleLocatorProcess(VeilState *state, int monitorIndex)
{
	if (state != NULL && state->display != NULL && state->root != None)
	{
		Atom atom = XInternAtom(state->display, "_GELLIUM_LOCATOR_PID", False);
		Atom actualType = None;
		int actualFormat = 0;
		unsigned long itemCount = 0;
		unsigned long bytesAfter = 0;
		unsigned char *data = NULL;
		if (XGetWindowProperty(state->display, state->root, atom, 0, 1, False, XA_CARDINAL, &actualType, &actualFormat, &itemCount, &bytesAfter, &data) == Success)
		{
			if (data != NULL && itemCount >= 1 && actualFormat == 32)
			{
				pid_t pid = (pid_t)(*(const unsigned long *)data);
				XFree(data);
				if (pid > 0 && kill(pid, 0) == 0)
				{
					kill(pid, SIGTERM);
					return;
				}
			}
			else if (data != NULL)
			{
				XFree(data);
			}
		}
	}

	char exeBuf[VEIL_PATH_MAX];
	const char *exe = "gellium-locator";
	ssize_t n = readlink("/proc/self/exe", exeBuf, sizeof(exeBuf) - 1);
	if (n > 0)
	{
		exeBuf[n] = '\0';
		char *slash = strrchr(exeBuf, '/');
		if (slash != NULL)
		{
			size_t dirLen = (size_t)(slash - exeBuf);
			if (dirLen + 1 + strlen("gellium-locator") < sizeof(exeBuf))
			{
				strcpy(exeBuf + dirLen + 1, "gellium-locator");
				if (access(exeBuf, X_OK) == 0)
				{
					exe = exeBuf;
				}
			}
		}
	}

	char monArg[16];
	snprintf(monArg, sizeof(monArg), "%d", monitorIndex);
	pid_t pid = fork();
	if (pid == 0)
	{
		if (monitorIndex >= 0)
		{
			const char *argv[] = { exe, "--monitor", monArg, NULL };
			execvp(exe, (char *const *)argv);
		}
		else
		{
			const char *argv[] = { exe, NULL };
			execvp(exe, (char *const *)argv);
		}
		_exit(127);
	}
}

static void syncArtImage(void)
{
	const char *nextPath = gShared.media.active ? gShared.media.artPath : "";
	if (strcmp(gShared.artPath, nextPath) == 0)
	{
		return;
	}
	if (gShared.artImg != NULL)
	{
		veilImageDestroy(gShared.artImg);
		gShared.artImg = NULL;
	}
	snprintf(gShared.artPath, sizeof(gShared.artPath), "%s", nextPath);
	if (nextPath[0] != '\0')
	{
		gShared.artImg = veilImageLoadFile(nextPath);
	}
}

static bool pollMediaState(void)
{
	VeilMediaInfo next;
	veilMediaQuery(&next);
	bool changed = (next.active != gShared.media.active ||
		next.isPlaying != gShared.media.isPlaying ||
		strcmp(next.title, gShared.media.title) != 0 ||
		strcmp(next.artist, gShared.media.artist) != 0 ||
		strcmp(next.appName, gShared.media.appName) != 0 ||
		strcmp(next.artPath, gShared.media.artPath) != 0);
	gShared.media = next;
	syncArtImage();
	return changed;
}

static int findHit(const UreniumWin *hw, double mx, double my)
{
	for (int i = 0; i < hw->hitCount; i++)
	{
		if (veilUiRectContains(hw->hits[i].rect, mx, my))
		{
			return i;
		}
	}
	return -1;
}

static bool hitIsInteractive(const UreniumHit *hit)
{
	if (hit->kind == URENIUM_HIT_MEDIA_PREV || hit->kind == URENIUM_HIT_MEDIA_PLAY || hit->kind == URENIUM_HIT_MEDIA_NEXT)
	{
		return gShared.media.active;
	}
	return hit->kind != URENIUM_HIT_NONE;
}

static void setHomePage(VeilState *state, UreniumWin *hw, int nextPage, int maxPage)
{
	if (nextPage < 0)
	{
		nextPage = 0;
	}
	if (nextPage > maxPage)
	{
		nextPage = maxPage;
	}
	hw->currentPage = nextPage;
	hw->pageSpring.target = (double)nextPage;
	if (state->config.reducedMotion)
	{
		hw->pageSpring.value = (double)nextPage;
		hw->pageSpring.velocity = 0.0;
	}
	ureniumRenderWin(state, hw, &gShared);
	XFlush(state->display);
}

static void updateIconDropTarget(UreniumWin *hw, double mx, double my)
{
	hw->dropRemove = (my < 48.0);
	if (hw->dropRemove)
	{
		hw->dropTargetSlot = -1;
		return;
	}
	hw->dropTargetSlot = ureniumFindSlotAt(hw->currentPage, (double)hw->width, (double)hw->height, mx, my);
}

void ureniumRebuild(VeilState *state)
{
	ureniumDestroy(state);
	if (state == NULL || state->display == NULL)
	{
		return;
	}

	ureniumLayoutEnsure(state, &gShared.layout);
	pollMediaState();
	snprintf(gShared.lastClock, sizeof(gShared.lastClock), "%s", state->metrics.clockText);

	Atom typeAtom = XInternAtom(state->display, "_NET_WM_WINDOW_TYPE", False);
	Atom desktopAtom = XInternAtom(state->display, "_NET_WM_WINDOW_TYPE_DESKTOP", False);
	double s = state->uiScale > 0.1 ? state->uiScale : 1.0;

	for (int i = 0; i < state->monitorCount && gHomeCount < URENIUM_MAX_MONITORS; i++)
	{
		const VeilMonitor *mon = &state->monitors[i];
		int logMonW = (int)llround((double)mon->width / s);
		if (logMonW >= 600)
		{
			continue;
		}
		int physBarH = (int)llround((double)state->config.barHeight * s);
		int physDockH = (int)llround((double)(state->config.dockIconSize + 34) * s);
		int physW = mon->width;
		int physH = mon->height - physBarH - physDockH;
		int logW = (int)llround((double)physW / s);
		int logH = (int)llround((double)physH / s);
		if (logW < 220 || logH < 320)
		{
			continue;
		}

		UreniumWin *hw = &gHomes[gHomeCount];
		memset(hw, 0, sizeof(*hw));
		hw->monitorIndex = i;
		hw->width = logW;
		hw->height = logH;
		hw->hoveredHit = -1;
		hw->pressSlot = -1;
		hw->dragSrcSlot = -1;
		hw->dragAppIdx = -1;
		hw->dropTargetSlot = -1;
		veilSpringInit(&hw->pageSpring, 0.0, 260.0, 26.0);

		long mask = ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | LeaveWindowMask;
		hw->win = veilX11CreateArgbWindow(state, mon->x, mon->y + physBarH, physW, physH, true, VEIL_WINTYPE_NORMAL, "veilMobileHome", "Urenium", mask);
		if (hw->win == None)
		{
			continue;
		}
		XChangeProperty(state->display, hw->win, typeAtom, XA_ATOM, 32, PropModeReplace, (const unsigned char *)&desktopAtom, 1);
		hw->target = veilRenderTargetCreate(state->renderer, hw->win, state->argbVisual, 32, physW, physH);
		ureniumRenderWin(state, hw, &gShared);
		XLowerWindow(state->display, hw->win);
		XMapWindow(state->display, hw->win);
		XLowerWindow(state->display, hw->win);
		gHomeCount++;
	}
	XFlush(state->display);
}

void ureniumInit(VeilState *state)
{
	ureniumRebuild(state);
}

bool ureniumUpdate(VeilState *state, double dt)
{
	if (gHomeCount == 0 || state == NULL)
	{
		return false;
	}
	bool dirty = false;
	bool animating = false;
	if (strcmp(gShared.lastClock, state->metrics.clockText) != 0)
	{
		snprintf(gShared.lastClock, sizeof(gShared.lastClock), "%s", state->metrics.clockText);
		dirty = true;
	}
	gShared.mediaTimer += dt;
	if (gShared.mediaTimer >= 0.7)
	{
		gShared.mediaTimer = 0.0;
		dirty |= pollMediaState();
	}

	double nowSec = veilAnimNowSec();
	for (int i = 0; i < gHomeCount; i++)
	{
		UreniumWin *hw = &gHomes[i];
		if (hw->dragActive && hw->dragMode == 0 && hw->pressSlot >= 0)
		{
			if (nowSec - hw->pressTime >= 0.28)
			{
				const char *appId = gShared.layout.slots[hw->currentPage][hw->pressSlot];
				int appIdx = ureniumLayoutResolveAppIndex(state, appId);
				if (appIdx >= 0)
				{
					hw->dragMode = 3;
					hw->dragSrcPage = hw->currentPage;
					hw->dragSrcSlot = hw->pressSlot;
					snprintf(hw->dragAppId, sizeof(hw->dragAppId), "%s", appId);
					hw->dragAppIdx = appIdx;
					hw->dragCurX = hw->dragStartX;
					hw->dragCurY = hw->dragStartY;
					updateIconDropTarget(hw, hw->dragCurX, hw->dragCurY);
					veilX11SetWindowCursor(state, hw->win, VEIL_CURSOR_GRABBING);
					dirty = true;
				}
			}
			animating = true;
		}
		if (hw->dragActive && hw->dragMode == 3)
		{
			int dir = 0;
			if (hw->dragCurX < 28.0 && hw->currentPage > 0)
			{
				dir = -1;
			}
			else if (hw->dragCurX > (double)hw->width - 28.0 && hw->currentPage < URENIUM_MAX_PAGES - 1)
			{
				dir = 1;
			}
			if (dir != 0 && dir == hw->edgeHoldDir)
			{
				hw->edgeHoldTimer += dt;
				if (hw->edgeHoldTimer >= 0.45)
				{
					hw->edgeHoldTimer = 0.0;
					int maxP = gShared.layout.pageCount < URENIUM_MAX_PAGES ? gShared.layout.pageCount : URENIUM_MAX_PAGES - 1;
					setHomePage(state, hw, hw->currentPage + dir, maxP);
					updateIconDropTarget(hw, hw->dragCurX, hw->dragCurY);
					dirty = true;
				}
				animating = true;
			}
			else
			{
				hw->edgeHoldDir = dir;
				hw->edgeHoldTimer = 0.0;
			}
		}
		if (!hw->dragActive || hw->dragMode != 1)
		{
			if (veilSpringStep(&hw->pageSpring, dt, state->config.reducedMotion))
			{
				dirty = true;
				animating = true;
			}
		}
	}
	if (dirty)
	{
		ureniumRender(state);
	}
	return animating;
}

void ureniumRender(VeilState *state)
{
	if (state == NULL || state->display == NULL)
	{
		return;
	}
	for (int i = 0; i < gHomeCount; i++)
	{
		ureniumRenderWin(state, &gHomes[i], &gShared);
	}
	XFlush(state->display);
}

bool ureniumHandleEvent(VeilState *state, const XEvent *ev)
{
	double s = (state && state->uiScale > 0.1) ? state->uiScale : 1.0;
	for (int i = 0; i < gHomeCount; i++)
	{
		UreniumWin *hw = &gHomes[i];
		if (!veilX11EventMatchesWindow(ev, hw->win))
		{
			continue;
		}
		if (ev->type == Expose && ev->xexpose.count == 0)
		{
			ureniumRenderWin(state, hw, &gShared);
			XFlush(state->display);
			return true;
		}
		if (ev->type == MotionNotify)
		{
			double mx = (double)ev->xmotion.x / s;
			double my = (double)ev->xmotion.y / s;
			if (hw->dragActive)
			{
				hw->dragCurX = mx;
				hw->dragCurY = my;
				if (hw->dragMode == 3)
				{
					updateIconDropTarget(hw, mx, my);
					ureniumRenderWin(state, hw, &gShared);
					XFlush(state->display);
					return true;
				}
				double dx = mx - hw->dragStartX;
				double dy = my - hw->dragStartY;
				if (hw->dragMode == 0)
				{
					if (fabs(dx) > 8.0 && fabs(dx) >= fabs(dy))
					{
						hw->dragMode = 1;
					}
					else if (fabs(dy) > 10.0)
					{
						hw->dragMode = 2;
					}
				}
				if (hw->dragMode == 1)
				{
					double maxP = (double)(gShared.layout.pageCount - 1);
					double p = hw->dragStartPage - dx / (double)hw->width;
					hw->pageSpring.value = veilClamp(p, -0.25, maxP + 0.25);
					hw->pageSpring.velocity = 0.0;
					ureniumRenderWin(state, hw, &gShared);
					XFlush(state->display);
				}
				return true;
			}
			int next = findHit(hw, mx, my);
			if (next != hw->hoveredHit)
			{
				hw->hoveredHit = next;
				bool hand = (next >= 0) && hitIsInteractive(&hw->hits[next]);
				veilX11SetWindowCursor(state, hw->win, hand ? VEIL_CURSOR_HAND : VEIL_CURSOR_DEFAULT);
				ureniumRenderWin(state, hw, &gShared);
				XFlush(state->display);
			}
			return true;
		}
		if (ev->type == LeaveNotify)
		{
			if (hw->hoveredHit != -1)
			{
				hw->hoveredHit = -1;
				veilX11SetWindowCursor(state, hw->win, VEIL_CURSOR_DEFAULT);
				ureniumRenderWin(state, hw, &gShared);
				XFlush(state->display);
			}
			return true;
		}
		if (ev->type == ButtonPress)
		{
			double mx = (double)ev->xbutton.x / s;
			double my = (double)ev->xbutton.y / s;
			if (ev->xbutton.button == Button4 || ev->xbutton.button == Button5)
			{
				int dir = ev->xbutton.button == Button4 ? -1 : 1;
				setHomePage(state, hw, hw->currentPage + dir, gShared.layout.pageCount - 1);
				return true;
			}
			if (ev->xbutton.button == Button3)
			{
				int slot = ureniumFindSlotAt(hw->currentPage, (double)hw->width, (double)hw->height, mx, my);
				if (slot >= 0)
				{
					if (gShared.layout.slots[hw->currentPage][slot][0] != '\0')
					{
						ureniumLayoutRemove(&gShared.layout, hw->currentPage, slot);
					}
					else
					{
						ureniumLayoutAddMissingApp(state, &gShared.layout, hw->currentPage, slot);
					}
					if (hw->currentPage >= gShared.layout.pageCount)
					{
						setHomePage(state, hw, gShared.layout.pageCount - 1, gShared.layout.pageCount - 1);
					}
					else
					{
						ureniumRenderWin(state, hw, &gShared);
						XFlush(state->display);
					}
				}
				return true;
			}
			if (ev->xbutton.button == Button1)
			{
				hw->dragActive = true;
				hw->dragMode = 0;
				hw->dragStartX = mx;
				hw->dragStartY = my;
				hw->dragCurX = mx;
				hw->dragCurY = my;
				hw->dragStartPage = (double)hw->currentPage;
				hw->pressTime = veilAnimNowSec();
				hw->pressSlot = ureniumFindSlotAt(hw->currentPage, (double)hw->width, (double)hw->height, mx, my);
				hw->dragSrcPage = -1;
				hw->dragSrcSlot = -1;
				hw->dragAppIdx = -1;
				hw->dropTargetSlot = -1;
				hw->dropRemove = false;
				hw->edgeHoldDir = 0;
				hw->edgeHoldTimer = 0.0;
			}
			return true;
		}
		if (ev->type == ButtonRelease && ev->xbutton.button == Button1 && hw->dragActive)
		{
			double mx = (double)ev->xbutton.x / s;
			double my = (double)ev->xbutton.y / s;
			int mode = hw->dragMode;
			hw->dragActive = false;
			hw->dragMode = 0;
			hw->pressSlot = -1;
			veilX11SetWindowCursor(state, hw->win, VEIL_CURSOR_DEFAULT);
			if (mode == 3)
			{
				if (hw->dropRemove)
				{
					ureniumLayoutRemove(&gShared.layout, hw->dragSrcPage, hw->dragSrcSlot);
				}
				else if (hw->dropTargetSlot >= 0)
				{
					ureniumLayoutMoveOrSwap(&gShared.layout, hw->dragSrcPage, hw->dragSrcSlot, hw->currentPage, hw->dropTargetSlot);
				}
				hw->dragSrcPage = -1;
				hw->dragSrcSlot = -1;
				hw->dragAppIdx = -1;
				hw->dropTargetSlot = -1;
				hw->dropRemove = false;
				if (hw->currentPage >= gShared.layout.pageCount)
				{
					setHomePage(state, hw, gShared.layout.pageCount - 1, gShared.layout.pageCount - 1);
				}
				else
				{
					ureniumRenderWin(state, hw, &gShared);
					XFlush(state->display);
				}
				return true;
			}
			if (mode == 1)
			{
				double dx = mx - hw->dragStartX;
				int next = hw->currentPage;
				if (dx <= -36.0)
				{
					next++;
				}
				else if (dx >= 36.0)
				{
					next--;
				}
				setHomePage(state, hw, next, gShared.layout.pageCount - 1);
				return true;
			}
			if (mode == 2)
			{
				if (hw->dragStartY - my >= 36.0)
				{
					toggleLocatorProcess(state, hw->monitorIndex);
				}
				return true;
			}
			int hitIdx = findHit(hw, mx, my);
			if (hitIdx >= 0)
			{
				const UreniumHit *hit = &hw->hits[hitIdx];
				if (hit->kind == URENIUM_HIT_MEDIA_PREV && gShared.media.active)
				{
					veilMediaPrev(&gShared.media);
					gShared.mediaTimer = 0.55;
				}
				else if (hit->kind == URENIUM_HIT_MEDIA_PLAY && gShared.media.active)
				{
					veilMediaTogglePlayPause(&gShared.media);
					gShared.mediaTimer = 0.55;
				}
				else if (hit->kind == URENIUM_HIT_MEDIA_NEXT && gShared.media.active)
				{
					veilMediaNext(&gShared.media);
					gShared.mediaTimer = 0.55;
				}
				else if (hit->kind == URENIUM_HIT_SEARCH)
				{
					toggleLocatorProcess(state, hw->monitorIndex);
				}
				else if (hit->kind == URENIUM_HIT_APP && hit->index >= 0 && hit->index < state->appCount)
				{
					veilAppsLaunch(&state->apps[hit->index]);
				}
				else if (hit->kind == URENIUM_HIT_DOT)
				{
					setHomePage(state, hw, hit->index, gShared.layout.pageCount - 1);
				}
			}
			return true;
		}
		return true;
	}
	return false;
}

void ureniumDestroy(VeilState *state)
{
	for (int i = 0; i < gHomeCount; i++)
	{
		if (gHomes[i].target != NULL)
		{
			veilRenderTargetDestroy(gHomes[i].target);
		}
		if (gHomes[i].win != None && state != NULL && state->display != NULL)
		{
			XDestroyWindow(state->display, gHomes[i].win);
		}
	}
	gHomeCount = 0;
	if (gShared.artImg != NULL)
	{
		veilImageDestroy(gShared.artImg);
		gShared.artImg = NULL;
	}
	gShared.artPath[0] = '\0';
}
