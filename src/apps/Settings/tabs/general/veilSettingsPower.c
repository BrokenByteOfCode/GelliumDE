#include "veilSettingsPower.h"
#include "state/veilState.h"
#include "services/power/veilPower.h"
#include "ui/veilUi.h"
#include "utils/veilAnim.h"

#include <X11/keysym.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define POWER_SLIDER_Y 124.0
#define POWER_SLIDER_H 28.0
#define POWER_SCREEN_DD_Y 196.0
#define POWER_SLEEP_DD_Y 276.0
#define POWER_DD_H 38.0
#define POWER_DD_ITEM_H 30.0

typedef enum
{
	POWER_MENU_NONE = 0,
	POWER_MENU_SCREEN_OFF = 1,
	POWER_MENU_SLEEP = 2
} PowerDropdownKind;

static const int kScreenOffValues[] = { 0, 1, 2, 5, 10, 15, 30, 60 };
static const char *kScreenOffLabels[] = {
	"Never",
	"1 minute",
	"2 minutes",
	"5 minutes",
	"10 minutes",
	"15 minutes",
	"30 minutes",
	"1 hour"
};
#define SCREEN_OFF_COUNT ((int)(sizeof(kScreenOffValues) / sizeof(kScreenOffValues[0])))

static const int kSleepValues[] = { 0, 5, 10, 15, 30, 60, 120 };
static const char *kSleepLabels[] = {
	"Never",
	"5 minutes",
	"10 minutes",
	"15 minutes",
	"30 minutes",
	"1 hour",
	"2 hours"
};
#define SLEEP_COUNT ((int)(sizeof(kSleepValues) / sizeof(kSleepValues[0])))

static PowerDropdownKind gOpenMenu = POWER_MENU_NONE;
static PowerDropdownKind gHoveredTrigger = POWER_MENU_NONE;
static int gHoveredItem = -1;
static VeilSpring gMenuSpring = { 0.0, 0.0, 0.0, 420.0, 32.0 };

static int findValueIndex(const int *values, int count, int target)
{
	int bestIdx = 0;
	int bestDiff = abs(values[0] - target);
	for (int i = 1; i < count; i++)
	{
		if (values[i] == target)
		{
			return i;
		}
		int diff = abs(values[i] - target);
		if (diff < bestDiff)
		{
			bestDiff = diff;
			bestIdx = i;
		}
	}
	return bestIdx;
}

static void getActiveMenuParams(
	PowerDropdownKind kind,
	double cx,
	double cw,
	double ch,
	const char ***labelsOut,
	int *countOut,
	double *mxOut,
	double *myOut,
	double *mwOut,
	double *mhOut
)
{
	double trigY = kind == POWER_MENU_SCREEN_OFF ? POWER_SCREEN_DD_Y : POWER_SLEEP_DD_Y;
	const char **labels = kind == POWER_MENU_SCREEN_OFF ? kScreenOffLabels : kSleepLabels;
	int count = kind == POWER_MENU_SCREEN_OFF ? SCREEN_OFF_COUNT : SLEEP_COUNT;

	if (labelsOut != NULL)
	{
		*labelsOut = labels;
	}
	if (countOut != NULL)
	{
		*countOut = count;
	}

	veilDropdownComputeMenuRect(cx, trigY, cw, POWER_DD_H, POWER_DD_ITEM_H, count, ch, mxOut, myOut, mwOut, mhOut);
}

static void closeMenu(void)
{
	gOpenMenu = POWER_MENU_NONE;
	gHoveredItem = -1;
	gMenuSpring.target = 0.0;
	gMenuSpring.value = 0.0;
	gMenuSpring.velocity = 0.0;
}

static void openMenu(const VeilState *state, PowerDropdownKind kind)
{
	gOpenMenu = kind;
	gHoveredItem = -1;
	gMenuSpring.target = 1.0;
	if (state != NULL && state->config.reducedMotion)
	{
		gMenuSpring.value = 1.0;
		gMenuSpring.velocity = 0.0;
	}
	else
	{
		gMenuSpring.value = 0.15;
		gMenuSpring.velocity = 0.0;
	}
}

