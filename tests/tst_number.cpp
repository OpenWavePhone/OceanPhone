#include "DialNumber.h"

#include <QTest>

class NumberTest : public QObject
{
    Q_OBJECT

private slots:
    void formats_data();
    void formats();
    void typing();
    void plusOnlyFirst();
    void holdingZero();
    void limit();
};

void NumberTest::formats_data()
{
    QTest::addColumn<QString>("number");
    QTest::addColumn<QString>("shown");
    QTest::newRow("us") << "+15557654321" << "+1 555 765 4321";
    QTest::newRow("us partial") << "+15557" << "+1 555 7";
    QTest::newRow("local") << "5557654" << "555 765 4";
    QTest::newRow("short") << "911" << "911";
    QTest::newRow("other country") << "+33123456789" << "+33123456789";
    QTest::newRow("code") << "*100#" << "*100#";
    QTest::newRow("long") << "0049123456789012" << "0049123456789012";
}

void NumberTest::formats()
{
    QFETCH(QString, number);
    QFETCH(QString, shown);
    QCOMPARE(DialNumber::format(number), shown);
}

void NumberTest::typing()
{
    DialNumber dial;
    for (const QChar value : QStringLiteral("12*#"))
        dial.press(QString(value));
    dial.press(QStringLiteral("a"));
    dial.press(QStringLiteral("12"));
    dial.press(QString());
    QCOMPARE(dial.number(), QStringLiteral("12*#"));
    dial.erase();
    QCOMPARE(dial.number(), QStringLiteral("12*"));
    dial.clear();
    QVERIFY(dial.empty());
    dial.erase();
    QVERIFY(dial.empty());
}

void NumberTest::plusOnlyFirst()
{
    DialNumber dial;
    dial.press(QStringLiteral("+"));
    dial.press(QStringLiteral("1"));
    dial.press(QStringLiteral("+"));
    QCOMPARE(dial.number(), QStringLiteral("+1"));
}

void NumberTest::holdingZero()
{
    DialNumber dial;
    dial.holdZero();
    dial.holdZero();
    QCOMPARE(dial.number(), QStringLiteral("+0"));
}

void NumberTest::limit()
{
    DialNumber dial;
    for (int i = 0; i < DialNumber::MaximumLength + 5; ++i)
        dial.press(QStringLiteral("1"));
    QCOMPARE(dial.number().size(), DialNumber::MaximumLength);
}

QTEST_GUILESS_MAIN(NumberTest)
#include "tst_number.moc"
