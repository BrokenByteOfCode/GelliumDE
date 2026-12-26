#ifndef FILE_MANAGER_INTERNAL_H
#define FILE_MANAGER_INTERNAL_H

#include "fileManagerAutocomplete.h"
#include "fileManagerCore.h"
#include "fileManagerInfo.h"
#include "handler.h"
#include "renderer/veilRenderer.h"
#include "services/x11/veilX11.h"
#include "state/veilStateFwd.h"
#include "ui/veilUi.h"
#include "utils/veilAnim.h"

#include <X11/Xlib.h>
#include <X11/extensions/sync.h>
#include <stdbool.h>

#define FM_DEFAULT_W 960
#define FM_DEFAULT_H 620
#define FM_MIN_W 360
#define FM_MIN_H 400
#define FM_ROW_H 34.0
#define FM_GRID_MIN_W 128.0
#define FM_GRID_H 116.0
#define FM_GRID_GAP 10.0
#define FM_FOOTER_H 36.0
#define FM_AC_ROW_H 30.0

typedef enum
{
	FM_FOCUS_LIST = 0,
	FM_FOCUS_PATH,
	FM_FOCUS_FILTER,
	FM_FOCUS_PROMPT
} FmFocus;

typedef enum
{
	FM_PROMPT_NONE = 0,
	FM_PROMPT_MKDIR,
	FM_PROMPT_RENAME,
	FM_PROMPT_DELETE
} FmPromptKind;

typedef enum
{
	FM_HOVER_NONE = 0,
	FM_HOVER_NAV,
	FM_HOVER_FAV,
	FM_HOVER_FILTER_BTN,
	FM_HOVER_SORT_NAME,
	FM_HOVER_SORT_SIZE,
	FM_HOVER_SORT_DATE,
	FM_HOVER_PROMPT_OK,
	FM_HOVER_PROMPT_CANCEL
} FmHoverControl;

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
	bool running;

	FmModel model;
	FmAutocomplete autocomplete;
	VeilSmoothScroll scroll;
	VeilInput pathInput;
	VeilInput filterInput;
	VeilInput promptInput;

	FmFocus focus;
	FmPromptKind promptKind;
	int deleteFocusBtn;
	char promptTargetPath[FM_PATH_MAX];
	bool filterVisible;
	bool mobileShowPlaces;

	VeilSpring mobilePlacesSlide;
	VeilSpring previewSlide;
	VeilSpring autocompleteSlide;
	VeilSpring promptSlide;
	VeilSpring filterSlide;
	VeilSpring viewModeAnim;
	VeilSpring dirTransition;

	FmHoverControl hoverControl;
	double hoverX;
	double hoverY;
	int hoveredPlace;
	int hoveredPlaceRemove;
	int hoveredRow;
	int hoveredAcRow;

	VeilCursorKind lastCursor;
	int lastClickIdx;
	double lastClickTime;

	VeilImage *previewImg;
	char previewPath[FM_PATH_MAX];
	char statusMessage[192];
	bool statusIsError;

	VeilUiMenu contextMenu;
	VeilUiRibbon ribbon;
	bool inspectorVisible;
	int hoveredInspectorAction;
	char contextTargetPath[FM_PATH_MAX];
	bool contextTargetIsDir;
	Time lastEventTime;
	bool needsRedraw;
	HandlerSession dragSession;
	HandlerPreview dragPreview;
	HandlerXdnd dragXdnd;
	int dragDeferredSelectIdx;
	int dropTargetRow;
	int dropTargetPlace;
	bool dropTargetListBg;
	struct
	{
		bool open;
		bool scanning;
		int hoveredBtn;
		int hoveredPermCell;
		uint32_t draftPermBits;
		bool permDirty;
		char permFeedback[128];
		bool permFeedbackError;
		FmItemInfo info;
		FmInfoScanSession session;
	} infoModal;
} FmApp;

typedef struct
{
	bool mobile;
	double ribbonH;
	bool showDateCol;
	bool showSizeCol;
	double sidebarW;
	double headerH;
	double footerH;
	int gridCols;
	double gridCellW;

	VeilRect navBtn;
	VeilRect pathRect;
	VeilRect favBtn;
	VeilRect filterBtn;

	VeilRect filterBarRect;
	VeilRect promptBarRect;
	VeilRect promptInputRect;
	VeilRect promptOkBtn;
	VeilRect promptCancelBtn;

	VeilRect listHeaderRect;
	VeilRect sortNameRect;
	VeilRect sortSizeRect;
	VeilRect sortDateRect;

	VeilRect listRect;
	VeilRect previewRect;
	VeilRect hiddenRect;
	VeilRect autocompleteRect;
} FmLayout;

