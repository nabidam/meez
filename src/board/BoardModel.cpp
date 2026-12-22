#include "board/BoardModel.h"

BoardModel::BoardModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int BoardModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_widgets.size();
}

QVariant BoardModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_widgets.size())
        return {};

    const WidgetInstance &widget = m_widgets.at(index.row());
    switch (role) {
    case IdRole:
        return widget.id;
    case TypeRole:
        return widget.type;
    case ColRole:
        return widget.col;
    case RowRole:
        return widget.row;
    case ColSpanRole:
        return widget.colSpan;
    case RowSpanRole:
        return widget.rowSpan;
    default:
        return {};
    }
}

QHash<int, QByteArray> BoardModel::roleNames() const
{
    // "id" and "type" are reserved or shadowed names in QML delegates; the roles
    // are namespaced so a delegate can use `required property` safely.
    return {
        {IdRole, "widgetId"},
        {TypeRole, "widgetType"},
        {ColRole, "col"},
        {RowRole, "row"},
        {ColSpanRole, "colSpan"},
        {RowSpanRole, "rowSpan"},
    };
}

void BoardModel::setLayout(const QJsonArray &layout)
{
    beginResetModel();
    m_widgets.clear();
    m_widgets.reserve(layout.size());
    for (const QJsonValue &value : layout) {
        if (!value.isObject())
            continue;
        const QJsonObject object = value.toObject();
        WidgetInstance widget;
        widget.id = object.value(QStringLiteral("id")).toString();
        widget.type = object.value(QStringLiteral("type")).toString();
        widget.col = object.value(QStringLiteral("col")).toInt();
        widget.row = object.value(QStringLiteral("row")).toInt();
        widget.colSpan = qMax(1, object.value(QStringLiteral("colSpan")).toInt(1));
        widget.rowSpan = qMax(1, object.value(QStringLiteral("rowSpan")).toInt(1));
        widget.settings = object.value(QStringLiteral("settings")).toObject();
        if (!widget.type.isEmpty())
            m_widgets.append(widget);
    }
    endResetModel();
}
