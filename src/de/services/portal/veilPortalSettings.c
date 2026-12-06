#define _POSIX_C_SOURCE 200809L

#include "veilPortalFileChooser.h"
#include "state/veilConfig.h"
#include "state/veilTokens.h"

#include <dbus/dbus.h>
#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define PORTAL_BUS_NAME "org.freedesktop.impl.portal.desktop.gellium"
#define PORTAL_OBJECT_PATH "/org/freedesktop/portal/desktop"
#define PORTAL_SETTINGS_IFACE "org.freedesktop.impl.portal.Settings"
#define PORTAL_APPEARANCE_NAMESPACE "org.freedesktop.appearance"
#define PORTAL_CONFIG_PATH_MAX 1024

typedef struct
{
	VeilThemeMode themeMode;
	VeilAccentId accentId;
} PortalAppearance;

static volatile sig_atomic_t gRunning = 1;
static char gConfigPath[PORTAL_CONFIG_PATH_MAX];

static void stopPortal(int signalNumber)
{
	(void)signalNumber;
	gRunning = 0;
}

static int clampInteger(int value, int minimum, int maximum)
{
	if (value < minimum)
	{
		return minimum;
	}
	if (value > maximum)
	{
		return maximum;
	}
	return value;
}

static PortalAppearance readAppearance(void)
{
	PortalAppearance appearance = { VEIL_THEME_DARK, VEIL_ACCENT_OCEAN };
	FILE *configFile = fopen(gConfigPath, "r");
	if (configFile == NULL)
	{
		return appearance;
	}

	char line[1024];
	while (fgets(line, sizeof(line), configFile) != NULL)
	{
		char *separator = strchr(line, '=');
		if (separator == NULL)
		{
			continue;
		}
		*separator = '\0';
		char *value = separator + 1;
		value[strcspn(value, "\r\n")] = '\0';
		if (strcmp(line, "themeMode") == 0)
		{
			appearance.themeMode = strcmp(value, "light") == 0 ? VEIL_THEME_LIGHT : VEIL_THEME_DARK;
		}
		else if (strcmp(line, "accentId") == 0)
		{
			char *end = NULL;
			long parsed = strtol(value, &end, 10);
			if (end != value && *end == '\0')
			{
				appearance.accentId = (VeilAccentId)clampInteger((int)parsed, 0, VEIL_ACCENT_COUNT - 1);
			}
		}
	}

	fclose(configFile);
	return appearance;
}

static bool appendColorVariant(DBusMessageIter *parent, VeilAccentId accentId)
{
	VeilColor accent = veilTokensAccentColor(accentId);
	double red = accent.r;
	double green = accent.g;
	double blue = accent.b;
	DBusMessageIter variant;
	DBusMessageIter tuple;
	if (!dbus_message_iter_open_container(parent, DBUS_TYPE_VARIANT, "(ddd)", &variant) ||
		!dbus_message_iter_open_container(&variant, DBUS_TYPE_STRUCT, NULL, &tuple) ||
		!dbus_message_iter_append_basic(&tuple, DBUS_TYPE_DOUBLE, &red) ||
		!dbus_message_iter_append_basic(&tuple, DBUS_TYPE_DOUBLE, &green) ||
		!dbus_message_iter_append_basic(&tuple, DBUS_TYPE_DOUBLE, &blue) ||
		!dbus_message_iter_close_container(&variant, &tuple) ||
		!dbus_message_iter_close_container(parent, &variant))
	{
		return false;
	}
	return true;
}

static bool appendColorSchemeVariant(DBusMessageIter *parent, VeilThemeMode themeMode)
{
	uint32_t colorScheme = themeMode == VEIL_THEME_DARK ? 1U : 2U;
	DBusMessageIter variant;
	if (!dbus_message_iter_open_container(parent, DBUS_TYPE_VARIANT, "u", &variant) ||
		!dbus_message_iter_append_basic(&variant, DBUS_TYPE_UINT32, &colorScheme) ||
		!dbus_message_iter_close_container(parent, &variant))
	{
		return false;
	}
	return true;
}

