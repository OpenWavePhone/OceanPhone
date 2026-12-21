#include "Telephony.h"

Telephony::Telephony(Radio *radio, QObject *parent, int dialTimeout)
    : QObject(parent), m_radio(radio)
{
    m_dialTimer.setInterval(dialTimeout);
    m_dialTimer.setSingleShot(true);
    connect(&m_dialTimer, &QTimer::timeout, this, [this] {
        dialFailed();
        m_abandoned = true;
        emit changed();
    });
    connect(m_radio, &Radio::changed, this, &Telephony::update);
    update();
}

bool Telephony::available() const
{
    return !m_modem.isEmpty();
}

bool Telephony::has(const QString &status) const
{
    for (const Radio::Call &call : m_radio->state().calls)
        if (call.status == status)
            return true;
    return false;
}

bool Telephony::inCall() const
{
    return (m_dialing && !m_abandoned) || has(QStringLiteral("dialing")) || has(QStringLiteral("alerting"))
        || has(QStringLiteral("active")) || has(QStringLiteral("held"));
}

QString Telephony::error() const
{
    return m_error;
}

QString Telephony::status() const
{
    if (has(QStringLiteral("active")))
        return tr("Connected");
    if (has(QStringLiteral("alerting")))
        return tr("Ringing…");
    if ((m_dialing && !m_abandoned) || has(QStringLiteral("dialing")))
        return tr("Calling…");
    if (has(QStringLiteral("held")))
        return tr("On hold");
    if (!m_error.isEmpty())
        return m_error;
    if (m_modem.isEmpty())
        return tr("No phone service");
    const Radio::State &state = m_radio->state();
    if (state.registration == QStringLiteral("home") || state.registration == QStringLiteral("roaming"))
        return state.operatorName;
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
    m_dialTimer.start();
    emit changed();
    m_radio->control(m_modem, QStringLiteral("dial"), {{QStringLiteral("number"), number}},
        [this, attempt = ++m_attempt](bool succeeded, const QVariantMap &) {
            if (succeeded || attempt != m_attempt || !m_dialing)
                return;
            dialFailed();
            emit changed();
        });
}

void Telephony::dialFailed()
{
    m_dialTimer.stop();
    m_dialing = false;
    if (!m_abandoned)
        m_error = tr("The call could not be placed");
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
    m_radio->control(m_modem, QStringLiteral("hangup_all"), {},
        [this](bool succeeded, const QVariantMap &) {
            if (succeeded)
                return;
            m_error = tr("The call could not be ended");
            emit changed();
        });
}

void Telephony::dismissError()
{
    if (m_error.isEmpty())
        return;
    m_error.clear();
    emit changed();
}

void Telephony::update()
{
    const Radio::State &state = m_radio->state();
    if (state.modem != m_modem) {
        ++m_attempt;
        m_dialTimer.stop();
        m_modem = state.modem;
        m_error.clear();
        m_known.clear();
        m_dialed = state.dialed;
        m_failures = state.failures;
        m_dialing = false;
        m_abandoned = false;
    }

    QSet<QString> calls;
    for (const Radio::Call &call : state.calls) {
        if (!m_known.contains(call.id))
            m_error.clear();
        calls.insert(call.id);
    }
    m_known = calls;

    const bool placed = state.dialed > m_dialed;
    const bool failed = state.failures > m_failures;
    m_dialed = state.dialed;
    m_failures = state.failures;
    if (failed && state.failed == QStringLiteral("hangup_all"))
        m_error = tr("The call could not be ended");

    if (m_dialing && placed) {
        m_dialTimer.stop();
        m_dialing = false;
        if (m_abandoned) {
            m_abandoned = false;
            endCalls();
        }
    } else if (m_dialing && failed && state.failed == QStringLiteral("dial")) {
        dialFailed();
    } else if (!m_dialing && m_abandoned
               && (has(QStringLiteral("dialing")) || has(QStringLiteral("alerting")))) {
        m_abandoned = false;
        endCalls();
    }
    emit changed();
}
