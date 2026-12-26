#ifndef VEIL_KEYS_SYNC_H
#define VEIL_KEYS_SYNC_H

#include "state/veilConfig.h"


#include <X11/Xlib.h>
#include <stdbool.h>

void veilKeysSyncWrite(const VeilConfig *config);
bool veilKeysFormatEvent(const XKeyEvent *ev, char *outBuf, int outSize);
void veilKeysFormatDisplay(const char *bind, char *outBuf, int outSize);

#endif
