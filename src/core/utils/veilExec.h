#ifndef VEIL_EXEC_H
#define VEIL_EXEC_H

#include <stdbool.h>

void veilExecSpawnDetached(const char *command);
void veilExecSpawnArgv(char *const argv[]);
void veilExecSpawnArgvInDir(char *const argv[], const char *workingDir);
bool veilExecFindInPath(const char *name, char *pathOut, int pathSize);
bool veilExecRunCapture(const char *command, char *output, int outputSize);
bool veilExecRunArgvCapture(char *const argv[], char *output, int outputSize);
int veilIpcCreateServer(char *socketPathOut, int pathSize);
bool veilIpcReadCommand(int serverFd, char *cmdOut, int cmdSize);
int veilIpcAcceptCommand(int serverFd, char *cmdOut, int cmdSize);
void veilIpcReplyAndClose(int clientFd, const char *reply);
bool veilIpcSend(const char *cmd);
void veilIpcCloseServer(int serverFd, const char *socketPath);

#endif
