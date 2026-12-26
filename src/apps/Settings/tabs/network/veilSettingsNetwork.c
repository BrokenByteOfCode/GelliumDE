#include "veilSettingsNetworkInternal.h"
#include "state/veilState.h"
#include "veilSettingsUiHelpers.h"
#include "renderer/veilRenderer.h"
#include "utils/veilRootExec.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct
{
	NetTaskKind kind;
	bool flagVal;
	char arg1[128];
	char arg2[128];
} NetTaskArgs;

static NetTabState gNet;
static bool gNetInited = false;

NetTabState *veilSettingsNetworkState(void)
{
	return &gNet;
}

static void addHit(NetHitKind kind, int index, double x, double y, double w, double h)
{
	if (gNet.hitCount >= NET_MAX_HITS)
	{
		return;
	}
	NetHitBox *hb = &gNet.hits[gNet.hitCount++];
	hb->kind = kind;
	hb->index = index;
	hb->rect = (VeilRect){ x, y, w, h };
}

static void *networkWorkerMain(void *ptr)
{
	NetTaskArgs *args = (NetTaskArgs *)ptr;
	char err[192];
	err[0] = '\0';
	bool ok = true;
	bool rescan = false;

	pthread_mutex_lock(&gNet.mu);
	NetManagerKind backend = gNet.snap.backend;
	char wifiDev[64];
	snprintf(wifiDev, sizeof(wifiDev), "%s", gNet.snap.primaryWifiDev);
	pthread_mutex_unlock(&gNet.mu);

	switch (args->kind)
	{
		case NET_TASK_RESCAN:
			rescan = true;
			break;
		case NET_TASK_TOGGLE_WIFI:
			ok = (backend == NET_MGR_NMCLI)
				? nmSetWifiEnabled(args->flagVal, err, sizeof(err))
				: nmAltSetWifiEnabled(backend, wifiDev, args->flagVal, err, sizeof(err));
			break;
		case NET_TASK_CONNECT_WIFI:
			ok = (backend == NET_MGR_NMCLI)
				? nmConnectWifi(args->arg1, args->arg2, args->flagVal, err, sizeof(err))
				: nmAltConnectWifi(backend, wifiDev, args->arg1, args->arg2, args->flagVal, err, sizeof(err));
			veilRootZeroMemory(args->arg2, sizeof(args->arg2));
			break;
		case NET_TASK_DISCONNECT_DEV:
			ok = (backend == NET_MGR_NMCLI)
				? nmDisconnectDevice(args->arg1, err, sizeof(err))
				: nmAltDisconnectDevice(backend, args->arg1, err, sizeof(err));
			break;
		case NET_TASK_CONN_UP:
			ok = (backend == NET_MGR_NMCLI)
				? nmConnectionAction("up", args->arg1, err, sizeof(err))
				: nmAltConnectionAction(backend, "up", args->arg1, err, sizeof(err));
			break;
		case NET_TASK_CONN_DOWN:
			ok = (backend == NET_MGR_NMCLI)
				? nmConnectionAction("down", args->arg1, err, sizeof(err))
				: nmAltConnectionAction(backend, "down", args->arg1, err, sizeof(err));
			break;
		case NET_TASK_CONN_DELETE:
			ok = (backend == NET_MGR_NMCLI)
				? nmConnectionAction("delete", args->arg1, err, sizeof(err))
				: nmAltConnectionAction(backend, "delete", args->arg1, err, sizeof(err));
			break;
		case NET_TASK_ROOT_LINK_UP:
			ok = nmRootSetLinkState(args->arg1, true, args->arg2, err, sizeof(err), NULL);
			veilRootZeroMemory(args->arg2, sizeof(args->arg2));
			break;
		case NET_TASK_ROOT_LINK_DOWN:
			ok = nmRootSetLinkState(args->arg1, false, args->arg2, err, sizeof(err), NULL);
			veilRootZeroMemory(args->arg2, sizeof(args->arg2));
			break;
		case NET_TASK_ROOT_WIFI_TOGGLE:
			ok = nmRootSetWifiRadio(args->flagVal, args->arg2, err, sizeof(err), NULL);
			veilRootZeroMemory(args->arg2, sizeof(args->arg2));
			break;
		case NET_TASK_REFRESH:
		default:
			break;
	}

	NmSnapshot snap;
	bool queried = (backend != NET_MGR_NMCLI && backend != NET_MGR_NONE)
		? nmAltQuerySnapshot(backend, &snap, rescan)
		: nmQuerySnapshot(&snap, rescan);

	pthread_mutex_lock(&gNet.mu);
	if (queried)
	{
		gNet.pendingSnap = snap;
		gNet.hasNewSnapshot = true;
	}
	if (!ok && err[0] != '\0')
	{
		snprintf(gNet.statusMsg, sizeof(gNet.statusMsg), "%s", err);
		gNet.statusIsError = true;
	}
	else if (args->kind == NET_TASK_CONNECT_WIFI && ok)
	{
		snprintf(gNet.statusMsg, sizeof(gNet.statusMsg), "Connected to %s.", args->arg1);
		gNet.statusIsError = false;
	}
	else if (args->kind == NET_TASK_CONN_DELETE && ok)
	{
		snprintf(gNet.statusMsg, sizeof(gNet.statusMsg), "%s", "Connection removed.");
		gNet.statusIsError = false;
	}
	else if (!queried && args->kind == NET_TASK_REFRESH)
	{
		snprintf(gNet.statusMsg, sizeof(gNet.statusMsg), "%s", "Failed to query network status.");
		gNet.statusIsError = true;
	}
	gNet.busy = false;
	gNet.workerRunning = false;
	pthread_mutex_unlock(&gNet.mu);

	free(args);
	return NULL;
}

