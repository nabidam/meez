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
    void monthViewPinsGregorianFebruary();
    void monthViewPinsJalaliEsfand();
    void monthNavigationChainsAcrossYearBoundaries();
    void monthViewCountsEventsPerLocalDay();
    void monthViewExpandsFarMonthOnDemand();
    void monthViewExpandsBoundaryGridMonth();
    void monthViewExpansionCachesUntilReload();
    void monthViewOutsideRangeOnlyWhenUnreadable();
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

    // R9: parse 2,000 events, build one month view and one 7-day agenda.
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
// R9 budgets for. The generated file is a scratch input, not a corpus fixture.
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

// ---- month grid helpers --------------------------------------------------

QVariantList cellsOf(const QVariantMap &view)
{
    return view.value(QStringLiteral("cells")).toList();
}

QVariantMap cellAt(const QVariantMap &view, int index)
{
    return cellsOf(view).value(index).toMap();
}

QString cellIso(const QVariantMap &view, int index)
{
    return cellAt(view, index).value(QStringLiteral("iso")).toString();
}

// The ISO strings of the days the view calls in-month, in date order. Its size is
// the month's length: the service, not the test, owns that number.
QStringList inMonthDays(const QVariantMap &view)
{
    QStringList days;
    for (const QVariant &value : cellsOf(view)) {
        const QVariantMap cell = value.toMap();
        if (cell.value(QStringLiteral("inMonth")).toBool())
            days.append(cell.value(QStringLiteral("iso")).toString());
    }
    return days;
}

int inMonthCount(const QVariantMap &view)
{
    return inMonthDays(view).size();
}

// The index of the single cell the view marks today, or -1. -2 means two cells
// claimed "today", which is a bug, never a valid answer.
int todayIndex(const QVariantMap &view)
{
    int found = -1;
    const QVariantList cells = cellsOf(view);
    for (int index = 0; index < cells.size(); ++index) {
        if (!cells.at(index).toMap().value(QStringLiteral("isToday")).toBool())
            continue;
        if (found >= 0)
            return -2;
        found = index;
    }
    return found;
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

void TestCalendar::monthViewPinsGregorianFebruary()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    // No events: the shape of the grid is what this test is about.
    CalendarService service({temp.path()});

    // February 2027 has 28 days and its 1st is a Monday. A Monday week start puts
    // February 1 in the first cell and March 1 in cell 28 (R10).
    const QVariantMap monday = service.monthView(QStringLiteral("2027-02-15"),
                                                 QStringLiteral("gregorian"), 1,
                                                 QStringLiteral("2027-02-10"));
    QCOMPARE(monday.value(QStringLiteral("system")).toString(),
             QStringLiteral("gregorian"));
    QCOMPARE(monday.value(QStringLiteral("year")).toInt(), 2027);
    QCOMPARE(monday.value(QStringLiteral("month")).toInt(), 2);
    // The anchor is echoed, not moved to the 1st: the card keeps its selected day.
    QCOMPARE(monday.value(QStringLiteral("anchorIso")).toString(),
             QStringLiteral("2027-02-15"));

    QCOMPARE(cellsOf(monday).size(), 42);
    QCOMPARE(cellIso(monday, 0), QStringLiteral("2027-02-01"));
    QCOMPARE(cellAt(monday, 0).value(QStringLiteral("day")).toInt(), 1);
    QVERIFY(cellAt(monday, 0).value(QStringLiteral("inMonth")).toBool());
    QCOMPARE(cellIso(monday, 41), QStringLiteral("2027-03-14"));

    QCOMPARE(inMonthCount(monday), 28);
    QCOMPARE(inMonthDays(monday).first(), QStringLiteral("2027-02-01"));
    QCOMPARE(inMonthDays(monday).last(), QStringLiteral("2027-02-28"));
    QCOMPARE(cellIso(monday, 28), QStringLiteral("2027-03-01"));
    QVERIFY(!cellAt(monday, 28).value(QStringLiteral("inMonth")).toBool());

    // "Today" is the caller's date, marked once, and never invented by the service.
    QCOMPARE(todayIndex(monday), 9);
    QCOMPARE(cellIso(monday, 9), QStringLiteral("2027-02-10"));

    QCOMPARE(monday.value(QStringLiteral("prevAnchorIso")).toString(),
             QStringLiteral("2027-01-31"));
    QCOMPARE(monday.value(QStringLiteral("nextAnchorIso")).toString(),
             QStringLiteral("2027-03-01"));

    // Sunday weeks (Qt day number 7) lead with January 31; the month does not move.
    const QVariantMap sunday = service.monthView(QStringLiteral("2027-02-15"),
                                                 QStringLiteral("gregorian"), 7,
                                                 QStringLiteral("2027-02-10"));
    QCOMPARE(cellsOf(sunday).size(), 42);
    QCOMPARE(cellIso(sunday, 0), QStringLiteral("2027-01-31"));
    QVERIFY(!cellAt(sunday, 0).value(QStringLiteral("inMonth")).toBool());
    QCOMPARE(cellIso(sunday, 1), QStringLiteral("2027-02-01"));
    QCOMPARE(inMonthCount(sunday), 28);
    QCOMPARE(sunday.value(QStringLiteral("prevAnchorIso")).toString(),
             QStringLiteral("2027-01-31"));

    // A week start outside Monday…Sunday falls back to Monday, and an invalid
    // anchor is empty: the service never substitutes today.
    QCOMPARE(service.monthView(QStringLiteral("2027-02-15"), QStringLiteral("gregorian"), 0,
                               QStringLiteral("2027-02-10")),
             monday);
    QVERIFY(service.monthView(QStringLiteral("not-a-date"), QStringLiteral("gregorian"), 1,
                              QStringLiteral("2027-02-10")).isEmpty());
    // An unknown system resolves to Gregorian rather than inventing a third grid.
    QCOMPARE(service.monthView(QStringLiteral("2027-02-15"), QStringLiteral("hijri"), 1,
                               QStringLiteral("2027-02-10")),
             monday);
}

