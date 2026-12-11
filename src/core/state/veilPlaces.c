#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700

#include "state/veilPlaces.h"

#include <errno.h>
#include <libgen.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static bool isExistingDir(const char *path, char *resolvedOut, size_t resolvedSize)
{
	if (path == NULL || path[0] == '\0')
	{
		return false;
	}
	if (realpath(path, resolvedOut) == NULL)
	{
		return false;
	}
	struct stat st;
	if (stat(resolvedOut, &st) != 0 || !S_ISDIR(st.st_mode))
	{
		return false;
	}
	if (strlen(resolvedOut) >= resolvedSize)
	{
		return false;
	}
	return true;
}

static void sanitizeLabel(const char *src, char *dst, size_t dstSize)
{
	if (dst == NULL || dstSize == 0)
	{
		return;
	}
	if (src == NULL || src[0] == '\0')
	{
		dst[0] = '\0';
		return;
	}
	size_t j = 0;
	for (size_t i = 0; src[i] != '\0' && j + 1 < dstSize; i++)
	{
		char ch = src[i];
		if (ch == '\n' || ch == '\r' || ch == '\t' || ch == '|')
		{
			ch = ' ';
		}
		dst[j++] = ch;
	}
	dst[j] = '\0';
}

static void deriveLabelFromPath(const char *resolvedPath, char *dst, size_t dstSize)
{
	if (strcmp(resolvedPath, "/") == 0)
	{
		snprintf(dst, dstSize, "Filesystem");
		return;
	}
	const char *slash = strrchr(resolvedPath, '/');
	const char *base = (slash != NULL && slash[1] != '\0') ? slash + 1 : resolvedPath;
	sanitizeLabel(base, dst, dstSize);
}

static void ensurePlacesDir(void)
{
	const char *xdg = getenv("XDG_CONFIG_HOME");
	char baseDir[VEIL_PLACE_PATH_MAX];
	if (xdg != NULL && xdg[0] == '/')
	{
		snprintf(baseDir, sizeof(baseDir), "%s", xdg);
		mkdir(baseDir, 0755);
		char gelliumDir[VEIL_PLACE_PATH_MAX];
		int n = snprintf(gelliumDir, sizeof(gelliumDir), "%s/gellium", baseDir);
		if (n > 0 && (size_t)n < sizeof(gelliumDir))
		{
			mkdir(gelliumDir, 0755);
		}
		return;
	}
	const char *home = getenv("HOME");
	if (home == NULL || home[0] == '\0')
	{
		return;
	}
	int n = snprintf(baseDir, sizeof(baseDir), "%s/.config", home);
	if (n > 0 && (size_t)n < sizeof(baseDir))
	{
		mkdir(baseDir, 0755);
	}
	n = snprintf(baseDir, sizeof(baseDir), "%s/.config/gellium", home);
	if (n > 0 && (size_t)n < sizeof(baseDir))
	{
		mkdir(baseDir, 0755);
	}
}

bool veilPlacesConfigPath(char *outPath, size_t outSize)
{
	if (outPath == NULL || outSize == 0)
	{
		return false;
	}
	const char *xdg = getenv("XDG_CONFIG_HOME");
	if (xdg != NULL && xdg[0] == '/')
	{
		int n = snprintf(outPath, outSize, "%s/gellium/places.conf", xdg);
		return n > 0 && (size_t)n < outSize;
	}
	const char *home = getenv("HOME");
	if (home == NULL || home[0] == '\0')
	{
		return false;
	}
	int n = snprintf(outPath, outSize, "%s/.config/gellium/places.conf", home);
	return n > 0 && (size_t)n < outSize;
}

void veilPlacesBuildDefaults(VeilPlacesList *list)
{
	if (list == NULL)
	{
		return;
	}
	memset(list, 0, sizeof(*list));
	const char *home = getenv("HOME");
	if (home != NULL && home[0] != '\0')
	{
		veilPlacesAdd(list, "Home", home, true);
		static const char *subNames[4] = { "Desktop", "Documents", "Downloads", "Pictures" };
		for (int i = 0; i < 4; i++)
		{
			char sub[VEIL_PLACE_PATH_MAX];
			int n = snprintf(sub, sizeof(sub), "%s/%s", home, subNames[i]);
			if (n > 0 && (size_t)n < sizeof(sub))
			{
				veilPlacesAdd(list, subNames[i], sub, true);
			}
		}
	}
	veilPlacesAdd(list, "Filesystem", "/", true);
}

bool veilPlacesLoad(VeilPlacesList *list)
{
	if (list == NULL)
	{
		return false;
	}
	memset(list, 0, sizeof(*list));

	char path[VEIL_PLACE_PATH_MAX];
	if (!veilPlacesConfigPath(path, sizeof(path)))
	{
		veilPlacesBuildDefaults(list);
		return false;
	}

	FILE *file = fopen(path, "r");
	if (file == NULL)
	{
		veilPlacesBuildDefaults(list);
		return false;
	}

	char line[VEIL_PLACE_PATH_MAX + VEIL_PLACE_LABEL_MAX + 16];
	while (fgets(line, sizeof(line), file) != NULL)
	{
		size_t len = strlen(line);
		while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
		{
			line[--len] = '\0';
		}
		if (line[0] == '\0' || line[0] == '#')
		{
			continue;
		}
		char *sep1 = strchr(line, '|');
		if (sep1 == NULL)
		{
			continue;
		}
		*sep1 = '\0';
		char *rest = sep1 + 1;
		char *sep2 = strchr(rest, '|');
		bool isSys = false;
		if (sep2 != NULL)
		{
			*sep2 = '\0';
			isSys = atoi(rest) != 0;
			rest = sep2 + 1;
		}
		const char *label = line;
		const char *dirPath = rest;
		veilPlacesAdd(list, label, dirPath, isSys);
	}
	fclose(file);

	if (list->count == 0)
	{
		veilPlacesBuildDefaults(list);
	}
	return true;
}

