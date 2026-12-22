#include "board/GridGeometry.h"

#include <QtTest>

namespace {

constexpr qreal kWidth = 1920.0;
constexpr qreal kHeight = 1080.0;
constexpr qreal kMargin = 40.0;
constexpr qreal kGap = 14.0;

// 12 columns, 8 rows, 1920x1080. GridGeometry is a QObject and cannot be copied,
// so it is filled in place.
void makeStandardGrid(GridGeometry &grid)
{
    grid.setWidth(kWidth);
    grid.setHeight(kHeight);
    grid.setColumns(12);
    grid.setRows(8);
    grid.setMargin(kMargin);
    grid.setGap(kGap);
}

} // namespace

class TestGrid : public QObject
{
    Q_OBJECT

private slots:
    void fullWidthStartsAtMargin();
    void adjacentCellsDoNotOverlap();
    void spansIncludeInnerGaps();
    void cellSizeIsProportional();
    void outOfRangeReturnsEmpty();
    void spanIsClampedToTheGrid();
    void mirroredFlipsTheColumn();
    void mirroredMatchesTheOppositeColumn();
    void mirroringIsAnInvolution();
};

void TestGrid::fullWidthStartsAtMargin()
{
    GridGeometry grid;
    makeStandardGrid(grid);
    const QRectF full = grid.rect(0, 0, 12, 8);
    QCOMPARE(full.left(), kMargin);
    QCOMPARE(full.width(), kWidth - 2 * kMargin);
    QCOMPARE(full.height(), kHeight - 2 * kMargin);
}

void TestGrid::adjacentCellsDoNotOverlap()
{
    GridGeometry grid;
    makeStandardGrid(grid);
    const QRectF first = grid.rect(0, 0, 1, 1);
    const QRectF second = grid.rect(1, 0, 1, 1);
    QCOMPARE(second.left(), first.right() + kGap);
    QCOMPARE(second.top(), first.top());
}

void TestGrid::spansIncludeInnerGaps()
{
    GridGeometry grid;
    makeStandardGrid(grid);
    const QRectF single = grid.rect(0, 0, 1, 1);
    const QRectF triple = grid.rect(0, 0, 3, 1);
    QCOMPARE(triple.width(), 3 * single.width() + 2 * kGap);
    QCOMPARE(triple.height(), single.height());
}

void TestGrid::cellSizeIsProportional()
{
    GridGeometry grid;
    makeStandardGrid(grid);
    const QRectF fourth = grid.rect(0, 0, 3, 2);
    const QRectF full = grid.rect(0, 0, 12, 8);
    // A 3x2 span is a quarter of each axis, up to the gaps it absorbs.
    QVERIFY(qAbs(fourth.width() - full.width() / 4.0) < 40.0);
    QVERIFY(qAbs(fourth.height() - full.height() / 4.0) < 40.0);
}

void TestGrid::outOfRangeReturnsEmpty()
{
    GridGeometry grid;
    makeStandardGrid(grid);
    QVERIFY(grid.rect(-1, 0, 1, 1).isNull());
    QVERIFY(grid.rect(0, 8, 1, 1).isNull());
    QVERIFY(grid.rect(12, 0, 1, 1).isNull());
}

void TestGrid::spanIsClampedToTheGrid()
{
    GridGeometry grid;
    makeStandardGrid(grid);
    const QRectF clipped = grid.rect(10, 7, 10, 10);
    const QRectF right = grid.rect(10, 7, 2, 1);
    QCOMPARE(clipped.width(), right.width());
    QVERIFY(clipped.right() <= kWidth - kMargin + 0.001);
}

void TestGrid::mirroredFlipsTheColumn()
{
    GridGeometry grid;
    makeStandardGrid(grid);
    const QRectF left = grid.rect(0, 0, 2, 1);
    grid.setMirrored(true);
    const QRectF mirrored = grid.rect(0, 0, 2, 1);
    QCOMPARE(mirrored.left(), kWidth - kMargin - left.width());
    QCOMPARE(mirrored.width(), left.width());
}

void TestGrid::mirroredMatchesTheOppositeColumn()
{
    GridGeometry grid;
    makeStandardGrid(grid);
    const QRectF expected = grid.rect(5, 2, 3, 2);
    grid.setMirrored(true);
    QCOMPARE(grid.rect(4, 2, 3, 2), expected);
}

void TestGrid::mirroringIsAnInvolution()
{
    GridGeometry grid;
    makeStandardGrid(grid);
    const QRectF unmirrored = grid.rect(4, 2, 3, 2);
    grid.setMirrored(true);
    grid.setMirrored(false);
    QCOMPARE(grid.rect(4, 2, 3, 2), unmirrored);
}

QTEST_MAIN(TestGrid)
#include "tst_grid.moc"
