#define _POSIX_C_SOURCE 200809L

#include "state/veilConfig.h"
#include "state/veilTokens.h"
#include "utils/veilAnim.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int gFailures = 0;

static void check(bool cond, const char *name)
{
	if (!cond)
	{
		fprintf(stderr, "FAIL: %s\n", name);
		gFailures++;
	}
}

static double srgbChannel(double c)
{
	if (c <= 0.03928)
	{
		return c / 12.92;
	}
	return pow((c + 0.055) / 1.055, 2.4);
}

static double relativeLuminance(VeilColor c)
{
	return 0.2126 * srgbChannel(c.r) + 0.7152 * srgbChannel(c.g) + 0.0722 * srgbChannel(c.b);
}

static double contrastRatio(VeilColor a, VeilColor b)
{
	double la = relativeLuminance(a);
	double lb = relativeLuminance(b);
	double hi = la > lb ? la : lb;
	double lo = la > lb ? lb : la;
	return (hi + 0.05) / (lo + 0.05);
}

static void testConfigRoundTrip(void)
{
	char tmpl[] = "/tmp/gellium-test-home-XXXXXX";
	char *tmpHome = mkdtemp(tmpl);
	check(tmpHome != NULL, "mkdtemp");
	if (!tmpHome)
	{
		return;
	}
	unsetenv("XDG_CONFIG_HOME");
	setenv("HOME", tmpHome, 1);

	VeilConfig saved;
	veilConfigInitDefaults(&saved);
	saved.themeMode = VEIL_THEME_LIGHT;
	saved.accentId = VEIL_ACCENT_TEAL;
	saved.barHeight = 36;
	saved.dockVisibility = VEIL_DOCK_VIS_AUTOHIDE;
	saved.dockAllMonitors = false;
	saved.switcherAllMonitors = false;
	saved.switcherShowMinimized = false;
	saved.reducedMotion = true;
	saved.windowCornerRadius = 16;
	saved.windowShadows = false;
	saved.windowBlur = false;
	saved.snapGap = 10;
	saved.clock24Hour = false;
	saved.clockShowSeconds = true;
	saved.barShowDate = false;
	saved.barShowActiveApp = false;
	saved.notifyPosition = VEIL_NOTIFY_BOTTOM_LEFT;
	saved.notifyTimeoutSec = 9;
	saved.renderMode = VEIL_RENDER_SOFTWARE;
	saved.brightnessPercent = 65.0;
	saved.screenOffMinutes = 15;
	saved.sleepMinutes = 30;
	snprintf(saved.shortcuts[VEIL_KEY_TERMINAL], VEIL_BIND_MAX, "Mod4 t");
	snprintf(saved.terminalCommand, VEIL_CMD_MAX, "st");
	snprintf(saved.poweroffCommand, VEIL_CMD_MAX, "doas poweroff");
	snprintf(saved.rebootCommand, VEIL_CMD_MAX, "doas reboot");
	snprintf(saved.suspendCommand, VEIL_CMD_MAX, "zzz");
	snprintf(saved.audioBackend, VEIL_NAME_MAX, "amixer");
	snprintf(saved.networkBackend, VEIL_NAME_MAX, "iwctl");
	snprintf(saved.wifiToggleCommand, VEIL_CMD_MAX, "rfkill toggle wifi");

	check(veilConfigSave(&saved), "veilConfigSave");

	VeilConfig loaded;
	veilConfigInitDefaults(&loaded);
	veilConfigLoad(&loaded);

	check(loaded.themeMode == VEIL_THEME_LIGHT, "loaded themeMode");
	check(loaded.accentId == VEIL_ACCENT_TEAL, "loaded accentId");
	saved.accentId = VEIL_ACCENT_MINT;
	check(veilConfigSave(&saved), "save Mint accent");
	veilConfigInitDefaults(&loaded);
	veilConfigLoad(&loaded);
	check(loaded.accentId == VEIL_ACCENT_MINT, "loaded Mint accent");
	check(loaded.barHeight == 36, "loaded barHeight");
	check(loaded.dockVisibility == VEIL_DOCK_VIS_AUTOHIDE, "loaded dockVisibility");
	check(loaded.dockAllMonitors == false, "loaded dockAllMonitors");
	check(loaded.switcherAllMonitors == false, "loaded switcherAllMonitors");
	check(loaded.switcherShowMinimized == false, "loaded switcherShowMinimized");
	check(loaded.reducedMotion == true, "loaded reducedMotion");
	check(loaded.windowCornerRadius == 16, "loaded windowCornerRadius");
	check(loaded.windowShadows == false, "loaded windowShadows");
	check(loaded.windowBlur == false, "loaded windowBlur");
	check(loaded.snapGap == 10, "loaded snapGap");
	check(loaded.clock24Hour == false, "loaded clock24Hour");
	check(loaded.clockShowSeconds == true, "loaded clockShowSeconds");
	check(loaded.barShowDate == false, "loaded barShowDate");
	check(loaded.barShowActiveApp == false, "loaded barShowActiveApp");
	check(loaded.notifyPosition == VEIL_NOTIFY_BOTTOM_LEFT, "loaded notifyPosition");
	check(loaded.notifyTimeoutSec == 9, "loaded notifyTimeoutSec");
	check(loaded.renderMode == VEIL_RENDER_SOFTWARE, "loaded renderMode software");
	check(fabs(loaded.brightnessPercent - 65.0) < 0.2, "loaded brightnessPercent");
	check(loaded.screenOffMinutes == 15, "loaded screenOffMinutes");
	check(loaded.sleepMinutes == 30, "loaded sleepMinutes");
	check(strcmp(loaded.shortcuts[VEIL_KEY_TERMINAL], "Mod4 t") == 0, "loaded custom shortcut");
	check(strcmp(loaded.terminalCommand, "st") == 0, "loaded terminalCommand");
	check(strcmp(loaded.poweroffCommand, "doas poweroff") == 0, "loaded poweroffCommand");
	check(strcmp(loaded.rebootCommand, "doas reboot") == 0, "loaded rebootCommand");
	check(strcmp(loaded.suspendCommand, "zzz") == 0, "loaded suspendCommand");
	check(strcmp(loaded.audioBackend, "amixer") == 0, "loaded audioBackend");
	check(strcmp(loaded.networkBackend, "iwctl") == 0, "loaded networkBackend");
	check(strcmp(loaded.wifiToggleCommand, "rfkill toggle wifi") == 0, "loaded wifiToggleCommand");

	setenv("XDG_CONFIG_HOME", "/tmp/gellium-xdg-test", 1);
	char xdgPath[VEIL_PATH_MAX];
	veilConfigGetPath(xdgPath, (int)sizeof(xdgPath));
	check(strcmp(xdgPath, "/tmp/gellium-xdg-test/gellium/settings.conf") == 0, "veilConfigGetPath honors XDG_CONFIG_HOME");
	unsetenv("XDG_CONFIG_HOME");

	saved.renderMode = VEIL_RENDER_VULKAN;
	check(saved.customShortcutCount == 0, "no default custom shortcuts");
	check(veilConfigAddCustomShortcut(&saved, "Screenshot", "Print", "flameshot gui"), "add custom shortcut");
	check(veilConfigAddCustomShortcut(&saved, "", "Mod4 Shift s", "grim | wl-copy"), "add custom shortcut with pipe");
	check(veilConfigSave(&saved), "veilConfigSave vulkan");
	veilConfigInitDefaults(&loaded);
	veilConfigLoad(&loaded);
	check(loaded.renderMode == VEIL_RENDER_VULKAN, "loaded renderMode vulkan");
	check(loaded.customShortcutCount == 2, "loaded customShortcutCount == 2");
	check(strcmp(loaded.customShortcuts[0].label, "Screenshot") == 0, "loaded custom label");
	check(strcmp(loaded.customShortcuts[0].binding, "Print") == 0, "loaded custom binding");
	check(strcmp(loaded.customShortcuts[0].command, "flameshot gui") == 0, "loaded custom command");
	check(strcmp(loaded.customShortcuts[1].command, "grim | wl-copy") == 0, "loaded custom command with pipe");
	veilConfigResetShortcuts(&loaded);
	check(loaded.customShortcutCount == 2, "reset defaults preserves custom shortcuts");
	veilConfigRemoveCustomShortcut(&loaded, 0);
	check(loaded.customShortcutCount == 1 && strcmp(loaded.customShortcuts[0].binding, "Mod4 Shift s") == 0, "remove custom shortcut");

	veilConfigResetShortcuts(&loaded);
	check(strcmp(loaded.shortcuts[VEIL_KEY_LAUNCHER], "Mod1 space") == 0, "default launcher avoids Super+Space");
	check(strcmp(loaded.shortcuts[VEIL_KEY_TERMINAL], "Mod4 Return") == 0, "reset restores terminal shortcut");
}

