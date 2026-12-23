#include "services/CalendarService.h"

#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QTimer>
#include <QVariantMap>
#include <QtTest>

#include <algorithm>
#include <ctime>

// The read-only calendar behind the Agenda and Calendar cards: dedupe across
// sources (R8), local-day grouping and local ISO values (R8, R9), the 42-cell
// month (R10), and the recurrence/exception/broken-file behaviour (R8).
//
// Recurrence, EXDATE, RECURRENCE-ID, all-day, multi-day and time-zone behaviour
// are pinned against the committed corpus in tests/fixtures/calendar/. Inline
// fixtures stay where a test needs a date relative to today (the cache window is
// today-365 … today+730, and only the service's clock can move it). Scratch
// directories under QTemporaryDir are the only writable place; the corpus itself
// is read-only.
class TestCalendar : public QObject
{
    Q_OBJECT

private slots:
    void duplicateFilesMergeOnce();
    void directoryAndFileConfiguredTwiceMergeOnce();
    void timedEventUsesLocalDay();
    void timedEventCrossesLocalMidnight();
    void allDayMultiDayIsInclusiveAndDateOnly();
    void agendaRejectsInvalidFromAndOrders();
    void agendaWindowIsClampedToDays();
    void monthViewHas42CellsAndMarksLocalDay();
    void exdateIsExcluded();
    void recurrenceIdReplacesOneOccurrence();
    void malformedFileIsIsolated();
    void setActiveRefreshesOnlyOnATransition();

    // The corpus (U3): one slot per behaviour the fixture file names.
    void weeklyFixtureExpandsOncePerWeek();
    void exdateFixtureSkipsOneOccurrence();
    void recurrenceIdFixtureMovesOneOccurrence();
    void allDayFixtureIsDateOnly();
    void multiDayFixtureCoversEveryDay();
    void timezoneFixtureGroupsByLocalDay();
    void malformedFixtureIsIsolated();
    void corpusDirectoryMergesAndIsolates();

    // Watcher and activation (R8), independent of the five-minute timer.
    void watcherPicksUpAddedAndRemovedFile();
    void watcherWorksWhileInactive();
    void activationStopsTimerAndCatchesUp();
    void restoringAConfiguredFilePathIsNoticed();

    // R11: parse 2,000 events, build one month view and one 7-day agenda.
    void perfBudget();
};

namespace {

QString stampUtc(const QDate &date, const QTime &time)
{
    return date.toString(QStringLiteral("yyyyMMdd")) + QLatin1Char('T')
           + time.toString(QStringLiteral("hhmmss")) + QLatin1Char('Z');
}

QString stampDate(const QDate &date)
{
    return date.toString(QStringLiteral("yyyyMMdd"));
}

QString eventBlock(const QString &uid, const QString &start, const QString &end,
                   const QString &summary, const QString &extra = QString())
{
    return QStringLiteral("BEGIN:VEVENT\r\nUID:%1\r\nDTSTAMP:20260101T000000Z\r\n"
                          "%2%3SUMMARY:%4\r\n%5END:VEVENT\r\n")
        .arg(uid, start, end, summary, extra);
}

QString writeCalendar(const QString &directory, const QString &name, const QString &events)
{
    QDir().mkpath(directory);
    QFile file(directory + QLatin1Char('/') + name);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return {};
    file.write(QStringLiteral("BEGIN:VCALENDAR\r\nVERSION:2.0\r\n"
                              "PRODID:-//Meez//Calendar test//EN\r\n")
                   .toUtf8());
    file.write(events.toUtf8());
    file.write(QStringLiteral("END:VCALENDAR\r\n").toUtf8());
    file.close();
    return file.fileName();
}

// The 10th of the current month: inside the cache window, and its next local day
// is still in the same Gregorian month, so monthView() sees both cells.
QDate baseDay()
{
    const QDate today = QDate::currentDate();
    return QDate(today.year(), today.month(), 10);
}

QStringList titles(const QVariantList &events)
{
    QStringList result;
    for (const QVariant &value : events)
        result.append(value.toMap().value(QStringLiteral("title")).toString());
    return result;
}

QString isoValue(const QVariantList &events, int index, const char *key)
{
    return events.value(index).toMap().value(QString::fromLatin1(key)).toString();
}

QDateTime parsedLocal(const QString &iso)
{
    const QDateTime parsed = QDateTime::fromString(iso, Qt::ISODate);
    return parsed.toLocalTime();
}

// ---- committed corpus ----------------------------------------------------

QString fixturePath(const QString &name)
{
    return QStringLiteral(MEEZ_FIXTURES_DIR "/") + name;
}

// Copies one committed fixture into a scratch directory. The corpus is never
// parsed from a writable location and each test sees only the file it is about.
bool copyFixture(const QString &directory, const QString &name)
{
    return QFile::copy(fixturePath(name), QDir(directory).filePath(name));
}

// The corpus is pinned to January 2027 so every assertion names a real date the
// fixture contains. CalendarService only expands occurrences inside today-365 …
// today+730, so the pinned span must sit in that window: past it the guard fails
// with this message instead of the fixtures quietly proving nothing. Re-anchor the
// .ics files (and the dates below) rather than deleting the guard.
const char *const kCorpusWindowMessage =
    "tests/fixtures/calendar/*.ics are pinned to 2027-01 and now fall outside the "
    "service's today-365 … today+730 expansion window; re-anchor the corpus";

bool corpusInsideWindow()
{
    const QDate first(2027, 1, 4);
    const QDate last(2027, 1, 25);
    const QDate today = QDate::currentDate();
    return first >= today.addDays(-365) && last <= today.addDays(730);
}

// 2,000 single timed events spread over the two months around today: the shape
// R11 budgets for. The generated file is a scratch input, not a corpus fixture.
bool writeLargeCalendar(const QString &directory, int count)
{
    QFile file(QDir(directory).filePath(QStringLiteral("large.ics")));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;

    QByteArray out("BEGIN:VCALENDAR\r\nVERSION:2.0\r\n"
                   "PRODID:-//Meez//Calendar perf//EN\r\n");
    const QDate base = QDate::currentDate().addDays(-30);
    for (int index = 0; index < count; ++index) {
        const QDate day = base.addDays(index % 61);
        const QTime start(8 + index % 10, (index % 2) * 30);
        const QTime end = start.addSecs(30 * 60);
        out += "BEGIN:VEVENT\r\nUID:perf-" + QByteArray::number(index) + "\r\n"
               "DTSTAMP:20261201T000000Z\r\n";
        out += "DTSTART:" + stampUtc(day, start).toLatin1() + "\r\n";
        out += "DTEND:" + stampUtc(day, end).toLatin1() + "\r\n";
        out += "SUMMARY:Perf event " + QByteArray::number(index) + "\r\n"
               "END:VEVENT\r\n";
    }
    out += "END:VCALENDAR\r\n";

    const bool written = file.write(out) == out.size();
    file.close();
    return written;
}

// The service owns exactly one timer: the five-minute fallback.
QTimer *fallbackTimer(CalendarService &service)
{
    const QList<QTimer *> timers = service.findChildren<QTimer *>();
    return timers.size() == 1 ? timers.first() : nullptr;
}

} // namespace

