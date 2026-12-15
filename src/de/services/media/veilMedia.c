#define _POSIX_C_SOURCE 200809L

#include "services/media/veilMedia.h"
#include "utils/veilExec.h"

#include <ctype.h>
#include <dbus/dbus.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

static pthread_mutex_t gMediaMutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t gMediaCond = PTHREAD_COND_INITIALIZER;
static pthread_t gMediaThread;
static bool gMediaThreadStarted = false;
static bool gMediaThreadRunning = false;
static bool gMediaRefreshRequested = false;
static bool gMediaSnapshotDirty = false;
static VeilMediaInfo gMediaSnapshot;

static int hexVal(char c)
{
	if (c >= '0' && c <= '9')
	{
		return c - '0';
	}
	if (c >= 'a' && c <= 'f')
	{
		return 10 + (c - 'a');
	}
	if (c >= 'A' && c <= 'F')
	{
		return 10 + (c - 'A');
	}
	return -1;
}

static void decodeFileUrl(const char *url, char *out, int outSize)
{
	out[0] = '\0';
	if (url == NULL || strncmp(url, "file://", 7) != 0)
	{
		return;
	}

	const char *p = url + 7;
	int idx = 0;
	while (*p != '\0' && idx < outSize - 1)
	{
		if (*p == '%' && p[1] != '\0' && p[2] != '\0')
		{
			int hi = hexVal(p[1]);
			int lo = hexVal(p[2]);
			if (hi >= 0 && lo >= 0)
			{
				out[idx++] = (char)((hi << 4) | lo);
				p += 3;
				continue;
			}
		}
		out[idx++] = *p++;
	}
	out[idx] = '\0';
}

static DBusMessage *callGetProperty(DBusConnection *conn, const char *dest, const char *iface, const char *prop)
{
	DBusMessage *msg = dbus_message_new_method_call(
		dest,
		"/org/mpris/MediaPlayer2",
		"org.freedesktop.DBus.Properties",
		"Get"
	);
	if (msg == NULL)
	{
		return NULL;
	}

	if (!dbus_message_append_args(msg, DBUS_TYPE_STRING, &iface, DBUS_TYPE_STRING, &prop, DBUS_TYPE_INVALID))
	{
		dbus_message_unref(msg);
		return NULL;
	}

	DBusError err;
	dbus_error_init(&err);
	DBusMessage *reply = dbus_connection_send_with_reply_and_block(conn, msg, 180, &err);
	dbus_message_unref(msg);
	if (dbus_error_is_set(&err))
	{
		dbus_error_free(&err);
	}
	return reply;
}

static bool extractVariantString(DBusMessage *reply, char *out, int outSize)
{
	out[0] = '\0';
	if (reply == NULL)
	{
		return false;
	}

	DBusMessageIter iter;
	if (!dbus_message_iter_init(reply, &iter) || dbus_message_iter_get_arg_type(&iter) != DBUS_TYPE_VARIANT)
	{
		return false;
	}

	DBusMessageIter sub;
	dbus_message_iter_recurse(&iter, &sub);
	if (dbus_message_iter_get_arg_type(&sub) != DBUS_TYPE_STRING)
	{
		return false;
	}

	const char *str = NULL;
	dbus_message_iter_get_basic(&sub, &str);
	if (str == NULL)
	{
		return false;
	}

	snprintf(out, (size_t)outSize, "%s", str);
	return out[0] != '\0';
}

