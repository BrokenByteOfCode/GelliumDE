#define _POSIX_C_SOURCE 200809L

#include "services/system/veilSystem.h"
#include "services/system/veilKeyboard.h"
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

static bool refreshVolume(VeilState *state)
{
	char buf[256];
	if (veilExecRunCapture("wpctl get-volume @DEFAULT_AUDIO_SINK@ 2>/dev/null", buf, (int)sizeof(buf)))
	{
		double vol = 0.0;
		if (sscanf(buf, "Volume: %lf", &vol) == 1)
		{
			int pct = (int)(vol * 100.0 + 0.5);
			if (pct < 0)
			{
				pct = 0;
			}

			if (pct > 150)
			{
				pct = 150;
			}

			state->metrics.volumePercent = pct;
			state->metrics.volumeMuted = strstr(buf, "MUTED") != NULL;
			return true;
		}
	}

	bool ok = false;
	if (veilExecRunCapture("pactl get-sink-volume @DEFAULT_SINK@ 2>/dev/null", buf, (int)sizeof(buf)))
	{
		char *pctPos = strchr(buf, '%');
		if (pctPos != NULL)
		{
			char *start = pctPos;
			while (start > buf && isdigit((unsigned char)*(start - 1)))
			{
				start--;
			}

			state->metrics.volumePercent = atoi(start);
			ok = true;
		}
	}

	if (veilExecRunCapture("pactl get-sink-mute @DEFAULT_SINK@ 2>/dev/null", buf, (int)sizeof(buf)))
	{
		state->metrics.volumeMuted = strstr(buf, "yes") != NULL;
		ok = true;
	}
	return ok;
}

static void refreshNetwork(VeilState *state)
{
	state->metrics.networkConnected = false;
	state->metrics.wifiEnabled = false;
	state->metrics.networkKind = VEIL_NET_OFFLINE;
	state->metrics.wifiSignal = 0;
	snprintf(state->metrics.networkName, sizeof(state->metrics.networkName), "Offline");

	char radio[64];
	if (veilExecRunCapture("nmcli radio wifi 2>/dev/null", radio, (int)sizeof(radio)))
	{
		state->metrics.wifiEnabled = strncmp(radio, "enabled", 7) == 0;
	}

	char buf[512];
	if (!veilExecRunCapture("nmcli -t -f TYPE,STATE,CONNECTION dev 2>/dev/null", buf, (int)sizeof(buf)))
	{
		return;
	}

	char *savePtr = NULL;
	char *line = strtok_r(buf, "\n", &savePtr);
	while (line != NULL)
	{
		char *c1 = strchr(line, ':');
		if (c1 != NULL)
		{
			*c1 = '\0';
			char *c2 = strchr(c1 + 1, ':');
			if (c2 != NULL)
			{
				*c2 = '\0';
				const char *type = line;
				const char *connState = c1 + 1;
				const char *connName = c2 + 1;
				if (strcmp(connState, "connected") == 0 &&
					(strcmp(type, "wifi") == 0 || strcmp(type, "ethernet") == 0))
				{
					state->metrics.networkConnected = true;
					state->metrics.networkKind = strcmp(type, "ethernet") == 0 ? VEIL_NET_ETHERNET : VEIL_NET_WIFI;
					snprintf(
						state->metrics.networkName,
						sizeof(state->metrics.networkName),
						"%s",
						connName[0] != '\0' ? connName : type
					);
					break;
				}
			}
		}

		line = strtok_r(NULL, "\n", &savePtr);
	}

	if (state->metrics.networkKind == VEIL_NET_WIFI)
	{
		char wifiBuf[512];
		if (veilExecRunCapture("nmcli -t -f IN-USE,SIGNAL dev wifi 2>/dev/null", wifiBuf, (int)sizeof(wifiBuf)))
		{
			char *wSave = NULL;
			char *wLine = strtok_r(wifiBuf, "\n", &wSave);
			while (wLine != NULL)
			{
				if (wLine[0] == '*' && wLine[1] == ':')
				{
					int sig = atoi(wLine + 2);
					if (sig < 0)
					{
						sig = 0;
					}

					if (sig > 100)
					{
						sig = 100;
					}

					state->metrics.wifiSignal = sig;
					break;
				}

				wLine = strtok_r(NULL, "\n", &wSave);
			}
		}
	}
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
		if (strncmp(ent->d_name, "BAT", 3) != 0)
		{
			continue;
		}

		char capPath[VEIL_PATH_MAX];
		char statPath[VEIL_PATH_MAX];
		snprintf(capPath, sizeof(capPath), "/sys/class/power_supply/%s/capacity", ent->d_name);
		snprintf(statPath, sizeof(statPath), "/sys/class/power_supply/%s/status", ent->d_name);

		FILE *f = fopen(capPath, "r");
		if (f != NULL)
		{
			int pct = 0;
			if (fscanf(f, "%d", &pct) == 1)
			{
				state->metrics.hasBattery = true;
				state->metrics.batteryPercent = pct;
			}

			fclose(f);
		}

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
	int tick = 0;

	while (gSysThreadRunning)
	{
		bool volOk = refreshVolume(&local);
		if (tick % 8 == 0)
		{
			refreshNetwork(&local);
			refreshBattery(&local);
		}
		tick++;

		pthread_mutex_lock(&gSysMutex);
		bool changed = (gSysSnapshot.volumePercent != local.metrics.volumePercent) ||
			(gSysSnapshot.volumeMuted != local.metrics.volumeMuted) ||
			(tick == 1) ||
			((tick - 1) % 8 == 0);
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

		int sleepSlices = volOk ? 10 : 80;
		for (int i = 0; i < sleepSlices && gSysThreadRunning; i++)
		{
			struct timespec ts = { 0, 50000000L };
			nanosleep(&ts, NULL);
		}
	}

	return NULL;
}

void veilSystemStartAsync(VeilState *state)
{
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

	char cmd[128];
	snprintf(cmd, sizeof(cmd), "wpctl set-volume @DEFAULT_AUDIO_SINK@ %d%% 2>/dev/null || pactl set-sink-volume @DEFAULT_SINK@ %d%% 2>/dev/null", percent, percent);
	veilExecSpawnDetached(cmd);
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
	veilExecSpawnDetached("wpctl set-mute @DEFAULT_AUDIO_SINK@ toggle 2>/dev/null || pactl set-sink-mute @DEFAULT_SINK@ toggle 2>/dev/null");
	state->metrics.volumeMuted = !state->metrics.volumeMuted;
	gLocalVolGraceUntil = sysNowSec() + 0.45;
	state->needsRedraw = true;
}

void veilSystemToggleWifi(VeilState *state)
{
	if (state->metrics.wifiEnabled)
	{
		veilExecSpawnDetached("nmcli radio wifi off 2>/dev/null");
		state->metrics.wifiEnabled = false;
	}
	else
	{
		veilExecSpawnDetached("nmcli radio wifi on 2>/dev/null");
		state->metrics.wifiEnabled = true;
	}

	state->needsRedraw = true;
}
