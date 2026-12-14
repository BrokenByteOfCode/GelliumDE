#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700

#include "fileManagerCore.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static const char *baseNameOf(const char *path)
{
	if (path == NULL)
	{
		return "";
	}
	const char *slash = strrchr(path, '/');
	return (slash != NULL) ? slash + 1 : path;
}

static bool copyRegularFile(const char *src, const char *dst, mode_t mode)
{
	int inFd = open(src, O_RDONLY);
	if (inFd < 0)
	{
		return false;
	}
	int outFd = open(dst, O_WRONLY | O_CREAT | O_EXCL, mode & 0777);
	if (outFd < 0)
	{
		close(inFd);
		return false;
	}

	char buf[65536];
	bool ok = true;
	for (;;)
	{
		ssize_t r = read(inFd, buf, sizeof(buf));
		if (r == 0)
		{
			break;
		}
		if (r < 0)
		{
			if (errno == EINTR)
			{
				continue;
			}
			ok = false;
			break;
		}
		ssize_t off = 0;
		while (off < r)
		{
			ssize_t w = write(outFd, buf + off, (size_t)(r - off));
			if (w < 0)
			{
				if (errno == EINTR)
				{
					continue;
				}
				ok = false;
				break;
			}
			off += w;
		}
		if (!ok)
		{
			break;
		}
	}

	if (close(outFd) != 0)
	{
		ok = false;
	}
	close(inFd);
	if (!ok)
	{
		unlink(dst);
	}
	return ok;
}

static bool copyRecursive(const char *src, const char *dst)
{
	struct stat lst;
	if (lstat(src, &lst) != 0)
	{
		return false;
	}
	if (S_ISLNK(lst.st_mode))
	{
		char target[FM_PATH_MAX];
		ssize_t len = readlink(src, target, sizeof(target) - 1);
		if (len < 0)
		{
			return false;
		}
		target[len] = '\0';
		return symlink(target, dst) == 0;
	}
	if (!S_ISDIR(lst.st_mode))
	{
		return copyRegularFile(src, dst, lst.st_mode);
	}

	if (mkdir(dst, lst.st_mode & 0777) != 0)
	{
		return false;
	}
	DIR *dir = opendir(src);
	if (dir == NULL)
	{
		rmdir(dst);
		return false;
	}
	bool ok = true;
	struct dirent *ent = NULL;
	while ((ent = readdir(dir)) != NULL)
	{
		if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
		{
			continue;
		}
		char childSrc[FM_PATH_MAX];
		char childDst[FM_PATH_MAX];
		int ns = snprintf(childSrc, sizeof(childSrc), "%s/%s", src, ent->d_name);
		int nd = snprintf(childDst, sizeof(childDst), "%s/%s", dst, ent->d_name);
		if (ns <= 0 || (size_t)ns >= sizeof(childSrc) || nd <= 0 || (size_t)nd >= sizeof(childDst))
		{
			ok = false;
			break;
		}
		if (!copyRecursive(childSrc, childDst))
		{
			ok = false;
			break;
		}
	}
	closedir(dir);
	if (!ok)
	{
		fmDeletePath(dst);
	}
	return ok;
}

bool fmValidateName(const char *name)
{
	if (name == NULL || name[0] == '\0')
	{
		return false;
	}
	if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0)
	{
		return false;
	}
	return strchr(name, '/') == NULL;
}

bool fmCreateDir(const char *parentDir, const char *name, char *outPath, size_t outSize)
{
	if (parentDir == NULL || !fmValidateName(name))
	{
		return false;
	}
	char full[FM_PATH_MAX];
	int n = strcmp(parentDir, "/") == 0
		? snprintf(full, sizeof(full), "/%s", name)
		: snprintf(full, sizeof(full), "%s/%s", parentDir, name);
	if (n <= 0 || (size_t)n >= sizeof(full))
	{
		return false;
	}
	if (mkdir(full, 0755) != 0)
	{
		return false;
	}
	if (outPath != NULL && outSize > 0)
	{
		snprintf(outPath, outSize, "%s", full);
	}
	return true;
}

