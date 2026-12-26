#define _POSIX_C_SOURCE 200809L

#include "veilSettingsSoundInternal.h"
#include "state/veilState.h"
#include "services/system/veilAudioManager.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

static SoundTabState gSound;

SoundTabState *veilSettingsSoundState(void)
{
	return &gSound;
}

void veilSettingsSoundInit(void)
{
	memset(&gSound, 0, sizeof(gSound));
	gSound.snapshot.defaultOutputIndex = -1;
	gSound.snapshot.defaultInputIndex = -1;
	veilScrollInit(&gSound.scroll, 0.22);
	veilSpringInit(&gSound.menuSpring, 0.0, 420.0, 32.0);
	gSound.hoveredItem = -1;
	gSound.dragStreamIdx = -1;
	gSound.initialized = true;
}

void veilSettingsSoundCloseMenu(void)
{
	gSound.openMenu = SOUND_DD_NONE;
	gSound.hoveredItem = -1;
	gSound.menuSpring.target = 0.0;
	gSound.menuSpring.value = 0.0;
	gSound.menuSpring.velocity = 0.0;
}

void veilSettingsSoundOpenMenu(const VeilState *state, SoundDropdownKind kind)
{
	gSound.openMenu = kind;
	gSound.hoveredItem = -1;
	gSound.menuSpring.target = 1.0;
	if (state != NULL && state->config.reducedMotion)
	{
		gSound.menuSpring.value = 1.0;
		gSound.menuSpring.velocity = 0.0;
	}
	else
	{
		gSound.menuSpring.value = 0.15;
		gSound.menuSpring.velocity = 0.0;
	}
}

void veilSettingsSoundReset(void)
{
	veilSettingsSoundCloseMenu();
	gSound.hoveredTrigger = SOUND_DD_NONE;
	gSound.dragKind = SOUND_DRAG_NONE;
	gSound.dragStreamIdx = -1;
}

void veilSettingsSoundShutdown(void)
{
	veilAudioManagerStop();
}

void veilSettingsSoundRefresh(const VeilState *state)
{
	if (!gSound.initialized)
	{
		veilSettingsSoundInit();
	}
	const char *pref = state != NULL ? state->config.audioBackend : "";
	veilAudioManagerStart(pref, true);
	veilAudioManagerSetBackend(pref);
	veilAudioManagerRequestRefresh();
}

bool veilSettingsSoundHasOpenDropdown(void)
{
	return gSound.openMenu != SOUND_DD_NONE;
}

bool veilSettingsSoundUpdate(const VeilState *state, double dt)
{
	bool active = false;
	bool reduced = state != NULL && state->config.reducedMotion;

	if (gSound.dragKind == SOUND_DRAG_NONE)
	{
		if (veilAudioManagerSyncSnapshot(&gSound.snapshot, &gSound.loading, &gSound.lastVersion))
		{
			active = true;
		}
	}

	active |= veilScrollUpdate(&gSound.scroll, dt, reduced);
	if (gSound.openMenu != SOUND_DD_NONE)
	{
		active |= veilSpringStep(&gSound.menuSpring, dt, reduced);
	}
	return active;
}

void veilSettingsSoundComputeLayout(double cx, double cw, double scrollY)
{
	double y = 84.0 - scrollY;

	gSound.outputTrigRect = (VeilRect){ cx + 16.0, y + 36.0, cw - 32.0, SOUND_DD_H };
	gSound.outputMuteRect = (VeilRect){ cx + 16.0, y + 84.0, 28.0, 28.0 };
	gSound.outputSliderRect = (VeilRect){ cx + 54.0, y + 89.0, cw - 122.0, 18.0 };
	y += 136.0;

	gSound.inputTrigRect = (VeilRect){ cx + 16.0, y + 36.0, cw - 32.0, SOUND_DD_H };
	gSound.inputMuteRect = (VeilRect){ cx + 16.0, y + 84.0, 28.0, 28.0 };
	gSound.inputSliderRect = (VeilRect){ cx + 54.0, y + 89.0, cw - 122.0, 18.0 };
	y += 136.0;

	double streamY = y + 40.0;
	for (int i = 0; i < gSound.snapshot.streamCount && i < VEIL_AUDIO_MAX_STREAMS; i++)
	{
		gSound.streamHits[i].muteRect = (VeilRect){ cx + 16.0, streamY + 28.0, 28.0, 28.0 };
		gSound.streamHits[i].sliderRect = (VeilRect){ cx + 54.0, streamY + 33.0, cw - 122.0, 18.0 };
		streamY += 66.0;
	}

	double streamsCardH = gSound.snapshot.streamCount > 0 ? (48.0 + (double)gSound.snapshot.streamCount * 66.0) : 86.0;
	gSound.contentHeight = 84.0 + 136.0 + 136.0 + streamsCardH + 24.0;
}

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
)
{
	double trigY = gSound.outputTrigRect.y;
	int count = 0;

	if (kind == SOUND_DD_OUTPUT)
	{
		count = gSound.snapshot.outputCount;
		for (int i = 0; i < count; i++)
		{
			labelsOut[i] = gSound.snapshot.outputs[i].name;
		}
		trigY = gSound.outputTrigRect.y;
	}
	else if (kind == SOUND_DD_INPUT)
	{
		count = gSound.snapshot.inputCount;
		for (int i = 0; i < count; i++)
		{
			labelsOut[i] = gSound.snapshot.inputs[i].name;
		}
		trigY = gSound.inputTrigRect.y;
	}

	if (countOut != NULL)
	{
		*countOut = count;
	}
	veilDropdownComputeMenuRect(cx + 16.0, trigY, cw - 32.0, SOUND_DD_H, SOUND_DD_ITEM_H, count, ch, mxOut, myOut, mwOut, mhOut);
}

