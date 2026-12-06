#define _POSIX_C_SOURCE 200809L

#include "services/power/veilPower.h"

#include <X11/extensions/Xrandr.h>
#include <X11/extensions/dpms.h>
#include <X11/extensions/sync.h>
#include <dirent.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define POWER_MIN_BRIGHTNESS 15.0
#define POWER_MAX_BRIGHTNESS 100.0

static VeilBrightnessBackend gBackend = VEIL_BRIGHTNESS_NONE;
static char gBrightnessPath[512];
static char gBrightnessctlPath[128];
static long gMaxBrightness = 0;
static bool gDirectSysfsWrite = false;
static XSyncCounter gIdleCounter = None;
static double gLastSuspendSec = -1000.0;

static double clampBrightness(double percent)
{
	if (percent < POWER_MIN_BRIGHTNESS)
	{
		return POWER_MIN_BRIGHTNESS;
	}
	if (percent > POWER_MAX_BRIGHTNESS)
	{
		return POWER_MAX_BRIGHTNESS;
	}
	return percent;
}

static bool readLongFromFile(const char *path, long *valueOut)
{
	FILE *f = fopen(path, "r");
	if (f == NULL)
	{
		return false;
	}

	long val = 0;
	bool ok = (fscanf(f, "%ld", &val) == 1);
	fclose(f);
	if (ok && valueOut != NULL)
	{
		*valueOut = val;
	}
	return ok;
}

static void findExecutable(const char *const *candidates, int count, char *outPath, size_t outSize)
{
	outPath[0] = '\0';
	for (int i = 0; i < count; i++)
	{
		if (access(candidates[i], X_OK) == 0)
		{
			snprintf(outPath, outSize, "%s", candidates[i]);
			return;
		}
	}
}

static void spawnDetachedArgv(const char *path, char *const argv[])
{
	pid_t pid = fork();
	if (pid < 0)
	{
		return;
	}
	if (pid == 0)
	{
		if (setsid() < 0)
		{
			_exit(127);
		}
		pid_t grand = fork();
		if (grand != 0)
		{
			_exit(0);
		}
		execv(path, argv);
		_exit(127);
	}
	waitpid(pid, NULL, 0);
}

static bool probeHardwareBacklight(void)
{
	DIR *dir = opendir("/sys/class/backlight");
	if (dir == NULL)
	{
		return false;
	}

	static const char *const kBrightnessctlPaths[] = {
		"/usr/bin/brightnessctl",
		"/usr/local/bin/brightnessctl",
		"/bin/brightnessctl"
	};
	findExecutable(kBrightnessctlPaths, 3, gBrightnessctlPath, sizeof(gBrightnessctlPath));

	struct dirent *ent = NULL;
	bool found = false;
	while ((ent = readdir(dir)) != NULL)
	{
		if (ent->d_name[0] == '.')
		{
			continue;
		}

		char maxPath[512];
		char curPath[512];
		snprintf(maxPath, sizeof(maxPath), "/sys/class/backlight/%s/max_brightness", ent->d_name);
		snprintf(curPath, sizeof(curPath), "/sys/class/backlight/%s/brightness", ent->d_name);

		long maxVal = 0;
		long curVal = 0;
		if (!readLongFromFile(maxPath, &maxVal) || maxVal <= 0)
		{
			continue;
		}
		if (!readLongFromFile(curPath, &curVal))
		{
			continue;
		}

		bool canWrite = (access(curPath, W_OK) == 0);
		if (!canWrite && gBrightnessctlPath[0] == '\0')
		{
			continue;
		}

		snprintf(gBrightnessPath, sizeof(gBrightnessPath), "%s", curPath);
		gMaxBrightness = maxVal;
		gDirectSysfsWrite = canWrite;
		found = true;
		break;
	}

	closedir(dir);
	return found;
}

