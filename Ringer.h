#pragma once

#include "Radio.h"

#include <QObject>
#include <QString>

class RingPlayer
{
public:
    virtual ~RingPlayer() = default;
    /* The player knows which ringtone was chosen. */
    virtual void startRinging() = 0;
    virtual void stopRinging() = 0;
};

/* Decides when the phone rings. Ocean runs this, so calls ring while the Phone app is closed. */
class Ringer : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool ringing READ ringing NOTIFY ringingChanged)

public:
    Ringer(Radio *radio, RingPlayer *player, QObject *parent = nullptr);
    ~Ringer() override;

    bool ringing() const;
    /* Quiet for this call only. The next one rings again. */
    Q_INVOKABLE void silence();

signals:
    void ringingChanged();

private:
    void update();
    void setRinging(bool ringing);

    Radio *m_radio;
    RingPlayer *m_player;
    QString m_call;
    bool m_silenced = false;
    bool m_ringing = false;
};
