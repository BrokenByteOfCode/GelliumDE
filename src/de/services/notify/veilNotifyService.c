#include "services/notify/veilNotifyService.h"
#include "state/veilState.h"
#include "utils/veilAnim.h"

#include <dbus/dbus.h>
#include <stdio.h>
#include <string.h>

static DBusConnection *gDbusConn = NULL;
static VeilState *gNotifyState = NULL;

static void addNotification(VeilState *state, uint32_t replacesId, const char *appName, const char *summary, const char *body, double timeoutSec, uint32_t *outId)
{
	double now = veilAnimNowSec();
	if (timeoutSec <= 0.0)
	{
		timeoutSec = (double)(state->config.notifyTimeoutSec >= 2 ? state->config.notifyTimeoutSec : 5);
	}

	int slot = -1;
	if (replacesId > 0)
	{
		for (int i = 0; i < state->notificationCount; i++)
		{
			if (state->notifications[i].id == replacesId)
			{
				slot = i;
				break;
			}
		}
	}

	if (slot < 0)
	{
		if (state->notificationCount >= VEIL_MAX_NOTIFS)
		{
			for (int i = 0; i < VEIL_MAX_NOTIFS - 1; i++)
			{
				state->notifications[i] = state->notifications[i + 1];
			}

			slot = VEIL_MAX_NOTIFS - 1;
		}
		else
		{
			slot = state->notificationCount++;
		}
	}

	VeilNotification *n = &state->notifications[slot];
	memset(n, 0, sizeof(*n));
	n->id = replacesId > 0 ? replacesId : state->nextNotificationId++;
	snprintf(n->appName, sizeof(n->appName), "%s", (appName != NULL && appName[0] != '\0') ? appName : "System");
	snprintf(n->summary, sizeof(n->summary), "%s", summary != NULL ? summary : "");
	snprintf(n->body, sizeof(n->body), "%s", body != NULL ? body : "");
	n->createdAt = now;
	n->expiresAt = now + timeoutSec;
	n->progress = state->config.reducedMotion ? 1.0 : 0.0;
	n->closing = false;

	if (outId != NULL)
	{
		*outId = n->id;
	}

	state->needsRedraw = true;
}

static DBusHandlerResult handleMessage(DBusConnection *conn, DBusMessage *msg, void *userData)
{
	(void)userData;
	if (gNotifyState == NULL)
	{
		return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
	}

	if (dbus_message_is_method_call(msg, "org.freedesktop.Notifications", "GetCapabilities"))
	{
		DBusMessage *reply = dbus_message_new_method_return(msg);
		if (reply != NULL)
		{
			DBusMessageIter iter;
			DBusMessageIter arrayIter;
			dbus_message_iter_init_append(reply, &iter);
			dbus_message_iter_open_container(&iter, DBUS_TYPE_ARRAY, "s", &arrayIter);
			const char *capBody = "body";
			dbus_message_iter_append_basic(&arrayIter, DBUS_TYPE_STRING, &capBody);
			dbus_message_iter_close_container(&iter, &arrayIter);
			dbus_connection_send(conn, reply, NULL);
			dbus_message_unref(reply);
		}

		return DBUS_HANDLER_RESULT_HANDLED;
	}

	if (dbus_message_is_method_call(msg, "org.freedesktop.Notifications", "GetServerInformation"))
	{
		DBusMessage *reply = dbus_message_new_method_return(msg);
		if (reply != NULL)
		{
			const char *name = "GelliumNotify";
			const char *vendor = "GelliumDE";
			const char *version = "1.0";
			const char *spec = "1.2";
			dbus_message_append_args(
				reply,
				DBUS_TYPE_STRING, &name,
				DBUS_TYPE_STRING, &vendor,
				DBUS_TYPE_STRING, &version,
				DBUS_TYPE_STRING, &spec,
				DBUS_TYPE_INVALID
			);
			dbus_connection_send(conn, reply, NULL);
			dbus_message_unref(reply);
		}

		return DBUS_HANDLER_RESULT_HANDLED;
	}

	if (dbus_message_is_method_call(msg, "org.freedesktop.Notifications", "Notify"))
	{
		DBusMessageIter iter;
		const char *appName = "";
		uint32_t replacesId = 0;
		const char *appIcon = "";
		const char *summary = "";
		const char *body = "";
		int32_t expireTimeout = 5000;

		if (dbus_message_iter_init(msg, &iter))
		{
			if (dbus_message_iter_get_arg_type(&iter) == DBUS_TYPE_STRING)
			{
				dbus_message_iter_get_basic(&iter, &appName);
			}

			dbus_message_iter_next(&iter);
			if (dbus_message_iter_get_arg_type(&iter) == DBUS_TYPE_UINT32)
			{
				dbus_message_iter_get_basic(&iter, &replacesId);
			}

			dbus_message_iter_next(&iter);
			if (dbus_message_iter_get_arg_type(&iter) == DBUS_TYPE_STRING)
			{
				dbus_message_iter_get_basic(&iter, &appIcon);
			}

			dbus_message_iter_next(&iter);
			if (dbus_message_iter_get_arg_type(&iter) == DBUS_TYPE_STRING)
			{
				dbus_message_iter_get_basic(&iter, &summary);
			}

			dbus_message_iter_next(&iter);
			if (dbus_message_iter_get_arg_type(&iter) == DBUS_TYPE_STRING)
			{
				dbus_message_iter_get_basic(&iter, &body);
			}

			dbus_message_iter_next(&iter);
			dbus_message_iter_next(&iter);
			dbus_message_iter_next(&iter);
			if (dbus_message_iter_get_arg_type(&iter) == DBUS_TYPE_INT32)
			{
				dbus_message_iter_get_basic(&iter, &expireTimeout);
			}
		}

		(void)appIcon;
		double timeoutSec = expireTimeout > 0 ? ((double)expireTimeout / 1000.0) : 5.0;
		uint32_t outId = 0;
		addNotification(gNotifyState, replacesId, appName, summary, body, timeoutSec, &outId);

		DBusMessage *reply = dbus_message_new_method_return(msg);
		if (reply != NULL)
		{
			dbus_message_append_args(reply, DBUS_TYPE_UINT32, &outId, DBUS_TYPE_INVALID);
			dbus_connection_send(conn, reply, NULL);
			dbus_message_unref(reply);
		}

		return DBUS_HANDLER_RESULT_HANDLED;
	}

	if (dbus_message_is_method_call(msg, "org.freedesktop.Notifications", "CloseNotification"))
	{
		uint32_t id = 0;
		DBusError err;
		dbus_error_init(&err);
		if (dbus_message_get_args(msg, &err, DBUS_TYPE_UINT32, &id, DBUS_TYPE_INVALID))
		{
			for (int i = 0; i < gNotifyState->notificationCount; i++)
			{
				if (gNotifyState->notifications[i].id == id)
				{
					gNotifyState->notifications[i].closing = true;
					gNotifyState->needsRedraw = true;
					break;
				}
			}
		}

		dbus_error_free(&err);
		DBusMessage *reply = dbus_message_new_method_return(msg);
		if (reply != NULL)
		{
			dbus_connection_send(conn, reply, NULL);
			dbus_message_unref(reply);
		}

		return DBUS_HANDLER_RESULT_HANDLED;
	}

	return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
}

