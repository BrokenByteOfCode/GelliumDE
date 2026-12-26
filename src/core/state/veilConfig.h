#ifndef VEIL_CONFIG_H
#define VEIL_CONFIG_H

#include <stdbool.h>

#define VEIL_MAX_PINNED 16
#define VEIL_PATH_MAX 512
#define VEIL_NAME_MAX 128
#define VEIL_SHORTCUT_COUNT 14
#define VEIL_BIND_MAX 64
#define VEIL_CMD_MAX 256
#define VEIL_MAX_CUSTOM_SHORTCUTS 32
#define VEIL_MAX_LAYOUTS 8
#define VEIL_LAYOUT_CODE_MAX 32
#define VEIL_XKB_OPT_MAX 32

typedef struct
{
	char label[VEIL_NAME_MAX];
	char binding[VEIL_BIND_MAX];
	char command[VEIL_CMD_MAX];
} VeilCustomShortcut;

typedef enum
{
	VEIL_KEY_LAUNCHER = 0,
	VEIL_KEY_RUN = 1,
	VEIL_KEY_RESTART = 2,
	VEIL_KEY_CONTROL = 3,
	VEIL_KEY_SETTINGS = 4,
	VEIL_KEY_TERMINAL = 5,
	VEIL_KEY_SNAP_LEFT = 6,
	VEIL_KEY_SNAP_RIGHT = 7,
	VEIL_KEY_SNAP_MAX = 8,
	VEIL_KEY_SNAP_DOWN = 9,
	VEIL_KEY_MON_PREV = 10,
	VEIL_KEY_MON_NEXT = 11,
	VEIL_KEY_CLOSE = 12,
	VEIL_KEY_INPUT_SOURCE = 13
} VeilShortcutId;

typedef enum
{
	VEIL_THEME_DARK = 0,
	VEIL_THEME_LIGHT = 1
} VeilThemeMode;

typedef enum
{
	VEIL_ACCENT_OCEAN = 0,
	VEIL_ACCENT_SLATE = 1,
	VEIL_ACCENT_TEAL = 2,
	VEIL_ACCENT_AMBER = 3,
	VEIL_ACCENT_CRIMSON = 4,
	VEIL_ACCENT_MINT = 5,
	VEIL_ACCENT_ROSE = 6,
	VEIL_ACCENT_VIOLET = 7,
	VEIL_ACCENT_COUNT = 8
} VeilAccentId;

typedef enum
{
	VEIL_BAR_ALL_MONITORS = 0,
	VEIL_BAR_PRIMARY_ONLY = 1,
	VEIL_BAR_ACTIVE_ONLY = 2
} VeilBarPlacement;

typedef enum
{
	VEIL_BAR_LOGO_LEFT = 0,
	VEIL_BAR_LOGO_RIGHT = 1
} VeilBarLogoSide;

typedef enum
{
	VEIL_DOCK_FOLLOW_CURSOR = 0,
	VEIL_DOCK_PRIMARY_ONLY = 1,
	VEIL_DOCK_ALL_MONITORS = 2
} VeilDockPlacement;

typedef enum
{
	VEIL_DOCK_VIS_ALWAYS = 0,
	VEIL_DOCK_VIS_INTELLIGENT = 1,
	VEIL_DOCK_VIS_AUTOHIDE = 2
} VeilDockVisibility;

typedef enum
{
	VEIL_RENDER_AUTO = 0,
	VEIL_RENDER_VULKAN = 1,
	VEIL_RENDER_SOFTWARE = 2
} VeilRenderMode;

typedef enum
{
	VEIL_WALLPAPER_DUSK = 0,
	VEIL_WALLPAPER_ALPINE = 1,
	VEIL_WALLPAPER_COAST = 2,
	VEIL_WALLPAPER_MIST = 3,
	VEIL_WALLPAPER_CUSTOM = 4
} VeilWallpaperPreset;

typedef enum
{
	VEIL_WALLPAPER_FIT_FILL = 0,
	VEIL_WALLPAPER_FIT_FIT = 1,
	VEIL_WALLPAPER_FIT_STRETCH = 2,
	VEIL_WALLPAPER_FIT_CENTER = 3,
	VEIL_WALLPAPER_FIT_TILE = 4
} VeilWallpaperFit;

