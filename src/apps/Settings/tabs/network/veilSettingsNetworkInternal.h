#ifndef VEIL_SETTINGS_NETWORK_INTERNAL_H
#define VEIL_SETTINGS_NETWORK_INTERNAL_H

#include "veilSettingsNetwork.h"
#include "veilSettingsNetworkBackend.h"
#include "ui/veilUi.h"
#include "utils/veilAnim.h"

#include <pthread.h>

#define NET_MAX_HITS 128

typedef enum
{
	NET_HIT_NONE = 0,
	NET_HIT_SCAN,
	NET_HIT_WIFI_TOGGLE,
	NET_HIT_DEV_CONNECT,
	NET_HIT_DEV_DISCONNECT,
	NET_HIT_AP_CONNECT,
	NET_HIT_AP_DISCONNECT,
	NET_HIT_SAVED_TOGGLE,
	NET_HIT_SAVED_FORGET,
	NET_HIT_PW_CONNECT,
	NET_HIT_PW_CANCEL,
	NET_HIT_PW_INPUT
} NetHitKind;

typedef struct
{
	NetHitKind kind;
	int index;
	VeilRect rect;
} NetHitBox;

typedef enum
{
	NET_TASK_NONE = 0,
	NET_TASK_REFRESH,
	NET_TASK_RESCAN,
	NET_TASK_TOGGLE_WIFI,
	NET_TASK_CONNECT_WIFI,
	NET_TASK_DISCONNECT_DEV,
	NET_TASK_CONN_UP,
	NET_TASK_CONN_DOWN,
	NET_TASK_CONN_DELETE,
	NET_TASK_ROOT_LINK_UP,
	NET_TASK_ROOT_LINK_DOWN,
	NET_TASK_ROOT_WIFI_TOGGLE
} NetTaskKind;

typedef enum
{
	NET_MODAL_NONE = 0,
	NET_MODAL_WIFI_PW,
	NET_MODAL_ROOT_AUTH
} NetModalKind;

typedef struct
{
	pthread_mutex_t mu;
	bool workerRunning;
	bool hasNewSnapshot;
	bool busy;
	NmSnapshot snap;
	NmSnapshot pendingSnap;
	char statusMsg[192];
	bool statusIsError;

	VeilSmoothScroll scroll;
	double totalContentH;
	VeilSpring wifiToggleSpring;
	bool draggingWifiToggle;
	double dragStartX;
	double dragLastX;
	double dragBaseVal;
	bool dragMoved;

	NetHitBox hits[NET_MAX_HITS];
	int hitCount;
	int hoveredHit;

	bool pwModalOpen;
	NetModalKind modalKind;
	NetTaskKind modalPendingTask;
	bool modalPendingFlag;
	char pwTargetSsid[128];
	char modalSubtitle[192];
	VeilInput pwInput;
} NetTabState;

NetTabState *veilSettingsNetworkState(void);
void veilSettingsNetworkDispatchTask(
	NetTaskKind kind,
	bool flagVal,
	const char *arg1,
	const char *arg2
);
void veilSettingsNetworkClosePwModal(VeilState *state);
void veilSettingsNetworkOpenPwModal(const VeilState *state, const char *ssid);
void veilSettingsNetworkOpenRootModal(
	const VeilState *state,
	NetTaskKind task,
	bool flagVal,
	const char *targetArg,
	const char *subtitle
);
void veilSettingsNetworkClearStatus(void);

#endif
