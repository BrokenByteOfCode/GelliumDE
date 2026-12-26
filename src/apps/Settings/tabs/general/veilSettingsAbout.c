#include "veilSettingsAbout.h"
#include "state/veilState.h"
#include "veilSettingsInternal.h"
#include "veilSettingsSystemInfo.h"
#include "ui/veilUi.h"
#include "utils/veilAnim.h"
#include "veilAboutInfo.h"

#include <X11/keysym.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ABOUT_CONTENT_TOP 92.0
#define ABOUT_CONTENT_BOTTOM 14.0
#define ABOUT_PRODUCT_H 96.0
#define ABOUT_SECTION_GAP 24.0
#define ABOUT_BUILD_HEADER_H 44.0
#define ABOUT_BUILD_ROW_H 24.0
#define ABOUT_BUILD_PAD_BOTTOM 12.0
#define ABOUT_LICENSE_HEADING_H 54.0
#define ABOUT_ENTRY_H 42.0
#define ABOUT_ENTRY_GAP 8.0
#define ABOUT_TEXT_GAP 6.0
#define ABOUT_TEXT_PAD_TOP 12.0
#define ABOUT_TEXT_PAD_BOTTOM 14.0
#define ABOUT_TEXT_LINE_H 17.0
#define ABOUT_TEXT_MAX_H 300.0
#define ABOUT_SCROLL_DURATION 0.22
#define ABOUT_BOTTOM_PAD 14.0
#define ABOUT_MAX_ENTRIES 64

typedef enum
{
	ABOUT_VIEW_SYSTEM = 0,
	ABOUT_VIEW_ENVIRONMENT = 1
} AboutView;

static AboutView gAboutView = ABOUT_VIEW_SYSTEM;
static int gSelectedLicense = -1;
static VeilSmoothScroll gPageScroll = { 0.0, 0.0, 0.0, 0.0, ABOUT_SCROLL_DURATION, 0.0, 0.0, 0, 0 };
static double gContentHeight = 0.0;
static double gSelectedTextHeight = 0.0;
static VeilSmoothScroll gTextScroll = { 0.0, 0.0, 0.0, 0.0, ABOUT_SCROLL_DURATION, 0.0, 0.0, 0, 0 };
static VeilRect gTextRect;
static VeilRect gEntryRects[ABOUT_MAX_ENTRIES];
static int gEntryCount = 0;
static VeilRect gEnvLinkRect;
static VeilRect gBackLinkRect;
static bool gHoverEnvLink = false;
static bool gHoverBackLink = false;

static int aboutBuildRowCount(void)
{
	return kAboutCommit[0] != '\0' ? 4 : 3;
}

static double aboutBuildCardHeight(void)
{
	return ABOUT_BUILD_HEADER_H + (double)aboutBuildRowCount() * ABOUT_BUILD_ROW_H + ABOUT_BUILD_PAD_BOTTOM;
}

static int aboutSelectedTextLines(VeilCanvas *c, const char *family, double cw)
{
	if (gSelectedLicense < 0 || gSelectedLicense >= kAboutLicenseCount)
	{
		return 0;
	}
	return veilSettingsAboutLayoutText(
		c,
		family,
		11.5,
		false,
		kAboutLicenses[gSelectedLicense].text,
		cw - 40.0,
		0.0,
		0.0,
		ABOUT_TEXT_LINE_H,
		(VeilColor){ 0.0, 0.0, 0.0, 1.0 },
		0,
		0,
		false
	);
}

static double aboutTextPanelHeight(int selectedLines)
{
	if (selectedLines <= 0)
	{
		return 0.0;
	}

	double fullHeight = ABOUT_TEXT_PAD_TOP + (double)selectedLines * ABOUT_TEXT_LINE_H + ABOUT_TEXT_PAD_BOTTOM;
	return fullHeight < ABOUT_TEXT_MAX_H ? fullHeight : ABOUT_TEXT_MAX_H;
}

static double aboutDocumentHeight(int selectedTextLines, bool showBackBtn)
{
	double height = (showBackBtn ? 42.0 : 0.0) + ABOUT_PRODUCT_H + ABOUT_SECTION_GAP + aboutBuildCardHeight() + ABOUT_SECTION_GAP + ABOUT_LICENSE_HEADING_H;
	for (int i = 0; i < kAboutLicenseCount; i++)
	{
		height += ABOUT_ENTRY_H + ABOUT_ENTRY_GAP;
		if (i == gSelectedLicense)
		{
			height += ABOUT_TEXT_GAP + aboutTextPanelHeight(selectedTextLines);
		}
	}
	return height + ABOUT_BOTTOM_PAD;
}

