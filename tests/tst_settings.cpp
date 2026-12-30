#include "board/BoardModel.h"
#include "widgets/SettingsSchema.h"
#include "widgets/WidgetCatalog.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QtTest>

// The schema-lite from docs/13-plugin-platform.md section 7: parsing, defaults,
// required values, invalid enum/colour/number input, and the guarantee that an
// unknown key already in config.json survives a save.
class TestSettings : public QObject
{
    Q_OBJECT

private slots:
    void parsesEverySupportedType();
    void rejectsUnsupportedTypesAndBadDefaults();
    void resolvesDefaultsWithoutMutatingStoredValues();
    void requiredValuesMustBePresent();
    void invalidValuesAreReported();
    void unknownKeysSurviveABoardSave();
    void boardResolvesBuiltInDefaults();
    void builtInSchemasAreValid();
    void builtInDefaultsReproduceTodaysOutput();
    void notesAndAgendaSchemasMatchThePlan();
    void calendarSchemaMatchesThePlan();
    void weatherSchemaMatchesThePlan();
    void commandSchemaMatchesThePlan();
    void launcherSchemaMatchesThePlan();
};

namespace {

QJsonObject typedSchema()
{
    return QJsonObject{
        {QStringLiteral("name"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                     {QStringLiteral("title"), QStringLiteral("Name")},
                     {QStringLiteral("default"), QStringLiteral("hello")},
                     {QStringLiteral("maxLength"), 12}}},
        {QStringLiteral("ratio"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("number")},
                     {QStringLiteral("minimum"), 0.5},
                     {QStringLiteral("maximum"), 2.0}}},
        {QStringLiteral("columns"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                     {QStringLiteral("minimum"), 1},
                     {QStringLiteral("maximum"), 6},
                     {QStringLiteral("default"), 3}}},
        {QStringLiteral("enabled"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("boolean")},
                     {QStringLiteral("default"), false}}},
        {QStringLiteral("units"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("enum")},
                     {QStringLiteral("values"),
                      QJsonArray{QStringLiteral("metric"), QStringLiteral("imperial")}},
                     {QStringLiteral("default"), QStringLiteral("metric")}}},
        {QStringLiteral("accent"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("color")},
                     {QStringLiteral("default"), QStringLiteral("#8ab4ff")}}},
        {QStringLiteral("application"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("app")}}},
    };
}

} // namespace

void TestSettings::parsesEverySupportedType()
{
    const SettingsSchema schema = SettingsSchema::parse(typedSchema());
    QVERIFY2(schema.isValid(), qPrintable(schema.errors().join(QStringLiteral("; "))));
    QCOMPARE(schema.fields().size(), 7);

    const SettingsField *name = schema.field(QStringLiteral("name"));
    QVERIFY(name);
    QCOMPARE(name->type, SettingsField::String);
    QCOMPARE(name->maxLength, 12);
    QCOMPARE(name->defaultValue.toString(), QStringLiteral("hello"));

    const SettingsField *ratio = schema.field(QStringLiteral("ratio"));
    QVERIFY(ratio);
    QCOMPARE(ratio->type, SettingsField::Number);
    QVERIFY(ratio->hasMinimum);
    QVERIFY(ratio->hasMaximum);
    QVERIFY(ratio->defaultValue.isUndefined());

    const SettingsField *columns = schema.field(QStringLiteral("columns"));
    QVERIFY(columns);
    QCOMPARE(columns->type, SettingsField::Integer);
    QCOMPARE(columns->defaultValue.toInt(), 3);

    const SettingsField *units = schema.field(QStringLiteral("units"));
    QVERIFY(units);
    QCOMPARE(units->type, SettingsField::Enum);
    QCOMPARE(units->values,
             QStringList({QStringLiteral("metric"), QStringLiteral("imperial")}));

    const SettingsField *accent = schema.field(QStringLiteral("accent"));
    QVERIFY(accent);
    QCOMPARE(accent->type, SettingsField::Color);

    const SettingsField *application = schema.field(QStringLiteral("application"));
    QVERIFY(application);
    QCOMPARE(application->type, SettingsField::Application);
    QVERIFY(application->defaultValue.isUndefined());

    // The form shape only carries what the field uses.
    const QVariantList form = schema.toVariantList();
    QCOMPARE(form.size(), 7);
    QVariantMap nameField;
    for (const QVariant &entry : form) {
        if (entry.toMap().value(QStringLiteral("key")).toString() == QLatin1String("name"))
            nameField = entry.toMap();
    }
    QVERIFY(!nameField.isEmpty());
    QCOMPARE(nameField.value(QStringLiteral("title")).toString(), QStringLiteral("Name"));
    QCOMPARE(nameField.value(QStringLiteral("maxLength")).toInt(), 12);
    QVERIFY(!nameField.contains(QStringLiteral("minimum")));
}

