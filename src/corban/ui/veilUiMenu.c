#include "ui/veilUiMenu.h"
#include "ui/corbanI18n.h"

#include <stdio.h>
#include <string.h>

#define MENU_PAD 6.0
#define MENU_ROW_H 32.0
#define MENU_SEP_H 9.0
#define MENU_MIN_W 196.0
#define MENU_MAX_W 336.0

static size_t utf8CharCount(const char *s)
{
	if (s == NULL)
	{
		return 0;
	}
	size_t count = 0;
	for (const unsigned char *p = (const unsigned char *)s; *p != '\0'; p++)
	{
		if ((*p & 0xC0u) != 0x80u)
		{
			count++;
		}
	}
	return count;
}

static bool isItemSelectable(const VeilUiMenuItem *item)
{
	return item != NULL && !item->separator && item->enabled;
}

static bool menuHasIconColumn(const VeilUiMenu *menu)
{
	for (int i = 0; i < menu->itemCount; i++)
	{
		if (!menu->items[i].separator && (menu->items[i].hasIcon || menu->items[i].checked))
		{
			return true;
		}
	}
	return false;
}

static double menuRowHeight(const VeilUiMenuItem *item)
{
	return item->separator ? MENU_SEP_H : MENU_ROW_H;
}

static double clampMenuAxis(double anchor, double size, double bound)
{
	if (bound <= 0.0)
	{
		return anchor < 8.0 ? 8.0 : anchor;
	}
	double pos = anchor;
	if (pos + size > bound - 8.0)
	{
		double flipped = anchor - size;
		if (flipped >= 8.0)
		{
			pos = flipped;
		}
		else
		{
			pos = bound - 8.0 - size;
		}
	}
	if (pos < 8.0)
	{
		pos = 8.0;
	}
	return pos;
}

void veilUiMenuInit(VeilUiMenu *menu)
{
	if (menu == NULL)
	{
		return;
	}
	memset(menu, 0, sizeof(*menu));
	menu->hoveredIndex = -1;
	veilSpringInit(&menu->openAnim, 0.0, 560.0, 38.0);
}

void veilUiMenuClear(VeilUiMenu *menu)
{
	if (menu == NULL)
	{
		return;
	}
	menu->itemCount = 0;
	menu->hoveredIndex = -1;
}

bool veilUiMenuAddItem(
	VeilUiMenu *menu,
	int id,
	const char *label,
	const char *shortcut,
	bool enabled,
	VeilUiMenuItemStyle style
)
{
	return veilUiMenuAddItemWithIcon(menu, id, label, shortcut, VEIL_ICON_LOGO, false, enabled, false, style);
}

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
)
{
	if (menu == NULL || menu->itemCount >= VEIL_UI_MENU_MAX_ITEMS)
	{
		return false;
	}
	VeilUiMenuItem *item = &menu->items[menu->itemCount++];
	memset(item, 0, sizeof(*item));
	item->id = id;
	item->enabled = enabled;
	item->separator = false;
	item->checked = checked;
	item->hasIcon = hasIcon;
	item->icon = icon;
	item->style = style;
	if (label != NULL)
	{
		snprintf(item->label, sizeof(item->label), "%s", label);
	}
	if (shortcut != NULL)
	{
		snprintf(item->shortcut, sizeof(item->shortcut), "%s", shortcut);
	}
	return true;
}

bool veilUiMenuAddSeparator(VeilUiMenu *menu)
{
	if (menu == NULL || menu->itemCount <= 0 || menu->itemCount >= VEIL_UI_MENU_MAX_ITEMS)
	{
		return false;
	}
	if (menu->items[menu->itemCount - 1].separator)
	{
		return false;
	}
	VeilUiMenuItem *item = &menu->items[menu->itemCount++];
	memset(item, 0, sizeof(*item));
	item->id = -1;
	item->separator = true;
	item->enabled = false;
	return true;
}

