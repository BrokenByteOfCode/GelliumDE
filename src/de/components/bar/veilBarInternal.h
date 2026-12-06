#ifndef VEIL_BAR_INTERNAL_H
#define VEIL_BAR_INTERNAL_H

#include "components/bar/veilBar.h"
#include "renderer/veilRenderer.h"
#include "utils/veilAnim.h"

#define BAR_FLOAT_MARGIN_X 10.0
#define BAR_FLOAT_MARGIN_Y 8

typedef enum
{
	BAR_HIT_NONE = 0,
	BAR_HIT_LOGO,
	BAR_HIT_SEARCH,
	BAR_HIT_KEYBOARD,
	BAR_HIT_NETWORK,
	BAR_HIT_VOLUME,
	BAR_HIT_CONTROL,
	BAR_HIT_NOTIFY,
	BAR_HIT_APP
} BarHitKind;

typedef struct
{
	BarHitKind kind;
	int index;
	Window windowId;
	double x;
	double y;
	double w;
	double h;
} BarHitBox;

typedef struct
{
	Window win;
	int monitorIndex;
	int targetX;
	int targetY;
	int width;
	int height;
	VeilRenderTarget *target;
	BarHitBox hits[32];
	int hitCount;
	int hoveredHit;
	double revealElapsed;
	bool revealing;
	int lastMoveY;
	unsigned long lastOpacityCard;
	bool hasBlurProp;
	int lastBlurX;
	int lastBlurY;
	int lastBlurW;
	int lastBlurH;
	int lastBlurR;
	VeilSpring dockSpring;
} BarInstance;

void veilBarRenderInstance(VeilState *state, BarInstance *bar, int barCount);

#endif