void TestCalendar::monthViewPinsJalaliEsfand()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    CalendarService service({temp.path()});

    // 2026-02-20 is 1404-12-01 (R4). Esfand 1404 has 29 days: 1403 is leap, so
    // 1404-12-30 does not exist. Saturday weeks (Qt day number 6) put six Bahman
    // days in front of the 1st.
    const QVariantMap view = service.monthView(QStringLiteral("2026-02-20"),
                                               QStringLiteral("jalali"), 6,
                                               QStringLiteral("2026-02-20"));
    QCOMPARE(view.value(QStringLiteral("system")).toString(), QStringLiteral("jalali"));
    QCOMPARE(view.value(QStringLiteral("year")).toInt(), 1404);
    QCOMPARE(view.value(QStringLiteral("month")).toInt(), 12);
    QCOMPARE(cellsOf(view).size(), 42);

    QCOMPARE(cellIso(view, 0), QStringLiteral("2026-02-14"));
    QCOMPARE(cellAt(view, 0).value(QStringLiteral("day")).toInt(), 25);
    QVERIFY(!cellAt(view, 0).value(QStringLiteral("inMonth")).toBool());
    QCOMPARE(cellIso(view, 6), QStringLiteral("2026-02-20"));
    QCOMPARE(cellAt(view, 6).value(QStringLiteral("day")).toInt(), 1);
    QVERIFY(cellAt(view, 6).value(QStringLiteral("inMonth")).toBool());

    QCOMPARE(inMonthCount(view), 29);
    QStringList expectedDays;
    for (int day = 1; day <= 29; ++day)
        expectedDays.append(QString::number(day));
    QStringList renderedDays;
    for (const QVariant &value : cellsOf(view)) {
        const QVariantMap cell = value.toMap();
        if (cell.value(QStringLiteral("inMonth")).toBool())
            renderedDays.append(QString::number(cell.value(QStringLiteral("day")).toInt()));
    }
    QCOMPARE(renderedDays, expectedDays); // no 30th, in order

    QCOMPARE(cellIso(view, 34), QStringLiteral("2026-03-20")); // 1404-12-29
    QCOMPARE(cellIso(view, 35), QStringLiteral("2026-03-21")); // 1405-01-01
    QVERIFY(!cellAt(view, 35).value(QStringLiteral("inMonth")).toBool());

    QCOMPARE(todayIndex(view), 6);
    QCOMPARE(view.value(QStringLiteral("prevAnchorIso")).toString(),
             QStringLiteral("2026-02-19"));
    QCOMPARE(view.value(QStringLiteral("nextAnchorIso")).toString(),
             QStringLiteral("2026-03-21"));

    // The other leap rule the plan pins: 1405 Esfand also ends on the 29th, so a
    // "30" can never appear in a Jalali Esfand grid.
    const QVariantMap next = service.monthView(QStringLiteral("2027-02-20"),
                                               QStringLiteral("jalali"), 6,
                                               QStringLiteral("2023-01-01"));
    QCOMPARE(next.value(QStringLiteral("year")).toInt(), 1405);
    QCOMPARE(next.value(QStringLiteral("month")).toInt(), 12);
    QCOMPARE(inMonthCount(next), 29);
    QCOMPARE(inMonthDays(next).last(), QStringLiteral("2027-03-20"));
    QCOMPARE(next.value(QStringLiteral("nextAnchorIso")).toString(),
             QStringLiteral("2027-03-21"));
    QCOMPARE(todayIndex(next), -1); // 2023 is outside this grid
}

