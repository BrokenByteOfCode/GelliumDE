#define _POSIX_C_SOURCE 200809L

#include "services/theme/veilThemeSync.h"
#include "state/veilState.h"
#include "services/x11/veilX11.h"
#include "utils/veilExec.h"

#include <X11/Xatom.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int gLastThemeMode = -1;
static int gLastAccentId = -1;
static int gLastReducedMotion = -1;
static int gLastRenderMode = -1;
static int gLastDpi = -1;
static int gLastCornerRadius = -1;
static int gLastWindowShadows = -1;
static int gLastWindowBlur = -1;
static int gLastSnapRounded = -1;
static int gLastSnapGap = -1;

static const char *gtkAccentValue(VeilAccentId accentId)
{
	switch (accentId)
	{
		case VEIL_ACCENT_SLATE:
			return "'slate'";
		case VEIL_ACCENT_TEAL:
			return "'teal'";
		case VEIL_ACCENT_AMBER:
			return "'yellow'";
		case VEIL_ACCENT_CRIMSON:
			return "'red'";
		case VEIL_ACCENT_MINT:
			return "'green'";
		case VEIL_ACCENT_ROSE:
			return "'pink'";
		case VEIL_ACCENT_VIOLET:
			return "'purple'";
		case VEIL_ACCENT_OCEAN:
		default:
			return "'blue'";
	}
}

static void syncGtkAppearance(const VeilState *state)
{
	VeilColor accent = veilTokensAccentColor(state->config.accentId);
	char gtkColorScheme[192];
	snprintf(
		gtkColorScheme,
		sizeof(gtkColorScheme),
		"'selected_bg_color:#%02x%02x%02x\\nselected_fg_color:#ffffff\\ntheme_selected_bg_color:#%02x%02x%02x\\ntheme_selected_fg_color:#ffffff'",
		(int)(accent.r * 255.0 + 0.5),
		(int)(accent.g * 255.0 + 0.5),
		(int)(accent.b * 255.0 + 0.5),
		(int)(accent.r * 255.0 + 0.5),
		(int)(accent.g * 255.0 + 0.5),
		(int)(accent.b * 255.0 + 0.5)
	);
	char *setGtkColorSchemeArgv[] = {
		"gsettings",
		"set",
		"org.gnome.desktop.interface",
		"gtk-color-scheme",
		gtkColorScheme,
		NULL
	};
	veilExecSpawnArgv(setGtkColorSchemeArgv);

	char *setAccentArgv[] = {
		"gsettings",
		"set",
		"org.gnome.desktop.interface",
		"accent-color",
		(char *)gtkAccentValue(state->config.accentId),
		NULL
	};
	veilExecSpawnArgv(setAccentArgv);

	char *scheme = state->config.themeMode == VEIL_THEME_LIGHT ? "'prefer-light'" : "'prefer-dark'";
	char *setSchemeArgv[] = {
		"gsettings",
		"set",
		"org.gnome.desktop.interface",
		"color-scheme",
		scheme,
		NULL
	};
	veilExecSpawnArgv(setSchemeArgv);
}

static void syncX11Dpi(const VeilState *state)
{
	double scale = veilStateComputeDisplayScale(state);
	int dpi = (int)(96.0 * scale + 0.5);
	if (dpi < 96)
	{
		dpi = 96;
	}
	if (dpi == gLastDpi)
	{
		return;
	}
	gLastDpi = dpi;

	char dpiStr[16];
	snprintf(dpiStr, sizeof(dpiStr), "%d", dpi);
	setenv("GDK_SCALE", "1", 1);
	setenv("GDK_DPI_SCALE", "1", 1);
	setenv("QT_AUTO_SCREEN_SCALE_FACTOR", "0", 1);
	setenv("QT_FONT_DPI", dpiStr, 1);

	if (state == NULL || state->display == NULL || state->root == None)
	{
		return;
	}

	char resBuf[2048];
	int pos = snprintf(resBuf, sizeof(resBuf), "Xft.dpi:\t%d\n", dpi);

	Atom actualType = None;
	int actualFormat = 0;
	unsigned long nitems = 0;
	unsigned long bytesAfter = 0;
	unsigned char *prop = NULL;
	if (XGetWindowProperty(state->display, state->root, XA_RESOURCE_MANAGER, 0, 16384, False, XA_STRING, &actualType, &actualFormat, &nitems, &bytesAfter, &prop) == Success && prop != NULL)
	{
		if (actualType == XA_STRING && actualFormat == 8)
		{
			const char *p = (const char *)prop;
			while (*p != '\0' && pos < (int)sizeof(resBuf) - 2)
			{
				const char *eol = strchr(p, '\n');
				size_t lineLen = eol != NULL ? (size_t)(eol - p) : strlen(p);
				if (strncmp(p, "Xft.dpi:", 8) != 0 && lineLen > 0)
				{
					if ((size_t)pos + lineLen + 2 < sizeof(resBuf))
					{
						memcpy(resBuf + pos, p, lineLen);
						pos += (int)lineLen;
						resBuf[pos++] = '\n';
					}
				}
				if (eol == NULL)
				{
					break;
				}
				p = eol + 1;
			}
		}
		XFree(prop);
	}
	resBuf[pos] = '\0';
	XChangeProperty(state->display, state->root, XA_RESOURCE_MANAGER, XA_STRING, 8, PropModeReplace, (const unsigned char *)resBuf, pos);
	XFlush(state->display);
}

static void syncSystemAppearance(const VeilState *state)
{
	syncX11Dpi(state);
	if (getenv("GELLIUM_DISABLE_SYSTEM_THEME_SYNC") != NULL)
	{
		return;
	}
	syncGtkAppearance(state);
}

void veilThemeSyncApply(const VeilState *state)
{
	int curTheme = (int)state->config.themeMode;
	int curAccent = (int)state->config.accentId;
	int curReduced = state->config.reducedMotion ? 1 : 0;
	int curRender = (int)state->config.renderMode;
	int curCorner = state->config.windowCornerRadius;
	int curShadows = state->config.windowShadows ? 1 : 0;
	int curBlur = state->config.windowBlur ? 1 : 0;
	int curSnapRound = state->config.snapRoundedCorners ? 1 : 0;
	int curSnapGap = state->config.snapGap;
	bool initial = (gLastThemeMode == -1);

	bool visualChanged = (curTheme != gLastThemeMode || curAccent != gLastAccentId || curRender != gLastRenderMode);
	bool motionChanged = (curReduced != gLastReducedMotion);
	bool compChanged = (
		curCorner != gLastCornerRadius ||
		curShadows != gLastWindowShadows ||
		curBlur != gLastWindowBlur ||
		curSnapRound != gLastSnapRounded ||
		curSnapGap != gLastSnapGap
	);

	gLastThemeMode = curTheme;
	gLastAccentId = curAccent;
	gLastRenderMode = curRender;
	gLastReducedMotion = curReduced;
	gLastCornerRadius = curCorner;
	gLastWindowShadows = curShadows;
	gLastWindowBlur = curBlur;
	gLastSnapRounded = curSnapRound;
	gLastSnapGap = curSnapGap;

	if (visualChanged)
	{
		syncSystemAppearance(state);
	}

	if (!initial && (visualChanged || motionChanged || compChanged))
	{
		veilX11BroadcastThemeChange(state->display, state->root);
	}
}
