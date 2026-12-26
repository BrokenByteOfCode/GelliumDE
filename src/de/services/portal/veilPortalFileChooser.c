#define _POSIX_C_SOURCE 200809L

#include "veilPortalFileChooser.h"

#include <errno.h>
#include <libgen.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define PORTAL_FILE_CHOOSER_IFACE "org.freedesktop.impl.portal.FileChooser"
#define PORTAL_FC_MAX_URIS 256
#define PORTAL_FC_URI_MAX 8192
#define PORTAL_FC_MAX_FILTERS 16

typedef struct
{
	char label[96];
	char spec[1024];
} FileChooserFilter;

typedef struct
{
	bool isSave;
	bool multiple;
	bool directory;
	char title[128];
	char acceptLabel[64];
	char currentDir[4096];
	char currentName[256];
	FileChooserFilter filters[PORTAL_FC_MAX_FILTERS];
	int filterCount;
	int activeFilter;
	bool hasCurrentFilter;
	FileChooserFilter currentFilter;
} FileChooserRequest;

static bool parsePortalFilterStruct(DBusMessageIter *structIter, FileChooserFilter *out)
{
	memset(out, 0, sizeof(*out));
	if (dbus_message_iter_get_arg_type(structIter) != DBUS_TYPE_STRUCT)
	{
		return false;
	}
	DBusMessageIter fields;
	dbus_message_iter_recurse(structIter, &fields);
	if (dbus_message_iter_get_arg_type(&fields) != DBUS_TYPE_STRING)
	{
		return false;
	}
	const char *label = NULL;
	dbus_message_iter_get_basic(&fields, &label);
	if (label != NULL)
	{
		snprintf(out->label, sizeof(out->label), "%s", label);
	}
	dbus_message_iter_next(&fields);
	if (dbus_message_iter_get_arg_type(&fields) != DBUS_TYPE_ARRAY)
	{
		return false;
	}

	char patterns[896];
	patterns[0] = '\0';
	size_t pLen = 0;

	DBusMessageIter arr;
	dbus_message_iter_recurse(&fields, &arr);
	while (dbus_message_iter_get_arg_type(&arr) == DBUS_TYPE_STRUCT)
	{
		DBusMessageIter patStruct;
		dbus_message_iter_recurse(&arr, &patStruct);
		if (dbus_message_iter_get_arg_type(&patStruct) == DBUS_TYPE_UINT32)
		{
			dbus_uint32_t kind = 0;
			dbus_message_iter_get_basic(&patStruct, &kind);
			dbus_message_iter_next(&patStruct);
			if (dbus_message_iter_get_arg_type(&patStruct) == DBUS_TYPE_STRING)
			{
				const char *pat = NULL;
				dbus_message_iter_get_basic(&patStruct, &pat);
				if (pat != NULL && pat[0] != '\0')
				{
					int n = snprintf(
						patterns + pLen,
						sizeof(patterns) - pLen,
						"%s%s%s",
						pLen > 0 ? ";" : "",
						kind == 1 ? "mime:" : "",
						pat
					);
					if (n > 0 && pLen + (size_t)n < sizeof(patterns))
					{
						pLen += (size_t)n;
					}
				}
			}
		}
		dbus_message_iter_next(&arr);
	}

	if (patterns[0] == '\0')
	{
		return false;
	}
	if (out->label[0] != '\0')
	{
		snprintf(out->spec, sizeof(out->spec), "%s\x1f%s", out->label, patterns);
	}
	else
	{
		snprintf(out->spec, sizeof(out->spec), "%s", patterns);
	}
	return true;
}

static void readByteArrayPath(DBusMessageIter *variant, char *outPath, size_t outSize)
{
	if (dbus_message_iter_get_arg_type(variant) != DBUS_TYPE_ARRAY ||
		dbus_message_iter_get_element_type(variant) != DBUS_TYPE_BYTE)
	{
		return;
	}
	DBusMessageIter arr;
	dbus_message_iter_recurse(variant, &arr);
	const uint8_t *bytes = NULL;
	int count = 0;
	dbus_message_iter_get_fixed_array(&arr, &bytes, &count);
	if (bytes != NULL && count > 0)
	{
		size_t copyLen = (size_t)count;
		if (copyLen >= outSize)
		{
			copyLen = outSize - 1;
		}
		memcpy(outPath, bytes, copyLen);
		outPath[copyLen] = '\0';
	}
}