void TestCalendar::duplicateFilesMergeOnce()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate base = baseDay();
    const QString events = eventBlock(
        QStringLiteral("same-uid"),
        QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(base, QTime(9, 0))),
        QStringLiteral("DTEND:%1\r\n").arg(stampUtc(base, QTime(10, 0))),
        QStringLiteral("Shared"));
    QVERIFY(!writeCalendar(temp.path(), QStringLiteral("a.ics"), events).isEmpty());
    // Byte-identical: the same event reachable through two files.
    QVERIFY(!writeCalendar(temp.path(), QStringLiteral("b.ics"), events).isEmpty());

    CalendarService service({temp.path()});
    QCOMPARE(service.eventCount(), 1);
    QVERIFY(service.lastError().isEmpty());

    const QVariantList day = service.eventsForDay(base.toString(Qt::ISODate));
    QCOMPARE(titles(day), QStringList{QStringLiteral("Shared")});

    const QVariantList groups = service.agenda(base.toString(Qt::ISODate), 1);
    QCOMPARE(groups.size(), 1);
    QCOMPARE(titles(groups.at(0).toMap().value(QStringLiteral("events")).toList()),
             QStringList{QStringLiteral("Shared")});
}

void TestCalendar::directoryAndFileConfiguredTwiceMergeOnce()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate base = baseDay();
    const QString path = writeCalendar(
        temp.path(), QStringLiteral("work.ics"),
        eventBlock(QStringLiteral("work-uid"),
                   QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(base, QTime(11, 0))),
                   QStringLiteral("DTEND:%1\r\n").arg(stampUtc(base, QTime(12, 0))),
                   QStringLiteral("Work")));
    QVERIFY(!path.isEmpty());

    // A normal config: the directory, then one file inside it.
    CalendarService service({temp.path(), path});
    QCOMPARE(service.eventCount(), 1);
    QCOMPARE(titles(service.eventsForDay(base.toString(Qt::ISODate))),
             QStringList{QStringLiteral("Work")});
}

void TestCalendar::timedEventUsesLocalDay()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate base = baseDay();
    const QDateTime zoneStart(base, QTime(21, 0), QTimeZone("America/New_York"));
    const QDateTime expected = zoneStart.toLocalTime();
    // 21:00 in New York is the next day in UTC, which is this test's local zone.
    QVERIFY(expected.date() != base);
    QVERIFY(expected.date() == base.addDays(1));

    QVERIFY(!writeCalendar(
                 temp.path(), QStringLiteral("zone.ics"),
                 eventBlock(QStringLiteral("zone-uid"),
                            QStringLiteral("DTSTART;TZID=America/New_York:%1\r\n")
                                .arg(base.toString(QStringLiteral("yyyyMMdd"))
                                     + QStringLiteral("T210000")),
                            QStringLiteral("DTEND;TZID=America/New_York:%1\r\n")
                                .arg(base.toString(QStringLiteral("yyyyMMdd"))
                                     + QStringLiteral("T220000")),
                            QStringLiteral("Zone"))).isEmpty());

    CalendarService service({temp.path()});
    QCOMPARE(service.eventCount(), 1);

    // Grouped by the local day, not by the event zone's day or the UTC date.
    QVERIFY(service.eventsForDay(base.toString(Qt::ISODate)).isEmpty());

    const QVariantList localDay = service.eventsForDay(expected.date().toString(Qt::ISODate));
    QCOMPARE(titles(localDay), QStringList{QStringLiteral("Zone")});
    QCOMPARE(isoValue(localDay, 0, "dayIso"), expected.date().toString(Qt::ISODate));

    const QString startIso = isoValue(localDay, 0, "startIso");
    const QDateTime parsed = QDateTime::fromString(startIso, Qt::ISODate);
    QVERIFY(parsed.isValid());
    QVERIFY(parsed.timeSpec() != Qt::LocalTime); // the ISO value carries its offset
    QCOMPARE(parsed.offsetFromUtc(), expected.offsetFromUtc());
    QCOMPARE(parsed.toSecsSinceEpoch(), expected.toSecsSinceEpoch());
    QCOMPARE(parsedLocal(startIso).time(), expected.time());

    const QString endIso = isoValue(localDay, 0, "endIso");
    QCOMPARE(parsedLocal(endIso).time(), expected.addSecs(3600).time());
}

