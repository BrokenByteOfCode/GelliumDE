#ifndef VEIL_SYSTEM_H
#define VEIL_SYSTEM_H

#include "state/veilStateFwd.h"
#include "state/veilConfig.h"

#include <stdbool.h>

void veilSystemStartAsync(VeilState *state);
void veilSystemStopAsync(void);
void veilSystemUpdateConfig(const VeilConfig *config);
bool veilSystemSyncSnapshot(VeilState *state);
void veilSystemRefreshClock(VeilState *state);
void veilSystemRefreshAll(VeilState *state);
void veilSystemRefreshKeyboard(VeilState *state);
void veilSystemCycleKeyboardLayout(VeilState *state);
void veilSystemSetVolume(VeilState *state, int percent);
void veilSystemAdjustVolume(VeilState *state, int delta);
void veilSystemToggleMute(VeilState *state);
void veilSystemToggleWifi(VeilState *state);

#endif