void TestCalendar::monthNavigationChainsAcrossYearBoundaries()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    CalendarService service({temp.path()});
    const QString system = QStringLiteral("gregorian");
    const QString todayIso = QStringLiteral("2026-12-15");

    // Gregorian: December 2026 -> January 2027 -> back. The card navigates with
    // prevAnchorIso/nextAnchorIso only, so the chain is the contract.
    const QVariantMap december =
        service.monthView(QStringLiteral("2026-12-15"), system, 1, todayIso);
    QCOMPARE(december.value(QStringLiteral("year")).toInt(), 2026);
    QCOMPARE(december.value(QStringLiteral("month")).toInt(), 12);
    QCOMPARE(inMonthCount(december), 31);
    QCOMPARE(december.value(QStringLiteral("prevAnchorIso")).toString(),
             QStringLiteral("2026-11-30"));
    QCOMPARE(december.value(QStringLiteral("nextAnchorIso")).toString(),
             QStringLiteral("2027-01-01"));

    const QVariantMap january = service.monthView(
        december.value(QStringLiteral("nextAnchorIso")).toString(), system, 1, todayIso);
    QCOMPARE(january.value(QStringLiteral("year")).toInt(), 2027);
    QCOMPARE(january.value(QStringLiteral("month")).toInt(), 1);
    QCOMPARE(cellsOf(january).size(), 42);
    // 2027-01-01 is a Friday, so Monday weeks begin on 2026-12-28.
    QCOMPARE(cellIso(january, 0), QStringLiteral("2026-12-28"));
    QCOMPARE(cellIso(january, 4), QStringLiteral("2027-01-01"));
    QVERIFY(cellAt(january, 4).value(QStringLiteral("inMonth")).toBool());
    QCOMPARE(inMonthCount(january), 31);
    QCOMPARE(january.value(QStringLiteral("prevAnchorIso")).toString(),
             QStringLiteral("2026-12-31"));
    QCOMPARE(january.value(QStringLiteral("nextAnchorIso")).toString(),
             QStringLiteral("2027-02-01"));

    // Stepping back lands on December, not on the 30th or 1st: no day is skipped.
    const QVariantMap back = service.monthView(
        january.value(QStringLiteral("prevAnchorIso")).toString(), system, 1, todayIso);
    QCOMPARE(back.value(QStringLiteral("month")).toInt(), 12);
    QCOMPARE(back.value(QStringLiteral("year")).toInt(), 2026);
    QCOMPARE(inMonthCount(back), 31);

    // Jalali: Esfand 1404 -> Farvardin 1405 (Nowruz, 2026-03-21) and back.
    const QString jalali = QStringLiteral("jalali");
    const QVariantMap esfand =
        service.monthView(QStringLiteral("2026-02-20"), jalali, 6, QStringLiteral("2026-02-20"));
    QCOMPARE(esfand.value(QStringLiteral("year")).toInt(), 1404);
    QCOMPARE(esfand.value(QStringLiteral("month")).toInt(), 12);
    QCOMPARE(esfand.value(QStringLiteral("nextAnchorIso")).toString(),
             QStringLiteral("2026-03-21"));

    const QVariantMap farvardin = service.monthView(
        esfand.value(QStringLiteral("nextAnchorIso")).toString(), jalali, 6,
        QStringLiteral("2026-02-20"));
    QCOMPARE(farvardin.value(QStringLiteral("year")).toInt(), 1405);
    QCOMPARE(farvardin.value(QStringLiteral("month")).toInt(), 1);
    QCOMPARE(cellsOf(farvardin).size(), 42);
    // 1405-01-01 is a Saturday, so the Saturday week starts on the 1st.
    QCOMPARE(cellIso(farvardin, 0), QStringLiteral("2026-03-21"));
    QCOMPARE(cellAt(farvardin, 0).value(QStringLiteral("day")).toInt(), 1);
    QVERIFY(cellAt(farvardin, 0).value(QStringLiteral("inMonth")).toBool());
    QCOMPARE(inMonthCount(farvardin), 31);
    QCOMPARE(farvardin.value(QStringLiteral("prevAnchorIso")).toString(),
             QStringLiteral("2026-03-20"));
    QCOMPARE(farvardin.value(QStringLiteral("nextAnchorIso")).toString(),
             QStringLiteral("2026-04-21"));

    const QVariantMap esfandAgain = service.monthView(
        farvardin.value(QStringLiteral("prevAnchorIso")).toString(), jalali, 6,
        QStringLiteral("2026-02-20"));
    QCOMPARE(esfandAgain.value(QStringLiteral("year")).toInt(), 1404);
    QCOMPARE(esfandAgain.value(QStringLiteral("month")).toInt(), 12);
    QCOMPARE(inMonthCount(esfandAgain), 29);
}