void TestCalendar::timedEventCrossesLocalMidnight()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate base = baseDay();
    QVERIFY(!writeCalendar(
                 temp.path(), QStringLiteral("late.ics"),
                 eventBlock(QStringLiteral("late-uid"),
                            QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(base, QTime(23, 30))),
                            QStringLiteral("DTEND:%1\r\n")
                                .arg(stampUtc(base.addDays(1), QTime(0, 30))),
                            QStringLiteral("Late shift"))).isEmpty());

    CalendarService service({temp.path()});

    const QVariantList first = service.eventsForDay(base.toString(Qt::ISODate));
    const QVariantList second = service.eventsForDay(base.addDays(1).toString(Qt::ISODate));
    QCOMPARE(titles(first), QStringList{QStringLiteral("Late shift")});
    QCOMPARE(titles(second), QStringList{QStringLiteral("Late shift")});

    // It covers both local days but stays owned by the day it starts on.
    QCOMPARE(isoValue(first, 0, "dayIso"), base.toString(Qt::ISODate));
    QCOMPARE(isoValue(second, 0, "dayIso"), base.toString(Qt::ISODate));
    QCOMPARE(parsedLocal(isoValue(first, 0, "startIso")).time(), QTime(23, 30));
    QCOMPARE(parsedLocal(isoValue(first, 0, "endIso")).time(), QTime(0, 30));
}

void TestCalendar::allDayMultiDayIsInclusiveAndDateOnly()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate base = baseDay();
    // DTEND is exclusive in iCalendar: three days are covered.
    QVERIFY(!writeCalendar(
                 temp.path(), QStringLiteral("all-day.ics"),
                 eventBlock(QStringLiteral("all-day-uid"),
                            QStringLiteral("DTSTART;VALUE=DATE:%1\r\n").arg(stampDate(base)),
                            QStringLiteral("DTEND;VALUE=DATE:%1\r\n")
                                .arg(stampDate(base.addDays(3))),
                            QStringLiteral("Offsite"))).isEmpty());

    CalendarService service({temp.path()});
    QCOMPARE(service.eventCount(), 1);

    const QRegularExpression dateOnly(QStringLiteral("^\\d{4}-\\d{2}-\\d{2}$"));
    for (int offset = 0; offset < 3; ++offset) {
        const QVariantList day = service.eventsForDay(base.addDays(offset).toString(Qt::ISODate));
        QCOMPARE(titles(day), QStringList{QStringLiteral("Offsite")});
        QVERIFY(day.at(0).toMap().value(QStringLiteral("allDay")).toBool());

        // Date-only: no 'T' and no offset suffix, so no zone can shift it.
        const QString startIso = isoValue(day, 0, "startIso");
        const QString endIso = isoValue(day, 0, "endIso");
        QVERIFY2(dateOnly.match(startIso).hasMatch(), qPrintable(startIso));
        QVERIFY2(dateOnly.match(endIso).hasMatch(), qPrintable(endIso));
        QCOMPARE(startIso, base.toString(Qt::ISODate));
        QCOMPARE(endIso, base.addDays(2).toString(Qt::ISODate));
    }

    QVERIFY(service.eventsForDay(base.addDays(3).toString(Qt::ISODate)).isEmpty());
}

void TestCalendar::agendaRejectsInvalidFromAndOrders()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate base = baseDay();
    QString events;
    events += eventBlock(QStringLiteral("agenda-all-day"),
                         QStringLiteral("DTSTART;VALUE=DATE:%1\r\n").arg(stampDate(base)),
                         QStringLiteral("DTEND;VALUE=DATE:%1\r\n").arg(stampDate(base.addDays(1))),
                         QStringLiteral("All day"));
    events += eventBlock(QStringLiteral("agenda-late"),
                         QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(base, QTime(15, 0))),
                         QStringLiteral("DTEND:%1\r\n").arg(stampUtc(base, QTime(16, 0))),
                         QStringLiteral("Late"));
    events += eventBlock(QStringLiteral("agenda-early"),
                         QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(base, QTime(9, 0))),
                         QStringLiteral("DTEND:%1\r\n").arg(stampUtc(base, QTime(10, 0))),
                         QStringLiteral("Early"));
    events += eventBlock(QStringLiteral("agenda-later-day"),
                         QStringLiteral("DTSTART:%1\r\n")
                             .arg(stampUtc(base.addDays(2), QTime(9, 0))),
                         QStringLiteral("DTEND:%1\r\n")
                             .arg(stampUtc(base.addDays(2), QTime(10, 0))),
                         QStringLiteral("Later day"));
    QVERIFY(!writeCalendar(temp.path(), QStringLiteral("agenda.ics"), events).isEmpty());

    CalendarService service({temp.path()});

    // No second clock: an unparseable start is an empty agenda, not "today".
    QVERIFY(service.agenda(QStringLiteral("not-a-date"), 7).isEmpty());
    QVERIFY(service.agenda(QString(), 7).isEmpty());

    const QVariantList groups = service.agenda(base.toString(Qt::ISODate), 5);
    QCOMPARE(groups.size(), 2); // base + 2, the empty day between is omitted
    QCOMPARE(groups.at(0).toMap().value(QStringLiteral("dayIso")).toString(),
             base.toString(Qt::ISODate));
    QCOMPARE(groups.at(1).toMap().value(QStringLiteral("dayIso")).toString(),
             base.addDays(2).toString(Qt::ISODate));

    // All-day first, then timed by start time.
    QCOMPARE(titles(groups.at(0).toMap().value(QStringLiteral("events")).toList()),
             (QStringList{QStringLiteral("All day"), QStringLiteral("Early"),
                          QStringLiteral("Late")}));
}

