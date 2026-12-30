#include "services/CalendarService.h"
#include "services/Locale.h"
#include "services/NotesLibrary.h"
#include "widgets/SettingsSchema.h"
#include "widgets/WidgetCatalog.h"

#include <QCalendar>
#include <QCoreApplication>
#include <QDate>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSet>
#include <QTemporaryDir>
#include <QTranslator>
#include <QXmlStreamReader>
#include <QtTest>

// R3's acceptance: the built .qm, not the source strings, is what the app and this
// test load; the .ts is checked separately so a missing or unfinished entry cannot
// hide behind a stale compiled catalogue.
class TestLocale : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void qmlStringsTranslate();
    void cppStringsTranslate();
    void pickerNamesArePersian();
    void pluralFormIsTranslated();
    void jalaliEdgesAndPersianWeekday();
    void catalogueFileIsComplete();
    void lupdateExtractionMatchesTheCatalogue();
    void cleanupTestCase();

private:
    QTranslator m_translator;
};

namespace {

bool containsPersian(const QString &text)
{
    for (const QChar character : text) {
        const ushort value = character.unicode();
        if (value >= 0x0600 && value <= 0x06FF)
            return true;
    }
    return false;
}

QString translate(const char *context, const char *source)
{
    return QCoreApplication::translate(context, source);
}

// Every named sample must be replaced by a different, non-empty Persian string.
void requirePersian(const char *context, const char *source)
{
    const QString result = translate(context, source);
    QVERIFY2(!result.isEmpty(), source);
    QVERIFY2(result != QString::fromUtf8(source), source);
    QVERIFY2(containsPersian(result), qPrintable(result));
}

struct TsMessage
{
    QString context;
    QString source;
    QString translation;
    QStringList numerusForms;
    QString type;
    bool hasTranslation = false;
};

QVector<TsMessage> readCatalogue(const QString &path)
{
    QVector<TsMessage> messages;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return messages;

    QXmlStreamReader xml(&file);
    TsMessage current;
    QString context;
    bool inMessage = false;

    while (!xml.atEnd()) {
        xml.readNext();

        if (xml.isStartElement()) {
            const auto name = xml.name();
            if (!inMessage && name == QLatin1String("name")) {
                context = xml.readElementText();
            } else if (name == QLatin1String("message")) {
                current = TsMessage{};
                current.context = context;
                inMessage = true;
            } else if (inMessage && name == QLatin1String("source")) {
                current.source = xml.readElementText();
            } else if (inMessage && name == QLatin1String("translation")) {
                current.hasTranslation = true;
                current.type = xml.attributes().value(QStringLiteral("type")).toString();

                // Read the element body by hand: a numerus translation carries
                // several <numerusform> children, a plain one only text.
                QString text;
                while (!(xml.isEndElement() && xml.name() == QLatin1String("translation"))) {
                    xml.readNext();
                    if (xml.isStartElement() && xml.name() == QLatin1String("numerusform")) {
                        current.numerusForms.append(xml.readElementText());
                    } else if (xml.isCharacters() && !xml.isWhitespace()) {
                        text += xml.text();
                    }
                }
                if (current.numerusForms.isEmpty())
                    current.translation = text.trimmed();
            }
        } else if (xml.isEndElement() && xml.name() == QLatin1String("message")) {
            messages.append(current);
            inMessage = false;
        }
    }
    return messages;
}

} // namespace

void TestLocale::initTestCase()
{
    // The path comes from CMake, so the test never guesses a build directory.
    QVERIFY2(QFileInfo::exists(QStringLiteral(MEEZ_QM_FILE)), MEEZ_QM_FILE);
    QVERIFY2(m_translator.load(QStringLiteral(MEEZ_QM_FILE)), MEEZ_QM_FILE);
    QVERIFY(QCoreApplication::installTranslator(&m_translator));
}

