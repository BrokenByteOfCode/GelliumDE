#ifndef VEIL_AUDIO_MIXER_H
#define VEIL_AUDIO_MIXER_H

#include "services/system/veilAudioBackend.h"

#include <stdbool.h>

#define VEIL_AUDIO_MAX_DEVICES 24
#define VEIL_AUDIO_MAX_STREAMS 24

typedef struct
{
	char id[128];
	char name[128];
	int volumePercent;
	bool muted;
	bool isDefault;
} VeilAudioDevice;

typedef struct
{
	char id[64];
	char appName[128];
	char mediaName[128];
	int volumePercent;
	bool muted;
} VeilAudioStream;

typedef struct
{
	VeilAudioBackendKind backend;
	bool available;
	bool supportsOutputSelect;
	bool supportsInputSelect;
	bool supportsAppStreams;
	VeilAudioDevice outputs[VEIL_AUDIO_MAX_DEVICES];
	int outputCount;
	int defaultOutputIndex;
	VeilAudioDevice inputs[VEIL_AUDIO_MAX_DEVICES];
	int inputCount;
	int defaultInputIndex;
	VeilAudioStream streams[VEIL_AUDIO_MAX_STREAMS];
	int streamCount;
} VeilAudioSnapshot;

bool veilAudioParseWpctlStatus(const char *text, VeilAudioSnapshot *out);
int veilAudioParsePactlDevices(
	const char *text,
	const char *defaultName,
	bool skipMonitors,
	VeilAudioDevice *out,
	int maxDevices,
	int *defaultIdxOut
);
int veilAudioParsePactlStreams(const char *text, VeilAudioStream *out, int maxStreams);
int veilAudioParseAmixerControls(const char *text, char namesOut[][64], int maxControls);

const char *veilAudioMixerBackendLabel(VeilAudioBackendKind kind);
bool veilAudioMixerQuery(const char *preferredBackend, VeilAudioSnapshot *out);

void veilAudioMixerSetDefaultOutput(VeilAudioBackendKind backend, const char *deviceId);
void veilAudioMixerSetOutputVolume(VeilAudioBackendKind backend, const char *deviceId, int percent);
void veilAudioMixerToggleOutputMute(VeilAudioBackendKind backend, const char *deviceId);

void veilAudioMixerSetDefaultInput(VeilAudioBackendKind backend, const char *deviceId);
void veilAudioMixerSetInputVolume(VeilAudioBackendKind backend, const char *deviceId, int percent);
void veilAudioMixerToggleInputMute(VeilAudioBackendKind backend, const char *deviceId);

void veilAudioMixerSetStreamVolume(VeilAudioBackendKind backend, const char *streamId, int percent);
void veilAudioMixerToggleStreamMute(VeilAudioBackendKind backend, const char *streamId);

#endif