static void aboutDrawEntry(
	VeilCanvas *c,
	const VeilTokens *t,
	double cx,
	double cw,
	double y,
	int index,
	int selectedLines
)
{
	bool isSelected = index == gSelectedLicense;
	VeilColor rowFill = isSelected ? veilColorLerp(t->cardSurface, t->accent, 0.20) : t->cardSurface;
	VeilColor rowBorder = isSelected ? t->accent : t->border;

	veilCanvasFillStrokeRect(c, cx, y, cw, ABOUT_ENTRY_H, t->radiusSmall, rowFill, isSelected ? 1.6 : 1.0, rowBorder);

	const char *spdx = kAboutLicenses[index].spdx;
	double badgeW = veilDrawMeasureText(c, t->monoFamily, 10.5, true, spdx) + 16.0;
	double nameW = cw - badgeW - 54.0;
	if (nameW < 40.0)
	{
		nameW = 40.0;
	}

	veilDrawTextEllipsized(c, t->fontFamily, 12.5, true, t->textPrimary, cx + 12.0, y + 25.5, nameW, kAboutLicenses[index].name);
	veilUiDrawBadge(
		c,
		t,
		cx + cw - badgeW - 32.0,
		y + 11.0,
		badgeW,
		20.0,
		6.0,
		t->controlSurface,
		(VeilColor){ 0.0, 0.0, 0.0, 0.0 },
		t->textSecondary,
		t->monoFamily,
		10.5,
		true,
		spdx
	);
	veilDrawIcon(
		c,
		isSelected ? VEIL_ICON_CHEVRON_UP : VEIL_ICON_CHEVRON_DOWN,
		cx + cw - 18.0,
		y + 21.0,
		12.0,
		t->textSecondary
	);

	if (!isSelected || selectedLines <= 0)
	{
		return;
	}

	double textTop = y + ABOUT_ENTRY_H + ABOUT_TEXT_GAP;
	double panelH = aboutTextPanelHeight(selectedLines);
	double innerTop = textTop + ABOUT_TEXT_PAD_TOP;
	double innerH = panelH - ABOUT_TEXT_PAD_TOP - ABOUT_TEXT_PAD_BOTTOM;

	gTextRect = (VeilRect){ cx, textTop, cw, panelH };
	veilCanvasFillStrokeRect(c, cx, textTop, cw, panelH, t->radiusSmall, veilColorAlpha(t->cardSurface, 0.55), 1.0, t->border);

	int firstVisible = (int)floor(gTextScroll.position / ABOUT_TEXT_LINE_H);
	int visibleCount = (int)ceil(innerH / ABOUT_TEXT_LINE_H) + 1;
	double firstBaseline = innerTop + 13.0 - (gTextScroll.position - (double)firstVisible * ABOUT_TEXT_LINE_H);
	veilCanvasPushClip(c, cx + 1.0, innerTop, cw - 2.0, innerH);
	veilSettingsAboutLayoutText(
		c,
		t->fontFamily,
		11.5,
		false,
		kAboutLicenses[index].text,
		cw - 40.0,
		cx + 16.0,
		firstBaseline,
		ABOUT_TEXT_LINE_H,
		t->textSecondary,
		firstVisible,
		visibleCount,
		true
	);
	veilCanvasPopClip(c);

	if (gTextScroll.maxScroll > 0.0)
	{
		int shownLines = (int)floor(innerH / ABOUT_TEXT_LINE_H);
		veilUiDrawScrollbar(
			c,
			t,
			cx + cw - 9.0,
			innerTop,
			innerH,
			shownLines,
			selectedLines,
			gTextScroll.position / ABOUT_TEXT_LINE_H
		);
	}
}

bool veilSettingsAboutUpdate(double dt, bool reducedMotion)
{
	bool active = false;
	active |= veilScrollUpdate(&gPageScroll, dt, reducedMotion);
	active |= veilScrollUpdate(&gTextScroll, dt, reducedMotion);
	return active;
}

bool veilSettingsAboutIsEnvironment(void)
{
	return gAboutView == ABOUT_VIEW_ENVIRONMENT;
}

