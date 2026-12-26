#define _POSIX_C_SOURCE 200809L

#include "wm/comp/wmCompCoreInternal.h"
#include "wm/wmClient.h"
#include "wm/wmSnapPreview.h"

#include <math.h>

bool wmCompHandleEvent(WmState *state, const XEvent *ev)
{
	if (state == NULL || state->comp == NULL || ev == NULL)
	{
		return false;
	}

	WmComp *comp = state->comp;

	if (ev->type == comp->damageEventBase + XDamageNotify)
	{
		const XDamageNotifyEvent *dev = (const XDamageNotifyEvent *)ev;
		int idx = wmCompFindWindowIndex(comp, dev->drawable);
		if (idx >= 0)
		{
			WmCompWindow *w = &comp->windows[idx];
			XDamageSubtract(comp->display, w->damage, None, None);
			if (w->win == comp->unredirectedWin)
			{
				return true;
			}
			w->damaged = true;
			if (w->needsPixmapRebind)
			{
				w->needsPixmapRebind = false;
				w->pixmapDirty = true;
				w->hasDamageRect = false;
				wmCompMarkWindowDirty(comp, w);
				return true;
			}
			int dx0 = (int)dev->area.x;
			int dy0 = (int)dev->area.y;
			int dx1 = dx0 + (int)dev->area.width;
			int dy1 = dy0 + (int)dev->area.height;
			if (dx0 < 0)
			{
				dx0 = 0;
			}
			if (dy0 < 0)
			{
				dy0 = 0;
			}
			if (dx1 > w->w)
			{
				dx1 = w->w;
			}
			if (dy1 > w->h)
			{
				dy1 = w->h;
			}
			if (dx0 < dx1 && dy0 < dy1)
			{
				if (!w->hasDamageRect)
				{
					w->dmgX0 = dx0;
					w->dmgY0 = dy0;
					w->dmgX1 = dx1;
					w->dmgY1 = dy1;
					w->hasDamageRect = true;
				}
				else
				{
					if (dx0 < w->dmgX0)
					{
						w->dmgX0 = dx0;
					}
					if (dy0 < w->dmgY0)
					{
						w->dmgY0 = dy0;
					}
					if (dx1 > w->dmgX1)
					{
						w->dmgX1 = dx1;
					}
					if (dy1 > w->dmgY1)
					{
						w->dmgY1 = dy1;
					}
				}
				wmCompMarkDirtyRect(comp, w->x + dx0, w->y + dy0, dx1 - dx0, dy1 - dy0);
			}
			else
			{
				w->hasDamageRect = false;
				wmCompMarkWindowDirty(comp, w);
			}
		}
		return true;
	}

	switch (ev->type)
	{
		case CreateNotify:
			if (ev->xcreatewindow.parent == comp->root)
			{
				wmCompAddWindow(state, comp, ev->xcreatewindow.window, false);
			}
			break;
		case DestroyNotify:
		{
			int idx = wmCompFindWindowIndex(comp, ev->xdestroywindow.window);
			if (idx >= 0)
			{
				wmCompRemoveWindowAt(comp, idx, true);
			}
			break;
		}
		case ReparentNotify:
		{
			int idx = wmCompFindWindowIndex(comp, ev->xreparent.window);
			if (ev->xreparent.parent == comp->root)
			{
				if (idx < 0)
				{
					wmCompAddWindow(state, comp, ev->xreparent.window, false);
				}
			}
			else if (idx >= 0)
			{
				wmCompRemoveWindowAt(comp, idx, false);
			}
			break;
		}
		case MapNotify:
		{
			wmCompGhostCancelForWindow(comp, ev->xmap.window);
			int idx = wmCompFindWindowIndex(comp, ev->xmap.window);
			if (idx < 0 && ev->xmap.event == comp->root)
			{
				wmCompAddWindow(state, comp, ev->xmap.window, false);
				idx = wmCompFindWindowIndex(comp, ev->xmap.window);
			}
			if (idx >= 0)
			{
				WmCompWindow *w = &comp->windows[idx];
				XWindowAttributes attrs;
				if (XGetWindowAttributes(comp->display, w->win, &attrs))
				{
					w->x = attrs.x;
					w->y = attrs.y;
					w->w = attrs.width;
					w->h = attrs.height;
					w->borderW = attrs.border_width;
					w->depth = attrs.depth;
					w->overrideRedirect = (attrs.override_redirect != 0);
					w->isInputOnly = (attrs.class == InputOnly);
				}
				else
				{
					w->overrideRedirect = (ev->xmap.override_redirect != 0);
				}
				w->mapped = true;
				w->pixmapDirty = true;
				w->needsPixmapRebind = true;
				w->pixmapRetries = 0;
				w->damaged = true;
				w->hasDamageRect = false;
				if (!w->isInputOnly)
				{
					if (w->overrideRedirect)
					{
						XSelectInput(comp->display, w->win, PropertyChangeMask);
					}
					if (w->damage != None)
					{
						XDamageDestroy(comp->display, w->damage);
					}
					w->damage = XDamageCreate(comp->display, w->win, XDamageReportBoundingBox);
					wmCompClassifyWindowRules(state, comp, w);
					if (w->rules.isDesktop)
					{
						wmCompRestackWindow(comp, w->win, None);
						XLowerWindow(comp->display, w->win);
						idx = wmCompFindWindowIndex(comp, w->win);
						w = &comp->windows[idx];
					}
					else if (w->overrideRedirect && (w->isDock || w->isLocator))
					{
						wmClientRestack(state);
						idx = wmCompFindWindowIndex(comp, w->win);
						if (idx < 0)
						{
							break;
						}
						w = &comp->windows[idx];
					}
					else if (w->overrideRedirect && !w->isDock && !w->isLocator)
					{
						wmCompRaiseWindowToTop(comp, w->win);
						XRaiseWindow(comp->display, w->win);
						idx = wmCompFindWindowIndex(comp, w->win);
						w = &comp->windows[idx];
					}
					if (w->pendingShowAnim)
					{
						w->pendingShowAnim = false;
						wmCompAnimStart(&w->anim, WM_COMP_ANIM_SHOW, wmCompMonotonicSec(), comp->reducedMotion);
					}
					else if (w->rules.allowAnimations)
					{
						WmCompAnimKind openKind = w->rules.isDrawerAnim ? WM_COMP_ANIM_DRAWER_OPEN : WM_COMP_ANIM_OPEN;
						wmCompAnimStart(&w->anim, openKind, wmCompMonotonicSec(), comp->reducedMotion);
					}
				}
				wmCompMarkWindowDirty(comp, w);
			}
			break;
		}
		case UnmapNotify:
		{
			int idx = wmCompFindWindowIndex(comp, ev->xunmap.window);
			if (idx >= 0)
			{
				WmCompWindow *w = &comp->windows[idx];
				if (w->mapped && !w->isInputOnly)
				{
					WmCompAnimKind closeKind = w->rules.isDrawerAnim ? WM_COMP_ANIM_DRAWER_CLOSE : WM_COMP_ANIM_CLOSE;
					wmCompGhostSpawn(comp, w, idx, closeKind, wmCompMonotonicSec());
				}
				wmCompMarkWindowDirty(comp, w);
				w->mapped = false;
				w->anim.kind = WM_COMP_ANIM_NONE;
				wmCompReleaseWindowPixmap(comp, w);
			}
			break;
		}
		case ConfigureNotify:
		{
			if (ev->xconfigure.send_event)
			{
				break;
			}
			if (ev->xconfigure.window == comp->root)
			{
				wmCompHandleResizeScreen(state);
				break;
			}
			int idx = wmCompFindWindowIndex(comp, ev->xconfigure.window);
			if (idx >= 0)
			{
				WmCompWindow *w = &comp->windows[idx];
				wmCompMarkWindowDirty(comp, w);
				bool sizeChanged = (w->w != ev->xconfigure.width ||
					w->h != ev->xconfigure.height ||
					w->borderW != ev->xconfigure.border_width);
				w->x = ev->xconfigure.x;
				w->y = ev->xconfigure.y;
				w->w = ev->xconfigure.width;
				w->h = ev->xconfigure.height;
				w->borderW = ev->xconfigure.border_width;
				if (sizeChanged)
				{
					wmCompReleaseWindowPixmap(comp, w);
					w->pixmapRetries = 0;
				}
				wmCompMarkWindowDirty(comp, w);
				if (w->overrideRedirect)
				{
					if (ev->xconfigure.above == None)
					{
						if (w->rules.isDesktop)
						{
							wmCompRestackWindow(comp, ev->xconfigure.window, None);
						}
					}
					else if (w->mapped && !w->isInputOnly && (w->isDock || w->isLocator))
					{
						int maxLocatorIdx = -1;
						int minDockIdx = comp->windowCount;
						for (int k = 0; k < comp->windowCount; k++)
						{
							const WmCompWindow *cw = &comp->windows[k];
							if (!cw->mapped || cw->isInputOnly)
							{
								continue;
							}
							if (cw->isLocator && k > maxLocatorIdx)
							{
								maxLocatorIdx = k;
							}
							if (cw->isDock && k < minDockIdx)
							{
								minDockIdx = k;
							}
						}
						if (maxLocatorIdx >= 0 && minDockIdx < maxLocatorIdx)
						{
							wmClientRestack(state);
						}
					}
					else if (w->mapped && !w->isInputOnly && !w->isDock && !w->isLocator && !w->rules.isDesktop)
					{
						int aboveIdx = wmCompFindWindowIndex(comp, ev->xconfigure.above);
						if (aboveIdx >= 0)
						{
							const WmCompWindow *ab = &comp->windows[aboveIdx];
							if (ab->overrideRedirect && ab->mapped && !ab->isInputOnly &&
								!ab->isDock && !ab->isLocator && !ab->rules.isDesktop)
							{
								wmCompRestackWindow(comp, ev->xconfigure.window, ev->xconfigure.above);
							}
							else
							{
								wmCompRaiseWindowToTop(comp, w->win);
							}
						}
						else
						{
							wmCompRaiseWindowToTop(comp, w->win);
						}
					}
				}
			}
			break;
		}
		case CirculateNotify:
		{
			int idx = wmCompFindWindowIndex(comp, ev->xcirculate.window);
			if (idx >= 0)
			{
				Window above = ev->xcirculate.place == PlaceOnTop && comp->windowCount > 0
					? comp->windows[comp->windowCount - 1].win
					: None;
				wmCompRestackWindow(comp, ev->xcirculate.window, above);
			}
			break;
		}
		case PropertyNotify:
		{
			if (ev->xproperty.window == comp->root &&
				(ev->xproperty.atom == comp->atomRootPmap || ev->xproperty.atom == comp->atomEsetrootPmap))
			{
				comp->wallpaperDirty = true;
				wmCompMarkFullDirty(comp);
				break;
			}
			if (ev->xproperty.atom == comp->atomOpacity ||
				ev->xproperty.atom == state->atoms.netWmState ||
				ev->xproperty.atom == state->atoms.netWmWindowType ||
				ev->xproperty.atom == comp->atomGtkFrameExtents ||
				ev->xproperty.atom == comp->atomBlurRect)
			{
				WmClient *c = wmClientFindAny(state, ev->xproperty.window);
				Window top = (c != NULL && c->frame != None) ? c->frame : ev->xproperty.window;
				int idx = wmCompFindWindowIndex(comp, top);
				if (idx >= 0 && !comp->windows[idx].isInputOnly)
				{
					wmCompClassifyWindowRules(state, comp, &comp->windows[idx]);
					wmCompMarkWindowDirty(comp, &comp->windows[idx]);
				}
			}
			break;
		}
		case Expose:
			if (ev->xexpose.window == comp->outputWin || ev->xexpose.window == comp->overlayWin)
			{
				wmCompMarkDirtyRect(comp, ev->xexpose.x, ev->xexpose.y, ev->xexpose.width, ev->xexpose.height);
				return true;
			}
			break;
		default:
			break;
	}

	return false;
}

