#pragma once

#include <QObject>
#include <QString>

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

    static QString format(const QString &number);

signals:
    void numberChanged();

private:
    QString m_number;
};