void TestCalendar::agendaWindowIsClampedToDays()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate base = baseDay();
    const QDate lastIn14 = base.addDays(13);
    const QDate firstOutside14 = base.addDays(14);

    // Insertion order is deliberately not display order: the service sorts.
    QString events;
    events += eventBlock(QStringLiteral("window-far"),
                         QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(lastIn14, QTime(9, 0))),
                         QStringLiteral("DTEND:%1\r\n").arg(stampUtc(lastIn14, QTime(10, 0))),
                         QStringLiteral("Far"));
    events += eventBlock(QStringLiteral("window-late"),
                         QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(base, QTime(15, 0))),
                         QStringLiteral("DTEND:%1\r\n").arg(stampUtc(base, QTime(16, 0))),
                         QStringLiteral("Late"));
    events += eventBlock(QStringLiteral("window-allday"),
                         QStringLiteral("DTSTART;VALUE=DATE:%1\r\n").arg(stampDate(base)),
                         QStringLiteral("DTEND;VALUE=DATE:%1\r\n").arg(stampDate(base.addDays(1))),
                         QStringLiteral("All day"));
    events += eventBlock(QStringLiteral("window-early"),
                         QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(base, QTime(8, 0))),
                         QStringLiteral("DTEND:%1\r\n").arg(stampUtc(base, QTime(9, 0))),
                         QStringLiteral("Early"));
    events += eventBlock(QStringLiteral("window-too-far"),
                         QStringLiteral("DTSTART:%1\r\n")
                             .arg(stampUtc(firstOutside14, QTime(9, 0))),
                         QStringLiteral("DTEND:%1\r\n")
                             .arg(stampUtc(firstOutside14, QTime(10, 0))),
                         QStringLiteral("Too far"));
    QVERIFY(!writeCalendar(temp.path(), QStringLiteral("window.ics"), events).isEmpty());

    CalendarService service({temp.path()});

    // One day: the anchor only. All-day first, then timed by start, whatever
    // order the file listed them in.
    const QVariantList one = service.agenda(base.toString(Qt::ISODate), 1);
    QCOMPARE(one.size(), 1);
    QCOMPARE(one.at(0).toMap().value(QStringLiteral("dayIso")).toString(),
             base.toString(Qt::ISODate));
    QCOMPARE(titles(one.at(0).toMap().value(QStringLiteral("events")).toList()),
             (QStringList{QStringLiteral("All day"), QStringLiteral("Early"),
                          QStringLiteral("Late")}));

    // Fourteen days: the anchor to anchor+13. The +14 event is outside the
    // window, the eleven empty days between are omitted, and the two groups stay
    // in ascending day order.
    const QVariantList fourteen = service.agenda(base.toString(Qt::ISODate), 14);
    QCOMPARE(fourteen.size(), 2);
    QCOMPARE(fourteen.at(0).toMap().value(QStringLiteral("dayIso")).toString(),
             base.toString(Qt::ISODate));
    QCOMPARE(fourteen.at(1).toMap().value(QStringLiteral("dayIso")).toString(),
             lastIn14.toString(Qt::ISODate));
    QCOMPARE(titles(fourteen.at(1).toMap().value(QStringLiteral("events")).toList()),
             QStringList{QStringLiteral("Far")});

    QStringList allTitles;
    for (const QVariant &group : fourteen)
        allTitles += titles(group.toMap().value(QStringLiteral("events")).toList());
    QVERIFY(!allTitles.contains(QStringLiteral("Too far")));

    // The window is clamped to 1…14, not trusted from the setting: 0 behaves as
    // one day, 99 as fourteen. Both are the same answer as the pinned edges.
    QCOMPARE(service.agenda(base.toString(Qt::ISODate), 0), one);
    QCOMPARE(service.agenda(base.toString(Qt::ISODate), 99), fourteen);
    QCOMPARE(service.agenda(base.toString(Qt::ISODate), -7), one);

    // A window with no events at all is empty: the card owns the sentence for
    // "nothing coming up", the service never invents a group.
    QVERIFY(service.agenda(base.addDays(1).toString(Qt::ISODate), 7).isEmpty());
}

void TestCalendar::monthViewHas42CellsAndMarksLocalDay()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate base = baseDay();
    QVERIFY(!writeCalendar(
                 temp.path(), QStringLiteral("month.ics"),
                 eventBlock(QStringLiteral("month-uid"),
                            QStringLiteral("DTSTART;TZID=America/New_York:%1\r\n")
                                .arg(base.toString(QStringLiteral("yyyyMMdd"))
                                     + QStringLiteral("T210000")),
                            QStringLiteral("DTEND;TZID=America/New_York:%1\r\n")
                                .arg(base.toString(QStringLiteral("yyyyMMdd"))
                                     + QStringLiteral("T220000")),
                            QStringLiteral("Month event"))).isEmpty());

    CalendarService service({temp.path()});
    const QString todayIso = QDate::currentDate().toString(Qt::ISODate);
    const QVariantMap view =
        service.monthView(base.toString(Qt::ISODate), QStringLiteral("gregorian"), 1, todayIso);

    const QVariantList cells = view.value(QStringLiteral("cells")).toList();
    QCOMPARE(cells.size(), 42);
    QCOMPARE(view.value(QStringLiteral("year")).toInt(), base.year());
    QCOMPARE(view.value(QStringLiteral("month")).toInt(), base.month());

    const QString localDay = base.addDays(1).toString(Qt::ISODate);
    int localDayCount = -1;
    int eventZoneDayCount = -1;
    for (const QVariant &value : cells) {
        const QVariantMap cell = value.toMap();
        const QString iso = cell.value(QStringLiteral("iso")).toString();
        if (iso == localDay)
            localDayCount = cell.value(QStringLiteral("eventCount")).toInt();
        if (iso == base.toString(Qt::ISODate))
            eventZoneDayCount = cell.value(QStringLiteral("eventCount")).toInt();
    }
    QCOMPARE(localDayCount, 1);
    QCOMPARE(eventZoneDayCount, 0);
}

