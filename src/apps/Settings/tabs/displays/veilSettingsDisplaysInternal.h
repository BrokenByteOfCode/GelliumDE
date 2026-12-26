#ifndef VEIL_SETTINGS_DISPLAYS_INTERNAL_H
#define VEIL_SETTINGS_DISPLAYS_INTERNAL_H

#include "services/display/veilDisplay.h"
#include "services/x11/veilX11.h"
#include "ui/veilUi.h"
#include "utils/veilAnim.h"

#define DISP_BODY_TOP 80.0
#define DISP_CANVAS_Y 0.0
#define DISP_CANVAS_H 168.0
#define DISP_CARD_Y 180.0
#define DISP_CARD_H 228.0
#define DISP_BAR_Y 420.0
#define DISP_BAR_H 394.0
#define DISP_TOTAL_H 826.0
#define DISP_DD_H 34.0
#define DISP_DD_ITEM_H 28.0
#define DISP_DD_MAX_VISIBLE 8

typedef enum
{
	DISP_MENU_NONE = 0,
	DISP_MENU_RES,
	DISP_MENU_RATE
} VeilDispMenuKind;

typedef struct
{
	VeilDispMenuKind openMenu;
	VeilDispMenuKind hoveredTrigger;
	int hoveredItem;
	int scroll;
	VeilSpring spring;
} VeilDispMenuState;

typedef struct
{
	VeilSpring centerX;
	VeilSpring centerY;
	VeilSpring zoom;
	bool initialized;
	bool panning;
	int hoveredOutput;
	int hoveredHudBtn;
	double panStartMouseX;
	double panStartMouseY;
	double panStartCamX;
	double panStartCamY;
	bool draggingMonitor;
	int dragOutputIdx;
	double dragStartMouseX;
	double dragStartMouseY;
	int dragStartPosX;
	int dragStartPosY;
} VeilDisplayCamera;

typedef enum
{
	DISP_DRAG_NONE = 0,
	DISP_DRAG_ENABLE,
	DISP_DRAG_ROT,
	DISP_DRAG_BAR_PLACE,
	DISP_DRAG_BAR_LOGO,
	DISP_DRAG_BAR_TOGGLE
} DispDragKind;

typedef struct
{
	VeilDisplayPlan plan;
	VeilDisplayCamera cam;
	VeilDispMenuState menu;
	VeilSmoothScroll scroll;
	DispDragKind dispDrag;
	int hoveredBtn;
	int hoveredBarToggle;
	int dragBarToggleIdx;
	double dragStartMouseX;
	double dragLastMouseX;
	double dragBaseVal;
	bool dragMoved;
	VeilSpring enableSpring;
	VeilSpring rotSpring;
	VeilSpring barPlaceSpring;
	VeilSpring barLogoSpring;
	VeilSpring barToggleSpring[4];
} VeilDispTabState;

VeilDispTabState *veilSettingsDisplaysState(void);
double veilSettingsDisplaysMaxScroll(double winH);
double veilSettingsDisplaysInnerWidth(double cw, double winH);
VeilDispMenuKind veilSettingsDisplaysHitTrigger(double cx, double innerW, double ly, double mx);
int veilSettingsDisplaysHitButton(double cx, double innerW, bool enabled, double ly, double mx);
int veilSettingsDisplaysHitBarToggle(double cx, double innerW, double ly, double mx);

void veilDisplayCameraInit(VeilDisplayCamera *cam);
void veilDisplayCameraFit(VeilDisplayCamera *cam, const VeilDisplayPlan *plan, double cw, double ch, bool immediate);
bool veilDisplayCameraUpdate(VeilDisplayCamera *cam, double dt, bool reducedMotion);
void veilDisplayCameraZoomAt(VeilDisplayCamera *cam, double cx, double cy, double cw, double ch, double mx, double my, int deltaSteps);
void veilDisplayCameraStepZoom(VeilDisplayCamera *cam, int deltaSteps, bool reducedMotion);
void veilDisplayCameraRender(VeilCanvas *c, const VeilTokens *t, const VeilDisplayPlan *plan, const VeilDisplayCamera *cam, double cx, double cy, double cw, double ch);
bool veilDisplayCameraMouseDown(VeilDisplayCamera *cam, VeilDisplayPlan *plan, double cx, double cy, double cw, double ch, double mx, double my, unsigned int button, bool reducedMotion);
bool veilDisplayCameraMouseMove(VeilDisplayCamera *cam, VeilDisplayPlan *plan, double cx, double cy, double cw, double ch, double mx, double my);
bool veilDisplayCameraMouseUp(VeilDisplayCamera *cam, VeilDisplayPlan *plan);
VeilCursorKind veilDisplayCameraCursorAt(const VeilDisplayPlan *plan, const VeilDisplayCamera *cam, double cx, double cy, double cw, double ch, double mx, double my);

void veilDispMenuInit(VeilDispMenuState *menu);
void veilDispMenuClose(VeilDispMenuState *menu);
void veilDispMenuOpen(VeilDispMenuState *menu, const VeilDisplayPlan *plan, VeilDispMenuKind kind, bool reducedMotion);
void veilDispMenuRender(VeilCanvas *c, const VeilTokens *t, const VeilDisplayPlan *plan, VeilDispMenuState *menu, double cx, double innerW, double winH, double pageScrollY);
bool veilDispMenuMouseDown(VeilDispMenuState *menu, VeilDisplayPlan *plan, double cx, double innerW, double winH, double pageScrollY, double mx, double my, bool reducedMotion);
bool veilDispMenuMouseMove(VeilDispMenuState *menu, const VeilDisplayPlan *plan, double cx, double innerW, double winH, double pageScrollY, double mx, double my);
bool veilDispMenuScroll(VeilDispMenuState *menu, const VeilDisplayPlan *plan, int deltaSteps);
bool veilDispMenuKey(VeilDispMenuState *menu, VeilDisplayPlan *plan, KeySym sym);
VeilCursorKind veilDispMenuCursorAt(VeilDispMenuState *menu, const VeilDisplayPlan *plan, double cx, double innerW, double winH, double pageScrollY, double mx, double my);

#endif
