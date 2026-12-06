#ifndef VEIL_WM_SNAP_PREVIEW_H
#define VEIL_WM_SNAP_PREVIEW_H

#include "wm/comp/wmCompInternal.h"
#include "wm/wmState.h"

bool wmSnapPreviewComputeTargetRect(WmRect workArea, WmSnapZone zone, int gap, WmRect *outRect);
void wmSnapPreviewReset(WmSnapPreview *preview);
void wmSnapPreviewBegin(
	WmSnapPreview *preview,
	WmSnapZone zone,
	int monitorIndex,
	WmRect targetRect,
	WmRect dragRect,
	double nowSec,
	bool reducedMotion
);
void wmSnapPreviewDismiss(WmSnapPreview *preview, bool snapped, double nowSec, bool reducedMotion);
bool wmSnapPreviewAdvance(WmSnapPreview *preview, double nowSec, bool reducedMotion);

void wmSnapPreviewInit(WmState *state);
void wmSnapPreviewShutdown(WmState *state);
void wmSnapPreviewShow(WmState *state, WmSnapZone zone, int monitorIndex, WmRect workArea, WmRect dragRect);
void wmSnapPreviewHide(WmState *state, bool snapped);
bool wmSnapPreviewStep(WmState *state, double nowSec);
bool wmSnapPreviewIsAnimating(const WmState *state);
bool wmSnapPreviewFillDrawItem(const WmState *state, WmCompDrawItem *item);

#endif