void TestLocale::qmlStringsTranslate()
{
    // The contexts are the QML file names lupdate assigns; these are the strings
    // a user reads on the board, the picker and the month card.
    requirePersian("AgendaCard", "Agenda");
    requirePersian("AgendaCard", "No calendar events yet.");
    requirePersian("Board", "Add widget");
    requirePersian("Board", "Edit layout");
    requirePersian("CalendarCard", "Previous month");
    requirePersian("CalendarCard", "Today");
    requirePersian("NoteEditor", "Save");
    requirePersian("WeatherCard", "Just now");
    requirePersian("WeatherCard", "%1 min ago");
    requirePersian("WeatherCard", "%1 h ago");

    // Exact strings for the two the picker and the toolbar must show.
    QCOMPARE(translate("Board", "Add widget"), QStringLiteral("افزودن ویجت"));
    QCOMPARE(translate("CalendarCard", "Previous month"), QStringLiteral("ماه پیش"));

    // The button that offers the other language names it in Persian.
    QCOMPARE(translate("Board", "English"), QStringLiteral("انگلیسی"));
}

void TestLocale::cppStringsTranslate()
{
    // Widget names come from the real catalogue, not a copy in the test.
    requirePersian("WidgetCatalog", "Clock");
    QCOMPARE(WidgetCatalog::find(QStringLiteral("notes"))->name, QStringLiteral("یادداشت"));

    // Schema labels and descriptions reach the generated form directly.
    const SettingsSchema *agenda = WidgetCatalog::schemaFor(QStringLiteral("agenda"));
    QVERIFY(agenda != nullptr);
    const SettingsField *days = agenda->field(QStringLiteral("days"));
    QVERIFY(days != nullptr);
    QCOMPARE(days->title, QStringLiteral("روزها"));
    QCOMPARE(days->description, QStringLiteral("چند روز فهرست شود."));

    // Validation errors are translated too, with the placeholder's number intact.
    const QString outOfRange = agenda->errorFor(QStringLiteral("days"), 99);
    QVERIFY2(containsPersian(outOfRange), qPrintable(outOfRange));
    QVERIFY2(outOfRange != QStringLiteral("Must be at most 14."), qPrintable(outOfRange));
    QVERIFY2(outOfRange.contains(QStringLiteral("14")), qPrintable(outOfRange));

    // A relative calendar path is refused with a Persian reason, not an English one.
    CalendarService calendar({QStringLiteral("relative/calendar")});
    QVERIFY2(containsPersian(calendar.lastError()), qPrintable(calendar.lastError()));
    const QString expectedAbsoluteError =
        QStringLiteral("Calendar path must be absolute: relative/calendar");
    QVERIFY2(calendar.lastError() != expectedAbsoluteError, qPrintable(calendar.lastError()));

    // A notes directory that cannot be created keeps its Persian reason. A file
    // standing where the directory should be fails mkpath on every platform.
    QTemporaryDir sandbox;
    QVERIFY(sandbox.isValid());
    const QString blocker = sandbox.filePath(QStringLiteral("notes"));
    {
        QFile file(blocker);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("not a directory");
    }
    NotesLibrary notes(blocker);
    const QString notesError = notes.lastErrorFor(QStringLiteral("w_notes_sample"));
    QVERIFY2(containsPersian(notesError), qPrintable(notesError));
    QVERIFY2(!notesError.startsWith(QStringLiteral("Could not create")), qPrintable(notesError));
}

void TestLocale::pickerNamesArePersian()
{
    // R3: the picker reads BoardModel::catalog(), which reads this catalogue.
    const QStringList expected{
        QStringLiteral("ساعت"),     QStringLiteral("کارها"),
        QStringLiteral("میانبرها"), QStringLiteral("راه‌انداز برنامه"),
        QStringLiteral("یادداشت"),  QStringLiteral("تقویم"),
        QStringLiteral("برنامه"),
        QStringLiteral("آبوهوا"),   QStringLiteral("فرمان"),
    };
    QStringList actual;
    for (const WidgetDescriptor &descriptor : WidgetCatalog::all())
        actual.append(descriptor.name);
    QCOMPARE(actual, expected);

    // The three M3 cards by their exact Persian names.
    QCOMPARE(WidgetCatalog::find(QStringLiteral("notes"))->name, QStringLiteral("یادداشت"));
    QCOMPARE(WidgetCatalog::find(QStringLiteral("calendar"))->name, QStringLiteral("تقویم"));
    QCOMPARE(WidgetCatalog::find(QStringLiteral("agenda"))->name, QStringLiteral("برنامه"));
}

