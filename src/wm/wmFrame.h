#ifndef VEIL_WM_FRAME_H
#define VEIL_WM_FRAME_H

#include "wm/wmState.h"

int wmFrameTitleHeight(const WmClient *client);
void wmFrameExtents(const WmClient *client, int *left, int *right, int *top, int *bottom);
void wmFrameCreate(WmState *state, WmClient *client, WmRect rect, int clientDepth);
void wmFrameInitCursors(WmState *state);
void wmFrameFreeCursors(WmState *state);
WmFrameHit wmFrameHitTest(const WmClient *client, int localX, int localY);
void wmFrameApplyCursor(WmState *state, const WmClient *client, WmFrameHit hit);
void wmFrameEnsureSurfaces(WmState *state, WmClient *client);
void wmFrameDestroySurfaces(WmClient *client);
void wmFrameRender(WmState *state, WmClient *client);

#endif
