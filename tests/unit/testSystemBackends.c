#define _POSIX_C_SOURCE 200809L

#include "services/system/veilAudioBackend.h"
#include "services/system/veilAudioManager.h"
#include "services/system/veilAudioMixer.h"
#include "services/system/veilNetworkBackend.h"
#include "utils/veilExec.h"

#include <stdio.h>
#include <string.h>

static int gFailures = 0;

static void check(bool cond, const char *name)
{
	if (!cond)
	{
		fprintf(stderr, "FAIL: %s\n", name);
		gFailures++;
	}
}

static void testExecHelpers(void)
{
	char path[256];
	check(veilExecFindInPath("/bin/sh", path, (int)sizeof(path)), "find /bin/sh");
	check(strcmp(path, "/bin/sh") == 0, "find /bin/sh path");
	check(veilExecFindInPath("sh", path, (int)sizeof(path)), "find sh in PATH");
	check(!veilExecFindInPath("gellium_nonexistent_binary_12345", path, (int)sizeof(path)), "missing binary");

	char out[64];
	char *const argv[] = { "sh", "-c", "printf ok", NULL };
	check(veilExecRunArgvCapture(argv, out, (int)sizeof(out)), "veilExecRunArgvCapture");
	check(strcmp(out, "ok") == 0, "veilExecRunArgvCapture output");
}

static void testAudioParsers(void)
{
	int pct = 0;
	bool muted = false;

	check(veilAudioParseBackendName("pipewire") == VEIL_AUDIO_WPCTL, "audio name pipewire");
	check(veilAudioParseBackendName("alsa") == VEIL_AUDIO_AMIXER, "audio name alsa");
	check(veilAudioParseBackendName("sndio") == VEIL_AUDIO_SNDIOCTL, "audio name sndio");
	check(veilAudioParseBackendName("oss") == VEIL_AUDIO_MIXER, "audio name oss");

	check(veilAudioParseWpctl("Volume: 0.65 [MUTED]", &pct, &muted), "wpctl parse");
	check(pct == 65 && muted, "wpctl values");

	check(veilAudioParsePactlVolume("Volume: front-left: 49152 / 75% / -7.50 dB", &pct), "pactl parse");
	check(pct == 75, "pactl value");

	check(veilAudioParseAmixer("  Mono: Playback 42 [48%] [-12.00dB] [off]", &pct, &muted), "amixer off");
	check(pct == 48 && muted, "amixer off values");
	check(veilAudioParseAmixer("  Front Left: Playback 64 [90%] [on]", &pct, &muted), "amixer on");
	check(pct == 90 && !muted, "amixer on values");

	check(veilAudioParseSndioctl("0.720", "1", &pct, &muted), "sndioctl parse");
	check(pct == 72 && muted, "sndioctl values");

	check(veilAudioParseBsdMixer("vol.volume=0.80:0.80\nvol.mute=1\n", &pct, &muted), "bsd mixer modern");
	check(pct == 80 && muted, "bsd mixer modern values");
	check(veilAudioParseBsdMixer("Mixer vol      is currently set to  55:55\n", &pct, &muted) == false, "bsd mixer ignores prose");
	check(veilAudioParseBsdMixer("vol:55:55", &pct, &muted), "bsd mixer legacy");
	check(pct == 55 && !muted, "bsd mixer legacy values");
}

static void testNetworkParsers(void)
{
	VeilNetworkStatus st;
	memset(&st, 0, sizeof(st));

	check(veilNetworkParseBackendName("iwd") == VEIL_NET_BACKEND_IWCTL, "net name iwd");
	check(veilNetworkParseBackendName("wpa_supplicant") == VEIL_NET_BACKEND_WPA_CLI, "net name wpa");
	check(veilNetworkRssiToPercent(-40) == 100, "rssi -40");
	check(veilNetworkRssiToPercent(-90) == 0, "rssi -90");
	check(veilNetworkRssiToPercent(-65) == 50, "rssi -65");

	check(veilNetworkParseNmcliDev("wifi:connected:HomeNet\nethernet:disconnected:--\n", &st), "nmcli wifi");
	check(st.connected && st.kind == VEIL_NET_WIFI && strcmp(st.name, "HomeNet") == 0, "nmcli wifi values");
	check(veilNetworkParseNmcliWifiSignal(" :42\n*:87\n") == 87, "nmcli signal");

	char iface[64];
	const char *iwctlList =
		"                                    Stations\n"
		"--------------------------------------------------------------------------------\n"
		"  \033[1;34mwlan0\033[0m             connected         \n";
	check(veilNetworkParseIwctlStationList(iwctlList, iface, (int)sizeof(iface)), "iwctl list");
	check(strcmp(iface, "wlan0") == 0, "iwctl iface");

	memset(&st, 0, sizeof(st));
	const char *iwctlShow =
		"  State                 connected\n"
		"  Connected network     VoidNet\n"
		"  RSSI                  -55 dBm\n";
	check(veilNetworkParseIwctlShow(iwctlShow, &st), "iwctl show");
	check(st.connected && st.kind == VEIL_NET_WIFI && strcmp(st.name, "VoidNet") == 0 && st.wifiSignal == 70, "iwctl show values");

	memset(&st, 0, sizeof(st));
	check(veilNetworkParseConnmanServices("*AO Wired                ethernet_001122334455_cable\n", &st), "connman eth");
	check(st.connected && st.kind == VEIL_NET_ETHERNET && strcmp(st.name, "Wired") == 0, "connman eth values");

	memset(&st, 0, sizeof(st));
	check(veilNetworkParseWpaStatus("bssid=00:11\nssid=CafeWifi\nwpa_state=COMPLETED\n", &st), "wpa_cli status");
	check(st.connected && st.kind == VEIL_NET_WIFI && strcmp(st.name, "CafeWifi") == 0, "wpa_cli status values");
	check(veilNetworkParseWpaSignal("RSSI=-60\nLINKSPEED=144\n") == 60, "wpa_cli signal");

	char ssid[64];
	int sig = 0;
	check(veilNetworkParseIwLink("Connected to 00:11:22:33:44:55 (on wlan0)\n\tSSID: LabNet\n\tsignal: -50 dBm\n", ssid, (int)sizeof(ssid), &sig), "iw link");
	check(strcmp(ssid, "LabNet") == 0 && sig == 80, "iw link values");
}

