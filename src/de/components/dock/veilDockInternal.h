#ifndef VEIL_DOCK_INTERNAL_H
#define VEIL_DOCK_INTERNAL_H

#include "components/dock/veilDock.h"
#include "state/veilStateDisplay.h"
#include "components/dock/veilDockItems.h"
#include "core/handlerPhysics.h"
#include "renderer/veilRenderer.h"
#include "services/x11/veilX11.h"
#include "utils/veilAnim.h"

typedef struct
{
	Window win;
	int monitorIndex;
	int winX;
	int winY;
	int winW;
	int winH;
	VeilRenderTarget *target;
	bool pointerInside;
	double localMouseX;
	double localMouseY;
	int hoveredIndex;
	int dragIndex;
	int dragTargetIndex;
	double dragStartX;
	double dragStartY;
	double dragCurX;
	double dragCurY;
	bool dragActive;
	bool dragOutside;
	HandlerDragPhysics dragPhysics;
	bool dropInviteActive;
	VeilSpring hideSpring;
	VeilSpring formSpring;
	VeilSpring dropInviteSpring;
	VeilSpring superHintSpring;
	double pillX;
	double pillY;
	double pillW;
	double pillH;
	double itemX[VEIL_DOCK_MAX_ITEMS];
	double itemY[VEIL_DOCK_MAX_ITEMS];
	double itemSize[VEIL_DOCK_MAX_ITEMS];
	double slotCenterX[VEIL_DOCK_MAX_ITEMS];
	VeilDockItem items[VEIL_DOCK_MAX_ITEMS];
	int itemCount;
	VeilSpring scaleSpring[VEIL_DOCK_MAX_ITEMS];
	VeilSpring bounceSpring[VEIL_DOCK_MAX_ITEMS];
	VeilSpring offsetXSpring[VEIL_DOCK_MAX_ITEMS];
	int lastShapeX;
	int lastShapeY;
	int lastShapeW;
	int lastShapeH;
	int lastBlurX;
	int lastBlurY;
	int lastBlurW;
	int lastBlurH;
	int lastBlurR;
	bool hasBlurProp;
	bool locatorWasHere;
	int locatorRaiseTicks;
	bool fullscreenSuppressed;
	bool inputShapeEmpty;
	Window lastRaisedActiveWin;
	VeilCursorKind lastCursor;
} DockInstance;

extern DockInstance gDocks[VEIL_MAX_MONITORS];
extern int gDockCount;

void veilDockRenderInstance(VeilState *state, DockInstance *dock);

#endif
