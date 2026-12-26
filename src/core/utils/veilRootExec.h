#ifndef VEIL_ROOT_EXEC_H
#define VEIL_ROOT_EXEC_H

#include <stdbool.h>
#include <stddef.h>

typedef enum
{
	VEIL_ROOT_OK = 0,
	VEIL_ROOT_AUTH_FAILED,
	VEIL_ROOT_NOT_FOUND,
	VEIL_ROOT_TIMEOUT,
	VEIL_ROOT_CMD_FAILED
} VeilRootResult;

void veilRootZeroMemory(void *ptr, size_t len);
int veilRootBuildSudoArgv(const char *const *cmdArgv, const char **outArgv, int maxOut);
bool veilRootIsAuthError(const char *stderrText);
VeilRootResult veilRootExecArgv(
	const char *password,
	const char *const *cmdArgv,
	char *errBuf,
	size_t errSize,
	int timeoutMs
);

#endif
