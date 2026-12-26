#include "fileManagerInternal.h"
#include "state/veilState.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const int ZONE_PLACE_BASE = 1000;
static const int ZONE_ENTRY_BASE = 2000;
static const int ZONE_LIST_BG = 3000;
static const int MAX_DROP_ZONES = 256;

static bool isSameOrDescendant(const char *parentDir, const char *candidateDir)
{
	if (parentDir == NULL || candidateDir == NULL)
	{
		return false;
	}
	char pReal[4096];
	char cReal[4096];
	const char *p = realpath(parentDir, pReal) != NULL ? pReal : parentDir;
	const char *c = realpath(candidateDir, cReal) != NULL ? cReal : candidateDir;
	size_t len = strlen(p);
	while (len > 1 && p[len - 1] == '/')
	{
		len--;
	}
	if (len == 1 && p[0] == '/')
	{
		return c[0] == '/';
	}
	if (strncmp(c, p, len) != 0)
	{
		return false;
	}
	return c[len] == '\0' || c[len] == '/';
}

static bool isSameParentDir(const char *srcPath, const char *dstDir)
{
	if (srcPath == NULL || dstDir == NULL)
	{
		return false;
	}
	const char *slash = strrchr(srcPath, '/');
	if (slash == NULL)
	{
		return false;
	}
	size_t parentLen = (slash == srcPath) ? 1 : (size_t)(slash - srcPath);
	size_t dstLen = strlen(dstDir);
	while (dstLen > 1 && dstDir[dstLen - 1] == '/')
	{
		dstLen--;
	}
	return parentLen == dstLen && strncmp(srcPath, dstDir, parentLen) == 0;
}

static bool isPathInPayload(const HandlerPayload *payload, const char *path)
{
	if (payload == NULL || payload->kind != HANDLER_PAYLOAD_FILES || path == NULL)
	{
		return false;
	}
	for (int i = 0; i < payload->pathCount; i++)
	{
		if (payload->paths[i] != NULL && strcmp(payload->paths[i], path) == 0)
		{
			return true;
		}
	}
	return false;
}

static int buildDropZones(
	const FmApp *app,
	const FmLayout *lay,
	const HandlerPayload *activePayload,
	bool includeListBg,
	HandlerDropZone *outZones,
	int maxZones
)
{
	int count = 0;
	if (!lay->mobile && lay->sidebarW > 12.0)
	{
		double y = lay->ribbonH + 34.0;
		for (int i = 0; i < app->model.places.count && count < maxZones; i++)
		{
			HandlerDropZone *z = &outZones[count++];
			z->id = ZONE_PLACE_BASE + i;
			z->x = 8.0;
			z->y = y;
			z->w = lay->sidebarW - 16.0;
			z->h = 28.0;
			z->acceptedKinds = HANDLER_PAYLOAD_FILES;
			z->defaultAction = HANDLER_ACTION_MOVE;
			z->enabled = (activePayload == NULL || !isPathInPayload(activePayload, app->model.places.items[i].path));
			z->userData = NULL;
			y += 30.0;
		}
	}

	if (app->model.viewMode == FM_VIEW_GRID)
	{
		double stepX = lay->gridCellW + FM_GRID_GAP;
		double stepY = FM_GRID_H + FM_GRID_GAP;
		int cols = lay->gridCols > 0 ? lay->gridCols : 1;
		for (int v = 0; v < app->model.visibleCount && count < maxZones; v++)
		{
			const FmEntry *e = &app->model.entries[app->model.visibleIndices[v]];
			if (!e->isDir)
			{
				continue;
			}
			int row = v / cols;
			int col = v % cols;
			double cx = lay->listRect.x + 10.0 + (double)col * stepX;
			double cy = lay->listRect.y + 8.0 + (double)row * stepY - app->scroll.position;
			if (cy + FM_GRID_H < lay->listRect.y || cy > lay->listRect.y + lay->listRect.h)
			{
				continue;
			}
			HandlerDropZone *z = &outZones[count++];
			z->id = ZONE_ENTRY_BASE + v;
			z->x = cx;
			z->y = cy;
			z->w = lay->gridCellW;
			z->h = FM_GRID_H;
			z->acceptedKinds = HANDLER_PAYLOAD_FILES;
			z->defaultAction = HANDLER_ACTION_MOVE;
			z->enabled = (activePayload == NULL || !isPathInPayload(activePayload, e->fullPath));
			z->userData = NULL;
		}
	}
	else
	{
		double rowW = lay->listRect.w - 8.0;
		for (int v = 0; v < app->model.visibleCount && count < maxZones; v++)
		{
			const FmEntry *e = &app->model.entries[app->model.visibleIndices[v]];
			if (!e->isDir)
			{
				continue;
			}
			double ry = lay->listRect.y + 2.0 + (double)v * FM_ROW_H - app->scroll.position;
			if (ry + FM_ROW_H < lay->listRect.y || ry > lay->listRect.y + lay->listRect.h)
			{
				continue;
			}
			HandlerDropZone *z = &outZones[count++];
			z->id = ZONE_ENTRY_BASE + v;
			z->x = lay->listRect.x + 4.0;
			z->y = ry;
			z->w = rowW;
			z->h = FM_ROW_H - 4.0;
			z->acceptedKinds = HANDLER_PAYLOAD_FILES;
			z->defaultAction = HANDLER_ACTION_MOVE;
			z->enabled = (activePayload == NULL || !isPathInPayload(activePayload, e->fullPath));
			z->userData = NULL;
		}
	}

	if (includeListBg && count < maxZones)
	{
		HandlerDropZone *z = &outZones[count++];
		z->id = ZONE_LIST_BG;
		z->x = lay->listRect.x;
		z->y = lay->listRect.y;
		z->w = lay->listRect.w;
		z->h = lay->listRect.h;
		z->acceptedKinds = HANDLER_PAYLOAD_FILES;
		z->defaultAction = HANDLER_ACTION_COPY;
		z->enabled = true;
		z->userData = NULL;
	}

	return count;
}

