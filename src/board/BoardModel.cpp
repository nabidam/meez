#include "board/BoardModel.h"

#include "widgets/WidgetCatalog.h"

#include <QJsonValue>
#include <QUuid>
#include <QVariantMap>

#include <algorithm>

namespace {

WidgetInstance fromJson(const QJsonObject &object)
{
    WidgetInstance widget;
    widget.id = object.value(QStringLiteral("id")).toString();
    widget.type = object.value(QStringLiteral("type")).toString();
    widget.col = object.value(QStringLiteral("col")).toInt();
    widget.row = object.value(QStringLiteral("row")).toInt();
    widget.colSpan = std::max(1, object.value(QStringLiteral("colSpan")).toInt(1));
    widget.rowSpan = std::max(1, object.value(QStringLiteral("rowSpan")).toInt(1));
    widget.settings = object.value(QStringLiteral("settings")).toObject();
    return widget;
}

QJsonObject toJson(const WidgetInstance &widget)
{
    return QJsonObject{
        {QStringLiteral("id"), widget.id},
        {QStringLiteral("type"), widget.type},
        {QStringLiteral("col"), widget.col},
        {QStringLiteral("row"), widget.row},
        {QStringLiteral("colSpan"), widget.colSpan},
        {QStringLiteral("rowSpan"), widget.rowSpan},
        {QStringLiteral("settings"), widget.settings},
    };
}

QJsonArray arrayFrom(const QVector<WidgetInstance> &widgets)
{
    QJsonArray layout;
    for (const WidgetInstance &widget : widgets)
        layout.append(toJson(widget));
    return layout;
}

QVector<WidgetInstance> widgetsFrom(const QJsonArray &layout)
{
    QVector<WidgetInstance> widgets;
    widgets.reserve(layout.size());
    for (const QJsonValue &value : layout) {
        if (!value.isObject())
            continue;
        WidgetInstance widget = fromJson(value.toObject());
        if (!widget.type.isEmpty())
            widgets.append(widget);
    }
    return widgets;
}

QString uniqueId(const QVector<WidgetInstance> &widgets, const QString &type)
{
    // The type plus a UUID suffix. 128 random bits make a removed card's id
    // effectively unrepeatable after a restart, so its old note file stays
    // untouched (R6); the current layout is checked as well.
    QString candidate;
    bool taken = true;
    while (taken) {
        candidate = QStringLiteral("w_%1_%2").arg(
            type, QUuid::createUuid().toString(QUuid::Id128));
        taken = false;
        for (const WidgetInstance &widget : widgets) {
            if (widget.id == candidate) {
                taken = true;
                break;
            }
        }
    }
    return candidate;
}

bool overlaps(int colA, int rowA, int colSpanA, int rowSpanA,
              int colB, int rowB, int colSpanB, int rowSpanB)
{
    return colA < colB + colSpanB && colB < colA + colSpanA
           && rowA < rowB + rowSpanB && rowB < rowA + rowSpanA;
}

} // namespace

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
    case SettingsRole:
        // Defaults are resolved on read, never written: opening the board or the
        // settings form cannot rewrite config.json.
        if (const SettingsSchema *schema = WidgetCatalog::schemaFor(widget.type))
            return schema->resolved(widget.settings).toVariantMap();
        return widget.settings.toVariantMap();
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
        {SettingsRole, "settings"},
    };
}

QString BoardModel::key(int columns, int rows)
{
    return QStringLiteral("%1x%2").arg(columns).arg(rows);
}

void BoardModel::resetWidgets(QVector<WidgetInstance> widgets)
{
    const bool sizeChanged = widgets.size() != m_widgets.size();
    beginResetModel();
    m_widgets = std::move(widgets);
    endResetModel();
    if (sizeChanged)
        emit countChanged();
}

void BoardModel::setLayout(const QJsonArray &layout)
{
    resetWidgets(widgetsFrom(layout));
    m_layouts.insert(key(m_columns, m_rows), arrayFrom(m_widgets));
}

QJsonArray BoardModel::layout() const
{
    return arrayFrom(m_widgets);
}

