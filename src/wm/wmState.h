#ifndef VEIL_WM_STATE_H
#define VEIL_WM_STATE_H

#include "renderer/veilRenderer.h"
#include "state/veilConfig.h"
#include "state/veilTokens.h"
#include "ui/veilUiRibbon.h"
#include "utils/veilAnim.h"

#include <X11/Xlib.h>
#include <X11/extensions/sync.h>
#include <stdbool.h>
#include <stdint.h>

#define WM_MAX_MONITORS 8
#define WM_MAX_CLIENTS 256
#define WM_TITLEBAR_H 30
#define WM_RIBBON_TITLEBAR_H 36
#define WM_BORDER_W 0
#define WM_EDGE_GRAB 6
#define WM_CORNER_GRAB 14

typedef struct WmComp WmComp;

typedef struct
{
	int x;
	int y;
	int w;
	int h;
} WmRect;

typedef struct
{
	char name[VEIL_NAME_MAX];
	int x;
	int y;
	int w;
	int h;
	bool isPrimary;
} WmMonitor;

typedef struct
{
	int left;
	int right;
	int top;
	int bottom;
	int leftStartY;
	int leftEndY;
	int rightStartY;
	int rightEndY;
	int topStartX;
	int topEndX;
	int bottomStartX;
	int bottomEndX;
} WmStrut;

typedef enum
{
	WM_SNAP_NONE = 0,
	WM_SNAP_LEFT,
	WM_SNAP_RIGHT,
	WM_SNAP_MAXIMIZE,
	WM_SNAP_TOP_LEFT,
	WM_SNAP_TOP_RIGHT,
	WM_SNAP_BOTTOM_LEFT,
	WM_SNAP_BOTTOM_RIGHT,
	WM_SNAP_CENTER
} WmSnapZone;

typedef enum
{
	WM_HIT_NONE = 0,
	WM_HIT_TITLEBAR,
	WM_HIT_BTN_MIN,
	WM_HIT_BTN_MAX,
	WM_HIT_BTN_CLOSE,
	WM_HIT_EDGE_TOPLEFT,
	WM_HIT_EDGE_TOP,
	WM_HIT_EDGE_TOPRIGHT,
	WM_HIT_EDGE_RIGHT,
	WM_HIT_EDGE_BOTTOMRIGHT,
	WM_HIT_EDGE_BOTTOM,
	WM_HIT_EDGE_BOTTOMLEFT,
	WM_HIT_EDGE_LEFT,
	WM_HIT_RIBBON_ITEM,
	WM_HIT_COUNT
} WmFrameHit;

typedef enum
{
	WM_DRAG_NONE = 0,
	WM_DRAG_MOVE,
	WM_DRAG_RESIZE
} WmDragMode;

typedef struct
{
	Window client;
	Window frame;
	Window titleWin;
	Visual *frameVisual;
	int frameDepth;
	VeilRenderTarget *titleTarget;
	int ignoreUnmap;
	int frameW;
	int frameH;
	int x;
	int y;
	int w;
	int h;
	WmRect savedRect;
	bool hasSavedRect;
	bool sticky;
	bool decorated;
	bool minimized;
	bool maximized;
	bool fullscreen;
	WmSnapZone snappedZone;
	bool above;
	bool skipTaskbar;
	bool isDock;
	bool isDesktop;
	bool isTransient;
	Window transientFor;
	bool hasStrut;
	WmStrut strut;
	int minW;
	int minH;
	int maxW;
	int maxH;
	int baseW;
	int baseH;
	int incW;
	int incH;
	bool supportsDelete;
	bool supportsTakeFocus;
	bool supportsSync;
	XSyncCounter syncCounter;
	uint32_t syncValueLo;
	int32_t syncValueHi;
	char title[256];
	WmFrameHit hoveredHit;
	double lastTitleClickSec;
	int inputGroup;
	bool hasRibbon;
	VeilUiRibbon ribbon;
} WmClient;

