#include "services/ClockService.h"

#include <QSignalSpy>
#include <QtTest>

// Formatting is per card but the clock is one host timer. These tests pin the
// exact strings the defaults produced in M1, so a default change is deliberate.
class TestClock : public QObject
{
    Q_OBJECT

private slots:
    void defaultsMatchTheM1Clock();
    void twelveHourFormat();
    void calendarChoiceIsPerCard();
    void persianDigitsAndJalali();
    void oneTickerAdvancesEveryCard();
};

namespace {

QDateTime fixedInstant()
{
    return QDateTime(QDate(2026, 12, 22), QTime(13, 4, 5));
}

} // namespace

void TestClock::defaultsMatchTheM1Clock()
{
    const QDateTime now = fixedInstant();
    // 24h with seconds was the only clock M1 shipped.
    QCOMPARE(ClockService::formatTime(now, QStringLiteral("24h"), true),
             QStringLiteral("13:04:05"));
    QCOMPARE(ClockService::formatTime(now, QStringLiteral("24h"), false),
             QStringLiteral("13:04"));
    QCOMPARE(ClockService::formatDate(QDate(2026, 12, 22), QStringLiteral("gregorian")),
             QStringLiteral("Tuesday, 22 December 2026"));
}

void TestClock::twelveHourFormat()
{
    const QDateTime now = fixedInstant();
    QCOMPARE(ClockService::formatTime(now, QStringLiteral("12h"), true),
             QStringLiteral("01:04:05 PM"));
    QCOMPARE(ClockService::formatTime(now, QStringLiteral("12h"), false),
             QStringLiteral("01:04 PM"));
}

void TestClock::calendarChoiceIsPerCard()
{
    const QDate date(2026, 12, 22);

    // docs/06 records 2026-12-22 as 1405-10-01 in the Jalali calendar.
    const QString jalali = ClockService::formatDate(date, QStringLiteral("jalali"));
    QVERIFY2(jalali.contains(QStringLiteral("1405")), qPrintable(jalali));
    QVERIFY(jalali != ClockService::formatDate(date, QStringLiteral("gregorian")));

    // An unknown value falls back rather than showing an empty line.
    QCOMPARE(ClockService::formatDate(date, QStringLiteral("mayan")),
             ClockService::formatDate(date, QStringLiteral("gregorian")));
}

void TestClock::persianDigitsAndJalali()
{
    const QDateTime now = fixedInstant();
    const QDate date(2026, 12, 22);

    // R3/R4: Persian digits are a render-time decision of this formatter, with the
    // same 24-hour pattern the English clock uses. Nothing is stored in Persian.
    QCOMPARE(ClockService::formatTime(now, QStringLiteral("24h"), true, QStringLiteral("fa")),
             QStringLiteral("\u06F1\u06F3:\u06F0\u06F4:\u06F0\u06F5"));
    QCOMPARE(ClockService::formatTime(now, QStringLiteral("24h"), false, QStringLiteral("fa")),
             QStringLiteral("\u06F1\u06F3:\u06F0\u06F4"));

    // R4: the Jalali line carries a Persian weekday and the real date, 1405-10-01,
    // not only a numeric year.
    const QString jalali =
        ClockService::formatDate(date, QStringLiteral("jalali"), QStringLiteral("fa"));
    // سه‌شنبه
    QVERIFY2(jalali.contains(QStringLiteral("\u0633\u0647\u200C\u0634\u0646\u0628\u0647")),
             qPrintable(jalali));
    // ۱ دی ۱۴۰۵
    QVERIFY2(jalali.contains(QStringLiteral("\u06F1 \u062F\u06CC \u06F1\u06F4\u06F0\u06F5")),
             qPrintable(jalali));

    // Gregorian under fa stays Gregorian but localizes its names and digits.
    const QString gregorian =
        ClockService::formatDate(date, QStringLiteral("gregorian"), QStringLiteral("fa"));
    QVERIFY2(gregorian.contains(QStringLiteral("\u062F\u0633\u0627\u0645\u0628\u0631")),
             qPrintable(gregorian)); // دسامبر
    QVERIFY2(gregorian.contains(QStringLiteral("\u06F2\u06F2")), qPrintable(gregorian)); // ۲۲

    // The English strings are still exactly the M1 bytes: adding a language
    // argument changed nothing for the default.
    QCOMPARE(ClockService::formatTime(now, QStringLiteral("24h"), true),
             QStringLiteral("13:04:05"));
    QCOMPARE(ClockService::formatTime(now, QStringLiteral("24h"), true, QStringLiteral("en")),
             QStringLiteral("13:04:05"));
    QCOMPARE(ClockService::formatDate(date, QStringLiteral("gregorian")),
             QStringLiteral("Tuesday, 22 December 2026"));
    QCOMPARE(ClockService::formatDate(date, QStringLiteral("gregorian"), QStringLiteral("en")),
             QStringLiteral("Tuesday, 22 December 2026"));
}

void TestClock::oneTickerAdvancesEveryCard()
{
    ClockService clock;
    const int before = clock.revision();
    QSignalSpy ticks(&clock, &ClockService::tick);

    clock.refresh();

    QCOMPARE(ticks.count(), 1);
    QCOMPARE(clock.revision(), before + 1);
}

QTEST_MAIN(TestClock)
#include "tst_clock.moc"
