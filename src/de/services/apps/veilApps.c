#define _POSIX_C_SOURCE 200809L

#include "services/apps/veilApps.h"
#include "state/veilState.h"
#include "utils/veilExec.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static bool fileExists(const char *path)
{
	struct stat st;
	return path != NULL && path[0] != '\0' && stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

static void stripExecFieldCodes(const char *src, char *dst, int dstSize)
{
	int j = 0;
	for (int i = 0; src[i] != '\0' && j < dstSize - 1; i++)
	{
		if (src[i] == '%' && src[i + 1] != '\0')
		{
			if (src[i + 1] == '%')
			{
				dst[j++] = '%';
			}

			i++;
			continue;
		}

		dst[j++] = src[i];
	}

	while (j > 0 && (dst[j - 1] == ' ' || dst[j - 1] == '\t'))
	{
		j--;
	}

	dst[j] = '\0';
}

static bool parseDesktopFile(const char *path, const char *fileName, VeilAppEntry *entry)
{
	FILE *f = fopen(path, "r");
	if (f == NULL)
	{
		return false;
	}

	memset(entry, 0, sizeof(*entry));
	size_t fnLen = strlen(fileName);
	if (fnLen > 8 && strcmp(fileName + fnLen - 8, ".desktop") == 0)
	{
		fnLen -= 8;
	}

	if (fnLen >= sizeof(entry->id))
	{
		fnLen = sizeof(entry->id) - 1;
	}

	memcpy(entry->id, fileName, fnLen);
	entry->id[fnLen] = '\0';

	bool inEntry = false;
	int activeActionIdx = -1;
	bool noDisplay = false;
	bool hidden = false;
	bool isApp = false;
	bool terminal = false;

	char line[1024];
	while (fgets(line, (int)sizeof(line), f) != NULL)
	{
		size_t len = strlen(line);
		while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
		{
			line[len - 1] = '\0';
			len--;
		}

		if (line[0] == '[')
		{
			inEntry = (strcmp(line, "[Desktop Entry]") == 0);
			activeActionIdx = -1;
			if (!inEntry && strncmp(line, "[Desktop Action ", 16) == 0 && line[len - 1] == ']')
			{
				char actId[64];
				size_t idLen = len - 17;
				if (idLen > 0 && idLen < sizeof(actId))
				{
					memcpy(actId, line + 16, idLen);
					actId[idLen] = '\0';
					for (int a = 0; a < entry->actionCount; a++)
					{
						if (strcmp(entry->actions[a].id, actId) == 0)
						{
							activeActionIdx = a;
							break;
						}
					}
				}
			}
			continue;
		}

		if (!inEntry && activeActionIdx < 0)
		{
			continue;
		}

		char *eq = strchr(line, '=');
		if (eq == NULL)
		{
			continue;
		}

		*eq = '\0';
		const char *key = line;
		const char *val = eq + 1;

		if (activeActionIdx >= 0)
		{
			VeilAppAction *act = &entry->actions[activeActionIdx];
			if (strcmp(key, "Name") == 0 && act->name[0] == '\0')
			{
				snprintf(act->name, sizeof(act->name), "%s", val);
			}
			else if (strcmp(key, "Exec") == 0 && act->execCmd[0] == '\0')
			{
				stripExecFieldCodes(val, act->execCmd, (int)sizeof(act->execCmd));
			}
			continue;
		}

		if (strcmp(key, "Type") == 0)
		{
			isApp = (strcmp(val, "Application") == 0);
		}
		else if (strcmp(key, "NoDisplay") == 0 && strcmp(val, "true") == 0)
		{
			noDisplay = true;
		}
		else if (strcmp(key, "Hidden") == 0 && strcmp(val, "true") == 0)
		{
			hidden = true;
		}
		else if (strcmp(key, "Terminal") == 0 && strcmp(val, "true") == 0)
		{
			terminal = true;
		}
		else if (strcmp(key, "Name") == 0 && entry->name[0] == '\0')
		{
			snprintf(entry->name, sizeof(entry->name), "%s", val);
		}
		else if (strcmp(key, "Comment") == 0 && entry->comment[0] == '\0')
		{
			snprintf(entry->comment, sizeof(entry->comment), "%s", val);
		}
		else if (strcmp(key, "GenericName") == 0 && entry->comment[0] == '\0')
		{
			snprintf(entry->comment, sizeof(entry->comment), "%s", val);
		}
		else if (strcmp(key, "Exec") == 0 && entry->execCmd[0] == '\0')
		{
			stripExecFieldCodes(val, entry->execCmd, (int)sizeof(entry->execCmd));
		}
		else if (strcmp(key, "Icon") == 0 && entry->iconName[0] == '\0')
		{
			snprintf(entry->iconName, sizeof(entry->iconName), "%s", val);
		}
		else if (strcmp(key, "StartupWMClass") == 0)
		{
			snprintf(entry->wmClass, sizeof(entry->wmClass), "%s", val);
		}
		else if (strcmp(key, "Categories") == 0)
		{
			snprintf(entry->categories, sizeof(entry->categories), "%s", val);
		}
		else if (strcmp(key, "Actions") == 0 && entry->actionCount == 0)
		{
			char copy[512];
			snprintf(copy, sizeof(copy), "%s", val);
			char *savePtr = NULL;
			char *tok = strtok_r(copy, ";", &savePtr);
			while (tok != NULL && entry->actionCount < VEIL_APP_MAX_ACTIONS)
			{
				if (tok[0] != '\0')
				{
					snprintf(entry->actions[entry->actionCount].id, sizeof(entry->actions[0].id), "%s", tok);
					entry->actionCount++;
				}
				tok = strtok_r(NULL, ";", &savePtr);
			}
		}
	}

	int validActions = 0;
	for (int a = 0; a < entry->actionCount; a++)
	{
		if (entry->actions[a].name[0] != '\0' && entry->actions[a].execCmd[0] != '\0')
		{
			if (validActions != a)
			{
				entry->actions[validActions] = entry->actions[a];
			}
			validActions++;
		}
	}
	entry->actionCount = validActions;

	fclose(f);

	if (!isApp || noDisplay || hidden || entry->name[0] == '\0' || entry->execCmd[0] == '\0')
	{
		return false;
	}

	if (terminal)
	{
		const char *term = NULL;
		char resolvedTerm[256];
		if (getenv("TERMINAL") != NULL && getenv("TERMINAL")[0] != '\0')
		{
			term = getenv("TERMINAL");
		}
		else
		{
			static const char *const kTerminals[] = {
				"alacritty", "kitty", "wezterm", "ghostty", "st",
				"urxvt", "rxvt", "xfce4-terminal", "konsole",
				"gnome-terminal", "mate-terminal", "lxterminal",
				"tilix", "terminator", "sakura", "xterm", "uxterm"
			};
			for (int i = 0; i < (int)(sizeof(kTerminals) / sizeof(kTerminals[0])); i++)
			{
				if (veilExecFindInPath(kTerminals[i], resolvedTerm, (int)sizeof(resolvedTerm)))
				{
					term = resolvedTerm;
					break;
				}
			}
		}
		if (term == NULL || term[0] == '\0')
		{
			term = "xterm";
		}

		char wrapped[512];
		snprintf(wrapped, sizeof(wrapped), "%.128s -e %.360s", term, entry->execCmd);
		snprintf(entry->execCmd, sizeof(entry->execCmd), "%s", wrapped);
	}

	if (entry->wmClass[0] == '\0')
	{
		snprintf(entry->wmClass, sizeof(entry->wmClass), "%s", entry->id);
	}

	return true;
}

static void scanDesktopDir(VeilState *state, const char *dirPath)
{
	DIR *dir = opendir(dirPath);
	if (dir == NULL)
	{
		return;
	}

	struct dirent *ent = NULL;
	while ((ent = readdir(dir)) != NULL && state->appCount < VEIL_MAX_APPS)
	{
		size_t nlen = strlen(ent->d_name);
		if (nlen <= 8 || strcmp(ent->d_name + nlen - 8, ".desktop") != 0)
		{
			continue;
		}

		char fullPath[VEIL_PATH_MAX];
		snprintf(fullPath, sizeof(fullPath), "%s/%s", dirPath, ent->d_name);

		VeilAppEntry parsed;
		if (!parseDesktopFile(fullPath, ent->d_name, &parsed))
		{
			continue;
		}

		if (veilStateFindAppById(state, parsed.id) >= 0)
		{
			continue;
		}

		state->apps[state->appCount++] = parsed;
	}

	closedir(dir);
}

static int compareApps(const void *a, const void *b)
{
	const VeilAppEntry *ea = (const VeilAppEntry *)a;
	const VeilAppEntry *eb = (const VeilAppEntry *)b;
	return strcasecmp(ea->name, eb->name);
}

void veilAppsLoadAll(VeilState *state)
{
	for (int i = 0; i < state->appCount; i++)
	{
		if (state->apps[i].iconImage != NULL)
		{
			veilImageDestroy(state->apps[i].iconImage);
			state->apps[i].iconImage = NULL;
		}
	}

	state->appCount = 0;

	const char *xdgDataHome = getenv("XDG_DATA_HOME");
	const char *home = getenv("HOME");
	if (xdgDataHome != NULL && xdgDataHome[0] != '\0')
	{
		char dir[VEIL_PATH_MAX];
		snprintf(dir, sizeof(dir), "%s/applications", xdgDataHome);
		scanDesktopDir(state, dir);
		snprintf(dir, sizeof(dir), "%s/flatpak/exports/share/applications", xdgDataHome);
		scanDesktopDir(state, dir);
	}
	else if (home != NULL && home[0] != '\0')
	{
		char dir[VEIL_PATH_MAX];
		snprintf(dir, sizeof(dir), "%s/.local/share/applications", home);
		scanDesktopDir(state, dir);
		snprintf(dir, sizeof(dir), "%s/.local/share/flatpak/exports/share/applications", home);
		scanDesktopDir(state, dir);
	}

	scanDesktopDir(state, "/var/lib/flatpak/exports/share/applications");
	scanDesktopDir(state, "/var/lib/snapd/desktop/applications");

	const char *xdgDataDirs = getenv("XDG_DATA_DIRS");
	if (xdgDataDirs != NULL && xdgDataDirs[0] != '\0')
	{
		char dirsCopy[VEIL_PATH_MAX];
		snprintf(dirsCopy, sizeof(dirsCopy), "%s", xdgDataDirs);
		char *savePtr = NULL;
		char *tok = strtok_r(dirsCopy, ":", &savePtr);
		while (tok != NULL)
		{
			if (tok[0] == '/')
			{
				char dir[VEIL_PATH_MAX];
				int n = snprintf(dir, sizeof(dir), "%s/applications", tok);
				if (n > 0 && (size_t)n < sizeof(dir))
				{
					scanDesktopDir(state, dir);
				}
			}
			tok = strtok_r(NULL, ":", &savePtr);
		}
	}

	scanDesktopDir(state, "/usr/local/share/applications");
	scanDesktopDir(state, "/usr/share/applications");

	if (state->appCount > 1)
	{
		qsort(state->apps, (size_t)state->appCount, sizeof(VeilAppEntry), compareApps);
	}
}

void veilAppsSeedDefaultPins(VeilState *state)
{
	if (state->config.pinnedCount > 0)
	{
		return;
	}

	static const char *preferredCategories[] = {
		"TerminalEmulator",
		"WebBrowser",
		"FileManager",
		"TextEditor",
		"InstantMessaging",
		"AudioVideo"
	};

	int catCount = (int)(sizeof(preferredCategories) / sizeof(preferredCategories[0]));
	for (int c = 0; c < catCount && state->config.pinnedCount < 6; c++)
	{
		for (int i = 0; i < state->appCount; i++)
		{
			if (strstr(state->apps[i].categories, preferredCategories[c]) != NULL &&
				!veilStateIsAppPinned(state, state->apps[i].id))
			{
				char idCopy[VEIL_NAME_MAX];
				snprintf(idCopy, sizeof(idCopy), "%s", state->apps[i].id);
				snprintf(state->config.pinnedIds[state->config.pinnedCount], VEIL_NAME_MAX, "%s", idCopy);
				state->config.pinnedCount++;
				break;
			}
		}
	}

	for (int i = 0; i < state->appCount && state->config.pinnedCount < 5; i++)
	{
		if (!veilStateIsAppPinned(state, state->apps[i].id))
		{
			char idCopy[VEIL_NAME_MAX];
			snprintf(idCopy, sizeof(idCopy), "%s", state->apps[i].id);
			snprintf(state->config.pinnedIds[state->config.pinnedCount], VEIL_NAME_MAX, "%s", idCopy);
			state->config.pinnedCount++;
		}
	}
}

static bool rasterizeSvgWithResvg(const char *svgPath, char *cachedPngOut, int outSize)
{
	char toolPath[256];
	bool useRsvgConvert = false;
	if (!veilExecFindInPath("resvg", toolPath, (int)sizeof(toolPath)))
	{
		if (!veilExecFindInPath("rsvg-convert", toolPath, (int)sizeof(toolPath)))
		{
			return false;
		}
		useRsvgConvert = true;
	}

	const char *xdgCache = getenv("XDG_CACHE_HOME");
	const char *home = getenv("HOME");
	char cacheDir[VEIL_PATH_MAX];
	if (xdgCache != NULL && xdgCache[0] == '/')
	{
		snprintf(cacheDir, sizeof(cacheDir), "%s", xdgCache);
		mkdir(cacheDir, 0755);
		snprintf(cacheDir, sizeof(cacheDir), "%s/gellium", xdgCache);
		mkdir(cacheDir, 0755);
		snprintf(cacheDir, sizeof(cacheDir), "%s/gellium/icons", xdgCache);
		mkdir(cacheDir, 0755);
	}
	else if (home != NULL && home[0] != '\0')
	{
		snprintf(cacheDir, sizeof(cacheDir), "%s/.cache", home);
		mkdir(cacheDir, 0755);
		snprintf(cacheDir, sizeof(cacheDir), "%s/.cache/gellium", home);
		mkdir(cacheDir, 0755);
		snprintf(cacheDir, sizeof(cacheDir), "%s/.cache/gellium/icons", home);
		mkdir(cacheDir, 0755);
	}
	else
	{
		return false;
	}

	unsigned long hash = 5381;
	for (const unsigned char *p = (const unsigned char *)svgPath; *p != '\0'; p++)
	{
		hash = ((hash << 5) + hash) + *p;
	}

	snprintf(cachedPngOut, (size_t)outSize, "%.460s/%lx.png", cacheDir, hash);
	if (fileExists(cachedPngOut))
	{
		return true;
	}

	pid_t pid = fork();
	if (pid < 0)
	{
		return false;
	}

	if (pid == 0)
	{
		if (useRsvgConvert)
		{
			execl(toolPath, "rsvg-convert", "-w", "64", "-h", "64", "-o", cachedPngOut, svgPath, (char *)NULL);
		}
		else
		{
			execl(toolPath, "resvg", "-w", "64", "-h", "64", svgPath, cachedPngOut, (char *)NULL);
		}
		_exit(127);
	}

	int status = 0;
	waitpid(pid, &status, 0);
	return WIFEXITED(status) && WEXITSTATUS(status) == 0 && fileExists(cachedPngOut);
}

static bool resolveIconPath(const char *iconName, char *outPath, int outSize)
{
	if (iconName == NULL || iconName[0] == '\0')
	{
		return false;
	}

	if (iconName[0] == '/')
	{
		if (fileExists(iconName))
		{
			size_t len = strlen(iconName);
			if (len > 4 && strcmp(iconName + len - 4, ".svg") == 0)
			{
				return rasterizeSvgWithResvg(iconName, outPath, outSize);
			}

			snprintf(outPath, (size_t)outSize, "%s", iconName);
			return true;
		}

		return false;
	}

	static const char *sizes[] = {
		"64x64",
		"96x96",
		"128x128",
		"48x48",
		"256x256",
		"32x32"
	};

	const char *xdgData = getenv("XDG_DATA_HOME");
	const char *home = getenv("HOME");
	char userDataDir[VEIL_PATH_MAX] = { 0 };
	if (xdgData != NULL && xdgData[0] != '\0')
	{
		snprintf(userDataDir, sizeof(userDataDir), "%s", xdgData);
	}
	else if (home != NULL && home[0] != '\0')
	{
		snprintf(userDataDir, sizeof(userDataDir), "%s/.local/share", home);
	}

	if (userDataDir[0] != '\0')
	{
		for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++)
		{
			snprintf(outPath, (size_t)outSize, "%s/icons/hicolor/%s/apps/%s.png", userDataDir, sizes[i], iconName);
			if (fileExists(outPath))
			{
				return true;
			}
		}

		snprintf(outPath, (size_t)outSize, "%s/pixmaps/%s.png", userDataDir, iconName);
		if (fileExists(outPath))
		{
			return true;
		}
	}

	static const char *extraDataDirs[] = {
		"/var/lib/flatpak/exports/share",
		"/var/lib/snapd/desktop",
		"/usr/local/share",
		"/usr/share"
	};

	if (userDataDir[0] != '\0')
	{
		for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++)
		{
			int n = snprintf(outPath, (size_t)outSize, "%s/flatpak/exports/share/icons/hicolor/%s/apps/%s.png", userDataDir, sizes[i], iconName);
			if (n > 0 && n < outSize && fileExists(outPath))
			{
				return true;
			}
		}
	}

	for (size_t d = 0; d < sizeof(extraDataDirs) / sizeof(extraDataDirs[0]); d++)
	{
		for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++)
		{
			snprintf(outPath, (size_t)outSize, "%s/icons/hicolor/%s/apps/%s.png", extraDataDirs[d], sizes[i], iconName);
			if (fileExists(outPath))
			{
				return true;
			}
		}
	}

	snprintf(outPath, (size_t)outSize, "/usr/share/pixmaps/%s.png", iconName);
	if (fileExists(outPath))
	{
		return true;
	}

	if (userDataDir[0] != '\0')
	{
		char userSvg[VEIL_PATH_MAX];
		snprintf(userSvg, sizeof(userSvg), "%s/icons/hicolor/scalable/apps/%s.svg", userDataDir, iconName);
		if (fileExists(userSvg) && rasterizeSvgWithResvg(userSvg, outPath, outSize))
		{
			return true;
		}
		snprintf(userSvg, sizeof(userSvg), "%s/flatpak/exports/share/icons/hicolor/scalable/apps/%s.svg", userDataDir, iconName);
		if (fileExists(userSvg) && rasterizeSvgWithResvg(userSvg, outPath, outSize))
		{
			return true;
		}
	}

	static const char *svgDirs[] = {
		"/var/lib/flatpak/exports/share/icons/hicolor/scalable/apps",
		"/var/lib/snapd/desktop/icons/hicolor/scalable/apps",
		"/usr/share/icons/hicolor/scalable/apps"
	};

	for (size_t i = 0; i < sizeof(svgDirs) / sizeof(svgDirs[0]); i++)
	{
		char svgCandidate[VEIL_PATH_MAX];
		snprintf(svgCandidate, sizeof(svgCandidate), "%s/%s.svg", svgDirs[i], iconName);
		if (fileExists(svgCandidate))
		{
			if (rasterizeSvgWithResvg(svgCandidate, outPath, outSize))
			{
				return true;
			}
		}
	}

	return false;
}

