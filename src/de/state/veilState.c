#include "state/veilState.h"
#include "ui/corbanI18n.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static bool equalsIgnoreCase(const char *a, const char *b)
{
	if (a == NULL || b == NULL)
	{
		return false;
	}

	while (*a != '\0' && *b != '\0')
	{
		if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
		{
			return false;
		}

		a++;
		b++;
	}

	return *a == '\0' && *b == '\0';
}

void veilStateInit(VeilState *state)
{
	memset(state, 0, sizeof(*state));
	veilConfigLoad(&state->config);
	state->translations = corbanI18nCreate();
	if (state->translations == NULL || !veilStateLoadLanguage(state))
	{
		fprintf(stderr, "gellium-shell: failed to load language catalogs\n");
	}
	veilTokensResolve(&state->config, &state->tokens);
	state->themeFrom = state->tokens;
	state->themeTarget = state->tokens;
	state->themeAnimProgress = 1.0;
	state->running = true;
	state->nextNotificationId = 1;
	state->uiScale = 1.0;

	snprintf(state->metrics.keyboardLayout, sizeof(state->metrics.keyboardLayout), "US");
	snprintf(state->metrics.networkName, sizeof(state->metrics.networkName), "Offline");
}

static bool loadLanguageDirectory(VeilState *state, const char *directory)
{
	char languagePath[VEIL_PATH_MAX];
	char fallbackPath[VEIL_PATH_MAX];
	int languageLength = snprintf(languagePath, sizeof(languagePath), "%s/%s.toml", directory, state->config.language);
	int fallbackLength = snprintf(fallbackPath, sizeof(fallbackPath), "%s/english.toml", directory);
	if (languageLength < 0 || (size_t)languageLength >= sizeof(languagePath) || fallbackLength < 0 || (size_t)fallbackLength >= sizeof(fallbackPath))
	{
		return false;
	}
	return corbanI18nLoad(state->translations, languagePath, fallbackPath);
}

bool veilStateLoadLanguage(VeilState *state)
{
	if (state == NULL || state->translations == NULL)
	{
		return false;
	}
	const char *xdgDataHome = getenv("XDG_DATA_HOME");
	const char *home = getenv("HOME");
	char userDataDirectory[VEIL_PATH_MAX];
	const char *userLanguageDirectory = NULL;
	if (xdgDataHome != NULL && xdgDataHome[0] != '\0')
	{
		int length = snprintf(userDataDirectory, sizeof(userDataDirectory), "%s/gellium/language", xdgDataHome);
		if (length >= 0 && (size_t)length < sizeof(userDataDirectory))
		{
			userLanguageDirectory = userDataDirectory;
		}
	}
	else if (home != NULL && home[0] != '\0')
	{
		int length = snprintf(userDataDirectory, sizeof(userDataDirectory), "%s/.local/share/gellium/language", home);
		if (length >= 0 && (size_t)length < sizeof(userDataDirectory))
		{
			userLanguageDirectory = userDataDirectory;
		}
	}
	bool isLoaded = userLanguageDirectory != NULL && loadLanguageDirectory(state, userLanguageDirectory);
	if (!isLoaded)
	{
		isLoaded = loadLanguageDirectory(state, GELLIUM_LANGUAGE_DIR);
	}
	if (!isLoaded)
	{
		isLoaded = loadLanguageDirectory(state, GELLIUM_SOURCE_LANGUAGE_DIR);
	}
	if (!isLoaded)
	{
		return false;
	}
	corbanI18nSetCurrent(state->translations);
	return true;
}

static int compareLanguageInfo(const void *a, const void *b)
{
	const VeilLanguageInfo *la = (const VeilLanguageInfo *)a;
	const VeilLanguageInfo *lb = (const VeilLanguageInfo *)b;
	bool aEn = (strcmp(la->id, "english") == 0);
	bool bEn = (strcmp(lb->id, "english") == 0);
	if (aEn != bEn)
	{
		return aEn ? -1 : 1;
	}
	return strcasecmp(la->name, lb->name);
}

