#include "sudoficyInternal.h"
#include "state/veilState.h"
#include "services/theme/veilKeysSync.h"
#include "ui/x11/veilUiInputX11.h"
#include "utils/veilAnim.h"

#include <X11/XKBlib.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static void refreshKeyboardLayout(VeilState *state)
{
	if (state->display == NULL)
	{
		return;
	}
	XkbStateRec xkbState;
	if (XkbGetState(state->display, XkbUseCoreKbd, &xkbState) != Success)
	{
		return;
	}
	XkbDescPtr desc = XkbAllocKeyboard();
	if (desc == NULL)
	{
		return;
	}
	if (XkbGetNames(state->display, XkbGroupNamesMask, desc) == Success &&
		desc->names != NULL && xkbState.group < XkbNumKbdGroups && desc->names->groups[xkbState.group] != None)
	{
		char *name = XGetAtomName(state->display, desc->names->groups[xkbState.group]);
		if (name != NULL)
		{
			char shortName[8];
			if (strcmp(name, "Russian (Belarus)") == 0 || strncmp(name, "Belarusian", 10) == 0)
			{
				snprintf(shortName, sizeof(shortName), "BE");
			}
			else
			{
				int j = 0;
				for (int i = 0; name[i] != '\0' && j < 2; i++)
				{
					if (isalpha((unsigned char)name[i]))
					{
						shortName[j++] = (char)toupper((unsigned char)name[i]);
					}
				}
				shortName[j] = '\0';
			}
			if (shortName[0] != '\0')
			{
				snprintf(state->metrics.keyboardLayout, sizeof(state->metrics.keyboardLayout), "%s", shortName);
			}
			XFree(name);
		}
	}
	XkbFreeKeyboard(desc, XkbGroupNamesMask, True);
}

static void cycleKeyboardLayout(VeilState *state)
{
	if (state->display == NULL)
	{
		return;
	}
	XkbStateRec xkbState;
	if (XkbGetState(state->display, XkbUseCoreKbd, &xkbState) != Success)
	{
		return;
	}
	XkbDescPtr desc = XkbAllocKeyboard();
	if (desc == NULL)
	{
		return;
	}
	int groupCount = 0;
	if (XkbGetNames(state->display, XkbGroupNamesMask, desc) == Success && desc->names != NULL)
	{
		for (int i = 0; i < XkbNumKbdGroups; i++)
		{
			if (desc->names->groups[i] != None)
			{
				groupCount++;
			}
		}
	}
	XkbFreeKeyboard(desc, XkbGroupNamesMask, True);
	if (groupCount > 1)
	{
		unsigned int nextGroup = (unsigned int)((xkbState.group + 1) % groupCount);
		XkbLockGroup(state->display, XkbUseCoreKbd, nextGroup);
		XFlush(state->display);
		refreshKeyboardLayout(state);
	}
}

static void setWindowOpacity(Display *dpy, Window win, Atom atom, double opacity)
{
	if (dpy == NULL || win == None || atom == None)
	{
		return;
	}
	double clamped = veilClamp(opacity, 0.0, 1.0);
	if (clamped >= 0.999)
	{
		XDeleteProperty(dpy, win, atom);
		return;
	}
	unsigned long card = (unsigned long)(clamped * (double)0xFFFFFFFFUL + 0.5);
	XChangeProperty(dpy, win, atom, XA_CARDINAL, 32, PropModeReplace, (const unsigned char *)&card, 1);
}

typedef struct
{
	SudoficyApp *app;
	char password[128];
} AuthTaskArgs;

static VeilRect cardRect(const SudoficyApp *app)
{
	double cw = (double)app->winW - 32.0 < (double)SUDOFICY_CARD_W ? (double)app->winW - 32.0 : (double)SUDOFICY_CARD_W;
	if (cw < 260.0)
	{
		cw = 260.0;
	}
	double ch = (double)SUDOFICY_CARD_H;
	double cx = ((double)app->winW - cw) * 0.5;
	double cy = ((double)app->winH - ch) * 0.5;
	return (VeilRect){ cx, cy, cw, ch };
}