VeilImage *veilAppsGetIcon(VeilState *state, int appIndex)
{
	if (appIndex < 0 || appIndex >= state->appCount)
	{
		return NULL;
	}

	VeilAppEntry *app = &state->apps[appIndex];
	if (app->iconLoaded)
	{
		return app->iconImage;
	}

	app->iconLoaded = true;
	char iconPath[VEIL_PATH_MAX];
	if (!resolveIconPath(app->iconName, iconPath, (int)sizeof(iconPath)))
	{
		return NULL;
	}

	VeilImage *img = veilImageLoadPng(iconPath);
	if (img != NULL)
	{
		app->iconImage = img;
		return img;
	}

	return NULL;
}

void veilAppsLaunchCommand(const char *execCmd)
{
	if (execCmd == NULL || execCmd[0] == '\0')
	{
		return;
	}

	veilExecSpawnDetached(execCmd);
}

void veilAppsLaunch(const VeilAppEntry *app)
{
	if (app == NULL || app->execCmd[0] == '\0')
	{
		return;
	}

	veilAppsLaunchCommand(app->execCmd);
}

static bool containsIgnoreCase(const char *haystack, const char *needle)
{
	if (needle == NULL || needle[0] == '\0')
	{
		return true;
	}

	if (haystack == NULL || haystack[0] == '\0')
	{
		return false;
	}

	size_t nlen = strlen(needle);
	for (const char *p = haystack; *p != '\0'; p++)
	{
		size_t i = 0;
		while (i < nlen && p[i] != '\0' && tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i]))
		{
			i++;
		}

		if (i == nlen)
		{
			return true;
		}
	}

	return false;
}

static bool startsWithIgnoreCase(const char *haystack, const char *needle)
{
	if (needle == NULL || needle[0] == '\0')
	{
		return true;
	}

	while (*needle != '\0')
	{
		if (*haystack == '\0' || tolower((unsigned char)*haystack) != tolower((unsigned char)*needle))
		{
			return false;
		}

		haystack++;
		needle++;
	}

	return true;
}

int veilAppsSearch(const VeilState *state, const char *query, int *outIndices, int maxOut)
{
	int count = 0;
	for (int pass = 0; pass < 2 && count < maxOut; pass++)
	{
		for (int i = 0; i < state->appCount && count < maxOut; i++)
		{
			const VeilAppEntry *app = &state->apps[i];
			bool match = false;
			if (pass == 0)
			{
				match = startsWithIgnoreCase(app->name, query);
			}
			else
			{
				if (startsWithIgnoreCase(app->name, query))
				{
					continue;
				}

				match = containsIgnoreCase(app->name, query) ||
					containsIgnoreCase(app->comment, query) ||
					containsIgnoreCase(app->id, query);
			}

			if (match)
			{
				outIndices[count++] = i;
			}
		}
	}

	return count;
}
