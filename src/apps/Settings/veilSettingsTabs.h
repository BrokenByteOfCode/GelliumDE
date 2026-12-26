#ifndef VEIL_SETTINGS_TABS_H
#define VEIL_SETTINGS_TABS_H

#include "renderer/veilCanvas.h"
#include "services/x11/veilX11.h"
#include "state/veilStateFwd.h"
#include "ui/veilUi.h"
#include "utils/veilAnim.h"

#include <X11/Xlib.h>
#include <stdbool.h>

typedef enum
{
	VEIL_CS_FIELD_NONE = 0,
	VEIL_CS_FIELD_LABEL,
	VEIL_CS_FIELD_CMD,
	VEIL_CS_FIELD_KEY
} VeilCustomField;

typedef struct
{
	bool open;
	VeilCustomField activeField;
	VeilInput labelInput;
	VeilInput cmdInput;
	char binding[VEIL_BIND_MAX];
	char errorMessage[96];
} VeilCustomShortcutForm;

typedef struct
{
	VeilSpring sidebarTab;
	VeilSpring themeMode;
	VeilSpring reducedMotion;
	VeilSpring windowShadows;
	VeilSpring windowBlur;
	VeilSpring perfOverlay;
	VeilSpring renderMode;
	VeilSpring dockMagnify;
	VeilSpring dockSuperNumbers;
	VeilSpring dockVisibility;
	VeilSpring dockPlacement;
	VeilSpring switcherAllMonitors;
	VeilSpring switcherShowMinimized;
	VeilSpring dockAllMonitors;
	VeilSpring snapRoundedCorners;
	VeilSpring notifyPosition;
	VeilSpring wallpaperFit;
	VeilSpring mobileNavSlide;
	VeilSpring segPress;
	int pressedSegKind;
} VeilSettingsAnim;

void veilSettingsTabsInitCustomForm(const VeilState *state, VeilCustomShortcutForm *form);
VeilInput *veilSettingsTabsActiveCustomInput(VeilCustomShortcutForm *form);

void veilSettingsRenderAppearance(VeilCanvas *c, const VeilState *state, const VeilSettingsAnim *anim, double cx, double cw, double ch, double scrollY);
double veilSettingsAppearanceMaxScroll(double ch);
bool veilSettingsAppearanceClick(VeilState *state, double cx, double cw, double ch, double mx, double my, double scrollY);
bool veilSettingsAppearanceMouseMove(double cx, double cw, double ch, double mx, double my, double scrollY);
VeilCursorKind veilSettingsAppearanceCursorAt(const VeilState *state, double cx, double cw, double ch, double mx, double my, double scrollY);

void veilSettingsRenderDock(VeilCanvas *c, const VeilState *state, const VeilSettingsAnim *anim, double cx, double cw, double ch, double scrollY);
double veilSettingsDockMaxScroll(double ch);
bool veilSettingsDockClick(VeilState *state, double cx, double cw, double ch, double mx, double my, double scrollY);
bool veilSettingsDockMouseMove(double cx, double cw, double ch, double mx, double my, double scrollY);
VeilCursorKind veilSettingsDockCursorAt(const VeilState *state, double cx, double cw, double ch, double mx, double my, double scrollY);

void veilSettingsRenderWindows(VeilCanvas *c, const VeilState *state, const VeilSettingsAnim *anim, double cx, double cw, double ch, double scrollY);
double veilSettingsWindowsMaxScroll(double ch);
bool veilSettingsWindowsClick(VeilState *state, double cx, double cw, double ch, double mx, double my, double scrollY);
bool veilSettingsWindowsMouseMove(double cx, double cw, double ch, double mx, double my, double scrollY);
VeilCursorKind veilSettingsWindowsCursorAt(const VeilState *state, double cx, double cw, double ch, double mx, double my, double scrollY);

void veilSettingsRenderWallpaper(VeilCanvas *c, const VeilState *state, const VeilSettingsAnim *anim, double cx, double cw, int hoveredItem, bool pickerRunning, const char *errorMsg);
int veilSettingsWallpaperHoverAt(const VeilState *state, double cx, double cw, double mx, double my);
bool veilSettingsWallpaperClick(VeilState *state, double cx, double cw, double mx, double my);
VeilCursorKind veilSettingsWallpaperCursorAt(const VeilState *state, double cx, double cw, double mx, double my);
void veilSettingsWallpaperCleanup(void);
void veilSettingsLanguageRefresh(void);
void veilSettingsLanguageReset(void);
bool veilSettingsLanguageUpdate(const VeilState *state, double dt);
void veilSettingsRenderLanguage(VeilCanvas *c, const VeilState *state, double cx, double cw, double winH);
bool veilSettingsLanguageClick(VeilState *state, double cx, double cw, double winH, double mx, double my);
bool veilSettingsLanguageMouseMove(double cx, double cw, double winH, double mx, double my);
bool veilSettingsLanguageScroll(const VeilState *state, double winH, int deltaSteps);
VeilCursorKind veilSettingsLanguageCursorAt(double cx, double cw, double winH, double mx, double my);

void veilSettingsShortcutsReset(void);
void veilSettingsShortcutsOpenPopup(const VeilState *state);
bool veilSettingsShortcutsUpdate(const VeilState *state, double dt);
VeilInput *veilSettingsShortcutsSearchInput(void);
VeilRect veilSettingsShortcutsPopupRect(double cx, double cw, double ch);
void veilSettingsRenderShortcuts(VeilCanvas *c, const VeilState *state, double cx, double cw, double ch, int recordingIndex, double scrollY, VeilCustomShortcutForm *form);
bool veilSettingsShortcutsClick(VeilState *state, double cx, double cw, double ch, double mx, double my, bool shiftHeld, int *recordingIndex, VeilSmoothScroll *scroll, VeilCustomShortcutForm *form);
bool veilSettingsShortcutsMouseMove(const VeilState *state, double cx, double cw, double ch, double mx, double my, double scrollY, VeilCustomShortcutForm *form);
void veilSettingsShortcutsMouseUp(VeilCustomShortcutForm *form);
bool veilSettingsShortcutsScroll(const VeilState *state, double ch, int deltaSteps, VeilSmoothScroll *scroll);
bool veilSettingsShortcutsKey(VeilState *state, Window win, const XKeyEvent *ev, KeySym sym, int *recordingIndex, VeilCustomShortcutForm *form);

VeilCursorKind veilSettingsTabsCursorAt(const VeilState *state, int tab, double cx, double cw, double ch, double mx, double my, double scrollY, const VeilCustomShortcutForm *form);

#endif
