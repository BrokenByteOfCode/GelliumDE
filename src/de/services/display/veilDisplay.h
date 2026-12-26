#ifndef VEIL_DISPLAY_H
#define VEIL_DISPLAY_H

#include "state/veilStateFwd.h"
#include "state/veilConfig.h"

#include <stdbool.h>

#define VEIL_DISPLAY_MAX_OUTPUTS 8
#define VEIL_DISPLAY_MAX_MODES 32

typedef enum
{
	VEIL_ROT_NORMAL = 0,
	VEIL_ROT_LEFT = 1,
	VEIL_ROT_INVERTED = 2,
	VEIL_ROT_RIGHT = 3
} VeilDisplayRotation;

typedef struct
{
	int width;
	int height;
	double refreshHz;
} VeilDisplayMode;

typedef struct
{
	char name[VEIL_NAME_MAX];
	bool connected;
	bool enabled;
	bool isPrimary;
	int x;
	int y;
	int width;
	int height;
	double refreshHz;
	VeilDisplayRotation rotation;
	VeilDisplayMode modes[VEIL_DISPLAY_MAX_MODES];
	int modeCount;
	int selectedMode;
} VeilDisplayOutput;

typedef struct
{
	VeilDisplayOutput outputs[VEIL_DISPLAY_MAX_OUTPUTS];
	int outputCount;
	int selectedIndex;
	bool dirty;
	bool loaded;
	char statusMessage[128];
	bool statusIsError;
} VeilDisplayPlan;

void veilDisplayQuery(VeilState *state, VeilDisplayPlan *plan);
int veilDisplayActiveCount(const VeilDisplayPlan *plan);
void veilDisplayEffectiveSize(const VeilDisplayOutput *out, int *wOut, int *hOut);
bool veilDisplayToggleEnabled(VeilDisplayPlan *plan, int index);
void veilDisplaySetPrimary(VeilDisplayPlan *plan, int index);
void veilDisplaySetRotation(VeilDisplayPlan *plan, int index, VeilDisplayRotation rot);
int veilDisplayUniqueResolutions(const VeilDisplayOutput *out, int *modeIndicesOut, int maxCount, int *currentPosOut);
int veilDisplayRefreshRatesForCurrentRes(const VeilDisplayOutput *out, int *modeIndicesOut, int maxCount, int *currentPosOut);
void veilDisplaySelectMode(VeilDisplayPlan *plan, int index, int modeIndex);
void veilDisplayStepResolution(VeilDisplayPlan *plan, int index, int delta);
void veilDisplayStepRefreshRate(VeilDisplayPlan *plan, int index, int delta);
void veilDisplaySnapPosition(const VeilDisplayPlan *plan, int index, int rawX, int rawY, int *outX, int *outY);
void veilDisplayNormalizePositions(VeilDisplayPlan *plan);
bool veilDisplayIsValidOutputName(const char *name);
const char *veilDisplayRotationArg(VeilDisplayRotation rot);
const char *veilDisplayRotationLabel(VeilDisplayRotation rot);
bool veilDisplayApply(VeilState *state, VeilDisplayPlan *plan);

#endif