static bool appendSettingsEntry(DBusMessageIter *settings, const char *key, bool isAccent, const PortalAppearance *appearance)
{
	DBusMessageIter entry;
	if (!dbus_message_iter_open_container(settings, DBUS_TYPE_DICT_ENTRY, NULL, &entry) ||
		!dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &key))
	{
		return false;
	}

	bool appended = isAccent
		? appendColorVariant(&entry, appearance->accentId)
		: appendColorSchemeVariant(&entry, appearance->themeMode);
	return appended && dbus_message_iter_close_container(settings, &entry);
}

static bool appendAppearanceSettings(DBusMessageIter *replyIter, const PortalAppearance *appearance)
{
	DBusMessageIter namespaceEntry;
	DBusMessageIter settings;
	const char *nameSpace = PORTAL_APPEARANCE_NAMESPACE;
	if (!dbus_message_iter_open_container(replyIter, DBUS_TYPE_DICT_ENTRY, NULL, &namespaceEntry) ||
		!dbus_message_iter_append_basic(&namespaceEntry, DBUS_TYPE_STRING, &nameSpace) ||
		!dbus_message_iter_open_container(&namespaceEntry, DBUS_TYPE_ARRAY, "{sv}", &settings))
	{
		return false;
	}

	const char *colorSchemeKey = "color-scheme";
	const char *accentKey = "accent-color";
	bool ok = appendSettingsEntry(&settings, colorSchemeKey, false, appearance) &&
		appendSettingsEntry(&settings, accentKey, true, appearance);
	return ok &&
		dbus_message_iter_close_container(&namespaceEntry, &settings) &&
		dbus_message_iter_close_container(replyIter, &namespaceEntry);
}

static DBusMessage *createNotFoundError(DBusMessage *message, const char *nameSpace, const char *key)
{
	char text[256];
	snprintf(text, sizeof(text), "Setting not found: %s.%s", nameSpace != NULL ? nameSpace : "", key != NULL ? key : "");
	return dbus_message_new_error(message, "org.freedesktop.portal.Error.NotFound", text);
}

static bool appendSingleSetting(DBusMessageIter *replyIter, const char *nameSpace, const char *key, const PortalAppearance *appearance)
{
	if (strcmp(nameSpace, PORTAL_APPEARANCE_NAMESPACE) != 0)
	{
		return false;
	}
	if (strcmp(key, "accent-color") == 0)
	{
		return appendColorVariant(replyIter, appearance->accentId);
	}
	if (strcmp(key, "color-scheme") == 0)
	{
		return appendColorSchemeVariant(replyIter, appearance->themeMode);
	}
	return false;
}

static DBusMessage *handleRead(DBusMessage *message, const PortalAppearance *appearance)
{
	DBusError error;
	dbus_error_init(&error);
	const char *nameSpace = NULL;
	const char *key = NULL;
	if (!dbus_message_get_args(message, &error,
		DBUS_TYPE_STRING, &nameSpace,
		DBUS_TYPE_STRING, &key,
		DBUS_TYPE_INVALID))
	{
		dbus_error_free(&error);
		return dbus_message_new_error(message, DBUS_ERROR_INVALID_ARGS, "Expected namespace and key strings");
	}

	DBusMessage *reply = dbus_message_new_method_return(message);
	if (reply == NULL)
	{
		return NULL;
	}
	DBusMessageIter iter;
	dbus_message_iter_init_append(reply, &iter);
	if (!appendSingleSetting(&iter, nameSpace, key, appearance))
	{
		dbus_message_unref(reply);
		return createNotFoundError(message, nameSpace, key);
	}
	return reply;
}

static DBusMessage *handleReadAll(DBusMessage *message, const PortalAppearance *appearance)
{
	DBusError error;
	dbus_error_init(&error);
	DBusMessageIter input;
	if (!dbus_message_iter_init(message, &input) || dbus_message_iter_get_arg_type(&input) != DBUS_TYPE_ARRAY)
	{
		return dbus_message_new_error(message, DBUS_ERROR_INVALID_ARGS, "Expected a namespace string array");
	}

	bool wantsAppearance = false;
	DBusMessageIter namespaces;
	dbus_message_iter_recurse(&input, &namespaces);
	while (dbus_message_iter_get_arg_type(&namespaces) == DBUS_TYPE_STRING)
	{
		const char *nameSpace = NULL;
		dbus_message_iter_get_basic(&namespaces, &nameSpace);
		if (nameSpace != NULL && strcmp(nameSpace, PORTAL_APPEARANCE_NAMESPACE) == 0)
		{
			wantsAppearance = true;
		}
		dbus_message_iter_next(&namespaces);
	}

	DBusMessage *reply = dbus_message_new_method_return(message);
	if (reply == NULL)
	{
		return NULL;
	}
	DBusMessageIter output;
	DBusMessageIter settings;
	dbus_message_iter_init_append(reply, &output);
	if (!dbus_message_iter_open_container(&output, DBUS_TYPE_ARRAY, "{sa{sv}}", &settings) ||
		(wantsAppearance && !appendAppearanceSettings(&settings, appearance)) ||
		!dbus_message_iter_close_container(&output, &settings))
	{
		dbus_message_unref(reply);
		return NULL;
	}
	return reply;
}

