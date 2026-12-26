#include "fileManagerInternal.h"
#include "utils/veilExec.h"

#include <stdio.h>
#include <string.h>

void fmSetStatus(FmApp *app, const char *msg, bool isError)
{
	if (msg == NULL)
	{
		app->statusMessage[0] = '\0';
		app->statusIsError = false;
		return;
	}
	snprintf(app->statusMessage, sizeof(app->statusMessage), "%s", msg);
	app->statusIsError = isError;
}

void fmUpdatePreview(FmApp *app)
{
	if (app == NULL)
	{
		return;
	}
	const char *targetPath = "";
	const FmEntry *focused = fmModelFocusedEntry(&app->model);
	if (focused != NULL && !focused->isDir && fmIsImageFile(focused->name) && focused->sizeBytes <= 20971520ULL)
	{
		targetPath = focused->fullPath;
	}
	if (strcmp(app->previewPath, targetPath) == 0)
	{
		return;
	}
	if (app->previewImg != NULL)
	{
		handlerPreviewSetThumbnail(&app->dragPreview, NULL);
		veilImageDestroy(app->previewImg);
		app->previewImg = NULL;
	}
	snprintf(app->previewPath, sizeof(app->previewPath), "%s", targetPath);
	if (targetPath[0] != '\0')
	{
		app->previewImg = veilImageLoadFile(targetPath);
	}
}

void fmOpenFocusedOrEntry(VeilState *state, FmApp *app, int visibleIdx)
{
	if (visibleIdx < 0 || visibleIdx >= app->model.visibleCount)
	{
		return;
	}
	const FmEntry *e = &app->model.entries[app->model.visibleIndices[visibleIdx]];
	if (e->isDir)
	{
		char nextDir[FM_PATH_MAX];
		snprintf(nextDir, sizeof(nextDir), "%s", e->fullPath);
		fmNavigateToDir(state, app, nextDir, true);
		return;
	}
	char pathCopy[FM_PATH_MAX];
	snprintf(pathCopy, sizeof(pathCopy), "%s", e->fullPath);
	char *const argv[3] = { "xdg-open", pathCopy, NULL };
	veilExecSpawnArgv(argv);
}

void fmStartPrompt(VeilState *state, FmApp *app, FmPromptKind kind)
{
	if (kind == FM_PROMPT_RENAME)
	{
		if (fmModelSelectedCount(&app->model) != 1)
		{
			return;
		}
		const FmEntry *focused = fmModelFocusedEntry(&app->model);
		if (focused == NULL)
		{
			return;
		}
		snprintf(app->promptTargetPath, sizeof(app->promptTargetPath), "%s", focused->fullPath);
		veilInputSetText(&app->promptInput, focused->name);
		snprintf(app->promptInput.placeholder, sizeof(app->promptInput.placeholder), "%s", corbanI18nGetCurrent("New name..."));
	}
	else if (kind == FM_PROMPT_MKDIR)
	{
		app->promptTargetPath[0] = '\0';
		veilInputSetText(&app->promptInput, "");
		snprintf(app->promptInput.placeholder, sizeof(app->promptInput.placeholder), "%s", corbanI18nGetCurrent("New folder name..."));
	}
	else if (kind == FM_PROMPT_DELETE)
	{
		if (fmModelSelectedCount(&app->model) == 0)
		{
			return;
		}
		app->promptTargetPath[0] = '\0';
		app->deleteFocusBtn = 0;
	}
	app->promptKind = kind;
	app->focus = FM_FOCUS_PROMPT;
	fmSyncInputs(state, app);
	fmRequestRedraw(app);
}

void fmCancelPrompt(VeilState *state, FmApp *app)
{
	app->promptKind = FM_PROMPT_NONE;
	app->promptTargetPath[0] = '\0';
	app->focus = FM_FOCUS_LIST;
	fmSyncInputs(state, app);
	fmRequestRedraw(app);
}

void fmConfirmPrompt(VeilState *state, FmApp *app)
{
	if (app->promptKind == FM_PROMPT_MKDIR)
	{
		char created[FM_PATH_MAX];
		if (!fmCreateDir(app->model.currentDir, app->promptInput.text, created, sizeof(created)))
		{
			fmSetStatus(app, corbanI18nGetCurrent("Could not create folder."), true);
			fmRequestRedraw(app);
			return;
		}
		fmSetStatus(app, NULL, false);
		fmModelRefresh(&app->model);
	}
	else if (app->promptKind == FM_PROMPT_RENAME)
	{
		char renamed[FM_PATH_MAX];
		if (!fmRenameEntry(app->promptTargetPath, app->promptInput.text, renamed, sizeof(renamed)))
		{
			fmSetStatus(app, corbanI18nGetCurrent("Could not rename item."), true);
			fmRequestRedraw(app);
			return;
		}
		fmSetStatus(app, NULL, false);
		fmModelRefresh(&app->model);
	}
	else if (app->promptKind == FM_PROMPT_DELETE)
	{
		int failed = 0;
		for (int v = 0; v < app->model.visibleCount; v++)
		{
			const FmEntry *e = &app->model.entries[app->model.visibleIndices[v]];
			if (e->selected && !fmDeletePath(e->fullPath))
			{
				failed++;
			}
		}
		fmModelRefresh(&app->model);
		fmUpdatePreview(app);
		if (failed > 0)
		{
			fmSetStatus(app, corbanI18nGetCurrent("Some items could not be deleted."), true);
		}
		else
		{
			fmSetStatus(app, NULL, false);
		}
	}
	fmCancelPrompt(state, app);
}