static void scanLanguageDir(const char *dirPath, VeilLanguageInfo *outList, int *count, int maxCount)
{
	if (dirPath == NULL || dirPath[0] == '\0' || *count >= maxCount)
	{
		return;
	}
	DIR *dir = opendir(dirPath);
	if (dir == NULL)
	{
		return;
	}

	struct dirent *ent = NULL;
	while ((ent = readdir(dir)) != NULL && *count < maxCount)
	{
		size_t len = strlen(ent->d_name);
		if (len <= 5 || strcmp(ent->d_name + len - 5, ".toml") != 0)
		{
			continue;
		}
		if (len - 5 >= VEIL_NAME_MAX)
		{
			continue;
		}

		char id[VEIL_NAME_MAX];
		memcpy(id, ent->d_name, len - 5);
		id[len - 5] = '\0';

		int existingIdx = -1;
		for (int i = 0; i < *count; i++)
		{
			if (strcmp(outList[i].id, id) == 0)
			{
				existingIdx = i;
				break;
			}
		}

		char fullPath[VEIL_PATH_MAX];
		int n = snprintf(fullPath, sizeof(fullPath), "%s/%s", dirPath, ent->d_name);
		if (n <= 0 || (size_t)n >= sizeof(fullPath))
		{
			continue;
		}

		CorbanI18n *cat = corbanI18nCreate();
		if (cat == NULL)
		{
			continue;
		}
		if (!corbanI18nLoad(cat, fullPath, fullPath))
		{
			corbanI18nDestroy(cat);
			continue;
		}

		const char *metaName = corbanI18nGet(cat, "meta.name", "");
		const char *metaCode = corbanI18nGet(cat, "meta.code", "");
		if (existingIdx >= 0)
		{
			if (metaName[0] != '\0')
			{
				snprintf(outList[existingIdx].name, sizeof(outList[existingIdx].name), "%s", metaName);
			}
			if (metaCode[0] != '\0')
			{
				snprintf(outList[existingIdx].code, sizeof(outList[existingIdx].code), "%s", metaCode);
				for (int k = 0; outList[existingIdx].code[k] != '\0'; k++)
				{
					outList[existingIdx].code[k] = (char)toupper((unsigned char)outList[existingIdx].code[k]);
				}
			}
			corbanI18nDestroy(cat);
			continue;
		}

		VeilLanguageInfo *info = &outList[(*count)++];
		memset(info, 0, sizeof(*info));
		snprintf(info->id, sizeof(info->id), "%s", id);

		if (metaName[0] != '\0')
		{
			snprintf(info->name, sizeof(info->name), "%s", metaName);
		}
		else
		{
			snprintf(info->name, sizeof(info->name), "%s", id);
			info->name[0] = (char)toupper((unsigned char)info->name[0]);
		}

		if (metaCode[0] != '\0')
		{
			snprintf(info->code, sizeof(info->code), "%s", metaCode);
		}
		else
		{
			snprintf(info->code, sizeof(info->code), "%.2s", id);
		}
		for (int k = 0; info->code[k] != '\0'; k++)
		{
			info->code[k] = (char)toupper((unsigned char)info->code[k]);
		}

		corbanI18nDestroy(cat);
	}
	closedir(dir);
}

int veilStateDiscoverLanguages(VeilLanguageInfo *outList, int maxCount)
{
	if (outList == NULL || maxCount <= 0)
	{
		return 0;
	}

	int count = 0;
	const char *xdgDataHome = getenv("XDG_DATA_HOME");
	const char *home = getenv("HOME");
	char userDir[VEIL_PATH_MAX];
	if (xdgDataHome != NULL && xdgDataHome[0] != '\0')
	{
		int n = snprintf(userDir, sizeof(userDir), "%s/gellium/language", xdgDataHome);
		if (n > 0 && (size_t)n < sizeof(userDir))
		{
			scanLanguageDir(userDir, outList, &count, maxCount);
		}
	}
	else if (home != NULL && home[0] != '\0')
	{
		int n = snprintf(userDir, sizeof(userDir), "%s/.local/share/gellium/language", home);
		if (n > 0 && (size_t)n < sizeof(userDir))
		{
			scanLanguageDir(userDir, outList, &count, maxCount);
		}
	}

	scanLanguageDir(GELLIUM_LANGUAGE_DIR, outList, &count, maxCount);
	scanLanguageDir(GELLIUM_SOURCE_LANGUAGE_DIR, outList, &count, maxCount);

	if (count > 1)
	{
		qsort(outList, (size_t)count, sizeof(VeilLanguageInfo), compareLanguageInfo);
	}
	return count;
}

void veilStateDestroy(VeilState *state)
{
	corbanI18nDestroy(state->translations);
	state->translations = NULL;
	for (int i = 0; i < state->clientCount; i++)
	{
		if (state->clients[i].iconImage != NULL)
		{
			veilImageDestroy(state->clients[i].iconImage);
			state->clients[i].iconImage = NULL;
		}
	}

	for (int i = 0; i < state->appCount; i++)
	{
		if (state->apps[i].iconImage != NULL)
		{
			veilImageDestroy(state->apps[i].iconImage);
			state->apps[i].iconImage = NULL;
		}
	}
}

int veilStateResolvePrimaryMonitor(const VeilState *state)
{
	if (state->monitorCount <= 0)
	{
		return 0;
	}

	if (state->config.primaryMonitor[0] != '\0')
	{
		for (int i = 0; i < state->monitorCount; i++)
		{
			if (strcmp(state->monitors[i].name, state->config.primaryMonitor) == 0)
			{
				return i;
			}
		}
	}

	for (int i = 0; i < state->monitorCount; i++)
	{
		if (state->monitors[i].isPrimary)
		{
			return i;
		}
	}

	int bestIndex = 0;
	long bestArea = (long)state->monitors[0].width * (long)state->monitors[0].height;
	for (int i = 1; i < state->monitorCount; i++)
	{
		long area = (long)state->monitors[i].width * (long)state->monitors[i].height;
		if (area > bestArea)
		{
			bestArea = area;
			bestIndex = i;
		}
	}

	return bestIndex;
}

