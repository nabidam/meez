#include "services/CalendarService.h"

#include <KCalendarCore/Calendar>
#include <KCalendarCore/Event>
#include <KCalendarCore/ICalFormat>
#include <KCalendarCore/MemoryCalendar>
#include <KCalendarCore/OccurrenceIterator>

#include <QCalendar>
#include <QDir>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QSet>
#include <QStandardPaths>
#include <QTime>
#include <QTimer>
#include <QTimeZone>

#include <algorithm>

namespace {

// The cached window. A year back covers a late event still shown on a day view;
// two years forward covers month navigation without expanding a decade of a daily
// recurrence (R11's budget).
constexpr int kPastDays = 365;
constexpr int kFutureDays = 730;
constexpr int kMinAgendaDays = 1;
constexpr int kMaxAgendaDays = 14;
constexpr int kRefreshIntervalMs = 5 * 60 * 1000;

QString defaultCalendarDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
           + QStringLiteral("/calendar");
}

QString localIso(const QDateTime &dateTime)
{
    if (!dateTime.isValid())
        return {};
    // Local wall-clock time with its explicit offset, so a card never has to
    // guess which zone a stored occurrence belongs to. The instant is converted
    // first: an event in another zone must not be printed in that zone's time.
    const QDateTime local = dateTime.toLocalTime();
    return local.toOffsetFromUtc(local.offsetFromUtc()).toString(Qt::ISODate);
}

// Local wall clock for a timed occurrence. All-day values are date-only and are
// never converted, so they cannot drift across midnight.
QDateTime localDateTime(const QDateTime &dateTime)
{
    if (!dateTime.isValid())
        return dateTime;
    return dateTime.toLocalTime();
}

QString isoDay(const QDateTime &dateTime)
{
    return dateTime.isValid() ? dateTime.date().toString(Qt::ISODate) : QString();
}

} // namespace

CalendarService::CalendarService(const QStringList &paths, QObject *parent)
    : QObject(parent)
    , m_paths(paths)
    , m_watcher(new QFileSystemWatcher(this))
    , m_timer(new QTimer(this))
{
    m_timer->setInterval(kRefreshIntervalMs);
    m_timer->setTimerType(Qt::CoarseTimer);
    connect(m_timer, &QTimer::timeout, this, &CalendarService::refresh);

    connect(m_watcher, &QFileSystemWatcher::directoryChanged, this,
            [this] { refresh(); });
    connect(m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { refresh(); });

    m_timer->start();
    load();
}

void CalendarService::refresh()
{
    load();
}

void CalendarService::setActive(bool active)
{
    // main.cpp calls this on every focus change; only a transition refreshes, so
    // a window focus does not reload every calendar file.
    if (active == m_active)
        return;
    m_active = active;

    if (active) {
        // A hidden board can miss watcher updates; catch up when it is shown.
        refresh();
        m_timer->start();
    } else {
        m_timer->stop();
    }
}

void CalendarService::report(const QStringList &errors)
{
    const QString message = errors.join(QStringLiteral("; "));
    if (message == m_lastError)
        return;
    m_lastError = message;
    emit errorChanged();
}

void CalendarService::rebuildWatches()
{
    const QStringList watched = m_watcher->directories() + m_watcher->files();
    if (!watched.isEmpty())
        m_watcher->removePaths(watched);

    for (const QString &path : m_paths) {
        if (!QDir::isAbsolutePath(path))
            continue;
        const QFileInfo info(path);
        if (info.isDir()) {
            m_watcher->addPath(path);
            // A directory watch reports added and removed children, not a child
            // rewritten in place. Watch each .ics too, so editing one invalidates
            // the window and any month expanded on demand (R9).
            const QStringList entries =
                QDir(path).entryList({QStringLiteral("*.ics")}, QDir::Files, QDir::Name);
            for (const QString &entry : entries)
                m_watcher->addPath(QDir(path).filePath(entry));
        } else {
            if (info.isFile())
                m_watcher->addPath(path);
            // A configured file is watched through its directory as well, so a
            // deleted file (or one that does not exist yet) is noticed when it
            // comes back, not only when it was there at construction.
            const QFileInfo parent(info.absolutePath());
            if (parent.isDir())
                m_watcher->addPath(parent.absoluteFilePath());
        }
    }
}

