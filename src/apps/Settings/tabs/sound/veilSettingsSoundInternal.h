#ifndef VEIL_SETTINGS_SOUND_INTERNAL_H
#define VEIL_SETTINGS_SOUND_INTERNAL_H

#include "veilSettingsSound.h"
#include "services/system/veilAudioMixer.h"
#include "ui/veilUi.h"
#include "utils/veilAnim.h"

#define SOUND_DD_H 36.0
#define SOUND_DD_ITEM_H 30.0

typedef enum
{
	SOUND_DD_NONE = 0,
	SOUND_DD_OUTPUT,
	SOUND_DD_INPUT
} SoundDropdownKind;

typedef enum
{
	SOUND_DRAG_NONE = 0,
	SOUND_DRAG_OUTPUT_VOL,
	SOUND_DRAG_INPUT_VOL,
	SOUND_DRAG_STREAM_VOL
} SoundDragKind;

typedef struct
{
	VeilRect muteRect;
	VeilRect sliderRect;
} SoundStreamHit;

typedef struct
{
	VeilAudioSnapshot snapshot;
	bool loading;
	bool initialized;
	VeilSmoothScroll scroll;
	SoundDropdownKind openMenu;
	VeilSpring menuSpring;
	int hoveredItem;
	SoundDropdownKind hoveredTrigger;
	SoundDragKind dragKind;
	int dragStreamIdx;
	uint64_t lastVersion;
	double contentHeight;

	VeilRect outputTrigRect;
	VeilRect outputMuteRect;
	VeilRect outputSliderRect;
	VeilRect inputTrigRect;
	VeilRect inputMuteRect;
	VeilRect inputSliderRect;
	SoundStreamHit streamHits[VEIL_AUDIO_MAX_STREAMS];
} SoundTabState;

SoundTabState *veilSettingsSoundState(void);
void veilSettingsSoundComputeLayout(double cx, double cw, double scrollY);
void veilSettingsSoundOpenMenu(const VeilState *state, SoundDropdownKind kind);
void veilSettingsSoundCloseMenu(void);
void veilSettingsSoundGetMenuParams(
	SoundDropdownKind kind,
	double cx,
	double cw,
	double ch,
	const char **labelsOut,
	int *countOut,
	double *mxOut,
	double *myOut,
	double *mwOut,
	double *mhOut
);

#endif