void TestSettings::rejectsUnsupportedTypesAndBadDefaults()
{
    // An "object" type is outside the subset: refuse rather than guess.
    const SettingsSchema unsupported = SettingsSchema::parse(QJsonObject{
        {QStringLiteral("thing"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("object")}}}});
    QVERIFY(!unsupported.isValid());
    QCOMPARE(unsupported.fields().size(), 0);

    // An enum with no values cannot be edited.
    const SettingsSchema emptyEnum = SettingsSchema::parse(QJsonObject{
        {QStringLiteral("mode"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("enum")},
                     {QStringLiteral("values"), QJsonArray{}}}}});
    QVERIFY(!emptyEnum.isValid());

    // A default that the field itself would reject is a schema bug.
    const SettingsSchema badDefault = SettingsSchema::parse(QJsonObject{
        {QStringLiteral("units"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("enum")},
                     {QStringLiteral("values"), QJsonArray{QStringLiteral("metric")}},
                     {QStringLiteral("default"), QStringLiteral("parsecs")}}}});
    QVERIFY(!badDefault.isValid());

    const SettingsSchema badColour = SettingsSchema::parse(QJsonObject{
        {QStringLiteral("accent"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("color")},
                     {QStringLiteral("default"), QStringLiteral("blue")}}}});
    QVERIFY(!badColour.isValid());

    const SettingsSchema invertedRange = SettingsSchema::parse(QJsonObject{
        {QStringLiteral("columns"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                     {QStringLiteral("minimum"), 6},
                     {QStringLiteral("maximum"), 2}}}});
    QVERIFY(!invertedRange.isValid());
}

void TestSettings::resolvesDefaultsWithoutMutatingStoredValues()
{
    const SettingsSchema schema = SettingsSchema::parse(typedSchema());
    QVERIFY(schema.isValid());

    const QJsonObject stored{{QStringLiteral("units"), QStringLiteral("imperial")},
                             {QStringLiteral("legacy"), 7}};
    const QJsonObject original = stored;

    const QJsonObject resolved = schema.resolved(stored);

    // Defaults fill the gaps; a stored value wins; an unknown key is untouched.
    QCOMPARE(resolved.value(QStringLiteral("name")).toString(), QStringLiteral("hello"));
    QCOMPARE(resolved.value(QStringLiteral("columns")).toInt(), 3);
    QCOMPARE(resolved.value(QStringLiteral("units")).toString(), QStringLiteral("imperial"));
    QCOMPARE(resolved.value(QStringLiteral("legacy")).toInt(), 7);
    QVERIFY(!resolved.contains(QStringLiteral("ratio"))); // no default, not stored

    // Resolution is a read: the input object does not grow defaults.
    QCOMPARE(stored, original);

    // An invalid stored value falls back to the default instead of surfacing.
    const QJsonObject invalid{{QStringLiteral("units"), QStringLiteral("parsecs")}};
    QCOMPARE(schema.resolved(invalid).value(QStringLiteral("units")).toString(),
             QStringLiteral("metric"));

    // The defaults object never contains a field that has none.
    const QJsonObject defaults = schema.defaults();
    QVERIFY(!defaults.contains(QStringLiteral("ratio")));
    QCOMPARE(defaults.value(QStringLiteral("accent")).toString(), QStringLiteral("#8ab4ff"));
}

void TestSettings::requiredValuesMustBePresent()
{
    const SettingsSchema schema = SettingsSchema::parse(QJsonObject{
        {QStringLiteral("location"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                     {QStringLiteral("required"), true}}}});
    QVERIFY(schema.isValid());

    const QVariantMap missing = schema.errorsFor(QVariantMap{});
    QVERIFY(missing.contains(QStringLiteral("location")));

    const QVariantMap blank = schema.errorsFor(
        QVariantMap{{QStringLiteral("location"), QString()}});
    QVERIFY(blank.contains(QStringLiteral("location")));

    const QVariantMap filled = schema.errorsFor(
        QVariantMap{{QStringLiteral("location"), QStringLiteral("Tehran")}});
    QVERIFY(filled.isEmpty());

    // A required field with a default is satisfied by the default.
    const SettingsSchema withDefault = SettingsSchema::parse(QJsonObject{
        {QStringLiteral("title"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("string")},
                     {QStringLiteral("required"), true},
                     {QStringLiteral("default"), QStringLiteral("Todo")}}}});
    QVERIFY(withDefault.isValid());
    QVERIFY(withDefault.errorsFor(QVariantMap{}).isEmpty());
}

