#define _POSIX_C_SOURCE 200809L

#include "veilSettingsNetworkBackend.h"
#include "utils/veilRootExec.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void stripAnsiCodes(const char *src, char *dst, size_t dstSize)
{
	size_t j = 0;
	for (size_t i = 0; src[i] != '\0' && j + 1 < dstSize; i++)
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

static const char *skipLine(const char *p)
{
	while (*p != '\0' && *p != '\n')
	{
		p++;
	}
	if (*p == '\n')
	{
		p++;
	}
	return p;
}

static int rssiToPct(int dbm)
{
	int pct = (dbm + 90) * 2;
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

static int copyTrimmed(const char *start, size_t len, char *out, size_t outSize)
{
	while (len > 0 && (*start == ' ' || *start == '\t' || *start == '\r'))
	{
		start++;
		len--;
	}
	while (len > 0 && (start[len - 1] == ' ' || start[len - 1] == '\t' || start[len - 1] == '\r'))
	{
		len--;
	}
	if (len >= outSize)
	{
		len = outSize - 1;
	}
	if (len > 0)
	{
		memcpy(out, start, len);
	}
	out[len] = '\0';
	return (int)len;
}

int nmParseIwctlDevices(const char *text, NmDeviceInfo *out, int maxCount, bool *outWifiPowered)
{
	if (text == NULL || out == NULL || maxCount <= 0)
	{
		return 0;
	}
	char clean[4096];
	stripAnsiCodes(text, clean, sizeof(clean));
	int count = 0;
	bool powered = false;
	const char *p = clean;
	while (*p != '\0' && count < maxCount)
	{
		const char *end = p;
		while (*end != '\0' && *end != '\n')
		{
			end++;
		}
		char line[256];
		copyTrimmed(p, (size_t)(end - p), line, sizeof(line));
		p = skipLine(p);

		if (line[0] == '\0' || line[0] == '-' || strncmp(line, "Devices", 7) == 0 || strncmp(line, "Name ", 5) == 0)
		{
			continue;
		}
		char name[64];
		char addr[64];
		char pwr[32];
		char adapter[64];
		char mode[32];
		int n = sscanf(line, "%63s %63s %31s %63s %31s", name, addr, pwr, adapter, mode);
		if (n >= 3 && strcmp(name, "Name") != 0)
		{
			NmDeviceInfo *d = &out[count++];
			memset(d, 0, sizeof(*d));
			snprintf(d->name, sizeof(d->name), "%s", name);
			snprintf(d->type, sizeof(d->type), "%s", "wifi");
			bool isOn = (strcmp(pwr, "on") == 0);
			snprintf(d->state, sizeof(d->state), "%s", isOn ? "disconnected" : "unavailable");
			if (isOn)
			{
				powered = true;
			}
		}
	}
	if (outWifiPowered != NULL)
	{
		*outWifiPowered = powered;
	}
	return count;
}

int nmParseIwctlNetworks(const char *text, NmWifiAp *out, int maxCount)
{
	if (text == NULL || out == NULL || maxCount <= 0)
	{
		return 0;
	}
	char clean[8192];
	stripAnsiCodes(text, clean, sizeof(clean));
	int count = 0;
	const char *p = clean;
	while (*p != '\0' && count < maxCount)
	{
		const char *end = p;
		while (*end != '\0' && *end != '\n')
		{
			end++;
		}
		char line[256];
		copyTrimmed(p, (size_t)(end - p), line, sizeof(line));
		p = skipLine(p);

		if (line[0] == '\0' || line[0] == '-' || strncmp(line, "Available", 9) == 0 || strncmp(line, "Network name", 12) == 0)
		{
			continue;
		}
		const char *s = line;
		bool inUse = false;
		if (*s == '>')
		{
			inUse = true;
			s++;
			while (*s == ' ' || *s == '\t')
			{
				s++;
			}
		}
		size_t len = strlen(s);
		const char *sigEnd = s + len;
		while (sigEnd > s && sigEnd[-1] == '*')
		{
			sigEnd--;
		}
		size_t bars = (size_t)((s + len) - sigEnd);
		while (sigEnd > s && (sigEnd[-1] == ' ' || sigEnd[-1] == '\t'))
		{
			sigEnd--;
		}
		const char *secStart = sigEnd;
		while (secStart > s && secStart[-1] != ' ' && secStart[-1] != '\t')
		{
			secStart--;
		}
		char sec[64];
		copyTrimmed(secStart, (size_t)(sigEnd - secStart), sec, sizeof(sec));
		char ssid[128];
		copyTrimmed(s, (size_t)(secStart - s), ssid, sizeof(ssid));
		if (ssid[0] == '\0')
		{
			continue;
		}
		NmWifiAp *ap = &out[count++];
		memset(ap, 0, sizeof(*ap));
		snprintf(ap->ssid, sizeof(ap->ssid), "%s", ssid);
		snprintf(ap->id, sizeof(ap->id), "%s", ssid);
		ap->signal = bars > 0 ? (int)(bars * 25) : 50;
		if (ap->signal > 100) { ap->signal = 100; }
		ap->inUse = inUse;
		ap->secured = (strcmp(sec, "open") != 0 && sec[0] != '\0');
		snprintf(ap->security, sizeof(ap->security), "%s", ap->secured ? sec : "Open");
	}
	return count;
}

int nmParseIwctlKnown(const char *text, NmSavedConn *out, int maxCount)
{
	if (text == NULL || out == NULL || maxCount <= 0)
	{
		return 0;
	}
	char clean[4096];
	stripAnsiCodes(text, clean, sizeof(clean));
	int count = 0;
	const char *p = clean;
	while (*p != '\0' && count < maxCount)
	{
		const char *end = p;
		while (*end != '\0' && *end != '\n')
		{
			end++;
		}
		char line[256];
		copyTrimmed(p, (size_t)(end - p), line, sizeof(line));
		p = skipLine(p);

		if (line[0] == '\0' || line[0] == '-' || strncmp(line, "Known", 5) == 0 || strncmp(line, "Name ", 5) == 0)
		{
			continue;
		}
		const char *gap = strstr(line, "  ");
		size_t nameLen = gap != NULL ? (size_t)(gap - line) : strlen(line);
		char name[128];
		copyTrimmed(line, nameLen, name, sizeof(name));
		if (name[0] == '\0')
		{
			continue;
		}
		NmSavedConn *sc = &out[count++];
		memset(sc, 0, sizeof(*sc));
		snprintf(sc->name, sizeof(sc->name), "%s", name);
		snprintf(sc->uuid, sizeof(sc->uuid), "%.*s", (int)(sizeof(sc->uuid) - 1), name);
		snprintf(sc->type, sizeof(sc->type), "%s", "wifi");
	}
	return count;
}

int nmParseConnmanServices(
	const char *text,
	NmWifiAp *outAps,
	int maxAps,
	int *outApCount,
	NmDeviceInfo *outDevs,
	int maxDevs,
	int *outDevCount
)
{
	int apCount = 0;
	int devCount = 0;
	if (text != NULL)
	{
		const char *p = text;
		while (*p != '\0')
		{
			const char *end = p;
			while (*end != '\0' && *end != '\n')
			{
				end++;
			}
			char line[256];
			copyTrimmed(p, (size_t)(end - p), line, sizeof(line));
			p = skipLine(p);
			if (strlen(line) < 6)
			{
				continue;
			}
			bool active = (line[0] == '*' && (line[1] == 'A' || line[1] == 'O' || line[1] == 'R'));
			const char *s = line + 4;
			while (*s == ' ')
			{
				s++;
			}
			const char *idPtr = strstr(s, "wifi_");
			if (idPtr == NULL)
			{
				idPtr = strstr(s, "ethernet_");
			}
			if (idPtr == NULL)
			{
				continue;
			}
			char name[128];
			copyTrimmed(s, (size_t)(idPtr - s), name, sizeof(name));
			char id[128];
			copyTrimmed(idPtr, strlen(idPtr), id, sizeof(id));
			if (strncmp(id, "wifi_", 5) == 0 && apCount < maxAps && outAps != NULL)
			{
				NmWifiAp *ap = &outAps[apCount++];
				memset(ap, 0, sizeof(*ap));
				snprintf(ap->ssid, sizeof(ap->ssid), "%s", name[0] != '\0' ? name : id);
				snprintf(ap->id, sizeof(ap->id), "%s", id);
				ap->signal = 65;
				ap->inUse = active;
				ap->secured = true;
				snprintf(ap->security, sizeof(ap->security), "%s", "Wi-Fi");
			}
			else if (strncmp(id, "ethernet_", 9) == 0 && devCount < maxDevs && outDevs != NULL)
			{
				NmDeviceInfo *d = &outDevs[devCount++];
				memset(d, 0, sizeof(*d));
				snprintf(d->name, sizeof(d->name), "%.*s", (int)(sizeof(d->name) - 1), name[0] != '\0' ? name : "Ethernet");
				snprintf(d->type, sizeof(d->type), "%s", "ethernet");
				snprintf(d->state, sizeof(d->state), "%s", active ? "connected" : "disconnected");
				snprintf(d->connection, sizeof(d->connection), "%s", id);
			}
		}
	}
	if (outApCount != NULL) { *outApCount = apCount; }
	if (outDevCount != NULL) { *outDevCount = devCount; }
	return apCount + devCount;
}

int nmParseWpaScanResults(const char *text, NmWifiAp *out, int maxCount, const char *activeSsid)
{
	if (text == NULL || out == NULL || maxCount <= 0)
	{
		return 0;
	}
	int count = 0;
	const char *p = text;
	while (*p != '\0' && count < maxCount)
	{
		const char *end = p;
		while (*end != '\0' && *end != '\n')
		{
			end++;
		}
		char line[512];
		copyTrimmed(p, (size_t)(end - p), line, sizeof(line));
		p = skipLine(p);
		if (line[0] == '\0' || strncmp(line, "bssid", 5) == 0)
		{
			continue;
		}
		char bssid[32];
		int freq = 0;
		int rssi = -100;
		char flags[128];
		char ssid[128];
		flags[0] = '\0';
		ssid[0] = '\0';
		if (sscanf(line, "%31s %d %d %127s %127[^\n]", bssid, &freq, &rssi, flags, ssid) < 5)
		{
			continue;
		}
		if (ssid[0] == '\0')
		{
			continue;
		}
		bool dup = false;
		for (int i = 0; i < count; i++)
		{
			if (strcmp(out[i].ssid, ssid) == 0)
			{
				int pct = rssiToPct(rssi);
				if (pct > out[i].signal)
				{
					out[i].signal = pct;
				}
				dup = true;
				break;
			}
		}
		if (dup)
		{
			continue;
		}
		NmWifiAp *ap = &out[count++];
		memset(ap, 0, sizeof(*ap));
		snprintf(ap->ssid, sizeof(ap->ssid), "%s", ssid);
		snprintf(ap->id, sizeof(ap->id), "%s", ssid);
		ap->signal = rssiToPct(rssi);
		ap->inUse = (activeSsid != NULL && activeSsid[0] != '\0' && strcmp(activeSsid, ssid) == 0);
		ap->secured = (strstr(flags, "WPA") != NULL || strstr(flags, "WEP") != NULL || strstr(flags, "SAE") != NULL);
		snprintf(ap->security, sizeof(ap->security), "%s", ap->secured ? "WPA" : "Open");
	}
	return count;
}

int nmParseWpaListNetworks(const char *text, NmSavedConn *out, int maxCount)
{
	if (text == NULL || out == NULL || maxCount <= 0)
	{
		return 0;
	}
	int count = 0;
	const char *p = text;
	while (*p != '\0' && count < maxCount)
	{
		const char *end = p;
		while (*end != '\0' && *end != '\n')
		{
			end++;
		}
		char line[256];
		copyTrimmed(p, (size_t)(end - p), line, sizeof(line));
		p = skipLine(p);
		if (line[0] == '\0' || strncmp(line, "network id", 10) == 0)
		{
			continue;
		}
		const char *tab1 = strchr(line, '\t');
		if (tab1 == NULL)
		{
			continue;
		}
		const char *tab2 = strchr(tab1 + 1, '\t');
		if (tab2 == NULL)
		{
			continue;
		}
		NmSavedConn *sc = &out[count++];
		memset(sc, 0, sizeof(*sc));
		copyTrimmed(line, (size_t)(tab1 - line), sc->uuid, sizeof(sc->uuid));
		copyTrimmed(tab1 + 1, (size_t)(tab2 - (tab1 + 1)), sc->name, sizeof(sc->name));
		snprintf(sc->type, sizeof(sc->type), "%s", "wifi");
		sc->active = (strstr(tab2 + 1, "CURRENT") != NULL);
	}
	return count;
}

static bool isValidIfaceName(const char *iface)
{
	if (iface == NULL || iface[0] == '\0' || iface[0] == '-')
	{
		return false;
	}
	size_t len = strlen(iface);
	if (len > 32)
	{
		return false;
	}
	for (size_t i = 0; i < len; i++)
	{
		unsigned char c = (unsigned char)iface[i];
		if (!isalnum(c) && c != '.' && c != '_' && c != '-' && c != ':')
		{
			return false;
		}
	}
	return true;
}

static bool parseIpAddrLine(const char *text, char *outIp, size_t outSize)
{
	if (text == NULL || outIp == NULL || outSize == 0)
	{
		return false;
	}
	const char *inet = strstr(text, "inet ");
	if (inet == NULL)
	{
		return false;
	}
	inet += 5;
	size_t i = 0;
	while (inet[i] != '\0' && inet[i] != ' ' && inet[i] != '\n' && inet[i] != '\r' && i + 1 < outSize)
	{
		outIp[i] = inet[i];
		i++;
	}
	outIp[i] = '\0';
	return i > 0;
}

static bool querySysfsSnapshot(NmSnapshot *out)
{
	DIR *dir = opendir("/sys/class/net");
	if (dir == NULL)
	{
		return false;
	}
	out->backend = NET_MGR_SYSFS;
	snprintf(out->backendName, sizeof(out->backendName), "%s", "ip / sysfs");
	out->nmAvailable = true;
	struct dirent *ent = NULL;
	while ((ent = readdir(dir)) != NULL && out->deviceCount < NM_MAX_DEVICES)
	{
		if (ent->d_name[0] == '.' || strcmp(ent->d_name, "lo") == 0)
		{
			continue;
		}
		char wirelessPath[512];
		char operPath[512];
		snprintf(wirelessPath, sizeof(wirelessPath), "/sys/class/net/%.255s/wireless", ent->d_name);
		snprintf(operPath, sizeof(operPath), "/sys/class/net/%.255s/operstate", ent->d_name);
		DIR *wd = opendir(wirelessPath);
		bool isWifi = (wd != NULL);
		if (wd != NULL)
		{
			closedir(wd);
		}
		char stateBuf[32] = "unknown";
		FILE *f = fopen(operPath, "r");
		if (f != NULL)
		{
			if (fgets(stateBuf, (int)sizeof(stateBuf), f) != NULL)
			{
				netTrimTrailing(stateBuf);
			}
			fclose(f);
		}
		NmDeviceInfo *d = &out->devices[out->deviceCount++];
		memset(d, 0, sizeof(*d));
		snprintf(d->name, sizeof(d->name), "%.63s", ent->d_name);
		snprintf(d->type, sizeof(d->type), "%s", isWifi ? "wifi" : "ethernet");
		bool isUp = (strcmp(stateBuf, "up") == 0);
		snprintf(d->state, sizeof(d->state), "%s", isUp ? "connected" : "disconnected");
		if (isUp)
		{
			const char *ipArgs[] = { "ip", "-4", "-o", "addr", "show", "dev", d->name, NULL };
			char ipBuf[512];
			if (netRunToolArgv("ip", ipArgs, ipBuf, sizeof(ipBuf), 1500))
			{
				parseIpAddrLine(ipBuf, d->ip4, sizeof(d->ip4));
			}
		}
		if (isWifi)
		{
			out->wifiHardwarePresent = true;
			if (out->primaryWifiDev[0] == '\0')
			{
				snprintf(out->primaryWifiDev, sizeof(out->primaryWifiDev), "%.63s", ent->d_name);
			}
			if (isUp)
			{
				out->wifiEnabled = true;
			}
		}
	}
	closedir(dir);
	return true;
}

static const char *resolveSudoficyBin(void)
{
#ifdef GELLIUM_SUDOFICY_BUILD_BIN
	if (access(GELLIUM_SUDOFICY_BUILD_BIN, X_OK) == 0)
	{
		return GELLIUM_SUDOFICY_BUILD_BIN;
	}
#endif
#ifdef GELLIUM_SUDOFICY_BIN
	if (access(GELLIUM_SUDOFICY_BIN, X_OK) == 0)
	{
		return GELLIUM_SUDOFICY_BIN;
	}
#endif
	return "gellium-sudoficy";
}

bool nmRootSetLinkState(const char *iface, bool up, const char *password, char *errBuf, size_t errSize, bool *outAuthFailed)
{
	(void)password;
	if (outAuthFailed != NULL)
	{
		*outAuthFailed = false;
	}
	if (!isValidIfaceName(iface))
	{
		if (errBuf != NULL && errSize > 0)
		{
			snprintf(errBuf, errSize, "%s", "Invalid interface name.");
		}
		return false;
	}
	const char *bin = resolveSudoficyBin();
	char reason[128];
	snprintf(reason, sizeof(reason), up ? "Bring network interface %s up" : "Bring network interface %s down", iface);
	const char *args[] = { bin, "--reason", reason, "--", "ip", "link", "set", "dev", iface, up ? "up" : "down", NULL };
	char out[256];
	if (netRunToolArgv(bin, args, out, sizeof(out), 60000))
	{
		return true;
	}
	netTrimTrailing(out);
	if (errBuf != NULL && errSize > 0)
	{
		bool isI18nWarn = (strstr(out, "i18n:") != NULL);
		snprintf(errBuf, errSize, "%s", (out[0] != '\0' && !isI18nWarn) ? out : "Authorization cancelled or failed.");
	}
	return false;
}

bool nmRootSetWifiRadio(bool enabled, const char *password, char *errBuf, size_t errSize, bool *outAuthFailed)
{
	(void)password;
	if (outAuthFailed != NULL)
	{
		*outAuthFailed = false;
	}
	const char *bin = resolveSudoficyBin();
	const char *reason = enabled ? "Enable wireless radio" : "Disable wireless radio";
	const char *args[] = { bin, "--reason", reason, "--", "rfkill", enabled ? "unblock" : "block", "wifi", NULL };
	char out[256];
	if (netRunToolArgv(bin, args, out, sizeof(out), 60000))
	{
		return true;
	}
	netTrimTrailing(out);
	if (errBuf != NULL && errSize > 0)
	{
		bool isI18nWarn = (strstr(out, "i18n:") != NULL);
		snprintf(errBuf, errSize, "%s", (out[0] != '\0' && !isI18nWarn) ? out : "Authorization cancelled or failed.");
	}
	return false;
}

bool nmAltQuerySnapshot(NetManagerKind preferred, NmSnapshot *out, bool rescan)
{
	if (out == NULL)
	{
		return false;
	}
	char buf[8192];

	if (preferred == NET_MGR_NONE || preferred == NET_MGR_IWCTL)
	{
		const char *devArgs[] = { "iwctl", "device", "list", NULL };
		if (netRunToolArgv("iwctl", devArgs, buf, sizeof(buf), 2500))
		{
			bool powered = false;
			int n = nmParseIwctlDevices(buf, out->devices, NM_MAX_DEVICES, &powered);
			if (n > 0)
			{
				out->backend = NET_MGR_IWCTL;
				snprintf(out->backendName, sizeof(out->backendName), "%s", "iwd");
				out->nmAvailable = true;
				out->deviceCount = n;
				out->wifiHardwarePresent = true;
				out->wifiEnabled = powered;
				snprintf(out->primaryWifiDev, sizeof(out->primaryWifiDev), "%.*s", (int)(sizeof(out->primaryWifiDev) - 1), out->devices[0].name);
				if (rescan)
				{
					const char *scanArgs[] = { "iwctl", "station", out->primaryWifiDev, "scan", NULL };
					netRunToolArgv("iwctl", scanArgs, buf, sizeof(buf), 4000);
				}
				const char *netArgs[] = { "iwctl", "station", out->primaryWifiDev, "get-networks", NULL };
				if (netRunToolArgv("iwctl", netArgs, buf, sizeof(buf), 3000))
				{
					out->apCount = nmParseIwctlNetworks(buf, out->aps, NM_MAX_APS);
				}
				const char *knownArgs[] = { "iwctl", "known-networks", "list", NULL };
				if (netRunToolArgv("iwctl", knownArgs, buf, sizeof(buf), 2500))
				{
					out->savedCount = nmParseIwctlKnown(buf, out->saved, NM_MAX_SAVED);
				}
				return true;
			}
		}
	}

	if (preferred == NET_MGR_NONE || preferred == NET_MGR_CONNMAN)
	{
		const char *srvArgs[] = { "connmanctl", "services", NULL };
		if (netRunToolArgv("connmanctl", srvArgs, buf, sizeof(buf), 3000))
		{
			out->backend = NET_MGR_CONNMAN;
			snprintf(out->backendName, sizeof(out->backendName), "%s", "ConnMan");
			out->nmAvailable = true;
			out->wifiHardwarePresent = true;
			out->wifiEnabled = true;
			nmParseConnmanServices(buf, out->aps, NM_MAX_APS, &out->apCount, out->devices, NM_MAX_DEVICES, &out->deviceCount);
			return true;
		}
	}

	if (preferred == NET_MGR_NONE || preferred == NET_MGR_WPA_CLI)
	{
		const char *stArgs[] = { "wpa_cli", "status", NULL };
		if (netRunToolArgv("wpa_cli", stArgs, buf, sizeof(buf), 2500))
		{
			out->backend = NET_MGR_WPA_CLI;
			snprintf(out->backendName, sizeof(out->backendName), "%s", "wpa_supplicant");
			out->nmAvailable = true;
			out->wifiHardwarePresent = true;
			out->wifiEnabled = true;
			if (rescan)
			{
				const char *scArgs[] = { "wpa_cli", "scan", NULL };
				netRunToolArgv("wpa_cli", scArgs, buf, sizeof(buf), 3000);
			}
			const char *resArgs[] = { "wpa_cli", "scan_results", NULL };
			if (netRunToolArgv("wpa_cli", resArgs, buf, sizeof(buf), 3000))
			{
				out->apCount = nmParseWpaScanResults(buf, out->aps, NM_MAX_APS, NULL);
			}
			const char *listArgs[] = { "wpa_cli", "list_networks", NULL };
			if (netRunToolArgv("wpa_cli", listArgs, buf, sizeof(buf), 2500))
			{
				out->savedCount = nmParseWpaListNetworks(buf, out->saved, NM_MAX_SAVED);
			}
			return true;
		}
	}

	return querySysfsSnapshot(out);
}

bool nmAltSetWifiEnabled(NetManagerKind kind, const char *wifiDev, bool enabled, char *errBuf, size_t errSize)
{
	char out[256];
	out[0] = '\0';
	bool ok = false;
	if (kind == NET_MGR_IWCTL && wifiDev != NULL && wifiDev[0] != '\0')
	{
		const char *args[] = { "iwctl", "device", wifiDev, "set-property", "Powered", enabled ? "on" : "off", NULL };
		ok = netRunToolArgv("iwctl", args, out, sizeof(out), 4000);
	}
	else if (kind == NET_MGR_CONNMAN)
	{
		const char *args[] = { "connmanctl", enabled ? "enable" : "disable", "wifi", NULL };
		ok = netRunToolArgv("connmanctl", args, out, sizeof(out), 4000);
	}
	else
	{
		const char *args[] = { "rfkill", enabled ? "unblock" : "block", "wifi", NULL };
		ok = netRunToolArgv("rfkill", args, out, sizeof(out), 4000);
	}
	if (!ok && errBuf != NULL && errSize > 0)
	{
		netTrimTrailing(out);
		snprintf(errBuf, errSize, "%s", out[0] != '\0' ? out : "Failed to toggle Wi-Fi.");
	}
	return ok;
}

static bool isAllDigits(const char *s)
{
	if (s == NULL || s[0] == '\0')
	{
		return false;
	}
	for (size_t i = 0; s[i] != '\0'; i++)
	{
		if (s[i] < '0' || s[i] > '9')
		{
			return false;
		}
	}
	return true;
}

static bool isSafeAltToken(const char *s)
{
	return s != NULL && s[0] != '\0' && s[0] != '-';
}

bool nmAltConnectWifi(NetManagerKind kind, const char *wifiDev, const char *idOrSsid, const char *password, bool useSaved, char *errBuf, size_t errSize)
{
	(void)useSaved;
	(void)password;
	char out[512];
	out[0] = '\0';
	bool ok = false;
	if (!isSafeAltToken(idOrSsid))
	{
		if (errBuf != NULL && errSize > 0)
		{
			snprintf(errBuf, errSize, "%s", "Invalid network identifier.");
		}
		return false;
	}
	if (kind == NET_MGR_IWCTL && isSafeAltToken(wifiDev))
	{
		if (password != NULL && password[0] != '\0')
		{
			if (errBuf != NULL && errSize > 0)
			{
				snprintf(errBuf, errSize, "%s", "Passing Wi-Fi passphrases via iwctl argv is disabled for security. Configure the network with iwctl directly.");
			}
			return false;
		}
		const char *args[] = { "iwctl", "station", wifiDev, "connect", idOrSsid, NULL };
		ok = netRunToolArgv("iwctl", args, out, sizeof(out), 15000);
	}
	else if (kind == NET_MGR_CONNMAN)
	{
		const char *args[] = { "connmanctl", "connect", "--", idOrSsid, NULL };
		ok = netRunToolArgv("connmanctl", args, out, sizeof(out), 15000);
	}
	else if (kind == NET_MGR_WPA_CLI)
	{
		char netIdBuf[32];
		const char *netId = NULL;
		if (isAllDigits(idOrSsid))
		{
			netId = idOrSsid;
		}
		else
		{
			char listBuf[4096];
			const char *listArgs[] = { "wpa_cli", "list_networks", NULL };
			if (netRunToolArgv("wpa_cli", listArgs, listBuf, sizeof(listBuf), 2500))
			{
				NmSavedConn saved[NM_MAX_SAVED];
				int sc = nmParseWpaListNetworks(listBuf, saved, NM_MAX_SAVED);
				for (int i = 0; i < sc; i++)
				{
					if (strcmp(saved[i].name, idOrSsid) == 0 && isAllDigits(saved[i].uuid))
					{
						snprintf(netIdBuf, sizeof(netIdBuf), "%s", saved[i].uuid);
						netId = netIdBuf;
						break;
					}
				}
			}
		}
		if (netId == NULL)
		{
			if (errBuf != NULL && errSize > 0)
			{
				snprintf(errBuf, errSize, "%s", "Save this network in wpa_supplicant first.");
			}
			return false;
		}
		const char *args[] = { "wpa_cli", "select_network", netId, NULL };
		ok = netRunToolArgv("wpa_cli", args, out, sizeof(out), 10000);
	}
	if (!ok && errBuf != NULL && errSize > 0)
	{
		netTrimTrailing(out);
		snprintf(errBuf, errSize, "%s", out[0] != '\0' ? out : "Failed to connect.");
	}
	return ok;
}

bool nmAltDisconnectDevice(NetManagerKind kind, const char *device, char *errBuf, size_t errSize)
{
	char out[256];
	out[0] = '\0';
	bool ok = false;
	if (kind == NET_MGR_IWCTL && device != NULL && device[0] != '\0')
	{
		const char *args[] = { "iwctl", "station", device, "disconnect", NULL };
		ok = netRunToolArgv("iwctl", args, out, sizeof(out), 6000);
	}
	else if (kind == NET_MGR_CONNMAN && device != NULL && device[0] != '\0')
	{
		const char *args[] = { "connmanctl", "disconnect", device, NULL };
		ok = netRunToolArgv("connmanctl", args, out, sizeof(out), 6000);
	}
	else if (kind == NET_MGR_WPA_CLI)
	{
		const char *args[] = { "wpa_cli", "disconnect", NULL };
		ok = netRunToolArgv("wpa_cli", args, out, sizeof(out), 6000);
	}
	if (!ok && errBuf != NULL && errSize > 0)
	{
		netTrimTrailing(out);
		snprintf(errBuf, errSize, "%s", out[0] != '\0' ? out : "Failed to disconnect.");
	}
	return ok;
}

bool nmAltConnectionAction(NetManagerKind kind, const char *action, const char *idOrName, char *errBuf, size_t errSize)
{
	char out[256];
	out[0] = '\0';
	if (!isSafeAltToken(action) || !isSafeAltToken(idOrName))
	{
		return false;
	}
	bool ok = false;
	if (kind == NET_MGR_IWCTL && strcmp(action, "delete") == 0)
	{
		const char *args[] = { "iwctl", "known-networks", idOrName, "forget", NULL };
		ok = netRunToolArgv("iwctl", args, out, sizeof(out), 6000);
	}
	else if (kind == NET_MGR_WPA_CLI)
	{
		const char *cmd = strcmp(action, "up") == 0 ? "enable_network" : (strcmp(action, "down") == 0 ? "disable_network" : "remove_network");
		const char *args[] = { "wpa_cli", cmd, idOrName, NULL };
		ok = netRunToolArgv("wpa_cli", args, out, sizeof(out), 6000);
	}
	if (!ok && errBuf != NULL && errSize > 0)
	{
		netTrimTrailing(out);
		snprintf(errBuf, errSize, "%s", out[0] != '\0' ? out : "Action not supported by active backend.");
	}
	return ok;
}
