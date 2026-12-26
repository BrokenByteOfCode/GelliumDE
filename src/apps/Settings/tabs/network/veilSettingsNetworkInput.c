#include "veilSettingsNetworkInternal.h"
#include "state/veilState.h"
#include "ui/x11/veilUiInputX11.h"
#include "utils/veilRootExec.h"

#include <X11/keysym.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int findHit(double mx, double my)
{
	NetTabState *n = veilSettingsNetworkState();
	for (int i = n->hitCount - 1; i >= 0; i--)
	{
		if (veilUiRectContains(n->hits[i].rect, mx, my))
		{
			return i;
		}
	}
	return -1;
}

static void submitPasswordModal(VeilState *state)
{
	NetTabState *n = veilSettingsNetworkState();
	NetTaskKind task = n->modalPendingTask != NET_TASK_NONE ? n->modalPendingTask : NET_TASK_CONNECT_WIFI;
	bool flag = n->modalPendingFlag;
	char target[128];
	char pw[128];
	memcpy(target, n->pwTargetSsid, sizeof(target));
	memcpy(pw, n->pwInput.text, sizeof(pw));
	veilSettingsNetworkClosePwModal(state);
	veilSettingsNetworkDispatchTask(task, flag, target, pw);
	veilRootZeroMemory(pw, sizeof(pw));
}

bool veilSettingsNetworkMouseDown(VeilState *state, double cx, double cw, double ch, double mx, double my)
{
	(void)cx;
	(void)cw;
	(void)ch;
	NetTabState *n = veilSettingsNetworkState();
	int hit = findHit(mx, my);
	if (hit < 0)
	{
		if (n->pwModalOpen)
		{
			veilSettingsNetworkClosePwModal(state);
			return true;
		}
		return false;
	}
	NetHitBox hb = n->hits[hit];
	if (n->pwModalOpen)
	{
		if (hb.kind == NET_HIT_PW_CANCEL)
		{
			veilSettingsNetworkClosePwModal(state);
		}
		else if (hb.kind == NET_HIT_PW_CONNECT)
		{
			submitPasswordModal(state);
		}
		else if (hb.kind == NET_HIT_PW_INPUT)
		{
			bool cleared = false;
			veilInputMouseDown(&n->pwInput, hb.rect, mx, my, false, veilAnimNowSec(), state->config.reducedMotion, &cleared);
		}
		return true;
	}

	if (hb.kind == NET_HIT_SCAN)
	{
		veilSettingsNetworkClearStatus();
		veilSettingsNetworkDispatchTask(NET_TASK_RESCAN, false, NULL, NULL);
		return true;
	}
	if (hb.kind == NET_HIT_WIFI_TOGGLE)
	{
		n->draggingWifiToggle = true;
		n->dragStartX = mx;
		n->dragLastX = mx;
		n->dragBaseVal = n->wifiToggleSpring.value;
		n->wifiToggleSpring.velocity = 6.5;
		n->dragMoved = false;
		return true;
	}
	pthread_mutex_lock(&n->mu);
	NmSnapshot snap = n->snap;
	pthread_mutex_unlock(&n->mu);

	if (hb.kind == NET_HIT_DEV_DISCONNECT && hb.index >= 0 && hb.index < snap.deviceCount)
	{
		if (snap.backend == NET_MGR_SYSFS)
		{
			veilSettingsNetworkDispatchTask(NET_TASK_ROOT_LINK_DOWN, false, snap.devices[hb.index].name, NULL);
		}
		else
		{
			veilSettingsNetworkDispatchTask(NET_TASK_DISCONNECT_DEV, false, snap.devices[hb.index].name, NULL);
		}
		return true;
	}
	if (hb.kind == NET_HIT_DEV_CONNECT && hb.index >= 0 && hb.index < snap.deviceCount)
	{
		veilSettingsNetworkDispatchTask(NET_TASK_ROOT_LINK_UP, true, snap.devices[hb.index].name, NULL);
		return true;
	}
	if (hb.kind == NET_HIT_AP_DISCONNECT && hb.index >= 0 && hb.index < snap.apCount)
	{
		for (int i = 0; i < snap.deviceCount; i++)
		{
			if (strcmp(snap.devices[i].type, "wifi") == 0 && strcmp(snap.devices[i].state, "connected") == 0)
			{
				veilSettingsNetworkDispatchTask(NET_TASK_DISCONNECT_DEV, false, snap.devices[i].name, NULL);
				break;
			}
		}
		return true;
	}
	if (hb.kind == NET_HIT_AP_CONNECT && hb.index >= 0 && hb.index < snap.apCount)
	{
		const NmWifiAp *ap = &snap.aps[hb.index];
		const char *target = (snap.backend == NET_MGR_CONNMAN && ap->id[0] != '\0') ? ap->id : ap->ssid;
		if (ap->saved || !ap->secured || snap.backend == NET_MGR_CONNMAN)
		{
			veilSettingsNetworkDispatchTask(NET_TASK_CONNECT_WIFI, ap->saved, target, NULL);
		}
		else
		{
			veilSettingsNetworkOpenPwModal(state, ap->ssid);
		}
		return true;
	}
	if (hb.kind == NET_HIT_SAVED_TOGGLE && hb.index >= 0 && hb.index < snap.savedCount)
	{
		const NmSavedConn *sc = &snap.saved[hb.index];
		veilSettingsNetworkDispatchTask(sc->active ? NET_TASK_CONN_DOWN : NET_TASK_CONN_UP, false, sc->uuid, NULL);
		return true;
	}
	if (hb.kind == NET_HIT_SAVED_FORGET && hb.index >= 0 && hb.index < snap.savedCount)
	{
		veilSettingsNetworkDispatchTask(NET_TASK_CONN_DELETE, false, snap.saved[hb.index].uuid, NULL);
		return true;
	}
	return false;
}

