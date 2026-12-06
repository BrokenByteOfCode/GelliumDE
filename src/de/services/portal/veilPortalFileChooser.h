#ifndef VEIL_PORTAL_FILE_CHOOSER_H
#define VEIL_PORTAL_FILE_CHOOSER_H

#include <dbus/dbus.h>
#include <stdbool.h>

DBusMessage *veilPortalHandleFileChooserMessage(DBusMessage *message);
DBusMessage *veilPortalHandleFileChooserProperties(DBusMessage *message);

#endif