bool veilSettingsAboutGoBack(void)
{
	if (gAboutView != ABOUT_VIEW_ENVIRONMENT)
	{
		return false;
	}
	gAboutView = ABOUT_VIEW_SYSTEM;
	gSelectedLicense = -1;
	gHoverBackLink = false;
	veilScrollInit(&gPageScroll, ABOUT_SCROLL_DURATION);
	veilScrollInit(&gTextScroll, ABOUT_SCROLL_DURATION);
	return true;
}

void veilSettingsAboutReset(void)
{
	gAboutView = ABOUT_VIEW_SYSTEM;
	gSelectedLicense = -1;
	veilScrollInit(&gPageScroll, ABOUT_SCROLL_DURATION);
	gContentHeight = 0.0;
	gSelectedTextHeight = 0.0;
	veilScrollInit(&gTextScroll, ABOUT_SCROLL_DURATION);
	gTextRect = (VeilRect){ 0.0, 0.0, 0.0, 0.0 };
	gEnvLinkRect = (VeilRect){ -1000.0, -1000.0, 0.0, 0.0 };
	gBackLinkRect = (VeilRect){ -1000.0, -1000.0, 0.0, 0.0 };
	gHoverEnvLink = false;
	gHoverBackLink = false;
	gEntryCount = 0;
}

static void aboutRenderSystem(VeilCanvas *c, const VeilState *state, double cx, double cw, double ch)
{
	const VeilTokens *t = &state->tokens;
	const VeilSystemInfo *sys = veilSettingsSystemInfoGet();

	veilDrawText(c, t->fontFamily, 20.0, true, t->textPrimary, cx, 46.0, "About System");
	veilDrawTextEllipsized(c, t->fontFamily, 12.5, false, t->textSecondary, cx, 68.0, cw, "Hardware and operating system overview.");

	gEntryCount = 0;
	gTextRect = (VeilRect){ -1000.0, -1000.0, 0.0, 0.0 };
	gBackLinkRect = (VeilRect){ -1000.0, -1000.0, 0.0, 0.0 };

	double y = ABOUT_CONTENT_TOP;
	double heroH = 68.0;
	VeilImage *sysIcon = veilSettingsSystemInfoIcon(sys);
	veilCanvasFillStrokeRect(c, cx, y, cw, heroH, t->radiusMedium, t->cardSurface, 1.0, t->border);
	if (sysIcon != NULL)
	{
		veilCanvasImage(c, sysIcon, cx + 14.0, y + 16.0, 36.0, 36.0, 6.0, 1.0);
	}
	else
	{
		veilDrawIcon(c, VEIL_ICON_MONITOR, cx + 28.0, y + 34.0, 24.0, t->accent);
	}
	veilDrawTextEllipsizedPlain(c, t->fontFamily, 16.0, true, t->textPrimary, cx + 60.0, y + 30.0, cw - 76.0, sys->osName);
	veilDrawTextEllipsizedPlain(c, t->monoFamily, 11.5, false, t->textSecondary, cx + 60.0, y + 50.0, cw - 76.0, sys->hostname);
	y += heroH + 16.0;

	char dispBuf[96];
	const char *backend = state->config.renderMode == VEIL_RENDER_SOFTWARE ? corbanI18nGetCurrent("Software") : "Vulkan";
	if (state->monitorCount > 0)
	{
		const VeilMonitor *m = &state->monitors[state->primaryMonitorIndex >= 0 && state->primaryMonitorIndex < state->monitorCount ? state->primaryMonitorIndex : 0];
		snprintf(dispBuf, sizeof(dispBuf), "%s · %dx%d", backend, m->width, m->height);
	}
	else
	{
		snprintf(dispBuf, sizeof(dispBuf), "%s", backend);
	}

	bool hasModel = sys->model[0] != '\0';
	int rowCount = hasModel ? 7 : 6;
	double cardH = ABOUT_BUILD_HEADER_H + (double)rowCount * ABOUT_BUILD_ROW_H + ABOUT_BUILD_PAD_BOTTOM;
	veilCanvasFillStrokeRect(c, cx, y, cw, cardH, t->radiusMedium, t->cardSurface, 1.0, t->border);
	veilDrawText(c, t->fontFamily, 13.0, true, t->textPrimary, cx + 16.0, y + 26.0, "System Information");

	double rowY = y + ABOUT_BUILD_HEADER_H + 4.0;
	double rowW = cw - 32.0;
	if (hasModel)
	{
		veilSettingsAboutDrawInfoRow(c, t, cx + 16.0, rowY, rowW, "Model", sys->model);
		rowY += ABOUT_BUILD_ROW_H;
	}
	veilSettingsAboutDrawInfoRow(c, t, cx + 16.0, rowY, rowW, "Kernel", sys->kernel);
	rowY += ABOUT_BUILD_ROW_H;
	veilSettingsAboutDrawInfoRow(c, t, cx + 16.0, rowY, rowW, "Processor", sys->cpu);
	rowY += ABOUT_BUILD_ROW_H;
	veilSettingsAboutDrawInfoRow(c, t, cx + 16.0, rowY, rowW, "Memory", sys->memory);
	rowY += ABOUT_BUILD_ROW_H;
	veilSettingsAboutDrawInfoRow(c, t, cx + 16.0, rowY, rowW, "Graphics", sys->graphics);
	rowY += ABOUT_BUILD_ROW_H;
	veilSettingsAboutDrawInfoRow(c, t, cx + 16.0, rowY, rowW, "Display", dispBuf);
	rowY += ABOUT_BUILD_ROW_H;
	veilSettingsAboutDrawInfoRow(c, t, cx + 16.0, rowY, rowW, "Desktop Environment", "GelliumDE");
	y += cardH + 16.0;

	double linkH = 56.0;
	gEnvLinkRect = (VeilRect){ cx, y, cw, linkH };
	VeilColor linkBg = gHoverEnvLink ? t->hoverSurface : t->cardSurface;
	VeilColor linkBorder = gHoverEnvLink ? t->accent : t->border;
	veilCanvasFillStrokeRect(c, cx, y, cw, linkH, t->radiusMedium, linkBg, gHoverEnvLink ? 1.5 : 1.0, linkBorder);
	veilDrawIcon(c, VEIL_ICON_LOGO, cx + 24.0, y + 28.0, 20.0, t->accent);
	veilDrawText(c, t->fontFamily, 13.0, true, t->textPrimary, cx + 48.0, y + 24.0, "About Environment");
	veilDrawTextEllipsized(c, t->fontFamily, 11.5, false, t->textSecondary, cx + 48.0, y + 42.0, cw - 150.0, "View environment details, build info, and licenses");
	const char *openLabel = corbanI18nGetCurrent("Open");
	double openW = veilDrawMeasureText(c, t->fontFamily, 12.0, true, openLabel);
	veilDrawText(c, t->fontFamily, 12.0, true, t->accent, cx + cw - openW - 18.0, y + 32.0, openLabel);
}