typedef struct
{
	Atom wmProtocols;
	Atom wmDeleteWindow;
	Atom wmTakeFocus;
	Atom wmState;
	Atom wmChangeState;
	Atom utf8String;
	Atom motifHints;
	Atom netSupported;
	Atom netSupportingWmCheck;
	Atom netWmName;
	Atom netClientList;
	Atom netClientListStacking;
	Atom netActiveWindow;
	Atom netNumberOfDesktops;
	Atom netCurrentDesktop;
	Atom netDesktopNames;
	Atom netWorkarea;
	Atom netWmDesktop;
	Atom netWmState;
	Atom netWmStateHidden;
	Atom netWmStateMaximizedHorz;
	Atom netWmStateMaximizedVert;
	Atom netWmStateFullscreen;
	Atom netWmStateAbove;
	Atom netWmStateSticky;
	Atom netWmStateSkipTaskbar;
	Atom netWmStateSkipPager;
	Atom netWmWindowType;
	Atom netWmWindowTypeDock;
	Atom netWmWindowTypeDesktop;
	Atom netWmWindowTypeDialog;
	Atom netWmWindowTypeSplash;
	Atom netWmWindowTypeNotification;
	Atom netWmWindowTypePopupMenu;
	Atom netWmWindowTypeUtility;
	Atom netWmStrut;
	Atom netWmStrutPartial;
	Atom netFrameExtents;
	Atom netCloseWindow;
	Atom netMoveresizeWindow;
	Atom netWmMoveresize;
	Atom netWmSyncRequest;
	Atom netWmSyncRequestCounter;
	Atom gelliumSavedRect;
	Atom gelliumRibbonSupported;
	Atom gelliumRibbonStrip;
	Atom gelliumRibbonEvent;
	Atom gelliumThemeSerial;
} WmAtoms;

typedef struct
{
	bool mapped;
	bool active;
	bool hasLastDrawnRect;
	WmRect lastDrawnRect;
	WmSnapZone zone;
	int monitorIndex;
	WmRect targetRect;
	double lastStepSec;
	VeilSpring x;
	VeilSpring y;
	VeilSpring w;
	VeilSpring h;
	VeilSpring alpha;
} WmSnapPreview;

typedef struct
{
	Display *display;
	int screen;
	Window root;
	Window checkWin;
	Visual *argbVisual;
	Colormap argbColormap;
	int argbDepth;
	int rootW;
	int rootH;
	int randrEventBase;
	int randrErrorBase;
	bool hasSync;
	int syncEventBase;
	int syncErrorBase;
	XSyncAlarm syncAlarm;
	bool syncPending;
	double syncSentSec;
	bool hasPendingResize;
	WmRect pendingResizeRect;

	VeilConfig config;
	VeilTokens tokens;
	VeilTokens themeFrom;
	VeilTokens themeTarget;
	double themeAnimProgress;
	VeilRenderer *renderer;
	WmComp *comp;
	WmAtoms atoms;

	WmMonitor monitors[WM_MAX_MONITORS];
	int monitorCount;
	int primaryMonitor;

	WmClient clients[WM_MAX_CLIENTS];
	int clientCount;
	Window activeClient;

	WmDragMode dragMode;
	Window dragClient;
	WmFrameHit dragEdge;
	int dragStartPtrX;
	int dragStartPtrY;
	WmRect dragStartRect;
	double lastResizeTickSec;
	WmSnapZone dragPreviewZone;
	int dragPreviewMon;
	Window previewWin;
	WmSnapPreview snapPreview;
	Window edgeWins[8];

	Cursor cursors[WM_HIT_COUNT];

	bool running;
	bool needsRestart;
	char executablePath[VEIL_PATH_MAX];

	bool layoutGestureActive;
	bool layoutGestureShown;
	double layoutGestureStartSec;
	KeyCode layoutSpaceCode;
	KeyCode layoutSuperCodes[4];
	int layoutSuperCount;
} WmState;

#endif
