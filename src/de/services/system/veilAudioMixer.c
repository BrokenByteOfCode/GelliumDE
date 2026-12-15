#define _POSIX_C_SOURCE 200809L

#include "services/system/veilAudioMixer.h"
#include "utils/veilExec.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

static int clampVol(int pct, int maxPct)
{
	if (pct < 0)
	{
		return 0;
	}
	if (pct > maxPct)
	{
		return maxPct;
	}
	return pct;
}

static void trimNewlines(char *s)
{
	if (s == NULL)
	{
		return;
	}
	size_t len = strlen(s);
	while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r' || s[len - 1] == ' '))
	{
		s[len - 1] = '\0';
		len--;
	}
}

const char *veilAudioMixerBackendLabel(VeilAudioBackendKind kind)
{
	switch (kind)
	{
		case VEIL_AUDIO_WPCTL:
			return "PipeWire";
		case VEIL_AUDIO_PACTL:
			return "PulseAudio";
		case VEIL_AUDIO_AMIXER:
			return "ALSA";
		case VEIL_AUDIO_SNDIOCTL:
			return "sndio";
		case VEIL_AUDIO_MIXER:
			return "OSS";
		default:
			return "Auto";
	}
}

static bool queryMixerWpctl(VeilAudioSnapshot *out)
{
	if (!veilAudioHasServerSocket() || !veilExecFindInPath("wpctl", NULL, 0))
	{
		return false;
	}

	char buf[16384];
	char *const argv[] = { "wpctl", "status", NULL };
	if (!veilExecRunArgvCapture(argv, buf, (int)sizeof(buf)))
	{
		return false;
	}

	if (!veilAudioParseWpctlStatus(buf, out))
	{
		return false;
	}

	for (int i = 0; i < out->streamCount; i++)
	{
		char volBuf[128];
		char *const volArgv[] = { "wpctl", "get-volume", out->streams[i].id, NULL };
		if (veilExecRunArgvCapture(volArgv, volBuf, (int)sizeof(volBuf)))
		{
			int pct = 100;
			bool muted = false;
			if (veilAudioParseWpctl(volBuf, &pct, &muted))
			{
				out->streams[i].volumePercent = pct;
				out->streams[i].muted = muted;
			}
		}
	}

	out->backend = VEIL_AUDIO_WPCTL;
	out->available = true;
	out->supportsOutputSelect = true;
	out->supportsInputSelect = true;
	out->supportsAppStreams = true;
	return true;
}

static bool queryMixerPactl(VeilAudioSnapshot *out)
{
	if (!veilAudioHasServerSocket() || !veilExecFindInPath("pactl", NULL, 0))
	{
		return false;
	}

	char defSink[128] = "";
	char *const defSinkArgv[] = { "pactl", "get-default-sink", NULL };
	if (veilExecRunArgvCapture(defSinkArgv, defSink, (int)sizeof(defSink)))
	{
		trimNewlines(defSink);
	}

	char sinksBuf[32768];
	char *const sinksArgv[] = { "pactl", "list", "sinks", NULL };
	if (!veilExecRunArgvCapture(sinksArgv, sinksBuf, (int)sizeof(sinksBuf)))
	{
		return false;
	}
	out->outputCount = veilAudioParsePactlDevices(
		sinksBuf,
		defSink,
		false,
		out->outputs,
		VEIL_AUDIO_MAX_DEVICES,
		&out->defaultOutputIndex
	);

	char defSrc[128] = "";
	char *const defSrcArgv[] = { "pactl", "get-default-source", NULL };
	if (veilExecRunArgvCapture(defSrcArgv, defSrc, (int)sizeof(defSrc)))
	{
		trimNewlines(defSrc);
	}

	char srcBuf[32768];
	char *const srcArgv[] = { "pactl", "list", "sources", NULL };
	if (veilExecRunArgvCapture(srcArgv, srcBuf, (int)sizeof(srcBuf)))
	{
		out->inputCount = veilAudioParsePactlDevices(
			srcBuf,
			defSrc,
			true,
			out->inputs,
			VEIL_AUDIO_MAX_DEVICES,
			&out->defaultInputIndex
		);
	}

	char streamBuf[32768];
	char *const streamArgv[] = { "pactl", "list", "sink-inputs", NULL };
	if (veilExecRunArgvCapture(streamArgv, streamBuf, (int)sizeof(streamBuf)))
	{
		out->streamCount = veilAudioParsePactlStreams(streamBuf, out->streams, VEIL_AUDIO_MAX_STREAMS);
	}

	if (out->outputCount == 0 && out->inputCount == 0)
	{
		return false;
	}

	out->backend = VEIL_AUDIO_PACTL;
	out->available = true;
	out->supportsOutputSelect = true;
	out->supportsInputSelect = true;
	out->supportsAppStreams = true;
	return true;
}

