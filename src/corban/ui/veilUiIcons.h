#ifndef VEIL_UI_ICONS_H
#define VEIL_UI_ICONS_H

#include "renderer/veilCanvas.h"
#include "state/veilTokens.h"

#include <stdbool.h>

typedef enum
{
	VEIL_ICON_LOGO = 0,
	VEIL_ICON_SEARCH,
	VEIL_ICON_VOLUME_HIGH,
	VEIL_ICON_VOLUME_LOW,
	VEIL_ICON_VOLUME_MUTE,
	VEIL_ICON_WIFI,
	VEIL_ICON_WIFI_OFF,
	VEIL_ICON_SLIDERS,
	VEIL_ICON_SETTINGS,
	VEIL_ICON_INFO,
	VEIL_ICON_SUN,
	VEIL_ICON_MOON,
	VEIL_ICON_POWER,
	VEIL_ICON_REBOOT,
	VEIL_ICON_LOGOUT,
	VEIL_ICON_MONITOR,
	VEIL_ICON_DOCK,
	VEIL_ICON_PALETTE,
	VEIL_ICON_IMAGE,
	VEIL_ICON_CLOSE,
	VEIL_ICON_CHECK,
	VEIL_ICON_KEYBOARD,
	VEIL_ICON_BOLT,
	VEIL_ICON_CHEVRON_DOWN,
	VEIL_ICON_CHEVRON_UP,
	VEIL_ICON_TERMINAL,
	VEIL_ICON_PLUS,
	VEIL_ICON_MEDIA_PREV,
	VEIL_ICON_MEDIA_PLAY,
	VEIL_ICON_MEDIA_PAUSE,
	VEIL_ICON_MEDIA_NEXT,
	VEIL_ICON_GLOBE,
	VEIL_ICON_ARROW_LEFT,
	VEIL_ICON_ARROW_RIGHT,
	VEIL_ICON_MENU,
	VEIL_ICON_REFRESH,
	VEIL_ICON_COPY,
	VEIL_ICON_CUT,
	VEIL_ICON_PASTE,
	VEIL_ICON_EDIT,
	VEIL_ICON_TRASH,
	VEIL_ICON_FOLDER,
	VEIL_ICON_EYE,
	VEIL_ICON_FOLDER_PLUS,
	VEIL_ICON_LIST,
	VEIL_ICON_GRID,
	VEIL_ICON_STAR,
	VEIL_ICON_STAR_FILLED,
	VEIL_ICON_PANEL_RIGHT,
	VEIL_ICON_SORT,
	VEIL_ICON_SORT_ASC,
	VEIL_ICON_SORT_DESC,
	VEIL_ICON_HOME,
	VEIL_ICON_SELECT_ALL,
	VEIL_ICON_LINK,
	VEIL_ICON_MINIMIZE,
	VEIL_ICON_MAXIMIZE
} VeilIconKind;

void veilDrawIcon(VeilCanvas *c, VeilIconKind kind, double cx, double cy, double size, VeilColor color);
void veilDrawNetworkIcon(VeilCanvas *c, double cx, double cy, double size, int networkKind, int wifiSignal, VeilColor color, VeilColor dimColor);
void veilDrawVolumeIcon(VeilCanvas *c, double cx, double cy, double size, int percent, bool muted, VeilColor color, VeilColor dimColor, VeilColor accent);
void veilDrawBatteryIcon(VeilCanvas *c, double x, double y, double w, double h, int percent, bool charging, VeilColor color, VeilColor accent);

#endif