FmLayout fmComputeLayout(const FmApp *app);
void fmUpdatePreview(FmApp *app);
void fmRender(VeilState *state, FmApp *app);
void fmRenderEntriesListAndGrid(VeilCanvas *c, const VeilTokens *t, const FmApp *app, const FmLayout *lay);
void fmRenderInspector(VeilCanvas *c, const VeilTokens *t, const FmApp *app, const FmLayout *lay);
void fmRenderAutocomplete(VeilCanvas *c, const VeilTokens *t, const FmApp *app, const FmLayout *lay);
void fmEnsureVisible(FmApp *app, int visibleIdx, bool reducedMotion);
double fmTotalContentHeight(const FmApp *app, const FmLayout *lay);
int fmHitTestEntry(const FmApp *app, const FmLayout *lay, double mx, double my);

void fmWindowInit(VeilState *state, FmApp *app);
void fmSetWindowIcon(Display *dpy, Window win, VeilColor accent);
void fmWindowDestroy(VeilState *state, FmApp *app);
void fmWindowHandleEvent(VeilState *state, FmApp *app, const XEvent *ev);
bool fmWindowUpdate(VeilState *state, FmApp *app, double dt);
void fmSyncInputs(VeilState *state, FmApp *app);
void fmNavigateToDir(VeilState *state, FmApp *app, const char *path, bool pushHistory);
void fmOpenFocusedOrEntry(VeilState *state, FmApp *app, int visibleIdx);
void fmStartPrompt(VeilState *state, FmApp *app, FmPromptKind kind);
void fmCancelPrompt(VeilState *state, FmApp *app);
void fmConfirmPrompt(VeilState *state, FmApp *app);
void fmUpdateHoverAndCursor(VeilState *state, FmApp *app, double mx, double my);
void fmHandleLeftClick(VeilState *state, FmApp *app, const XButtonEvent *bev, double mx, double my, double nowSec);
void fmHandleKey(VeilState *state, FmApp *app, const XEvent *ev);
void fmSetStatus(FmApp *app, const char *msg, bool isError);
void fmRequestRedraw(FmApp *app);
bool fmHasActiveTooltip(const FmApp *app);
void fmOpenContextMenuAt(VeilState *state, FmApp *app, double mx, double my, bool fromKeyboard);
void fmExecuteContextMenuAction(VeilState *state, FmApp *app, int actionId, Time evTime);
bool fmOpenTerminalInDir(const VeilState *state, const char *dirPath);

void fmInfoModalOpenForSelection(VeilState *state, FmApp *app);
void fmInfoModalOpenForPath(VeilState *state, FmApp *app, const char *path);
void fmInfoModalClose(FmApp *app);
bool fmInfoModalPoll(FmApp *app);
bool fmInfoModalUpdateHover(VeilState *state, FmApp *app, double mx, double my);
bool fmInfoModalHandleClick(VeilState *state, FmApp *app, double mx, double my, Time evTime);
bool fmInfoModalHandleKey(VeilState *state, FmApp *app, KeySym sym, Time evTime);
void fmRenderInfoModal(VeilCanvas *c, const VeilTokens *t, const FmApp *app, double w, double h);

void fmRibbonInit(FmApp *app);
void fmRibbonSync(const VeilState *state, FmApp *app);
void fmRibbonExecuteAction(VeilState *state, FmApp *app, int actionId, Time evTime);
int fmBuildInspectorActions(const FmApp *app, VeilUiInspectorAction *out, int maxCount);
void fmExecuteInspectorAction(VeilState *state, FmApp *app, int actionId, Time evTime);
void fmDragInit(VeilState *state, FmApp *app);
void fmDragDestroy(FmApp *app);
void fmDragArmFromEntry(FmApp *app, double mx, double my, double rootX, double rootY, int visibleIdx);
bool fmDragHandleMotion(VeilState *state, FmApp *app, const XMotionEvent *mev, double mx, double my);
bool fmDragHandleRelease(VeilState *state, FmApp *app, const XButtonEvent *bev);
bool fmDragHandleEvent(VeilState *state, FmApp *app, const XEvent *ev);
bool fmDragUpdate(VeilState *state, FmApp *app, double dt);
void fmDragCancel(VeilState *state, FmApp *app);

#endif