void BoardModel::setLayouts(const QJsonObject &layouts)
{
    m_layouts = layouts;

    // The initial key is the 12-column one when present. Main.qml switches to 6
    // after the first resize, which is where a narrow window gets its layout.
    if (m_layouts.contains(key(m_columns, m_rows))) {
        resetWidgets(widgetsFrom(m_layouts.value(key(m_columns, m_rows)).toArray()));
        return;
    }

    // A hand-edited file may only carry one key. Use it, then store it under the
    // active key so a later switch can come back to it.
    const QStringList keys = m_layouts.keys();
    if (!keys.isEmpty()) {
        const QString onlyKey = keys.constFirst();
        const QJsonArray only = m_layouts.value(onlyKey).toArray();
        if (!only.isEmpty()) {
            // Adopt the key's column count, so the first QML breakpoint check does
            // not mistake a 6x8-only file for a 12x8 arrangement.
            bool ok = false;
            const int columns = onlyKey.section(QLatin1Char('x'), 0, 0).toInt(&ok);
            if (ok)
                m_columns = std::clamp(columns, 1, 12);
            m_layouts.insert(key(m_columns, m_rows), only);
            resetWidgets(widgetsFrom(only));
            return;
        }
    }
    resetWidgets({});
}

QJsonObject BoardModel::layouts() const
{
    QJsonObject layouts = m_layouts;
    layouts.insert(key(m_columns, m_rows), arrayFrom(m_widgets));
    return layouts;
}

void BoardModel::switchColumns(int columns)
{
    columns = std::clamp(columns, 1, 12);
    if (columns == m_columns)
        return;

    // Save what the user has now before leaving this breakpoint.
    m_layouts.insert(key(m_columns, m_rows), arrayFrom(m_widgets));
    m_columns = columns;

    const QString target = key(m_columns, m_rows);
    if (m_layouts.contains(target)) {
        resetWidgets(widgetsFrom(m_layouts.value(target).toArray()));
    } else {
        // Never arranged at this width: build a minimal arrangement and keep it,
        // so switching back and forth is stable from then on.
        const QJsonArray derived = derive(columns);
        m_layouts.insert(target, derived);
        resetWidgets(widgetsFrom(derived));
    }

    emit columnsChanged();
    emit layoutEdited();
}

QJsonArray BoardModel::derive(int columns) const
{
    // Reading order, minimum spans only: this is a fallback for a layout the user
    // has never arranged at this width, not a reflow of their choices.
    QVector<WidgetInstance> ordered = m_widgets;
    std::stable_sort(ordered.begin(), ordered.end(),
                     [](const WidgetInstance &a, const WidgetInstance &b) {
                         return a.row == b.row ? a.col < b.col : a.row < b.row;
                     });

    QVector<WidgetInstance> placed;
    for (WidgetInstance widget : ordered) {
        int colSpan = widget.colSpan;
        int rowSpan = widget.rowSpan;
        if (const WidgetDescriptor *descriptor = WidgetCatalog::find(widget.type)) {
            colSpan = descriptor->minColSpan;
            rowSpan = descriptor->minRowSpan;
        }
        colSpan = std::clamp(colSpan, 1, columns);
        rowSpan = std::clamp(rowSpan, 1, m_rows);

        int col = 0;
        int row = 0;
        bool found = false;
        for (row = 0; row <= m_rows - rowSpan && !found; ++row) {
            for (col = 0; col <= columns - colSpan; ++col) {
                bool free = true;
                for (const WidgetInstance &other : placed) {
                    if (overlaps(col, row, colSpan, rowSpan, other.col, other.row,
                                 other.colSpan, other.rowSpan)) {
                        free = false;
                        break;
                    }
                }
                if (free) {
                    found = true;
                    break;
                }
            }
        }
        if (!found)
            continue; // no room at the minimum size; the picker can re-add it

        widget.col = col;
        widget.row = row - 1; // the loop increments after a match
        widget.colSpan = colSpan;
        widget.rowSpan = rowSpan;
        placed.append(widget);
    }
    return arrayFrom(placed);
}

bool BoardModel::collides(int index, int col, int row, int colSpan, int rowSpan) const
{
    for (int i = 0; i < m_widgets.size(); ++i) {
        if (i == index)
            continue;
        const WidgetInstance &other = m_widgets.at(i);
        if (overlaps(col, row, colSpan, rowSpan, other.col, other.row, other.colSpan,
                     other.rowSpan)) {
            return true;
        }
    }
    return false;
}

