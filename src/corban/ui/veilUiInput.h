#ifndef VEIL_UI_INPUT_H
#define VEIL_UI_INPUT_H

#include "ui/veilUiIcons.h"
#include "ui/veilUiPrimitives.h"
#include "utils/veilAnim.h"

#include <stdbool.h>
#include <stdint.h>

#define VEIL_INPUT_MAX 512

typedef enum
{
	VEIL_INPUT_STYLE_HERO = 0,
	VEIL_INPUT_STYLE_FIELD
} VeilInputStyle;

typedef enum
{
	VEIL_INPUT_MOD_SHIFT = 1 << 0,
	VEIL_INPUT_MOD_CTRL = 1 << 1,
	VEIL_INPUT_MOD_ALT = 1 << 2
} VeilInputModMask;

typedef enum
{
	VEIL_INPUT_KEY_CHAR = 0,
	VEIL_INPUT_KEY_LEFT,
	VEIL_INPUT_KEY_RIGHT,
	VEIL_INPUT_KEY_HOME,
	VEIL_INPUT_KEY_END,
	VEIL_INPUT_KEY_BACKSPACE,
	VEIL_INPUT_KEY_DELETE,
	VEIL_INPUT_KEY_INSERT,
	VEIL_INPUT_KEY_RETURN,
	VEIL_INPUT_KEY_ESCAPE,
	VEIL_INPUT_KEY_A,
	VEIL_INPUT_KEY_C,
	VEIL_INPUT_KEY_X,
	VEIL_INPUT_KEY_V,
	VEIL_INPUT_KEY_U,
	VEIL_INPUT_KEY_K
} VeilInputKey;

typedef enum
{
	VEIL_INPUT_ANIM_NONE = 0,
	VEIL_INPUT_ANIM_CARET = 1 << 0,
	VEIL_INPUT_ANIM_SCROLL = 1 << 1,
	VEIL_INPUT_ANIM_PULSE = 1 << 2,
	VEIL_INPUT_ANIM_ERROR_SHAKE = 1 << 3,
	VEIL_INPUT_ANIM_ALL = VEIL_INPUT_ANIM_CARET | VEIL_INPUT_ANIM_SCROLL | VEIL_INPUT_ANIM_PULSE | VEIL_INPUT_ANIM_ERROR_SHAKE
} VeilInputAnimFlags;

typedef enum
{
	VEIL_INPUT_ACTION_NONE = 0,
	VEIL_INPUT_ACTION_CHANGED,
	VEIL_INPUT_ACTION_COPY,
	VEIL_INPUT_ACTION_CUT,
	VEIL_INPUT_ACTION_PASTE,
	VEIL_INPUT_ACTION_SUBMIT,
	VEIL_INPUT_ACTION_CANCEL
} VeilInputAction;

typedef struct
{
	char text[VEIL_INPUT_MAX];
	int length;
	int maxLength;
	int cursor;
	int selAnchor;
	double scrollX;

	VeilInputStyle style;
	unsigned int animFlags;
	char maskChar;
	bool monospace;
	bool insetSurface;
	bool showClearButton;
	bool hasLeadingIcon;
	VeilIconKind leadingIcon;
	double fontSize;
	char placeholder[128];
	char badgeText[32];

	bool focused;
	bool hovered;
	bool clearHovered;
	bool dragging;
	bool caretVisible;
	bool caretSpringReady;
	double caretAlpha;
	double editPulse;
	double errorFlash;
	double lastEditSec;
	double lastClickSec;
	int lastClickPos;
	int clickCount;
	VeilSpring focusSpring;
	VeilSpring caretXSpring;
	VeilSpring scrollSpring;
	VeilSpring shakeSpring;

	VeilFont *font;
	const char *fontFamily;
	double lastWidth;
} VeilInput;

void veilInputInit(VeilInput *in, VeilInputStyle style, const char *placeholder);
void veilInputSetFont(VeilInput *in, VeilFont *font, const char *fontFamily);
void veilInputSetBounds(VeilInput *in, VeilRect rect);
void veilInputSetText(VeilInput *in, const char *text);
void veilInputSetPlaceholder(VeilInput *in, const char *placeholder);
void veilInputSetBadge(VeilInput *in, const char *badgeText);
void veilInputSetLeadingIcon(VeilInput *in, bool enabled, VeilIconKind icon);
void veilInputSetAnimFlags(VeilInput *in, unsigned int flags);
void veilInputSetMaskChar(VeilInput *in, char maskChar);
void veilInputTriggerPulse(VeilInput *in, double strength);
void veilInputTriggerShake(VeilInput *in, double amplitude);
void veilInputSetFocus(VeilInput *in, bool focused, double nowSec, bool reducedMotion);
void veilInputClear(VeilInput *in, double nowSec);
void veilInputSelectAll(VeilInput *in, double nowSec);

bool veilInputHasSelection(const VeilInput *in);
void veilInputSelectionRange(const VeilInput *in, int *startOut, int *endOut);
int veilInputCopySelection(const VeilInput *in, char *outBuf, int cap);
bool veilInputCutSelection(VeilInput *in, char *outBuf, int cap, double nowSec);
bool veilInputInsertText(VeilInput *in, const char *utf8, int byteLen, double nowSec);
bool veilInputBackspace(VeilInput *in, bool byWord, double nowSec);
bool veilInputDelete(VeilInput *in, bool byWord, double nowSec);
void veilInputMoveCursor(VeilInput *in, int targetPos, bool extendSelection, double nowSec);

VeilInputAction veilInputHandleKey(
	VeilInput *in,
	VeilInputKey key,
	unsigned int mods,
	const char *utf8,
	int utf8Len,
	double nowSec
);

bool veilInputHitTestClear(const VeilInput *in, VeilRect rect, double mx, double my);
bool veilInputMouseDown(VeilInput *in, VeilRect rect, double mx, double my, bool shiftHeld, double nowSec, bool reducedMotion, bool *clearedOut);
bool veilInputMouseMove(VeilInput *in, VeilRect rect, double mx, double my);
void veilInputMouseUp(VeilInput *in);
int veilInputCursorKindAt(const VeilInput *in, VeilRect rect, double mx, double my);

bool veilInputUpdate(VeilInput *in, double dt, bool reducedMotion, double nowSec);
void veilInputRender(VeilCanvas *c, const VeilTokens *tokens, const VeilInput *in, VeilRect rect);

#endif
