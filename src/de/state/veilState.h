#ifndef VEIL_STATE_H
#define VEIL_STATE_H

#include "state/veilStateFwd.h"
#include "state/veilStateDisplay.h"
#include "state/veilStateWindows.h"
#include "state/veilStateApps.h"
#include "state/veilStateSystem.h"
#include "state/veilTokens.h"

#include <X11/Xlib.h>

struct VeilRenderer;
struct CorbanI18n;

struct VeilState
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
};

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