void veilUiMenuOpen(
	VeilUiMenu *menu,
	VeilCanvas *c,
	const VeilTokens *tokens,
	double anchorX,
	double anchorY,
	double boundsW,
	double boundsH,
	bool reducedMotion
)
{
	if (menu == NULL || menu->itemCount <= 0)
	{
		return;
	}

	while (menu->itemCount > 0 && menu->items[menu->itemCount - 1].separator)
	{
		menu->itemCount--;
	}
	if (menu->itemCount <= 0)
	{
		return;
	}

	bool hasIconCol = menuHasIconColumn(menu);
	double leftPad = hasIconCol ? 34.0 : 14.0;
	double maxW = MENU_MIN_W;
	double totalH = MENU_PAD * 2.0;

	for (int i = 0; i < menu->itemCount; i++)
	{
		const VeilUiMenuItem *item = &menu->items[i];
		totalH += menuRowHeight(item);
		if (item->separator)
		{
			continue;
		}
		const char *translated = corbanI18nGetCurrent(item->label);
		double lw = (c != NULL && tokens != NULL)
			? veilDrawMeasureTextPlain(c, tokens->fontFamily, 12.5, false, translated)
			: (double)utf8CharCount(translated) * 7.6;
		double sw = 0.0;
		if (item->shortcut[0] != '\0')
		{
			sw = ((c != NULL && tokens != NULL)
				? veilDrawMeasureTextPlain(c, tokens->monoFamily, 10.5, false, item->shortcut)
				: (double)utf8CharCount(item->shortcut) * 6.8) + 22.0;
		}
		double rowW = MENU_PAD * 2.0 + leftPad + lw + sw + 16.0;
		if (rowW > maxW)
		{
			maxW = rowW;
		}
	}

	if (maxW > MENU_MAX_W)
	{
		maxW = MENU_MAX_W;
	}
	if (boundsW > 32.0 && maxW > boundsW - 16.0)
	{
		maxW = boundsW - 16.0;
	}

	menu->w = maxW;
	menu->h = totalH;
	menu->x = clampMenuAxis(anchorX, menu->w, boundsW);
	menu->y = clampMenuAxis(anchorY, menu->h, boundsH);
	menu->open = true;
	menu->hoveredIndex = -1;
	menu->openAnim.target = 1.0;
	if (reducedMotion)
	{
		menu->openAnim.value = 1.0;
		menu->openAnim.velocity = 0.0;
	}
	else if (menu->openAnim.value < 0.05)
	{
		menu->openAnim.value = 0.15;
	}
}

void veilUiMenuClose(VeilUiMenu *menu, bool reducedMotion)
{
	if (menu == NULL)
	{
		return;
	}
	menu->open = false;
	menu->hoveredIndex = -1;
	menu->openAnim.target = 0.0;
	if (reducedMotion)
	{
		menu->openAnim.value = 0.0;
		menu->openAnim.velocity = 0.0;
	}
}

bool veilUiMenuUpdate(VeilUiMenu *menu, double dt, bool reducedMotion)
{
	if (menu == NULL)
	{
		return false;
	}
	menu->openAnim.target = menu->open ? 1.0 : 0.0;
	return veilSpringStep(&menu->openAnim, dt, reducedMotion);
}

VeilRect veilUiMenuRect(const VeilUiMenu *menu)
{
	if (menu == NULL || !menu->open)
	{
		return (VeilRect){ 0.0, 0.0, 0.0, 0.0 };
	}
	return (VeilRect){ menu->x, menu->y, menu->w, menu->h };
}

bool veilUiMenuContains(const VeilUiMenu *menu, double mx, double my)
{
	if (menu == NULL || !menu->open)
	{
		return false;
	}
	return veilUiRectContains(veilUiMenuRect(menu), mx, my);
}

int veilUiMenuHitTest(const VeilUiMenu *menu, double mx, double my)
{
	if (!veilUiMenuContains(menu, mx, my))
	{
		return -1;
	}
	if (mx < menu->x + MENU_PAD || mx > menu->x + menu->w - MENU_PAD)
	{
		return -1;
	}

	double cy = menu->y + MENU_PAD;
	for (int i = 0; i < menu->itemCount; i++)
	{
		double rh = menuRowHeight(&menu->items[i]);
		if (my >= cy && my < cy + rh)
		{
			return isItemSelectable(&menu->items[i]) ? i : -1;
		}
		cy += rh;
	}
	return -1;
}

