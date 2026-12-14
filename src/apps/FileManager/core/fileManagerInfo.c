#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700

#include "fileManagerInfo.h"

#include <dirent.h>
#include <errno.h>
#include <grp.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *infoBaseName(const char *path)
{
	if (path == NULL || path[0] == '\0')
	{
		return "";
	}
	if (strcmp(path, "/") == 0)
	{
		return "/";
	}
	const char *slash = strrchr(path, '/');
	return (slash != NULL && slash[1] != '\0') ? slash + 1 : path;
}

static void infoParentDir(const char *path, char *out, size_t outSize)
{
	if (out == NULL || outSize == 0)
	{
		return;
	}
	out[0] = '\0';
	if (path == NULL || path[0] == '\0')
	{
		return;
	}
	if (strcmp(path, "/") == 0)
	{
		snprintf(out, outSize, "/");
		return;
	}
	snprintf(out, outSize, "%s", path);
	char *slash = strrchr(out, '/');
	if (slash == NULL)
	{
		snprintf(out, outSize, ".");
	}
	else if (slash == out)
	{
		out[1] = '\0';
	}
	else
	{
		*slash = '\0';
	}
}

void fmInfoFormatExactBytes(uint64_t bytes, char *out, size_t outSize)
{
	if (out == NULL || outSize == 0)
	{
		return;
	}
	char raw[32];
	snprintf(raw, sizeof(raw), "%llu", (unsigned long long)bytes);
	size_t len = strlen(raw);
	char formatted[48];
	size_t fi = 0;
	for (size_t i = 0; i < len && fi + 2 < sizeof(formatted); i++)
	{
		if (i > 0 && ((len - i) % 3) == 0)
		{
			formatted[fi++] = ',';
		}
		formatted[fi++] = raw[i];
	}
	formatted[fi] = '\0';
	snprintf(out, outSize, "%s B", formatted);
}

void fmInfoRefreshPermText(FmItemInfo *info)
{
	if (info == NULL)
	{
		return;
	}
	char permBits[16];
	fmFormatPermissions(info->mode, info->isDir, info->isSymlink, permBits, sizeof(permBits));
	snprintf(info->permText, sizeof(info->permText), "%s (%04o)", permBits, (unsigned int)(info->mode & 07777u));
}

bool fmInfoApplyPermissions(const char *path, uint32_t permBits, char *errBuf, size_t errSize)
{
	if (errBuf != NULL && errSize > 0)
	{
		errBuf[0] = '\0';
	}
	if (path == NULL || path[0] == '\0')
	{
		if (errBuf != NULL && errSize > 0)
		{
			snprintf(errBuf, errSize, "Invalid path.");
		}
		return false;
	}
	if (chmod(path, (mode_t)(permBits & 07777u)) != 0)
	{
		if (errBuf != NULL && errSize > 0)
		{
			snprintf(errBuf, errSize, "%s", strerror(errno));
		}
		return false;
	}
	return true;
}

bool fmInfoInspectSingle(const char *path, FmItemInfo *out)
{
	if (path == NULL || path[0] == '\0' || out == NULL)
	{
		return false;
	}
	memset(out, 0, sizeof(*out));
	struct stat lst;
	if (lstat(path, &lst) != 0)
	{
		return false;
	}

	snprintf(out->fullPath, sizeof(out->fullPath), "%s", path);
	snprintf(out->name, sizeof(out->name), "%s", infoBaseName(path));
	infoParentDir(path, out->parentDir, sizeof(out->parentDir));

	out->isSymlink = S_ISLNK(lst.st_mode);
	out->isDir = S_ISDIR(lst.st_mode);
	out->mode = (uint32_t)lst.st_mode;
	out->canEditPerms = (!out->isSymlink && (geteuid() == 0 || lst.st_uid == geteuid()));
	out->selectedCount = 1;

	if (out->isSymlink)
	{
		ssize_t rlen = readlink(path, out->linkTarget, sizeof(out->linkTarget) - 1);
		if (rlen >= 0)
		{
			out->linkTarget[rlen] = '\0';
		}
		struct stat st;
		if (stat(path, &st) == 0 && S_ISDIR(st.st_mode))
		{
			out->isDir = true;
		}
	}

	fmInfoRefreshPermText(out);
	fmFormatDate(lst.st_mtime, out->modifiedText, sizeof(out->modifiedText));

	struct passwd *pw = getpwuid(lst.st_uid);
	struct group *gr = getgrgid(lst.st_gid);
	if (pw != NULL && gr != NULL)
	{
		snprintf(out->ownerText, sizeof(out->ownerText), "%s:%s", pw->pw_name, gr->gr_name);
	}
	else if (pw != NULL)
	{
		snprintf(out->ownerText, sizeof(out->ownerText), "%s:%u", pw->pw_name, (unsigned int)lst.st_gid);
	}
	else
	{
		snprintf(out->ownerText, sizeof(out->ownerText), "%u:%u", (unsigned int)lst.st_uid, (unsigned int)lst.st_gid);
	}

	if (out->isDir && !out->isSymlink)
	{
		out->totalBytes = 0;
		out->scanPending = true;
		out->scanComplete = false;
	}
	else
	{
		out->totalBytes = (uint64_t)(lst.st_size > 0 ? lst.st_size : 0);
		out->fileCount = 1;
		out->scanPending = false;
		out->scanComplete = true;
	}
	return true;
}