bool BoardModel::fits(int index, int col, int row, int colSpan, int rowSpan) const
{
    if (index < -1 || index >= m_widgets.size())
        return false;
    if (col < 0 || row < 0 || colSpan < 1 || rowSpan < 1)
        return false;
    if (col + colSpan > m_columns || row + rowSpan > m_rows)
        return false;
    return !collides(index, col, row, colSpan, rowSpan);
}

bool BoardModel::moveWidget(int index, int col, int row)
{
    if (index < 0 || index >= m_widgets.size())
        return false;

    WidgetInstance &widget = m_widgets[index];
    col = std::clamp(col, 0, m_columns - widget.colSpan);
    row = std::clamp(row, 0, m_rows - widget.rowSpan);
    if (col == widget.col && row == widget.row)
        return true;
    if (!fits(index, col, row, widget.colSpan, widget.rowSpan))
        return false;

    widget.col = col;
    widget.row = row;
    const QModelIndex changed = this->index(index);
    emit dataChanged(changed, changed, {ColRole, RowRole});
    emit layoutEdited();
    return true;
}

bool BoardModel::resizeWidget(int index, int colSpan, int rowSpan)
{
    if (index < 0 || index >= m_widgets.size())
        return false;

    WidgetInstance &widget = m_widgets[index];
    const WidgetDescriptor *descriptor = WidgetCatalog::find(widget.type);
    const int minColSpan = descriptor ? descriptor->minColSpan : 1;
    const int minRowSpan = descriptor ? descriptor->minRowSpan : 1;

    colSpan = std::clamp(colSpan, minColSpan, m_columns - widget.col);
    rowSpan = std::clamp(rowSpan, minRowSpan, m_rows - widget.row);
    if (colSpan == widget.colSpan && rowSpan == widget.rowSpan)
        return true;
    if (!fits(index, widget.col, widget.row, colSpan, rowSpan))
        return false;

    widget.colSpan = colSpan;
    widget.rowSpan = rowSpan;
    const QModelIndex changed = this->index(index);
    emit dataChanged(changed, changed, {ColSpanRole, RowSpanRole});
    emit layoutEdited();
    return true;
}

bool BoardModel::removeWidget(int index)
{
    if (index < 0 || index >= m_widgets.size())
        return false;

    const WidgetInstance removed = m_widgets.at(index);

    beginRemoveRows({}, index, index);
    m_widgets.removeAt(index);
    endRemoveRows();
    emit countChanged();
    emit layoutEdited();
    emit widgetRemoved(removed.type, removed.id);
    return true;
}

bool BoardModel::firstFreeCell(int colSpan, int rowSpan, int *colOut, int *rowOut) const
{
    for (int row = 0; row <= m_rows - rowSpan; ++row) {
        for (int col = 0; col <= m_columns - colSpan; ++col) {
            if (!collides(-1, col, row, colSpan, rowSpan)) {
                *colOut = col;
                *rowOut = row;
                return true;
            }
        }
    }
    return false;
}

int BoardModel::duplicateWidget(int index)
{
    if (index < 0 || index >= m_widgets.size())
        return -1;

    WidgetInstance copy = m_widgets.at(index);
    int col = 0;
    int row = 0;
    if (!firstFreeCell(copy.colSpan, copy.rowSpan, &col, &row))
        return -1;

    const QString sourceId = copy.id;
    copy.col = col;
    copy.row = row;
    copy.id = uniqueId(m_widgets, copy.type);

    const int position = m_widgets.size();
    beginInsertRows({}, position, position);
    m_widgets.append(copy);
    endInsertRows();
    emit countChanged();
    emit layoutEdited();
    // Sidecar files: the copy's note is a copy of the original's, never a share.
    emit widgetCreated(copy.type, copy.id, sourceId);
    return position;
}