static VeilRect inputRect(const SudoficyApp *app)
{
	VeilRect cr = cardRect(app);
	return (VeilRect){ cr.x + 22.0, cr.y + cr.h - 118.0, cr.w - 44.0, 38.0 };
}

static VeilRect cancelBtnRect(const SudoficyApp *app)
{
	VeilRect cr = cardRect(app);
	return (VeilRect){ cr.x + cr.w - 210.0, cr.y + cr.h - 52.0, 88.0, 34.0 };
}

static VeilRect authBtnRect(const SudoficyApp *app)
{
	VeilRect cr = cardRect(app);
	return (VeilRect){ cr.x + cr.w - 112.0, cr.y + cr.h - 52.0, 90.0, 34.0 };
}

static VeilRect langBtnRect(const SudoficyApp *app)
{
	VeilRect cr = cardRect(app);
	return (VeilRect){ cr.x + 22.0, cr.y + cr.h - 52.0, 52.0, 34.0 };
}

static bool isKeysymPhysicallyHeld(Display *dpy, KeySym sym, const char keymap[32])
{
	KeyCode code = XKeysymToKeycode(dpy, sym);
	if (code == 0)
	{
		return false;
	}
	return (keymap[code / 8] & (1 << (code % 8))) != 0;
}

static bool isModifierMaskPhysicallyHeld(Display *dpy, unsigned int modMask)
{
	if (dpy == NULL || modMask == 0u)
	{
		return false;
	}
	char keymap[32];
	XQueryKeymap(dpy, keymap);
	if ((modMask & Mod4Mask) != 0u)
	{
		if (isKeysymPhysicallyHeld(dpy, XK_Super_L, keymap) ||
			isKeysymPhysicallyHeld(dpy, XK_Super_R, keymap) ||
			isKeysymPhysicallyHeld(dpy, XK_Meta_L, keymap) ||
			isKeysymPhysicallyHeld(dpy, XK_Meta_R, keymap))
		{
			return true;
		}
	}
	if ((modMask & Mod1Mask) != 0u)
	{
		if (isKeysymPhysicallyHeld(dpy, XK_Alt_L, keymap) ||
			isKeysymPhysicallyHeld(dpy, XK_Alt_R, keymap))
		{
			return true;
		}
	}
	if ((modMask & ControlMask) != 0u)
	{
		if (isKeysymPhysicallyHeld(dpy, XK_Control_L, keymap) ||
			isKeysymPhysicallyHeld(dpy, XK_Control_R, keymap))
		{
			return true;
		}
	}
	if ((modMask & ShiftMask) != 0u)
	{
		if (isKeysymPhysicallyHeld(dpy, XK_Shift_L, keymap) ||
			isKeysymPhysicallyHeld(dpy, XK_Shift_R, keymap))
		{
			return true;
		}
	}
	return false;
}

static unsigned int extractShortcutModMask(const VeilState *state)
{
	const char *cfgBind = state->config.shortcuts[VEIL_KEY_INPUT_SOURCE];
	if (cfgBind == NULL || cfgBind[0] == '\0')
	{
		cfgBind = "Mod4 space";
	}
	unsigned int mask = 0u;
	if (strstr(cfgBind, "Mod4") != NULL)
	{
		mask |= Mod4Mask;
	}
	if (strstr(cfgBind, "Mod1") != NULL)
	{
		mask |= Mod1Mask;
	}
	if (strstr(cfgBind, "Control") != NULL)
	{
		mask |= ControlMask;
	}
	if (strstr(cfgBind, "Shift") != NULL)
	{
		mask |= ShiftMask;
	}
	return mask;
}

static bool isLayoutSwitchKey(const VeilState *state, const XKeyEvent *kev, KeySym sym)
{
	if (sym == XK_ISO_Next_Group || sym == XK_ISO_Prev_Group)
	{
		return true;
	}
	const char *cfgBind = state->config.shortcuts[VEIL_KEY_INPUT_SOURCE];
	if (cfgBind == NULL || cfgBind[0] == '\0')
	{
		cfgBind = "Mod4 space";
	}
	char pressed[VEIL_BIND_MAX];
	if (!veilKeysFormatEvent(kev, pressed, (int)sizeof(pressed)))
	{
		return false;
	}
	return strcasecmp(pressed, cfgBind) == 0;
}

