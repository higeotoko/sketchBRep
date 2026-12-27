// Lane wallmove1 (docs/lanes/wallmove1.md), docs/lanes/compare2.md §2:
// - a bearing wall's wall moved: the status bar, the wall quantity window say so, and 「耐力壁を今の壁に合わせる」 puts it right in one undo step;
// - a wall clicked first and then moved goes as the thing it is (it was reshaped by its corners, and refused);
// - in a plan the wall is picked before the post and the brace drawn in it, and a whole frame moved says so.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QStandardPaths>
#include <functional>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

namespace {
constexpr double M = 910;
json call(app::MainWindow& w, const std::string& command, json args = json::object()) {
  api::CommandApi api{w.modeler()};
  const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 600).c_str());
  return r.value("result", json::object());
}
double level(const doc::Modeler& m, const std::string& suffix) {
  for (const auto& l : m.document().settings().levels)
    if (l.name.size() >= suffix.size() && l.name.compare(l.name.size() - suffix.size(), suffix.size(), suffix) == 0) return l.elevation;
  return 0;
}
void whenDialog(const QString& name, std::function<void(QDialog*)> step) {
  auto* timer = new QTimer;
  QObject::connect(timer, &QTimer::timeout, [timer, name, step] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog || dialog->objectName() != name) return;
    timer->stop();
    timer->deleteLater();
    step(dialog);
  });
  timer->start(50);
}
// (sent to the view itself: QTest::mouseMove goes by the window system, where the real cursor is)
void move(app::Viewport& v, const gp_Pnt& p) {
  const QPointF at = v.toWidget(p);
  QMouseEvent e(QEvent::MouseMove, at, v.mapToGlobal(at), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
  QApplication::sendEvent(&v, &e);
}
void click(app::Viewport& v, const gp_Pnt& p, Qt::KeyboardModifiers with = {}) {
  const QPoint at = v.toWidget(p);
  move(v, p);
  QTest::mouseClick(&v, Qt::LeftButton, with, at);
  QTest::qWait(QApplication::doubleClickInterval() + 20);  // the next one is a click of its own
}
struct House {
  std::string inner, frame, bearing;
  double fl1 = 0;
};
// 6 x 4 bays; the outline walls, and an inner wall on Y3 from X1 to X5 with a brace from X2 to X3.
void makeHouse(app::MainWindow& w, House& h) {
  w.resize(1500, 950);
  w.show();
  QVERIFY(QTest::qWaitForWindowExposed(&w));
  auto& m = w.modeler();
  h.frame = call(w, "generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}}}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("frame");
  h.fl1 = level(m, "1FL");
  const double fl2 = level(m, "2FL");
  call(w, "create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"type", "exterior_siding"}, {"height", fl2 - h.fl1}, {"base", h.fl1}});
  h.inner = call(w, "create_wall", {{"points", json::array({{0, 2 * M}, {4 * M, 2 * M}})}, {"thickness", 130}, {"align", "center"}, {"height", fl2 - h.fl1}, {"base", h.fl1}}).at("ids")[0];
  json floor = {{"id", "1"}, {"area_m2", 19.87}, {"weight_kn", 40}, {"wind_x_m2", 12}, {"wind_y_m2", 12}, {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
  json floor2 = floor;
  floor2["id"] = "2";
  call(w, "set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "GUI テストの仮想入力"},
                                               {"floors", {floor, floor2}}, {"walls", json::array()}}}});
  h.bearing = call(w, "add_bearing_wall", {{"from", "X2/Y3"}, {"to", "X3/Y3"}, {"storey", 1}, {"kind", "brace_45x90"}, {"verified", true}, {"preview", false},
                                           {"expected_revision", m.history().revision()}}).value("id", std::string());
  QVERIFY(!h.bearing.empty());
}
void plan(app::MainWindow& w, const House& h) {
  auto& v = w.viewport();
  v.lockView(app::Viewport::StandardView::Top);
  v.setPlanCut(h.fl1 + 1100);
  v.fitAll();
  v.syncNow();
  QTest::qWait(50);
}
double middleY(app::MainWindow& w, const std::string& id) {
  const Bnd_Box b = w.modeler().document().worldBounds(*w.modeler().document().find(id));
  return (b.CornerMin().Y() + b.CornerMax().Y()) / 2;
}
}  // namespace

class WallMove1Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theBearingWallIsPutOnItsWall() {
    app::MainWindow w;
    House h;
    makeHouse(w, h);
    if (QTest::currentTestFailed()) return;
    auto* chip = w.findChild<QPushButton*>(QStringLiteral("bearingWallsOffChip"));
    QVERIFY(chip);
    QTest::qWait(1200);
    QVERIFY(!chip->isVisible());
    call(w, "move", {{"ids", {h.inner}}, {"vector", {0, 455, 0}}});
    QTRY_VERIFY_WITH_TIMEOUT(chip->isVisible(), 5000);
    QVERIFY2(chip->toolTip().contains(QStringLiteral("X2〜X3・Y3")), qPrintable(chip->toolTip()));
    const auto steps = w.modeler().history().undoCount();
    // Told not to: nothing changes.
    whenDialog(QStringLiteral("fitBearingWallsDialog"), [](QDialog* d) { d->reject(); });
    chip->click();
    QCOMPARE(w.modeler().history().undoCount(), steps);
    bool seen = false;
    whenDialog(QStringLiteral("fitBearingWallsDialog"), [&](QDialog* d) {
      auto* way = d->findChild<QComboBox*>(QStringLiteral("fitWay_") + QString::fromStdString(h.bearing));
      seen = way && way->currentData().toString() == QStringLiteral("as_said");
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    auto* action = w.findChild<QAction*>(QStringLiteral("fitBearingWallsAction"));
    QVERIFY(action);
    action->trigger();
    QVERIFY(seen);
    QCOMPARE(w.modeler().history().undoCount(), steps + 1);
    QVERIFY(!call(w, "check_wall_quantity").contains("walls_off"));
    QTRY_VERIFY_WITH_TIMEOUT(!chip->isVisible(), 5000);
    QVERIFY(w.modeler().undo());
    QCOMPARE(call(w, "check_wall_quantity").at("walls_off").size(), std::size_t{1});
  }

  // Clicked, then the Move tool: it goes as a thing.
  // What the frame would not pass any more is said with the ways, before anything is changed.
  void theWaysSayWhatWouldNotPass() {
    app::MainWindow w;
    w.resize(1500, 950);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    call(w, "open", {{"path", std::string(SBR_SOURCE_DIR) + "/examples/example_h.sbr"}});
    std::string host;
    for (const auto& o : w.modeler().document().objects())
      if (o.name == "壁 8") host = o.id;
    QVERIFY(!host.empty());
    call(w, "move", {{"ids", {host}}, {"vector", {0, 455, 0}}});
    const auto steps = w.modeler().history().undoCount();
    QString said;
    whenDialog(QStringLiteral("fitBearingWallsDialog"), [&](QDialog* d) {
      if (auto* label = d->findChild<QLabel*>(QStringLiteral("fitBearingWallsFails"))) said = label->text();
      d->grab().save(QStringLiteral("wallmove1_fit.png"));
      d->reject();
    });
    w.findChild<QAction*>(QStringLiteral("fitBearingWallsAction"))->trigger();
    QVERIFY2(said.contains(QStringLiteral("部材のぶつかり")), qPrintable(said));
    QCOMPARE(w.modeler().history().undoCount(), steps);
  }

  void aWallSelectedFirstIsMovedWhole() {
    app::MainWindow w;
    House h;
    makeHouse(w, h);
    if (QTest::currentTestFailed()) return;
    call(w, "delete", {{"ids", {h.frame}}});
    auto& v = w.viewport();
    v.setStandardView(app::Viewport::StandardView::Iso);
    v.fitObjects({h.inner});
    v.syncNow();
    const double before = middleY(w, h.inner);
    w.setElementSelection(v.allElements(h.inner));
    QVERIFY(w.elementSelection().size() > 2);
    const gp_Pnt from(2 * M, 2 * M, w.modeler().document().worldBounds(*w.modeler().document().find(h.inner)).CornerMax().Z());
    w.activateTool(app::MainWindow::ToolId::Move);
    click(v, from);
    move(v, from.Translated(gp_Vec(0, 300, 0)));
    QTest::keyClicks(&v, QStringLiteral("<0,455,0>"));
    QTest::keyClick(&v, Qt::Key_Return);
    QVERIFY2(w.lastError().isEmpty(), qPrintable(w.lastError()));
    QVERIFY2(std::abs(middleY(w, h.inner) - before - 455) < 1, qPrintable(QString::number(middleY(w, h.inner) - before)));
  }

  void inAPlanTheWallComesFirst() {
    app::MainWindow w;
    House h;
    makeHouse(w, h);
    if (QTest::currentTestFailed()) return;
    plan(w, h);
    auto& v = w.viewport();
    w.activateTool(app::MainWindow::ToolId::Select);
    const gp_Pnt brace(1.5 * M, 2 * M, h.fl1 + 1100), post(M, 2 * M, h.fl1 + 1100);
    for (const gp_Pnt& p : {brace, post}) {
      w.setSelection({});
      click(v, p);
      const auto now = w.selection();
      QVERIFY2(std::find(now.begin(), now.end(), h.inner) != now.end() || (!w.elementSelection().empty() && w.elementSelection().front().objectId == h.inner),
               now.empty() ? "nothing" : now.front().c_str());
    }
    // Alt: what is drawn there, the frame.
    w.setSelection({});
    click(v, post, Qt::AltModifier);
    const auto parts = w.modeler().document().subtree(h.frame);
    const std::string got = !w.elementSelection().empty() ? w.elementSelection().front().objectId : w.selection().empty() ? std::string() : w.selection().front();
    QVERIFY2(std::find(parts.begin(), parts.end(), got) != parts.end(), got.c_str());
    // The whole frame moved: it says so.
    w.setSelection({h.frame});
    w.activateTool(app::MainWindow::ToolId::Move);
    click(v, gp_Pnt(5 * M, M, h.fl1));
    move(v, gp_Pnt(5.5 * M, M, h.fl1));
    QTRY_VERIFY2(w.statusText().contains(QStringLiteral("まるごと")), qPrintable(w.statusText()));
    QTest::keyClick(&v, Qt::Key_Escape);
  }
};

QTEST_MAIN(WallMove1Gui)
#include "test_wallmove1_gui.moc"
