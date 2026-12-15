#define _POSIX_C_SOURCE 200809L

#include "services/system/veilNetworkBackend.h"
#include "utils/veilExec.h"

#include <ctype.h>
#include <dirent.h>
#include <pthread.h>
#include <stdio.h>

static pthread_mutex_t gNetCacheMutex = PTHREAD_MUTEX_INITIALIZER;
static char gCachedIwctlIface[64] = "";
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

static void stripAnsi(const char *src, char *dst, int dstSize)
{
	if (src == NULL || dst == NULL || dstSize <= 0)
	{
		return;
	}
	int j = 0;
	for (int i = 0; src[i] != '\0' && j < dstSize - 1; i++)
	{
		if (src[i] == '\033' && src[i + 1] == '[')
		{
			i += 2;
			while (src[i] != '\0' && (src[i] < '@' || src[i] > '~'))
			{
				i++;
			}
			if (src[i] == '\0')
			{
				break;
			}
			continue;
		}
		dst[j++] = src[i];
	}
	dst[j] = '\0';
}

static char *trimSpaces(char *s)
{
	while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')
	{
		s++;
	}
	size_t len = strlen(s);
	while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' || s[len - 1] == '\r' || s[len - 1] == '\n'))
	{
		s[len - 1] = '\0';
		len--;
	}
	return s;
}

VeilNetworkBackendKind veilNetworkParseBackendName(const char *name)
{
	if (name == NULL || name[0] == '\0')
	{
		return VEIL_NET_BACKEND_AUTO;
	}
	if (strcasecmp(name, "nmcli") == 0 || strcasecmp(name, "networkmanager") == 0)
	{
		return VEIL_NET_BACKEND_NMCLI;
	}
	if (strcasecmp(name, "iwctl") == 0 || strcasecmp(name, "iwd") == 0)
	{
		return VEIL_NET_BACKEND_IWCTL;
	}
	if (strcasecmp(name, "connman") == 0 || strcasecmp(name, "connmanctl") == 0)
	{
		return VEIL_NET_BACKEND_CONNMAN;
	}
	if (strcasecmp(name, "wpa_cli") == 0 || strcasecmp(name, "wpa_supplicant") == 0)
	{
		return VEIL_NET_BACKEND_WPA_CLI;
	}
	if (strcasecmp(name, "sysfs") == 0)
	{
		return VEIL_NET_BACKEND_SYSFS;
	}
	return VEIL_NET_BACKEND_AUTO;
}

int veilNetworkRssiToPercent(int rssiDbm)
{
	int pct = (rssiDbm + 90) * 2;
	if (pct < 0)
	{
		return 0;
	}
	if (pct > 100)
	{
		return 100;
	}
	return pct;
}

bool veilNetworkParseNmcliDev(const char *text, VeilNetworkStatus *out)
{
	if (text == NULL || out == NULL)
	{
		return false;
	}
	char copy[512];
	snprintf(copy, sizeof(copy), "%s", text);
	char *savePtr = NULL;
	char *line = strtok_r(copy, "\n", &savePtr);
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
					out->connected = true;
					out->kind = strcmp(type, "ethernet") == 0 ? VEIL_NET_ETHERNET : VEIL_NET_WIFI;
					snprintf(out->name, sizeof(out->name), "%s", connName[0] != '\0' ? connName : type);
					return true;
				}
			}
		}
		line = strtok_r(NULL, "\n", &savePtr);
	}
	return false;
}

int veilNetworkParseNmcliWifiSignal(const char *text)
{
	if (text == NULL)
	{
		return 0;
	}
	char copy[512];
	snprintf(copy, sizeof(copy), "%s", text);
	char *savePtr = NULL;
	char *line = strtok_r(copy, "\n", &savePtr);
	while (line != NULL)
	{
		if (line[0] == '*' && line[1] == ':')
		{
			int sig = atoi(line + 2);
			if (sig < 0)
			{
				return 0;
			}
			if (sig > 100)
			{
				return 100;
			}
			return sig;
		}
		line = strtok_r(NULL, "\n", &savePtr);
	}
	return 0;
}