bool fmRenameEntry(const char *oldPath, const char *newName, char *outPath, size_t outSize)
{
	if (oldPath == NULL || oldPath[0] == '\0' || !fmValidateName(newName))
	{
		return false;
	}
	char parent[FM_PATH_MAX];
	snprintf(parent, sizeof(parent), "%s", oldPath);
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

	char nextPath[FM_PATH_MAX];
	int n = strcmp(parent, "/") == 0
		? snprintf(nextPath, sizeof(nextPath), "/%s", newName)
		: snprintf(nextPath, sizeof(nextPath), "%s/%s", parent, newName);
	if (n <= 0 || (size_t)n >= sizeof(nextPath))
	{
		return false;
	}
	struct stat st;
	if (lstat(nextPath, &st) == 0)
	{
		return false;
	}
	if (rename(oldPath, nextPath) != 0)
	{
		return false;
	}
	if (outPath != NULL && outSize > 0)
	{
		snprintf(outPath, outSize, "%s", nextPath);
	}
	return true;
}

bool fmDeletePath(const char *path)
{
	if (path == NULL || path[0] == '\0' || strcmp(path, "/") == 0)
	{
		return false;
	}
	struct stat lst;
	if (lstat(path, &lst) != 0)
	{
		return false;
	}
	if (!S_ISDIR(lst.st_mode))
	{
		return unlink(path) == 0;
	}
	DIR *dir = opendir(path);
	if (dir == NULL)
	{
		return false;
	}
	bool ok = true;
	struct dirent *ent = NULL;
	while ((ent = readdir(dir)) != NULL)
	{
		if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
		{
			continue;
		}
		char child[FM_PATH_MAX];
		int n = snprintf(child, sizeof(child), "%s/%s", path, ent->d_name);
		if (n <= 0 || (size_t)n >= sizeof(child) || !fmDeletePath(child))
		{
			ok = false;
			break;
		}
	}
	closedir(dir);
	if (!ok)
	{
		return false;
	}
	return rmdir(path) == 0;
}

bool fmCopyOrMovePath(const char *srcPath, const char *dstDir, bool moveOp)
{
	if (srcPath == NULL || dstDir == NULL || srcPath[0] == '\0' || dstDir[0] == '\0')
	{
		return false;
	}
	char resolvedSrc[FM_PATH_MAX];
	char resolvedDst[FM_PATH_MAX];
	const char *cmpSrc = (realpath(srcPath, resolvedSrc) != NULL) ? resolvedSrc : srcPath;
	const char *cmpDst = (realpath(dstDir, resolvedDst) != NULL) ? resolvedDst : dstDir;
	size_t srcLen = strlen(cmpSrc);
	if (strncmp(cmpDst, cmpSrc, srcLen) == 0 && (cmpDst[srcLen] == '/' || cmpDst[srcLen] == '\0'))
	{
		return false;
	}

	const char *name = baseNameOf(srcPath);
	if (!fmValidateName(name))
	{
		return false;
	}

	char dstPath[FM_PATH_MAX];
	int n = strcmp(dstDir, "/") == 0
		? snprintf(dstPath, sizeof(dstPath), "/%s", name)
		: snprintf(dstPath, sizeof(dstPath), "%s/%s", dstDir, name);
	if (n <= 0 || (size_t)n >= sizeof(dstPath))
	{
		return false;
	}
	if (strcmp(srcPath, dstPath) == 0)
	{
		return false;
	}
	struct stat existing;
	if (lstat(dstPath, &existing) == 0)
	{
		return false;
	}

	if (moveOp && rename(srcPath, dstPath) == 0)
	{
		return true;
	}
	if (!copyRecursive(srcPath, dstPath))
	{
		return false;
	}
	if (moveOp)
	{
		return fmDeletePath(srcPath);
	}
	return true;
}