bool CalendarService::readRange(const QDate &fromDate, const QDate &toDate,
                                QVector<Occurrence> &out, QStringList *errors) const
{
    if (!fromDate.isValid() || !toDate.isValid())
        return false;

    QStringList localErrors;
    QStringList *errorSink = errors ? errors : &localErrors;
    const QString defaultDirectory = defaultCalendarDirectory();

    // One merged calendar: recurrence exceptions (RECURRENCE-ID) are resolved
    // against the calendar that holds the master event.
    KCalendarCore::Calendar::Ptr merged(
        new KCalendarCore::MemoryCalendar(QTimeZone::systemTimeZone()));

    // A file reachable twice (a directory and a file inside it) is read once, and
    // an event identity (uid + RECURRENCE-ID) is merged once, whichever source
    // it came from. Distinct occurrences of one recurring series stay distinct.
    QSet<QString> readFiles;
    QSet<QString> mergedIdentities;
    int filesSeen = 0;
    int filesLoaded = 0;
    int pathErrors = 0;

    for (const QString &configured : m_paths) {
        if (!QDir::isAbsolutePath(configured)
            || configured.split(QLatin1Char('/')).contains(QLatin1String(".."))) {
            errorSink->append(tr("Calendar path must be absolute: %1").arg(configured));
            ++pathErrors;
            continue;
        }

        if (!QFileInfo::exists(configured)) {
            if (QDir::cleanPath(configured) == QDir::cleanPath(defaultDirectory)) {
                // The default directory is ours to create; an explicit path is not.
                QDir().mkpath(configured);
            } else {
                errorSink->append(tr("Calendar path not found: %1").arg(configured));
                ++pathErrors;
                continue;
            }
        }

        const QFileInfo info(configured);
        QStringList files;
        if (info.isDir()) {
            const QStringList entries =
                QDir(configured).entryList({QStringLiteral("*.ics")}, QDir::Files, QDir::Name);
            for (const QString &entry : entries)
                files.append(QDir(configured).filePath(entry));
        } else if (info.isFile()) {
            files.append(configured);
        } else {
            errorSink->append(tr("Calendar path is not a file or directory: %1").arg(configured));
            ++pathErrors;
            continue;
        }

        for (const QString &file : files) {
            const QFileInfo fileInfo(file);
            const QString identity =
                fileInfo.canonicalFilePath().isEmpty() ? fileInfo.absoluteFilePath()
                                                       : fileInfo.canonicalFilePath();
            if (readFiles.contains(identity))
                continue;
            readFiles.insert(identity);
            ++filesSeen;

            KCalendarCore::Calendar::Ptr single(
                new KCalendarCore::MemoryCalendar(QTimeZone::systemTimeZone()));
            KCalendarCore::ICalFormat format;
            if (!format.load(single, file)) {
                // A broken file is isolated: name it and keep the good ones.
                errorSink->append(tr("Could not read calendar file: %1").arg(file));
                continue;
            }
            ++filesLoaded;
            for (const KCalendarCore::Event::Ptr &event : single->events()) {
                const QDateTime recurrenceId = event->recurrenceId();
                // All-day recurrence ids are dates, not instants; a UTC-normalised
                // date could slide a day in a non-UTC system zone.
                const QString recurrenceKey =
                    recurrenceId.isValid()
                        ? (event->allDay() ? recurrenceId.date().toString(Qt::ISODate)
                                           : recurrenceId.toUTC().toString(Qt::ISODate))
                        : QString();
                const QString eventIdentity = event->uid() + QLatin1Char('\n') + recurrenceKey;
                if (mergedIdentities.contains(eventIdentity))
                    continue;
                mergedIdentities.insert(eventIdentity);

                KCalendarCore::Event::Ptr copy(event->clone());
                merged->addEvent(copy);
            }
        }
    }

    const QDateTime from(fromDate, QTime(0, 0));
    const QDateTime to(toDate, QTime(23, 59, 59));

    if (!merged->events().isEmpty()) {
        KCalendarCore::OccurrenceIterator it(*merged, from, to);
        while (it.hasNext()) {
            it.next();
            const KCalendarCore::Incidence::Ptr incidence = it.incidence();
            if (!incidence)
                break;

            const QDateTime start = it.occurrenceStartDate();
            if (!start.isValid())
                continue;
            QDateTime end = it.occurrenceEndDate();
            if (!end.isValid())
                end = start;

            Occurrence occurrence;
            occurrence.uid = incidence->uid();
            occurrence.title = incidence->summary();
            occurrence.allDay = incidence->allDay();
            if (occurrence.allDay) {
                // Date-only: never shift an all-day event into another day.
                occurrence.start = start;
                occurrence.end = end;
            } else {
                // The occurrence is an instant; the board shows it in the system
                // zone, so grouping and formatting both use the local wall clock.
                occurrence.start = localDateTime(start);
                occurrence.end = localDateTime(end);
            }
            out.append(occurrence);
        }
    }

    // No configured files at all (an empty directory) is a readable calendar; a
    // file that failed to parse, or a path that could not be used, is not.
    return filesLoaded > 0 || (filesSeen == 0 && pathErrors == 0);
}

