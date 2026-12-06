#define _POSIX_C_SOURCE 200809L

#include "services/theme/veilThemeSync.h"

#include <X11/Xatom.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static void signalEnvPid(const char *envName, int sig)
{
	const char *val = getenv(envName);
	if (val == NULL || val[0] == '\0')
	{
		return;
	}

	pid_t pid = (pid_t)atoi(val);
	if (pid > 1)
	{
		kill(pid, sig);
	}
}

static int gLastThemeMode = -1;
static int gLastAccentId = -1;
static int gLastReducedMotion = -1;
static int gLastRenderMode = -1;

static bool runThemeCommand(char *const argv[], bool discardOutput)
{
	pid_t child = fork();
	if (child < 0)
	{
		return false;
	}
	if (child == 0)
	{
		if (discardOutput)
		{
			int nullFd = open("/dev/null", O_WRONLY);
			if (nullFd >= 0)
			{
				dup2(nullFd, STDOUT_FILENO);
				dup2(nullFd, STDERR_FILENO);
				close(nullFd);
			}
		}
		execvp(argv[0], argv);
		_exit(127);
	}

	int childStatus = 0;
	while (waitpid(child, &childStatus, 0) < 0)
	{
		if (errno != EINTR)
		{
			return false;
		}
	}
	return WIFEXITED(childStatus) && WEXITSTATUS(childStatus) == 0;
}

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
	char *getGtkColorSchemeArgv[] = { "gsettings", "get", "org.gnome.desktop.interface", "gtk-color-scheme", NULL };
	if (runThemeCommand(getGtkColorSchemeArgv, true))
	{
		char *setGtkColorSchemeArgv[] = {
			"gsettings",
			"set",
			"org.gnome.desktop.interface",
			"gtk-color-scheme",
			gtkColorScheme,
			NULL
		};
		if (!runThemeCommand(setGtkColorSchemeArgv, false))
		{
			fprintf(stderr, "gellium-shell: failed to update GTK selected colors\n");
		}
	}

	char *getAccentArgv[] = { "gsettings", "get", "org.gnome.desktop.interface", "accent-color", NULL };
	if (runThemeCommand(getAccentArgv, true))
	{
		char *setAccentArgv[] = {
			"gsettings",
			"set",
			"org.gnome.desktop.interface",
			"accent-color",
			(char *)gtkAccentValue(state->config.accentId),
			NULL
		};
		if (!runThemeCommand(setAccentArgv, false))
		{
			fprintf(stderr, "gellium-shell: failed to update GTK system accent\n");
		}
	}

	char *getSchemeArgv[] = { "gsettings", "get", "org.gnome.desktop.interface", "color-scheme", NULL };
	if (runThemeCommand(getSchemeArgv, true))
	{
		char *scheme = state->config.themeMode == VEIL_THEME_LIGHT ? "'prefer-light'" : "'prefer-dark'";
		char *setSchemeArgv[] = {
			"gsettings",
			"set",
			"org.gnome.desktop.interface",
			"color-scheme",
			scheme,
			NULL
		};
		if (!runThemeCommand(setSchemeArgv, false))
		{
			fprintf(stderr, "gellium-shell: failed to update GTK system color scheme\n");
		}
	}
}

static void syncX11Dpi(const VeilState *state)
{
	double scale = veilStateComputeDisplayScale(state);
	int dpi = (int)(96.0 * scale + 0.5);
	if (dpi < 96)
	{
		dpi = 96;
	}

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
	bool initial = (gLastThemeMode == -1);

	bool visualChanged = (curTheme != gLastThemeMode || curAccent != gLastAccentId || curRender != gLastRenderMode);
	bool motionChanged = (curReduced != gLastReducedMotion);

	gLastThemeMode = curTheme;
	gLastAccentId = curAccent;
	gLastRenderMode = curRender;
	gLastReducedMotion = curReduced;

	if (visualChanged)
	{
		syncSystemAppearance(state);
	}

	if (!initial && (visualChanged || motionChanged))
	{
		signalEnvPid("GELLIUM_WM_PID", SIGUSR2);
	}
}
