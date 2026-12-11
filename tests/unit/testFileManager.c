#define _POSIX_C_SOURCE 200809L

#include "canOpenerCore.h"
#include "fileManagerAutocomplete.h"
#include "fileManagerCore.h"
#include "fileManagerIcons.h"
#include "state/veilPlaces.h"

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
	assert(fmDetectFileKind("docs", true, 0040755) == FM_KIND_DIR);
	assert(fmDetectFileKind("photo.webp", false, 0100644) == FM_KIND_IMAGE);
	assert(fmDetectFileKind("song.flac", false, 0100644) == FM_KIND_AUDIO);
	assert(fmDetectFileKind("clip.mkv", false, 0100644) == FM_KIND_VIDEO);
	assert(fmDetectFileKind("pack.tar.gz", false, 0100644) == FM_KIND_ARCHIVE);
	assert(fmDetectFileKind("main.c", false, 0100644) == FM_KIND_CODE);
	assert(fmDetectFileKind("manual.pdf", false, 0100644) == FM_KIND_PDF);
	assert(fmDetectFileKind("readme.md", false, 0100644) == FM_KIND_TEXT);
	assert(fmDetectFileKind("tool", false, 0100755) == FM_KIND_EXEC);
	assert(fmDetectFileKind("unknown.xyz", false, 0100644) == FM_KIND_GENERIC);

	fmModelSelectOnly(&fm, 0);
	fmModelToggleSelect(&fm, 2, true, false);
	assert(fmModelSelectedCount(&fm) == 3);
	fmClipboardSetFromSelection(&fm, FM_CLIP_COPY);
	assert(fm.clipboardCount == 3);

	char copiedFile[FM_PATH_MAX + 32];
	snprintf(copiedFile, sizeof(copiedFile), "%s/notes.txt", renamedDir);
	struct stat st;
	assert(stat(copiedFile, &st) == 0);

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
	return 0;
}