static void parseMetadataReply(DBusMessage *reply, VeilMediaInfo *info)
{
	if (reply == NULL)
	{
		return;
	}

	DBusMessageIter iter;
	if (!dbus_message_iter_init(reply, &iter) || dbus_message_iter_get_arg_type(&iter) != DBUS_TYPE_VARIANT)
	{
		return;
	}

	DBusMessageIter dictIter;
	dbus_message_iter_recurse(&iter, &dictIter);
	if (dbus_message_iter_get_arg_type(&dictIter) != DBUS_TYPE_ARRAY)
	{
		return;
	}

	DBusMessageIter entryIter;
	dbus_message_iter_recurse(&dictIter, &entryIter);
	while (dbus_message_iter_get_arg_type(&entryIter) == DBUS_TYPE_DICT_ENTRY)
	{
		DBusMessageIter kv;
		dbus_message_iter_recurse(&entryIter, &kv);
		if (dbus_message_iter_get_arg_type(&kv) == DBUS_TYPE_STRING)
		{
			const char *key = NULL;
			dbus_message_iter_get_basic(&kv, &key);
			if (key != NULL && dbus_message_iter_next(&kv) && dbus_message_iter_get_arg_type(&kv) == DBUS_TYPE_VARIANT)
			{
				DBusMessageIter val;
				dbus_message_iter_recurse(&kv, &val);
				int vtype = dbus_message_iter_get_arg_type(&val);
				if (strcmp(key, "xesam:title") == 0 && vtype == DBUS_TYPE_STRING)
				{
					const char *s = NULL;
					dbus_message_iter_get_basic(&val, &s);
					if (s != NULL)
					{
						snprintf(info->title, sizeof(info->title), "%s", s);
					}
				}
				else if (strcmp(key, "mpris:artUrl") == 0 && vtype == DBUS_TYPE_STRING)
				{
					const char *s = NULL;
					dbus_message_iter_get_basic(&val, &s);
					if (s != NULL)
					{
						decodeFileUrl(s, info->artPath, (int)sizeof(info->artPath));
					}
				}
				else if (strcmp(key, "xesam:artist") == 0 && vtype == DBUS_TYPE_ARRAY)
				{
					DBusMessageIter arr;
					dbus_message_iter_recurse(&val, &arr);
					int pos = 0;
					info->artist[0] = '\0';
					while (dbus_message_iter_get_arg_type(&arr) == DBUS_TYPE_STRING)
					{
						const char *s = NULL;
						dbus_message_iter_get_basic(&arr, &s);
						if (s != NULL && s[0] != '\0')
						{
							if (pos > 0 && pos < (int)sizeof(info->artist) - 3)
							{
								pos += snprintf(info->artist + pos, sizeof(info->artist) - (size_t)pos, ", ");
							}
							pos += snprintf(info->artist + pos, sizeof(info->artist) - (size_t)pos, "%s", s);
						}
						dbus_message_iter_next(&arr);
					}
				}
				else if (strcmp(key, "xesam:artist") == 0 && vtype == DBUS_TYPE_STRING)
				{
					const char *s = NULL;
					dbus_message_iter_get_basic(&val, &s);
					if (s != NULL)
					{
						snprintf(info->artist, sizeof(info->artist), "%s", s);
					}
				}
			}
		}
		dbus_message_iter_next(&entryIter);
	}
}

static void deriveAppNameFromBus(const char *busName, char *out, int outSize)
{
	const char *prefix = "org.mpris.MediaPlayer2.";
	size_t plen = strlen(prefix);
	const char *tail = strncmp(busName, prefix, plen) == 0 ? busName + plen : busName;
	char buf[128];
	snprintf(buf, sizeof(buf), "%s", tail);
	char *dot = strchr(buf, '.');
	if (dot != NULL)
	{
		*dot = '\0';
	}
	if (buf[0] != '\0')
	{
		buf[0] = (char)toupper((unsigned char)buf[0]);
	}
	snprintf(out, (size_t)outSize, "%s", buf);
}

