#pragma once

#include <QObject>
#include <QRectF>

// Pure grid math. Column indices mirror for RTL here, not with LayoutMirroring on
// the board root (docs/06-architecture.md section 6.3).
class GridGeometry : public QObject
{
    Q_OBJECT
    Q_PROPERTY(qreal width READ width WRITE setWidth NOTIFY geometryChanged)
    Q_PROPERTY(qreal height READ height WRITE setHeight NOTIFY geometryChanged)
    Q_PROPERTY(int columns READ columns WRITE setColumns NOTIFY geometryChanged)
    Q_PROPERTY(int rows READ rows WRITE setRows NOTIFY geometryChanged)
    Q_PROPERTY(qreal margin READ margin WRITE setMargin NOTIFY geometryChanged)
    Q_PROPERTY(qreal gap READ gap WRITE setGap NOTIFY geometryChanged)
    Q_PROPERTY(bool mirrored READ mirrored WRITE setMirrored NOTIFY geometryChanged)

public:
    explicit GridGeometry(QObject *parent = nullptr);

    qreal width() const { return m_width; }
    qreal height() const { return m_height; }
    int columns() const { return m_columns; }
    int rows() const { return m_rows; }
    qreal margin() const { return m_margin; }
    qreal gap() const { return m_gap; }
    bool mirrored() const { return m_mirrored; }

    void setWidth(qreal value);
    void setHeight(qreal value);
    void setColumns(int value);
    void setRows(int value);
    void setMargin(qreal value);
    void setGap(qreal value);
    void setMirrored(bool value);

    Q_INVOKABLE QRectF rect(int col, int row, int colSpan, int rowSpan) const;

signals:
    void geometryChanged();

private:
    qreal m_width = 0.0;
    qreal m_height = 0.0;
    int m_columns = 12;
    int m_rows = 8;
    qreal m_margin = 0.0;
    qreal m_gap = 0.0;
    bool m_mirrored = false;
};
