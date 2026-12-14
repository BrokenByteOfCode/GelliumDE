#ifndef WM_COMP_CORE_INTERNAL_H
#define WM_COMP_CORE_INTERNAL_H

#include "wm/comp/wmCompInternal.h"

double wmCompMonotonicSec(void);
void wmCompMarkDirtyRect(WmComp *comp, int x, int y, int w, int h);
void wmCompMarkFullDirty(WmComp *comp);
void wmCompMarkWindowDirty(WmComp *comp, const WmCompWindow *w);
int wmCompFindWindowIndex(const WmComp *comp, Window win);
void wmCompReleaseWindowPixmap(WmComp *comp, WmCompWindow *w);
void wmCompReleaseWindowResources(WmComp *comp, WmCompWindow *w);
void wmCompAddWindow(WmState *state, WmComp *comp, Window win, bool initialScan);
void wmCompRemoveWindowAt(WmComp *comp, int idx, bool spawnCloseGhost);
void wmCompRestackWindow(WmComp *comp, Window win, Window aboveWin);
void wmCompRaiseWindowToTop(WmComp *comp, Window win);

void wmCompClassifyWindowRules(WmState *state, WmComp *comp, WmCompWindow *w);
void wmCompSyncWindowTextures(WmComp *comp);
void wmCompUpdateUnredirect(const WmState *state, WmComp *comp, bool anyAnimating);
void wmCompPublishPerfProperty(WmComp *comp, double nowSec, double frameMs, double texMs, double renderMs);

#endif
