#ifndef VEIL_SETTINGS_KEYBOARD_INTERNAL_H
#define VEIL_SETTINGS_KEYBOARD_INTERNAL_H

#include "veilSettingsKeyboard.h"
#include "veilSettingsKeyboardData.h"
#include "ui/veilUi.h"

typedef enum
{
	VEIL_KBD_MODAL_NONE = 0,
	VEIL_KBD_MODAL_ADD_SOURCE = 1,
	VEIL_KBD_MODAL_ALT_CHAR = 2,
	VEIL_KBD_MODAL_COMPOSE = 3
} VeilKeyboardModalKind;

typedef struct
{
	bool inShortcutsView;
	VeilSmoothScroll mainScroll;
	int menuRow;
	int hoveredMenuIdx;
	int dragRow;
	int dragTargetRow;
	double dragStartY;
	double dragCurY;
	int hoveredSourceRow;
	int hoveredSourceDots;
	bool hoveredAddRow;
	int hoveredSwitchOpt;
	int hoveredSpecialRow;
	bool hoveredShortcutsRow;
	VeilKeyboardModalKind modal;
	VeilKeyboardModalKind closingModal;
	VeilSpring modalSpring;
	VeilSpring menuSpring;
	VeilSpring drillSpring;
	VeilSpring switchSpring;
	bool springsInit;
	VeilInput searchInput;
	VeilSmoothScroll modalScroll;
	int drillLangIdx;
	int selectedVariantIdx;
	int hoveredModalItem;
	int hoveredModalBtn;
	bool hoveredModalBack;
	char status[96];
} VeilKeyboardUiState;

VeilKeyboardUiState *veilSettingsKeyboardUi(void);
void veilSettingsKeyboardSaveAndApply(VeilState *state);
void veilSettingsKeyboardSavePerWindow(VeilState *state, bool perWindow);
double veilSettingsKeyboardInputSourcesTop(void);
double veilSettingsKeyboardSwitchingCardTop(const VeilConfig *cfg);
double veilSettingsKeyboardSpecialCardTop(const VeilConfig *cfg);
double veilSettingsKeyboardShortcutsCardTop(const VeilConfig *cfg);
double veilSettingsKeyboardMaxMainScroll(const VeilState *state, double ch);
VeilRect veilSettingsKeyboardRowMenuRect(const VeilConfig *cfg, double cx, double cw, int row, double scrollY);
VeilRect veilSettingsKeyboardModalRect(double cx, double cw, double ch);
void veilSettingsKeyboardOpenModal(const VeilState *state, VeilKeyboardModalKind kind);
void veilSettingsKeyboardCloseModal(void);

bool veilSettingsKeyboardModalIsVisible(void);
void veilSettingsKeyboardModalRender(VeilCanvas *c, const VeilState *state, double cx, double cw, double ch);
bool veilSettingsKeyboardModalClick(VeilState *state, double cx, double cw, double ch, double mx, double my, bool shiftHeld);
bool veilSettingsKeyboardModalMouseMove(const VeilState *state, double cx, double cw, double ch, double mx, double my);
void veilSettingsKeyboardModalMouseUp(void);
bool veilSettingsKeyboardModalScroll(const VeilState *state, double ch, int deltaSteps);
bool veilSettingsKeyboardModalKey(VeilState *state, const XKeyEvent *ev, KeySym sym);
VeilCursorKind veilSettingsKeyboardModalCursorAt(const VeilState *state, double cx, double cw, double ch, double mx, double my);

#endif
