#ifndef VEIL_SETTINGS_NETWORK_BACKEND_H
#define VEIL_SETTINGS_NETWORK_BACKEND_H

#include <stdbool.h>
#include <stddef.h>

#define NM_MAX_DEVICES 16
#define NM_MAX_APS 48
#define NM_MAX_SAVED 32

typedef enum
{
	NET_MGR_NONE = 0,
	NET_MGR_NMCLI,
	NET_MGR_IWCTL,
	NET_MGR_CONNMAN,
	NET_MGR_WPA_CLI,
	NET_MGR_SYSFS
} NetManagerKind;

typedef struct
{
	char name[64];
	char type[32];
	char state[32];
	char connection[128];
	char ip4[64];
} NmDeviceInfo;

typedef struct
{
	char ssid[128];
	char id[128];
	int signal;
	char security[64];
	bool inUse;
	bool secured;
	bool saved;
} NmWifiAp;

typedef struct
{
	char name[128];
	char uuid[64];
	char type[32];
	bool active;
} NmSavedConn;

typedef struct
{
	NetManagerKind backend;
	char backendName[32];
	char primaryWifiDev[64];
	bool nmAvailable;
	bool wifiEnabled;
	bool wifiHardwarePresent;
	NmDeviceInfo devices[NM_MAX_DEVICES];
	int deviceCount;
	NmWifiAp aps[NM_MAX_APS];
	int apCount;
	NmSavedConn saved[NM_MAX_SAVED];
	int savedCount;
} NmSnapshot;

bool netRunToolArgv(const char *prog, const char *const *argv, char *outBuf, size_t outSize, int timeoutMs);
void netTrimTrailing(char *buf);

int nmParseDevices(const char *text, NmDeviceInfo *out, int maxCount);
int nmParseWifiList(const char *text, NmWifiAp *out, int maxCount);
int nmParseConnections(const char *text, NmSavedConn *out, int maxCount);
bool nmParseIp4(const char *text, char *outIp, size_t outSize);

int nmParseIwctlDevices(const char *text, NmDeviceInfo *out, int maxCount, bool *outWifiPowered);
int nmParseIwctlNetworks(const char *text, NmWifiAp *out, int maxCount);
int nmParseIwctlKnown(const char *text, NmSavedConn *out, int maxCount);
int nmParseConnmanServices(const char *text, NmWifiAp *outAps, int maxAps, int *outApCount, NmDeviceInfo *outDevs, int maxDevs, int *outDevCount);
int nmParseWpaScanResults(const char *text, NmWifiAp *out, int maxCount, const char *activeSsid);
int nmParseWpaListNetworks(const char *text, NmSavedConn *out, int maxCount);

bool nmAltQuerySnapshot(NetManagerKind preferred, NmSnapshot *out, bool rescan);
bool nmAltSetWifiEnabled(NetManagerKind kind, const char *wifiDev, bool enabled, char *errBuf, size_t errSize);
bool nmAltConnectWifi(NetManagerKind kind, const char *wifiDev, const char *idOrSsid, const char *password, bool useSaved, char *errBuf, size_t errSize);
bool nmAltDisconnectDevice(NetManagerKind kind, const char *device, char *errBuf, size_t errSize);
bool nmAltConnectionAction(NetManagerKind kind, const char *action, const char *idOrName, char *errBuf, size_t errSize);
bool nmRootSetLinkState(const char *iface, bool up, const char *password, char *errBuf, size_t errSize, bool *outAuthFailed);
bool nmRootSetWifiRadio(bool enabled, const char *password, char *errBuf, size_t errSize, bool *outAuthFailed);

bool nmQuerySnapshot(NmSnapshot *out, bool rescan);
bool nmSetWifiEnabled(bool enabled, char *errBuf, size_t errSize);
bool nmConnectWifi(const char *ssid, const char *password, bool useSaved, char *errBuf, size_t errSize);
bool nmDisconnectDevice(const char *device, char *errBuf, size_t errSize);
bool nmConnectionAction(const char *action, const char *uuid, char *errBuf, size_t errSize);

#endif
