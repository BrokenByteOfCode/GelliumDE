#define _POSIX_C_SOURCE 200809L

#include "wm/comp/wmCompCoreInternal.h"
#include "wm/wmClient.h"

#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <string.h>

static bool hasAtomProperty(Display *dpy, Window win, Atom prop, Atom target)
{
	Atom actualType = None;
	int actualFormat = 0;
	unsigned long count = 0;
	unsigned long bytesAfter = 0;
	unsigned char *raw = NULL;

	if (XGetWindowProperty(dpy, win, prop, 0, 64, False, XA_ATOM, &actualType, &actualFormat, &count, &bytesAfter, &raw) != Success || raw == NULL)
	{
		return false;
	}

	bool found = false;
	if (actualFormat == 32)
	{
		const unsigned long *atoms = (const unsigned long *)raw;
		for (unsigned long i = 0; i < count; i++)
		{
			if ((Atom)atoms[i] == target)
			{
				found = true;
				break;
			}
		}
	}
	XFree(raw);
	return found;
}

static bool hasAnyProperty(Display *dpy, Window win, Atom prop)
{
	Atom actualType = None;
	int actualFormat = 0;
	unsigned long count = 0;
	unsigned long bytesAfter = 0;
	unsigned char *raw = NULL;

	if (XGetWindowProperty(dpy, win, prop, 0, 8, False, AnyPropertyType, &actualType, &actualFormat, &count, &bytesAfter, &raw) != Success)
	{
		return false;
	}
	bool present = (actualType != None && count > 0);
	if (raw != NULL)
	{
		XFree(raw);
	}
	return present;
}

static float readWindowOpacity(Display *dpy, Window win, Atom atomOpacity)
{
	Atom actualType = None;
	int actualFormat = 0;
	unsigned long count = 0;
	unsigned long bytesAfter = 0;
	unsigned char *raw = NULL;

	if (XGetWindowProperty(dpy, win, atomOpacity, 0, 1, False, XA_CARDINAL, &actualType, &actualFormat, &count, &bytesAfter, &raw) != Success || raw == NULL)
	{
		return 1.0f;
	}

	float opacity = 1.0f;
	if (actualFormat == 32 && count > 0)
	{
		unsigned long val = *(const unsigned long *)raw;
		opacity = (float)((double)val / (double)0xFFFFFFFFUL);
		if (opacity < 0.0f)
		{
			opacity = 0.0f;
		}
		if (opacity > 1.0f)
		{
			opacity = 1.0f;
		}
	}
	XFree(raw);
	return opacity;
}

static bool readBlurRect(Display *dpy, Window win, Atom atomBlurRect, WmCompRules *rules)
{
	if (atomBlurRect == None)
	{
		return false;
	}

	Atom actualType = None;
	int actualFormat = 0;
	unsigned long count = 0;
	unsigned long bytesAfter = 0;
	unsigned char *raw = NULL;

	if (XGetWindowProperty(dpy, win, atomBlurRect, 0, 5, False, XA_CARDINAL, &actualType, &actualFormat, &count, &bytesAfter, &raw) != Success || raw == NULL)
	{
		return false;
	}

	bool valid = false;
	if (actualFormat == 32 && count >= 4)
	{
		const unsigned long *vals = (const unsigned long *)raw;
		rules->hasBlurRect = true;
		rules->blurRectX = (float)(long)vals[0];
		rules->blurRectY = (float)(long)vals[1];
		rules->blurRectW = (float)(long)vals[2];
		rules->blurRectH = (float)(long)vals[3];
		rules->blurRadius = count >= 5 ? (float)(long)vals[4] : 0.0f;
		valid = (rules->blurRectW > 0.0f && rules->blurRectH > 0.0f);
	}
	XFree(raw);
	return valid;
}