void TestSettings::invalidValuesAreReported()
{
    const SettingsSchema schema = SettingsSchema::parse(typedSchema());
    QVERIFY(schema.isValid());

    QVERIFY(!schema.errorFor(QStringLiteral("units"),
                             QStringLiteral("parsecs")).isEmpty());
    QVERIFY(!schema.errorFor(QStringLiteral("accent"),
                             QStringLiteral("#12345")).isEmpty());
    QVERIFY(!schema.errorFor(QStringLiteral("accent"),
                             QStringLiteral("8ab4ff")).isEmpty());
    QVERIFY(schema.errorFor(QStringLiteral("accent"),
                            QStringLiteral("#8AB4FF")).isEmpty());
    QVERIFY(!schema.errorFor(QStringLiteral("ratio"), 0.25).isEmpty());
    QVERIFY(!schema.errorFor(QStringLiteral("ratio"), 2.5).isEmpty());
    QVERIFY(schema.errorFor(QStringLiteral("ratio"), 1.5).isEmpty());
    QVERIFY(!schema.errorFor(QStringLiteral("columns"), 2.5).isEmpty());
    QVERIFY(!schema.errorFor(QStringLiteral("columns"), 7).isEmpty());
    QVERIFY(schema.errorFor(QStringLiteral("columns"), 4).isEmpty());
    QVERIFY(!schema.errorFor(QStringLiteral("name"),
                             QString(20, QLatin1Char('x'))).isEmpty());
    QVERIFY(!schema.errorFor(QStringLiteral("enabled"), QStringLiteral("yes")).isEmpty());
    QVERIFY(!schema.errorFor(QStringLiteral("nope"), 1).isEmpty());

    // A save with any invalid value changes nothing and yields no object.
    bool ok = true;
    QVERIFY(schema.sanitize(QJsonObject{{QStringLiteral("columns"), 9}}, {}, &ok).isEmpty());
    QVERIFY(!ok);
}

void TestSettings::unknownKeysSurviveABoardSave()
{
    BoardModel board;
    board.setLayout({QJsonObject{
        {QStringLiteral("id"), QStringLiteral("w_clock")},
        {QStringLiteral("type"), QStringLiteral("clock")},
        {QStringLiteral("col"), 0},
        {QStringLiteral("row"), 0},
        {QStringLiteral("colSpan"), 4},
        {QStringLiteral("rowSpan"), 2},
        {QStringLiteral("settings"),
         QJsonObject{{QStringLiteral("seconds"), false},
                     {QStringLiteral("legacy_tz"), QStringLiteral("UTC-3")}}}}});

    QVERIFY(board.setWidgetSettings(
        0, QVariantMap{{QStringLiteral("format"), QStringLiteral("12h")},
                       {QStringLiteral("seconds"), true},
                       {QStringLiteral("calendar"), QStringLiteral("jalali")}}));

    const QJsonObject saved =
        board.widgetAt(0).value(QStringLiteral("settings")).toJsonObject();
    QCOMPARE(saved.value(QStringLiteral("format")).toString(), QStringLiteral("12h"));
    QCOMPARE(saved.value(QStringLiteral("seconds")).toBool(), true);
    QCOMPARE(saved.value(QStringLiteral("calendar")).toString(), QStringLiteral("jalali"));
    // Keys the form never showed are kept, not dropped by whole-object replace.
    QCOMPARE(saved.value(QStringLiteral("legacy_tz")).toString(), QStringLiteral("UTC-3"));
}

