#pragma once

#include "Radio.h"

#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>

class Telephony : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool inCall READ inCall NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    explicit Telephony(Radio *radio, QObject *parent = nullptr, int dialTimeout = 30000);

    bool available() const;
    bool inCall() const;
    QString status() const;
    QString error() const;

    Q_INVOKABLE void dial(const QString &number);
    Q_INVOKABLE void hangUp();
    Q_INVOKABLE void dismissError();

signals:
    void changed();

private:
    void update();
    void endCalls();
    void dialFailed();
    bool has(const QString &status) const;

    Radio *m_radio;
    QString m_modem;
    QString m_error;
    QSet<QString> m_known;
    QTimer m_dialTimer;
    qlonglong m_dialed = 0;
    qlonglong m_failures = 0;
    quint64 m_attempt = 0;
    bool m_dialing = false;
    bool m_abandoned = false;
};
