#define _POSIX_C_SOURCE 200809L

#include "services/autostart/veilAutostart.h"
#include "utils/veilExec.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

static bool isDesktopMatch(const char *list, const char *currentDesktops)
{
	if (list == NULL || list[0] == '\0')
	{
		return false;
	}

	const char *desktops = (currentDesktops != NULL && currentDesktops[0] != '\0') ? currentDesktops : "Gellium";
	char deskCopy[512];
	snprintf(deskCopy, sizeof(deskCopy), "%s", desktops);

	char *saveDesk = NULL;
	char *cur = strtok_r(deskCopy, ":", &saveDesk);
	while (cur != NULL)
	{
		if (cur[0] != '\0')
		{
			char listCopy[512];
			snprintf(listCopy, sizeof(listCopy), "%s", list);
			char *saveItem = NULL;
			char *item = strtok_r(listCopy, ";", &saveItem);
			while (item != NULL)
			{
				if (strcmp(cur, item) == 0)
				{
					return true;
				}
				item = strtok_r(NULL, ";", &saveItem);
			}
		}
		cur = strtok_r(NULL, ":", &saveDesk);
	}

	return false;
}

bool veilAutostartParseDesktopFile(const char *path, const char *currentDesktops, VeilAutostartEntry *outEntry)
{
	if (path == NULL || outEntry == NULL)
	{
		return false;
	}

	FILE *f = fopen(path, "r");
	if (f == NULL)
	{
		return false;
	}

	memset(outEntry, 0, sizeof(*outEntry));
	snprintf(outEntry->desktopPath, sizeof(outEntry->desktopPath), "%s", path);

	const char *base = strrchr(path, '/');
	const char *fileName = (base != NULL) ? base + 1 : path;
	snprintf(outEntry->id, sizeof(outEntry->id), "%s", fileName);

	bool seenDesktopEntry = false;
	bool inDesktopEntry = false;
	bool hasType = false;
	bool isApplication = false;
	bool hidden = false;
	bool gnomeDisabled = false;
	char onlyShowIn[512] = "";
	char notShowIn[512] = "";

	char line[2048];
	while (fgets(line, (int)sizeof(line), f) != NULL)
	{
		size_t len = strlen(line);
		while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
		{
			line[len - 1] = '\0';
			len--;
		}

		if (line[0] == '\0' || line[0] == '#')
		{
			continue;
		}

		if (line[0] == '[')
		{
			inDesktopEntry = (strcmp(line, "[Desktop Entry]") == 0);
			if (inDesktopEntry)
			{
				seenDesktopEntry = true;
			}
			continue;
		}

		if (!inDesktopEntry)
		{
			continue;
		}

		char *eq = strchr(line, '=');
		if (eq == NULL)
		{
			continue;
		}

		*eq = '\0';
		char *keyEnd = eq;
		while (keyEnd > line && (keyEnd[-1] == ' ' || keyEnd[-1] == '\t'))
		{
			keyEnd--;
			*keyEnd = '\0';
		}
		const char *key = line;
		const char *val = eq + 1;
		while (*val == ' ' || *val == '\t')
		{
			val++;
		}

		if (strcmp(key, "Type") == 0)
		{
			hasType = true;
			isApplication = (strcmp(val, "Application") == 0);
		}
		else if (strcmp(key, "Name") == 0 && outEntry->name[0] == '\0')
		{
			snprintf(outEntry->name, sizeof(outEntry->name), "%s", val);
		}
		else if (strcmp(key, "Exec") == 0 && outEntry->execRaw[0] == '\0')
		{
			snprintf(outEntry->execRaw, sizeof(outEntry->execRaw), "%s", val);
		}
		else if (strcmp(key, "TryExec") == 0 && outEntry->tryExec[0] == '\0')
		{
			snprintf(outEntry->tryExec, sizeof(outEntry->tryExec), "%s", val);
		}
		else if (strcmp(key, "Path") == 0 && outEntry->workDir[0] == '\0')
		{
			snprintf(outEntry->workDir, sizeof(outEntry->workDir), "%s", val);
		}
		else if (strcmp(key, "Hidden") == 0)
		{
			hidden = (strcasecmp(val, "true") == 0);
		}
		else if (strcmp(key, "X-GNOME-Autostart-enabled") == 0)
		{
			gnomeDisabled = (strcasecmp(val, "false") == 0);
		}
		else if (strcmp(key, "Terminal") == 0)
		{
			outEntry->terminal = (strcasecmp(val, "true") == 0);
		}
		else if (strcmp(key, "OnlyShowIn") == 0)
		{
			snprintf(onlyShowIn, sizeof(onlyShowIn), "%s", val);
		}
		else if (strcmp(key, "NotShowIn") == 0)
		{
			snprintf(notShowIn, sizeof(notShowIn), "%s", val);
		}
	}

	fclose(f);

	bool ok = seenDesktopEntry &&
		(!hasType || isApplication) &&
		!hidden &&
		!gnomeDisabled &&
		outEntry->execRaw[0] != '\0';

	if (ok && onlyShowIn[0] != '\0' && !isDesktopMatch(onlyShowIn, currentDesktops))
	{
		ok = false;
	}
	if (ok && notShowIn[0] != '\0' && isDesktopMatch(notShowIn, currentDesktops))
	{
		ok = false;
	}
	if (ok && outEntry->tryExec[0] != '\0' && !veilExecFindInPath(outEntry->tryExec, NULL, 0))
	{
		ok = false;
	}

	outEntry->shouldRun = ok;
	return true;
}

