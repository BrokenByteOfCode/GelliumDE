#define _POSIX_C_SOURCE 200809L

#include "services/autostart/veilAutostart.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void writeTextFile(const char *path, const char *content)
{
	FILE *f = fopen(path, "w");
	assert(f != NULL);
	fputs(content, f);
	fclose(f);
}

static void testSplitExec(void)
{
	char buf[512];
	char *argv[16];

	int argc = veilAutostartSplitExec("/usr/bin/foo --flag \"hello world\" %U %i %% %k %c", "/etc/xdg/autostart/foo.desktop", "FooApp", buf, (int)sizeof(buf), argv, 16);
	assert(argc == 6);
	assert(strcmp(argv[0], "/usr/bin/foo") == 0);
	assert(strcmp(argv[1], "--flag") == 0);
	assert(strcmp(argv[2], "hello world") == 0);
	assert(strcmp(argv[3], "%") == 0);
	assert(strcmp(argv[4], "/etc/xdg/autostart/foo.desktop") == 0);
	assert(strcmp(argv[5], "FooApp") == 0);
	assert(argv[6] == NULL);

	argc = veilAutostartSplitExec("bar --opt=\"a\\\"b\\\\c\" --end", NULL, NULL, buf, (int)sizeof(buf), argv, 16);
	assert(argc == 3);
	assert(strcmp(argv[0], "bar") == 0);
	assert(strcmp(argv[1], "--opt=a\"b\\c") == 0);
	assert(strcmp(argv[2], "--end") == 0);
}

static void testParseDesktopFile(const char *tmpDir)
{
	char path[512];
	VeilAutostartEntry entry;

	snprintf(path, sizeof(path), "%s/nodisplay.desktop", tmpDir);
	writeTextFile(path,
		"[Desktop Entry]\n"
		"Type = Application\n"
		"Name = Agent\n"
		"Exec = /bin/sh -c true\n"
		"NoDisplay=true\n"
		"Path=/tmp\n"
		"Terminal=true\n"
		"[Desktop Action Extra]\n"
		"Exec=/bin/false\n"
	);
	assert(veilAutostartParseDesktopFile(path, "Gellium", &entry));
	assert(entry.shouldRun);
	assert(strcmp(entry.name, "Agent") == 0);
	assert(strcmp(entry.execRaw, "/bin/sh -c true") == 0);
	assert(strcmp(entry.workDir, "/tmp") == 0);
	assert(entry.terminal);
	unlink(path);

	snprintf(path, sizeof(path), "%s/hidden.desktop", tmpDir);
	writeTextFile(path,
		"[Desktop Entry]\n"
		"Type=Application\n"
		"Name=HiddenApp\n"
		"Exec=/bin/true\n"
		"Hidden=true\n"
	);
	assert(veilAutostartParseDesktopFile(path, "Gellium", &entry));
	assert(!entry.shouldRun);
	unlink(path);

	snprintf(path, sizeof(path), "%s/gnome_off.desktop", tmpDir);
	writeTextFile(path,
		"[Desktop Entry]\n"
		"Type=Application\n"
		"Name=GnomeOff\n"
		"Exec=/bin/true\n"
		"X-GNOME-Autostart-enabled=false\n"
	);
	assert(veilAutostartParseDesktopFile(path, "Gellium", &entry));
	assert(!entry.shouldRun);
	unlink(path);

	snprintf(path, sizeof(path), "%s/onlyshow.desktop", tmpDir);
	writeTextFile(path,
		"[Desktop Entry]\n"
		"Type=Application\n"
		"Name=OnlyShow\n"
		"Exec=/bin/true\n"
		"OnlyShowIn=GNOME;KDE;\n"
	);
	assert(veilAutostartParseDesktopFile(path, "Gellium", &entry));
	assert(!entry.shouldRun);
	assert(veilAutostartParseDesktopFile(path, "Gellium:KDE", &entry));
	assert(entry.shouldRun);
	unlink(path);

	snprintf(path, sizeof(path), "%s/notshow.desktop", tmpDir);
	writeTextFile(path,
		"[Desktop Entry]\n"
		"Type=Application\n"
		"Name=NotShow\n"
		"Exec=/bin/true\n"
		"NotShowIn=Gellium;XFCE;\n"
	);
	assert(veilAutostartParseDesktopFile(path, "Gellium", &entry));
	assert(!entry.shouldRun);
	unlink(path);

	snprintf(path, sizeof(path), "%s/tryexec_ok.desktop", tmpDir);
	writeTextFile(path,
		"[Desktop Entry]\n"
		"Type=Application\n"
		"Name=TryOk\n"
		"TryExec=/bin/sh\n"
		"Exec=/bin/sh\n"
	);
	assert(veilAutostartParseDesktopFile(path, "Gellium", &entry));
	assert(entry.shouldRun);
	unlink(path);

	snprintf(path, sizeof(path), "%s/tryexec_fail.desktop", tmpDir);
	writeTextFile(path,
		"[Desktop Entry]\n"
		"Type=Application\n"
		"Name=TryFail\n"
		"TryExec=/nonexistent/gellium-test-bin-xyz\n"
		"Exec=/bin/sh\n"
	);
	assert(veilAutostartParseDesktopFile(path, "Gellium", &entry));
	assert(!entry.shouldRun);
	unlink(path);

	snprintf(path, sizeof(path), "%s/link.desktop", tmpDir);
	writeTextFile(path,
		"[Desktop Entry]\n"
		"Type=Link\n"
		"Name=LinkItem\n"
		"Exec=/bin/sh\n"
	);
	assert(veilAutostartParseDesktopFile(path, "Gellium", &entry));
	assert(!entry.shouldRun);
	unlink(path);
}

