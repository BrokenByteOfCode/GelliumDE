#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700

#include "canOpenerCore.h"

#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

static int compareEntries(const void *a, const void *b)
{
	const CanOpenerEntry *ea = (const CanOpenerEntry *)a;
	const CanOpenerEntry *eb = (const CanOpenerEntry *)b;
	if (ea->isDir != eb->isDir)
	{
		return ea->isDir ? -1 : 1;
	}
	return strcasecmp(ea->name, eb->name);
}

void canOpenerModelBuildPlaces(CanOpenerModel *model)
{
	if (model == NULL)
	{
		return;
	}
	veilPlacesLoad(&model->placesList);
	model->placeCount = 0;
	for (int i = 0; i < model->placesList.count && model->placeCount < VEIL_PLACES_MAX; i++)
	{
		CanOpenerPlace *p = &model->places[model->placeCount++];
		snprintf(p->label, sizeof(p->label), "%s", model->placesList.items[i].label);
		snprintf(p->path, sizeof(p->path), "%s", model->placesList.items[i].path);
	}
}

bool canOpenerModelIsFavourite(const CanOpenerModel *model, const char *dirPath)
{
	if (model == NULL || dirPath == NULL || dirPath[0] == '\0')
	{
		return false;
	}
	for (int i = 0; i < model->placeCount; i++)
	{
		if (strcmp(model->places[i].path, dirPath) == 0)
		{
			return true;
		}
	}
	return false;
}

bool canOpenerModelToggleFavourite(CanOpenerModel *model, const char *dirPath)
{
	if (model == NULL || dirPath == NULL || dirPath[0] == '\0')
	{
		return false;
	}
	VeilPlacesList list;
	veilPlacesLoad(&list);
	bool added = false;
	if (!veilPlacesToggle(&list, dirPath, &added))
	{
		return false;
	}
	if (!veilPlacesSave(&list))
	{
		return false;
	}
	canOpenerModelBuildPlaces(model);
	return true;
}

void canOpenerModelInit(CanOpenerModel *model, CanOpenerMode mode)
{
	memset(model, 0, sizeof(*model));
	model->mode = mode;
	model->focusedIndex = -1;
	if (mode == CAN_OPENER_MODE_SAVE)
	{
		snprintf(model->title, sizeof(model->title), "Save File");
		snprintf(model->acceptLabel, sizeof(model->acceptLabel), "Save");
	}
	else if (mode == CAN_OPENER_MODE_DIR)
	{
		snprintf(model->title, sizeof(model->title), "Select Folder");
		snprintf(model->acceptLabel, sizeof(model->acceptLabel), "Select Folder");
	}
	else
	{
		snprintf(model->title, sizeof(model->title), "Open File");
		snprintf(model->acceptLabel, sizeof(model->acceptLabel), "Open");
	}

	canOpenerModelBuildPlaces(model);
	const char *home = getenv("HOME");
	if (home != NULL && home[0] != '\0')
	{
		canOpenerModelLoadDir(model, home);
	}
	else
	{
		canOpenerModelLoadDir(model, "/");
	}
}

void canOpenerModelDestroy(CanOpenerModel *model)
{
	if (model == NULL)
	{
		return;
	}
	free(model->entries);
	model->entries = NULL;
	model->entryCount = 0;
	model->entryCap = 0;
}

bool canOpenerModelLoadDir(CanOpenerModel *model, const char *dirPath)
{
	if (model == NULL || dirPath == NULL || dirPath[0] == '\0')
	{
		return false;
	}

	char resolved[CAN_OPENER_PATH_MAX];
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
	model->focusedIndex = -1;

	struct dirent *ent = NULL;
	while ((ent = readdir(dir)) != NULL)
	{
		if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
		{
			continue;
		}
		bool hidden = (ent->d_name[0] == '.');
		if (hidden && !model->showHidden)
		{
			continue;
		}
		if (model->entryCount >= CAN_OPENER_MAX_ENTRIES)
		{
			break;
		}

		char full[CAN_OPENER_PATH_MAX];
		int n = strcmp(resolved, "/") == 0
			? snprintf(full, sizeof(full), "/%s", ent->d_name)
			: snprintf(full, sizeof(full), "%s/%s", resolved, ent->d_name);
		if (n <= 0 || (size_t)n >= sizeof(full))
		{
			continue;
		}

		struct stat st;
		if (stat(full, &st) != 0)
		{
			continue;
		}
		struct stat lst;
		bool isSymlink = (lstat(full, &lst) == 0 && S_ISLNK(lst.st_mode));
		bool isDir = S_ISDIR(st.st_mode);
		if (model->mode == CAN_OPENER_MODE_DIR && !isDir)
		{
			continue;
		}
		if (model->mode != CAN_OPENER_MODE_DIR && !isDir && model->filterCount > 0 && !canOpenerModelMatchesActiveFilter(model, ent->d_name))
		{
			continue;
		}

		if (model->entryCount >= model->entryCap)
		{
			int nextCap = model->entryCap == 0 ? 128 : model->entryCap * 2;
			if (nextCap > CAN_OPENER_MAX_ENTRIES)
			{
				nextCap = CAN_OPENER_MAX_ENTRIES;
			}
			CanOpenerEntry *nextBuf = realloc(model->entries, (size_t)nextCap * sizeof(CanOpenerEntry));
			if (nextBuf == NULL)
			{
				break;
			}
			model->entries = nextBuf;
			model->entryCap = nextCap;
		}

		CanOpenerEntry *item = &model->entries[model->entryCount++];
		memset(item, 0, sizeof(*item));
		snprintf(item->name, sizeof(item->name), "%s", ent->d_name);
		snprintf(item->fullPath, sizeof(item->fullPath), "%s", full);
		item->isDir = isDir;
		item->isSymlink = isSymlink;
		item->isHidden = hidden;
		item->selected = false;
		item->sizeBytes = isDir ? 0 : (uint64_t)st.st_size;
		item->mode = (uint32_t)st.st_mode;
	}

	closedir(dir);

	if (model->entryCount > 1)
	{
		qsort(model->entries, (size_t)model->entryCount, sizeof(CanOpenerEntry), compareEntries);
	}
	if (model->entryCount > 0)
	{
		model->focusedIndex = 0;
	}
	return true;
}

