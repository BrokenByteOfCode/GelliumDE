#define _POSIX_C_SOURCE 200809L

#include "fileManagerInternal.h"
#include "ui/x11/veilUiInputX11.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

typedef enum
{
	FM_CTX_OPEN = 1,
	FM_CTX_RENAME,
	FM_CTX_COPY,
	FM_CTX_CUT,
	FM_CTX_PASTE_INTO,
	FM_CTX_COPY_PATH,
	FM_CTX_DELETE,
	FM_CTX_NEW_FOLDER,
	FM_CTX_PASTE,
	FM_CTX_TOGGLE_HIDDEN,
	FM_CTX_REFRESH,
	FM_CTX_OPEN_TERMINAL
} FmContextAction;

static bool resolveExecutableInPath(const char *cmd, char *outPath, size_t outSize)
{
	if (cmd == NULL || cmd[0] == '\0' || outPath == NULL || outSize == 0)
	{
		return false;
	}
	if (strchr(cmd, '/') != NULL)
	{
		if (access(cmd, X_OK) == 0)
		{
			snprintf(outPath, outSize, "%s", cmd);
			return true;
		}
		return false;
	}
	const char *pathEnv = getenv("PATH");
	if (pathEnv == NULL || pathEnv[0] == '\0')
	{
		return false;
	}
	const char *seg = pathEnv;
	while (*seg != '\0')
	{
		const char *colon = strchr(seg, ':');
		size_t segLen = colon != NULL ? (size_t)(colon - seg) : strlen(seg);
		if (segLen > 0 && segLen + 1 + strlen(cmd) + 1 <= outSize)
		{
			memcpy(outPath, seg, segLen);
			outPath[segLen] = '/';
			snprintf(outPath + segLen + 1, outSize - segLen - 1, "%s", cmd);
			if (access(outPath, X_OK) == 0)
			{
				return true;
			}
		}
		if (colon == NULL)
		{
			break;
		}
		seg = colon + 1;
	}
	return false;
}

static bool findTerminalExecutable(char *outPath, size_t outSize)
{
	const char *envTerm = getenv("TERMINAL");
	if (resolveExecutableInPath(envTerm, outPath, outSize))
	{
		return true;
	}
	static const char *const candidates[] = {
		"alacritty",
		"kitty",
		"foot",
		"wezterm",
		"ghostty",
		"gnome-terminal",
		"konsole",
		"xfce4-terminal",
		"xterm"
	};
	for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++)
	{
		if (resolveExecutableInPath(candidates[i], outPath, outSize))
		{
			return true;
		}
	}
	return false;
}

static void closeInheritedFds(void)
{
	long maxFd = sysconf(_SC_OPEN_MAX);
	if (maxFd < 0 || maxFd > 1024)
	{
		maxFd = 1024;
	}
	for (int fd = 3; fd < (int)maxFd; fd++)
	{
		close(fd);
	}
}

bool fmOpenTerminalInDir(const char *dirPath)
{
	if (dirPath == NULL || dirPath[0] == '\0')
	{
		return false;
	}
	struct stat st;
	if (stat(dirPath, &st) != 0 || !S_ISDIR(st.st_mode))
	{
		return false;
	}
	char termPath[FM_PATH_MAX];
	if (!findTerminalExecutable(termPath, sizeof(termPath)))
	{
		return false;
	}

	pid_t pid = fork();
	if (pid < 0)
	{
		return false;
	}
	if (pid == 0)
	{
		setsid();
		pid_t grandchild = fork();
		if (grandchild == 0)
		{
			closeInheritedFds();
			int devnull = open("/dev/null", O_RDWR);
			if (devnull >= 0)
			{
				dup2(devnull, STDIN_FILENO);
				if (devnull > 2)
				{
					close(devnull);
				}
			}
			if (chdir(dirPath) != 0)
			{
				_exit(127);
			}
			char *const argv[2] = { termPath, NULL };
			execvp(termPath, argv);
			_exit(127);
		}
		_exit(0);
	}
	waitpid(pid, NULL, 0);
	return true;
}

