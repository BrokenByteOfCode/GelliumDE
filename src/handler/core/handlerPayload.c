#include "core/handlerPayload.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const int MAX_URI_PATHS = 256;

static char *dupStringLen(const char *src, size_t len)
{
	char *copy = malloc(len + 1);
	if (copy == NULL)
	{
		return NULL;
	}
	if (len > 0)
	{
		memcpy(copy, src, len);
	}
	copy[len] = '\0';
	return copy;
}

static const char *extractBaseName(const char *path)
{
	if (path == NULL || path[0] == '\0')
	{
		return "";
	}
	const char *slash = strrchr(path, '/');
	if (slash == NULL)
	{
		return path;
	}
	if (slash[1] == '\0' && slash > path)
	{
		const char *prev = slash - 1;
		while (prev > path && *prev != '/')
		{
			prev--;
		}
		return (*prev == '/') ? (prev + 1) : prev;
	}
	return slash + 1;
}

static bool isUnreservedPathChar(unsigned char ch)
{
	return (ch >= 'A' && ch <= 'Z')
		|| (ch >= 'a' && ch <= 'z')
		|| (ch >= '0' && ch <= '9')
		|| ch == '/' || ch == '-' || ch == '_' || ch == '.' || ch == '~';
}

static int hexValue(char ch)
{
	if (ch >= '0' && ch <= '9')
	{
		return ch - '0';
	}
	if (ch >= 'a' && ch <= 'f')
	{
		return 10 + (ch - 'a');
	}
	if (ch >= 'A' && ch <= 'F')
	{
		return 10 + (ch - 'A');
	}
	return -1;
}

void handlerPayloadInit(HandlerPayload *payload)
{
	if (payload == NULL)
	{
		return;
	}
	memset(payload, 0, sizeof(*payload));
}

void handlerPayloadDestroy(HandlerPayload *payload)
{
	if (payload == NULL)
	{
		return;
	}
	handlerUriListFree(payload->paths, payload->pathCount);
	free(payload->data);
	memset(payload, 0, sizeof(*payload));
}

bool handlerPayloadClone(const HandlerPayload *src, HandlerPayload *dst)
{
	if (src == NULL || dst == NULL)
	{
		return false;
	}
	handlerPayloadDestroy(dst);
	dst->kind = src->kind;
	snprintf(dst->mimeType, sizeof(dst->mimeType), "%s", src->mimeType);
	snprintf(dst->label, sizeof(dst->label), "%s", src->label);
	dst->primaryIsDir = src->primaryIsDir;
	dst->allowedActions = src->allowedActions;
	dst->defaultAction = src->defaultAction;

	if (src->pathCount > 0 && src->paths != NULL)
	{
		char **pathsCopy = calloc((size_t)src->pathCount, sizeof(char *));
		if (pathsCopy == NULL)
		{
			handlerPayloadDestroy(dst);
			return false;
		}
		for (int i = 0; i < src->pathCount; i++)
		{
			const char *p = src->paths[i] != NULL ? src->paths[i] : "";
			pathsCopy[i] = dupStringLen(p, strlen(p));
			if (pathsCopy[i] == NULL)
			{
				handlerUriListFree(pathsCopy, i);
				handlerPayloadDestroy(dst);
				return false;
			}
		}
		dst->paths = pathsCopy;
		dst->pathCount = src->pathCount;
	}

	if (src->dataLen > 0 && src->data != NULL)
	{
		dst->data = dupStringLen(src->data, src->dataLen);
		if (dst->data == NULL)
		{
			handlerPayloadDestroy(dst);
			return false;
		}
		dst->dataLen = src->dataLen;
	}

	return true;
}

bool handlerPayloadSetFiles(
	HandlerPayload *payload,
	const char *const *paths,
	int count,
	bool primaryIsDir,
	unsigned int allowedActions,
	HandlerDropAction defaultAction
)
{
	if (payload == NULL || paths == NULL || count <= 0)
	{
		return false;
	}
	if (count > MAX_URI_PATHS)
	{
		count = MAX_URI_PATHS;
	}

	handlerPayloadDestroy(payload);
	char **copy = calloc((size_t)count, sizeof(char *));
	if (copy == NULL)
	{
		return false;
	}
	for (int i = 0; i < count; i++)
	{
		const char *p = paths[i] != NULL ? paths[i] : "";
		copy[i] = dupStringLen(p, strlen(p));
		if (copy[i] == NULL)
		{
			handlerUriListFree(copy, i);
			return false;
		}
	}

	payload->kind = HANDLER_PAYLOAD_FILES;
	snprintf(payload->mimeType, sizeof(payload->mimeType), "%s", "text/uri-list");
	payload->paths = copy;
	payload->pathCount = count;
	payload->primaryIsDir = primaryIsDir;
	payload->allowedActions = allowedActions != 0 ? allowedActions : (HANDLER_ACTION_COPY | HANDLER_ACTION_MOVE);
	payload->defaultAction = defaultAction != HANDLER_ACTION_NONE ? defaultAction : HANDLER_ACTION_MOVE;
	snprintf(payload->label, sizeof(payload->label), "%s", extractBaseName(copy[0]));
	return true;
}

