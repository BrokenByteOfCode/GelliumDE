#ifndef VEIL_UI_FILE_BROWSER_H
#define VEIL_UI_FILE_BROWSER_H

#include "state/veilPlaces.h"
#include "ui/veilUiIcons.h"
#include "ui/veilUiPrimitives.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

typedef enum
{
	VEIL_FILE_KIND_DIR = 0,
	VEIL_FILE_KIND_IMAGE,
	VEIL_FILE_KIND_AUDIO,
	VEIL_FILE_KIND_VIDEO,
	VEIL_FILE_KIND_ARCHIVE,
	VEIL_FILE_KIND_CODE,
	VEIL_FILE_KIND_PDF,
	VEIL_FILE_KIND_TEXT,
	VEIL_FILE_KIND_EXEC,
	VEIL_FILE_KIND_GENERIC
} VeilUiFileKind;

typedef enum
{
	VEIL_PLACES_HIT_NONE = 0,
	VEIL_PLACES_HIT_NAV,
	VEIL_PLACES_HIT_PLACE,
	VEIL_PLACES_HIT_REMOVE,
	VEIL_PLACES_HIT_HIDDEN
} VeilUiPlacesHitKind;

typedef struct
{
	bool mobile;
	double topY;
	double sidebarW;
	double footerH;
	double slide;
	VeilRect navBtn;
	VeilRect hiddenRect;
	bool navHovered;
	bool hiddenHovered;
	bool showHidden;
	double hiddenSwitchVal;
	double hiddenSwitchVel;
	const VeilPlacesList *places;
	const char *currentDir;
	int hoveredPlace;
	int hoveredRemove;
	bool allowRemove;
} VeilUiPlacesRailView;

VeilUiFileKind veilUiDetectFileKind(const char *name, bool isDir, uint32_t mode);
void veilUiDrawFolderGlyph(VeilCanvas *c, double x, double y, double scale, VeilColor col);
void veilUiDrawFileGlyph(
	VeilCanvas *c,
	const VeilTokens *t,
	VeilUiFileKind kind,
	bool isSymlink,
	double x,
	double y,
	double scale,
	bool selected
);

void veilUiFormatFileSize(uint64_t bytes, bool isDir, char *outText, size_t outSize);
void veilUiFormatDate(time_t t, char *outText, size_t outSize);

void veilUiDrawPlacesRail(
	VeilCanvas *c,
	const VeilTokens *t,
	const VeilUiPlacesRailView *view,
	double winW,
	double winH
);

VeilUiPlacesHitKind veilUiPlacesRailHitTestOffset(
	double sidebarW,
	double footerH,
	double topY,
	bool mobile,
	bool mobileOpen,
	VeilRect navBtn,
	VeilRect hiddenRect,
	const VeilPlacesList *places,
	bool allowRemove,
	double mx,
	double my,
	int *outIndex
);

VeilUiPlacesHitKind veilUiPlacesRailHitTest(
	double sidebarW,
	double footerH,
	bool mobile,
	bool mobileOpen,
	VeilRect navBtn,
	VeilRect hiddenRect,
	const VeilPlacesList *places,
	bool allowRemove,
	double mx,
	double my,
	int *outIndex
);

void veilUiDrawEmptyListState(
	VeilCanvas *c,
	const VeilTokens *t,
	VeilRect listRect,
	const char *messageKey
);

void veilUiDrawFileRowFrame(
	VeilCanvas *c,
	const VeilTokens *t,
	VeilRect rowRect,
	bool selected,
	bool focused,
	bool hovered
);

void veilUiDrawPreviewPane(
	VeilCanvas *c,
	const VeilTokens *t,
	VeilRect pr,
	const VeilImage *img,
	const char *fileName,
	const char *meta1,
	const char *meta2,
	const char *meta3,
	VeilUiFileKind fallbackKind,
	bool isSymlink,
	double alpha
);

typedef struct
{
	int id;
	VeilIconKind icon;
	char tooltip[48];
	bool enabled;
	bool active;
	bool danger;
} VeilUiInspectorAction;

void veilUiDrawInspectorActions(
	VeilCanvas *c,
	const VeilTokens *t,
	VeilRect pr,
	const VeilUiInspectorAction *actions,
	int count,
	int hoveredIdx
);

int veilUiHitTestInspectorActions(
	VeilRect pr,
	const VeilUiInspectorAction *actions,
	int count,
	double mx,
	double my
);

#endif