void fmOpenContextMenuAt(VeilState *state, FmApp *app, double mx, double my, bool fromKeyboard)
{
	FmLayout lay = fmComputeLayout(app);
	int idx = -1;
	double anchorX = mx;
	double anchorY = my;

	if (fromKeyboard)
	{
		idx = app->model.focusedVisibleIndex;
		if (idx >= 0 && idx < app->model.visibleCount)
		{
			if (app->model.viewMode == FM_VIEW_GRID)
			{
				int row = idx / lay.gridCols;
				int col = idx % lay.gridCols;
				anchorX = lay.listRect.x + 10.0 + (double)col * (lay.gridCellW + FM_GRID_GAP) + lay.gridCellW * 0.5;
				anchorY = lay.listRect.y + 8.0 + (double)row * (FM_GRID_H + FM_GRID_GAP) - app->scroll.position + FM_GRID_H * 0.5;
			}
			else
			{
				anchorX = lay.listRect.x + 120.0;
				anchorY = lay.listRect.y + 2.0 + (double)idx * FM_ROW_H - app->scroll.position + FM_ROW_H * 0.8;
			}
		}
		else
		{
			anchorX = lay.listRect.x + 24.0;
			anchorY = lay.listRect.y + 24.0;
		}
	}
	else
	{
		if (!veilUiRectContains(lay.listRect, mx, my))
		{
			return;
		}
		idx = fmHitTestEntry(app, &lay, mx, my);
	}

	app->focus = FM_FOCUS_LIST;
	fmSyncInputs(state, app);
	veilUiMenuClear(&app->contextMenu);

	bool hasClip = app->model.clipboardOp != FM_CLIP_NONE && app->model.clipboardCount > 0;

	if (idx >= 0 && idx < app->model.visibleCount)
	{
		const FmEntry *clicked = &app->model.entries[app->model.visibleIndices[idx]];
		if (!clicked->selected)
		{
			fmModelSelectOnly(&app->model, idx);
			fmUpdatePreview(app);
		}
		else
		{
			app->model.focusedVisibleIndex = idx;
		}

		const FmEntry *target = &app->model.entries[app->model.visibleIndices[idx]];
		snprintf(app->contextTargetPath, sizeof(app->contextTargetPath), "%s", target->fullPath);
		app->contextTargetIsDir = target->isDir;
		int selCount = fmModelSelectedCount(&app->model);

		veilUiMenuAddItemWithIcon(&app->contextMenu, FM_CTX_OPEN, "Open", "Enter", target->isDir ? VEIL_ICON_FOLDER : VEIL_ICON_ARROW_RIGHT, true, true, false, VEIL_MENU_STYLE_DEFAULT);
		veilUiMenuAddSeparator(&app->contextMenu);
		veilUiMenuAddItemWithIcon(&app->contextMenu, FM_CTX_RENAME, "Rename", "F2", VEIL_ICON_EDIT, true, selCount == 1, false, VEIL_MENU_STYLE_DEFAULT);
		veilUiMenuAddItemWithIcon(&app->contextMenu, FM_CTX_COPY, "Copy", "Ctrl+C", VEIL_ICON_COPY, true, selCount > 0, false, VEIL_MENU_STYLE_DEFAULT);
		veilUiMenuAddItemWithIcon(&app->contextMenu, FM_CTX_CUT, "Cut", "Ctrl+X", VEIL_ICON_CUT, true, selCount > 0, false, VEIL_MENU_STYLE_DEFAULT);
		if (selCount == 1 && target->isDir)
		{
			veilUiMenuAddItemWithIcon(&app->contextMenu, FM_CTX_PASTE_INTO, "Paste into Folder", NULL, VEIL_ICON_PASTE, true, hasClip, false, VEIL_MENU_STYLE_DEFAULT);
		}
		veilUiMenuAddItemWithIcon(&app->contextMenu, FM_CTX_COPY_PATH, "Copy Path", NULL, VEIL_ICON_COPY, true, selCount == 1, false, VEIL_MENU_STYLE_DEFAULT);
		veilUiMenuAddSeparator(&app->contextMenu);
		veilUiMenuAddItemWithIcon(&app->contextMenu, FM_CTX_DELETE, "Delete", "Del", VEIL_ICON_TRASH, true, selCount > 0, false, VEIL_MENU_STYLE_DANGER);
	}
	else
	{
		fmModelClearSelection(&app->model);
		fmUpdatePreview(app);
		snprintf(app->contextTargetPath, sizeof(app->contextTargetPath), "%s", app->model.currentDir);
		app->contextTargetIsDir = true;

		veilUiMenuAddItemWithIcon(&app->contextMenu, FM_CTX_NEW_FOLDER, "New Folder", "Ctrl+N", VEIL_ICON_PLUS, true, true, false, VEIL_MENU_STYLE_DEFAULT);
		veilUiMenuAddItemWithIcon(&app->contextMenu, FM_CTX_PASTE, "Paste", "Ctrl+V", VEIL_ICON_PASTE, true, hasClip, false, VEIL_MENU_STYLE_DEFAULT);
		veilUiMenuAddSeparator(&app->contextMenu);
		veilUiMenuAddItemWithIcon(&app->contextMenu, FM_CTX_TOGGLE_HIDDEN, "Toggle Hidden Files", "Ctrl+H", VEIL_ICON_EYE, true, true, app->model.showHidden, VEIL_MENU_STYLE_DEFAULT);
		veilUiMenuAddItemWithIcon(&app->contextMenu, FM_CTX_REFRESH, "Refresh", "F5", VEIL_ICON_REFRESH, true, true, false, VEIL_MENU_STYLE_DEFAULT);
		veilUiMenuAddSeparator(&app->contextMenu);
		veilUiMenuAddItemWithIcon(&app->contextMenu, FM_CTX_OPEN_TERMINAL, "Open Terminal Here", NULL, VEIL_ICON_TERMINAL, true, true, false, VEIL_MENU_STYLE_DEFAULT);
	}

	veilUiMenuOpen(&app->contextMenu, NULL, &state->tokens, anchorX, anchorY, (double)app->winW, (double)app->winH, state->config.reducedMotion);
	fmRender(state, app);
}