void TestSettings::boardResolvesBuiltInDefaults()
{
    BoardModel board;
    board.setLayout({QJsonObject{
        {QStringLiteral("id"), QStringLiteral("w_clock")},
        {QStringLiteral("type"), QStringLiteral("clock")},
        {QStringLiteral("col"), 0},
        {QStringLiteral("row"), 0},
        {QStringLiteral("colSpan"), 4},
        {QStringLiteral("rowSpan"), 2},
        {QStringLiteral("settings"), QJsonObject{}}}});

    // The role resolves the clock's defaults without writing them.
    const QVariantMap resolved =
        board.data(board.index(0, 0), BoardModel::SettingsRole).toMap();
    QCOMPARE(resolved.value(QStringLiteral("format")).toString(), QStringLiteral("24h"));
    QCOMPARE(resolved.value(QStringLiteral("seconds")).toBool(), true);
    QCOMPARE(resolved.value(QStringLiteral("calendar")).toString(), QStringLiteral("both"));
    QVERIFY(board.widgetAt(0).value(QStringLiteral("settings")).toJsonObject().isEmpty());

    const QVariantList fields = board.settingsFields(0);
    QCOMPARE(fields.size(), 3);
    const QVariantMap values = board.settingsValues(0);
    QCOMPARE(values.value(QStringLiteral("format")).toString(), QStringLiteral("24h"));

    // A card whose type the catalog does not know has no form and no schema.
    BoardModel unknown;
    unknown.setLayout({QJsonObject{{QStringLiteral("id"), QStringLiteral("w_x")},
                                   {QStringLiteral("type"), QStringLiteral("mystery")},
                                   {QStringLiteral("col"), 0},
                                   {QStringLiteral("row"), 0},
                                   {QStringLiteral("colSpan"), 2},
                                   {QStringLiteral("rowSpan"), 1},
                                   {QStringLiteral("settings"), QJsonObject{}}}});
    QVERIFY(unknown.settingsFields(0).isEmpty());
    QVERIFY(unknown.settingsErrors(0, QVariantMap{}).isEmpty());
}

void TestSettings::builtInSchemasAreValid()
{
    for (const WidgetDescriptor &descriptor : WidgetCatalog::all()) {
        const SettingsSchema *schema = WidgetCatalog::schemaFor(descriptor.type);
        QVERIFY2(schema, qPrintable(descriptor.type));
        QVERIFY2(schema->isValid(), qPrintable(schema->errors().join(QStringLiteral("; "))));
        QVERIFY(!schema->fields().isEmpty());
    }

    const SettingsSchema *shortcuts = WidgetCatalog::schemaFor(QStringLiteral("shortcuts"));
    QVERIFY(shortcuts);
    const SettingsField *columns = shortcuts->field(QStringLiteral("columns"));
    QVERIFY(columns);
    QCOMPARE(columns->type, SettingsField::Integer);
    QCOMPARE(columns->minimum, 2.0);
    QCOMPARE(columns->maximum, 6.0);
    // No default: an unset column count keeps the automatic grid.
    QVERIFY(columns->defaultValue.isUndefined());

    QVERIFY(!WidgetCatalog::schemaFor(QStringLiteral("not-a-widget")));
}

void TestSettings::builtInDefaultsReproduceTodaysOutput()
{
    // The M1 board was a 24-hour clock with seconds and both calendars. Saying it
    // here means a default change has to be a deliberate doc change too.
    const SettingsSchema *clock = WidgetCatalog::schemaFor(QStringLiteral("clock"));
    QVERIFY(clock);
    QCOMPARE(clock->defaults().value(QStringLiteral("format")).toString(),
             QStringLiteral("24h"));
    QCOMPARE(clock->defaults().value(QStringLiteral("seconds")).toBool(), true);
    QCOMPARE(clock->defaults().value(QStringLiteral("calendar")).toString(),
             QStringLiteral("both"));

    const SettingsSchema *todo = WidgetCatalog::schemaFor(QStringLiteral("todo"));
    QVERIFY(todo);
    QCOMPARE(todo->defaults().value(QStringLiteral("title")).toString(),
             QStringLiteral("Todo"));
    QCOMPARE(todo->defaults().value(QStringLiteral("showCompleted")).toBool(), true);

    const SettingsSchema *shortcuts = WidgetCatalog::schemaFor(QStringLiteral("shortcuts"));
    QVERIFY(shortcuts);
    QCOMPARE(shortcuts->defaults().value(QStringLiteral("title")).toString(),
             QStringLiteral("Apps"));
    QVERIFY(!shortcuts->defaults().contains(QStringLiteral("columns")));
}