static void sudoficyAuthJobRelease(SudoficyAuthJob *job)
{
	if (job == NULL)
	{
		return;
	}
	bool shouldFree = false;
	pthread_mutex_lock(&job->mu);
	job->refCount--;
	if (job->refCount <= 0)
	{
		shouldFree = true;
	}
	pthread_mutex_unlock(&job->mu);
	if (!shouldFree)
	{
		return;
	}
	veilRootZeroMemory(job->password, sizeof(job->password));
	if (job->cmdArgv != NULL)
	{
		for (int i = 0; i < job->cmdArgc; i++)
		{
			free(job->cmdArgv[i]);
		}
		free(job->cmdArgv);
	}
	pthread_mutex_destroy(&job->mu);
	free(job);
}

static SudoficyAuthJob *sudoficyAuthJobCreate(const char *password, const char **cmdArgv, int cmdArgc)
{
	SudoficyAuthJob *job = calloc(1, sizeof(*job));
	if (job == NULL)
	{
		return NULL;
	}
	if (pthread_mutex_init(&job->mu, NULL) != 0)
	{
		free(job);
		return NULL;
	}
	job->refCount = 2;
	snprintf(job->password, sizeof(job->password), "%.127s", password);
	job->cmdArgc = cmdArgc;
	job->cmdArgv = calloc((size_t)(cmdArgc + 1), sizeof(char *));
	if (job->cmdArgv == NULL)
	{
		veilRootZeroMemory(job->password, sizeof(job->password));
		pthread_mutex_destroy(&job->mu);
		free(job);
		return NULL;
	}
	for (int i = 0; i < cmdArgc; i++)
	{
		job->cmdArgv[i] = strdup(cmdArgv[i] != NULL ? cmdArgv[i] : "");
		if (job->cmdArgv[i] == NULL)
		{
			for (int j = 0; j < i; j++)
			{
				free(job->cmdArgv[j]);
			}
			free(job->cmdArgv);
			veilRootZeroMemory(job->password, sizeof(job->password));
			pthread_mutex_destroy(&job->mu);
			free(job);
			return NULL;
		}
	}
	job->cmdArgv[cmdArgc] = NULL;
	return job;
}

static void *authWorkerMain(void *ptr)
{
	SudoficyAuthJob *job = (SudoficyAuthJob *)ptr;
	char err[192];
	err[0] = '\0';
	VeilRootResult res = veilRootExecArgv(job->password, (const char *const *)job->cmdArgv, err, sizeof(err), 15000);
	veilRootZeroMemory(job->password, sizeof(job->password));

	pthread_mutex_lock(&job->mu);
	job->result = res;
	snprintf(job->err, sizeof(job->err), "%s", err);
	job->done = true;
	pthread_mutex_unlock(&job->mu);

	sudoficyAuthJobRelease(job);
	return NULL;
}

static void cancelApp(SudoficyApp *app)
{
	if (app->layoutGesture.active)
	{
		veilLayoutGestureCancel(&app->layoutGesture);
	}
	veilRootZeroMemory(app->pwInput.text, sizeof(app->pwInput.text));
	veilInputSetText(&app->pwInput, "");
	app->exitCode = 1;
	app->running = false;
}

