#include "state/veilConfig.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static double clampDouble(double value, double minVal, double maxVal)
{
	if (value < minVal)
	{
		return minVal;
	}

	if (value > maxVal)
	{
		return maxVal;
	}

	return value;
}

static int clampInt(int value, int minVal, int maxVal)
{
	if (value < minVal)
	{
		return minVal;
	}

	if (value > maxVal)
	{
		return maxVal;
	}

	return value;
}

void veilConfigGetDir(char *buffer, int bufferSize)
{
	const char *xdgConfig = getenv("XDG_CONFIG_HOME");
	if (xdgConfig != NULL && xdgConfig[0] == '/')
	{
		snprintf(buffer, (size_t)bufferSize, "%s/gellium", xdgConfig);
		return;
	}

	const char *home = getenv("HOME");
	if (home == NULL || home[0] == '\0')
	{
		snprintf(buffer, (size_t)bufferSize, "/tmp/gellium-config");
		return;
	}

	snprintf(buffer, (size_t)bufferSize, "%s/.config/gellium", home);
}

static void ensureConfigDir(void)
{
	char dirPath[VEIL_PATH_MAX];
	veilConfigGetDir(dirPath, (int)sizeof(dirPath));

	char *slash = strrchr(dirPath, '/');
	if (slash != NULL && slash != dirPath)
	{
		*slash = '\0';
		mkdir(dirPath, 0755);
		*slash = '/';
	}
	mkdir(dirPath, 0755);
}

void veilConfigGetPath(char *buffer, int bufferSize)
{
	char dirPath[VEIL_PATH_MAX];
	veilConfigGetDir(dirPath, (int)sizeof(dirPath));
	snprintf(buffer, (size_t)bufferSize, "%.490s/settings.conf", dirPath);
}

void veilConfigInitDefaults(VeilConfig *config)
{
	memset(config, 0, sizeof(*config));
	config->themeMode = VEIL_THEME_DARK;
	snprintf(config->language, sizeof(config->language), "english");
	config->accentId = VEIL_ACCENT_OCEAN;
	config->glassOpacity = 0.78;
	config->barHeight = 32;
	config->barPlacement = VEIL_BAR_ALL_MONITORS;
	config->barLogoSide = VEIL_BAR_LOGO_LEFT;
	config->dockPlacement = VEIL_DOCK_FOLLOW_CURSOR;
	config->primaryMonitor[0] = '\0';
	config->dockIconSize = 46;
	config->dockMagnify = true;
	config->dockMagnifyScale = 1.48;
	config->dockVisibility = VEIL_DOCK_VIS_INTELLIGENT;
	config->dockAllMonitors = true;
	config->dockSuperNumbers = true;
	config->switcherAllMonitors = true;
	config->switcherShowMinimized = true;
	config->snapRoundedCorners = false;
	config->snapGap = 6;
	config->windowCornerRadius = 12;
	config->windowShadows = true;
	config->windowBlur = true;
	config->clock24Hour = true;
	config->clockShowSeconds = false;
	config->barShowDate = true;
	config->barShowActiveApp = true;
	config->notifyPosition = VEIL_NOTIFY_TOP_RIGHT;
	config->notifyTimeoutSec = 5;
	config->reducedMotion = false;
	config->perfOverlay = false;
	config->renderMode = VEIL_RENDER_AUTO;
	config->brightnessPercent = 100.0;
	config->screenOffMinutes = 10;
	config->sleepMinutes = 0;
	config->wallpaperPreset = VEIL_WALLPAPER_DUSK;
	config->wallpaperFit = VEIL_WALLPAPER_FIT_FILL;
	config->wallpaperPath[0] = '\0';
	config->pinnedCount = 0;
	config->customShortcutCount = 0;
	veilConfigResetShortcuts(config);
	memset(config->keyboardLayouts, 0, sizeof(config->keyboardLayouts));
	memset(config->keyboardLayoutEnabled, 0, sizeof(config->keyboardLayoutEnabled));
	config->keyboardLayoutCount = 2;
	snprintf(config->keyboardLayouts[0], VEIL_LAYOUT_CODE_MAX, "us");
	snprintf(config->keyboardLayouts[1], VEIL_LAYOUT_CODE_MAX, "ua");
	config->keyboardLayoutEnabled[0] = true;
	config->keyboardLayoutEnabled[1] = true;
	config->keyboardLayoutsConfigured = false;
	config->keyboardPerWindow = false;
	config->keyboardAltCharKey[0] = '\0';
	config->keyboardComposeKey[0] = '\0';
}