static bool isAlsaCaptureControl(const char *name)
{
	return strcasecmp(name, "Capture") == 0 ||
		strcasecmp(name, "Mic") == 0 ||
		strcasecmp(name, "Internal Mic") == 0 ||
		strcasecmp(name, "Front Mic") == 0 ||
		strcasecmp(name, "Rear Mic") == 0;
}

static bool isAlsaPlaybackControl(const char *name)
{
	return strcasecmp(name, "Master") == 0 ||
		strcasecmp(name, "PCM") == 0 ||
		strcasecmp(name, "Headphone") == 0 ||
		strcasecmp(name, "Speaker") == 0 ||
		strcasecmp(name, "Front") == 0 ||
		strcasecmp(name, "Line Out") == 0;
}

static bool queryMixerAmixer(VeilAudioSnapshot *out)
{
	if (!veilExecFindInPath("amixer", NULL, 0))
	{
		return false;
	}

	char scBuf[8192];
	char names[24][64];
	int nameCount = 0;
	char *const scArgv[] = { "amixer", "scontrols", NULL };
	if (veilExecRunArgvCapture(scArgv, scBuf, (int)sizeof(scBuf)))
	{
		nameCount = veilAudioParseAmixerControls(scBuf, names, 24);
	}

	for (int i = 0; i < nameCount; i++)
	{
		char buf[512];
		char *const argv[] = { "amixer", "get", names[i], NULL };
		int pct = 0;
		bool muted = false;
		if (!veilExecRunArgvCapture(argv, buf, (int)sizeof(buf)) || !veilAudioParseAmixer(buf, &pct, &muted))
		{
			continue;
		}
		if (isAlsaPlaybackControl(names[i]) && out->outputCount < VEIL_AUDIO_MAX_DEVICES)
		{
			VeilAudioDevice *d = &out->outputs[out->outputCount];
			snprintf(d->id, sizeof(d->id), "%.127s", names[i]);
			snprintf(d->name, sizeof(d->name), "%.127s", names[i]);
			d->volumePercent = pct;
			d->muted = muted;
			d->isDefault = (out->outputCount == 0);
			if (d->isDefault)
			{
				out->defaultOutputIndex = 0;
			}
			out->outputCount++;
		}
		else if (isAlsaCaptureControl(names[i]) && out->inputCount < VEIL_AUDIO_MAX_DEVICES)
		{
			VeilAudioDevice *d = &out->inputs[out->inputCount];
			snprintf(d->id, sizeof(d->id), "%.127s", names[i]);
			snprintf(d->name, sizeof(d->name), "%.127s", names[i]);
			d->volumePercent = pct;
			d->muted = muted;
			d->isDefault = (out->inputCount == 0);
			if (d->isDefault)
			{
				out->defaultInputIndex = 0;
			}
			out->inputCount++;
		}
	}

	if (out->outputCount == 0 && out->inputCount == 0)
	{
		return false;
	}

	out->backend = VEIL_AUDIO_AMIXER;
	out->available = true;
	out->supportsOutputSelect = false;
	out->supportsInputSelect = false;
	out->supportsAppStreams = false;
	return true;
}