void fmClipboardSetFromSelection(FmModel *model, FmClipboardOp op)
{
	if (model == NULL)
	{
		return;
	}
	model->clipboardCount = 0;
	model->clipboardOp = op;
	if (op == FM_CLIP_NONE)
	{
		return;
	}
	for (int v = 0; v < model->visibleCount && model->clipboardCount < FM_CLIPBOARD_MAX; v++)
	{
		const FmEntry *e = &model->entries[model->visibleIndices[v]];
		if (e->selected)
		{
			snprintf(model->clipboardPaths[model->clipboardCount++], FM_PATH_MAX, "%s", e->fullPath);
		}
	}
	if (model->clipboardCount == 0)
	{
		model->clipboardOp = FM_CLIP_NONE;
	}
}

int fmClipboardPasteToDir(FmModel *model, const char *targetDir, int *outFailed)
{
	if (outFailed != NULL)
	{
		*outFailed = 0;
	}
	if (model == NULL || targetDir == NULL || targetDir[0] == '\0' ||
		model->clipboardOp == FM_CLIP_NONE || model->clipboardCount <= 0)
	{
		return 0;
	}
	bool moveOp = (model->clipboardOp == FM_CLIP_CUT);
	int done = 0;
	int failed = 0;
	for (int i = 0; i < model->clipboardCount; i++)
	{
		if (fmCopyOrMovePath(model->clipboardPaths[i], targetDir, moveOp))
		{
			done++;
		}
		else
		{
			failed++;
		}
	}
	if (moveOp && failed == 0)
	{
		model->clipboardOp = FM_CLIP_NONE;
		model->clipboardCount = 0;
	}
	if (outFailed != NULL)
	{
		*outFailed = failed;
	}
	fmModelRefresh(model);
	return done;
}

int fmClipboardPaste(FmModel *model, int *outFailed)
{
	if (model == NULL)
	{
		if (outFailed != NULL)
		{
			*outFailed = 0;
		}
		return 0;
	}
	return fmClipboardPasteToDir(model, model->currentDir, outFailed);
}

bool fmIsPathInClipboardCut(const FmModel *model, const char *fullPath)
{
	if (model == NULL || fullPath == NULL || model->clipboardOp != FM_CLIP_CUT || model->clipboardCount <= 0)
	{
		return false;
	}
	for (int i = 0; i < model->clipboardCount; i++)
	{
		if (strcmp(model->clipboardPaths[i], fullPath) == 0)
		{
			return true;
		}
	}
	return false;
}

void fmFormatPermissions(uint32_t mode, bool isDir, bool isSymlink, char *outText, size_t outSize)
{
	if (outText == NULL || outSize < 11)
	{
		return;
	}
	outText[0] = isSymlink ? 'l' : (isDir ? 'd' : '-');
	outText[1] = (mode & S_IRUSR) ? 'r' : '-';
	outText[2] = (mode & S_IWUSR) ? 'w' : '-';
	outText[3] = (mode & S_IXUSR) ? 'x' : '-';
	outText[4] = (mode & S_IRGRP) ? 'r' : '-';
	outText[5] = (mode & S_IWGRP) ? 'w' : '-';
	outText[6] = (mode & S_IXGRP) ? 'x' : '-';
	outText[7] = (mode & S_IROTH) ? 'r' : '-';
	outText[8] = (mode & S_IWOTH) ? 'w' : '-';
	outText[9] = (mode & S_IXOTH) ? 'x' : '-';
	outText[10] = '\0';
}

void fmFormatDate(time_t t, char *outText, size_t outSize)
{
	if (outText == NULL || outSize == 0)
	{
		return;
	}
	struct tm tmBuf;
	if (localtime_r(&t, &tmBuf) == NULL)
	{
		snprintf(outText, outSize, "-");
		return;
	}
	strftime(outText, outSize, "%Y-%m-%d %H:%M", &tmBuf);
}

bool fmIsImageFile(const char *name)
{
	if (name == NULL)
	{
		return false;
	}
	const char *dot = strrchr(name, '.');
	if (dot == NULL)
	{
		return false;
	}
	return strcasecmp(dot, ".png") == 0 || strcasecmp(dot, ".jpg") == 0 || strcasecmp(dot, ".jpeg") == 0;
}
