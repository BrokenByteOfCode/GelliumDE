#define _POSIX_C_SOURCE 200809L

#include "wm/wmInput.h"
#include "wm/wmClient.h"
#include "utils/veilEventBus.h"
#include "utils/veilExec.h"

#include <X11/XKBlib.h>
#include <X11/keysym.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#define WM_MAX_BINDINGS 96

typedef enum
{
	WM_ACT_NONE = 0,
	WM_ACT_SHELL_CMD,
	WM_ACT_TERMINAL,
	WM_ACT_SNAP,
	WM_ACT_MON_PREV,
	WM_ACT_MON_NEXT,
	WM_ACT_CLOSE,
	WM_ACT_TOGGLE_MAX,
	WM_ACT_SNAP_DOWN,
	WM_ACT_MINIMIZE,
	WM_ACT_TOGGLE_FULLSCREEN,
	WM_ACT_CYCLE_NEXT,
	WM_ACT_CYCLE_PREV,
	WM_ACT_NUDGE,
	WM_ACT_EXEC,
	WM_ACT_LAYOUT_GESTURE
} WmActionKind;

typedef struct
{
	unsigned int mods;
	KeyCode keycode;
	WmActionKind kind;
	int argA;
	int argB;
	char command[VEIL_CMD_MAX];
} WmBinding;

static WmBinding gBindings[WM_MAX_BINDINGS];
static int gBindingCount = 0;

static unsigned int cleanMods(unsigned int state)
{
	return state & (ShiftMask | ControlMask | Mod1Mask | Mod4Mask);
}

static bool parseShortcut(Display *dpy, const char *spec, unsigned int *outMods, KeyCode *outKeycode)
{
	if (!spec || spec[0] == '\0')
	{
		return false;
	}
	char copy[VEIL_BIND_MAX];
	snprintf(copy, sizeof(copy), "%s", spec);

	unsigned int mods = 0;
	char keyToken[32] = "";
	char *savePtr = NULL;
	char *tok = strtok_r(copy, "+ \t", &savePtr);
	while (tok)
	{
		if (strcasecmp(tok, "Super") == 0 || strcasecmp(tok, "Mod4") == 0)
		{
			mods |= Mod4Mask;
		}
		else if (strcasecmp(tok, "Alt") == 0 || strcasecmp(tok, "Mod1") == 0)
		{
			mods |= Mod1Mask;
		}
		else if (strcasecmp(tok, "Ctrl") == 0 || strcasecmp(tok, "Control") == 0)
		{
			mods |= ControlMask;
		}
		else if (strcasecmp(tok, "Shift") == 0)
		{
			mods |= ShiftMask;
		}
		else
		{
			snprintf(keyToken, sizeof(keyToken), "%s", tok);
		}
		tok = strtok_r(NULL, "+ \t", &savePtr);
	}
	if (keyToken[0] == '\0')
	{
		return false;
	}

	KeySym sym = NoSymbol;
	if (strcasecmp(keyToken, "Space") == 0)
	{
		sym = XK_space;
	}
	else if (strcasecmp(keyToken, "Return") == 0 || strcasecmp(keyToken, "Enter") == 0)
	{
		sym = XK_Return;
	}
	else if (strcasecmp(keyToken, "Left") == 0)
	{
		sym = XK_Left;
	}
	else if (strcasecmp(keyToken, "Right") == 0)
	{
		sym = XK_Right;
	}
	else if (strcasecmp(keyToken, "Up") == 0)
	{
		sym = XK_Up;
	}
	else if (strcasecmp(keyToken, "Down") == 0)
	{
		sym = XK_Down;
	}
	else if (strcasecmp(keyToken, "Comma") == 0 || strcmp(keyToken, ",") == 0)
	{
		sym = XK_comma;
	}
	else if (strcasecmp(keyToken, "Period") == 0 || strcmp(keyToken, ".") == 0)
	{
		sym = XK_period;
	}
	else if (strcasecmp(keyToken, "Tab") == 0)
	{
		sym = XK_Tab;
	}
	else if (strcasecmp(keyToken, "Escape") == 0 || strcasecmp(keyToken, "Esc") == 0)
	{
		sym = XK_Escape;
	}
	else if (strcasecmp(keyToken, "BackSpace") == 0)
	{
		sym = XK_BackSpace;
	}
	else if (strcasecmp(keyToken, "Delete") == 0)
	{
		sym = XK_Delete;
	}
	else if (strcasecmp(keyToken, "Home") == 0)
	{
		sym = XK_Home;
	}
	else if (strcasecmp(keyToken, "End") == 0)
	{
		sym = XK_End;
	}
	else if (strcasecmp(keyToken, "Page_Up") == 0 || strcasecmp(keyToken, "Prior") == 0)
	{
		sym = XK_Page_Up;
	}
	else if (strcasecmp(keyToken, "Page_Down") == 0 || strcasecmp(keyToken, "Next") == 0)
	{
		sym = XK_Page_Down;
	}
	else if (strcasecmp(keyToken, "grave") == 0 || strcmp(keyToken, "`") == 0)
	{
		sym = XK_grave;
	}
	else if (strcasecmp(keyToken, "minus") == 0 || strcmp(keyToken, "-") == 0)
	{
		sym = XK_minus;
	}
	else if (strcasecmp(keyToken, "equal") == 0 || strcmp(keyToken, "=") == 0)
	{
		sym = XK_equal;
	}
	else if (strcasecmp(keyToken, "slash") == 0 || strcmp(keyToken, "/") == 0)
	{
		sym = XK_slash;
	}
	else if (strcasecmp(keyToken, "backslash") == 0 || strcmp(keyToken, "\\") == 0)
	{
		sym = XK_backslash;
	}
	else if (strcasecmp(keyToken, "Print") == 0 || strcasecmp(keyToken, "PrtSc") == 0)
	{
		sym = XK_Print;
	}
	else if (strlen(keyToken) == 1)
	{
		char lower[2] = { (char)tolower((unsigned char)keyToken[0]), '\0' };
		sym = XStringToKeysym(lower);
	}
	else
	{
		sym = XStringToKeysym(keyToken);
	}
	if (sym == NoSymbol)
	{
		return false;
	}
	KeyCode code = XKeysymToKeycode(dpy, sym);
	if (code == 0)
	{
		return false;
	}
	*outMods = mods;
	*outKeycode = code;
	return true;
}

