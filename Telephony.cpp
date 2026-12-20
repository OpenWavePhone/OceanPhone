#include "Telephony.h"

#include <QDBusArgument>
#include <QDBusError>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>

namespace {

const QString Service = QStringLiteral("org.ofono");
const QString Manager = QStringLiteral("org.ofono.Manager");
const QString Network = QStringLiteral("org.ofono.NetworkRegistration");
const QString Calls = QStringLiteral("org.ofono.VoiceCallManager");
const QString Call = QStringLiteral("org.ofono.VoiceCall");

struct Entry
{
    QString path;
    QVariantMap properties;
};

QList<Entry> entries(const QDBusMessage &reply)
{
    QList<Entry> found;
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
        return found;
    const QDBusArgument list = reply.arguments().constFirst().value<QDBusArgument>();
    list.beginArray();
    while (!list.atEnd()) {
        QDBusObjectPath path;
        Entry entry;
        list.beginStructure();
        list >> path >> entry.properties;
        list.endStructure();
        entry.path = path.path();
        found.append(entry);
    }
    list.endArray();
    return found;
}

}

Telephony::Telephony(const QDBusConnection &bus, QObject *parent, int dialTimeout)
    : QObject(parent), m_bus(bus), m_dialTimeout(dialTimeout)
{
    auto *watcher = new QDBusServiceWatcher(Service, m_bus,
        QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString &, const QString &, const QString &owner) {
                reset();
                if (!owner.isEmpty())
                    reload();
            });
    m_bus.connect(Service, QStringLiteral("/"), Manager, QStringLiteral("ModemAdded"),
                  this, SLOT(modemListChanged()));
    m_bus.connect(Service, QStringLiteral("/"), Manager, QStringLiteral("ModemRemoved"),
                  this, SLOT(modemListChanged()));
    for (const QString &interface : {Network, Call, QStringLiteral("org.ofono.Modem")})
        m_bus.connect(Service, QString(), interface, QStringLiteral("PropertyChanged"),
                      this, SLOT(propertyChanged(QDBusMessage)));
    m_bus.connect(Service, QString(), Calls, QStringLiteral("CallAdded"),
                  this, SLOT(callAdded(QDBusMessage)));
    m_bus.connect(Service, QString(), Calls, QStringLiteral("CallRemoved"),
                  this, SLOT(callRemoved(QDBusMessage)));
    reload();
}

bool Telephony::available() const
{
    return !m_modem.isEmpty();
}

bool Telephony::inCall() const
{
    if (m_dialing && !m_abandoned)
        return true;
    for (const QString &state : m_calls)
        if (state == QStringLiteral("dialing") || state == QStringLiteral("alerting")
            || state == QStringLiteral("active") || state == QStringLiteral("held"))
            return true;
    return false;
}

QString Telephony::error() const
{
    return m_error;
}

QString Telephony::status() const
{
    const QList<QString> states = m_calls.values();
    if (states.contains(QStringLiteral("active")))
        return tr("Connected");
    if (states.contains(QStringLiteral("alerting")))
        return tr("Ringing…");
    if ((m_dialing && !m_abandoned) || states.contains(QStringLiteral("dialing")))
        return tr("Calling…");
    if (states.contains(QStringLiteral("held")))
        return tr("On hold");
    if (!m_error.isEmpty())
        return m_error;
    if (m_modem.isEmpty())
        return tr("No phone service");
    if (m_registration == QStringLiteral("registered") || m_registration == QStringLiteral("roaming"))
        return m_operator;
    return tr("No service");
}

void Telephony::dial(const QString &number)
{
    if (m_modem.isEmpty() || number.isEmpty() || inCall())
        return;
    if (m_dialing) {
        m_error = tr("The call could not be placed");
        emit changed();
        return;
    }
    m_dialing = true;
    m_abandoned = false;
    m_error.clear();
    emit changed();
    ask(m_modem, Calls, QStringLiteral("Dial"), {number, QString()},
        [this](const QDBusMessage &reply) {
            m_dialing = false;
            if (reply.type() == QDBusMessage::ReplyMessage) {
                if (m_abandoned) {
                    m_abandoned = false;
                    endCalls();
                } else {
                    readCalls();
                }
            } else if (!m_abandoned) {
                m_error = tr("The call could not be placed");
                m_abandoned = QDBusError(reply).type() == QDBusError::NoReply;
            }
            emit changed();
        }, m_dialTimeout);
}

void Telephony::hangUp()
{
    if (m_modem.isEmpty())
        return;
    if (m_dialing) {
        m_abandoned = true;
        emit changed();
        return;
    }
    endCalls();
}