static const char *resolveZoneTargetDir(const FmApp *app, int zoneId)
{
	if (zoneId >= ZONE_PLACE_BASE && zoneId < ZONE_ENTRY_BASE)
	{
		int idx = zoneId - ZONE_PLACE_BASE;
		if (idx >= 0 && idx < app->model.places.count)
		{
			return app->model.places.items[idx].path;
		}
		return NULL;
	}
	if (zoneId >= ZONE_ENTRY_BASE && zoneId < ZONE_LIST_BG)
	{
		int v = zoneId - ZONE_ENTRY_BASE;
		if (v >= 0 && v < app->model.visibleCount)
		{
			const FmEntry *e = &app->model.entries[app->model.visibleIndices[v]];
			if (e->isDir)
			{
				return e->fullPath;
			}
		}
		return NULL;
	}
	if (zoneId == ZONE_LIST_BG)
	{
		return app->model.currentDir;
	}
	return NULL;
}

static void applyDropHighlight(FmApp *app, int zoneId)
{
	app->dropTargetRow = -1;
	app->dropTargetPlace = -1;
	app->dropTargetListBg = false;
	if (zoneId >= ZONE_PLACE_BASE && zoneId < ZONE_ENTRY_BASE)
	{
		app->dropTargetPlace = zoneId - ZONE_PLACE_BASE;
	}
	else if (zoneId >= ZONE_ENTRY_BASE && zoneId < ZONE_LIST_BG)
	{
		app->dropTargetRow = zoneId - ZONE_ENTRY_BASE;
	}
	else if (zoneId == ZONE_LIST_BG)
	{
		app->dropTargetListBg = true;
	}
}

static bool executeFileDrop(
	FmApp *app,
	const HandlerPayload *payload,
	const char *dstDir,
	HandlerDropAction action
)
{
	if (payload == NULL || payload->kind != HANDLER_PAYLOAD_FILES || dstDir == NULL || dstDir[0] == '\0')
	{
		return false;
	}
	bool moveOp = (action == HANDLER_ACTION_MOVE);
	int done = 0;
	int failed = 0;
	for (int i = 0; i < payload->pathCount; i++)
	{
		const char *src = payload->paths[i];
		if (src == NULL || src[0] == '\0')
		{
			continue;
		}
		if (strcmp(src, dstDir) == 0 || isSameOrDescendant(src, dstDir))
		{
			failed++;
			continue;
		}
		if (moveOp && isSameParentDir(src, dstDir))
		{
			continue;
		}
		if (fmCopyOrMovePath(src, dstDir, moveOp))
		{
			done++;
		}
		else
		{
			failed++;
		}
	}

	if (done > 0)
	{
		fmModelRefresh(&app->model);
		fmUpdatePreview(app);
	}
	char msg[192];
	if (failed > 0 && done > 0)
	{
		snprintf(msg, sizeof(msg), corbanI18nGetCurrent(moveOp ? "Moved %d item(s), %d failed." : "Copied %d item(s), %d failed."), done, failed);
		fmSetStatus(app, msg, true);
	}
	else if (failed > 0)
	{
		snprintf(msg, sizeof(msg), corbanI18nGetCurrent("Cannot drop item(s) here."));
		fmSetStatus(app, msg, true);
	}
	else if (done > 0)
	{
		snprintf(msg, sizeof(msg), corbanI18nGetCurrent(moveOp ? "Moved %d item(s)." : "Copied %d item(s)."), done);
		fmSetStatus(app, msg, false);
	}
	fmRequestRedraw(app);
	return done > 0;
}

