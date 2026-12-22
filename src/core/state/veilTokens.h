#ifndef VEIL_TOKENS_H
#define VEIL_TOKENS_H

#include "state/veilConfig.h"

typedef struct
{
	double r;
	double g;
	double b;
	double a;
} VeilColor;

typedef struct
{
	VeilColor barSurface;
	VeilColor dockSurface;
	VeilColor panelSurface;
	VeilColor cardSurface;
	VeilColor controlSurface;
	VeilColor hoverSurface;
	VeilColor border;
	VeilColor hairline;
	VeilColor titleActiveSurface;
	VeilColor titleInactiveSurface;
	VeilColor titleActiveBorder;
	VeilColor titleInactiveBorder;
	VeilColor titleButtonHover;
	VeilColor textPrimary;
	VeilColor textSecondary;
	VeilColor accent;
	VeilColor accentText;
	VeilColor danger;
	VeilColor success;
	VeilColor shadow;
	double radiusSmall;
	double radiusMedium;
	double radiusLarge;
	const char *fontFamily;
	const char *monoFamily;
} VeilTokens;

void veilTokensResolve(const VeilConfig *config, VeilTokens *tokens);
void veilTokensLerp(const VeilTokens *from, const VeilTokens *to, double t, VeilTokens *out);
bool veilTokensEqual(const VeilTokens *a, const VeilTokens *b);
bool veilTokensBeginTransition(
	const VeilConfig *config,
	const VeilTokens *current,
	VeilTokens *fromOut,
	VeilTokens *targetOut,
	VeilTokens *activeOut,
	double *progressOut,
	bool immediate
);
bool veilTokensStepTransition(
	const VeilTokens *from,
	const VeilTokens *target,
	VeilTokens *activeOut,
	double *progress,
	double dt,
	bool reducedMotion
);
VeilColor veilTokensAccentColor(VeilAccentId accentId);
const char *veilTokensAccentLabel(VeilAccentId accentId);

#endif