static bool appendVersionVariant(DBusMessageIter *parent)
{
	uint32_t version = 1;
	DBusMessageIter variant;
	return dbus_message_iter_open_container(parent, DBUS_TYPE_VARIANT, "u", &variant) &&
		dbus_message_iter_append_basic(&variant, DBUS_TYPE_UINT32, &version) &&
		dbus_message_iter_close_container(parent, &variant);
}

static DBusMessage *handleProperties(DBusMessage *message)
{
	const char *member = dbus_message_get_member(message);
	if (member == NULL || strcmp(member, "Get") == 0)
	{
		DBusError error;
		dbus_error_init(&error);
		const char *interfaceName = NULL;
		const char *propertyName = NULL;
		if (!dbus_message_get_args(message, &error,
			DBUS_TYPE_STRING, &interfaceName,
			DBUS_TYPE_STRING, &propertyName,
			DBUS_TYPE_INVALID) ||
			interfaceName == NULL || propertyName == NULL ||
			strcmp(interfaceName, PORTAL_SETTINGS_IFACE) != 0 || strcmp(propertyName, "version") != 0)
		{
			dbus_error_free(&error);
			return dbus_message_new_error(message, "org.freedesktop.DBus.Error.UnknownProperty", "Unknown read-only property");
		}
		DBusMessage *reply = dbus_message_new_method_return(message);
		if (reply == NULL)
		{
			return NULL;
		}
		DBusMessageIter iter;
		dbus_message_iter_init_append(reply, &iter);
		if (!appendVersionVariant(&iter))
		{
			dbus_message_unref(reply);
			return NULL;
		}
		return reply;
	}

	if (strcmp(member, "GetAll") == 0)
	{
		DBusError error;
		dbus_error_init(&error);
		const char *interfaceName = NULL;
		if (!dbus_message_get_args(message, &error, DBUS_TYPE_STRING, &interfaceName, DBUS_TYPE_INVALID) ||
			interfaceName == NULL || strcmp(interfaceName, PORTAL_SETTINGS_IFACE) != 0)
		{
			dbus_error_free(&error);
			return dbus_message_new_error(message, DBUS_ERROR_INVALID_ARGS, "Unknown interface");
		}
		DBusMessage *reply = dbus_message_new_method_return(message);
		if (reply == NULL)
		{
			return NULL;
		}
		DBusMessageIter output;
		DBusMessageIter properties;
		dbus_message_iter_init_append(reply, &output);
		if (!dbus_message_iter_open_container(&output, DBUS_TYPE_ARRAY, "{sv}", &properties))
		{
			dbus_message_unref(reply);
			return NULL;
		}
		DBusMessageIter entry;
		const char *versionKey = "version";
		bool ok = dbus_message_iter_open_container(&properties, DBUS_TYPE_DICT_ENTRY, NULL, &entry) &&
			dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &versionKey) &&
			appendVersionVariant(&entry) &&
			dbus_message_iter_close_container(&properties, &entry) &&
			dbus_message_iter_close_container(&output, &properties);
		if (!ok)
		{
			dbus_message_unref(reply);
			return NULL;
		}
		return reply;
	}

	return dbus_message_new_error(message, DBUS_ERROR_UNKNOWN_METHOD, "Unknown Properties method");
}