bool veilNetworkParseIwctlStationList(const char *text, char *ifaceOut, int ifaceSize)
{
	if (text == NULL || ifaceOut == NULL || ifaceSize <= 0)
	{
		return false;
	}
	ifaceOut[0] = '\0';
	char clean[1024];
	stripAnsi(text, clean, (int)sizeof(clean));

	bool pastHeader = false;
	char *savePtr = NULL;
	char *line = strtok_r(clean, "\n", &savePtr);
	while (line != NULL)
	{
		char *trimmed = trimSpaces(line);
		if (!pastHeader)
		{
			if (strstr(trimmed, "---") != NULL)
			{
				pastHeader = true;
			}
		}
		else if (trimmed[0] != '\0')
		{
			char *tok = trimmed;
			int j = 0;
			while (tok[j] != '\0' && tok[j] != ' ' && tok[j] != '\t' && j < ifaceSize - 1)
			{
				ifaceOut[j] = tok[j];
				j++;
			}
			ifaceOut[j] = '\0';
			if (ifaceOut[0] != '\0')
			{
				return true;
			}
		}
		line = strtok_r(NULL, "\n", &savePtr);
	}
	return false;
}

bool veilNetworkParseIwctlShow(const char *text, VeilNetworkStatus *out)
{
	if (text == NULL || out == NULL)
	{
		return false;
	}
	char clean[1024];
	stripAnsi(text, clean, (int)sizeof(clean));

	bool isConnected = false;
	char ssid[VEIL_NAME_MAX] = "";
	int rssi = 0;
	bool hasRssi = false;

	char *savePtr = NULL;
	char *line = strtok_r(clean, "\n", &savePtr);
	while (line != NULL)
	{
		char *t = trimSpaces(line);
		if (strncmp(t, "State", 5) == 0)
		{
			char *val = trimSpaces(t + 5);
			if (strcmp(val, "connected") == 0)
			{
				isConnected = true;
			}
		}
		else if (strncmp(t, "Connected network", 17) == 0)
		{
			char *val = trimSpaces(t + 17);
			snprintf(ssid, sizeof(ssid), "%s", val);
		}
		else if (strncmp(t, "RSSI", 4) == 0)
		{
			char *val = trimSpaces(t + 4);
			rssi = atoi(val);
			hasRssi = true;
		}
		line = strtok_r(NULL, "\n", &savePtr);
	}

	if (!isConnected)
	{
		return false;
	}
	out->connected = true;
	out->wifiEnabled = true;
	out->kind = VEIL_NET_WIFI;
	out->wifiSignal = hasRssi ? veilNetworkRssiToPercent(rssi) : 70;
	snprintf(out->name, sizeof(out->name), "%s", ssid[0] != '\0' ? ssid : "Wi-Fi");
	return true;
}

bool veilNetworkParseConnmanServices(const char *text, VeilNetworkStatus *out)
{
	if (text == NULL || out == NULL)
	{
		return false;
	}
	char copy[1024];
	snprintf(copy, sizeof(copy), "%s", text);
	char *savePtr = NULL;
	char *line = strtok_r(copy, "\n", &savePtr);
	while (line != NULL)
	{
		char *t = trimSpaces(line);
		if (t[0] == '*' && (t[1] == 'A' || t[1] == 'O' || t[1] == 'R'))
		{
			char *rest = t + 1;
			while (*rest != '\0' && *rest != ' ')
			{
				rest++;
			}
			rest = trimSpaces(rest);
			char *lastSpace = strrchr(rest, ' ');
			bool isWifi = false;
			if (lastSpace != NULL)
			{
				const char *svcId = lastSpace + 1;
				isWifi = strncmp(svcId, "wifi_", 5) == 0;
				*lastSpace = '\0';
				rest = trimSpaces(rest);
			}
			out->connected = true;
			out->kind = isWifi ? VEIL_NET_WIFI : VEIL_NET_ETHERNET;
			if (isWifi)
			{
				out->wifiEnabled = true;
				out->wifiSignal = 75;
			}
			snprintf(out->name, sizeof(out->name), "%s", rest[0] != '\0' ? rest : (isWifi ? "Wi-Fi" : "Ethernet"));
			return true;
		}
		line = strtok_r(NULL, "\n", &savePtr);
	}
	return false;
}

