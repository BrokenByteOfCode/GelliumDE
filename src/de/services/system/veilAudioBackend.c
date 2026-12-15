#define _POSIX_C_SOURCE 200809L

#include "services/system/veilAudioBackend.h"
#include "utils/veilExec.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

bool veilAudioHasServerSocket(void)
{
	const char *pulseServer = getenv("PULSE_SERVER");
	if (pulseServer != NULL && pulseServer[0] != '\0')
	{
		return true;
	}

	const char *runtimeDir = getenv("XDG_RUNTIME_DIR");
	if (runtimeDir == NULL || runtimeDir[0] == '\0')
	{
		return false;
	}

	char path[512];
	snprintf(path, sizeof(path), "%.460s/pipewire-0", runtimeDir);
	if (access(path, F_OK) == 0)
	{
		return true;
	}

	snprintf(path, sizeof(path), "%.460s/pulse/native", runtimeDir);
	return access(path, F_OK) == 0;
}

static char gAlsaControl[16] = "Master";

static int clampPercent(int pct, int maxPct)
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

VeilAudioBackendKind veilAudioParseBackendName(const char *name)
{
	if (name == NULL || name[0] == '\0')
	{
		return VEIL_AUDIO_AUTO;
	}
	if (strcasecmp(name, "wpctl") == 0 || strcasecmp(name, "pipewire") == 0)
	{
		return VEIL_AUDIO_WPCTL;
	}
	if (strcasecmp(name, "pactl") == 0 || strcasecmp(name, "pulse") == 0 || strcasecmp(name, "pulseaudio") == 0)
	{
		return VEIL_AUDIO_PACTL;
	}
	if (strcasecmp(name, "amixer") == 0 || strcasecmp(name, "alsa") == 0)
	{
		return VEIL_AUDIO_AMIXER;
	}
	if (strcasecmp(name, "sndioctl") == 0 || strcasecmp(name, "sndio") == 0)
	{
		return VEIL_AUDIO_SNDIOCTL;
	}
	if (strcasecmp(name, "mixer") == 0 || strcasecmp(name, "oss") == 0)
	{
		return VEIL_AUDIO_MIXER;
	}
	return VEIL_AUDIO_AUTO;
}

bool veilAudioParseWpctl(const char *text, int *percentOut, bool *mutedOut)
{
	if (text == NULL)
	{
		return false;
	}
	double vol = 0.0;
	if (sscanf(text, "Volume: %lf", &vol) != 1)
	{
		return false;
	}
	if (percentOut != NULL)
	{
		*percentOut = clampPercent((int)(vol * 100.0 + 0.5), 150);
	}
	if (mutedOut != NULL)
	{
		*mutedOut = strstr(text, "MUTED") != NULL;
	}
	return true;
}

bool veilAudioParsePactlVolume(const char *text, int *percentOut)
{
	if (text == NULL)
	{
		return false;
	}
	const char *pctPos = strchr(text, '%');
	if (pctPos == NULL)
	{
		return false;
	}
	const char *start = pctPos;
	while (start > text && isdigit((unsigned char)*(start - 1)))
	{
		start--;
	}
	if (start == pctPos)
	{
		return false;
	}
	if (percentOut != NULL)
	{
		*percentOut = clampPercent(atoi(start), 150);
	}
	return true;
}

bool veilAudioParseAmixer(const char *text, int *percentOut, bool *mutedOut)
{
	if (text == NULL)
	{
		return false;
	}
	const char *pctPos = strchr(text, '%');
	if (pctPos == NULL)
	{
		return false;
	}
	const char *start = pctPos;
	while (start > text && isdigit((unsigned char)*(start - 1)))
	{
		start--;
	}
	if (start == pctPos)
	{
		return false;
	}
	if (percentOut != NULL)
	{
		*percentOut = clampPercent(atoi(start), 100);
	}
	if (mutedOut != NULL)
	{
		*mutedOut = strstr(text, "[off]") != NULL;
	}
	return true;
}

bool veilAudioParseSndioctl(const char *levelText, const char *muteText, int *percentOut, bool *mutedOut)
{
	if (levelText == NULL || levelText[0] == '\0')
	{
		return false;
	}
	char *endPtr = NULL;
	double level = strtod(levelText, &endPtr);
	if (endPtr == levelText)
	{
		return false;
	}
	if (percentOut != NULL)
	{
		*percentOut = clampPercent((int)(level * 100.0 + 0.5), 100);
	}
	if (mutedOut != NULL)
	{
		*mutedOut = muteText != NULL && atoi(muteText) != 0;
	}
	return true;
}