void veilSettingsNetworkDispatchTask(
	NetTaskKind kind,
	bool flagVal,
	const char *arg1,
	const char *arg2
)
{
	if (!gNetInited)
	{
		return;
	}
	pthread_mutex_lock(&gNet.mu);
	if (gNet.workerRunning)
	{
		pthread_mutex_unlock(&gNet.mu);
		return;
	}
	NetTaskArgs *args = calloc(1, sizeof(*args));
	if (args == NULL)
	{
		pthread_mutex_unlock(&gNet.mu);
		return;
	}
	args->kind = kind;
	args->flagVal = flagVal;
	if (arg1 != NULL)
	{
		snprintf(args->arg1, sizeof(args->arg1), "%s", arg1);
	}
	if (arg2 != NULL)
	{
		snprintf(args->arg2, sizeof(args->arg2), "%s", arg2);
	}
	gNet.busy = true;
	gNet.workerRunning = true;
	pthread_t tid;
	pthread_attr_t attr;
	pthread_attr_init(&attr);
	pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
	if (pthread_create(&tid, &attr, networkWorkerMain, args) != 0)
	{
		gNet.busy = false;
		gNet.workerRunning = false;
		free(args);
	}
	pthread_attr_destroy(&attr);
	pthread_mutex_unlock(&gNet.mu);
}

void veilSettingsNetworkInit(void)
{
	if (gNetInited)
	{
		return;
	}
	memset(&gNet, 0, sizeof(gNet));
	pthread_mutex_init(&gNet.mu, NULL);
	veilScrollInit(&gNet.scroll, 0.22);
	veilSpringInit(&gNet.wifiToggleSpring, 0.0, 520.0, 29.0);
	veilInputInit(&gNet.pwInput, VEIL_INPUT_STYLE_FIELD, "Wi-Fi password");
	gNet.pwInput.fontSize = 12.5;
	gNet.pwInput.maxLength = 127;
	veilInputSetMaskChar(&gNet.pwInput, '*');
	gNet.hoveredHit = -1;
	gNetInited = true;
}

void veilSettingsNetworkReset(void)
{
	if (!gNetInited)
	{
		return;
	}
	gNet.hoveredHit = -1;
	gNet.draggingWifiToggle = false;
}