static bool queryMpris(VeilMediaInfo *out)
{
	DBusError err;
	dbus_error_init(&err);
	DBusConnection *conn = dbus_bus_get_private(DBUS_BUS_SESSION, &err);
	if (dbus_error_is_set(&err))
	{
		dbus_error_free(&err);
	}
	if (conn == NULL)
	{
		return false;
	}

	DBusMessage *msg = dbus_message_new_method_call(
		"org.freedesktop.DBus",
		"/org/freedesktop/DBus",
		"org.freedesktop.DBus",
		"ListNames"
	);
	if (msg == NULL)
	{
		dbus_connection_close(conn);
		dbus_connection_unref(conn);
		return false;
	}

	dbus_error_init(&err);
	DBusMessage *reply = dbus_connection_send_with_reply_and_block(conn, msg, 200, &err);
	dbus_message_unref(msg);
	if (dbus_error_is_set(&err))
	{
		dbus_error_free(&err);
	}
	if (reply == NULL)
	{
		dbus_connection_close(conn);
		dbus_connection_unref(conn);
		return false;
	}

	VeilMediaInfo best;
	memset(&best, 0, sizeof(best));
	int bestScore = -1;

	DBusMessageIter iter;
	if (dbus_message_iter_init(reply, &iter) && dbus_message_iter_get_arg_type(&iter) == DBUS_TYPE_ARRAY)
	{
		DBusMessageIter arr;
		dbus_message_iter_recurse(&iter, &arr);
		while (dbus_message_iter_get_arg_type(&arr) == DBUS_TYPE_STRING)
		{
			const char *name = NULL;
			dbus_message_iter_get_basic(&arr, &name);
			if (name != NULL && strncmp(name, "org.mpris.MediaPlayer2.", 23) == 0)
			{
				VeilMediaInfo cand;
				memset(&cand, 0, sizeof(cand));
				cand.isMpris = true;
				snprintf(cand.busName, sizeof(cand.busName), "%s", name);

				char status[32] = "";
				DBusMessage *stReply = callGetProperty(conn, name, "org.mpris.MediaPlayer2.Player", "PlaybackStatus");
				if (stReply != NULL)
				{
					extractVariantString(stReply, status, (int)sizeof(status));
					dbus_message_unref(stReply);
				}

				DBusMessage *idReply = callGetProperty(conn, name, "org.mpris.MediaPlayer2", "Identity");
				if (idReply != NULL)
				{
					extractVariantString(idReply, cand.appName, (int)sizeof(cand.appName));
					dbus_message_unref(idReply);
				}
				if (cand.appName[0] == '\0')
				{
					deriveAppNameFromBus(name, cand.appName, (int)sizeof(cand.appName));
				}

				DBusMessage *metaReply = callGetProperty(conn, name, "org.mpris.MediaPlayer2.Player", "Metadata");
				if (metaReply != NULL)
				{
					parseMetadataReply(metaReply, &cand);
					dbus_message_unref(metaReply);
				}

				int score = 0;
				if (strcasecmp(status, "Playing") == 0)
				{
					cand.isPlaying = true;
					score = 100;
				}
				else if (strcasecmp(status, "Paused") == 0)
				{
					score = 50;
				}
				else
				{
					score = 5;
				}

				if (cand.title[0] != '\0')
				{
					score += 20;
				}
				if (cand.artPath[0] != '\0')
				{
					score += 5;
				}

				if (score > bestScore && (cand.isPlaying || cand.title[0] != '\0'))
				{
					bestScore = score;
					best = cand;
					best.active = true;
				}
			}
			dbus_message_iter_next(&arr);
		}
	}

	dbus_message_unref(reply);
	dbus_connection_close(conn);
	dbus_connection_unref(conn);

	if (best.active)
	{
		if (best.title[0] == '\0')
		{
			snprintf(best.title, sizeof(best.title), "%s", best.appName);
		}
		*out = best;
		return true;
	}
	return false;
}

static bool extractQuotedValue(const char *line, const char *key, char *out, int outSize)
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
	return out[0] != '\0';
}

static bool isGenericStreamName(const char *name)
{
	if (name == NULL || name[0] == '\0')
	{
		return true;
	}
	return strcasecmp(name, "Playback") == 0 ||
		strcasecmp(name, "AudioStream") == 0 ||
		strcasecmp(name, "audio stream") == 0 ||
		strcasecmp(name, "AudioCallbackDriver") == 0 ||
		strcasecmp(name, "ALSA Playback") == 0 ||
		strcasecmp(name, "Simple DirectMedia Layer") == 0;
}

static bool hasAudioServerSocket(void)
{
	const char *pulseServer = getenv("PULSE_SERVER");
	if (pulseServer != NULL && pulseServer[0] != '\0')
	{
		return true;
	}

	const char *runtimeDir = getenv("XDG_RUNTIME_DIR");
	if (runtimeDir == NULL || runtimeDir[0] == '\0')
	{
		return false;
	}

	char path[VEIL_PATH_MAX];
	snprintf(path, sizeof(path), "%.460s/pipewire-0", runtimeDir);
	if (access(path, F_OK) == 0)
	{
		return true;
	}

	snprintf(path, sizeof(path), "%.460s/pulse/native", runtimeDir);
	return access(path, F_OK) == 0;
}