void TestCalendar::monthViewExpandsFarMonthOnDemand()
{
    // R9: a scratch event three years out (never a committed date-pinned fixture)
    // must appear when the card navigates there, and the current month must be
    // unchanged on the way back.
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate today = QDate::currentDate();
    const QDate far = today.addYears(3);
    QVERIFY(far > today.addDays(730)); // fully beyond the materialized window
    const QString farTitle = QStringLiteral("Far-future planning");
    QVERIFY(!writeCalendar(
                 temp.path(), QStringLiteral("far.ics"),
                 eventBlock(QStringLiteral("far-uid"),
                            QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(far, QTime(9, 0))),
                            QStringLiteral("DTEND:%1\r\n").arg(stampUtc(far, QTime(10, 0))),
                            farTitle)).isEmpty());

    CalendarService service({temp.path()});
    QVERIFY(service.lastError().isEmpty());
    QCOMPARE(service.eventCount(), 0); // nothing in the base window yet

    const QString todayIso = today.toString(Qt::ISODate);
    const QVariantMap current =
        service.monthView(todayIso, QStringLiteral("gregorian"), 1, todayIso);
    QCOMPARE(current.value(QStringLiteral("outsideRange")).toBool(), false);
    QCOMPARE(current.value(QStringLiteral("rangeStartIso")).toString(),
             today.addDays(-365).toString(Qt::ISODate));
    QCOMPARE(current.value(QStringLiteral("rangeEndIso")).toString(),
             today.addDays(730).toString(Qt::ISODate));

    const auto countOn = [](const QVariantMap &view, const QDate &date) {
        for (const QVariant &value : cellsOf(view)) {
            const QVariantMap cell = value.toMap();
            if (cell.value(QStringLiteral("iso")).toString() == date.toString(Qt::ISODate))
                return cell.value(QStringLiteral("eventCount")).toInt();
        }
        return -1;
    };

    // Navigate to the far month: real cells, the event marker, and no range flag.
    const QVariantMap farView = service.monthView(
        far.toString(Qt::ISODate), QStringLiteral("gregorian"), 1, todayIso);
    QCOMPARE(farView.value(QStringLiteral("year")).toInt(), far.year());
    QCOMPARE(farView.value(QStringLiteral("month")).toInt(), far.month());
    QCOMPARE(farView.value(QStringLiteral("outsideRange")).toBool(), false);
    QCOMPARE(cellsOf(farView).size(), 42);
    QCOMPARE(inMonthCount(farView), far.daysInMonth());
    QCOMPARE(countOn(farView, far), 1);
    QCOMPARE(titles(service.eventsForDay(far.toString(Qt::ISODate))),
             QStringList{farTitle});
    QCOMPARE(service.eventCount(), 1); // the expanded occurrence joined the cache

    // Back to today: the same view as before the expansion, with no far marker.
    const QVariantMap back =
        service.monthView(todayIso, QStringLiteral("gregorian"), 1, todayIso);
    QCOMPARE(back, current);
    QCOMPARE(countOn(back, far), -1);
}