void Telephony::endCalls()
{
    ask(m_modem, Calls, QStringLiteral("HangupAll"), {},
        [this](const QDBusMessage &reply) {
            if (reply.type() != QDBusMessage::ReplyMessage) {
                m_error = tr("The call could not be ended");
                emit changed();
            }
            readCalls();
        }, 30000);
}

void Telephony::dismissError()
{
    if (m_error.isEmpty())
        return;
    m_error.clear();
    emit changed();
}

void Telephony::modemListChanged()
{
    reload();
}

void Telephony::propertyChanged(const QDBusMessage &message)
{
    if (message.arguments().size() != 2)
        return;
    const QString name = message.arguments().at(0).toString();
    const QVariant value = message.arguments().at(1).value<QDBusVariant>().variant();
    if (message.interface() == Call) {
        if (name != QStringLiteral("State") || !message.path().startsWith(m_modem + QLatin1Char('/')))
            return;
        m_calls.insert(message.path(), value.toString());
    } else if (message.interface() == Network) {
        if (message.path() != m_modem)
            return;
        if (name == QStringLiteral("Status"))
            m_registration = value.toString();
        else if (name == QStringLiteral("Name"))
            m_operator = value.toString().trimmed();
        else
            return;
    } else {
        if (name == QStringLiteral("Interfaces") && message.path() == m_modem) {
            readNetwork();
            readCalls();
        }
        return;
    }
    emit changed();
}

void Telephony::callAdded(const QDBusMessage &message)
{
    if (message.path() != m_modem || message.arguments().size() != 2)
        return;
    const QString path = message.arguments().at(0).value<QDBusObjectPath>().path();
    QVariantMap properties;
    message.arguments().at(1).value<QDBusArgument>() >> properties;
    const QString state = properties.value(QStringLiteral("State")).toString();
    m_calls.insert(path, state);
    m_error.clear();
    if (m_abandoned && !m_dialing
        && (state == QStringLiteral("dialing") || state == QStringLiteral("alerting"))) {
        m_abandoned = false;
        endCalls();
    }
    emit changed();
}

void Telephony::callRemoved(const QDBusMessage &message)
{
    if (message.path() != m_modem || message.arguments().size() != 1)
        return;
    m_calls.remove(message.arguments().at(0).value<QDBusObjectPath>().path());
    emit changed();
}

void Telephony::reset()
{
    ++m_generation;
    m_modem.clear();
    m_operator.clear();
    m_registration.clear();
    m_error.clear();
    m_calls.clear();
    m_dialing = false;
    m_abandoned = false;
    emit changed();
}

void Telephony::reload()
{
    ask(QStringLiteral("/"), Manager, QStringLiteral("GetModems"), {},
        [this](const QDBusMessage &reply) {
            QString first;
            for (const Entry &entry : entries(reply))
                if (first.isEmpty() || entry.path < first)
                    first = entry.path;
            if (first != m_modem) {
                reset();
                m_modem = first;
                emit changed();
            }
            readNetwork();
            readCalls();
        });
}

void Telephony::readNetwork()
{
    if (m_modem.isEmpty())
        return;
    ask(m_modem, Network, QStringLiteral("GetProperties"), {},
        [this](const QDBusMessage &reply) {
            QVariantMap properties;
            if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty())
                reply.arguments().constFirst().value<QDBusArgument>() >> properties;
            m_registration = properties.value(QStringLiteral("Status")).toString();
            m_operator = properties.value(QStringLiteral("Name")).toString().trimmed();
            emit changed();
        });
}

void Telephony::readCalls()
{
    if (m_modem.isEmpty())
        return;
    ask(m_modem, Calls, QStringLiteral("GetCalls"), {},
        [this](const QDBusMessage &reply) {
            if (reply.type() != QDBusMessage::ReplyMessage)
                return;
            m_calls.clear();
            for (const Entry &entry : entries(reply))
                m_calls.insert(entry.path, entry.properties.value(QStringLiteral("State")).toString());
            emit changed();
        });
}

void Telephony::ask(const QString &path, const QString &interface, const QString &method,
                    const QVariantList &arguments,
                    const std::function<void(const QDBusMessage &)> &done, int timeout)
{
    QDBusMessage message = QDBusMessage::createMethodCall(Service, path, interface, method);
    message.setArguments(arguments);
    message.setAutoStartService(false);
    auto *watcher = new QDBusPendingCallWatcher(m_bus.asyncCall(message, timeout), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, done, generation = m_generation](QDBusPendingCallWatcher *finished) {
                finished->deleteLater();
                if (generation == m_generation)
                    done(finished->reply());
            });
}
