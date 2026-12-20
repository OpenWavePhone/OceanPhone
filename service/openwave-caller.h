#ifndef OPENWAVE_CALLER_H
#define OPENWAVE_CALLER_H

#include <dbus/dbus.h>
#include <glib.h>

DBusMessage *openwave_caller_question(const char *sender);
gboolean openwave_caller_is_phone(DBusMessage *reply);

#endif