static void renderDeviceCard(
	VeilCanvas *c,
	const VeilTokens *t,
	double cx,
	double cw,
	double cardY,
	const char *title,
	const char *emptyText,
	const VeilAudioDevice *devices,
	int count,
	int defaultIdx,
	bool supportsSelect,
	VeilRect trigRect,
	VeilRect muteRect,
	VeilRect sliderRect,
	bool hoveredTrig,
	bool menuOpen
)
{
	veilCanvasFillStrokeRect(c, cx, cardY, cw, 124.0, t->radiusMedium, t->cardSurface, 1.0, t->border);
	veilDrawText(c, t->fontFamily, 12.5, true, t->textPrimary, cx + 16.0, cardY + 24.0, title);

	const VeilAudioDevice *dev = (defaultIdx >= 0 && defaultIdx < count) ? &devices[defaultIdx] : (count > 0 ? &devices[0] : NULL);
	const char *devLabel = dev != NULL ? dev->name : emptyText;

	if (supportsSelect && count > 0)
	{
		veilDrawDropdownButton(c, t, trigRect.x, trigRect.y, trigRect.w, trigRect.h, devLabel, menuOpen, hoveredTrig, false);
	}
	else
	{
		veilCanvasFillStrokeRect(c, trigRect.x, trigRect.y, trigRect.w, trigRect.h, t->radiusSmall, t->panelSurface, 1.0, t->border);
		veilDrawTextEllipsized(c, t->fontFamily, 12.0, false, t->textSecondary, trigRect.x + 12.0, trigRect.y + 23.0, trigRect.w - 24.0, devLabel);
	}

	int pct = dev != NULL ? dev->volumePercent : 0;
	bool muted = dev != NULL ? dev->muted : true;
	veilDrawVolumeIcon(c, muteRect.x + muteRect.w * 0.5, muteRect.y + muteRect.h * 0.5, 16.0, pct, muted, t->textPrimary, t->textSecondary, t->accent);

	double frac = muted ? 0.0 : veilClamp((double)pct / 100.0, 0.0, 1.0);
	veilDrawSlider(c, t, sliderRect.x, sliderRect.y, sliderRect.w, sliderRect.h, frac);

	char pctBuf[16];
	if (dev == NULL)
	{
		snprintf(pctBuf, sizeof(pctBuf), "--");
	}
	else if (muted)
	{
		snprintf(pctBuf, sizeof(pctBuf), "Muted");
	}
	else
	{
		snprintf(pctBuf, sizeof(pctBuf), "%d%%", pct);
	}
	veilDrawText(c, t->fontFamily, 11.5, false, t->textSecondary, sliderRect.x + sliderRect.w + 10.0, sliderRect.y + 13.0, pctBuf);
}

