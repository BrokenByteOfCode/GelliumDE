#ifndef VEIL_UI_MENU_H
#define VEIL_UI_MENU_H

#include "ui/veilUiIcons.h"
#include "ui/veilUiPrimitives.h"
#include "utils/veilAnim.h"

#include <stdbool.h>

#define VEIL_UI_MENU_MAX_ITEMS 24

typedef enum
{
	VEIL_MENU_STYLE_DEFAULT = 0,
	VEIL_MENU_STYLE_ACCENT,
	VEIL_MENU_STYLE_DANGER
} VeilUiMenuItemStyle;

typedef enum
{
	VEIL_MENU_KEY_UP = 0,
	VEIL_MENU_KEY_DOWN,
	VEIL_MENU_KEY_HOME,
	VEIL_MENU_KEY_END,
	VEIL_MENU_KEY_ENTER,
	VEIL_MENU_KEY_ESCAPE
} VeilUiMenuKey;

typedef enum
{
	VEIL_MENU_MOUSE_NONE = 0,
	VEIL_MENU_MOUSE_ACTIVATED,
	VEIL_MENU_MOUSE_INSIDE,
	VEIL_MENU_MOUSE_OUTSIDE_DISMISSED
} VeilUiMenuMouseResult;

typedef struct
{
	int id;
	char label[96];
	char shortcut[32];
	bool enabled;
	bool separator;
	bool checked;
	bool hasIcon;
	VeilIconKind icon;
	VeilUiMenuItemStyle style;
} VeilUiMenuItem;

typedef struct
{
	bool open;
	VeilUiMenuItem items[VEIL_UI_MENU_MAX_ITEMS];
	int itemCount;
	int hoveredIndex;
	double x;
	double y;
	double w;
	double h;
	VeilSpring openAnim;
} VeilUiMenu;

void veilUiMenuInit(VeilUiMenu *menu);
void veilUiMenuClear(VeilUiMenu *menu);
bool veilUiMenuAddItem(
	VeilUiMenu *menu,
	int id,
	const char *label,
	const char *shortcut,
	bool enabled,
	VeilUiMenuItemStyle style
);
bool veilUiMenuAddItemWithIcon(
	VeilUiMenu *menu,
	int id,
	const char *label,
	const char *shortcut,
	VeilIconKind icon,
	bool hasIcon,
	bool enabled,
	bool checked,
	VeilUiMenuItemStyle style
);
bool veilUiMenuAddSeparator(VeilUiMenu *menu);

void veilUiMenuOpen(
	VeilUiMenu *menu,
	VeilCanvas *c,
	const VeilTokens *tokens,
	double anchorX,
	double anchorY,
	double boundsW,
	double boundsH,
	bool reducedMotion
);
void veilUiMenuClose(VeilUiMenu *menu, bool reducedMotion);
bool veilUiMenuUpdate(VeilUiMenu *menu, double dt, bool reducedMotion);

VeilRect veilUiMenuRect(const VeilUiMenu *menu);
bool veilUiMenuContains(const VeilUiMenu *menu, double mx, double my);
int veilUiMenuHitTest(const VeilUiMenu *menu, double mx, double my);
bool veilUiMenuMoveHover(VeilUiMenu *menu, double mx, double my);
VeilUiMenuMouseResult veilUiMenuHandleMouseDown(
	VeilUiMenu *menu,
	double mx,
	double my,
	bool reducedMotion,
	int *outActionId
);
bool veilUiMenuHandleKey(
	VeilUiMenu *menu,
	VeilUiMenuKey key,
	bool reducedMotion,
	int *outActionId
);
void veilUiMenuRender(VeilCanvas *c, const VeilTokens *tokens, const VeilUiMenu *menu);

#endif