void TestLocale::pluralFormIsTranslated()
{
    // %n survives as a placeholder, and both a singular and a plural count give a
    // Persian sentence rather than an empty fallback.
    for (int count : {1, 3}) {
        const QString text = QCoreApplication::translate("CalendarCard", "%n event(s)", "", count);
        QVERIFY2(!text.isEmpty(), qPrintable(QString::number(count)));
        QVERIFY2(containsPersian(text), qPrintable(text));
        QVERIFY2(!text.contains(QStringLiteral("%n")), qPrintable(text));
    }
}

void TestLocale::jalaliEdgesAndPersianWeekday()
{
    // R4's four edge cases, independent of the cards: 1403 is leap, 1404-12-30
    // does not exist, 1405-12-29 is the last day, and fa weeks start Saturday.
    const QCalendar jalali(QCalendar::System::Jalali);
    QVERIFY(jalali.isLeapYear(1403));
    QVERIFY(jalali.dateFromParts(1403, 12, 30).isValid());
    QVERIFY(!jalali.dateFromParts(1404, 12, 30).isValid());
    QVERIFY(jalali.dateFromParts(1404, 12, 29).isValid());
    QVERIFY(jalali.dateFromParts(1405, 12, 29).isValid());
    QVERIFY(!jalali.dateFromParts(1405, 12, 30).isValid());

    Locale fa(QStringLiteral("fa"));
    QCOMPARE(fa.firstDayOfWeek(), 6);

    // 2026-12-22 is 1405-10-01: the weekday name and the Persian date both render.
    const QString date = fa.dateLabel(QStringLiteral("2026-12-22"), QStringLiteral("jalali"));
    QVERIFY2(containsPersian(date), qPrintable(date));
    // سه‌شنبه
    QVERIFY2(date.contains(QStringLiteral("\u0633\u0647\u200C\u0634\u0646\u0628\u0647")),
             qPrintable(date));
    // ۱ دی ۱۴۰۵
    QVERIFY2(date.contains(QStringLiteral("\u06F1 \u062F\u06CC \u06F1\u06F4\u06F0\u06F5")),
             qPrintable(date));
    QVERIFY2(fa.weekdayLabel(QStringLiteral("2026-12-22"), QStringLiteral("jalali")).contains(
                 QStringLiteral("\u0633\u0647\u200C\u0634\u0646\u0628\u0647")),
             qPrintable(fa.weekdayLabel(QStringLiteral("2026-12-22"), QStringLiteral("jalali"))));

    // Gregorian under fa is still Persian, but not Jalali.
    const QString gregorian = fa.dateLabel(QStringLiteral("2026-12-22"),
                                           QStringLiteral("gregorian"));
    QVERIFY2(containsPersian(gregorian), qPrintable(gregorian));
    QVERIFY2(gregorian.contains(QStringLiteral("\u06F2\u06F2")), qPrintable(gregorian));
}

void TestLocale::catalogueFileIsComplete()
{
    // R3: every source string has a finished translation element. An empty or
    // whitespace-only value, an unfinished marker or a missing element fails,
    // including every numerus form.
    const QVector<TsMessage> messages = readCatalogue(QStringLiteral(MEEZ_TS_FILE));
    QVERIFY2(!messages.isEmpty(), MEEZ_TS_FILE);

    int checked = 0;
    for (const TsMessage &message : messages) {
        const QByteArray where = (message.context + QLatin1Char('\t') + message.source).toUtf8();
        QVERIFY2(!message.context.isEmpty(), where.constData());
        QVERIFY2(!message.source.isEmpty(), where.constData());
        QVERIFY2(message.hasTranslation, where.constData());
        QVERIFY2(message.type != QLatin1String("unfinished"), where.constData());

        if (!message.numerusForms.isEmpty()) {
            for (const QString &form : message.numerusForms) {
                QVERIFY2(!form.trimmed().isEmpty(), where.constData());
                QVERIFY2(containsPersian(form), where.constData());
            }
        } else {
            QVERIFY2(!message.translation.trimmed().isEmpty(), where.constData());
            // The product name is a name, not a sentence; everything else is
            // carried in Persian script.
            const bool productName = message.context == QLatin1String("Main")
                                     && message.source == QLatin1String("Meez");
            if (!productName)
                QVERIFY2(containsPersian(message.translation), where.constData());
        }
        ++checked;
    }
    QVERIFY2(checked > 0, MEEZ_TS_FILE);
}

