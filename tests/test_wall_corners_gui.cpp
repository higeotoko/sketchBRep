// Roadmap C2-1 (docs/lanes/corners.md), on the screen: a wall's typed length from the end it was
// drawn from, its typed thickness, the rotate tool and push/pull on a wall's faces keep the
// corners closed, in one undo step, and the status bar says what went along.
#include <QtTest/QtTest>
#include <QAction>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <nlohmann/json.hpp>
#include "sbr/api/CommandApi.h"
#include <QMouseEvent>
#include <QStandardPaths>
#include <cmath>
#include <Bnd_Box.hxx>
#include "MainWindow.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Roof.h"
using namespace sbr;
using namespace sbr::app;

namespace {
void send(QWidget* w, QEvent::Type type, const QPoint& pos, Qt::MouseButton button, Qt::MouseButtons buttons) {
  QMouseEvent event(type, QPointF(pos), QPointF(w->mapToGlobal(pos)), button, buttons, Qt::NoModifier);
  QApplication::sendEvent(w, &event);
}
void move(QWidget* w, const QPoint& pos) { send(w, QEvent::MouseMove, pos, Qt::NoButton, Qt::NoButton); }
void click(QWidget* w, const QPoint& pos) {
  move(w, pos);
  send(w, QEvent::MouseButtonPress, pos, Qt::LeftButton, Qt::LeftButton);
  send(w, QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton);
  QTest::qWait(20);
}
void type(QWidget* w, const QString& text) {
  QTest::keyClicks(w, text);
  QTest::keyClick(w, Qt::Key_Return);
  QTest::qWait(50);
}

// A 6000 x 4000 room of 200 walls, mitred as the wall tool draws them, seen from the south-west.
struct Room {
  MainWindow window;
  Viewport* vp = nullptr;
  doc::ObjectId south, east, north, west;
  bool setUp() {
    window.resize(1280, 860);
    window.show();
    if (!QTest::qWaitForWindowExposed(&window)) return false;
    vp = &window.viewport();
    doc::CameraState cam;
    cam.eye = {3000 - 6000, 2000 - 8000, 9000};
    cam.target = {3000, 2000, 0};
    cam.up = {0, 0, 1};
    cam.perspective = false;
    cam.scale = 16000;
    vp->restoreCamera(cam);
    auto& m = window.modeler();
    m.setMitreNewWalls(true);
    const auto walls = m.createWalls({gp_Pnt(0, 0, 0), gp_Pnt(6000, 0, 0), gp_Pnt(6000, 4000, 0), gp_Pnt(0, 4000, 0), gp_Pnt(0, 0, 0)}, 200, 3000, 0);
    if (!walls || walls->size() != 4) return false;
    south = walls->at(0), east = walls->at(1), north = walls->at(2), west = walls->at(3);
    vp->syncNow();
    QTest::qWait(50);
    return true;
  }
  gp_Pnt low(const doc::ObjectId& id) {
    return geom::exactBounds(window.modeler().document().worldShape(*window.modeler().document().find(id))).CornerMin();
  }
  gp_Pnt high(const doc::ObjectId& id) {
    return geom::exactBounds(window.modeler().document().worldShape(*window.modeler().document().find(id))).CornerMax();
  }
  double size(const doc::ObjectId& id, const std::string& key) {
    const auto info = window.modeler().memberInfo(id);
    if (!info) return -1.0;
    for (const auto& f : info->fields)
      if (f.key == key) return f.value;
    return -1.0;
  }
  double roomArea() {
    const doc::RoomInfo room = window.modeler().roomAt(gp_Pnt(3000, 2000, 0));
    return room.closed ? room.centreArea : -1.0;
  }
  void select(const doc::ObjectId& id) {
    window.activateTool(MainWindow::ToolId::Select);
    window.setSelection({id});
    QApplication::processEvents();
  }
};
}  // namespace

class WallCornersGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // The properties: "動かす端" chooses the end that moves when the length is typed.
  void typedLengthMovesTheChosenEnd() {
    Room r;
    QVERIFY(r.setUp());
    auto& m = r.window.modeler();
    r.select(r.south);
    auto* ends = r.window.findChild<QComboBox*>(QStringLiteral("wallLengthEnd"));
    QVERIFY(ends);
    QCOMPARE(ends->count(), 2);
    QCOMPARE(ends->currentIndex(), 0);
    QVERIFY2(ends->itemText(1).contains(QStringLiteral("描き始め")) && ends->itemText(1).contains(QStringLiteral("X− 側")),
             qPrintable(ends->itemText(1)));
    QVERIFY2(ends->itemText(0).contains(QStringLiteral("X＋ 側")), qPrintable(ends->itemText(0)));
    ends->setCurrentIndex(1);
    emit ends->activated(1);
    auto* length = r.window.findChild<QDoubleSpinBox*>(QStringLiteral("partSize_length"));
    QVERIFY(length);
    const double westX = r.low(r.west).X(), eastX = r.low(r.east).X();
    const auto steps = m.history().undoCount();
    length->setValue(length->value() + 1000);
    emit length->editingFinished();
    QTRY_VERIFY(std::abs(r.low(r.west).X() - (westX - 1000)) < 1e-6);
    QVERIFY(std::abs(r.low(r.east).X() - eastX) < 1e-6);
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(std::abs(r.roomArea() - 28e6) < 1.0);
    QTRY_VERIFY2(r.window.statusText().contains(QStringLiteral("角の壁 1 枚")), qPrintable(r.window.statusText()));
    // The choice is kept for the next length typed (the panel is made again after each change).
    QApplication::processEvents();
    ends = r.window.findChild<QComboBox*>(QStringLiteral("wallLengthEnd"));
    QVERIFY(ends);
    QCOMPARE(ends->currentIndex(), 1);
    QVERIFY(m.undo());
    QVERIFY(std::abs(r.low(r.west).X() - westX) < 1e-6);
  }

  // The properties: a mitred wall's thickness can be typed; its neighbours follow its faces.
  void typedThicknessKeepsTheCorners() {
    Room r;
    QVERIFY(r.setUp());
    auto& m = r.window.modeler();
    r.select(r.south);
    auto* thickness = r.window.findChild<QDoubleSpinBox*>(QStringLiteral("partSize_thickness"));
    QVERIFY(thickness);
    QVERIFY(thickness->isEnabled());
    const auto steps = m.history().undoCount();
    thickness->setValue(300);
    emit thickness->editingFinished();
    QTRY_VERIFY(std::abs(r.size(r.south, "thickness") - 300) < 1e-9);
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(std::abs(r.low(r.south).Y() + 150) < 1e-6);
    QVERIFY(std::abs(r.roomArea() - 24e6) < 1.0);
    // Nothing missing, nothing twice: outside 6200 x 4250, inside 5800 x 3750.
    double total = 0.0;
    for (const auto& id : {r.south, r.east, r.north, r.west}) total += geom::volume(m.document().find(id)->shape);
    QVERIFY2(std::abs(total - (6200.0 * 4250 - 5800.0 * 3750) * 3000) < 20.0, qPrintable(QString::number(total, 'f', 1)));
    QTRY_VERIFY2(r.window.statusText().contains(QStringLiteral("つながっている壁 2 枚")), qPrintable(r.window.statusText()));
    QVERIFY(m.undo());
    QVERIFY(std::abs(r.size(r.south, "thickness") - 200) < 1e-9);
  }

  // The rotate tool: a wall turned keeps its corners; the menu's switch turns that off.
  void turnedWallKeepsItsCorners() {
    Room r;
    QVERIFY(r.setUp());
    auto& m = r.window.modeler();
    const double eastLength = r.size(r.east, "length");
    auto turn = [&] {
      r.select(r.south);
      r.window.activateTool(MainWindow::ToolId::Rotate);
      click(r.vp, r.vp->toWidget(gp_Pnt(3000, -2000, 0)));  // the centre, on the ground in front of the wall
      click(r.vp, r.vp->toWidget(gp_Pnt(5000, -2000, 0)));  // the reference direction
      move(r.vp, r.vp->toWidget(gp_Pnt(5000, -1600, 0)));
      type(r.vp, QStringLiteral("10"));
    };
    const auto steps = m.history().undoCount();
    turn();
    QVERIFY2(r.window.lastError().isEmpty(), qPrintable(r.window.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(std::abs(r.size(r.east, "length") - eastLength) > 100);  // the east wall follows
    QVERIFY(r.roomArea() > 0);                                       // the room is closed still
    QVERIFY2(r.window.statusText().contains(QStringLiteral("つながっている壁 3 枚")), qPrintable(r.window.statusText()));
    QVERIFY(m.undo());
    QVERIFY(std::abs(r.size(r.east, "length") - eastLength) < 1e-9);
    auto* joins = r.window.findChild<QAction*>(QStringLiteral("keepWallJoinsAction"));
    QVERIFY(joins);
    joins->setChecked(false);
    turn();
    QVERIFY2(r.window.lastError().isEmpty(), qPrintable(r.window.lastError()));
    QVERIFY(std::abs(r.size(r.east, "length") - eastLength) < 1e-9);
    joins->setChecked(true);
  }

  // Push/pull on a wall's top and outer face: its height and thickness; it stays a wall, the
  // typed distance replaces the dragged one in the same undo step.
  void pushPullOnAWallKeepsItAWall() {
    Room r;
    QVERIFY(r.setUp());
    auto& m = r.window.modeler();
    r.window.activateTool(MainWindow::ToolId::PushPull);
    QTest::qWait(30);
    // The south wall's outer face.
    auto steps = m.history().undoCount();
    click(r.vp, r.vp->toWidget(gp_Pnt(3000, -100, 1500)));
    move(r.vp, r.vp->toWidget(gp_Pnt(3000, -400, 1500)));
    type(r.vp, QStringLiteral("100"));
    QVERIFY2(r.window.lastError().isEmpty(), qPrintable(r.window.lastError()));
    QVERIFY2(std::abs(r.size(r.south, "thickness") - 300) < 1e-6, qPrintable(QString::number(r.size(r.south, "thickness"))));
    QVERIFY(std::abs(r.low(r.south).Y() + 200) < 1e-6);
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(std::abs(r.roomArea() - 24e6) < 1.0);
    // (The west wall runs on to this face; the east wall starts at the inner face, which stays.)
    QVERIFY2(r.window.statusText().contains(QStringLiteral("つながっている壁 1 枚")), qPrintable(r.window.statusText()));
    // Typed again: 150 from where the face was, not 150 more.
    type(r.vp, QStringLiteral("150"));
    QVERIFY2(r.window.lastError().isEmpty(), qPrintable(r.window.lastError()));
    QVERIFY2(std::abs(r.size(r.south, "thickness") - 350) < 1e-6, qPrintable(QString::number(r.size(r.south, "thickness"))));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(m.undo());
    QVERIFY(std::abs(r.size(r.south, "thickness") - 200) < 1e-6);
    r.vp->syncNow();
    // The west wall's top.
    steps = m.history().undoCount();
    doc::CameraState closer;  // (the top is a narrow strip from far away)
    closer.eye = {-3000, -2000, 9000};
    closer.target = {0, 2000, 3000};
    closer.up = {0, 0, 1};
    closer.perspective = false;
    closer.scale = 3000;
    r.vp->restoreCamera(closer);
    QTest::qWait(50);
    click(r.vp, r.vp->toWidget(gp_Pnt(0, 2000, 3000)));
    move(r.vp, r.vp->toWidget(gp_Pnt(0, 2000, 3400)));
    type(r.vp, QStringLiteral("500"));
    QVERIFY2(r.window.lastError().isEmpty(), qPrintable(r.window.lastError()));
    QVERIFY2(std::abs(r.size(r.west, "height") - 3500) < 1e-6, qPrintable(QString::number(r.size(r.west, "height"))));
    QVERIFY(std::abs(r.high(r.west).Z() - 3500) < 1e-6);
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(std::abs(r.roomArea() - 24e6) < 1.0);
  }

  // C2-2: the wall tool. A wall drawn across a wall is two walls (a cross as two T joints); one
  // drawn from a corner's point is cut by the corner's faces. One undo step each.
  void wallToolAtACrossAndAtACorner() {
    MainWindow window;
    window.resize(1280, 860);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    Viewport* vp = &window.viewport();
    doc::CameraState cam;
    cam.eye = {3000 - 6000, 1000 - 8000, 9000};
    cam.target = {3000, 1000, 0};
    cam.up = {0, 0, 1};
    cam.perspective = false;
    cam.scale = 12000;
    vp->restoreCamera(cam);
    auto& m = window.modeler();
    // Low walls (nothing hides the ground behind them): one wall, and a corner beside it.
    m.setMitreNewWalls(true);
    const auto through = m.createWalls({gp_Pnt(0, 0, 0), gp_Pnt(6000, 0, 0)}, 200, 300, 0);
    const auto corner = m.createWalls({gp_Pnt(0, 4000, 0), gp_Pnt(4000, 4000, 0), gp_Pnt(4000, 2000, 0)}, 200, 300, 0);
    m.setMitreNewWalls(false);
    QVERIFY(through && corner);
    vp->syncNow();
    QTest::qWait(50);
    auto wallsNow = [&] {
      std::vector<doc::ObjectId> ids;
      for (const doc::Object& o : m.document().objects())
        if (o.attributes.count("kind") && o.attributes.at("kind") == "wall") ids.push_back(o.id);
      return ids;
    };
    auto bounds = [&](const doc::ObjectId& id) { return geom::exactBounds(m.document().worldShape(*m.document().find(id))); };
    window.wallTool().setSettings({200.0, 300.0, 0});
    window.activateTool(MainWindow::ToolId::Wall);
    // Across the first wall.
    auto steps = m.history().undoCount();
    click(vp, vp->toWidget(gp_Pnt(3000, -1500, 0)));
    click(vp, vp->toWidget(gp_Pnt(3000, 1500, 0)));
    QTest::keyClick(vp, Qt::Key_Return);
    QTest::qWait(50);
    QVERIFY2(window.lastError().isEmpty(), qPrintable(window.lastError()));
    std::vector<doc::ObjectId> walls = wallsNow();
    QCOMPARE(walls.size(), std::size_t(5));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY2(window.statusText().contains(QStringLiteral("壁を 2 枚")), qPrintable(window.statusText()));
    QVERIFY(std::abs(bounds(walls[3]).CornerMax().Y() + 100) < 1e-6);  // up to the wall's near face
    QVERIFY(std::abs(bounds(walls[4]).CornerMin().Y() - 100) < 1e-6);  // on from its far face
    // From the corner's point (the walls' lines meet there), into the room below it.
    steps = m.history().undoCount();
    click(vp, vp->toWidget(gp_Pnt(4000, 4000, 0)));
    click(vp, vp->toWidget(gp_Pnt(2500, 2500, 0)));
    QTest::keyClick(vp, Qt::Key_Return);
    QTest::qWait(50);
    QVERIFY2(window.lastError().isEmpty(), qPrintable(window.lastError()));
    walls = wallsNow();
    QCOMPARE(walls.size(), std::size_t(6));
    QCOMPARE(m.history().undoCount(), steps + 1);
    // Cut by the corner's inner faces (y = 3900, x = 3900): nothing of it inside the corner's walls.
    const Bnd_Box third = bounds(walls[5]);
    QVERIFY2(std::abs(third.CornerMax().X() - 3900) < 1e-3 && std::abs(third.CornerMax().Y() - 3900) < 1e-3,
             qPrintable(QStringLiteral("%1 %2").arg(third.CornerMax().X()).arg(third.CornerMax().Y())));
    QVERIFY(m.undo());
    QCOMPARE(wallsNow().size(), std::size_t(5));
  }

  // Lane modeler-c: the move tool takes a wall across the room's south wall: it is two walls,
  // one to each face, in the same undo step, and the status bar says so (with the way back).
  // With an opening where the walls cross it stays whole, and the status bar names it.
  void movedAcrossAWallItIsParted() {
    Room r;
    QVERIFY(r.setUp());
    auto& m = r.window.modeler();
    m.setMitreNewWalls(false);
    const auto made = m.createWalls({gp_Pnt(8000, -1500, 0), gp_Pnt(8000, 2500, 0)}, 100, 3000, 0);
    QVERIFY(made && made->size() == 1);
    const doc::ObjectId wall = made->front();
    r.vp->syncNow();
    auto walls = [&] {
      int n = 0;
      for (const doc::Object& o : m.document().objects()) n += o.attributes.count("kind") && o.attributes.at("kind") == "wall";
      return n;
    };
    auto across = [&] {
      r.window.activateTool(MainWindow::ToolId::Move);
      r.window.setSelection({wall});
      click(r.vp, r.vp->toWidget(gp_Pnt(8000, -2000, 0)));
      move(r.vp, r.vp->toWidget(gp_Pnt(7000, -2000, 0)));
      type(r.vp, QStringLiteral("5000"));
    };
    const auto steps = m.history().undoCount();
    QCOMPARE(walls(), 5);
    across();
    QVERIFY2(r.window.lastError().isEmpty(), qPrintable(r.window.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QCOMPARE(walls(), 6);
    QVERIFY(std::abs(r.high(wall).Y() + 100) < 1e-6);  // to the south wall's outer face
    QVERIFY(std::abs(r.low(wall).X() - 2950) < 1e-6);
    QVERIFY2(r.window.statusText().contains(QStringLiteral("壁 1 枚を 2 枚に分けました")), qPrintable(r.window.statusText()));
    QVERIFY2(r.window.statusText().contains(QStringLiteral("Ctrl+Z")), qPrintable(r.window.statusText()));
    QVERIFY(r.roomArea() < 0 || r.roomArea() > 0);  // (the room is read without trouble)
    QVERIFY(m.undo());
    QCOMPARE(walls(), 5);
    QVERIFY(std::abs(r.high(wall).Y() - 2500) < 1e-6);
    // An opening in its middle, over the place where it would cross.
    QVERIFY(m.placeOpenings(wall, gp_Dir(1, 0, 0), 1, 1600, 1200, 900));
    r.vp->syncNow();
    across();
    QVERIFY2(r.window.lastError().isEmpty(), qPrintable(r.window.lastError()));
    QCOMPARE(walls(), 5);
    QVERIFY2(r.window.statusText().contains(QStringLiteral("重なる所に開口がある")), qPrintable(r.window.statusText()));
    m.setMitreNewWalls(true);
  }

  // Lane modeler-c (docs/90 G-10): a wall edited into a shape that is a wall no longer: the status
  // bar says so once, and its properties say it as long as it is so.
  void aWallNoLongerAWallIsSaid() {
    Room r;
    QVERIFY(r.setUp());
    auto& m = r.window.modeler();
    api::CommandApi api{m};
    auto run = [&](const nlohmann::json& request) { return nlohmann::json::parse(api.execute(request.dump())); };
    // Its top face: it stays a wall, nothing is said.
    QVERIFY(run({{"command", "push_pull"}, {"args", {{"id", r.south}, {"face", {{"normal", {0, 0, 1}}}}, {"distance", 300}}}}).value("ok", false));
    QTest::qWait(100);
    QVERIFY2(!r.window.statusText().contains(QStringLiteral("扱えなくなりました")), qPrintable(r.window.statusText()));
    r.select(r.south);
    QVERIFY(!r.window.findChild<QLabel*>(QStringLiteral("wallEditedNote")));
    // Its bottom face: no wall any more.
    QVERIFY(run({{"command", "push_pull"}, {"args", {{"id", r.south}, {"face", {{"normal", {0, 0, -1}}}}, {"distance", 200}}}}).value("ok", false));
    QTest::qWait(100);
    QVERIFY2(r.window.statusText().contains(QStringLiteral("扱えなくなりました")), qPrintable(r.window.statusText()));
    QVERIFY2(r.window.statusText().contains(QStringLiteral("Ctrl+Z")), qPrintable(r.window.statusText()));
    r.select(r.east);
    r.select(r.south);
    QTest::qWait(50);
    auto* note = r.window.findChild<QLabel*>(QStringLiteral("wallEditedNote"));
    QVERIFY(note);
    QVERIFY(note->text().contains(QStringLiteral("形を直接変えた壁")));
    QVERIFY(m.undo());
    QTest::qWait(100);
    r.select(r.east);
    r.select(r.south);
    QTest::qWait(50);
    QVERIFY(!r.window.findChild<QLabel*>(QStringLiteral("wallEditedNote")));
  }

  // Lane modeler-c: while a wall is being moved, the walls that will follow are shown as they
  // will be, with the ghost.
  void whatFollowsIsShownWhileMoving() {
    Room r;
    QVERIFY(r.setUp());
    auto& m = r.window.modeler();
    const auto steps = m.history().undoCount();
    r.window.activateTool(MainWindow::ToolId::Move);
    r.window.setSelection({r.south});
    click(r.vp, r.vp->toWidget(gp_Pnt(3000, -100, 0)));
    move(r.vp, r.vp->toWidget(gp_Pnt(3000, -1100, 0)));
    // The ghost is there when the mouse's move returns; the walls that go along may come a moment later (FollowGhost.h).
    QVERIFY2(!r.vp->previewShape().IsNull(), qPrintable(r.window.statusText()));
    QTRY_VERIFY2(r.window.statusText().contains(QStringLiteral("つながっている壁も付いて来ます")), qPrintable(r.window.statusText()));
    const TopoDS_Shape ghost = r.vp->previewShape();
    QVERIFY(!ghost.IsNull());
    const Bnd_Box box = geom::exactBounds(ghost);
    // The moved wall alone would end at its own inner face (about y = -900): the east and west
    // walls, as long as they will be, reach up to the north wall.
    QVERIFY2(box.CornerMax().Y() > 3800, qPrintable(QString::number(box.CornerMax().Y())));
    QVERIFY2(box.CornerMin().Y() < -900, qPrintable(QString::number(box.CornerMin().Y())));
    QCOMPARE(m.history().undoCount(), steps);  // nothing changed yet
    QTest::keyClick(r.vp, Qt::Key_Escape);
    QTest::qWait(50);
    QVERIFY(r.vp->previewShape().IsNull());
    QCOMPARE(m.history().undoCount(), steps);
    // With the joints not kept, the ghost is the wall alone.
    auto* joins = r.window.findChild<QAction*>(QStringLiteral("keepWallJoinsAction"));
    QVERIFY(joins);
    joins->setChecked(false);
    r.window.activateTool(MainWindow::ToolId::Move);
    r.window.setSelection({r.south});
    click(r.vp, r.vp->toWidget(gp_Pnt(3000, -100, 0)));
    move(r.vp, r.vp->toWidget(gp_Pnt(3000, -1100, 0)));
    // Looked at at once: a wait here only lets a real key or click on the PC (Esc ends the move) into the window. What the
    // status line says tells which it was.
    QVERIFY2(!r.vp->previewShape().IsNull(), qPrintable(QStringLiteral("%1, selected %2").arg(r.window.statusText()).arg(r.window.selection().size())));
    QVERIFY(geom::exactBounds(r.vp->previewShape()).CornerMax().Y() < 1000);
    QTest::keyClick(r.vp, Qt::Key_Escape);
    joins->setChecked(true);
  }

  // Lane modeler-c (C1-1): a roof cut by the upper storey is cut again when that storey's wall
  // is moved, and the status bar says so (with the way back); the roof tool cuts as it draws
  // unless its setting is taken off.
  void aCutRoofFollowsTheUpperStoreysWall() {
    Room r;
    QVERIFY(r.setUp());
    auto& m = r.window.modeler();
    QVERIFY(RoofTool::Settings().cutByUpperStorey);
    m.setMitreNewWalls(false);
    const auto upper = m.createWalls({gp_Pnt(0, 0, 3000), gp_Pnt(4000, 0, 3000), gp_Pnt(4000, 4000, 3000), gp_Pnt(0, 4000, 3000), gp_Pnt(0, 0, 3000)}, 200, 3000, 0);
    QVERIFY(upper && upper->size() == 4);
    geom::RoofSpec spec;
    spec.kind = "hip";
    spec.outline = {gp_Pnt(0, 0, 0), gp_Pnt(6000, 0, 0), gp_Pnt(6000, 4000, 0), gp_Pnt(0, 4000, 0)};
    spec.height = 3000;
    std::size_t cut = 0;
    const auto roof = m.createRoofCutByUpperStorey(spec, &cut);
    QVERIFY2(roof, roof ? "" : roof.error().c_str());
    QCOMPARE(cut, std::size_t(1));
    auto west = [&] {
      double least = 1e300;
      const auto info = m.roofInfo(*roof);
      if (!info) return least;
      for (const gp_Pnt& p : info->spec.outline) least = std::min(least, p.X());
      return least;
    };
    QVERIFY2(std::abs(west() - 4000) < 1e-3, qPrintable(QString::number(west())));
    QTest::qWait(100);
    const auto steps = m.history().undoCount();
    // The storey's east wall 500 further east: the roof ends at it where it is now.
    QVERIFY(m.move({upper->at(1)}, gp_Vec(500, 0, 0)).ok());
    QTest::qWait(150);
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY2(std::abs(west() - 4500) < 1e-3, qPrintable(QString::number(west())));
    QVERIFY(m.undo());
    QVERIFY(std::abs(west() - 4000) < 1e-3);
    // The upper storey erased: the roof whole again as it was drawn, and the status bar says so.
    QVERIFY(m.remove(*upper).ok());
    QTest::qWait(150);
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY2(std::abs(west()) < 1e-3, qPrintable(QString::number(west())));
    QVERIFY2(r.window.statusText().contains(QStringLiteral("上の階の形で切り直しました")), qPrintable(r.window.statusText()));
    QVERIFY2(r.window.statusText().contains(QStringLiteral("Ctrl+Z")), qPrintable(r.window.statusText()));
    QVERIFY(m.undo());
    QVERIFY(std::abs(west() - 4000) < 1e-3);
    m.setMitreNewWalls(true);
  }
};

QTEST_MAIN(WallCornersGui)
#include "test_wall_corners_gui.moc"
