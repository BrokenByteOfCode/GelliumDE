#include "veilSettingsInternal.h"
#include "state/veilState.h"
#include "veilSettingsDisplays.h"
#include "veilSettingsPower.h"
#include "services/theme/veilKeysSync.h"

#include <math.h>

static VeilSpring *springForDrag(SettingsDrag kind)
{
	VeilSettingsRuntime *r = veilSettingsRuntime();
	switch (kind)
	{
		case DRAG_SEG_THEME:
			return &r->anim.themeMode;
		case DRAG_SEG_RENDERER:
			return &r->anim.renderMode;
		case DRAG_SEG_DOCK_VIS:
			return &r->anim.dockVisibility;
		case DRAG_SEG_DOCK_PLACE:
			return &r->anim.dockPlacement;
		case DRAG_SEG_SW_MON:
			return &r->anim.switcherAllMonitors;
		case DRAG_SEG_DOCK_MON:
			return &r->anim.dockAllMonitors;
		case DRAG_SEG_WALLPAPER_FIT:
			return &r->anim.wallpaperFit;
		case DRAG_SEG_NOTIFY_POS:
			return &r->anim.notifyPosition;
		case DRAG_TOGGLE_REDUCED:
			return &r->anim.reducedMotion;
		case DRAG_TOGGLE_SHADOWS:
			return &r->anim.windowShadows;
		case DRAG_TOGGLE_BLUR:
			return &r->anim.windowBlur;
		case DRAG_TOGGLE_PERF_OVERLAY:
			return &r->anim.perfOverlay;
		case DRAG_TOGGLE_DOCK_MAG:
			return &r->anim.dockMagnify;
		case DRAG_TOGGLE_DOCK_SUPER_NUMBERS:
			return &r->anim.dockSuperNumbers;
		case DRAG_TOGGLE_SW_MIN:
			return &r->anim.switcherShowMinimized;
		case DRAG_TOGGLE_SNAP_ROUND:
			return &r->anim.snapRoundedCorners;
		default:
			return NULL;
	}
}

static int segCountForDrag(SettingsDrag kind)
{
	if (kind == DRAG_SEG_WALLPAPER_FIT)
	{
		return 5;
	}
	if (kind == DRAG_SEG_NOTIFY_POS)
	{
		return 4;
	}
	if (kind == DRAG_SEG_RENDERER || kind == DRAG_SEG_DOCK_VIS || kind == DRAG_SEG_DOCK_PLACE)
	{
		return 3;
	}
	if (kind == DRAG_SEG_THEME || kind == DRAG_SEG_SW_MON || kind == DRAG_SEG_DOCK_MON)
	{
		return 2;
	}
	return 0;
}

static bool isToggleDrag(SettingsDrag kind)
{
	return kind == DRAG_TOGGLE_REDUCED ||
		kind == DRAG_TOGGLE_SHADOWS ||
		kind == DRAG_TOGGLE_BLUR ||
		kind == DRAG_TOGGLE_PERF_OVERLAY ||
		kind == DRAG_TOGGLE_DOCK_MAG ||
		kind == DRAG_TOGGLE_DOCK_SUPER_NUMBERS ||
		kind == DRAG_TOGGLE_SW_MIN ||
		kind == DRAG_TOGGLE_SNAP_ROUND;
}

void veilSettingsBeginControlDrag(SettingsDrag kind, double mx)
{
	VeilSettingsRuntime *r = veilSettingsRuntime();
	VeilSpring *sp = springForDrag(kind);
	if (sp == NULL)
	{
		return;
	}
	r->drag = kind;
	r->dragStartX = mx;
	r->dragLastX = mx;
	r->dragBaseVal = sp->value;
	r->dragMoved = false;
	if (segCountForDrag(kind) > 1)
	{
		r->anim.pressedSegKind = (int)kind;
	}
	if (isToggleDrag(kind))
	{
		sp->velocity = 6.5;
	}
}

