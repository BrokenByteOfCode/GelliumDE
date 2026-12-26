#include "components/osd/veilOsdInternal.h"
#include "state/veilState.h"
#include "components/control/veilControl.h"
#include "services/system/veilSystem.h"
#include "services/x11/veilX11.h"
#include "ui/veilUi.h"

#include <X11/Xatom.h>
#include <string.h>

OsdState gOsd;

static void setWindowOpacity(Display *dpy, Window win, double opacity)
{
	if (dpy == NULL || win == None)
	{
		return;
	}
	if (opacity < 0.0)
	{
		opacity = 0.0;
	}
	if (opacity > 1.0)
	{
		opacity = 1.0;
	}
	unsigned long card = (unsigned long)(opacity * (double)0xFFFFFFFFUL + 0.5);
	if (card == gOsd.lastOpacityCard)
	{
		return;
	}
	gOsd.lastOpacityCard = card;
	Atom atom = XInternAtom(dpy, "_NET_WM_WINDOW_OPACITY", False);
	XChangeProperty(dpy, win, atom, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)&card, 1);
	XFlush(dpy);
}

static void ensureOsdWindow(VeilState *state, int targetW, int targetH, int requestedMonitor)
{
	int monIdx = requestedMonitor;
	if (monIdx < 0 || monIdx >= state->monitorCount)
	{
		monIdx = state->cursorMonitorIndex;
	}
	if (monIdx < 0 || monIdx >= state->monitorCount)
	{
		monIdx = state->primaryMonitorIndex;
	}
	if (monIdx < 0 || monIdx >= state->monitorCount)
	{
		monIdx = 0;
	}
	gOsd.monitor = monIdx;

	const VeilMonitor *mon = &state->monitors[monIdx];
	int x = mon->x + mon->width - targetW - 14;
	int y = mon->y + state->config.barHeight + 10;

	if (gOsd.win == None)
	{
		long mask = ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | Button1MotionMask | EnterWindowMask | LeaveWindowMask;
		gOsd.win = veilX11CreateArgbWindow(
			state,
			x,
			y,
			targetW,
			targetH,
			true,
			VEIL_WINTYPE_POPUP,
			"veilOsd",
			"Gellium OSD",
			mask
		);
		gOsd.width = targetW;
		gOsd.height = targetH;
		gOsd.lastX = x;
		gOsd.lastY = y;
		gOsd.lastOpacityCard = 0;
		if (state->renderer != NULL)
		{
			gOsd.target = veilRenderTargetCreate(state->renderer, gOsd.win, state->argbVisual, 32, gOsd.width, gOsd.height);
		}
		return;
	}

	if (targetW != gOsd.width || targetH != gOsd.height)
	{
		gOsd.width = targetW;
		gOsd.height = targetH;
		XMoveResizeWindow(state->display, gOsd.win, x, y, (unsigned int)gOsd.width, (unsigned int)gOsd.height);
		if (gOsd.target != NULL)
		{
			veilRenderTargetResize(gOsd.target, gOsd.width, gOsd.height);
		}
		gOsd.lastX = x;
		gOsd.lastY = y;
	}
}

void veilOsdInit(VeilState *state)
{
	(void)state;
	memset(&gOsd, 0, sizeof(gOsd));
	gOsd.win = None;
	gOsd.width = OSD_COMPACT_W;
	gOsd.height = OSD_COMPACT_H;
	gOsd.lastX = -9999;
	gOsd.lastY = -9999;
	gOsd.hovered = OSD_HIT_NONE;
	gOsd.lastCursor = VEIL_CURSOR_DEFAULT;
	gOsd.lastCommittedVol = -1;
	veilSpringInit(&gOsd.volumeSpring, 0.5, 320.0, 28.0);
}

void veilOsdDestroy(VeilState *state)
{
	if (gOsd.target != NULL)
	{
		veilRenderTargetDestroy(gOsd.target);
		gOsd.target = NULL;
	}
	if (gOsd.win != None && state->display != NULL)
	{
		XDestroyWindow(state->display, gOsd.win);
		gOsd.win = None;
	}
	if (gOsd.artImage != NULL)
	{
		veilImageDestroy(gOsd.artImage);
		gOsd.artImage = NULL;
	}
	gOsd.artLoadedPath[0] = '\0';
	gOsd.artOwnerTitle[0] = '\0';
	gOsd.mediaRefreshAt = 0.0;
	gOsd.visible = false;
	gOsd.mapped = false;
	gOsd.draggingSlider = false;
	gOsd.pointerInside = false;
}

