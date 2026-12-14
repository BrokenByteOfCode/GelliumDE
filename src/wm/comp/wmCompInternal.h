#ifndef VEIL_WM_COMP_INTERNAL_H
#define VEIL_WM_COMP_INTERNAL_H

#include "wm/comp/wmComp.h"

#include <X11/extensions/Xcomposite.h>
#include <X11/extensions/Xdamage.h>
#include <X11/extensions/Xfixes.h>
#include <stdint.h>

#define WM_COMP_MAX_WINDOWS 320
#define WM_COMP_MAX_GHOSTS 32
#define WM_COMP_MAX_DIRTY_RECTS 8

typedef struct
{
	int x0;
	int y0;
	int x1;
	int y1;
} WmCompRect;

typedef enum
{
	WM_COMP_ANIM_NONE = 0,
	WM_COMP_ANIM_OPEN,
	WM_COMP_ANIM_CLOSE,
	WM_COMP_ANIM_HIDE,
	WM_COMP_ANIM_SHOW,
	WM_COMP_ANIM_DRAWER_OPEN,
	WM_COMP_ANIM_DRAWER_CLOSE
} WmCompAnimKind;

typedef struct
{
	WmCompAnimKind kind;
	double startSec;
	double duration;
	float scaleFrom;
	float scaleTo;
	float offsetYFrom;
	float offsetYTo;
	float opacityFrom;
	float opacityTo;
} WmCompAnim;

typedef struct
{
	float cornerRadius;
	bool hasShadow;
	bool blurBackground;
	bool allowAnimations;
	bool isDrawerAnim;
	bool isDesktop;
	bool isFullscreen;
	bool isMaximized;
	bool isSnapped;
	bool isCsd;
	float baseOpacity;
	bool hasBlurRect;
	float blurRectX;
	float blurRectY;
	float blurRectW;
	float blurRectH;
	float blurRadius;
} WmCompRules;

typedef struct
{
	Window win;
	int x;
	int y;
	int w;
	int h;
	int borderW;
	int depth;
	bool overrideRedirect;
	bool mapped;
	bool damaged;
	bool pixmapDirty;
	bool needsPixmapRebind;
	bool isInputOnly;
	bool isPerfHud;
	bool isDock;
	bool isLocator;
	int pixmapRetries;
	bool hasDamageRect;
	int dmgX0;
	int dmgY0;
	int dmgX1;
	int dmgY1;
	Damage damage;
	Pixmap pixmap;
	void *texHandle;
	WmCompRules rules;
	WmCompAnim anim;
	bool pendingShowAnim;
	float curCornerRadius;
	bool hasCurCornerRadius;
	bool geomAnimActive;
	float geomX;
	float geomY;
	float geomW;
	float geomH;
} WmCompWindow;

typedef struct
{
	bool active;
	Window anchorWin;
	int stackIndex;
	int x;
	int y;
	int w;
	int h;
	bool hasAlpha;
	WmCompRules rules;
	WmCompAnim anim;
	Pixmap pixmap;
	void *texHandle;
} WmCompGhost;

#define WM_COMP_PERF_HISTORY 48

typedef struct
{
	double windowStartSec;
	double lastPublishSec;
	double lastFrameEndSec;
	int frameCount;
	double sumFrameMs;
	double maxFrameMs;
	double maxGapMs;
	double sumTexMs;
	double sumWaitMs;
	double sumDrawMs;
	double sumPresentMs;
	int texUpdates;
	double texUploadBytes;
	int blurPasses;
	double hotspotMs;
	int hotspotW;
	int hotspotH;
	float historyMs[WM_COMP_PERF_HISTORY];
	int historyHead;
	int historyCount;
	double lastWaitMs;
	double lastDrawMs;
	double lastPresentMs;
	int lastBlurPasses;
} WmCompPerfState;

