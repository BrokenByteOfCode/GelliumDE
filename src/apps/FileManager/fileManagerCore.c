#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700

#include "fileManagerCore.h"

#include <ctype.h>
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

static const FmModel *gSortModel = NULL;

static const char *fileExtension(const char *name)
{
	if (name == NULL)
	{
		return "";
	}
	const char *dot = strrchr(name, '.');
	if (dot == NULL || dot == name)
	{
		return "";
	}
	return dot + 1;
}

static int compareVisibleIndices(const void *a, const void *b)
{
	int ia = *(const int *)a;
	int ib = *(const int *)b;
	const FmEntry *ea = &gSortModel->entries[ia];
	const FmEntry *eb = &gSortModel->entries[ib];

	if (ea->isDir != eb->isDir)
	{
		return ea->isDir ? -1 : 1;
	}

	int cmp = 0;
	switch (gSortModel->sortField)
	{
		case FM_SORT_SIZE:
			if (ea->sizeBytes < eb->sizeBytes)
			{
				cmp = -1;
			}
			else if (ea->sizeBytes > eb->sizeBytes)
			{
				cmp = 1;
			}
			break;
		case FM_SORT_MODIFIED:
			if (ea->mtime < eb->mtime)
			{
				cmp = -1;
			}
			else if (ea->mtime > eb->mtime)
			{
				cmp = 1;
			}
			break;
		case FM_SORT_TYPE:
			cmp = strcasecmp(fileExtension(ea->name), fileExtension(eb->name));
			break;
		case FM_SORT_NAME:
		default:
			break;
	}

	if (cmp == 0)
	{
		cmp = strcasecmp(ea->name, eb->name);
	}
	return gSortModel->sortAscending ? cmp : -cmp;
}

static bool containsCaseInsensitive(const char *haystack, const char *needle)
{
	if (needle == NULL || needle[0] == '\0')
	{
		return true;
	}
	size_t nlen = strlen(needle);
	for (const char *p = haystack; *p != '\0'; p++)
	{
		if (strncasecmp(p, needle, nlen) == 0)
		{
			return true;
		}
	}
	return false;
}

static void pushHistory(FmModel *model, const char *resolvedPath)
{
	if (model->historyCount > 0 && model->historyIndex >= 0 &&
		strcmp(model->history[model->historyIndex], resolvedPath) == 0)
	{
		return;
	}
	if (model->historyIndex + 1 < model->historyCount)
	{
		model->historyCount = model->historyIndex + 1;
	}
	if (model->historyCount >= FM_HISTORY_MAX)
	{
		memmove(&model->history[0], &model->history[1], sizeof(model->history[0]) * (FM_HISTORY_MAX - 1));
		model->historyCount = FM_HISTORY_MAX - 1;
	}
	snprintf(model->history[model->historyCount], FM_PATH_MAX, "%s", resolvedPath);
	model->historyIndex = model->historyCount;
	model->historyCount++;
}

void fmModelInit(FmModel *model)
{
	if (model == NULL)
	{
		return;
	}
	memset(model, 0, sizeof(*model));
	model->viewMode = FM_VIEW_LIST;
	model->sortField = FM_SORT_NAME;
	model->sortAscending = true;
	model->focusedVisibleIndex = -1;
	model->anchorVisibleIndex = -1;
	model->historyIndex = -1;

	fmModelReloadPlaces(model);

	const char *home = getenv("HOME");
	if (home != NULL && home[0] != '\0')
	{
		if (!fmModelLoadDir(model, home, true))
		{
			fmModelLoadDir(model, "/", true);
		}
	}
	else
	{
		fmModelLoadDir(model, "/", true);
	}
}

void fmModelDestroy(FmModel *model)
{
	if (model == NULL)
	{
		return;
	}
	free(model->entries);
	free(model->visibleIndices);
	model->entries = NULL;
	model->visibleIndices = NULL;
	model->entryCount = 0;
	model->entryCap = 0;
	model->visibleCount = 0;
	model->visibleCap = 0;
}

void fmModelReloadPlaces(FmModel *model)
{
	if (model == NULL)
	{
		return;
	}
	veilPlacesLoad(&model->places);
}

bool fmModelIsFavourite(const FmModel *model, const char *dirPath)
{
	if (model == NULL || dirPath == NULL)
	{
		return false;
	}
	return veilPlacesIndexOf(&model->places, dirPath) >= 0;
}

bool fmModelToggleFavourite(FmModel *model, const char *dirPath, bool *outAdded)
{
	if (model == NULL || dirPath == NULL || dirPath[0] == '\0')
	{
		return false;
	}
	VeilPlacesList list;
	veilPlacesLoad(&list);
	if (!veilPlacesToggle(&list, dirPath, outAdded))
	{
		return false;
	}
	if (!veilPlacesSave(&list))
	{
		return false;
	}
	model->places = list;
	return true;
}

