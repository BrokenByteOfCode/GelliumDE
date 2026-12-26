#ifndef VEIL_APPS_H
#define VEIL_APPS_H

#include "state/veilStateFwd.h"
#include "renderer/veilImage.h"

void veilAppsLoadAll(VeilState *state);
void veilAppsSeedDefaultPins(VeilState *state);
VeilImage *veilAppsGetIcon(VeilState *state, int appIndex);
void veilAppsLaunch(const VeilAppEntry *app);
void veilAppsLaunchCommand(const char *execCmd);
int veilAppsSearch(const VeilState *state, const char *query, int *outIndices, int maxOut);

#endif