static void parseCustomShortcutLine(VeilConfig *config, const char *value)
{
	if (value == NULL || value[0] == '\0')
	{
		return;
	}

	const char *sep1 = strchr(value, '|');
	if (sep1 == NULL)
	{
		return;
	}
	const char *sep2 = strchr(sep1 + 1, '|');
	if (sep2 == NULL)
	{
		return;
	}

	char bindBuf[VEIL_BIND_MAX];
	char labelBuf[VEIL_NAME_MAX];
	size_t bindLen = (size_t)(sep1 - value);
	if (bindLen >= sizeof(bindBuf))
	{
		bindLen = sizeof(bindBuf) - 1;
	}
	memcpy(bindBuf, value, bindLen);
	bindBuf[bindLen] = '\0';

	size_t labelLen = (size_t)(sep2 - (sep1 + 1));
	if (labelLen >= sizeof(labelBuf))
	{
		labelLen = sizeof(labelBuf) - 1;
	}
	memcpy(labelBuf, sep1 + 1, labelLen);
	labelBuf[labelLen] = '\0';

	veilConfigAddCustomShortcut(config, labelBuf, bindBuf, sep2 + 1);
}

static void parsePinnedList(VeilConfig *config, const char *value)
{
	config->pinnedCount = 0;
	if (value == NULL || value[0] == '\0')
	{
		return;
	}

	char copy[VEIL_PATH_MAX * 2];
	snprintf(copy, sizeof(copy), "%s", value);
	char *savePtr = NULL;
	char *token = strtok_r(copy, ",", &savePtr);
	while (token != NULL && config->pinnedCount < VEIL_MAX_PINNED)
	{
		while (*token == ' ' || *token == '\t')
		{
			token++;
		}

		if (token[0] != '\0')
		{
			snprintf(config->pinnedIds[config->pinnedCount], VEIL_NAME_MAX, "%s", token);
			config->pinnedCount++;
		}

		token = strtok_r(NULL, ",", &savePtr);
	}
}