static bool queryPactlStreams(VeilMediaInfo *out)
{
	if (!hasAudioServerSocket())
	{
		return false;
	}
	if (!veilExecFindInPath("pactl", NULL, 0))
	{
		return false;
	}
	char buf[16384];
	char *const argv[] = { "pactl", "list", "sink-inputs", NULL };
	if (!veilExecRunArgvCapture(argv, buf, (int)sizeof(buf)))
	{
		return false;
	}

	VeilMediaInfo best;
	memset(&best, 0, sizeof(best));
	int bestScore = -1;

	bool inInput = false;
	bool corked = false;
	char appName[128] = "";
	char mediaName[256] = "";
	char appBinary[128] = "";

	char *savePtr = NULL;
	char *line = strtok_r(buf, "\n", &savePtr);
	while (line != NULL)
	{
		if (strncmp(line, "Sink Input #", 12) == 0)
		{
			if (inInput && (appName[0] != '\0' || mediaName[0] != '\0'))
			{
				int score = corked ? 10 : 80;
				if (!isGenericStreamName(mediaName))
				{
					score += 15;
				}
				if (score > bestScore)
				{
					bestScore = score;
					memset(&best, 0, sizeof(best));
					best.active = true;
					best.isMpris = false;
					best.isPlaying = !corked;
					const char *srcApp = appName[0] != '\0' ? appName : appBinary;
					snprintf(best.appName, sizeof(best.appName), "%s", srcApp[0] != '\0' ? srcApp : "Audio");
					if (!isGenericStreamName(mediaName) && strcasecmp(mediaName, best.appName) != 0)
					{
						snprintf(best.title, sizeof(best.title), "%s", mediaName);
						snprintf(best.artist, sizeof(best.artist), "%s", best.appName);
					}
					else
					{
						snprintf(best.title, sizeof(best.title), "%s", best.appName);
						snprintf(best.artist, sizeof(best.artist), "%s", best.isPlaying ? "Playing audio" : "Audio paused");
					}
				}
			}
			inInput = true;
			corked = false;
			appName[0] = '\0';
			mediaName[0] = '\0';
			appBinary[0] = '\0';
		}
		else if (inInput)
		{
			if (strstr(line, "Corked: yes") != NULL)
			{
				corked = true;
			}
			else if (strstr(line, "application.name =") != NULL)
			{
				extractQuotedValue(line, "application.name =", appName, (int)sizeof(appName));
			}
			else if (strstr(line, "media.name =") != NULL)
			{
				extractQuotedValue(line, "media.name =", mediaName, (int)sizeof(mediaName));
			}
			else if (strstr(line, "application.process.binary =") != NULL)
			{
				extractQuotedValue(line, "application.process.binary =", appBinary, (int)sizeof(appBinary));
			}
		}
		line = strtok_r(NULL, "\n", &savePtr);
	}

	if (inInput && (appName[0] != '\0' || mediaName[0] != '\0'))
	{
		int score = corked ? 10 : 80;
		if (!isGenericStreamName(mediaName))
		{
			score += 15;
		}
		if (score > bestScore)
		{
			memset(&best, 0, sizeof(best));
			best.active = true;
			best.isMpris = false;
			best.isPlaying = !corked;
			const char *srcApp = appName[0] != '\0' ? appName : appBinary;
			snprintf(best.appName, sizeof(best.appName), "%s", srcApp[0] != '\0' ? srcApp : "Audio");
			if (!isGenericStreamName(mediaName) && strcasecmp(mediaName, best.appName) != 0)
			{
				snprintf(best.title, sizeof(best.title), "%s", mediaName);
				snprintf(best.artist, sizeof(best.artist), "%s", best.appName);
			}
			else
			{
				snprintf(best.title, sizeof(best.title), "%s", best.appName);
				snprintf(best.artist, sizeof(best.artist), "%s", best.isPlaying ? "Playing audio" : "Audio paused");
			}
		}
	}

	if (best.active)
	{
		*out = best;
		return true;
	}
	return false;
}

static bool containsCaseInsensitive(const char *haystack, const char *needle)
{
	if (haystack == NULL || needle == NULL || needle[0] == '\0')
	{
		return false;
	}
	size_t nlen = strlen(needle);
	for (const char *h = haystack; *h != '\0'; h++)
	{
		if (strncasecmp(h, needle, nlen) == 0)
		{
			return true;
		}
	}
	return false;
}

static bool isSameApp(const char *a, const char *b)
{
	if (a == NULL || b == NULL || a[0] == '\0' || b[0] == '\0')
	{
		return false;
	}
	return containsCaseInsensitive(a, b) || containsCaseInsensitive(b, a);
}

bool veilMediaQuery(VeilMediaInfo *out)
{
	if (out == NULL)
	{
		return false;
	}
	memset(out, 0, sizeof(*out));

	VeilMediaInfo mpris;
	bool hasMpris = queryMpris(&mpris);
	if (hasMpris && mpris.isPlaying)
	{
		*out = mpris;
		return true;
	}

	VeilMediaInfo stream;
	bool hasStream = queryPactlStreams(&stream);
	if (hasMpris && hasStream && stream.isPlaying && isSameApp(mpris.appName, stream.appName))
	{
		mpris.isPlaying = true;
		*out = mpris;
		return true;
	}

	if (hasStream && stream.isPlaying)
	{
		*out = stream;
		return true;
	}

	if (hasMpris)
	{
		*out = mpris;
		return true;
	}

	if (hasStream)
	{
		*out = stream;
		return true;
	}

	return false;
}

