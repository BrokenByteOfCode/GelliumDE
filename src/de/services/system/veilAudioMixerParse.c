#define _POSIX_C_SOURCE 200809L

#include "services/system/veilAudioMixer.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void trimSpaces(char *s)
{
	if (s == NULL)
	{
		return;
	}
	size_t len = strlen(s);
	while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' || s[len - 1] == '\r' || s[len - 1] == '\n'))
	{
		s[len - 1] = '\0';
		len--;
	}
	char *start = s;
	while (*start == ' ' || *start == '\t')
	{
		start++;
	}
	if (start != s)
	{
		memmove(s, start, strlen(start) + 1);
	}
}

static const char *skipWpctlTreePrefix(const char *line)
{
	const unsigned char *p = (const unsigned char *)line;
	while (*p != '\0')
	{
		if (*p == ' ' || *p == '\t' || *p >= 0x80)
		{
			p++;
			continue;
		}
		break;
	}
	return (const char *)p;
}

static bool parseWpctlIdAndName(const char *p, char *idOut, int idSize, char *nameOut, int nameSize, int *volOut, bool *mutedOut)
{
	if (!isdigit((unsigned char)*p))
	{
		return false;
	}

	int idLen = 0;
	while (isdigit((unsigned char)p[idLen]) && idLen < idSize - 1)
	{
		idOut[idLen] = p[idLen];
		idLen++;
	}
	if (idLen == 0 || p[idLen] != '.')
	{
		return false;
	}
	idOut[idLen] = '\0';

	const char *rest = p + idLen + 1;
	while (*rest == ' ' || *rest == '\t')
	{
		rest++;
	}
	if (*rest == '\0')
	{
		return false;
	}

	char buf[256];
	snprintf(buf, sizeof(buf), "%s", rest);

	int vol = 100;
	bool muted = false;
	char *bracket = strstr(buf, "[vol:");
	if (bracket != NULL)
	{
		double f = 0.0;
		if (sscanf(bracket + 5, "%lf", &f) == 1)
		{
			vol = (int)llround(f * 100.0);
			if (vol < 0)
			{
				vol = 0;
			}
			if (vol > 150)
			{
				vol = 150;
			}
		}
		if (strstr(bracket, "MUTED") != NULL)
		{
			muted = true;
		}
		*bracket = '\0';
	}

	trimSpaces(buf);
	if (buf[0] == '\0')
	{
		return false;
	}

	snprintf(nameOut, (size_t)nameSize, "%.127s", buf);
	if (volOut != NULL)
	{
		*volOut = vol;
	}
	if (mutedOut != NULL)
	{
		*mutedOut = muted;
	}
	return true;
}

bool veilAudioParseWpctlStatus(const char *text, VeilAudioSnapshot *out)
{
	if (text == NULL || out == NULL)
	{
		return false;
	}

	char copy[16384];
	snprintf(copy, sizeof(copy), "%s", text);

	bool inAudio = false;
	int subSection = 0;
	bool anyFound = false;

	char *savePtr = NULL;
	char *line = strtok_r(copy, "\n", &savePtr);
	while (line != NULL)
	{
		if (strcmp(line, "Audio") == 0)
		{
			inAudio = true;
			subSection = 0;
			line = strtok_r(NULL, "\n", &savePtr);
			continue;
		}
		if (line[0] != '\0' && (unsigned char)line[0] < 0x80 && line[0] != ' ' && line[0] != '\t')
		{
			inAudio = false;
			subSection = 0;
			line = strtok_r(NULL, "\n", &savePtr);
			continue;
		}

		if (!inAudio)
		{
			line = strtok_r(NULL, "\n", &savePtr);
			continue;
		}

		const char *p = skipWpctlTreePrefix(line);
		if (strncmp(p, "Sinks:", 6) == 0)
		{
			subSection = 1;
		}
		else if (strncmp(p, "Sources:", 8) == 0)
		{
			subSection = 2;
		}
		else if (strncmp(p, "Streams:", 8) == 0)
		{
			subSection = 3;
		}
		else if (strncmp(p, "Devices:", 8) == 0 || strncmp(p, "Filters:", 8) == 0)
		{
			subSection = 0;
		}
		else if (subSection == 1 || subSection == 2)
		{
			bool isDef = false;
			if (*p == '*')
			{
				isDef = true;
				p++;
				while (*p == ' ' || *p == '\t')
				{
					p++;
				}
			}
			char id[128];
			char name[128];
			int vol = 100;
			bool muted = false;
			if (parseWpctlIdAndName(p, id, (int)sizeof(id), name, (int)sizeof(name), &vol, &muted))
			{
				VeilAudioDevice *arr = (subSection == 1) ? out->outputs : out->inputs;
				int *count = (subSection == 1) ? &out->outputCount : &out->inputCount;
				int *defIdx = (subSection == 1) ? &out->defaultOutputIndex : &out->defaultInputIndex;
				if (*count < VEIL_AUDIO_MAX_DEVICES)
				{
					VeilAudioDevice *dev = &arr[*count];
					memset(dev, 0, sizeof(*dev));
					snprintf(dev->id, sizeof(dev->id), "%s", id);
					snprintf(dev->name, sizeof(dev->name), "%s", name);
					dev->volumePercent = vol;
					dev->muted = muted;
					dev->isDefault = isDef;
					if (isDef)
					{
						*defIdx = *count;
					}
					(*count)++;
					anyFound = true;
				}
			}
		}
		else if (subSection == 3)
		{
			char id[64];
			char name[128];
			if (parseWpctlIdAndName(p, id, (int)sizeof(id), name, (int)sizeof(name), NULL, NULL) &&
				strchr(name, '>') == NULL && strchr(name, '<') == NULL)
			{
				if (out->streamCount < VEIL_AUDIO_MAX_STREAMS)
				{
					VeilAudioStream *st = &out->streams[out->streamCount];
					memset(st, 0, sizeof(*st));
					snprintf(st->id, sizeof(st->id), "%s", id);
					snprintf(st->appName, sizeof(st->appName), "%s", name);
					st->volumePercent = 100;
					st->muted = false;
					out->streamCount++;
				}
			}
		}

		line = strtok_r(NULL, "\n", &savePtr);
	}

	return anyFound;
}

