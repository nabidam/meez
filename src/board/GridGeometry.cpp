#include "board/GridGeometry.h"

#include <algorithm>

GridGeometry::GridGeometry(QObject *parent)
    : QObject(parent)
{
}

void GridGeometry::setWidth(qreal value)
{
    if (qFuzzyCompare(m_width, value))
        return;
    m_width = value;
    emit geometryChanged();
}

void GridGeometry::setHeight(qreal value)
{
    if (qFuzzyCompare(m_height, value))
        return;
    m_height = value;
    emit geometryChanged();
}

void GridGeometry::setColumns(int value)
{
    value = std::max(1, value);
    if (m_columns == value)
        return;
    m_columns = value;
    emit geometryChanged();
}

void GridGeometry::setRows(int value)
{
    value = std::max(1, value);
    if (m_rows == value)
        return;
    m_rows = value;
    emit geometryChanged();
}

void GridGeometry::setMargin(qreal value)
{
    if (qFuzzyCompare(m_margin, value))
        return;
    m_margin = std::max(0.0, value);
    emit geometryChanged();
}

void GridGeometry::setGap(qreal value)
{
    if (qFuzzyCompare(m_gap, value))
        return;
    m_gap = std::max(0.0, value);
    emit geometryChanged();
}

void GridGeometry::setMirrored(bool value)
{
    if (m_mirrored == value)
        return;
    m_mirrored = value;
    emit geometryChanged();
}

QRectF GridGeometry::rect(int col, int row, int colSpan, int rowSpan) const
{
    const qreal usableWidth = m_width - 2.0 * m_margin;
    const qreal usableHeight = m_height - 2.0 * m_margin;
    const qreal cellWidth = (usableWidth - (m_columns - 1) * m_gap) / m_columns;
    const qreal cellHeight = (usableHeight - (m_rows - 1) * m_gap) / m_rows;

    if (cellWidth <= 0.0 || cellHeight <= 0.0)
        return {};

    if (col < 0 || row < 0 || col >= m_columns || row >= m_rows)
        return {};

    colSpan = std::clamp(colSpan, 1, m_columns - col);
    rowSpan = std::clamp(rowSpan, 1, m_rows - row);

    // The mirror lives in visualColumn(); clamping above already keeps `col` inside
    // [0, columns - colSpan], so the call cannot move a validated cell.
    const int visual = visualColumn(col, colSpan);

    return QRectF(m_margin + visual * (cellWidth + m_gap),
                  m_margin + row * (cellHeight + m_gap),
                  colSpan * cellWidth + (colSpan - 1) * m_gap,
                  rowSpan * cellHeight + (rowSpan - 1) * m_gap);
}

int GridGeometry::visualColumn(int logical, int span) const
{
    span = std::clamp(span, 1, m_columns);
    logical = std::clamp(logical, 0, m_columns - span);
    return m_mirrored ? m_columns - logical - span : logical;
}

int GridGeometry::logicalColumn(int visual, int span) const
{
    // Mirroring a span of `span` is its own inverse: the same clamped formula maps
    // both ways, which is why the pair round trips exactly.
    return visualColumn(visual, span);
}

int GridGeometry::logicalStep(int visualStep) const
{
    return m_mirrored ? -visualStep : visualStep;
}
