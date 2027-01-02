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
    void addresses_data();
    void addresses();
    void opening();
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

void NumberTest::addresses_data()
{
    QTest::addColumn<QString>("address");
    QTest::addColumn<QString>("number");
    QTest::newRow("plain") << "tel:112" << "112";
    QTest::newRow("separators") << "tel:+1-332-184-1009" << "+13321841009";
    QTest::newRow("encoded") << "tel:%2B90%20(532)%20111.22.33" << "+905321112233";
    QTest::newRow("capitals") << "TEL:+49301234" << "+49301234";
    QTest::newRow("more about it") << "tel:863-1234;phone-context=+1-914-555" << "8631234";
    QTest::newRow("code") << "tel:*100%23" << "*100#";
    QTest::newRow("letters") << "tel:1-800-FLOWERS" << "";
    QTest::newRow("plus inside") << "tel:12+34" << "";
    QTest::newRow("too long") << "tel:" + QString(DialNumber::MaximumLength + 1, '1') << "";
    QTest::newRow("empty") << "tel:" << "";
    QTest::newRow("another scheme") << "sms:112" << "";
    QTest::newRow("no address") << "112" << "";
}

void NumberTest::addresses()
{
    QFETCH(QString, address);
    QFETCH(QString, number);
    QCOMPARE(DialNumber::fromAddress(address), number);
}

void NumberTest::opening()
{
    DialNumber dial;
    int opened = 0;
    connect(&dial, &DialNumber::opened, this, [&opened] { ++opened; });
    dial.press(QStringLiteral("9"));
    dial.open({});
    dial.open({QStringLiteral("tel:hello")});
    QCOMPARE(dial.number(), QStringLiteral("9"));
    QCOMPARE(opened, 0);
    dial.open({QStringLiteral("tel:+1-332-184-1009")});
    QCOMPARE(dial.number(), QStringLiteral("+13321841009"));
    QCOMPARE(opened, 1);
}

QTEST_GUILESS_MAIN(NumberTest)
#include "tst_number.moc"