static bool endsWithMonitor(const char *name)
{
	if (name == NULL)
	{
		return false;
	}
	size_t len = strlen(name);
	return len >= 8 && strcmp(name + len - 8, ".monitor") == 0;
}

static bool extractQuotedProp(const char *line, const char *key, char *out, int outSize)
{
	const char *pos = strstr(line, key);
	if (pos == NULL)
	{
		return false;
	}
	const char *q1 = strchr(pos + strlen(key), '"');
	if (q1 == NULL)
	{
		return false;
	}
	q1++;
	const char *q2 = strchr(q1, '"');
	if (q2 == NULL || q2 <= q1)
	{
		return false;
	}
	int len = (int)(q2 - q1);
	if (len >= outSize)
	{
		len = outSize - 1;
	}
	memcpy(out, q1, (size_t)len);
	out[len] = '\0';
	return true;
}

int veilAudioParsePactlDevices(
	const char *text,
	const char *defaultName,
	bool skipMonitors,
	VeilAudioDevice *out,
	int maxDevices,
	int *defaultIdxOut
)
{
	if (defaultIdxOut != NULL)
	{
		*defaultIdxOut = -1;
	}
	if (text == NULL || out == NULL || maxDevices <= 0)
	{
		return 0;
	}

	char copy[32768];
	snprintf(copy, sizeof(copy), "%s", text);

	int count = 0;
	bool inDev = false;
	VeilAudioDevice cur;
	memset(&cur, 0, sizeof(cur));
	cur.volumePercent = 100;

	char *savePtr = NULL;
	char *line = strtok_r(copy, "\n", &savePtr);
	while (line != NULL)
	{
		if (strncmp(line, "Sink #", 6) == 0 || strncmp(line, "Source #", 8) == 0)
		{
			if (inDev && cur.id[0] != '\0' && !(skipMonitors && endsWithMonitor(cur.id)))
			{
				if (cur.name[0] == '\0')
				{
					snprintf(cur.name, sizeof(cur.name), "%s", cur.id);
				}
				if (defaultName != NULL && strcmp(cur.id, defaultName) == 0)
				{
					cur.isDefault = true;
					if (defaultIdxOut != NULL)
					{
						*defaultIdxOut = count;
					}
				}
				if (count < maxDevices)
				{
					out[count++] = cur;
				}
			}
			inDev = true;
			memset(&cur, 0, sizeof(cur));
			cur.volumePercent = 100;
		}
		else if (inDev)
		{
			char *t = line;
			while (*t == ' ' || *t == '\t')
			{
				t++;
			}
			if (strncmp(t, "Name:", 5) == 0)
			{
				char tmp[128];
				snprintf(tmp, sizeof(tmp), "%s", t + 5);
				trimSpaces(tmp);
				snprintf(cur.id, sizeof(cur.id), "%s", tmp);
			}
			else if (strncmp(t, "Description:", 12) == 0)
			{
				char tmp[128];
				snprintf(tmp, sizeof(tmp), "%s", t + 12);
				trimSpaces(tmp);
				snprintf(cur.name, sizeof(cur.name), "%s", tmp);
			}
			else if (strncmp(t, "Mute:", 5) == 0)
			{
				cur.muted = strstr(t + 5, "yes") != NULL;
			}
			else if (strncmp(t, "Volume:", 7) == 0)
			{
				int pct = 100;
				if (veilAudioParsePactlVolume(t, &pct))
				{
					cur.volumePercent = pct;
				}
			}
		}

		line = strtok_r(NULL, "\n", &savePtr);
	}

	if (inDev && cur.id[0] != '\0' && !(skipMonitors && endsWithMonitor(cur.id)))
	{
		if (cur.name[0] == '\0')
		{
			snprintf(cur.name, sizeof(cur.name), "%s", cur.id);
		}
		if (defaultName != NULL && strcmp(cur.id, defaultName) == 0)
		{
			cur.isDefault = true;
			if (defaultIdxOut != NULL)
			{
				*defaultIdxOut = count;
			}
		}
		if (count < maxDevices)
		{
			out[count++] = cur;
		}
	}

	return count;
}