void TestSettings::notesAndAgendaSchemasMatchThePlan()
{
    // U4/R9 and PLAN §4: the Agenda card's only settings are a title and a 1–14
    // day window that defaults to a week. Pinned exactly, so an extra field or a
    // changed default is a deliberate spec change and never a quiet one.
    const SettingsSchema *agenda = WidgetCatalog::schemaFor(QStringLiteral("agenda"));
    QVERIFY(agenda);
    QCOMPARE(agenda->fields().size(), 2);

    QStringList keys;
    for (const SettingsField &field : agenda->fields())
        keys.append(field.key);
    keys.sort();
    QCOMPARE(keys, (QStringList{QStringLiteral("days"), QStringLiteral("title")}));

    const SettingsField *title = agenda->field(QStringLiteral("title"));
    QVERIFY(title);
    QCOMPARE(title->type, SettingsField::String);
    QCOMPARE(title->title, QStringLiteral("Title"));
    QCOMPARE(title->defaultValue.toString(), QStringLiteral("Agenda"));
    QCOMPARE(title->maxLength, 40);
    QVERIFY(!title->required);

    const SettingsField *days = agenda->field(QStringLiteral("days"));
    QVERIFY(days);
    QCOMPARE(days->type, SettingsField::Integer);
    QCOMPARE(days->title, QStringLiteral("Days"));
    QVERIFY(days->hasMinimum);
    QCOMPARE(days->minimum, 1.0);
    QVERIFY(days->hasMaximum);
    QCOMPARE(days->maximum, 14.0);
    QCOMPARE(days->defaultValue.toInt(), 7);

    // The bounds are enforced, not decorative: the edge values pass, one past
    // either edge is refused with a message the generated form can show.
    QVERIFY(agenda->errorFor(QStringLiteral("days"), 1).isEmpty());
    QVERIFY(agenda->errorFor(QStringLiteral("days"), 14).isEmpty());
    QVERIFY(!agenda->errorFor(QStringLiteral("days"), 0).isEmpty());
    QVERIFY(!agenda->errorFor(QStringLiteral("days"), 15).isEmpty());
    QVERIFY(!agenda->errorFor(QStringLiteral("days"), 7.5).isEmpty());
    QVERIFY(!agenda->errorFor(QStringLiteral("title"),
                              QString(41, QLatin1Char('x'))).isEmpty());
    QVERIFY(agenda->errorFor(QStringLiteral("title"),
                             QString(40, QLatin1Char('x'))).isEmpty());

    // What a fresh card resolves to without writing anything to config.json.
    const QJsonObject agendaDefaults = agenda->defaults();
    QCOMPARE(agendaDefaults.value(QStringLiteral("days")).toInt(), 7);
    QCOMPARE(agendaDefaults.value(QStringLiteral("title")).toString(),
             QStringLiteral("Agenda"));

    // The Notes card keeps one field, its title, defaulting to Notes.
    const SettingsSchema *notes = WidgetCatalog::schemaFor(QStringLiteral("notes"));
    QVERIFY(notes);
    QCOMPARE(notes->fields().size(), 1);
    const SettingsField *notesTitle = notes->field(QStringLiteral("title"));
    QVERIFY(notesTitle);
    QCOMPARE(notesTitle->type, SettingsField::String);
    QCOMPARE(notesTitle->defaultValue.toString(), QStringLiteral("Notes"));
    QCOMPARE(notes->defaults().value(QStringLiteral("title")).toString(),
             QStringLiteral("Notes"));
}

void TestSettings::weatherSchemaMatchesThePlan()
{
    // R3 and PLAN §4 "Weather card": one location per card and nothing global.
    // Metric only, so there is no unit field; the label is a 40-character name
    // and both coordinates are bounded, with the empty defaults meaning "no
    // location configured yet".
    const SettingsSchema *weather = WidgetCatalog::schemaFor(QStringLiteral("weather"));
    QVERIFY(weather);

    QStringList keys;
    for (const SettingsField &field : weather->fields())
        keys.append(field.key);
    keys.sort();
    QCOMPARE(keys, (QStringList{QStringLiteral("label"), QStringLiteral("latitude"),
                                QStringLiteral("longitude")}));
    QCOMPARE(weather->fields().size(), 3);

    const SettingsField *label = weather->field(QStringLiteral("label"));
    QVERIFY(label);
    QCOMPARE(label->type, SettingsField::String);
    QCOMPARE(label->title, QStringLiteral("Label"));
    QCOMPARE(label->maxLength, 40);
    QVERIFY(!label->required);
    QVERIFY(label->defaultValue.isUndefined());

    const SettingsField *latitude = weather->field(QStringLiteral("latitude"));
    QVERIFY(latitude);
    QCOMPARE(latitude->type, SettingsField::Number);
    QCOMPARE(latitude->title, QStringLiteral("Latitude"));
    QVERIFY(latitude->hasMinimum);
    QCOMPARE(latitude->minimum, -90.0);
    QVERIFY(latitude->hasMaximum);
    QCOMPARE(latitude->maximum, 90.0);
    QVERIFY(latitude->defaultValue.isUndefined());

    const SettingsField *longitude = weather->field(QStringLiteral("longitude"));
    QVERIFY(longitude);
    QCOMPARE(longitude->type, SettingsField::Number);
    QCOMPARE(longitude->title, QStringLiteral("Longitude"));
    QVERIFY(longitude->hasMinimum);
    QCOMPARE(longitude->minimum, -180.0);
    QVERIFY(longitude->hasMaximum);
    QCOMPARE(longitude->maximum, 180.0);
    QVERIFY(longitude->defaultValue.isUndefined());

    // The bounds are enforced by the generated form, not just documented.
    QVERIFY(weather->errorFor(QStringLiteral("latitude"), -90).isEmpty());
    QVERIFY(weather->errorFor(QStringLiteral("latitude"), 90).isEmpty());
    QVERIFY(!weather->errorFor(QStringLiteral("latitude"), 91).isEmpty());
    QVERIFY(!weather->errorFor(QStringLiteral("latitude"), -91).isEmpty());
    QVERIFY(weather->errorFor(QStringLiteral("longitude"), -180).isEmpty());
    QVERIFY(weather->errorFor(QStringLiteral("longitude"), 180).isEmpty());
    QVERIFY(!weather->errorFor(QStringLiteral("longitude"), 181).isEmpty());
    QVERIFY(!weather->errorFor(QStringLiteral("longitude"), -181).isEmpty());
    QVERIFY(!weather->errorFor(QStringLiteral("label"),
                               QString(41, QLatin1Char('x'))).isEmpty());
    QVERIFY(weather->errorFor(QStringLiteral("label"),
                              QString(40, QLatin1Char('x'))).isEmpty());

    // A fresh card has no location and therefore resolves to empty settings.
    const QJsonObject defaults = weather->defaults();
    QVERIFY(defaults.isEmpty());
}