typedef struct
{
	volatile bool *cancelFlag;
	uint64_t bytes;
	uint64_t files;
	uint64_t dirs;
	uint64_t unreadable;
	uint64_t opsSinceSync;
	FmInfoScanSession *sess;
} ScanAccum;

static void maybePublishProgress(ScanAccum *acc)
{
	if (acc->sess == NULL)
	{
		return;
	}
	acc->opsSinceSync++;
	if (acc->opsSinceSync < 128)
	{
		return;
	}
	acc->opsSinceSync = 0;
	pthread_mutex_lock(&acc->sess->mutex);
	acc->sess->snapshot.totalBytes = acc->bytes;
	acc->sess->snapshot.fileCount = acc->files;
	acc->sess->snapshot.dirCount = acc->dirs;
	acc->sess->snapshot.unreadableCount = acc->unreadable;
	acc->sess->dirty = true;
	pthread_mutex_unlock(&acc->sess->mutex);
}

static void scanDirRecursive(const char *dirPath, int depth, ScanAccum *acc)
{
	if (depth > 64 || (acc->cancelFlag != NULL && *acc->cancelFlag))
	{
		return;
	}
	DIR *dir = opendir(dirPath);
	if (dir == NULL)
	{
		acc->unreadable++;
		return;
	}
	struct dirent *ent = NULL;
	while ((ent = readdir(dir)) != NULL)
	{
		if (acc->cancelFlag != NULL && *acc->cancelFlag)
		{
			break;
		}
		if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
		{
			continue;
		}
		char child[FM_PATH_MAX];
		int n = strcmp(dirPath, "/") == 0
			? snprintf(child, sizeof(child), "/%s", ent->d_name)
			: snprintf(child, sizeof(child), "%s/%s", dirPath, ent->d_name);
		if (n <= 0 || (size_t)n >= sizeof(child))
		{
			continue;
		}
		struct stat lst;
		if (lstat(child, &lst) != 0)
		{
			acc->unreadable++;
			continue;
		}
		if (S_ISDIR(lst.st_mode))
		{
			acc->dirs++;
			maybePublishProgress(acc);
			scanDirRecursive(child, depth + 1, acc);
		}
		else
		{
			acc->files++;
			if (lst.st_size > 0)
			{
				acc->bytes += (uint64_t)lst.st_size;
			}
			maybePublishProgress(acc);
		}
	}
	closedir(dir);
}

bool fmInfoScanPathsSync(
	const char *const *paths,
	int pathCount,
	volatile bool *cancelFlag,
	uint64_t *bytesOut,
	uint64_t *filesOut,
	uint64_t *dirsOut,
	uint64_t *unreadableOut
)
{
	if (paths == NULL || pathCount <= 0)
	{
		return false;
	}
	ScanAccum acc;
	memset(&acc, 0, sizeof(acc));
	acc.cancelFlag = cancelFlag;
	for (int i = 0; i < pathCount; i++)
	{
		if (cancelFlag != NULL && *cancelFlag)
		{
			break;
		}
		if (paths[i] == NULL || paths[i][0] == '\0')
		{
			continue;
		}
		struct stat lst;
		if (lstat(paths[i], &lst) != 0)
		{
			acc.unreadable++;
			continue;
		}
		if (S_ISDIR(lst.st_mode))
		{
			scanDirRecursive(paths[i], 0, &acc);
		}
		else
		{
			acc.files++;
			if (lst.st_size > 0)
			{
				acc.bytes += (uint64_t)lst.st_size;
			}
		}
	}
	if (bytesOut != NULL) { *bytesOut = acc.bytes; }
	if (filesOut != NULL) { *filesOut = acc.files; }
	if (dirsOut != NULL) { *dirsOut = acc.dirs; }
	if (unreadableOut != NULL) { *unreadableOut = acc.unreadable; }
	return cancelFlag == NULL || !*cancelFlag;
}

