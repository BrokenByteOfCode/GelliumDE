#define _POSIX_C_SOURCE 200809L

#include "veilSettingsNetworkBackend.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int64_t netMonotonicNowMs(void)
{
	struct timespec ts;
	if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
	{
		return 0;
	}
	return (int64_t)ts.tv_sec * 1000LL + (int64_t)(ts.tv_nsec / 1000000L);
}

static bool isSafeCliToken(const char *s)
{
	return s != NULL && s[0] != '\0' && s[0] != '-';
}

static const char *splitEscapedField(const char *p, char *out, size_t outSize)
{
	size_t i = 0;
	while (*p != '\0' && *p != '\n' && *p != '\r')
	{
		if (*p == '\\' && (p[1] == ':' || p[1] == '\\'))
		{
			if (i + 1 < outSize)
			{
				out[i++] = p[1];
			}
			p += 2;
			continue;
		}
		if (*p == ':')
		{
			p++;
			break;
		}
		if (i + 1 < outSize)
		{
			out[i++] = *p;
		}
		p++;
	}
	if (outSize > 0)
	{
		out[i] = '\0';
	}
	return p;
}

static const char *nextLine(const char *p)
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

static bool isShownDeviceType(const char *type)
{
	return strcmp(type, "wifi") == 0
		|| strcmp(type, "ethernet") == 0
		|| strcmp(type, "vpn") == 0
		|| strcmp(type, "wireguard") == 0
		|| strcmp(type, "tun") == 0
		|| strcmp(type, "gsm") == 0
		|| strcmp(type, "bt") == 0;
}

int nmParseDevices(const char *text, NmDeviceInfo *out, int maxCount)
{
	if (text == NULL || out == NULL || maxCount <= 0)
	{
		return 0;
	}
	int count = 0;
	const char *p = text;
	while (*p != '\0' && count < maxCount)
	{
		NmDeviceInfo dev;
		memset(&dev, 0, sizeof(dev));
		const char *cur = splitEscapedField(p, dev.name, sizeof(dev.name));
		cur = splitEscapedField(cur, dev.type, sizeof(dev.type));
		cur = splitEscapedField(cur, dev.state, sizeof(dev.state));
		splitEscapedField(cur, dev.connection, sizeof(dev.connection));
		p = nextLine(p);

		if (dev.name[0] == '\0' || !isShownDeviceType(dev.type))
		{
			continue;
		}
		if (strcmp(dev.connection, "--") == 0)
		{
			dev.connection[0] = '\0';
		}
		out[count++] = dev;
	}
	return count;
}

static int compareWifiAps(const void *a, const void *b)
{
	const NmWifiAp *pa = (const NmWifiAp *)a;
	const NmWifiAp *pb = (const NmWifiAp *)b;
	if (pa->inUse != pb->inUse)
	{
		return pa->inUse ? -1 : 1;
	}
	if (pa->signal != pb->signal)
	{
		return pb->signal - pa->signal;
	}
	return strcmp(pa->ssid, pb->ssid);
}

int nmParseWifiList(const char *text, NmWifiAp *out, int maxCount)
{
	if (text == NULL || out == NULL || maxCount <= 0)
	{
		return 0;
	}
	int count = 0;
	const char *p = text;
	while (*p != '\0')
	{
		char inUseStr[8];
		char ssid[128];
		char sigStr[16];
		char sec[64];
		const char *cur = splitEscapedField(p, inUseStr, sizeof(inUseStr));
		cur = splitEscapedField(cur, ssid, sizeof(ssid));
		cur = splitEscapedField(cur, sigStr, sizeof(sigStr));
		splitEscapedField(cur, sec, sizeof(sec));
		p = nextLine(p);

		if (ssid[0] == '\0')
		{
			continue;
		}
		int signal = atoi(sigStr);
		if (signal < 0) { signal = 0; }
		if (signal > 100) { signal = 100; }
		bool inUse = (inUseStr[0] == '*');
		bool secured = (sec[0] != '\0' && strcmp(sec, "--") != 0);

		int existing = -1;
		for (int i = 0; i < count; i++)
		{
			if (strcmp(out[i].ssid, ssid) == 0)
			{
				existing = i;
				break;
			}
		}
		if (existing >= 0)
		{
			if (inUse || (!out[existing].inUse && signal > out[existing].signal))
			{
				out[existing].inUse = inUse || out[existing].inUse;
				if (signal > out[existing].signal)
				{
					out[existing].signal = signal;
				}
				snprintf(out[existing].security, sizeof(out[existing].security), "%s", secured ? sec : "Open");
				out[existing].secured = secured;
			}
			continue;
		}
		if (count >= maxCount)
		{
			continue;
		}
		NmWifiAp *ap = &out[count++];
		memset(ap, 0, sizeof(*ap));
		snprintf(ap->ssid, sizeof(ap->ssid), "%s", ssid);
		ap->signal = signal;
		snprintf(ap->security, sizeof(ap->security), "%s", secured ? sec : "Open");
		ap->inUse = inUse;
		ap->secured = secured;
	}
	if (count > 1)
	{
		qsort(out, (size_t)count, sizeof(NmWifiAp), compareWifiAps);
	}
	return count;
}

