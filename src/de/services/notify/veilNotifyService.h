#ifndef VEIL_NOTIFY_SERVICE_H
#define VEIL_NOTIFY_SERVICE_H

#include "state/veilStateFwd.h"

#include <stdbool.h>

bool veilNotifyServiceInit(VeilState *state);
void veilNotifyServicePoll(VeilState *state);
void veilNotifyServiceShutdown(void);
int veilNotifyServiceGetFd(void);
void veilNotifyServicePushLocal(VeilState *state, const char *appName, const char *summary, const char *body, double timeoutSec);

#endif
