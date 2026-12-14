#ifndef VEIL_WM_COMP_H
#define VEIL_WM_COMP_H

#include "wm/wmState.h"

#include <X11/Xlib.h>
#include <stdbool.h>

typedef struct WmComp WmComp;

bool wmCompInit(WmState *state);
void wmCompShutdown(WmState *state);
void wmCompReloadConfig(WmState *state);
void wmCompHandleResizeScreen(WmState *state);
bool wmCompHandleEvent(WmState *state, const XEvent *ev);
void wmCompNotifyMinimize(WmState *state, Window topWin);
void wmCompNotifyRestore(WmState *state, Window topWin);
void wmCompNotifyClose(WmState *state, Window topWin);
void wmCompNotifyClientChanged(WmState *state, Window topWin);
void wmCompNotifyGeometryAnimate(WmState *state, Window topWin);
void wmCompSyncStackOrder(WmState *state, const Window *order, int count);
int wmCompCollectTopOverrideRedirects(const WmState *state, Window *out, int maxOut);
int wmCompCollectDockOverrideRedirects(const WmState *state, Window *out, int maxOut);
bool wmCompHasPendingWork(const WmState *state);
void wmCompTickAndRender(WmState *state, double nowSec);
const char *wmCompBackendName(const WmState *state);

#endif