static bool queryMixerSndioctl(VeilAudioSnapshot *out)
{
	if (!veilExecFindInPath("sndioctl", NULL, 0))
	{
		return false;
	}

	char levelBuf[64];
	char muteBuf[64];
	char *const outLvlArgv[] = { "sndioctl", "-n", "output.level", NULL };
	if (!veilExecRunArgvCapture(outLvlArgv, levelBuf, (int)sizeof(levelBuf)))
	{
		return false;
	}
	char *const outMuteArgv[] = { "sndioctl", "-n", "output.mute", NULL };
	if (!veilExecRunArgvCapture(outMuteArgv, muteBuf, (int)sizeof(muteBuf)))
	{
		muteBuf[0] = '\0';
	}

	int pct = 0;
	bool muted = false;
	if (!veilAudioParseSndioctl(levelBuf, muteBuf, &pct, &muted))
	{
		return false;
	}

	VeilAudioDevice *od = &out->outputs[out->outputCount++];
	snprintf(od->id, sizeof(od->id), "output");
	snprintf(od->name, sizeof(od->name), "Default Output");
	od->volumePercent = pct;
	od->muted = muted;
	od->isDefault = true;
	out->defaultOutputIndex = 0;

	char *const inLvlArgv[] = { "sndioctl", "-n", "input.level", NULL };
	if (veilExecRunArgvCapture(inLvlArgv, levelBuf, (int)sizeof(levelBuf)))
	{
		char *const inMuteArgv[] = { "sndioctl", "-n", "input.mute", NULL };
		if (!veilExecRunArgvCapture(inMuteArgv, muteBuf, (int)sizeof(muteBuf)))
		{
			muteBuf[0] = '\0';
		}
		if (veilAudioParseSndioctl(levelBuf, muteBuf, &pct, &muted))
		{
			VeilAudioDevice *id = &out->inputs[out->inputCount++];
			snprintf(id->id, sizeof(id->id), "input");
			snprintf(id->name, sizeof(id->name), "Default Input");
			id->volumePercent = pct;
			id->muted = muted;
			id->isDefault = true;
			out->defaultInputIndex = 0;
		}
	}

	out->backend = VEIL_AUDIO_SNDIOCTL;
	out->available = true;
	out->supportsOutputSelect = false;
	out->supportsInputSelect = false;
	out->supportsAppStreams = false;
	return true;
}

static bool queryMixerBsd(VeilAudioSnapshot *out)
{
	if (!veilExecFindInPath("mixer", NULL, 0))
	{
		return false;
	}

	int pct = 0;
	bool muted = false;
	char buf[512];
	char *const volArgv[] = { "mixer", "-s", "vol", NULL };
	if (!veilExecRunArgvCapture(volArgv, buf, (int)sizeof(buf)) || !veilAudioParseBsdMixer(buf, &pct, &muted))
	{
		return false;
	}

	VeilAudioDevice *od = &out->outputs[out->outputCount++];
	snprintf(od->id, sizeof(od->id), "vol");
	snprintf(od->name, sizeof(od->name), "Default Output");
	od->volumePercent = pct;
	od->muted = muted;
	od->isDefault = true;
	out->defaultOutputIndex = 0;

	out->backend = VEIL_AUDIO_MIXER;
	out->available = true;
	out->supportsOutputSelect = false;
	out->supportsInputSelect = false;
	out->supportsAppStreams = false;
	return true;
}

static bool queryOneMixerBackend(VeilAudioBackendKind kind, VeilAudioSnapshot *out)
{
	switch (kind)
	{
		case VEIL_AUDIO_WPCTL:
			return queryMixerWpctl(out);
		case VEIL_AUDIO_PACTL:
			return queryMixerPactl(out);
		case VEIL_AUDIO_AMIXER:
			return queryMixerAmixer(out);
		case VEIL_AUDIO_SNDIOCTL:
			return queryMixerSndioctl(out);
		case VEIL_AUDIO_MIXER:
			return queryMixerBsd(out);
		default:
			return false;
	}
}

bool veilAudioMixerQuery(const char *preferredBackend, VeilAudioSnapshot *out)
{
	if (out == NULL)
	{
		return false;
	}
	memset(out, 0, sizeof(*out));
	out->defaultOutputIndex = -1;
	out->defaultInputIndex = -1;

	VeilAudioBackendKind pref = veilAudioParseBackendName(preferredBackend);
	if (pref != VEIL_AUDIO_AUTO)
	{
		return queryOneMixerBackend(pref, out);
	}

	static const VeilAudioBackendKind kOrder[] = {
		VEIL_AUDIO_WPCTL,
		VEIL_AUDIO_PACTL,
		VEIL_AUDIO_AMIXER,
		VEIL_AUDIO_SNDIOCTL,
		VEIL_AUDIO_MIXER
	};
	for (int i = 0; i < 5; i++)
	{
		if (queryOneMixerBackend(kOrder[i], out))
		{
			return true;
		}
	}
	return false;
}

