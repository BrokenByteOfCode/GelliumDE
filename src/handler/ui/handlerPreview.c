#include "ui/handlerPreview.h"
#include "ui/veilUiFileBrowser.h"
#include "ui/veilUiIcons.h"
#include "ui/veilUiPrimitives.h"

#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/extensions/Xfixes.h>
#include <X11/extensions/shape.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

static const double PI = 3.14159265358979323846;

static bool isPreviewableImagePath(const char *path)
{
	if (path == NULL)
	{
		return false;
	}
	const char *dot = strrchr(path, '.');
	if (dot == NULL)
	{
		return false;
	}
	return strcasecmp(dot, ".png") == 0
		|| strcasecmp(dot, ".jpg") == 0
		|| strcasecmp(dot, ".jpeg") == 0;
}

static void clearOwnedThumb(HandlerPreview *preview)
{
	if (preview->ownedThumb != NULL)
	{
		veilImageDestroy(preview->ownedThumb);
		preview->ownedThumb = NULL;
	}
	preview->ownedThumbPath[0] = '\0';
}

static const VeilImage *resolveActiveThumb(HandlerPreview *preview, const HandlerSession *session)
{
	if (preview->externalThumb != NULL)
	{
		return preview->externalThumb;
	}
	if (session->payload.kind != HANDLER_PAYLOAD_FILES
		|| session->payload.pathCount <= 0
		|| session->payload.primaryIsDir
		|| session->payload.paths == NULL
		|| session->payload.paths[0] == NULL
		|| !isPreviewableImagePath(session->payload.paths[0]))
	{
		clearOwnedThumb(preview);
		return NULL;
	}

	const char *path = session->payload.paths[0];
	if (strcmp(preview->ownedThumbPath, path) == 0)
	{
		return preview->ownedThumb;
	}

	clearOwnedThumb(preview);
	snprintf(preview->ownedThumbPath, sizeof(preview->ownedThumbPath), "%s", path);
	VeilImage *loaded = veilImageLoadFile(path);
	if (loaded == NULL)
	{
		return NULL;
	}
	if (loaded->width > 256 || loaded->height > 256)
	{
		double scale = 256.0 / (double)(loaded->width > loaded->height ? loaded->width : loaded->height);
		int dw = (int)ceil((double)loaded->width * scale);
		int dh = (int)ceil((double)loaded->height * scale);
		if (dw < 1) { dw = 1; }
		if (dh < 1) { dh = 1; }
		VeilImage *scaled = veilImageCreateScaled(loaded, dw, dh);
		veilImageDestroy(loaded);
		preview->ownedThumb = scaled;
	}
	else
	{
		preview->ownedThumb = loaded;
	}
	return preview->ownedThumb;
}

void handlerPreviewInit(
	HandlerPreview *preview,
	Display *display,
	int screen,
	Visual *argbVisual,
	int argbDepth,
	VeilRenderer *renderer
)
{
	if (preview == NULL)
	{
		return;
	}
	memset(preview, 0, sizeof(*preview));
	preview->display = display;
	preview->screen = screen;
	preview->argbVisual = argbVisual;
	preview->argbDepth = argbDepth;
	preview->renderer = renderer;
	preview->win = None;
}

static void unmapPreview(HandlerPreview *preview)
{
	if (preview->mapped && preview->win != None && preview->display != NULL)
	{
		XUnmapWindow(preview->display, preview->win);
		preview->mapped = false;
	}
	clearOwnedThumb(preview);
}

void handlerPreviewDestroy(HandlerPreview *preview)
{
	if (preview == NULL)
	{
		return;
	}
	unmapPreview(preview);
	if (preview->cardImage != NULL)
	{
		veilImageDestroy(preview->cardImage);
		preview->cardImage = NULL;
	}
	if (preview->target != NULL)
	{
		veilRenderTargetDestroy(preview->target);
		preview->target = NULL;
	}
	if (preview->win != None && preview->display != NULL)
	{
		XDestroyWindow(preview->display, preview->win);
		preview->win = None;
	}
	preview->winSizePx = 0;
}

void handlerPreviewSetThumbnail(HandlerPreview *preview, const VeilImage *thumbnail)
{
	if (preview != NULL)
	{
		preview->externalThumb = thumbnail;
	}
}

void handlerPreviewSetRenderer(
	HandlerPreview *preview,
	HandlerPreviewDrawFn drawFn,
	void *userData,
	double logicalW,
	double logicalH
)
{
	if (preview == NULL)
	{
		return;
	}
	preview->customDraw = drawFn;
	preview->customUserData = userData;
	preview->customLogW = logicalW >= 32.0 ? logicalW : 204.0;
	preview->customLogH = logicalH >= 32.0 ? logicalH : 44.0;
	preview->cachedThumbId = UINT64_MAX;
}

