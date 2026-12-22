#pragma once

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
};

namespace WidgetCatalog {

QVector<WidgetDescriptor> all();

// Null when the type is not built in. Callers must handle that rather than
// inventing a one-cell fallback.
const WidgetDescriptor *find(const QString &type);

} // namespace WidgetCatalog
