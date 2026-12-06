#ifndef VEIL_WM_INPUT_H
#define VEIL_WM_INPUT_H

#include "wm/wmState.h"

void wmInputInit(WmState *state);
void wmInputShutdown(WmState *state);
void wmInputGrabKeys(WmState *state);
void wmInputSyncEdgeStrips(WmState *state);
void wmInputStartMove(WmState *state, WmClient *client, int rootX, int rootY);
void wmInputStartResize(WmState *state, WmClient *client, WmFrameHit edge, int rootX, int rootY);
void wmInputCancelDrag(WmState *state);

void wmInputHandleKeyPress(WmState *state, const XKeyEvent *ev);
void wmInputHandleKeyRelease(WmState *state, const XKeyEvent *ev);
void wmInputLayoutGestureTick(WmState *state);
int wmInputLayoutGesturePollMs(WmState *state);
void wmInputCancelLayoutGesture(WmState *state);
void wmInputHandleButtonPress(WmState *state, const XButtonEvent *ev);
void wmInputHandleButtonRelease(WmState *state, const XButtonEvent *ev);
void wmInputHandleMotionNotify(WmState *state, const XMotionEvent *ev);
void wmInputHandleLeaveNotify(WmState *state, const XCrossingEvent *ev);
void wmInputHandleSyncAlarm(WmState *state);
void wmInputPumpSyncResize(WmState *state);

#endif
