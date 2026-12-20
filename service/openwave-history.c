#define OFONO_API_SUBJECT_TO_CHANGE

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <dbus/dbus.h>
#include <glib.h>

#include <gdbus/gdbus.h>
#include <ofono/dbus.h>
#include <ofono/history.h>
#include <ofono/log.h>
#include <ofono/plugin.h>
#include <ofono/types.h>

#include "openwave-caller.h"

#define HISTORY_PATH "/"
#define HISTORY_INTERFACE "org.openwave.CallHistory"
#define HISTORY_DENIED HISTORY_INTERFACE ".Error.Denied"
#define HISTORY_LIMIT 500

struct record {
	guint32 id;
	char *number;
	char *kind;
	gint64 when;
	guint32 duration;
};

struct request {
	DBusConnection *connection;
	DBusMessage *message;
};

static GQueue records = G_QUEUE_INIT;
static guint32 next_id = 1;
static char *store;

static void record_free(gpointer data)
{
	struct record *record = data;

	g_free(record->number);
	g_free(record->kind);
	g_free(record);
}

static gint newest_first(gconstpointer a, gconstpointer b, gpointer data)
{
	const struct record *first = a;
	const struct record *second = b;

	return first->id < second->id ? 1 : -1;
}

static void load_records(void)
{
	GKeyFile *file = g_key_file_new();
	char **groups;
	gsize i;

	if (!g_key_file_load_from_file(file, store, G_KEY_FILE_NONE, NULL)) {
		g_key_file_free(file);
		return;
	}

	groups = g_key_file_get_groups(file, NULL);

	for (i = 0; groups[i]; i++) {
		struct record *record = g_new0(struct record, 1);
		guint64 id = g_ascii_strtoull(groups[i], NULL, 10);

		record->id = (guint32) id;
		record->number = g_key_file_get_string(file, groups[i],
							"number", NULL);
		record->kind = g_key_file_get_string(file, groups[i],
							"kind", NULL);
		record->when = g_key_file_get_int64(file, groups[i],
							"when", NULL);
		record->duration = (guint32) g_key_file_get_uint64(file,
					groups[i], "duration", NULL);

		if (!id || id >= G_MAXUINT32 || !record->number || !record->kind
				|| !g_utf8_validate(record->number, -1, NULL)
				|| !g_utf8_validate(record->kind, -1, NULL)) {
			record_free(record);
			continue;
		}

		g_queue_insert_sorted(&records, record, newest_first, NULL);
		next_id = MAX(next_id, record->id + 1);
	}

	g_strfreev(groups);
	g_key_file_free(file);
}

static void save_records(void)
{
	GKeyFile *file = g_key_file_new();
	GError *error = NULL;
	char *text;
	gsize length;
	GList *l;

	for (l = records.head; l; l = l->next) {
		const struct record *record = l->data;
		char group[16];

		g_snprintf(group, sizeof(group), "%u", record->id);
		g_key_file_set_string(file, group, "number", record->number);
		g_key_file_set_string(file, group, "kind", record->kind);
		g_key_file_set_int64(file, group, "when", record->when);
		g_key_file_set_uint64(file, group, "duration",
							record->duration);
	}

	text = g_key_file_to_data(file, &length, NULL);

	if (!g_file_set_contents_full(store, text, (gssize) length,
				G_FILE_SET_CONTENTS_CONSISTENT, 0600, &error)) {
		ofono_error("Call history could not be saved: %s",
							error->message);
		g_error_free(error);
	}

	g_free(text);
	g_key_file_free(file);
}

static void changed(void)
{
	g_dbus_emit_signal(ofono_dbus_get_connection(), HISTORY_PATH,
				HISTORY_INTERFACE, "Changed", DBUS_TYPE_INVALID);
}

static void add_record(const struct ofono_call *call, const char *kind,
					time_t when, time_t duration)
{
	struct record *record = g_new0(struct record, 1);
	const char *number = "";

	if (call->clip_validity == OFONO_CLIP_VALIDITY_VALID)
		number = call->phone_number.number;

	record->id = next_id++;

	if (!g_utf8_validate(number, -1, NULL))
		record->number = g_strdup("");
	else if (call->phone_number.type == 145 && number[0]
							&& number[0] != '+')
		record->number = g_strconcat("+", number, NULL);
	else
		record->number = g_strdup(number);

	record->kind = g_strdup(kind);
	record->when = when;
	record->duration = duration > 0 ? (guint32) duration : 0;

	g_queue_push_head(&records, record);

	while (records.length > HISTORY_LIMIT)
		record_free(g_queue_pop_tail(&records));

	save_records();
	changed();
}

static int history_probe(struct ofono_history_context *context)
{
	return 0;
}

static void history_remove(struct ofono_history_context *context)
{
}

static void history_call_ended(struct ofono_history_context *context,
				const struct ofono_call *call,
				time_t answered, time_t end)
{
	gboolean incoming =
		call->direction == OFONO_CALL_DIRECTION_MOBILE_TERMINATED;
	const char *kind;

	if (answered)
		kind = incoming ? "incoming" : "outgoing";
	else
		kind = incoming ? "declined" : "unanswered";

	add_record(call, kind, answered ? answered : end,
				answered ? end - answered : 0);
}

static void history_call_missed(struct ofono_history_context *context,
				const struct ofono_call *call, time_t when)
{
	add_record(call, "missed", when, 0);
}

static struct ofono_history_driver history_driver = {
	.name = "openwave",
	.probe = history_probe,
	.remove = history_remove,
	.call_ended = history_call_ended,
	.call_missed = history_call_missed,
};