bool handlerPayloadSetText(HandlerPayload *payload, const char *text, size_t len)
{
	if (payload == NULL || text == NULL)
	{
		return false;
	}
	handlerPayloadDestroy(payload);
	payload->data = dupStringLen(text, len);
	if (payload->data == NULL)
	{
		return false;
	}
	payload->dataLen = len;
	payload->kind = HANDLER_PAYLOAD_TEXT;
	snprintf(payload->mimeType, sizeof(payload->mimeType), "%s", "text/plain");
	payload->allowedActions = HANDLER_ACTION_COPY;
	payload->defaultAction = HANDLER_ACTION_COPY;

	size_t labelLen = len < (sizeof(payload->label) - 1) ? len : (sizeof(payload->label) - 1);
	size_t out = 0;
	for (size_t i = 0; i < labelLen; i++)
	{
		unsigned char ch = (unsigned char)text[i];
		if (ch == '\r' || ch == '\n' || ch == '\t')
		{
			if (out > 0 && payload->label[out - 1] != ' ')
			{
				payload->label[out++] = ' ';
			}
		}
		else
		{
			payload->label[out++] = (char)ch;
		}
	}
	payload->label[out] = '\0';
	return true;
}

bool handlerPayloadSetApp(HandlerPayload *payload, const char *appId, const char *displayName)
{
	if (payload == NULL || appId == NULL || appId[0] == '\0')
	{
		return false;
	}
	handlerPayloadDestroy(payload);
	size_t idLen = strlen(appId);
	payload->data = dupStringLen(appId, idLen);
	if (payload->data == NULL)
	{
		return false;
	}
	payload->dataLen = idLen;
	payload->kind = HANDLER_PAYLOAD_APP;
	snprintf(payload->mimeType, sizeof(payload->mimeType), "%s", "application/x-gellium-app");
	snprintf(payload->label, sizeof(payload->label), "%s", (displayName != NULL && displayName[0] != '\0') ? displayName : appId);
	payload->allowedActions = HANDLER_ACTION_COPY | HANDLER_ACTION_LINK;
	payload->defaultAction = HANDLER_ACTION_LINK;
	return true;
}

bool handlerPayloadSetCustom(
	HandlerPayload *payload,
	const char *mimeType,
	const void *bytes,
	size_t len,
	const char *label
)
{
	if (payload == NULL || mimeType == NULL || mimeType[0] == '\0')
	{
		return false;
	}
	handlerPayloadDestroy(payload);
	if (len > 0 && bytes != NULL)
	{
		payload->data = malloc(len + 1);
		if (payload->data == NULL)
		{
			return false;
		}
		memcpy(payload->data, bytes, len);
		payload->data[len] = '\0';
		payload->dataLen = len;
	}
	payload->kind = HANDLER_PAYLOAD_CUSTOM;
	snprintf(payload->mimeType, sizeof(payload->mimeType), "%s", mimeType);
	snprintf(payload->label, sizeof(payload->label), "%s", (label != NULL && label[0] != '\0') ? label : mimeType);
	payload->allowedActions = HANDLER_ACTION_COPY | HANDLER_ACTION_MOVE;
	payload->defaultAction = HANDLER_ACTION_COPY;
	return true;
}

void handlerPayloadFormatSummary(const HandlerPayload *payload, char *outBuf, size_t outSize)
{
	if (outBuf == NULL || outSize == 0)
	{
		return;
	}
	if (payload == NULL || payload->kind == HANDLER_PAYLOAD_NONE)
	{
		outBuf[0] = '\0';
		return;
	}
	if (payload->kind == HANDLER_PAYLOAD_FILES && payload->pathCount > 1)
	{
		snprintf(outBuf, outSize, "%s (+%d)", payload->label, payload->pathCount - 1);
		return;
	}
	snprintf(outBuf, outSize, "%s", payload->label);
}