bool fmModelLoadDir(FmModel *model, const char *dirPath, bool pushHist)
{
	if (model == NULL || dirPath == NULL || dirPath[0] == '\0')
	{
		return false;
	}

	char resolved[FM_PATH_MAX];
	if (realpath(dirPath, resolved) == NULL)
	{
		return false;
	}

	DIR *dir = opendir(resolved);
	if (dir == NULL)
	{
		return false;
	}

	snprintf(model->currentDir, sizeof(model->currentDir), "%s", resolved);
	model->entryCount = 0;
	model->focusedVisibleIndex = -1;
	model->anchorVisibleIndex = -1;

	struct dirent *ent = NULL;
	while ((ent = readdir(dir)) != NULL)
	{
		if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
		{
			continue;
		}
		if (model->entryCount >= FM_MAX_ENTRIES)
		{
			break;
		}

		char full[FM_PATH_MAX];
		int n = strcmp(resolved, "/") == 0
			? snprintf(full, sizeof(full), "/%s", ent->d_name)
			: snprintf(full, sizeof(full), "%s/%s", resolved, ent->d_name);
		if (n <= 0 || (size_t)n >= sizeof(full))
		{
			continue;
		}

		struct stat lst;
		bool isSym = (lstat(full, &lst) == 0 && S_ISLNK(lst.st_mode));
		struct stat st;
		if (stat(full, &st) != 0)
		{
			if (lstat(full, &st) != 0)
			{
				continue;
			}
		}

		if (model->entryCount >= model->entryCap)
		{
			int nextCap = model->entryCap == 0 ? 128 : model->entryCap * 2;
			if (nextCap > FM_MAX_ENTRIES)
			{
				nextCap = FM_MAX_ENTRIES;
			}
			FmEntry *grown = (FmEntry *)realloc(model->entries, (size_t)nextCap * sizeof(FmEntry));
			if (grown == NULL)
			{
				break;
			}
			model->entries = grown;
			model->entryCap = nextCap;
		}

		FmEntry *item = &model->entries[model->entryCount++];
		memset(item, 0, sizeof(*item));
		snprintf(item->name, sizeof(item->name), "%s", ent->d_name);
		snprintf(item->fullPath, sizeof(item->fullPath), "%s", full);
		item->isDir = S_ISDIR(st.st_mode);
		item->isSymlink = isSym;
		item->isHidden = (ent->d_name[0] == '.');
		item->sizeBytes = item->isDir ? 0ULL : (uint64_t)st.st_size;
		item->mtime = st.st_mtime;
		item->mode = (uint32_t)st.st_mode;
	}
	closedir(dir);

	if (pushHist)
	{
		pushHistory(model, resolved);
	}

	fmModelApplyFilterAndSort(model);
	return true;
}

bool fmModelRefresh(FmModel *model)
{
	if (model == NULL || model->currentDir[0] == '\0')
	{
		return false;
	}
	return fmModelLoadDir(model, model->currentDir, false);
}

bool fmModelCanGoBack(const FmModel *model)
{
	return model != NULL && model->historyIndex > 0;
}

bool fmModelCanGoForward(const FmModel *model)
{
	return model != NULL && model->historyIndex >= 0 && model->historyIndex + 1 < model->historyCount;
}

bool fmModelGoBack(FmModel *model)
{
	if (!fmModelCanGoBack(model))
	{
		return false;
	}
	model->historyIndex--;
	return fmModelLoadDir(model, model->history[model->historyIndex], false);
}

bool fmModelGoForward(FmModel *model)
{
	if (!fmModelCanGoForward(model))
	{
		return false;
	}
	model->historyIndex++;
	return fmModelLoadDir(model, model->history[model->historyIndex], false);
}

bool fmModelGoParent(FmModel *model)
{
	if (model == NULL || model->currentDir[0] == '\0' || strcmp(model->currentDir, "/") == 0)
	{
		return false;
	}
	char parent[FM_PATH_MAX];
	snprintf(parent, sizeof(parent), "%s", model->currentDir);
	char *slash = strrchr(parent, '/');
	if (slash == NULL)
	{
		return false;
	}
	if (slash == parent)
	{
		parent[1] = '\0';
	}
	else
	{
		*slash = '\0';
	}
	return fmModelLoadDir(model, parent, true);
}

