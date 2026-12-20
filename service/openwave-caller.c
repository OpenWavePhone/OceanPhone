#include "openwave-caller.h"

#define ALLOWED_APP "com.openwave.phone"

DBusMessage *openwave_caller_question(const char *sender)
{
	DBusMessage *call = dbus_message_new_method_call(
			"org.openwave.Applications",
			"/org/openwave/Applications",
			"org.openwave.Applications1", "ResolveCaller");

	if (call && !dbus_message_append_args(call, DBUS_TYPE_STRING, &sender,
							DBUS_TYPE_INVALID)) {
		dbus_message_unref(call);
		return NULL;
	}

	return call;
}

gboolean openwave_caller_is_phone(DBusMessage *reply)
{
	DBusMessageIter iter, dict, entry, value;
	gboolean app = FALSE;
	dbus_bool_t trusted = FALSE;

	if (!reply || dbus_message_get_type(reply)
					!= DBUS_MESSAGE_TYPE_METHOD_RETURN
			|| !dbus_message_has_signature(reply, "a{sv}")
			|| !dbus_message_iter_init(reply, &iter))
		return FALSE;

	dbus_message_iter_recurse(&iter, &dict);

	while (dbus_message_iter_get_arg_type(&dict) == DBUS_TYPE_DICT_ENTRY) {
		const char *key, *text;
		int type;

		dbus_message_iter_recurse(&dict, &entry);
		dbus_message_iter_get_basic(&entry, &key);
		dbus_message_iter_next(&entry);
		dbus_message_iter_recurse(&entry, &value);
		type = dbus_message_iter_get_arg_type(&value);

		if (g_str_equal(key, "appId") && type == DBUS_TYPE_STRING) {
			dbus_message_iter_get_basic(&value, &text);
			app = g_str_equal(text, ALLOWED_APP);
		} else if (g_str_equal(key, "trusted")
						&& type == DBUS_TYPE_BOOLEAN) {
			dbus_message_iter_get_basic(&value, &trusted);
		}

		dbus_message_iter_next(&dict);
	}

	return app && trusted;
}
