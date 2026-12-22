#include "state/veilTokens.h"

#include <math.h>
#include <stddef.h>

static VeilColor rgba(int r, int g, int b, double a)
{
	VeilColor color;
	color.r = (double)r / 255.0;
	color.g = (double)g / 255.0;
	color.b = (double)b / 255.0;
	color.a = a;
	return color;
}

static double clampAlpha(double value, double minVal, double maxVal)
{
	if (value < minVal)
	{
		return minVal;
	}

	if (value > maxVal)
	{
		return maxVal;
	}

	return value;
}

static VeilColor withAlpha(VeilColor color, double alpha)
{
	VeilColor out = color;
	out.a = clampAlpha(alpha, 0.0, 1.0);
	return out;
}

static VeilColor mixColor(VeilColor a, VeilColor b, double ratio, double alpha)
{
	double t = clampAlpha(ratio, 0.0, 1.0);
	double inv = 1.0 - t;
	VeilColor color;
	color.r = a.r * inv + b.r * t;
	color.g = a.g * inv + b.g * t;
	color.b = a.b * inv + b.b * t;
	color.a = clampAlpha(alpha, 0.0, 1.0);
	return color;
}

VeilColor veilTokensAccentColor(VeilAccentId accentId)
{
	switch (accentId)
	{
		case VEIL_ACCENT_SLATE:
			return rgba(75, 96, 117, 1.0);
		case VEIL_ACCENT_TEAL:
			return rgba(15, 131, 114, 1.0);
		case VEIL_ACCENT_AMBER:
			return rgba(164, 86, 12, 1.0);
		case VEIL_ACCENT_CRIMSON:
			return rgba(194, 59, 59, 1.0);
		case VEIL_ACCENT_MINT:
			return rgba(31, 145, 107, 1.0);
		case VEIL_ACCENT_ROSE:
			return rgba(202, 76, 125, 1.0);
		case VEIL_ACCENT_VIOLET:
			return rgba(121, 94, 190, 1.0);
		case VEIL_ACCENT_OCEAN:
		default:
			return rgba(27, 102, 216, 1.0);
	}
}

const char *veilTokensAccentLabel(VeilAccentId accentId)
{
	switch (accentId)
	{
		case VEIL_ACCENT_SLATE:
			return "Slate";
		case VEIL_ACCENT_TEAL:
			return "Teal";
		case VEIL_ACCENT_AMBER:
			return "Amber";
		case VEIL_ACCENT_CRIMSON:
			return "Crimson";
		case VEIL_ACCENT_MINT:
			return "Mint";
		case VEIL_ACCENT_ROSE:
			return "Rose";
		case VEIL_ACCENT_VIOLET:
			return "Violet";
		case VEIL_ACCENT_OCEAN:
		default:
			return "Ocean";
	}
}