Window handlerPreviewWindow(const HandlerPreview *preview)
{
	return preview != NULL ? preview->win : None;
}

static void ensurePreviewWindow(HandlerPreview *preview, int sizePx, int x, int y)
{
	if (preview->display == NULL || preview->argbVisual == NULL || preview->renderer == NULL)
	{
		return;
	}
	if (preview->win != None && preview->winSizePx != sizePx)
	{
		if (preview->mapped)
		{
			XUnmapWindow(preview->display, preview->win);
			preview->mapped = false;
		}
		if (preview->target != NULL)
		{
			veilRenderTargetDestroy(preview->target);
			preview->target = NULL;
		}
		XDestroyWindow(preview->display, preview->win);
		preview->win = None;
		preview->winSizePx = 0;
	}
	if (preview->win == None)
	{
		Window root = RootWindow(preview->display, preview->screen);
		Colormap cmap = XCreateColormap(preview->display, root, preview->argbVisual, AllocNone);
		XSetWindowAttributes attrs;
		memset(&attrs, 0, sizeof(attrs));
		attrs.colormap = cmap;
		attrs.background_pixel = 0;
		attrs.border_pixel = 0;
		attrs.override_redirect = True;
		attrs.event_mask = ExposureMask;
		unsigned long mask = CWColormap | CWBackPixel | CWBorderPixel | CWOverrideRedirect | CWEventMask;
		preview->win = XCreateWindow(preview->display, root, x, y, (unsigned int)sizePx, (unsigned int)sizePx, 0, preview->argbDepth, InputOutput, preview->argbVisual, mask, &attrs);
		XFreeColormap(preview->display, cmap);
		if (preview->win == None)
		{
			return;
		}
		Atom winTypeAtom = XInternAtom(preview->display, "_NET_WM_WINDOW_TYPE", False);
		Atom dndTypeAtom = XInternAtom(preview->display, "_NET_WM_WINDOW_TYPE_DND", False);
		XChangeProperty(preview->display, preview->win, winTypeAtom, XA_ATOM, 32, PropModeReplace, (unsigned char *)&dndTypeAtom, 1);
		XClassHint hint;
		hint.res_name = "handlerDragPreview";
		hint.res_class = "Gellium";
		XSetClassHint(preview->display, preview->win, &hint);

		XserverRegion empty = XFixesCreateRegion(preview->display, NULL, 0);
		XFixesSetWindowShapeRegion(preview->display, preview->win, ShapeInput, 0, 0, empty);
		XFixesDestroyRegion(preview->display, empty);

		preview->target = veilRenderTargetCreate(preview->renderer, preview->win, preview->argbVisual, preview->argbDepth, sizePx, sizePx);
		preview->winSizePx = sizePx;
		return;
	}
	XMoveWindow(preview->display, preview->win, x, y);
}

static bool needsCardRebuild(
	const HandlerPreview *preview,
	const HandlerSession *session,
	const VeilTokens *tokens,
	double uiScale,
	HandlerDropAction displayAction,
	uint64_t thumbId
)
{
	bool isDark = (tokens->cardSurface.r + tokens->cardSurface.g + tokens->cardSurface.b) < 1.5;
	if (preview->cardImage == NULL || preview->cachedCount != session->payload.pathCount
		|| preview->cachedKind != session->payload.kind || preview->cachedIsDir != session->payload.primaryIsDir
		|| preview->cachedAction != displayAction || fabs(preview->cachedScale - uiScale) > 0.01
		|| preview->cachedDark != isDark || preview->cachedThumbId != thumbId)
	{
		return true;
	}
	return strcmp(preview->cachedLabel, session->payload.label) != 0;
}

