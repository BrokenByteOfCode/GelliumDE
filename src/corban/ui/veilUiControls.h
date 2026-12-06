#ifndef VEIL_UI_CONTROLS_H
#define VEIL_UI_CONTROLS_H

#include "ui/veilUiIcons.h"
#include "ui/veilUiPrimitives.h"

#include <stdbool.h>

typedef enum
{
	VEIL_BTN_SECONDARY = 0,
	VEIL_BTN_PRIMARY,
	VEIL_BTN_DANGER,
	VEIL_BTN_SUBTLE
} VeilButtonVariant;

double veilUiRubberBand(double v, double lo, double hi);

void veilUiDrawButton(
	VeilCanvas *c,
	const VeilTokens *tokens,
	VeilRect rect,
	const char *label,
	VeilButtonVariant variant,
	bool hasIcon,
	VeilIconKind icon,
	bool hovered,
	bool disabled
);

void veilUiDrawIconButton(
	VeilCanvas *c,
	const VeilTokens *tokens,
	VeilRect rect,
	VeilIconKind icon,
	double iconSize,
	bool hovered,
	bool active,
	bool circular
);

void veilDrawToggleSwitch(VeilCanvas *c, const VeilTokens *tokens, double x, double y, double w, double h, bool active);
void veilDrawToggleSwitchSpring(VeilCanvas *c, const VeilTokens *tokens, double x, double y, double w, double h, double progress, double velocity);
void veilUiDrawToggleCard(
	VeilCanvas *c,
	const VeilTokens *tokens,
	VeilRect rect,
	const char *title,
	const char *subtitle,
	double progress,
	double velocity
);

void veilUiDrawTile(
	VeilCanvas *c,
	const VeilTokens *tokens,
	VeilRect rect,
	VeilIconKind icon,
	const char *title,
	const char *subtitle,
	bool active,
	bool hovered
);

void veilDrawSegmentedControl(
	VeilCanvas *c,
	const VeilTokens *tokens,
	double x,
	double y,
	double w,
	double h,
	const char **labels,
	int count,
	double animIndex,
	double velocity,
	bool disabled,
	bool insetSurface
);
void veilDrawSegmentedControlInteractive(
	VeilCanvas *c,
	const VeilTokens *tokens,
	double x,
	double y,
	double w,
	double h,
	const char **labels,
	int count,
	double animIndex,
	double velocity,
	bool disabled,
	bool insetSurface,
	double pressAmount
);
int veilUiSegmentedIndexFromX(double x, double w, int count, double mx);

void veilDrawSlider(VeilCanvas *c, const VeilTokens *tokens, double x, double y, double w, double h, double fraction);
double veilUiSliderFractionFromX(double x, double w, double mx);

void veilUiDrawStepper(
	VeilCanvas *c,
	const VeilTokens *tokens,
	double x,
	double y,
	double w,
	double h,
	const char *valueText,
	bool disabled
);
int veilUiStepperHitTest(double x, double y, double w, double h, double mx, double my);

void veilDrawDropdownButton(
	VeilCanvas *c,
	const VeilTokens *tokens,
	double x,
	double y,
	double w,
	double h,
	const char *selectedLabel,
	bool isOpen,
	bool isHovered,
	bool isDisabled
);
void veilDropdownComputeMenuRect(
	double triggerX,
	double triggerY,
	double triggerW,
	double triggerH,
	double itemH,
	int count,
	double boundsBottom,
	double *menuXOut,
	double *menuYOut,
	double *menuWOut,
	double *menuHOut
);
void veilDrawDropdownMenu(
	VeilCanvas *c,
	const VeilTokens *tokens,
	double menuX,
	double menuY,
	double menuW,
	double itemH,
	const char **labels,
	int count,
	int selectedIndex,
	int hoveredIndex,
	double openProgress
);
int veilDropdownHitTestItem(
	double menuX,
	double menuY,
	double menuW,
	double itemH,
	int count,
	double mx,
	double my
);

#endif
