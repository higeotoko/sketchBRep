// Lane gui3 (docs/lanes/gui3.md, docs/90 §3「開口・建具」): a door / window taken on the screen by the select tool
// itself, in a plan and in 3D. A press on it picks the opening (all of its hole's faces) and dragging slides it along
// its wall (move_opening); its ends' grips change the width with the other end kept (set_opening_size and
// move_opening in one step). One drag is one undo step; a value typed right after revises it. And the properties have
// the column: the materials and tags are tabs beside them, the object tree folds away.
#include <QtTest/QtTest>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QDockWidget>
#include <QMessageBox>
#include <QTimer>
#include <QTableWidget>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <nlohmann/json.hpp>
#include <QMouseEvent>
#include <QScrollArea>
#include <QSplitter>
#include <QStandardPaths>
#include <QToolButton>
#include <QTreeWidget>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include "MainWindow.h"
#include "Viewport.h"
#include "WallQuantityDialog.h"
#include "StepNames.h"
#include "Tools.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/LoweredFloor.h"
#include "sbr/doc/Modeler.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Operations.h"
using namespace sbr;
using app::MainWindow;
using app::Viewport;

namespace {
// Lane guifix4: drags snap (455, grid lines, column faces, other openings' ends); Shift holds them where the hand puts
// them, for the tests that move by an exact distance.
Qt::KeyboardModifiers g_modifiers = Qt::NoModifier;
void send(QWidget* w, QEvent::Type type, const QPoint& pos, Qt::MouseButton button, Qt::MouseButtons buttons) {
  // Shift while dragging only (on the press it would add to / take from the selection).
  const Qt::KeyboardModifiers modifiers = type == QEvent::MouseMove && buttons ? g_modifiers : Qt::NoModifier;
  QMouseEvent event(type, QPointF(pos), QPointF(w->mapToGlobal(pos)), button, buttons, modifiers);
  QApplication::sendEvent(w, &event);
}
void hover(QWidget* w, const QPoint& pos) { send(w, QEvent::MouseMove, pos, Qt::NoButton, Qt::NoButton); }
// Press at `from`, move there in steps (as a hand does), release.
void drag(QWidget* w, const QPoint& from, const QPoint& to) {
  hover(w, from);
  send(w, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
  for (int i = 1; i <= 8; ++i) {
    const QPoint at = from + (to - from) * i / 8;
    send(w, QEvent::MouseMove, at, Qt::NoButton, Qt::LeftButton);
  }
  send(w, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
  QTest::qWait(30);
}
void click(QWidget* w, const QPoint& at) { drag(w, at, at); }
void type(QWidget* w, const QString& text) {
  QTest::keyClicks(w, text);
  QTest::keyClick(w, Qt::Key_Return);
  QTest::qWait(50);
}

struct House {
  MainWindow window;
  Viewport* vp = nullptr;
  doc::ObjectId wall;
  bool setUp(bool plan) {
    window.resize(1280, 860);
    window.show();
    if (!QTest::qWaitForWindowExposed(&window)) return false;
    vp = &window.viewport();
    auto& m = window.modeler();
    const auto walls = m.createTypedWalls({gp_Pnt(0, 0, 0), gp_Pnt(6000, 0, 0)}, 3000, "exterior_siding", 105, false);
    if (!walls) return false;
    wall = walls->front();
    if (!m.placeOpenings(wall, gp_Dir(0, -1, 0), 1, 1600, 1200, 900, std::nullopt, R"({"type":"sliding_double"})"))
      return false;
    doc::CameraState cam;
    if (plan) {
      cam.eye = {3000, 0, 12000};
      cam.target = {3000, 0, 0};
      cam.up = {0, 1, 0};
    } else {
      cam.eye = {3000 - 5000, -8000, 5000};
      cam.target = {3000, 0, 1500};
      cam.up = {0, 0, 1};
    }
    cam.perspective = false;
    cam.scale = 8000;
    vp->restoreCamera(cam);
    if (plan) {
      vp->lockView(Viewport::StandardView::Top);
      vp->setPlanCut(1500.0);
    }
    window.activateTool(MainWindow::ToolId::Select);
    vp->syncNow();
    QTest::qWait(50);
    return true;
  }
  doc::Modeler::OpeningInfo opening() {
    const auto list = window.modeler().openings(wall);
    return list && !list->empty() ? list->front() : doc::Modeler::OpeningInfo();
  }
  // the middle of the hole's sill (the face inside the hole that looks up)
  gp_Pnt sill() {
    auto& m = window.modeler();
    const TopoDS_Shape world = m.document().worldShape(*m.document().find(wall));
    for (TopExp_Explorer e(world, TopAbs_FACE); e.More(); e.Next()) {
      const TopoDS_Face face = TopoDS::Face(e.Current());
      const auto normal = geom::planarFaceNormal(face);
      if (!normal || normal->Z() < 0.9 || !m.openingOfFace(wall, face)) continue;
      const auto box = geom::exactBounds(face);
      return gp_Pnt((box.CornerMin().XYZ() + box.CornerMax().XYZ()) / 2);
    }
    return gp_Pnt(0, 0, -1);
  }
  // one end of the opening, where its grip is: in the middle of the wall at the plan's cut (or half its height)
  gp_Pnt end(int side, double z) {
    const auto o = opening();
    return gp_Pnt(o.center.X() + side * o.along / 2, 0, z);
  }
};
// The hands-on run (2026-12-17): a house of one storey's walls and a floor, on levels 1FL 550 / 2FL 3450.
struct Storey {
  MainWindow window;
  std::vector<doc::ObjectId> walls;
  doc::ObjectId room;
  bool setUp() {
    window.resize(1280, 860);
    window.show();
    if (!QTest::qWaitForWindowExposed(&window)) return false;
    auto& m = window.modeler();
    if (!m.setLevels({{"", "1FL", 550}, {"", "2FL", 3450}})) return false;
    api::CommandApi api{m};
    const auto ok = [&](const std::string& command, const nlohmann::json& args) {
      const auto r = nlohmann::json::parse(api.execute(nlohmann::json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", nlohmann::json());
    };
    const auto made = ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 6370}, {0, 6370}, {0, 0}}},
                                        {"type", "exterior_siding"}, {"base", 550}, {"height", 3000}});
    for (const auto& id : made.value("ids", nlohmann::json::array())) walls.push_back(id.get<std::string>());
    ok("create_slab", {{"outline", {{0, 0}, {7280, 0}, {7280, 6370}, {0, 6370}}}, {"top", 550}, {"thickness", 200}});
    room = ok("create_room", {{"at", {3640, 3185}}, {"base", 550}, {"name", "居間"}}).value("id", std::string());
    doc::CameraState cam;
    cam.eye = {3640, 3185, 20000};
    cam.target = {3640, 3185, 0};
    cam.up = {0, 1, 0};
    cam.perspective = false;
    cam.scale = 12000;
    window.viewport().restoreCamera(cam);
    window.viewport().lockView(Viewport::StandardView::Top);
    window.viewport().setPlanCut(550 + 1100);
    window.viewport().setWorkOffset(550);
    window.activateTool(MainWindow::ToolId::Select);
    window.viewport().syncNow();
    QTest::qWait(50);
    return walls.size() == 4 && !room.empty();
  }
};
}  // namespace