bool veilAudioParseBsdMixer(const char *text, int *percentOut, bool *mutedOut)
{
	if (text == NULL)
	{
		return false;
	}
	const char *volEq = strstr(text, "vol.volume=");
	if (volEq != NULL)
	{
		double level = 0.0;
		if (sscanf(volEq + 11, "%lf", &level) == 1)
		{
			if (percentOut != NULL)
			{
				*percentOut = clampPercent((int)(level * 100.0 + 0.5), 100);
			}
			if (mutedOut != NULL)
			{
				const char *muteEq = strstr(text, "vol.mute=");
				*mutedOut = muteEq != NULL && atoi(muteEq + 9) != 0;
			}
			return true;
		}
	}

	const char *legacy = strstr(text, "vol:");
	if (legacy != NULL)
	{
		int val = 0;
		if (sscanf(legacy + 4, "%d", &val) == 1)
		{
			if (percentOut != NULL)
			{
				*percentOut = clampPercent(val, 100);
			}
			if (mutedOut != NULL)
			{
				*mutedOut = false;
			}
			return true;
		}
	}
	return false;
}

static bool queryWpctl(int *percentOut, bool *mutedOut)
{
	if (!veilAudioHasServerSocket() || !veilExecFindInPath("wpctl", NULL, 0))
	{
		return false;
	}
	char buf[256];
	char *const argv[] = { "wpctl", "get-volume", "@DEFAULT_AUDIO_SINK@", NULL };
	if (!veilExecRunArgvCapture(argv, buf, (int)sizeof(buf)))
	{
		return false;
	}
	return veilAudioParseWpctl(buf, percentOut, mutedOut);
}

static bool queryPactl(int *percentOut, bool *mutedOut)
{
	if (!veilAudioHasServerSocket() || !veilExecFindInPath("pactl", NULL, 0))
	{
		return false;
	}
	char buf[256];
	bool ok = false;
	char *const volArgv[] = { "pactl", "get-sink-volume", "@DEFAULT_SINK@", NULL };
	if (veilExecRunArgvCapture(volArgv, buf, (int)sizeof(buf)))
	{
		ok = veilAudioParsePactlVolume(buf, percentOut);
	}
	char *const muteArgv[] = { "pactl", "get-sink-mute", "@DEFAULT_SINK@", NULL };
	if (veilExecRunArgvCapture(muteArgv, buf, (int)sizeof(buf)))
	{
		if (mutedOut != NULL)
		{
			*mutedOut = strstr(buf, "yes") != NULL;
		}
		ok = true;
	}
	return ok;
}

static bool queryAmixer(int *percentOut, bool *mutedOut)
{
	if (!veilExecFindInPath("amixer", NULL, 0))
	{
		return false;
	}
	static const char *const kControls[] = { "Master", "PCM" };
	char buf[512];
	for (int i = 0; i < 2; i++)
	{
		char *const argv[] = { "amixer", "get", (char *)kControls[i], NULL };
		if (veilExecRunArgvCapture(argv, buf, (int)sizeof(buf)) &&
			veilAudioParseAmixer(buf, percentOut, mutedOut))
		{
			snprintf(gAlsaControl, sizeof(gAlsaControl), "%s", kControls[i]);
			return true;
		}
	}
	return false;
}

static bool querySndioctl(int *percentOut, bool *mutedOut)
{
	if (!veilExecFindInPath("sndioctl", NULL, 0))
	{
		return false;
	}
	char levelBuf[64];
	char muteBuf[64];
	char *const levelArgv[] = { "sndioctl", "-n", "output.level", NULL };
	if (!veilExecRunArgvCapture(levelArgv, levelBuf, (int)sizeof(levelBuf)))
	{
		return false;
	}
	char *const muteArgv[] = { "sndioctl", "-n", "output.mute", NULL };
	if (!veilExecRunArgvCapture(muteArgv, muteBuf, (int)sizeof(muteBuf)))
	{
		muteBuf[0] = '\0';
	}
	return veilAudioParseSndioctl(levelBuf, muteBuf, percentOut, mutedOut);
}

static bool queryBsdMixer(int *percentOut, bool *mutedOut)
{
	if (!veilExecFindInPath("mixer", NULL, 0))
	{
		return false;
	}
	char buf[512];
	char *const argv[] = { "mixer", "-s", "vol", NULL };
	if (veilExecRunArgvCapture(argv, buf, (int)sizeof(buf)) &&
		veilAudioParseBsdMixer(buf, percentOut, mutedOut))
	{
		return true;
	}
	char *const fallbackArgv[] = { "mixer", "vol", NULL };
	if (veilExecRunArgvCapture(fallbackArgv, buf, (int)sizeof(buf)))
	{
		return veilAudioParseBsdMixer(buf, percentOut, mutedOut);
	}
	return false;
}

static bool queryOneBackend(VeilAudioBackendKind kind, int *percentOut, bool *mutedOut)
{
	switch (kind)
	{
		case VEIL_AUDIO_WPCTL:
			return queryWpctl(percentOut, mutedOut);
		case VEIL_AUDIO_PACTL:
			return queryPactl(percentOut, mutedOut);
		case VEIL_AUDIO_AMIXER:
			return queryAmixer(percentOut, mutedOut);
		case VEIL_AUDIO_SNDIOCTL:
			return querySndioctl(percentOut, mutedOut);
		case VEIL_AUDIO_MIXER:
			return queryBsdMixer(percentOut, mutedOut);
		default:
			return false;
	}
}