int BoardModel::addWidget(const QString &type)
{
    const WidgetDescriptor *descriptor = WidgetCatalog::find(type);
    if (!descriptor)
        return -1;

    const int colSpan = std::clamp(descriptor->colSpan, 1, m_columns);
    const int rowSpan = std::clamp(descriptor->rowSpan, 1, m_rows);
    int col = 0;
    int row = 0;
    if (!firstFreeCell(colSpan, rowSpan, &col, &row))
        return -1;

    WidgetInstance widget;
    widget.type = type;
    widget.col = col;
    widget.row = row;
    widget.colSpan = colSpan;
    widget.rowSpan = rowSpan;
    widget.id = uniqueId(m_widgets, type);

    const int position = m_widgets.size();
    beginInsertRows({}, position, position);
    m_widgets.append(widget);
    endInsertRows();
    emit countChanged();
    emit layoutEdited();
    // After the model holds the card: Board.qml creates its note file, and only
    // for the card that now exists.
    emit widgetCreated(widget.type, widget.id, {});
    return position;
}

QVariantMap BoardModel::widgetAt(int index) const
{
    if (index < 0 || index >= m_widgets.size())
        return {};
    const WidgetInstance &widget = m_widgets.at(index);
    return {
        {QStringLiteral("id"), widget.id},
        {QStringLiteral("type"), widget.type},
        {QStringLiteral("col"), widget.col},
        {QStringLiteral("row"), widget.row},
        {QStringLiteral("colSpan"), widget.colSpan},
        {QStringLiteral("rowSpan"), widget.rowSpan},
        {QStringLiteral("settings"), widget.settings},
    };
}

bool BoardModel::stepWidget(int index, int dCol, int dRow, bool resize)
{
    if (index < 0 || index >= m_widgets.size())
        return false;
    const WidgetInstance &widget = m_widgets.at(index);
    if (resize) {
        return resizeWidget(index, widget.colSpan + dCol, widget.rowSpan + dRow);
    }
    return moveWidget(index, widget.col + dCol, widget.row + dRow);
}

QVariantList BoardModel::catalog() const
{
    QVariantList entries;
    for (const WidgetDescriptor &descriptor : WidgetCatalog::all()) {
        entries.append(QVariantMap{
            {QStringLiteral("type"), descriptor.type},
            {QStringLiteral("name"), descriptor.name},
            {QStringLiteral("colSpan"), descriptor.colSpan},
            {QStringLiteral("rowSpan"), descriptor.rowSpan},
        });
    }
    return entries;
}

QVariantList BoardModel::settingsFields(int index) const
{
    if (index < 0 || index >= m_widgets.size())
        return {};
    const SettingsSchema *schema = WidgetCatalog::schemaFor(m_widgets.at(index).type);
    return schema ? schema->toVariantList() : QVariantList{};
}

QVariantMap BoardModel::settingsValues(int index) const
{
    if (index < 0 || index >= m_widgets.size())
        return {};
    const WidgetInstance &widget = m_widgets.at(index);
    if (const SettingsSchema *schema = WidgetCatalog::schemaFor(widget.type))
        return schema->resolved(widget.settings).toVariantMap();
    return widget.settings.toVariantMap();
}

QVariantMap BoardModel::settingsErrors(int index, const QVariantMap &values) const
{
    if (index < 0 || index >= m_widgets.size())
        return {};
    const SettingsSchema *schema = WidgetCatalog::schemaFor(m_widgets.at(index).type);
    return schema ? schema->errorsFor(values) : QVariantMap{};
}

bool BoardModel::setWidgetSettings(int index, const QVariantMap &settings)
{
    if (index < 0 || index >= m_widgets.size())
        return false;

    WidgetInstance &widget = m_widgets[index];
    const QJsonObject incoming = QJsonObject::fromVariantMap(settings);

    QJsonObject next;
    if (const SettingsSchema *schema = WidgetCatalog::schemaFor(widget.type)) {
        bool ok = false;
        next = schema->sanitize(incoming, widget.settings, &ok);
        if (!ok)
            return false;
    } else {
        next = incoming;
    }

    if (next == widget.settings)
        return true;

    // Whole-object replacement: id, type and rect are deliberately untouched.
    widget.settings = next;
    const QModelIndex changed = this->index(index);
    emit dataChanged(changed, changed, {SettingsRole});
    emit layoutEdited();
    return true;
}