static void submitAuth(VeilState *state, SudoficyApp *app)
{
	if (app->busy)
	{
		return;
	}
	if (app->askpassMode)
	{
		fprintf(stdout, "%s\n", app->pwInput.text);
		fflush(stdout);
		veilRootZeroMemory(app->pwInput.text, sizeof(app->pwInput.text));
		veilInputSetText(&app->pwInput, "");
		app->exitCode = 0;
		app->running = false;
		return;
	}
	if (app->cmdArgv == NULL || app->cmdArgc <= 0)
	{
		cancelApp(app);
		return;
	}
	if (app->pwInput.text[0] == '\0')
	{
		snprintf(app->errorMsg, sizeof(app->errorMsg), "%s", "Please enter your password.");
		veilInputTriggerShake(&app->pwInput, 11.0);
		sudoficyRender(state, app);
		return;
	}

	SudoficyAuthJob *job = sudoficyAuthJobCreate(app->pwInput.text, app->cmdArgv, app->cmdArgc);
	veilRootZeroMemory(app->pwInput.text, sizeof(app->pwInput.text));
	veilInputSetText(&app->pwInput, "");
	if (job == NULL)
	{
		snprintf(app->errorMsg, sizeof(app->errorMsg), "%s", "Out of memory.");
		sudoficyRender(state, app);
		return;
	}

	if (app->activeJob != NULL)
	{
		sudoficyAuthJobRelease(app->activeJob);
		app->activeJob = NULL;
	}
	app->activeJob = job;
	app->busy = true;
	app->errorMsg[0] = '\0';

	pthread_t tid;
	pthread_attr_t attr;
	pthread_attr_init(&attr);
	pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
	if (pthread_create(&tid, &attr, authWorkerMain, job) != 0)
	{
		sudoficyAuthJobRelease(job);
		sudoficyAuthJobRelease(job);
		app->activeJob = NULL;
		app->busy = false;
		snprintf(app->errorMsg, sizeof(app->errorMsg), "%s", "Failed to start authorization worker.");
	}
	pthread_attr_destroy(&attr);
	sudoficyRender(state, app);
}

void sudoficyWindowInit(VeilState *state, SudoficyApp *app)
{
	double s = (state->uiScale > 0.1) ? state->uiScale : 1.0;
	int x = 0;
	int y = 0;
	int physW = state->rootWidth > 0 ? state->rootWidth : 1280;
	int physH = state->rootHeight > 0 ? state->rootHeight : 720;
	if (state->monitorCount > 0)
	{
		int monIdx = state->cursorMonitorIndex;
		if (monIdx < 0 || monIdx >= state->monitorCount)
		{
			monIdx = state->primaryMonitorIndex >= 0 ? state->primaryMonitorIndex : 0;
		}
		const VeilMonitor *mon = &state->monitors[monIdx];
		x = mon->x;
		y = mon->y;
		physW = mon->width;
		physH = mon->height;
	}
	app->winW = (int)((double)physW / s + 0.5);
	app->winH = (int)((double)physH / s + 0.5);
	app->running = true;
	app->exitCode = 1;
	app->hoveredBtn = 0;
	app->focusTarget = 0;
	app->lastLayoutCheckSec = veilAnimNowSec();

	veilInputInit(&app->pwInput, VEIL_INPUT_STYLE_FIELD, "Administrator password");
	app->pwInput.fontSize = 13.0;
	app->pwInput.maxLength = 127;
	veilInputSetMaskChar(&app->pwInput, '*');
	veilInputSetAnimFlags(&app->pwInput, app->inputAnimDisabled ? VEIL_INPUT_ANIM_NONE : VEIL_INPUT_ANIM_ALL);
	if (state->renderer != NULL)
	{
		veilInputSetFont(&app->pwInput, veilRendererGetFont(state->renderer), state->tokens.fontFamily);
	}
	veilInputSetBounds(&app->pwInput, inputRect(app));
	veilInputSetFocus(&app->pwInput, true, veilAnimNowSec(), state->config.reducedMotion);
	veilLayoutGestureInit(&app->layoutGesture, 0.22);
	refreshKeyboardLayout(state);

	long mask = ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | KeyPressMask | KeyReleaseMask | FocusChangeMask;
	app->win = veilX11CreateArgbWindow(state, x, y, physW, physH, true, VEIL_WINTYPE_POPUP, "gellium-sudoficy", "Administrator Authentication", mask);
	if (app->win == None)
	{
		app->running = false;
		return;
	}
	if (state->renderer != NULL)
	{
		app->target = veilRenderTargetCreate(state->renderer, app->win, state->argbVisual, 32, physW, physH);
	}
	app->atomOpacity = XInternAtom(state->display, "_NET_WM_WINDOW_OPACITY", False);
	if (state->config.reducedMotion)
	{
		app->fadeProgress = 1.0;
		app->fadeDone = true;
	}
	else
	{
		app->fadeProgress = 0.0;
		app->fadeDone = false;
		setWindowOpacity(state->display, app->win, app->atomOpacity, 0.0);
	}
	XMapRaised(state->display, app->win);
	XSetInputFocus(state->display, app->win, RevertToPointerRoot, CurrentTime);
	app->keyboardGrabbed = (XGrabKeyboard(state->display, app->win, True, GrabModeAsync, GrabModeAsync, CurrentTime) == GrabSuccess);
	if (!app->keyboardGrabbed)
	{
		snprintf(app->errorMsg, sizeof(app->errorMsg), "%s", "Warning: keyboard grab unavailable.");
	}
	sudoficyRender(state, app);
}

