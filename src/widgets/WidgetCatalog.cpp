#include "widgets/WidgetCatalog.h"

#include <QCoreApplication>

namespace WidgetCatalog {

QVector<WidgetDescriptor> all()
{
    // Ordered as the picker shows them. Minimums are what the grid refuses to go
    // below; the default size is what a new card starts at. Keep these aligned
    // with the QML delegates in qml/widgets/.
    return {
        {QStringLiteral("clock"), QCoreApplication::translate("WidgetCatalog", "Clock"),
         2, 1, 3, 2},
        {QStringLiteral("todo"), QCoreApplication::translate("WidgetCatalog", "Todo"),
         3, 3, 3, 6},
        {QStringLiteral("shortcuts"),
         QCoreApplication::translate("WidgetCatalog", "Shortcuts"), 3, 2, 3, 8},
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

} // namespace WidgetCatalog
