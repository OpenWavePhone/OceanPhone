#include "DialNumber.h"

#include <QUrl>

DialNumber::DialNumber(QObject *parent) : QObject(parent) {}

QString DialNumber::number() const
{
    return m_number;
}

QString DialNumber::display() const
{
    return format(m_number);
}

bool DialNumber::empty() const
{
    return m_number.isEmpty();
}

void DialNumber::press(const QString &key)
{
    static const QString digits = QStringLiteral("0123456789*#");
    if (key.size() != 1 || m_number.size() >= MaximumLength)
        return;
    const QChar value = key.at(0);
    if (!digits.contains(value) && !(value == QLatin1Char('+') && m_number.isEmpty()))
        return;
    m_number.append(value);
    emit numberChanged();
}

void DialNumber::holdZero()
{
    press(m_number.isEmpty() ? QStringLiteral("+") : QStringLiteral("0"));
}

void DialNumber::erase()
{
    if (m_number.isEmpty())
        return;
    m_number.chop(1);
    emit numberChanged();
}

void DialNumber::clear()
{
    if (m_number.isEmpty())
        return;
    m_number.clear();
    emit numberChanged();
}

void DialNumber::set(const QString &number)
{
    clear();
    for (const QChar value : number)
        press(QString(value));
}

void DialNumber::open(const QStringList &arguments)
{
    const QString number = fromAddress(arguments.value(0));
    if (number.isEmpty())
        return;
    set(number);
    emit opened();
}

QString DialNumber::fromAddress(const QString &address)
{
    static const QString scheme = QStringLiteral("tel:");
    static const QString separators = QStringLiteral(" -.()/\u00a0");
    if (!address.startsWith(scheme, Qt::CaseInsensitive))
        return QString();
    // What follows a semicolon says more about the number, such as an extension.
    const QString text = QUrl::fromPercentEncoding(address.mid(scheme.size()).section(QLatin1Char(';'), 0, 0).toUtf8());
    DialNumber number;
    for (const QChar value : text) {
        const int before = number.m_number.size();
        number.press(QString(value));
        // Half a number would call somebody else.
        if (number.m_number.size() == before && !separators.contains(value))
            return QString();
    }
    return number.m_number;
}

QString DialNumber::format(const QString &number)
{
    if (number.contains(QLatin1Char('*')) || number.contains(QLatin1Char('#')))
        return number;
    const bool us = number.startsWith(QStringLiteral("+1"));
    const QString rest = us ? number.mid(2) : number;
    if (rest.size() < 4 || number.size() > 12 || (!us && number.startsWith(QLatin1Char('+'))))
        return number;
    QString shown = rest.left(3) + QLatin1Char(' ') + rest.mid(3, 3);
    if (rest.size() > 6)
        shown += QLatin1Char(' ') + rest.mid(6);
    return us ? QStringLiteral("+1 ") + shown : shown;
}