static int compareSavedConns(const void *a, const void *b)
{
	const NmSavedConn *pa = (const NmSavedConn *)a;
	const NmSavedConn *pb = (const NmSavedConn *)b;
	if (pa->active != pb->active)
	{
		return pa->active ? -1 : 1;
	}
	return strcmp(pa->name, pb->name);
}

int nmParseConnections(const char *text, NmSavedConn *out, int maxCount)
{
	if (text == NULL || out == NULL || maxCount <= 0)
	{
		return 0;
	}
	int count = 0;
	const char *p = text;
	while (*p != '\0' && count < maxCount)
	{
		NmSavedConn conn;
		char activeStr[16];
		memset(&conn, 0, sizeof(conn));
		const char *cur = splitEscapedField(p, conn.name, sizeof(conn.name));
		cur = splitEscapedField(cur, conn.uuid, sizeof(conn.uuid));
		cur = splitEscapedField(cur, conn.type, sizeof(conn.type));
		splitEscapedField(cur, activeStr, sizeof(activeStr));
		p = nextLine(p);

		if (conn.uuid[0] == '\0' || strcmp(conn.type, "loopback") == 0)
		{
			continue;
		}
		conn.active = (strcmp(activeStr, "yes") == 0);
		out[count++] = conn;
	}
	if (count > 1)
	{
		qsort(out, (size_t)count, sizeof(NmSavedConn), compareSavedConns);
	}
	return count;
}

bool nmParseIp4(const char *text, char *outIp, size_t outSize)
{
	if (text == NULL || outIp == NULL || outSize == 0)
	{
		return false;
	}
	outIp[0] = '\0';
	const char *p = text;
	while (*p != '\0')
	{
		if (strncmp(p, "IP4.ADDRESS[", 12) == 0)
		{
			const char *colon = strchr(p, ':');
			if (colon != NULL)
			{
				colon++;
				while (*colon == ' ' || *colon == '\t')
				{
					colon++;
				}
				size_t i = 0;
				while (colon[i] != '\0' && colon[i] != '\n' && colon[i] != '\r' && i + 1 < outSize)
				{
					outIp[i] = colon[i];
					i++;
				}
				outIp[i] = '\0';
				return i > 0;
			}
		}
		p = nextLine(p);
	}
	return false;
}