bool veilSettingsNetworkMouseMove(VeilState *state, double cx, double cw, double ch, double mx, double my)
{
	(void)state;
	(void)cx;
	(void)cw;
	(void)ch;
	NetTabState *n = veilSettingsNetworkState();
	if (n->draggingWifiToggle)
	{
		if (fabs(mx - n->dragStartX) > 3.0)
		{
			n->dragMoved = true;
		}
		double vel = mx - n->dragLastX;
		n->dragLastX = mx;
		double raw = n->dragBaseVal + (mx - n->dragStartX) / 22.0;
		n->wifiToggleSpring.value = veilUiRubberBand(raw, 0.0, 1.0);
		double sv = veilClamp(vel * 0.85, -9.0, 9.0);
		n->wifiToggleSpring.velocity = fabs(sv) > 6.5 ? sv : (sv < 0.0 ? -6.5 : 6.5);
		return true;
	}
	if (n->pwModalOpen && n->pwInput.dragging)
	{
		for (int i = 0; i < n->hitCount; i++)
		{
			if (n->hits[i].kind == NET_HIT_PW_INPUT)
			{
				veilInputMouseMove(&n->pwInput, n->hits[i].rect, mx, my);
				return true;
			}
		}
	}
	int hit = findHit(mx, my);
	bool changed = (hit != n->hoveredHit);
	n->hoveredHit = hit;
	return changed;
}

void veilSettingsNetworkMouseUp(VeilState *state)
{
	(void)state;
	NetTabState *n = veilSettingsNetworkState();
	if (n->pwModalOpen)
	{
		veilInputMouseUp(&n->pwInput);
	}
	if (!n->draggingWifiToggle)
	{
		return;
	}
	n->draggingWifiToggle = false;
	bool cur = false;
	pthread_mutex_lock(&n->mu);
	cur = n->snap.wifiEnabled;
	pthread_mutex_unlock(&n->mu);
	bool next = n->dragMoved ? (n->wifiToggleSpring.value >= 0.5) : !cur;
	n->wifiToggleSpring.velocity = 0.0;
	if (next != cur)
	{
		if (n->snap.backend == NET_MGR_SYSFS)
		{
			veilSettingsNetworkDispatchTask(NET_TASK_ROOT_WIFI_TOGGLE, next, NULL, NULL);
		}
		else
		{
			veilSettingsNetworkDispatchTask(NET_TASK_TOGGLE_WIFI, next, NULL, NULL);
		}
	}
}

bool veilSettingsNetworkScroll(const VeilState *state, double ch, int deltaSteps)
{
	(void)ch;
	NetTabState *n = veilSettingsNetworkState();
	if (n->pwModalOpen)
	{
		return false;
	}
	int dir = deltaSteps > 0 ? 1 : -1;
	return veilScrollWheel(&n->scroll, dir, 48.0, veilAnimNowSec()) && state != NULL;
}

bool veilSettingsNetworkKey(VeilState *state, Window win, const XKeyEvent *ev, KeySym sym)
{
	NetTabState *n = veilSettingsNetworkState();
	if (!n->pwModalOpen)
	{
		return false;
	}
	if (sym == XK_Escape)
	{
		veilSettingsNetworkClosePwModal(state);
		return true;
	}
	if (sym == XK_Return || sym == XK_KP_Enter)
	{
		submitPasswordModal(state);
		return true;
	}
	veilInputX11HandleKeyEvent(state->display, win, &n->pwInput, ev, veilAnimNowSec());
	return true;
}

VeilCursorKind veilSettingsNetworkCursorAt(double cx, double cw, double ch, double mx, double my)
{
	(void)cx;
	(void)cw;
	(void)ch;
	NetTabState *n = veilSettingsNetworkState();
	int hit = findHit(mx, my);
	if (hit < 0)
	{
		return VEIL_CURSOR_DEFAULT;
	}
	if (n->hits[hit].kind == NET_HIT_PW_INPUT)
	{
		return VEIL_CURSOR_TEXT;
	}
	return VEIL_CURSOR_HAND;
}
