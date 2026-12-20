#include "CallHistory.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTest>

#include <memory>

class HistoryTest : public QObject
{
    Q_OBJECT

private slots:
    void cleanup();
    void noService();
    void denied();
    void groupsRepeatedCalls();
    void describesEveryKind();
    void missedFilter();
    void followsChanges();
    void removesAGroup();

private:
    void start(const QJsonObject &options);
    QByteArray tell(const QByteArray &command);
    static QJsonArray call(int id, const QString &number, const QString &kind, int daysAgo, int minute,
                           int duration = 0);
    QString value(int row, const QString &key) const;
    std::unique_ptr<QProcess> m_fake;
    std::unique_ptr<CallHistory> m_history;
};

void HistoryTest::cleanup()
{
    m_history.reset();
    if (m_fake) {
        m_fake->closeWriteChannel();
        QVERIFY(m_fake->waitForFinished(5000));
        m_fake.reset();
    }
}

void HistoryTest::start(const QJsonObject &options)
{
    m_fake = std::make_unique<QProcess>();
    m_fake->setProcessChannelMode(QProcess::ForwardedErrorChannel);
    m_fake->start(QStringLiteral(PYTHON), {QStringLiteral("-B"), QStringLiteral(FAKE_OFONO),
        QString::fromUtf8(QJsonDocument(options).toJson(QJsonDocument::Compact))});
    QVERIFY(m_fake->waitForReadyRead(5000));
    QCOMPARE(m_fake->readLine().trimmed(), QByteArray("ready"));
    m_history = std::make_unique<CallHistory>(QDBusConnection::sessionBus());
    QTRY_VERIFY(m_history->loaded());
}

QByteArray HistoryTest::tell(const QByteArray &command)
{
    m_fake->write(command + '\n');
    m_fake->waitForReadyRead(5000);
    return m_fake->readLine().trimmed();
}

QJsonArray HistoryTest::call(int id, const QString &number, const QString &kind, int daysAgo, int minute,
                             int duration)
{
    const QDateTime when(QDate::currentDate().addDays(-daysAgo), QTime(12, minute));
    return {id, number, kind, when.toSecsSinceEpoch(), duration};
}

QString HistoryTest::value(int row, const QString &key) const
{
    return m_history->rows().value(row).toMap().value(key).toString();
}

void HistoryTest::noService()
{
    m_history = std::make_unique<CallHistory>(QDBusConnection::sessionBus());
    QTRY_VERIFY(m_history->loaded());
    QVERIFY(m_history->rows().isEmpty());
    QVERIFY(!m_history->error().isEmpty());
}

void HistoryTest::denied()
{
    start({{"denied", true}, {"history", QJsonArray{call(1, "611", "outgoing", 0, 1)}}});
    QVERIFY(m_history->rows().isEmpty());
    QVERIFY(!m_history->error().isEmpty());
}

void HistoryTest::groupsRepeatedCalls()
{
    start({{"history", QJsonArray{call(4, "+15550134477", "missed", 0, 30), call(3, "+15550134477", "missed", 0, 20),
        call(2, "+15550134477", "outgoing", 0, 10, 75), call(1, "+15550134477", "outgoing", 1, 5, 9)}}});
    QCOMPARE(m_history->rows().size(), 3);
    QCOMPARE(value(0, "title"), QStringLiteral("+1 555 013 4477"));
    QCOMPARE(value(0, "count"), QStringLiteral("2"));
    QCOMPARE(m_history->rows().at(0).toMap().value("ids").toList(), (QVariantList{4u, 3u}));
    QCOMPARE(value(0, "day"), QStringLiteral("Today"));
    QCOMPARE(value(1, "detail"), QStringLiteral("Outgoing, 1 min"));
    QCOMPARE(value(2, "day"), QStringLiteral("Yesterday"));
    QCOMPARE(value(2, "detail"), QStringLiteral("Outgoing, 9 s"));
}

void HistoryTest::describesEveryKind()
{
    start({{"history", QJsonArray{call(5, "", "declined", 0, 5), call(4, "611", "unanswered", 0, 4),
        call(3, "5557654321", "incoming", 0, 3, 720), call(2, "5550209080", "missed", 0, 2),
        call(1, "911", "outgoing", 9, 1, 60)}}});
    QCOMPARE(value(0, "title"), QStringLiteral("Hidden number"));
    QCOMPARE(value(0, "number"), QString());
    QCOMPARE(value(0, "detail"), QStringLiteral("Declined"));
    QCOMPARE(value(0, "direction"), QStringLiteral("in"));
    QCOMPARE(value(1, "detail"), QStringLiteral("Outgoing, no answer"));
    QCOMPARE(value(1, "direction"), QStringLiteral("out"));
    QCOMPARE(value(2, "detail"), QStringLiteral("Incoming, 12 min"));
    QCOMPARE(value(3, "direction"), QStringLiteral("missed"));
    QCOMPARE(value(3, "time"), QStringLiteral("12:02 PM"));
    QVERIFY(value(4, "day") != QStringLiteral("Yesterday"));
    QVERIFY(!value(4, "day").isEmpty());
}

void HistoryTest::missedFilter()
{
    start({{"history", QJsonArray{call(3, "611", "missed", 0, 3), call(2, "555", "outgoing", 0, 2),
        call(1, "611", "missed", 0, 1)}}});
    QCOMPARE(m_history->rows().size(), 3);
    m_history->setMissedOnly(true);
    QCOMPARE(m_history->rows().size(), 1);
    QCOMPARE(value(0, "count"), QStringLiteral("2"));
}

void HistoryTest::followsChanges()
{
    start({});
    QVERIFY(m_history->rows().isEmpty());
    QVERIFY(m_history->error().isEmpty());
    const QJsonObject change{{"history", QJsonArray{call(1, "611", "missed", 0, 1)}}};
    QCOMPARE(tell(QJsonDocument(change).toJson(QJsonDocument::Compact)), QByteArray("ok"));
    QTRY_COMPARE(m_history->rows().size(), 1);
}

void HistoryTest::removesAGroup()
{
    start({{"history", QJsonArray{call(3, "611", "missed", 0, 3), call(2, "611", "missed", 0, 2),
        call(1, "555", "outgoing", 0, 1)}}});
    m_history->remove(m_history->rows().at(0).toMap().value("ids").toList());
    QTRY_COMPARE(m_history->rows().size(), 1);
    QCOMPARE(value(0, "number"), QStringLiteral("555"));
    QCOMPARE(tell("report"), QByteArray("[\"delete 3 2\"]"));
}

QTEST_GUILESS_MAIN(HistoryTest)
#include "tst_history.moc"
