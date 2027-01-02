#include "CallHistory.h"
#include "Contacts.h"
#include "DialNumber.h"
#include "FakeRadio.h"
#include "Telephony.h"

#include <OpenWave/Application.h>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>

#include <memory>

class FakeLinks : public QObject
{
    Q_OBJECT

public:
    QString opened;
    Q_INVOKABLE void open(const QString &uri) { opened = uri; }

signals:
    void failed();
};

// Taps in the real window, with the real contacts service and a pretended modem. PHONE_TEST_SIDEWAYS=1 turns it, and
// PHONE_TEST_PICTURES=folder saves pictures.
class WindowTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void names();
    void withoutPermission();
    void contactButton();
    void addressFromOutside();
    void coming();

private:
    static QQuickItem *search(QQuickItem *from, const QString &name);
    QQuickItem *item(const QString &name) const { return search(m_window->contentItem(), name); }
    bool seen(const QString &name) const { return item(name) && item(name)->isVisible(); }
    QString textOf(const QString &name) const { return item(name) ? item(name)->property("text").toString() : QString(); }
    bool tap(const QString &name);
    void picture(const char *name);
    QString add(const QString &first, const QString &last, const QString &number);
    QVariant wait(const std::function<void(Contacts::Done)> &ask);
    static void touch(const char *name) { QFile file(name); QVERIFY(file.open(QIODevice::WriteOnly)); }
    int questions() const { return m_window->findChild<Contacts *>()->property("questions").toInt(); }

    const bool m_sideways = qEnvironmentVariableIntValue("PHONE_TEST_SIDEWAYS");
    Contacts m_contacts;
    std::unique_ptr<FakeRadio> m_radio;
    std::unique_ptr<DialNumber> m_number;
    std::unique_ptr<Telephony> m_telephony;
    std::unique_ptr<CallHistory> m_history;
    std::unique_ptr<FakeLinks> m_links;
    std::unique_ptr<QQmlApplicationEngine> m_engine;
    QQuickWindow *m_window = nullptr;
    QStringList m_added;
};

QQuickItem *WindowTest::search(QQuickItem *from, const QString &name)
{
    if (from->objectName() == name)
        return from;
    for (QQuickItem *child : from->childItems())
        if (QQuickItem *found = search(child, name))
            return found;
    return nullptr;
}

bool WindowTest::tap(const QString &name)
{
    if (!QTest::qWaitFor([&] { return seen(name); }, 3000)) {
        qWarning("there is no %s", qPrintable(name));
        return false;
    }
    QQuickItem *target = item(name);
    // Sideways, some calls are only there after scrolling.
    if (QQuickItem *list = item(QStringLiteral("recentList")); list && list->isVisible() && list->isAncestorOf(target)) {
        const double over = target->mapRectToItem(list, QRectF(0, 0, target->width(), target->height())).bottom() - list->height();
        if (over > 0)
            list->setProperty("contentY", list->property("contentY").toDouble() + over);
    }
    const QPoint place = target->mapToScene(QPointF(target->width() / 2, target->height() / 2)).toPoint();
    if (!QRect(QPoint(), m_window->size()).contains(place)) {
        qWarning("%s is outside", qPrintable(name));
        return false;
    }
    QTest::mouseClick(m_window, Qt::LeftButton, {}, place);
    QTest::qWait(50);
    return true;
}

void WindowTest::picture(const char *name)
{
    const QString folder = qEnvironmentVariable("PHONE_TEST_PICTURES");
    if (folder.isEmpty())
        return;
    QTest::qWait(200);
    QVERIFY(m_window->grabWindow().save(QStringLiteral("%1/phone-%2-%3.png")
        .arg(folder, m_sideways ? QStringLiteral("side") : QStringLiteral("up"), QLatin1String(name))));
}

QVariant WindowTest::wait(const std::function<void(Contacts::Done)> &ask)
{
    auto answer = std::make_shared<QVariant>();
    auto there = std::make_shared<bool>(false);
    ask([answer, there](const QVariant &value, const QString &error) {
        if (!error.isEmpty())
            qWarning("%s", qPrintable(error));
        *answer = value;
        *there = true;
    });
    if (!QTest::qWaitFor([&] { return *there; }, 10000))
        qWarning("no answer");
    return *answer;
}

QString WindowTest::add(const QString &first, const QString &last, const QString &number)
{
    const QVariantMap contact{{QStringLiteral("first"), first}, {QStringLiteral("last"), last},
        {QStringLiteral("phones"), QVariantList{QVariantMap{{QStringLiteral("number"), number}}}}};
    m_added << wait([&](auto done) { m_contacts.save(contact, done); }).toString();
    return m_added.last();
}