void TestCalendar::exdateIsExcluded()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    // Three weekly occurrences, the middle one excluded.
    const QDate first = QDate::currentDate().addDays(-7);
    const QDate second = QDate::currentDate();
    const QDate third = QDate::currentDate().addDays(7);
    QVERIFY(!writeCalendar(
                 temp.path(), QStringLiteral("weekly.ics"),
                 eventBlock(QStringLiteral("weekly-uid"),
                            QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(first, QTime(10, 0))),
                            QStringLiteral("DTEND:%1\r\n").arg(stampUtc(first, QTime(11, 0))),
                            QStringLiteral("Weekly"),
                            QStringLiteral("RRULE:FREQ=WEEKLY;COUNT=3\r\nEXDATE:%1\r\n")
                                .arg(stampUtc(second, QTime(10, 0))))).isEmpty());

    CalendarService service({temp.path()});
    QCOMPARE(service.eventCount(), 2);
    QVERIFY(service.eventsForDay(second.toString(Qt::ISODate)).isEmpty());
    QCOMPARE(titles(service.eventsForDay(first.toString(Qt::ISODate))),
             QStringList{QStringLiteral("Weekly")});
    QCOMPARE(titles(service.eventsForDay(third.toString(Qt::ISODate))),
             QStringList{QStringLiteral("Weekly")});
}

void TestCalendar::recurrenceIdReplacesOneOccurrence()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate first = QDate::currentDate().addDays(-7);
    const QDate second = QDate::currentDate();
    QString events = eventBlock(
        QStringLiteral("series-uid"),
        QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(first, QTime(10, 0))),
        QStringLiteral("DTEND:%1\r\n").arg(stampUtc(first, QTime(11, 0))),
        QStringLiteral("Series"), QStringLiteral("RRULE:FREQ=WEEKLY;COUNT=3\r\n"));
    // The same UID with a RECURRENCE-ID is one moved occurrence, not a duplicate.
    events += eventBlock(
        QStringLiteral("series-uid"),
        QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(second, QTime(12, 0))),
        QStringLiteral("DTEND:%1\r\n").arg(stampUtc(second, QTime(13, 0))),
        QStringLiteral("Moved"),
        QStringLiteral("RECURRENCE-ID:%1\r\n").arg(stampUtc(second, QTime(10, 0))));
    QVERIFY(!writeCalendar(temp.path(), QStringLiteral("series.ics"), events).isEmpty());

    CalendarService service({temp.path()});

    const QVariantList moved = service.eventsForDay(second.toString(Qt::ISODate));
    QCOMPARE(titles(moved), QStringList{QStringLiteral("Moved")});
    QCOMPARE(parsedLocal(isoValue(moved, 0, "startIso")).time(), QTime(12, 0));

    // The other occurrences are untouched.
    QCOMPARE(titles(service.eventsForDay(first.toString(Qt::ISODate))),
             QStringList{QStringLiteral("Series")});
    QCOMPARE(titles(service.eventsForDay(second.addDays(7).toString(Qt::ISODate))),
             QStringList{QStringLiteral("Series")});
}

void TestCalendar::malformedFileIsIsolated()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate base = baseDay();
    QVERIFY(!writeCalendar(
                 temp.path(), QStringLiteral("good.ics"),
                 eventBlock(QStringLiteral("good-uid"),
                            QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(base, QTime(8, 0))),
                            QStringLiteral("DTEND:%1\r\n").arg(stampUtc(base, QTime(9, 0))),
                            QStringLiteral("Good"))).isEmpty());

    QFile broken(temp.path() + QStringLiteral("/broken.ics"));
    QVERIFY(broken.open(QIODevice::WriteOnly | QIODevice::Truncate));
    broken.write("BEGIN:VCALENDAR\r\nVERSION:2.0\r\nBEGIN:VEVENT\r\n"
                 "UID:broken-uid\r\nSUMMARY:Unterminated\r\n");
    broken.close();

    CalendarService service({temp.path()});
    QVERIFY(!service.lastError().isEmpty());
    QVERIFY(service.lastError().contains(QStringLiteral("broken.ics")));
    QCOMPARE(service.eventCount(), 1);
    QCOMPARE(titles(service.eventsForDay(base.toString(Qt::ISODate))),
             QStringList{QStringLiteral("Good")});
}

void TestCalendar::setActiveRefreshesOnlyOnATransition()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate base = baseDay();
    QVERIFY(!writeCalendar(
                 temp.path(), QStringLiteral("active.ics"),
                 eventBlock(QStringLiteral("active-uid"),
                            QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(base, QTime(7, 0))),
                            QStringLiteral("DTEND:%1\r\n").arg(stampUtc(base, QTime(8, 0))),
                            QStringLiteral("Active"))).isEmpty());

    CalendarService service({temp.path()});
    QSignalSpy changed(&service, &CalendarService::eventsChanged);

    // A focus change while already active must not reload every file.
    service.setActive(true);
    QCOMPARE(changed.count(), 0);
    service.setActive(false);
    QCOMPARE(changed.count(), 0);
    service.setActive(true);
    QCOMPARE(changed.count(), 1);
}

