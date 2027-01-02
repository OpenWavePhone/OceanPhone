#include "CallHistory.h"
#include "DialNumber.h"

#include <QDateTime>
#include <QLocale>
#include <QStringList>
#include <QVariantMap>

namespace {

constexpr int DeleteBatch = 64;

}

CallHistory::CallHistory(Radio *radio, QObject *parent)
    : QObject(parent), m_radio(radio)
{
    connect(m_radio, &Radio::changed, this, &CallHistory::update);
    update();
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

void CallHistory::update()
{
    const Radio::State &state = m_radio->state();
    if (!state.ready)
        return;
    if (state.modem.isEmpty()) {
        ++m_generation;
        m_modem.clear();
        finish({}, tr("Call history is unavailable"));
        return;
    }
    if (state.modem == m_modem && state.history == m_serial)
        return;
    m_modem = state.modem;
    m_serial = state.history;
    reload();
}

void CallHistory::reload()
{
    if (m_modem.isEmpty())
        return;
    fetch({}, ++m_generation);
}

void CallHistory::fetch(const QList<Call> &calls, quint64 generation)
{
    m_radio->control(m_modem, QStringLiteral("history"), {{QStringLiteral("offset"), qlonglong(calls.size())}},
        [this, calls, generation](bool succeeded, const QVariantMap &reply) {
            if (generation != m_generation)
                return;
            if (!succeeded) {
                finish({}, tr("Call history is unavailable"));
                return;
            }
            QList<Call> all = calls;
            for (int index = 0;; ++index) {
                const QString entry = reply.value(QStringLiteral("e%1").arg(index)).toString();
                if (entry.isEmpty())
                    break;
                const QStringList fields = entry.split(QLatin1Char('|'));
                if (fields.size() < 5)
                    continue;
                all << Call{fields.at(0).toUInt(), fields.mid(4).join(QLatin1Char('|')), fields.at(3),
                            fields.at(1).toLongLong(), fields.at(2).toUInt()};
            }
            if (all.size() > calls.size() && all.size() < reply.value(QStringLiteral("total")).toLongLong())
                fetch(all, generation);
            else
                finish(all, QString());
        });
}

void CallHistory::finish(const QList<Call> &calls, const QString &error)
{
    m_calls = calls;
    m_error = error;
    m_loaded = true;
    emit changed();
}

void CallHistory::remove(const QVariantList &ids)
{
    if (m_modem.isEmpty())
        return;
    for (int first = 0; first < ids.size(); first += DeleteBatch) {
        QStringList batch;
        for (const QVariant &id : ids.mid(first, DeleteBatch))
            batch << QString::number(id.toUInt());
        m_radio->control(m_modem, QStringLiteral("history_delete"),
                         {{QStringLiteral("ids"), batch.join(QLatin1Char(','))}},
                         [this](bool, const QVariantMap &) { reload(); });
    }
}
