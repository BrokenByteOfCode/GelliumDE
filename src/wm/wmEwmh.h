#ifndef VEIL_WM_EWMH_H
#define VEIL_WM_EWMH_H

#include "wm/wmState.h"

void wmEwmhInit(WmState *state);
void wmEwmhShutdown(WmState *state, bool preserveActiveWindow);
void wmEwmhPublishClientList(WmState *state);
void wmEwmhPublishActiveWindow(WmState *state);
void wmEwmhPublishCurrentDesktop(WmState *state);
void wmEwmhPublishWorkarea(WmState *state);
void wmEwmhPublishClientState(WmState *state, const WmClient *client);
void wmEwmhSetWmState(WmState *state, Window win, long icccmState);
long wmEwmhGetWmState(WmState *state, Window win);
void wmEwmhReadClientProperties(WmState *state, WmClient *client);
void wmEwmhReadTitle(WmState *state, WmClient *client);
bool wmEwmhReadStrut(WmState *state, WmClient *client);
void wmEwmhReadSizeHints(WmState *state, WmClient *client);
WmRect wmEwmhWorkAreaForMonitor(const WmState *state, int monitorIndex);
void wmEwmhSendConfigureNotify(WmState *state, const WmClient *client);
void wmEwmhSendProtocol(WmState *state, Window win, Atom protocol);
bool wmEwmhReadRibbon(WmState *state, WmClient *client);
void wmEwmhSendRibbonEvent(WmState *state, Window win, long kind, long value);

#endif
