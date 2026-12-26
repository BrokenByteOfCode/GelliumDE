#ifndef HANDLER_PREVIEW_H
#define HANDLER_PREVIEW_H

#include "core/handlerSession.h"
#include "renderer/veilRenderer.h"
#include "state/veilTokens.h"

#include <X11/Xlib.h>
#include <stdbool.h>
#include <stdint.h>

typedef void (*HandlerPreviewDrawFn)(
	VeilCanvas *canvas,
	const HandlerSession *session,
	const VeilTokens *tokens,
	double width,
	double height,
	HandlerDropAction displayAction,
	void *userData
);

typedef struct
{
	Display *display;
	int screen;
	Visual *argbVisual;
	int argbDepth;
	VeilRenderer *renderer;
	Window win;
	VeilRenderTarget *target;
	int winSizePx;
	bool mapped;
	VeilImage *cardImage;
	int cardPhysW;
	int cardPhysH;
	const VeilImage *externalThumb;
	VeilImage *ownedThumb;
	char ownedThumbPath[4096];
	HandlerPreviewDrawFn customDraw;
	void *customUserData;
	double customLogW;
	double customLogH;
	char cachedLabel[256];
	int cachedCount;
	HandlerPayloadKind cachedKind;
	bool cachedIsDir;
	HandlerDropAction cachedAction;
	double cachedScale;
	bool cachedDark;
	uint64_t cachedThumbId;
} HandlerPreview;

void handlerPreviewInit(
	HandlerPreview *preview,
	Display *display,
	int screen,
	Visual *argbVisual,
	int argbDepth,
	VeilRenderer *renderer
);
void handlerPreviewDestroy(HandlerPreview *preview);
void handlerPreviewSetThumbnail(HandlerPreview *preview, const VeilImage *thumbnail);
void handlerPreviewSetRenderer(
	HandlerPreview *preview,
	HandlerPreviewDrawFn drawFn,
	void *userData,
	double logicalW,
	double logicalH
);
Window handlerPreviewWindow(const HandlerPreview *preview);
void handlerPreviewSync(
	HandlerPreview *preview,
	const HandlerSession *session,
	const VeilTokens *tokens,
	double uiScale
);

#endif