static void addBinding(WmState *state, unsigned int mods, KeyCode code, WmActionKind kind, int argA, int argB, const char *cmd)
{
	if (code == 0 || gBindingCount >= WM_MAX_BINDINGS)
	{
		return;
	}
	WmBinding *b = &gBindings[gBindingCount++];
	b->mods = mods;
	b->keycode = code;
	b->kind = kind;
	b->argA = argA;
	b->argB = argB;
	if (cmd)
	{
		snprintf(b->command, sizeof(b->command), "%s", cmd);
	}
	else
	{
		b->command[0] = '\0';
	}

	unsigned int lockMasks[4] = { 0, LockMask, Mod2Mask, LockMask | Mod2Mask };
	for (int i = 0; i < 4; i++)
	{
		XGrabKey(state->display, code, mods | lockMasks[i], state->root, True, GrabModeAsync, GrabModeAsync);
	}
}

static void addSpecBinding(WmState *state, const char *spec, WmActionKind kind, int argA, int argB, const char *cmd)
{
	unsigned int mods = 0;
	KeyCode code = 0;
	if (parseShortcut(state->display, spec, &mods, &code))
	{
		addBinding(state, mods, code, kind, argA, argB, cmd);
	}
}

void wmInputGrabKeys(WmState *state)
{
	XUngrabKey(state->display, AnyKey, AnyModifier, state->root);
	gBindingCount = 0;

	const VeilConfig *cfg = &state->config;
	addSpecBinding(state, cfg->shortcuts[VEIL_KEY_LAUNCHER], WM_ACT_SHELL_CMD, 0, 0, "launcher");
	addSpecBinding(state, cfg->shortcuts[VEIL_KEY_RUN], WM_ACT_SHELL_CMD, 0, 0, "run");
	addSpecBinding(state, cfg->shortcuts[VEIL_KEY_RESTART], WM_ACT_SHELL_CMD, 0, 0, "restart");
	addSpecBinding(state, cfg->shortcuts[VEIL_KEY_CONTROL], WM_ACT_SHELL_CMD, 0, 0, "control");
	addSpecBinding(state, cfg->shortcuts[VEIL_KEY_SETTINGS], WM_ACT_SHELL_CMD, 0, 0, "settings");
	addSpecBinding(state, cfg->shortcuts[VEIL_KEY_TERMINAL], WM_ACT_TERMINAL, 0, 0, NULL);
	addSpecBinding(state, cfg->shortcuts[VEIL_KEY_SNAP_LEFT], WM_ACT_SNAP, WM_SNAP_LEFT, 0, NULL);
	addSpecBinding(state, cfg->shortcuts[VEIL_KEY_SNAP_RIGHT], WM_ACT_SNAP, WM_SNAP_RIGHT, 0, NULL);
	addSpecBinding(state, cfg->shortcuts[VEIL_KEY_SNAP_MAX], WM_ACT_TOGGLE_MAX, 0, 0, NULL);
	addSpecBinding(state, cfg->shortcuts[VEIL_KEY_SNAP_DOWN], WM_ACT_SNAP_DOWN, 0, 0, NULL);
	addSpecBinding(state, cfg->shortcuts[VEIL_KEY_MON_PREV], WM_ACT_MON_PREV, 0, 0, NULL);
	addSpecBinding(state, cfg->shortcuts[VEIL_KEY_MON_NEXT], WM_ACT_MON_NEXT, 0, 0, NULL);
	addSpecBinding(state, cfg->shortcuts[VEIL_KEY_CLOSE], WM_ACT_CLOSE, 0, 0, NULL);
	addSpecBinding(state, cfg->shortcuts[VEIL_KEY_INPUT_SOURCE], WM_ACT_LAYOUT_GESTURE, 0, 0, NULL);

	addSpecBinding(state, "Alt+F4", WM_ACT_CLOSE, 0, 0, NULL);
	addSpecBinding(state, "Alt+Tab", WM_ACT_CYCLE_NEXT, 0, 0, NULL);
	addSpecBinding(state, "Alt+Shift+Tab", WM_ACT_CYCLE_PREV, 0, 0, NULL);
	addSpecBinding(state, "Alt+F10", WM_ACT_TOGGLE_MAX, 0, 0, NULL);
	addSpecBinding(state, "Alt+F11", WM_ACT_TOGGLE_FULLSCREEN, 0, 0, NULL);
	addSpecBinding(state, "Super+F11", WM_ACT_TOGGLE_FULLSCREEN, 0, 0, NULL);
	addSpecBinding(state, "Super+H", WM_ACT_MINIMIZE, 0, 0, NULL);
	addSpecBinding(state, "Super+Shift+C", WM_ACT_SNAP, WM_SNAP_CENTER, 0, NULL);
	addSpecBinding(state, "Super+Ctrl+Left", WM_ACT_SNAP, WM_SNAP_TOP_LEFT, 0, NULL);
	addSpecBinding(state, "Super+Ctrl+Right", WM_ACT_SNAP, WM_SNAP_TOP_RIGHT, 0, NULL);
	addSpecBinding(state, "Super+Ctrl+Down", WM_ACT_SNAP, WM_SNAP_BOTTOM_LEFT, 0, NULL);
	addSpecBinding(state, "Super+Ctrl+Up", WM_ACT_SNAP, WM_SNAP_BOTTOM_RIGHT, 0, NULL);
	addSpecBinding(state, "Super+Alt+Left", WM_ACT_NUDGE, -48, 0, NULL);
	addSpecBinding(state, "Super+Alt+Right", WM_ACT_NUDGE, 48, 0, NULL);
	addSpecBinding(state, "Super+Alt+Up", WM_ACT_NUDGE, 0, -48, NULL);
	addSpecBinding(state, "Super+Alt+Down", WM_ACT_NUDGE, 0, 48, NULL);
	addSpecBinding(state, "XF86AudioRaiseVolume", WM_ACT_SHELL_CMD, 0, 0, "volume-up");
	addSpecBinding(state, "XF86AudioLowerVolume", WM_ACT_SHELL_CMD, 0, 0, "volume-down");
	addSpecBinding(state, "XF86AudioMute", WM_ACT_SHELL_CMD, 0, 0, "volume-mute");
	addSpecBinding(state, "XF86AudioPlay", WM_ACT_SHELL_CMD, 0, 0, "media-toggle");
	addSpecBinding(state, "XF86AudioPause", WM_ACT_SHELL_CMD, 0, 0, "media-toggle");
	addSpecBinding(state, "XF86AudioNext", WM_ACT_SHELL_CMD, 0, 0, "media-next");
	addSpecBinding(state, "XF86AudioPrev", WM_ACT_SHELL_CMD, 0, 0, "media-prev");

	if (cfg->dockSuperNumbers)
	{
		for (int slot = 1; slot <= 10; slot++)
		{
			int keyNum = (slot == 10) ? 0 : slot;
			char spec[32];
			char cmd[32];
			snprintf(spec, sizeof(spec), "Super+%d", keyNum);
			snprintf(cmd, sizeof(cmd), "dock-slot %d", slot);
			addSpecBinding(state, spec, WM_ACT_SHELL_CMD, 0, 0, cmd);

			snprintf(spec, sizeof(spec), "Super+Ctrl+%d", keyNum);
			snprintf(cmd, sizeof(cmd), "dock-slot-new %d", slot);
			addSpecBinding(state, spec, WM_ACT_SHELL_CMD, 0, 0, cmd);
		}
	}

	for (int i = 0; i < cfg->customShortcutCount; i++)
	{
		const VeilCustomShortcut *cs = &cfg->customShortcuts[i];
		if (cs->binding[0] != '\0' && cs->command[0] != '\0')
		{
			addSpecBinding(state, cs->binding, WM_ACT_EXEC, 0, 0, cs->command);
		}
	}
}