void veilAudioMixerSetDefaultOutput(VeilAudioBackendKind backend, const char *deviceId)
{
	if (deviceId == NULL || deviceId[0] == '\0')
	{
		return;
	}
	if (backend == VEIL_AUDIO_WPCTL)
	{
		char *const argv[] = { "wpctl", "set-default", (char *)deviceId, NULL };
		veilExecSpawnArgv(argv);
	}
	else if (backend == VEIL_AUDIO_PACTL)
	{
		char *const argv[] = { "pactl", "set-default-sink", (char *)deviceId, NULL };
		veilExecSpawnArgv(argv);
	}
}

void veilAudioMixerSetOutputVolume(VeilAudioBackendKind backend, const char *deviceId, int percent)
{
	if (deviceId == NULL || deviceId[0] == '\0')
	{
		return;
	}
	char pctArg[16];
	char fracArg[32];
	if (backend == VEIL_AUDIO_WPCTL)
	{
		snprintf(pctArg, sizeof(pctArg), "%d%%", clampVol(percent, 150));
		char *const argv[] = { "wpctl", "set-volume", (char *)deviceId, pctArg, NULL };
		veilExecSpawnArgv(argv);
	}
	else if (backend == VEIL_AUDIO_PACTL)
	{
		snprintf(pctArg, sizeof(pctArg), "%d%%", clampVol(percent, 150));
		char *const argv[] = { "pactl", "set-sink-volume", (char *)deviceId, pctArg, NULL };
		veilExecSpawnArgv(argv);
	}
	else if (backend == VEIL_AUDIO_AMIXER)
	{
		snprintf(pctArg, sizeof(pctArg), "%d%%", clampVol(percent, 100));
		char *const argv[] = { "amixer", "-q", "set", (char *)deviceId, pctArg, NULL };
		veilExecSpawnArgv(argv);
	}
	else if (backend == VEIL_AUDIO_SNDIOCTL)
	{
		snprintf(fracArg, sizeof(fracArg), "output.level=%.2f", (double)clampVol(percent, 100) / 100.0);
		char *const argv[] = { "sndioctl", "-q", fracArg, NULL };
		veilExecSpawnArgv(argv);
	}
	else if (backend == VEIL_AUDIO_MIXER)
	{
		snprintf(fracArg, sizeof(fracArg), "vol=%.2f", (double)clampVol(percent, 100) / 100.0);
		char *const argv[] = { "mixer", fracArg, NULL };
		veilExecSpawnArgv(argv);
	}
}

void veilAudioMixerToggleOutputMute(VeilAudioBackendKind backend, const char *deviceId)
{
	if (deviceId == NULL || deviceId[0] == '\0')
	{
		return;
	}
	if (backend == VEIL_AUDIO_WPCTL)
	{
		char *const argv[] = { "wpctl", "set-mute", (char *)deviceId, "toggle", NULL };
		veilExecSpawnArgv(argv);
	}
	else if (backend == VEIL_AUDIO_PACTL)
	{
		char *const argv[] = { "pactl", "set-sink-mute", (char *)deviceId, "toggle", NULL };
		veilExecSpawnArgv(argv);
	}
	else if (backend == VEIL_AUDIO_AMIXER)
	{
		char *const argv[] = { "amixer", "-q", "set", (char *)deviceId, "toggle", NULL };
		veilExecSpawnArgv(argv);
	}
	else if (backend == VEIL_AUDIO_SNDIOCTL)
	{
		char *const argv[] = { "sndioctl", "-q", "output.mute=!", NULL };
		veilExecSpawnArgv(argv);
	}
	else if (backend == VEIL_AUDIO_MIXER)
	{
		char *const argv[] = { "mixer", "vol.mute=^", NULL };
		veilExecSpawnArgv(argv);
	}
}

void veilAudioMixerSetDefaultInput(VeilAudioBackendKind backend, const char *deviceId)
{
	if (deviceId == NULL || deviceId[0] == '\0')
	{
		return;
	}
	if (backend == VEIL_AUDIO_WPCTL)
	{
		char *const argv[] = { "wpctl", "set-default", (char *)deviceId, NULL };
		veilExecSpawnArgv(argv);
	}
	else if (backend == VEIL_AUDIO_PACTL)
	{
		char *const argv[] = { "pactl", "set-default-source", (char *)deviceId, NULL };
		veilExecSpawnArgv(argv);
	}
}