static void showOsdInternal(VeilState *state, int monitorIndex, bool forceRefreshMedia, bool closeControlFirst, bool scheduleFollowup)
{
	if (state == NULL || state->display == NULL)
	{
		return;
	}
	if (closeControlFirst)
	{
		veilControlClose(state);
	}
	else if (veilControlIsOpen())
	{
		return;
	}

	veilMediaGetCached(&gOsd.mediaInfo);
	veilOsdRefreshArtImage();
	if (forceRefreshMedia || !gOsd.visible)
	{
		veilMediaRequestRefresh();
	}

	int targetW = gOsd.mediaInfo.active ? OSD_MEDIA_W : OSD_COMPACT_W;
	int targetH = gOsd.mediaInfo.active ? OSD_MEDIA_H : OSD_COMPACT_H;
	ensureOsdWindow(state, targetW, targetH, monitorIndex);

	double volNorm = state->metrics.volumeMuted ? 0.0 : ((double)state->metrics.volumePercent / 100.0);
	if (volNorm < 0.0)
	{
		volNorm = 0.0;
	}
	if (volNorm > 1.0)
	{
		volNorm = 1.0;
	}

	if (!gOsd.mapped)
	{
		gOsd.volumeSpring.value = volNorm;
		gOsd.volumeSpring.velocity = 0.0;
		const VeilMonitor *mon = &state->monitors[gOsd.monitor];
		int restX = mon->x + mon->width - gOsd.width - 14;
		int baseY = mon->y + state->config.barHeight + 10;
		if (restX != gOsd.lastX || baseY != gOsd.lastY)
		{
			XMoveWindow(state->display, gOsd.win, restX, baseY);
			gOsd.lastX = restX;
			gOsd.lastY = baseY;
		}
		setWindowOpacity(state->display, gOsd.win, 1.0);
		XMapRaised(state->display, gOsd.win);
		gOsd.mapped = true;
		veilOsdRender(state);
	}
	else
	{
		XRaiseWindow(state->display, gOsd.win);
	}

	gOsd.volumeSpring.target = volNorm;
	gOsd.visible = true;
	double now = veilAnimNowSec();
	gOsd.expiresAt = now + OSD_TIMEOUT_SEC;
	if (scheduleFollowup)
	{
		gOsd.mediaRefreshAt = now + 0.22;
	}
	gOsd.dirty = true;
	state->needsRedraw = true;
}

void veilOsdShowVolume(VeilState *state)
{
	showOsdInternal(state, -1, true, false, false);
}

void veilOsdShowVolumeOnMonitor(VeilState *state, int monitorIndex)
{
	showOsdInternal(state, monitorIndex, true, false, false);
}

void veilOsdToggleOnMonitor(VeilState *state, int monitorIndex)
{
	if (gOsd.visible && gOsd.mapped)
	{
		veilOsdHide(state);
		return;
	}
	showOsdInternal(state, monitorIndex, true, true, false);
}

void veilOsdShowMedia(VeilState *state)
{
	showOsdInternal(state, -1, true, false, true);
}

void veilOsdHideImmediate(VeilState *state)
{
	gOsd.visible = false;
	gOsd.draggingSlider = false;
	gOsd.pointerInside = false;
	gOsd.dirty = false;
	if (gOsd.mapped && gOsd.win != None && state != NULL && state->display != NULL)
	{
		setWindowOpacity(state->display, gOsd.win, 0.0);
		XUnmapWindow(state->display, gOsd.win);
		gOsd.mapped = false;
		XFlush(state->display);
	}
}

void veilOsdHide(VeilState *state)
{
	gOsd.visible = false;
	gOsd.draggingSlider = false;
	gOsd.pointerInside = false;
	gOsd.dirty = false;
	if (gOsd.mapped && gOsd.win != None && state != NULL && state->display != NULL)
	{
		setWindowOpacity(state->display, gOsd.win, 1.0);
		XUnmapWindow(state->display, gOsd.win);
		gOsd.mapped = false;
		XFlush(state->display);
	}
}