void veilSettingsNetworkShutdown(void)
{
	if (!gNetInited)
	{
		return;
	}
	veilRootZeroMemory(gNet.pwInput.text, sizeof(gNet.pwInput.text));
	pthread_mutex_lock(&gNet.mu);
	bool running = gNet.workerRunning;
	pthread_mutex_unlock(&gNet.mu);
	if (!running)
	{
		pthread_mutex_destroy(&gNet.mu);
		gNetInited = false;
	}
}

void veilSettingsNetworkRefresh(const VeilState *state)
{
	if (state != NULL && state->renderer != NULL)
	{
		veilInputSetFont(&gNet.pwInput, veilRendererGetFont(state->renderer), state->tokens.fontFamily);
	}
	veilSettingsNetworkDispatchTask(NET_TASK_REFRESH, false, NULL, NULL);
}

bool veilSettingsNetworkHasModal(void)
{
	return gNet.pwModalOpen;
}

void veilSettingsNetworkClearStatus(void)
{
	pthread_mutex_lock(&gNet.mu);
	gNet.statusMsg[0] = '\0';
	gNet.statusIsError = false;
	pthread_mutex_unlock(&gNet.mu);
}

void veilSettingsNetworkOpenPwModal(const VeilState *state, const char *ssid)
{
	if (ssid == NULL || ssid[0] == '\0')
	{
		return;
	}
	gNet.modalKind = NET_MODAL_WIFI_PW;
	gNet.modalPendingTask = NET_TASK_CONNECT_WIFI;
	gNet.modalPendingFlag = false;
	snprintf(gNet.pwTargetSsid, sizeof(gNet.pwTargetSsid), "%s", ssid);
	snprintf(gNet.modalSubtitle, sizeof(gNet.modalSubtitle), "%s", "Enter Wi-Fi password");
	veilRootZeroMemory(gNet.pwInput.text, sizeof(gNet.pwInput.text));
	veilInputSetText(&gNet.pwInput, "");
	gNet.pwModalOpen = true;
	double now = veilAnimNowSec();
	veilInputSetFocus(&gNet.pwInput, true, now, state != NULL ? state->config.reducedMotion : true);
}

void veilSettingsNetworkOpenRootModal(
	const VeilState *state,
	NetTaskKind task,
	bool flagVal,
	const char *targetArg,
	const char *subtitle
)
{
	gNet.modalKind = NET_MODAL_ROOT_AUTH;
	gNet.modalPendingTask = task;
	gNet.modalPendingFlag = flagVal;
	snprintf(gNet.pwTargetSsid, sizeof(gNet.pwTargetSsid), "%s", targetArg != NULL ? targetArg : "");
	snprintf(gNet.modalSubtitle, sizeof(gNet.modalSubtitle), "%s", subtitle != NULL ? subtitle : "Enter root/sudo password");
	veilRootZeroMemory(gNet.pwInput.text, sizeof(gNet.pwInput.text));
	veilInputSetText(&gNet.pwInput, "");
	gNet.pwModalOpen = true;
	double now = veilAnimNowSec();
	veilInputSetFocus(&gNet.pwInput, true, now, state != NULL ? state->config.reducedMotion : true);
}

void veilSettingsNetworkClosePwModal(VeilState *state)
{
	gNet.pwModalOpen = false;
	gNet.modalKind = NET_MODAL_NONE;
	gNet.modalPendingTask = NET_TASK_NONE;
	gNet.pwTargetSsid[0] = '\0';
	gNet.modalSubtitle[0] = '\0';
	veilRootZeroMemory(gNet.pwInput.text, sizeof(gNet.pwInput.text));
	veilInputSetText(&gNet.pwInput, "");
	double now = veilAnimNowSec();
	veilInputSetFocus(&gNet.pwInput, false, now, state != NULL ? state->config.reducedMotion : true);
}