double veilStateComputeDisplayScale(const VeilState *state)
{
	if (state == NULL || state->monitorCount <= 0)
	{
		return 1.0;
	}
	int idx = state->primaryMonitorIndex;
	if (idx < 0 || idx >= state->monitorCount)
	{
		idx = 0;
	}
	const VeilMonitor *mon = &state->monitors[idx];
	if (mon->width >= 3200 || mon->height >= 1800)
	{
		return 2.0;
	}
	if (mon->width >= 2560 && mon->height >= 1440 && state->display != NULL)
	{
		int mmW = DisplayWidthMM(state->display, state->screen);
		int pxW = DisplayWidth(state->display, state->screen);
		if (mmW > 0 && pxW > 0)
		{
			double dpi = (double)pxW * 25.4 / (double)mmW;
			if (dpi >= 140.0)
			{
				return 1.5;
			}
		}
	}
	return 1.0;
}

int veilStateMonitorAtPoint(const VeilState *state, int x, int y)
{
	for (int i = 0; i < state->monitorCount; i++)
	{
		const VeilMonitor *mon = &state->monitors[i];
		if (x >= mon->x && x < mon->x + mon->width && y >= mon->y && y < mon->y + mon->height)
		{
			return i;
		}
	}

	return state->primaryMonitorIndex;
}

int veilStateFindAppById(const VeilState *state, const char *id)
{
	if (id == NULL || id[0] == '\0')
	{
		return -1;
	}

	for (int i = 0; i < state->appCount; i++)
	{
		if (equalsIgnoreCase(state->apps[i].id, id))
		{
			return i;
		}
	}

	return -1;
}

int veilStateFindAppByClass(const VeilState *state, const char *wmClass)
{
	if (wmClass == NULL || wmClass[0] == '\0')
	{
		return -1;
	}

	for (int i = 0; i < state->appCount; i++)
	{
		if (equalsIgnoreCase(state->apps[i].wmClass, wmClass))
		{
			return i;
		}

		if (equalsIgnoreCase(state->apps[i].id, wmClass))
		{
			return i;
		}

		if (equalsIgnoreCase(state->apps[i].name, wmClass))
		{
			return i;
		}
	}

	return -1;
}

bool veilStateIsAppPinned(const VeilState *state, const char *appId)
{
	for (int i = 0; i < state->config.pinnedCount; i++)
	{
		if (equalsIgnoreCase(state->config.pinnedIds[i], appId))
		{
			return true;
		}
	}

	return false;
}

void veilStateTogglePin(VeilState *state, const char *appId)
{
	if (appId == NULL || appId[0] == '\0')
	{
		return;
	}

	for (int i = 0; i < state->config.pinnedCount; i++)
	{
		if (equalsIgnoreCase(state->config.pinnedIds[i], appId))
		{
			for (int j = i; j < state->config.pinnedCount - 1; j++)
			{
				snprintf(state->config.pinnedIds[j], VEIL_NAME_MAX, "%s", state->config.pinnedIds[j + 1]);
			}

			state->config.pinnedCount--;
			veilConfigSave(&state->config);
			return;
		}
	}

	if (state->config.pinnedCount < VEIL_MAX_PINNED)
	{
		snprintf(state->config.pinnedIds[state->config.pinnedCount], VEIL_NAME_MAX, "%s", appId);
		state->config.pinnedCount++;
		veilConfigSave(&state->config);
	}
}

bool veilStateMovePin(VeilState *state, int fromIndex, int toIndex)
{
	if (state == NULL || fromIndex < 0 || toIndex < 0 ||
		fromIndex >= state->config.pinnedCount || toIndex >= state->config.pinnedCount ||
		fromIndex == toIndex)
	{
		return false;
	}

	char moving[VEIL_NAME_MAX];
	snprintf(moving, sizeof(moving), "%s", state->config.pinnedIds[fromIndex]);

	if (fromIndex < toIndex)
	{
		for (int i = fromIndex; i < toIndex; i++)
		{
			snprintf(state->config.pinnedIds[i], VEIL_NAME_MAX, "%s", state->config.pinnedIds[i + 1]);
		}
	}
	else
	{
		for (int i = fromIndex; i > toIndex; i--)
		{
			snprintf(state->config.pinnedIds[i], VEIL_NAME_MAX, "%s", state->config.pinnedIds[i - 1]);
		}
	}

	snprintf(state->config.pinnedIds[toIndex], VEIL_NAME_MAX, "%s", moving);
	veilConfigSave(&state->config);
	return true;
}