void sudoficyWindowDestroy(VeilState *state, SudoficyApp *app)
{
	if (app->layoutGesture.active)
	{
		veilLayoutGestureCancel(&app->layoutGesture);
	}
	veilRootZeroMemory(app->pwInput.text, sizeof(app->pwInput.text));
	if (app->keyboardGrabbed && state->display != NULL)
	{
		XUngrabKeyboard(state->display, CurrentTime);
		app->keyboardGrabbed = false;
	}
	if (app->target != NULL)
	{
		veilRenderTargetDestroy(app->target);
		app->target = NULL;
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
	if (app->activeJob != NULL)
	{
		sudoficyAuthJobRelease(app->activeJob);
		app->activeJob = NULL;
	}
}

void sudoficyRender(VeilState *state, SudoficyApp *app)
{
	if (app->target == NULL)
	{
		return;
	}
	VeilCanvas *c = veilRenderTargetBegin(app->target);
	if (c == NULL)
	{
		return;
	}
	double s = (state->uiScale > 0.1) ? state->uiScale : 1.0;
	veilCanvasSetScale(c, s);
	const VeilTokens *t = &state->tokens;
	double w = (double)app->winW;
	double h = (double)app->winH;
	VeilRect cr = cardRect(app);

	veilCanvasClear(c, veilColorAlpha(t->panelSurface, 0.72));
	veilCanvasFillRect(c, cr.x, cr.y + 6.0, cr.w, cr.h, 18.0, veilColorAlpha(t->border, 0.35));
	veilCanvasFillStrokeRect(c, cr.x, cr.y, cr.w, cr.h, 18.0, t->cardSurface, 1.2, t->border);

	double maxTitleW = cr.w - 44.0;
	if (app->userName[0] != '\0')
	{
		double uw = veilDrawMeasureTextPlain(c, t->monoFamily, 10.5, true, app->userName) + 16.0;
		double ux = cr.x + cr.w - 22.0 - uw;
		veilCanvasFillStrokeRect(c, ux, cr.y + 22.0, uw, 24.0, 12.0, t->controlSurface, 1.0, t->border);
		veilDrawTextPlain(c, t->monoFamily, 10.5, true, t->textSecondary, ux + 8.0, cr.y + 37.5, app->userName);
		maxTitleW = ux - (cr.x + 32.0);
	}

	if (maxTitleW > 40.0)
	{
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 15.5, true, t->textPrimary, cr.x + 22.0, cr.y + 39.0, maxTitleW, "Administrator Authentication");
	}

	const char *reason = app->reason[0] != '\0' ? app->reason : "Enter your password to continue.";
	veilDrawTextEllipsizedPlain(c, t->fontFamily, 12.5, false, t->textSecondary, cr.x + 22.0, cr.y + 69.0, cr.w - 44.0, reason);

	if (app->cmdPreview[0] != '\0')
	{
		veilCanvasFillStrokeRect(c, cr.x + 22.0, cr.y + 82.0, cr.w - 44.0, 28.0, t->radiusSmall, t->panelSurface, 1.0, t->border);
		veilDrawTextEllipsizedPlain(c, t->monoFamily, 10.5, false, t->textPrimary, cr.x + 32.0, cr.y + 100.0, cr.w - 64.0, app->cmdPreview);
	}

	VeilRect inRect = inputRect(app);
	veilInputRender(c, t, &app->pwInput, inRect);
	if (app->busy && !state->config.reducedMotion)
	{
		double barW = inRect.w * 0.34;
		double travel = inRect.w - barW - 8.0;
		double bx = inRect.x + 4.0 + travel * (0.5 + 0.5 * (app->busyPhase <= 1.0 ? app->busyPhase * 2.0 - 1.0 : 3.0 - app->busyPhase * 2.0));
		veilCanvasFillRect(c, bx, inRect.y + inRect.h - 3.0, barW, 2.0, 1.0, t->accent);
	}

	if (app->errorMsg[0] != '\0')
	{
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 11.5, false, t->danger, cr.x + 22.0, inRect.y + inRect.h + 18.0, cr.w - 44.0, app->errorMsg);
	}
	(void)w;
	(void)h;

	VeilRect lRect = langBtnRect(app);
	VeilRect cRect = cancelBtnRect(app);
	VeilRect aRect = authBtnRect(app);
	const char *langText = state->metrics.keyboardLayout[0] != '\0' ? state->metrics.keyboardLayout : "EN";
	veilUiDrawButton(c, t, lRect, langText, VEIL_BTN_SUBTLE, false, VEIL_ICON_LOGO, app->hoveredBtn == 3, false);
	veilUiDrawButton(c, t, cRect, "Cancel", VEIL_BTN_SUBTLE, false, VEIL_ICON_LOGO, app->hoveredBtn == 1 && !app->busy, app->busy);
	veilUiDrawButton(c, t, aRect, app->busy ? "Working..." : "Authorize", VEIL_BTN_PRIMARY, false, VEIL_ICON_CHECK, app->hoveredBtn == 2 && !app->busy, app->busy);
	if (app->focusTarget == 1)
	{
		veilCanvasStrokeRect(c, lRect.x - 2.0, lRect.y - 2.0, lRect.w + 4.0, lRect.h + 4.0, t->radiusSmall + 2.0, 1.8, t->accent);
	}
	else if (app->focusTarget == 2)
	{
		veilCanvasStrokeRect(c, cRect.x - 2.0, cRect.y - 2.0, cRect.w + 4.0, cRect.h + 4.0, t->radiusSmall + 2.0, 1.8, t->accent);
	}
	else if (app->focusTarget == 3)
	{
		veilCanvasStrokeRect(c, aRect.x - 2.0, aRect.y - 2.0, aRect.w + 4.0, aRect.h + 4.0, t->radiusSmall + 2.0, 1.8, t->accent);
	}

	veilRenderTargetEnd(app->target, c);
}