void wmCompNotifyMinimize(WmState *state, Window topWin)
{
	if (state == NULL || state->comp == NULL || topWin == None)
	{
		return;
	}
	WmComp *comp = state->comp;
	int idx = wmCompFindWindowIndex(comp, topWin);
	if (idx >= 0 && comp->windows[idx].mapped && !comp->windows[idx].isInputOnly)
	{
		wmCompGhostSpawn(comp, &comp->windows[idx], idx, WM_COMP_ANIM_HIDE, wmCompMonotonicSec());
	}
}

void wmCompNotifyRestore(WmState *state, Window topWin)
{
	if (state == NULL || state->comp == NULL || topWin == None)
	{
		return;
	}
	WmComp *comp = state->comp;
	int idx = wmCompFindWindowIndex(comp, topWin);
	if (idx >= 0)
	{
		comp->windows[idx].pendingShowAnim = true;
	}
}

void wmCompNotifyClose(WmState *state, Window topWin)
{
	if (state == NULL || state->comp == NULL || topWin == None)
	{
		return;
	}
	WmComp *comp = state->comp;
	int idx = wmCompFindWindowIndex(comp, topWin);
	if (idx >= 0 && comp->windows[idx].mapped && !comp->windows[idx].isInputOnly)
	{
		wmCompGhostSpawn(comp, &comp->windows[idx], idx, WM_COMP_ANIM_CLOSE, wmCompMonotonicSec());
	}
}