static void reply_list(struct request *request)
{
	DBusMessage *reply = dbus_message_new_method_return(request->message);
	DBusMessageIter iter, array, entry;
	GList *l;

	if (!reply)
		return;

	dbus_message_iter_init_append(reply, &iter);
	dbus_message_iter_open_container(&iter, DBUS_TYPE_ARRAY, "(ussxu)",
								&array);

	for (l = records.head; l; l = l->next) {
		const struct record *record = l->data;
		dbus_uint32_t id = record->id;
		dbus_uint32_t duration = record->duration;
		dbus_int64_t when = record->when;

		dbus_message_iter_open_container(&array, DBUS_TYPE_STRUCT,
								NULL, &entry);
		dbus_message_iter_append_basic(&entry, DBUS_TYPE_UINT32, &id);
		dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING,
							&record->number);
		dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING,
							&record->kind);
		dbus_message_iter_append_basic(&entry, DBUS_TYPE_INT64, &when);
		dbus_message_iter_append_basic(&entry, DBUS_TYPE_UINT32,
								&duration);
		dbus_message_iter_close_container(&array, &entry);
	}

	dbus_message_iter_close_container(&iter, &array);
	g_dbus_send_message(request->connection, reply);
}

static void reply_delete(struct request *request)
{
	dbus_uint32_t *ids = NULL;
	int count = 0, i;
	gboolean removed = FALSE;
	GList *l;

	if (!dbus_message_get_args(request->message, NULL,
				DBUS_TYPE_ARRAY, DBUS_TYPE_UINT32, &ids, &count,
				DBUS_TYPE_INVALID)) {
		g_dbus_send_error(request->connection, request->message,
				DBUS_ERROR_INVALID_ARGS, "Expected call ids");
		return;
	}

	for (l = records.head; l; ) {
		struct record *record = l->data;
		GList *next = l->next;

		for (i = 0; i < count; i++) {
			if (ids[i] != record->id)
				continue;

			record_free(record);
			g_queue_delete_link(&records, l);
			removed = TRUE;
			break;
		}

		l = next;
	}

	if (removed)
		save_records();

	g_dbus_send_reply(request->connection, request->message,
							DBUS_TYPE_INVALID);

	if (removed)
		changed();
}

static void request_free(void *data)
{
	struct request *request = data;

	dbus_message_unref(request->message);
	dbus_connection_unref(request->connection);
	g_free(request);
}

static void caller_resolved(DBusPendingCall *pending, void *data)
{
	struct request *request = data;
	DBusMessage *reply = dbus_pending_call_steal_reply(pending);

	if (!openwave_caller_is_phone(reply))
		g_dbus_send_error(request->connection, request->message,
				HISTORY_DENIED,
				"Only the Phone app may use the call history");
	else if (dbus_message_is_method_call(request->message,
						HISTORY_INTERFACE, "List"))
		reply_list(request);
	else
		reply_delete(request);

	if (reply)
		dbus_message_unref(reply);
}

static DBusMessage *authorize(DBusConnection *connection, DBusMessage *message,
								void *data)
{
	const char *sender = dbus_message_get_sender(message);
	DBusPendingCall *pending = NULL;
	struct request *request;
	DBusMessage *call;

	call = sender ? openwave_caller_question(sender) : NULL;

	if (!call || !dbus_connection_send_with_reply(connection, call,
							&pending, 5000)
			|| !pending) {
		if (call)
			dbus_message_unref(call);

		return g_dbus_create_error(message, HISTORY_DENIED,
					"The caller could not be checked");
	}

	dbus_message_unref(call);

	request = g_new0(struct request, 1);
	request->connection = dbus_connection_ref(connection);
	request->message = dbus_message_ref(message);

	if (!dbus_pending_call_set_notify(pending, caller_resolved, request,
							request_free))
		request_free(request);

	dbus_pending_call_unref(pending);

	return NULL;
}

static const GDBusMethodTable history_methods[] = {
	{ GDBUS_ASYNC_METHOD("List", NULL,
			GDBUS_ARGS({ "calls", "a(ussxu)" }), authorize) },
	{ GDBUS_ASYNC_METHOD("Delete",
			GDBUS_ARGS({ "ids", "au" }), NULL, authorize) },
	{ }
};

static const GDBusSignalTable history_signals[] = {
	{ GDBUS_SIGNAL("Changed", NULL) },
	{ }
};

static int history_init(void)
{
	const char *directory = g_getenv("STATE_DIRECTORY");
	int error;

	store = g_build_filename(directory ? directory : "/var/lib/ofono",
						"openwave-calls", NULL);
	load_records();

	if (!g_dbus_register_interface(ofono_dbus_get_connection(),
				HISTORY_PATH, HISTORY_INTERFACE,
				history_methods, history_signals,
				NULL, NULL, NULL)) {
		ofono_error("Call history interface could not be registered");
		return -EIO;
	}

	error = ofono_history_driver_register(&history_driver);

	if (error < 0)
		g_dbus_unregister_interface(ofono_dbus_get_connection(),
					HISTORY_PATH, HISTORY_INTERFACE);

	return error;
}

static void history_exit(void)
{
	ofono_history_driver_unregister(&history_driver);
	g_dbus_unregister_interface(ofono_dbus_get_connection(),
					HISTORY_PATH, HISTORY_INTERFACE);
	g_queue_clear_full(&records, record_free);
	g_clear_pointer(&store, g_free);
}

OFONO_PLUGIN_DEFINE(openwave_history, "OpenWave call history", VERSION,
		OFONO_PLUGIN_PRIORITY_DEFAULT, history_init, history_exit)
