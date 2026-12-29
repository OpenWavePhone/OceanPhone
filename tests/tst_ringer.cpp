#include "FakeRadio.h"
#include "Ringer.h"

#include <QSignalSpy>
#include <QTest>

#include <memory>

class RingerTest : public QObject, public RingPlayer
{
    Q_OBJECT

public:
    void startRinging() override { m_log << QStringLiteral("ring"); }
    void stopRinging() override { m_log << QStringLiteral("stop"); }

private slots:
    void init();
    void ringsUntilAnswered();
    void stopsWhenTheCallerGivesUp();
    void silencedForThisCallOnly();
    void quietDuringACall();
    void ringsForACallThatIsAlreadyThere();
    void stopsWithoutThePhoneService();
    void stopsWhenItIsDestroyed();

private:
    QStringList m_log;
    std::unique_ptr<FakeRadio> m_radio;
    std::unique_ptr<Ringer> m_ringer;
};

static const QString tune = QStringLiteral("ring");
static const QString stopped = QStringLiteral("stop");

void RingerTest::init()
{
    m_ringer.reset();
    m_radio = std::make_unique<FakeRadio>();
    m_ringer = std::make_unique<Ringer>(m_radio.get(), this);
    m_radio->start();
    m_log.clear();
}

void RingerTest::ringsUntilAnswered()
{
    QSignalSpy changes(m_ringer.get(), &Ringer::ringingChanged);
    m_radio->setCall(QStringLiteral("incoming"));
    QVERIFY(m_ringer->ringing());
    m_radio->setRegistration(QStringLiteral("roaming"));
    QCOMPARE(m_log, QStringList{tune});
    m_radio->setCall(QStringLiteral("active"));
    QVERIFY(!m_ringer->ringing());
    QCOMPARE(m_log, (QStringList{tune, stopped}));
    QCOMPARE(changes.count(), 2);
}

void RingerTest::stopsWhenTheCallerGivesUp()
{
    m_radio->setCall(QStringLiteral("incoming"));
    m_radio->setCall(QString());
    QCOMPARE(m_log, (QStringList{tune, stopped}));
}

void RingerTest::silencedForThisCallOnly()
{
    m_ringer->silence();
    m_radio->setCall(QStringLiteral("incoming"));
    QVERIFY(m_ringer->ringing());
    m_ringer->silence();
    m_ringer->silence();
    m_radio->setRegistration(QStringLiteral("roaming"));
    QVERIFY(!m_ringer->ringing());
    QCOMPARE(m_log, (QStringList{tune, stopped}));
    m_radio->setCall(QString());
    m_radio->setCall(QStringLiteral("incoming"));
    QVERIFY(m_ringer->ringing());
    QCOMPARE(m_log, (QStringList{tune, stopped, tune}));
}

void RingerTest::quietDuringACall()
{
    for (const char *status : {"dialing", "alerting", "active", "held", "waiting"}) {
        m_radio->setCall(QString::fromLatin1(status));
        QVERIFY2(!m_ringer->ringing(), status);
    }
    QVERIFY(m_log.isEmpty());
}

void RingerTest::ringsForACallThatIsAlreadyThere()
{
    m_radio->setCall(QStringLiteral("incoming"));
    m_ringer.reset();
    m_log.clear();
    m_ringer = std::make_unique<Ringer>(m_radio.get(), this);
    QVERIFY(m_ringer->ringing());
    QCOMPARE(m_log, QStringList{tune});
}

void RingerTest::stopsWithoutThePhoneService()
{
    m_radio->setCall(QStringLiteral("incoming"));
    m_radio->stop();
    QVERIFY(!m_ringer->ringing());
    QCOMPARE(m_log, (QStringList{tune, stopped}));
}

void RingerTest::stopsWhenItIsDestroyed()
{
    m_radio->setCall(QStringLiteral("incoming"));
    m_ringer.reset();
    QCOMPARE(m_log, (QStringList{tune, stopped}));
}

QTEST_GUILESS_MAIN(RingerTest)

#include "tst_ringer.moc"