bool canOpenerModelGoParent(CanOpenerModel *model)
{
	if (model == NULL || strcmp(model->currentDir, "/") == 0)
	{
		return false;
	}

	char parent[CAN_OPENER_PATH_MAX];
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
	return canOpenerModelLoadDir(model, parent);
}

void canOpenerModelSelectOnly(CanOpenerModel *model, int index)
{
	if (model == NULL)
	{
		return;
	}
	for (int i = 0; i < model->entryCount; i++)
	{
		model->entries[i].selected = (i == index);
	}
	if (index >= 0 && index < model->entryCount)
	{
		model->focusedIndex = index;
	}
}

void canOpenerModelToggleSelect(CanOpenerModel *model, int index, bool multiMod)
{
	if (model == NULL || index < 0 || index >= model->entryCount)
	{
		return;
	}
	if (!model->multiple || !multiMod)
	{
		canOpenerModelSelectOnly(model, index);
		return;
	}
	model->entries[index].selected = !model->entries[index].selected;
	model->focusedIndex = index;
}

int canOpenerModelSelectedCount(const CanOpenerModel *model)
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

bool canOpenerValidateSaveName(const char *name)
{
	if (name == NULL || name[0] == '\0')
	{
		return false;
	}
	if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0)
	{
		return false;
	}
	if (strchr(name, '/') != NULL)
	{
		return false;
	}
	return true;
}

bool canOpenerCreateDir(const char *parentDir, const char *name, char *outPath, size_t outSize)
{
	if (!canOpenerBuildSavePath(parentDir, name, outPath, outSize))
	{
		return false;
	}
	return mkdir(outPath, 0755) == 0;
}

bool canOpenerBuildSavePath(const char *dirPath, const char *fileName, char *outPath, size_t outSize)
{
	if (dirPath == NULL || outPath == NULL || outSize == 0 || !canOpenerValidateSaveName(fileName))
	{
		return false;
	}
	char resolvedDir[CAN_OPENER_PATH_MAX];
	if (realpath(dirPath, resolvedDir) == NULL)
	{
		return false;
	}
	int n = strcmp(resolvedDir, "/") == 0
		? snprintf(outPath, outSize, "/%s", fileName)
		: snprintf(outPath, outSize, "%s/%s", resolvedDir, fileName);
	return n > 0 && (size_t)n < outSize;
}

static bool isUriUnreserved(unsigned char ch)
{
	if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9'))
	{
		return true;
	}
	return ch == '-' || ch == '_' || ch == '.' || ch == '~' || ch == '/';
}

bool canOpenerFormatFileUri(const char *absPath, char *outUri, size_t outSize)
{
	if (absPath == NULL || absPath[0] != '/' || outUri == NULL || outSize < 8)
	{
		return false;
	}
	static const char hex[] = "0123456789ABCDEF";
	size_t pos = 0;
	const char *prefix = "file://";
	for (size_t i = 0; prefix[i] != '\0'; i++)
	{
		if (pos + 1 >= outSize)
		{
			return false;
		}
		outUri[pos++] = prefix[i];
	}
	for (size_t i = 0; absPath[i] != '\0'; i++)
	{
		unsigned char ch = (unsigned char)absPath[i];
		if (isUriUnreserved(ch))
		{
			if (pos + 1 >= outSize)
			{
				return false;
			}
			outUri[pos++] = (char)ch;
		}
		else
		{
			if (pos + 3 >= outSize)
			{
				return false;
			}
			outUri[pos++] = '%';
			outUri[pos++] = hex[(ch >> 4) & 0xF];
			outUri[pos++] = hex[ch & 0xF];
		}
	}
	outUri[pos] = '\0';
	return true;
}

void canOpenerFormatSize(uint64_t bytes, bool isDir, char *outText, size_t outSize)
{
	if (outText == NULL || outSize == 0)
	{
		return;
	}
	if (isDir)
	{
		snprintf(outText, outSize, "Folder");
		return;
	}
	if (bytes < 1024)
	{
		snprintf(outText, outSize, "%llu B", (unsigned long long)bytes);
	}
	else if (bytes < 1024ULL * 1024ULL)
	{
		snprintf(outText, outSize, "%.1f KB", (double)bytes / 1024.0);
	}
	else if (bytes < 1024ULL * 1024ULL * 1024ULL)
	{
		snprintf(outText, outSize, "%.1f MB", (double)bytes / (1024.0 * 1024.0));
	}
	else
	{
		snprintf(outText, outSize, "%.1f GB", (double)bytes / (1024.0 * 1024.0 * 1024.0));
	}
}