static bool appendStr(char *buf, int bufSize, int *pos, const char *str)
{
	if (str == NULL)
	{
		return true;
	}
	for (int i = 0; str[i] != '\0'; i++)
	{
		if (*pos >= bufSize - 1)
		{
			return false;
		}
		buf[(*pos)++] = str[i];
	}
	return true;
}

int veilAutostartSplitExec(const char *execLine, const char *desktopPath, const char *appName, char *argBuf, int argBufSize, char **argvOut, int maxArgs)
{
	if (execLine == NULL || argBuf == NULL || argBufSize <= 1 || argvOut == NULL || maxArgs <= 1)
	{
		return 0;
	}

	int argc = 0;
	int bufPos = 0;
	const char *p = execLine;

	while (*p != '\0' && argc < maxArgs - 1)
	{
		while (*p == ' ' || *p == '\t')
		{
			p++;
		}
		if (*p == '\0')
		{
			break;
		}

		int tokStart = bufPos;
		bool inQuotes = false;
		bool hasText = false;
		bool hadStrippedCode = false;

		while (*p != '\0')
		{
			if (!inQuotes && (*p == ' ' || *p == '\t'))
			{
				break;
			}

			if (*p == '"')
			{
				inQuotes = !inQuotes;
				hasText = true;
				p++;
				continue;
			}

			if (*p == '\\' && p[1] != '\0')
			{
				char next = p[1];
				if (!inQuotes || next == '"' || next == '\\' || next == '$' || next == '`')
				{
					if (bufPos >= argBufSize - 1)
					{
						break;
					}
					argBuf[bufPos++] = next;
					hasText = true;
					p += 2;
					continue;
				}
			}

			if (*p == '%' && p[1] != '\0')
			{
				char code = p[1];
				p += 2;
				if (code == '%')
				{
					if (bufPos >= argBufSize - 1)
					{
						break;
					}
					argBuf[bufPos++] = '%';
					hasText = true;
				}
				else if (code == 'k')
				{
					if (!appendStr(argBuf, argBufSize, &bufPos, desktopPath))
					{
						break;
					}
					hasText = true;
				}
				else if (code == 'c')
				{
					if (!appendStr(argBuf, argBufSize, &bufPos, appName))
					{
						break;
					}
					hasText = true;
				}
				else
				{
					hadStrippedCode = true;
				}
				continue;
			}

			if (bufPos >= argBufSize - 1)
			{
				break;
			}
			argBuf[bufPos++] = *p++;
			hasText = true;
		}

		if (hasText || !hadStrippedCode)
		{
			if (bufPos >= argBufSize)
			{
				break;
			}
			argBuf[bufPos++] = '\0';
			argvOut[argc++] = &argBuf[tokStart];
		}
		else
		{
			bufPos = tokStart;
		}
	}

	argvOut[argc] = NULL;
	return argc;
}