void wmCompClassifyWindowRules(WmState *state, WmComp *comp, WmCompWindow *w)
{
	WmCompRules rules;
	memset(&rules, 0, sizeof(rules));
	float defaultCorner = (float)state->config.windowCornerRadius;
	rules.cornerRadius = defaultCorner;
	rules.hasShadow = true;
	rules.blurBackground = false;
	rules.allowAnimations = true;
	rules.isDrawerAnim = false;
	rules.isDesktop = false;
	rules.isFullscreen = false;
	rules.isMaximized = false;
	rules.isCsd = false;
	rules.baseOpacity = 1.0f;

	Window inspectWin = w->win;
	WmClient *client = wmClientFindAny(state, w->win);
	if (client != NULL)
	{
		inspectWin = client->client;
		rules.isDesktop = client->isDesktop;
		rules.isFullscreen = client->fullscreen;
		rules.isMaximized = client->maximized;
		rules.isSnapped = (client->snappedZone != WM_SNAP_NONE);
	}

	if (w->win == state->previewWin && state->previewWin != None)
	{
		rules.cornerRadius = (float)state->tokens.radiusMedium;
		rules.hasShadow = true;
		rules.blurBackground = false;
		rules.allowAnimations = false;
		w->rules = rules;
		return;
	}

	rules.baseOpacity = readWindowOpacity(comp->display, inspectWin, comp->atomOpacity);
	if (inspectWin != w->win)
	{
		float frameOp = readWindowOpacity(comp->display, w->win, comp->atomOpacity);
		if (frameOp < rules.baseOpacity)
		{
			rules.baseOpacity = frameOp;
		}
	}

	if (hasAtomProperty(comp->display, inspectWin, state->atoms.netWmWindowType, state->atoms.netWmWindowTypeDesktop))
	{
		rules.isDesktop = true;
	}
	if (hasAtomProperty(comp->display, inspectWin, state->atoms.netWmState, state->atoms.netWmStateFullscreen))
	{
		rules.isFullscreen = true;
	}
	if (hasAtomProperty(comp->display, inspectWin, state->atoms.netWmState, state->atoms.netWmStateMaximizedHorz) &&
		hasAtomProperty(comp->display, inspectWin, state->atoms.netWmState, state->atoms.netWmStateMaximizedVert))
	{
		rules.isMaximized = true;
	}
	if (hasAnyProperty(comp->display, inspectWin, comp->atomGtkFrameExtents))
	{
		rules.isCsd = true;
	}

	bool isPopup = hasAtomProperty(comp->display, inspectWin, state->atoms.netWmWindowType, state->atoms.netWmWindowTypePopupMenu) ||
		hasAtomProperty(comp->display, inspectWin, state->atoms.netWmWindowType, comp->atomWindowTypeTooltip) ||
		hasAtomProperty(comp->display, inspectWin, state->atoms.netWmWindowType, comp->atomWindowTypeDropdown) ||
		hasAtomProperty(comp->display, inspectWin, state->atoms.netWmWindowType, comp->atomWindowTypeCombo) ||
		hasAtomProperty(comp->display, inspectWin, state->atoms.netWmWindowType, comp->atomWindowTypeMenu) ||
		hasAtomProperty(comp->display, inspectWin, state->atoms.netWmWindowType, comp->atomWindowTypeDnd) ||
		hasAtomProperty(comp->display, inspectWin, state->atoms.netWmWindowType, state->atoms.netWmWindowTypeNotification) ||
		hasAtomProperty(comp->display, inspectWin, state->atoms.netWmWindowType, state->atoms.netWmWindowTypeUtility);

	bool isThirdPartyOverlay = isPopup || w->overrideRedirect;

	if (w->depth == 32 && !rules.isCsd && !isThirdPartyOverlay)
	{
		rules.blurBackground = true;
	}

	if (isThirdPartyOverlay)
	{
		rules.blurBackground = false;
		rules.allowAnimations = false;
		if (w->depth == 32)
		{
			rules.cornerRadius = 0.0f;
			rules.hasShadow = false;
		}
		else
		{
			rules.cornerRadius = 8.0f;
			rules.hasShadow = true;
		}
	}

	XClassHint hint;
	memset(&hint, 0, sizeof(hint));
	if (XGetClassHint(comp->display, inspectWin, &hint))
	{
		const char *inst = hint.res_name != NULL ? hint.res_name : "";
		if (strcmp(inst, "veilBar") == 0)
		{
			rules.cornerRadius = 0.0f;
			rules.hasShadow = false;
			rules.blurBackground = true;
			rules.allowAnimations = false;
		}
		else if (strcmp(inst, "veilBoot") == 0)
		{
			rules.cornerRadius = 0.0f;
			rules.hasShadow = false;
			rules.blurBackground = false;
			rules.allowAnimations = false;
		}
		else if (strcmp(inst, "veilWallpaperFade") == 0)
		{
			rules.isDesktop = true;
			rules.cornerRadius = 0.0f;
			rules.hasShadow = false;
			rules.blurBackground = false;
			rules.allowAnimations = false;
		}
		else if (strcmp(inst, "veilDock") == 0)
		{
			w->isDock = true;
			rules.cornerRadius = 0.0f;
			rules.hasShadow = false;
			rules.blurBackground = false;
			rules.allowAnimations = false;
		}
		else if (strcmp(inst, "veilNotify") == 0)
		{
			rules.cornerRadius = 14.0f;
			rules.hasShadow = false;
			rules.blurBackground = false;
			rules.allowAnimations = false;
		}
		else if (strcmp(inst, "veilPerfHud") == 0)
		{
			w->isPerfHud = true;
			rules.cornerRadius = 10.0f;
			rules.hasShadow = false;
			rules.blurBackground = false;
			rules.allowAnimations = false;
		}
		else if (strcmp(inst, "veilSnapPreview") == 0)
		{
			rules.cornerRadius = 0.0f;
			rules.hasShadow = false;
			rules.blurBackground = false;
			rules.allowAnimations = false;
		}
		else if (strcmp(inst, "veilOsd") == 0)
		{
			rules.cornerRadius = 20.0f;
			rules.hasShadow = true;
			rules.blurBackground = true;
			rules.allowAnimations = true;
			rules.isDrawerAnim = true;
		}
		else if (strcmp(inst, "veilLauncher") == 0 || strcmp(inst, "veilControl") == 0 || strcmp(inst, "veilSwitcher") == 0)
		{
			rules.cornerRadius = 20.0f;
			rules.hasShadow = true;
			rules.blurBackground = true;
			rules.allowAnimations = true;
		}
		else if (strcmp(inst, "veilLayoutOverlay") == 0)
		{
			rules.cornerRadius = 16.0f;
			rules.hasShadow = true;
			rules.blurBackground = true;
			rules.allowAnimations = true;
		}
		else if (strcmp(inst, "gellium-sudoficy") == 0)
		{
			rules.cornerRadius = 0.0f;
			rules.hasShadow = false;
			rules.blurBackground = true;
			rules.allowAnimations = false;
		}
		else if (strcmp(inst, "veilLocator") == 0)
		{
			w->isLocator = true;
			rules.cornerRadius = 0.0f;
			rules.hasShadow = false;
			rules.blurBackground = true;
			rules.allowAnimations = false;
		}
		else if (strcmp(inst, "veilLocatorDrag") == 0 || strcmp(inst, "handlerDragPreview") == 0)
		{
			rules.cornerRadius = 0.0f;
			rules.hasShadow = false;
			rules.blurBackground = false;
			rules.allowAnimations = false;
		}

		if (hint.res_name != NULL)
		{
			XFree(hint.res_name);
		}
		if (hint.res_class != NULL)
		{
			XFree(hint.res_class);
		}
	}

	if (rules.isDesktop || rules.isFullscreen)
	{
		rules.cornerRadius = 0.0f;
		rules.hasShadow = false;
		rules.blurBackground = false;
	}
	else if (rules.isMaximized)
	{
		rules.cornerRadius = 0.0f;
		rules.hasShadow = false;
	}
	else if (rules.isCsd)
	{
		rules.cornerRadius = 0.0f;
		rules.hasShadow = false;
		rules.blurBackground = false;
	}
	else if (rules.isSnapped && !state->config.snapRoundedCorners)
	{
		rules.cornerRadius = 0.0f;
	}

	if (w->overrideRedirect && !isPopup && rules.allowAnimations && rules.cornerRadius == defaultCorner)
	{
		bool fullCover = (w->x <= 0 && w->y <= 0 && w->w >= comp->rootW && w->h >= comp->rootH);
		if (fullCover)
		{
			rules.cornerRadius = 0.0f;
			rules.hasShadow = false;
			rules.blurBackground = false;
			rules.allowAnimations = false;
		}
	}

	if (readBlurRect(comp->display, w->win, comp->atomBlurRect, &rules))
	{
		rules.blurBackground = true;
	}

	if (!state->config.windowShadows)
	{
		rules.hasShadow = false;
	}
	if (!state->config.windowBlur)
	{
		rules.blurBackground = false;
	}

	w->rules = rules;
	if (!w->hasCurCornerRadius || comp->reducedMotion || rules.isFullscreen || rules.isMaximized || rules.isDesktop)
	{
		w->curCornerRadius = rules.cornerRadius;
		w->hasCurCornerRadius = true;
	}
}
