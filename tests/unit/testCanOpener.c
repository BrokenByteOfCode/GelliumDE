#define _POSIX_C_SOURCE 200809L

#include "canOpenerCore.h"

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
	char tmpl[] = "/tmp/canopener_test_XXXXXX";
	char *root = mkdtemp(tmpl);
	assert(root != NULL);

	char subDir[512];
	char fileA[512];
	char fileB[512];
	char hiddenFile[512];
	snprintf(subDir, sizeof(subDir), "%s/zeta_dir", root);
	snprintf(fileA, sizeof(fileA), "%s/alpha.txt", root);
	snprintf(fileB, sizeof(fileB), "%s/beta file.txt", root);
	snprintf(hiddenFile, sizeof(hiddenFile), "%s/.secret", root);

	assert(mkdir(subDir, 0755) == 0);
	createTestFile(fileA, "hello");
	createTestFile(fileB, "world!");
	createTestFile(hiddenFile, "hidden");

	CanOpenerModel model;
	canOpenerModelInit(&model, CAN_OPENER_MODE_OPEN);
	assert(canOpenerModelLoadDir(&model, root));
	assert(model.entryCount == 3);
	assert(model.entries[0].isDir);
	assert(strcmp(model.entries[0].name, "zeta_dir") == 0);
	assert(!model.entries[1].isDir);
	assert(strcmp(model.entries[1].name, "alpha.txt") == 0);
	assert(strcmp(model.entries[2].name, "beta file.txt") == 0);

	model.showHidden = true;
	assert(canOpenerModelLoadDir(&model, root));
	assert(model.entryCount == 4);

	assert(canOpenerModelLoadDir(&model, subDir));
	assert(model.entryCount == 0);
	assert(canOpenerModelGoParent(&model));
	assert(strcmp(model.currentDir, root) == 0);

	assert(!canOpenerValidateSaveName(""));
	assert(!canOpenerValidateSaveName("."));
	assert(!canOpenerValidateSaveName(".."));
	assert(!canOpenerValidateSaveName("bad/name.txt"));
	assert(canOpenerValidateSaveName("good_name.txt"));

	char savePath[CAN_OPENER_PATH_MAX];
	assert(canOpenerBuildSavePath(root, "good_name.txt", savePath, sizeof(savePath)));
	assert(strstr(savePath, "/good_name.txt") != NULL);

	char createdDir[CAN_OPENER_PATH_MAX];
	assert(!canOpenerCreateDir(root, "bad/dir", createdDir, sizeof(createdDir)));
	assert(!canOpenerCreateDir(root, "..", createdDir, sizeof(createdDir)));
	assert(canOpenerCreateDir(root, "created_dir", createdDir, sizeof(createdDir)));
	assert(!canOpenerCreateDir(root, "created_dir", createdDir, sizeof(createdDir)));
	assert(model.placesList.count == model.placeCount);

	char uri[CAN_OPENER_PATH_MAX * 2];
	assert(canOpenerFormatFileUri(fileB, uri, sizeof(uri)));
	assert(strstr(uri, "file:///") == uri);
	assert(strstr(uri, "beta%20file.txt") != NULL);

	canOpenerModelDestroy(&model);
	rmdir(createdDir);
	unlink(hiddenFile);
	unlink(fileB);
	unlink(fileA);
	rmdir(subDir);
	rmdir(root);
	return 0;
}
