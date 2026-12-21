#include "FakeRadio.h"
#include "Telephony.h"

#include <QTest>

#include <memory>

class TelephonyTest : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void noService();
    void operatorName();
    void unregistered();
    void outgoingCall();
    void refusedCall();
    void remoteHangUp();
    void cancelledBeforeTheCallAppears();
    void callNeverAppears();
    void incomingIgnored();
    void serviceRestart();

private:
    void placed();
    std::unique_ptr<FakeRadio> m_radio;
    std::unique_ptr<Telephony> m_phone;
};

void TelephonyTest::init()
{
    m_radio = std::make_unique<FakeRadio>();
    m_phone = std::make_unique<Telephony>(m_radio.get());
}

void TelephonyTest::cleanup()
{
    m_phone.reset();
    m_radio.reset();
}

void TelephonyTest::placed()
{
    QTRY_VERIFY(!m_radio->log.isEmpty());
    QVERIFY(m_radio->log.constLast().startsWith(QStringLiteral("dial ")));
}

void TelephonyTest::noService()
{
    QCOMPARE(m_phone->status(), QStringLiteral("No phone service"));
    QVERIFY(!m_phone->available());
    m_phone->dial(QStringLiteral("123"));
    QVERIFY(!m_phone->inCall());
}

void TelephonyTest::operatorName()
{
    m_radio->start();
    QCOMPARE(m_phone->status(), QStringLiteral("Test Operator"));
    QVERIFY(m_phone->available());
}

void TelephonyTest::unregistered()
{
    m_radio->start();
    m_radio->setRegistration(QStringLiteral("searching"));
    QCOMPARE(m_phone->status(), QStringLiteral("No service"));
}

void TelephonyTest::outgoingCall()
{
    m_radio->start();
    m_phone->dial(QStringLiteral("+15557654321"));
    QVERIFY(m_phone->inCall());
    QCOMPARE(m_phone->status(), QStringLiteral("Calling…"));
    placed();
    m_radio->setCall(QStringLiteral("alerting"));
    QCOMPARE(m_phone->status(), QStringLiteral("Ringing…"));
    m_radio->setCall(QStringLiteral("active"));
    QCOMPARE(m_phone->status(), QStringLiteral("Connected"));
    m_phone->hangUp();
    QTRY_VERIFY(!m_phone->inCall());
    QCOMPARE(m_phone->status(), QStringLiteral("Test Operator"));
    QCOMPARE(m_radio->log, (QStringList{QStringLiteral("dial +15557654321"), QStringLiteral("hangup")}));
}

void TelephonyTest::refusedCall()
{
    m_radio->start();
    m_radio->refuse = true;
    m_phone->dial(QStringLiteral("123"));
    QTRY_COMPARE(m_phone->status(), QStringLiteral("The call could not be placed"));
    QVERIFY(!m_phone->inCall());
    m_phone->dismissError();
    QCOMPARE(m_phone->status(), QStringLiteral("Test Operator"));
}

void TelephonyTest::remoteHangUp()
{
    m_radio->start();
    m_phone->dial(QStringLiteral("123"));
    placed();
    m_radio->setCall(QString());
    QVERIFY(!m_phone->inCall());
}

void TelephonyTest::cancelledBeforeTheCallAppears()
{
    m_radio->start();
    m_radio->stuck = true;
    m_phone->dial(QStringLiteral("123"));
    placed();
    m_phone->hangUp();
    QVERIFY(!m_phone->inCall());
    QCOMPARE(m_phone->status(), QStringLiteral("Test Operator"));
    m_phone->dial(QStringLiteral("456"));
    QCOMPARE(m_phone->status(), QStringLiteral("The call could not be placed"));
    m_phone->dismissError();
    m_radio->finish();
    QTRY_COMPARE(m_radio->log, (QStringList{QStringLiteral("dial 123"), QStringLiteral("hangup")}));
    QTRY_VERIFY(!m_phone->inCall());
}

void TelephonyTest::callNeverAppears()
{
    m_phone = std::make_unique<Telephony>(m_radio.get(), nullptr, 300);
    m_radio->start();
    m_radio->stuck = true;
    m_phone->dial(QStringLiteral("123"));
    QTRY_COMPARE(m_phone->status(), QStringLiteral("The call could not be placed"));
    QVERIFY(!m_phone->inCall());
    m_radio->finish();
    QTRY_COMPARE(m_radio->log, (QStringList{QStringLiteral("dial 123"), QStringLiteral("hangup")}));
}

void TelephonyTest::incomingIgnored()
{
    m_radio->start(QStringLiteral("incoming"));
    QCOMPARE(m_phone->status(), QStringLiteral("Test Operator"));
    QVERIFY(!m_phone->inCall());
}

void TelephonyTest::serviceRestart()
{
    m_radio->start();
    m_radio->stop();
    QCOMPARE(m_phone->status(), QStringLiteral("No phone service"));
    m_radio->start();
    QCOMPARE(m_phone->status(), QStringLiteral("Test Operator"));
}

QTEST_GUILESS_MAIN(TelephonyTest)
#include "tst_telephony.moc"