void veilConfigLoad(VeilConfig *config)
{
	veilConfigInitDefaults(config);

	char path[VEIL_PATH_MAX];
	veilConfigGetPath(path, (int)sizeof(path));
	FILE *file = fopen(path, "r");
	if (file == NULL)
	{
		return;
	}

	char line[VEIL_PATH_MAX * 2];
	bool layoutsSeen = false;
	while (fgets(line, (int)sizeof(line), file) != NULL)
	{
		size_t len = strlen(line);
		while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
		{
			line[len - 1] = '\0';
			len--;
		}

		char *eq = strchr(line, '=');
		if (eq == NULL)
		{
			continue;
		}

		*eq = '\0';
		const char *key = line;
		const char *val = eq + 1;

		if (strcmp(key, "themeMode") == 0)
		{
			config->themeMode = strcmp(val, "light") == 0 ? VEIL_THEME_LIGHT : VEIL_THEME_DARK;
		}
		else if (strcmp(key, "language") == 0)
		{
			if (strcmp(val, "english") == 0 || strcmp(val, "ukrainian") == 0 || strcmp(val, "belarusian") == 0)
			{
				snprintf(config->language, sizeof(config->language), "%s", val);
			}
		}
		else if (strcmp(key, "accentId") == 0)
		{
			config->accentId = (VeilAccentId)clampInt(atoi(val), 0, VEIL_ACCENT_COUNT - 1);
		}
		else if (strcmp(key, "glassOpacity") == 0)
		{
			config->glassOpacity = clampDouble(atof(val), 0.45, 0.98);
		}
		else if (strcmp(key, "barHeight") == 0)
		{
			config->barHeight = clampInt(atoi(val), 26, 44);
		}
		else if (strcmp(key, "barPlacement") == 0)
		{
			config->barPlacement = (VeilBarPlacement)clampInt(atoi(val), 0, 2);
		}
		else if (strcmp(key, "barLogoSide") == 0)
		{
			config->barLogoSide = (VeilBarLogoSide)clampInt(atoi(val), 0, 1);
		}
		else if (strcmp(key, "dockPlacement") == 0)
		{
			config->dockPlacement = (VeilDockPlacement)clampInt(atoi(val), 0, 2);
		}
		else if (strcmp(key, "primaryMonitor") == 0)
		{
			snprintf(config->primaryMonitor, sizeof(config->primaryMonitor), "%s", val);
		}
		else if (strcmp(key, "dockIconSize") == 0)
		{
			config->dockIconSize = clampInt(atoi(val), 34, 64);
		}
		else if (strcmp(key, "dockMagnify") == 0)
		{
			config->dockMagnify = atoi(val) != 0;
		}
		else if (strcmp(key, "dockMagnifyScale") == 0)
		{
			config->dockMagnifyScale = clampDouble(atof(val), 1.0, 1.75);
		}
		else if (strcmp(key, "dockVisibility") == 0)
		{
			config->dockVisibility = (VeilDockVisibility)clampInt(atoi(val), 0, 2);
		}
		else if (strcmp(key, "dockAutoHide") == 0)
		{
			config->dockVisibility = atoi(val) != 0 ? VEIL_DOCK_VIS_INTELLIGENT : VEIL_DOCK_VIS_ALWAYS;
		}
		else if (strcmp(key, "dockAllMonitors") == 0)
		{
			config->dockAllMonitors = atoi(val) != 0;
		}
		else if (strcmp(key, "dockSuperNumbers") == 0)
		{
			config->dockSuperNumbers = atoi(val) != 0;
		}
		else if (strcmp(key, "switcherAllMonitors") == 0)
		{
			config->switcherAllMonitors = atoi(val) != 0;
		}
		else if (strcmp(key, "switcherShowMinimized") == 0)
		{
			config->switcherShowMinimized = atoi(val) != 0;
		}
		else if (strcmp(key, "snapRoundedCorners") == 0)
		{
			config->snapRoundedCorners = atoi(val) != 0;
		}
		else if (strcmp(key, "snapGap") == 0)
		{
			config->snapGap = clampInt(atoi(val), 0, 20);
		}
		else if (strcmp(key, "windowCornerRadius") == 0)
		{
			config->windowCornerRadius = clampInt(atoi(val), 0, 20);
		}
		else if (strcmp(key, "windowShadows") == 0)
		{
			config->windowShadows = atoi(val) != 0;
		}
		else if (strcmp(key, "windowBlur") == 0)
		{
			config->windowBlur = atoi(val) != 0;
		}
		else if (strcmp(key, "clock24Hour") == 0)
		{
			config->clock24Hour = atoi(val) != 0;
		}
		else if (strcmp(key, "clockShowSeconds") == 0)
		{
			config->clockShowSeconds = atoi(val) != 0;
		}
		else if (strcmp(key, "barShowDate") == 0)
		{
			config->barShowDate = atoi(val) != 0;
		}
		else if (strcmp(key, "barShowActiveApp") == 0)
		{
			config->barShowActiveApp = atoi(val) != 0;
		}
		else if (strcmp(key, "notifyPosition") == 0)
		{
			config->notifyPosition = (VeilNotifyPosition)clampInt(atoi(val), 0, 3);
		}
		else if (strcmp(key, "notifyTimeoutSec") == 0)
		{
			config->notifyTimeoutSec = clampInt(atoi(val), 2, 15);
		}
		else if (strcmp(key, "reducedMotion") == 0)
		{
			config->reducedMotion = atoi(val) != 0;
		}
		else if (strcmp(key, "perfOverlay") == 0)
		{
			config->perfOverlay = atoi(val) != 0;
		}
		else if (strcmp(key, "renderMode") == 0)
		{
			if (strcmp(val, "vulkan") == 0)
			{
				config->renderMode = VEIL_RENDER_VULKAN;
			}
			else if (strcmp(val, "software") == 0)
			{
				config->renderMode = VEIL_RENDER_SOFTWARE;
			}
			else
			{
				config->renderMode = VEIL_RENDER_AUTO;
			}
		}
		else if (strcmp(key, "brightnessPercent") == 0)
		{
			config->brightnessPercent = clampDouble(atof(val), 15.0, 100.0);
		}
		else if (strcmp(key, "screenOffMinutes") == 0)
		{
			config->screenOffMinutes = clampInt(atoi(val), 0, 240);
		}
		else if (strcmp(key, "sleepMinutes") == 0)
		{
			config->sleepMinutes = clampInt(atoi(val), 0, 240);
		}
		else if (strcmp(key, "wallpaperPreset") == 0)
		{
			config->wallpaperPreset = (VeilWallpaperPreset)clampInt(atoi(val), 0, 4);
		}
		else if (strcmp(key, "wallpaperFit") == 0)
		{
			config->wallpaperFit = (VeilWallpaperFit)clampInt(atoi(val), 0, 4);
		}
		else if (strcmp(key, "wallpaperPath") == 0)
		{
			snprintf(config->wallpaperPath, sizeof(config->wallpaperPath), "%s", val);
		}
		else if (strcmp(key, "pinnedIds") == 0)
		{
			parsePinnedList(config, val);
		}
		else if (strcmp(key, "keyboardLayout") == 0)
		{
			if (!layoutsSeen)
			{
				layoutsSeen = true;
				config->keyboardLayoutCount = 0;
				memset(config->keyboardLayouts, 0, sizeof(config->keyboardLayouts));
				memset(config->keyboardLayoutEnabled, 0, sizeof(config->keyboardLayoutEnabled));
				config->keyboardLayoutsConfigured = true;
			}

			if (config->keyboardLayoutCount < VEIL_MAX_LAYOUTS)
			{
				const char *colon = strrchr(val, ':');
				if (colon != NULL)
				{
					char code[VEIL_LAYOUT_CODE_MAX];
					size_t codeLen = (size_t)(colon - val);
					if (codeLen >= sizeof(code))
					{
						codeLen = sizeof(code) - 1;
					}
					memcpy(code, val, codeLen);
					code[codeLen] = '\0';
					if (veilConfigLayoutCodeValid(code) && veilConfigKeyboardLayoutIndexOf(config, code) < 0)
					{
						int idx = config->keyboardLayoutCount;
						snprintf(config->keyboardLayouts[idx], VEIL_LAYOUT_CODE_MAX, "%s", code);
						config->keyboardLayoutEnabled[idx] = colon[1] != '0';
						config->keyboardLayoutCount++;
					}
				}
				else if (veilConfigLayoutCodeValid(val) && veilConfigKeyboardLayoutIndexOf(config, val) < 0)
				{
					int idx = config->keyboardLayoutCount;
					snprintf(config->keyboardLayouts[idx], VEIL_LAYOUT_CODE_MAX, "%s", val);
					config->keyboardLayoutEnabled[idx] = true;
					config->keyboardLayoutCount++;
				}
			}
		}
		else if (strcmp(key, "keyboardPerWindow") == 0)
		{
			config->keyboardPerWindow = atoi(val) != 0;
		}
		else if (strcmp(key, "keyboardAltCharKey") == 0)
		{
			if (veilConfigXkbOptionValid(val))
			{
				snprintf(config->keyboardAltCharKey, sizeof(config->keyboardAltCharKey), "%s", val);
				config->keyboardLayoutsConfigured = true;
			}
		}
		else if (strcmp(key, "keyboardComposeKey") == 0)
		{
			if (veilConfigXkbOptionValid(val))
			{
				snprintf(config->keyboardComposeKey, sizeof(config->keyboardComposeKey), "%s", val);
				config->keyboardLayoutsConfigured = true;
			}
		}
		else if (strcmp(key, "customShortcut") == 0)
		{
			parseCustomShortcutLine(config, val);
		}
		else if (strcmp(key, "terminalCommand") == 0)
		{
			snprintf(config->terminalCommand, sizeof(config->terminalCommand), "%s", val);
		}
		else if (strcmp(key, "poweroffCommand") == 0)
		{
			snprintf(config->poweroffCommand, sizeof(config->poweroffCommand), "%s", val);
		}
		else if (strcmp(key, "rebootCommand") == 0)
		{
			snprintf(config->rebootCommand, sizeof(config->rebootCommand), "%s", val);
		}
		else if (strcmp(key, "suspendCommand") == 0)
		{
			snprintf(config->suspendCommand, sizeof(config->suspendCommand), "%s", val);
		}
		else if (strcmp(key, "audioBackend") == 0)
		{
			snprintf(config->audioBackend, sizeof(config->audioBackend), "%s", val);
		}
		else if (strcmp(key, "networkBackend") == 0)
		{
			snprintf(config->networkBackend, sizeof(config->networkBackend), "%s", val);
		}
		else if (strcmp(key, "wifiToggleCommand") == 0)
		{
			snprintf(config->wifiToggleCommand, sizeof(config->wifiToggleCommand), "%s", val);
		}
		else if (strncmp(key, "key_", 4) == 0)
		{
			for (int i = 0; i < VEIL_SHORTCUT_COUNT; i++)
			{
				if (strcmp(key, veilConfigShortcutKeyName((VeilShortcutId)i)) == 0)
				{
					snprintf(config->shortcuts[i], VEIL_BIND_MAX, "%s", val);
					break;
				}
			}
		}
	}

	fclose(file);
}