// ---- committed corpus (U3, R8) ------------------------------------------

void TestCalendar::weeklyFixtureExpandsOncePerWeek()
{
    QVERIFY2(corpusInsideWindow(), kCorpusWindowMessage);
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QVERIFY(copyFixture(temp.path(), QStringLiteral("weekly.ics")));

    CalendarService service({temp.path()});
    QVERIFY(service.lastError().isEmpty());
    QCOMPARE(service.eventCount(), 4); // COUNT=4, expanded once per occurrence

    for (int week = 0; week < 4; ++week) {
        const QDate monday = QDate(2027, 1, 4).addDays(7 * week);
        const QVariantList day = service.eventsForDay(monday.toString(Qt::ISODate));
        QCOMPARE(titles(day), QStringList{QStringLiteral("Weekly sync")});
        QCOMPARE(parsedLocal(isoValue(day, 0, "startIso")).time(), QTime(9, 0));
        QCOMPARE(isoValue(day, 0, "dayIso"), monday.toString(Qt::ISODate));
    }
    QVERIFY(service.eventsForDay(QStringLiteral("2027-01-05")).isEmpty());

    // Two agenda weeks, one group each: an expanded recurrence never repeats a day.
    const QVariantList groups = service.agenda(QStringLiteral("2027-01-04"), 14);
    QCOMPARE(groups.size(), 2);
    QCOMPARE(groups.at(0).toMap().value(QStringLiteral("dayIso")).toString(),
             QStringLiteral("2027-01-04"));
    QCOMPARE(groups.at(1).toMap().value(QStringLiteral("dayIso")).toString(),
             QStringLiteral("2027-01-11"));
}

void TestCalendar::exdateFixtureSkipsOneOccurrence()
{
    QVERIFY2(corpusInsideWindow(), kCorpusWindowMessage);
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QVERIFY(copyFixture(temp.path(), QStringLiteral("exdate.ics")));

    CalendarService service({temp.path()});
    QVERIFY(service.lastError().isEmpty());
    QCOMPARE(service.eventCount(), 3); // four Tuesdays, one excluded

    QCOMPARE(titles(service.eventsForDay(QStringLiteral("2027-01-05"))),
             QStringList{QStringLiteral("Design review")});
    QCOMPARE(titles(service.eventsForDay(QStringLiteral("2027-01-12"))),
             QStringList{QStringLiteral("Design review")});
    QVERIFY(service.eventsForDay(QStringLiteral("2027-01-19")).isEmpty()); // EXDATE
    QCOMPARE(titles(service.eventsForDay(QStringLiteral("2027-01-26"))),
             QStringList{QStringLiteral("Design review")});
}

void TestCalendar::recurrenceIdFixtureMovesOneOccurrence()
{
    QVERIFY2(corpusInsideWindow(), kCorpusWindowMessage);
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QVERIFY(copyFixture(temp.path(), QStringLiteral("recurrence-id.ics")));

    CalendarService service({temp.path()});
    QVERIFY(service.lastError().isEmpty());
    QCOMPARE(service.eventCount(), 3); // the override replaces, never adds

    QCOMPARE(titles(service.eventsForDay(QStringLiteral("2027-01-06"))),
             QStringList{QStringLiteral("Standup")});
    QCOMPARE(titles(service.eventsForDay(QStringLiteral("2027-01-20"))),
             QStringList{QStringLiteral("Standup")});

    const QVariantList moved = service.eventsForDay(QStringLiteral("2027-01-13"));
    QCOMPARE(titles(moved), QStringList{QStringLiteral("Standup (moved)")});
    QCOMPARE(parsedLocal(isoValue(moved, 0, "startIso")).time(), QTime(15, 30));
}

void TestCalendar::allDayFixtureIsDateOnly()
{
    QVERIFY2(corpusInsideWindow(), kCorpusWindowMessage);
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QVERIFY(copyFixture(temp.path(), QStringLiteral("all-day.ics")));

    CalendarService service({temp.path()});
    QVERIFY(service.lastError().isEmpty());
    QCOMPARE(service.eventCount(), 1);

    const QVariantList day = service.eventsForDay(QStringLiteral("2027-01-08"));
    QCOMPARE(titles(day), QStringList{QStringLiteral("Offsite day")});
    QVERIFY(day.at(0).toMap().value(QStringLiteral("allDay")).toBool());
    QCOMPARE(isoValue(day, 0, "startIso"), QStringLiteral("2027-01-08"));
    QCOMPARE(isoValue(day, 0, "endIso"), QStringLiteral("2027-01-08"));
    QCOMPARE(isoValue(day, 0, "dayIso"), QStringLiteral("2027-01-08"));
    QVERIFY(service.eventsForDay(QStringLiteral("2027-01-09")).isEmpty());
}

void TestCalendar::multiDayFixtureCoversEveryDay()
{
    QVERIFY2(corpusInsideWindow(), kCorpusWindowMessage);
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QVERIFY(copyFixture(temp.path(), QStringLiteral("multi-day.ics")));

    CalendarService service({temp.path()});
    QVERIFY(service.lastError().isEmpty());
    QCOMPARE(service.eventCount(), 1); // one span, not one copy per day

    const QDate first(2027, 1, 11);
    for (int offset = 0; offset < 3; ++offset) {
        const QVariantList day = service.eventsForDay(first.addDays(offset).toString(Qt::ISODate));
        QCOMPARE(titles(day), QStringList{QStringLiteral("Conference")});
        QVERIFY(day.at(0).toMap().value(QStringLiteral("allDay")).toBool());
        QCOMPARE(isoValue(day, 0, "startIso"), QStringLiteral("2027-01-11"));
        // DTEND is exclusive; the last covered day is the inclusive end.
        QCOMPARE(isoValue(day, 0, "endIso"), QStringLiteral("2027-01-13"));
        QCOMPARE(isoValue(day, 0, "dayIso"), QStringLiteral("2027-01-11"));
    }
    QVERIFY(service.eventsForDay(QStringLiteral("2027-01-10")).isEmpty());
    QVERIFY(service.eventsForDay(QStringLiteral("2027-01-14")).isEmpty());
}