typedef struct
{
	VeilState *state;
	FmApp *app;
} FmXdndCtx;

static HandlerDropAction onXdndHover(
	void *userData,
	int localX,
	int localY,
	HandlerDropAction requestedAction,
	HandlerPayloadKind kind
)
{
	FmXdndCtx *ctx = (FmXdndCtx *)userData;
	if (ctx == NULL || ctx->app == NULL || kind != HANDLER_PAYLOAD_FILES)
	{
		return HANDLER_ACTION_NONE;
	}
	double s = (ctx->state && ctx->state->uiScale > 0.1) ? ctx->state->uiScale : 1.0;
	double lx = (double)localX / s;
	double ly = (double)localY / s;
	FmLayout lay = fmComputeLayout(ctx->app);
	HandlerDropZone zones[MAX_DROP_ZONES];
	int zCount = buildDropZones(ctx->app, &lay, NULL, true, zones, MAX_DROP_ZONES);
	int hitId = -1;
	for (int i = 0; i < zCount; i++)
	{
		const HandlerDropZone *z = &zones[i];
		if (z->enabled && lx >= z->x && lx <= z->x + z->w && ly >= z->y && ly <= z->y + z->h)
		{
			hitId = z->id;
			break;
		}
	}
	applyDropHighlight(ctx->app, hitId);
	fmRequestRedraw(ctx->app);
	if (hitId < 0)
	{
		return HANDLER_ACTION_NONE;
	}
	return requestedAction != HANDLER_ACTION_NONE ? requestedAction : HANDLER_ACTION_COPY;
}

static void onXdndLeave(void *userData)
{
	FmXdndCtx *ctx = (FmXdndCtx *)userData;
	if (ctx == NULL || ctx->app == NULL)
	{
		return;
	}
	applyDropHighlight(ctx->app, -1);
	fmRequestRedraw(ctx->app);
}

static bool onXdndDrop(
	void *userData,
	int localX,
	int localY,
	HandlerDropAction action,
	const HandlerPayload *payload
)
{
	FmXdndCtx *ctx = (FmXdndCtx *)userData;
	if (ctx == NULL || ctx->app == NULL)
	{
		return false;
	}
	double s = (ctx->state && ctx->state->uiScale > 0.1) ? ctx->state->uiScale : 1.0;
	double lx = (double)localX / s;
	double ly = (double)localY / s;
	FmLayout lay = fmComputeLayout(ctx->app);
	HandlerDropZone zones[MAX_DROP_ZONES];
	int zCount = buildDropZones(ctx->app, &lay, payload, true, zones, MAX_DROP_ZONES);
	int hitId = -1;
	for (int i = 0; i < zCount; i++)
	{
		const HandlerDropZone *z = &zones[i];
		if (z->enabled && lx >= z->x && lx <= z->x + z->w && ly >= z->y && ly <= z->y + z->h)
		{
			hitId = z->id;
			break;
		}
	}
	applyDropHighlight(ctx->app, -1);
	const char *dstDir = resolveZoneTargetDir(ctx->app, hitId);
	return executeFileDrop(ctx->app, payload, dstDir, action);
}

void fmDragInit(VeilState *state, FmApp *app)
{
	handlerSessionInit(&app->dragSession);
	handlerPreviewInit(&app->dragPreview, state->display, state->screen, state->argbVisual, 32, state->renderer);
	handlerXdndInit(&app->dragXdnd, state->display, app->win);
	app->dragDeferredSelectIdx = -1;
	app->dropTargetRow = -1;
	app->dropTargetPlace = -1;
	app->dropTargetListBg = false;
}

void fmDragDestroy(FmApp *app)
{
	handlerXdndDestroy(&app->dragXdnd);
	handlerPreviewDestroy(&app->dragPreview);
	handlerSessionDestroy(&app->dragSession);
}