bool veilNetworkParseWpaStatus(const char *text, VeilNetworkStatus *out)
{
	if (text == NULL || out == NULL)
	{
		return false;
	}
	char copy[1024];
	snprintf(copy, sizeof(copy), "%s", text);
	bool completed = false;
	char ssid[VEIL_NAME_MAX] = "";

	char *savePtr = NULL;
	char *line = strtok_r(copy, "\n", &savePtr);
	while (line != NULL)
	{
		if (strncmp(line, "wpa_state=COMPLETED", 19) == 0)
		{
			completed = true;
		}
		else if (strncmp(line, "ssid=", 5) == 0)
		{
			snprintf(ssid, sizeof(ssid), "%s", line + 5);
		}
		line = strtok_r(NULL, "\n", &savePtr);
	}

	if (!completed)
	{
		return false;
	}
	out->connected = true;
	out->wifiEnabled = true;
	out->kind = VEIL_NET_WIFI;
	snprintf(out->name, sizeof(out->name), "%s", ssid[0] != '\0' ? ssid : "Wi-Fi");
	return true;
}

int veilNetworkParseWpaSignal(const char *text)
{
	if (text == NULL)
	{
		return 0;
	}
	const char *pos = strstr(text, "RSSI=");
	if (pos == NULL)
	{
		return 0;
	}
	return veilNetworkRssiToPercent(atoi(pos + 5));
}

bool veilNetworkParseIwLink(const char *text, char *ssidOut, int ssidSize, int *signalOut)
{
	if (text == NULL)
	{
		return false;
	}
	if (strstr(text, "Connected to") == NULL)
	{
		return false;
	}
	if (ssidOut != NULL && ssidSize > 0)
	{
		ssidOut[0] = '\0';
		const char *ssidPos = strstr(text, "SSID: ");
		if (ssidPos != NULL)
		{
			ssidPos += 6;
			int j = 0;
			while (ssidPos[j] != '\0' && ssidPos[j] != '\n' && ssidPos[j] != '\r' && j < ssidSize - 1)
			{
				ssidOut[j] = ssidPos[j];
				j++;
			}
			ssidOut[j] = '\0';
		}
	}
	if (signalOut != NULL)
	{
		const char *sigPos = strstr(text, "signal: ");
		if (sigPos != NULL)
		{
			*signalOut = veilNetworkRssiToPercent(atoi(sigPos + 8));
		}
	}
	return true;
}

static bool probeRfkillWifiEnabled(bool *knownOut)
{
	if (knownOut != NULL)
	{
		*knownOut = false;
	}
	DIR *dir = opendir("/sys/class/rfkill");
	if (dir == NULL)
	{
		return false;
	}
	bool anyWlan = false;
	bool anyUnblocked = false;
	struct dirent *ent = NULL;
	while ((ent = readdir(dir)) != NULL)
	{
		if (ent->d_name[0] == '.')
		{
			continue;
		}
		char typePath[VEIL_PATH_MAX];
		snprintf(typePath, sizeof(typePath), "/sys/class/rfkill/%s/type", ent->d_name);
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
		if (strncmp(typeBuf, "wlan", 4) != 0)
		{
			continue;
		}
		anyWlan = true;
		char softPath[VEIL_PATH_MAX];
		char hardPath[VEIL_PATH_MAX];
		snprintf(softPath, sizeof(softPath), "/sys/class/rfkill/%s/soft", ent->d_name);
		snprintf(hardPath, sizeof(hardPath), "/sys/class/rfkill/%s/hard", ent->d_name);
		int soft = 0;
		int hard = 0;
		FILE *sf = fopen(softPath, "r");
		if (sf != NULL)
		{
			if (fscanf(sf, "%d", &soft) != 1)
			{
				soft = 0;
			}
			fclose(sf);
		}
		FILE *hf = fopen(hardPath, "r");
		if (hf != NULL)
		{
			if (fscanf(hf, "%d", &hard) != 1)
			{
				hard = 0;
			}
			fclose(hf);
		}
		if (soft == 0 && hard == 0)
		{
			anyUnblocked = true;
		}
	}
	closedir(dir);
	if (knownOut != NULL)
	{
		*knownOut = anyWlan;
	}
	return anyUnblocked;
}