void veilSettingsSoundRender(VeilCanvas *c, const VeilState *state, double cx, double cw, double ch)
{
	const VeilTokens *t = &state->tokens;
	veilSettingsSoundComputeLayout(cx, cw, gSound.scroll.position);
	double maxScroll = gSound.contentHeight - (ch - 74.0);
	if (maxScroll < 0.0)
	{
		maxScroll = 0.0;
	}
	veilScrollSetBounds(&gSound.scroll, maxScroll);

	veilDrawText(c, t->fontFamily, 22.0, true, t->textPrimary, cx, 42.0, "Sound");
	char subBuf[128];
	if (gSound.loading && !gSound.snapshot.available)
	{
		snprintf(subBuf, sizeof(subBuf), "Probing audio devices...");
	}
	else if (gSound.snapshot.available)
	{
		snprintf(subBuf, sizeof(subBuf), "Active backend: %s", veilAudioMixerBackendLabel(gSound.snapshot.backend));
	}
	else
	{
		snprintf(subBuf, sizeof(subBuf), "No active audio server detected");
	}
	veilDrawTextEllipsized(c, t->fontFamily, 12.0, false, t->textSecondary, cx, 62.0, cw, subBuf);

	veilCanvasPushClip(c, cx - 2.0, 74.0, cw + 4.0, ch - 74.0);

	double y = 84.0 - gSound.scroll.position;
	renderDeviceCard(
		c,
		t,
		cx,
		cw,
		y,
		"Output Device",
		"No output device",
		gSound.snapshot.outputs,
		gSound.snapshot.outputCount,
		gSound.snapshot.defaultOutputIndex,
		gSound.snapshot.supportsOutputSelect,
		gSound.outputTrigRect,
		gSound.outputMuteRect,
		gSound.outputSliderRect,
		gSound.hoveredTrigger == SOUND_DD_OUTPUT,
		gSound.openMenu == SOUND_DD_OUTPUT
	);

	y += 136.0;
	renderDeviceCard(
		c,
		t,
		cx,
		cw,
		y,
		"Input Device",
		"No input device",
		gSound.snapshot.inputs,
		gSound.snapshot.inputCount,
		gSound.snapshot.defaultInputIndex,
		gSound.snapshot.supportsInputSelect,
		gSound.inputTrigRect,
		gSound.inputMuteRect,
		gSound.inputSliderRect,
		gSound.hoveredTrigger == SOUND_DD_INPUT,
		gSound.openMenu == SOUND_DD_INPUT
	);

	y += 136.0;
	double streamsH = gSound.snapshot.streamCount > 0 ? (48.0 + (double)gSound.snapshot.streamCount * 66.0) : 86.0;
	veilCanvasFillStrokeRect(c, cx, y, cw, streamsH, t->radiusMedium, t->cardSurface, 1.0, t->border);
	veilDrawText(c, t->fontFamily, 12.5, true, t->textPrimary, cx + 16.0, y + 24.0, "Application Volume");

	if (!gSound.snapshot.supportsAppStreams)
	{
		veilDrawText(c, t->fontFamily, 12.0, false, t->textSecondary, cx + 16.0, y + 54.0, "Per-application streams require PipeWire or PulseAudio");
	}
	else if (gSound.snapshot.streamCount == 0)
	{
		veilDrawText(c, t->fontFamily, 12.0, false, t->textSecondary, cx + 16.0, y + 54.0, "No active application audio streams");
	}
	else
	{
		double sy = y + 40.0;
		for (int i = 0; i < gSound.snapshot.streamCount; i++)
		{
			const VeilAudioStream *st = &gSound.snapshot.streams[i];
			char titleBuf[256];
			if (st->mediaName[0] != '\0' && strcasecmp(st->mediaName, st->appName) != 0)
			{
				snprintf(titleBuf, sizeof(titleBuf), "%s — %s", st->appName, st->mediaName);
			}
			else
			{
				snprintf(titleBuf, sizeof(titleBuf), "%s", st->appName);
			}
			veilDrawTextEllipsized(c, t->fontFamily, 12.0, true, t->textPrimary, cx + 16.0, sy + 18.0, cw - 32.0, titleBuf);

			VeilRect mr = gSound.streamHits[i].muteRect;
			VeilRect sr = gSound.streamHits[i].sliderRect;
			veilDrawVolumeIcon(c, mr.x + mr.w * 0.5, mr.y + mr.h * 0.5, 15.0, st->volumePercent, st->muted, t->textPrimary, t->textSecondary, t->accent);
			double sfrac = st->muted ? 0.0 : veilClamp((double)st->volumePercent / 100.0, 0.0, 1.0);
			veilDrawSlider(c, t, sr.x, sr.y, sr.w, sr.h, sfrac);

			char spct[16];
			snprintf(spct, sizeof(spct), st->muted ? "Muted" : "%d%%", st->volumePercent);
			veilDrawText(c, t->fontFamily, 11.5, false, t->textSecondary, sr.x + sr.w + 10.0, sr.y + 13.0, spct);
			sy += 66.0;
		}
	}

	veilCanvasPopClip(c);

	if (gSound.openMenu != SOUND_DD_NONE)
	{
		const char *labels[VEIL_AUDIO_MAX_DEVICES];
		int count = 0;
		double mx = 0.0;
		double my = 0.0;
		double mw = 0.0;
		double mh = 0.0;
		veilSettingsSoundGetMenuParams(gSound.openMenu, cx, cw, ch, labels, &count, &mx, &my, &mw, &mh);
		int selectedIdx = 0;
		if (gSound.openMenu == SOUND_DD_OUTPUT)
		{
			selectedIdx = gSound.snapshot.defaultOutputIndex;
		}
		else if (gSound.openMenu == SOUND_DD_INPUT)
		{
			selectedIdx = gSound.snapshot.defaultInputIndex;
		}
		veilDrawDropdownMenu(c, t, mx, my, mw, SOUND_DD_ITEM_H, labels, count, selectedIdx, gSound.hoveredItem, gSound.menuSpring.value);
	}
}
