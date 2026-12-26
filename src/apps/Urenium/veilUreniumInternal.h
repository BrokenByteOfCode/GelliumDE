#ifndef VEIL_URENIUM_INTERNAL_H
#define VEIL_URENIUM_INTERNAL_H

#include "state/veilStateFwd.h"
#include "renderer/veilImage.h"
#include "renderer/veilRenderer.h"
#include "services/media/veilMedia.h"
#include "ui/veilUiPrimitives.h"
#include "utils/veilAnim.h"

#define URENIUM_MAX_MONITORS VEIL_MAX_MONITORS
#define URENIUM_MAX_PAGES 6
#define URENIUM_MAX_HITS 64
#define URENIUM_COLS 4
#define URENIUM_PAGE0_ROWS 2
#define URENIUM_PAGE_ROWS 4
#define URENIUM_PAGE0_APPS (URENIUM_COLS * URENIUM_PAGE0_ROWS)
#define URENIUM_PAGE_APPS (URENIUM_COLS * URENIUM_PAGE_ROWS)

typedef enum
{
	URENIUM_HIT_NONE = 0,
	URENIUM_HIT_MEDIA_PREV,
	URENIUM_HIT_MEDIA_PLAY,
	URENIUM_HIT_MEDIA_NEXT,
	URENIUM_HIT_SEARCH,
	URENIUM_HIT_APP,
	URENIUM_HIT_DOT
} UreniumHitKind;

typedef struct
{
	UreniumHitKind kind;
	int index;
	int extra;
	VeilRect rect;
} UreniumHit;

typedef struct
{
	char slots[URENIUM_MAX_PAGES][URENIUM_PAGE_APPS][128];
	int pageCount;
	bool loaded;
} UreniumLayout;

typedef struct
{
	Window win;
	int monitorIndex;
	int width;
	int height;
	VeilRenderTarget *target;
	int currentPage;
	VeilSpring pageSpring;
	UreniumHit hits[URENIUM_MAX_HITS];
	int hitCount;
	int hoveredHit;
	bool dragActive;
	int dragMode;
	double dragStartX;
	double dragStartY;
	double dragCurX;
	double dragCurY;
	double dragStartPage;
	double pressTime;
	int pressSlot;
	int dragSrcPage;
	int dragSrcSlot;
	char dragAppId[128];
	int dragAppIdx;
	int dropTargetSlot;
	bool dropRemove;
	double edgeHoldTimer;
	int edgeHoldDir;
} UreniumWin;

typedef struct
{
	VeilMediaInfo media;
	VeilImage *artImg;
	char artPath[VEIL_PATH_MAX];
	double mediaTimer;
	char lastClock[64];
	UreniumLayout layout;
} UreniumShared;

int ureniumGridRowsForPage(int page);
int ureniumGridSlotsForPage(int page);
VeilRect ureniumGridAreaForPage(int page, double w, double h);
void ureniumLayoutEnsure(VeilState *state, UreniumLayout *lay);
void ureniumLayoutSave(const UreniumLayout *lay);
int ureniumLayoutResolveAppIndex(const VeilState *state, const char *appId);
void ureniumLayoutMoveOrSwap(UreniumLayout *lay, int srcPage, int srcSlot, int dstPage, int dstSlot);
void ureniumLayoutRemove(UreniumLayout *lay, int page, int slot);
int ureniumLayoutAddMissingApp(const VeilState *state, UreniumLayout *lay, int page, int slot);
int ureniumFindSlotAt(int page, double w, double h, double mx, double my);
void ureniumRenderWin(VeilState *state, UreniumWin *hw, const UreniumShared *shared);

void ureniumInit(VeilState *state);
void ureniumRebuild(VeilState *state);
bool ureniumUpdate(VeilState *state, double dt);
void ureniumRender(VeilState *state);
bool ureniumHandleEvent(VeilState *state, const XEvent *ev);
void ureniumDestroy(VeilState *state);

#endif
