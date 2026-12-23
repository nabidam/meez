#pragma once

#include "widgets/SettingsSchema.h"

#include <QJsonObject>
#include <QString>
#include <QVector>

// Built-in widget metadata: the board refuses sizes below the minimum and the
// picker starts new cards at the default size. v1 has no plugin registry; this is
// the whole catalogue (docs/06-architecture.md section 7).
struct WidgetDescriptor
{
    QString type;
    QString name;
    int minColSpan = 1;
    int minRowSpan = 1;
    int colSpan = 1;
    int rowSpan = 1;
    // The schema-lite subset from docs/13-plugin-platform.md section 7. It
    // generates the settings form and supplies every default, so a widget's QML
    // never repeats one.
    QJsonObject settingsSchema;
};

namespace WidgetCatalog {

QVector<WidgetDescriptor> all();

// Null when the type is not built in. Callers must handle that rather than
// inventing a one-cell fallback.
const WidgetDescriptor *find(const QString &type);

// Parsed settings schema for a built-in, or null when the type is unknown or its
// schema does not parse. The pointer is stable for the life of the process.
const SettingsSchema *schemaFor(const QString &type);

} // namespace WidgetCatalog
