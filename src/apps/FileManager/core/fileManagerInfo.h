#ifndef FILE_MANAGER_INFO_H
#define FILE_MANAGER_INFO_H

#include "fileManagerCore.h"

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct
{
	char name[FM_NAME_MAX];
	char fullPath[FM_PATH_MAX];
	char parentDir[FM_PATH_MAX];
	char linkTarget[FM_PATH_MAX];
	char ownerText[96];
	char permText[32];
	char modifiedText[32];
	bool isDir;
	bool isSymlink;
	bool isMulti;
	bool canEditPerms;
	int selectedCount;
	uint32_t mode;
	uint64_t totalBytes;
	uint64_t fileCount;
	uint64_t dirCount;
	uint64_t unreadableCount;
	bool scanPending;
	bool scanComplete;
} FmItemInfo;

typedef struct
{
	pthread_t thread;
	pthread_mutex_t mutex;
	bool mutexInit;
	bool threadActive;
	volatile bool cancel;
	bool dirty;
	FmItemInfo snapshot;
	char **paths;
	int pathCount;
} FmInfoScanSession;

bool fmInfoInspectSingle(const char *path, FmItemInfo *out);
void fmInfoRefreshPermText(FmItemInfo *info);
bool fmInfoApplyPermissions(const char *path, uint32_t permBits, char *errBuf, size_t errSize);
bool fmInfoScanPathsSync(
	const char *const *paths,
	int pathCount,
	volatile bool *cancelFlag,
	uint64_t *bytesOut,
	uint64_t *filesOut,
	uint64_t *dirsOut,
	uint64_t *unreadableOut
);
void fmInfoFormatExactBytes(uint64_t bytes, char *out, size_t outSize);

void fmInfoSessionInit(FmInfoScanSession *sess);
void fmInfoSessionStart(FmInfoScanSession *sess, const char *const *paths, int pathCount);
void fmInfoSessionStop(FmInfoScanSession *sess);
bool fmInfoSessionPoll(FmInfoScanSession *sess, FmItemInfo *out);

#endif