static bool probeSoftwareGamma(Display *display, Window root)
{
	if (display == NULL || root == None)
	{
		return false;
	}

	int rrEvent = 0;
	int rrError = 0;
	if (!XRRQueryExtension(display, &rrEvent, &rrError))
	{
		return false;
	}

	XRRScreenResources *res = XRRGetScreenResourcesCurrent(display, root);
	if (res == NULL)
	{
		return false;
	}

	bool hasGamma = false;
	for (int i = 0; i < res->ncrtc; i++)
	{
		XRRCrtcInfo *ci = XRRGetCrtcInfo(display, res, res->crtcs[i]);
		if (ci != NULL)
		{
			if (ci->mode != None)
			{
				int size = XRRGetCrtcGammaSize(display, res->crtcs[i]);
				if (size >= 2)
				{
					hasGamma = true;
				}
			}
			XRRFreeCrtcInfo(ci);
		}
		if (hasGamma)
		{
			break;
		}
	}

	XRRFreeScreenResources(res);
	return hasGamma;
}

static void probeIdleCounter(Display *display)
{
	gIdleCounter = None;
	if (display == NULL)
	{
		return;
	}

	int syncEvent = 0;
	int syncError = 0;
	if (!XSyncQueryExtension(display, &syncEvent, &syncError))
	{
		return;
	}

	int count = 0;
	XSyncSystemCounter *counters = XSyncListSystemCounters(display, &count);
	if (counters == NULL)
	{
		return;
	}

	for (int i = 0; i < count; i++)
	{
		if (counters[i].name != NULL && strcmp(counters[i].name, "IDLETIME") == 0)
		{
			gIdleCounter = counters[i].counter;
			break;
		}
	}

	XSyncFreeSystemCounterList(counters);
}

void veilPowerInit(Display *display, Window root)
{
	gBackend = VEIL_BRIGHTNESS_NONE;
	gBrightnessPath[0] = '\0';
	gBrightnessctlPath[0] = '\0';
	gMaxBrightness = 0;
	gDirectSysfsWrite = false;
	gLastSuspendSec = -1000.0;

	if (probeHardwareBacklight())
	{
		gBackend = VEIL_BRIGHTNESS_HARDWARE;
	}
	else if (probeSoftwareGamma(display, root))
	{
		gBackend = VEIL_BRIGHTNESS_SOFTWARE_GAMMA;
	}

	probeIdleCounter(display);
}

VeilBrightnessBackend veilPowerGetBrightnessBackend(void)
{
	return gBackend;
}

const char *veilPowerBrightnessBackendLabel(void)
{
	if (gBackend == VEIL_BRIGHTNESS_HARDWARE)
	{
		return "Hardware Backlight";
	}
	if (gBackend == VEIL_BRIGHTNESS_SOFTWARE_GAMMA)
	{
		return "Software Gamma";
	}
	return "Unavailable";
}

bool veilPowerReadHardwareBrightness(double *percentOut)
{
	if (gBackend != VEIL_BRIGHTNESS_HARDWARE || gMaxBrightness <= 0 || gBrightnessPath[0] == '\0')
	{
		return false;
	}

	long cur = 0;
	if (!readLongFromFile(gBrightnessPath, &cur))
	{
		return false;
	}

	double pct = clampBrightness(((double)cur / (double)gMaxBrightness) * 100.0);
	if (percentOut != NULL)
	{
		*percentOut = pct;
	}
	return true;
}

static bool applySoftwareGamma(Display *display, Window root, double percent)
{
	if (display == NULL || root == None)
	{
		return false;
	}

	XRRScreenResources *res = XRRGetScreenResourcesCurrent(display, root);
	if (res == NULL)
	{
		return false;
	}

	double scale = clampBrightness(percent) / 100.0;
	bool appliedAny = false;

	for (int i = 0; i < res->ncrtc; i++)
	{
		XRRCrtcInfo *ci = XRRGetCrtcInfo(display, res, res->crtcs[i]);
		if (ci == NULL)
		{
			continue;
		}
		if (ci->mode != None)
		{
			int size = XRRGetCrtcGammaSize(display, res->crtcs[i]);
			if (size >= 2)
			{
				XRRCrtcGamma *gamma = XRRAllocGamma(size);
				if (gamma != NULL)
				{
					double denom = (double)(size - 1);
					for (int j = 0; j < size; j++)
					{
						double v = ((double)j / denom) * 65535.0 * scale;
						if (v < 0.0)
						{
							v = 0.0;
						}
						if (v > 65535.0)
						{
							v = 65535.0;
						}
						unsigned short s = (unsigned short)llround(v);
						gamma->red[j] = s;
						gamma->green[j] = s;
						gamma->blue[j] = s;
					}
					XRRSetCrtcGamma(display, res->crtcs[i], gamma);
					XRRFreeGamma(gamma);
					appliedAny = true;
				}
			}
		}
		XRRFreeCrtcInfo(ci);
	}

	XRRFreeScreenResources(res);
	if (appliedAny)
	{
		XFlush(display);
	}
	return appliedAny;
}