void TestLocale::lupdateExtractionMatchesTheCatalogue()
{
    // R3's second half. catalogueFileIsComplete() can only judge strings that are
    // already in the .ts, so a new qsTr() added without a catalogue entry would
    // pass it silently and ship English. Re-extract into a scratch file with the
    // same options the meez_lupdate target uses and compare the message sets; the
    // failure names the string, because the fix is a translation, not a count.
    const QString lupdate = QStringLiteral(MEEZ_LUPDATE_EXE);
    QVERIFY2(QFileInfo(lupdate).isExecutable(), qPrintable(lupdate));

    QFile list(QStringLiteral(MEEZ_LUPDATE_FILES_FILE));
    QVERIFY2(list.open(QIODevice::ReadOnly), MEEZ_LUPDATE_FILES_FILE);
    QStringList files;
    while (!list.atEnd()) {
        const QString line = QString::fromUtf8(list.readLine()).trimmed();
        if (!line.isEmpty())
            files.append(line);
    }
    list.close();
    QVERIFY2(!files.isEmpty(), "CMake wrote no lupdate source list");

    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString fresh = temp.filePath(QStringLiteral("meez_fa_fresh.ts"));

    QProcess process;
    process.setProgram(lupdate);
    process.setArguments(QStringList{files}
                         << QStringLiteral("-no-obsolete") << QStringLiteral("-locations")
                         << QStringLiteral("none") << QStringLiteral("-ts") << fresh);
    process.start();
    QVERIFY2(process.waitForFinished(180000), qPrintable(process.errorString()));
    QVERIFY2(process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0,
             process.readAllStandardError().constData());

    const QVector<TsMessage> extracted = readCatalogue(fresh);
    QVERIFY2(!extracted.isEmpty(), qPrintable(fresh));
    const QVector<TsMessage> committed = readCatalogue(QStringLiteral(MEEZ_TS_FILE));
    QVERIFY2(!committed.isEmpty(), MEEZ_TS_FILE);

    // A context and a source together identify a message; a numerus source is one
    // message with two forms, so the key must not depend on the form count.
    const auto keysOf = [](const QVector<TsMessage> &messages) {
        QSet<QString> keys;
        for (const TsMessage &message : messages)
            keys.insert(message.context + QLatin1Char('\n') + message.source);
        return keys;
    };
    QStringList missing = (keysOf(extracted) - keysOf(committed)).values();
    missing.sort();
    QVERIFY2(missing.isEmpty(),
             qPrintable(QStringLiteral("translations/meez_fa.ts is missing: ")
                        + missing.join(QStringLiteral(" | "))));

    // Obsolete entries are drift too: lupdate runs with -no-obsolete, so a source
    // string that disappeared must not linger as a translation nobody uses.
    QStringList obsolete = (keysOf(committed) - keysOf(extracted)).values();
    obsolete.sort();
    QVERIFY2(obsolete.isEmpty(),
             qPrintable(QStringLiteral("translations/meez_fa.ts has obsolete entries: ")
                        + obsolete.join(QStringLiteral(" | "))));
}

void TestLocale::cleanupTestCase()
{
    // Back to English: no translator means the source strings again, exactly the
    // M1/M2 bytes. The app does the same by not installing one for `en`.
    QVERIFY(QCoreApplication::removeTranslator(&m_translator));
    QCOMPARE(translate("Board", "Add widget"), QStringLiteral("Add widget"));
    QCOMPARE(translate("AgendaCard", "No calendar events yet."),
             QStringLiteral("No calendar events yet."));
    QCOMPARE(translate("CalendarCard", "Today"), QStringLiteral("Today"));
}

QTEST_MAIN(TestLocale)
#include "tst_locale.moc"
