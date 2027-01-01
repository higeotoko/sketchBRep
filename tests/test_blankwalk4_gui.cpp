// Lane blankwalk4 (docs/lanes/blankwalk4.md): the walk from an empty page to the drawings by the screen alone: where the next thing to
// press was not to be seen. Every figure of the houses is made up for the test.
#include <QtTest/QtTest>
#include <QComboBox>
#include <QDialog>
#include <QCoreApplication>
#include <QLocalSocket>
#include <QSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTextBrowser>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <functional>
#include <nlohmann/json.hpp>
#include "AiBridge.h"
#include "MainWindow.h"
#include "Messages.h"
#include "NumberFields.h"
#include "PanelDock.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
using namespace sbr;
using json = nlohmann::json;
using Id = app::MainWindow::ToolId;

namespace {
constexpr double M = 910;
json run(app::MainWindow& w, const std::string& command, json args = json::object()) {
  const json r = json::parse(w.aiBridge()->execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 600).c_str());
  return r.value("result", json::object());
}
void shown(app::MainWindow& w) {
  w.resize(1600, 950);
  w.show();
  QVERIFY(QTest::qWaitForWindowExposed(&w));
}
void levels(app::MainWindow& w) {
  run(w, "set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 550}}, {{"name", "2FL"}, {"elevation", 3450}}}}});
}
void outerWalls(app::MainWindow& w, double base) {
  run(w, "create_wall", {{"points", {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2900}, {"base", base}});
}
void clicks(app::MainWindow& w, const json& points) {
  w.viewport().syncNow();
  run(w, "ui_view_click", {{"points", points}});
  QTest::qWait(static_cast<int>(200 + 150 * points.size()));
}
std::vector<const doc::Object*> ofKind(app::MainWindow& w, const std::string& kind) {
  std::vector<const doc::Object*> out;
  for (const doc::Object& o : w.modeler().document().objects())
    if (const auto it = o.attributes.find("kind"); it != o.attributes.end() && it->second == kind) out.push_back(&o);
  return out;
}
bool row(app::MainWindow& w, int stage, const QString& title) {
  w.showPermitWorkflow();
  auto* phases = w.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
  if (phases->currentRow() == stage - 1) phases->setCurrentRow(stage == 1 ? 1 : 0);
  phases->setCurrentRow(stage - 1);
  auto* checks = w.findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
  // Read on the side where it takes more than 2 s (a machine with other work): waited for.
  for (int i = 0; i < 300 && !(checks->topLevelItemCount() > 0 && checks->isEnabled()); ++i) QTest::qWait(100);
  for (int i = 0; i < checks->topLevelItemCount(); ++i)
    if (checks->topLevelItem(i)->text(0).startsWith(title)) {
      checks->setCurrentItem(checks->topLevelItem(i));
      return true;
    }
  return false;
}
QPushButton* go(app::MainWindow& w) { return w.findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit")); }

QAction* action(app::MainWindow& w, const char* name) { return w.findChild<QAction*>(QLatin1String(name)); }
}  // namespace

class BlankWalk4Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    qputenv("SBR_AI_BRIDGE_NAME", QByteArray("sbr-blankwalk4-test-") + QByteArray::number(QCoreApplication::applicationPid()));
  }

  // A client gone while its click holds a window open: its answer was written into a socket deleted, and the program ended.
  void aClientGoneWhileItsWindowIsOpen() {
    app::MainWindow w;
    shown(w);
    w.setAiAccess(true);
    auto* socket = new QLocalSocket;
    socket->connectToServer(w.aiBridge()->serverName());
    QTRY_VERIFY(socket->state() == QLocalSocket::ConnectedState);
    bool open = false;
    QTimer::singleShot(600, &w, [&] {  // the client goes, then the person closes the window
      open = QApplication::activeModalWidget() != nullptr;
      socket->abort();
      QTimer::singleShot(600, &w, [] {
        if (auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget())) d->reject();
      });
    });
    socket->write(R"({"command": "ui_trigger", "args": {"action": "roofSettingsAction"}})" "\n");
    socket->flush();
    QTest::qWait(1800);
    QVERIFY(open);
    delete socket;
    QVERIFY(!run(w, "ui_windows").empty());  // still there, and answering
  }

  // A click on a grid crossing takes the crossing, not where a grid line meets a wall's face beside it.
  void theGridsCrossingComesFirst() {
    app::MainWindow w;
    shown(w);
    levels(w);
    run(w, "create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {M, M, M, M, M, M}}, {"y_spacings", {M, M, M, M}}});
    outerWalls(w, 550);
    run(w, "create_slab", {{"outline", {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}}}, {"top", 550}, {"thickness", 24}});
    run(w, "ui_plan", {{"level", "1FL"}});
    w.viewport().fitAll();
    w.activateTool(Id::Roof);
    w.viewport().syncNow();
    QTest::qWait(300);
    for (const auto& [x, y] : {std::pair{0.0, 0.0}, {6 * M, 0.0}, {6 * M, 4 * M}, {0.0, 4 * M}, {3 * M, 0.0}})
      for (const QPoint& off : {QPoint(0, 0), QPoint(1, -1), QPoint(-2, 1)}) {
        const auto r = w.viewport().snap(w.viewport().toWidget(gp_Pnt(x, y, 550)) + off, std::nullopt, std::nullopt, std::nullopt);
        QVERIFY2(std::hypot(r.point.X() - x, r.point.Y() - y) < 0.1, qPrintable(QStringLiteral("%1,%2 -> %3,%4").arg(x).arg(y).arg(r.point.X()).arg(r.point.Y())));
      }
  }

  // A wall pushed a bay out goes square to itself though the two places clicked are not quite across from each other; ↓ lets it go.
  void aWallGoesSquare() {
    for (const bool freely : {false, true}) {
      app::MainWindow w;
      shown(w);
      levels(w);
      outerWalls(w, 550);
      doc::ObjectId east;
      for (const doc::Object* o : ofKind(w, "wall"))
        if (const auto line = doc::Modeler::wallReferenceLine(w.modeler().document(), *o); line && std::abs(line->first.X() - 6 * M) < 1 && std::abs(line->second.X() - 6 * M) < 1) east = o->id;
      QVERIFY(!east.empty());
      const auto lowOf = [&] {
        const auto line = doc::Modeler::wallReferenceLine(w.modeler().document(), *w.modeler().document().find(east));
        return line ? std::min(line->first.Y(), line->second.Y()) : 1e9;
      };
      const double before = lowOf();
      run(w, "ui_plan", {{"level", "1FL"}});
      w.viewport().fitAll();
      w.setSelection({east});
      w.activateTool(Id::Move);
      clicks(w, json::array({json{6 * M, 1500, 550}}));
      if (freely) {
        run(w, "ui_view_hover", {{"at", {7 * M, 1720, 550}}});
        QTest::keyClick(&w.viewport(), Qt::Key_Down);
      }
      clicks(w, json::array({json{7 * M, 1720, 550}}));
      const auto line = doc::Modeler::wallReferenceLine(w.modeler().document(), *w.modeler().document().find(east));
      QVERIFY(line);
      const double low = lowOf() - before;
      QVERIFY(line->first.X() > 6.5 * M);
      if (!freely) QVERIFY2(std::abs(low) < 0.1, qPrintable(QString::number(low)));
      else QVERIFY2(std::abs(low) > 20.0, qPrintable(QString::number(low)));
    }
  }

  // Stage 3: the floor in one press; stage 6: where a roof is missing, and the balcony by its name.
  void theStagesOfferFloorRoofAndBalcony() {
    app::MainWindow w;
    shown(w);
    levels(w);
    outerWalls(w, 550);
    QVERIFY(row(w, 3, QStringLiteral("1FL の床")));
    QCOMPARE(go(w)->text(), QStringLiteral("外壁の内側に床を作る"));
    go(w)->click();
    QTRY_COMPARE(ofKind(w, "slab").size(), std::size_t(1));
    QVERIFY(!row(w, 3, QStringLiteral("1FL の床")));
    run(w, "create_wall", {{"points", {{0, 0}, {3 * M, 0}, {3 * M, 4 * M}, {0, 4 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2800}, {"base", 3450}});
    run(w, "create_roof", {{"outline", {{0, 0}, {3 * M, 0}, {3 * M, 4 * M}, {0, 4 * M}}}, {"kind", "gable"}, {"height", 6250}, {"pitch", 4}});
    QVERIFY(row(w, 6, QStringLiteral("屋根の無い所（1FL）")));
    go(w)->click();
    QCOMPARE(w.activeTool()->name(), QStringLiteral("屋根"));
    QCOMPARE(std::lround(w.viewport().workOffset()), 550L);
    w.activateTool(Id::Select);
    w.setSelection({});
    QVERIFY(row(w, 6, QStringLiteral("バルコニー")));
    QVERIFY(!w.findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"))->currentItem()->isHidden());
    QCOMPARE(go(w)->text(), QStringLiteral("バルコニーを付ける"));
    go(w)->click();
    QVERIFY(w.statusText().contains(QStringLiteral("クリック")));
    clicks(w, json::array({json{1.5 * M, 0, 3450}}));
    QTRY_COMPARE(ofKind(w, "balcony").size(), std::size_t(1));
    // Once only: the next wall clicked is just selected.
    clicks(w, json::array({json{0, 2 * M, 3450}}));
    QCOMPARE(ofKind(w, "balcony").size(), std::size_t(1));
    // From the roof's menu with the wall selected already.
    doc::ObjectId north;
    for (const doc::Object* o : ofKind(w, "wall"))
      if (const auto line = doc::Modeler::wallReferenceLine(w.modeler().document(), *o);
          line && std::abs(line->first.Y() - 4 * M) < 1 && std::abs(line->second.Y() - 4 * M) < 1 && w.modeler().document().worldBounds(*o).CornerMin().Z() > 3000) north = o->id;
    w.setSelection({north});
    action(w, "balconyAction")->trigger();
    QTRY_COMPARE(ofKind(w, "balcony").size(), std::size_t(2));
    // The roofs without a build-up are selected together, and take one together (one undo step).
    run(w, "create_roof", {{"outline", {{3 * M, 0}, {6 * M, 0}, {6 * M, 4 * M}, {3 * M, 4 * M}}}, {"kind", "shed"}, {"height", 3450}, {"pitch", 2}});
    QVERIFY(row(w, 6, QStringLiteral("屋根の構成")));
    go(w)->click();
    QCOMPARE(w.selection().size(), std::size_t(2));
    auto* build = w.findChild<QComboBox*>(QStringLiteral("roofBuildUp"));
    QVERIFY(build);
    const int metal = build->findData(QStringLiteral("metal_standing_seam"));
    QVERIFY(metal > 0);
    const auto steps = w.modeler().history().undoCount();
    build->setCurrentIndex(metal);
    emit build->activated(metal);
    QTRY_VERIFY(!row(w, 6, QStringLiteral("屋根の構成")));
    QCOMPARE(w.modeler().history().undoCount(), steps + 1);
  }

  // A stage with nothing left leads on; a site drawn says what its button does now; the ground's outline waits for the walls.
  void whatToPressNext() {
    app::MainWindow w;
    shown(w);
    levels(w);
    QVERIFY(row(w, 1, QStringLiteral("敷地境界")));
    QCOMPARE(go(w)->text(), QStringLiteral("敷地の形を描く"));
    run(w, "create_polygon", {{"points", {{-3000, -3000, 0}, {9000, -3000, 0}, {9000, 8000, 0}, {-3000, 8000, 0}}}});
    QVERIFY(row(w, 1, QStringLiteral("敷地境界")));
    QCOMPARE(go(w)->text(), QStringLiteral("描いた輪郭を敷地境界にする"));
    run(w, "set_site_boundary", {{"outline", w.modeler().document().objects().back().id}, {"source", "架空"}});
    auto* checks = w.findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    QVERIFY(row(w, 1, QStringLiteral("接地外周")));
    QCOMPARE(checks->currentItem()->text(1), QStringLiteral("建物の後で"));
    outerWalls(w, 550);
    QVERIFY(row(w, 1, QStringLiteral("接地外周")));
    QCOMPARE(checks->currentItem()->text(1), QStringLiteral("未入力"));
    run(w, "create_roof", {{"outline", {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}}}, {"kind", "gable"}, {"height", 3450}, {"pitch", 4}});
    const auto roof = ofKind(w, "roof").front()->id;
    run(w, "set_roof_type", {{"ids", {roof}}, {"type", "metal_standing_seam"}});
    run(w, "fit_walls_to_roof", {{"roof", roof}});
    QVERIFY(row(w, 6, QStringLiteral("バルコニー")));
    auto* onward = w.findChild<QPushButton*>(QStringLiteral("permitWorkflowGoNext"));
    QTRY_VERIFY(!onward->isHidden());
    QVERIFY2(onward->text().startsWith(QStringLiteral("次の工程へ：7")), qPrintable(onward->text()));
    onward->click();
    QCOMPARE(w.findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"))->currentRow(), 6);
  }

  // The table of rooms: the uses by the names, the ceiling once, 「玄関ドア」, the top storey's height, the walls below.
  void theTableOfRooms() {
    app::MainWindow w;
    shown(w);
    levels(w);
    action(w, "layoutStoreyAction")->trigger();
    auto* dialog = w.findChild<QDialog*>(QStringLiteral("layoutStoreyDialog"));
    QVERIFY(dialog);
    QCOMPARE(dialog->findChild<QSpinBox*>(QStringLiteral("layoutStoreyHeight"))->value(), 0);
    auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("layoutStoreyRooms"));
    const QStringList cells{QStringLiteral("玄関"), QString(), QStringLiteral("0"), QStringLiteral("0"), QStringLiteral("3640"), QStringLiteral("2730"), QStringLiteral("南 玄関ドア")};
    for (int c = 0; c < cells.size(); ++c)
      if (c != 1) table->item(0, c)->setText(cells[c]);
    QCOMPARE(table->item(0, 1)->text(), QStringLiteral("玄関"));
    dialog->findChild<QPushButton*>(QStringLiteral("layoutStoreyMake"))->click();
    QTest::qWait(300);
    run(w, "ui_click", {{"widget", "適用"}});
    QTRY_COMPARE(w.modeler().rooms().size(), std::size_t(1));
    const auto schedule = doc::roomSchedule(w.modeler().document());
    QCOMPARE(schedule.rows.front().ceilingHeight, 2400.0);
    QCOMPARE(QString::fromStdString(schedule.rows.front().use), QStringLiteral("玄関"));
    action(w, "layoutStoreyAction")->trigger();
    QTRY_VERIFY(w.findChild<QDialog*>(QStringLiteral("layoutStoreyDialog")));
    dialog = w.findChild<QDialog*>(QStringLiteral("layoutStoreyDialog"));
    QVERIFY(dialog->findChild<QComboBox*>(QStringLiteral("layoutStoreyLevel"))->currentText().startsWith(QStringLiteral("2FL")));
    QCOMPARE(dialog->findChild<QSpinBox*>(QStringLiteral("layoutStoreyHeight"))->value(), 2900);  // as the storey below
    const QImage picture = dialog->findChild<QWidget*>(QStringLiteral("layoutStoreyPicture"))->grab().toImage();
    int brown = 0;
    for (int y = 0; y < picture.height(); ++y)
      for (int x = 0; x < picture.width(); ++x) brown += picture.pixelColor(x, y) == QColor(225, 170, 120) ? 1 : 0;
    QVERIFY2(brown > 200, qPrintable(QString::number(brown)));
  }

  // A stair turned by its button, one undo step; a room's name at the top of its attributes.
  void stairAndRoomName() {
    app::MainWindow w;
    shown(w);
    levels(w);
    outerWalls(w, 550);
    run(w, "create_slab", {{"outline", {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}}}, {"top", 3450}, {"thickness", 24}});
    const auto made = w.modeler().createStair([] {
      geom::StairSpec s;
      s.path = {{600, 600, 0}, {600, 600 + 2 * M, 0}, {600 + M, 600 + 2 * M, 0}, {600 + M, 600, 0}};
      s.base = 550, s.rise = 2900, s.width = 780, s.handrail = "left";
      return s;
    }());
    QVERIFY(made);
    w.modeler().openFloorForStair(*made);
    w.setSelection({*made});
    auto* reverse = w.findChild<QPushButton*>(QStringLiteral("stairReverse"));
    QVERIFY(reverse);
    const auto steps = w.modeler().document().sequence();
    reverse->click();
    QTRY_VERIFY(w.modeler().document().sequence() != steps);
    auto now = w.modeler().stairInfo(*made);
    QVERIFY(now);
    QCOMPARE(std::lround(now->spec.path.front().X()), std::lround(600 + M));
    QCOMPARE(now->spec.handrail, std::string("right"));
    run(w, "undo");
    QCOMPARE(std::lround(w.modeler().stairInfo(*made)->spec.path.front().X()), 600L);
    run(w, "create_room", {{"at", {3000, 3000, 550}}, {"name", "寝室"}});
    QCOMPARE(w.modeler().rooms().size(), std::size_t(1));
    w.setSelection({w.modeler().rooms().front().id});
    auto* name = w.findChild<QLineEdit*>(QStringLiteral("roomName"));
    QVERIFY(name);
    QCOMPARE(name->text(), QStringLiteral("寝室"));
    name->setText(QStringLiteral("主寝室"));
    emit name->editingFinished();
    QTRY_COMPARE(w.modeler().rooms().front().name, std::string("主寝室"));
  }
};

QTEST_MAIN(BlankWalk4Gui)
#include "test_blankwalk4_gui.moc"
