#ifndef VEIL_SETTINGS_ABOUT_H
#define VEIL_SETTINGS_ABOUT_H

#include "renderer/veilCanvas.h"
#include "services/x11/veilX11.h"
#include "state/veilStateFwd.h"

#include <stdbool.h>

void veilSettingsAboutReset(void);
bool veilSettingsAboutIsEnvironment(void);
bool veilSettingsAboutGoBack(void);
void veilSettingsAboutRender(VeilCanvas *c, const VeilState *state, double cx, double cw, double ch);
bool veilSettingsAboutWheel(int delta, double mx, double my);
bool veilSettingsAboutClick(double mx, double my);
bool veilSettingsAboutMouseMove(double mx, double my);
bool veilSettingsAboutKey(KeySym sym);
bool veilSettingsAboutUpdate(double dt, bool reducedMotion);
VeilCursorKind veilSettingsAboutCursorAt(double mx, double my);
void veilSettingsAboutDrawInfoRow(VeilCanvas *c, const VeilTokens *t, double x, double y, double w, const char *label, const char *value);
void veilSettingsAboutDrawProduct(VeilCanvas *c, const VeilTokens *t, double cx, double y);
void veilSettingsAboutDrawBuildCard(VeilCanvas *c, const VeilTokens *t, double cx, double cw, double y, double cardH);
int veilSettingsAboutLayoutText(
	VeilCanvas *c,
	const char *family,
	double size,
	bool bold,
	const char *text,
	double maxWidth,
	double x,
	double firstBaseline,
	double lineHeight,
	VeilColor color,
	int firstVisible,
	int visibleCount,
	bool draw
);

#endif
