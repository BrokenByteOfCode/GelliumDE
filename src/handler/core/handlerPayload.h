#ifndef HANDLER_PAYLOAD_H
#define HANDLER_PAYLOAD_H

#include <stdbool.h>
#include <stddef.h>

typedef enum
{
	HANDLER_PAYLOAD_NONE = 0,
	HANDLER_PAYLOAD_FILES = 1u << 0,
	HANDLER_PAYLOAD_TEXT = 1u << 1,
	HANDLER_PAYLOAD_APP = 1u << 2,
	HANDLER_PAYLOAD_CUSTOM = 1u << 3
} HandlerPayloadKind;

typedef enum
{
	HANDLER_ACTION_NONE = 0,
	HANDLER_ACTION_COPY = 1u << 0,
	HANDLER_ACTION_MOVE = 1u << 1,
	HANDLER_ACTION_LINK = 1u << 2
} HandlerDropAction;

typedef struct
{
	HandlerPayloadKind kind;
	char mimeType[128];
	char **paths;
	int pathCount;
	char *data;
	size_t dataLen;
	char label[256];
	bool primaryIsDir;
	unsigned int allowedActions;
	HandlerDropAction defaultAction;
} HandlerPayload;

void handlerPayloadInit(HandlerPayload *payload);
void handlerPayloadDestroy(HandlerPayload *payload);
bool handlerPayloadClone(const HandlerPayload *src, HandlerPayload *dst);
bool handlerPayloadSetFiles(
	HandlerPayload *payload,
	const char *const *paths,
	int count,
	bool primaryIsDir,
	unsigned int allowedActions,
	HandlerDropAction defaultAction
);
bool handlerPayloadSetText(HandlerPayload *payload, const char *text, size_t len);
bool handlerPayloadSetApp(HandlerPayload *payload, const char *appId, const char *displayName);
bool handlerPayloadSetCustom(
	HandlerPayload *payload,
	const char *mimeType,
	const void *bytes,
	size_t len,
	const char *label
);
void handlerPayloadFormatSummary(const HandlerPayload *payload, char *outBuf, size_t outSize);

bool handlerUriListEncode(const char *const *paths, int count, char **outBuf, size_t *outLen);
bool handlerUriListDecode(const char *data, size_t len, char ***outPaths, int *outCount);
void handlerUriListFree(char **paths, int count);

#endif