bool veilOsdIsOpen(void)
{
	return gOsd.mapped;
}

bool veilOsdUpdate(VeilState *state, double dt)
{
	if (!gOsd.mapped)
	{
		return false;
	}

	double now = veilAnimNowSec();
	if (gOsd.mediaRefreshAt > 0.0 && now >= gOsd.mediaRefreshAt)
	{
		gOsd.mediaRefreshAt = 0.0;
		veilMediaRequestRefresh();
	}
	if (veilMediaConsumeSnapshot(&gOsd.mediaInfo))
	{
		veilOsdRefreshArtImage();
		int targetW = gOsd.mediaInfo.active ? OSD_MEDIA_W : OSD_COMPACT_W;
		int targetH = gOsd.mediaInfo.active ? OSD_MEDIA_H : OSD_COMPACT_H;
		ensureOsdWindow(state, targetW, targetH, gOsd.monitor);
		gOsd.dirty = true;
		state->needsRedraw = true;
	}

	if (gOsd.visible && !gOsd.pointerInside && !gOsd.draggingSlider && now >= gOsd.expiresAt)
	{
		veilOsdHide(state);
		return false;
	}

	double targetVol = state->metrics.volumeMuted ? 0.0 : ((double)state->metrics.volumePercent / 100.0);
	if (targetVol < 0.0)
	{
		targetVol = 0.0;
	}
	if (targetVol > 1.0)
	{
		targetVol = 1.0;
	}
	gOsd.volumeSpring.target = targetVol;

	bool volMoving = gOsd.draggingSlider ? false : veilSpringStep(&gOsd.volumeSpring, dt, state->config.reducedMotion);

	bool waveAnim = gOsd.mediaInfo.active && gOsd.mediaInfo.isPlaying && !state->config.reducedMotion && gOsd.artImage == NULL;
	if (waveAnim)
	{
		gOsd.wavePhase += dt * 5.2;
		if (gOsd.wavePhase > 62.831853)
		{
			gOsd.wavePhase -= 62.831853;
		}
	}

	bool animating = volMoving || waveAnim || gOsd.dirty;
	gOsd.dirty = false;
	return animating;
}

static void updateOsdCursor(VeilState *state)
{
	VeilCursorKind desired = VEIL_CURSOR_DEFAULT;
	if (gOsd.draggingSlider)
	{
		desired = VEIL_CURSOR_GRABBING;
	}
	else if (gOsd.hovered != OSD_HIT_NONE)
	{
		desired = VEIL_CURSOR_HAND;
	}

	if (desired != gOsd.lastCursor)
	{
		gOsd.lastCursor = desired;
		veilX11SetWindowCursor(state, gOsd.win, desired);
	}
}

static void applySliderFromX(VeilState *state, double mx, bool forceCommit)
{
	double muteX = 0.0;
	double muteY = 0.0;
	double muteS = 0.0;
	double slX = 0.0;
	double slY = 0.0;
	double slW = 0.0;
	double slH = 0.0;
	veilOsdComputeVolumeRowGeom(&muteX, &muteY, &muteS, &slX, &slY, &slW, &slH);

	double frac = veilUiSliderFractionFromX(slX, slW, mx);
	int pct = (int)(frac * 100.0 + 0.5);
	state->metrics.volumePercent = pct;
	state->metrics.volumeMuted = false;
	gOsd.volumeSpring.value = frac;
	gOsd.volumeSpring.target = frac;
	gOsd.volumeSpring.velocity = 0.0;

	double now = veilAnimNowSec();
	gOsd.expiresAt = now + OSD_TIMEOUT_SEC;
	if (forceCommit || (pct != gOsd.lastCommittedVol && (now - gOsd.lastVolCommitSec) >= 0.045))
	{
		veilSystemSetVolume(state, pct);
		gOsd.lastCommittedVol = pct;
		gOsd.lastVolCommitSec = now;
	}
	veilOsdRender(state);
}