bool netRunToolArgv(const char *prog, const char *const *argv, char *outBuf, size_t outSize, int timeoutMs)
{
	if (outBuf != NULL && outSize > 0)
	{
		outBuf[0] = '\0';
	}
	int pipefd[2];
	if (pipe(pipefd) != 0)
	{
		return false;
	}
	pid_t pid = fork();
	if (pid < 0)
	{
		close(pipefd[0]);
		close(pipefd[1]);
		return false;
	}
	if (pid == 0)
	{
		close(pipefd[0]);
		dup2(pipefd[1], STDOUT_FILENO);
		dup2(pipefd[1], STDERR_FILENO);
		close(pipefd[1]);
		setenv("LC_ALL", "C", 1);
		execvp(prog, (char *const *)argv);
		_exit(127);
	}

	close(pipefd[1]);
	int flags = fcntl(pipefd[0], F_GETFL, 0);
	if (flags >= 0)
	{
		fcntl(pipefd[0], F_SETFL, flags | O_NONBLOCK);
	}

	size_t total = 0;
	int64_t deadlineMs = netMonotonicNowMs() + (int64_t)timeoutMs;
	bool eof = false;
	while (!eof)
	{
		int64_t remainingMs = deadlineMs - netMonotonicNowMs();
		if (remainingMs <= 0)
		{
			break;
		}
		int waitMs = remainingMs > 50 ? 50 : (int)remainingMs;
		struct pollfd pfd;
		pfd.fd = pipefd[0];
		pfd.events = POLLIN;
		pfd.revents = 0;
		int pr = poll(&pfd, 1, waitMs);
		if (pr > 0)
		{
			char tmp[512];
			ssize_t n = read(pipefd[0], tmp, sizeof(tmp));
			if (n > 0)
			{
				if (outBuf != NULL && total + 1 < outSize)
				{
					size_t copy = (size_t)n;
					if (total + copy >= outSize)
					{
						copy = outSize - total - 1;
					}
					memcpy(outBuf + total, tmp, copy);
					total += copy;
					outBuf[total] = '\0';
				}
			}
			else if (n == 0)
			{
				eof = true;
			}
			else if (errno != EAGAIN && errno != EWOULDBLOCK)
			{
				eof = true;
			}
		}
		else if (pr < 0 && errno != EINTR)
		{
			break;
		}
	}
	close(pipefd[0]);

	if (!eof)
	{
		kill(pid, SIGKILL);
	}
	int status = 0;
	while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
	{
	}
	return eof && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

void netTrimTrailing(char *buf)
{
	if (buf == NULL)
	{
		return;
	}
	size_t len = strlen(buf);
	while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r' || buf[len - 1] == ' '))
	{
		buf[--len] = '\0';
	}
}

bool nmQuerySnapshot(NmSnapshot *out, bool rescan)
{
	if (out == NULL)
	{
		return false;
	}
	memset(out, 0, sizeof(*out));

	char buf[8192];
	const char *radioArgs[] = { "nmcli", "-t", "radio", "wifi", NULL };
	if (!netRunToolArgv("nmcli", radioArgs, buf, sizeof(buf), 2000))
	{
		return nmAltQuerySnapshot(NET_MGR_NONE, out, rescan);
	}
	out->backend = NET_MGR_NMCLI;
	snprintf(out->backendName, sizeof(out->backendName), "%s", "NetworkManager");
	out->nmAvailable = true;
	netTrimTrailing(buf);
	out->wifiEnabled = (strcmp(buf, "enabled") == 0);

	const char *devArgs[] = { "nmcli", "-t", "-f", "DEVICE,TYPE,STATE,CONNECTION", "device", "status", NULL };
	if (netRunToolArgv("nmcli", devArgs, buf, sizeof(buf), 3000))
	{
		out->deviceCount = nmParseDevices(buf, out->devices, NM_MAX_DEVICES);
	}

	for (int i = 0; i < out->deviceCount; i++)
	{
		if (strcmp(out->devices[i].type, "wifi") == 0)
		{
			out->wifiHardwarePresent = true;
			if (out->primaryWifiDev[0] == '\0')
			{
				snprintf(out->primaryWifiDev, sizeof(out->primaryWifiDev), "%s", out->devices[i].name);
			}
		}
		if (strcmp(out->devices[i].state, "connected") == 0)
		{
			const char *ipArgs[] = { "nmcli", "-t", "-f", "IP4.ADDRESS", "device", "show", out->devices[i].name, NULL };
			char ipBuf[1024];
			if (netRunToolArgv("nmcli", ipArgs, ipBuf, sizeof(ipBuf), 2000))
			{
				nmParseIp4(ipBuf, out->devices[i].ip4, sizeof(out->devices[i].ip4));
			}
		}
	}

	const char *connArgs[] = { "nmcli", "-t", "-f", "NAME,UUID,TYPE,ACTIVE", "connection", "show", NULL };
	if (netRunToolArgv("nmcli", connArgs, buf, sizeof(buf), 3000))
	{
		out->savedCount = nmParseConnections(buf, out->saved, NM_MAX_SAVED);
	}

	if (out->wifiEnabled && out->wifiHardwarePresent)
	{
		const char *wifiArgs[] = {
			"nmcli", "-t", "-f", "IN-USE,SSID,SIGNAL,SECURITY", "device", "wifi", "list",
			"--rescan", rescan ? "yes" : "auto", NULL
		};
		if (netRunToolArgv("nmcli", wifiArgs, buf, sizeof(buf), rescan ? 8000 : 4000))
		{
			out->apCount = nmParseWifiList(buf, out->aps, NM_MAX_APS);
		}
		for (int i = 0; i < out->apCount; i++)
		{
			for (int j = 0; j < out->savedCount; j++)
			{
				if (strcmp(out->saved[j].type, "802-11-wireless") == 0 && strcmp(out->saved[j].name, out->aps[i].ssid) == 0)
				{
					out->aps[i].saved = true;
					break;
				}
			}
		}
	}
	return true;
}

bool nmSetWifiEnabled(bool enabled, char *errBuf, size_t errSize)
{
	const char *args[] = { "nmcli", "radio", "wifi", enabled ? "on" : "off", NULL };
	char out[512];
	if (netRunToolArgv("nmcli", args, out, sizeof(out), 4000))
	{
		return true;
	}
	netTrimTrailing(out);
	if (errBuf != NULL && errSize > 0)
	{
		snprintf(errBuf, errSize, "%s", out[0] != '\0' ? out : "Failed to toggle Wi-Fi.");
	}
	return false;
}

bool nmConnectWifi(const char *ssid, const char *password, bool useSaved, char *errBuf, size_t errSize)
{
	if (!isSafeCliToken(ssid))
	{
		if (errBuf != NULL && errSize > 0)
		{
			snprintf(errBuf, errSize, "%s", "Invalid network name.");
		}
		return false;
	}
	if (password != NULL && password[0] == '-')
	{
		if (errBuf != NULL && errSize > 0)
		{
			snprintf(errBuf, errSize, "%s", "Wi-Fi passwords starting with '-' are not supported via nmcli arguments.");
		}
		return false;
	}
	char out[512];
	out[0] = '\0';
	bool ok = false;
	if (useSaved)
	{
		const char *args[] = { "nmcli", "connection", "up", "id", "--", ssid, NULL };
		ok = netRunToolArgv("nmcli", args, out, sizeof(out), 15000);
	}
	else if (password != NULL && password[0] != '\0')
	{
		const char *args[] = { "nmcli", "device", "wifi", "connect", ssid, "password", password, NULL };
		ok = netRunToolArgv("nmcli", args, out, sizeof(out), 15000);
	}
	else
	{
		const char *args[] = { "nmcli", "device", "wifi", "connect", ssid, NULL };
		ok = netRunToolArgv("nmcli", args, out, sizeof(out), 15000);
	}
	if (ok)
	{
		return true;
	}
	netTrimTrailing(out);
	if (errBuf != NULL && errSize > 0)
	{
		snprintf(errBuf, errSize, "%s", out[0] != '\0' ? out : "Failed to connect to Wi-Fi.");
	}
	return false;
}

bool nmDisconnectDevice(const char *device, char *errBuf, size_t errSize)
{
	if (!isSafeCliToken(device))
	{
		return false;
	}
	const char *args[] = { "nmcli", "device", "disconnect", "--", device, NULL };
	char out[512];
	out[0] = '\0';
	if (netRunToolArgv("nmcli", args, out, sizeof(out), 6000))
	{
		return true;
	}
	netTrimTrailing(out);
	if (errBuf != NULL && errSize > 0)
	{
		snprintf(errBuf, errSize, "%s", out[0] != '\0' ? out : "Failed to disconnect device.");
	}
	return false;
}

bool nmConnectionAction(const char *action, const char *uuid, char *errBuf, size_t errSize)
{
	if (!isSafeCliToken(action) || !isSafeCliToken(uuid))
	{
		return false;
	}
	const char *args[] = { "nmcli", "connection", action, "uuid", "--", uuid, NULL };
	char out[512];
	out[0] = '\0';
	if (netRunToolArgv("nmcli", args, out, sizeof(out), 10000))
	{
		return true;
	}
	netTrimTrailing(out);
	if (errBuf != NULL && errSize > 0)
	{
		snprintf(errBuf, errSize, "%s", out[0] != '\0' ? out : "NetworkManager action failed.");
	}
	return false;
}
