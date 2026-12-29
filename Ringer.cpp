#include "Ringer.h"

Ringer::Ringer(Radio *radio, RingPlayer *player, QObject *parent)
    : QObject(parent), m_radio(radio), m_player(player)
{
    connect(m_radio, &Radio::changed, this, &Ringer::update);
    update();
}

Ringer::~Ringer()
{
    if (m_ringing)
        m_player->stopRinging();
}

bool Ringer::ringing() const
{
    return m_ringing;
}

void Ringer::silence()
{
    if (!m_ringing)
        return;
    m_silenced = true;
    setRinging(false);
}

void Ringer::update()
{
    QString incoming;
    bool talking = false;
    for (const Radio::Call &call : m_radio->state().calls) {
        if (call.status == QStringLiteral("incoming"))
            incoming = call.id;
        else if (call.status != QStringLiteral("waiting") && call.status != QStringLiteral("disconnected"))
            talking = true;
    }
    if (talking)
        incoming.clear();
    if (incoming != m_call) {
        m_call = incoming;
        m_silenced = false;
    }
    setRinging(!m_call.isEmpty() && !m_silenced);
}

void Ringer::setRinging(bool ringing)
{
    if (m_ringing == ringing)
        return;
    m_ringing = ringing;
    if (ringing)
        m_player->startRinging();
    else
        m_player->stopRinging();
    emit ringingChanged();
}
