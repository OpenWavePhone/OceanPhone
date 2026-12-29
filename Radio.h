#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

#include <functional>

class Radio : public QObject
{
    Q_OBJECT

public:
    struct Call {
        QString id;
        QString status;
        QString number;
    };

    struct State {
        bool ready = false;
        QString modem;
        QString registration;
        QString operatorName;
        qlonglong history = 0;
        qlonglong dialed = 0;
        qlonglong failures = 0;
        QString failed;
        QString audio;
        QString audioMode;
        QString audioOutput;
        QStringList audioOutputs;
        bool micMuted = false;
        QList<Call> calls;
    };

    using Done = std::function<void(bool, const QVariantMap &)>;

    using QObject::QObject;

    const State &state() const { return m_state; }

    virtual void control(const QString &device, const QString &operation,
                         const QVariantMap &arguments = {}, const Done &done = {}) = 0;

signals:
    void changed();

protected:
    void publish(const State &state)
    {
        m_state = state;
        emit changed();
    }

private:
    State m_state;
};