static DBusHandlerResult handlePortalMessage(DBusConnection *connection, DBusMessage *message, void *userData)
{
	(void)userData;
	DBusMessage *reply = NULL;
	if (dbus_message_is_method_call(message, PORTAL_SETTINGS_IFACE, "ReadAll"))
	{
		PortalAppearance appearance = readAppearance();
		reply = handleReadAll(message, &appearance);
	}
	else if (dbus_message_is_method_call(message, PORTAL_SETTINGS_IFACE, "ReadOne") ||
		dbus_message_is_method_call(message, PORTAL_SETTINGS_IFACE, "Read"))
	{
		PortalAppearance appearance = readAppearance();
		reply = handleRead(message, &appearance);
	}
	else if (dbus_message_is_method_call(message, "org.freedesktop.impl.portal.FileChooser", "OpenFile") ||
		dbus_message_is_method_call(message, "org.freedesktop.impl.portal.FileChooser", "SaveFile"))
	{
		reply = veilPortalHandleFileChooserMessage(message);
	}
	else if (dbus_message_is_method_call(message, "org.freedesktop.DBus.Properties", "Get") ||
		dbus_message_is_method_call(message, "org.freedesktop.DBus.Properties", "GetAll"))
	{
		reply = veilPortalHandleFileChooserProperties(message);
		if (reply == NULL)
		{
			reply = handleProperties(message);
		}
	}
	else
	{
		return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
	}

	if (reply != NULL)
	{
		dbus_connection_send(connection, reply, NULL);
		dbus_message_unref(reply);
	}
	return DBUS_HANDLER_RESULT_HANDLED;
}

static void appendSettingChangedVariant(DBusMessageIter *iter, const PortalAppearance *appearance, bool isAccent)
{
	if (isAccent)
	{
		appendColorVariant(iter, appearance->accentId);
	}
	else
	{
		appendColorSchemeVariant(iter, appearance->themeMode);
	}
}

static void emitSettingChanged(DBusConnection *connection, const PortalAppearance *appearance, bool isAccent)
{
	const char *nameSpace = PORTAL_APPEARANCE_NAMESPACE;
	const char *key = isAccent ? "accent-color" : "color-scheme";
	DBusMessage *signalMessage = dbus_message_new_signal(PORTAL_OBJECT_PATH, PORTAL_SETTINGS_IFACE, "SettingChanged");
	if (signalMessage == NULL)
	{
		return;
	}
	DBusMessageIter iter;
	dbus_message_iter_init_append(signalMessage, &iter);
	if (dbus_message_iter_append_basic(&iter, DBUS_TYPE_STRING, &nameSpace) &&
		dbus_message_iter_append_basic(&iter, DBUS_TYPE_STRING, &key))
	{
		appendSettingChangedVariant(&iter, appearance, isAccent);
		dbus_connection_send(connection, signalMessage, NULL);
		dbus_connection_flush(connection);
	}
	dbus_message_unref(signalMessage);
}

static const char gIntrospectionXml[] =
	"<node>"
	"<interface name='org.freedesktop.impl.portal.Settings'>"
	"<method name='ReadAll'><arg name='namespaces' type='as' direction='in'/><arg name='values' type='a{sa{sv}}' direction='out'/></method>"
	"<method name='ReadOne'><arg name='namespace' type='s' direction='in'/><arg name='key' type='s' direction='in'/><arg name='value' type='v' direction='out'/></method>"
	"<method name='Read'><arg name='namespace' type='s' direction='in'/><arg name='key' type='s' direction='in'/><arg name='value' type='v' direction='out'/></method>"
	"<signal name='SettingChanged'><arg name='namespace' type='s'/><arg name='key' type='s'/><arg name='value' type='v'/></signal>"
	"<property name='version' type='u' access='read'/>"
	"</interface>"
	"<interface name='org.freedesktop.impl.portal.FileChooser'>"
	"<method name='OpenFile'><arg name='handle' type='o' direction='in'/><arg name='app_id' type='s' direction='in'/><arg name='parent_window' type='s' direction='in'/><arg name='title' type='s' direction='in'/><arg name='options' type='a{sv}' direction='in'/><arg name='response' type='u' direction='out'/><arg name='results' type='a{sv}' direction='out'/></method>"
	"<method name='SaveFile'><arg name='handle' type='o' direction='in'/><arg name='app_id' type='s' direction='in'/><arg name='parent_window' type='s' direction='in'/><arg name='title' type='s' direction='in'/><arg name='options' type='a{sv}' direction='in'/><arg name='response' type='u' direction='out'/><arg name='results' type='a{sv}' direction='out'/></method>"
	"<property name='version' type='u' access='read'/>"
	"</interface>"
	"</node>";

