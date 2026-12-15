#ifndef VEIL_AUDIO_BACKEND_H
#define VEIL_AUDIO_BACKEND_H

#include <stdbool.h>

typedef enum
{
	VEIL_AUDIO_AUTO = 0,
	VEIL_AUDIO_WPCTL = 1,
	VEIL_AUDIO_PACTL = 2,
	VEIL_AUDIO_AMIXER = 3,
	VEIL_AUDIO_SNDIOCTL = 4,
	VEIL_AUDIO_MIXER = 5
} VeilAudioBackendKind;

VeilAudioBackendKind veilAudioParseBackendName(const char *name);
bool veilAudioParseWpctl(const char *text, int *percentOut, bool *mutedOut);
bool veilAudioParsePactlVolume(const char *text, int *percentOut);
bool veilAudioParseAmixer(const char *text, int *percentOut, bool *mutedOut);
bool veilAudioParseSndioctl(const char *levelText, const char *muteText, int *percentOut, bool *mutedOut);
bool veilAudioParseBsdMixer(const char *text, int *percentOut, bool *mutedOut);

bool veilAudioHasServerSocket(void);
bool veilAudioQuery(const char *preferredBackend, int *percentOut, bool *mutedOut, VeilAudioBackendKind *activeOut);
void veilAudioSetVolume(const char *preferredBackend, VeilAudioBackendKind detected, int percent);
void veilAudioToggleMute(const char *preferredBackend, VeilAudioBackendKind detected);

#endif