int veilAudioParsePactlStreams(const char *text, VeilAudioStream *out, int maxStreams)
{
	if (text == NULL || out == NULL || maxStreams <= 0)
	{
		return 0;
	}

	char copy[32768];
	snprintf(copy, sizeof(copy), "%s", text);

	int count = 0;
	bool inStream = false;
	VeilAudioStream cur;
	memset(&cur, 0, sizeof(cur));
	cur.volumePercent = 100;
	char binName[128] = "";

	char *savePtr = NULL;
	char *line = strtok_r(copy, "\n", &savePtr);
	while (line != NULL)
	{
		if (strncmp(line, "Sink Input #", 12) == 0)
		{
			if (inStream && cur.id[0] != '\0' && count < maxStreams)
			{
				if (cur.appName[0] == '\0')
				{
					snprintf(cur.appName, sizeof(cur.appName), "%s", binName[0] != '\0' ? binName : "Audio");
				}
				out[count++] = cur;
			}
			inStream = true;
			memset(&cur, 0, sizeof(cur));
			cur.volumePercent = 100;
			binName[0] = '\0';
			snprintf(cur.id, sizeof(cur.id), "%d", atoi(line + 12));
		}
		else if (inStream)
		{
			char *t = line;
			while (*t == ' ' || *t == '\t')
			{
				t++;
			}
			if (strncmp(t, "Mute:", 5) == 0)
			{
				cur.muted = strstr(t + 5, "yes") != NULL;
			}
			else if (strncmp(t, "Volume:", 7) == 0)
			{
				int pct = 100;
				if (veilAudioParsePactlVolume(t, &pct))
				{
					cur.volumePercent = pct;
				}
			}
			else if (strstr(t, "application.name =") != NULL)
			{
				extractQuotedProp(t, "application.name =", cur.appName, (int)sizeof(cur.appName));
			}
			else if (strstr(t, "application.process.binary =") != NULL)
			{
				extractQuotedProp(t, "application.process.binary =", binName, (int)sizeof(binName));
			}
			else if (strstr(t, "media.name =") != NULL)
			{
				extractQuotedProp(t, "media.name =", cur.mediaName, (int)sizeof(cur.mediaName));
			}
		}

		line = strtok_r(NULL, "\n", &savePtr);
	}

	if (inStream && cur.id[0] != '\0' && count < maxStreams)
	{
		if (cur.appName[0] == '\0')
		{
			snprintf(cur.appName, sizeof(cur.appName), "%s", binName[0] != '\0' ? binName : "Audio");
		}
		out[count++] = cur;
	}

	return count;
}

int veilAudioParseAmixerControls(const char *text, char namesOut[][64], int maxControls)
{
	if (text == NULL || namesOut == NULL || maxControls <= 0)
	{
		return 0;
	}

	char copy[8192];
	snprintf(copy, sizeof(copy), "%s", text);

	int count = 0;
	char *savePtr = NULL;
	char *line = strtok_r(copy, "\n", &savePtr);
	while (line != NULL && count < maxControls)
	{
		const char *prefix = "Simple mixer control '";
		char *pos = strstr(line, prefix);
		if (pos != NULL)
		{
			char *start = pos + strlen(prefix);
			char *end = strchr(start, '\'');
			if (end != NULL && end > start)
			{
				int len = (int)(end - start);
				if (len >= 64)
				{
					len = 63;
				}
				memcpy(namesOut[count], start, (size_t)len);
				namesOut[count][len] = '\0';
				count++;
			}
		}
		line = strtok_r(NULL, "\n", &savePtr);
	}

	return count;
}