void TestCalendar::monthViewExpandsBoundaryGridMonth()
{
    // R9: expansion is decided by the months the 42-cell grid covers, not by the
    // requested month alone. The month holding the window's last day straddles the
    // edge: its grid reaches past today+730, and those cells used to render 0
    // events with outsideRange false. Both the month and the event are derived from
    // today, so no committed fixture pins a date the moving window can outrun.
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate today = QDate::currentDate();
    const QDate windowEnd = today.addDays(730);
    const QDate boundaryAnchor(windowEnd.year(), windowEnd.month(), 1);

    // Monday week start, the same grid the service builds: the first cell past the
    // window edge is an out-of-window grid day of a month that is only partly
    // inside the window.
    const int offset = (boundaryAnchor.dayOfWeek() - 1 + 7) % 7;
    const QDate gridStart = boundaryAnchor.addDays(-offset);
    QDate boundaryDay;
    for (int index = 0; index < 42; ++index) {
        const QDate date = gridStart.addDays(index);
        if (date > windowEnd) {
            boundaryDay = date;
            break;
        }
    }
    QVERIFY(boundaryDay.isValid());
    QVERIFY(boundaryDay <= gridStart.addDays(41));
    QVERIFY(boundaryAnchor <= windowEnd); // the requested month is not wholly outside

    const QString firstTitle = QStringLiteral("Boundary grid event");
    const QString rewrittenTitle = QStringLiteral("Boundary grid rewritten");
    const auto writeBoundary = [&temp, boundaryDay](const QString &title) {
        return writeCalendar(
            temp.path(), QStringLiteral("boundary.ics"),
            eventBlock(QStringLiteral("boundary-uid"),
                       QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(boundaryDay, QTime(9, 0))),
                       QStringLiteral("DTEND:%1\r\n").arg(stampUtc(boundaryDay, QTime(10, 0))),
                       title));
    };
    QVERIFY(!writeBoundary(firstTitle).isEmpty());

    CalendarService service({temp.path()});
    QVERIFY(service.lastError().isEmpty());
    QCOMPARE(service.eventCount(), 0); // the materialized window does not reach it

    const QString todayIso = today.toString(Qt::ISODate);
    const QString boundaryIso = boundaryAnchor.toString(Qt::ISODate);
    const int baseRevision = service.revision();
    const auto countOn = [](const QVariantMap &view, const QDate &date) {
        for (const QVariant &value : cellsOf(view)) {
            const QVariantMap cell = value.toMap();
            if (cell.value(QStringLiteral("iso")).toString() == date.toString(Qt::ISODate))
                return cell.value(QStringLiteral("eventCount")).toInt();
        }
        return -1;
    };

    // The first view of the boundary month already marks the edge day: waiting for
    // the next month to expand would be the bug.
    const QVariantMap firstView =
        service.monthView(boundaryIso, QStringLiteral("gregorian"), 1, todayIso);
    QCOMPARE(firstView.value(QStringLiteral("month")).toInt(), boundaryAnchor.month());
    QCOMPARE(firstView.value(QStringLiteral("outsideRange")).toBool(), false);
    QCOMPARE(cellsOf(firstView).size(), 42);
    QCOMPARE(countOn(firstView, boundaryDay), 1);
    QCOMPARE(titles(service.eventsForDay(boundaryDay.toString(Qt::ISODate))),
             QStringList{firstTitle});
    QCOMPARE(service.eventCount(), 1); // one occurrence, deduplicated across months

    // A second identical view answers from the cached expansion: the rewrite with
    // no event loop in between is invisible, so no parse ran for the second view.
    QVERIFY(!writeBoundary(rewrittenTitle).isEmpty());
    const QVariantMap secondView =
        service.monthView(boundaryIso, QStringLiteral("gregorian"), 1, todayIso);
    QCOMPARE(countOn(secondView, boundaryDay), 1);
    QCOMPARE(titles(service.eventsForDay(boundaryDay.toString(Qt::ISODate))),
             QStringList{firstTitle});
    QCOMPARE(service.revision(), baseRevision); // asking for a month is not a reload
}

