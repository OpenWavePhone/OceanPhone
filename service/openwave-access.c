#define OFONO_API_SUBJECT_TO_CHANGE

#include <errno.h>

#include <dbus/dbus.h>
#include <glib.h>

#include <ofono/dbus.h>
#include <ofono/dbus-access.h>
#include <ofono/log.h>
#include <ofono/plugin.h>

#include "OpenWaveIdentity.h"
#include "openwave-caller.h"

#define SHELL_PIDFILE "/run/openwave/ocean.pid"
#define ANSWER_TIMEOUT 2000

static DBusMessage *ask(DBusMessage *call)
{
	DBusMessage *reply;

	if (!call)
		return NULL;

	reply = dbus_connection_send_with_reply_and_block(
			ofono_dbus_get_connection(), call, ANSWER_TIMEOUT, NULL);
	dbus_message_unref(call);

	return reply;
}

static gboolean credentials(const char *sender, guint32 *uid, guint32 *pid)
{
	DBusMessage *call, *reply;
	DBusMessageIter iter, dict, entry, value;
	gboolean have_uid = FALSE, have_pid = FALSE;

	call = dbus_message_new_method_call(DBUS_SERVICE_DBUS, DBUS_PATH_DBUS,
			DBUS_INTERFACE_DBUS, "GetConnectionCredentials");

	if (call && !dbus_message_append_args(call, DBUS_TYPE_STRING, &sender,
							DBUS_TYPE_INVALID)) {
		dbus_message_unref(call);
		return FALSE;
	}

	reply = ask(call);

	if (!reply)
		return FALSE;

	if (!dbus_message_has_signature(reply, "a{sv}")
			|| !dbus_message_iter_init(reply, &iter)) {
		dbus_message_unref(reply);
		return FALSE;
	}

	dbus_message_iter_recurse(&iter, &dict);

	while (dbus_message_iter_get_arg_type(&dict) == DBUS_TYPE_DICT_ENTRY) {
		const char *key;

		dbus_message_iter_recurse(&dict, &entry);
		dbus_message_iter_get_basic(&entry, &key);
		dbus_message_iter_next(&entry);
		dbus_message_iter_recurse(&entry, &value);

		if (dbus_message_iter_get_arg_type(&value) == DBUS_TYPE_UINT32) {
			if (g_str_equal(key, "UnixUserID")) {
				dbus_message_iter_get_basic(&value, uid);
				have_uid = TRUE;
			} else if (g_str_equal(key, "ProcessID")) {
				dbus_message_iter_get_basic(&value, pid);
				have_pid = TRUE;
			}
		}

		dbus_message_iter_next(&dict);
	}

	dbus_message_unref(reply);

	return have_uid && have_pid;
}

static gboolean caller_may_control_calls(const char *sender)
{
	guint32 uid = 0, pid = 0;
	DBusMessage *reply;
	gboolean phone;

	if (!sender || !credentials(sender, &uid, &pid))
		return FALSE;

	if (!uid || openwave_supervised_session_process(uid, pid,
							SHELL_PIDFILE))
		return TRUE;

	reply = ask(openwave_caller_question(sender));
	phone = openwave_caller_is_phone(reply);

	if (reply)
		dbus_message_unref(reply);

	return phone;
}

static enum ofono_dbus_access method_access(const char *sender,
				enum ofono_dbus_access_intf intf,
				int method, const char *arg)
{
	if (intf != OFONO_DBUS_ACCESS_INTF_VOICECALL
			&& intf != OFONO_DBUS_ACCESS_INTF_VOICECALLMGR)
		return OFONO_DBUS_ACCESS_DONT_CARE;

	if (caller_may_control_calls(sender))
		return OFONO_DBUS_ACCESS_ALLOW;

	ofono_warn("Refused %s from %s",
			ofono_dbus_access_method_name(intf, method), sender);

	return OFONO_DBUS_ACCESS_DENY;
}

static const struct ofono_dbus_access_plugin access_plugin = {
	.name = "openwave",
	.priority = OFONO_DBUS_ACCESS_PRIORITY_DEFAULT,
	.method_access = method_access,
};

static int access_init(void)
{
	return ofono_dbus_access_plugin_register(&access_plugin);
}

static void access_exit(void)
{
	ofono_dbus_access_plugin_unregister(&access_plugin);
}

OFONO_PLUGIN_DEFINE(openwave_access, "OpenWave call access", VERSION,
		OFONO_PLUGIN_PRIORITY_DEFAULT, access_init, access_exit)