bool veilSettingsNetworkUpdate(const VeilState *state, double dt)
{
	if (!gNetInited || state == NULL)
	{
		return false;
	}
	bool changed = false;
	pthread_mutex_lock(&gNet.mu);
	if (gNet.hasNewSnapshot)
	{
		gNet.snap = gNet.pendingSnap;
		gNet.hasNewSnapshot = false;
		changed = true;
	}
	gNet.wifiToggleSpring.target = gNet.snap.wifiEnabled ? 1.0 : 0.0;
	pthread_mutex_unlock(&gNet.mu);

	bool reduced = state->config.reducedMotion;
	if (!gNet.draggingWifiToggle)
	{
		changed |= veilSpringStep(&gNet.wifiToggleSpring, dt, reduced);
	}
	changed |= veilScrollUpdate(&gNet.scroll, dt, reduced);
	if (gNet.pwModalOpen)
	{
		changed |= veilInputUpdate(&gNet.pwInput, dt, reduced, veilAnimNowSec());
	}
	return changed;
}

static bool isHitHovered(NetHitKind kind, int index)
{
	if (gNet.hoveredHit < 0 || gNet.hoveredHit >= gNet.hitCount)
	{
		return false;
	}
	return gNet.hits[gNet.hoveredHit].kind == kind && gNet.hits[gNet.hoveredHit].index == index;
}

static void drawNetworkCard(VeilCanvas *c, const VeilTokens *t, double x, double y, double w, double h, const char *title)
{
	veilCanvasFillStrokeRect(c, x, y, w, h, t->radiusMedium, t->cardSurface, 1.0, t->border);
	if (title != NULL && title[0] != '\0')
	{
		veilDrawText(c, t->fontFamily, 13.0, true, t->textPrimary, x + 16.0, y + 25.0, title);
		veilUiDrawDivider(c, t, x + 16.0, y + 36.0, w - 32.0);
	}
}