void TestCalendar::monthViewExpansionCachesUntilReload()
{
    // R9: one bounded expansion per requested month, invalidated by the existing
    // watcher/revision path. A rewrite with no event loop between views proves the
    // second view did not re-parse; the watcher then makes it re-read.
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate today = QDate::currentDate();
    const QDate far = today.addYears(3);
    const QString firstTitle = QStringLiteral("Far original");
    const QString rewrittenTitle = QStringLiteral("Far rewritten");

    const auto writeFar = [&temp, far](const QString &title) {
        return writeCalendar(
            temp.path(), QStringLiteral("far.ics"),
            eventBlock(QStringLiteral("far-uid"),
                       QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(far, QTime(9, 0))),
                       QStringLiteral("DTEND:%1\r\n").arg(stampUtc(far, QTime(10, 0))),
                       title));
    };
    QVERIFY(!writeFar(firstTitle).isEmpty());

    CalendarService service({temp.path()});
    const QString todayIso = today.toString(Qt::ISODate);
    const int baseRevision = service.revision();

    const QVariantMap first = service.monthView(
        far.toString(Qt::ISODate), QStringLiteral("gregorian"), 1, todayIso);
    QCOMPARE(titles(service.eventsForDay(far.toString(Qt::ISODate))),
             QStringList{firstTitle});
    const auto farMarker = [far](const QVariantMap &view) {
        for (const QVariant &value : cellsOf(view)) {
            const QVariantMap cell = value.toMap();
            if (cell.value(QStringLiteral("iso")).toString() == far.toString(Qt::ISODate))
                return cell.value(QStringLiteral("eventCount")).toInt();
        }
        return -1;
    };
    QCOMPARE(farMarker(first), 1);

    // Same file, different event, no event loop in between: the cached month
    // answers with the first expansion, so no parse ran for the second view.
    QVERIFY(!writeFar(rewrittenTitle).isEmpty());
    const QVariantMap cached = service.monthView(
        far.toString(Qt::ISODate), QStringLiteral("gregorian"), 1, todayIso);
    QCOMPARE(titles(service.eventsForDay(far.toString(Qt::ISODate))),
             QStringList{firstTitle});
    QCOMPARE(farMarker(cached), 1);
    QCOMPARE(service.revision(), baseRevision); // asking for a month is not a reload

    // The watcher reloads, clears the expanded month, and the next view re-reads.
    QTRY_VERIFY_WITH_TIMEOUT(service.revision() > baseRevision, 5000);
    const QVariantMap reloaded = service.monthView(
        far.toString(Qt::ISODate), QStringLiteral("gregorian"), 1, todayIso);
    QCOMPARE(reloaded.value(QStringLiteral("outsideRange")).toBool(), false);
    QCOMPARE(titles(service.eventsForDay(far.toString(Qt::ISODate))),
             QStringList{rewrittenTitle});
    QCOMPARE(farMarker(reloaded), 1);
}

void TestCalendar::monthViewOutsideRangeOnlyWhenUnreadable()
{
    // R9: outsideRange no longer means "beyond the window"; it is true only when
    // the expansion's files could not be read. An empty calendar still expands to
    // a real, empty month.
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate today = QDate::currentDate();
    const QString todayIso = today.toString(Qt::ISODate);

    const auto viewFar = [&todayIso](CalendarService &service, const QDate &date) {
        return service.monthView(date.toString(Qt::ISODate), QStringLiteral("gregorian"), 1,
                                 todayIso);
    };

    // A readable, empty directory: the far month is genuinely empty, not unseen.
    CalendarService empty({temp.path()});
    for (const QDate date : {today.addYears(3), today.addYears(-3)}) {
        const QVariantMap view = viewFar(empty, date);
        QCOMPARE(view.value(QStringLiteral("outsideRange")).toBool(), false);
        QCOMPARE(cellsOf(view).size(), 42);
        QCOMPARE(view.value(QStringLiteral("year")).toInt(), date.year());
        QCOMPARE(view.value(QStringLiteral("month")).toInt(), date.month());
    }

    // A file that cannot be parsed: the expansion has nothing to read.
    QTemporaryDir broken;
    QVERIFY(broken.isValid());
    QFile file(QDir(broken.path()).filePath(QStringLiteral("broken.ics")));
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write("BEGIN:VCALENDAR\r\nVERSION:2.0\r\nBEGIN:VEVENT\r\n"
               "UID:broken-uid\r\nSUMMARY:Unterminated\r\n");
    file.close();

    CalendarService unreadable({broken.path()});
    QVERIFY(unreadable.lastError().contains(QStringLiteral("broken.ics")));
    const QVariantMap far = viewFar(unreadable, today.addYears(3));
    QCOMPARE(far.value(QStringLiteral("outsideRange")).toBool(), true);
    QCOMPARE(cellsOf(far).size(), 42);
    QVERIFY(unreadable.lastError().contains(QStringLiteral("broken.ics")));
}