void WindowTest::initTestCase()
{
    QDir::setCurrent(QFileInfo(qEnvironmentVariable("CONTACTS_FOLDER")).path());
    qmlRegisterType<Contacts>("OpenWave.Contacts", 1, 0, "Contacts");
    m_contacts.setActive(true);
    QTRY_COMPARE(m_contacts.status(), Contacts::Ready);
}

void WindowTest::init()
{
    const qlonglong noon = QDateTime(QDate::currentDate(), QTime(12, 0)).toSecsSinceEpoch();
    m_radio = std::make_unique<FakeRadio>();
    m_radio->start();
    m_radio->setHistory({{5, QStringLiteral("+13321841009"), QStringLiteral("missed"), noon, 0},
                         {4, QStringLiteral("05321112233"), QStringLiteral("unanswered"), noon - 600, 0},
                         {3, QStringLiteral("+4930123456"), QStringLiteral("incoming"), noon - 1200, 200},
                         {2, QString(), QStringLiteral("missed"), noon - 1800, 0},
                         {1, QStringLiteral("112"), QStringLiteral("outgoing"), noon - 2400, 30}});
    m_number = std::make_unique<DialNumber>();
    m_telephony = std::make_unique<Telephony>(m_radio.get());
    m_history = std::make_unique<CallHistory>(m_radio.get());
    m_links = std::make_unique<FakeLinks>();
    m_engine = std::make_unique<QQmlApplicationEngine>();
    connect(m_engine.get(), &QQmlEngine::warnings, this, [](const QList<QQmlError> &errors) {
        for (const QQmlError &error : errors)
            QTest::qFail(qPrintable(error.toString()), __FILE__, __LINE__);
    });
    OpenWave::Application::initialize(m_engine.get());
    m_engine->setInitialProperties({{QStringLiteral("dialNumber"), QVariant::fromValue(m_number.get())},
                                    {QStringLiteral("telephony"), QVariant::fromValue(m_telephony.get())},
                                    {QStringLiteral("callHistory"), QVariant::fromValue(m_history.get())},
                                    {QStringLiteral("links"), QVariant::fromValue(m_links.get())}});
    m_engine->loadFromModule("OceanPhone", "Main");
    m_window = qobject_cast<QQuickWindow *>(m_engine->rootObjects().value(0));
    QVERIFY(m_window);
    if (m_sideways)
        m_window->resize(1366, 768);
    QVERIFY(QTest::qWaitForWindowExposed(m_window));
    QTRY_VERIFY(m_history->loaded());
}

void WindowTest::cleanup()
{
    m_engine.reset();
    m_window = nullptr;
    m_links.reset();
    m_history.reset();
    m_telephony.reset();
    m_number.reset();
    m_radio.reset();
    QFile::remove(QStringLiteral("stranger"));
    QFile::remove(QStringLiteral("reader"));
    if (!m_added.isEmpty())
        wait([&](auto done) { m_contacts.remove(m_added, done); });
    m_added.clear();
}

// Names instead of numbers, in the list and under a number that somebody types
void WindowTest::names()
{
    add(QStringLiteral("Ada"), QStringLiteral("the Lovelace"), QStringLiteral("+1-332-184-1009"));
    // Saved with the country, called without it
    add(QStringLiteral("Çağrı"), QStringLiteral("Öz"), QStringLiteral("+90 532 111 22 33"));
    touch("reader");
    QVERIFY(tap(QStringLiteral("recentTab")));
    QTRY_COMPARE(textOf(QStringLiteral("recentName0")), QStringLiteral("Ada the Lovelace"));
    QCOMPARE(textOf(QStringLiteral("recentDetail0")), QStringLiteral("+1 332 184 1009 • Missed"));
    QCOMPARE(textOf(QStringLiteral("recentName1")), QStringLiteral("Çağrı Öz"));
    QCOMPARE(textOf(QStringLiteral("recentName2")), QStringLiteral("+4930123456"));
    QCOMPARE(textOf(QStringLiteral("recentDetail2")), QStringLiteral("Incoming, 3 min"));
    QCOMPARE(textOf(QStringLiteral("recentName3")), QStringLiteral("Hidden number"));
    QCOMPARE(textOf(QStringLiteral("recentName4")), QStringLiteral("112"));
    picture("list");

    QVERIFY(tap(QStringLiteral("keypadTab")));
    QCOMPARE(textOf(QStringLiteral("statusText")), QStringLiteral("Test Operator"));
    for (const QChar digit : QStringLiteral("05321112233"))
        QVERIFY(tap(QStringLiteral("key") + digit));
    QTRY_COMPARE(textOf(QStringLiteral("statusText")), QStringLiteral("Çağrı Öz • Test Operator"));
    picture("keypad");
    QVERIFY(tap(QStringLiteral("eraseButton")));
    QTRY_COMPARE(textOf(QStringLiteral("statusText")), QStringLiteral("Test Operator"));
    m_number->set(QStringLiteral("05321112233"));
    QTRY_COMPARE(textOf(QStringLiteral("statusText")), QStringLiteral("Çağrı Öz • Test Operator"));
    // In a call, it says how the call is going.
    QVERIFY(tap(QStringLiteral("callButton")));
    QTRY_COMPARE(textOf(QStringLiteral("statusText")), QStringLiteral("Calling…"));
    QCOMPARE(m_radio->log, QStringList{QStringLiteral("dial 05321112233")});
}

