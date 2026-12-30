#include "widgets/WidgetCatalog.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QMap>

namespace {

// Every user-facing catalogue string names its context explicitly, because a
// local tr() helper cannot carry one: lupdate extracts the QCoreApplication
// calls into WidgetCatalog and a translator replaces them at runtime.

// The schemas are the only place a built-in's defaults exist. Cards read the
// resolved values from BoardModel, and the generated form edits the same set
// (docs/13-plugin-platform.md section 7).
QJsonObject clockSchema()
{
    return QJsonObject{
        {QStringLiteral("format"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("enum")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Time format")},
                     {QStringLiteral("values"), QJsonArray{QStringLiteral("24h"),
                                                           QStringLiteral("12h")}},
                     {QStringLiteral("default"), QStringLiteral("24h")}}},
        {QStringLiteral("seconds"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Show seconds")},
                     {QStringLiteral("default"), true}}},
        {QStringLiteral("calendar"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("enum")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Calendar")},
                     {QStringLiteral("values"), QJsonArray{QStringLiteral("both"),
                                                           QStringLiteral("gregorian"),
                                                           QStringLiteral("jalali")}},
                     {QStringLiteral("default"), QStringLiteral("both")}}},
    };
}

QJsonObject todoSchema()
{
    return QJsonObject{
        {QStringLiteral("title"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Title")},
                     {QStringLiteral("default"), QCoreApplication::translate("WidgetCatalog",
                                                                             "Todo")},
                     {QStringLiteral("maxLength"), 40}}},
        {QStringLiteral("showCompleted"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Show completed tasks")},
                     {QStringLiteral("default"), true}}},
    };
}

QJsonObject shortcutsSchema()
{
    return QJsonObject{
        {QStringLiteral("title"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Title")},
                     {QStringLiteral("default"), QCoreApplication::translate("WidgetCatalog",
                                                                             "Apps")},
                     {QStringLiteral("maxLength"), 40}}},
        // No default on purpose: an unset column count keeps the automatic
        // width-based layout a card has today.
        {QStringLiteral("columns"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Columns")},
                     {QStringLiteral("description"),
                      QCoreApplication::translate(
                          "WidgetCatalog",
                          "Leave empty to size the grid from the card width.")},
                     {QStringLiteral("minimum"), 2},
                     {QStringLiteral("maximum"), 6}}},
    };
}

QJsonObject launcherSchema()
{
    // One app or one command behind a single tile. The app supplies the name,
    // icon and window class; a command overrides what runs when it is set.
    // The workspace choice is explicit because the default launch deliberately
    // moves to a fresh empty workspace (ADR-010).
    return QJsonObject{
        {QStringLiteral("app"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("app")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Application")},
                     {QStringLiteral("description"),
                      QCoreApplication::translate(
                          "WidgetCatalog",
                          "Choose an installed app. The command below overrides its command.")}}},
        {QStringLiteral("label"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Label")},
                     {QStringLiteral("description"),
                      QCoreApplication::translate(
                          "WidgetCatalog", "Shown under the icon. Empty uses the app name.")},
                     {QStringLiteral("maxLength"), 40}}},
        {QStringLiteral("icon"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Icon")},
                     {QStringLiteral("description"),
                      QCoreApplication::translate(
                          "WidgetCatalog",
                          "Theme icon name or an absolute image path. Empty uses the app icon.")},
                     {QStringLiteral("maxLength"), 512}}},
        {QStringLiteral("command"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Command")},
                     {QStringLiteral("description"),
                      QCoreApplication::translate(
                          "WidgetCatalog",
                          "Overrides the app's command. Runs as you, with your privileges.")},
                     // The launcher's cap is the same UTF-8 byte budget the
                     // command card uses, so the form and the launcher agree.
                     {QStringLiteral("maxBytes"), 1024}}},
        {QStringLiteral("workspaceMode"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("enum")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Open on")},
                     {QStringLiteral("description"),
                      QCoreApplication::translate(
                          "WidgetCatalog",
                          "New opens a fresh empty workspace. Current keeps this one. "
                          "Named uses the workspace below.")},
                     {QStringLiteral("values"), QJsonArray{QStringLiteral("new"),
                                                           QStringLiteral("current"),
                                                           QStringLiteral("named")}},
                     {QStringLiteral("default"), QStringLiteral("new")}}},
        {QStringLiteral("workspace"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Workspace")},
                     {QStringLiteral("description"),
                      QCoreApplication::translate(
                          "WidgetCatalog",
                          "A workspace name or number for Named. Empty falls back to New.")},
                     {QStringLiteral("maxLength"), 64}}},
        {QStringLiteral("terminal"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Open in a terminal")},
                     {QStringLiteral("default"), false}}},
        {QStringLiteral("workingDirectory"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Working directory")},
                     {QStringLiteral("description"),
                      QCoreApplication::translate(
                          "WidgetCatalog",
                          "Absolute path or ~. Empty uses your home folder.")},
                     {QStringLiteral("maxLength"), 1024}}},
        {QStringLiteral("confirm"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Ask before launching")},
                     {QStringLiteral("default"), false}}},
    };
}

QJsonObject notesSchema()
{
    return QJsonObject{
        {QStringLiteral("title"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Title")},
                     {QStringLiteral("default"), QCoreApplication::translate("WidgetCatalog",
                                                                             "Notes")},
                     {QStringLiteral("maxLength"), 40}}},
    };
}

QJsonObject calendarSchema()
{
    // R10 and PLAN §4 "Settings panel": Calendar exposes one choice, the calendar
    // system, and no title. The month card's header is the month label with the
    // navigation buttons, so a title field would have nowhere to render; Notes and
    // Agenda have a title because their header is a title. `auto` is resolved by
    // Locale::calendarSystem() at render time, never written back.
    return QJsonObject{
        {QStringLiteral("system"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("enum")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Calendar system")},
                     {QStringLiteral("description"),
                      QCoreApplication::translate("WidgetCatalog",
                                                  "Auto follows the interface language.")},
                     {QStringLiteral("values"), QJsonArray{QStringLiteral("auto"),
                                                           QStringLiteral("gregorian"),
                                                           QStringLiteral("jalali")}},
                     {QStringLiteral("default"), QStringLiteral("auto")}}},
    };
}

QJsonObject agendaSchema()
{
    return QJsonObject{
        {QStringLiteral("title"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Title")},
                     {QStringLiteral("default"), QCoreApplication::translate("WidgetCatalog",
                                                                             "Agenda")},
                     {QStringLiteral("maxLength"), 40}}},
        {QStringLiteral("days"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Days")},
                     {QStringLiteral("description"),
                      QCoreApplication::translate("WidgetCatalog", "How many days to list.")},
                     {QStringLiteral("minimum"), 1},
                     {QStringLiteral("maximum"), 14},
                     {QStringLiteral("default"), 7}}},
    };
}

QJsonObject weatherSchema()
{
    // R3: one location per card, typed in settings; defaults are empty and an
    // absent or invalid pair issues no request. Metric only, so there is no unit
    // field and no global key.
    return QJsonObject{
        {QStringLiteral("label"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Label")},
                     {QStringLiteral("description"),
                      QCoreApplication::translate("WidgetCatalog",
                                                  "A short name for this place.")},
                     {QStringLiteral("maxLength"), 40}}},
        {QStringLiteral("latitude"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("number")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Latitude")},
                     {QStringLiteral("description"),
                      QCoreApplication::translate("WidgetCatalog",
                                                  "Decimal degrees, -90 to 90.")},
                     {QStringLiteral("minimum"), -90.0},
                     {QStringLiteral("maximum"), 90.0}}},
        {QStringLiteral("longitude"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("number")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Longitude")},
                     {QStringLiteral("description"),
                      QCoreApplication::translate("WidgetCatalog",
                                                  "Decimal degrees, -180 to 180.")},
                     {QStringLiteral("minimum"), -180.0},
                     {QStringLiteral("maximum"), 180.0}}},
    };
}

QJsonObject commandSchema()
{
    // R5/R6: one user-authored command per card, on its own interval, rendered as
    // text or as one JSON object. The command runs with the user's privileges and
    // Meez adds no shell; the interval floor and the format choices exist here,
    // so neither the card nor the service keeps a second copy.
    return QJsonObject{
        {QStringLiteral("command"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                     {QStringLiteral("title"), QCoreApplication::translate("WidgetCatalog",
                                                                           "Command")},
                     {QStringLiteral("description"),
                      QCoreApplication::translate("WidgetCatalog",
                                                  "Runs as you, with your privileges.")},
                     // R5's cap is 1024 UTF-8 bytes, not characters, so the form
                     // refuses exactly what CommandService::validateCommand does.
                     {QStringLiteral("maxBytes"), 1024}}},
        {QStringLiteral("interval"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                     {QStringLiteral("title"),
                      QCoreApplication::translate("WidgetCatalog", "Interval (seconds)")},
                     {QStringLiteral("description"),
                      QCoreApplication::translate("WidgetCatalog",
                                                  "How often to run it. At least 30 seconds.")},
                     {QStringLiteral("minimum"), 30},
                     {QStringLiteral("maximum"), 86400},
                     {QStringLiteral("default"), 300}}},
        {QStringLiteral("format"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("enum")},
                     {QStringLiteral("title"),
                      QCoreApplication::translate("WidgetCatalog", "Output format")},
                     {QStringLiteral("description"),
                      QCoreApplication::translate(
                          "WidgetCatalog",
                          "Text, or one JSON object with an output field.")},
                     {QStringLiteral("values"), QJsonArray{QStringLiteral("text"),
                                                           QStringLiteral("json")}},
                     {QStringLiteral("default"), QStringLiteral("text")}}},
    };
}

} // namespace