static bool parseFileChooserRequest(DBusMessage *message, bool isSave, FileChooserRequest *req)
{
	memset(req, 0, sizeof(*req));
	req->isSave = isSave;

	DBusMessageIter iter;
	if (!dbus_message_iter_init(message, &iter))
	{
		return false;
	}
	if (dbus_message_iter_get_arg_type(&iter) != DBUS_TYPE_OBJECT_PATH)
	{
		return false;
	}
	dbus_message_iter_next(&iter);

	if (dbus_message_iter_get_arg_type(&iter) != DBUS_TYPE_STRING)
	{
		return false;
	}
	dbus_message_iter_next(&iter);

	if (dbus_message_iter_get_arg_type(&iter) != DBUS_TYPE_STRING)
	{
		return false;
	}
	dbus_message_iter_next(&iter);

	if (dbus_message_iter_get_arg_type(&iter) != DBUS_TYPE_STRING)
	{
		return false;
	}
	const char *title = NULL;
	dbus_message_iter_get_basic(&iter, &title);
	if (title != NULL && title[0] != '\0')
	{
		snprintf(req->title, sizeof(req->title), "%s", title);
	}
	dbus_message_iter_next(&iter);

	if (dbus_message_iter_get_arg_type(&iter) != DBUS_TYPE_ARRAY)
	{
		return true;
	}

	DBusMessageIter dict;
	dbus_message_iter_recurse(&iter, &dict);
	while (dbus_message_iter_get_arg_type(&dict) == DBUS_TYPE_DICT_ENTRY)
	{
		DBusMessageIter entry;
		dbus_message_iter_recurse(&dict, &entry);
		const char *key = NULL;
		if (dbus_message_iter_get_arg_type(&entry) == DBUS_TYPE_STRING)
		{
			dbus_message_iter_get_basic(&entry, &key);
			dbus_message_iter_next(&entry);
			if (key != NULL && dbus_message_iter_get_arg_type(&entry) == DBUS_TYPE_VARIANT)
			{
				DBusMessageIter var;
				dbus_message_iter_recurse(&entry, &var);
				int vtype = dbus_message_iter_get_arg_type(&var);
				if (strcmp(key, "multiple") == 0 && vtype == DBUS_TYPE_BOOLEAN)
				{
					dbus_bool_t b = FALSE;
					dbus_message_iter_get_basic(&var, &b);
					req->multiple = (b != FALSE);
				}
				else if (strcmp(key, "directory") == 0 && vtype == DBUS_TYPE_BOOLEAN)
				{
					dbus_bool_t b = FALSE;
					dbus_message_iter_get_basic(&var, &b);
					req->directory = (b != FALSE);
				}
				else if (strcmp(key, "accept_label") == 0 && vtype == DBUS_TYPE_STRING)
				{
					const char *lbl = NULL;
					dbus_message_iter_get_basic(&var, &lbl);
					if (lbl != NULL)
					{
						snprintf(req->acceptLabel, sizeof(req->acceptLabel), "%s", lbl);
					}
				}
				else if (strcmp(key, "current_name") == 0 && vtype == DBUS_TYPE_STRING)
				{
					const char *name = NULL;
					dbus_message_iter_get_basic(&var, &name);
					if (name != NULL)
					{
						snprintf(req->currentName, sizeof(req->currentName), "%s", name);
					}
				}
				else if (strcmp(key, "current_folder") == 0)
				{
					readByteArrayPath(&var, req->currentDir, sizeof(req->currentDir));
				}
				else if (strcmp(key, "filters") == 0 && vtype == DBUS_TYPE_ARRAY)
				{
					DBusMessageIter filtArr;
					dbus_message_iter_recurse(&var, &filtArr);
					while (dbus_message_iter_get_arg_type(&filtArr) == DBUS_TYPE_STRUCT && req->filterCount < PORTAL_FC_MAX_FILTERS)
					{
						FileChooserFilter parsed;
						if (parsePortalFilterStruct(&filtArr, &parsed))
						{
							req->filters[req->filterCount++] = parsed;
						}
						dbus_message_iter_next(&filtArr);
					}
				}
				else if (strcmp(key, "current_filter") == 0 && vtype == DBUS_TYPE_STRUCT)
				{
					if (parsePortalFilterStruct(&var, &req->currentFilter))
					{
						req->hasCurrentFilter = true;
					}
				}
				else if (strcmp(key, "current_file") == 0 && req->currentDir[0] == '\0')
				{
					char filePath[4096];
					filePath[0] = '\0';
					readByteArrayPath(&var, filePath, sizeof(filePath));
					if (filePath[0] != '\0')
					{
						char dirCopy[4096];
						snprintf(dirCopy, sizeof(dirCopy), "%s", filePath);
						snprintf(req->currentDir, sizeof(req->currentDir), "%s", dirname(dirCopy));
						if (req->currentName[0] == '\0')
						{
							char baseCopy[4096];
							snprintf(baseCopy, sizeof(baseCopy), "%s", filePath);
							snprintf(req->currentName, sizeof(req->currentName), "%s", basename(baseCopy));
						}
					}
				}
			}
		}
		dbus_message_iter_next(&dict);
	}
	if (req->hasCurrentFilter)
	{
		bool found = false;
		for (int i = 0; i < req->filterCount; i++)
		{
			if (strcmp(req->filters[i].spec, req->currentFilter.spec) == 0)
			{
				req->activeFilter = i;
				found = true;
				break;
			}
		}
		if (!found && req->filterCount < PORTAL_FC_MAX_FILTERS)
		{
			req->activeFilter = req->filterCount;
			req->filters[req->filterCount++] = req->currentFilter;
		}
	}
	return true;
}