static double drawActionAndCountBadges(
	VeilCanvas *canvas,
	const HandlerSession *session,
	const VeilTokens *tokens,
	double rightEdge,
	double centerY,
	HandlerDropAction displayAction
)
{
	if (displayAction != HANDLER_ACTION_NONE)
	{
		const char *actLabel = displayAction == HANDLER_ACTION_MOVE ? "->" : (displayAction == HANDLER_ACTION_LINK ? "@" : "+");
		double badgeW = 24.0;
		double badgeH = 20.0;
		double bx = rightEdge - badgeW;
		double by = centerY - badgeH * 0.5;
		veilCanvasFillRect(canvas, bx, by, badgeW, badgeH, tokens->radiusSmall, tokens->accent);
		double tw = veilDrawMeasureTextPlain(canvas, tokens->fontFamily, 11.0, true, actLabel);
		veilDrawTextPlain(canvas, tokens->fontFamily, 11.0, true, tokens->accentText, bx + (badgeW - tw) * 0.5, by + 14.0, actLabel);
		rightEdge = bx - 6.0;
	}
	if (session->payload.kind == HANDLER_PAYLOAD_FILES && session->payload.pathCount > 1)
	{
		char countBuf[24];
		snprintf(countBuf, sizeof(countBuf), "%d", session->payload.pathCount);
		double tw = veilDrawMeasureTextPlain(canvas, tokens->monoFamily, 10.5, true, countBuf);
		double badgeW = tw + 12.0;
		if (badgeW < 22.0) { badgeW = 22.0; }
		double badgeH = 20.0;
		double bx = rightEdge - badgeW;
		double by = centerY - badgeH * 0.5;
		veilCanvasFillStrokeRect(canvas, bx, by, badgeW, badgeH, tokens->radiusSmall, tokens->controlSurface, 1.0, tokens->border);
		veilDrawTextPlain(canvas, tokens->monoFamily, 10.5, true, tokens->textPrimary, bx + (badgeW - tw) * 0.5, by + 14.0, countBuf);
		rightEdge = bx - 6.0;
	}
	return rightEdge;
}

static void rebuildCardImage(
	HandlerPreview *preview,
	const HandlerSession *session,
	const VeilTokens *tokens,
	double uiScale,
	HandlerDropAction displayAction,
	const VeilImage *thumb
)
{
	if (preview->cardImage != NULL)
	{
		veilImageDestroy(preview->cardImage);
		preview->cardImage = NULL;
	}

	double s = uiScale > 0.1 ? uiScale : 1.0;
	double logW = 204.0;
	double logH = 44.0;
	if (preview->customDraw != NULL)
	{
		logW = preview->customLogW;
		logH = preview->customLogH;
	}
	else if (thumb != NULL)
	{
		logW = 152.0;
		logH = 148.0;
	}

	int physW = (int)ceil(logW * s);
	int physH = (int)ceil(logH * s);
	VeilFont *font = veilRendererGetFont(preview->renderer);
	VeilCanvas canvas;
	veilCanvasInit(&canvas, font);
	veilCanvasReset(&canvas, physW, physH);
	veilCanvasClear(&canvas, (VeilColor){ 0.0, 0.0, 0.0, 0.0 });
	veilCanvasSetScale(&canvas, s);

	if (preview->customDraw != NULL)
	{
		preview->customDraw(&canvas, session, tokens, logW, logH, displayAction, preview->customUserData);
	}
	else if (thumb != NULL)
	{
		double pad = 2.0;
		double cardW = logW - pad * 2.0;
		double cardH = logH - pad * 2.0;
		VeilColor border = displayAction != HANDLER_ACTION_NONE ? tokens->accent : tokens->border;
		veilCanvasFillStrokeRect(&canvas, pad, pad, cardW, cardH, tokens->radiusMedium, tokens->cardSurface, 1.5, border);

		double boxW = cardW - 16.0;
		double boxH = 102.0;
		double sx = boxW / (double)thumb->width;
		double sy = boxH / (double)thumb->height;
		double sc = sx < sy ? sx : sy;
		double dw = (double)thumb->width * sc;
		double dh = (double)thumb->height * sc;
		double dx = pad + 8.0 + (boxW - dw) * 0.5;
		double dy = pad + 8.0 + (boxH - dh) * 0.5;
		veilCanvasImage(&canvas, thumb, dx, dy, dw, dh, tokens->radiusSmall, 1.0);
		drawActionAndCountBadges(&canvas, session, tokens, pad + cardW - 8.0, pad + 20.0, displayAction);
		veilDrawTextEllipsizedPlain(&canvas, tokens->fontFamily, 11.5, true, tokens->textPrimary, pad + 10.0, pad + cardH - 12.0, cardW - 20.0, session->payload.label);
	}
	else
	{
		double pad = 2.0;
		double cardW = logW - pad * 2.0;
		double cardH = logH - pad * 2.0;
		VeilColor border = displayAction != HANDLER_ACTION_NONE ? tokens->accent : tokens->border;
		veilCanvasFillStrokeRect(&canvas, pad, pad, cardW, cardH, tokens->radiusMedium, tokens->cardSurface, 1.5, border);
		double iconX = pad + 10.0;
		double iconY = pad + (cardH - 18.0) * 0.5;
		if (session->payload.kind == HANDLER_PAYLOAD_FILES)
		{
			VeilUiFileKind fk = veilUiDetectFileKind(session->payload.label, session->payload.primaryIsDir, 0);
			veilUiDrawFileGlyph(&canvas, tokens, fk, false, iconX, iconY, 1.0, false);
		}
		else if (session->payload.kind == HANDLER_PAYLOAD_APP)
		{
			veilDrawIcon(&canvas, VEIL_ICON_GRID, iconX + 9.0, iconY + 9.0, 16.0, tokens->accent);
		}
		else
		{
			veilDrawIcon(&canvas, VEIL_ICON_LINK, iconX + 9.0, iconY + 9.0, 16.0, tokens->textSecondary);
		}
		double rightEdge = drawActionAndCountBadges(&canvas, session, tokens, pad + cardW - 10.0, pad + cardH * 0.5, displayAction);
		double textX = iconX + 26.0;
		if (rightEdge - textX > 16.0)
		{
			veilDrawTextEllipsizedPlain(&canvas, tokens->fontFamily, 12.5, false, tokens->textPrimary, textX, pad + cardH * 0.5 + 4.5, rightEdge - textX, session->payload.label);
		}
	}

	preview->cardImage = veilCanvasRasterizeToImage(&canvas);
	veilCanvasDestroy(&canvas);

	preview->cardPhysW = physW;
	preview->cardPhysH = physH;
	snprintf(preview->cachedLabel, sizeof(preview->cachedLabel), "%s", session->payload.label);
	preview->cachedCount = session->payload.pathCount;
	preview->cachedKind = session->payload.kind;
	preview->cachedIsDir = session->payload.primaryIsDir;
	preview->cachedAction = displayAction;
	preview->cachedScale = uiScale;
	preview->cachedDark = (tokens->cardSurface.r + tokens->cardSurface.g + tokens->cardSurface.b) < 1.5;
	preview->cachedThumbId = thumb != NULL ? thumb->id : 0;
}