void veilSettingsAboutRender(VeilCanvas *c, const VeilState *state, double cx, double cw, double ch)
{
	if (gAboutView == ABOUT_VIEW_SYSTEM)
	{
		aboutRenderSystem(c, state, cx, cw, ch);
		return;
	}

	gEnvLinkRect = (VeilRect){ -1000.0, -1000.0, 0.0, 0.0 };
	if (gSelectedLicense >= kAboutLicenseCount)
	{
		gSelectedLicense = -1;
	}

	const VeilTokens *t = &state->tokens;
	veilDrawText(c, t->fontFamily, 20.0, true, t->textPrimary, cx, 46.0, "About Environment");
	veilDrawTextEllipsized(c, t->fontFamily, 12.5, false, t->textSecondary, cx, 68.0, cw, "Desktop environment, build information, and licenses.");

	double contentH = ch - ABOUT_CONTENT_TOP - ABOUT_CONTENT_BOTTOM;
	if (contentH < 80.0)
	{
		contentH = 80.0;
	}

	int selectedLines = aboutSelectedTextLines(c, t->fontFamily, cw);
	double panelH = aboutTextPanelHeight(selectedLines);
	double innerH = panelH - ABOUT_TEXT_PAD_TOP - ABOUT_TEXT_PAD_BOTTOM;
	double textMax = innerH > 0.0 ? ceil((double)selectedLines * ABOUT_TEXT_LINE_H - innerH) : 0.0;
	veilScrollSetBounds(&gTextScroll, textMax);

	bool showBackBtn = !veilSettingsIsMobileLayout();
	gContentHeight = contentH;
	gSelectedTextHeight = ABOUT_TEXT_GAP + panelH;
	double docHeight = aboutDocumentHeight(selectedLines, showBackBtn);
	double pageMax = ceil(docHeight - contentH);
	veilScrollSetBounds(&gPageScroll, pageMax);

	veilCanvasPushClip(c, cx - 2.0, ABOUT_CONTENT_TOP, cw + 4.0, contentH);

	double y = ABOUT_CONTENT_TOP - gPageScroll.position;
	if (showBackBtn)
	{
		const char *backText = corbanI18nGetCurrent("Back to About System");
		double backTextW = veilDrawMeasureText(c, t->fontFamily, 12.0, true, backText);
		double backW = backTextW + 28.0;
		double backH = 30.0;
		gBackLinkRect = (VeilRect){ cx, y, backW, backH };
		veilCanvasFillStrokeRect(c, cx, y, backW, backH, t->radiusSmall, gHoverBackLink ? t->hoverSurface : t->controlSurface, 1.0, gHoverBackLink ? t->accent : t->border);
		veilDrawText(c, t->fontFamily, 12.0, true, t->accent, cx + 14.0, y + 19.5, backText);
		y += 42.0;
	}
	else
	{
		gBackLinkRect = (VeilRect){ -1000.0, -1000.0, 0.0, 0.0 };
	}

	veilSettingsAboutDrawProduct(c, t, cx, y);
	y += ABOUT_PRODUCT_H + ABOUT_SECTION_GAP;

	veilSettingsAboutDrawBuildCard(c, t, cx, cw, y, aboutBuildCardHeight());
	y += aboutBuildCardHeight() + ABOUT_SECTION_GAP;

	veilDrawText(c, t->fontFamily, 16.0, true, t->textPrimary, cx, y + 20.0, "Licenses");
	veilDrawTextEllipsized(
		c,
		t->fontFamily,
		12.0,
		false,
		t->textSecondary,
		cx,
		y + 42.0,
		cw,
		"GelliumDE and the system libraries linked by this build. Select an entry to read its license."
	);
	y += ABOUT_LICENSE_HEADING_H;

	gEntryCount = 0;
	gTextRect = (VeilRect){ -1000.0, -1000.0, 0.0, 0.0 };
	for (int i = 0; i < kAboutLicenseCount; i++)
	{
		if (gEntryCount < ABOUT_MAX_ENTRIES)
		{
			gEntryRects[gEntryCount] = (VeilRect){ cx, y, cw, ABOUT_ENTRY_H };
			gEntryCount++;
		}

		bool selected = i == gSelectedLicense;
		aboutDrawEntry(c, t, cx, cw, y, i, selectedLines);
		y += ABOUT_ENTRY_H + ABOUT_ENTRY_GAP;
		if (selected)
		{
			y += ABOUT_TEXT_GAP + panelH;
		}
	}

	veilCanvasPopClip(c);

	int visibleLines = (int)(contentH / ABOUT_TEXT_LINE_H);
	int totalLines = (int)(docHeight / ABOUT_TEXT_LINE_H);
	veilUiDrawScrollbar(
		c,
		t,
		cx + cw - 4.0,
		ABOUT_CONTENT_TOP,
		contentH,
		visibleLines,
		totalLines,
		gPageScroll.position / ABOUT_TEXT_LINE_H
	);
}

