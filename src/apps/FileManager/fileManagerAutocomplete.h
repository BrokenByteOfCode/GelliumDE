#ifndef FILE_MANAGER_AUTOCOMPLETE_H
#define FILE_MANAGER_AUTOCOMPLETE_H

#include "fileManagerCore.h"

#include <stdbool.h>
#include <stddef.h>

#define FM_AUTOCOMPLETE_MAX 12

typedef struct
{
	char label[FM_NAME_MAX];
	char fullPath[FM_PATH_MAX];
	bool isDir;
} FmAutocompleteItem;

typedef struct
{
	FmAutocompleteItem items[FM_AUTOCOMPLETE_MAX];
	int count;
	int selectedIndex;
	bool open;
	char lastQuery[FM_PATH_MAX];
	char commonCompletion[FM_PATH_MAX];
} FmAutocomplete;

void fmAutocompleteInit(FmAutocomplete *ac);
void fmAutocompleteClose(FmAutocomplete *ac);
void fmAutocompleteUpdate(FmAutocomplete *ac, const char *inputText, bool showHidden);
void fmAutocompleteMoveSelection(FmAutocomplete *ac, int delta);
bool fmAutocompleteApplySelection(const FmAutocomplete *ac, char *outPath, size_t outSize, bool *outIsDir);
bool fmAutocompleteApplyCommon(const FmAutocomplete *ac, const char *currentInput, char *outPath, size_t outSize);

#endif
