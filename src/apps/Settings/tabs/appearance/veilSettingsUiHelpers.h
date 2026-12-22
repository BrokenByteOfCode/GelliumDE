#ifndef VEIL_SETTINGS_UI_HELPERS_H
#define VEIL_SETTINGS_UI_HELPERS_H

#include "renderer/veilCanvas.h"
#include "state/veilTokens.h"
#include "ui/veilUi.h"

#include <stdbool.h>

void veilSettingsDrawPageHeader(
	VeilCanvas *c,
	const VeilTokens *t,
	double cx,
	double cw,
	const char *title,
	const char *subtitle,
	const char *resetLabel,
	bool resetHovered,
	VeilRect *resetRectOut
);

void veilSettingsDrawSectionCard(
	VeilCanvas *c,
	const VeilTokens *t,
	double x,
	double y,
	double w,
	double h,
	const char *sectionTitle
);

void veilSettingsDrawToggleRow(
	VeilCanvas *c,
	const VeilTokens *t,
	double x,
	double y,
	double w,
	double h,
	const char *title,
	const char *subtitle,
	double progress,
	double velocity,
	bool hovered,
	bool dividerBelow
);

void veilSettingsDrawSliderRow(
	VeilCanvas *c,
	const VeilTokens *t,
	double x,
	double y,
	double w,
	const char *title,
	const char *valueText,
	double fraction,
	bool disabled
);

#endif
