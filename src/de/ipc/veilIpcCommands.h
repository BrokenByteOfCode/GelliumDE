#ifndef VEIL_IPC_COMMANDS_H
#define VEIL_IPC_COMMANDS_H

#include "state/veilStateFwd.h"

#include <stdbool.h>

typedef void (*VeilResumeFn)(VeilState *state);

void veilIpcDispatch(VeilState *state, const char *cmd, VeilResumeFn onResume, char *replyOut, int replySize);
void veilIpcLaunchSettings(VeilState *state, int monitorIndex);
bool veilIpcIsLocatorOpen(VeilState *state);
int veilIpcLocatorMonitor(VeilState *state);
void veilIpcCloseLocator(VeilState *state);
void veilIpcToggleLocator(VeilState *state, int monitorIndex);

#endif