void veilTokensResolve(const VeilConfig *config, VeilTokens *tokens)
{
	double glass = clampAlpha(config->glassOpacity, 0.45, 0.98);
	double panelGlass = clampAlpha(glass + 0.12, 0.60, 0.98);
	VeilColor accent = veilTokensAccentColor(config->accentId);
	VeilColor white = rgba(255, 255, 255, 1.0);

	if (config->themeMode == VEIL_THEME_LIGHT)
	{
		VeilColor lightBase = rgba(244, 246, 249, 1.0);
		VeilColor lightCard = rgba(235, 238, 243, 1.0);
		VeilColor lightCtrl = rgba(224, 229, 236, 1.0);
		VeilColor darkInk = rgba(19, 25, 34, 1.0);

		tokens->barSurface = mixColor(lightBase, accent, 0.09, glass);
		tokens->dockSurface = mixColor(lightBase, accent, 0.11, glass);
		tokens->panelSurface = mixColor(lightBase, accent, 0.08, panelGlass);
		tokens->cardSurface = mixColor(lightCard, accent, 0.11, 0.92);
		tokens->controlSurface = mixColor(lightCtrl, accent, 0.15, 0.96);
		tokens->hoverSurface = withAlpha(accent, 0.15);
		tokens->border = mixColor(darkInk, accent, 0.55, 0.24);
		tokens->hairline = mixColor(white, accent, 0.14, 0.78);
		tokens->titleActiveSurface = mixColor(lightBase, accent, 0.26, 1.0);
		tokens->titleInactiveSurface = mixColor(lightCard, accent, 0.08, 1.0);
		tokens->titleActiveBorder = mixColor(lightCard, accent, 0.68, 1.0);
		tokens->titleInactiveBorder = mixColor(rgba(208, 214, 224, 1.0), accent, 0.16, 1.0);
		tokens->titleButtonHover = withAlpha(accent, 0.18);
		tokens->textPrimary = darkInk;
		tokens->textSecondary = mixColor(rgba(68, 82, 100, 1.0), accent, 0.16, 1.0);
		tokens->shadow = rgba(15, 23, 36, 0.18);
		tokens->danger = rgba(194, 59, 59, 1.0);
		tokens->success = rgba(18, 128, 86, 1.0);
	}
	else
	{
		VeilColor darkBar = rgba(18, 21, 27, 1.0);
		VeilColor darkDock = rgba(21, 25, 32, 1.0);
		VeilColor darkPanel = rgba(23, 27, 35, 1.0);
		VeilColor darkCard = rgba(33, 38, 48, 1.0);
		VeilColor darkCtrl = rgba(44, 51, 63, 1.0);

		tokens->barSurface = mixColor(darkBar, accent, 0.15, glass);
		tokens->dockSurface = mixColor(darkDock, accent, 0.17, glass);
		tokens->panelSurface = mixColor(darkPanel, accent, 0.14, panelGlass);
		tokens->cardSurface = mixColor(darkCard, accent, 0.18, 0.92);
		tokens->controlSurface = mixColor(darkCtrl, accent, 0.22, 0.95);
		tokens->hoverSurface = withAlpha(accent, 0.24);
		tokens->border = mixColor(white, accent, 0.62, 0.28);
		tokens->hairline = mixColor(white, accent, 0.32, 0.28);
		tokens->titleActiveSurface = mixColor(darkPanel, accent, 0.40, 1.0);
		tokens->titleInactiveSurface = mixColor(darkBar, accent, 0.12, 1.0);
		tokens->titleActiveBorder = mixColor(darkPanel, accent, 0.85, 1.0);
		tokens->titleInactiveBorder = mixColor(rgba(42, 48, 58, 1.0), accent, 0.20, 1.0);
		tokens->titleButtonHover = withAlpha(accent, 0.28);
		tokens->textPrimary = rgba(242, 245, 249, 1.0);
		tokens->textSecondary = mixColor(rgba(180, 192, 208, 1.0), accent, 0.14, 1.0);
		tokens->shadow = rgba(0, 0, 0, 0.42);
		tokens->danger = rgba(217, 79, 79, 1.0);
		tokens->success = rgba(45, 168, 122, 1.0);
	}

	double rScale = clampAlpha((double)config->windowCornerRadius / 12.0, 0.0, 20.0 / 12.0);
	tokens->accent = accent;
	tokens->accentText = white;
	tokens->radiusSmall = clampAlpha(8.0 * rScale, 0.0, 14.0);
	tokens->radiusMedium = clampAlpha(14.0 * rScale, 0.0, 22.0);
	tokens->radiusLarge = clampAlpha(20.0 * rScale, 0.0, 28.0);
	tokens->fontFamily = "sans-serif";
	tokens->monoFamily = "monospace";
}

void veilTokensLerp(const VeilTokens *from, const VeilTokens *to, double t, VeilTokens *out)
{
	double s = clampAlpha(t, 0.0, 1.0);
	out->barSurface = mixColor(from->barSurface, to->barSurface, s, from->barSurface.a + (to->barSurface.a - from->barSurface.a) * s);
	out->dockSurface = mixColor(from->dockSurface, to->dockSurface, s, from->dockSurface.a + (to->dockSurface.a - from->dockSurface.a) * s);
	out->panelSurface = mixColor(from->panelSurface, to->panelSurface, s, from->panelSurface.a + (to->panelSurface.a - from->panelSurface.a) * s);
	out->cardSurface = mixColor(from->cardSurface, to->cardSurface, s, from->cardSurface.a + (to->cardSurface.a - from->cardSurface.a) * s);
	out->controlSurface = mixColor(from->controlSurface, to->controlSurface, s, from->controlSurface.a + (to->controlSurface.a - from->controlSurface.a) * s);
	out->hoverSurface = mixColor(from->hoverSurface, to->hoverSurface, s, from->hoverSurface.a + (to->hoverSurface.a - from->hoverSurface.a) * s);
	out->border = mixColor(from->border, to->border, s, from->border.a + (to->border.a - from->border.a) * s);
	out->hairline = mixColor(from->hairline, to->hairline, s, from->hairline.a + (to->hairline.a - from->hairline.a) * s);
	out->titleActiveSurface = mixColor(from->titleActiveSurface, to->titleActiveSurface, s, from->titleActiveSurface.a + (to->titleActiveSurface.a - from->titleActiveSurface.a) * s);
	out->titleInactiveSurface = mixColor(from->titleInactiveSurface, to->titleInactiveSurface, s, from->titleInactiveSurface.a + (to->titleInactiveSurface.a - from->titleInactiveSurface.a) * s);
	out->titleActiveBorder = mixColor(from->titleActiveBorder, to->titleActiveBorder, s, from->titleActiveBorder.a + (to->titleActiveBorder.a - from->titleActiveBorder.a) * s);
	out->titleInactiveBorder = mixColor(from->titleInactiveBorder, to->titleInactiveBorder, s, from->titleInactiveBorder.a + (to->titleInactiveBorder.a - from->titleInactiveBorder.a) * s);
	out->titleButtonHover = mixColor(from->titleButtonHover, to->titleButtonHover, s, from->titleButtonHover.a + (to->titleButtonHover.a - from->titleButtonHover.a) * s);
	out->textPrimary = mixColor(from->textPrimary, to->textPrimary, s, from->textPrimary.a + (to->textPrimary.a - from->textPrimary.a) * s);
	out->textSecondary = mixColor(from->textSecondary, to->textSecondary, s, from->textSecondary.a + (to->textSecondary.a - from->textSecondary.a) * s);
	out->accent = mixColor(from->accent, to->accent, s, from->accent.a + (to->accent.a - from->accent.a) * s);
	out->accentText = mixColor(from->accentText, to->accentText, s, from->accentText.a + (to->accentText.a - from->accentText.a) * s);
	out->danger = mixColor(from->danger, to->danger, s, from->danger.a + (to->danger.a - from->danger.a) * s);
	out->success = mixColor(from->success, to->success, s, from->success.a + (to->success.a - from->success.a) * s);
	out->shadow = mixColor(from->shadow, to->shadow, s, from->shadow.a + (to->shadow.a - from->shadow.a) * s);
	out->radiusSmall = from->radiusSmall + (to->radiusSmall - from->radiusSmall) * s;
	out->radiusMedium = from->radiusMedium + (to->radiusMedium - from->radiusMedium) * s;
	out->radiusLarge = from->radiusLarge + (to->radiusLarge - from->radiusLarge) * s;
	out->fontFamily = to->fontFamily;
	out->monoFamily = to->monoFamily;
}