static bool colorsDiffer(VeilColor a, VeilColor b)
{
	return fabs(a.r - b.r) > 0.01 || fabs(a.g - b.g) > 0.01 || fabs(a.b - b.b) > 0.01;
}

static void testTokenContrast(void)
{
	VeilConfig cfg;
	VeilTokens tok;

	veilConfigInitDefaults(&cfg);
	for (int mode = 0; mode < 2; mode++)
	{
		cfg.themeMode = mode == 0 ? VEIL_THEME_DARK : VEIL_THEME_LIGHT;
		for (int i = 0; i < VEIL_ACCENT_COUNT; i++)
		{
			cfg.accentId = (VeilAccentId)i;
			veilTokensResolve(&cfg, &tok);
			check(contrastRatio(tok.textPrimary, tok.panelSurface) >= 4.5, "textPrimary on panelSurface >= 4.5");
			check(contrastRatio(tok.textPrimary, tok.barSurface) >= 4.5, "textPrimary on barSurface >= 4.5");
			check(contrastRatio(tok.textPrimary, tok.titleActiveSurface) >= 4.5, "textPrimary on titleActiveSurface >= 4.5");
			check(contrastRatio(tok.textPrimary, tok.titleInactiveSurface) >= 4.5, "textPrimary on titleInactiveSurface >= 4.5");
			check(contrastRatio(tok.accentText, tok.accent) >= 3.0, "accent contrast readable");
		}
	}

	VeilTokens oceanTok;
	VeilTokens crimsonTok;
	cfg.themeMode = VEIL_THEME_DARK;
	cfg.accentId = VEIL_ACCENT_OCEAN;
	veilTokensResolve(&cfg, &oceanTok);
	cfg.accentId = VEIL_ACCENT_CRIMSON;
	veilTokensResolve(&cfg, &crimsonTok);
	check(colorsDiffer(oceanTok.titleActiveSurface, crimsonTok.titleActiveSurface), "titleActiveSurface follows accent");
	check(colorsDiffer(oceanTok.titleActiveBorder, crimsonTok.titleActiveBorder), "titleActiveBorder follows accent");
	check(colorsDiffer(oceanTok.barSurface, crimsonTok.barSurface), "barSurface follows accent");
	check(colorsDiffer(oceanTok.panelSurface, crimsonTok.panelSurface), "panelSurface follows accent");
	check(colorsDiffer(oceanTok.border, crimsonTok.border), "border follows accent");
	check(colorsDiffer(oceanTok.hoverSurface, crimsonTok.hoverSurface), "hoverSurface follows accent");
}