void veilSettingsSyncAnimImmediate(const VeilState *state)
{
	VeilSettingsRuntime *r = veilSettingsRuntime();
	veilSpringInit(&r->anim.sidebarTab, (double)r->tab, 440.0, 44.0);
	veilSpringInit(&r->anim.themeMode, state->config.themeMode == VEIL_THEME_LIGHT ? 1.0 : 0.0, 460.0, 28.0);
	veilSpringInit(&r->anim.reducedMotion, state->config.reducedMotion ? 1.0 : 0.0, 520.0, 29.0);
	veilSpringInit(&r->anim.windowShadows, state->config.windowShadows ? 1.0 : 0.0, 520.0, 29.0);
	veilSpringInit(&r->anim.windowBlur, state->config.windowBlur ? 1.0 : 0.0, 520.0, 29.0);
	veilSpringInit(&r->anim.perfOverlay, state->config.perfOverlay ? 1.0 : 0.0, 520.0, 29.0);
	veilSpringInit(&r->anim.renderMode, (double)state->config.renderMode, 460.0, 28.0);
	veilSpringInit(&r->anim.dockMagnify, state->config.dockMagnify ? 1.0 : 0.0, 520.0, 29.0);
	veilSpringInit(&r->anim.dockSuperNumbers, state->config.dockSuperNumbers ? 1.0 : 0.0, 520.0, 29.0);
	veilSpringInit(&r->anim.dockVisibility, (double)state->config.dockVisibility, 460.0, 28.0);
	veilSpringInit(&r->anim.dockPlacement, (double)state->config.dockPlacement, 460.0, 28.0);
	veilSpringInit(&r->anim.switcherAllMonitors, state->config.switcherAllMonitors ? 0.0 : 1.0, 460.0, 28.0);
	veilSpringInit(&r->anim.switcherShowMinimized, state->config.switcherShowMinimized ? 1.0 : 0.0, 520.0, 29.0);
	veilSpringInit(&r->anim.dockAllMonitors, state->config.dockAllMonitors ? 0.0 : 1.0, 460.0, 28.0);
	veilSpringInit(&r->anim.snapRoundedCorners, state->config.snapRoundedCorners ? 1.0 : 0.0, 520.0, 29.0);
	veilSpringInit(&r->anim.notifyPosition, (double)state->config.notifyPosition, 460.0, 28.0);
	veilSpringInit(&r->anim.wallpaperFit, (double)state->config.wallpaperFit, 460.0, 28.0);
	veilSpringInit(&r->anim.mobileNavSlide, r->mobileShowNav ? 1.0 : 0.0, 460.0, 44.0);
	veilSpringInit(&r->anim.segPress, 0.0, 620.0, 36.0);
	r->anim.pressedSegKind = DRAG_NONE;
}

