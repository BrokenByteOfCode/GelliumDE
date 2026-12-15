#ifndef VEIL_AUTOSTART_H
#define VEIL_AUTOSTART_H

#include <stdbool.h>

#define VEIL_AUTOSTART_MAX 256

typedef struct
{
	char id[256];
	char desktopPath[512];
	char name[256];
	char execRaw[1024];
	char tryExec[512];
	char workDir[512];
	bool terminal;
	bool shouldRun;
} VeilAutostartEntry;

bool veilAutostartParseDesktopFile(const char *path, const char *currentDesktops, VeilAutostartEntry *outEntry);
int veilAutostartSplitExec(const char *execLine, const char *desktopPath, const char *appName, char *argBuf, int argBufSize, char **argvOut, int maxArgs);
int veilAutostartCollect(const char *const *dirs, int dirCount, const char *currentDesktops, VeilAutostartEntry *outEntries, int maxEntries);
int veilAutostartRun(const char *terminalCommand);

#endif