void fmDragArmFromEntry(FmApp *app, double mx, double my, double rootX, double rootY, int visibleIdx)
{
	if (visibleIdx < 0 || visibleIdx >= app->model.visibleCount)
	{
		return;
	}
	int selCount = fmModelSelectedCount(&app->model);
	if (selCount <= 0)
	{
		return;
	}
	const char **paths = calloc((size_t)selCount, sizeof(const char *));
	if (paths == NULL)
	{
		return;
	}
	int n = 0;
	bool primaryIsDir = false;
	const FmEntry *clicked = &app->model.entries[app->model.visibleIndices[visibleIdx]];
	if (clicked->selected)
	{
		paths[n++] = clicked->fullPath;
		primaryIsDir = clicked->isDir;
	}
	for (int i = 0; i < app->model.entryCount && n < selCount; i++)
	{
		const FmEntry *e = &app->model.entries[i];
		if (!e->selected || e == clicked)
		{
			continue;
		}
		if (n == 0)
		{
			primaryIsDir = e->isDir;
		}
		paths[n++] = e->fullPath;
	}

	HandlerPayload payload;
	handlerPayloadInit(&payload);
	if (n > 0 && handlerPayloadSetFiles(&payload, paths, n, primaryIsDir, HANDLER_ACTION_COPY | HANDLER_ACTION_MOVE, HANDLER_ACTION_MOVE))
	{
		const VeilImage *thumb = (app->previewImg != NULL && clicked->fullPath[0] != '\0' && strcmp(app->previewPath, clicked->fullPath) == 0)
			? app->previewImg
			: NULL;
		handlerPreviewSetThumbnail(&app->dragPreview, thumb);
		handlerSessionArm(&app->dragSession, mx, my, rootX, rootY, &payload);
	}
	handlerPayloadDestroy(&payload);
	free(paths);
}

bool fmDragHandleMotion(VeilState *state, FmApp *app, const XMotionEvent *mev, double mx, double my)
{
	if (app->dragSession.phase != HANDLER_PHASE_ARMED && app->dragSession.phase != HANDLER_PHASE_DRAGGING)
	{
		return false;
	}
	bool shift = (mev->state & ShiftMask) != 0;
	bool ctrl = (mev->state & ControlMask) != 0;
	bool alt = (mev->state & Mod1Mask) != 0;
	FmLayout lay = fmComputeLayout(app);
	HandlerDropZone zones[MAX_DROP_ZONES];
	int zCount = buildDropZones(app, &lay, &app->dragSession.payload, false, zones, MAX_DROP_ZONES);
	bool justStarted = false;
	int prevRow = app->dropTargetRow;
	int prevPlace = app->dropTargetPlace;
	bool active = handlerSessionUpdatePointer(
		&app->dragSession,
		mx,
		my,
		(double)mev->x_root,
		(double)mev->y_root,
		shift,
		ctrl,
		alt,
		zones,
		zCount,
		&justStarted
	);
	if (justStarted)
	{
		app->dragDeferredSelectIdx = -1;
		handlerXdndSetIgnoreWindow(&app->dragXdnd, handlerPreviewWindow(&app->dragPreview));
		handlerXdndBeginSource(&app->dragXdnd, &app->dragSession.payload, mev->time);
	}
	if (active)
	{
		applyDropHighlight(app, app->dragSession.hoveredZoneId);
		if (app->dragSession.hoveredZoneId < 0)
		{
			bool accepted = false;
			HandlerDropAction extAct = HANDLER_ACTION_NONE;
			HandlerDropAction reqAct = shift ? HANDLER_ACTION_MOVE : HANDLER_ACTION_COPY;
			handlerXdndSetIgnoreWindow(&app->dragXdnd, handlerPreviewWindow(&app->dragPreview));
			handlerXdndUpdateSource(&app->dragXdnd, mev->x_root, mev->y_root, reqAct, mev->time, &accepted, &extAct);
			app->dragSession.externalTargetHover = true;
			app->dragSession.externalTargetAccepted = accepted;
			app->dragSession.externalTargetAction = extAct;
		}
		else
		{
			app->dragSession.externalTargetHover = false;
			app->dragSession.externalTargetAccepted = false;
			app->dragSession.externalTargetAction = HANDLER_ACTION_NONE;
		}
		if (app->dropTargetRow != prevRow || app->dropTargetPlace != prevPlace || justStarted)
		{
			fmRequestRedraw(app);
		}
	}
	return true;
}