static void invokeMprisMethod(const VeilMediaInfo *info, const char *method)
{
	VeilMediaInfo target;
	if (info != NULL && info->isMpris && info->busName[0] != '\0')
	{
		target = *info;
	}
	else if (!queryMpris(&target))
	{
		return;
	}

	DBusError err;
	dbus_error_init(&err);
	DBusConnection *conn = dbus_bus_get_private(DBUS_BUS_SESSION, &err);
	if (dbus_error_is_set(&err))
	{
		dbus_error_free(&err);
	}
	if (conn == NULL)
	{
		return;
	}

	DBusMessage *msg = dbus_message_new_method_call(
		target.busName,
		"/org/mpris/MediaPlayer2",
		"org.mpris.MediaPlayer2.Player",
		method
	);
	if (msg != NULL)
	{
		dbus_connection_send(conn, msg, NULL);
		dbus_connection_flush(conn);
		dbus_message_unref(msg);
	}

	dbus_connection_close(conn);
	dbus_connection_unref(conn);
}

void veilMediaTogglePlayPause(const VeilMediaInfo *info)
{
	invokeMprisMethod(info, "PlayPause");
}

void veilMediaNext(const VeilMediaInfo *info)
{
	invokeMprisMethod(info, "Next");
}

void veilMediaPrev(const VeilMediaInfo *info)
{
	invokeMprisMethod(info, "Previous");
}

static void *mediaWorkerThread(void *arg)
{
	(void)arg;
	for (;;)
	{
		pthread_mutex_lock(&gMediaMutex);
		while (gMediaThreadRunning && !gMediaRefreshRequested)
		{
			pthread_cond_wait(&gMediaCond, &gMediaMutex);
		}
		if (!gMediaThreadRunning)
		{
			pthread_mutex_unlock(&gMediaMutex);
			break;
		}
		gMediaRefreshRequested = false;
		pthread_mutex_unlock(&gMediaMutex);

		VeilMediaInfo next;
		veilMediaQuery(&next);

		pthread_mutex_lock(&gMediaMutex);
		gMediaSnapshot = next;
		gMediaSnapshotDirty = true;
		pthread_mutex_unlock(&gMediaMutex);
	}
	return NULL;
}

void veilMediaRequestRefresh(void)
{
	pthread_mutex_lock(&gMediaMutex);
	if (!gMediaThreadStarted)
	{
		gMediaThreadRunning = true;
		if (pthread_create(&gMediaThread, NULL, mediaWorkerThread, NULL) == 0)
		{
			gMediaThreadStarted = true;
		}
		else
		{
			gMediaThreadRunning = false;
		}
	}
	if (gMediaThreadStarted)
	{
		gMediaRefreshRequested = true;
		pthread_cond_signal(&gMediaCond);
	}
	pthread_mutex_unlock(&gMediaMutex);
}

void veilMediaGetCached(VeilMediaInfo *out)
{
	if (out == NULL)
	{
		return;
	}
	pthread_mutex_lock(&gMediaMutex);
	*out = gMediaSnapshot;
	pthread_mutex_unlock(&gMediaMutex);
}

bool veilMediaConsumeSnapshot(VeilMediaInfo *out)
{
	pthread_mutex_lock(&gMediaMutex);
	if (!gMediaSnapshotDirty)
	{
		pthread_mutex_unlock(&gMediaMutex);
		return false;
	}
	if (out != NULL)
	{
		*out = gMediaSnapshot;
	}
	gMediaSnapshotDirty = false;
	pthread_mutex_unlock(&gMediaMutex);
	return true;
}

void veilMediaShutdown(void)
{
	pthread_mutex_lock(&gMediaMutex);
	if (!gMediaThreadStarted)
	{
		pthread_mutex_unlock(&gMediaMutex);
		return;
	}
	gMediaThreadRunning = false;
	pthread_cond_signal(&gMediaCond);
	pthread_mutex_unlock(&gMediaMutex);

	pthread_join(gMediaThread, NULL);

	pthread_mutex_lock(&gMediaMutex);
	gMediaThreadStarted = false;
	pthread_mutex_unlock(&gMediaMutex);
}
