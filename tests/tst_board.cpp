#include "board/BoardModel.h"

#include <QJsonDocument>
#include <QSignalSpy>
#include <QtTest>

class TestBoard : public QObject
{
    Q_OBJECT

private slots:
    void moveRejectsCollision();
    void moveClampsToTheGrid();
    void resizeHonoursMinimums();
    void addWidgetUsesTheFirstFreeCell();
    void removeEmitsCountAndLayout();
    void duplicateCopiesSettingsIntoFreeSpace();
    void switchColumnsKeepsBothLayouts();
    void latestChangesAreSavedOnExit();
    void aSingleNarrowKeySetsTheColumns();
};

namespace {

QJsonObject clockAt(int col, int row, int colSpan = 4, int rowSpan = 2)
{
    return QJsonObject{{QStringLiteral("id"), QStringLiteral("w_clock")},
                       {QStringLiteral("type"), QStringLiteral("clock")},
                       {QStringLiteral("col"), col},
                       {QStringLiteral("row"), row},
                       {QStringLiteral("colSpan"), colSpan},
                       {QStringLiteral("rowSpan"), rowSpan},
                       {QStringLiteral("settings"), QJsonObject{}}};
}

QJsonObject todoAt(int col, int row)
{
    return QJsonObject{{QStringLiteral("id"), QStringLiteral("w_todo")},
                       {QStringLiteral("type"), QStringLiteral("todo")},
                       {QStringLiteral("col"), col},
                       {QStringLiteral("row"), row},
                       {QStringLiteral("colSpan"), 4},
                       {QStringLiteral("rowSpan"), 2},
                       {QStringLiteral("settings"), QJsonObject{}}};
}

} // namespace

void TestBoard::moveRejectsCollision()
{
    BoardModel board;
    board.setLayout({clockAt(0, 0), todoAt(4, 0)});

    QVERIFY(!board.moveWidget(0, 4, 0));
    QCOMPARE(board.widgetAt(0).value(QStringLiteral("col")).toInt(), 0);
    QCOMPARE(board.widgetAt(0).value(QStringLiteral("row")).toInt(), 0);

    QVERIFY(board.moveWidget(0, 0, 2));
    QCOMPARE(board.widgetAt(0).value(QStringLiteral("row")).toInt(), 2);
}

void TestBoard::moveClampsToTheGrid()
{
    BoardModel board;
    board.setLayout({clockAt(0, 0, 4, 2)});

    QVERIFY(board.moveWidget(0, 100, 100));
    QCOMPARE(board.widgetAt(0).value(QStringLiteral("col")).toInt(), 8);
    QCOMPARE(board.widgetAt(0).value(QStringLiteral("row")).toInt(), 6);
}

void TestBoard::resizeHonoursMinimums()
{
    BoardModel board;
    board.setLayout({clockAt(0, 0, 4, 2)});

    // Clock is 2x1 minimum in the catalogue.
    QVERIFY(board.resizeWidget(0, 1, 1));
    QCOMPARE(board.widgetAt(0).value(QStringLiteral("colSpan")).toInt(), 2);
    QCOMPARE(board.widgetAt(0).value(QStringLiteral("rowSpan")).toInt(), 1);
}

void TestBoard::addWidgetUsesTheFirstFreeCell()
{
    BoardModel board;
    board.setLayout({clockAt(0, 0, 6, 2)});

    const int index = board.addWidget(QStringLiteral("todo"));
    QCOMPARE(index, 1);
    QCOMPARE(board.count(), 2);

    const QVariantMap added = board.widgetAt(index);
    QCOMPARE(added.value(QStringLiteral("type")).toString(), QStringLiteral("todo"));
    QCOMPARE(added.value(QStringLiteral("col")).toInt(), 6);
    QCOMPARE(added.value(QStringLiteral("row")).toInt(), 0);

    QCOMPARE(board.addWidget(QStringLiteral("not-a-widget")), -1);
}