bool veilSettingsUpdateSprings(const VeilState *state, double dt)
{
	VeilSettingsRuntime *r = veilSettingsRuntime();
	r->anim.sidebarTab.target = (double)r->tab;
	r->anim.themeMode.target = state->config.themeMode == VEIL_THEME_LIGHT ? 1.0 : 0.0;
	r->anim.reducedMotion.target = state->config.reducedMotion ? 1.0 : 0.0;
	r->anim.windowShadows.target = state->config.windowShadows ? 1.0 : 0.0;
	r->anim.windowBlur.target = state->config.windowBlur ? 1.0 : 0.0;
	r->anim.perfOverlay.target = state->config.perfOverlay ? 1.0 : 0.0;
	r->anim.renderMode.target = (double)state->config.renderMode;
	r->anim.dockMagnify.target = state->config.dockMagnify ? 1.0 : 0.0;
	r->anim.dockSuperNumbers.target = state->config.dockSuperNumbers ? 1.0 : 0.0;
	r->anim.dockVisibility.target = (double)state->config.dockVisibility;
	r->anim.dockPlacement.target = (double)state->config.dockPlacement;
	r->anim.switcherAllMonitors.target = state->config.switcherAllMonitors ? 0.0 : 1.0;
	r->anim.switcherShowMinimized.target = state->config.switcherShowMinimized ? 1.0 : 0.0;
	r->anim.dockAllMonitors.target = state->config.dockAllMonitors ? 0.0 : 1.0;
	r->anim.snapRoundedCorners.target = state->config.snapRoundedCorners ? 1.0 : 0.0;
	r->anim.notifyPosition.target = (double)state->config.notifyPosition;
	r->anim.wallpaperFit.target = (double)state->config.wallpaperFit;
	r->anim.mobileNavSlide.target = r->mobileShowNav ? 1.0 : 0.0;
	r->anim.segPress.target = segCountForDrag(r->drag) > 1 ? 1.0 : 0.0;

	bool reduced = state->config.reducedMotion;
	bool active = false;
	active |= veilSpringStep(&r->anim.sidebarTab, dt, reduced);
	if (r->tab != TAB_ABOUT && r->anim.sidebarTab.value > (double)(TAB_ABOUT - 1))
	{
		r->anim.sidebarTab.value = (double)(TAB_ABOUT - 1);
		r->anim.sidebarTab.velocity = 0.0;
	}
	active |= veilSpringStep(&r->anim.mobileNavSlide, dt, reduced);
	active |= veilSpringStep(&r->anim.segPress, dt, reduced);
	if (r->anim.segPress.target == 0.0 && r->anim.segPress.value < 0.005)
	{
		r->anim.pressedSegKind = DRAG_NONE;
	}
	if (r->drag != DRAG_SEG_THEME)
	{
		active |= veilSpringStep(&r->anim.themeMode, dt, reduced);
	}
	if (r->drag != DRAG_TOGGLE_REDUCED)
	{
		active |= veilSpringStep(&r->anim.reducedMotion, dt, reduced);
	}
	if (r->drag != DRAG_TOGGLE_SHADOWS)
	{
		active |= veilSpringStep(&r->anim.windowShadows, dt, reduced);
	}
	if (r->drag != DRAG_TOGGLE_BLUR)
	{
		active |= veilSpringStep(&r->anim.windowBlur, dt, reduced);
	}
	if (r->drag != DRAG_TOGGLE_PERF_OVERLAY)
	{
		active |= veilSpringStep(&r->anim.perfOverlay, dt, reduced);
	}
	if (r->drag != DRAG_SEG_NOTIFY_POS)
	{
		active |= veilSpringStep(&r->anim.notifyPosition, dt, reduced);
	}
	if (r->drag != DRAG_SEG_RENDERER)
	{
		active |= veilSpringStep(&r->anim.renderMode, dt, reduced);
	}
	if (r->drag != DRAG_TOGGLE_DOCK_MAG)
	{
		active |= veilSpringStep(&r->anim.dockMagnify, dt, reduced);
	}
	if (r->drag != DRAG_TOGGLE_DOCK_SUPER_NUMBERS)
	{
		active |= veilSpringStep(&r->anim.dockSuperNumbers, dt, reduced);
	}
	if (r->drag != DRAG_SEG_DOCK_VIS)
	{
		active |= veilSpringStep(&r->anim.dockVisibility, dt, reduced);
	}
	if (r->drag != DRAG_SEG_DOCK_PLACE)
	{
		active |= veilSpringStep(&r->anim.dockPlacement, dt, reduced);
	}
	if (r->drag != DRAG_SEG_SW_MON)
	{
		active |= veilSpringStep(&r->anim.switcherAllMonitors, dt, reduced);
	}
	if (r->drag != DRAG_TOGGLE_SW_MIN)
	{
		active |= veilSpringStep(&r->anim.switcherShowMinimized, dt, reduced);
	}
	if (r->drag != DRAG_SEG_DOCK_MON)
	{
		active |= veilSpringStep(&r->anim.dockAllMonitors, dt, reduced);
	}
	if (r->drag != DRAG_TOGGLE_SNAP_ROUND)
	{
		active |= veilSpringStep(&r->anim.snapRoundedCorners, dt, reduced);
	}
	if (r->drag != DRAG_SEG_WALLPAPER_FIT)
	{
		active |= veilSpringStep(&r->anim.wallpaperFit, dt, reduced);
	}
	return active;
}

static double activeTabInnerWidth(SettingsTab tab, double cw)
{
	double ch = veilSettingsContentHeight();
	double maxScroll = 0.0;
	if (tab == TAB_APPEARANCE)
	{
		maxScroll = veilSettingsAppearanceMaxScroll(ch);
	}
	else if (tab == TAB_DOCK)
	{
		maxScroll = veilSettingsDockMaxScroll(ch);
	}
	else if (tab == TAB_WINDOWS)
	{
		maxScroll = veilSettingsWindowsMaxScroll(ch);
	}
	return maxScroll > 0.0 ? (cw - 10.0) : cw;
}