static void commitMenuSelection(VeilState *state, PowerDropdownKind kind, int index)
{
	if (kind == POWER_MENU_SCREEN_OFF && index >= 0 && index < SCREEN_OFF_COUNT)
	{
		state->config.screenOffMinutes = kScreenOffValues[index];
		veilPowerApplyDisplayTimeout(state->display, state->config.screenOffMinutes);
		veilConfigSave(&state->config);
	}
	else if (kind == POWER_MENU_SLEEP && index >= 0 && index < SLEEP_COUNT)
	{
		state->config.sleepMinutes = kSleepValues[index];
		veilConfigSave(&state->config);
	}
	closeMenu();
}

void veilSettingsPowerReset(void)
{
	closeMenu();
	gHoveredTrigger = POWER_MENU_NONE;
}

bool veilSettingsPowerHasOpenDropdown(void)
{
	return gOpenMenu != POWER_MENU_NONE;
}

bool veilSettingsPowerUpdate(const VeilState *state, double dt)
{
	if (gOpenMenu == POWER_MENU_NONE)
	{
		return false;
	}

	bool reduced = state != NULL && state->config.reducedMotion;
	return veilSpringStep(&gMenuSpring, dt, reduced);
}

void veilSettingsPowerRender(VeilCanvas *c, const VeilState *state, double cx, double cw, double ch)
{
	const VeilTokens *t = &state->tokens;

	veilDrawText(c, t->fontFamily, 20.0, true, t->textPrimary, cx, 42.0, "Power");
	veilDrawTextEllipsized(c, t->fontFamily, 12.5, false, t->textSecondary, cx, 64.0, cw, "Manage display brightness, screen blanking, and automatic sleep.");

	bool hasBrightness = veilPowerGetBrightnessBackend() != VEIL_BRIGHTNESS_NONE;
	veilDrawText(c, t->fontFamily, 13.0, true, t->textPrimary, cx, 108.0, "Display Brightness");

	char metaBuf[96];
	snprintf(metaBuf, sizeof(metaBuf), "%s  %d%%", corbanI18nGetCurrent(veilPowerBrightnessBackendLabel()), (int)llround(state->config.brightnessPercent));
	double metaW = veilDrawMeasureText(c, t->fontFamily, 12.0, false, metaBuf);
	veilDrawText(c, t->fontFamily, 12.0, false, t->textSecondary, cx + cw - metaW, 108.0, metaBuf);

	double brFrac = veilClamp((state->config.brightnessPercent - 15.0) / 85.0, 0.0, 1.0);
	veilDrawSlider(c, t, cx, POWER_SLIDER_Y, cw, POWER_SLIDER_H, hasBrightness ? brFrac : 0.0);

	int screenIdx = findValueIndex(kScreenOffValues, SCREEN_OFF_COUNT, state->config.screenOffMinutes);
	veilDrawText(c, t->fontFamily, 13.0, true, t->textPrimary, cx, POWER_SCREEN_DD_Y - 12.0, "Turn off display after");
	veilDrawDropdownButton(
		c,
		t,
		cx,
		POWER_SCREEN_DD_Y,
		cw,
		POWER_DD_H,
		kScreenOffLabels[screenIdx],
		gOpenMenu == POWER_MENU_SCREEN_OFF,
		gHoveredTrigger == POWER_MENU_SCREEN_OFF,
		false
	);

	int sleepIdx = findValueIndex(kSleepValues, SLEEP_COUNT, state->config.sleepMinutes);
	veilDrawText(c, t->fontFamily, 13.0, true, t->textPrimary, cx, POWER_SLEEP_DD_Y - 12.0, "Suspend automatically after");
	veilDrawDropdownButton(
		c,
		t,
		cx,
		POWER_SLEEP_DD_Y,
		cw,
		POWER_DD_H,
		kSleepLabels[sleepIdx],
		gOpenMenu == POWER_MENU_SLEEP,
		gHoveredTrigger == POWER_MENU_SLEEP,
		false
	);

	if (gOpenMenu != POWER_MENU_NONE)
	{
		const char **labels = NULL;
		int count = 0;
		double menuX = 0.0;
		double menuY = 0.0;
		double menuW = 0.0;
		double menuH = 0.0;
		getActiveMenuParams(gOpenMenu, cx, cw, ch, &labels, &count, &menuX, &menuY, &menuW, &menuH);
		int selIdx = gOpenMenu == POWER_MENU_SCREEN_OFF ? screenIdx : sleepIdx;
		veilDrawDropdownMenu(c, t, menuX, menuY, menuW, POWER_DD_ITEM_H, labels, count, selIdx, gHoveredItem, gMenuSpring.value);
	}
}