void veilAudioMixerSetInputVolume(VeilAudioBackendKind backend, const char *deviceId, int percent)
{
	if (deviceId == NULL || deviceId[0] == '\0')
	{
		return;
	}
	char pctArg[16];
	char fracArg[32];
	if (backend == VEIL_AUDIO_WPCTL)
	{
		snprintf(pctArg, sizeof(pctArg), "%d%%", clampVol(percent, 150));
		char *const argv[] = { "wpctl", "set-volume", (char *)deviceId, pctArg, NULL };
		veilExecSpawnArgv(argv);
	}
	else if (backend == VEIL_AUDIO_PACTL)
	{
		snprintf(pctArg, sizeof(pctArg), "%d%%", clampVol(percent, 150));
		char *const argv[] = { "pactl", "set-source-volume", (char *)deviceId, pctArg, NULL };
		veilExecSpawnArgv(argv);
	}
	else if (backend == VEIL_AUDIO_AMIXER)
	{
		snprintf(pctArg, sizeof(pctArg), "%d%%", clampVol(percent, 100));
		char *const argv[] = { "amixer", "-q", "set", (char *)deviceId, pctArg, NULL };
		veilExecSpawnArgv(argv);
	}
	else if (backend == VEIL_AUDIO_SNDIOCTL)
	{
		snprintf(fracArg, sizeof(fracArg), "input.level=%.2f", (double)clampVol(percent, 100) / 100.0);
		char *const argv[] = { "sndioctl", "-q", fracArg, NULL };
		veilExecSpawnArgv(argv);
	}
}

void veilAudioMixerToggleInputMute(VeilAudioBackendKind backend, const char *deviceId)
{
	if (deviceId == NULL || deviceId[0] == '\0')
	{
		return;
	}
	if (backend == VEIL_AUDIO_WPCTL)
	{
		char *const argv[] = { "wpctl", "set-mute", (char *)deviceId, "toggle", NULL };
		veilExecSpawnArgv(argv);
	}
	else if (backend == VEIL_AUDIO_PACTL)
	{
		char *const argv[] = { "pactl", "set-source-mute", (char *)deviceId, "toggle", NULL };
		veilExecSpawnArgv(argv);
	}
	else if (backend == VEIL_AUDIO_AMIXER)
	{
		char *const argv[] = { "amixer", "-q", "set", (char *)deviceId, "toggle", NULL };
		veilExecSpawnArgv(argv);
	}
	else if (backend == VEIL_AUDIO_SNDIOCTL)
	{
		char *const argv[] = { "sndioctl", "-q", "input.mute=!", NULL };
		veilExecSpawnArgv(argv);
	}
}

void veilAudioMixerSetStreamVolume(VeilAudioBackendKind backend, const char *streamId, int percent)
{
	if (streamId == NULL || streamId[0] == '\0')
	{
		return;
	}
	char pctArg[16];
	snprintf(pctArg, sizeof(pctArg), "%d%%", clampVol(percent, 150));
	if (backend == VEIL_AUDIO_WPCTL)
	{
		char *const argv[] = { "wpctl", "set-volume", (char *)streamId, pctArg, NULL };
		veilExecSpawnArgv(argv);
	}
	else if (backend == VEIL_AUDIO_PACTL)
	{
		char *const argv[] = { "pactl", "set-sink-input-volume", (char *)streamId, pctArg, NULL };
		veilExecSpawnArgv(argv);
	}
}

void veilAudioMixerToggleStreamMute(VeilAudioBackendKind backend, const char *streamId)
{
	if (streamId == NULL || streamId[0] == '\0')
	{
		return;
	}
	if (backend == VEIL_AUDIO_WPCTL)
	{
		char *const argv[] = { "wpctl", "set-mute", (char *)streamId, "toggle", NULL };
		veilExecSpawnArgv(argv);
	}
	else if (backend == VEIL_AUDIO_PACTL)
	{
		char *const argv[] = { "pactl", "set-sink-input-mute", (char *)streamId, "toggle", NULL };
		veilExecSpawnArgv(argv);
	}
}
