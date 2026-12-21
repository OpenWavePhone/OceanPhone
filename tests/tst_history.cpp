#include "CallHistory.h"
#include "FakeRadio.h"

#include <QDateTime>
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
    void readsEveryPage();

private:
    void start(const QList<FakeRadio::Entry> &entries, bool denied = false);
    static FakeRadio::Entry call(int id, const QString &number, const QString &kind, int daysAgo, int minute,
                           int duration = 0);
    QString value(int row, const QString &key) const;
    std::unique_ptr<FakeRadio> m_radio;
    std::unique_ptr<CallHistory> m_history;
};

void HistoryTest::cleanup()
{
    m_history.reset();
    m_radio.reset();
}

void HistoryTest::start(const QList<FakeRadio::Entry> &entries, bool denied)
{
    m_radio = std::make_unique<FakeRadio>();
    m_radio->history = entries;
    m_radio->denied = denied;
    m_radio->start();
    m_history = std::make_unique<CallHistory>(m_radio.get());
    QTRY_VERIFY(m_history->loaded());
}

FakeRadio::Entry HistoryTest::call(int id, const QString &number, const QString &kind, int daysAgo, int minute,
                                   int duration)
{
    const QDateTime when(QDate::currentDate().addDays(-daysAgo), QTime(12, minute));
    return {uint(id), number, kind, when.toSecsSinceEpoch(), uint(duration)};
}

QString HistoryTest::value(int row, const QString &key) const
{
    return m_history->rows().value(row).toMap().value(key).toString();
}

void HistoryTest::noService()
{
    m_radio = std::make_unique<FakeRadio>();
    m_history = std::make_unique<CallHistory>(m_radio.get());
    QVERIFY(!m_history->loaded());
    m_radio->stop();
    QVERIFY(m_history->loaded());
    QVERIFY(m_history->rows().isEmpty());
    QVERIFY(!m_history->error().isEmpty());
}

void HistoryTest::denied()
{
    start({call(1, "611", "outgoing", 0, 1)}, true);
    QVERIFY(m_history->rows().isEmpty());
    QVERIFY(!m_history->error().isEmpty());
}

void HistoryTest::groupsRepeatedCalls()
{
    start({call(4, "+15550134477", "missed", 0, 30), call(3, "+15550134477", "missed", 0, 20),
        call(2, "+15550134477", "outgoing", 0, 10, 75), call(1, "+15550134477", "outgoing", 1, 5, 9)});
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
    start({call(5, "", "declined", 0, 5), call(4, "611", "unanswered", 0, 4),
        call(3, "5557654321", "incoming", 0, 3, 720), call(2, "5550209080", "missed", 0, 2),
        call(1, "911", "outgoing", 9, 1, 60)});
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
    start({call(3, "611", "missed", 0, 3), call(2, "555", "outgoing", 0, 2),
        call(1, "611", "missed", 0, 1)});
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
    m_radio->setHistory({call(1, "611", "missed", 0, 1)});
    QTRY_COMPARE(m_history->rows().size(), 1);
}

void HistoryTest::removesAGroup()
{
    start({call(3, "611", "missed", 0, 3), call(2, "611", "missed", 0, 2),
        call(1, "555", "outgoing", 0, 1)});
    m_history->remove(m_history->rows().at(0).toMap().value("ids").toList());
    QTRY_COMPARE(m_history->rows().size(), 1);
    QCOMPARE(value(0, "number"), QStringLiteral("555"));
    QCOMPARE(m_radio->log, QStringList{QStringLiteral("delete 3 2")});
}

void HistoryTest::readsEveryPage()
{
    QList<FakeRadio::Entry> entries;
    for (int id = 150; id > 0; --id)
        entries << call(id, QString::number(1000 + id), "outgoing", 0, id % 60, 5);
    start(entries);
    QTRY_COMPARE(m_history->rows().size(), 150);
    QCOMPARE(value(149, "number"), QStringLiteral("1001"));
}

QTEST_GUILESS_MAIN(HistoryTest)
#include "tst_history.moc"
