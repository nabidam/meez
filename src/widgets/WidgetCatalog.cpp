#include "widgets/WidgetCatalog.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QMap>

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("WidgetCatalog", text);
}

// The schemas are the only place a built-in's defaults exist. Cards read the
// resolved values from BoardModel, and the generated form edits the same set
// (docs/13-plugin-platform.md section 7).
QJsonObject clockSchema()
{
    return QJsonObject{
        {QStringLiteral("format"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("enum")},
                     {QStringLiteral("title"), tr("Time format")},
                     {QStringLiteral("values"), QJsonArray{QStringLiteral("24h"),
                                                           QStringLiteral("12h")}},
                     {QStringLiteral("default"), QStringLiteral("24h")}}},
        {QStringLiteral("seconds"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")},
                     {QStringLiteral("title"), tr("Show seconds")},
                     {QStringLiteral("default"), true}}},
        {QStringLiteral("calendar"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("enum")},
                     {QStringLiteral("title"), tr("Calendar")},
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
                     {QStringLiteral("title"), tr("Title")},
                     {QStringLiteral("default"), tr("Todo")},
                     {QStringLiteral("maxLength"), 40}}},
        {QStringLiteral("showCompleted"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")},
                     {QStringLiteral("title"), tr("Show completed tasks")},
                     {QStringLiteral("default"), true}}},
    };
}

QJsonObject shortcutsSchema()
{
    return QJsonObject{
        {QStringLiteral("title"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                     {QStringLiteral("title"), tr("Title")},
                     {QStringLiteral("default"), tr("Apps")},
                     {QStringLiteral("maxLength"), 40}}},
        // No default on purpose: an unset column count keeps the automatic
        // width-based layout a card has today.
        {QStringLiteral("columns"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                     {QStringLiteral("title"), tr("Columns")},
                     {QStringLiteral("description"),
                      tr("Leave empty to size the grid from the card width.")},
                     {QStringLiteral("minimum"), 2},
                     {QStringLiteral("maximum"), 6}}},
    };
}

QJsonObject notesSchema()
{
    return QJsonObject{
        {QStringLiteral("title"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                     {QStringLiteral("title"), tr("Title")},
                     {QStringLiteral("default"), tr("Notes")},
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
                     {QStringLiteral("title"), tr("Calendar system")},
                     {QStringLiteral("description"),
                      tr("Auto follows the interface language.")},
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
                     {QStringLiteral("title"), tr("Title")},
                     {QStringLiteral("default"), tr("Agenda")},
                     {QStringLiteral("maxLength"), 40}}},
        {QStringLiteral("days"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                     {QStringLiteral("title"), tr("Days")},
                     {QStringLiteral("description"), tr("How many days to list.")},
                     {QStringLiteral("minimum"), 1},
                     {QStringLiteral("maximum"), 14},
                     {QStringLiteral("default"), 7}}},
    };
}

} // namespace

namespace WidgetCatalog {

QVector<WidgetDescriptor> all()
{
    // Ordered as the picker shows them. Minimums are what the grid refuses to go
    // below; the default size is what a new card starts at. Keep these aligned
    // with the QML delegates in qml/widgets/.
    return {
        {QStringLiteral("clock"), tr("Clock"), 2, 1, 3, 2, clockSchema()},
        {QStringLiteral("todo"), tr("Todo"), 3, 3, 3, 6, todoSchema()},
        {QStringLiteral("shortcuts"), tr("Shortcuts"), 3, 2, 3, 8, shortcutsSchema()},
        {QStringLiteral("notes"), tr("Notes"), 3, 3, 3, 4, notesSchema()},
        // Calendar is the month card (U5): a 7x6 grid plus a footer needs four rows
        // at least, and five rows at the default size keeps 13 px day numbers legible.
        {QStringLiteral("calendar"), tr("Calendar"), 3, 3, 3, 5, calendarSchema()},
        {QStringLiteral("agenda"), tr("Agenda"), 3, 3, 3, 6, agendaSchema()},
    };
}

const WidgetDescriptor *find(const QString &type)
{
    // A function-local static keeps the addresses stable for callers that hold a
    // pointer; the catalogue is immutable.
    static const QVector<WidgetDescriptor> descriptors = all();
    for (const WidgetDescriptor &descriptor : descriptors) {
        if (descriptor.type == type)
            return &descriptor;
    }
    return nullptr;
}

const SettingsSchema *schemaFor(const QString &type)
{
    // QMap is node-based, so a pointer handed out earlier stays valid when
    // another type is parsed later.
    static QMap<QString, SettingsSchema> parsed;
    const WidgetDescriptor *descriptor = find(type);
    if (!descriptor)
        return nullptr;

    auto it = parsed.find(type);
    if (it == parsed.end())
        it = parsed.insert(type, SettingsSchema::parse(descriptor->settingsSchema));
    return it->isValid() ? &it.value() : nullptr;
}

} // namespace WidgetCatalog