static void testAudioMixerParsers(void)
{
	const char *wpctlTxt =
		"PipeWire 'pipewire-0' [1.0.0, user@host, cookie:123]\n"
		"Audio\n"
		" ├─ Devices:\n"
		" │      40. Built-in Audio Analog Stereo     [alsa]\n"
		" ├─ Sinks:\n"
		" │  *   45. Analog Stereo                    [vol: 0.75]\n"
		" │      46. HDMI Output                      [vol: 1.00 MUTED]\n"
		" ├─ Sources:\n"
		" │  *   47. Microphone                       [vol: 0.50 MUTED]\n"
		" └─ Streams:\n"
		"        62. Firefox\n"
		"             63. output_FL       > Analog Stereo:playback_FL\n"
		"Video\n"
		" └─ Sinks:\n"
		"        99. Camera\n";

	VeilAudioSnapshot snap;
	memset(&snap, 0, sizeof(snap));
	snap.defaultOutputIndex = -1;
	snap.defaultInputIndex = -1;
	check(veilAudioParseWpctlStatus(wpctlTxt, &snap), "wpctl status parse");
	check(snap.outputCount == 2 && snap.defaultOutputIndex == 0, "wpctl outputs");
	check(strcmp(snap.outputs[0].id, "45") == 0 && snap.outputs[0].volumePercent == 75 && !snap.outputs[0].muted, "wpctl out 0");
	check(strcmp(snap.outputs[1].id, "46") == 0 && snap.outputs[1].volumePercent == 100 && snap.outputs[1].muted, "wpctl out 1");
	check(snap.inputCount == 1 && snap.defaultInputIndex == 0, "wpctl inputs");
	check(strcmp(snap.inputs[0].id, "47") == 0 && snap.inputs[0].volumePercent == 50 && snap.inputs[0].muted, "wpctl in 0");
	check(snap.streamCount == 1 && strcmp(snap.streams[0].id, "62") == 0 && strcmp(snap.streams[0].appName, "Firefox") == 0, "wpctl stream");

	const char *pactlDevs =
		"Sink #0\n"
		"\tName: alsa_output.pci-0000.analog\n"
		"\tDescription: Built-in Audio\n"
		"\tMute: no\n"
		"\tVolume: front-left: 45875 /  70% / -9.29 dB\n"
		"Sink #1\n"
		"\tName: alsa_output.pci-0000.analog.monitor\n"
		"\tDescription: Monitor of Built-in Audio\n"
		"\tMute: yes\n"
		"\tVolume: front-left: 65536 / 100%\n";

	VeilAudioDevice devs[4];
	int defIdx = -1;
	int devCount = veilAudioParsePactlDevices(pactlDevs, "alsa_output.pci-0000.analog", true, devs, 4, &defIdx);
	check(devCount == 1 && defIdx == 0 && devs[0].isDefault && devs[0].volumePercent == 70, "pactl devices filter monitor");

	const char *pactlStreams =
		"Sink Input #14\n"
		"\tMute: yes\n"
		"\tVolume: front-left: 32768 /  50%\n"
		"\tProperties:\n"
		"\t\tmedia.name = \"AudioStream\"\n"
		"\t\tapplication.name = \"Chromium\"\n";
	VeilAudioStream streams[4];
	int stCount = veilAudioParsePactlStreams(pactlStreams, streams, 4);
	check(stCount == 1 && strcmp(streams[0].id, "14") == 0 && streams[0].muted && streams[0].volumePercent == 50, "pactl stream");
	check(strcmp(streams[0].appName, "Chromium") == 0 && strcmp(streams[0].mediaName, "AudioStream") == 0, "pactl stream props");

	char ctrls[8][64];
	int cCount = veilAudioParseAmixerControls("Simple mixer control 'Master',0\nSimple mixer control 'Capture',0\n", ctrls, 8);
	check(cCount == 2 && strcmp(ctrls[0], "Master") == 0 && strcmp(ctrls[1], "Capture") == 0, "amixer scontrols");
}

int main(void)
{
	testExecHelpers();
	testAudioParsers();
	testAudioMixerParsers();
	testNetworkParsers();
	check(veilAudioManagerShouldHandleEventLine("Event 'change' on sink #42"), "audio mgr sink event");
	check(veilAudioManagerShouldHandleEventLine("Event 'new' on sink-input #17"), "audio mgr sink-input event");
	check(veilAudioManagerShouldHandleEventLine("Event 'change' on source #11"), "audio mgr source event");
	check(veilAudioManagerShouldHandleEventLine("Event 'change' on server #0"), "audio mgr server event");
	check(veilAudioManagerShouldHandleEventLine("Event 'change' on card #3"), "audio mgr card event");
	check(!veilAudioManagerShouldHandleEventLine("Event 'new' on client #99"), "audio mgr ignores client event");
	check(!veilAudioManagerShouldHandleEventLine(""), "audio mgr ignores empty line");

	if (gFailures > 0)
	{
		fprintf(stderr, "%d system backend test(s) failed\n", gFailures);
		return 1;
	}
	printf("All system backend tests passed\n");
	return 0;
}