bool veilPlacesSave(const VeilPlacesList *list)
{
	if (list == NULL)
	{
		return false;
	}
	char path[VEIL_PLACE_PATH_MAX];
	if (!veilPlacesConfigPath(path, sizeof(path)))
	{
		return false;
	}
	ensurePlacesDir();

	char tmpPath[VEIL_PLACE_PATH_MAX + 24];
	int tn = snprintf(tmpPath, sizeof(tmpPath), "%s.XXXXXX", path);
	if (tn <= 0 || (size_t)tn >= sizeof(tmpPath))
	{
		return false;
	}

	int fd = mkstemp(tmpPath);
	if (fd < 0)
	{
		return false;
	}
	FILE *file = fdopen(fd, "w");
	if (file == NULL)
	{
		close(fd);
		unlink(tmpPath);
		return false;
	}
	bool writeOk = true;
	for (int i = 0; i < list->count; i++)
	{
		char cleanLabel[VEIL_PLACE_LABEL_MAX];
		sanitizeLabel(list->items[i].label, cleanLabel, sizeof(cleanLabel));
		if (cleanLabel[0] == '\0')
		{
			deriveLabelFromPath(list->items[i].path, cleanLabel, sizeof(cleanLabel));
		}
		if (fprintf(file, "%s|%d|%s\n", cleanLabel, list->items[i].isSystem ? 1 : 0, list->items[i].path) < 0)
		{
			writeOk = false;
			break;
		}
	}
	if (fclose(file) != 0 || !writeOk)
	{
		unlink(tmpPath);
		return false;
	}
	if (rename(tmpPath, path) != 0)
	{
		unlink(tmpPath);
		return false;
	}
	return true;
}

int veilPlacesIndexOf(const VeilPlacesList *list, const char *path)
{
	if (list == NULL || path == NULL || path[0] == '\0')
	{
		return -1;
	}
	char resolved[VEIL_PLACE_PATH_MAX];
	const char *target = path;
	if (realpath(path, resolved) != NULL)
	{
		target = resolved;
	}
	for (int i = 0; i < list->count; i++)
	{
		if (strcmp(list->items[i].path, target) == 0)
		{
			return i;
		}
	}
	return -1;
}

bool veilPlacesAdd(VeilPlacesList *list, const char *label, const char *path, bool isSystem)
{
	if (list == NULL || list->count >= VEIL_PLACES_MAX)
	{
		return false;
	}
	char resolved[VEIL_PLACE_PATH_MAX];
	if (!isExistingDir(path, resolved, sizeof(resolved)))
	{
		return false;
	}
	if (veilPlacesIndexOf(list, resolved) >= 0)
	{
		return false;
	}
	VeilPlace *p = &list->items[list->count++];
	if (label != NULL && label[0] != '\0')
	{
		sanitizeLabel(label, p->label, sizeof(p->label));
	}
	else
	{
		deriveLabelFromPath(resolved, p->label, sizeof(p->label));
	}
	snprintf(p->path, sizeof(p->path), "%s", resolved);
	p->isSystem = isSystem;
	return true;
}

bool veilPlacesRemove(VeilPlacesList *list, const char *path)
{
	int idx = veilPlacesIndexOf(list, path);
	if (idx < 0)
	{
		return false;
	}
	for (int i = idx; i < list->count - 1; i++)
	{
		list->items[i] = list->items[i + 1];
	}
	list->count--;
	memset(&list->items[list->count], 0, sizeof(list->items[list->count]));
	return true;
}

bool veilPlacesToggle(VeilPlacesList *list, const char *path, bool *outAdded)
{
	if (list == NULL || path == NULL)
	{
		return false;
	}
	int idx = veilPlacesIndexOf(list, path);
	if (idx >= 0)
	{
		if (outAdded != NULL)
		{
			*outAdded = false;
		}
		return veilPlacesRemove(list, path);
	}
	bool ok = veilPlacesAdd(list, NULL, path, false);
	if (ok && outAdded != NULL)
	{
		*outAdded = true;
	}
	return ok;
}

bool veilPlacesHasChanged(struct timespec *lastMtime, off_t *lastSize)
{
	if (lastMtime == NULL || lastSize == NULL)
	{
		return false;
	}
	char path[VEIL_PLACE_PATH_MAX];
	if (!veilPlacesConfigPath(path, sizeof(path)))
	{
		return false;
	}
	struct stat st;
	if (stat(path, &st) != 0)
	{
		return false;
	}
	if (st.st_mtim.tv_sec == lastMtime->tv_sec &&
		st.st_mtim.tv_nsec == lastMtime->tv_nsec &&
		st.st_size == *lastSize)
	{
		return false;
	}
	*lastMtime = st.st_mtim;
	*lastSize = st.st_size;
	return true;
}