void handlerPreviewSync(
	HandlerPreview *preview,
	const HandlerSession *session,
	const VeilTokens *tokens,
	double uiScale
)
{
	if (preview == NULL || session == NULL || tokens == NULL)
	{
		return;
	}
	if (session->phase != HANDLER_PHASE_DRAGGING && session->phase != HANDLER_PHASE_RETURNING)
	{
		unmapPreview(preview);
		return;
	}

	HandlerDropAction displayAction = HANDLER_ACTION_NONE;
	if (session->hoveredZoneId >= 0)
	{
		displayAction = session->activeAction;
	}
	else if (session->externalTargetHover && session->externalTargetAccepted)
	{
		displayAction = session->externalTargetAction;
	}

	const VeilImage *thumb = preview->customDraw == NULL ? resolveActiveThumb(preview, session) : NULL;
	uint64_t thumbId = thumb != NULL ? thumb->id : 0;
	if (needsCardRebuild(preview, session, tokens, uiScale, displayAction, thumbId))
	{
		rebuildCardImage(preview, session, tokens, uiScale, displayAction, thumb);
	}
	if (preview->cardImage == NULL)
	{
		return;
	}

	int sizePx = (int)ceil(hypot((double)preview->cardPhysW, (double)preview->cardPhysH)) + 16;
	int winX = (int)llround(session->physics.x - (double)sizePx * 0.5);
	int winY = (int)llround(session->physics.y - (double)sizePx * 0.5);
	ensurePreviewWindow(preview, sizePx, winX, winY);
	if (preview->win == None || preview->target == NULL)
	{
		return;
	}
	if (!preview->mapped)
	{
		XMapRaised(preview->display, preview->win);
		preview->mapped = true;
	}
	else
	{
		XRaiseWindow(preview->display, preview->win);
	}

	VeilCanvas *c = veilRenderTargetBegin(preview->target);
	if (c == NULL)
	{
		return;
	}
	veilCanvasClear(c, (VeilColor){ 0.0, 0.0, 0.0, 0.0 });
	double alpha = 0.96;
	if (session->phase == HANDLER_PHASE_RETURNING)
	{
		double t = session->returnElapsedSec / 0.18;
		if (t < 0.0)
		{
			t = 0.0;
		}
		if (t > 1.0)
		{
			t = 1.0;
		}
		alpha = 0.96 * (1.0 - t) * (1.0 - t);
	}
	double drawX = ((double)sizePx - (double)preview->cardPhysW) * 0.5;
	double drawY = ((double)sizePx - (double)preview->cardPhysH) * 0.5;
	veilCanvasImageRotated(c, preview->cardImage, drawX, drawY, (double)preview->cardPhysW, (double)preview->cardPhysH, 0.0, alpha, session->physics.angleDeg * (PI / 180.0));
	veilRenderTargetEnd(preview->target, c);
}
