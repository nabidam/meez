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