bool veilSettingsAboutWheel(int delta, double mx, double my)
{
	if (gAboutView == ABOUT_VIEW_SYSTEM || delta == 0)
	{
		return false;
	}

	if (veilUiRectContains(gTextRect, mx, my))
	{
		if (gTextScroll.maxScroll <= 0.0)
		{
			return false;
		}

		return veilScrollWheel(&gTextScroll, delta, 44.0, veilAnimNowSec());
	}

	if (gPageScroll.maxScroll <= 0.0)
	{
		return false;
	}

	return veilScrollWheel(&gPageScroll, delta, 56.0, veilAnimNowSec());
}

bool veilSettingsAboutClick(double mx, double my)
{
	if (gAboutView == ABOUT_VIEW_SYSTEM)
	{
		if (veilUiRectContains(gEnvLinkRect, mx, my))
		{
			gAboutView = ABOUT_VIEW_ENVIRONMENT;
			gSelectedLicense = -1;
			gHoverEnvLink = false;
			veilScrollInit(&gPageScroll, ABOUT_SCROLL_DURATION);
			veilScrollInit(&gTextScroll, ABOUT_SCROLL_DURATION);
			return true;
		}
		return false;
	}

	if (veilUiRectContains(gBackLinkRect, mx, my))
	{
		gAboutView = ABOUT_VIEW_SYSTEM;
		gSelectedLicense = -1;
		gHoverBackLink = false;
		veilScrollInit(&gPageScroll, ABOUT_SCROLL_DURATION);
		veilScrollInit(&gTextScroll, ABOUT_SCROLL_DURATION);
		return true;
	}

	for (int i = 0; i < gEntryCount; i++)
	{
		if (veilUiRectContains(gEntryRects[i], mx, my))
		{
			gSelectedLicense = gSelectedLicense == i ? -1 : i;
			veilScrollReset(&gTextScroll, 0.0);
			return true;
		}
	}
	return false;
}