static bool queryNmcli(VeilNetworkStatus *out)
{
	if (!veilExecFindInPath("nmcli", NULL, 0))
	{
		return false;
	}
	char radio[64];
	char *const radioArgv[] = { "nmcli", "radio", "wifi", NULL };
	if (veilExecRunArgvCapture(radioArgv, radio, (int)sizeof(radio)))
	{
		out->wifiEnabled = strncmp(radio, "enabled", 7) == 0;
	}

	char buf[512];
	char *const devArgv[] = { "nmcli", "-t", "-f", "TYPE,STATE,CONNECTION", "dev", NULL };
	if (!veilExecRunArgvCapture(devArgv, buf, (int)sizeof(buf)))
	{
		return false;
	}
	veilNetworkParseNmcliDev(buf, out);
	if (out->connected && out->kind == VEIL_NET_WIFI)
	{
		char wifiBuf[512];
		char *const wifiArgv[] = { "nmcli", "-t", "-f", "IN-USE,SIGNAL", "dev", "wifi", NULL };
		if (veilExecRunArgvCapture(wifiArgv, wifiBuf, (int)sizeof(wifiBuf)))
		{
			out->wifiSignal = veilNetworkParseNmcliWifiSignal(wifiBuf);
		}
	}
	return true;
}

static bool queryIwctl(VeilNetworkStatus *out)
{
	if (!veilExecFindInPath("iwctl", NULL, 0))
	{
		return false;
	}
	char listBuf[1024];
	char *const listArgv[] = { "iwctl", "station", "list", NULL };
	if (!veilExecRunArgvCapture(listArgv, listBuf, (int)sizeof(listBuf)))
	{
		return false;
	}
	char iface[64];
	if (!veilNetworkParseIwctlStationList(listBuf, iface, (int)sizeof(iface)))
	{
		return true;
	}
	pthread_mutex_lock(&gNetCacheMutex);
	snprintf(gCachedIwctlIface, sizeof(gCachedIwctlIface), "%s", iface);
	pthread_mutex_unlock(&gNetCacheMutex);

	char devBuf[1024];
	char *const devArgv[] = { "iwctl", "device", iface, "show", NULL };
	if (veilExecRunArgvCapture(devArgv, devBuf, (int)sizeof(devBuf)))
	{
		char clean[1024];
		stripAnsi(devBuf, clean, (int)sizeof(clean));
		if (strstr(clean, "Powered") != NULL && strstr(clean, "on") != NULL)
		{
			out->wifiEnabled = true;
		}
	}

	char showBuf[1024];
	char *const showArgv[] = { "iwctl", "station", iface, "show", NULL };
	if (veilExecRunArgvCapture(showArgv, showBuf, (int)sizeof(showBuf)))
	{
		veilNetworkParseIwctlShow(showBuf, out);
	}
	return true;
}

static bool queryConnman(VeilNetworkStatus *out)
{
	if (!veilExecFindInPath("connmanctl", NULL, 0))
	{
		return false;
	}
	char svcBuf[1024];
	char *const svcArgv[] = { "connmanctl", "services", NULL };
	if (!veilExecRunArgvCapture(svcArgv, svcBuf, (int)sizeof(svcBuf)))
	{
		return false;
	}
	veilNetworkParseConnmanServices(svcBuf, out);
	return true;
}

