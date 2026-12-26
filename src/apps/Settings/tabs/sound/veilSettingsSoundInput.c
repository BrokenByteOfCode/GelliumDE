#include "veilSettingsSoundInternal.h"
#include "state/veilState.h"
#include "veilSettingsInternal.h"
#include "services/system/veilAudioManager.h"

#include <X11/keysym.h>
#include <stdio.h>

static void applySliderDrag(VeilState *state, double mx, bool forceCommit)
{
	SoundTabState *st = veilSettingsSoundState();
	VeilAudioSnapshot *snap = &st->snapshot;
	VeilRect sr = { 0.0, 0.0, 1.0, 1.0 };

	if (st->dragKind == SOUND_DRAG_OUTPUT_VOL)
	{
		sr = st->outputSliderRect;
	}
	else if (st->dragKind == SOUND_DRAG_INPUT_VOL)
	{
		sr = st->inputSliderRect;
	}
	else if (st->dragKind == SOUND_DRAG_STREAM_VOL && st->dragStreamIdx >= 0 && st->dragStreamIdx < snap->streamCount)
	{
		sr = st->streamHits[st->dragStreamIdx].sliderRect;
	}
	else
	{
		return;
	}

	double frac = veilUiSliderFractionFromX(sr.x, sr.w, mx);
	int pct = (int)(frac * 100.0 + 0.5);
	(void)forceCommit;

	if (st->dragKind == SOUND_DRAG_OUTPUT_VOL)
	{
		int idx = snap->defaultOutputIndex >= 0 ? snap->defaultOutputIndex : 0;
		if (idx < snap->outputCount)
		{
			snap->outputs[idx].volumePercent = pct;
			snap->outputs[idx].muted = false;
			veilAudioManagerSetOutputVolume(snap->outputs[idx].id, pct);
		}
	}
	else if (st->dragKind == SOUND_DRAG_INPUT_VOL)
	{
		int idx = snap->defaultInputIndex >= 0 ? snap->defaultInputIndex : 0;
		if (idx < snap->inputCount)
		{
			snap->inputs[idx].volumePercent = pct;
			snap->inputs[idx].muted = false;
			veilAudioManagerSetInputVolume(snap->inputs[idx].id, pct);
		}
	}
	else if (st->dragKind == SOUND_DRAG_STREAM_VOL && st->dragStreamIdx >= 0 && st->dragStreamIdx < snap->streamCount)
	{
		snap->streams[st->dragStreamIdx].volumePercent = pct;
		snap->streams[st->dragStreamIdx].muted = false;
		veilAudioManagerSetStreamVolume(snap->streams[st->dragStreamIdx].id, pct);
	}
	(void)state;
}

static void commitDropdownSelection(VeilState *state, SoundDropdownKind kind, int index)
{
	SoundTabState *st = veilSettingsSoundState();
	VeilAudioSnapshot *snap = &st->snapshot;

	if (kind == SOUND_DD_OUTPUT && index >= 0 && index < snap->outputCount)
	{
		for (int i = 0; i < snap->outputCount; i++)
		{
			snap->outputs[i].isDefault = (i == index);
		}
		snap->defaultOutputIndex = index;
		veilAudioManagerSetDefaultOutput(snap->outputs[index].id);
	}
	else if (kind == SOUND_DD_INPUT && index >= 0 && index < snap->inputCount)
	{
		for (int i = 0; i < snap->inputCount; i++)
		{
			snap->inputs[i].isDefault = (i == index);
		}
		snap->defaultInputIndex = index;
		veilAudioManagerSetDefaultInput(snap->inputs[index].id);
	}

	veilSettingsSoundCloseMenu();
}