static const char *resolveCanOpenerBinary(char *siblingBuf, size_t siblingBufSize)
{
	const char *envBin = getenv("GELLIUM_CANOPENER_BIN");
	if (envBin != NULL && envBin[0] != '\0' && access(envBin, X_OK) == 0)
	{
		return envBin;
	}

	char selfExe[4096];
	ssize_t len = readlink("/proc/self/exe", selfExe, sizeof(selfExe) - 1);
	if (len > 0)
	{
		selfExe[len] = '\0';
		char *dir = dirname(selfExe);
		int n = snprintf(siblingBuf, siblingBufSize, "%s/gellium-canopener", dir);
		if (n > 0 && (size_t)n < siblingBufSize && access(siblingBuf, X_OK) == 0)
		{
			return siblingBuf;
		}
	}

#ifdef GELLIUM_CANOPENER_BIN
	if (access(GELLIUM_CANOPENER_BIN, X_OK) == 0)
	{
		return GELLIUM_CANOPENER_BIN;
	}
#endif
	return "gellium-canopener";
}

static uint32_t runCanOpener(const FileChooserRequest *req, char uris[PORTAL_FC_MAX_URIS][PORTAL_FC_URI_MAX], int *uriCountOut)
{
	*uriCountOut = 0;
	int pipeFds[2];
	if (pipe(pipeFds) != 0)
	{
		return 2;
	}

	pid_t pid = fork();
	if (pid < 0)
	{
		close(pipeFds[0]);
		close(pipeFds[1]);
		return 2;
	}

	if (pid == 0)
	{
		close(pipeFds[0]);
		dup2(pipeFds[1], STDOUT_FILENO);
		close(pipeFds[1]);

		char siblingBuf[4096];
		const char *bin = resolveCanOpenerBinary(siblingBuf, sizeof(siblingBuf));
		const char *argv[64];
		char activeFilterBuf[16];
		int argc = 0;
		argv[argc++] = bin;
		argv[argc++] = "--mode";
		argv[argc++] = req->isSave ? "save" : (req->directory ? "dir" : "open");
		argv[argc++] = "--print-uri";
		if (req->multiple && !req->isSave)
		{
			argv[argc++] = "--multiple";
		}
		if (req->title[0] != '\0')
		{
			argv[argc++] = "--title";
			argv[argc++] = req->title;
		}
		if (req->acceptLabel[0] != '\0')
		{
			argv[argc++] = "--accept-label";
			argv[argc++] = req->acceptLabel;
		}
		if (req->currentDir[0] != '\0')
		{
			argv[argc++] = "--dir";
			argv[argc++] = req->currentDir;
		}
		if (req->isSave && req->currentName[0] != '\0')
		{
			argv[argc++] = "--name";
			argv[argc++] = req->currentName;
		}
		for (int i = 0; i < req->filterCount && argc + 2 < 62; i++)
		{
			argv[argc++] = "--filter";
			argv[argc++] = req->filters[i].spec;
		}
		if (req->filterCount > 0 && req->activeFilter > 0 && argc + 2 < 64)
		{
			snprintf(activeFilterBuf, sizeof(activeFilterBuf), "%d", req->activeFilter);
			argv[argc++] = "--active-filter";
			argv[argc++] = activeFilterBuf;
		}
		argv[argc] = NULL;
		execvp(bin, (char *const *)argv);
		_exit(127);
	}

	close(pipeFds[1]);
	FILE *stream = fdopen(pipeFds[0], "r");
	if (stream != NULL)
	{
		char line[PORTAL_FC_URI_MAX];
		while (*uriCountOut < PORTAL_FC_MAX_URIS && fgets(line, sizeof(line), stream) != NULL)
		{
			line[strcspn(line, "\r\n")] = '\0';
			if (line[0] != '\0')
			{
				snprintf(uris[*uriCountOut], PORTAL_FC_URI_MAX, "%s", line);
				(*uriCountOut)++;
			}
		}
		fclose(stream);
	}
	else
	{
		close(pipeFds[0]);
	}

	int status = 0;
	while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
	{
	}
	if (!WIFEXITED(status))
	{
		return 2;
	}
	if (WEXITSTATUS(status) == 0 && *uriCountOut > 0)
	{
		return 0;
	}
	if (WEXITSTATUS(status) == 127)
	{
		return 2;
	}
	return 1;
}