void fmModelApplyFilterAndSort(FmModel *model)
{
	if (model == NULL)
	{
		return;
	}
	if (model->entryCount > model->visibleCap)
	{
		int nextCap = model->entryCount;
		int *grown = (int *)realloc(model->visibleIndices, (size_t)nextCap * sizeof(int));
		if (grown != NULL)
		{
			model->visibleIndices = grown;
			model->visibleCap = nextCap;
		}
	}

	model->visibleCount = 0;
	for (int i = 0; i < model->entryCount; i++)
	{
		FmEntry *e = &model->entries[i];
		if (e->isHidden && !model->showHidden)
		{
			e->selected = false;
			continue;
		}
		if (!containsCaseInsensitive(e->name, model->filterQuery))
		{
			e->selected = false;
			continue;
		}
		if (model->visibleCount < model->visibleCap)
		{
			model->visibleIndices[model->visibleCount++] = i;
		}
	}

	if (model->visibleCount > 1)
	{
		gSortModel = model;
		qsort(model->visibleIndices, (size_t)model->visibleCount, sizeof(int), compareVisibleIndices);
		gSortModel = NULL;
	}

	if (model->visibleCount == 0)
	{
		model->focusedVisibleIndex = -1;
		model->anchorVisibleIndex = -1;
	}
	else if (model->focusedVisibleIndex >= model->visibleCount)
	{
		model->focusedVisibleIndex = model->visibleCount - 1;
	}
}

void fmModelSelectOnly(FmModel *model, int visibleIdx)
{
	if (model == NULL)
	{
		return;
	}
	for (int i = 0; i < model->entryCount; i++)
	{
		model->entries[i].selected = false;
	}
	if (visibleIdx >= 0 && visibleIdx < model->visibleCount)
	{
		int realIdx = model->visibleIndices[visibleIdx];
		model->entries[realIdx].selected = true;
		model->focusedVisibleIndex = visibleIdx;
		model->anchorVisibleIndex = visibleIdx;
	}
	else
	{
		model->focusedVisibleIndex = -1;
		model->anchorVisibleIndex = -1;
	}
}

void fmModelToggleSelect(FmModel *model, int visibleIdx, bool rangeMod, bool multiMod)
{
	if (model == NULL || visibleIdx < 0 || visibleIdx >= model->visibleCount)
	{
		return;
	}
	if (rangeMod && model->anchorVisibleIndex >= 0 && model->anchorVisibleIndex < model->visibleCount)
	{
		int lo = model->anchorVisibleIndex < visibleIdx ? model->anchorVisibleIndex : visibleIdx;
		int hi = model->anchorVisibleIndex > visibleIdx ? model->anchorVisibleIndex : visibleIdx;
		if (!multiMod)
		{
			for (int i = 0; i < model->entryCount; i++)
			{
				model->entries[i].selected = false;
			}
		}
		for (int v = lo; v <= hi; v++)
		{
			model->entries[model->visibleIndices[v]].selected = true;
		}
		model->focusedVisibleIndex = visibleIdx;
		return;
	}
	if (!multiMod)
	{
		fmModelSelectOnly(model, visibleIdx);
		return;
	}
	int realIdx = model->visibleIndices[visibleIdx];
	model->entries[realIdx].selected = !model->entries[realIdx].selected;
	model->focusedVisibleIndex = visibleIdx;
	model->anchorVisibleIndex = visibleIdx;
}

void fmModelSelectAll(FmModel *model)
{
	if (model == NULL)
	{
		return;
	}
	for (int v = 0; v < model->visibleCount; v++)
	{
		model->entries[model->visibleIndices[v]].selected = true;
	}
}

void fmModelClearSelection(FmModel *model)
{
	if (model == NULL)
	{
		return;
	}
	for (int i = 0; i < model->entryCount; i++)
	{
		model->entries[i].selected = false;
	}
	model->focusedVisibleIndex = -1;
	model->anchorVisibleIndex = -1;
}

int fmModelSelectedCount(const FmModel *model)
{
	if (model == NULL)
	{
		return 0;
	}
	int count = 0;
	for (int i = 0; i < model->entryCount; i++)
	{
		if (model->entries[i].selected)
		{
			count++;
		}
	}
	return count;
}

uint64_t fmModelSelectedBytes(const FmModel *model)
{
	if (model == NULL)
	{
		return 0;
	}
	uint64_t total = 0;
	for (int i = 0; i < model->entryCount; i++)
	{
		if (model->entries[i].selected && !model->entries[i].isDir)
		{
			total += model->entries[i].sizeBytes;
		}
	}
	return total;
}

const FmEntry *fmModelFocusedEntry(const FmModel *model)
{
	if (model == NULL || model->focusedVisibleIndex < 0 || model->focusedVisibleIndex >= model->visibleCount)
	{
		return NULL;
	}
	return &model->entries[model->visibleIndices[model->focusedVisibleIndex]];
}