void wmCompNotifyGeometryAnimate(WmState *state, Window topWin)
{
	if (state == NULL || state->comp == NULL || topWin == None || state->config.reducedMotion)
	{
		return;
	}
	WmComp *comp = state->comp;
	int idx = wmCompFindWindowIndex(comp, topWin);
	if (idx < 0 || !comp->windows[idx].mapped || comp->windows[idx].w <= 0)
	{
		return;
	}
	WmCompWindow *w = &comp->windows[idx];
	if (!w->geomAnimActive)
	{
		w->geomX = (float)w->x;
		w->geomY = (float)w->y;
		w->geomW = (float)w->w;
		w->geomH = (float)w->h;
		w->geomAnimActive = true;
	}
	comp->needsRedraw = true;
}

void wmCompNotifyClientChanged(WmState *state, Window topWin)
{
	if (state == NULL || state->comp == NULL || topWin == None)
	{
		return;
	}
	WmComp *comp = state->comp;
	int idx = wmCompFindWindowIndex(comp, topWin);
	if (idx >= 0 && !comp->windows[idx].isInputOnly)
	{
		wmCompClassifyWindowRules(state, comp, &comp->windows[idx]);
		wmCompMarkWindowDirty(comp, &comp->windows[idx]);
	}
}

bool wmCompHasPendingWork(const WmState *state)
{
	if (state == NULL || state->comp == NULL)
	{
		return false;
	}
	const WmComp *comp = state->comp;
	if (comp->needsRedraw)
	{
		return true;
	}
	for (int i = 0; i < WM_COMP_MAX_GHOSTS; i++)
	{
		if (comp->ghosts[i].active)
		{
			return true;
		}
	}
	for (int i = 0; i < comp->windowCount; i++)
	{
		const WmCompWindow *w = &comp->windows[i];
		if (w->anim.kind != WM_COMP_ANIM_NONE)
		{
			return true;
		}
		if (w->mapped && w->hasCurCornerRadius && fabsf(w->curCornerRadius - w->rules.cornerRadius) > 0.05f)
		{
			return true;
		}
		if (w->geomAnimActive)
		{
			return true;
		}
		if (w->mapped && !w->isInputOnly && w->w > 0 && w->h > 0 &&
			w->win != comp->unredirectedWin && w->texHandle == NULL &&
			w->pixmapRetries > 0 && w->pixmapRetries < 12)
		{
			return true;
		}
	}
	if (wmSnapPreviewIsAnimating(state) || (state->snapPreview.mapped != state->snapPreview.hasLastDrawnRect))
	{
		return true;
	}
	return false;
}