static void launchTerminal(const VeilConfig *cfg)
{
	if (cfg != NULL && cfg->terminalCommand[0] != '\0')
	{
		veilExecSpawnDetached(cfg->terminalCommand);
		return;
	}

	const char *envTerm = getenv("TERMINAL");
	if (envTerm != NULL && envTerm[0] != '\0')
	{
		veilExecSpawnDetached(envTerm);
		return;
	}

	static const char *const kTerminals[] = {
		"alacritty", "kitty", "wezterm", "ghostty", "st",
		"urxvt", "rxvt", "xfce4-terminal", "konsole",
		"gnome-terminal", "mate-terminal", "lxterminal",
		"tilix", "terminator", "sakura", "xterm", "uxterm"
	};
	char termPath[256];
	for (int i = 0; i < (int)(sizeof(kTerminals) / sizeof(kTerminals[0])); i++)
	{
		if (veilExecFindInPath(kTerminals[i], termPath, (int)sizeof(termPath)))
		{
			char *const argv[] = { termPath, NULL };
			veilExecSpawnArgv(argv);
			return;
		}
	}
}

static void executeBinding(WmState *state, const WmBinding *b)
{
	WmClient *active = wmClientFind(state, state->activeClient);

	switch (b->kind)
	{
		case WM_ACT_SHELL_CMD:
			veilIpcSend(b->command);
			break;
		case WM_ACT_TERMINAL:
			launchTerminal(&state->config);
			break;
		case WM_ACT_SNAP:
			if (active)
			{
				wmClientSnap(state, active, (WmSnapZone)b->argA);
			}
			break;
		case WM_ACT_TOGGLE_MAX:
			if (active)
			{
				wmClientToggleMaximize(state, active);
			}
			break;
		case WM_ACT_SNAP_DOWN:
			if (active)
			{
				if (active->fullscreen)
				{
					wmClientSetFullscreen(state, active, false);
				}
				else if (active->maximized)
				{
					wmClientSetMaximized(state, active, false);
				}
				else if (active->snappedZone != WM_SNAP_NONE)
				{
					wmClientUnsnap(state, active);
				}
				else
				{
					wmClientMinimize(state, active);
				}
			}
			break;
		case WM_ACT_EXEC:
			if (b->command[0] != '\0')
			{
				veilExecSpawnDetached(b->command);
			}
			break;
		case WM_ACT_MINIMIZE:
			if (active)
			{
				wmClientMinimize(state, active);
			}
			break;
		case WM_ACT_TOGGLE_FULLSCREEN:
			if (active)
			{
				wmClientSetFullscreen(state, active, !active->fullscreen);
			}
			break;
		case WM_ACT_MON_PREV:
			if (active)
			{
				wmClientMoveToMonitor(state, active, -1);
			}
			break;
		case WM_ACT_MON_NEXT:
			if (active)
			{
				wmClientMoveToMonitor(state, active, 1);
			}
			break;
		case WM_ACT_CLOSE:
			if (active)
			{
				wmClientClose(state, active);
			}
			break;
		case WM_ACT_CYCLE_NEXT:
			if (!veilIpcSend("switcher-alt-next"))
			{
				wmClientCycleFocus(state, 1);
			}
			break;
		case WM_ACT_CYCLE_PREV:
			if (!veilIpcSend("switcher-alt-prev"))
			{
				wmClientCycleFocus(state, -1);
			}
			break;
		case WM_ACT_NUDGE:
			if (active)
			{
				wmClientNudge(state, active, b->argA, b->argB);
			}
			break;
		default:
			break;
	}
}