bool veilOsdHandleEvent(VeilState *state, const XEvent *ev)
{
	if (gOsd.win == None || !gOsd.mapped)
	{
		return false;
	}

	if (ev->type == Expose && ev->xexpose.window == gOsd.win)
	{
		gOsd.dirty = true;
		state->needsRedraw = true;
		return true;
	}

	if (ev->type == EnterNotify && ev->xcrossing.window == gOsd.win)
	{
		gOsd.pointerInside = true;
		gOsd.visible = true;
		gOsd.expiresAt = veilAnimNowSec() + OSD_TIMEOUT_SEC;
		return true;
	}

	if (ev->type == LeaveNotify && ev->xcrossing.window == gOsd.win)
	{
		gOsd.pointerInside = false;
		if (!gOsd.draggingSlider)
		{
			gOsd.hovered = OSD_HIT_NONE;
			gOsd.expiresAt = veilAnimNowSec() + 1.2;
			updateOsdCursor(state);
			gOsd.dirty = true;
		}
		return true;
	}

	if (ev->type == MotionNotify && ev->xmotion.window == gOsd.win)
	{
		XEvent latest = *ev;
		while (XCheckTypedWindowEvent(state->display, gOsd.win, MotionNotify, &latest))
		{
		}
		gOsd.pointerInside = true;
		if (gOsd.draggingSlider)
		{
			applySliderFromX(state, (double)latest.xmotion.x, false);
		}
		else
		{
			OsdHitZone hit = veilOsdHitTest((double)latest.xmotion.x, (double)latest.xmotion.y);
			if (hit != gOsd.hovered)
			{
				gOsd.hovered = hit;
				veilOsdRender(state);
			}
		}
		updateOsdCursor(state);
		return true;
	}

	if (ev->type == ButtonPress && ev->xbutton.window == gOsd.win)
	{
		double now = veilAnimNowSec();
		gOsd.expiresAt = now + OSD_TIMEOUT_SEC;
		if (ev->xbutton.button == Button4)
		{
			veilSystemAdjustVolume(state, 5);
			gOsd.lastCommittedVol = state->metrics.volumePercent;
			gOsd.lastVolCommitSec = now;
			gOsd.dirty = true;
			return true;
		}
		if (ev->xbutton.button == Button5)
		{
			veilSystemAdjustVolume(state, -5);
			gOsd.lastCommittedVol = state->metrics.volumePercent;
			gOsd.lastVolCommitSec = now;
			gOsd.dirty = true;
			return true;
		}
		if (ev->xbutton.button == Button1)
		{
			OsdHitZone hit = veilOsdHitTest((double)ev->xbutton.x, (double)ev->xbutton.y);
			if (hit == OSD_HIT_MUTE)
			{
				veilSystemToggleMute(state);
				gOsd.dirty = true;
			}
			else if (hit == OSD_HIT_SLIDER)
			{
				gOsd.draggingSlider = true;
				applySliderFromX(state, (double)ev->xbutton.x, true);
				updateOsdCursor(state);
				return true;
			}
			else if (hit == OSD_HIT_PREV)
			{
				veilMediaPrev(&gOsd.mediaInfo);
				gOsd.mediaRefreshAt = now + 0.22;
				gOsd.dirty = true;
			}
			else if (hit == OSD_HIT_PLAY)
			{
				veilMediaTogglePlayPause(&gOsd.mediaInfo);
				gOsd.mediaInfo.isPlaying = !gOsd.mediaInfo.isPlaying;
				gOsd.mediaRefreshAt = now + 0.22;
				gOsd.dirty = true;
			}
			else if (hit == OSD_HIT_NEXT)
			{
				veilMediaNext(&gOsd.mediaInfo);
				gOsd.mediaRefreshAt = now + 0.22;
				gOsd.dirty = true;
			}
			state->needsRedraw = true;
		}
		return true;
	}

	if (ev->type == ButtonRelease && ev->xbutton.window == gOsd.win)
	{
		if (gOsd.draggingSlider)
		{
			gOsd.draggingSlider = false;
			applySliderFromX(state, (double)ev->xbutton.x, true);
			updateOsdCursor(state);
			state->needsRedraw = true;
		}
		return true;
	}

	return false;
}