QString CalendarService::occurrenceKey(const Occurrence &occurrence)
{
    const QString start = occurrence.allDay
                              ? occurrence.start.date().toString(Qt::ISODate)
                              : occurrence.start.toUTC().toString(Qt::ISODateWithMs);
    return occurrence.uid + QLatin1Char('\n') + start;
}

void CalendarService::load()
{
    // The window and every on-demand month are one cache: a reload replaces both,
    // so the watcher/timer revision invalidates expanded months for free (R9).
    m_events.clear();
    m_expandedMonths.clear();
    m_expandedEvents.clear();
    m_identities.clear();

    const QDate today = QDate::currentDate();
    m_windowFrom = today.addDays(-kPastDays);
    m_windowTo = today.addDays(kFutureDays);

    QStringList errors;
    readRange(m_windowFrom, m_windowTo, m_events, &errors);
    for (const Occurrence &occurrence : m_events)
        m_identities.insert(occurrenceKey(occurrence));

    rebuildWatches();
    report(errors);
    ++m_revision;
    emit eventsChanged();
}

QVariantList CalendarService::eventsForDay(const QString &isoDate) const
{
    QVariantList result;
    const QDate day = QDate::fromString(isoDate, Qt::ISODate);
    if (!day.isValid())
        return result;

    QVector<const Occurrence *> matches;
    const auto collect = [&day, &matches](const QVector<Occurrence> &events) {
        for (const Occurrence &event : events) {
            if (!event.start.isValid())
                continue;
            const QDate coverStart = event.start.date();
            QDate coverEnd = coverStart;
            if (event.end.isValid() && event.end > event.start) {
                // All-day ends are inclusive in KCalendarCore; a timed end is exclusive.
                coverEnd = event.allDay ? event.end.date() : event.end.addMSecs(-1).date();
            }
            if (coverEnd < coverStart)
                coverEnd = coverStart;
            if (day >= coverStart && day <= coverEnd)
                matches.append(&event);
        }
    };
    collect(m_events);
    // Months expanded on demand (R9) answer the day and month queries too.
    collect(m_expandedEvents);

    std::stable_sort(matches.begin(), matches.end(),
                     [](const Occurrence *a, const Occurrence *b) {
                         if (a->allDay != b->allDay)
                             return a->allDay;
                         return a->start < b->start;
                     });

    result.reserve(matches.size());
    for (const Occurrence *event : matches) {
        result.append(QVariantMap{
            {QStringLiteral("uid"), event->uid},
            {QStringLiteral("title"), event->title},
            {QStringLiteral("startIso"),
             event->allDay ? event->start.date().toString(Qt::ISODate)
                           : localIso(event->start)},
            {QStringLiteral("endIso"),
             event->allDay ? event->end.date().toString(Qt::ISODate)
                           : localIso(event->end)},
            {QStringLiteral("allDay"), event->allDay},
            {QStringLiteral("dayIso"), isoDay(event->start)},
        });
    }
    return result;
}