void TestCalendar::monthViewCountsEventsPerLocalDay()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());

    const QDate base = baseDay();
    QString events;
    events += eventBlock(QStringLiteral("count-all-day"),
                         QStringLiteral("DTSTART;VALUE=DATE:%1\r\n").arg(stampDate(base)),
                         QStringLiteral("DTEND;VALUE=DATE:%1\r\n")
                             .arg(stampDate(base.addDays(1))),
                         QStringLiteral("All day"));
    events += eventBlock(QStringLiteral("count-timed"),
                         QStringLiteral("DTSTART:%1\r\n").arg(stampUtc(base, QTime(9, 0))),
                         QStringLiteral("DTEND:%1\r\n").arg(stampUtc(base, QTime(10, 0))),
                         QStringLiteral("Timed"));
    events += eventBlock(QStringLiteral("count-next-day"),
                         QStringLiteral("DTSTART:%1\r\n")
                             .arg(stampUtc(base.addDays(1), QTime(9, 0))),
                         QStringLiteral("DTEND:%1\r\n")
                             .arg(stampUtc(base.addDays(1), QTime(10, 0))),
                         QStringLiteral("Next day"));
    QVERIFY(!writeCalendar(temp.path(), QStringLiteral("count.ics"), events).isEmpty());

    CalendarService service({temp.path()});
    const QVariantMap view =
        service.monthView(base.toString(Qt::ISODate), QStringLiteral("gregorian"), 1,
                          base.addDays(1).toString(Qt::ISODate));
    QCOMPARE(cellsOf(view).size(), 42);

    const auto countOn = [&view](const QDate &date) {
        for (const QVariant &value : cellsOf(view)) {
            const QVariantMap cell = value.toMap();
            if (cell.value(QStringLiteral("iso")).toString() == date.toString(Qt::ISODate))
                return cell.value(QStringLiteral("eventCount")).toInt();
        }
        return -1;
    };

    QCOMPARE(countOn(base), 2);
    QCOMPARE(countOn(base.addDays(1)), 1);
    QCOMPARE(countOn(base.addDays(2)), 0);

    // Every event is counted once across the grid, including the out-of-month
    // cells: the card's dots and the agenda agree.
    int total = 0;
    int markedDays = 0;
    for (const QVariant &value : cellsOf(view)) {
        const int count = value.toMap().value(QStringLiteral("eventCount")).toInt();
        total += count;
        if (count > 0)
            ++markedDays;
    }
    QCOMPARE(total, 3);
    QCOMPARE(markedDays, 2);
    const int marked = todayIndex(view);
    QVERIFY(marked >= 0);
    QCOMPARE(cellIso(view, marked), base.addDays(1).toString(Qt::ISODate));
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

// ---- R9 (perfBudget) ----------------------------------------------------

void TestCalendar::perfBudget()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QVERIFY(writeLargeCalendar(temp.path(), 2000));

    const QString todayIso = QDate::currentDate().toString(Qt::ISODate);
    const QString farIso = QDate::currentDate().addYears(3).toString(Qt::ISODate);
    QList<qint64> samples;
    bool sane = true;

    // R9 measures the whole path: parse the 2,000 events, one month view, a
    // far month that must be expanded on demand, and one 7-day agenda.
    auto measureOnce = [&]() -> qint64 {
        QElapsedTimer timer;
        timer.start();
        CalendarService service({temp.path()});
        const QVariantMap view =
            service.monthView(todayIso, QStringLiteral("gregorian"), 1, todayIso);
        const QVariantMap far =
            service.monthView(farIso, QStringLiteral("gregorian"), 1, todayIso);
        const QVariantList groups = service.agenda(todayIso, 7);
        const qint64 elapsed = timer.elapsed();

        sane = sane && service.eventCount() == 2000
               && view.value(QStringLiteral("cells")).toList().size() == 42
               && far.value(QStringLiteral("cells")).toList().size() == 42
               && far.value(QStringLiteral("outsideRange")).toBool() == false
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
    qInfo("perfBudget: median %lld ms over %d runs (parse + month views incl. expansion + agenda)",
          median, int(sorted.size()));
    QVERIFY2(median < 250,
             qPrintable(QStringLiteral("median %1 ms exceeds R9's 250 ms budget").arg(median)));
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
