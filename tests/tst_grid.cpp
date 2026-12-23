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
    void visualColumnIsTheExactFlip();
    void columnMappingIsAnInvolution();
    void columnMappingClampsTheCanonicalDomain();
    void rectIsDrawnAtTheVisualColumn();
    void logicalStepFollowsTheDirection();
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

void TestGrid::visualColumnIsTheExactFlip()
{
    // R5: the mapping is exactly columns - logical - span when mirrored and the
    // identity when not. A second flip would land on the logical column again.
    GridGeometry grid;
    makeStandardGrid(grid);
    QCOMPARE(grid.visualColumn(0, 1), 0);
    QCOMPARE(grid.visualColumn(11, 1), 11);
    QCOMPARE(grid.visualColumn(4, 3), 4);

    grid.setMirrored(true);
    QCOMPARE(grid.visualColumn(0, 1), 12 - 0 - 1);
    QCOMPARE(grid.visualColumn(11, 1), 12 - 11 - 1);
    QCOMPARE(grid.visualColumn(4, 3), 12 - 4 - 3);
    QCOMPARE(grid.logicalColumn(12 - 4 - 3, 3), 4);
    // The visual column is never negative and never runs past the right edge.
    QVERIFY(grid.visualColumn(0, 12) == 0);
    QVERIFY(grid.visualColumn(10, 2) + 2 <= 12);
}

void TestGrid::columnMappingIsAnInvolution()
{
    // Every canonical cell round trips in both directions and in both layouts, so
    // drag, resize and the arrow keys cannot disagree about where a card is.
    GridGeometry grid;
    makeStandardGrid(grid);
    for (const bool mirrored : {false, true}) {
        grid.setMirrored(mirrored);
        for (int span = 1; span <= 4; ++span) {
            for (int logical = 0; logical + span <= 12; ++logical) {
                const int visual = grid.visualColumn(logical, span);
                QVERIFY2(visual >= 0 && visual + span <= 12, "the visual column left the grid");
                QCOMPARE(grid.logicalColumn(visual, span), logical);
                QCOMPARE(grid.visualColumn(visual, span), logical);
                QCOMPARE(grid.logicalColumn(grid.visualColumn(logical, span), span), logical);
                QCOMPARE(grid.visualColumn(grid.logicalColumn(visual, span), span), visual);
            }
        }
    }
}

void TestGrid::columnMappingClampsTheCanonicalDomain()
{
    // A column past the end, or a span wider than the grid, is clamped into the
    // canonical domain BoardModel stores instead of producing a column off the
    // board. This is the same span rule rect() applies: 1..columns.
    GridGeometry grid;
    makeStandardGrid(grid);
    QCOMPARE(grid.visualColumn(20, 3), 12 - 3);
    QCOMPARE(grid.visualColumn(-4, 3), 0);
    QCOMPARE(grid.visualColumn(4, 99), 0);

    grid.setMirrored(true);
    QCOMPARE(grid.visualColumn(20, 3), 0);
    QCOMPARE(grid.visualColumn(-4, 3), 12 - 3);
    QCOMPARE(grid.visualColumn(4, 99), 0);
    // Clamped inputs still round trip through the pair.
    QCOMPARE(grid.logicalColumn(grid.visualColumn(-4, 3), 3), 0);
}

void TestGrid::rectIsDrawnAtTheVisualColumn()
{
    // No double application: rect(logical) paints exactly the cell the unmirrored
    // rect(visual) would paint, and that is the horizontal flip of rect(logical).
    GridGeometry grid;
    makeStandardGrid(grid);
    for (int span = 1; span <= 4; ++span) {
        for (int logical = 0; logical + span <= 12; ++logical) {
            grid.setMirrored(false);
            const QRectF unmirrored = grid.rect(logical, 1, span, 2);

            grid.setMirrored(true);
            const QRectF mirrored = grid.rect(logical, 1, span, 2);
            const int visual = grid.visualColumn(logical, span);

            grid.setMirrored(false);
            const QRectF atVisual = grid.rect(visual, 1, span, 2);

            QVERIFY(qAbs(mirrored.left() - atVisual.left()) < 0.001);
            QCOMPARE(mirrored.width(), atVisual.width());
            QCOMPARE(mirrored.top(), unmirrored.top());
            // The flip itself, measured from the opposite board edge.
            QVERIFY(qAbs(mirrored.left() - (kWidth - unmirrored.right())) < 0.001);
        }
    }
}

void TestGrid::logicalStepFollowsTheDirection()
{
    // Arrow keys and Alt-resize use the same sign change as the column mapping.
    GridGeometry grid;
    makeStandardGrid(grid);
    QCOMPARE(grid.logicalStep(1), 1);
    QCOMPARE(grid.logicalStep(-1), -1);
    grid.setMirrored(true);
    QCOMPARE(grid.logicalStep(1), -1);
    QCOMPARE(grid.logicalStep(-1), 1);
    // Step and mapping agree: one visual cell in either direction is one logical
    // step of the sign logicalStep() returns.
    const int logical = 4;
    const int span = 3;
    const int visual = grid.visualColumn(logical, span);
    for (const int step : {1, -1}) {
        QCOMPARE(grid.logicalColumn(visual + step, span), logical + grid.logicalStep(step));
    }
}

QTEST_MAIN(TestGrid)
#include "tst_grid.moc"