static void testSpringAnimation(void)
{
	VeilSpring s;
	veilSpringInit(&s, 0.0, 260.0, 26.0);
	s.target = 1.0;

	bool active = false;
	for (int i = 0; i < 180; i++)
	{
		active = veilSpringStep(&s, 1.0 / 60.0, false);
	}
	check(!active && fabs(s.value - 1.0) < 0.005, "spring converges smoothly to target");

	veilSpringInit(&s, 0.0, 260.0, 26.0);
	s.target = 1.0;
	bool firstChanged = veilSpringStep(&s, 1.0 / 60.0, true);
	bool secondChanged = veilSpringStep(&s, 1.0 / 60.0, true);
	check(firstChanged && !secondChanged && fabs(s.value - 1.0) < 0.0001, "reducedMotion snaps immediately");
}

static void testSmoothScroll(void)
{
	VeilSmoothScroll sc;
	veilScrollInit(&sc, 0.22);
	veilScrollSetBounds(&sc, 300.0);

	check(!veilScrollBy(&sc, -50.0), "scroll up at top is no-op");
	check(fabs(sc.target) < 1e-6, "target clamped at 0");

	check(veilScrollBy(&sc, 120.0), "scroll down sets target");
	check(fabs(sc.target - 120.0) < 1e-6, "target updated to 120");
	check(fabs(sc.position) < 1e-6, "position starts at 0 before update");

	bool active = veilScrollUpdate(&sc, 1.0 / 60.0, false);
	check(active && sc.position > 15.0 && sc.position < 120.0, "smooth scroll responds immediately on first frame");

	for (int i = 0; i < 30; i++)
	{
		active = veilScrollUpdate(&sc, 1.0 / 60.0, false);
	}
	check(!active && fabs(sc.position - 120.0) < 0.001, "smooth scroll converges to target without overshoot");

	veilScrollReset(&sc, 0.0);
	check(veilScrollWheel(&sc, 1, 50.0, 1.00), "first wheel tick");
	check(fabs(sc.target - 50.0) < 1e-6, "first wheel tick uses 1.0x step");
	check(veilScrollWheel(&sc, 1, 50.0, 1.05), "rapid second wheel tick");
	check(sc.target > 100.0, "rapid wheel tick accelerates step");

	check(veilScrollBy(&sc, 500.0), "scroll past maxScroll clamps target");
	check(fabs(sc.target - 300.0) < 1e-6, "target clamped to maxScroll");
	bool snapFirst = veilScrollUpdate(&sc, 1.0 / 60.0, true);
	bool snapSecond = veilScrollUpdate(&sc, 1.0 / 60.0, true);
	check(snapFirst && !snapSecond && fabs(sc.position - 300.0) < 1e-6, "reducedMotion snaps scroll immediately");

	veilScrollReset(&sc, 100.0);
	check(veilScrollEnsureVisible(&sc, 250.0, 290.0, 150.0), "ensureVisible scrolls down when item below viewport");
	check(fabs(sc.target - 140.0) < 1e-6, "ensureVisible aligns bottom of item");
	check(veilScrollEnsureVisible(&sc, 40.0, 80.0, 150.0), "ensureVisible scrolls up when item above viewport");
	check(fabs(sc.target - 40.0) < 1e-6, "ensureVisible aligns top of item");
	veilScrollUpdate(&sc, 0.0, true);
	check(!veilScrollEnsureVisible(&sc, 60.0, 100.0, 150.0), "ensureVisible is no-op when item already visible");

	veilScrollSetBounds(&sc, 20.0);
	check(fabs(sc.target - 20.0) < 1e-6 && fabs(sc.position - 20.0) < 1e-6, "setBounds clamps target and position");
}