static bool colorNear(VeilColor a, VeilColor b)
{
	return fabs(a.r - b.r) <= 0.001 &&
		fabs(a.g - b.g) <= 0.001 &&
		fabs(a.b - b.b) <= 0.001 &&
		fabs(a.a - b.a) <= 0.001;
}

bool veilTokensEqual(const VeilTokens *a, const VeilTokens *b)
{
	if (a == NULL || b == NULL)
	{
		return false;
	}
	return colorNear(a->barSurface, b->barSurface) &&
		colorNear(a->panelSurface, b->panelSurface) &&
		colorNear(a->cardSurface, b->cardSurface) &&
		colorNear(a->accent, b->accent) &&
		colorNear(a->textPrimary, b->textPrimary) &&
		colorNear(a->titleActiveSurface, b->titleActiveSurface) &&
		fabs(a->radiusSmall - b->radiusSmall) <= 0.01 &&
		fabs(a->radiusMedium - b->radiusMedium) <= 0.01 &&
		fabs(a->radiusLarge - b->radiusLarge) <= 0.01;
}

bool veilTokensBeginTransition(
	const VeilConfig *config,
	const VeilTokens *current,
	VeilTokens *fromOut,
	VeilTokens *targetOut,
	VeilTokens *activeOut,
	double *progressOut,
	bool immediate
)
{
	if (config == NULL || current == NULL || fromOut == NULL || targetOut == NULL || activeOut == NULL || progressOut == NULL)
	{
		return false;
	}
	VeilTokens nextTarget;
	veilTokensResolve(config, &nextTarget);
	if (*progressOut >= 1.0 && veilTokensEqual(&nextTarget, targetOut) && veilTokensEqual(&nextTarget, activeOut))
	{
		return false;
	}
	if (*progressOut < 1.0 && veilTokensEqual(&nextTarget, targetOut))
	{
		if (immediate || config->reducedMotion)
		{
			*fromOut = nextTarget;
			*activeOut = nextTarget;
			*progressOut = 1.0;
			return true;
		}
		return false;
	}
	*fromOut = *current;
	*targetOut = nextTarget;
	if (immediate || config->reducedMotion)
	{
		*fromOut = nextTarget;
		*activeOut = nextTarget;
		*progressOut = 1.0;
	}
	else
	{
		*progressOut = 0.0;
	}
	return true;
}

bool veilTokensStepTransition(
	const VeilTokens *from,
	const VeilTokens *target,
	VeilTokens *activeOut,
	double *progress,
	double dt,
	bool reducedMotion
)
{
	if (from == NULL || target == NULL || activeOut == NULL || progress == NULL || *progress >= 1.0)
	{
		return false;
	}
	if (reducedMotion)
	{
		*progress = 1.0;
		*activeOut = *target;
		return true;
	}
	*progress += dt / 0.28;
	if (*progress >= 1.0)
	{
		*progress = 1.0;
		*activeOut = *target;
		return true;
	}
	double inv = 1.0 - *progress;
	double eased = 1.0 - inv * inv * inv;
	veilTokensLerp(from, target, eased, activeOut);
	return true;
}
