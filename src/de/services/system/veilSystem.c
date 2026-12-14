#define _POSIX_C_SOURCE 200809L

#include "services/system/veilSystem.h"
#include "services/system/veilAudioBackend.h"
#include "services/system/veilKeyboard.h"
#include "services/system/veilNetworkBackend.h"
#include "utils/veilExec.h"

#include <X11/XKBlib.h>
#include <ctype.h>
#include <dirent.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static pthread_t gSysThread;
static pthread_mutex_t gSysMutex = PTHREAD_MUTEX_INITIALIZER;
static volatile bool gSysThreadRunning = false;
static bool gSysThreadStarted = false;
static bool gSysSnapshotDirty = false;
static VeilSystemMetrics gSysSnapshot;
static double gLocalVolGraceUntil = 0.0;
static char gAudioBackendPref[VEIL_NAME_MAX] = "";
static char gNetworkBackendPref[VEIL_NAME_MAX] = "";
static char gWifiToggleCmd[VEIL_CMD_MAX] = "";
static VeilAudioBackendKind gDetectedAudio = VEIL_AUDIO_AUTO;
static VeilNetworkBackendKind gDetectedNetwork = VEIL_NET_BACKEND_AUTO;

static double sysNowSec(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

void veilSystemRefreshClock(VeilState *state)
{
	time_t now = time(NULL);
	struct tm local;
	if (localtime_r(&now, &local) == NULL)
	{
		return;
	}

	strftime(state->metrics.clockText, sizeof(state->metrics.clockText), "%H:%M", &local);
	strftime(state->metrics.dateText, sizeof(state->metrics.dateText), "%a %b %d", &local);
}

static bool refreshVolume(VeilState *state, const char *audioPref)
{
	int pct = state->metrics.volumePercent;
	bool muted = state->metrics.volumeMuted;
	VeilAudioBackendKind active = VEIL_AUDIO_AUTO;
	if (!veilAudioQuery(audioPref, &pct, &muted, &active))
	{
		return false;
	}
	state->metrics.volumePercent = pct;
	state->metrics.volumeMuted = muted;
	pthread_mutex_lock(&gSysMutex);
	gDetectedAudio = active;
	pthread_mutex_unlock(&gSysMutex);
	return true;
}

static void refreshNetwork(VeilState *state, const char *netPref)
{
	VeilNetworkStatus status;
	VeilNetworkBackendKind active = VEIL_NET_BACKEND_AUTO;
	veilNetworkQuery(netPref, &status, &active);

	state->metrics.networkConnected = status.connected;
	state->metrics.wifiEnabled = status.wifiEnabled;
	state->metrics.networkKind = status.kind;
	state->metrics.wifiSignal = status.wifiSignal;
	snprintf(state->metrics.networkName, sizeof(state->metrics.networkName), "%s", status.name);

	pthread_mutex_lock(&gSysMutex);
	gDetectedNetwork = active;
	pthread_mutex_unlock(&gSysMutex);
}

static bool readSysfsInt(const char *path, long *outVal)
{
	FILE *f = fopen(path, "r");
	if (f == NULL)
	{
		return false;
	}
	long val = 0;
	bool ok = (fscanf(f, "%ld", &val) == 1);
	fclose(f);
	if (ok && outVal != NULL)
	{
		*outVal = val;
	}
	return ok;
}

static void refreshBattery(VeilState *state)
{
	state->metrics.hasBattery = false;
	DIR *dir = opendir("/sys/class/power_supply");
	if (dir == NULL)
	{
		return;
	}

	struct dirent *ent = NULL;
	while ((ent = readdir(dir)) != NULL)
	{
		if (ent->d_name[0] == '.')
		{
			continue;
		}

		char typePath[VEIL_PATH_MAX];
		snprintf(typePath, sizeof(typePath), "/sys/class/power_supply/%s/type", ent->d_name);
		FILE *tf = fopen(typePath, "r");
		if (tf == NULL)
		{
			continue;
		}
		char typeBuf[32] = "";
		if (fgets(typeBuf, (int)sizeof(typeBuf), tf) == NULL)
		{
			fclose(tf);
			continue;
		}
		fclose(tf);
		if (strncmp(typeBuf, "Battery", 7) != 0)
		{
			continue;
		}

		char scopePath[VEIL_PATH_MAX];
		snprintf(scopePath, sizeof(scopePath), "/sys/class/power_supply/%s/scope", ent->d_name);
		FILE *scf = fopen(scopePath, "r");
		if (scf != NULL)
		{
			char scopeBuf[32] = "";
			if (fgets(scopeBuf, (int)sizeof(scopeBuf), scf) != NULL && strncmp(scopeBuf, "Device", 6) == 0)
			{
				fclose(scf);
				continue;
			}
			fclose(scf);
		}

		char capPath[VEIL_PATH_MAX];
		snprintf(capPath, sizeof(capPath), "/sys/class/power_supply/%s/capacity", ent->d_name);
		long pct = 0;
		if (readSysfsInt(capPath, &pct))
		{
			state->metrics.hasBattery = true;
			state->metrics.batteryPercent = (int)pct;
		}
		else
		{
			char nowPath[VEIL_PATH_MAX];
			char fullPath[VEIL_PATH_MAX];
			long nowVal = 0;
			long fullVal = 0;
			snprintf(nowPath, sizeof(nowPath), "/sys/class/power_supply/%s/energy_now", ent->d_name);
			snprintf(fullPath, sizeof(fullPath), "/sys/class/power_supply/%s/energy_full", ent->d_name);
			if (!readSysfsInt(nowPath, &nowVal) || !readSysfsInt(fullPath, &fullVal))
			{
				snprintf(nowPath, sizeof(nowPath), "/sys/class/power_supply/%s/charge_now", ent->d_name);
				snprintf(fullPath, sizeof(fullPath), "/sys/class/power_supply/%s/charge_full", ent->d_name);
			}
			if (readSysfsInt(nowPath, &nowVal) && readSysfsInt(fullPath, &fullVal) && fullVal > 0)
			{
				int computed = (int)((nowVal * 100L) / fullVal);
				if (computed < 0)
				{
					computed = 0;
				}
				if (computed > 100)
				{
					computed = 100;
				}
				state->metrics.hasBattery = true;
				state->metrics.batteryPercent = computed;
			}
		}

		char statPath[VEIL_PATH_MAX];
		snprintf(statPath, sizeof(statPath), "/sys/class/power_supply/%s/status", ent->d_name);
		FILE *sf = fopen(statPath, "r");
		if (sf != NULL)
		{
			char statusBuf[64];
			if (fgets(statusBuf, (int)sizeof(statusBuf), sf) != NULL)
			{
				state->metrics.batteryCharging = strncmp(statusBuf, "Charging", 8) == 0;
			}
			fclose(sf);
		}

		if (state->metrics.hasBattery)
		{
			break;
		}
	}

	closedir(dir);
}

void veilSystemRefreshKeyboard(VeilState *state)
{
	if (state->display == NULL)
	{
		return;
	}

	XkbStateRec xkbState;
	if (XkbGetState(state->display, XkbUseCoreKbd, &xkbState) != Success)
	{
		return;
	}

	XkbDescPtr desc = XkbAllocKeyboard();
	if (desc == NULL)
	{
		return;
	}

	if (XkbGetNames(state->display, XkbGroupNamesMask, desc) == Success &&
		desc->names != NULL && xkbState.group < XkbNumKbdGroups && desc->names->groups[xkbState.group] != None)
	{
		char *name = XGetAtomName(state->display, desc->names->groups[xkbState.group]);
		if (name != NULL)
		{
			char shortName[8];
			if (strcmp(name, "Russian (Belarus)") == 0 || strncmp(name, "Belarusian", 10) == 0)
			{
				snprintf(shortName, sizeof(shortName), "BE");
			}
			else
			{
				int j = 0;
				for (int i = 0; name[i] != '\0' && j < 2; i++)
				{
					if (isalpha((unsigned char)name[i]))
					{
						shortName[j++] = (char)toupper((unsigned char)name[i]);
					}
				}
				shortName[j] = '\0';
			}

			if (shortName[0] != '\0')
			{
				snprintf(state->metrics.keyboardLayout, sizeof(state->metrics.keyboardLayout), "%s", shortName);
			}

			XFree(name);
		}
	}

	XkbFreeKeyboard(desc, XkbGroupNamesMask, True);
}

void veilSystemCycleKeyboardLayout(VeilState *state)
{
	if (state->display == NULL)
	{
		return;
	}

	XkbStateRec xkbState;
	if (XkbGetState(state->display, XkbUseCoreKbd, &xkbState) != Success)
	{
		return;
	}

	XkbDescPtr desc = XkbAllocKeyboard();
	if (desc == NULL)
	{
		return;
	}

	int groupCount = 0;
	if (XkbGetNames(state->display, XkbGroupNamesMask, desc) == Success && desc->names != NULL)
	{
		for (int i = 0; i < XkbNumKbdGroups; i++)
		{
			if (desc->names->groups[i] != None)
			{
				groupCount++;
			}
		}
	}

	XkbFreeKeyboard(desc, XkbGroupNamesMask, True);

	if (groupCount > 1)
	{
		unsigned int nextGroup = (unsigned int)((xkbState.group + 1) % groupCount);
		XkbLockGroup(state->display, XkbUseCoreKbd, nextGroup);
		XFlush(state->display);
		veilSystemRefreshKeyboard(state);
	}
}

static void *systemPollThread(void *arg)
{
	(void)arg;
	VeilState local;
	memset(&local, 0, sizeof(local));
	double lastAudioSec = -100.0;
	double lastNetBatSec = -100.0;
	bool volOk = true;
	bool firstTick = true;

	while (gSysThreadRunning)
	{
		double now = sysNowSec();
		char audioPref[VEIL_NAME_MAX];
		char netPref[VEIL_NAME_MAX];
		pthread_mutex_lock(&gSysMutex);
		snprintf(audioPref, sizeof(audioPref), "%s", gAudioBackendPref);
		snprintf(netPref, sizeof(netPref), "%s", gNetworkBackendPref);
		pthread_mutex_unlock(&gSysMutex);

		double audioInterval = volOk ? 0.5 : 4.0;
		bool didPoll = false;
		if (firstTick || (now - lastAudioSec) >= audioInterval)
		{
			volOk = refreshVolume(&local, audioPref);
			lastAudioSec = now;
			didPoll = true;
		}
		if (firstTick || (now - lastNetBatSec) >= 4.0)
		{
			refreshNetwork(&local, netPref);
			refreshBattery(&local);
			lastNetBatSec = now;
			didPoll = true;
		}

		if (didPoll)
		{
			pthread_mutex_lock(&gSysMutex);
			bool changed = firstTick ||
				(gSysSnapshot.volumePercent != local.metrics.volumePercent) ||
				(gSysSnapshot.volumeMuted != local.metrics.volumeMuted) ||
				(gSysSnapshot.networkConnected != local.metrics.networkConnected) ||
				(gSysSnapshot.wifiEnabled != local.metrics.wifiEnabled) ||
				(gSysSnapshot.networkKind != local.metrics.networkKind) ||
				(gSysSnapshot.wifiSignal != local.metrics.wifiSignal) ||
				(strcmp(gSysSnapshot.networkName, local.metrics.networkName) != 0) ||
				(gSysSnapshot.hasBattery != local.metrics.hasBattery) ||
				(gSysSnapshot.batteryPercent != local.metrics.batteryPercent) ||
				(gSysSnapshot.batteryCharging != local.metrics.batteryCharging);
			gSysSnapshot.volumePercent = local.metrics.volumePercent;
			gSysSnapshot.volumeMuted = local.metrics.volumeMuted;
			gSysSnapshot.networkConnected = local.metrics.networkConnected;
			gSysSnapshot.wifiEnabled = local.metrics.wifiEnabled;
			gSysSnapshot.networkKind = local.metrics.networkKind;
			gSysSnapshot.wifiSignal = local.metrics.wifiSignal;
			snprintf(gSysSnapshot.networkName, sizeof(gSysSnapshot.networkName), "%s", local.metrics.networkName);
			gSysSnapshot.hasBattery = local.metrics.hasBattery;
			gSysSnapshot.batteryPercent = local.metrics.batteryPercent;
			gSysSnapshot.batteryCharging = local.metrics.batteryCharging;
			if (changed)
			{
				gSysSnapshotDirty = true;
			}
			pthread_mutex_unlock(&gSysMutex);
			firstTick = false;
		}

		struct timespec ts = { 0, 50000000L };
		nanosleep(&ts, NULL);
	}

	return NULL;
}

void veilSystemUpdateConfig(const VeilConfig *config)
{
	if (config == NULL)
	{
		return;
	}
	pthread_mutex_lock(&gSysMutex);
	snprintf(gAudioBackendPref, sizeof(gAudioBackendPref), "%s", config->audioBackend);
	snprintf(gNetworkBackendPref, sizeof(gNetworkBackendPref), "%s", config->networkBackend);
	snprintf(gWifiToggleCmd, sizeof(gWifiToggleCmd), "%s", config->wifiToggleCommand);
	pthread_mutex_unlock(&gSysMutex);
}

void veilSystemStartAsync(VeilState *state)
{
	veilSystemUpdateConfig(&state->config);
	veilSystemRefreshClock(state);
	if (state->config.keyboardLayoutsConfigured)
	{
		veilKeyboardLayoutApplyConfig(state);
	}
	veilSystemRefreshKeyboard(state);

	pthread_mutex_lock(&gSysMutex);
	gSysSnapshot = state->metrics;
	gSysSnapshotDirty = false;
	pthread_mutex_unlock(&gSysMutex);

	gSysThreadRunning = true;
	if (pthread_create(&gSysThread, NULL, systemPollThread, NULL) == 0)
	{
		gSysThreadStarted = true;
	}
	else
	{
		gSysThreadRunning = false;
	}
}

void veilSystemStopAsync(void)
{
	if (gSysThreadStarted)
	{
		gSysThreadRunning = false;
		pthread_join(gSysThread, NULL);
		gSysThreadStarted = false;
	}
}

bool veilSystemSyncSnapshot(VeilState *state)
{
	bool changed = false;
	pthread_mutex_lock(&gSysMutex);
	if (gSysSnapshotDirty)
	{
		if (sysNowSec() >= gLocalVolGraceUntil)
		{
			state->metrics.volumePercent = gSysSnapshot.volumePercent;
			state->metrics.volumeMuted = gSysSnapshot.volumeMuted;
		}
		state->metrics.networkConnected = gSysSnapshot.networkConnected;
		state->metrics.wifiEnabled = gSysSnapshot.wifiEnabled;
		state->metrics.networkKind = gSysSnapshot.networkKind;
		state->metrics.wifiSignal = gSysSnapshot.wifiSignal;
		snprintf(state->metrics.networkName, sizeof(state->metrics.networkName), "%s", gSysSnapshot.networkName);
		state->metrics.hasBattery = gSysSnapshot.hasBattery;
		state->metrics.batteryPercent = gSysSnapshot.batteryPercent;
		state->metrics.batteryCharging = gSysSnapshot.batteryCharging;
		gSysSnapshotDirty = false;
		changed = true;
	}

	pthread_mutex_unlock(&gSysMutex);
	return changed;
}

void veilSystemRefreshAll(VeilState *state)
{
	veilSystemRefreshClock(state);
	veilSystemRefreshKeyboard(state);
	veilSystemSyncSnapshot(state);
}

void veilSystemSetVolume(VeilState *state, int percent)
{
	if (percent < 0)
	{
		percent = 0;
	}

	if (percent > 100)
	{
		percent = 100;
	}

	char audioPref[VEIL_NAME_MAX];
	VeilAudioBackendKind detected;
	pthread_mutex_lock(&gSysMutex);
	snprintf(audioPref, sizeof(audioPref), "%s", gAudioBackendPref);
	detected = gDetectedAudio;
	pthread_mutex_unlock(&gSysMutex);

	veilAudioSetVolume(audioPref, detected, percent);
	state->metrics.volumePercent = percent;
	state->metrics.volumeMuted = false;
	gLocalVolGraceUntil = sysNowSec() + 0.45;
	state->needsRedraw = true;
}

void veilSystemAdjustVolume(VeilState *state, int delta)
{
	veilSystemSetVolume(state, state->metrics.volumePercent + delta);
}

void veilSystemToggleMute(VeilState *state)
{
	char audioPref[VEIL_NAME_MAX];
	VeilAudioBackendKind detected;
	pthread_mutex_lock(&gSysMutex);
	snprintf(audioPref, sizeof(audioPref), "%s", gAudioBackendPref);
	detected = gDetectedAudio;
	pthread_mutex_unlock(&gSysMutex);

	veilAudioToggleMute(audioPref, detected);
	state->metrics.volumeMuted = !state->metrics.volumeMuted;
	gLocalVolGraceUntil = sysNowSec() + 0.45;
	state->needsRedraw = true;
}

void veilSystemToggleWifi(VeilState *state)
{
	char netPref[VEIL_NAME_MAX];
	char toggleCmd[VEIL_CMD_MAX];
	VeilNetworkBackendKind detected;
	pthread_mutex_lock(&gSysMutex);
	snprintf(netPref, sizeof(netPref), "%s", gNetworkBackendPref);
	snprintf(toggleCmd, sizeof(toggleCmd), "%s", gWifiToggleCmd);
	detected = gDetectedNetwork;
	pthread_mutex_unlock(&gSysMutex);

	veilNetworkToggleWifi(netPref, detected, toggleCmd, state->metrics.wifiEnabled);
	state->metrics.wifiEnabled = !state->metrics.wifiEnabled;
	state->needsRedraw = true;
}