static void segControlBounds(SettingsTab tab, SettingsDrag kind, double cx, double cw, double *xOut, double *wOut)
{
	if (kind == DRAG_SEG_WALLPAPER_FIT)
	{
		*xOut = cx;
		*wOut = cw;
		return;
	}
	double innerW = activeTabInnerWidth(tab, cw);
	*xOut = cx + 16.0;
	*wOut = innerW - 32.0;
}

void veilSettingsApplyDrag(VeilState *state, double mx)
{
	VeilSettingsRuntime *r = veilSettingsRuntime();
	double cx = 0.0;
	double cw = 0.0;
	veilSettingsComputeContentArea(&cx, &cw);
	double innerW = activeTabInnerWidth(r->tab, cw);
	double sliderX = cx + 16.0;
	double sliderW = innerW - 32.0;
	double f = veilUiSliderFractionFromX(sliderX, sliderW, mx);

	if (r->drag == DRAG_OPACITY)
	{
		state->config.glassOpacity = 0.45 + f * (0.98 - 0.45);
		veilSettingsAnimateTokensTo(state, true);
		veilSettingsRender(state);
		return;
	}
	if (r->drag == DRAG_CORNER_RADIUS)
	{
		int nextRad = (int)(f * 20.0 + 0.5);
		if (nextRad != state->config.windowCornerRadius)
		{
			state->config.windowCornerRadius = nextRad;
			veilSettingsAnimateTokensTo(state, true);
			veilSettingsRender(state);
		}
		return;
	}
	if (r->drag == DRAG_SNAP_GAP)
	{
		int nextGap = (int)(f * 20.0 + 0.5);
		if (nextGap != state->config.snapGap)
		{
			state->config.snapGap = nextGap;
			veilSettingsRender(state);
		}
		return;
	}
	if (r->drag == DRAG_NOTIFY_TIMEOUT)
	{
		int nextTimeout = 2 + (int)(f * 13.0 + 0.5);
		if (nextTimeout != state->config.notifyTimeoutSec)
		{
			state->config.notifyTimeoutSec = nextTimeout;
			veilSettingsRender(state);
		}
		return;
	}
	if (r->drag == DRAG_MAG_SCALE)
	{
		state->config.dockMagnifyScale = 1.0 + f * 0.75;
		veilSettingsRender(state);
		return;
	}
	if (r->drag == DRAG_ICON_SIZE)
	{
		int nextSz = 34 + (int)(f * 30.0 + 0.5);
		if (nextSz != state->config.dockIconSize)
		{
			state->config.dockIconSize = nextSz;
			veilSettingsRender(state);
		}
		return;
	}
	if (r->drag == DRAG_BAR_HEIGHT)
	{
		veilSettingsDisplaysApplyBarHeightDrag(state, cx, cw, veilSettingsContentHeight(), mx);
		veilSettingsRender(state);
		return;
	}
	if (r->drag == DRAG_BRIGHTNESS)
	{
		veilSettingsPowerApplyBrightnessDrag(state, cx, cw, mx);
		veilSettingsRender(state);
		return;
	}

	VeilSpring *sp = springForDrag(r->drag);
	if (sp == NULL)
	{
		return;
	}

	if (fabs(mx - r->dragStartX) > 3.0)
	{
		r->dragMoved = true;
	}

	double vel = mx - r->dragLastX;
	r->dragLastX = mx;

	if (isToggleDrag(r->drag))
	{
		double raw = r->dragBaseVal + (mx - r->dragStartX) / 22.0;
		sp->value = veilUiRubberBand(raw, 0.0, 1.0);
		double sv = veilClamp(vel * 0.85, -9.0, 9.0);
		sp->velocity = fabs(sv) > 6.5 ? sv : (sv < 0.0 ? -6.5 : 6.5);
		veilSettingsRender(state);
		return;
	}

	int segCount = segCountForDrag(r->drag);
	if (segCount > 1 && r->dragMoved)
	{
		double segX = 0.0;
		double segTotalW = 0.0;
		segControlBounds(r->tab, r->drag, cx, cw, &segX, &segTotalW);
		double segW = (segTotalW - 6.0) / (double)segCount;
		if (segW > 1.0)
		{
			double raw = (mx - segX - 3.0 - segW * 0.5) / segW;
			sp->value = veilUiRubberBand(raw, 0.0, (double)(segCount - 1));
			sp->velocity = veilClamp(vel * 0.6, -12.0, 12.0);
			veilSettingsRender(state);
		}
	}
}

