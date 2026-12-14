#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700

#include "fileManagerAutocomplete.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

static int compareAcItems(const void *a, const void *b)
{
	const FmAutocompleteItem *ia = (const FmAutocompleteItem *)a;
	const FmAutocompleteItem *ib = (const FmAutocompleteItem *)b;
	if (ia->isDir != ib->isDir)
	{
		return ia->isDir ? -1 : 1;
	}
	return strcasecmp(ia->label, ib->label);
}

static void expandHomePrefix(const char *input, char *out, size_t outSize)
{
	if (input == NULL || out == NULL || outSize == 0)
	{
		return;
	}
	if (input[0] == '~' && (input[1] == '/' || input[1] == '\0'))
	{
		const char *home = getenv("HOME");
		if (home != NULL && home[0] != '\0')
		{
			snprintf(out, outSize, "%s%s", home, input + 1);
			return;
		}
	}
	snprintf(out, outSize, "%s", input);
}

static void computeCommonPrefix(FmAutocomplete *ac)
{
	ac->commonCompletion[0] = '\0';
	if (ac->count <= 0)
	{
		return;
	}
	snprintf(ac->commonCompletion, sizeof(ac->commonCompletion), "%s", ac->items[0].fullPath);
	for (int i = 1; i < ac->count; i++)
	{
		size_t j = 0;
		while (ac->commonCompletion[j] != '\0' && ac->items[i].fullPath[j] != '\0' &&
			tolower((unsigned char)ac->commonCompletion[j]) == tolower((unsigned char)ac->items[i].fullPath[j]))
		{
			j++;
		}
		ac->commonCompletion[j] = '\0';
	}
	if (ac->count == 1 && ac->items[0].isDir)
	{
		size_t len = strlen(ac->commonCompletion);
		if (len > 0 && ac->commonCompletion[len - 1] != '/' && len + 1 < sizeof(ac->commonCompletion))
		{
			ac->commonCompletion[len] = '/';
			ac->commonCompletion[len + 1] = '\0';
		}
	}
}

void fmAutocompleteInit(FmAutocomplete *ac)
{
	if (ac == NULL)
	{
		return;
	}
	memset(ac, 0, sizeof(*ac));
	ac->selectedIndex = -1;
}

void fmAutocompleteClose(FmAutocomplete *ac)
{
	if (ac == NULL)
	{
		return;
	}
	ac->open = false;
	ac->selectedIndex = -1;
}

