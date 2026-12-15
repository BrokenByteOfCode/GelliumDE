#ifndef VEIL_AUDIO_MANAGER_H
#define VEIL_AUDIO_MANAGER_H

#include "services/system/veilAudioMixer.h"

#include <stdbool.h>
#include <stdint.h>

bool veilAudioManagerShouldHandleEventLine(const char *line);

void veilAudioManagerStart(const char *preferredBackend, bool fullMixer);
void veilAudioManagerStop(void);
void veilAudioManagerSetBackend(const char *preferredBackend);
void veilAudioManagerRequestRefresh(void);

int veilAudioManagerGetNotifyFd(void);
void veilAudioManagerDrainNotify(void);

bool veilAudioManagerSyncVolume(int *percentOut, bool *mutedOut, VeilAudioBackendKind *backendOut, uint64_t *lastVersionInOut);
bool veilAudioManagerSyncSnapshot(VeilAudioSnapshot *snapshotOut, bool *loadingOut, uint64_t *lastVersionInOut);

void veilAudioManagerSetDefaultVolume(int percent);
void veilAudioManagerToggleDefaultMute(void);
void veilAudioManagerSetOutputVolume(const char *id, int percent);
void veilAudioManagerToggleOutputMute(const char *id);
void veilAudioManagerSetDefaultOutput(const char *id);
void veilAudioManagerSetInputVolume(const char *id, int percent);
void veilAudioManagerToggleInputMute(const char *id);
void veilAudioManagerSetDefaultInput(const char *id);
void veilAudioManagerSetStreamVolume(const char *id, int percent);
void veilAudioManagerToggleStreamMute(const char *id);

#endif
