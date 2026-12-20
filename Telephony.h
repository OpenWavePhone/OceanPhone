#pragma once

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QMap>
#include <QObject>
#include <QString>
#include <QVariantMap>

#include <functional>

class Telephony : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool inCall READ inCall NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    explicit Telephony(const QDBusConnection &bus, QObject *parent = nullptr,
                       int dialTimeout = 30000);

    bool available() const;
    bool inCall() const;
    QString status() const;
    QString error() const;

    Q_INVOKABLE void dial(const QString &number);
    Q_INVOKABLE void hangUp();
    Q_INVOKABLE void dismissError();

signals:
    void changed();

private slots:
    void modemListChanged();
    void propertyChanged(const QDBusMessage &message);
    void callAdded(const QDBusMessage &message);
    void callRemoved(const QDBusMessage &message);

private:
    void reload();
    void reset();
    void readNetwork();
    void readCalls();
    void endCalls();
    void ask(const QString &path, const QString &interface, const QString &method,
             const QVariantList &arguments,
             const std::function<void(const QDBusMessage &)> &done, int timeout = 5000);

    QDBusConnection m_bus;
    QString m_modem;
    QString m_operator;
    QString m_registration;
    QString m_error;
    QMap<QString, QString> m_calls;
    quint64 m_generation = 0;
    int m_dialTimeout;
    bool m_dialing = false;
    bool m_abandoned = false;
};
