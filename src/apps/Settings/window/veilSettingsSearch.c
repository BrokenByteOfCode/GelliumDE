#define _POSIX_C_SOURCE 200809L

#include "veilSettingsSearch.h"
#include "state/veilState.h"
#include "ui/corbanI18n.h"
#include "ui/x11/veilUiInputX11.h"

#include <X11/keysym.h>
#include <stdint.h>
#include <string.h>

typedef struct
{
	const char *label;
	const char *keywords;
	SettingsTab tab;
	VeilIconKind icon;
} SearchCatalogItem;

static const SearchCatalogItem kCatalog[] = {
	{ "Theme Mode", "dark light appearance color mode", TAB_APPEARANCE, VEIL_ICON_PALETTE },
	{ "Accent Color", "accent ocean slate teal amber crimson mint rose violet", TAB_APPEARANCE, VEIL_ICON_PALETTE },
	{ "Corner Radius", "rounded corners border radius window", TAB_APPEARANCE, VEIL_ICON_PALETTE },
	{ "Surface Opacity", "glass transparency opacity alpha", TAB_APPEARANCE, VEIL_ICON_PALETTE },
	{ "Window Blur", "blur backdrop compositor glass", TAB_APPEARANCE, VEIL_ICON_PALETTE },
	{ "Window Shadows", "shadow drop shadow compositor", TAB_APPEARANCE, VEIL_ICON_PALETTE },
	{ "Reduced Motion", "animation motion accessibility spring", TAB_APPEARANCE, VEIL_ICON_PALETTE },
	{ "Renderer", "vulkan software auto gpu backend", TAB_APPEARANCE, VEIL_ICON_PALETTE },
	{ "Performance Overlay", "fps frametime hud stats perf", TAB_APPEARANCE, VEIL_ICON_PALETTE },
	{ "Icon Magnification", "dock magnify hover zoom scale", TAB_DOCK, VEIL_ICON_DOCK },
	{ "Base Icon Size", "dock icon size pixels", TAB_DOCK, VEIL_ICON_DOCK },
	{ "Dock Visibility", "always intelligent auto hide dock", TAB_DOCK, VEIL_ICON_DOCK },
	{ "Dock Placement", "follow cursor primary monitor all", TAB_DOCK, VEIL_ICON_DOCK },
	{ "Running Windows Scope", "dock running windows all displays this display", TAB_DOCK, VEIL_ICON_DOCK },
	{ "Super + Number", "dock shortcut quick launch number keys", TAB_DOCK, VEIL_ICON_DOCK },
	{ "Displays & Monitors", "resolution refresh rate orientation primary arrange", TAB_DISPLAYS, VEIL_ICON_MONITOR },
	{ "Top Bar Placement", "bar height monitor primary active", TAB_DISPLAYS, VEIL_ICON_MONITOR },
	{ "24-Hour Clock", "clock time 12h 24h am pm bar", TAB_DISPLAYS, VEIL_ICON_MONITOR },
	{ "Show Seconds", "clock seconds timer bar", TAB_DISPLAYS, VEIL_ICON_MONITOR },
	{ "Show Date", "date calendar top bar", TAB_DISPLAYS, VEIL_ICON_MONITOR },
	{ "Show Active App", "title app name top bar", TAB_DISPLAYS, VEIL_ICON_MONITOR },
	{ "Wallpaper", "background desktop picture image preset fit fill", TAB_WALLPAPER, VEIL_ICON_IMAGE },
	{ "Keyboard Layouts", "input source language xkb compose alt", TAB_SHORTCUTS, VEIL_ICON_KEYBOARD },
	{ "Keyboard Shortcuts", "keybind hotkeys custom shortcut", TAB_SHORTCUTS, VEIL_ICON_KEYBOARD },
	{ "Alt+Tab Switcher", "switcher displays minimized windows", TAB_WINDOWS, VEIL_ICON_SLIDERS },
	{ "Snap Corners & Gap", "round snapped windows snap gap tiling", TAB_WINDOWS, VEIL_ICON_SLIDERS },
	{ "Notification Position", "toast notify corner top bottom left right", TAB_WINDOWS, VEIL_ICON_SLIDERS },
	{ "Notification Duration", "toast timeout seconds dismiss test notification", TAB_WINDOWS, VEIL_ICON_SLIDERS },
	{ "Display Brightness", "backlight screen dim power", TAB_POWER, VEIL_ICON_BOLT },
	{ "Screen Off & Sleep", "suspend blank timeout power", TAB_POWER, VEIL_ICON_BOLT },
	{ "Sound & Volume", "audio output input microphone streams", TAB_SOUND, VEIL_ICON_VOLUME_HIGH },
	{ "Network", "wifi ethernet internet networkmanager nmcli ip saved connections", TAB_NETWORK, VEIL_ICON_WIFI },
	{ "Language", "locale translation english ukrainian belarusian", TAB_LANGUAGE, VEIL_ICON_GLOBE },
	{ "About System", "version hardware os environment licenses", TAB_ABOUT, VEIL_ICON_INFO }
};

