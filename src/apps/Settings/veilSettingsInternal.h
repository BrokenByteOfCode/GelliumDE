#ifndef VEIL_SETTINGS_INTERNAL_H
#define VEIL_SETTINGS_INTERNAL_H

#include "veilSettings.h"
#include "veilSettingsTabs.h"
#include "renderer/veilRenderer.h"
#include "ui/veilUi.h"
#include "utils/veilAnim.h"

#include <X11/Xlib.h>
#include <X11/extensions/sync.h>
#include <stdbool.h>

#define SET_DEFAULT_W 900
#define SET_DEFAULT_H 640
#define SET_MIN_W 320
#define SET_MIN_H 380

typedef enum
{
	TAB_APPEARANCE = 0,
	TAB_DOCK = 1,
	TAB_DISPLAYS = 2,
	TAB_WALLPAPER = 3,
	TAB_SHORTCUTS = 4,
	TAB_WINDOWS = 5,
	TAB_POWER = 6,
	TAB_SOUND = 7,
	TAB_NETWORK = 8,
	TAB_LANGUAGE = 9,
	TAB_ABOUT = 10
} SettingsTab;

#define SETTINGS_TAB_COUNT 11

typedef enum
{
	DRAG_NONE = 0,
	DRAG_OPACITY,
	DRAG_CORNER_RADIUS,
	DRAG_MAG_SCALE,
	DRAG_ICON_SIZE,
	DRAG_SNAP_GAP,
	DRAG_NOTIFY_TIMEOUT,
	DRAG_BAR_HEIGHT,
	DRAG_BRIGHTNESS,
	DRAG_SEG_THEME,
	DRAG_SEG_RENDERER,
	DRAG_SEG_DOCK_VIS,
	DRAG_SEG_DOCK_PLACE,
	DRAG_SEG_SW_MON,
	DRAG_SEG_DOCK_MON,
	DRAG_SEG_WALLPAPER_FIT,
	DRAG_SEG_NOTIFY_POS,
	DRAG_TOGGLE_REDUCED,
	DRAG_TOGGLE_SHADOWS,
	DRAG_TOGGLE_BLUR,
	DRAG_TOGGLE_PERF_OVERLAY,
	DRAG_TOGGLE_DOCK_MAG,
	DRAG_TOGGLE_DOCK_SUPER_NUMBERS,
	DRAG_TOGGLE_SW_MIN,
	DRAG_TOGGLE_SNAP_ROUND
} SettingsDrag;

typedef struct
{
	Window win;
	Atom wmDelete;
	Atom wmSyncRequest;
	XSyncCounter syncCounter;
	bool hasSync;
	bool pendingSync;
	XSyncValue pendingSyncVal;
	VeilRenderTarget *target;
	int winW;
	int winH;
	bool open;
	SettingsTab tab;
	SettingsDrag drag;
	int recordingShortcut;
	VeilSmoothScroll shortcutScroll;
	VeilSmoothScroll pageScroll;
	double dragStartX;
	double dragLastX;
	double dragBaseVal;
	bool dragMoved;
	VeilCustomShortcutForm customForm;
	VeilCursorKind lastCursor;
	int hoveredSidebarTab;
	int hoveredWallpaperItem;
	bool mobileShowNav;
	bool hoveredMobileNavBtn;
	bool backGestureActive;
	int backGestureEdge;
	double backGestureStartX;
	double backGestureStartY;
	double backGestureProgress;
	VeilTokens themeFrom;
	VeilTokens themeTarget;
	double themeAnimProgress;
	VeilSettingsAnim anim;
} VeilSettingsRuntime;

VeilSettingsRuntime *veilSettingsRuntime(void);
bool veilSettingsIsMobileLayout(void);
bool veilSettingsCanNavigateBack(void);
bool veilSettingsNavigateBack(VeilState *state);
double veilSettingsSidebarWidth(void);
VeilRect veilSettingsMobileNavBtnRect(void);
double veilSettingsContentOffsetY(void);
double veilSettingsContentHeight(void);
double veilSettingsSidebarTabY(int tabIndex, int winH);
void veilSettingsComputeContentArea(double *cxOut, double *cwOut);
void veilSettingsUpdateCursor(VeilState *state, double mx, double my);
void veilSettingsLaunchWallpaperPicker(const VeilState *state);
bool veilSettingsPollWallpaperPicker(VeilState *state);
void veilSettingsCleanupWallpaperPicker(void);
bool veilSettingsIsWallpaperPickerRunning(void);
const char *veilSettingsWallpaperPickerError(void);
bool veilSettingsHandleKeyPress(VeilState *state, const XEvent *ev);
void veilSettingsHandleContentClick(VeilState *state, double mx, double my, bool shiftHeld);
bool veilSettingsSaveConfig(VeilState *state, const char *context);
bool veilSettingsSendIpc(const char *cmd);

void veilSettingsSyncAnimImmediate(const VeilState *state);
void veilSettingsAnimateTokensTo(VeilState *state, bool immediate);
void veilSettingsSetWindowIcon(Display *dpy, Window win, VeilColor accent);
void veilSettingsBeginControlDrag(SettingsDrag kind, double mx);
void veilSettingsApplyDrag(VeilState *state, double mx);
void veilSettingsFinishDrag(VeilState *state, double mx);
bool veilSettingsUpdateSprings(const VeilState *state, double dt);

#endif
