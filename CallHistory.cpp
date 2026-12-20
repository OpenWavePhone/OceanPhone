#include "CallHistory.h"
#include "DialNumber.h"

#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusServiceWatcher>
#include <QDateTime>
#include <QLocale>
#include <QVariantMap>

namespace {

const QString Service = QStringLiteral("org.ofono");
const QString Interface = QStringLiteral("org.openwave.CallHistory");

QDBusMessage request(const QString &method)
{
    QDBusMessage message = QDBusMessage::createMethodCall(Service, QStringLiteral("/"), Interface, method);
    message.setAutoStartService(false);
    return message;
}

}

CallHistory::CallHistory(const QDBusConnection &bus, QObject *parent)
    : QObject(parent), m_bus(bus)
{
    auto *watcher = new QDBusServiceWatcher(Service, m_bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, &CallHistory::reload);
    m_bus.connect(Service, QStringLiteral("/"), Interface, QStringLiteral("Changed"), this, SLOT(reload()));
    reload();
}

bool CallHistory::missedOnly() const
{
    return m_missedOnly;
}

void CallHistory::setMissedOnly(bool missedOnly)
{
    if (m_missedOnly == missedOnly)
        return;
    m_missedOnly = missedOnly;
    emit changed();
}

QString CallHistory::error() const
{
    return m_error;
}

bool CallHistory::loaded() const
{
    return m_loaded;
}

QVariantList CallHistory::rows() const
{
    const QLocale locale;
    const QDate today = QDate::currentDate();
    QVariantList rows;
    QString previous;
    for (const Call &call : m_calls) {
        const bool missed = call.kind == QStringLiteral("missed");
        if (m_missedOnly && !missed)
            continue;
        const QDateTime when = QDateTime::fromSecsSinceEpoch(call.when);
        const QDate date = when.date();
        const QString group = call.number + QLatin1Char('\n') + call.kind + QLatin1Char('\n')
            + date.toString(Qt::ISODate);
        if (!rows.isEmpty() && group == previous) {
            QVariantMap row = rows.constLast().toMap();
            row[QStringLiteral("count")] = row.value(QStringLiteral("count")).toInt() + 1;
            row[QStringLiteral("ids")] = row.value(QStringLiteral("ids")).toList() << call.id;
            rows.last() = row;
            continue;
        }
        previous = group;

        QString day;
        if (date == today)
            day = tr("Today");
        else if (date == today.addDays(-1))
            day = tr("Yesterday");
        else
            day = locale.toString(date, date.year() == today.year() ? QStringLiteral("MMMM d")
                                                                    : QStringLiteral("MMMM d, yyyy"));

        const QString length = call.duration < 60 ? tr("%1 s").arg(call.duration)
                                                  : tr("%1 min").arg(call.duration / 60);
        QString detail;
        QString direction = QStringLiteral("in");
        if (missed) {
            detail = tr("Missed");
            direction = QStringLiteral("missed");
        } else if (call.kind == QStringLiteral("declined")) {
            detail = tr("Declined");
        } else if (call.kind == QStringLiteral("incoming")) {
            detail = tr("Incoming, %1").arg(length);
        } else if (call.kind == QStringLiteral("unanswered")) {
            detail = tr("Outgoing, no answer");
            direction = QStringLiteral("out");
        } else {
            detail = tr("Outgoing, %1").arg(length);
            direction = QStringLiteral("out");
        }

        rows << QVariantMap{
            {QStringLiteral("number"), call.number},
            {QStringLiteral("title"), call.number.isEmpty() ? tr("Hidden number") : DialNumber::format(call.number)},
            {QStringLiteral("detail"), detail},
            {QStringLiteral("direction"), direction},
            {QStringLiteral("time"), locale.toString(when.time(), QStringLiteral("h:mm AP"))},
            {QStringLiteral("day"), day},
            {QStringLiteral("count"), 1},
            {QStringLiteral("ids"), QVariantList{call.id}},
        };
    }
    return rows;
}

void CallHistory::reload()
{
    auto *watcher = new QDBusPendingCallWatcher(m_bus.asyncCall(request(QStringLiteral("List")), 8000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, generation = ++m_generation](QDBusPendingCallWatcher *finished) {
                finished->deleteLater();
                if (generation != m_generation)
                    return;
                const QDBusMessage reply = finished->reply();
                m_calls.clear();
                m_loaded = true;
                if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().size() != 1
                    || reply.signature() != QStringLiteral("a(ussxu)")) {
                    m_error = tr("Call history is unavailable");
                    emit changed();
                    return;
                }
                m_error.clear();
                const QDBusArgument list = reply.arguments().constFirst().value<QDBusArgument>();
                list.beginArray();
                while (!list.atEnd()) {
                    Call call;
                    list.beginStructure();
                    list >> call.id >> call.number >> call.kind >> call.when >> call.duration;
                    list.endStructure();
                    m_calls << call;
                }
                list.endArray();
                emit changed();
            });
}

void CallHistory::remove(const QVariantList &ids)
{
    QList<uint> values;
    for (const QVariant &id : ids)
        values << id.toUInt();
    QDBusMessage message = request(QStringLiteral("Delete"));
    message.setArguments({QVariant::fromValue(values)});
    auto *watcher = new QDBusPendingCallWatcher(m_bus.asyncCall(message, 8000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *finished) {
        finished->deleteLater();
        reload();
    });
}
