// Lane perfviewport (docs/lanes/perfviewport.md): the 3D view does again only what a change touched, and the permit
// workflow does not stop the screen while it reads a stage again after an edit.
//  - Fittings (frames, glass, leaves): a selection makes none; an edit makes those of the walls it changed only.
//  - The plan's wall lines: an edit cuts again only the walls it changed.
//  - X-ray changes only the see-through.
//  - A plan shows the floor's framing and boards faint, and picks what stands on the floor (an opening's wall, a box)
//    before them; the names of placed things (devices, fixtures) hide behind walls in 3D, stay on top in a plan.
//  - The permit workflow with stage 12 shown: an edit returns at once, the old rows greyed until the new ones come; they
//    are then those read on the spot. Its own mark button still shows the mark at once.
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QStandardPaths>
#include <QTreeWidget>
#include <nlohmann/json.hpp>

#include "MainWindow.h"
#include "PermitWorkflowPanel.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"

using namespace sbr;
using json = nlohmann::json;

namespace {
void settle() {
  for (int i = 0; i < 3; ++i) QApplication::processEvents();
}
QStringList rowsOf(QTreeWidget* checks) {
  QStringList out;
  for (int i = 0; i < checks->topLevelItemCount(); ++i)
    out << checks->topLevelItem(i)->text(0) + QStringLiteral("｜") + checks->topLevelItem(i)->text(1);
  return out;
}
}  // namespace

class PerfViewportGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void viewportDoesOnlyWhatChanged() {
    app::MainWindow w;
    w.resize(1200, 900);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    auto& vp = w.viewport();
    api::CommandApi api{m};
    const auto call = [&](const std::string& command, json args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s: %s", command.c_str(), r.dump().substr(0, 300).c_str());
      return r.value("result", json::object());
    };
    QVERIFY(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    const auto walls = call("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200},
                                            {"height", 2800}})["ids"];
    QCOMPARE(walls.size(), std::size_t(4));
    const std::string south = walls[0], east = walls[1];
    call("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"count", 2}, {"width", 1600}, {"height", 1200}, {"sill", 900}});
    call("set_opening_fittings", {{"host", south}, {"fitting", {{"type", "sliding_double"}}}});
    call("place_openings", {{"host", east}, {"face_normal", {1, 0, 0}}, {"count", 1}, {"width", 900}, {"height", 2100}, {"sill", 0}});
    call("set_opening_fittings", {{"host", east}, {"fitting", {{"type", "swing_single"}, {"hinge", "left"}, {"swing", "in"}}}});
    const std::string lone = call("create_wall", {{"points", {{0, 12000}, {4000, 12000}}}, {"thickness", 120}, {"height", 2400}})["ids"][0];
    call("place_openings", {{"host", lone}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 1200}, {"height", 1000}, {"sill", 900}});
    call("set_opening_fittings", {{"host", lone}, {"fitting", {{"type", "sliding_double"}}}});
    // A floor board under the floor level, and a box standing on the floor (a cupboard).
    const std::string board = call("create_box", {{"origin", {200, 200, -30}}, {"width", 7600}, {"depth", 5600}, {"height", 30}})["id"];
    const std::string box = call("create_box", {{"origin", {3000, 2000, 0}}, {"width", 800}, {"depth", 600}, {"height", 900}})["id"];
    QVERIFY(!board.empty() && !box.empty());
    vp.syncNow();
    settle();
    const std::size_t solids = vp.fittingSolidCount();
    QVERIFY(solids > 8);  // as test_gui (3 frames, 4 panes, 1 leaf) and the lone wall's window

