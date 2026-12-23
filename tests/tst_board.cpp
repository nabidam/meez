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
    void switchColumnsKeepsSettings();
    void settingsReplacementKeepsTheCard();
    void invalidSettingsIndexChangesNothing();
    void settingsRejectInvalidValues();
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

void TestBoard::switchColumnsKeepsSettings()
{
    BoardModel board;
    QJsonObject clock = clockAt(0, 0, 6, 2);
    clock.insert(QStringLiteral("settings"),
                 QJsonObject{{QStringLiteral("format"), QStringLiteral("12h")},
                             {QStringLiteral("seconds"), false},
                             {QStringLiteral("calendar"), QStringLiteral("jalali")}});
    QJsonObject todo = todoAt(6, 0);
    todo.insert(QStringLiteral("settings"),
                QJsonObject{{QStringLiteral("title"), QStringLiteral("Today")},
                            {QStringLiteral("showCompleted"), false}});

    QJsonObject layouts;
    layouts.insert(QStringLiteral("12x8"), QJsonArray{clock, todo});
    board.setLayouts(layouts);

    board.switchColumns(6);
    QCOMPARE(board.count(), 2);
    for (const QJsonValue &value : board.layout()) {
        const QJsonObject widget = value.toObject();
        const QString type = widget.value(QStringLiteral("type")).toString();
        if (type == QLatin1String("clock")) {
            QCOMPARE(widget.value(QStringLiteral("settings")).toObject()
                         .value(QStringLiteral("format")).toString(),
                     QStringLiteral("12h"));
        } else {
            QCOMPARE(widget.value(QStringLiteral("settings")).toObject()
                         .value(QStringLiteral("showCompleted")).toBool(),
                     false);
        }
    }

    // Back on the wide board the original settings are still there.
    board.switchColumns(12);
    QCOMPARE(board.widgetAt(0).value(QStringLiteral("settings")).toJsonObject()
                 .value(QStringLiteral("calendar")).toString(),
             QStringLiteral("jalali"));
    QCOMPARE(board.widgetAt(1).value(QStringLiteral("settings")).toJsonObject()
                 .value(QStringLiteral("title")).toString(),
             QStringLiteral("Today"));
}

void TestBoard::settingsReplacementKeepsTheCard()
{
    BoardModel board;
    QJsonObject clock = clockAt(0, 0, 4, 2);
    clock.insert(QStringLiteral("settings"),
                 QJsonObject{{QStringLiteral("format"), QStringLiteral("24h")}});
    board.setLayout({clock, todoAt(4, 0)});

    QSignalSpy edited(&board, &BoardModel::layoutEdited);
    QSignalSpy changed(&board, &BoardModel::dataChanged);

    QVERIFY(board.setWidgetSettings(
        0, QVariantMap{{QStringLiteral("format"), QStringLiteral("12h")},
                       {QStringLiteral("seconds"), false},
                       {QStringLiteral("calendar"), QStringLiteral("both")}}));

    // One row changed and the existing debounce is triggered by layoutEdited.
    QCOMPARE(edited.count(), 1);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(changed.at(0).at(0).toModelIndex().row(), 0);

    // Identity, type and rect are untouched; the other card is untouched too.
    const QVariantMap card = board.widgetAt(0);
    QCOMPARE(card.value(QStringLiteral("id")).toString(), QStringLiteral("w_clock"));
    QCOMPARE(card.value(QStringLiteral("type")).toString(), QStringLiteral("clock"));
    QCOMPARE(card.value(QStringLiteral("col")).toInt(), 0);
    QCOMPARE(card.value(QStringLiteral("row")).toInt(), 0);
    QCOMPARE(card.value(QStringLiteral("colSpan")).toInt(), 4);
    QCOMPARE(card.value(QStringLiteral("rowSpan")).toInt(), 2);
    QCOMPARE(board.count(), 2);
    QVERIFY(board.widgetAt(1).value(QStringLiteral("settings")).toJsonObject().isEmpty());

    // The next save writes it: layouts() folds the live widgets into the key.
    const QJsonArray stored = board.layouts().value(QStringLiteral("12x8")).toArray();
    QCOMPARE(stored.at(0).toObject().value(QStringLiteral("settings")).toObject()
                 .value(QStringLiteral("format")).toString(),
             QStringLiteral("12h"));
}

void TestBoard::invalidSettingsIndexChangesNothing()
{
    BoardModel board;
    board.setLayout({clockAt(0, 0)});
    const QJsonArray before = board.layout();

    QSignalSpy edited(&board, &BoardModel::layoutEdited);
    QSignalSpy changed(&board, &BoardModel::dataChanged);

    QVERIFY(!board.setWidgetSettings(
        -1, QVariantMap{{QStringLiteral("format"), QStringLiteral("12h")}}));
    QVERIFY(!board.setWidgetSettings(
        9, QVariantMap{{QStringLiteral("format"), QStringLiteral("12h")}}));

    QCOMPARE(edited.count(), 0);
    QCOMPARE(changed.count(), 0);
    QCOMPARE(board.layout(), before);
    QVERIFY(board.settingsFields(-1).isEmpty());
    QVERIFY(board.settingsValues(9).isEmpty());
    QVERIFY(board.settingsErrors(9, QVariantMap{}).isEmpty());
}

void TestBoard::settingsRejectInvalidValues()
{
    BoardModel board;
    QJsonObject clock = clockAt(0, 0);
    clock.insert(QStringLiteral("settings"),
                 QJsonObject{{QStringLiteral("format"), QStringLiteral("24h")}});
    board.setLayout({clock});

    QSignalSpy edited(&board, &BoardModel::layoutEdited);
    QVERIFY(!board.setWidgetSettings(
        0, QVariantMap{{QStringLiteral("format"), QStringLiteral("13h")}}));
    QVERIFY(!board.setWidgetSettings(
        0, QVariantMap{{QStringLiteral("format"), QStringLiteral("24h")},
                       {QStringLiteral("seconds"), QStringLiteral("maybe")}}));

    QCOMPARE(edited.count(), 0);
    QCOMPARE(board.widgetAt(0).value(QStringLiteral("settings")).toJsonObject()
                 .value(QStringLiteral("format")).toString(),
             QStringLiteral("24h"));

    // The generated form gets a per-key message for the same input.
    const QVariantMap errors = board.settingsErrors(
        0, QVariantMap{{QStringLiteral("format"), QStringLiteral("13h")}});
    QVERIFY(errors.contains(QStringLiteral("format")));

    // Filling the remaining defaults is one real save; saving the same resolved
    // values again is a no-op with no write and no signals.
    QSignalSpy changed(&board, &BoardModel::dataChanged);
    QVERIFY(board.setWidgetSettings(0, board.settingsValues(0)));
    QCOMPARE(changed.count(), 1);
    QCOMPARE(edited.count(), 1);

    QVERIFY(board.setWidgetSettings(0, board.settingsValues(0)));
    QCOMPARE(changed.count(), 1);
    QCOMPARE(edited.count(), 1);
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
