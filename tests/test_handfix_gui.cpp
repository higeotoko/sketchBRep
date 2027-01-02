// Lane handfix (docs/lanes/handfix.md): the 画面・言葉 fixes from the pre-check of docs/417 C (handson-pre §3).
//  - a door / window's row, with the whole wall picked, offers 庇・ポーチ・段・出窓 (「この扉に付ける ▾」);
//  - in a plan, a click on a door's place picks that opening (before what is drawn over it);
//  - the timber frame dialog, opened with nothing picked, makes the model's one frame again (its title says so) and
//    shows the braces by the grid's axis names;
//  - the 水回り・塀・杭・土台・柱・梁 buttons sit on their own toolbar row, with tooltips that say what they do;
//  - a site tool snaps to nothing of the model above its ceiling (a roof's corner seen from above).
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QMenu>
#include <QMessageBox>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTableWidget>
#include <QToolBar>
#include <QToolButton>
#include <functional>
#include <TopoDS.hxx>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
using namespace sbr;
using json = nlohmann::json;
using sbr::app::ElementRef;

namespace {
constexpr double M = 910;
void whenDialog(QObject* owner, const QString& name, std::function<void(QDialog*)> step) {
  auto* timer = new QTimer(owner);
  QObject::connect(timer, &QTimer::timeout, [timer, name, step] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog || dialog->objectName() != name) return;
    timer->stop();
    timer->deleteLater();
    step(dialog);
  });
  timer->start(50);
}
// Message boxes are answered no and named; a window nobody answers is closed (the test then fails on what it missed).
void closeBoxes(QObject* owner, QString* said) {
  auto* timer = new QTimer(owner);
  QObject::connect(timer, &QTimer::timeout, [said] {
    if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
      *said += box->windowTitle() + QStringLiteral(": ") + box->text() + QStringLiteral("\n");
      box->reject();
    }
  });
  timer->start(200);
}
void send(QWidget* w, QEvent::Type type, const QPoint& pos, Qt::MouseButton button, Qt::MouseButtons buttons) {
  QMouseEvent event(type, QPointF(pos), QPointF(w->mapToGlobal(pos)), button, buttons, Qt::NoModifier);
  QApplication::sendEvent(w, &event);
}
void click(QWidget* w, const QPoint& pos) {
  send(w, QEvent::MouseMove, pos, Qt::NoButton, Qt::NoButton);
  send(w, QEvent::MouseButtonPress, pos, Qt::LeftButton, Qt::LeftButton);
  send(w, QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton);
  QTest::qWait(20);
}
}  // namespace

class HandfixGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // §3 の 2: the porch / bay window entrance from the wall's rows, and a door picked by a click in the plan.
  void porchAndBayWindowFromTheWallAndThePlan() {
    app::MainWindow w;
    w.resize(1600, 1100);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString said;
    closeBoxes(&w, &said);
    api::CommandApi api{m};
    const auto ok = [&api](const std::string& command, const json& args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", json());
    };
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
    const json walls = ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                          {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
    const std::string south = walls.at("ids")[3];
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {2 * M, 0, 1600}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {4.5 * M, 0, 2100}}, {"width", 1690}, {"height", 1170}, {"sill", 900}});
    const auto openings = m.openings(south);
    QVERIFY(openings && openings->size() == 2);
    std::size_t door = 0, window = 0;
    for (const auto& o : *openings) (o.sill < 1.0 ? door : window) = o.index;
    QVERIFY(door && window);

    // 1. The whole wall picked: each row has 「この扉に付ける ▾」 / 「この窓に付ける ▾」 with the same choices.
    w.setSelection({south});
    QApplication::processEvents();
    QToolButton* doorButton = nullptr;
    QTRY_VERIFY((doorButton = w.findChild<QToolButton*>(QStringLiteral("openingAttach%1").arg(door))) != nullptr);
    auto* windowButton = w.findChild<QToolButton*>(QStringLiteral("openingAttach%1").arg(window));
    QVERIFY(windowButton && doorButton->menu() && windowButton->menu());
    QVERIFY(doorButton->text().contains(QStringLiteral("扉")));
    QVERIFY(doorButton->menu()->findChild<QAction*>(QStringLiteral("openingPorch%1").arg(door)));
    QVERIFY(doorButton->menu()->findChild<QAction*>(QStringLiteral("openingSteps%1").arg(door)));
    QVERIFY(!doorButton->menu()->findChild<QAction*>(QStringLiteral("openingBayWindow%1").arg(door)));
    QVERIFY(windowButton->menu()->findChild<QAction*>(QStringLiteral("openingBayWindow%1").arg(window)));
    bool porchOpened = false;
    whenDialog(&w, QStringLiteral("porchDialog"), [&](QDialog* dialog) {
      porchOpened = dialog->windowTitle() == QStringLiteral("ポーチを付ける");
      dialog->reject();
    });
    doorButton->menu()->findChild<QAction*>(QStringLiteral("openingPorch%1").arg(door))->trigger();
    QTRY_VERIFY2(porchOpened, qPrintable(said));
    bool bayOpened = false;
    whenDialog(&w, QStringLiteral("bayWindowDialog"), [&](QDialog* dialog) {
      bayOpened = dialog->windowTitle() == QStringLiteral("出窓にする");
      dialog->reject();
    });
    windowButton->menu()->findChild<QAction*>(QStringLiteral("openingBayWindow%1").arg(window))->trigger();
    QTRY_VERIFY2(bayOpened, qPrintable(said));

    // 2. In the 1FL plan, a click at the door's place (its hole: nothing of the wall there to pick)
    //    picks the door itself, and its row offers the porch.
    w.setSelection({});
    auto& vp = w.viewport();
    vp.lockView(app::Viewport::StandardView::Top);
    vp.setWorkOffset(600);
    vp.setPlanCut(600 + 1100);
    w.activateTool(app::MainWindow::ToolId::Select);
    vp.syncNow();
    QTest::qWait(100);
    click(&vp, vp.toWidget(gp_Pnt(2 * M, -20, 600 + 1100)));
    QApplication::processEvents();
    QCOMPARE(w.selectedOpening(), door);
    QTRY_VERIFY(w.findChild<QToolButton*>(QStringLiteral("openingPorch")) != nullptr);
    QVERIFY(said.isEmpty());
  }

  // §3 の 4・13: the one frame made again when nothing is picked; braces by the grid's names.
  void frameDialogMakesTheOneFrameAgain() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    QString said;
    closeBoxes(&w, &said);
    const auto grid = m.createGridLines(gp_Pnt(0, 0, 0), {910, 910, 455, 455, 910}, {910, 910, 910});
    QVERIFY2(grid, grid.error().c_str());
    const auto made = m.generateFrame(json{{"inputs", {{"grid", grid->grid},
                                                       {"braces", json::array({{{"storey", 1}, {"from", {0, 0}}, {"to", {2, 0}}}})}}}}
                                          .dump());
    QVERIFY2(made, made.error().c_str());
    const std::string frame = json::parse(*made).at("frame");
    w.setSelection({});
    bool seen = false;
    QString what;
    whenDialog(&w, QStringLiteral("timberFrameDialog"), [&](QDialog* dialog) {
      auto* replace = dialog->findChild<QCheckBox*>(QStringLiteral("timberReplace"));
      auto* braces = dialog->findChild<QTableWidget*>(QStringLiteral("timberBraces"));
      if (!replace || !braces || braces->rowCount() != 1) {
        what = QStringLiteral("no replace box or braces");
        dialog->reject();
        return;
      }
      auto* fromX = qobject_cast<QSpinBox*>(braces->cellWidget(0, 1));
      auto* toX = qobject_cast<QSpinBox*>(braces->cellWidget(0, 3));
      auto* fromY = qobject_cast<QSpinBox*>(braces->cellWidget(0, 2));
      what = dialog->windowTitle() + QStringLiteral(" / ") + fromX->text() + QStringLiteral(" ") + toX->text() + QStringLiteral(" ") + fromY->text();
      seen = dialog->windowTitle().contains(QStringLiteral("作り直す")) && replace->isChecked() && replace->isEnabled() &&
             fromX->value() == 0 && toX->value() == 2 && fromX->text() != QStringLiteral("0") && toX->text() != QStringLiteral("2") &&
             fromY->text() != QStringLiteral("0");
      dialog->reject();
    });
    w.findChild<QAction*>(QStringLiteral("timberFrameAction"))->trigger();
    QTRY_VERIFY2(seen, qPrintable(what + QStringLiteral(" | ") + said));
    (void)frame;
  }

  // §3 の 3: the second row and the buttons' tooltips.
  void secondRowAndTooltips() {
    app::MainWindow w;
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto* second = w.findChild<QToolBar*>(QStringLiteral("architectureToolbar2"));
    QVERIFY(second && second->isVisible());
    for (const char* name : {"architectureFixture", "architectureMember_sill", "architectureMember_column", "architectureMember_beam"}) {
      auto* button = second->findChild<QToolButton*>(QLatin1String(name));
      QVERIFY2(button, name);
      QVERIFY2(button->toolTip().size() > 6, qPrintable(button->toolTip()));
      // the action changing (checked) keeps the tooltip
      if (button->defaultAction()) button->defaultAction()->setChecked(!button->defaultAction()->isChecked());
      QVERIFY2(button->toolTip().size() > 6, qPrintable(button->toolTip()));
    }
    QCOMPARE(second->findChild<QToolButton*>(QStringLiteral("architectureMember_sill"))->text(), QStringLiteral("土台"));
  }

  // §3 の 9: with a ceiling, a high corner is not snapped to (the point is on the work plane where the cursor is).
  void siteToolsDoNotSnapToTheRoof() {
    app::MainWindow w;
    w.resize(1400, 1000);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const json r = json::parse(api.execute(json{{"command", "create_box"}, {"args", {{"origin", {0, 0, 5000}}, {"width", 4000}, {"depth", 3000}, {"height", 1000}}}}.dump()));
    QVERIFY2(r.value("ok", false), r.dump().c_str());
    auto& vp = w.viewport();
    vp.lockView(app::Viewport::StandardView::Top);
    vp.setWorkOffset(0);
    vp.syncNow();
    QTest::qWait(100);
    const QPoint atCorner = vp.toWidget(gp_Pnt(0, 0, 6000)) + QPoint(4, 4);
    const auto free = vp.snap(atCorner, std::nullopt, std::nullopt, std::nullopt, {}, {}, std::nullopt);
    QVERIFY(free.kind == snap::SnapKind::Endpoint);
    vp.setSnapCeiling(2500.0);
    const auto held = vp.snap(atCorner, std::nullopt, std::nullopt, std::nullopt, {}, {}, std::nullopt);
    QVERIFY(held.kind == snap::SnapKind::WorkPlane);
    QVERIFY(held.point.Distance(gp_Pnt(0, 0, 0)) > 1.0);  // where the cursor is, not the corner
    vp.setSnapCeiling(std::nullopt);
  }
};

QTEST_MAIN(HandfixGui)
#include "test_handfix_gui.moc"