    // A selection makes no fittings again.
    std::uint64_t builds = vp.fittingWallBuilds();
    w.setSelection({box});
    settle();
    w.setSelection({south});
    settle();
    w.setSelection({});
    settle();
    QCOMPARE(vp.fittingWallBuilds(), builds);
    // An edit of something else (the box moved) makes none; the walls' fittings stay.
    QVERIFY(m.move({box}, gp_Vec(100, 0, 0)));
    vp.syncNow();
    settle();
    QCOMPARE(vp.fittingWallBuilds(), builds);
    QCOMPARE(vp.fittingSolidCount(), solids);
    // A wall standing alone moved: its fittings only (one wall made again), the same number of solids. (A wall joined at
    // its corners changes its neighbours too: theirs are made again with it.)
    QVERIFY(m.move({lone}, gp_Vec(10, 0, 0)));
    vp.syncNow();
    settle();
    QCOMPARE(vp.fittingWallBuilds(), builds + 1);
    QCOMPARE(vp.fittingSolidCount(), solids);
    QVERIFY(m.undo());
    vp.syncNow();
    settle();
    QCOMPARE(vp.fittingWallBuilds(), builds + 1);  // lane guispeed1: undone, those from before come back (made again until then)
    QCOMPARE(vp.fittingSolidCount(), solids);

    // X-ray: the see-through only (no fittings made, every shown object half see-through), and back.
    builds = vp.fittingWallBuilds();
    vp.setXRay(true);
    settle();
    QVERIFY(vp.shownTransparency(box));
    QCOMPARE(*vp.shownTransparency(box), 0.5);
    QCOMPARE(*vp.shownTransparency(south), 0.5);
    vp.setXRay(false);
    settle();
    QCOMPARE(*vp.shownTransparency(box), 0.0);
    QCOMPARE(vp.fittingWallBuilds(), builds);

    // A plan at 1FL: the board under the floor faint, the box on it not; the walls' lines cut once per wall.
    vp.lockView(app::Viewport::StandardView::Top);
    vp.setPlanCut(1100.0);
    vp.setPlanFloor(0.0);
    vp.syncNow();
    settle();
    QVERIFY(vp.wallOutlineEdgeCount() > 0);
    QVERIFY(vp.shownTransparency(board));
    QVERIFY2(*vp.shownTransparency(board) > 0.7, qPrintable(QString::number(*vp.shownTransparency(board))));
    QCOMPARE(*vp.shownTransparency(box), 0.0);
    const std::uint64_t sections = vp.wallSections();
    w.setSelection({box});
    settle();
    QVERIFY(m.move({box}, gp_Vec(-100, 0, 0)));
    vp.syncNow();
    settle();
    QCOMPARE(vp.wallSections(), sections);  // nothing cut again for a selection or a box moved
    QVERIFY(m.move({lone}, gp_Vec(10, 0, 0)));
    vp.syncNow();
    settle();
    QCOMPARE(vp.wallSections(), sections + 1);  // the lone wall moved only
    QVERIFY(m.undo());
    vp.syncNow();
    settle();
    // Picking in the plan: the box over the board; in the door's gap, its wall (not the board under it).
    vp.fitAll();
    settle();
    vp.setPickMode(app::PickMode::Objects);
    QCOMPARE(vp.pickObject(vp.toWidget(gp_Pnt(3400, 2300, 900))), std::optional<doc::ObjectId>(box));
    QCOMPARE(vp.pickObject(vp.toWidget(gp_Pnt(1500, 1500, 0))), std::optional<doc::ObjectId>(board));
    const auto doorRows = doc::openingSchedule(m.document()).rows;
    std::optional<gp_Pnt> door;
    for (const auto& r : doorRows)
      if (r.host == east) door = r.center.Translated(gp_Vec(r.normal) * -100.0);
    QVERIFY(door);
    QCOMPARE(vp.pickObject(vp.toWidget(gp_Pnt(door->X(), door->Y(), 0))), std::optional<doc::ObjectId>(east));
    vp.setPickMode(app::PickMode::None);