void veilSettingsFinishDrag(VeilState *state, double mx)
{
	VeilSettingsRuntime *r = veilSettingsRuntime();
	SettingsDrag kind = r->drag;
	bool moved = r->dragMoved;
	r->drag = DRAG_NONE;
	r->dragMoved = false;

	if (kind == DRAG_OPACITY || kind == DRAG_CORNER_RADIUS || kind == DRAG_SNAP_GAP || kind == DRAG_NOTIFY_TIMEOUT || kind == DRAG_MAG_SCALE || kind == DRAG_ICON_SIZE || kind == DRAG_BAR_HEIGHT || kind == DRAG_BRIGHTNESS)
	{
		veilSettingsSaveConfig(state, "slider drag");
		if (kind == DRAG_MAG_SCALE || kind == DRAG_ICON_SIZE)
		{
			state->needsDockRebuild = true;
		}
		else if (kind == DRAG_BAR_HEIGHT)
		{
			state->needsTopBarRebuild = true;
		}
		else if (kind == DRAG_CORNER_RADIUS || kind == DRAG_SNAP_GAP)
		{
			state->needsThemeApply = true;
		}
		else if (kind == DRAG_OPACITY || kind == DRAG_NOTIFY_TIMEOUT)
		{
			state->needsRedraw = true;
		}
		return;
	}

	VeilSpring *sp = springForDrag(kind);
	if (sp == NULL)
	{
		return;
	}

	double cx = 0.0;
	double cw = 0.0;
	veilSettingsComputeContentArea(&cx, &cw);

	if (isToggleDrag(kind))
	{
		sp->velocity = 0.0;
		if (kind == DRAG_TOGGLE_REDUCED)
		{
			bool next = moved ? (sp->value >= 0.5) : !state->config.reducedMotion;
			if (next != state->config.reducedMotion)
			{
				state->config.reducedMotion = next;
				veilConfigSave(&state->config);
				state->needsThemeApply = true;
				state->needsRedraw = true;
			}
		}
		else if (kind == DRAG_TOGGLE_SHADOWS)
		{
			bool next = moved ? (sp->value >= 0.5) : !state->config.windowShadows;
			if (next != state->config.windowShadows)
			{
				state->config.windowShadows = next;
				veilSettingsSaveConfig(state, "window shadows");
				state->needsThemeApply = true;
				state->needsRedraw = true;
			}
		}
		else if (kind == DRAG_TOGGLE_BLUR)
		{
			bool next = moved ? (sp->value >= 0.5) : !state->config.windowBlur;
			if (next != state->config.windowBlur)
			{
				state->config.windowBlur = next;
				veilSettingsSaveConfig(state, "window blur");
				state->needsThemeApply = true;
				state->needsRedraw = true;
			}
		}
		else if (kind == DRAG_TOGGLE_PERF_OVERLAY)
		{
			bool next = moved ? (sp->value >= 0.5) : !state->config.perfOverlay;
			if (next != state->config.perfOverlay)
			{
				state->config.perfOverlay = next;
				veilSettingsSaveConfig(state, "perf overlay");
				state->needsRedraw = true;
			}
		}
		else if (kind == DRAG_TOGGLE_DOCK_MAG)
		{
			bool next = moved ? (sp->value >= 0.5) : !state->config.dockMagnify;
			if (next != state->config.dockMagnify)
			{
				state->config.dockMagnify = next;
				veilConfigSave(&state->config);
				state->needsRedraw = true;
			}
		}
		else if (kind == DRAG_TOGGLE_DOCK_SUPER_NUMBERS)
		{
			bool next = moved ? (sp->value >= 0.5) : !state->config.dockSuperNumbers;
			if (next != state->config.dockSuperNumbers)
			{
				state->config.dockSuperNumbers = next;
				veilSettingsSaveConfig(state, "dock super numbers");
				veilKeysSyncWrite(&state->config);
				state->needsRedraw = true;
			}
		}
		else if (kind == DRAG_TOGGLE_SW_MIN)
		{
			bool next = moved ? (sp->value >= 0.5) : !state->config.switcherShowMinimized;
			if (next != state->config.switcherShowMinimized)
			{
				state->config.switcherShowMinimized = next;
				veilConfigSave(&state->config);
				state->needsRedraw = true;
			}
		}
		else if (kind == DRAG_TOGGLE_SNAP_ROUND)
		{
			bool next = moved ? (sp->value >= 0.5) : !state->config.snapRoundedCorners;
			if (next != state->config.snapRoundedCorners)
			{
				state->config.snapRoundedCorners = next;
				veilConfigSave(&state->config);
				state->needsThemeApply = true;
				state->needsRedraw = true;
			}
		}
	}
	else
	{
		int segCount = segCountForDrag(kind);
		if (segCount > 1)
		{
			double segX = 0.0;
			double segTotalW = 0.0;
			segControlBounds(r->tab, kind, cx, cw, &segX, &segTotalW);
			int idx = moved
				? (int)veilClamp(floor(sp->value + 0.5), 0.0, (double)(segCount - 1))
				: veilUiSegmentedIndexFromX(segX, segTotalW, segCount, mx);

			if (kind == DRAG_SEG_THEME)
			{
				VeilThemeMode next = idx == 1 ? VEIL_THEME_LIGHT : VEIL_THEME_DARK;
				if (next != state->config.themeMode)
				{
					state->config.themeMode = next;
					veilSettingsAnimateTokensTo(state, state->config.reducedMotion);
					veilConfigSave(&state->config);
					state->needsThemeApply = true;
					state->needsRedraw = true;
				}
			}
			else if (kind == DRAG_SEG_RENDERER)
			{
				if ((VeilRenderMode)idx != state->config.renderMode)
				{
					state->config.renderMode = (VeilRenderMode)idx;
					veilConfigSave(&state->config);
					state->needsRendererRebuild = true;
					state->needsThemeApply = true;
					state->needsRedraw = true;
				}
			}
			else if (kind == DRAG_SEG_DOCK_VIS)
			{
				if ((VeilDockVisibility)idx != state->config.dockVisibility)
				{
					state->config.dockVisibility = (VeilDockVisibility)idx;
					veilConfigSave(&state->config);
					state->needsDockRebuild = true;
					state->needsRedraw = true;
				}
			}
			else if (kind == DRAG_SEG_DOCK_PLACE)
			{
				if ((VeilDockPlacement)idx != state->config.dockPlacement)
				{
					state->config.dockPlacement = (VeilDockPlacement)idx;
					veilConfigSave(&state->config);
					state->needsDockRebuild = true;
					state->needsRedraw = true;
				}
			}
			else if (kind == DRAG_SEG_SW_MON)
			{
				bool next = (idx == 0);
				if (next != state->config.switcherAllMonitors)
				{
					state->config.switcherAllMonitors = next;
					veilConfigSave(&state->config);
					state->needsRedraw = true;
				}
			}
			else if (kind == DRAG_SEG_DOCK_MON)
			{
				bool next = (idx == 0);
				if (next != state->config.dockAllMonitors)
				{
					state->config.dockAllMonitors = next;
					veilConfigSave(&state->config);
					state->needsRedraw = true;
				}
			}
			else if (kind == DRAG_SEG_NOTIFY_POS)
			{
				if ((VeilNotifyPosition)idx != state->config.notifyPosition)
				{
					state->config.notifyPosition = (VeilNotifyPosition)idx;
					veilSettingsSaveConfig(state, "notify position");
					state->needsRedraw = true;
				}
			}
			else if (kind == DRAG_SEG_WALLPAPER_FIT)
			{
				if ((VeilWallpaperFit)idx != state->config.wallpaperFit)
				{
					state->config.wallpaperFit = (VeilWallpaperFit)idx;
					veilSettingsSaveConfig(state, "wallpaper fit");
					state->needsWallpaperApply = true;
					state->needsRedraw = true;
				}
			}
		}
	}

	veilSettingsUpdate(state, 0.008);
	veilSettingsRender(state);
}