QVariantList CalendarService::agenda(const QString &fromIso, int days) const
{
    QVariantList groups;
    QDate from = QDate::fromString(fromIso, Qt::ISODate);
    if (!from.isValid())
        return groups; // no second clock: the caller owns "today"
    days = std::clamp(days, kMinAgendaDays, kMaxAgendaDays);

    for (int offset = 0; offset < days; ++offset) {
        const QString dayIso = from.addDays(offset).toString(Qt::ISODate);
        const QVariantList events = eventsForDay(dayIso);
        if (events.isEmpty())
            continue; // days with no events are omitted
        groups.append(QVariantMap{
            {QStringLiteral("dayIso"), dayIso},
            {QStringLiteral("events"), events},
        });
    }
    return groups;
}

QVariantMap CalendarService::monthView(const QString &anchorIso, const QString &system,
                                       int weekStart, const QString &todayIso) const
{
    const bool jalali = system == QLatin1String("jalali");
    const QString resolvedSystem = jalali ? QStringLiteral("jalali") : QStringLiteral("gregorian");
    const QCalendar calendar(jalali ? QCalendar::System::Jalali : QCalendar::System::Gregorian);

    QDate anchor = QDate::fromString(anchorIso, Qt::ISODate);
    if (!anchor.isValid())
        return {}; // no second clock: an invalid anchor is the caller's error
    if (weekStart < 1 || weekStart > 7)
        weekStart = 1;

    const QCalendar::YearMonthDay parts = calendar.partsFromDate(anchor);
    const int year = parts.year;
    const int month = parts.month;

    QDate first = calendar.dateFromParts(year, month, 1);
    if (!first.isValid())
        first = anchor;

    // Qt day numbers: Monday=1 … Sunday=7. The first cell is the week start on or
    // before the 1st, and the grid is always 42 cells (six weeks).
    const int offset = (first.dayOfWeek() - weekStart + 7) % 7;
    const QDate gridStart = first.addDays(-offset);

    const int monthLength = calendar.daysInMonth(month, year);
    const QDate next = monthLength > 0 ? first.addDays(monthLength) : first.addMonths(1);
    const QDate lastInMonth = next.addDays(-1);

    // R9: expansion follows the 42-cell grid, not the requested month alone. A
    // grid that straddles the window edge renders out-of-window cells, so every
    // month the grid covers is checked: one wholly inside the materialized window
    // is already answered by m_events, and one that is not is read from the same
    // files, cached by system/year/month, and answered with real cells. A single
    // union read serves every month this grid still needs, so a view costs at most
    // one parse and a cached month never re-reads. outsideRange is reserved for the
    // months whose files could not be read; an expanded empty month is empty.
    QVector<QCalendar::YearMonthDay> gridMonths;
    gridMonths.reserve(3);
    for (int index = 0; index < 42; ++index) {
        const QCalendar::YearMonthDay covered =
            calendar.partsFromDate(gridStart.addDays(index));
        if (gridMonths.isEmpty() || gridMonths.last().year != covered.year
            || gridMonths.last().month != covered.month) {
            gridMonths.append(covered);
        }
    }

    bool outsideRange = false;
    QStringList pendingKeys;
    QDate expansionFrom;
    QDate expansionTo;
    for (const QCalendar::YearMonthDay &covered : gridMonths) {
        QDate monthFirst = calendar.dateFromParts(covered.year, covered.month, 1);
        if (!monthFirst.isValid())
            monthFirst = gridStart;
        const int length = calendar.daysInMonth(covered.month, covered.year);
        const QDate monthLast = length > 0 ? monthFirst.addDays(length - 1)
                                           : monthFirst.addMonths(1).addDays(-1);

        if (m_windowFrom.isValid() && m_windowTo.isValid()
            && monthFirst >= m_windowFrom && monthLast <= m_windowTo) {
            continue; // wholly inside the window: m_events already covers it
        }

        const QString key = resolvedSystem + QLatin1Char(':')
                            + QString::number(covered.year) + QLatin1Char(':')
                            + QString::number(covered.month);
        const auto expanded = m_expandedMonths.constFind(key);
        if (expanded != m_expandedMonths.constEnd()) {
            outsideRange = outsideRange || expanded.value();
            continue;
        }

        pendingKeys.append(key);
        // Padding covers the six leading/trailing out-of-month cells for any week
        // start, so the cached month does not depend on the week-start argument.
        const QDate from = monthFirst.addDays(-7);
        const QDate to = monthLast.addDays(7);
        expansionFrom = expansionFrom.isValid() && expansionFrom < from ? expansionFrom : from;
        expansionTo = expansionTo.isValid() && expansionTo > to ? expansionTo : to;
    }

    if (!pendingKeys.isEmpty()) {
        QVector<Occurrence> materialized;
        QStringList ignoredErrors; // load() already owns the reported error state
        const bool readable = readRange(expansionFrom, expansionTo, materialized,
                                        &ignoredErrors);
        for (const Occurrence &occurrence : materialized) {
            const QString identity = occurrenceKey(occurrence);
            if (m_identities.contains(identity))
                continue;
            m_identities.insert(identity);
            m_expandedEvents.append(occurrence);
        }
        for (const QString &key : pendingKeys)
            m_expandedMonths.insert(key, !readable);
        outsideRange = outsideRange || !readable;
    }

    QVariantList cells;
    cells.reserve(42);
    for (int index = 0; index < 42; ++index) {
        const QDate date = gridStart.addDays(index);
        const QString iso = date.toString(Qt::ISODate);
        const QCalendar::YearMonthDay cellParts = calendar.partsFromDate(date);
        cells.append(QVariantMap{
            {QStringLiteral("iso"), iso},
            {QStringLiteral("day"), cellParts.day},
            {QStringLiteral("inMonth"),
             cellParts.month == month && cellParts.year == year},
            {QStringLiteral("isToday"), iso == todayIso},
            {QStringLiteral("eventCount"), eventsForDay(iso).size()},
        });
    }

    return {
        {QStringLiteral("system"), resolvedSystem},
        {QStringLiteral("year"), year},
        {QStringLiteral("month"), month},
        {QStringLiteral("anchorIso"), anchor.toString(Qt::ISODate)},
        {QStringLiteral("prevAnchorIso"), first.addDays(-1).toString(Qt::ISODate)},
        {QStringLiteral("nextAnchorIso"), next.toString(Qt::ISODate)},
        {QStringLiteral("rangeStartIso"),
         m_windowFrom.isValid() ? m_windowFrom.toString(Qt::ISODate) : QString()},
        {QStringLiteral("rangeEndIso"),
         m_windowTo.isValid() ? m_windowTo.toString(Qt::ISODate) : QString()},
        {QStringLiteral("outsideRange"), outsideRange},
        {QStringLiteral("cells"), cells},
    };
}

QString CalendarService::dateStep(const QString &isoDate, int days) const
{
    const QDate date = QDate::fromString(isoDate, Qt::ISODate);
    if (!date.isValid())
        return {};
    return date.addDays(days).toString(Qt::ISODate);
}