static DBusMessage *buildFileChooserReply(DBusMessage *message, uint32_t response, const char uris[PORTAL_FC_MAX_URIS][PORTAL_FC_URI_MAX], int uriCount)
{
	DBusMessage *reply = dbus_message_new_method_return(message);
	if (reply == NULL)
	{
		return NULL;
	}

	DBusMessageIter iter;
	DBusMessageIter dict;
	dbus_message_iter_init_append(reply, &iter);
	dbus_uint32_t resp = response;
	bool ok = dbus_message_iter_append_basic(&iter, DBUS_TYPE_UINT32, &resp) &&
		dbus_message_iter_open_container(&iter, DBUS_TYPE_ARRAY, "{sv}", &dict);

	if (ok && response == 0 && uriCount > 0)
	{
		DBusMessageIter entry;
		DBusMessageIter variant;
		DBusMessageIter arr;
		const char *urisKey = "uris";
		ok = dbus_message_iter_open_container(&dict, DBUS_TYPE_DICT_ENTRY, NULL, &entry) &&
			dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &urisKey) &&
			dbus_message_iter_open_container(&entry, DBUS_TYPE_VARIANT, "as", &variant) &&
			dbus_message_iter_open_container(&variant, DBUS_TYPE_ARRAY, "s", &arr);
		for (int i = 0; ok && i < uriCount; i++)
		{
			const char *u = uris[i];
			ok = dbus_message_iter_append_basic(&arr, DBUS_TYPE_STRING, &u);
		}
		ok = ok &&
			dbus_message_iter_close_container(&variant, &arr) &&
			dbus_message_iter_close_container(&entry, &variant) &&
			dbus_message_iter_close_container(&dict, &entry);
	}

	if (!ok || !dbus_message_iter_close_container(&iter, &dict))
	{
		dbus_message_unref(reply);
		return NULL;
	}
	return reply;
}

