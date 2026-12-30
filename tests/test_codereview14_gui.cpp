// Lane codereview14 (docs/lanes/codereview14.md): what the screen did wrongly in what base495 to base513 added.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>
#include <functional>
#include <nlohmann/json.hpp>
#include "AiBridge.h"
#include "MainWindow.h"
#include "PermitWorkflowPanel.h"
#include "Viewport.h"
#include "sbr/doc/EditEffects.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using json = nlohmann::json;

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
app::PermitWorkflowPanel* workflow(app::MainWindow& w) {
  w.showPermitWorkflow();
  for (QWidget* child : w.findChildren<QWidget*>())
    if (auto* p = dynamic_cast<app::PermitWorkflowPanel*>(child)) return p;
  return nullptr;
}
void send(app::Viewport& v, QEvent::Type type, const QPoint& at, Qt::MouseButton button, Qt::MouseButtons down) {
  QMouseEvent e(type, QPointF(at), v.mapToGlobal(QPointF(at)), button, down, Qt::NoModifier);
  QApplication::sendEvent(&v, &e);
}
void click(app::Viewport& v, const gp_Pnt& p) {
  const QPoint at = v.toWidget(p);
  send(v, QEvent::MouseMove, at, Qt::NoButton, Qt::NoButton);
  send(v, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
  send(v, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton);
  QTest::qWait(QApplication::doubleClickInterval() + 20);
}
double middleY(app::MainWindow& w, const std::string& id) {
  const Bnd_Box b = w.modeler().document().worldBounds(*w.modeler().document().find(id));
  return (b.CornerMin().Y() + b.CornerMax().Y()) / 2;
}
// Outside walls round 6 x 4 bays, and one inside on Y = 2 bays.
std::string house(app::MainWindow& w) {
  run(w, "set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2700}}}}});
  run(w, "create_grid", {{"x_spacings", {M, M, M, M, M, M}}, {"y_spacings", {M, M, M, M}}});
  run(w, "create_wall", {{"points", {{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
  return run(w, "create_wall", {{"points", {{0, 2 * M}, {4 * M, 2 * M}}}, {"type", "interior_board"}, {"height", 2700}}).at("ids")[0];
}
}  // namespace

class CodeReview14Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName(QStringLiteral("SketchBRepTests"));
    QCoreApplication::setApplicationName(QStringLiteral("codereview14"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
  }

  // A file opened is no edit: neither over the empty model the app starts with, nor over the file it was saved from.
  void aFileOpenedIsNotTheLastEdit() {
    QTemporaryDir dir;
    const QString first = dir.filePath(QStringLiteral("一.sbr")), second = dir.filePath(QStringLiteral("二.sbr"));
    {
      app::MainWindow made;
      house(made);
      QVERIFY(made.saveFile(first));
      std::string wall;
      for (const auto& o : made.modeler().document().objects())
        if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "wall" && wall.empty()) wall = o.id;
      run(made, "place_openings", {{"host", wall}, {"face_normal", {-1, 0, 0}}, {"at", {0, 2.5 * M, 1500}}, {"width", 1650}, {"height", 1100}, {"sill", 900}});
      QVERIFY(made.saveFile(second));
    }
    app::MainWindow w;
    shown(w);
    auto* panel = workflow(w);
    QVERIFY(panel);
    panel->setCountAfterMs(0);
    auto* button = w.findChild<QToolButton*>(QStringLiteral("permitWorkflowEffects"));
    for (const QString& file : {QString(), first, second}) {
      if (!file.isEmpty()) QVERIFY(w.openFile(file));
      QTRY_VERIFY_WITH_TIMEOUT(panel->counted() && panel->effectsKnown(), 90000);
      QVERIFY2(panel->effectsShown().none(), qPrintable(file));
      QVERIFY(button->isHidden());
    }
  }

  // Esc while a wall is dragged inside a group being edited gives the drag up; the group is left by the next one.
  void escGivesUpAWallDraggedInAGroup() {
    app::MainWindow w;
    shown(w);
    const std::string wall = house(w);
    const auto group = w.modeler().group({wall}, "間仕切り");
    QVERIFY(group.ok());
    run(w, "ui_plan", {{"level", "1FL"}});
    w.enterGroup(*group);
    w.activateTool(app::MainWindow::ToolId::Select);
    w.viewport().fitAll();
    w.viewport().syncNow();
    QTest::qWait(300);
    const gp_Pnt at(1.5 * M, 2 * M, 1100);
    click(w.viewport(), at);
    QVERIFY2(w.selection() == std::vector<doc::ObjectId>{wall}, w.selection().empty() ? "nothing chosen" : w.modeler().document().find(w.selection().front())->name.c_str());
    const double y = middleY(w, wall);
    const QPoint from = w.viewport().toWidget(at), to = w.viewport().toWidget(at.Translated(gp_Vec(0, -M, 0)));
    send(w.viewport(), QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
    for (int i = 1; i <= 4; ++i) send(w.viewport(), QEvent::MouseMove, from + (to - from) * i / 4, Qt::NoButton, Qt::LeftButton);
    QVERIFY(w.viewport().markCount("walldrag") > 0);
    QTest::keyClick(&w.viewport(), Qt::Key_Escape);
    QCOMPARE(w.viewport().markCount("walldrag"), std::size_t{0});
    send(w.viewport(), QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
    QVERIFY2(std::abs(middleY(w, wall) - y) < 1, qPrintable(QString::number(middleY(w, wall))));
    QCOMPARE(w.modeler().activeGroup(), *group);
    QTest::keyClick(&w.viewport(), Qt::Key_Escape);
    QVERIFY(w.modeler().activeGroup().empty());
  }

  // What stands off its wall is marked only where it is shown itself: not on another storey, not with its frame hidden.
  void whatIsOffIsNotMarkedWhereItIsHidden() {
    app::MainWindow w;
    shown(w);
    QVERIFY(w.openFile(QStringLiteral(SBR_SOURCE_DIR "/examples/example_h.sbr")));
    std::string wall, frame;
    for (const auto& o : w.modeler().document().objects()) {
      if (o.name == "壁 8") wall = o.id;
      const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base);
      if (g && !g->constructionFrame.empty()) frame = o.id;
    }
    QVERIFY(!wall.empty() && !frame.empty());
    run(w, "move", {{"ids", {wall}}, {"vector", {0, -455, 0}}});
    QTRY_VERIFY_WITH_TIMEOUT(w.viewport().markCount("offwalls") > 0, 8000);
    const auto marks = w.viewport().markCount("offwalls");
    double second = 0, eaves = 0;
    for (const auto& l : w.modeler().document().settings().levels) {
      if (l.name.find("2FL") != std::string::npos) second = l.elevation;
      eaves = std::max(eaves, l.elevation);
    }
    w.viewport().showStorey(app::Viewport::StoreyShown{second, eaves});
    QTRY_COMPARE_WITH_TIMEOUT(w.viewport().markCount("offwalls"), std::size_t{0}, 5000);
    w.viewport().showStorey(std::nullopt);
    QTRY_COMPARE_WITH_TIMEOUT(w.viewport().markCount("offwalls"), marks, 5000);
    QVERIFY(w.modeler().setVisible(frame, false).ok());
    QTRY_COMPARE_WITH_TIMEOUT(w.viewport().markCount("offwalls"), std::size_t{0}, 5000);
  }

  // The places dug down take full-width digits, as every other field for a number.
  void theDugPlacesTakeFullWidthDigits() {
    app::MainWindow w;
    shown(w);
    auto& m = w.modeler();
    const json sills = json::array({{{"from", {4, 0}}, {"to", {4, 4}}}});
    const json f = run(w, "generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"interior_sills", sills}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    const json outline = json::array({{3640, 0}, {5460, 0}, {5460, 3640}, {3640, 3640}});
    const std::string plan = run(w, "generate_foundation", {{"inputs", {{"type", "mat"}, {"frame", f.at("frame")}, {"deep_zones", json::array({{{"outline", outline}, {"depth", 600}}})}}}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("foundation");
    auto* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [&w, timer] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!d || !d->findChild<QLineEdit*>(QStringLiteral("deepWorkSpace"))) return;
      timer->stop();
      d->findChild<QLineEdit*>(QStringLiteral("deepWorkSpace"))->setText(QStringLiteral("３００"));
      d->findChild<QPushButton*>(QStringLiteral("rebarApply"))->click();
      d->reject();
    });
    timer->start(50);
    w.findChild<QAction*>(QStringLiteral("foundationRebarAction"))->trigger();
    const json made = json::parse(m.document().find(plan)->attributes.at("foundation_plan"));
    QVERIFY2(QString::fromStdString(made.dump()).contains(QStringLiteral("\"work_space_mm\":300")), qPrintable(w.lastError()));
  }

  // The 基礎の丈 of a masonry wall is checked, so it has its field, and another edit does not drop it.
  void aMasonryWallKeepsItsFootingDepth() {
    app::MainWindow w;
    shown(w);
    const json wall = {{"points", {{0, 0}, {5000, 0}}}, {"structure", "masonry"}, {"wall_height_mm", 1000}, {"thickness_mm", 200}, {"footing_depth_mm", 350}, {"embedment_mm", 200}};
    run(w, "set_site_fences", {{"fences", json::array({wall})}});
    const auto kept = [&w] { return json::parse(w.modeler().document().settings().siteFences)["fences"][0].value("footing_depth_mm", 0.0); };
    QCOMPARE(kept(), 350.0);
    auto* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [timer] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!d || d->objectName() != QStringLiteral("siteFenceDialog")) return;
      timer->stop();
      d->findChild<QDoubleSpinBox*>(QStringLiteral("siteFenceFootingWidth"))->setValue(400);
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    timer->start(50);
    w.findChild<QAction*>(QStringLiteral("siteFenceAction"))->trigger();
    QCOMPARE(json::parse(w.modeler().document().settings().siteFences)["fences"][0].value("footing_width_mm", 0.0), 400.0);
    QCOMPARE(kept(), 350.0);
  }
};

QTEST_MAIN(CodeReview14Gui)
#include "test_codereview14_gui.moc"
