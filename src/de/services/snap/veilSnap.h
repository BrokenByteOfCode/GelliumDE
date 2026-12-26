#ifndef VEIL_SNAP_H
#define VEIL_SNAP_H

#include "state/veilStateFwd.h"

#include <stdbool.h>

typedef enum
{
	VEIL_SNAP_NONE = 0,
	VEIL_SNAP_LEFT,
	VEIL_SNAP_RIGHT,
	VEIL_SNAP_MAXIMIZE,
	VEIL_SNAP_TOP_LEFT,
	VEIL_SNAP_TOP_RIGHT,
	VEIL_SNAP_BOTTOM_LEFT,
	VEIL_SNAP_BOTTOM_RIGHT,
	VEIL_SNAP_CENTER
} VeilSnapZone;

void veilSnapInit(VeilState *state);
void veilSnapDestroy(VeilState *state);
void veilSnapApplyActive(VeilState *state, VeilSnapZone zone);
void veilSnapToggleMaxActive(VeilState *state);
void veilSnapDownActive(VeilState *state);
void veilSnapMoveMonitorActive(VeilState *state, int direction);
void veilSnapNudgeActive(VeilState *state, int dx, int dy);
bool veilSnapUpdateDrag(VeilState *state, double dt);
void veilSnapRenderPreview(VeilState *state);

#endif