typedef enum
{
	VEIL_NOTIFY_TOP_RIGHT = 0,
	VEIL_NOTIFY_TOP_LEFT = 1,
	VEIL_NOTIFY_BOTTOM_RIGHT = 2,
	VEIL_NOTIFY_BOTTOM_LEFT = 3
} VeilNotifyPosition;

typedef struct
{
	VeilThemeMode themeMode;
	char language[VEIL_NAME_MAX];
	VeilAccentId accentId;
	double glassOpacity;
	int barHeight;
	VeilBarPlacement barPlacement;
	VeilBarLogoSide barLogoSide;
	VeilDockPlacement dockPlacement;
	char primaryMonitor[VEIL_NAME_MAX];
	int dockIconSize;
	bool dockMagnify;
	double dockMagnifyScale;
	VeilDockVisibility dockVisibility;
	bool dockAllMonitors;
	bool dockSuperNumbers;
	bool switcherAllMonitors;
	bool switcherShowMinimized;
	bool snapRoundedCorners;
	int snapGap;
	int windowCornerRadius;
	bool windowShadows;
	bool windowBlur;
	bool clock24Hour;
	bool clockShowSeconds;
	bool barShowDate;
	bool barShowActiveApp;
	VeilNotifyPosition notifyPosition;
	int notifyTimeoutSec;
	bool reducedMotion;
	bool perfOverlay;
	VeilRenderMode renderMode;
	double brightnessPercent;
	int screenOffMinutes;
	int sleepMinutes;
	VeilWallpaperPreset wallpaperPreset;
	VeilWallpaperFit wallpaperFit;
	char wallpaperPath[VEIL_PATH_MAX];
	char pinnedIds[VEIL_MAX_PINNED][VEIL_NAME_MAX];
	int pinnedCount;
	char shortcuts[VEIL_SHORTCUT_COUNT][VEIL_BIND_MAX];
	VeilCustomShortcut customShortcuts[VEIL_MAX_CUSTOM_SHORTCUTS];
	int customShortcutCount;
	char keyboardLayouts[VEIL_MAX_LAYOUTS][VEIL_LAYOUT_CODE_MAX];
	bool keyboardLayoutEnabled[VEIL_MAX_LAYOUTS];
	int keyboardLayoutCount;
	bool keyboardLayoutsConfigured;
	bool keyboardPerWindow;
	char keyboardAltCharKey[VEIL_XKB_OPT_MAX];
	char keyboardComposeKey[VEIL_XKB_OPT_MAX];
	char terminalCommand[VEIL_CMD_MAX];
	char poweroffCommand[VEIL_CMD_MAX];
	char rebootCommand[VEIL_CMD_MAX];
	char suspendCommand[VEIL_CMD_MAX];
	char audioBackend[VEIL_NAME_MAX];
	char networkBackend[VEIL_NAME_MAX];
	char wifiToggleCommand[VEIL_CMD_MAX];
} VeilConfig;

void veilConfigInitDefaults(VeilConfig *config);
void veilConfigResetShortcuts(VeilConfig *config);
bool veilConfigAddCustomShortcut(VeilConfig *config, const char *label, const char *binding, const char *command);
void veilConfigRemoveCustomShortcut(VeilConfig *config, int index);
const char *veilConfigShortcutLabel(VeilShortcutId id);
const char *veilConfigShortcutKeyName(VeilShortcutId id);
bool veilConfigLayoutCodeValid(const char *code);
bool veilConfigXkbOptionValid(const char *opt);
bool veilConfigAddKeyboardLayout(VeilConfig *config, const char *code);
bool veilConfigRemoveKeyboardLayout(VeilConfig *config, int index);
bool veilConfigMoveKeyboardLayout(VeilConfig *config, int index, int delta);
bool veilConfigToggleKeyboardLayout(VeilConfig *config, int index);
int veilConfigKeyboardLayoutIndexOf(const VeilConfig *config, const char *code);
int veilConfigEnabledKeyboardLayoutCount(const VeilConfig *config);
bool veilConfigEnabledKeyboardLayoutCode(const VeilConfig *config, int enabledIndex, char *out, int outSize);
int veilLayoutPairTarget(int current, int previous, int count);
int veilLayoutCycleNext(int current, int count);
void veilConfigLoad(VeilConfig *config);
bool veilConfigSave(const VeilConfig *config);
void veilConfigGetDir(char *buffer, int bufferSize);
void veilConfigGetPath(char *buffer, int bufferSize);

#endif