namespace WidgetCatalog {

namespace {

// Ordered as the picker shows them. Minimums are what the grid refuses to go
// below; the default size is what a new card starts at. Keep these aligned with
// the QML delegates in qml/widgets/.
QVector<WidgetDescriptor> buildAll()
{
    return {
        {QStringLiteral("clock"),
         QCoreApplication::translate("WidgetCatalog", "Clock"), 2, 1, 3, 2, clockSchema()},
        {QStringLiteral("todo"),
         QCoreApplication::translate("WidgetCatalog", "Todo"), 3, 3, 3, 6, todoSchema()},
        {QStringLiteral("shortcuts"),
         QCoreApplication::translate("WidgetCatalog", "Shortcuts"), 3, 2, 3, 8,
         shortcutsSchema()},
        // Launcher: one tile, so it can live in a small cell while still fitting
        // the icon, the label and the confirmation buttons.
        {QStringLiteral("launcher"),
         QCoreApplication::translate("WidgetCatalog", "Application Launcher"), 2, 2, 3, 2,
         launcherSchema()},
        {QStringLiteral("notes"),
         QCoreApplication::translate("WidgetCatalog", "Notes"), 3, 3, 3, 4, notesSchema()},
        // Calendar is the month card (U5): a 7x6 grid plus a footer needs four rows
        // at least, and five rows at the default size keeps 13 px day numbers legible.
        {QStringLiteral("calendar"),
         QCoreApplication::translate("WidgetCatalog", "Calendar"), 3, 3, 3, 5,
         calendarSchema()},
        {QStringLiteral("agenda"),
         QCoreApplication::translate("WidgetCatalog", "Agenda"), 3, 3, 3, 6, agendaSchema()},
        // Weather (U1): one location and a reading; the body needs room for the
        // largest type in the card plus its condition and footer.
        {QStringLiteral("weather"),
         QCoreApplication::translate("WidgetCatalog", "Weather"), 3, 2, 4, 3,
         weatherSchema()},
        // Command (U2): the output area needs a header, a readable monospace body
        // and a footer, so it starts wider than the weather card's reading.
        {QStringLiteral("command"),
         QCoreApplication::translate("WidgetCatalog", "Command"), 3, 2, 4, 3,
         commandSchema()},
    };
}

// The catalogue and the parsed schemas cache translated text, so they have to be
// rebuilt when the installed translator changes. The app switches language only
// on restart (R2), but the kernel test switches in process, and a stale name
// would be a lie about either language. A translated string is the fingerprint.
QString languageFingerprint()
{
    return QCoreApplication::translate("WidgetCatalog", "Clock");
}

QVector<WidgetDescriptor> &catalogue()
{
    // A function-local static keeps the addresses find() hands out stable between
    // lookups. The vector is reassigned on a fingerprint change, so a language
    // switch invalidates those pointers; no caller holds one across a switch (the
    // app switches only on restart, R2, and the kernel test finishes with a
    // descriptor before dropping the translator).
    static QVector<WidgetDescriptor> descriptors;
    static QString fingerprint;
    const QString current = languageFingerprint();
    if (descriptors.isEmpty() || current != fingerprint) {
        descriptors = buildAll();
        fingerprint = current;
    }
    return descriptors;
}

} // namespace

QVector<WidgetDescriptor> all()
{
    return catalogue();
}

const WidgetDescriptor *find(const QString &type)
{
    for (const WidgetDescriptor &descriptor : catalogue()) {
        if (descriptor.type == type)
            return &descriptor;
    }
    return nullptr;
}

const SettingsSchema *schemaFor(const QString &type)
{
    static QMap<QString, SettingsSchema> parsed;
    static QString parsedFingerprint;
    const QString current = languageFingerprint();
    if (current != parsedFingerprint) {
        parsed.clear();
        parsedFingerprint = current;
    }

    // QMap is node-based, so a pointer handed out earlier stays valid when
    // another type is parsed later.
    const WidgetDescriptor *descriptor = find(type);
    if (!descriptor)
        return nullptr;

    auto it = parsed.find(type);
    if (it == parsed.end())
        it = parsed.insert(type, SettingsSchema::parse(descriptor->settingsSchema));
    return it->isValid() ? &it.value() : nullptr;
}

} // namespace WidgetCatalog