static void *infoWorkerMain(void *arg)
{
	FmInfoScanSession *sess = (FmInfoScanSession *)arg;
	ScanAccum acc;
	memset(&acc, 0, sizeof(acc));
	acc.cancelFlag = &sess->cancel;
	acc.sess = sess;

	for (int i = 0; i < sess->pathCount && !sess->cancel; i++)
	{
		const char *p = sess->paths[i];
		if (p == NULL || p[0] == '\0')
		{
			continue;
		}
		struct stat lst;
		if (lstat(p, &lst) != 0)
		{
			acc.unreadable++;
			continue;
		}
		if (S_ISDIR(lst.st_mode))
		{
			if (sess->pathCount > 1)
			{
				acc.dirs++;
			}
			scanDirRecursive(p, 0, &acc);
		}
		else
		{
			acc.files++;
			if (lst.st_size > 0)
			{
				acc.bytes += (uint64_t)lst.st_size;
			}
		}
	}

	pthread_mutex_lock(&sess->mutex);
	sess->snapshot.totalBytes = acc.bytes;
	sess->snapshot.fileCount = acc.files;
	sess->snapshot.dirCount = acc.dirs;
	sess->snapshot.unreadableCount = acc.unreadable;
	sess->snapshot.scanPending = false;
	sess->snapshot.scanComplete = !sess->cancel;
	sess->dirty = true;
	pthread_mutex_unlock(&sess->mutex);
	return NULL;
}

void fmInfoSessionInit(FmInfoScanSession *sess)
{
	if (sess == NULL)
	{
		return;
	}
	memset(sess, 0, sizeof(*sess));
	pthread_mutex_init(&sess->mutex, NULL);
	sess->mutexInit = true;
}

void fmInfoSessionStop(FmInfoScanSession *sess)
{
	if (sess == NULL)
	{
		return;
	}
	if (sess->threadActive)
	{
		sess->cancel = true;
		pthread_join(sess->thread, NULL);
		sess->threadActive = false;
	}
	if (sess->paths != NULL)
	{
		for (int i = 0; i < sess->pathCount; i++)
		{
			free(sess->paths[i]);
		}
		free(sess->paths);
		sess->paths = NULL;
		sess->pathCount = 0;
	}
}

void fmInfoSessionStart(FmInfoScanSession *sess, const char *const *paths, int pathCount)
{
	if (sess == NULL || paths == NULL || pathCount <= 0)
	{
		return;
	}
	if (!sess->mutexInit)
	{
		fmInfoSessionInit(sess);
	}
	fmInfoSessionStop(sess);

	FmItemInfo initial;
	memset(&initial, 0, sizeof(initial));
	bool needThread = false;

	if (pathCount == 1)
	{
		fmInfoInspectSingle(paths[0], &initial);
		needThread = initial.scanPending;
	}
	else
	{
		initial.isMulti = true;
		initial.selectedCount = pathCount;
		infoParentDir(paths[0], initial.parentDir, sizeof(initial.parentDir));
		snprintf(initial.name, sizeof(initial.name), "%d items", pathCount);
		initial.scanPending = true;
		needThread = true;
	}

	pthread_mutex_lock(&sess->mutex);
	sess->snapshot = initial;
	sess->dirty = true;
	sess->cancel = false;
	pthread_mutex_unlock(&sess->mutex);

	if (!needThread)
	{
		return;
	}

	sess->paths = calloc((size_t)pathCount, sizeof(char *));
	if (sess->paths == NULL)
	{
		return;
	}
	for (int i = 0; i < pathCount; i++)
	{
		sess->paths[i] = strdup(paths[i] != NULL ? paths[i] : "");
	}
	sess->pathCount = pathCount;

	if (pthread_create(&sess->thread, NULL, infoWorkerMain, sess) == 0)
	{
		sess->threadActive = true;
	}
}

bool fmInfoSessionPoll(FmInfoScanSession *sess, FmItemInfo *out)
{
	if (sess == NULL || !sess->mutexInit || out == NULL)
	{
		return false;
	}
	bool changed = false;
	pthread_mutex_lock(&sess->mutex);
	if (sess->dirty)
	{
		*out = sess->snapshot;
		sess->dirty = false;
		changed = true;
	}
	pthread_mutex_unlock(&sess->mutex);
	return changed;
}
