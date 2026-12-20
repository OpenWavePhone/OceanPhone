#pragma once

#include <QDBusConnection>
#include <QList>
#include <QObject>
#include <QString>
#include <QVariantList>

class CallHistory : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList rows READ rows NOTIFY changed)
    Q_PROPERTY(bool missedOnly READ missedOnly WRITE setMissedOnly NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(bool loaded READ loaded NOTIFY changed)

public:
    explicit CallHistory(const QDBusConnection &bus, QObject *parent = nullptr);

    QVariantList rows() const;
    bool missedOnly() const;
    void setMissedOnly(bool missedOnly);
    QString error() const;
    bool loaded() const;

    Q_INVOKABLE void remove(const QVariantList &ids);

public slots:
    void reload();

signals:
    void changed();

private:
    struct Call {
        uint id;
        QString number;
        QString kind;
        qlonglong when;
        uint duration;
    };

    QDBusConnection m_bus;
    QList<Call> m_calls;
    QString m_error;
    quint64 m_generation = 0;
    bool m_missedOnly = false;
    bool m_loaded = false;
};