    // A placed thing's name (a device): on top in the plan, hidden behind walls in 3D; a plain note stays on top.
    const std::string note = call("create_text", {{"position", {4000, 3000, 2500}}, {"text", "給気口"}})["id"];
    const std::string plain = call("create_text", {{"position", {4000, 3500, 2500}}, {"text", "メモ"}})["id"];
    QVERIFY(!note.empty() && !plain.empty());
    QVERIFY(m.setAttribute({note}, "kind", "device"));
    vp.syncNow();
    settle();
    QVERIFY(vp.labelOnTop(note));
    QVERIFY(vp.labelOnTop(plain));
    vp.setPlanFloor(std::nullopt);
    vp.setPlanCut(std::nullopt);
    vp.unlockView();
    vp.syncNow();
    settle();
    QVERIFY(!vp.annotationText(note).isEmpty());
    QVERIFY(!vp.labelOnTop(note));
    QVERIFY(vp.labelOnTop(plain));
    QCOMPARE(*vp.shownTransparency(board), 0.0);  // 3D: the board as it is
  }

  void permitWorkflowReadsAfterAnEditWithoutStopping() {
    app::MainWindow w;
    w.resize(1200, 900);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    auto& m = w.modeler();
    api::CommandApi api{m};
    const auto call = [&](const std::string& command, json args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      return r.value("result", json::object());
    };
    call("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 2}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    const std::string box = call("create_box", {{"origin", {9000, 9000, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}})["id"];
    QVERIFY(!box.empty());
    w.findChild<QAction*>(QStringLiteral("permitWorkflowAction"))->trigger();
    auto* dock = w.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
    QVERIFY(dock);
    app::PermitWorkflowPanel* panel = nullptr;
    for (QWidget* child : dock->findChildren<QWidget*>())
      if (auto* p = dynamic_cast<app::PermitWorkflowPanel*>(child)) panel = p;
    auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
    auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
    QVERIFY(panel && phases && checks);
    QTRY_VERIFY(dock->isVisible());
    phases->setCurrentRow(11);  // stage 12, read on the spot
    settle();
    QVERIFY(checks->topLevelItemCount() > 0);
    QVERIFY(!panel->showsOldRows());
    // An edit: back at once, the rows shown greyed while they are read on another thread (a stage that read in less
    // than 150 ms is read on the spot; here every one goes to the other thread).
    panel->setBackgroundFromMs(0);
    const std::uint64_t jobs = panel->jobsStarted();
    QVERIFY(m.move({box}, gp_Vec(0, 0, 10)));
    settle();
    QCOMPARE(panel->jobsStarted(), jobs + 1);
    if (panel->reading()) {
      QVERIFY(panel->showsOldRows());
      QVERIFY(!checks->isEnabled());
    }
    // Two more edits while it reads: one more reading after it, not one per edit.
    QVERIFY(m.move({box}, gp_Vec(0, 0, 10)));
    settle();
    QVERIFY(m.move({box}, gp_Vec(0, 0, 10)));
    settle();
    QTRY_VERIFY_WITH_TIMEOUT(!panel->reading() && !panel->showsOldRows(), 120000);
    QVERIFY(panel->jobsStarted() <= jobs + 3);
    QVERIFY(checks->isEnabled());
    const QStringList background = rowsOf(checks);
    // The same rows as read on the spot (another stage and back: kept with the document now).
    phases->setCurrentRow(2);
    settle();
    phases->setCurrentRow(11);
    settle();
    QCOMPARE(rowsOf(checks), background);
    // The panel's own mark: shown at once (no reading on another thread).
    phases->setCurrentRow(1);  // stage 2
    settle();
    auto* confirm = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowConfirm"));
    auto* confirmation = dock->findChild<QLabel*>(QStringLiteral("permitWorkflowConfirmation"));
    QVERIFY(confirm && confirmation);
    const std::uint64_t before = panel->jobsStarted();
    confirm->click();
    settle();
    QCOMPARE(panel->jobsStarted(), before);
    QVERIFY2(confirmation->text().contains(QStringLiteral("確認済み")), qPrintable(confirmation->text()));
  }
};

QTEST_MAIN(PerfViewportGui)
#include "test_perfviewport_gui.moc"