void veilSettingsPowerApplyBrightnessDrag(VeilState *state, double cx, double cw, double mx)
{
	if (veilPowerGetBrightnessBackend() == VEIL_BRIGHTNESS_NONE || cw <= 1.0)
	{
		return;
	}

	double f = veilClamp((mx - cx) / cw, 0.0, 1.0);
	state->config.brightnessPercent = 15.0 + f * 85.0;
	veilPowerSetBrightness(state->display, state->root, state->config.brightnessPercent);
}

bool veilSettingsPowerMouseDown(VeilState *state, double cx, double cw, double ch, double mx, double my, int *startBrightnessDrag)
{
	if (startBrightnessDrag != NULL)
	{
		*startBrightnessDrag = 0;
	}

	if (gOpenMenu != POWER_MENU_NONE)
	{
		const char **labels = NULL;
		int count = 0;
		double menuX = 0.0;
		double menuY = 0.0;
		double menuW = 0.0;
		double menuH = 0.0;
		getActiveMenuParams(gOpenMenu, cx, cw, ch, &labels, &count, &menuX, &menuY, &menuW, &menuH);
		int hit = veilDropdownHitTestItem(menuX, menuY, menuW, POWER_DD_ITEM_H, count, mx, my);
		if (hit >= 0)
		{
			commitMenuSelection(state, gOpenMenu, hit);
			return true;
		}

		PowerDropdownKind prev = gOpenMenu;
		closeMenu();
		if (mx >= cx && mx <= cx + cw && my >= POWER_SCREEN_DD_Y && my <= POWER_SCREEN_DD_Y + POWER_DD_H && prev != POWER_MENU_SCREEN_OFF)
		{
			openMenu(state, POWER_MENU_SCREEN_OFF);
		}
		else if (mx >= cx && mx <= cx + cw && my >= POWER_SLEEP_DD_Y && my <= POWER_SLEEP_DD_Y + POWER_DD_H && prev != POWER_MENU_SLEEP)
		{
			openMenu(state, POWER_MENU_SLEEP);
		}
		return true;
	}

	if (mx >= cx && mx <= cx + cw && my >= POWER_SLIDER_Y - 4.0 && my <= POWER_SLIDER_Y + POWER_SLIDER_H + 4.0)
	{
		if (veilPowerGetBrightnessBackend() != VEIL_BRIGHTNESS_NONE)
		{
			if (startBrightnessDrag != NULL)
			{
				*startBrightnessDrag = 1;
			}
			veilSettingsPowerApplyBrightnessDrag(state, cx, cw, mx);
			return true;
		}
	}

	if (mx >= cx && mx <= cx + cw && my >= POWER_SCREEN_DD_Y && my <= POWER_SCREEN_DD_Y + POWER_DD_H)
	{
		openMenu(state, POWER_MENU_SCREEN_OFF);
		return true;
	}

	if (mx >= cx && mx <= cx + cw && my >= POWER_SLEEP_DD_Y && my <= POWER_SLEEP_DD_Y + POWER_DD_H)
	{
		openMenu(state, POWER_MENU_SLEEP);
		return true;
	}

	return false;
}