void veilSettingsNetworkRender(VeilCanvas *c, const VeilState *state, double cx, double cw, double ch)
{
	const VeilTokens *t = &state->tokens;
	gNet.hitCount = 0;

	pthread_mutex_lock(&gNet.mu);
	NmSnapshot snap = gNet.snap;
	bool busy = gNet.busy;
	char statusMsg[192];
	snprintf(statusMsg, sizeof(statusMsg), "%s", gNet.statusMsg);
	bool statusErr = gNet.statusIsError;
	pthread_mutex_unlock(&gNet.mu);

	veilDrawText(c, t->fontFamily, 20.0, true, t->textPrimary, cx, 46.0, "Network");
	char subBuf[160];
	if (snap.backendName[0] != '\0')
	{
		snprintf(subBuf, sizeof(subBuf), "Backend: %s", snap.backendName);
	}
	else
	{
		snprintf(subBuf, sizeof(subBuf), "%s", "Manage Wi-Fi, Ethernet, and network connections.");
	}
	veilDrawTextEllipsized(c, t->fontFamily, 12.5, false, t->textSecondary, cx, 68.0, cw - 110.0, subBuf);

	VeilRect scanRect = { cx + cw - 92.0, 32.0, 92.0, 32.0 };
	veilUiDrawButton(c, t, scanRect, busy ? "Scanning..." : "Scan", VEIL_BTN_SUBTLE, false, VEIL_ICON_REFRESH, isHitHovered(NET_HIT_SCAN, 0), false);
	if (!busy)
	{
		addHit(NET_HIT_SCAN, 0, scanRect.x, scanRect.y, scanRect.w, scanRect.h);
	}

	double bodyTop = 84.0;
	double viewH = ch - bodyTop - 12.0;
	double innerW = cw - 10.0;
	double y = bodyTop - gNet.scroll.position;

	veilCanvasPushClip(c, cx - 6.0, bodyTop, cw + 12.0, viewH);

	if (statusMsg[0] != '\0')
	{
		VeilColor borderCol = statusErr ? t->danger : t->accent;
		veilCanvasFillStrokeRect(c, cx, y, innerW, 38.0, t->radiusSmall, t->cardSurface, 1.0, borderCol);
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 12.0, false, statusErr ? t->danger : t->textPrimary, cx + 14.0, y + 23.0, innerW - 28.0, statusMsg);
		y += 48.0;
	}

	double ifaceH = 84.0 + (double)(snap.deviceCount > 0 ? snap.deviceCount : 1) * 46.0;
	drawNetworkCard(c, t, cx, y, innerW, ifaceH, "Interfaces");
	veilSettingsDrawToggleRow(c, t, cx, y + 38.0, innerW, 44.0, "Wi-Fi", snap.wifiHardwarePresent ? "Enable wireless networking" : "No Wi-Fi adapter detected", gNet.wifiToggleSpring.value, gNet.wifiToggleSpring.velocity, isHitHovered(NET_HIT_WIFI_TOGGLE, 0), snap.deviceCount > 0);
	if (snap.nmAvailable && snap.wifiHardwarePresent)
	{
		addHit(NET_HIT_WIFI_TOGGLE, 0, cx, y + 38.0, innerW, 44.0);
	}

	double dy = y + 84.0;
	if (snap.deviceCount == 0)
	{
		veilDrawText(c, t->fontFamily, 12.0, false, t->textSecondary, cx + 16.0, dy + 24.0, snap.nmAvailable ? "No network interfaces found." : "Waiting for NetworkManager...");
	}
	for (int i = 0; i < snap.deviceCount; i++)
	{
		const NmDeviceInfo *dev = &snap.devices[i];
		bool isWifi = strcmp(dev->type, "wifi") == 0;
		bool connected = strcmp(dev->state, "connected") == 0;
		veilDrawNetworkIcon(c, cx + 26.0, dy + 22.0, 15.0, isWifi ? (connected ? VEIL_NET_WIFI : VEIL_NET_OFFLINE) : (connected ? VEIL_NET_ETHERNET : VEIL_NET_OFFLINE), connected ? 80 : 0, t->textPrimary, t->textSecondary);
		char title[192];
		if (dev->connection[0] != '\0')
		{
			snprintf(title, sizeof(title), "%s  (%s)", dev->name, dev->connection);
		}
		else
		{
			snprintf(title, sizeof(title), "%s", dev->name);
		}
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 12.5, true, t->textPrimary, cx + 46.0, dy + 19.0, innerW - 220.0, title);
		char sub[128];
		snprintf(sub, sizeof(sub), "%s%s%s", dev->state, dev->ip4[0] != '\0' ? " - " : "", dev->ip4);
		veilDrawTextEllipsizedPlain(c, t->monoFamily, 10.5, false, t->textSecondary, cx + 46.0, dy + 35.0, innerW - 220.0, sub);
		if (connected)
		{
			VeilRect dBtn = { cx + innerW - 108.0, dy + 8.0, 92.0, 28.0 };
			veilUiDrawButton(c, t, dBtn, "Disconnect", VEIL_BTN_SUBTLE, false, VEIL_ICON_CLOSE, isHitHovered(NET_HIT_DEV_DISCONNECT, i), false);
			addHit(NET_HIT_DEV_DISCONNECT, i, dBtn.x, dBtn.y, dBtn.w, dBtn.h);
		}
		else if (snap.backend == NET_MGR_SYSFS)
		{
			VeilRect cBtn = { cx + innerW - 108.0, dy + 8.0, 92.0, 28.0 };
			veilUiDrawButton(c, t, cBtn, "Connect", VEIL_BTN_SUBTLE, false, VEIL_ICON_CHECK, isHitHovered(NET_HIT_DEV_CONNECT, i), false);
			addHit(NET_HIT_DEV_CONNECT, i, cBtn.x, cBtn.y, cBtn.w, cBtn.h);
		}
		if (i + 1 < snap.deviceCount)
		{
			veilUiDrawDivider(c, t, cx + 16.0, dy + 45.0, innerW - 32.0);
		}
		dy += 46.0;
	}
	y += ifaceH + 14.0;

	if (snap.wifiEnabled && snap.wifiHardwarePresent)
	{
		int shownAps = snap.apCount > 0 ? snap.apCount : 1;
		double apCardH = 40.0 + (double)shownAps * 46.0;
		drawNetworkCard(c, t, cx, y, innerW, apCardH, "Wi-Fi Networks");
		double ay = y + 38.0;
		if (snap.apCount == 0)
		{
			veilDrawText(c, t->fontFamily, 12.0, false, t->textSecondary, cx + 16.0, ay + 26.0, "No Wi-Fi networks found. Click Scan to refresh.");
		}
		for (int i = 0; i < snap.apCount; i++)
		{
			const NmWifiAp *ap = &snap.aps[i];
			veilDrawNetworkIcon(c, cx + 26.0, ay + 22.0, 15.0, VEIL_NET_WIFI, ap->signal, ap->inUse ? t->accent : t->textPrimary, t->textSecondary);
			veilDrawTextEllipsizedPlain(c, t->fontFamily, 12.5, ap->inUse, t->textPrimary, cx + 46.0, ay + 19.0, innerW - 220.0, ap->ssid);
			char meta[96];
			snprintf(meta, sizeof(meta), "%s  %d%%%s", ap->security, ap->signal, ap->saved ? "  Saved" : "");
			veilDrawTextEllipsizedPlain(c, t->monoFamily, 10.5, false, t->textSecondary, cx + 46.0, ay + 35.0, innerW - 220.0, meta);
			VeilRect aBtn = { cx + innerW - 108.0, ay + 8.0, 92.0, 28.0 };
			if (ap->inUse)
			{
				veilUiDrawButton(c, t, aBtn, "Connected", VEIL_BTN_PRIMARY, false, VEIL_ICON_CHECK, isHitHovered(NET_HIT_AP_DISCONNECT, i), false);
				addHit(NET_HIT_AP_DISCONNECT, i, aBtn.x, aBtn.y, aBtn.w, aBtn.h);
			}
			else
			{
				veilUiDrawButton(c, t, aBtn, "Connect", VEIL_BTN_SUBTLE, false, VEIL_ICON_LOGO, isHitHovered(NET_HIT_AP_CONNECT, i), false);
				addHit(NET_HIT_AP_CONNECT, i, aBtn.x, aBtn.y, aBtn.w, aBtn.h);
			}
			if (i + 1 < snap.apCount)
			{
				veilUiDrawDivider(c, t, cx + 16.0, ay + 45.0, innerW - 32.0);
			}
			ay += 46.0;
		}
		y += apCardH + 14.0;
	}

	int shownSaved = snap.savedCount > 0 ? snap.savedCount : 1;
	double savedH = 40.0 + (double)shownSaved * 46.0;
	drawNetworkCard(c, t, cx, y, innerW, savedH, "Saved Connections");
	double sy = y + 38.0;
	if (snap.savedCount == 0)
	{
		veilDrawText(c, t->fontFamily, 12.0, false, t->textSecondary, cx + 16.0, sy + 26.0, "No saved connections.");
	}
	for (int i = 0; i < snap.savedCount; i++)
	{
		const NmSavedConn *sc = &snap.saved[i];
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 12.5, sc->active, t->textPrimary, cx + 16.0, sy + 19.0, innerW - 220.0, sc->name);
		veilDrawTextEllipsizedPlain(c, t->monoFamily, 10.5, false, sc->active ? t->accent : t->textSecondary, cx + 16.0, sy + 35.0, innerW - 220.0, sc->active ? "Active" : sc->type);
		VeilRect tBtn = { cx + innerW - 188.0, sy + 8.0, 92.0, 28.0 };
		VeilRect fBtn = { cx + innerW - 88.0, sy + 8.0, 72.0, 28.0 };
		veilUiDrawButton(c, t, tBtn, sc->active ? "Disconnect" : "Connect", sc->active ? VEIL_BTN_PRIMARY : VEIL_BTN_SUBTLE, false, VEIL_ICON_LOGO, isHitHovered(NET_HIT_SAVED_TOGGLE, i), false);
		veilUiDrawButton(c, t, fBtn, "Forget", VEIL_BTN_DANGER, false, VEIL_ICON_LOGO, isHitHovered(NET_HIT_SAVED_FORGET, i), false);
		addHit(NET_HIT_SAVED_TOGGLE, i, tBtn.x, tBtn.y, tBtn.w, tBtn.h);
		addHit(NET_HIT_SAVED_FORGET, i, fBtn.x, fBtn.y, fBtn.w, fBtn.h);
		if (i + 1 < snap.savedCount)
		{
			veilUiDrawDivider(c, t, cx + 16.0, sy + 45.0, innerW - 32.0);
		}
		sy += 46.0;
	}
	y += savedH + 16.0;

	gNet.totalContentH = (y + gNet.scroll.position) - bodyTop;
	double maxScroll = gNet.totalContentH - viewH;
	veilScrollSetBounds(&gNet.scroll, maxScroll > 0.0 ? maxScroll : 0.0);

	veilCanvasPopClip(c);

	if (maxScroll > 0.0)
	{
		veilUiDrawScrollbar(c, t, cx + cw - 6.0, bodyTop + 2.0, viewH - 4.0, (int)viewH, (int)gNet.totalContentH, gNet.scroll.position);
	}

	if (gNet.pwModalOpen)
	{
		veilCanvasFillRect(c, cx - 24.0, 0.0, cw + 48.0, ch, 0.0, veilColorAlpha((VeilColor){ 0.0, 0.0, 0.0, 1.0 }, 0.45));
		double mw = cw < 380.0 ? cw - 24.0 : 360.0;
		double mh = 172.0;
		double mx = cx + (cw - mw) * 0.5;
		double my = (ch - mh) * 0.5;
		veilCanvasFillStrokeRect(c, mx, my, mw, mh, t->radiusMedium, t->cardSurface, 1.2, t->border);
		const char *title = (gNet.modalKind == NET_MODAL_ROOT_AUTH) ? "Administrator Authentication" : gNet.pwTargetSsid;
		const char *sub = (gNet.modalSubtitle[0] != '\0') ? gNet.modalSubtitle : "Enter password";
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 14.0, true, t->textPrimary, mx + 18.0, my + 30.0, mw - 36.0, title);
		veilDrawTextEllipsizedPlain(c, t->fontFamily, 11.5, false, t->textSecondary, mx + 18.0, my + 52.0, mw - 36.0, sub);

		VeilRect inRect = { mx + 18.0, my + 66.0, mw - 36.0, 36.0 };
		veilInputRender(c, t, &gNet.pwInput, inRect);
		addHit(NET_HIT_PW_INPUT, 0, inRect.x, inRect.y, inRect.w, inRect.h);

		VeilRect cancelBtn = { mx + mw - 188.0, my + mh - 48.0, 82.0, 32.0 };
		VeilRect connBtn = { mx + mw - 98.0, my + mh - 48.0, 82.0, 32.0 };
		veilUiDrawButton(c, t, cancelBtn, "Cancel", VEIL_BTN_SUBTLE, false, VEIL_ICON_LOGO, isHitHovered(NET_HIT_PW_CANCEL, 0), false);
		veilUiDrawButton(c, t, connBtn, (gNet.modalKind == NET_MODAL_ROOT_AUTH) ? "Authorize" : "Connect", VEIL_BTN_PRIMARY, false, VEIL_ICON_CHECK, isHitHovered(NET_HIT_PW_CONNECT, 0), false);
		addHit(NET_HIT_PW_CANCEL, 0, cancelBtn.x, cancelBtn.y, cancelBtn.w, cancelBtn.h);
		addHit(NET_HIT_PW_CONNECT, 0, connBtn.x, connBtn.y, connBtn.w, connBtn.h);
	}
}
