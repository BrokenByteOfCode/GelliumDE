#include "veilSettingsNetworkBackend.h"
#include "utils/veilRootExec.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void testParseDevices(void)
{
	const char *sample =
		"lo:loopback:connected (externally):lo\n"
		"wlan0:wifi:connected:Home\\:Net\n"
		"enp3s0:ethernet:unavailable:--\n"
		"p2p-dev-wlan0:wifi-p2p:disconnected:--\n"
		"wg0:wireguard:connected:WorkVPN\n";

	NmDeviceInfo devs[8];
	int count = nmParseDevices(sample, devs, 8);
	assert(count == 3);
	assert(strcmp(devs[0].name, "wlan0") == 0);
	assert(strcmp(devs[0].type, "wifi") == 0);
	assert(strcmp(devs[0].connection, "Home:Net") == 0);
	assert(strcmp(devs[1].name, "enp3s0") == 0);
	assert(devs[1].connection[0] == '\0');
	assert(strcmp(devs[2].name, "wg0") == 0);
}

static void testParseWifiList(void)
{
	const char *sample =
		"::40:WPA2\n"
		" :Cafe\\:WiFi:55:WPA2\n"
		" :Cafe\\:WiFi:82:WPA2\n"
		"*:Home:64:WPA3\n"
		" :OpenSpot:90:--\n";

	NmWifiAp aps[8];
	int count = nmParseWifiList(sample, aps, 8);
	assert(count == 3);
	assert(strcmp(aps[0].ssid, "Home") == 0 && aps[0].inUse && aps[0].secured);
	assert(strcmp(aps[1].ssid, "OpenSpot") == 0 && aps[1].signal == 90 && !aps[1].secured);
	assert(strcmp(aps[2].ssid, "Cafe:WiFi") == 0 && aps[2].signal == 82 && aps[2].secured);
}

static void testParseConnections(void)
{
	const char *sample =
		"lo:0000-0000:loopback:yes\n"
		"Zebra:uuid-1:802-11-wireless:no\n"
		"Home:uuid-2:802-11-wireless:yes\n"
		"Alpha:uuid-3:802-3-ethernet:no\n";

	NmSavedConn conns[8];
	int count = nmParseConnections(sample, conns, 8);
	assert(count == 3);
	assert(strcmp(conns[0].name, "Home") == 0 && conns[0].active);
	assert(strcmp(conns[1].name, "Alpha") == 0 && !conns[1].active);
	assert(strcmp(conns[2].name, "Zebra") == 0 && !conns[2].active);
}

static void testParseIp4(void)
{
	char ip[64];
	const char *sample = "IP4.ADDRESS[1]:192.168.1.42/24\n";
	assert(nmParseIp4(sample, ip, sizeof(ip)));
	assert(strcmp(ip, "192.168.1.42/24") == 0);
	assert(!nmParseIp4("no ip here\n", ip, sizeof(ip)));
}

static void testParseAltBackends(void)
{
	const char *iwDevs =
		"Devices\n"
		"-------\n"
		"Name   Address            Powered  Adapter  Mode\n"
		"wlan0  aa:bb:cc:dd:ee:ff  on       phy0     station\n";
	NmDeviceInfo devs[4];
	bool powered = false;
	assert(nmParseIwctlDevices(iwDevs, devs, 4, &powered) == 1);
	assert(powered && strcmp(devs[0].name, "wlan0") == 0);

	const char *iwNets =
		"Available networks\n"
		"------------------\n"
		"Network name  Security  Signal\n"
		"> HomeWiFi    psk       ****\n"
		"  CafeNet     open      **\n";
	NmWifiAp aps[4];
	assert(nmParseIwctlNetworks(iwNets, aps, 4) == 2);
	assert(strcmp(aps[0].ssid, "HomeWiFi") == 0 && aps[0].inUse && aps[0].secured && aps[0].signal == 100);
	assert(strcmp(aps[1].ssid, "CafeNet") == 0 && !aps[1].inUse && !aps[1].secured && aps[1].signal == 50);

	const char *iwKnown =
		"Known Networks\n"
		"Name       Security  Hidden  Last connected\n"
		"HomeWiFi   psk       no      Today\n";
	NmSavedConn saved[4];
	assert(nmParseIwctlKnown(iwKnown, saved, 4) == 1);
	assert(strcmp(saved[0].name, "HomeWiFi") == 0);

	const char *cm =
		"*AO Wired                ethernet_aabbccddeeff_cable\n"
		"*A  HomeWiFi             wifi_001122334455_486f6d65_managed_psk\n";
	int apC = 0;
	int devC = 0;
	assert(nmParseConnmanServices(cm, aps, 4, &apC, devs, 4, &devC) == 2);
	assert(apC == 1 && strcmp(aps[0].ssid, "HomeWiFi") == 0 && aps[0].inUse);
	assert(devC == 1 && strcmp(devs[0].type, "ethernet") == 0);

	const char *wpaScan =
		"bssid / frequency / signal level / flags / ssid\n"
		"00:11:22:33:44:55\t2412\t-55\t[WPA2-PSK-CCMP][ESS]\tMyLab\n";
	assert(nmParseWpaScanResults(wpaScan, aps, 4, "MyLab") == 1);
	assert(strcmp(aps[0].ssid, "MyLab") == 0 && aps[0].inUse && aps[0].secured && aps[0].signal == 70);

	const char *wpaList =
		"network id / ssid / bssid / flags\n"
		"0\tMyLab\tany\t[CURRENT]\n";
	assert(nmParseWpaListNetworks(wpaList, saved, 4) == 1);
	assert(strcmp(saved[0].uuid, "0") == 0 && strcmp(saved[0].name, "MyLab") == 0 && saved[0].active);
}

static void testRootExecHelpers(void)
{
	const char *cmd[5] = { "ip", "link", "set", "dev", "eno1" };
	const char *cmdNull[6] = { "ip", "link", "set", "dev", "eno1", NULL };
	(void)cmd;
	const char *sudoArgv[16];
	int n = veilRootBuildSudoArgv(cmdNull, sudoArgv, 16);
	assert(n == 11);
	assert(strcmp(sudoArgv[0], "sudo") == 0);
	assert(strcmp(sudoArgv[1], "-S") == 0);
	assert(strcmp(sudoArgv[2], "-k") == 0);
	assert(strcmp(sudoArgv[3], "-p") == 0);
	assert(strcmp(sudoArgv[4], "") == 0);
	assert(strcmp(sudoArgv[5], "--") == 0);
	assert(strcmp(sudoArgv[6], "ip") == 0);
	assert(sudoArgv[11] == NULL);

	assert(veilRootIsAuthError("sudo: Sorry, try again."));
	assert(veilRootIsAuthError("sudo: 1 incorrect password attempt"));
	assert(veilRootIsAuthError("user is not in the sudoers file"));
	assert(!veilRootIsAuthError("Cannot find device \"wlan9\""));

	char secret[8] = "pw12345";
	veilRootZeroMemory(secret, sizeof(secret));
	for (size_t i = 0; i < sizeof(secret); i++)
	{
		assert(secret[i] == 0);
	}
}

int main(void)
{
	testParseDevices();
	testParseWifiList();
	testParseConnections();
	testParseIp4();
	testParseAltBackends();
	testRootExecHelpers();
	printf("test_network_settings: all checks passed\n");
	return 0;
}
