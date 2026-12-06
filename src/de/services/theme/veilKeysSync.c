#define _POSIX_C_SOURCE 200809L

#include "services/theme/veilKeysSync.h"

#include <X11/XKBlib.h>
#include <X11/keysym.h>
#include <ctype.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void signalWmReload(void)
{
	const char *wmPidEnv = getenv("GELLIUM_WM_PID");
	if (wmPidEnv != NULL && wmPidEnv[0] != '\0')
	{
		pid_t pid = (pid_t)atoi(wmPidEnv);
		if (pid > 1)
		{
			kill(pid, SIGUSR2);
		}
	}
}

void veilKeysSyncWrite(const VeilConfig *config)
{
	(void)config;
	signalWmReload();
}

static bool isModifierKeySym(KeySym sym)
{
	return sym == XK_Shift_L || sym == XK_Shift_R ||
		sym == XK_Control_L || sym == XK_Control_R ||
		sym == XK_Alt_L || sym == XK_Alt_R ||
		sym == XK_Meta_L || sym == XK_Meta_R ||
		sym == XK_Super_L || sym == XK_Super_R ||
		sym == XK_Hyper_L || sym == XK_Hyper_R ||
		sym == XK_ISO_Level3_Shift || sym == XK_Caps_Lock || sym == XK_Num_Lock;
}

bool veilKeysFormatEvent(const XKeyEvent *ev, char *outBuf, int outSize)
{
	KeySym sym = NoSymbol;
	if (ev != NULL && ev->display != NULL)
	{
		sym = XkbKeycodeToKeysym(ev->display, (KeyCode)ev->keycode, 0, 0);
	}
	if (sym == NoSymbol)
	{
		sym = XLookupKeysym((XKeyEvent *)ev, 0);
	}
	if (sym == NoSymbol || isModifierKeySym(sym))
	{
		return false;
	}

	const char *keyName = XKeysymToString(sym);
	if (keyName == NULL || keyName[0] == '\0')
	{
		return false;
	}

	outBuf[0] = '\0';
	if (ev->state & Mod4Mask)
	{
		strncat(outBuf, "Mod4 ", (size_t)outSize - strlen(outBuf) - 1);
	}

	if (ev->state & ControlMask)
	{
		strncat(outBuf, "Control ", (size_t)outSize - strlen(outBuf) - 1);
	}

	if (ev->state & Mod1Mask)
	{
		strncat(outBuf, "Mod1 ", (size_t)outSize - strlen(outBuf) - 1);
	}

	if (ev->state & ShiftMask)
	{
		strncat(outBuf, "Shift ", (size_t)outSize - strlen(outBuf) - 1);
	}

	strncat(outBuf, keyName, (size_t)outSize - strlen(outBuf) - 1);
	return true;
}

void veilKeysFormatDisplay(const char *bind, char *outBuf, int outSize)
{
	outBuf[0] = '\0';
	if (bind == NULL || bind[0] == '\0')
	{
		snprintf(outBuf, (size_t)outSize, "Unset");
		return;
	}

	char copy[VEIL_BIND_MAX];
	snprintf(copy, sizeof(copy), "%s", bind);
	char *savePtr = NULL;
	char *tok = strtok_r(copy, " ", &savePtr);
	bool first = true;
	while (tok != NULL)
	{
		if (!first)
		{
			strncat(outBuf, " + ", (size_t)outSize - strlen(outBuf) - 1);
		}

		first = false;
		if (strcmp(tok, "Mod4") == 0)
		{
			strncat(outBuf, "Super", (size_t)outSize - strlen(outBuf) - 1);
		}
		else if (strcmp(tok, "Mod1") == 0)
		{
			strncat(outBuf, "Alt", (size_t)outSize - strlen(outBuf) - 1);
		}
		else if (strcmp(tok, "Control") == 0)
		{
			strncat(outBuf, "Ctrl", (size_t)outSize - strlen(outBuf) - 1);
		}
		else if (strcmp(tok, "space") == 0)
		{
			strncat(outBuf, "Space", (size_t)outSize - strlen(outBuf) - 1);
		}
		else if (strcmp(tok, "comma") == 0)
		{
			strncat(outBuf, ",", (size_t)outSize - strlen(outBuf) - 1);
		}
		else if (strcmp(tok, "Return") == 0)
		{
			strncat(outBuf, "Enter", (size_t)outSize - strlen(outBuf) - 1);
		}
		else if (strcmp(tok, "Print") == 0)
		{
			strncat(outBuf, "PrtSc", (size_t)outSize - strlen(outBuf) - 1);
		}
		else if (strlen(tok) == 1)
		{
			char up[2] = { (char)toupper((unsigned char)tok[0]), '\0' };
			strncat(outBuf, up, (size_t)outSize - strlen(outBuf) - 1);
		}
		else
		{
			strncat(outBuf, tok, (size_t)outSize - strlen(outBuf) - 1);
		}

		tok = strtok_r(NULL, " ", &savePtr);
	}
}
