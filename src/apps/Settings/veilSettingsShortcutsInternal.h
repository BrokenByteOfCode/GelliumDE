#ifndef VEIL_SETTINGS_SHORTCUTS_INTERNAL_H
#define VEIL_SETTINGS_SHORTCUTS_INTERNAL_H

#include "veilSettingsTabs.h"

#define VEIL_SC_MAX_ITEMS (VEIL_SHORTCUT_COUNT + VEIL_MAX_CUSTOM_SHORTCUTS + 8)

typedef enum
{
	VEIL_SC_ITEM_HEADER = 0,
	VEIL_SC_ITEM_SYS = 1,
	VEIL_SC_ITEM_CUSTOM = 2,
	VEIL_SC_ITEM_ADD_CUSTOM = 3,
	VEIL_SC_ITEM_CATEGORY = 4,
	VEIL_SC_ITEM_BACK = 5
} VeilShortcutItemKind;

typedef struct
{
	VeilShortcutItemKind kind;
	int index;
	const char *label;
	bool groupFirst;
	bool groupLast;
} VeilShortcutDisplayItem;

typedef struct
{
	int activeCategory;
	int hoveredRow;
	bool hoveredDel;
	int hoveredTopBtn;
	int hoveredModalBtn;
	bool hoveredClearKey;
	int hoveredFormBtn;
	VeilInput searchInput;
	bool searchInitialized;
	VeilSpring popupSpring;
	VeilSpring setModalSpring;
	bool springsInit;
	bool pendingCaptured;
	char pendingBinding[VEIL_BIND_MAX];
	char banner[128];
} VeilShortcutUiState;

VeilShortcutUiState *veilSettingsShortcutsState(void);
void veilSettingsShortcutsEnsureSearch(const VeilState *state);
VeilInput *veilSettingsShortcutsSearchInput(void);
void veilSettingsShortcutsSyncFormFocus(VeilCustomShortcutForm *form, double nowSec, bool reducedMotion);
int veilSettingsShortcutsBuildItems(const VeilConfig *cfg, int activeCategory, const char *query, VeilShortcutDisplayItem *out, int maxOut);
int veilSettingsShortcutsFindConflict(const VeilConfig *cfg, const char *binding, int selfRecIdx, char *conflictNameOut, int outSize);
VeilRect veilSettingsShortcutsPopupRect(double cx, double cw, double ch);
double veilSettingsShortcutsListTop(VeilRect popup);
double veilSettingsShortcutsViewHeight(VeilRect popup);
void veilSettingsShortcutsSaveCustomForm(VeilState *state, VeilCustomShortcutForm *form);
void veilSettingsShortcutsApplyRecording(VeilState *state, int *recordingIndex);

#endif
