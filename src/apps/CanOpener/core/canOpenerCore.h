#ifndef CAN_OPENER_CORE_H
#define CAN_OPENER_CORE_H

#include "state/veilPlaces.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CAN_OPENER_PATH_MAX 4096
#define CAN_OPENER_NAME_MAX 256
#define CAN_OPENER_MAX_ENTRIES 4096
#define CAN_OPENER_MAX_FILTERS 16
#define CAN_OPENER_MAX_PATTERNS 32

typedef struct
{
	char label[96];
	char patterns[CAN_OPENER_MAX_PATTERNS][128];
	bool isMime[CAN_OPENER_MAX_PATTERNS];
	int patternCount;
} CanOpenerFilter;

typedef enum
{
	CAN_OPENER_MODE_OPEN = 0,
	CAN_OPENER_MODE_SAVE,
	CAN_OPENER_MODE_DIR
} CanOpenerMode;

typedef struct
{
	char name[CAN_OPENER_NAME_MAX];
	char fullPath[CAN_OPENER_PATH_MAX];
	bool isDir;
	bool isSymlink;
	bool isHidden;
	bool selected;
	uint64_t sizeBytes;
	uint32_t mode;
} CanOpenerEntry;

typedef struct
{
	char label[64];
	char path[CAN_OPENER_PATH_MAX];
} CanOpenerPlace;

typedef struct
{
	CanOpenerMode mode;
	bool multiple;
	bool showHidden;
	bool printUri;
	char title[128];
	char acceptLabel[64];
	char currentDir[CAN_OPENER_PATH_MAX];
	CanOpenerEntry *entries;
	int entryCount;
	int entryCap;
	int focusedIndex;
	CanOpenerPlace places[VEIL_PLACES_MAX];
	int placeCount;
	VeilPlacesList placesList;
	CanOpenerFilter filters[CAN_OPENER_MAX_FILTERS];
	int filterCount;
	int activeFilter;
} CanOpenerModel;

void canOpenerModelInit(CanOpenerModel *model, CanOpenerMode mode);
void canOpenerModelDestroy(CanOpenerModel *model);
void canOpenerModelBuildPlaces(CanOpenerModel *model);
bool canOpenerModelIsFavourite(const CanOpenerModel *model, const char *dirPath);
bool canOpenerModelToggleFavourite(CanOpenerModel *model, const char *dirPath);
bool canOpenerModelLoadDir(CanOpenerModel *model, const char *dirPath);
bool canOpenerModelGoParent(CanOpenerModel *model);
void canOpenerModelToggleSelect(CanOpenerModel *model, int index, bool multiMod);
void canOpenerModelSelectOnly(CanOpenerModel *model, int index);
int canOpenerModelSelectedCount(const CanOpenerModel *model);
bool canOpenerValidateSaveName(const char *name);
bool canOpenerCreateDir(const char *parentDir, const char *name, char *outPath, size_t outSize);
bool canOpenerBuildSavePath(const char *dirPath, const char *fileName, char *outPath, size_t outSize);
bool canOpenerFormatFileUri(const char *absPath, char *outUri, size_t outSize);
void canOpenerFormatSize(uint64_t bytes, bool isDir, char *outText, size_t outSize);
bool canOpenerModelAddFilterSpec(CanOpenerModel *model, const char *spec);
bool canOpenerModelSetActiveFilter(CanOpenerModel *model, int index);
bool canOpenerModelMatchesActiveFilter(const CanOpenerModel *model, const char *fileName);

#endif