// Without the contacts, Phone works as before. The question comes with the list and never with the keypad.
void WindowTest::withoutPermission()
{
    add(QStringLiteral("Ada"), QStringLiteral("the Lovelace"), QStringLiteral("+1-332-184-1009"));
    touch("stranger");
    // Phone was let in when its window opened, so it has to ask again.
    Contacts *contacts = m_window->findChild<Contacts *>();
    QVERIFY(contacts);
    contacts->setActive(false);
    contacts->setActive(true);
    QTRY_COMPARE(contacts->status(), Contacts::NoAccess);
    for (const QChar digit : QStringLiteral("112"))
        QVERIFY(tap(QStringLiteral("key") + digit));
    QTest::qWait(300);
    QCOMPARE(questions(), 0);
    QCOMPARE(textOf(QStringLiteral("statusText")), QStringLiteral("Test Operator"));
    QVERIFY(tap(QStringLiteral("recentTab")));
    QTRY_COMPARE(questions(), 1);
    QTRY_COMPARE(contacts->status(), Contacts::NoAccess);
    QCOMPARE(textOf(QStringLiteral("recentName0")), QStringLiteral("+1 332 184 1009"));
    QCOMPARE(textOf(QStringLiteral("recentDetail0")), QStringLiteral("Missed"));
}

void WindowTest::contactButton()
{
    const QString id = add(QStringLiteral("Ada"), QStringLiteral("the Lovelace"), QStringLiteral("+1-332-184-1009"));
    QVERIFY(tap(QStringLiteral("recentTab")));
    QTRY_COMPARE(textOf(QStringLiteral("recentName0")), QStringLiteral("Ada the Lovelace"));
    QVERIFY(tap(QStringLiteral("recentRow0")));
    picture("open");
    QVERIFY(tap(QStringLiteral("recentContact0")));
    QCOMPARE(m_links->opened, QStringLiteral("openwave-contact:") + id);
    QVERIFY(tap(QStringLiteral("recentRow0")));
    // Nobody has this number, so it becomes a new contact.
    QVERIFY(tap(QStringLiteral("recentRow2")));
    QVERIFY(tap(QStringLiteral("recentContact2")));
    QCOMPARE(m_links->opened, QStringLiteral("openwave-contact:new?number=%2B4930123456"));
    emit m_links->failed();
    QCOMPARE(textOf(QStringLiteral("recentNote")), QStringLiteral("The contact could not be opened"));
    // A hidden number can only be deleted.
    QVERIFY(tap(QStringLiteral("recentRow2")));
    QVERIFY(tap(QStringLiteral("recentRow3")));
    QVERIFY(seen(QStringLiteral("recentDelete3")));
    QVERIFY(!seen(QStringLiteral("recentContact3")));
}

// Another application can show a number here, but it can't make a call.
void WindowTest::addressFromOutside()
{
    QVERIFY(tap(QStringLiteral("recentTab")));
    m_number->open({QStringLiteral("tel:+1-332-184-1009")});
    QTRY_VERIFY(seen(QStringLiteral("numberText")));
    QCOMPARE(textOf(QStringLiteral("numberText")), QStringLiteral("+1 332 184 1009"));
    QTest::qWait(300);
    QVERIFY(m_radio->log.isEmpty());
}

// The list follows when somebody changes a contact.
void WindowTest::coming()
{
    QVERIFY(tap(QStringLiteral("recentTab")));
    QCOMPARE(textOf(QStringLiteral("recentName2")), QStringLiteral("+4930123456"));
    const QString id = add(QStringLiteral("Lena"), QStringLiteral("Brandt"), QStringLiteral("030 123456"));
    QTest::qWait(300);
    wait([&](auto done) { m_contacts.save({{QStringLiteral("id"), id}, {QStringLiteral("phones"),
        QVariantList{QVariantMap{{QStringLiteral("number"), QStringLiteral("+49 30 123456")}}}}}, done); });
    QTRY_COMPARE(textOf(QStringLiteral("recentName2")), QStringLiteral("Lena Brandt"));
    wait([&](auto done) { m_contacts.remove({id}, done); });
    m_added.clear();
    QTRY_COMPARE(textOf(QStringLiteral("recentName2")), QStringLiteral("+4930123456"));
}

QTEST_MAIN(WindowTest)
#include "tst_window.moc"