bool veilSettingsSoundMouseDown(VeilState *state, double cx, double cw, double ch, double mx, double my)
{
	SoundTabState *st = veilSettingsSoundState();
	veilSettingsSoundComputeLayout(cx, cw, st->scroll.position);

	if (st->openMenu != SOUND_DD_NONE)
	{
		const char *labels[VEIL_AUDIO_MAX_DEVICES];
		int count = 0;
		double menuX = 0.0;
		double menuY = 0.0;
		double menuW = 0.0;
		double menuH = 0.0;
		veilSettingsSoundGetMenuParams(st->openMenu, cx, cw, ch, labels, &count, &menuX, &menuY, &menuW, &menuH);
		if (mx >= menuX && mx <= menuX + menuW && my >= menuY && my <= menuY + menuH)
		{
			int idx = (int)((my - menuY - 4.0) / SOUND_DD_ITEM_H);
			if (idx >= 0 && idx < count)
			{
				commitDropdownSelection(state, st->openMenu, idx);
			}
			return true;
		}
		veilSettingsSoundCloseMenu();
		return true;
	}

	if (my < 74.0)
	{
		return false;
	}

	VeilAudioSnapshot *snap = &st->snapshot;
	if (snap->supportsOutputSelect && snap->outputCount > 0 && veilUiRectContains(st->outputTrigRect, mx, my))
	{
		veilSettingsSoundOpenMenu(state, SOUND_DD_OUTPUT);
		return true;
	}

	if (snap->outputCount > 0)
	{
		int outIdx = snap->defaultOutputIndex >= 0 ? snap->defaultOutputIndex : 0;
		if (veilUiRectContains(st->outputMuteRect, mx, my))
		{
			snap->outputs[outIdx].muted = !snap->outputs[outIdx].muted;
			veilAudioManagerToggleOutputMute(snap->outputs[outIdx].id);
			return true;
		}
		if (veilUiRectContains(st->outputSliderRect, mx, my))
		{
			st->dragKind = SOUND_DRAG_OUTPUT_VOL;
			applySliderDrag(state, mx, true);
			return true;
		}
	}

	if (snap->supportsInputSelect && snap->inputCount > 0 && veilUiRectContains(st->inputTrigRect, mx, my))
	{
		veilSettingsSoundOpenMenu(state, SOUND_DD_INPUT);
		return true;
	}

	if (snap->inputCount > 0)
	{
		int inIdx = snap->defaultInputIndex >= 0 ? snap->defaultInputIndex : 0;
		if (veilUiRectContains(st->inputMuteRect, mx, my))
		{
			snap->inputs[inIdx].muted = !snap->inputs[inIdx].muted;
			veilAudioManagerToggleInputMute(snap->inputs[inIdx].id);
			return true;
		}
		if (veilUiRectContains(st->inputSliderRect, mx, my))
		{
			st->dragKind = SOUND_DRAG_INPUT_VOL;
			applySliderDrag(state, mx, true);
			return true;
		}
	}

	for (int i = 0; i < snap->streamCount && i < VEIL_AUDIO_MAX_STREAMS; i++)
	{
		if (veilUiRectContains(st->streamHits[i].muteRect, mx, my))
		{
			snap->streams[i].muted = !snap->streams[i].muted;
			veilAudioManagerToggleStreamMute(snap->streams[i].id);
			return true;
		}
		if (veilUiRectContains(st->streamHits[i].sliderRect, mx, my))
		{
			st->dragKind = SOUND_DRAG_STREAM_VOL;
			st->dragStreamIdx = i;
			applySliderDrag(state, mx, true);
			return true;
		}
	}

	return false;
}

bool veilSettingsSoundMouseMove(VeilState *state, double cx, double cw, double ch, double mx, double my)
{
	SoundTabState *st = veilSettingsSoundState();
	if (st->dragKind != SOUND_DRAG_NONE)
	{
		applySliderDrag(state, mx, false);
		return true;
	}

	veilSettingsSoundComputeLayout(cx, cw, st->scroll.position);

	if (st->openMenu != SOUND_DD_NONE)
	{
		const char *labels[VEIL_AUDIO_MAX_DEVICES];
		int count = 0;
		double menuX = 0.0;
		double menuY = 0.0;
		double menuW = 0.0;
		double menuH = 0.0;
		veilSettingsSoundGetMenuParams(st->openMenu, cx, cw, ch, labels, &count, &menuX, &menuY, &menuW, &menuH);
		int nextItem = -1;
		if (mx >= menuX && mx <= menuX + menuW && my >= menuY && my <= menuY + menuH)
		{
			int idx = (int)((my - menuY - 4.0) / SOUND_DD_ITEM_H);
			if (idx >= 0 && idx < count)
			{
				nextItem = idx;
			}
		}
		if (nextItem != st->hoveredItem)
		{
			st->hoveredItem = nextItem;
			return true;
		}
		return false;
	}

	SoundDropdownKind nextTrig = SOUND_DD_NONE;
	if (my >= 74.0)
	{
		if (st->snapshot.supportsOutputSelect && st->snapshot.outputCount > 0 && veilUiRectContains(st->outputTrigRect, mx, my))
		{
			nextTrig = SOUND_DD_OUTPUT;
		}
		else if (st->snapshot.supportsInputSelect && st->snapshot.inputCount > 0 && veilUiRectContains(st->inputTrigRect, mx, my))
		{
			nextTrig = SOUND_DD_INPUT;
		}
	}
	bool changed = (nextTrig != st->hoveredTrigger);
	st->hoveredTrigger = nextTrig;
	(void)state;
	return changed;
}