bool veilNotifyServiceInit(VeilState *state)
{
	gNotifyState = state;
	DBusError err;
	dbus_error_init(&err);

	gDbusConn = dbus_bus_get(DBUS_BUS_SESSION, &err);
	if (dbus_error_is_set(&err) || gDbusConn == NULL)
	{
		dbus_error_free(&err);
		gDbusConn = NULL;
		return false;
	}

	dbus_connection_set_exit_on_disconnect(gDbusConn, FALSE);

	int ret = dbus_bus_request_name(
		gDbusConn,
		"org.freedesktop.Notifications",
		DBUS_NAME_FLAG_REPLACE_EXISTING | DBUS_NAME_FLAG_ALLOW_REPLACEMENT,
		&err
	);

	if (dbus_error_is_set(&err) || (ret != DBUS_REQUEST_NAME_REPLY_PRIMARY_OWNER && ret != DBUS_REQUEST_NAME_REPLY_ALREADY_OWNER))
	{
		dbus_error_free(&err);
		dbus_connection_unref(gDbusConn);
		gDbusConn = NULL;
		return false;
	}

	static const DBusObjectPathVTable vtable = {
		NULL,
		handleMessage,
		NULL,
		NULL,
		NULL,
		NULL
	};

	dbus_connection_register_object_path(gDbusConn, "/org/freedesktop/Notifications", &vtable, NULL);
	dbus_connection_flush(gDbusConn);
	return true;
}

void veilNotifyServicePoll(VeilState *state)
{
	(void)state;
	if (gDbusConn == NULL)
	{
		return;
	}

	dbus_connection_read_write(gDbusConn, 0);
	while (dbus_connection_dispatch(gDbusConn) == DBUS_DISPATCH_DATA_REMAINS)
	{
	}
}

int veilNotifyServiceGetFd(void)
{
	if (gDbusConn == NULL)
	{
		return -1;
	}

	int fd = -1;
	if (dbus_connection_get_unix_fd(gDbusConn, &fd))
	{
		return fd;
	}

	return -1;
}

void veilNotifyServiceShutdown(void)
{
	if (gDbusConn != NULL)
	{
		dbus_connection_unref(gDbusConn);
		gDbusConn = NULL;
	}
}

void veilNotifyServicePushLocal(VeilState *state, const char *appName, const char *summary, const char *body, double timeoutSec)
{
	addNotification(state, 0, appName, summary, body, timeoutSec, NULL);
}