void TestSettings::commandSchemaMatchesThePlan()
{
    // R5/U2: one command string, its interval and its format. The command cap is
    // 1024 UTF-8 bytes, the same measure CommandService::validateCommand uses, so
    // a Persian command the service would refuse is refused here first and the
    // form never saves a value the card cannot run.
    const SettingsSchema *command = WidgetCatalog::schemaFor(QStringLiteral("command"));
    QVERIFY(command);

    QStringList keys;
    for (const SettingsField &field : command->fields())
        keys.append(field.key);
    keys.sort();
    QCOMPARE(keys, (QStringList{QStringLiteral("command"), QStringLiteral("format"),
                                QStringLiteral("interval")}));

    const SettingsField *text = command->field(QStringLiteral("command"));
    QVERIFY(text);
    QCOMPARE(text->type, SettingsField::String);
    QCOMPARE(text->title, QStringLiteral("Command"));
    QVERIFY(!text->required);
    QVERIFY(text->defaultValue.isUndefined());
    QCOMPARE(text->maxBytes, 1024);
    QCOMPARE(text->maxLength, -1); // one cap, measured in bytes

    const SettingsField *interval = command->field(QStringLiteral("interval"));
    QVERIFY(interval);
    QCOMPARE(interval->type, SettingsField::Integer);
    QCOMPARE(interval->minimum, 30.0);
    QCOMPARE(interval->maximum, 86400.0);
    QCOMPARE(interval->defaultValue.toInt(), 300);

    const SettingsField *format = command->field(QStringLiteral("format"));
    QVERIFY(format);
    QCOMPARE(format->type, SettingsField::Enum);
    QCOMPARE(format->values, (QStringList{QStringLiteral("text"), QStringLiteral("json")}));
    QCOMPARE(format->defaultValue.toString(), QStringLiteral("text"));

    // 1024 bytes pass and one more is refused; 600 Persian digits are 600
    // characters but 1200 bytes, which is the case the UTF-16 count let through.
    QVERIFY(command->errorFor(QStringLiteral("command"),
                              QString(1024, QLatin1Char('x'))).isEmpty());
    QVERIFY(!command->errorFor(QStringLiteral("command"),
                               QString(1025, QLatin1Char('x'))).isEmpty());
    QVERIFY(command->errorFor(QStringLiteral("command"),
                              QString(512, QChar(0x06F1))).isEmpty());
    QCOMPARE(QString(600, QChar(0x06F1)).toUtf8().size(), 1200);
    const QString refused = command->errorFor(QStringLiteral("command"),
                                              QString(600, QChar(0x06F1)));
    QVERIFY(!refused.isEmpty());

    // The save boundary refuses it too: BoardModel::setWidgetSettings() would
    // return false and the form would show this sentence, not save silently.
    bool ok = true;
    command->sanitize(QJsonObject{{QStringLiteral("command"), QString(600, QChar(0x06F1))}},
                      QJsonObject{}, &ok);
    QVERIFY(!ok);
    ok = true;
    command->sanitize(QJsonObject{{QStringLiteral("command"), QStringLiteral("printf ok")}},
                      QJsonObject{}, &ok);
    QVERIFY(ok);
}