void TestBoard::removeEmitsCountAndLayout()
{
    BoardModel board;
    board.setLayout({clockAt(0, 0), todoAt(4, 0)});

    QSignalSpy count(&board, &BoardModel::countChanged);
    QSignalSpy edited(&board, &BoardModel::layoutEdited);
    QVERIFY(board.removeWidget(1));
    QCOMPARE(board.count(), 1);
    QCOMPARE(count.count(), 1);
    QCOMPARE(edited.count(), 1);
    QCOMPARE(board.layout().size(), 1);
}

void TestBoard::duplicateCopiesSettingsIntoFreeSpace()
{
    BoardModel board;
    QJsonObject clock = clockAt(0, 0, 2, 1);
    clock.insert(QStringLiteral("settings"),
                 QJsonObject{{QStringLiteral("seconds"), true}});
    board.setLayout({clock});

    const int copy = board.duplicateWidget(0);
    QCOMPARE(copy, 1);
    QCOMPARE(board.count(), 2);
    const QVariantMap duplicated = board.widgetAt(copy);
    QCOMPARE(duplicated.value(QStringLiteral("type")).toString(), QStringLiteral("clock"));
    QCOMPARE(duplicated.value(QStringLiteral("settings")).toJsonObject()
                 .value(QStringLiteral("seconds")).toBool(),
             true);
    QCOMPARE(duplicated.value(QStringLiteral("col")).toInt(), 2);
}

void TestBoard::switchColumnsKeepsBothLayouts()
{
    BoardModel board;
    const QJsonArray wide{clockAt(0, 0, 6, 2), todoAt(6, 0)};
    QJsonObject layouts;
    layouts.insert(QStringLiteral("12x8"), wide);
    board.setLayouts(layouts);
    QCOMPARE(board.columns(), 12);
    QCOMPARE(board.count(), 2);

    QSignalSpy columns(&board, &BoardModel::columnsChanged);
    board.switchColumns(6);
    QCOMPARE(columns.count(), 1);
    QCOMPARE(board.columns(), 6);
    QVERIFY(board.layouts().contains(QStringLiteral("6x8")));

    // Derived at the minimum size, so both widgets survive the narrow board.
    QCOMPARE(board.count(), 2);
    for (const QJsonValue &value : board.layout()) {
        const QJsonObject widget = value.toObject();
        QVERIFY(widget.value(QStringLiteral("col")).toInt()
                    + widget.value(QStringLiteral("colSpan")).toInt() <= 6);
        QVERIFY(widget.value(QStringLiteral("row")).toInt()
                    + widget.value(QStringLiteral("rowSpan")).toInt() <= 8);
    }

    board.switchColumns(12);
    QCOMPARE(board.widgetAt(0).value(QStringLiteral("colSpan")).toInt(), 6);
}

void TestBoard::latestChangesAreSavedOnExit()
{
    // `layouts()` folds the live widgets into the active key, which is what main
    // writes on quit. Pin that, so a drag cannot be lost behind a stale object.
    BoardModel board;
    board.setLayout({clockAt(0, 0)});
    QVERIFY(board.moveWidget(0, 4, 4));

    const QJsonArray stored =
        board.layouts().value(QStringLiteral("12x8")).toArray();
    QCOMPARE(stored.at(0).toObject().value(QStringLiteral("col")).toInt(), 4);
    QCOMPARE(stored.at(0).toObject().value(QStringLiteral("row")).toInt(), 4);
}

void TestBoard::aSingleNarrowKeySetsTheColumns()
{
    // A hand-edited file with only the 6x8 key must not be read as a 12-column
    // arrangement, or the first breakpoint check would save it under 12x8.
    BoardModel board;
    QJsonObject layouts;
    layouts.insert(QStringLiteral("6x8"), QJsonArray{clockAt(0, 0, 3, 1)});
    board.setLayouts(layouts);
    QCOMPARE(board.columns(), 6);
    QCOMPARE(board.count(), 1);
}

QTEST_MAIN(TestBoard)
#include "tst_board.moc"