void veilSettingsSoundMouseUp(VeilState *state)
{
	SoundTabState *st = veilSettingsSoundState();
	if (st->dragKind != SOUND_DRAG_NONE)
	{
		st->dragKind = SOUND_DRAG_NONE;
		st->dragStreamIdx = -1;
	}
	(void)state;
}

bool veilSettingsSoundScroll(const VeilState *state, double ch, int deltaSteps)
{
	SoundTabState *st = veilSettingsSoundState();
	if (st->openMenu != SOUND_DD_NONE)
	{
		return false;
	}
	double viewH = ch - 74.0;
	double maxScroll = st->contentHeight - viewH;
	if (maxScroll < 0.0)
	{
		maxScroll = 0.0;
	}
	veilScrollSetBounds(&st->scroll, maxScroll);
	veilScrollWheel(&st->scroll, deltaSteps, 46.0, veilAnimNowSec());
	if (state != NULL && state->config.reducedMotion)
	{
		veilScrollUpdate(&st->scroll, 0.0, true);
	}
	return true;
}

bool veilSettingsSoundKey(VeilState *state, KeySym sym)
{
	SoundTabState *st = veilSettingsSoundState();
	if (st->openMenu != SOUND_DD_NONE && sym == XK_Escape)
	{
		veilSettingsSoundCloseMenu();
		return true;
	}
	(void)state;
	return false;
}

VeilCursorKind veilSettingsSoundCursorAt(double cx, double cw, double ch, double mx, double my)
{
	SoundTabState *st = veilSettingsSoundState();
	if (st->dragKind != SOUND_DRAG_NONE)
	{
		return VEIL_CURSOR_GRABBING;
	}

	veilSettingsSoundComputeLayout(cx, cw, st->scroll.position);

	if (st->openMenu != SOUND_DD_NONE)
	{
		const char *labels[VEIL_AUDIO_MAX_DEVICES];
		int count = 0;
		double menuX = 0.0;
		double menuY = 0.0;
		double menuW = 0.0;
		double menuH = 0.0;
		veilSettingsSoundGetMenuParams(st->openMenu, cx, cw, ch, labels, &count, &menuX, &menuY, &menuW, &menuH);
		if (mx >= menuX && mx <= menuX + menuW && my >= menuY && my <= menuY + menuH)
		{
			return VEIL_CURSOR_HAND;
		}
		return VEIL_CURSOR_DEFAULT;
	}

	if (my < 74.0)
	{
		return VEIL_CURSOR_DEFAULT;
	}
	const VeilAudioSnapshot *snap = &st->snapshot;
	if (snap->outputCount > 0 &&
		((snap->supportsOutputSelect && veilUiRectContains(st->outputTrigRect, mx, my)) ||
		veilUiRectContains(st->outputMuteRect, mx, my) ||
		veilUiRectContains(st->outputSliderRect, mx, my)))
	{
		return VEIL_CURSOR_HAND;
	}
	if (snap->inputCount > 0 &&
		((snap->supportsInputSelect && veilUiRectContains(st->inputTrigRect, mx, my)) ||
		veilUiRectContains(st->inputMuteRect, mx, my) ||
		veilUiRectContains(st->inputSliderRect, mx, my)))
	{
		return VEIL_CURSOR_HAND;
	}
	for (int i = 0; i < snap->streamCount && i < VEIL_AUDIO_MAX_STREAMS; i++)
	{
		if (veilUiRectContains(st->streamHits[i].muteRect, mx, my) ||
			veilUiRectContains(st->streamHits[i].sliderRect, mx, my))
		{
			return VEIL_CURSOR_HAND;
		}
	}

	return VEIL_CURSOR_DEFAULT;
}
