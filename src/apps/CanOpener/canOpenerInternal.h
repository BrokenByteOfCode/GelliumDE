#ifndef CAN_OPENER_INTERNAL_H
#define CAN_OPENER_INTERNAL_H

#include "canOpenerCore.h"
#include "renderer/veilRenderer.h"
#include "services/x11/veilX11.h"
#include "state/veilStateFwd.h"
#include "ui/veilUi.h"
#include "utils/veilAnim.h"

#include <X11/Xlib.h>
#include <X11/extensions/sync.h>
#include <stdbool.h>

#define CO_DEFAULT_W 780
#define CO_DEFAULT_H 540
#define CO_MIN_W 320
#define CO_MIN_H 380
#define CO_HEADER_H 86.0
#define CO_FOOTER_H 64.0
#define CO_ROW_H 34.0

typedef enum
{
	CO_FOCUS_LIST = 0,
	CO_FOCUS_PATH,
	CO_FOCUS_NAME,
	CO_FOCUS_NEW_FOLDER
} CanOpenerFocus;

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
	bool accepted;
	CanOpenerModel model;
	VeilSmoothScroll scroll;
	VeilInput pathInput;
	VeilInput nameInput;
	VeilInput newFolderInput;
	bool newFolderOpen;
	CanOpenerFocus focus;
	int hoveredPlace;
	int hoveredRow;
	int hoveredBtn;
	int hoveredNewFolderBtn;
	bool hoveredFilter;
	bool hoveredHidden;
	bool hoveredUp;
	bool hoveredNavBtn;
	bool mobileShowPlaces;
	VeilSpring mobilePlacesSlide;
	VeilSpring hiddenSwitchAnim;
	VeilSpring newFolderSlide;
	bool backGestureActive;
	int backGestureEdge;
	double backGestureStartX;
	double backGestureStartY;
	double backGestureProgress;
	VeilCursorKind lastCursor;
	int lastClickIdx;
	double lastClickTime;
	VeilImage *previewImg;
	char previewPath[CAN_OPENER_PATH_MAX];
	char statusMessage[160];
	bool statusIsError;
	VeilUiMenu contextMenu;
	char contextTargetPath[CAN_OPENER_PATH_MAX];
	bool contextTargetIsDir;
	Time lastEventTime;
} CanOpenerApp;

typedef struct
{
	bool mobile;
	double sidebarW;
	double footerH;
	VeilRect navBtn;
	VeilRect upBtn;
	VeilRect pathRect;
	VeilRect newFolderBarRect;
	VeilRect newFolderInputRect;
	VeilRect newFolderOkBtn;
	VeilRect newFolderCancelBtn;
	VeilRect listRect;
	VeilRect previewRect;
	VeilRect hiddenRect;
	VeilRect nameRect;
	VeilRect filterBtn;
	VeilRect cancelBtn;
	VeilRect acceptBtn;
} CanOpenerLayout;

CanOpenerLayout canOpenerComputeLayout(const CanOpenerApp *app);
void canOpenerUpdatePreview(CanOpenerApp *app);
void canOpenerRender(VeilState *state, CanOpenerApp *app);
void canOpenerEnsureVisible(CanOpenerApp *app, int index, bool reducedMotion);
bool canOpenerCanAccept(const CanOpenerApp *app);
void canOpenerConfirm(CanOpenerApp *app);
void canOpenerSetStatus(CanOpenerApp *app, const char *msg, bool isError);

void canOpenerWindowInit(VeilState *state, CanOpenerApp *app);
void canOpenerWindowDestroy(VeilState *state, CanOpenerApp *app);
void canOpenerWindowHandleEvent(VeilState *state, CanOpenerApp *app, const XEvent *ev);
bool canOpenerWindowUpdate(VeilState *state, CanOpenerApp *app, double dt);
void canOpenerSyncInputs(VeilState *state, CanOpenerApp *app);
void canOpenerNavigateToDir(VeilState *state, CanOpenerApp *app, const char *path);
void canOpenerStartNewFolder(VeilState *state, CanOpenerApp *app);
void canOpenerCancelNewFolder(VeilState *state, CanOpenerApp *app);
void canOpenerConfirmNewFolder(VeilState *state, CanOpenerApp *app);
void canOpenerUpdateHoverAndCursor(VeilState *state, CanOpenerApp *app, double mx, double my);
void canOpenerHandleLeftClick(VeilState *state, CanOpenerApp *app, const XButtonEvent *bev, double mx, double my, double nowSec);
void canOpenerOpenContextMenuAt(VeilState *state, CanOpenerApp *app, double mx, double my, bool fromKeyboard);
void canOpenerOpenFilterMenu(VeilState *state, CanOpenerApp *app);
void canOpenerExecuteContextMenuAction(VeilState *state, CanOpenerApp *app, int actionId, Time evTime);
void canOpenerHandleKey(VeilState *state, CanOpenerApp *app, const XEvent *ev);

#endif