#define CATALOG_COUNT ((int)(sizeof(kCatalog) / sizeof(kCatalog[0])))
#define SEARCH_RESULT_H 42.0

static VeilInput gSearchInput;
static bool gSearchInit = false;
static int gHoveredResult = -1;
static int gSelectedResult = 0;
static int gMatches[CATALOG_COUNT];
static int gMatchCount = 0;

static const char *tabTitleForSearch(SettingsTab tab)
{
	switch (tab)
	{
		case TAB_APPEARANCE:
			return "Appearance";
		case TAB_DOCK:
			return "Dock";
		case TAB_DISPLAYS:
			return "Displays & Bar";
		case TAB_WALLPAPER:
			return "Wallpaper";
		case TAB_SHORTCUTS:
			return "Keyboard";
		case TAB_WINDOWS:
			return "Windows";
		case TAB_POWER:
			return "Power";
		case TAB_SOUND:
			return "Sound";
		case TAB_NETWORK:
			return "Network";
		case TAB_LANGUAGE:
			return "Language";
		case TAB_ABOUT:
			return "About System";
		default:
			return "";
	}
}

static uint32_t foldCodepoint(uint32_t cp)
{
	if (cp >= 'A' && cp <= 'Z')
	{
		return cp + 32;
	}
	if (cp >= 0x00C0 && cp <= 0x00DE && cp != 0x00D7)
	{
		return cp + 32;
	}
	if (cp >= 0x0410 && cp <= 0x042F)
	{
		return cp + 32;
	}
	if (cp >= 0x0400 && cp <= 0x040F)
	{
		return cp + 0x50;
	}
	if (cp == 0x0490)
	{
		return 0x0491;
	}
	return cp;
}