static DBusHandlerResult handleIntrospection(DBusConnection *connection, DBusMessage *message, void *userData)
{
	(void)userData;
	if (!dbus_message_is_method_call(message, "org.freedesktop.DBus.Introspectable", "Introspect"))
	{
		return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
	}
	DBusMessage *reply = dbus_message_new_method_return(message);
	if (reply == NULL)
	{
		return DBUS_HANDLER_RESULT_NEED_MEMORY;
	}
	const char *xml = gIntrospectionXml;
	dbus_message_append_args(reply, DBUS_TYPE_STRING, &xml, DBUS_TYPE_INVALID);
	dbus_connection_send(connection, reply, NULL);
	dbus_message_unref(reply);
	return DBUS_HANDLER_RESULT_HANDLED;
}

static DBusHandlerResult handleMessage(DBusConnection *connection, DBusMessage *message, void *userData)
{
	DBusHandlerResult result = handlePortalMessage(connection, message, userData);
	if (result != DBUS_HANDLER_RESULT_NOT_YET_HANDLED)
	{
		return result;
	}
	return handleIntrospection(connection, message, userData);
}

static const DBusObjectPathVTable gObjectVTable = {
	NULL,
	handleMessage,
	NULL,
	NULL,
	NULL,
	NULL
};

int main(void)
{
	const char *home = getenv("HOME");
	if (home == NULL || home[0] == '\0')
	{
		fprintf(stderr, "gellium-portal: HOME is unavailable\n");
		return 1;
	}
	int pathLength = snprintf(gConfigPath, sizeof(gConfigPath), "%s/.config/gellium/settings.conf", home);
	if (pathLength < 0 || (size_t)pathLength >= sizeof(gConfigPath))
	{
		fprintf(stderr, "gellium-portal: settings path is too long\n");
		return 1;
	}

	dbus_threads_init_default();
	DBusError error;
	dbus_error_init(&error);
	DBusConnection *connection = dbus_bus_get_private(DBUS_BUS_SESSION, &error);
	if (connection == NULL || dbus_error_is_set(&error))
	{
		fprintf(stderr, "gellium-portal: session bus unavailable: %s\n", error.message != NULL ? error.message : "unknown error");
		dbus_error_free(&error);
		return 1;
	}
	dbus_connection_set_exit_on_disconnect(connection, FALSE);
	int nameResult = dbus_bus_request_name(connection, PORTAL_BUS_NAME, DBUS_NAME_FLAG_DO_NOT_QUEUE, &error);
	if (dbus_error_is_set(&error) || (nameResult != DBUS_REQUEST_NAME_REPLY_PRIMARY_OWNER && nameResult != DBUS_REQUEST_NAME_REPLY_ALREADY_OWNER))
	{
		fprintf(stderr, "gellium-portal: cannot own portal backend name\n");
		dbus_error_free(&error);
		dbus_connection_close(connection);
		dbus_connection_unref(connection);
		return 1;
	}
	if (!dbus_connection_register_object_path(connection, PORTAL_OBJECT_PATH, &gObjectVTable, NULL))
	{
		fprintf(stderr, "gellium-portal: cannot register portal object path\n");
		dbus_connection_close(connection);
		dbus_connection_unref(connection);
		return 1;
	}

	struct sigaction action;
	memset(&action, 0, sizeof(action));
	action.sa_handler = stopPortal;
	sigemptyset(&action.sa_mask);
	sigaction(SIGINT, &action, NULL);
	sigaction(SIGTERM, &action, NULL);

	PortalAppearance previous = readAppearance();
	while (gRunning && dbus_connection_get_is_connected(connection))
	{
		dbus_connection_read_write(connection, 250);
		while (dbus_connection_dispatch(connection) == DBUS_DISPATCH_DATA_REMAINS)
		{
		}
		PortalAppearance current = readAppearance();
		if (current.accentId != previous.accentId)
		{
			emitSettingChanged(connection, &current, true);
		}
		if (current.themeMode != previous.themeMode)
		{
			emitSettingChanged(connection, &current, false);
		}
		previous = current;
	}

	dbus_connection_unregister_object_path(connection, PORTAL_OBJECT_PATH);
	dbus_connection_close(connection);
	dbus_connection_unref(connection);
	return 0;
}