class Gui3 : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void dragAnOpeningAndItsEndsInAPlan() {
    g_modifiers = Qt::ShiftModifier;  // exact distances (lane guifix4: no snapping)
    const auto unshift = qScopeGuard([] { g_modifiers = Qt::NoModifier; });
    House h;
    QVERIFY(h.setUp(true));
    auto& m = h.window.modeler();
    Viewport* vp = h.vp;
    const double offset0 = h.opening().offset;
    const std::string id = h.opening().id;
    const auto steps = m.history().undoCount();
    // A press on the window's place in the plan and a drag to the right: it slides along its wall, one step, and stays
    // selected (all of its hole: the properties show the opening).
    const QPoint at = vp->toWidget(gp_Pnt(3000, 0, 1500));
    drag(vp, at, vp->toWidget(gp_Pnt(3400, 0, 1500)));
    QVERIFY2(h.window.lastError().isEmpty(), qPrintable(h.window.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY2(std::abs(h.opening().offset - (offset0 + 400)) < 25,
             qPrintable(QStringLiteral("offset %1 -> %2").arg(offset0).arg(h.opening().offset)));
    QCOMPARE(h.opening().id, id);
    QVERIFY(std::abs(h.opening().width - 1600) < 1e-6 && std::abs(h.opening().sill - 900) < 1e-6);
    QCOMPARE(h.window.selectedOpening(), std::size_t(1));
    QVERIFY(h.window.elementSelection().size() > 1);
    QVERIFY(h.window.statusText().contains(QStringLiteral("動かしました")));
    // A distance typed right after: exactly that, the same step.
    type(vp, QStringLiteral("500"));
    QVERIFY2(h.window.lastError().isEmpty(), qPrintable(h.window.lastError()));
    QVERIFY(std::abs(h.opening().offset - (offset0 + 500)) < 1e-6);
    QCOMPARE(m.history().undoCount(), steps + 1);
    QCOMPARE(h.window.selectedOpening(), std::size_t(1));

    // The selected opening's grips: the right end dragged 300 to the right: wider, the left end kept, one step.
    vp->syncNow();
    const double left = h.opening().offset;
    const QPoint right = vp->toWidget(h.end(1, 1500));
    hover(vp, right);
    QCOMPARE(vp->gripCount(), std::size_t(2));
    drag(vp, right, vp->toWidget(h.end(1, 1500).Translated(gp_Vec(300, 0, 0))));
    QVERIFY2(h.window.lastError().isEmpty(), qPrintable(h.window.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 2);
    QVERIFY2(std::abs(h.opening().width - 1900) < 25, qPrintable(QStringLiteral("width %1").arg(h.opening().width)));
    QVERIFY2(std::abs(h.opening().offset - left) < 1e-6,
             qPrintable(QStringLiteral("left end %1 -> %2").arg(left).arg(h.opening().offset)));
    QVERIFY(std::abs(h.opening().height - 1200) < 1e-6 && std::abs(h.opening().sill - 900) < 1e-6);
    QCOMPARE(h.opening().id, id);
    QVERIFY(h.window.statusText().contains(QStringLiteral("幅")));
    // A width typed right after: that width, the left end kept, the same step.
    type(vp, QStringLiteral("2000"));
    QVERIFY2(h.window.lastError().isEmpty(), qPrintable(h.window.lastError()));
    QVERIFY(std::abs(h.opening().width - 2000) < 1e-6);
    QVERIFY(std::abs(h.opening().offset - left) < 1e-6);
    QCOMPARE(m.history().undoCount(), steps + 2);
    // One Ctrl+Z takes the whole change of width back.
    QVERIFY(m.undo());
    QVERIFY(std::abs(h.opening().width - 1600) < 1e-6);
    QVERIFY(std::abs(h.opening().offset - left) < 1e-6);

    // The left end dragged 200 to the left: wider, the right end kept.
    h.window.setElementSelection({});
    vp->syncNow();
    click(vp, vp->toWidget(gp_Pnt(h.opening().center.X(), 0, 1500)));
    QCOMPARE(h.window.selectedOpening(), std::size_t(1));
    const double rightEnd = h.opening().offset + h.opening().width;
    const QPoint leftGrip = vp->toWidget(h.end(-1, 1500));
    hover(vp, leftGrip);
    drag(vp, leftGrip, vp->toWidget(h.end(-1, 1500).Translated(gp_Vec(-200, 0, 0))));
    QVERIFY2(h.window.lastError().isEmpty(), qPrintable(h.window.lastError()));
    QVERIFY2(std::abs(h.opening().width - 1800) < 25, qPrintable(QStringLiteral("width %1").arg(h.opening().width)));
    QVERIFY2(std::abs(h.opening().offset + h.opening().width - rightEnd) < 1e-6,
             qPrintable(QStringLiteral("right end %1 -> %2").arg(rightEnd).arg(h.opening().offset + h.opening().width)));

    // Past the wall's end: refused and said, nothing changes.
    const auto before = m.history().undoCount();
    const double width = h.opening().width, offset = h.opening().offset;
    vp->syncNow();
    const QPoint rightGrip = vp->toWidget(h.end(1, 1500));
    hover(vp, rightGrip);
    drag(vp, rightGrip, vp->toWidget(h.end(1, 1500).Translated(gp_Vec(4000, 0, 0))));
    QVERIFY(!h.window.lastError().isEmpty());
    h.window.clearLastError();
    QCOMPARE(m.history().undoCount(), before);
    QVERIFY(std::abs(h.opening().width - width) < 1e-6 && std::abs(h.opening().offset - offset) < 1e-6);
    if (const QByteArray png = qgetenv("SBR_GUI3_PNG"); !png.isEmpty()) h.window.grab().save(QString::fromLocal8Bit(png) + "-plan.png");
  }

  void clickAndDragAnOpeningIn3D() {
    House h;
    QVERIFY(h.setUp(false));
    auto& m = h.window.modeler();
    Viewport* vp = h.vp;
    const double offset0 = h.opening().offset;
    const auto steps = m.history().undoCount();
    // A click on the sill inside the hole: the whole opening (every face of its hole), not one face.
    const gp_Pnt at = h.sill();
    QVERIFY(at.Z() > 0);
    click(vp, vp->toWidget(at));
    QCOMPARE(h.window.selectedOpening(), std::size_t(1));
    QVERIFY(h.window.elementSelection().size() > 1);
    QCOMPARE(m.history().undoCount(), steps);
    // Its grips at both ends, and at the top corners (lane slopewin1: the wall is seen from its side).
    hover(vp, vp->toWidget(at.Translated(gp_Vec(0, 0, 300))));
    QCOMPARE(vp->gripCount(), std::size_t(4));
    // Dragged along the wall (the cursor's height does not matter): one step.
    drag(vp, vp->toWidget(at), vp->toWidget(at.Translated(gp_Vec(-600, 0, 200))));
    QVERIFY2(h.window.lastError().isEmpty(), qPrintable(h.window.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY2(std::abs(h.opening().offset - (offset0 - 600)) < 25,
             qPrintable(QStringLiteral("offset %1 -> %2").arg(offset0).arg(h.opening().offset)));
    QVERIFY(std::abs(h.opening().sill - 900) < 1e-6);
    // The move tool takes the opening selected so (the whole hole) as the opening too.
    h.window.activateTool(MainWindow::ToolId::Move);
    vp->syncNow();
    const gp_Pnt now = h.sill();
    click(vp, vp->toWidget(now));
    hover(vp, vp->toWidget(now.Translated(gp_Vec(300, 0, 0))));
    type(vp, QStringLiteral("200"));
    QVERIFY2(h.window.lastError().isEmpty(), qPrintable(h.window.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 2);
    QVERIFY(std::abs(h.opening().width - 1600) < 1e-6);
    if (const QByteArray png = qgetenv("SBR_GUI3_PNG"); !png.isEmpty()) h.window.grab().save(QString::fromLocal8Bit(png) + "-3d.png");
  }

  // Lane slopewin1 (docs/lanes/slopewin1.md): a top corner taken: the height at that end only, one step, a value typed
  // after it, a triangle, level again; the same by the properties; and a window placed along the roof with one click.
  void dragATopCornerOfAnOpening() {
    House h;
    QVERIFY(h.setUp(false));
    auto& m = h.window.modeler();
    Viewport* vp = h.vp;
    const auto steps = m.history().undoCount();
    click(vp, vp->toWidget(h.sill()));
    QCOMPARE(h.window.selectedOpening(), std::size_t(1));
    // The opening is seen from -y: its left end is at the smaller x.
    const double y = h.opening().center.Y() + h.opening().depth / 2;
    const auto corner = [&](int side, double height) {
      return gp_Pnt(h.opening().center.X() + side * h.opening().along / 2, y, h.opening().bottom + height);
    };
    drag(vp, vp->toWidget(corner(-1, 1200)), vp->toWidget(corner(-1, 700)));
    QVERIFY2(h.window.lastError().isEmpty(), qPrintable(h.window.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY2(std::abs(h.opening().shape().leftHeight() - 700) < 25, qPrintable(QStringLiteral("left %1").arg(h.opening().shape().leftHeight())));
    QVERIFY(std::abs(h.opening().shape().rightHeight() - 1200) < 1e-6);
    QVERIFY(std::abs(h.opening().width - 1600) < 1e-6 && std::abs(h.opening().sill - 900) < 1e-6);
    QCOMPARE(h.window.selectedOpening(), std::size_t(1));
    type(vp, QStringLiteral("500"));
    QVERIFY2(h.window.lastError().isEmpty(), qPrintable(h.window.lastError()));
    QVERIFY(std::abs(h.opening().shape().leftHeight() - 500) < 1e-6);
    QCOMPARE(m.history().undoCount(), steps + 1);
    if (const QByteArray png = qgetenv("SBR_GUI3_PNG"); !png.isEmpty()) h.window.grab().save(QString::fromLocal8Bit(png) + "-corner.png"), vp->syncNow(), h.window.exportImage(QString::fromLocal8Bit(png) + "-corner3d.png");
    // Near the sill it holds to 0 (a triangle), near the other end's height to level.
    vp->syncNow();
    drag(vp, vp->toWidget(corner(-1, 500)), vp->toWidget(corner(-1, 10)));
    QVERIFY(std::abs(h.opening().shape().leftHeight()) < 1e-6);
    QCOMPARE(m.history().undoCount(), steps + 2);
    vp->syncNow();
    drag(vp, vp->toWidget(corner(-1, 0)), vp->toWidget(corner(-1, 1190)));
    QVERIFY2(!h.opening().shape().raked(), qPrintable(QStringLiteral("left %1").arg(h.opening().shape().leftHeight())));
    QCOMPARE(m.history().undoCount(), steps + 3);
    QVERIFY(m.undo() && m.undo() && m.undo());
    QVERIFY(!h.opening().shape().raked() && std::abs(h.opening().height - 1200) < 1e-6);
    // The properties: the right end's height.
    h.window.setElementSelection({});
    vp->syncNow();
    click(vp, vp->toWidget(h.sill()));
    auto* right = h.window.findChild<QDoubleSpinBox*>(QStringLiteral("openingTopRight1"));
    QVERIFY(right);
    right->setValue(800);
    emit right->editingFinished();
    QTest::qWait(50);
    QVERIFY2(h.window.lastError().isEmpty(), qPrintable(h.window.lastError()));
    QVERIFY(std::abs(h.opening().shape().rightHeight() - 800) < 1e-6 && std::abs(h.opening().shape().leftHeight() - 1200) < 1e-6);
    // Along a roof falling along the wall, by the tool: one click, one step.
    api::CommandApi api{m};
    const auto roof = nlohmann::json::parse(api.execute(nlohmann::json{{"command", "create_roof"}, {"args", {{"outline", {{0, -500}, {6000, -500}, {6000, 3000}, {0, 3000}}},
        {"kind", "shed"}, {"height", 3000}, {"pitch", 2}, {"eave", 300}, {"fall", {1, 0}}}}}.dump()));
    QVERIFY2(roof.value("ok", false), roof.dump().c_str());
    h.window.activateTool(MainWindow::ToolId::Opening);
    auto settings = h.window.openingTool().settings();
    settings.width = 800, settings.height = 1000, settings.sill = 900;
    settings.topUnder = "roof";
    h.window.openingTool().setSettings(settings);
    doc::CameraState front;  // from under the eaves, level
    front.eye = {3000, -8000, 1500};
    front.target = {3000, 0, 1500};
    front.up = {0, 0, 1};
    front.perspective = false;
    front.scale = 8000;
    vp->restoreCamera(front);
    vp->syncNow();
    const auto before = m.history().undoCount();
    click(vp, vp->toWidget(gp_Pnt(1200, 0, 1400)));
    QVERIFY2(h.window.lastError().isEmpty(), qPrintable(h.window.lastError()));
    const auto list = m.openings(h.wall);
    QVERIFY(list && list->size() == 2);
    QVERIFY(std::abs(std::abs(list->back().shape().leftHeight() - list->back().shape().rightHeight()) - 160) < 0.5);
    QVERIFY(std::abs(list->back().height - 1000) < 0.5);
    QCOMPARE(m.history().undoCount(), before + 1);
    if (const QByteArray png = qgetenv("SBR_GUI3_PNG"); !png.isEmpty()) h.window.grab().save(QString::fromLocal8Bit(png) + "-roof.png"), h.window.exportImage(QString::fromLocal8Bit(png) + "-roof3d.png");
  }

  void propertiesHaveTheColumn() {
    House h;
    QVERIFY(h.setUp(true));
    auto* properties = h.window.findChild<QDockWidget*>(QStringLiteral("propertiesDock"));
    auto* materials = h.window.findChild<QDockWidget*>(QStringLiteral("materialsDock"));
    auto* tags = h.window.findChild<QDockWidget*>(QStringLiteral("tagsDock"));
    QVERIFY(properties && materials && tags);
    // The tags and materials are tabs beside the properties (not under them); the properties in front.
    const auto beside = h.window.tabifiedDockWidgets(properties);
    QVERIFY(beside.contains(materials) && beside.contains(tags));
    QVERIFY(!properties->visibleRegion().isEmpty() && materials->visibleRegion().isEmpty());
    auto* scroll = properties->findChild<QScrollArea*>(QStringLiteral("attributesScroll"));
    auto* split = properties->findChild<QSplitter*>(QStringLiteral("propertiesSplit"));
    auto* toggle = properties->findChild<QToolButton*>(QStringLiteral("objectTreeToggle"));
    auto* tree = properties->findChild<QTreeWidget*>();
    QVERIFY(scroll && split && toggle && tree);
    QTest::qWait(50);
    // The attributes take most of the column at first (three parts of four with the tree).
    const int column = properties->height();
    QVERIFY2(scroll->height() > column / 2, qPrintable(QStringLiteral("attributes %1 of %2").arg(scroll->height()).arg(column)));
    // The tree folded: the attributes have nearly all of it.
    const int open = scroll->height();
    toggle->click();
    QTest::qWait(50);
    QVERIFY(!tree->isVisible());
    QVERIFY2(scroll->height() > open, qPrintable(QStringLiteral("%1 -> %2").arg(open).arg(scroll->height())));
    QVERIFY(scroll->height() > column * 3 / 4);
    toggle->click();
    QTest::qWait(50);
    QVERIFY(tree->isVisible());
    // Painting brings the materials to the front; a selection the properties again.
    h.window.activateTool(MainWindow::ToolId::Select);
    h.window.showMaterials();
    QTest::qWait(30);
    QVERIFY(!materials->visibleRegion().isEmpty() && properties->visibleRegion().isEmpty());
    h.window.setSelection({h.wall});
    QTest::qWait(30);
    QVERIFY(!properties->visibleRegion().isEmpty());
    if (const QByteArray png = qgetenv("SBR_GUI3_PNG"); !png.isEmpty()) h.window.grab().save(QString::fromLocal8Bit(png) + "-panel.png");
  }
  void putAWallOnTheGridFromItsProperties() {
    // docs/90 §3 B-02: a wall drawn before the grid is put on it (and let go) from its 基準 in the properties.
    House h;
    QVERIFY(h.setUp(true));
    auto& m = h.window.modeler();
    api::CommandApi api{m};
    const auto r = nlohmann::json::parse(api.execute(nlohmann::json{
        {"command", "create_grid"}, {"args", {{"origin", {0, 0, 0}}, {"x_spacings", {3000, 3000}}, {"y_spacings", {3000}}}}}.dump()));
    QVERIFY2(r.value("ok", false), r.dump().c_str());
    h.window.setSelection({h.wall});
    QApplication::processEvents();
    auto* button = h.window.findChild<QPushButton*>(QStringLiteral("partGridPinButton"));
    auto* state = h.window.findChild<QLabel*>(QStringLiteral("partGridPin"));
    QVERIFY(button && state);
    QVERIFY2(button->text().contains(QStringLiteral("付ける")), qPrintable(button->text()));
    const auto steps = m.history().undoCount();
    button->click();
    QTest::qWait(50);
    QApplication::processEvents();
    QVERIFY2(h.window.lastError().isEmpty(), qPrintable(h.window.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(m.document().find(h.wall)->attributes.count("wall_grid_pin"));
    h.window.setSelection({h.wall});
    QApplication::processEvents();
    button = h.window.findChildren<QPushButton*>(QStringLiteral("partGridPinButton")).back();
    state = h.window.findChildren<QLabel*>(QStringLiteral("partGridPin")).back();
    QVERIFY2(state->text().contains(QStringLiteral("X1/Y1")) && state->text().contains(QStringLiteral("X3/Y1")), qPrintable(state->text()));
    QVERIFY(button->text().contains(QStringLiteral("外す")));
    button->click();
    QTest::qWait(50);
    QApplication::processEvents();
    QCOMPARE(m.history().undoCount(), steps + 2);
    QVERIFY(!m.document().find(h.wall)->attributes.count("wall_grid_pin"));
  }
  void wallsTogetherOnTheUpperLevel() {
    Storey s;
    QVERIFY(s.setUp());
    auto& m = s.window.modeler();
    double top = 0;
    for (const auto& id : s.walls) top = std::max(top, geom::exactBounds(m.document().worldShape(*m.document().find(id))).CornerMax().Z());
    QVERIFY2(std::abs(top - 3550) < 1, qPrintable(QString::number(top)));
    // The four walls selected: their levels in the properties, chosen once for all of them.
    s.window.setSelection(s.walls);
    QApplication::processEvents();
    auto* level = s.window.findChildren<QComboBox*>(QStringLiteral("wallsLevelTop")).value(0);
    QVERIFY(level);
    const int at = level->findText(QStringLiteral("2FL"), Qt::MatchStartsWith);
    QVERIFY(at > 0);
    const auto steps = m.history().undoCount();
    level->setCurrentIndex(at);
    emit level->activated(at);
    QTest::qWait(50);
    QApplication::processEvents();
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    // Every wall, its corner pieces too, ends at the 2FL (nothing standing 100 above it).
    for (const auto& id : s.walls) {
      const double z = geom::exactBounds(m.document().worldShape(*m.document().find(id))).CornerMax().Z();
      QVERIFY2(std::abs(z - 3450) < 1, qPrintable(QStringLiteral("%1: top %2").arg(QString::fromStdString(id)).arg(z)));
      QVERIFY(m.document().find(id)->attributes.count("top_level"));
    }
    // The undo step said in Japanese.
    QCOMPARE(app::stepName(m.history().undoName()), QStringLiteral("レベルの取り付け"));
    QCOMPARE(app::stepName("Move Edge"), QStringLiteral("辺の移動"));
    QCOMPARE(app::stepName("Move Opening"), QStringLiteral("開口の移動"));
  }

  void aRoomPickedInThePlan() {
    Storey s;
    QVERIFY(s.setUp());
    Viewport* vp = &s.window.viewport();
    // A click in the room (not on its label): the room, so its name can be given again in the properties.
    click(vp, vp->toWidget(gp_Pnt(1500, 1500, 1650)));
    QCOMPARE(s.window.selection(), std::vector<doc::ObjectId>{s.room});
    // The room tool on a room already there: the room picked and its name typed again (not refused).
    s.window.activateTool(MainWindow::ToolId::Room);
    const auto steps = s.window.modeler().history().undoCount();
    click(vp, vp->toWidget(gp_Pnt(5000, 4000, 1650)));
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QCOMPARE(s.window.selection(), std::vector<doc::ObjectId>{s.room});
    // (the name box has the keys: letters typed into the view would choose tools). The window's own focus child, not
    // QApplication::focusWidget(): under Xvfb (Linux CI, no window manager) the window may not be active, and then no
    // widget of the application has the focus although the box was given it.
    QWidget* box = s.window.focusWidget();
    QVERIFY2(box && box != vp, box ? box->metaObject()->className() : "none");
    QCOMPARE(box, static_cast<QWidget*>(s.window.measurementBox()));
    type(box, QStringLiteral("LDK"));
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QCOMPARE(s.window.modeler().history().undoCount(), steps + 1);
    bool renamed = false;
    for (const auto& r : s.window.modeler().rooms()) renamed |= r.id == s.room && r.name == "LDK";
    QVERIFY(renamed);
  }

  // Lane refbuild2: 室 ▾ 「壁の無い所で室を分ける」: two clicks from wall to wall, then the new room's name.
  void aRoomPartedWhereNoWallStands() {
    Storey s;
    QVERIFY(s.setUp());
    auto& m = s.window.modeler();
    Viewport* vp = &s.window.viewport();
    doc::RoomInfo whole;
    for (const auto& r : m.rooms())
      if (r.id == s.room) whole = r;
    QVERIFY(whole.closed);
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const gp_Pnt& p : whole.centre) x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X()), y0 = std::min(y0, p.Y()), y1 = std::max(y1, p.Y());
    auto* divide = s.window.findChild<QAction*>(QStringLiteral("roomDivideAction"));
    QVERIFY(divide);
    divide->trigger();
    const auto steps = m.history().undoCount();
    const double x = whole.at.X() < (x0 + x1) / 2 ? x1 - 1000 : x0 + 1000;  // away from the room's marker
    click(vp, vp->toWidget(gp_Pnt(x, y0, whole.at.Z())));
    QCOMPARE(m.history().undoCount(), steps);  // the first point only
    click(vp, vp->toWidget(gp_Pnt(x, y1, whole.at.Z())));
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    type(static_cast<QWidget*>(s.window.measurementBox()), QStringLiteral("KITCHEN"));
    QCOMPARE(m.history().undoCount(), steps + 1);  // the line, the room and its name: one step
    double sum = 0;
    bool named = false;
    for (const auto& r : m.rooms()) {
      QVERIFY(r.closed && r.problem.empty());
      sum += r.centreArea;
      named |= r.name == "KITCHEN" && r.openTo.size() == 1 && r.openTo[0].id == s.room;
    }
    QVERIFY(named);
    QVERIFY(std::abs(sum - whole.centreArea) < 1.0);
  }

  // Lane refbuild3: a room's floor let down from the 室 menu: how far is typed, the ceiling height told before OK; one undo step.
  void aRoomsFloorIsLetDown() {
    Storey s;
    QVERIFY(s.setUp());
    auto& m = s.window.modeler();
    s.window.setSelection({s.room});
    auto* action = s.window.findChild<QAction*>(QStringLiteral("lowerFloorAction"));
    QVERIFY(action);
    const auto steps = m.history().undoCount();
    bool asked = false, told = false;
    QTimer::singleShot(200, &s.window, [&] {
      auto* dialog = s.window.findChild<QDialog*>(QStringLiteral("lowerFloorDialog"));
      if (!dialog) return;
      auto* room = dialog->findChild<QComboBox*>(QStringLiteral("lowerFloorRoom"));
      auto* drop = dialog->findChild<QLineEdit*>(QStringLiteral("lowerFloorDrop"));
      auto* preview = dialog->findChild<QLabel*>(QStringLiteral("lowerFloorPreview"));
      auto* buttons = dialog->findChild<QDialogButtonBox*>();
      asked = room && room->currentData().toString().toStdString() == s.room && drop && preview && buttons &&
              !buttons->button(QDialogButtonBox::Ok)->isEnabled();
      if (!asked) return dialog->reject();
      QTest::keyClicks(drop, QStringLiteral("100"));
      asked = preview->text().contains(QStringLiteral("FL−100"));
      QTimer::singleShot(200, &s.window, [&] {
        auto wait = [&](auto&& self, int left) -> void {
          if (auto* box = s.window.findChild<QMessageBox*>(QStringLiteral("lowerFloorResult"))) {
            told = true;
            box->accept();
          } else if (left > 0) {
            QTimer::singleShot(200, &s.window, [self, left] { self(self, left - 1); });
          }
        };
        wait(wait, 100);
      });
      QTest::mouseClick(buttons->button(QDialogButtonBox::Ok), Qt::LeftButton);
    });
    action->trigger();
    QVERIFY(asked);
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QVERIFY(told);
    QCOMPARE(m.history().undoCount(), steps + 1);
    const auto low = doc::loweredFloorsIn(m.document());
    QCOMPARE(low.size(), std::size_t(1));
    QCOMPARE(low[0].drop, 100.0);
    QCOMPARE(low[0].room, s.room);
  }

  // Lane refbuild6: the same window with 「基礎の底も掘り下げる」: a drop deeper than the 大引 had room for, in one step.
  void theFoundationIsDugDownWithTheFloor() {
    Storey s;
    QVERIFY(s.setUp());
    auto& m = s.window.modeler();
    api::CommandApi api{m};
    const auto ok = [&](const std::string& command, const nlohmann::json& args) {
      const auto r = nlohmann::json::parse(api.execute(nlohmann::json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", nlohmann::json());
    };
    const auto frame = ok("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 7}, {"storeys", 1}}}, {"preview", false},
                                             {"expected_revision", m.history().revision()}});
    QVERIFY(frame.contains("frame"));
    QVERIFY(ok("generate_foundation", {{"inputs", {{"frame", frame.at("frame")}, {"type", "mat"}}}, {"preview", false},
                                       {"expected_revision", m.history().revision()}}).contains("foundation"));
    // Lane refbuild6fix: a second room beside it, so that the underfloor is cut in two: told in the same window.
    double floor = 0;
    for (const auto& r : doc::Modeler::roomsIn(m.document()))
      if (r.id == s.room) floor = r.at.Z();
    QVERIFY(ok("divide_room", {{"points", {{4 * 910, 0}, {4 * 910, 7 * 910}}}, {"base", floor}, {"name", "B"}}).contains("room"));
    s.window.setSelection({s.room});
    auto* action = s.window.findChild<QAction*>(QStringLiteral("lowerFloorAction"));
    QVERIFY(action);
    const auto steps = m.history().undoCount();
    bool asked = false;
    QString told;
    QTimer::singleShot(200, &s.window, [&] {
      auto* dialog = s.window.findChild<QDialog*>(QStringLiteral("lowerFloorDialog"));
      if (!dialog) return;
      auto* drop = dialog->findChild<QLineEdit*>(QStringLiteral("lowerFloorDrop"));
      auto* dig = dialog->findChild<QCheckBox*>(QStringLiteral("lowerFloorDig"));
      auto* depth = dialog->findChild<QLineEdit*>(QStringLiteral("lowerFloorDigDepth"));
      auto* preview = dialog->findChild<QLabel*>(QStringLiteral("lowerFloorPreview"));
      auto* buttons = dialog->findChild<QDialogButtonBox*>();
      if (!drop || !dig || !depth || !preview || !buttons || dig->isChecked() || depth->isEnabled()) return dialog->reject();
      QTest::keyClicks(drop, QStringLiteral("600"));
      const bool before = !preview->text().contains(QStringLiteral("基礎の底"));
      QTest::keyClick(dig, Qt::Key_Space);
      asked = before && depth->isEnabled() && preview->text().contains(QStringLiteral("基礎の底は 600 mm"));
      QTimer::singleShot(200, &s.window, [&] {
        auto wait = [&](auto&& self, int left) -> void {
          if (auto* box = s.window.findChild<QMessageBox*>(QStringLiteral("lowerFloorResult"))) {
            told = box->text();
            box->accept();
          } else if (left > 0) {
            QTimer::singleShot(200, &s.window, [self, left] { self(self, left - 1); });
          }
        };
        wait(wait, 150);
      });
      QTest::mouseClick(buttons->button(QDialogButtonBox::Ok), Qt::LeftButton);
    });
    action->trigger();
    QVERIFY(asked);
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QVERIFY2(told.contains(QStringLiteral("根切り")), qPrintable(told));
    QVERIFY2(told.contains(QStringLiteral("入れなくなる所")), qPrintable(told));  // lane refbuild6fix
    QCOMPARE(m.history().undoCount(), steps + 1);
    QCOMPARE(doc::loweredFloorsIn(m.document()).at(0).dig, 600.0);
    ok("undo", nlohmann::json::object());
    QVERIFY(doc::loweredFloorsIn(m.document()).empty());
  }

  // Lane upperfloor1: a room of the second storey: the window waits for the way to be chosen, then lets it down in one step.
  void anUpperRoomsFloorIsLetDownTheChosenWay() {
    Storey s;
    QVERIFY(s.setUp());
    auto& m = s.window.modeler();
    api::CommandApi api{m};
    const auto ok = [&](const std::string& command, const nlohmann::json& args) {
      const auto r = nlohmann::json::parse(api.execute(nlohmann::json{{"command", command}, {"args", args}}.dump()));
      if (!r.value("ok", false)) qWarning("%s", r.dump().c_str());
      return r.value("result", nlohmann::json());
    };
    QVERIFY(ok("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 7}, {"storeys", 2}}}, {"preview", false},
                                  {"expected_revision", m.history().revision()}}).contains("frame"));
    double floor = 0;
    for (const auto& l : m.levels())
      if (l.name == "2FL") floor = l.elevation;
    QVERIFY(floor > 3000);
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 6370}, {0, 6370}, {0, 0}}}, {"type", "exterior_siding"}, {"base", floor}, {"height", 2500}});
    ok("create_wall", {{"points", {{5460, 0}, {5460, 1820}, {7280, 1820}}}, {"type", "interior_board"}, {"base", floor}, {"height", 2400}});
    const std::string wet = ok("create_room", {{"at", {6370, 910}}, {"base", floor}, {"name", "浴室"}}).value("id", std::string());
    QVERIFY(!wet.empty());
    s.window.setSelection({wet});
    auto* action = s.window.findChild<QAction*>(QStringLiteral("lowerFloorAction"));
    QVERIFY(action);
    const auto steps = m.history().undoCount();
    bool waits = false, asked = false;
    QString told;
    QTimer::singleShot(200, &s.window, [&] {
      auto* dialog = s.window.findChild<QDialog*>(QStringLiteral("lowerFloorDialog"));
      if (!dialog) return;
      auto* drop = dialog->findChild<QLineEdit*>(QStringLiteral("lowerFloorDrop"));
      auto* way = dialog->findChild<QComboBox*>(QStringLiteral("lowerFloorMethod"));
      auto* dig = dialog->findChild<QCheckBox*>(QStringLiteral("lowerFloorDig"));
      auto* preview = dialog->findChild<QLabel*>(QStringLiteral("lowerFloorPreview"));
      auto* buttons = dialog->findChild<QDialogButtonBox*>();
      if (!drop || !way || !dig || !preview || !buttons || !way->isVisible() || dig->isVisible()) return dialog->reject();
      auto* go = buttons->button(QDialogButtonBox::Ok);
      QTest::keyClicks(drop, QStringLiteral("150"));
      waits = !go->isEnabled() && preview->text().contains(QStringLiteral("入力待ち"));
      QTest::keyClick(way, Qt::Key_Down);
      asked = go->isEnabled() && way->currentData().toString() == QStringLiteral("beams") && preview->text().contains(QStringLiteral("要確認"));
      if (!asked) return dialog->reject();
      QTimer::singleShot(200, &s.window, [&] {
        auto wait = [&](auto&& self, int left) -> void {
          if (auto* box = s.window.findChild<QMessageBox*>(QStringLiteral("lowerFloorResult"))) {
            told = box->text();
            box->accept();
          } else if (left > 0) {
            QTimer::singleShot(200, &s.window, [self, left] { self(self, left - 1); });
          }
        };
        wait(wait, 150);
      });
      QTest::mouseClick(go, Qt::LeftButton);
    });
    action->trigger();
    QVERIFY(waits);
    QVERIFY(asked);
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QVERIFY2(told.contains(QStringLiteral("水平構面")), qPrintable(told));
    QCOMPARE(m.history().undoCount(), steps + 1);
    const auto low = doc::loweredFloorsIn(m.document());
    QCOMPARE(low.size(), std::size_t(1));
    QCOMPARE(low[0].method, std::string("beams"));
    // Lane lowerfix1: the room deleted: the same window lists it, only to be put back.
    ok("delete", {{"ids", {wet}}});
    QCOMPARE(doc::loweredFloorsGone(m.document()).size(), std::size_t(1));
    s.window.setSelection({});
    bool listed = false;
    QTimer::singleShot(200, &s.window, [&] {
      auto* dialog = s.window.findChild<QDialog*>(QStringLiteral("lowerFloorDialog"));
      if (!dialog) return;
      auto* room = dialog->findChild<QComboBox*>(QStringLiteral("lowerFloorRoom"));
      auto* back = dialog->findChild<QPushButton*>(QStringLiteral("lowerFloorRestore"));
      auto* buttons = dialog->findChild<QDialogButtonBox*>();
      const int at = room ? room->findData(QString::fromStdString(wet)) : -1;
      if (at < 0 || !back || !buttons) return dialog->reject();
      room->setCurrentIndex(at);
      listed = back->isVisible() && back->isEnabled() && !buttons->button(QDialogButtonBox::Ok)->isEnabled() &&
               room->currentText().contains(QStringLiteral("消えた室"));
      if (!listed) return dialog->reject();
      QTest::mouseClick(back, Qt::LeftButton);
    });
    action->trigger();
    QVERIFY(listed);
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QVERIFY(doc::loweredFloorsGone(m.document()).empty());
    ok("undo", nlohmann::json::object());
    ok("undo", nlohmann::json::object());
    ok("undo", nlohmann::json::object());
    QVERIFY(doc::loweredFloorsIn(m.document()).empty());
  }

  void wallQuantityFloorsFromTheModel() {
    Storey s;
    QVERIFY(s.setUp());
    auto& m = s.window.modeler();
    const std::string before = m.document().settings().wallCalculation;
    app::WallQuantityDialog dialog(&s.window);
    dialog.show();
    QTest::qWait(30);
    auto* floors = dialog.findChild<QTableWidget*>(QStringLiteral("wallFloors"));
    QVERIFY(floors);
    QVERIFY(floors->rowCount() >= 1);
    QVERIFY2(floors->item(0, 2) && !floors->item(0, 2)->text().isEmpty(), "the floor area from the model");
    QCOMPARE(m.document().settings().wallCalculation, before);  // not saved until the person saves it
  }
};

QTEST_MAIN(Gui3)
#include "test_gui3_gui.moc"
