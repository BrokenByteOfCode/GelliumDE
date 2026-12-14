#ifndef VEIL_POWER_H
#define VEIL_POWER_H

#include <X11/Xlib.h>
#include <stdbool.h>

typedef enum
{
	VEIL_BRIGHTNESS_NONE = 0,
	VEIL_BRIGHTNESS_HARDWARE = 1,
	VEIL_BRIGHTNESS_SOFTWARE_GAMMA = 2
} VeilBrightnessBackend;

void veilPowerInit(Display *display, Window root);
VeilBrightnessBackend veilPowerGetBrightnessBackend(void);
const char *veilPowerBrightnessBackendLabel(void);
bool veilPowerReadHardwareBrightness(double *percentOut);
bool veilPowerSetBrightness(Display *display, Window root, double percent);
void veilPowerApplyDisplayTimeout(Display *display, int minutes);
void veilPowerTick(Display *display, int sleepMinutes, double nowSec, const char *suspendCommand);
void veilPowerScreenOffNow(Display *display);
void veilPowerSuspendNow(const char *customCommand);
void veilPowerRebootNow(const char *customCommand);
void veilPowerPoweroffNow(const char *customCommand);

#endif
