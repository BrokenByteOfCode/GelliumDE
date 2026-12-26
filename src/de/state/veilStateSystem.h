#ifndef VEIL_STATE_SYSTEM_H
#define VEIL_STATE_SYSTEM_H

#include "state/veilStateFwd.h"
#include "state/veilConfig.h"

#include <stdbool.h>
#include <stdint.h>

#define VEIL_MAX_NOTIFS 8

struct VeilNotification
{
	uint32_t id;
	char appName[128];
	char summary[256];
	char body[512];
	double createdAt;
	double expiresAt;
	double progress;
	bool closing;
};

typedef enum
{
	VEIL_NET_OFFLINE = 0,
	VEIL_NET_ETHERNET = 1,
	VEIL_NET_WIFI = 2
} VeilNetworkKind;

struct VeilSystemMetrics
{
	int volumePercent;
	bool volumeMuted;
	bool networkConnected;
	bool wifiEnabled;
	VeilNetworkKind networkKind;
	int wifiSignal;
	char networkName[128];
	bool hasBattery;
	int batteryPercent;
	bool batteryCharging;
	char keyboardLayout[32];
	char clockText[64];
	char dateText[64];
};

struct VeilLanguageInfo
{
	char id[VEIL_NAME_MAX];
	char name[128];
	char code[16];
};

#endif