void TestCalendar::timezoneFixtureGroupsByLocalDay()
{
    QVERIFY2(corpusInsideWindow(), kCorpusWindowMessage);
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QVERIFY(copyFixture(temp.path(), QStringLiteral("timezone.ics")));

    CalendarService service({temp.path()});
    QVERIFY(service.lastError().isEmpty());
    QCOMPARE(service.eventCount(), 1);

    // The fixture says 2027-01-15 21:30 in New York; the event's own day is not
    // the local day, and the service groups by the local one (TZ=UTC in main).
    QVERIFY(service.eventsForDay(QStringLiteral("2027-01-15")).isEmpty());

    const QVariantList day = service.eventsForDay(QStringLiteral("2027-01-16"));
    QCOMPARE(titles(day), QStringList{QStringLiteral("Late call")});
    QCOMPARE(isoValue(day, 0, "dayIso"), QStringLiteral("2027-01-16"));

    const QDateTime expected =
        QDateTime(QDate(2027, 1, 15), QTime(21, 30), QTimeZone("America/New_York")).toLocalTime();
    const QDateTime start = QDateTime::fromString(isoValue(day, 0, "startIso"), Qt::ISODate);
    QVERIFY(start.isValid());
    QCOMPARE(start.toSecsSinceEpoch(), expected.toSecsSinceEpoch());
    QVERIFY(start.timeSpec() != Qt::LocalTime); // local time with its explicit offset
    QCOMPARE(parsedLocal(isoValue(day, 0, "startIso")).time(), QTime(2, 30));
}

void TestCalendar::malformedFixtureIsIsolated()
{
    QVERIFY2(corpusInsideWindow(), kCorpusWindowMessage);
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QVERIFY(copyFixture(temp.path(), QStringLiteral("weekly.ics")));
    QVERIFY(copyFixture(temp.path(), QStringLiteral("malformed.ics")));

    CalendarService service({temp.path()});
    QVERIFY(service.lastError().contains(QStringLiteral("malformed.ics")));
    QCOMPARE(service.eventCount(), 4); // the good file is untouched
    QCOMPARE(titles(service.eventsForDay(QStringLiteral("2027-01-04"))),
             QStringList{QStringLiteral("Weekly sync")});
}

void TestCalendar::corpusDirectoryMergesAndIsolates()
{
    QVERIFY2(corpusInsideWindow(), kCorpusWindowMessage);

    // Point the service at the committed corpus itself: the six good files merge
    // once each and the broken file is reported by name, never merged (R8).
    CalendarService service({QStringLiteral(MEEZ_FIXTURES_DIR)});
    QVERIFY(service.lastError().contains(QStringLiteral("malformed.ics")));
    QCOMPARE(service.eventCount(), 13); // 4 weekly + 3 exdate + 3 series + 3 single

    // All-day first, then timed, on the day the corpus overlaps.
    QCOMPARE(titles(service.eventsForDay(QStringLiteral("2027-01-11"))),
             (QStringList{QStringLiteral("Conference"), QStringLiteral("Weekly sync")}));
    QCOMPARE(titles(service.eventsForDay(QStringLiteral("2027-01-12"))),
             (QStringList{QStringLiteral("Conference"), QStringLiteral("Design review")}));
    QVERIFY(service.eventsForDay(QStringLiteral("2027-01-19")).isEmpty());
}

// ---- watcher and activation (R8) ----------------------------------------

