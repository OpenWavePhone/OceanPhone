#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

class DialNumber : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString number READ number NOTIFY numberChanged)
    Q_PROPERTY(QString display READ display NOTIFY numberChanged)
    Q_PROPERTY(bool empty READ empty NOTIFY numberChanged)

public:
    static constexpr int MaximumLength = 40;

    explicit DialNumber(QObject *parent = nullptr);

    QString number() const;
    QString display() const;
    bool empty() const;

    Q_INVOKABLE void press(const QString &key);
    Q_INVOKABLE void holdZero();
    Q_INVOKABLE void erase();
    Q_INVOKABLE void clear();
    Q_INVOKABLE void set(const QString &number);

    // Takes the number of a tel: address that another application has sent. It is only shown: the call is up to the user.
    void open(const QStringList &arguments);

    static QString format(const QString &number);
    // The number in a tel: address, or nothing if it has one that Phone can't dial
    static QString fromAddress(const QString &address);

signals:
    void numberChanged();
    void opened();

private:
    QString m_number;
};
