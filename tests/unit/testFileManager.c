#define _POSIX_C_SOURCE 200809L

#include "canOpenerCore.h"
#include "fileManagerAutocomplete.h"
#include "fileManagerCore.h"
#include "fileManagerInfo.h"
#include "state/veilPlaces.h"
#include "ui/veilUiFileBrowser.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void createTestFile(const char *path, const char *content)
{
	FILE *f = fopen(path, "w");
	assert(f != NULL);
	fputs(content, f);
	fclose(f);
}

int main(void)
{
	char tmpl[] = "/tmp/fm_test_XXXXXX";
	char *root = mkdtemp(tmpl);
	assert(root != NULL);

	char xdgTmpl[] = "/tmp/fm_xdg_XXXXXX";
	char *xdgDir = mkdtemp(xdgTmpl);
	assert(xdgDir != NULL);
	setenv("XDG_CONFIG_HOME", xdgDir, 1);

	char dirAlpha[512];
	char dirAlphaTwo[512];
	char dirBeta[512];
	char fileNote[512];
	char fileHidden[512];
	snprintf(dirAlpha, sizeof(dirAlpha), "%s/alpha_dir", root);
	snprintf(dirAlphaTwo, sizeof(dirAlphaTwo), "%s/alpha_two", root);
	snprintf(dirBeta, sizeof(dirBeta), "%s/beta_dir", root);
	snprintf(fileNote, sizeof(fileNote), "%s/notes.txt", root);
	snprintf(fileHidden, sizeof(fileHidden), "%s/.hidden", root);

	assert(mkdir(dirAlpha, 0755) == 0);
	assert(mkdir(dirAlphaTwo, 0755) == 0);
	assert(mkdir(dirBeta, 0755) == 0);
	createTestFile(fileNote, "hello world");
	createTestFile(fileHidden, "secret");

	FmModel fm;
	fmModelInit(&fm);
	assert(fmModelLoadDir(&fm, root, true));
	assert(fm.visibleCount == 4);

	bool added = false;
	assert(fmModelToggleFavourite(&fm, dirAlpha, &added));
	assert(added);
	assert(fmModelIsFavourite(&fm, dirAlpha));

	CanOpenerModel co;
	canOpenerModelInit(&co, CAN_OPENER_MODE_OPEN);
	assert(canOpenerModelIsFavourite(&co, dirAlpha));
	assert(canOpenerModelToggleFavourite(&co, dirAlpha));
	assert(!canOpenerModelIsFavourite(&co, dirAlpha));
	fmModelReloadPlaces(&fm);
	assert(!fmModelIsFavourite(&fm, dirAlpha));
	canOpenerModelDestroy(&co);

	snprintf(fm.filterQuery, sizeof(fm.filterQuery), "alpha");
	fmModelApplyFilterAndSort(&fm);
	assert(fm.visibleCount == 2);
	fm.filterQuery[0] = '\0';
	fmModelApplyFilterAndSort(&fm);
	assert(fm.visibleCount == 4);

	assert(fmModelLoadDir(&fm, dirAlpha, true));
	assert(fmModelCanGoBack(&fm));
	assert(fmModelGoBack(&fm));
	assert(strcmp(fm.currentDir, root) == 0);
	assert(fmModelCanGoForward(&fm));
	assert(fmModelGoForward(&fm));
	assert(strcmp(fm.currentDir, dirAlpha) == 0);
	assert(fmModelGoParent(&fm));
	assert(strcmp(fm.currentDir, root) == 0);

	char createdDir[FM_PATH_MAX];
	assert(fmCreateDir(root, "gamma_dir", createdDir, sizeof(createdDir)));
	char renamedDir[FM_PATH_MAX];
	assert(fmRenameEntry(createdDir, "gamma_renamed", renamedDir, sizeof(renamedDir)));
	assert(fmCopyOrMovePath(fileNote, renamedDir, false));
	assert(!fmCopyOrMovePath(renamedDir, renamedDir, false));

	assert(!fmValidateName(""));
	assert(!fmValidateName("."));
	assert(!fmValidateName(".."));
	assert(!fmValidateName("a/b"));
	assert(fmValidateName("valid_name.txt"));

	char perms[16];
	fmFormatPermissions(0100644, false, false, perms, sizeof(perms));
	assert(perms[0] == '-');
	char dateBuf[32];
	fmFormatDate(1700000000, dateBuf, sizeof(dateBuf));
	assert(dateBuf[0] != '\0');
	assert(fmIsImageFile("photo.png"));
	assert(!fmIsImageFile("notes.txt"));
	assert(veilUiDetectFileKind("docs", true, 0040755) == VEIL_FILE_KIND_DIR);
	assert(veilUiDetectFileKind("photo.webp", false, 0100644) == VEIL_FILE_KIND_IMAGE);
	assert(veilUiDetectFileKind("song.flac", false, 0100644) == VEIL_FILE_KIND_AUDIO);
	assert(veilUiDetectFileKind("clip.mkv", false, 0100644) == VEIL_FILE_KIND_VIDEO);
	assert(veilUiDetectFileKind("pack.tar.gz", false, 0100644) == VEIL_FILE_KIND_ARCHIVE);
	assert(veilUiDetectFileKind("main.c", false, 0100644) == VEIL_FILE_KIND_CODE);
	assert(veilUiDetectFileKind("manual.pdf", false, 0100644) == VEIL_FILE_KIND_PDF);
	assert(veilUiDetectFileKind("readme.md", false, 0100644) == VEIL_FILE_KIND_TEXT);
	assert(veilUiDetectFileKind("tool", false, 0100755) == VEIL_FILE_KIND_EXEC);
	assert(veilUiDetectFileKind("unknown.xyz", false, 0100644) == VEIL_FILE_KIND_GENERIC);

	fmModelSelectOnly(&fm, 0);
	fmModelToggleSelect(&fm, 2, true, false);
	assert(fmModelSelectedCount(&fm) == 3);
	fmClipboardSetFromSelection(&fm, FM_CLIP_COPY);
	assert(fm.clipboardCount == 3);

	char copiedFile[FM_PATH_MAX + 32];
	snprintf(copiedFile, sizeof(copiedFile), "%s/notes.txt", renamedDir);
	struct stat st;
	assert(stat(copiedFile, &st) == 0);

	char pasteSubDir[FM_PATH_MAX];
	assert(fmCreateDir(root, "paste_target", pasteSubDir, sizeof(pasteSubDir)));
	fmModelRefresh(&fm);
	int noteVisIdx = -1;
	for (int v = 0; v < fm.visibleCount; v++)
	{
		if (strcmp(fm.entries[fm.visibleIndices[v]].name, "notes.txt") == 0)
		{
			noteVisIdx = v;
			break;
		}
	}
	assert(noteVisIdx >= 0);
	fmModelSelectOnly(&fm, noteVisIdx);
	fmClipboardSetFromSelection(&fm, FM_CLIP_CUT);
	assert(fmIsPathInClipboardCut(&fm, fileNote));
	assert(!fmIsPathInClipboardCut(&fm, dirAlpha));
	int pasteFailed = 0;
	int pasteDone = fmClipboardPasteToDir(&fm, pasteSubDir, &pasteFailed);
	assert(pasteDone == 1 && pasteFailed == 0);
	assert(fm.clipboardOp == FM_CLIP_NONE && fm.clipboardCount == 0);
	char movedFile[FM_PATH_MAX + 32];
	snprintf(movedFile, sizeof(movedFile), "%s/notes.txt", pasteSubDir);
	assert(stat(movedFile, &st) == 0);
	assert(stat(fileNote, &st) != 0);
	assert(fmCopyOrMovePath(movedFile, root, true));
	assert(fmDeletePath(pasteSubDir));

	FmAutocomplete ac;
	fmAutocompleteInit(&ac);
	char query[FM_PATH_MAX];
	snprintf(query, sizeof(query), "%s/al", root);
	fmAutocompleteUpdate(&ac, query, false);
	assert(ac.open);
	assert(ac.count == 2);
	char common[FM_PATH_MAX];
	assert(fmAutocompleteApplyCommon(&ac, query, common, sizeof(common)));
	assert(strstr(common, "/alpha_") != NULL);

	snprintf(query, sizeof(query), "%s/.hi", root);
	fmAutocompleteUpdate(&ac, query, false);
	assert(ac.open && ac.count == 1);

	snprintf(query, sizeof(query), "%s/al", root);
	fmAutocompleteUpdate(&ac, query, false);
	assert(ac.selectedIndex == -1);
	fmAutocompleteMoveSelection(&ac, 1);
	fmAutocompleteMoveSelection(&ac, 1);
	char selected[FM_PATH_MAX];
	bool isDir = false;
	assert(fmAutocompleteApplySelection(&ac, selected, sizeof(selected), &isDir));
	assert(isDir);
	assert(strstr(selected, "alpha_two/") != NULL);

	assert(fmDeletePath(renamedDir));
	assert(fmDeletePath(fileHidden));
	assert(fmDeletePath(fileNote));
	assert(fmDeletePath(dirBeta));
	assert(fmDeletePath(dirAlphaTwo));
	assert(fmDeletePath(dirAlpha));
	fmModelDestroy(&fm);

	char placesConf[1024];
	snprintf(placesConf, sizeof(placesConf), "%s/gellium/places.conf", xdgDir);
	unlink(placesConf);
	char gelliumDir[1024];
	snprintf(gelliumDir, sizeof(gelliumDir), "%s/gellium", xdgDir);
	rmdir(gelliumDir);
	rmdir(xdgDir);
	rmdir(root);

	char exact[48];
	fmInfoFormatExactBytes(0, exact, sizeof(exact));
	assert(strcmp(exact, "0 B") == 0);
	fmInfoFormatExactBytes(1234567, exact, sizeof(exact));
	assert(strcmp(exact, "1,234,567 B") == 0);

	char infoTmp[] = "/tmp/gellium-fm-info-XXXXXX";
	char *infoRoot = mkdtemp(infoTmp);
	assert(infoRoot != NULL);
	char subDir[512];
	char f1[512];
	char f2[1024];
	char linkPath[512];
	snprintf(subDir, sizeof(subDir), "%s/sub", infoRoot);
	snprintf(f1, sizeof(f1), "%s/a.bin", infoRoot);
	snprintf(f2, sizeof(f2), "%s/b.bin", subDir);
	snprintf(linkPath, sizeof(linkPath), "%s/link_a", infoRoot);
	mkdir(subDir, 0755);
	FILE *fp1 = fopen(f1, "wb");
	assert(fp1 != NULL);
	fwrite("12345", 1, 5, fp1);
	fclose(fp1);
	FILE *fp2 = fopen(f2, "wb");
	assert(fp2 != NULL);
	fwrite("1234567", 1, 7, fp2);
	fclose(fp2);
	assert(symlink(f1, linkPath) == 0);

	FmItemInfo single;
	assert(fmInfoInspectSingle(f1, &single));
	assert(!single.isDir && single.totalBytes == 5);

	FmItemInfo linkInfo;
	assert(fmInfoInspectSingle(linkPath, &linkInfo));
	assert(linkInfo.isSymlink && strcmp(linkInfo.linkTarget, f1) == 0);

	const char *scanPaths[1] = { infoRoot };
	uint64_t bytes = 0, files = 0, dirs = 0, unreadable = 0;
	assert(fmInfoScanPathsSync(scanPaths, 1, NULL, &bytes, &files, &dirs, &unreadable));
	uint64_t expectedBytes = 12ULL + (uint64_t)strlen(f1);
	assert(bytes == expectedBytes && files == 3 && dirs == 1 && unreadable == 0);

	FmInfoScanSession sess;
	fmInfoSessionInit(&sess);
	fmInfoSessionStart(&sess, scanPaths, 1);
	FmItemInfo snap;
	memset(&snap, 0, sizeof(snap));
	for (int t = 0; t < 200; t++)
	{
		fmInfoSessionPoll(&sess, &snap);
		if (snap.scanComplete)
		{
			break;
		}
		struct timespec ts = { 0, 5000000L };
		nanosleep(&ts, NULL);
	}
	fmInfoSessionStop(&sess);
	assert(snap.scanComplete && snap.totalBytes == expectedBytes && snap.fileCount == 3 && snap.dirCount == 1);

	char permErr[128];
	assert(fmInfoApplyPermissions(f1, 0644u, permErr, sizeof(permErr)));
	FmItemInfo permInfo;
	assert(fmInfoInspectSingle(f1, &permInfo));
	assert((permInfo.mode & 0777u) == 0644u);
	assert(strstr(permInfo.permText, "0644") != NULL);
	assert(fmInfoApplyPermissions(f1, 0755u, permErr, sizeof(permErr)));
	assert(fmInfoInspectSingle(f1, &permInfo));
	assert((permInfo.mode & 0777u) == 0755u);
	assert(strstr(permInfo.permText, "0755") != NULL);
	assert(!fmInfoApplyPermissions("/nonexistent/gellium_fm_perm_test", 0644u, permErr, sizeof(permErr)));
	assert(permErr[0] != '\0');

	unlink(linkPath);
	unlink(f2);
	unlink(f1);
	rmdir(subDir);
	rmdir(infoRoot);
	return 0;
}