bool veilAudioQuery(const char *preferredBackend, int *percentOut, bool *mutedOut, VeilAudioBackendKind *activeOut)
{
	VeilAudioBackendKind pref = veilAudioParseBackendName(preferredBackend);
	if (pref != VEIL_AUDIO_AUTO)
	{
		if (queryOneBackend(pref, percentOut, mutedOut))
		{
			if (activeOut != NULL)
			{
				*activeOut = pref;
			}
			return true;
		}
		return false;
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
		if (queryOneBackend(kOrder[i], percentOut, mutedOut))
		{
			if (activeOut != NULL)
			{
				*activeOut = kOrder[i];
			}
			return true;
		}
	}
	return false;
}

static VeilAudioBackendKind resolveControlBackend(const char *preferredBackend, VeilAudioBackendKind detected)
{
	VeilAudioBackendKind pref = veilAudioParseBackendName(preferredBackend);
	if (pref != VEIL_AUDIO_AUTO)
	{
		return pref;
	}
	if (detected != VEIL_AUDIO_AUTO)
	{
		return detected;
	}
	if (veilExecFindInPath("wpctl", NULL, 0))
	{
		return VEIL_AUDIO_WPCTL;
	}
	if (veilExecFindInPath("pactl", NULL, 0))
	{
		return VEIL_AUDIO_PACTL;
	}
	if (veilExecFindInPath("amixer", NULL, 0))
	{
		return VEIL_AUDIO_AMIXER;
	}
	if (veilExecFindInPath("sndioctl", NULL, 0))
	{
		return VEIL_AUDIO_SNDIOCTL;
	}
	if (veilExecFindInPath("mixer", NULL, 0))
	{
		return VEIL_AUDIO_MIXER;
	}
	return VEIL_AUDIO_AUTO;
}

void veilAudioSetVolume(const char *preferredBackend, VeilAudioBackendKind detected, int percent)
{
	int pct = clampPercent(percent, 100);
	VeilAudioBackendKind kind = resolveControlBackend(preferredBackend, detected);
	char pctArg[16];
	char fracArg[32];

	switch (kind)
	{
		case VEIL_AUDIO_WPCTL:
		{
			snprintf(pctArg, sizeof(pctArg), "%d%%", pct);
			char *const argv[] = { "wpctl", "set-volume", "@DEFAULT_AUDIO_SINK@", pctArg, NULL };
			veilExecSpawnArgv(argv);
			break;
		}
		case VEIL_AUDIO_PACTL:
		{
			snprintf(pctArg, sizeof(pctArg), "%d%%", pct);
			char *const argv[] = { "pactl", "set-sink-volume", "@DEFAULT_SINK@", pctArg, NULL };
			veilExecSpawnArgv(argv);
			break;
		}
		case VEIL_AUDIO_AMIXER:
		{
			snprintf(pctArg, sizeof(pctArg), "%d%%", pct);
			char *const argv[] = { "amixer", "-q", "set", gAlsaControl, pctArg, "unmute", NULL };
			veilExecSpawnArgv(argv);
			break;
		}
		case VEIL_AUDIO_SNDIOCTL:
		{
			snprintf(fracArg, sizeof(fracArg), "output.level=%.2f", (double)pct / 100.0);
			char *const argv[] = { "sndioctl", "-q", fracArg, NULL };
			veilExecSpawnArgv(argv);
			char *const unmuteArgv[] = { "sndioctl", "-q", "output.mute=0", NULL };
			veilExecSpawnArgv(unmuteArgv);
			break;
		}
		case VEIL_AUDIO_MIXER:
		{
			snprintf(fracArg, sizeof(fracArg), "vol=%.2f", (double)pct / 100.0);
			char *const argv[] = { "mixer", fracArg, NULL };
			veilExecSpawnArgv(argv);
			break;
		}
		default:
			break;
	}
}

void veilAudioToggleMute(const char *preferredBackend, VeilAudioBackendKind detected)
{
	VeilAudioBackendKind kind = resolveControlBackend(preferredBackend, detected);

	switch (kind)
	{
		case VEIL_AUDIO_WPCTL:
		{
			char *const argv[] = { "wpctl", "set-mute", "@DEFAULT_AUDIO_SINK@", "toggle", NULL };
			veilExecSpawnArgv(argv);
			break;
		}
		case VEIL_AUDIO_PACTL:
		{
			char *const argv[] = { "pactl", "set-sink-mute", "@DEFAULT_SINK@", "toggle", NULL };
			veilExecSpawnArgv(argv);
			break;
		}
		case VEIL_AUDIO_AMIXER:
		{
			char *const argv[] = { "amixer", "-q", "set", gAlsaControl, "toggle", NULL };
			veilExecSpawnArgv(argv);
			break;
		}
		case VEIL_AUDIO_SNDIOCTL:
		{
			char *const argv[] = { "sndioctl", "-q", "output.mute=!", NULL };
			veilExecSpawnArgv(argv);
			break;
		}
		case VEIL_AUDIO_MIXER:
		{
			char *const argv[] = { "mixer", "vol.mute=^", NULL };
			veilExecSpawnArgv(argv);
			break;
		}
		default:
			break;
	}
}