void fmExecuteContextMenuAction(VeilState *state, FmApp *app, int actionId, Time evTime)
{
	switch ((FmContextAction)actionId)
	{
		case FM_CTX_OPEN:
			if (app->model.focusedVisibleIndex >= 0 && app->model.focusedVisibleIndex < app->model.visibleCount)
			{
				fmOpenFocusedOrEntry(state, app, app->model.focusedVisibleIndex);
			}
			break;
		case FM_CTX_RENAME:
			fmStartPrompt(state, app, FM_PROMPT_RENAME);
			break;
		case FM_CTX_COPY:
			fmClipboardSetFromSelection(&app->model, FM_CLIP_COPY);
			fmSetStatus(app, corbanI18nGetCurrent("Copied to clipboard."), false);
			fmRender(state, app);
			break;
		case FM_CTX_CUT:
			fmClipboardSetFromSelection(&app->model, FM_CLIP_CUT);
			fmSetStatus(app, corbanI18nGetCurrent("Cut to clipboard."), false);
			fmRender(state, app);
			break;
		case FM_CTX_PASTE_INTO:
		{
			int failed = 0;
			int pasted = fmClipboardPasteToDir(&app->model, app->contextTargetPath, &failed);
			if (failed > 0)
			{
				fmSetStatus(app, corbanI18nGetCurrent("Some items could not be pasted."), true);
			}
			else if (pasted > 0)
			{
				fmSetStatus(app, corbanI18nGetCurrent("Pasted items."), false);
			}
			fmRender(state, app);
			break;
		}
		case FM_CTX_COPY_PATH:
			veilInputX11SetClipboard(state->display, app->win, app->contextTargetPath, evTime);
			fmSetStatus(app, corbanI18nGetCurrent("Copied path to clipboard."), false);
			fmRender(state, app);
			break;
		case FM_CTX_DELETE:
			fmStartPrompt(state, app, FM_PROMPT_DELETE);
			break;
		case FM_CTX_NEW_FOLDER:
			fmStartPrompt(state, app, FM_PROMPT_MKDIR);
			break;
		case FM_CTX_PASTE:
		{
			int failed = 0;
			int pasted = fmClipboardPaste(&app->model, &failed);
			if (failed > 0)
			{
				fmSetStatus(app, corbanI18nGetCurrent("Some items could not be pasted."), true);
			}
			else if (pasted > 0)
			{
				fmSetStatus(app, corbanI18nGetCurrent("Pasted items."), false);
			}
			fmRender(state, app);
			break;
		}
		case FM_CTX_TOGGLE_HIDDEN:
			app->model.showHidden = !app->model.showHidden;
			fmModelApplyFilterAndSort(&app->model);
			fmUpdatePreview(app);
			fmRender(state, app);
			break;
		case FM_CTX_REFRESH:
			fmModelRefresh(&app->model);
			fmUpdatePreview(app);
			fmSetStatus(app, corbanI18nGetCurrent("Folder refreshed."), false);
			fmRender(state, app);
			break;
		case FM_CTX_OPEN_TERMINAL:
			if (!fmOpenTerminalInDir(app->model.currentDir))
			{
				fmSetStatus(app, corbanI18nGetCurrent("No terminal emulator found."), true);
				fmRender(state, app);
			}
			break;
	}
}
