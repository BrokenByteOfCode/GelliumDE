#ifndef VEIL_UI_RIBBON_H
#define VEIL_UI_RIBBON_H

#include "ui/veilUiIcons.h"
#include "ui/veilUiPrimitives.h"
#include "utils/veilAnim.h"

#include <stdbool.h>
#include <stddef.h>

#define VEIL_RIBBON_MAX_TABS 6
#define VEIL_RIBBON_MAX_QUICK 8
#define VEIL_RIBBON_MAX_ITEMS 16
#define VEIL_RIBBON_STRIP_H 36.0
#define VEIL_RIBBON_BAND_H 54.0

#define VEIL_RIBBON_EV_QUICK 1
#define VEIL_RIBBON_EV_TAB 2
#define VEIL_RIBBON_EV_COLLAPSE 3

typedef enum
{
	VEIL_RIBBON_HIT_NONE = 0,
	VEIL_RIBBON_HIT_QUICK,
	VEIL_RIBBON_HIT_TAB,
	VEIL_RIBBON_HIT_COLLAPSE,
	VEIL_RIBBON_HIT_ITEM,
	VEIL_RIBBON_HIT_DRAG
} VeilUiRibbonHitKind;

typedef struct
{
	int id;
	VeilIconKind icon;
	char tooltip[64];
	bool enabled;
	bool active;
} VeilUiRibbonQuickItem;

typedef struct
{
	int id;
	VeilIconKind icon;
	char label[48];
	bool enabled;
	bool active;
	bool danger;
	bool startGroup;
} VeilUiRibbonItem;

typedef struct
{
	char label[48];
	VeilUiRibbonItem items[VEIL_RIBBON_MAX_ITEMS];
	int itemCount;
} VeilUiRibbonTab;

typedef struct
{
	char title[128];
	VeilUiRibbonQuickItem quick[VEIL_RIBBON_MAX_QUICK];
	int quickCount;
	VeilUiRibbonTab tabs[VEIL_RIBBON_MAX_TABS];
	int tabCount;
	int activeTab;
	bool collapsed;
	bool wmManagedStrip;
	VeilUiRibbonHitKind hoveredKind;
	int hoveredIndex;
	VeilSpring expandAnim;
	VeilSpring tabIndicatorX;
	VeilSpring tabIndicatorW;
	bool tabIndicatorInit;
	VeilSpring tabContentAnim;
	int tabSwitchDir;
	char lastPublishedStrip[1024];
} VeilUiRibbon;

void veilUiRibbonInit(VeilUiRibbon *ribbon, const char *title);
void veilUiRibbonSetActiveTab(VeilUiRibbon *ribbon, int tabIndex, bool reducedMotion);
void veilUiRibbonSetCollapsed(VeilUiRibbon *ribbon, bool collapsed, bool reducedMotion);
void veilUiRibbonSyncStripAnimTargets(
	VeilUiRibbon *ribbon,
	double stripW,
	double stripH,
	double rightReserveW,
	bool reducedMotion
);
bool veilUiRibbonUpdate(VeilUiRibbon *ribbon, double dt, bool reducedMotion);
void veilUiRibbonClearQuick(VeilUiRibbon *ribbon);
void veilUiRibbonAddQuick(
	VeilUiRibbon *ribbon,
	int id,
	VeilIconKind icon,
	const char *tooltip,
	bool enabled,
	bool active
);
int veilUiRibbonAddTab(VeilUiRibbon *ribbon, const char *label);
void veilUiRibbonClearTabItems(VeilUiRibbon *ribbon, int tabIndex);
void veilUiRibbonAddItem(
	VeilUiRibbon *ribbon,
	int tabIndex,
	int id,
	VeilIconKind icon,
	const char *label,
	bool enabled,
	bool active,
	bool danger,
	bool startGroup
);
double veilUiRibbonHeight(const VeilUiRibbon *ribbon);
VeilUiRibbonHitKind veilUiRibbonHitTest(
	const VeilUiRibbon *ribbon,
	double winW,
	double mx,
	double my,
	int *outIndex,
	int *outActionId
);
bool veilUiRibbonUpdateHover(VeilUiRibbon *ribbon, double winW, double mx, double my);
const char *veilUiRibbonHoveredTooltip(const VeilUiRibbon *ribbon);
void veilUiRibbonRender(VeilCanvas *c, const VeilTokens *t, const VeilUiRibbon *ribbon, double winW);

int veilUiRibbonSerializeStrip(const VeilUiRibbon *ribbon, char *outBuf, size_t outSize);
bool veilUiRibbonDeserializeStrip(VeilUiRibbon *outRibbon, const char *data, size_t len);
VeilUiRibbonHitKind veilUiRibbonHitTestStrip(
	const VeilUiRibbon *ribbon,
	double stripW,
	double stripH,
	double rightReserveW,
	double mx,
	double my,
	int *outIndex,
	int *outActionId
);
bool veilUiRibbonUpdateStripHover(
	VeilUiRibbon *ribbon,
	double stripW,
	double stripH,
	double rightReserveW,
	double mx,
	double my
);
void veilUiRibbonRenderStrip(
	VeilCanvas *c,
	const VeilTokens *t,
	const VeilUiRibbon *ribbon,
	double stripW,
	double stripH,
	double rightReserveW,
	bool windowActive,
	bool drawBackground,
	const char *titleOverride
);

#endif