static int cmpStrings(const void *a, const void *b)
{
	const char *sa = *(const char *const *)a;
	const char *sb = *(const char *const *)b;
	return strcmp(sa, sb);
}

static bool hasSeenId(char seenIds[][256], int seenCount, const char *id)
{
	for (int i = 0; i < seenCount; i++)
	{
		if (strcmp(seenIds[i], id) == 0)
		{
			return true;
		}
	}
	return false;
}

int veilAutostartCollect(const char *const *dirs, int dirCount, const char *currentDesktops, VeilAutostartEntry *outEntries, int maxEntries)
{
	if (dirs == NULL || dirCount <= 0 || outEntries == NULL || maxEntries <= 0)
	{
		return 0;
	}

	char seenIds[VEIL_AUTOSTART_MAX][256];
	int seenCount = 0;
	int outCount = 0;

	for (int d = 0; d < dirCount; d++)
	{
		if (dirs[d] == NULL || dirs[d][0] == '\0')
		{
			continue;
		}

		DIR *dir = opendir(dirs[d]);
		if (dir == NULL)
		{
			continue;
		}

		char *names[VEIL_AUTOSTART_MAX];
		int nameCount = 0;
		struct dirent *ent = NULL;
		while ((ent = readdir(dir)) != NULL && nameCount < VEIL_AUTOSTART_MAX)
		{
			size_t len = strlen(ent->d_name);
			if (len <= 8 || strcmp(ent->d_name + len - 8, ".desktop") != 0)
			{
				continue;
			}
			char fullPath[1024];
			int n = snprintf(fullPath, sizeof(fullPath), "%s/%s", dirs[d], ent->d_name);
			if (n <= 0 || (size_t)n >= sizeof(fullPath))
			{
				continue;
			}
			struct stat st;
			if (stat(fullPath, &st) != 0 || !S_ISREG(st.st_mode))
			{
				continue;
			}
			char *copy = strdup(ent->d_name);
			if (copy != NULL)
			{
				names[nameCount++] = copy;
			}
		}
		closedir(dir);

		if (nameCount > 1)
		{
			qsort(names, (size_t)nameCount, sizeof(names[0]), cmpStrings);
		}

		for (int i = 0; i < nameCount; i++)
		{
			if (!hasSeenId(seenIds, seenCount, names[i]))
			{
				if (seenCount < VEIL_AUTOSTART_MAX)
				{
					snprintf(seenIds[seenCount], sizeof(seenIds[0]), "%s", names[i]);
					seenCount++;
				}

				char fullPath[1024];
				snprintf(fullPath, sizeof(fullPath), "%s/%s", dirs[d], names[i]);
				VeilAutostartEntry entry;
				if (veilAutostartParseDesktopFile(fullPath, currentDesktops, &entry) && entry.shouldRun)
				{
					if (outCount < maxEntries)
					{
						outEntries[outCount++] = entry;
					}
				}
			}
			free(names[i]);
		}
	}

	return outCount;
}

static bool resolveTerminalBinary(const char *terminalCommand, char *outPath, int outSize)
{
	if (terminalCommand != NULL && terminalCommand[0] != '\0')
	{
		char argBuf[512];
		char *argv[16];
		if (veilAutostartSplitExec(terminalCommand, NULL, NULL, argBuf, (int)sizeof(argBuf), argv, 16) > 0 &&
			veilExecFindInPath(argv[0], outPath, outSize))
		{
			return true;
		}
	}

	const char *envTerm = getenv("TERMINAL");
	if (envTerm != NULL && envTerm[0] != '\0' && veilExecFindInPath(envTerm, outPath, outSize))
	{
		return true;
	}

	static const char *const kTerminals[] = {
		"alacritty", "kitty", "wezterm", "ghostty", "st",
		"urxvt", "rxvt", "xfce4-terminal", "konsole",
		"gnome-terminal", "mate-terminal", "lxterminal",
		"tilix", "terminator", "sakura", "xterm", "uxterm"
	};
	for (int i = 0; i < (int)(sizeof(kTerminals) / sizeof(kTerminals[0])); i++)
	{
		if (veilExecFindInPath(kTerminals[i], outPath, outSize))
		{
			return true;
		}
	}

	return false;
}