bool veilSettingsPowerMouseMove(VeilState *state, double cx, double cw, double ch, double mx, double my)
{
	(void)state;
	bool changed = false;

	if (gOpenMenu != POWER_MENU_NONE)
	{
		const char **labels = NULL;
		int count = 0;
		double menuX = 0.0;
		double menuY = 0.0;
		double menuW = 0.0;
		double menuH = 0.0;
		getActiveMenuParams(gOpenMenu, cx, cw, ch, &labels, &count, &menuX, &menuY, &menuW, &menuH);
		int hit = veilDropdownHitTestItem(menuX, menuY, menuW, POWER_DD_ITEM_H, count, mx, my);
		if (hit != gHoveredItem)
		{
			gHoveredItem = hit;
			changed = true;
		}
		return changed;
	}

	PowerDropdownKind nextTrig = POWER_MENU_NONE;
	if (mx >= cx && mx <= cx + cw && my >= POWER_SCREEN_DD_Y && my <= POWER_SCREEN_DD_Y + POWER_DD_H)
	{
		nextTrig = POWER_MENU_SCREEN_OFF;
	}
	else if (mx >= cx && mx <= cx + cw && my >= POWER_SLEEP_DD_Y && my <= POWER_SLEEP_DD_Y + POWER_DD_H)
	{
		nextTrig = POWER_MENU_SLEEP;
	}
	if (nextTrig != gHoveredTrigger)
	{
		gHoveredTrigger = nextTrig;
		changed = true;
	}

	return changed;
}

bool veilSettingsPowerKey(VeilState *state, KeySym sym)
{
	if (gOpenMenu == POWER_MENU_NONE)
	{
		return false;
	}

	int count = gOpenMenu == POWER_MENU_SCREEN_OFF ? SCREEN_OFF_COUNT : SLEEP_COUNT;
	int curIdx = gOpenMenu == POWER_MENU_SCREEN_OFF
		? findValueIndex(kScreenOffValues, SCREEN_OFF_COUNT, state->config.screenOffMinutes)
		: findValueIndex(kSleepValues, SLEEP_COUNT, state->config.sleepMinutes);

	if (sym == XK_Escape)
	{
		closeMenu();
		return true;
	}
	if (sym == XK_Down)
	{
		int base = gHoveredItem >= 0 ? gHoveredItem : curIdx;
		gHoveredItem = (base + 1) % count;
		return true;
	}
	if (sym == XK_Up)
	{
		int base = gHoveredItem >= 0 ? gHoveredItem : curIdx;
		gHoveredItem = (base - 1 + count) % count;
		return true;
	}
	if (sym == XK_Return || sym == XK_KP_Enter)
	{
		int pick = gHoveredItem >= 0 ? gHoveredItem : curIdx;
		commitMenuSelection(state, gOpenMenu, pick);
		return true;
	}

	return false;
}

VeilCursorKind veilSettingsPowerCursorAt(double cx, double cw, double ch, double mx, double my)
{
	if (gOpenMenu != POWER_MENU_NONE)
	{
		const char **labels = NULL;
		int count = 0;
		double menuX = 0.0;
		double menuY = 0.0;
		double menuW = 0.0;
		double menuH = 0.0;
		getActiveMenuParams(gOpenMenu, cx, cw, ch, &labels, &count, &menuX, &menuY, &menuW, &menuH);
		if (veilDropdownHitTestItem(menuX, menuY, menuW, POWER_DD_ITEM_H, count, mx, my) >= 0)
		{
			return VEIL_CURSOR_HAND;
		}
		return VEIL_CURSOR_DEFAULT;
	}

	if (mx >= cx && mx <= cx + cw)
	{
		if (my >= POWER_SLIDER_Y - 4.0 && my <= POWER_SLIDER_Y + POWER_SLIDER_H + 4.0 && veilPowerGetBrightnessBackend() != VEIL_BRIGHTNESS_NONE)
		{
			return VEIL_CURSOR_HAND;
		}
		if ((my >= POWER_SCREEN_DD_Y && my <= POWER_SCREEN_DD_Y + POWER_DD_H) || (my >= POWER_SLEEP_DD_Y && my <= POWER_SLEEP_DD_Y + POWER_DD_H))
		{
			return VEIL_CURSOR_HAND;
		}
	}

	return VEIL_CURSOR_DEFAULT;
}
