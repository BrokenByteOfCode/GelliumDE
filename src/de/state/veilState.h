#ifndef VEIL_STATE_H
#define VEIL_STATE_H

#include "renderer/veilImage.h"
#include "state/veilConfig.h"
#include "state/veilTokens.h"

#include <X11/Xlib.h>
#include <stdbool.h>
#include <stdint.h>

struct VeilRenderer;
struct CorbanI18n;

#define VEIL_MAX_MONITORS 8
#define VEIL_MAX_WINDOWS 128
#define VEIL_MAX_APPS 256
#define VEIL_MAX_NOTIFS 8

typedef struct
{
	char name[VEIL_NAME_MAX];
	int x;
	int y;
	int width;
	int height;
	bool isPrimary;
} VeilMonitor;

typedef struct
{
	Window xid;
	Window frameXid;
	int frameTop;
	char title[256];
	char wmClass[128];
	bool minimized;
	bool maximized;
	bool snapped;
	bool fullscreen;
	bool viewable;
	bool active;
	int x;
	int y;
	int width;
	int height;
	VeilImage *iconImage;
} VeilClientWindow;

#define VEIL_APP_MAX_ACTIONS 8

typedef struct
{
	char id[64];
	char name[128];
	char execCmd[512];
} VeilAppAction;

typedef struct
{
	char id[VEIL_NAME_MAX];
	char name[128];
	char comment[256];
	char execCmd[512];
	char iconName[256];
	char wmClass[128];
	char categories[256];
	VeilAppAction actions[VEIL_APP_MAX_ACTIONS];
	int actionCount;
	VeilImage *iconImage;
	bool iconLoaded;
} VeilAppEntry;

typedef struct
{
	uint32_t id;
	char appName[128];
	char summary[256];
	char body[512];
	double createdAt;
	double expiresAt;
	double progress;
	bool closing;
} VeilNotification;

typedef enum
{
	VEIL_NET_OFFLINE = 0,
	VEIL_NET_ETHERNET = 1,
	VEIL_NET_WIFI = 2
} VeilNetworkKind;

typedef struct
{
	int volumePercent;
	bool volumeMuted;
	bool networkConnected;
	bool wifiEnabled;
	VeilNetworkKind networkKind;
	int wifiSignal;
	char networkName[128];
	bool hasBattery;
	int batteryPercent;
	bool batteryCharging;
	char keyboardLayout[32];
	char clockText[64];
	char dateText[64];
} VeilSystemMetrics;

typedef struct
{
	Display *display;
	int screen;
	Window root;
	Visual *argbVisual;
	Colormap argbColormap;
	int rootWidth;
	int rootHeight;
	int randrEventBase;
	int randrErrorBase;
	int xkbEventBase;

	VeilConfig config;
	struct CorbanI18n *translations;
	VeilTokens tokens;
	struct VeilRenderer *renderer;

	VeilMonitor monitors[VEIL_MAX_MONITORS];
	int monitorCount;
	int primaryMonitorIndex;
	int cursorMonitorIndex;
	int activeMonitorIndex;
	int pointerX;
	int pointerY;

	VeilClientWindow clients[VEIL_MAX_WINDOWS];
	int clientCount;
	Window activeWindow;
	char activeTitle[256];
	char activeClass[128];

	VeilAppEntry apps[VEIL_MAX_APPS];
	int appCount;

	VeilNotification notifications[VEIL_MAX_NOTIFS];
	int notificationCount;
	uint32_t nextNotificationId;

	VeilSystemMetrics metrics;

	bool running;
	bool needsRestart;
	bool needsLayoutRebuild;
	bool needsTopBarRebuild;
	bool needsDockRebuild;
	bool needsRendererRebuild;
	bool needsThemeApply;
	bool needsWallpaperApply;
	bool needsRedraw;
	VeilTokens themeFrom;
	VeilTokens themeTarget;
	double themeAnimProgress;
	double nowSec;
	double uiScale;
	char executablePath[VEIL_PATH_MAX];
} VeilState;

typedef struct
{
	char id[VEIL_NAME_MAX];
	char name[128];
	char code[16];
} VeilLanguageInfo;

void veilStateInit(VeilState *state);
void veilStateDestroy(VeilState *state);
bool veilStateLoadLanguage(VeilState *state);
int veilStateDiscoverLanguages(VeilLanguageInfo *outList, int maxCount);
int veilStateResolvePrimaryMonitor(const VeilState *state);
double veilStateComputeDisplayScale(const VeilState *state);
int veilStateMonitorAtPoint(const VeilState *state, int x, int y);
int veilStateFindAppById(const VeilState *state, const char *id);
int veilStateFindAppByClass(const VeilState *state, const char *wmClass);
bool veilStateIsAppPinned(const VeilState *state, const char *appId);
void veilStateTogglePin(VeilState *state, const char *appId);
bool veilStateMovePin(VeilState *state, int fromIndex, int toIndex);

#endif
