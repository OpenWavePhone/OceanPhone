#include "Telephony.h"

#include <QProcess>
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
    void start(const QString &options = QStringLiteral("{}"));
    void tell(const QString &command);
    QByteArray report();
    void placed();
    std::unique_ptr<QProcess> m_fake;
    std::unique_ptr<Telephony> m_phone;
};

void TelephonyTest::init()
{
    m_phone = std::make_unique<Telephony>(QDBusConnection::sessionBus());
}

void TelephonyTest::cleanup()
{
    m_phone.reset();
    if (m_fake) {
        m_fake->closeWriteChannel();
        QVERIFY(m_fake->waitForFinished(5000));
        m_fake.reset();
    }
}

void TelephonyTest::start(const QString &options)
{
    m_fake = std::make_unique<QProcess>();
    m_fake->setProcessChannelMode(QProcess::ForwardedErrorChannel);
    m_fake->start(QStringLiteral(PYTHON), {QStringLiteral("-B"), QStringLiteral(FAKE_OFONO), options});
    QVERIFY(m_fake->waitForReadyRead(5000));
    QCOMPARE(m_fake->readLine().trimmed(), QByteArray("ready"));
}

void TelephonyTest::tell(const QString &command)
{
    m_fake->write(command.toUtf8() + '\n');
    QVERIFY(m_fake->waitForReadyRead(5000));
    QCOMPARE(m_fake->readLine().trimmed(), QByteArray("ok"));
}

QByteArray TelephonyTest::report()
{
    m_fake->write("report\n");
    return m_fake->waitForReadyRead(5000) ? m_fake->readLine().trimmed() : QByteArray();
}

void TelephonyTest::placed()
{
    QTRY_VERIFY(report().contains("dial "));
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
    start();
    QTRY_COMPARE(m_phone->status(), QStringLiteral("Test Operator"));
    QVERIFY(m_phone->available());
}

void TelephonyTest::unregistered()
{
    start();
    QTRY_COMPARE(m_phone->status(), QStringLiteral("Test Operator"));
    tell(QStringLiteral(R"({"status": "searching"})"));
    QTRY_COMPARE(m_phone->status(), QStringLiteral("No service"));
}

void TelephonyTest::outgoingCall()
{
    start();
    QTRY_VERIFY(m_phone->available());
    m_phone->dial(QStringLiteral("+15557654321"));
    QVERIFY(m_phone->inCall());
    QCOMPARE(m_phone->status(), QStringLiteral("Calling…"));
    placed();
    tell(QStringLiteral(R"({"call": "alerting"})"));
    QTRY_COMPARE(m_phone->status(), QStringLiteral("Ringing…"));
    tell(QStringLiteral(R"({"call": "active"})"));
    QTRY_COMPARE(m_phone->status(), QStringLiteral("Connected"));
    m_phone->hangUp();
    QTRY_VERIFY(!m_phone->inCall());
    QTRY_COMPARE(m_phone->status(), QStringLiteral("Test Operator"));
    QCOMPARE(report(), QByteArray(R"(["dial +15557654321", "hangup"])"));
}

void TelephonyTest::refusedCall()
{
    start(QStringLiteral(R"({"refuse": true})"));
    QTRY_VERIFY(m_phone->available());
    m_phone->dial(QStringLiteral("123"));
    QTRY_COMPARE(m_phone->status(), QStringLiteral("The call could not be placed"));
    QVERIFY(!m_phone->inCall());
    m_phone->dismissError();
    QTRY_COMPARE(m_phone->status(), QStringLiteral("Test Operator"));
}

void TelephonyTest::remoteHangUp()
{
    start();
    QTRY_VERIFY(m_phone->available());
    m_phone->dial(QStringLiteral("123"));
    placed();
    tell(QStringLiteral(R"({"call": null})"));
    QTRY_VERIFY(!m_phone->inCall());
}

void TelephonyTest::cancelledBeforeTheCallAppears()
{
    start(QStringLiteral(R"({"stuck": true})"));
    QTRY_VERIFY(m_phone->available());
    m_phone->dial(QStringLiteral("123"));
    placed();
    m_phone->hangUp();
    QVERIFY(!m_phone->inCall());
    QCOMPARE(m_phone->status(), QStringLiteral("Test Operator"));
    m_phone->dial(QStringLiteral("456"));
    QCOMPARE(m_phone->status(), QStringLiteral("The call could not be placed"));
    m_phone->dismissError();
    tell(QStringLiteral(R"({"finish": true})"));
    QTRY_COMPARE(report(), QByteArray(R"(["dial 123", "hangup"])"));
    QTRY_VERIFY(!m_phone->inCall());
}

void TelephonyTest::callNeverAppears()
{
    m_phone = std::make_unique<Telephony>(QDBusConnection::sessionBus(), nullptr, 300);
    start(QStringLiteral(R"({"stuck": true})"));
    QTRY_VERIFY(m_phone->available());
    m_phone->dial(QStringLiteral("123"));
    QTRY_COMPARE(m_phone->status(), QStringLiteral("The call could not be placed"));
    QVERIFY(!m_phone->inCall());
    tell(QStringLiteral(R"({"finish": true})"));
    QTRY_COMPARE(report(), QByteArray(R"(["dial 123", "hangup"])"));
}

void TelephonyTest::incomingIgnored()
{
    start(QStringLiteral(R"({"call": "incoming"})"));
    QTRY_COMPARE(m_phone->status(), QStringLiteral("Test Operator"));
    QTest::qWait(200);
    QVERIFY(!m_phone->inCall());
}

void TelephonyTest::serviceRestart()
{
    start();
    QTRY_VERIFY(m_phone->available());
    m_fake->closeWriteChannel();
    QVERIFY(m_fake->waitForFinished(5000));
    QTRY_COMPARE(m_phone->status(), QStringLiteral("No phone service"));
    start();
    QTRY_COMPARE(m_phone->status(), QStringLiteral("Test Operator"));
}

QTEST_GUILESS_MAIN(TelephonyTest)
#include "tst_telephony.moc"
