#pragma once

#include "Radio.h"

#include <QList>
#include <QMetaObject>
#include <QStringList>
#include <QVariantList>

class FakeRadio : public Radio
{
public:
    struct Entry {
        uint id;
        QString number;
        QString kind;
        qlonglong when;
        uint duration;
    };

    QStringList log;
    QList<Entry> history;
    bool refuse = false;
    bool stuck = false;
    bool denied = false;

    void start(const QString &call = QString())
    {
        m_next.ready = true;
        m_next.modem = QStringLiteral("modem:ril_0");
        m_next.registration = QStringLiteral("home");
        m_next.operatorName = QStringLiteral("Test Operator");
        setCall(call);
    }

    void startAudio(const QStringList &outputs = {})
    {
        m_next.audio = QStringLiteral("audio:android-audio");
        m_next.audioMode = QStringLiteral("normal");
        m_next.micMuted = false;
        m_next.audioOutputs = outputs;
        m_next.audioOutput = outputs.value(0);
        publish(m_next);
    }

    void stop()
    {
        const qlonglong serial = m_next.history;
        m_next = State();
        m_next.ready = true;
        m_next.history = serial;
        m_pending = 0;
        publish(m_next);
    }

    void setRegistration(const QString &registration)
    {
        m_next.registration = registration;
        publish(m_next);
    }

    void setCall(const QString &status, const QString &number = QStringLiteral("5557654321"))
    {
        m_next.calls.clear();
        if (!status.isEmpty())
            m_next.calls << Call{QStringLiteral("call:ril_0.voicecall01"), status, number};
        publish(m_next);
    }

    void setHistory(const QList<Entry> &entries)
    {
        history = entries;
        ++m_next.history;
        publish(m_next);
    }

    void finish()
    {
        stuck = false;
        --m_pending;
        ++m_next.dialed;
        setCall(QStringLiteral("dialing"));
    }

    void control(const QString &device, const QString &operation, const QVariantMap &arguments,
                 const Done &done) override
    {
        QMetaObject::invokeMethod(this, [this, device, operation, arguments, done] {
            QVariantMap reply;
            const bool succeeded = perform(device, operation, arguments, reply);
            if (done)
                done(succeeded, reply);
        }, Qt::QueuedConnection);
    }

private:
    void fail(const QString &operation)
    {
        ++m_next.failures;
        m_next.failed = operation;
        publish(m_next);
    }

    bool perform(const QString &device, const QString &operation, const QVariantMap &arguments, QVariantMap &reply)
    {
        if (!state().ready || state().modem.isEmpty())
            return false;
        const bool call = device.startsWith(QStringLiteral("call:"));
        if (operation == QStringLiteral("dial")) {
            log << QStringLiteral("dial ") + arguments.value(QStringLiteral("number")).toString();
            if (stuck) {
                ++m_pending;
            } else if (refuse) {
                fail(operation);
            } else {
                ++m_next.dialed;
                setCall(QStringLiteral("dialing"));
            }
        } else if (operation == QStringLiteral("hangup_all")) {
            if (m_pending) {
                fail(operation);
            } else {
                log << QStringLiteral("hangup");
                setCall(QString());
            }
        } else if (call && operation == QStringLiteral("answer")) {
            log << QStringLiteral("answer");
            if (!m_next.calls.isEmpty()) {
                m_next.calls.first().status = QStringLiteral("active");
                publish(m_next);
            }
        } else if (call && operation == QStringLiteral("hangup")) {
            log << QStringLiteral("end");
            setCall(QString());
        } else if (device == m_next.audio && operation == QStringLiteral("set_mode")) {
            m_next.audioMode = arguments.value(QStringLiteral("mode")).toString();
            if (!m_next.audioOutputs.isEmpty())
                m_next.audioOutput = m_next.audioMode == QStringLiteral("in_call")
                        && m_next.audioOutputs.contains(QStringLiteral("earpiece"))
                    ? QStringLiteral("earpiece") : QStringLiteral("speaker");
            log << QStringLiteral("mode ") + m_next.audioMode;
            publish(m_next);
        } else if (device == m_next.audio && operation == QStringLiteral("set_output")) {
            const QString output = arguments.value(QStringLiteral("output")).toString();
            if (!m_next.audioOutputs.contains(output))
                return false;
            m_next.audioOutput = output;
            log << QStringLiteral("output ") + output;
            publish(m_next);
        } else if (device == m_next.audio && operation == QStringLiteral("set_mic_mute")) {
            m_next.micMuted = arguments.value(QStringLiteral("muted")).toBool();
            log << QStringLiteral("mute ") + QString::number(m_next.micMuted);
            publish(m_next);
        } else if (operation == QStringLiteral("send_tones")) {
            log << QStringLiteral("tone ") + arguments.value(QStringLiteral("tones")).toString();
        } else if (operation == QStringLiteral("history") && !denied) {
            const int offset = arguments.value(QStringLiteral("offset")).toInt();
            reply.insert(QStringLiteral("total"), QString::number(history.size()));
            for (int index = 0; index < 60 && offset + index < history.size(); ++index) {
                const Entry &entry = history.at(offset + index);
                reply.insert(QStringLiteral("e%1").arg(index),
                             QStringLiteral("%1|%2|%3|%4|%5").arg(entry.id).arg(entry.when).arg(entry.duration)
                                 .arg(entry.kind, entry.number));
            }
        } else if (operation == QStringLiteral("history_delete")) {
            const QStringList ids = arguments.value(QStringLiteral("ids")).toString().split(QLatin1Char(','));
            log << QStringLiteral("delete ") + ids.join(QLatin1Char(' '));
            history.removeIf([&ids](const Entry &entry) { return ids.contains(QString::number(entry.id)); });
            ++m_next.history;
            publish(m_next);
        } else {
            return false;
        }
        return true;
    }

    State m_next;
    int m_pending = 0;
};