static bool queryWpaCli(VeilNetworkStatus *out)
{
	if (!veilExecFindInPath("wpa_cli", NULL, 0))
	{
		return false;
	}
	char statusBuf[1024];
	char *const statusArgv[] = { "wpa_cli", "status", NULL };
	if (!veilExecRunArgvCapture(statusArgv, statusBuf, (int)sizeof(statusBuf)))
	{
		return false;
	}
	if (veilNetworkParseWpaStatus(statusBuf, out))
	{
		char sigBuf[512];
		char *const sigArgv[] = { "wpa_cli", "signal_poll", NULL };
		if (veilExecRunArgvCapture(sigArgv, sigBuf, (int)sizeof(sigBuf)))
		{
			out->wifiSignal = veilNetworkParseWpaSignal(sigBuf);
		}
		else
		{
			out->wifiSignal = 70;
		}
	}
	return true;
}

static bool isVirtualNetIface(const char *name)
{
	static const char *const kPrefixes[] = {
		"lo", "docker", "veth", "virbr", "br-", "tailscale", "wg", "tun", "tap", "cni", "flannel", "podman"
	};
	for (int i = 0; i < 12; i++)
	{
		size_t plen = strlen(kPrefixes[i]);
		if (i == 0 && strcmp(name, "lo") == 0)
		{
			return true;
		}
		if (i > 0 && strncmp(name, kPrefixes[i], plen) == 0)
		{
			return true;
		}
	}
	return false;
}

static bool querySysfs(VeilNetworkStatus *out)
{
	DIR *dir = opendir("/sys/class/net");
	if (dir == NULL)
	{
		return false;
	}

	struct dirent *ent = NULL;
	while ((ent = readdir(dir)) != NULL)
	{
		if (ent->d_name[0] == '.' || isVirtualNetIface(ent->d_name))
		{
			continue;
		}

		char statePath[VEIL_PATH_MAX];
		snprintf(statePath, sizeof(statePath), "/sys/class/net/%s/operstate", ent->d_name);
		FILE *sf = fopen(statePath, "r");
		if (sf == NULL)
		{
			continue;
		}
		char opState[32] = "";
		if (fgets(opState, (int)sizeof(opState), sf) == NULL)
		{
			fclose(sf);
			continue;
		}
		fclose(sf);
		if (strncmp(opState, "up", 2) != 0)
		{
			continue;
		}

		char wirelessPath[VEIL_PATH_MAX];
		snprintf(wirelessPath, sizeof(wirelessPath), "/sys/class/net/%s/wireless", ent->d_name);
		struct stat wst;
		bool isWifi = (stat(wirelessPath, &wst) == 0 && S_ISDIR(wst.st_mode));

		out->connected = true;
		out->kind = isWifi ? VEIL_NET_WIFI : VEIL_NET_ETHERNET;
		snprintf(out->name, sizeof(out->name), "%.127s", ent->d_name);

		if (isWifi)
		{
			out->wifiEnabled = true;
			out->wifiSignal = 70;
			if (veilExecFindInPath("iw", NULL, 0))
			{
				char iwBuf[512];
				char *const iwArgv[] = { "iw", "dev", ent->d_name, "link", NULL };
				if (veilExecRunArgvCapture(iwArgv, iwBuf, (int)sizeof(iwBuf)))
				{
					char ssid[VEIL_NAME_MAX] = "";
					int sig = out->wifiSignal;
					if (veilNetworkParseIwLink(iwBuf, ssid, (int)sizeof(ssid), &sig))
					{
						if (ssid[0] != '\0')
						{
							snprintf(out->name, sizeof(out->name), "%s", ssid);
						}
						out->wifiSignal = sig;
					}
				}
			}
			break;
		}
	}

	closedir(dir);
	return out->connected;
}