bool veilPowerSetBrightness(Display *display, Window root, double percent)
{
	double pct = clampBrightness(percent);

	if (gBackend == VEIL_BRIGHTNESS_HARDWARE)
	{
		if (gDirectSysfsWrite && gMaxBrightness > 0 && gBrightnessPath[0] != '\0')
		{
			long raw = (long)llround((double)gMaxBrightness * (pct / 100.0));
			if (raw < 1)
			{
				raw = 1;
			}
			if (raw > gMaxBrightness)
			{
				raw = gMaxBrightness;
			}
			FILE *f = fopen(gBrightnessPath, "w");
			if (f != NULL)
			{
				fprintf(f, "%ld\n", raw);
				fclose(f);
				return true;
			}
		}
		if (gBrightnessctlPath[0] != '\0')
		{
			char pctArg[16];
			snprintf(pctArg, sizeof(pctArg), "%d%%", (int)llround(pct));
			char *argv[] = { "brightnessctl", "-q", "set", pctArg, NULL };
			spawnDetachedArgv(gBrightnessctlPath, argv);
			return true;
		}
	}

	if (gBackend == VEIL_BRIGHTNESS_SOFTWARE_GAMMA)
	{
		return applySoftwareGamma(display, root, pct);
	}

	return false;
}

void veilPowerApplyDisplayTimeout(Display *display, int minutes)
{
	if (display == NULL)
	{
		return;
	}

	int dpmsEv = 0;
	int dpmsErr = 0;
	bool hasDpms = DPMSQueryExtension(display, &dpmsEv, &dpmsErr) && DPMSCapable(display);

	if (minutes <= 0)
	{
		XSetScreenSaver(display, 0, 0, PreferBlanking, AllowExposures);
		if (hasDpms)
		{
			DPMSDisable(display);
		}
		XFlush(display);
		return;
	}

	int sec = minutes * 60;
	if (sec > 65000)
	{
		sec = 65000;
	}

	XSetScreenSaver(display, sec, 0, PreferBlanking, AllowExposures);
	if (hasDpms)
	{
		DPMSEnable(display);
		DPMSSetTimeouts(display, (CARD16)sec, (CARD16)sec, (CARD16)sec);
	}
	XFlush(display);
}

void veilPowerTick(Display *display, int sleepMinutes, double nowSec)
{
	if (display == NULL || sleepMinutes <= 0 || gIdleCounter == None)
	{
		return;
	}

	XSyncValue val;
	if (!XSyncQueryCounter(display, gIdleCounter, &val))
	{
		return;
	}

	uint64_t hi = (uint64_t)(uint32_t)XSyncValueHigh32(val);
	uint64_t lo = (uint64_t)XSyncValueLow32(val);
	uint64_t idleMs = (hi << 32) | lo;
	uint64_t thresholdMs = (uint64_t)sleepMinutes * 60000ULL;

	if (idleMs >= thresholdMs && (nowSec - gLastSuspendSec) > 30.0)
	{
		gLastSuspendSec = nowSec;
		veilPowerSuspendNow();
	}
}

void veilPowerScreenOffNow(Display *display)
{
	if (display == NULL)
	{
		return;
	}

	int dpmsEv = 0;
	int dpmsErr = 0;
	if (DPMSQueryExtension(display, &dpmsEv, &dpmsErr) && DPMSCapable(display))
	{
		DPMSEnable(display);
		DPMSForceLevel(display, DPMSModeOff);
	}
	else
	{
		XForceScreenSaver(display, ScreenSaverActive);
	}
	XFlush(display);
}

void veilPowerSuspendNow(void)
{
	static const char *const kSuspendBins[] = {
		"/usr/bin/systemctl",
		"/bin/systemctl",
		"/usr/bin/loginctl",
		"/bin/loginctl"
	};

	char binPath[128];
	findExecutable(kSuspendBins, 4, binPath, sizeof(binPath));
	if (binPath[0] == '\0')
	{
		return;
	}

	char *argv[] = { binPath, "suspend", NULL };
	spawnDetachedArgv(binPath, argv);
}