bool handlerUriListEncode(const char *const *paths, int count, char **outBuf, size_t *outLen)
{
	if (paths == NULL || count <= 0 || outBuf == NULL || outLen == NULL)
	{
		return false;
	}

	size_t cap = 128;
	size_t len = 0;
	char *buf = malloc(cap);
	if (buf == NULL)
	{
		return false;
	}

	static const char hex[] = "0123456789ABCDEF";
	for (int i = 0; i < count; i++)
	{
		const char *p = paths[i];
		if (p == NULL || p[0] == '\0')
		{
			continue;
		}
		size_t pLen = strlen(p);
		size_t need = 7 + pLen * 3 + 2 + 1;
		if (len + need > cap)
		{
			size_t nextCap = cap * 2;
			while (nextCap < len + need)
			{
				nextCap *= 2;
			}
			char *grown = realloc(buf, nextCap);
			if (grown == NULL)
			{
				free(buf);
				return false;
			}
			buf = grown;
			cap = nextCap;
		}

		memcpy(buf + len, "file://", 7);
		len += 7;
		for (size_t j = 0; j < pLen; j++)
		{
			unsigned char ch = (unsigned char)p[j];
			if (isUnreservedPathChar(ch))
			{
				buf[len++] = (char)ch;
			}
			else
			{
				buf[len++] = '%';
				buf[len++] = hex[(ch >> 4) & 0x0Fu];
				buf[len++] = hex[ch & 0x0Fu];
			}
		}
		buf[len++] = '\r';
		buf[len++] = '\n';
	}

	buf[len] = '\0';
	*outBuf = buf;
	*outLen = len;
	return len > 0;
}

bool handlerUriListDecode(const char *data, size_t len, char ***outPaths, int *outCount)
{
	if (data == NULL || len == 0 || outPaths == NULL || outCount == NULL)
	{
		return false;
	}

	char **list = NULL;
	int count = 0;
	int cap = 0;
	size_t pos = 0;

	while (pos < len && count < MAX_URI_PATHS)
	{
		size_t lineStart = pos;
		while (pos < len && data[pos] != '\n' && data[pos] != '\r')
		{
			pos++;
		}
		size_t lineEnd = pos;
		while (pos < len && (data[pos] == '\n' || data[pos] == '\r'))
		{
			pos++;
		}

		size_t lineLen = lineEnd - lineStart;
		if (lineLen == 0)
		{
			continue;
		}
		const char *line = data + lineStart;
		if (line[0] == '#')
		{
			continue;
		}

		const char *pathStart = NULL;
		size_t encLen = 0;
		if (lineLen >= 8 && strncmp(line, "file:///", 8) == 0)
		{
			pathStart = line + 7;
			encLen = lineLen - 7;
		}
		else if (lineLen >= 17 && strncmp(line, "file://localhost/", 17) == 0)
		{
			pathStart = line + 16;
			encLen = lineLen - 16;
		}
		else
		{
			continue;
		}

		char *decoded = malloc(encLen + 1);
		if (decoded == NULL)
		{
			handlerUriListFree(list, count);
			return false;
		}

		size_t out = 0;
		bool valid = true;
		for (size_t i = 0; i < encLen; i++)
		{
			unsigned char ch = (unsigned char)pathStart[i];
			if (ch == '%' && i + 2 < encLen)
			{
				int hi = hexValue(pathStart[i + 1]);
				int lo = hexValue(pathStart[i + 2]);
				if (hi >= 0 && lo >= 0)
				{
					unsigned char byte = (unsigned char)((hi << 4) | lo);
					if (byte < 0x20)
					{
						valid = false;
						break;
					}
					decoded[out++] = (char)byte;
					i += 2;
					continue;
				}
			}
			if (ch < 0x20)
			{
				valid = false;
				break;
			}
			decoded[out++] = (char)ch;
		}
		decoded[out] = '\0';

		if (!valid || out == 0)
		{
			free(decoded);
			continue;
		}

		if (count >= cap)
		{
			int nextCap = cap > 0 ? cap * 2 : 8;
			char **grown = realloc(list, (size_t)nextCap * sizeof(char *));
			if (grown == NULL)
			{
				free(decoded);
				handlerUriListFree(list, count);
				return false;
			}
			list = grown;
			cap = nextCap;
		}
		list[count++] = decoded;
	}

	if (count == 0)
	{
		free(list);
		return false;
	}

	*outPaths = list;
	*outCount = count;
	return true;
}

void handlerUriListFree(char **paths, int count)
{
	if (paths == NULL)
	{
		return;
	}
	for (int i = 0; i < count; i++)
	{
		free(paths[i]);
	}
	free(paths);
}