void TestSettings::calendarSchemaMatchesThePlan()
{
    // R10 and PLAN §4 "Settings panel": Calendar exposes exactly one setting, the
    // calendar system, defaulting to `auto`. There is no title field on purpose:
    // Notes and Agenda have one because their header is a title, while the month
    // card's header is the month label flanked by the navigation buttons. Pinned
    // exactly, so a second field is a deliberate spec change and never quiet.
    const SettingsSchema *calendar = WidgetCatalog::schemaFor(QStringLiteral("calendar"));
    QVERIFY(calendar);
    QCOMPARE(calendar->fields().size(), 1);
    QVERIFY(!calendar->field(QStringLiteral("title")));

    QStringList keys;
    for (const SettingsField &field : calendar->fields())
        keys.append(field.key);
    QCOMPARE(keys, QStringList{QStringLiteral("system")});

    const SettingsField *system = calendar->field(QStringLiteral("system"));
    QVERIFY(system);
    QCOMPARE(system->type, SettingsField::Enum);
    QCOMPARE(system->title, QStringLiteral("Calendar system"));
    QCOMPARE(system->values,
             (QStringList{QStringLiteral("auto"), QStringLiteral("gregorian"),
                          QStringLiteral("jalali")}));
    QCOMPARE(system->defaultValue.toString(), QStringLiteral("auto"));
    QVERIFY(!system->required);

    // The three documented values pass and anything else is refused with a message
    // the generated form can show; `auto` is the resolved default, not a write.
    QVERIFY(calendar->errorFor(QStringLiteral("system"), QStringLiteral("auto")).isEmpty());
    QVERIFY(calendar->errorFor(QStringLiteral("system"),
                               QStringLiteral("gregorian")).isEmpty());
    QVERIFY(calendar->errorFor(QStringLiteral("system"), QStringLiteral("jalali")).isEmpty());
    QVERIFY(!calendar->errorFor(QStringLiteral("system"), QStringLiteral("hijri")).isEmpty());
    QVERIFY(!calendar->errorFor(QStringLiteral("system"), QStringLiteral("")).isEmpty());

    const QJsonObject defaults = calendar->defaults();
    QCOMPARE(defaults.value(QStringLiteral("system")).toString(), QStringLiteral("auto"));
    QCOMPARE(defaults.size(), 1);

    // A fresh card resolves to `auto` without writing it, and a stored value wins.
    QCOMPARE(calendar->resolved(QJsonObject{}).value(QStringLiteral("system")).toString(),
             QStringLiteral("auto"));
    QCOMPARE(calendar->resolved(QJsonObject{{QStringLiteral("system"),
                                             QStringLiteral("jalali")}})
                 .value(QStringLiteral("system"))
                 .toString(),
             QStringLiteral("jalali"));
    // An invalid stored value falls back to the default instead of reaching the
    // card, so the month view never asks for an unknown calendar.
    QCOMPARE(calendar->resolved(QJsonObject{{QStringLiteral("system"),
                                             QStringLiteral("hijri")}})
                 .value(QStringLiteral("system"))
                 .toString(),
             QStringLiteral("auto"));

    // The picker entry exists and carries the same schema the form reads.
    const WidgetDescriptor *descriptor = WidgetCatalog::find(QStringLiteral("calendar"));
    QVERIFY(descriptor);
    QCOMPARE(descriptor->name, QStringLiteral("Calendar"));
    QVERIFY(descriptor->minColSpan <= descriptor->colSpan);
    QVERIFY(descriptor->minRowSpan <= descriptor->rowSpan);
    // The picker entry carries the same one-field schema the generated form reads,
    // so a setting can never exist in one place and not the other.
    const QJsonObject pickerSchema = descriptor->settingsSchema;
    QCOMPARE(pickerSchema.keys(), QStringList{QStringLiteral("system")});
    const QJsonObject pickerSystem = pickerSchema.value(QStringLiteral("system")).toObject();
    QCOMPARE(pickerSystem.value(QStringLiteral("type")).toString(), QStringLiteral("enum"));
    QCOMPARE(pickerSystem.value(QStringLiteral("title")).toString(), QStringLiteral("Calendar system"));
    QCOMPARE(pickerSystem.value(QStringLiteral("default")).toString(), QStringLiteral("auto"));
    QCOMPARE(pickerSystem.value(QStringLiteral("values")).toArray(),
             (QJsonArray{QStringLiteral("auto"), QStringLiteral("gregorian"),
                         QStringLiteral("jalali")}));
}