bool veilConfigSave(const VeilConfig *config)
{
	ensureConfigDir();

	char path[VEIL_PATH_MAX];
	veilConfigGetPath(path, (int)sizeof(path));
	FILE *file = fopen(path, "w");
	if (file == NULL)
	{
		fprintf(stderr, "gellium-shell: failed to save config %s: %s\n", path, strerror(errno));
		return false;
	}

	fprintf(file, "themeMode=%s\n", config->themeMode == VEIL_THEME_LIGHT ? "light" : "dark");
	fprintf(file, "language=%s\n", config->language);
	fprintf(file, "accentId=%d\n", (int)config->accentId);
	fprintf(file, "glassOpacity=%.2f\n", config->glassOpacity);
	fprintf(file, "barHeight=%d\n", config->barHeight);
	fprintf(file, "barPlacement=%d\n", (int)config->barPlacement);
	fprintf(file, "barLogoSide=%d\n", (int)config->barLogoSide);
	fprintf(file, "dockPlacement=%d\n", (int)config->dockPlacement);
	fprintf(file, "primaryMonitor=%s\n", config->primaryMonitor);
	fprintf(file, "dockIconSize=%d\n", config->dockIconSize);
	fprintf(file, "dockMagnify=%d\n", config->dockMagnify ? 1 : 0);
	fprintf(file, "dockMagnifyScale=%.2f\n", config->dockMagnifyScale);
	fprintf(file, "dockVisibility=%d\n", (int)config->dockVisibility);
	fprintf(file, "dockAllMonitors=%d\n", config->dockAllMonitors ? 1 : 0);
	fprintf(file, "dockSuperNumbers=%d\n", config->dockSuperNumbers ? 1 : 0);
	fprintf(file, "switcherAllMonitors=%d\n", config->switcherAllMonitors ? 1 : 0);
	fprintf(file, "switcherShowMinimized=%d\n", config->switcherShowMinimized ? 1 : 0);
	fprintf(file, "snapRoundedCorners=%d\n", config->snapRoundedCorners ? 1 : 0);
	fprintf(file, "snapGap=%d\n", config->snapGap);
	fprintf(file, "windowCornerRadius=%d\n", config->windowCornerRadius);
	fprintf(file, "windowShadows=%d\n", config->windowShadows ? 1 : 0);
	fprintf(file, "windowBlur=%d\n", config->windowBlur ? 1 : 0);
	fprintf(file, "clock24Hour=%d\n", config->clock24Hour ? 1 : 0);
	fprintf(file, "clockShowSeconds=%d\n", config->clockShowSeconds ? 1 : 0);
	fprintf(file, "barShowDate=%d\n", config->barShowDate ? 1 : 0);
	fprintf(file, "barShowActiveApp=%d\n", config->barShowActiveApp ? 1 : 0);
	fprintf(file, "notifyPosition=%d\n", (int)config->notifyPosition);
	fprintf(file, "notifyTimeoutSec=%d\n", config->notifyTimeoutSec);
	fprintf(file, "reducedMotion=%d\n", config->reducedMotion ? 1 : 0);
	fprintf(file, "perfOverlay=%d\n", config->perfOverlay ? 1 : 0);
	const char *renderStr = "auto";
	if (config->renderMode == VEIL_RENDER_VULKAN)
	{
		renderStr = "vulkan";
	}
	else if (config->renderMode == VEIL_RENDER_SOFTWARE)
	{
		renderStr = "software";
	}
	fprintf(file, "renderMode=%s\n", renderStr);
	fprintf(file, "brightnessPercent=%.1f\n", config->brightnessPercent);
	fprintf(file, "screenOffMinutes=%d\n", config->screenOffMinutes);
	fprintf(file, "sleepMinutes=%d\n", config->sleepMinutes);
	fprintf(file, "wallpaperPreset=%d\n", (int)config->wallpaperPreset);
	fprintf(file, "wallpaperFit=%d\n", (int)config->wallpaperFit);
	fprintf(file, "wallpaperPath=%s\n", config->wallpaperPath);
	fprintf(file, "pinnedIds=");
	for (int i = 0; i < config->pinnedCount; i++)
	{
		if (i > 0)
		{
			fprintf(file, ",");
		}

		fprintf(file, "%s", config->pinnedIds[i]);
	}

	fprintf(file, "\n");
	fprintf(file, "keyboardPerWindow=%d\n", config->keyboardPerWindow ? 1 : 0);
	fprintf(file, "keyboardAltCharKey=%s\n", config->keyboardAltCharKey);
	fprintf(file, "keyboardComposeKey=%s\n", config->keyboardComposeKey);
	for (int i = 0; i < config->keyboardLayoutCount; i++)
	{
		if (!veilConfigLayoutCodeValid(config->keyboardLayouts[i]))
		{
			continue;
		}

		fprintf(file, "keyboardLayout=%s:%d\n", config->keyboardLayouts[i], config->keyboardLayoutEnabled[i] ? 1 : 0);
	}

	for (int i = 0; i < VEIL_SHORTCUT_COUNT; i++)
	{
		fprintf(file, "%s=%s\n", veilConfigShortcutKeyName((VeilShortcutId)i), config->shortcuts[i]);
	}

	for (int i = 0; i < config->customShortcutCount; i++)
	{
		const VeilCustomShortcut *cs = &config->customShortcuts[i];
		if (cs->binding[0] != '\0' && cs->command[0] != '\0')
		{
			fprintf(file, "customShortcut=%s|%s|%s\n", cs->binding, cs->label, cs->command);
		}
	}

	if (config->terminalCommand[0] != '\0')
	{
		fprintf(file, "terminalCommand=%s\n", config->terminalCommand);
	}
	if (config->poweroffCommand[0] != '\0')
	{
		fprintf(file, "poweroffCommand=%s\n", config->poweroffCommand);
	}
	if (config->rebootCommand[0] != '\0')
	{
		fprintf(file, "rebootCommand=%s\n", config->rebootCommand);
	}
	if (config->suspendCommand[0] != '\0')
	{
		fprintf(file, "suspendCommand=%s\n", config->suspendCommand);
	}
	if (config->audioBackend[0] != '\0')
	{
		fprintf(file, "audioBackend=%s\n", config->audioBackend);
	}
	if (config->networkBackend[0] != '\0')
	{
		fprintf(file, "networkBackend=%s\n", config->networkBackend);
	}
	if (config->wifiToggleCommand[0] != '\0')
	{
		fprintf(file, "wifiToggleCommand=%s\n", config->wifiToggleCommand);
	}

	fclose(file);
	return true;
}