static void testKeyboardLayouts(void)
{
	VeilConfig cfg;
	veilConfigInitDefaults(&cfg);

	check(cfg.keyboardLayoutCount == 2, "default two keyboard layouts");
	check(strcmp(cfg.keyboardLayouts[0], "us") == 0, "default English US");
	check(strcmp(cfg.keyboardLayouts[1], "ua") == 0, "default Ukrainian");
	check(!cfg.keyboardLayoutsConfigured, "layouts not marked configured by default");

	check(veilConfigLayoutCodeValid("us"), "us valid");
	check(veilConfigLayoutCodeValid("ua"), "ua valid");
	check(veilConfigLayoutCodeValid("ru"), "ru valid");
	check(veilConfigLayoutCodeValid("es(latam)"), "variant valid");
	check(veilConfigLayoutCodeValid("ua(homophonic)"), "ua variant valid");
	check(!veilConfigLayoutCodeValid("es()"), "empty variant rejected");
	check(!veilConfigLayoutCodeValid("es(latam"), "unclosed variant rejected");
	check(!veilConfigLayoutCodeValid("US"), "uppercase rejected");
	check(!veilConfigLayoutCodeValid("us,ua"), "comma rejected");
	check(!veilConfigLayoutCodeValid("us ua"), "space rejected");
	check(!veilConfigLayoutCodeValid("us;rm -rf /"), "shell injection rejected");
	check(!veilConfigLayoutCodeValid(""), "empty rejected");

	check(veilConfigXkbOptionValid(""), "empty xkb opt valid");
	check(veilConfigXkbOptionValid("lv3:ralt_switch"), "lv3 opt valid");
	check(veilConfigXkbOptionValid("compose:menu"), "compose opt valid");
	check(!veilConfigXkbOptionValid("compose;rm"), "xkb opt injection rejected");
	check(!veilConfigXkbOptionValid("nocolon"), "xkb opt without colon rejected");

	check(veilConfigAddKeyboardLayout(&cfg, "ru"), "add Russian");
	check(cfg.keyboardLayoutCount == 3, "three layouts after add");
	check(veilConfigKeyboardLayoutIndexOf(&cfg, "ru") == 2, "Russian appended");
	check(!veilConfigAddKeyboardLayout(&cfg, "ru"), "no duplicate");
	check(!veilConfigAddKeyboardLayout(&cfg, "BAD"), "invalid not added");

	check(veilConfigMoveKeyboardLayout(&cfg, 2, -1), "reorder Russian up");
	check(strcmp(cfg.keyboardLayouts[1], "ru") == 0, "Russian moved before Ukrainian");
	check(veilConfigMoveKeyboardLayout(&cfg, 1, 1), "reorder back down");
	check(strcmp(cfg.keyboardLayouts[1], "ua") == 0, "Ukrainian back at 1");

	check(veilConfigToggleKeyboardLayout(&cfg, 2), "toggle Russian off");
	check(veilConfigEnabledKeyboardLayoutCount(&cfg) == 2, "one disabled layout");
	char code[VEIL_LAYOUT_CODE_MAX];
	check(veilConfigEnabledKeyboardLayoutCode(&cfg, 0, code, (int)sizeof(code)) && strcmp(code, "us") == 0, "first enabled us");
	check(veilConfigEnabledKeyboardLayoutCode(&cfg, 1, code, (int)sizeof(code)) && strcmp(code, "ua") == 0, "second enabled ua");
	check(!veilConfigEnabledKeyboardLayoutCode(&cfg, 2, code, (int)sizeof(code)), "no third enabled");

	check(veilConfigRemoveKeyboardLayout(&cfg, 0), "remove English");
	check(cfg.keyboardLayoutCount == 2, "two layouts after remove");
	check(strcmp(cfg.keyboardLayouts[0], "ua") == 0, "Ukrainian first after remove");

	check(veilLayoutPairTarget(0, 1, 3) == 1, "pair target previous");
	check(veilLayoutPairTarget(1, 0, 3) == 0, "pair back");
	check(veilLayoutPairTarget(2, 0, 3) == 0, "pair with third untouched");
	check(veilLayoutPairTarget(0, -1, 3) == 1, "pair fallback next when no previous");
	check(veilLayoutPairTarget(0, 1, 1) == -1, "pair no-op single");
	check(veilLayoutCycleNext(2, 3) == 0, "cycle wraps");
	check(veilLayoutCycleNext(0, 3) == 1, "cycle next");
	check(veilLayoutCycleNext(0, 1) == 0, "cycle single");
}