void TestSettings::launcherSchemaMatchesThePlan()
{
    // One tile, one app or command. The app field is a .desktop id rendered
    // as an installed-application picker; an invalid id is refused by the schema
    // before it reaches the card.
    const SettingsSchema *launcher = WidgetCatalog::schemaFor(QStringLiteral("launcher"));
    QVERIFY(launcher);
    QCOMPARE(launcher->fields().size(), 9);

    QStringList keys;
    for (const SettingsField &field : launcher->fields())
        keys.append(field.key);
    keys.sort();
    QCOMPARE(keys, (QStringList{QStringLiteral("app"),
                                QStringLiteral("command"),
                                QStringLiteral("confirm"),
                                QStringLiteral("icon"),
                                QStringLiteral("label"),
                                QStringLiteral("terminal"),
                                QStringLiteral("workingDirectory"),
                                QStringLiteral("workspace"),
                                QStringLiteral("workspaceMode")}));

    const SettingsField *app = launcher->field(QStringLiteral("app"));
    QVERIFY(app);
    QCOMPARE(app->type, SettingsField::Application);
    QCOMPARE(app->title, QStringLiteral("Application"));
    QVERIFY(!app->required);
    QVERIFY(app->defaultValue.isUndefined());
    QVERIFY(launcher->errorFor(QStringLiteral("app"), QStringLiteral("")).isEmpty());
    QVERIFY(launcher->errorFor(QStringLiteral("app"),
                               QStringLiteral("firefox.desktop")).isEmpty());
    QVERIFY(launcher->errorFor(QStringLiteral("app"),
                               QStringLiteral("org.example.Thing.desktop")).isEmpty());
    QVERIFY(!launcher->errorFor(QStringLiteral("app"), QStringLiteral("firefox")).isEmpty());
    QVERIFY(!launcher->errorFor(QStringLiteral("app"),
                                QStringLiteral("../evil.desktop")).isEmpty());
    QVERIFY(!launcher->errorFor(QStringLiteral("app"), QJsonValue(3)).isEmpty());

    const SettingsField *command = launcher->field(QStringLiteral("command"));
    QVERIFY(command);
    QCOMPARE(command->type, SettingsField::String);
    QCOMPARE(command->maxBytes, 1024);
    QVERIFY(command->defaultValue.isUndefined());

    const SettingsField *workspaceMode = launcher->field(QStringLiteral("workspaceMode"));
    QVERIFY(workspaceMode);
    QCOMPARE(workspaceMode->type, SettingsField::Enum);
    QCOMPARE(workspaceMode->values,
             (QStringList{QStringLiteral("new"), QStringLiteral("current"),
                          QStringLiteral("named")}));
    QCOMPARE(workspaceMode->defaultValue.toString(), QStringLiteral("new"));

    const SettingsField *terminal = launcher->field(QStringLiteral("terminal"));
    QVERIFY(terminal);
    QCOMPARE(terminal->defaultValue.toBool(), false);
    const SettingsField *confirm = launcher->field(QStringLiteral("confirm"));
    QVERIFY(confirm);
    QCOMPARE(confirm->defaultValue.toBool(), false);

    const QJsonObject defaults = launcher->defaults();
    QCOMPARE(defaults.size(), 3);
    QCOMPARE(defaults.value(QStringLiteral("workspaceMode")).toString(),
             QStringLiteral("new"));

    // An invalid stored id is dropped rather than reaching the card; a valid id
    // survives without being written.
    QVERIFY(!launcher->resolved(QJsonObject{{QStringLiteral("app"),
                                             QStringLiteral("not-an-id")}})
                 .contains(QStringLiteral("app")));
    QCOMPARE(launcher->resolved(QJsonObject{{QStringLiteral("app"),
                                             QStringLiteral("firefox.desktop")}})
                 .value(QStringLiteral("app"))
                 .toString(),
             QStringLiteral("firefox.desktop"));

    const WidgetDescriptor *descriptor = WidgetCatalog::find(QStringLiteral("launcher"));
    QVERIFY(descriptor);
    QCOMPARE(descriptor->name, QStringLiteral("Application Launcher"));
    QCOMPARE(descriptor->minColSpan, 2);
    QCOMPARE(descriptor->minRowSpan, 2);
    QCOMPARE(descriptor->colSpan, 3);
    QCOMPARE(descriptor->rowSpan, 2);
}

QTEST_MAIN(TestSettings)
#include "tst_settings.moc"
