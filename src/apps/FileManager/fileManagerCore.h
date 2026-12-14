#ifndef FILE_MANAGER_CORE_H
#define FILE_MANAGER_CORE_H

#include "state/veilPlaces.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

#define FM_PATH_MAX 4096
#define FM_NAME_MAX 256
#define FM_MAX_ENTRIES 8192
#define FM_HISTORY_MAX 64
#define FM_CLIPBOARD_MAX 256

typedef enum
{
	FM_VIEW_LIST = 0,
	FM_VIEW_GRID
} FmViewMode;

typedef enum
{
	FM_SORT_NAME = 0,
	FM_SORT_SIZE,
	FM_SORT_MODIFIED,
	FM_SORT_TYPE
} FmSortField;

typedef enum
{
	FM_CLIP_NONE = 0,
	FM_CLIP_COPY,
	FM_CLIP_CUT
} FmClipboardOp;

typedef struct
{
	char name[FM_NAME_MAX];
	char fullPath[FM_PATH_MAX];
	bool isDir;
	bool isSymlink;
	bool isHidden;
	bool selected;
	uint64_t sizeBytes;
	time_t mtime;
	uint32_t mode;
} FmEntry;

typedef struct
{
	char currentDir[FM_PATH_MAX];
	char filterQuery[128];
	bool showHidden;
	FmViewMode viewMode;
	FmSortField sortField;
	bool sortAscending;

	FmEntry *entries;
	int entryCount;
	int entryCap;

	int *visibleIndices;
	int visibleCount;
	int visibleCap;
	int focusedVisibleIndex;
	int anchorVisibleIndex;

	VeilPlacesList places;

	char history[FM_HISTORY_MAX][FM_PATH_MAX];
	int historyCount;
	int historyIndex;

	FmClipboardOp clipboardOp;
	char clipboardPaths[FM_CLIPBOARD_MAX][FM_PATH_MAX];
	int clipboardCount;
} FmModel;

void fmModelInit(FmModel *model);
void fmModelDestroy(FmModel *model);
void fmModelReloadPlaces(FmModel *model);
bool fmModelIsFavourite(const FmModel *model, const char *dirPath);
bool fmModelToggleFavourite(FmModel *model, const char *dirPath, bool *outAdded);

bool fmModelLoadDir(FmModel *model, const char *dirPath, bool pushHistory);
bool fmModelRefresh(FmModel *model);
bool fmModelCanGoBack(const FmModel *model);
bool fmModelCanGoForward(const FmModel *model);
bool fmModelGoBack(FmModel *model);
bool fmModelGoForward(FmModel *model);
bool fmModelGoParent(FmModel *model);

void fmModelApplyFilterAndSort(FmModel *model);
void fmModelSelectOnly(FmModel *model, int visibleIdx);
void fmModelToggleSelect(FmModel *model, int visibleIdx, bool rangeMod, bool multiMod);
void fmModelSelectAll(FmModel *model);
void fmModelClearSelection(FmModel *model);
int fmModelSelectedCount(const FmModel *model);
uint64_t fmModelSelectedBytes(const FmModel *model);
const FmEntry *fmModelFocusedEntry(const FmModel *model);

bool fmValidateName(const char *name);
bool fmCreateDir(const char *parentDir, const char *name, char *outPath, size_t outSize);
bool fmRenameEntry(const char *oldPath, const char *newName, char *outPath, size_t outSize);
bool fmDeletePath(const char *path);
bool fmCopyOrMovePath(const char *srcPath, const char *dstDir, bool moveOp);
void fmClipboardSetFromSelection(FmModel *model, FmClipboardOp op);
int fmClipboardPasteToDir(FmModel *model, const char *targetDir, int *outFailed);
int fmClipboardPaste(FmModel *model, int *outFailed);
bool fmIsPathInClipboardCut(const FmModel *model, const char *fullPath);

void fmFormatPermissions(uint32_t mode, bool isDir, bool isSymlink, char *outText, size_t outSize);
void fmFormatDate(time_t t, char *outText, size_t outSize);
bool fmIsImageFile(const char *name);

#endif