void fmAutocompleteUpdate(FmAutocomplete *ac, const char *inputText, bool showHidden)
{
	if (ac == NULL)
	{
		return;
	}
	if (inputText == NULL || inputText[0] == '\0')
	{
		ac->count = 0;
		ac->open = false;
		ac->selectedIndex = -1;
		ac->lastQuery[0] = '\0';
		ac->commonCompletion[0] = '\0';
		return;
	}

	char expanded[FM_PATH_MAX];
	expandHomePrefix(inputText, expanded, sizeof(expanded));
	if (expanded[0] != '/')
	{
		ac->count = 0;
		ac->open = false;
		ac->selectedIndex = -1;
		return;
	}

	snprintf(ac->lastQuery, sizeof(ac->lastQuery), "%s", inputText);

	char dirPart[FM_PATH_MAX];
	const char *prefix = "";
	const char *lastSlash = strrchr(expanded, '/');
	if (lastSlash == NULL)
	{
		ac->count = 0;
		ac->open = false;
		return;
	}
	if (lastSlash == expanded)
	{
		snprintf(dirPart, sizeof(dirPart), "/");
		prefix = lastSlash + 1;
	}
	else
	{
		size_t dlen = (size_t)(lastSlash - expanded);
		if (dlen >= sizeof(dirPart))
		{
			dlen = sizeof(dirPart) - 1;
		}
		memcpy(dirPart, expanded, dlen);
		dirPart[dlen] = '\0';
		prefix = lastSlash + 1;
	}

	DIR *dir = opendir(dirPart);
	if (dir == NULL)
	{
		ac->count = 0;
		ac->open = false;
		ac->selectedIndex = -1;
		ac->commonCompletion[0] = '\0';
		return;
	}

	FmAutocompleteItem *pool = (FmAutocompleteItem *)calloc(256, sizeof(FmAutocompleteItem));
	if (pool == NULL)
	{
		closedir(dir);
		ac->count = 0;
		ac->open = false;
		ac->selectedIndex = -1;
		return;
	}
	int poolCount = 0;
	size_t prefixLen = strlen(prefix);
	bool includeHidden = showHidden || (prefix[0] == '.');

	struct dirent *ent = NULL;
	while ((ent = readdir(dir)) != NULL)
	{
		if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
		{
			continue;
		}
		if (!includeHidden && ent->d_name[0] == '.')
		{
			continue;
		}
		if (prefixLen > 0 && strncasecmp(ent->d_name, prefix, prefixLen) != 0)
		{
			continue;
		}
		if (poolCount >= 256)
		{
			break;
		}

		char full[FM_PATH_MAX];
		int n = strcmp(dirPart, "/") == 0
			? snprintf(full, sizeof(full), "/%s", ent->d_name)
			: snprintf(full, sizeof(full), "%s/%s", dirPart, ent->d_name);
		if (n <= 0 || (size_t)n >= sizeof(full))
		{
			continue;
		}

		struct stat st;
		if (stat(full, &st) != 0)
		{
			continue;
		}

		FmAutocompleteItem *item = &pool[poolCount++];
		snprintf(item->label, sizeof(item->label), "%s", ent->d_name);
		snprintf(item->fullPath, sizeof(item->fullPath), "%s", full);
		item->isDir = S_ISDIR(st.st_mode);
	}
	closedir(dir);

	if (poolCount > 1)
	{
		qsort(pool, (size_t)poolCount, sizeof(FmAutocompleteItem), compareAcItems);
	}

	ac->count = poolCount < FM_AUTOCOMPLETE_MAX ? poolCount : FM_AUTOCOMPLETE_MAX;
	for (int i = 0; i < ac->count; i++)
	{
		ac->items[i] = pool[i];
	}
	free(pool);
	ac->open = (ac->count > 0);
	ac->selectedIndex = -1;
	computeCommonPrefix(ac);
}

void fmAutocompleteMoveSelection(FmAutocomplete *ac, int delta)
{
	if (ac == NULL || !ac->open || ac->count <= 0)
	{
		return;
	}
	if (ac->selectedIndex < 0)
	{
		ac->selectedIndex = delta >= 0 ? 0 : (ac->count - 1);
		return;
	}
	int next = ac->selectedIndex + delta;
	if (next < 0)
	{
		next = ac->count - 1;
	}
	else if (next >= ac->count)
	{
		next = 0;
	}
	ac->selectedIndex = next;
}

bool fmAutocompleteApplySelection(const FmAutocomplete *ac, char *outPath, size_t outSize, bool *outIsDir)
{
	if (ac == NULL || outPath == NULL || outSize == 0 || ac->count <= 0)
	{
		return false;
	}
	int idx = (ac->selectedIndex >= 0 && ac->selectedIndex < ac->count) ? ac->selectedIndex : 0;
	const FmAutocompleteItem *item = &ac->items[idx];
	if (outIsDir != NULL)
	{
		*outIsDir = item->isDir;
	}
	if (item->isDir && strcmp(item->fullPath, "/") != 0)
	{
		int n = snprintf(outPath, outSize, "%s/", item->fullPath);
		return n > 0 && (size_t)n < outSize;
	}
	int n = snprintf(outPath, outSize, "%s", item->fullPath);
	return n > 0 && (size_t)n < outSize;
}

bool fmAutocompleteApplyCommon(const FmAutocomplete *ac, const char *currentInput, char *outPath, size_t outSize)
{
	if (ac == NULL || currentInput == NULL || outPath == NULL || outSize == 0 || ac->count <= 0)
	{
		return false;
	}
	if (ac->commonCompletion[0] != '\0' && strlen(ac->commonCompletion) > strlen(currentInput))
	{
		snprintf(outPath, outSize, "%s", ac->commonCompletion);
		return true;
	}
	return fmAutocompleteApplySelection(ac, outPath, outSize, NULL);
}