void TestCalendar::watcherPicksUpAddedAndRemovedFile()
{
    QVERIFY2(corpusInsideWindow(), kCorpusWindowMessage);
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    // An empty configured directory: the watcher, not a new service, is what has
    // to notice the file (R8: "the live app picks up an added .ics").
    CalendarService service({temp.path()});
    QSignalSpy changed(&service, &CalendarService::eventsChanged);
    QVERIFY(changed.isValid());
    QCOMPARE(service.eventCount(), 0);
    QVERIFY(service.eventsForDay(QStringLiteral("2027-01-04")).isEmpty());

    QVERIFY(copyFixture(temp.path(), QStringLiteral("weekly.ics")));
    QTRY_VERIFY_WITH_TIMEOUT(!service.eventsForDay(QStringLiteral("2027-01-04")).isEmpty(), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(changed.count() > 0, 5000);
    QCOMPARE(service.eventCount(), 4);
    QCOMPARE(titles(service.eventsForDay(QStringLiteral("2027-01-04"))),
             QStringList{QStringLiteral("Weekly sync")});

    // Removing the file removes its events again.
    QVERIFY(QFile::remove(QDir(temp.path()).filePath(QStringLiteral("weekly.ics"))));
    QTRY_COMPARE_WITH_TIMEOUT(service.eventCount(), 0, 5000);
    QVERIFY(service.eventsForDay(QStringLiteral("2027-01-04")).isEmpty());
}

void TestCalendar::watcherWorksWhileInactive()
{
    QVERIFY2(corpusInsideWindow(), kCorpusWindowMessage);
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    CalendarService service({temp.path()});
    QTimer *fallback = fallbackTimer(service);
    QVERIFY(fallback);

    // Hidden: the fallback timer stops, the file watch does not (R8).
    service.setActive(false);
    QVERIFY(!fallback->isActive());

    QVERIFY(copyFixture(temp.path(), QStringLiteral("exdate.ics")));
    QTRY_COMPARE_WITH_TIMEOUT(service.eventCount(), 3, 5000);
    QCOMPARE(titles(service.eventsForDay(QStringLiteral("2027-01-05"))),
             QStringList{QStringLiteral("Design review")});

    // A watcher reload never restarts the timer of a hidden board.
    QVERIFY(!fallback->isActive());

    service.setActive(true);
    QVERIFY(fallback->isActive());
}

void TestCalendar::activationStopsTimerAndCatchesUp()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    CalendarService service({temp.path()});
    QSignalSpy changed(&service, &CalendarService::eventsChanged);

    // One timer, the five-minute fallback, running while the board is visible.
    QTimer *fallback = fallbackTimer(service);
    QVERIFY(fallback);
    QCOMPARE(fallback->interval(), 5 * 60 * 1000);
    QVERIFY(fallback->isActive());

    service.setActive(false);
    QVERIFY(!fallback->isActive());
    QCOMPARE(changed.count(), 0); // hiding reloads nothing

    // Showing again catches up with one reload and restarts the timer.
    service.setActive(true);
    QVERIFY(fallback->isActive());
    QCOMPARE(changed.count(), 1);

    // Already visible: no second reload (F1's repeated-active rule).
    service.setActive(true);
    QCOMPARE(changed.count(), 1);
}

void TestCalendar::restoringAConfiguredFilePathIsNoticed()
{
    QVERIFY2(corpusInsideWindow(), kCorpusWindowMessage);
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QString configured = QDir(temp.path()).filePath(QStringLiteral("work.ics"));
    QVERIFY(QFile::copy(fixturePath(QStringLiteral("weekly.ics")), configured));

    // The single configured path is a file, not a directory.
    CalendarService service({configured});
    QCOMPARE(service.eventCount(), 4);
    QVERIFY(service.lastError().isEmpty());

    // A deleted configured file empties the calendar and is reported (R9's error
    // state), not silently ignored.
    QVERIFY(QFile::remove(configured));
    QTRY_COMPARE_WITH_TIMEOUT(service.eventCount(), 0, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(service.lastError().contains(QStringLiteral("work.ics")), 5000);

    // Restoring it brings the events back without a new service: the parent of a
    // configured file stays watched while the file itself is missing.
    QVERIFY(QFile::copy(fixturePath(QStringLiteral("weekly.ics")), configured));
    QTRY_COMPARE_WITH_TIMEOUT(service.eventCount(), 4, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(service.lastError().isEmpty(), 5000);
}

// ---- R11 ----------------------------------------------------------------

void TestCalendar::perfBudget()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QVERIFY(writeLargeCalendar(temp.path(), 2000));

    const QString todayIso = QDate::currentDate().toString(Qt::ISODate);
    QList<qint64> samples;
    bool sane = true;

    // R11 measures the whole path: parse the 2,000 events, then one month view
    // and one 7-day agenda on the result.
    auto measureOnce = [&]() -> qint64 {
        QElapsedTimer timer;
        timer.start();
        CalendarService service({temp.path()});
        const QVariantMap view =
            service.monthView(todayIso, QStringLiteral("gregorian"), 1, todayIso);
        const QVariantList groups = service.agenda(todayIso, 7);
        const qint64 elapsed = timer.elapsed();

        sane = sane && service.eventCount() == 2000
               && view.value(QStringLiteral("cells")).toList().size() == 42
               && groups.size() == 7;
        return elapsed;
    };

    QBENCHMARK {
        // Three timed runs per benchmark iteration: the reported figure is a
        // median, not one sample, and the whole test stays under a second.
        QList<qint64> runs;
        for (int run = 0; run < 3; ++run)
            runs.append(measureOnce());
        samples += runs;

        QList<qint64> sortedRuns = runs;
        std::sort(sortedRuns.begin(), sortedRuns.end());
        QTest::setBenchmarkResult(sortedRuns.at(sortedRuns.size() / 2),
                                  QTest::WalltimeMilliseconds);
    }

    QVERIFY(sane);
    QVERIFY(!samples.isEmpty());

    QList<qint64> sorted = samples;
    std::sort(sorted.begin(), sorted.end());
    const qint64 median = sorted.at(sorted.size() / 2);
    qInfo("perfBudget: median %lld ms over %d runs (parse + month view + 7-day agenda)",
          median, int(sorted.size()));
    QVERIFY2(median < 250,
             qPrintable(QStringLiteral("median %1 ms exceeds R11's 250 ms budget").arg(median)));
}

int main(int argc, char *argv[])
{
    // Local is UTC so the zone assertions cannot depend on the machine running
    // the test; a New York 21:00 event is then the next local day, always.
    qputenv("TZ", "UTC");
    tzset();

    QTemporaryDir sandbox;
    if (!sandbox.isValid())
        return 1;

    qputenv("XDG_CONFIG_HOME", sandbox.filePath(QStringLiteral("config")).toUtf8());
    qputenv("XDG_DATA_HOME", sandbox.filePath(QStringLiteral("data")).toUtf8());
    qputenv("XDG_CACHE_HOME", sandbox.filePath(QStringLiteral("cache")).toUtf8());

    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("meez"));
    QGuiApplication::setApplicationVersion(QStringLiteral("calendar-test"));

    TestCalendar test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_calendar.moc"
