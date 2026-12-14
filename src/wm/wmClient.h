#ifndef VEIL_WM_CLIENT_H
#define VEIL_WM_CLIENT_H

#include "wm/wmState.h"

WmClient *wmClientFind(WmState *state, Window clientWin);
WmClient *wmClientFindByFrame(WmState *state, Window frameWin);
WmClient *wmClientFindAny(WmState *state, Window anyWin);
bool wmClientIsVisible(const WmState *state, const WmClient *client);
int wmClientMonitorIndex(const WmState *state, const WmClient *client);
void wmClientFocusTopVisible(WmState *state);
void wmClientSaveFloatingRect(WmClient *client);

void wmClientManage(WmState *state, Window win, bool isStartupScan);
void wmClientUnmanage(WmState *state, Window win, bool destroyed);
void wmClientUnmanageAll(WmState *state, bool isRestart);
void wmClientSyncDecoration(WmState *state, WmClient *client);

void wmClientFocus(WmState *state, WmClient *client);
void wmClientUpdateButtonGrabs(WmState *state, Window win, bool isActive);
void wmClientRestack(WmState *state);
void wmClientRaise(WmState *state, Window clientWin);
void wmClientSetRect(WmState *state, WmClient *client, WmRect rect, bool clampHints);
void wmClientToggleMaximize(WmState *state, WmClient *client);
void wmClientSetMaximized(WmState *state, WmClient *client, bool maximized);
void wmClientSetFullscreen(WmState *state, WmClient *client, bool fullscreen);
void wmClientMinimize(WmState *state, WmClient *client);
void wmClientRestore(WmState *state, WmClient *client);
void wmClientClose(WmState *state, WmClient *client);
void wmClientSnap(WmState *state, WmClient *client, WmSnapZone zone);
void wmClientUnsnap(WmState *state, WmClient *client);
void wmClientMoveToMonitor(WmState *state, WmClient *client, int delta);
void wmClientNudge(WmState *state, WmClient *client, int dx, int dy);
void wmClientCycleFocus(WmState *state, int direction);
void wmClientRerenderAll(WmState *state);
void wmClientReclampMonitors(WmState *state);

void wmClientHandleConfigureRequest(WmState *state, const XConfigureRequestEvent *ev);
void wmClientHandleClientMessage(WmState *state, const XClientMessageEvent *ev);
void wmClientHandlePropertyNotify(WmState *state, const XPropertyEvent *ev);

#endif