void veilNetworkQuery(const char *preferredBackend, VeilNetworkStatus *out, VeilNetworkBackendKind *activeOut)
{
	if (out == NULL)
	{
		return;
	}
	memset(out, 0, sizeof(*out));
	out->kind = VEIL_NET_OFFLINE;
	snprintf(out->name, sizeof(out->name), "Offline");

	bool rfkillKnown = false;
	bool rfkillEnabled = probeRfkillWifiEnabled(&rfkillKnown);
	if (rfkillKnown)
	{
		out->wifiEnabled = rfkillEnabled;
	}

	VeilNetworkBackendKind pref = veilNetworkParseBackendName(preferredBackend);
	if (pref != VEIL_NET_BACKEND_AUTO)
	{
		bool ok = false;
		switch (pref)
		{
			case VEIL_NET_BACKEND_NMCLI:
				ok = queryNmcli(out);
				break;
			case VEIL_NET_BACKEND_IWCTL:
				ok = queryIwctl(out);
				break;
			case VEIL_NET_BACKEND_CONNMAN:
				ok = queryConnman(out);
				break;
			case VEIL_NET_BACKEND_WPA_CLI:
				ok = queryWpaCli(out);
				break;
			case VEIL_NET_BACKEND_SYSFS:
				ok = querySysfs(out);
				break;
			default:
				break;
		}
		if (ok && activeOut != NULL)
		{
			*activeOut = pref;
		}
		return;
	}

	if (queryNmcli(out))
	{
		if (activeOut != NULL)
		{
			*activeOut = VEIL_NET_BACKEND_NMCLI;
		}
		return;
	}
	if (queryIwctl(out))
	{
		if (!out->connected)
		{
			querySysfs(out);
		}
		if (activeOut != NULL)
		{
			*activeOut = VEIL_NET_BACKEND_IWCTL;
		}
		return;
	}
	if (queryConnman(out))
	{
		if (activeOut != NULL)
		{
			*activeOut = VEIL_NET_BACKEND_CONNMAN;
		}
		return;
	}
	if (queryWpaCli(out))
	{
		if (!out->connected)
		{
			querySysfs(out);
		}
		if (activeOut != NULL)
		{
			*activeOut = VEIL_NET_BACKEND_WPA_CLI;
		}
		return;
	}

	querySysfs(out);
	if (activeOut != NULL)
	{
		*activeOut = VEIL_NET_BACKEND_SYSFS;
	}
}

void veilNetworkToggleWifi(const char *preferredBackend, VeilNetworkBackendKind detected, const char *customToggleCmd, bool currentlyEnabled)
{
	if (customToggleCmd != NULL && customToggleCmd[0] != '\0')
	{
		veilExecSpawnDetached(customToggleCmd);
		return;
	}

	VeilNetworkBackendKind kind = veilNetworkParseBackendName(preferredBackend);
	if (kind == VEIL_NET_BACKEND_AUTO)
	{
		kind = detected;
	}

	if (kind != VEIL_NET_BACKEND_SYSFS)
	{
		if ((kind == VEIL_NET_BACKEND_NMCLI || kind == VEIL_NET_BACKEND_AUTO) && veilExecFindInPath("nmcli", NULL, 0))
		{
			char *const argv[] = { "nmcli", "radio", "wifi", currentlyEnabled ? "off" : "on", NULL };
			veilExecSpawnArgv(argv);
			return;
		}
		if ((kind == VEIL_NET_BACKEND_IWCTL || kind == VEIL_NET_BACKEND_AUTO) && veilExecFindInPath("iwctl", NULL, 0))
		{
			char iface[64];
			pthread_mutex_lock(&gNetCacheMutex);
			snprintf(iface, sizeof(iface), "%s", gCachedIwctlIface);
			pthread_mutex_unlock(&gNetCacheMutex);
			if (iface[0] != '\0')
			{
				char *const argv[] = { "iwctl", "device", iface, "set-property", "Powered", currentlyEnabled ? "off" : "on", NULL };
				veilExecSpawnArgv(argv);
				return;
			}
		}
		if ((kind == VEIL_NET_BACKEND_CONNMAN || kind == VEIL_NET_BACKEND_AUTO) && veilExecFindInPath("connmanctl", NULL, 0))
		{
			char *const argv[] = { "connmanctl", currentlyEnabled ? "disable" : "enable", "wifi", NULL };
			veilExecSpawnArgv(argv);
			return;
		}
	}
	if (veilExecFindInPath("rfkill", NULL, 0))
	{
		char *const argv[] = { "rfkill", currentlyEnabled ? "block" : "unblock", "wifi", NULL };
		veilExecSpawnArgv(argv);
	}
}
