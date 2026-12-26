#ifndef VEIL_NETWORK_BACKEND_H
#define VEIL_NETWORK_BACKEND_H

#include "state/veilStateSystem.h"
#include <stdbool.h>

typedef enum
{
	VEIL_NET_BACKEND_AUTO = 0,
	VEIL_NET_BACKEND_NMCLI = 1,
	VEIL_NET_BACKEND_IWCTL = 2,
	VEIL_NET_BACKEND_CONNMAN = 3,
	VEIL_NET_BACKEND_WPA_CLI = 4,
	VEIL_NET_BACKEND_SYSFS = 5
} VeilNetworkBackendKind;

typedef struct
{
	bool connected;
	bool wifiEnabled;
	VeilNetworkKind kind;
	int wifiSignal;
	char name[VEIL_NAME_MAX];
} VeilNetworkStatus;

VeilNetworkBackendKind veilNetworkParseBackendName(const char *name);
int veilNetworkRssiToPercent(int rssiDbm);
bool veilNetworkParseNmcliDev(const char *text, VeilNetworkStatus *out);
int veilNetworkParseNmcliWifiSignal(const char *text);
bool veilNetworkParseIwctlStationList(const char *text, char *ifaceOut, int ifaceSize);
bool veilNetworkParseIwctlShow(const char *text, VeilNetworkStatus *out);
bool veilNetworkParseConnmanServices(const char *text, VeilNetworkStatus *out);
bool veilNetworkParseWpaStatus(const char *text, VeilNetworkStatus *out);
int veilNetworkParseWpaSignal(const char *text);
bool veilNetworkParseIwLink(const char *text, char *ssidOut, int ssidSize, int *signalOut);

void veilNetworkQuery(const char *preferredBackend, VeilNetworkStatus *out, VeilNetworkBackendKind *activeOut);
void veilNetworkToggleWifi(const char *preferredBackend, VeilNetworkBackendKind detected, const char *customToggleCmd, bool currentlyEnabled);

#endif