typedef struct
{
	void *texHandle;
	float x;
	float y;
	float w;
	float h;
	float opacity;
	float cornerRadius;
	bool hasAlpha;
	bool hasShadow;
	bool blurBackground;
	float shadowRadius;
	float shadowOpacity;
	float shadowOffsetX;
	float shadowOffsetY;
	float shadowClipX;
	float shadowClipY;
	float shadowClipW;
	float shadowClipH;
	float blurX;
	float blurY;
	float blurW;
	float blurH;
	float blurRadius;
	float borderWidth;
	float borderR;
	float borderG;
	float borderB;
	float borderA;
	bool isOverlay;
	float fillR;
	float fillG;
	float fillB;
	float fillA;
} WmCompDrawItem;

typedef struct
{
	const char *name;
	bool (*init)(WmComp *comp, Display *dpy, int screen, Window outputWin, int width, int height);
	void (*shutdown)(WmComp *comp);
	void (*resize)(WmComp *comp, int width, int height);
	void *(*createTex)(WmComp *comp, Pixmap pixmap, int width, int height, int depth);
	void (*updateTex)(WmComp *comp, void *texHandle, Pixmap pixmap, int width, int height, int depth);
	void (*updateTexRegion)(
		WmComp *comp,
		void *texHandle,
		Pixmap pixmap,
		int width,
		int height,
		int depth,
		int rx,
		int ry,
		int rw,
		int rh
	);
	void (*destroyTex)(WmComp *comp, void *texHandle);
	void (*renderFrame)(
		WmComp *comp,
		const WmCompDrawItem *items,
		int itemCount,
		void *wallpaperTex,
		int wallW,
		int wallH
	);
} WmCompBackend;

struct WmComp
{
	Display *display;
	int screen;
	Window root;
	Window cmOwnerWin;
	Window overlayWin;
	Window outputWin;
	int rootW;
	int rootH;

	int compositeEventBase;
	int compositeErrorBase;
	int damageEventBase;
	int damageErrorBase;
	int fixesEventBase;
	int fixesErrorBase;

	Atom atomCmSelection;
	Atom atomOpacity;
	Atom atomRootPmap;
	Atom atomEsetrootPmap;
	Atom atomGtkFrameExtents;
	Atom atomWindowTypeTooltip;
	Atom atomWindowTypeDropdown;
	Atom atomWindowTypeCombo;
	Atom atomWindowTypeMenu;
	Atom atomWindowTypeDnd;
	Atom atomCompPerf;
	Atom atomBlurRect;

	WmCompWindow windows[WM_COMP_MAX_WINDOWS];
	int windowCount;
	WmCompGhost ghosts[WM_COMP_MAX_GHOSTS];

	Pixmap wallpaperPixmap;
	void *wallpaperTex;
	int wallpaperW;
	int wallpaperH;
	bool wallpaperDirty;

	Window unredirectedWin;
	bool overlayMapped;
	bool needsRedraw;
	bool hasDirtyRect;
	int dirtyX0;
	int dirtyY0;
	int dirtyX1;
	int dirtyY1;
	WmCompRect dirtyRects[WM_COMP_MAX_DIRTY_RECTS];
	int dirtyRectCount;
	bool reducedMotion;
	VeilRenderMode requestedRenderMode;
	double lastRenderSec;
	WmCompPerfState perf;

	const WmCompBackend *backend;
	void *backendData;
};

extern const WmCompBackend kWmCompGlxBackend;
extern const WmCompBackend kWmCompVulkanBackend;
extern const WmCompBackend kWmCompSoftwareBackend;

void wmCompAnimStart(WmCompAnim *anim, WmCompAnimKind kind, double nowSec, bool reducedMotion);
bool wmCompAnimIsActive(const WmCompAnim *anim, double nowSec);
void wmCompAnimSample(
	const WmCompAnim *anim,
	double nowSec,
	float *scaleOut,
	float *offsetYOut,
	float *opacityOut
);
void wmCompGhostSpawn(
	WmComp *comp,
	WmCompWindow *win,
	int stackIndex,
	WmCompAnimKind kind,
	double nowSec
);
void wmCompGhostClearAll(WmComp *comp);
void wmCompGhostCancelForWindow(WmComp *comp, Window win);
bool wmCompGhostPruneAndCheckActive(WmComp *comp, double nowSec);
int wmCompBuildDrawList(
	const WmState *state,
	WmComp *comp,
	double nowSec,
	WmCompDrawItem *outItems,
	int maxItems,
	bool *anyAnimatingOut
);

#endif