static double layoutNowSec(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static bool isSuperKeycode(WmState *state, KeyCode keycode)
{
	for (int i = 0; i < state->layoutSuperCount; i++)
	{
		if (state->layoutSuperCodes[i] == keycode)
		{
			return true;
		}
	}

	KeySym sym = XkbKeycodeToKeysym(state->display, keycode, 0, 0);
	return sym == XK_Super_L || sym == XK_Super_R || sym == XK_Meta_L || sym == XK_Meta_R;
}

static void addSuperCode(WmState *state, KeySym sym)
{
	if (state->layoutSuperCount >= (int)(sizeof(state->layoutSuperCodes) / sizeof(state->layoutSuperCodes[0])))
	{
		return;
	}

	KeyCode code = XKeysymToKeycode(state->display, sym);
	if (code == 0)
	{
		return;
	}

	for (int i = 0; i < state->layoutSuperCount; i++)
	{
		if (state->layoutSuperCodes[i] == code)
		{
			return;
		}
	}

	state->layoutSuperCodes[state->layoutSuperCount++] = code;
}

static bool isAnySuperPhysicallyHeld(const WmState *state)
{
	if (state == NULL || state->display == NULL || state->layoutSuperCount <= 0)
	{
		return false;
	}

	char keys[32];
	XQueryKeymap(state->display, keys);
	for (int i = 0; i < state->layoutSuperCount; i++)
	{
		KeyCode kc = state->layoutSuperCodes[i];
		if (kc != 0 && (keys[kc >> 3] & (1 << (kc & 7))) != 0)
		{
			return true;
		}
	}
	return false;
}

static void promoteLayoutGesture(WmState *state)
{
	if (state->layoutGestureShown)
	{
		return;
	}

	state->layoutGestureShown = true;
	veilEventBusPublish(VEIL_BUS_LAYOUT_GESTURE_START);
}

static void endLayoutGesture(WmState *state);

static void beginLayoutGesture(WmState *state)
{
	if (state->layoutGestureActive)
	{
		return;
	}

	KeyCode space = XKeysymToKeycode(state->display, XK_space);
	if (space == 0)
	{
		veilEventBusPublish(VEIL_BUS_LAYOUT_TOGGLE);
		return;
	}

	int grabResult = XGrabKeyboard(state->display, state->root, False, GrabModeAsync, GrabModeAsync, CurrentTime);
	if (grabResult != GrabSuccess)
	{
		veilEventBusPublish(VEIL_BUS_LAYOUT_TOGGLE);
		return;
	}

	state->layoutGestureActive = true;
	state->layoutGestureShown = false;
	state->layoutGestureStartSec = layoutNowSec();
	state->layoutSpaceCode = space;
	state->layoutSuperCount = 0;
	addSuperCode(state, XK_Super_L);
	addSuperCode(state, XK_Super_R);
	addSuperCode(state, XK_Meta_L);
	addSuperCode(state, XK_Meta_R);
	XFlush(state->display);
	if (!isAnySuperPhysicallyHeld(state))
	{
		endLayoutGesture(state);
		return;
	}
}

static void endLayoutGesture(WmState *state)
{
	if (!state->layoutGestureActive)
	{
		return;
	}

	bool wasShown = state->layoutGestureShown;
	state->layoutGestureActive = false;
	state->layoutGestureShown = false;

	XUngrabKeyboard(state->display, CurrentTime);
	XFlush(state->display);

	if (wasShown)
	{
		veilEventBusPublish(VEIL_BUS_LAYOUT_GESTURE_END);
	}
	else
	{
		veilEventBusPublish(VEIL_BUS_LAYOUT_TOGGLE);
	}
}

void wmInputCancelLayoutGesture(WmState *state)
{
	if (!state->layoutGestureActive)
	{
		return;
	}

	state->layoutGestureActive = false;
	state->layoutGestureShown = false;
	XUngrabKeyboard(state->display, CurrentTime);
	XFlush(state->display);
}

static void handleLayoutGestureKeyPress(WmState *state, const XKeyEvent *ev)
{
	if (!isAnySuperPhysicallyHeld(state))
	{
		endLayoutGesture(state);
		return;
	}

	if (XLookupKeysym((XKeyEvent *)ev, 0) == XK_Escape)
	{
		bool wasShown = state->layoutGestureShown;
		wmInputCancelLayoutGesture(state);
		if (wasShown)
		{
			veilEventBusPublish(VEIL_BUS_LAYOUT_GESTURE_END);
		}
		return;
	}

	if (ev->keycode != state->layoutSpaceCode)
	{
		return;
	}

	if (!state->layoutGestureShown)
	{
		promoteLayoutGesture(state);
	}

	veilEventBusPublish(VEIL_BUS_LAYOUT_GESTURE_NEXT);
}

void wmInputHandleKeyPress(WmState *state, const XKeyEvent *ev)
{
	if (state->layoutGestureActive)
	{
		handleLayoutGestureKeyPress(state, ev);
		return;
	}

	unsigned int mods = cleanMods(ev->state);
	for (int i = 0; i < gBindingCount; i++)
	{
		if (gBindings[i].keycode == ev->keycode && gBindings[i].mods == mods)
		{
			if (gBindings[i].kind == WM_ACT_LAYOUT_GESTURE)
			{
				beginLayoutGesture(state);
			}
			else
			{
				executeBinding(state, &gBindings[i]);
			}
			return;
		}
	}
}

void wmInputHandleKeyRelease(WmState *state, const XKeyEvent *ev)
{
	if (!state->layoutGestureActive)
	{
		return;
	}

	if (ev->keycode == state->layoutSpaceCode)
	{
		return;
	}

	if (isSuperKeycode(state, ev->keycode))
	{
		endLayoutGesture(state);
	}
}

void wmInputLayoutGestureTick(WmState *state)
{
	if (!state->layoutGestureActive)
	{
		return;
	}

	if (!isAnySuperPhysicallyHeld(state))
	{
		endLayoutGesture(state);
		return;
	}

	if (!state->layoutGestureShown && layoutNowSec() - state->layoutGestureStartSec >= 0.22)
	{
		promoteLayoutGesture(state);
	}
}

int wmInputLayoutGesturePollMs(WmState *state)
{
	if (state->layoutGestureActive)
	{
		return 16;
	}

	return -1;
}