bool veilSettingsAboutMouseMove(double mx, double my)
{
	bool prevEnv = gHoverEnvLink;
	bool prevBack = gHoverBackLink;
	gHoverEnvLink = (gAboutView == ABOUT_VIEW_SYSTEM) && veilUiRectContains(gEnvLinkRect, mx, my);
	gHoverBackLink = (gAboutView == ABOUT_VIEW_ENVIRONMENT) && veilUiRectContains(gBackLinkRect, mx, my);
	return prevEnv != gHoverEnvLink || prevBack != gHoverBackLink;
}

static void aboutSelectIndex(int index)
{
	if (index < 0 || index >= kAboutLicenseCount || index == gSelectedLicense)
	{
		return;
	}

	double y = index < gEntryCount ? gEntryRects[index].y : ABOUT_CONTENT_TOP;
	if (gSelectedLicense >= 0 && index > gSelectedLicense)
	{
		y -= gSelectedTextHeight;
	}
	gSelectedLicense = index;
	veilScrollReset(&gTextScroll, 0.0);

	if (gContentHeight <= 0.0)
	{
		return;
	}

	double viewTop = ABOUT_CONTENT_TOP;
	double viewBottom = viewTop + gContentHeight;
	if (y < viewTop)
	{
		veilScrollBy(&gPageScroll, -ceil(viewTop - y));
	}
	else if (y + ABOUT_ENTRY_H > viewBottom)
	{
		veilScrollBy(&gPageScroll, ceil(y + ABOUT_ENTRY_H - viewBottom));
	}
}

bool veilSettingsAboutKey(KeySym sym)
{
	if (gAboutView == ABOUT_VIEW_SYSTEM)
	{
		return false;
	}
	if (sym == XK_Escape || sym == XK_BackSpace)
	{
		gAboutView = ABOUT_VIEW_SYSTEM;
		gSelectedLicense = -1;
		veilScrollInit(&gPageScroll, ABOUT_SCROLL_DURATION);
		veilScrollInit(&gTextScroll, ABOUT_SCROLL_DURATION);
		return true;
	}
	if (sym == XK_Up)
	{
		aboutSelectIndex(gSelectedLicense < 0 ? kAboutLicenseCount - 1 : gSelectedLicense - 1);
		return true;
	}
	if (sym == XK_Down)
	{
		aboutSelectIndex(gSelectedLicense < 0 ? 0 : gSelectedLicense + 1);
		return true;
	}
	if (sym == XK_Left)
	{
		if (gSelectedLicense < 0)
		{
			return false;
		}
		gSelectedLicense = -1;
		veilScrollReset(&gTextScroll, 0.0);
		return true;
	}
	if (sym == XK_Return || sym == XK_space)
	{
		if (gSelectedLicense < 0)
		{
			return false;
		}
		gSelectedLicense = -1;
		veilScrollReset(&gTextScroll, 0.0);
		return true;
	}
	if (sym == XK_Home)
	{
		aboutSelectIndex(0);
		return true;
	}
	if (sym == XK_End)
	{
		aboutSelectIndex(kAboutLicenseCount - 1);
		return true;
	}
	if (sym == XK_Page_Up)
	{
		return veilSettingsAboutWheel(-5, -1.0, -1.0);
	}
	if (sym == XK_Page_Down)
	{
		return veilSettingsAboutWheel(5, -1.0, -1.0);
	}
	return false;
}

VeilCursorKind veilSettingsAboutCursorAt(double mx, double my)
{
	if (gAboutView == ABOUT_VIEW_SYSTEM)
	{
		return veilUiRectContains(gEnvLinkRect, mx, my) ? VEIL_CURSOR_HAND : VEIL_CURSOR_DEFAULT;
	}
	if (veilUiRectContains(gBackLinkRect, mx, my))
	{
		return VEIL_CURSOR_HAND;
	}
	for (int i = 0; i < gEntryCount; i++)
	{
		if (veilUiRectContains(gEntryRects[i], mx, my))
		{
			return VEIL_CURSOR_HAND;
		}
	}
	return VEIL_CURSOR_DEFAULT;
}
