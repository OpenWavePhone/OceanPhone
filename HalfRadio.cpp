#include "HalfRadio.h"

#include <OpenWave/half.h>

#include <QDebug>
#include <QMetaObject>
#include <QSocketNotifier>

#include <vector>

namespace {

QString text(const half_record *record, const char *key)
{
    return QString::fromUtf8(half_record_get_string(record, key));
}

qlonglong integer(const half_record *record, const char *key)
{
    int64_t value = 0;
    half_record_get_integer(record, key, &value);
    return value;
}

}

class HalfRadioWorker : public QObject
{
public:
    explicit HalfRadioWorker(std::function<void(const Radio::State &)> publish)
        : m_publish(std::move(publish))
    {
    }

    void start()
    {
        if (half_client_new(&m_client) != HALF_OK) {
            qWarning() << "Cannot reach the hardware service:" << half_client_error_detail(nullptr);
            refresh();
            return;
        }
        m_notifier = new QSocketNotifier(half_get_fd(m_client), QSocketNotifier::Read, this);
        connect(m_notifier, &QSocketNotifier::activated, this, [this] {
            m_dirty = false;
            half_dispatch(m_client);
            if (m_dirty)
                refresh();
        });
        const int result = half_subscribe(m_client, &HalfRadioWorker::event, this);
        if (result != HALF_OK)
            qWarning() << "Cannot watch the hardware service:" << half_strerror(result);
        refresh();
    }

    void stop()
    {
        delete m_notifier;
        m_notifier = nullptr;
        half_client_free(m_client);
        m_client = nullptr;
    }

    bool control(const QString &device, const QString &operation, const QVariantMap &arguments,
                 QVariantMap &reply)
    {
        if (!m_client)
            return false;
        QList<QByteArray> strings;
        strings.reserve(arguments.size() * 2);
        std::vector<half_property> properties;
        for (auto argument = arguments.cbegin(); argument != arguments.cend(); ++argument) {
            strings << argument.key().toUtf8();
            half_property property = {strings.constLast().constData(), HALF_VALUE_STRING, nullptr, 0, 0};
            if (argument->typeId() == QMetaType::Bool) {
                property.type = HALF_VALUE_BOOLEAN;
                property.integer = argument->toBool();
            } else if (argument->typeId() == QMetaType::Int || argument->typeId() == QMetaType::LongLong) {
                property.type = HALF_VALUE_INTEGER;
                property.integer = argument->toLongLong();
            } else {
                strings << argument->toString().toUtf8();
                property.text = strings.constLast().constData();
            }
            properties.push_back(property);
        }
        half_list *list = nullptr;
        const int result = half_control(m_client, device.toUtf8().constData(), operation.toUtf8().constData(),
                                        properties.data(), properties.size(), &list);
        if (result != HALF_OK) {
            qWarning() << "Telephony request failed:" << operation << half_strerror(result);
            return false;
        }
        const half_record *record = half_list_at(list, 0);
        for (size_t i = 0; i < half_record_size(record); ++i) {
            const char *key = half_record_key(record, i);
            reply.insert(QString::fromUtf8(key), QString::fromUtf8(half_record_text(record, key)));
        }
        half_list_free(list);
        return true;
    }

private:
    static void event(half_event_type type, const half_record *record, void *data)
    {
        const char *subsystem = record ? half_record_get_string(record, "subsystem") : nullptr;
        if (type == HALF_EVENT_SERVICE_LOST || type == HALF_EVENT_SERVICE_RESTORED
            || type == HALF_EVENT_DROPPED || qstrcmp(subsystem, "modem") == 0 || qstrcmp(subsystem, "call") == 0
            || qstrcmp(subsystem, "audio") == 0)
            static_cast<HalfRadioWorker *>(data)->m_dirty = true;
    }

    void refresh()
    {
        Radio::State state;
        state.ready = true;
        half_list *modems = nullptr;
        half_list *calls = nullptr;
        if (m_client && half_list_devices(m_client, "modem", &modems) == HALF_OK) {
            const half_record *first = nullptr;
            for (size_t i = 0; i < half_list_size(modems); ++i) {
                const half_record *record = half_list_at(modems, i);
                if (!first || text(record, "id") < text(first, "id"))
                    first = record;
            }
            if (first) {
                state.modem = text(first, "id");
                state.registration = text(first, "registration");
                state.operatorName = text(first, "operator");
                state.history = integer(first, "history");
                state.dialed = integer(first, "dialed");
                state.failures = integer(first, "failures");
                state.failed = text(first, "failed");
            }
        }
        if (!state.modem.isEmpty() && half_list_devices(m_client, "call", &calls) == HALF_OK) {
            const QString prefix = QStringLiteral("call:") + state.modem.section(QLatin1Char(':'), 1)
                + QLatin1Char('.');
            for (size_t i = 0; i < half_list_size(calls); ++i) {
                const half_record *record = half_list_at(calls, i);
                const Radio::Call call{text(record, "id"), text(record, "status"), text(record, "number")};
                if (call.id.startsWith(prefix))
                    state.calls << call;
            }
        }
        half_list *audio = nullptr;
        if (m_client && half_list_devices(m_client, "audio", &audio) == HALF_OK) {
            for (size_t i = 0; i < half_list_size(audio); ++i) {
                const half_record *record = half_list_at(audio, i);
                if (!half_record_get_string(record, "mode"))
                    continue;
                if (state.audio.isEmpty() || text(record, "id") < state.audio) {
                    int muted = 0;
                    half_record_get_boolean(record, "mic_muted", &muted);
                    state.audio = text(record, "id");
                    state.audioMode = text(record, "mode");
                    state.audioOutput = text(record, "output");
                    state.audioOutputs = text(record, "outputs").split(QLatin1Char(' '), Qt::SkipEmptyParts);
                    state.micMuted = muted != 0;
                }
            }
        }
        half_list_free(modems);
        half_list_free(calls);
        half_list_free(audio);
        m_publish(state);
    }

    std::function<void(const Radio::State &)> m_publish;
    half_client *m_client = nullptr;
    QSocketNotifier *m_notifier = nullptr;
    bool m_dirty = false;
};

HalfRadio::HalfRadio(QObject *parent)
    : Radio(parent)
{
    m_worker = std::make_unique<HalfRadioWorker>([this](const State &state) {
        QMetaObject::invokeMethod(this, [this, state] { publish(state); }, Qt::QueuedConnection);
    });
    m_worker->moveToThread(&m_thread);
    m_thread.start();
    QMetaObject::invokeMethod(m_worker.get(), [worker = m_worker.get()] { worker->start(); },
                              Qt::QueuedConnection);
}

HalfRadio::~HalfRadio()
{
    QMetaObject::invokeMethod(m_worker.get(), [worker = m_worker.get()] { worker->stop(); },
                              Qt::BlockingQueuedConnection);
    m_thread.quit();
    m_thread.wait();
}

void HalfRadio::control(const QString &device, const QString &operation, const QVariantMap &arguments,
                        const Done &done)
{
    QMetaObject::invokeMethod(m_worker.get(), [this, worker = m_worker.get(), device, operation, arguments, done] {
        QVariantMap reply;
        const bool succeeded = worker->control(device, operation, arguments, reply);
        if (done)
            QMetaObject::invokeMethod(this, [done, succeeded, reply] { done(succeeded, reply); },
                                      Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}
