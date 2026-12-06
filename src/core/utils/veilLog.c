#define _POSIX_C_SOURCE 200809L

#include "utils/veilLog.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static char gLogPath[512] = "";

const char *veilLogFilePath(void)
{
	if (gLogPath[0] == '\0')
	{
		const char *rt = getenv("XDG_RUNTIME_DIR");
		if (rt != NULL && rt[0] != '\0')
		{
			snprintf(gLogPath, sizeof(gLogPath), "%.240s/gellium.log", rt);
		}
		else
		{
			snprintf(gLogPath, sizeof(gLogPath), "/tmp/gellium.log");
		}
	}
	return gLogPath;
}

void veilLog(const char *component, const char *fmt, ...)
{
	const char *tag = (component != NULL && component[0] != '\0') ? component : "gellium";
	struct timespec ts;
	clock_gettime(CLOCK_REALTIME, &ts);
	struct tm tmNow;
	localtime_r(&ts.tv_sec, &tmNow);

	char timeBuf[32];
	strftime(timeBuf, sizeof(timeBuf), "%Y-%m-%d %H:%M:%S", &tmNow);

	char msg[1024];
	va_list args;
	va_start(args, fmt);
	vsnprintf(msg, sizeof(msg), fmt, args);
	va_end(args);

	fprintf(stderr, "[%s.%03ld] [%s] %s\n", timeBuf, ts.tv_nsec / 1000000L, tag, msg);

	FILE *fp = fopen(veilLogFilePath(), "a");
	if (fp != NULL)
	{
		fprintf(fp, "[%s.%03ld] [%s] %s\n", timeBuf, ts.tv_nsec / 1000000L, tag, msg);
		fclose(fp);
	}
}
