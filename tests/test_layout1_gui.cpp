// Lane layout1 (docs/lanes/layout1.md) on the screen: ツール › 壁（間取り・角の留め） › 間取りから壁・開口・室を作る... A table of rooms (name, use, the
// four sides, openings in words), 「間取りを確かめる」 draws the walls worked out, 「作る」 shows them in blue (propose) and
// 「適用」 makes walls, openings and rooms as ONE undo step. Made again with a wall drawn by hand: asked (残す / 消す).
#include <QtTest/QtTest>
#include <QAction>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTableWidget>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
int walls(const doc::Modeler& m) {
  int n = 0;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "wall") ++n;
  return n;
}
QDialog* openDialog(app::MainWindow& w) {
  auto* action = w.findChild<QAction*>(QStringLiteral("layoutStoreyAction"));
  if (!action) return nullptr;
  action->trigger();
  QDialog* shown = nullptr;  // the one just opened (one closed before may wait to be deleted)
  for (QDialog* d : w.findChildren<QDialog*>(QStringLiteral("layoutStoreyDialog")))
    if (d->isVisible()) shown = d;
  return shown;
}
void fill(QTableWidget* t, int row, const QStringList& cells) {
  while (t->rowCount() <= row) {
    t->insertRow(t->rowCount());
    for (int c = 0; c < t->columnCount(); ++c) t->setItem(t->rowCount() - 1, c, new QTableWidgetItem);
  }
  for (int c = 0; c < cells.size(); ++c) t->item(row, c)->setText(cells[c]);
}
}  // namespace

class LayoutStoreyGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void roomsInATableBecomeWallsOpeningsAndRoomsInOneStep() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    api.execute(json{{"command", "set_levels"}, {"args", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}}}}.dump());
    QDialog* dialog = openDialog(w);
    QVERIFY(dialog);
    auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("layoutStoreyRooms"));
    QVERIFY(table);
    fill(table, 0, {QStringLiteral("居間"), QStringLiteral("居間"), QStringLiteral("0"), QStringLiteral("0"), QStringLiteral("3640"),
                    QStringLiteral("3640"), QStringLiteral("南 掃出し、寝室へ 戸")});
    fill(table, 1, {QStringLiteral("寝室"), QStringLiteral("寝室"), QStringLiteral("3640"), QStringLiteral("0"), QStringLiteral("7280"),
                    QStringLiteral("3640"), QStringLiteral("東 窓 1200")});
    dialog->findChild<QPushButton*>(QStringLiteral("layoutStoreyPreview"))->click();
    auto* message = dialog->findChild<QLabel*>(QStringLiteral("layoutStoreyMessage"));
    QVERIFY2(message->text().contains(QStringLiteral("外壁 1 本・内壁 1 本")), qPrintable(message->text()));
    QVERIFY(message->text().contains(QStringLiteral("開口 3")));
    QCOMPARE(walls(m), 0);  // a check changes nothing
    const auto before = m.history().undoCount();
    dialog->findChild<QPushButton*>(QStringLiteral("layoutStoreyMake"))->click();
    QCOMPARE(walls(m), 0);  // shown in blue, not made yet
    w.applyProposal();
    QCOMPARE(walls(m), 5);
    QCOMPARE(m.history().undoCount(), before + 1);
    QCOMPARE(m.rooms().size(), std::size_t(2));
    // Made again with a wall drawn by hand in the 寝室: asked, kept by default, never taken away unasked.
    api.execute(json{{"command", "create_wall"}, {"args", {{"points", {{5460, 1820}, {5460, 3640}}}, {"type", "interior_board"}, {"height", 2900}}}}.dump());
    QCOMPARE(walls(m), 6);
    QDialog* again = openDialog(w);
    QVERIFY(again && again != dialog);
    auto* table2 = again->findChild<QTableWidget*>(QStringLiteral("layoutStoreyRooms"));
    fill(table2, 0, {QStringLiteral("居間"), QString(), QStringLiteral("0"), QStringLiteral("0"), QStringLiteral("3640"), QStringLiteral("3640")});
    fill(table2, 1, {QStringLiteral("寝室"), QString(), QStringLiteral("3640"), QStringLiteral("0"), QStringLiteral("7280"), QStringLiteral("3640")});
    // Lane uxwalk1: the ground floor has rooms, so the window opens at the next storey. Nothing is above it here: told in
    // Japanese, with what to do (lane uxwalk2). This time it is the ground floor that is made again.
    auto* level2 = again->findChild<QComboBox*>(QStringLiteral("layoutStoreyLevel"));
    QVERIFY(level2 && level2->currentText().startsWith(QStringLiteral("2FL")));
    auto* message2 = again->findChild<QLabel*>(QStringLiteral("layoutStoreyMessage"));
    // Lane blankwalk4: it starts at the height of the storey below, so nothing is refused; 「次のレベルまで」 chosen all the same is.
    auto* height2 = again->findChild<QSpinBox*>(QStringLiteral("layoutStoreyHeight"));
    QVERIFY(height2 && height2->value() > 2000);
    height2->setValue(0);
    again->findChild<QPushButton*>(QStringLiteral("layoutStoreyPreview"))->click();
    QVERIFY2(message2->text().contains(QStringLiteral("「壁の高さ」に mm で入れる")) && !message2->text().contains(QStringLiteral("give")), qPrintable(message2->text()));
    level2->setCurrentIndex(level2->findText(QStringLiteral("1FL"), Qt::MatchStartsWith));
    again->findChild<QPushButton*>(QStringLiteral("layoutStoreyPreview"))->click();
    QVERIFY2(message2->text().contains(QStringLiteral("間取りに無い壁が 1 枚")), qPrintable(message2->text()));
    auto* others = again->findChild<QComboBox*>(QStringLiteral("layoutStoreyOthers"));
    QVERIFY(others->isEnabled());
    QCOMPARE(others->currentData().toString(), QStringLiteral("keep"));
    others->setCurrentIndex(others->findData(QStringLiteral("remove")));
    again->findChild<QPushButton*>(QStringLiteral("layoutStoreyMake"))->click();
    w.applyProposal();
    QCOMPARE(walls(m), 5);
  }

  // The openings in words: a side or a room, what, a width; words it cannot read are told.
  void theOpeningsAreReadFromWords() {
    app::MainWindow w;
    QDialog* dialog = openDialog(w);
    QVERIFY(dialog);
    auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("layoutStoreyRooms"));
    fill(table, 0, {QStringLiteral("居間"), QString(), QStringLiteral("0"), QStringLiteral("0"), QStringLiteral("3640"),
                    QStringLiteral("3640"), QStringLiteral("南の方に大きい窓")});
    dialog->findChild<QPushButton*>(QStringLiteral("layoutStoreyPreview"))->click();
    auto* message = dialog->findChild<QLabel*>(QStringLiteral("layoutStoreyMessage"));
    QVERIFY2(message->text().contains(QStringLiteral("読めません")), qPrintable(message->text()));
    dialog->close();
  }
};

// docs/204: the window's AI bridge gets a name of its own.
namespace {
const bool kOwnBridgeName = [] {
  qputenv("SBR_AI_BRIDGE_NAME", QByteArray("sketchbrep-ai-test-layout1-") + QByteArray::number(QDateTime::currentMSecsSinceEpoch()));
  return true;
}();
}  // namespace

QTEST_MAIN(LayoutStoreyGui)
#include "test_layout1_gui.moc"