DBusMessage *veilPortalHandleFileChooserMessage(DBusMessage *message)
{
	bool isOpen = dbus_message_is_method_call(message, PORTAL_FILE_CHOOSER_IFACE, "OpenFile");
	bool isSave = dbus_message_is_method_call(message, PORTAL_FILE_CHOOSER_IFACE, "SaveFile");
	if (!isOpen && !isSave)
	{
		return NULL;
	}

	FileChooserRequest req;
	if (!parseFileChooserRequest(message, isSave, &req))
	{
		return dbus_message_new_error(message, DBUS_ERROR_INVALID_ARGS, "Invalid FileChooser arguments");
	}

	char (*uris)[PORTAL_FC_URI_MAX] = calloc(PORTAL_FC_MAX_URIS, sizeof(*uris));
	if (uris == NULL)
	{
		return dbus_message_new_error(message, DBUS_ERROR_NO_MEMORY, "Out of memory");
	}
	int uriCount = 0;
	uint32_t response = runCanOpener(&req, uris, &uriCount);
	DBusMessage *reply = buildFileChooserReply(message, response, uris, uriCount);
	free(uris);
	return reply;
}

DBusMessage *veilPortalHandleFileChooserProperties(DBusMessage *message)
{
	const char *interfaceName = NULL;
	const char *propertyName = NULL;
	DBusError error;
	dbus_error_init(&error);

	if (dbus_message_is_method_call(message, "org.freedesktop.DBus.Properties", "Get"))
	{
		if (!dbus_message_get_args(message, &error, DBUS_TYPE_STRING, &interfaceName, DBUS_TYPE_STRING, &propertyName, DBUS_TYPE_INVALID))
		{
			dbus_error_free(&error);
			return NULL;
		}
		if (strcmp(interfaceName, PORTAL_FILE_CHOOSER_IFACE) != 0)
		{
			return NULL;
		}
		if (strcmp(propertyName, "version") != 0)
		{
			return dbus_message_new_error(message, DBUS_ERROR_UNKNOWN_PROPERTY, "Unknown FileChooser property");
		}
		DBusMessage *reply = dbus_message_new_method_return(message);
		if (reply == NULL)
		{
			return NULL;
		}
		DBusMessageIter iter;
		DBusMessageIter var;
		dbus_uint32_t ver = 4;
		dbus_message_iter_init_append(reply, &iter);
		if (!dbus_message_iter_open_container(&iter, DBUS_TYPE_VARIANT, "u", &var) ||
			!dbus_message_iter_append_basic(&var, DBUS_TYPE_UINT32, &ver) ||
			!dbus_message_iter_close_container(&iter, &var))
		{
			dbus_message_unref(reply);
			return NULL;
		}
		return reply;
	}

	if (dbus_message_is_method_call(message, "org.freedesktop.DBus.Properties", "GetAll"))
	{
		if (!dbus_message_get_args(message, &error, DBUS_TYPE_STRING, &interfaceName, DBUS_TYPE_INVALID))
		{
			dbus_error_free(&error);
			return NULL;
		}
		if (strcmp(interfaceName, PORTAL_FILE_CHOOSER_IFACE) != 0)
		{
			return NULL;
		}
		DBusMessage *reply = dbus_message_new_method_return(message);
		if (reply == NULL)
		{
			return NULL;
		}
		DBusMessageIter iter;
		DBusMessageIter dict;
		DBusMessageIter entry;
		DBusMessageIter var;
		const char *key = "version";
		dbus_uint32_t ver = 4;
		dbus_message_iter_init_append(reply, &iter);
		if (!dbus_message_iter_open_container(&iter, DBUS_TYPE_ARRAY, "{sv}", &dict) ||
			!dbus_message_iter_open_container(&dict, DBUS_TYPE_DICT_ENTRY, NULL, &entry) ||
			!dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &key) ||
			!dbus_message_iter_open_container(&entry, DBUS_TYPE_VARIANT, "u", &var) ||
			!dbus_message_iter_append_basic(&var, DBUS_TYPE_UINT32, &ver) ||
			!dbus_message_iter_close_container(&entry, &var) ||
			!dbus_message_iter_close_container(&dict, &entry) ||
			!dbus_message_iter_close_container(&iter, &dict))
		{
			dbus_message_unref(reply);
			return NULL;
		}
		return reply;
	}

	return NULL;
}