int veilAutostartRun(const char *terminalCommand)
{
	const char *noAutostart = getenv("GELLIUM_NO_AUTOSTART");
	if (noAutostart != NULL && strcmp(noAutostart, "1") == 0)
	{
		return 0;
	}

	const char *alreadyDone = getenv("GELLIUM_XDG_AUTOSTART_DONE");
	if (alreadyDone != NULL && strcmp(alreadyDone, "1") == 0)
	{
		return 0;
	}
	setenv("GELLIUM_XDG_AUTOSTART_DONE", "1", 1);

	char dirStorage[16][512];
	const char *dirs[16];
	int dirCount = 0;

	const char *xdgConfigHome = getenv("XDG_CONFIG_HOME");
	if (xdgConfigHome != NULL && xdgConfigHome[0] == '/')
	{
		snprintf(dirStorage[dirCount], sizeof(dirStorage[0]), "%s/autostart", xdgConfigHome);
		dirs[dirCount] = dirStorage[dirCount];
		dirCount++;
	}
	else
	{
		const char *home = getenv("HOME");
		if (home != NULL && home[0] != '\0')
		{
			snprintf(dirStorage[dirCount], sizeof(dirStorage[0]), "%s/.config/autostart", home);
			dirs[dirCount] = dirStorage[dirCount];
			dirCount++;
		}
	}

	const char *xdgConfigDirs = getenv("XDG_CONFIG_DIRS");
	if (xdgConfigDirs != NULL && xdgConfigDirs[0] != '\0')
	{
		char copy[2048];
		snprintf(copy, sizeof(copy), "%s", xdgConfigDirs);
		char *savePtr = NULL;
		char *tok = strtok_r(copy, ":", &savePtr);
		while (tok != NULL && dirCount < 16)
		{
			if (tok[0] != '\0')
			{
				snprintf(dirStorage[dirCount], sizeof(dirStorage[0]), "%s/autostart", tok);
				dirs[dirCount] = dirStorage[dirCount];
				dirCount++;
			}
			tok = strtok_r(NULL, ":", &savePtr);
		}
	}
	else if (dirCount < 16)
	{
		snprintf(dirStorage[dirCount], sizeof(dirStorage[0]), "/etc/xdg/autostart");
		dirs[dirCount] = dirStorage[dirCount];
		dirCount++;
	}

	const char *currentDesktops = getenv("XDG_CURRENT_DESKTOP");
	VeilAutostartEntry entries[VEIL_AUTOSTART_MAX];
	int count = veilAutostartCollect(dirs, dirCount, currentDesktops, entries, VEIL_AUTOSTART_MAX);

	int launched = 0;
	for (int i = 0; i < count; i++)
	{
		char argBuf[2048];
		char *argv[64];
		int argc = veilAutostartSplitExec(entries[i].execRaw, entries[i].desktopPath, entries[i].name, argBuf, (int)sizeof(argBuf), argv, 64);
		if (argc <= 0)
		{
			continue;
		}

		const char *workDir = entries[i].workDir[0] != '\0' ? entries[i].workDir : NULL;
		if (entries[i].terminal)
		{
			char termPath[256];
			if (!resolveTerminalBinary(terminalCommand, termPath, (int)sizeof(termPath)))
			{
				continue;
			}
			char *termArgv[66];
			termArgv[0] = termPath;
			termArgv[1] = "-e";
			for (int a = 0; a <= argc && a < 63; a++)
			{
				termArgv[a + 2] = argv[a];
			}
			veilExecSpawnArgvInDir(termArgv, workDir);
		}
		else
		{
			veilExecSpawnArgvInDir(argv, workDir);
		}
		launched++;
	}

	return launched;
}