static uint32_t decodeUtf8Next(const char **ptr)
{
	const unsigned char *s = (const unsigned char *)(*ptr);
	unsigned char c0 = s[0];
	if (c0 < 0x80)
	{
		*ptr += 1;
		return c0;
	}
	if ((c0 & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80)
	{
		*ptr += 2;
		return ((uint32_t)(c0 & 0x1F) << 6) | (uint32_t)(s[1] & 0x3F);
	}
	if ((c0 & 0xF0) == 0xE0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80)
	{
		*ptr += 3;
		return ((uint32_t)(c0 & 0x0F) << 12) | ((uint32_t)(s[1] & 0x3F) << 6) | (uint32_t)(s[2] & 0x3F);
	}
	if ((c0 & 0xF8) == 0xF0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80 && (s[3] & 0xC0) == 0x80)
	{
		*ptr += 4;
		return ((uint32_t)(c0 & 0x07) << 18) | ((uint32_t)(s[1] & 0x3F) << 12) | ((uint32_t)(s[2] & 0x3F) << 6) | (uint32_t)(s[3] & 0x3F);
	}
	*ptr += 1;
	return c0;
}

static bool containsInsensitive(const char *haystack, const char *needle)
{
	if (haystack == NULL || needle == NULL || needle[0] == '\0')
	{
		return true;
	}
	const char *hp = haystack;
	while (*hp != '\0')
	{
		const char *hCur = hp;
		const char *nCur = needle;
		bool matched = true;
		while (*nCur != '\0')
		{
			if (*hCur == '\0')
			{
				matched = false;
				break;
			}
			uint32_t hc = foldCodepoint(decodeUtf8Next(&hCur));
			uint32_t nc = foldCodepoint(decodeUtf8Next(&nCur));
			if (hc != nc)
			{
				matched = false;
				break;
			}
		}
		if (matched)
		{
			return true;
		}
		decodeUtf8Next(&hp);
	}
	return false;
}

static void rebuildMatches(void)
{
	gMatchCount = 0;
	const char *q = gSearchInput.text;
	if (q[0] == '\0')
	{
		return;
	}
	for (int i = 0; i < CATALOG_COUNT; i++)
	{
		const char *locLabel = corbanI18nGetCurrent(kCatalog[i].label);
		const char *tabLabel = corbanI18nGetCurrent(tabTitleForSearch(kCatalog[i].tab));
		if (containsInsensitive(locLabel, q) ||
			containsInsensitive(kCatalog[i].label, q) ||
			containsInsensitive(tabLabel, q) ||
			containsInsensitive(kCatalog[i].keywords, q))
		{
			gMatches[gMatchCount++] = i;
		}
	}
	if (gSelectedResult >= gMatchCount)
	{
		gSelectedResult = gMatchCount > 0 ? 0 : -1;
	}
	if (gSelectedResult < 0 && gMatchCount > 0)
	{
		gSelectedResult = 0;
	}
}

void veilSettingsSearchInit(const VeilState *state)
{
	veilInputInit(&gSearchInput, VEIL_INPUT_STYLE_FIELD, "Search settings...");
	gSearchInput.fontSize = 12.0;
	gSearchInput.showClearButton = true;
	veilInputSetLeadingIcon(&gSearchInput, true, VEIL_ICON_SEARCH);
	if (state != NULL && state->renderer != NULL)
	{
		veilInputSetFont(&gSearchInput, veilRendererGetFont(state->renderer), state->tokens.fontFamily);
	}
	gSearchInit = true;
	gHoveredResult = -1;
	gSelectedResult = 0;
	gMatchCount = 0;
}

void veilSettingsSearchReset(const VeilState *state)
{
	if (!gSearchInit)
	{
		veilSettingsSearchInit(state);
		return;
	}
	bool reduced = state != NULL && state->config.reducedMotion;
	veilInputClear(&gSearchInput, veilAnimNowSec());
	veilInputSetFocus(&gSearchInput, false, veilAnimNowSec(), reduced);
	gHoveredResult = -1;
	gSelectedResult = 0;
	gMatchCount = 0;
}

void veilSettingsSearchFocus(const VeilState *state)
{
	if (!gSearchInit)
	{
		veilSettingsSearchInit(state);
	}
	bool reduced = state != NULL && state->config.reducedMotion;
	veilInputSetFocus(&gSearchInput, true, veilAnimNowSec(), reduced);
}

bool veilSettingsSearchIsFocused(void)
{
	return gSearchInit && gSearchInput.focused;
}

bool veilSettingsSearchHasQuery(void)
{
	return gSearchInit && gSearchInput.text[0] != '\0';
}

VeilInput *veilSettingsSearchActiveInput(void)
{
	return (gSearchInit && gSearchInput.focused) ? &gSearchInput : NULL;
}

bool veilSettingsSearchUpdate(const VeilState *state, double dt)
{
	if (!gSearchInit)
	{
		return false;
	}
	bool reduced = state != NULL && state->config.reducedMotion;
	return veilInputUpdate(&gSearchInput, dt, reduced, veilAnimNowSec());
}

void veilSettingsSearchRenderInput(VeilCanvas *c, const VeilState *state, double x, double y, double w)
{
	if (!gSearchInit)
	{
		veilSettingsSearchInit(state);
	}
	if (gSearchInput.font == NULL && state != NULL && state->renderer != NULL)
	{
		veilInputSetFont(&gSearchInput, veilRendererGetFont(state->renderer), state->tokens.fontFamily);
	}
	VeilRect rect = { x, y, w, 32.0 };
	veilInputSetBounds(&gSearchInput, rect);
	veilInputRender(c, &state->tokens, &gSearchInput, rect);
}

void veilSettingsSearchRenderResults(VeilCanvas *c, const VeilState *state, double x, double y, double w, double h)
{
	const VeilTokens *t = &state->tokens;
	rebuildMatches();
	if (gMatchCount == 0)
	{
		veilDrawTextEllipsized(c, t->fontFamily, 12.0, false, t->textSecondary, x + 10.0, y + 22.0, w - 20.0, "No matching settings");
		return;
	}

	double ry = y;
	for (int i = 0; i < gMatchCount; i++)
	{
		if (ry + SEARCH_RESULT_H > y + h)
		{
			break;
		}
		const SearchCatalogItem *item = &kCatalog[gMatches[i]];
		bool active = (i == gHoveredResult || i == gSelectedResult);
		if (active)
		{
			VeilColor fill = (i == gSelectedResult) ? t->accent : t->hoverSurface;
			veilCanvasFillRect(c, x, ry, w, SEARCH_RESULT_H - 4.0, t->radiusSmall, fill);
		}
		VeilColor fg = (i == gSelectedResult) ? t->accentText : t->textPrimary;
		veilDrawIcon(c, item->icon, x + 18.0, ry + (SEARCH_RESULT_H - 4.0) * 0.5, 14.0, fg);
		veilDrawTextEllipsized(c, t->fontFamily, 12.0, i == gSelectedResult, fg, x + 34.0, ry + 23.0, w - 42.0, item->label);
		ry += SEARCH_RESULT_H;
	}
}

bool veilSettingsSearchMouseDown(const VeilState *state, double x, double y, double w, double h, double mx, double my, bool shiftHeld, SettingsTab *outTab)
{
	if (!gSearchInit)
	{
		veilSettingsSearchInit(state);
	}
	VeilRect inputRect = { x, y, w, 32.0 };
	bool cleared = false;
	bool reduced = state != NULL && state->config.reducedMotion;
	if (veilInputMouseDown(&gSearchInput, inputRect, mx, my, shiftHeld, veilAnimNowSec(), reduced, &cleared))
	{
		if (cleared)
		{
			rebuildMatches();
		}
		return true;
	}

	if (veilSettingsSearchHasQuery() && mx >= x && mx <= x + w && my >= y + 48.0 && my <= y + 48.0 + h)
	{
		int idx = (int)((my - (y + 48.0)) / SEARCH_RESULT_H);
		if (idx >= 0 && idx < gMatchCount)
		{
			if (outTab != NULL)
			{
				*outTab = kCatalog[gMatches[idx]].tab;
			}
			veilSettingsSearchReset(state);
			return true;
		}
	}

	if (gSearchInput.focused)
	{
		veilInputSetFocus(&gSearchInput, false, veilAnimNowSec(), reduced);
	}
	return false;
}

bool veilSettingsSearchMouseMove(const VeilState *state, double x, double y, double w, double h, double mx, double my)
{
	if (!gSearchInit)
	{
		return false;
	}
	VeilRect inputRect = { x, y, w, 32.0 };
	bool changed = veilInputMouseMove(&gSearchInput, inputRect, mx, my);
	int nextHover = -1;
	if (veilSettingsSearchHasQuery() && mx >= x && mx <= x + w && my >= y + 48.0 && my <= y + 48.0 + h)
	{
		int idx = (int)((my - (y + 48.0)) / SEARCH_RESULT_H);
		if (idx >= 0 && idx < gMatchCount)
		{
			nextHover = idx;
		}
	}
	if (nextHover != gHoveredResult)
	{
		gHoveredResult = nextHover;
		changed = true;
	}
	(void)state;
	return changed;
}

void veilSettingsSearchMouseUp(void)
{
	if (gSearchInit)
	{
		veilInputMouseUp(&gSearchInput);
	}
}

bool veilSettingsSearchKey(const VeilState *state, Window win, const XKeyEvent *ev, KeySym sym, SettingsTab *outTab)
{
	if (!gSearchInit || !gSearchInput.focused)
	{
		return false;
	}

	if (sym == XK_Escape)
	{
		veilSettingsSearchReset(state);
		return true;
	}
	if (sym == XK_Down && gMatchCount > 0)
	{
		gSelectedResult = (gSelectedResult + 1) % gMatchCount;
		return true;
	}
	if (sym == XK_Up && gMatchCount > 0)
	{
		gSelectedResult = (gSelectedResult - 1 + gMatchCount) % gMatchCount;
		return true;
	}
	if ((sym == XK_Return || sym == XK_KP_Enter) && gMatchCount > 0 && gSelectedResult >= 0 && gSelectedResult < gMatchCount)
	{
		if (outTab != NULL)
		{
			*outTab = kCatalog[gMatches[gSelectedResult]].tab;
		}
		veilSettingsSearchReset(state);
		return true;
	}

	VeilInputAction action = veilInputX11HandleKeyEvent(state->display, win, &gSearchInput, ev, veilAnimNowSec());
	if (action == VEIL_INPUT_ACTION_CHANGED)
	{
		gSelectedResult = 0;
		rebuildMatches();
	}
	return action != VEIL_INPUT_ACTION_NONE || sym != NoSymbol;
}

VeilCursorKind veilSettingsSearchCursorAt(double x, double y, double w, double h, double mx, double my)
{
	if (!gSearchInit)
	{
		return VEIL_CURSOR_DEFAULT;
	}
	int iCur = veilInputCursorKindAt(&gSearchInput, (VeilRect){ x, y, w, 32.0 }, mx, my);
	if (iCur != 0)
	{
		return iCur == 1 ? VEIL_CURSOR_HAND : VEIL_CURSOR_TEXT;
	}
	if (veilSettingsSearchHasQuery() && mx >= x && mx <= x + w && my >= y + 48.0 && my <= y + 48.0 + h)
	{
		int idx = (int)((my - (y + 48.0)) / SEARCH_RESULT_H);
		if (idx >= 0 && idx < gMatchCount)
		{
			return VEIL_CURSOR_HAND;
		}
	}
	return VEIL_CURSOR_DEFAULT;
}