static void testCollectPriority(const char *tmpDir)
{
	char userDir[512];
	char sysDir[512];
	snprintf(userDir, sizeof(userDir), "%s/user", tmpDir);
	snprintf(sysDir, sizeof(sysDir), "%s/sys", tmpDir);
	assert(mkdir(userDir, 0755) == 0);
	assert(mkdir(sysDir, 0755) == 0);

	char p1[1024];
	char p2[1024];
	char p3[1024];
	char p4[1024];
	char p5[1024];

	snprintf(p1, sizeof(p1), "%s/override.desktop", userDir);
	writeTextFile(p1, "[Desktop Entry]\nType=Application\nName=UserOverride\nExec=/bin/echo user\n");

	snprintf(p2, sizeof(p2), "%s/override.desktop", sysDir);
	writeTextFile(p2, "[Desktop Entry]\nType=Application\nName=SysOverride\nExec=/bin/echo sys\n");

	snprintf(p3, sizeof(p3), "%s/suppressed.desktop", userDir);
	writeTextFile(p3, "[Desktop Entry]\nType=Application\nName=Suppressed\nExec=/bin/true\nHidden=true\n");

	snprintf(p4, sizeof(p4), "%s/suppressed.desktop", sysDir);
	writeTextFile(p4, "[Desktop Entry]\nType=Application\nName=SysSuppressed\nExec=/bin/true\n");

	snprintf(p5, sizeof(p5), "%s/ignored.txt", sysDir);
	writeTextFile(p5, "[Desktop Entry]\nType=Application\nName=Ignored\nExec=/bin/true\n");

	const char *dirs[2] = { userDir, sysDir };
	VeilAutostartEntry entries[16];
	int count = veilAutostartCollect(dirs, 2, "Gellium", entries, 16);
	assert(count == 1);
	assert(strcmp(entries[0].id, "override.desktop") == 0);
	assert(strcmp(entries[0].name, "UserOverride") == 0);

	unlink(p1);
	unlink(p2);
	unlink(p3);
	unlink(p4);
	unlink(p5);
	rmdir(userDir);
	rmdir(sysDir);
}

int main(void)
{
	char tmpTmpl[] = "/tmp/gellium-autostart-XXXXXX";
	char *tmpDir = mkdtemp(tmpTmpl);
	assert(tmpDir != NULL);

	testSplitExec();
	testParseDesktopFile(tmpDir);
	testCollectPriority(tmpDir);

	rmdir(tmpDir);
	printf("testAutostart: all assertions passed\n");
	return 0;
}