bool veilUiMenuMoveHover(VeilUiMenu *menu, double mx, double my)
{
	if (menu == NULL || !menu->open)
	{
		return false;
	}
	int prev = menu->hoveredIndex;
	if (veilUiMenuContains(menu, mx, my))
	{
		menu->hoveredIndex = veilUiMenuHitTest(menu, mx, my);
	}
	else if (prev >= 0 && !isItemSelectable(&menu->items[prev]))
	{
		menu->hoveredIndex = -1;
	}
	else if (prev >= 0)
	{
		menu->hoveredIndex = -1;
	}
	return menu->hoveredIndex != prev;
}

VeilUiMenuMouseResult veilUiMenuHandleMouseDown(
	VeilUiMenu *menu,
	double mx,
	double my,
	bool reducedMotion,
	int *outActionId
)
{
	if (outActionId != NULL)
	{
		*outActionId = -1;
	}
	if (menu == NULL || !menu->open)
	{
		return VEIL_MENU_MOUSE_NONE;
	}
	if (!veilUiMenuContains(menu, mx, my))
	{
		veilUiMenuClose(menu, reducedMotion);
		return VEIL_MENU_MOUSE_OUTSIDE_DISMISSED;
	}
	int idx = veilUiMenuHitTest(menu, mx, my);
	if (idx >= 0)
	{
		if (outActionId != NULL)
		{
			*outActionId = menu->items[idx].id;
		}
		veilUiMenuClose(menu, reducedMotion);
		return VEIL_MENU_MOUSE_ACTIVATED;
	}
	return VEIL_MENU_MOUSE_INSIDE;
}

static int findSelectableFrom(const VeilUiMenu *menu, int start, int step)
{
	if (menu->itemCount <= 0)
	{
		return -1;
	}
	int idx = start;
	for (int iter = 0; iter < menu->itemCount; iter++)
	{
		if (idx < 0)
		{
			idx = menu->itemCount - 1;
		}
		else if (idx >= menu->itemCount)
		{
			idx = 0;
		}
		if (isItemSelectable(&menu->items[idx]))
		{
			return idx;
		}
		idx += step;
	}
	return -1;
}

bool veilUiMenuHandleKey(
	VeilUiMenu *menu,
	VeilUiMenuKey key,
	bool reducedMotion,
	int *outActionId
)
{
	if (outActionId != NULL)
	{
		*outActionId = -1;
	}
	if (menu == NULL || !menu->open)
	{
		return false;
	}

	if (key == VEIL_MENU_KEY_ESCAPE)
	{
		veilUiMenuClose(menu, reducedMotion);
		return true;
	}
	if (key == VEIL_MENU_KEY_DOWN)
	{
		int start = menu->hoveredIndex < 0 ? 0 : menu->hoveredIndex + 1;
		menu->hoveredIndex = findSelectableFrom(menu, start, 1);
		return true;
	}
	if (key == VEIL_MENU_KEY_UP)
	{
		int start = menu->hoveredIndex < 0 ? menu->itemCount - 1 : menu->hoveredIndex - 1;
		menu->hoveredIndex = findSelectableFrom(menu, start, -1);
		return true;
	}
	if (key == VEIL_MENU_KEY_HOME)
	{
		menu->hoveredIndex = findSelectableFrom(menu, 0, 1);
		return true;
	}
	if (key == VEIL_MENU_KEY_END)
	{
		menu->hoveredIndex = findSelectableFrom(menu, menu->itemCount - 1, -1);
		return true;
	}
	if (key == VEIL_MENU_KEY_ENTER)
	{
		int idx = menu->hoveredIndex;
		if (idx >= 0 && idx < menu->itemCount && isItemSelectable(&menu->items[idx]))
		{
			if (outActionId != NULL)
			{
				*outActionId = menu->items[idx].id;
			}
			veilUiMenuClose(menu, reducedMotion);
		}
		return true;
	}
	return false;
}