bool fmDragHandleRelease(VeilState *state, FmApp *app, const XButtonEvent *bev)
{
	if (app->dragSession.phase == HANDLER_PHASE_IDLE)
	{
		app->dragDeferredSelectIdx = -1;
		return false;
	}
	if (app->dragSession.phase == HANDLER_PHASE_ARMED)
	{
		int deferred = app->dragDeferredSelectIdx;
		app->dragDeferredSelectIdx = -1;
		handlerSessionFinish(&app->dragSession, false, state->config.reducedMotion, NULL);
		if (deferred >= 0 && deferred < app->model.visibleCount)
		{
			fmModelSelectOnly(&app->model, deferred);
			fmUpdatePreview(app);
			fmRequestRedraw(app);
		}
		return true;
	}
	if (app->dragSession.phase == HANDLER_PHASE_DRAGGING)
	{
		int zoneId = -1;
		if (app->dragSession.hoveredZoneId >= 0)
		{
			HandlerPayload copy;
			handlerPayloadInit(&copy);
			handlerPayloadClone(&app->dragSession.payload, &copy);
			HandlerDropAction action = handlerSessionFinish(&app->dragSession, true, state->config.reducedMotion, &zoneId);
			handlerXdndCancelSource(&app->dragXdnd);
			applyDropHighlight(app, -1);
			const char *dstDir = resolveZoneTargetDir(app, zoneId);
			executeFileDrop(app, &copy, dstDir, action);
			handlerPayloadDestroy(&copy);
			handlerPreviewSync(&app->dragPreview, &app->dragSession, &state->tokens, state->uiScale);
		}
		else if (app->dragSession.externalTargetAccepted || app->dragXdnd.targetAccepted)
		{
			handlerXdndDropSource(&app->dragXdnd, bev->time);
			handlerSessionCancel(&app->dragSession, true);
			applyDropHighlight(app, -1);
			handlerPreviewSync(&app->dragPreview, &app->dragSession, &state->tokens, state->uiScale);
		}
		else
		{
			handlerXdndCancelSource(&app->dragXdnd);
			handlerSessionFinish(&app->dragSession, false, state->config.reducedMotion, NULL);
			applyDropHighlight(app, -1);
			handlerPreviewSync(&app->dragPreview, &app->dragSession, &state->tokens, state->uiScale);
		}
		fmRequestRedraw(app);
		return true;
	}
	return false;
}

bool fmDragHandleEvent(VeilState *state, FmApp *app, const XEvent *ev)
{
	FmXdndCtx ctx;
	ctx.state = state;
	ctx.app = app;
	HandlerXdndCallbacks cbs;
	cbs.onTargetHover = onXdndHover;
	cbs.onTargetLeave = onXdndLeave;
	cbs.onTargetDrop = onXdndDrop;
	bool handled = handlerXdndHandleEvent(&app->dragXdnd, ev, &cbs, &ctx);
	if (handled && app->dragSession.phase == HANDLER_PHASE_DRAGGING && app->dragSession.hoveredZoneId < 0)
	{
		app->dragSession.externalTargetAccepted = app->dragXdnd.targetAccepted;
		app->dragSession.externalTargetAction = app->dragXdnd.targetAction;
		handlerPreviewSync(&app->dragPreview, &app->dragSession, &state->tokens, state->uiScale);
	}
	return handled;
}

bool fmDragUpdate(VeilState *state, FmApp *app, double dt)
{
	if (app->dragSession.phase != HANDLER_PHASE_DRAGGING && app->dragSession.phase != HANDLER_PHASE_RETURNING)
	{
		return false;
	}
	bool active = handlerSessionStep(&app->dragSession, dt, state->config.reducedMotion);
	handlerPreviewSync(&app->dragPreview, &app->dragSession, &state->tokens, state->uiScale);
	return active;
}

void fmDragCancel(VeilState *state, FmApp *app)
{
	handlerXdndCancelSource(&app->dragXdnd);
	handlerSessionCancel(&app->dragSession, state->config.reducedMotion);
	handlerPreviewSetThumbnail(&app->dragPreview, NULL);
	applyDropHighlight(app, -1);
	app->dragDeferredSelectIdx = -1;
	handlerPreviewSync(&app->dragPreview, &app->dragSession, &state->tokens, state->uiScale);
	fmRequestRedraw(app);
}