static void testTokenLerp(void)
{
	VeilConfig cfgA;
	VeilConfig cfgB;
	veilConfigInitDefaults(&cfgA);
	veilConfigInitDefaults(&cfgB);
	cfgA.windowCornerRadius = 0;
	cfgA.accentId = VEIL_ACCENT_OCEAN;
	cfgB.windowCornerRadius = 12;
	cfgB.accentId = VEIL_ACCENT_TEAL;

	VeilTokens tokA;
	VeilTokens tokB;
	VeilTokens mid;
	veilTokensResolve(&cfgA, &tokA);
	veilTokensResolve(&cfgB, &tokB);

	veilTokensLerp(&tokA, &tokB, 0.0, &mid);
	check(fabs(mid.radiusMedium - tokA.radiusMedium) < 0.001, "lerp t=0 radius");
	check(fabs(mid.accent.r - tokA.accent.r) < 0.001, "lerp t=0 accent.r");

	veilTokensLerp(&tokA, &tokB, 0.5, &mid);
	check(fabs(mid.radiusMedium - (tokA.radiusMedium + tokB.radiusMedium) * 0.5) < 0.001, "lerp t=0.5 radius");
	check(fabs(mid.accent.g - (tokA.accent.g + tokB.accent.g) * 0.5) < 0.001, "lerp t=0.5 accent.g");

	veilTokensLerp(&tokA, &tokB, 1.0, &mid);
	check(fabs(mid.radiusMedium - tokB.radiusMedium) < 0.001, "lerp t=1 radius");
	check(fabs(mid.accent.b - tokB.accent.b) < 0.001, "lerp t=1 accent.b");

	VeilTokens from = tokA;
	VeilTokens target = tokA;
	VeilTokens active = tokA;
	double progress = 1.0;
	check(!veilTokensBeginTransition(&cfgA, &active, &from, &target, &active, &progress, false), "unchanged config does not restart transition");
	check(veilTokensBeginTransition(&cfgB, &active, &from, &target, &active, &progress, false), "changed config starts transition");
	check(progress == 0.0, "transition starts at 0.0");
	check(veilTokensStepTransition(&from, &target, &active, &progress, 0.14, false), "midpoint step updates active tokens");
	check(progress > 0.49 && progress < 0.51 && !veilTokensEqual(&active, &tokA) && !veilTokensEqual(&active, &tokB), "midpoint tokens interpolated");
	check(veilTokensStepTransition(&from, &target, &active, &progress, 0.20, false), "final step completes transition");
	check(progress == 1.0 && veilTokensEqual(&active, &tokB), "final tokens match target");
	check(!veilTokensStepTransition(&from, &target, &active, &progress, 0.10, false), "completed transition is no-op");

	cfgA.reducedMotion = true;
	check(veilTokensBeginTransition(&cfgA, &active, &from, &target, &active, &progress, false), "reducedMotion transition snaps immediately");
	check(progress == 1.0 && veilTokensEqual(&active, &tokA), "reducedMotion active matches target immediately");
}

int main(void)
{
	testKeyboardLayouts();
	testConfigRoundTrip();
	testTokenContrast();
	testTokenLerp();
	testSpringAnimation();
	testSmoothScroll();

	if (gFailures > 0)
	{
		fprintf(stderr, "config_tokens_anim: %d failures\n", gFailures);
		return 1;
	}
	printf("config_tokens_anim: all tests passed\n");
	return 0;
}