bool sudoficyUpdate(VeilState *state, SudoficyApp *app, double dt)
{
	bool dirty = false;
	if (!app->fadeDone)
	{
		app->fadeProgress += dt / 0.16;
		if (app->fadeProgress >= 1.0)
		{
			app->fadeProgress = 1.0;
			app->fadeDone = true;
		}
		setWindowOpacity(state->display, app->win, app->atomOpacity, veilEaseOutCubic(app->fadeProgress));
		XFlush(state->display);
		dirty = true;
	}
	if (app->busy && !state->config.reducedMotion)
	{
		app->busyPhase += dt * 1.35;
		while (app->busyPhase >= 2.0)
		{
			app->busyPhase -= 2.0;
		}
		dirty = true;
	}
	dirty |= veilInputUpdate(&app->pwInput, dt, state->config.reducedMotion, veilAnimNowSec());
	if (app->layoutGesture.active)
	{
		if (!isModifierMaskPhysicallyHeld(state->display, app->layoutModMask))
		{
			if (!veilLayoutGestureEnd(&app->layoutGesture))
			{
				cycleKeyboardLayout(state);
			}
			dirty = true;
		}
		else
		{
			veilLayoutGestureTick(&app->layoutGesture, veilAnimNowSec());
			dirty = true;
		}
	}
	double nowSec = veilAnimNowSec();
	if (nowSec - app->lastLayoutCheckSec >= 0.25)
	{
		app->lastLayoutCheckSec = nowSec;
		char prevLayout[sizeof(state->metrics.keyboardLayout)];
		snprintf(prevLayout, sizeof(prevLayout), "%s", state->metrics.keyboardLayout);
		refreshKeyboardLayout(state);
		if (strcmp(prevLayout, state->metrics.keyboardLayout) != 0)
		{
			dirty = true;
		}
	}
	bool done = false;
	VeilRootResult res = VEIL_ROOT_OK;
	char err[192];
	err[0] = '\0';

	if (app->activeJob != NULL)
	{
		pthread_mutex_lock(&app->activeJob->mu);
		if (app->activeJob->done)
		{
			done = true;
			res = app->activeJob->result;
			snprintf(err, sizeof(err), "%s", app->activeJob->err);
		}
		pthread_mutex_unlock(&app->activeJob->mu);
		if (done)
		{
			sudoficyAuthJobRelease(app->activeJob);
			app->activeJob = NULL;
		}
	}

	if (done)
	{
		app->busy = false;
		app->busyPhase = 0.0;
		if (res == VEIL_ROOT_OK)
		{
			app->exitCode = 0;
			app->running = false;
			return true;
		}
		if (res == VEIL_ROOT_AUTH_FAILED)
		{
			snprintf(app->errorMsg, sizeof(app->errorMsg), "%s", "Incorrect password. Try again.");
		}
		else
		{
			snprintf(app->errorMsg, sizeof(app->errorMsg), "%s", err[0] != '\0' ? err : "Authorization failed.");
		}
		veilInputTriggerShake(&app->pwInput, 12.0);
		veilInputSetFocus(&app->pwInput, true, veilAnimNowSec(), state->config.reducedMotion);
		dirty = true;
	}
	return dirty;
}

void sudoficyHandleEvent(VeilState *state, SudoficyApp *app, const XEvent *ev)
{
	double s = (state->uiScale > 0.1) ? state->uiScale : 1.0;
	if (ev->type == Expose && ev->xexpose.count == 0)
	{
		sudoficyRender(state, app);
		return;
	}
	if (ev->type == FocusOut && app->running && ev->xfocus.mode == NotifyNormal)
	{
		XSetInputFocus(state->display, app->win, RevertToPointerRoot, CurrentTime);
		return;
	}
	if (ev->type == MotionNotify)
	{
		double mx = (double)ev->xmotion.x / s;
		double my = (double)ev->xmotion.y / s;
		int hov = 0;
		if (veilUiRectContains(cancelBtnRect(app), mx, my))
		{
			hov = 1;
		}
		else if (veilUiRectContains(authBtnRect(app), mx, my))
		{
			hov = 2;
		}
		else if (veilUiRectContains(langBtnRect(app), mx, my))
		{
			hov = 3;
		}
		if (hov != app->hoveredBtn)
		{
			app->hoveredBtn = hov;
			veilX11SetWindowCursor(state, app->win, hov > 0 ? VEIL_CURSOR_HAND : (veilUiRectContains(inputRect(app), mx, my) ? VEIL_CURSOR_TEXT : VEIL_CURSOR_DEFAULT));
			sudoficyRender(state, app);
		}
		return;
	}
	if (ev->type == ButtonPress && ev->xbutton.button == Button1)
	{
		double mx = (double)ev->xbutton.x / s;
		double my = (double)ev->xbutton.y / s;
		if (veilUiRectContains(langBtnRect(app), mx, my))
		{
			if (!veilEventBusPublish(VEIL_BUS_LAYOUT_TOGGLE))
			{
				cycleKeyboardLayout(state);
			}
			refreshKeyboardLayout(state);
			sudoficyRender(state, app);
			return;
		}
		if (veilUiRectContains(cancelBtnRect(app), mx, my))
		{
			cancelApp(app);
			return;
		}
		if (veilUiRectContains(authBtnRect(app), mx, my))
		{
			submitAuth(state, app);
			return;
		}
		if (veilUiRectContains(inputRect(app), mx, my))
		{
			bool cleared = false;
			veilInputMouseDown(&app->pwInput, inputRect(app), mx, my, false, veilAnimNowSec(), state->config.reducedMotion, &cleared);
			sudoficyRender(state, app);
		}
		return;
	}
	if (ev->type == ButtonRelease)
	{
		veilInputMouseUp(&app->pwInput);
		return;
	}
	if (ev->type == KeyRelease)
	{
		if (app->layoutGesture.active && !isModifierMaskPhysicallyHeld(state->display, app->layoutModMask))
		{
			if (!veilLayoutGestureEnd(&app->layoutGesture))
			{
				cycleKeyboardLayout(state);
			}
			refreshKeyboardLayout(state);
			sudoficyRender(state, app);
		}
		return;
	}
	if (ev->type == KeyPress)
	{
		XKeyEvent kev = ev->xkey;
		KeySym sym = XLookupKeysym(&kev, 0);
		if (app->layoutGesture.active)
		{
			if (!isModifierMaskPhysicallyHeld(state->display, app->layoutModMask))
			{
				veilLayoutGestureEnd(&app->layoutGesture);
			}
			else if (sym == XK_Escape)
			{
				veilLayoutGestureCancel(&app->layoutGesture);
				return;
			}
			else if (kev.keycode == app->layoutTriggerCode)
			{
				veilLayoutGestureNext(&app->layoutGesture);
				return;
			}
			else
			{
				return;
			}
		}
		if (sym == XK_Escape)
		{
			cancelApp(app);
			return;
		}
		if (sym == XK_Tab || sym == XK_ISO_Left_Tab)
		{
			bool reverse = (sym == XK_ISO_Left_Tab) || ((kev.state & ShiftMask) != 0);
			app->focusTarget = reverse ? (app->focusTarget + 3) % 4 : (app->focusTarget + 1) % 4;
			veilInputSetFocus(&app->pwInput, app->focusTarget == 0, veilAnimNowSec(), state->config.reducedMotion);
			sudoficyRender(state, app);
			return;
		}
		if (app->focusTarget != 0 && (sym == XK_Return || sym == XK_KP_Enter || sym == XK_space))
		{
			if (app->focusTarget == 1)
			{
				if (!veilEventBusPublish(VEIL_BUS_LAYOUT_TOGGLE))
				{
					cycleKeyboardLayout(state);
				}
				refreshKeyboardLayout(state);
				sudoficyRender(state, app);
			}
			else if (app->focusTarget == 2 && !app->busy)
			{
				cancelApp(app);
			}
			else if (app->focusTarget == 3 && !app->busy)
			{
				submitAuth(state, app);
			}
			return;
		}
		if (sym == XK_Return || sym == XK_KP_Enter)
		{
			submitAuth(state, app);
			return;
		}
		if (isLayoutSwitchKey(state, &kev, sym))
		{
			unsigned int modMask = (sym == XK_ISO_Next_Group || sym == XK_ISO_Prev_Group)
				? 0u
				: extractShortcutModMask(state);
			if (modMask != 0u && isModifierMaskPhysicallyHeld(state->display, modMask))
			{
				app->layoutTriggerCode = kev.keycode;
				app->layoutModMask = modMask;
				veilLayoutGestureBegin(&app->layoutGesture, veilAnimNowSec());
			}
			else
			{
				if (!veilEventBusPublish(VEIL_BUS_LAYOUT_TOGGLE))
				{
					cycleKeyboardLayout(state);
				}
				refreshKeyboardLayout(state);
				sudoficyRender(state, app);
			}
			return;
		}
		if (!app->busy)
		{
			veilInputX11HandleKeyEvent(state->display, app->win, &app->pwInput, &kev, veilAnimNowSec());
			refreshKeyboardLayout(state);
			sudoficyRender(state, app);
		}
	}
}
