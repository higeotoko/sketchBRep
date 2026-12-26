// Lane modeltools1 (docs/lanes/modeltools1.md): drawing and editing in the 3D view as a person used to SketchUp does it:
// press, drag and let go; Ctrl+Z, a right click and a number left behind in the middle of a line; the size by the cursor.
#include <cmath>
#include <vector>
#include <QtTest/QtTest>
#include <QAction>
#include <QApplication>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QSettings>
#include <QStandardPaths>
#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>
#include "AiBridge.h"
#include "MainWindow.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/geom/Measure.h"
using namespace sbr;
using app::MainWindow;
using app::Viewport;
using ToolId = MainWindow::ToolId;
using json = nlohmann::json;

namespace {
QString s8(const char* s) { return QString::fromUtf8(s); }

struct Scene {
  MainWindow w;
  Viewport* vp = nullptr;
  // From the south-west above, parallel: a point of the model has one place on screen.
  bool setUp(double cx = 2000, double cy = 1500) {
    w.resize(1400, 900);
    w.show();
    if (!QTest::qWaitForWindowExposed(&w)) return false;
    vp = &w.viewport();
    QTest::qWait(50);
    doc::CameraState cam;
    cam.eye = {cx - 6000, cy - 8000, 9000};
    cam.target = {cx, cy, 0};
    cam.up = {0, 0, 1};
    cam.perspective = false;
    cam.scale = 12000;
    vp->restoreCamera(cam);
    QTest::qWait(50);
    return true;
  }
  doc::Modeler& m() { return w.modeler(); }
  std::size_t count() { return m().document().objects().size(); }
  QPoint at(double x, double y, double z = 0) const { return vp->toWidget(gp_Pnt(x, y, z)); }
  doc::ObjectId rectangle(double x, double y, double a, double b) {
    geom::SketchPlane plane = geom::SketchPlane::ground();
    plane.origin = gp_Pnt(x, y, 0);
    return *m().createRectangle(plane, a, b);
  }
  doc::ObjectId box(double x, double y, double a, double b, double h) {
    const doc::ObjectId id = rectangle(x, y, a, b);
    m().extrude(id, h);
    vp->syncNow();
    QTest::qWait(20);
    return id;
  }
  Bnd_Box bounds(const doc::ObjectId& id) { return geom::exactBounds(m().document().worldShape(id)); }
  void send(QEvent::Type type, const QPoint& pos, Qt::MouseButton button, Qt::MouseButtons buttons) {
    QMouseEvent event(type, QPointF(pos), QPointF(vp->mapToGlobal(pos)), button, buttons, Qt::NoModifier);
    QApplication::sendEvent(vp, &event);
  }
  void move(const QPoint& pos) { send(QEvent::MouseMove, pos, Qt::NoButton, Qt::NoButton); }
  void click(const QPoint& pos) {
    move(pos);
    send(QEvent::MouseButtonPress, pos, Qt::LeftButton, Qt::LeftButton);
    send(QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton);
    QTest::qWait(20);
  }
  void drag(const QPoint& from, const QPoint& to) {
    move(from);
    send(QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
    for (int i = 1; i <= 5; ++i) send(QEvent::MouseMove, from + (to - from) * i / 5, Qt::NoButton, Qt::LeftButton);
    send(QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
    QTest::qWait(20);
  }
  void keys(const QString& text) { QTest::keyClicks(vp, text); }
  void enter() {
    QTest::keyClick(vp, Qt::Key_Return);
    QTest::qWait(20);
  }
  // Ctrl+Z: the action the shortcut triggers (the test's window may not be in front, where a key reaches it).
  QAction* undoAction() {
    for (QAction* a : w.findChildren<QAction*>())
      if (a->shortcut() == QKeySequence(QKeySequence::Undo)) return a;
    return nullptr;
  }
};
double width(const Bnd_Box& b) { return b.CornerMax().X() - b.CornerMin().X(); }
double depth(const Bnd_Box& b) { return b.CornerMax().Y() - b.CornerMin().Y(); }
bool within(double a, double b, double by) { return std::abs(a - b) <= by; }
constexpr double kPixels = 60.0;  // a few pixels of this camera, in mm
}  // namespace

class GuiModelTools1 : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void init() { QSettings().clear(); }

  // Press, drag, let go: drawn, as by two clicks. A click that shook by a pixel or two is still a click.
  void drawnByDragging() {
    Scene s;
    QVERIFY(s.setUp());
    s.w.activateTool(ToolId::Rectangle);
    s.drag(s.at(0, 0), s.at(0, 0) + QPoint(2, 2));
    QCOMPARE(s.count(), std::size_t(0));
    QVERIFY(s.w.activeTool()->underway());  // the first corner; the other is waited for
    s.w.activateTool(ToolId::Rectangle);
    s.drag(s.at(0, 0), s.at(3000, 2000));
    QCOMPARE(s.count(), std::size_t(1));
    const Bnd_Box b = s.bounds(s.m().document().objects().front().id);
    QVERIFY2(within(width(b), 3000, kPixels) && within(depth(b), 2000, kPixels), qPrintable(QStringLiteral("%1 x %2").arg(width(b)).arg(depth(b))));
    QVERIFY(!s.w.activeTool()->underway());
    // A line: one side drawn, and it goes on from there; Enter alone ends it.
    s.w.activateTool(ToolId::Line);
    s.drag(s.at(-1500, 3000), s.at(-1500, 4500));
    QCOMPARE(s.count(), std::size_t(1));
    QVERIFY(s.w.activeTool()->underway());
    s.enter();
    QCOMPARE(s.count(), std::size_t(2));
    QVERIFY(!s.w.activeTool()->underway());
    QVERIFY2(within(depth(s.bounds(s.m().document().objects().back().id)), 1500, kPixels), "the line's length");
  }

  void movedAndPushedByDragging() {
    Scene s;
    QVERIFY(s.setUp());
    const doc::ObjectId a = s.box(0, 0, 1000, 1000, 500);
    const auto steps = s.m().history().undoCount();
    s.w.activateTool(ToolId::Move);
    s.drag(s.at(500, 400, 500), s.at(2500, 400, 500));
    QCOMPARE(s.m().history().undoCount(), steps + 1);
    QVERIFY2(within(s.bounds(a).CornerMin().X(), 2000, kPixels), qPrintable(QString::number(s.bounds(a).CornerMin().X())));
    s.w.activateTool(ToolId::Select);
    s.w.setSelection({});
    s.vp->syncNow();
    s.w.activateTool(ToolId::PushPull);
    s.drag(s.at(2500, 400, 500), s.at(2500, 400, 1500));
    QCOMPARE(s.m().history().undoCount(), steps + 2);
    QVERIFY2(within(s.bounds(a).CornerMax().Z(), 1500, kPixels), qPrintable(QString::number(s.bounds(a).CornerMax().Z())));
  }

  // Ctrl+Z in the middle of a line: the last point, then the one before; what was made earlier stays until nothing is drawn.
  void undoWhileDrawing() {
    Scene s;
    QVERIFY(s.setUp());
    QAction* undo = s.undoAction();
    QVERIFY(undo);
    QVERIFY(!undo->isEnabled());
    s.w.activateTool(ToolId::Rectangle);
    s.click(s.at(0, 0));
    QVERIFY(undo->isEnabled());  // nothing made yet, but a corner to take back
    undo->trigger();
    QVERIFY(!s.w.activeTool()->underway());
    QVERIFY(!undo->isEnabled());
    s.box(0, 0, 1000, 1000, 500);
    const auto steps = s.m().history().undoCount();
    s.w.activateTool(ToolId::Line);
    s.click(s.at(2000, 0));
    s.click(s.at(4000, 0));
    s.click(s.at(4000, 2000));
    undo->trigger();
    QVERIFY(s.w.activeTool()->underway());
    QCOMPARE(s.m().history().undoCount(), steps);
    s.enter();  // what is left: the first side
    QCOMPARE(s.m().history().undoCount(), steps + 1);
    const Bnd_Box line = s.bounds(s.m().document().objects().back().id);
    QVERIFY2(within(width(line), 2000, kPixels) && depth(line) < kPixels, qPrintable(QStringLiteral("%1 x %2").arg(width(line)).arg(depth(line))));
    // A corner of a rectangle: dropped, and the step before is left alone; once more undoes that.
    s.w.activateTool(ToolId::Rectangle);
    s.click(s.at(-2000, 0));
    undo->trigger();
    QVERIFY(!s.w.activeTool()->underway());
    QCOMPARE(s.m().history().undoCount(), steps + 1);
    QVERIFY2(s.w.statusText().contains(s8("やめました")), qPrintable(s.w.statusText()));
    undo->trigger();
    QCOMPARE(s.m().history().undoCount(), steps);
  }

  // "4" typed, then a click: the click counts and the 4 is gone (it stood before the next number: 43000).
  void aNumberLeftBehind() {
    Scene s;
    QVERIFY(s.setUp());
    s.w.activateTool(ToolId::Line);
    s.click(s.at(0, 0));
    s.move(s.at(1500, 0));
    s.keys(QStringLiteral("4"));
    QCOMPARE(s.vp->tipValue(), s8("入力 4"));  // the number is seen where the eyes are
    s.click(s.at(2000, 0));
    s.move(s.at(2000, 1000));
    QVERIFY2(s.vp->tipValue().endsWith(QStringLiteral("mm")), qPrintable(s.vp->tipValue()));  // follows the mouse again
    s.keys(QStringLiteral("3000"));
    QCOMPARE(s.w.measurementBox()->text(), QStringLiteral("3000"));
    s.enter();
    s.enter();
    QCOMPARE(s.count(), std::size_t(1));
    const Bnd_Box b = s.bounds(s.m().document().objects().front().id);
    QVERIFY2(within(width(b), 2000, 2 * kPixels) && within(depth(b), 3000, 5), qPrintable(QStringLiteral("%1 x %2").arg(width(b)).arg(depth(b))));
    // The other way by a minus, as Move takes it.
    s.w.activateTool(ToolId::Line);
    s.click(s.at(-2000, 2000));
    s.move(s.at(-2000, 3000));
    s.keys(QStringLiteral("-1000"));
    s.enter();
    s.enter();
    QCOMPARE(s.count(), std::size_t(2));
    QVERIFY2(within(s.bounds(s.m().document().objects().back().id).CornerMin().Y(), 1000, kPixels), "drawn the other way");
  }

  // A value set in the box without keys (the AI's ui_set) is a value, not the bare Enter that ends the line.
  void aValueSetInTheBox() {
    Scene s;
    QVERIFY(s.setUp());
    s.w.activateTool(ToolId::Line);
    s.click(s.at(0, 0));
    s.move(s.at(1500, 0));
    s.w.measurementBox()->setText(QStringLiteral("2500"));
    QTest::keyClick(s.w.measurementBox(), Qt::Key_Return);
    QVERIFY(s.w.activeTool()->underway());
    s.enter();
    QCOMPARE(s.count(), std::size_t(1));
    QVERIFY(within(width(s.bounds(s.m().document().objects().front().id)), 2500, 5));
  }

  void theSizeIsByTheCursor() {
    Scene s;
    QVERIFY(s.setUp());
    s.w.activateTool(ToolId::Rectangle);
    s.move(s.at(500, 500));
    QCOMPARE(s.vp->tipValue(), QString());
    s.click(s.at(0, 0));
    s.move(s.at(3000, 1500));
    QVERIFY2(s.vp->tipValue().contains(QLatin1Char(',')), qPrintable(s.vp->tipValue()));
    QVERIFY(!s.vp->snapTip().isEmpty());  // the snap's name beside it, as before
    QVERIFY(!s.vp->snapTip().contains(QStringLiteral("mm")));
    s.click(s.at(3000, 1500));
    QCOMPARE(s.vp->tipValue(), QString());
    // Push / pull has no snap in free space: the distance alone.
    s.vp->syncNow();
    s.w.activateTool(ToolId::PushPull);
    s.click(s.at(1000, 700));
    s.move(s.at(1000, 700, 800));
    QVERIFY2(s.vp->tipValue().endsWith(QStringLiteral("mm")), qPrintable(s.vp->tipValue()));
    QTest::keyClick(s.vp, Qt::Key_Escape);
    QCOMPARE(s.vp->tipValue(), QString());
  }

  // Nothing selected: each click of Move takes what is under it, not what the click before took.
  void movingOneThenAnother() {
    Scene s;
    QVERIFY(s.setUp());
    const doc::ObjectId a = s.box(0, 0, 1000, 1000, 500), b = s.box(3000, 0, 1000, 1000, 500);
    s.w.setSelection({});
    s.w.activateTool(ToolId::Move);
    s.click(s.at(500, 400, 500));
    s.click(s.at(500, 2400, 500));
    s.vp->syncNow();
    const double ay = s.bounds(a).CornerMin().Y();
    QVERIFY2(within(ay, 2000, kPixels), qPrintable(QString::number(ay)));
    s.click(s.at(3500, 400, 500));
    QCOMPARE(s.w.selection(), std::vector<doc::ObjectId>{b});
    s.click(s.at(3500, 1900, 500));
    QCOMPARE(s.bounds(a).CornerMin().Y(), ay);
    QVERIFY2(within(s.bounds(b).CornerMin().Y(), 1500, kPixels), qPrintable(QString::number(s.bounds(b).CornerMin().Y())));
    // What a person selected stays the one that moves, whatever the base point lies on.
    s.vp->syncNow();
    s.w.activateTool(ToolId::Select);
    s.w.setSelection({a});
    s.w.activateTool(ToolId::Move);
    s.click(s.at(3500, 1900, 500));
    QCOMPARE(s.w.selection(), std::vector<doc::ObjectId>{a});
  }

  // The wall moved by a click, then a press on its hole: the opening, as when nothing is selected.
  void theHoleOfTheWallJustMoved() {
    Scene s;
    QVERIFY(s.setUp(3000, 0));
    const auto walls = s.m().createTypedWalls({gp_Pnt(0, 0, 0), gp_Pnt(6000, 0, 0)}, 3000, "exterior_siding", 105, false);
    QVERIFY2(walls, walls ? "" : walls.error().c_str());
    const doc::ObjectId wall = walls->front();
    const auto cut = s.m().placeOpenings(wall, gp_Dir(0, -1, 0), 1, 1600, 1200, 900, std::nullopt, R"({"type":"sliding_double"})");
    QVERIFY2(cut, cut ? "" : cut.error().c_str());
    s.vp->syncNow();
    s.w.setSelection({});
    s.w.activateTool(ToolId::Move);
    const double y = s.bounds(wall).CornerMin().Y();
    s.click(s.at(600, y, 1500));
    QCOMPARE(s.w.selection(), std::vector<doc::ObjectId>{wall});
    s.keys(QStringLiteral("<0,500>"));
    s.enter();
    QVERIFY2(within(s.bounds(wall).CornerMin().Y(), y + 500, 0.1), qPrintable(s.w.lastError()));
    s.vp->syncNow();
    const auto before = s.m().openings(wall)->front();
    const gp_Pnt sill(3000, y + 500 + 40, before.sill + s.bounds(wall).CornerMin().Z());
    s.click(s.at(sill.X(), sill.Y(), sill.Z()));
    s.move(s.at(sill.X() + 700, sill.Y(), sill.Z()));
    s.keys(QStringLiteral("500"));
    s.enter();
    QVERIFY2(within(s.m().openings(wall)->front().offset, before.offset + 500, 0.1), qPrintable(QString::number(s.m().openings(wall)->front().offset)));
    QVERIFY(within(s.bounds(wall).CornerMin().X(), 0, 60));  // the wall stayed
  }

  // [X,Y,Z] a place, <X,Y,Z> from the point before (SketchUp's), for the line and for Move; the height may be left out.
  void placesTyped() {
    Scene s;
    QVERIFY(s.setUp());
    s.w.activateTool(ToolId::Line);
    s.w.clearLastError();
    s.keys(QStringLiteral("<100,0>"));  // from what?
    s.enter();
    QVERIFY(!s.w.lastError().isEmpty());
    s.w.clearLastError();
    for (const char* point : {"[500,1000]", "<2000,0>", "[2500,2000,0]"}) {
      s.keys(QString::fromLatin1(point));
      s.enter();
    }
    QVERIFY2(s.w.lastError().isEmpty(), qPrintable(s.w.lastError()));
    s.enter();
    QCOMPARE(s.count(), std::size_t(1));
    const Bnd_Box line = s.bounds(s.m().document().objects().front().id);
    QVERIFY(within(line.CornerMin().X(), 500, 0.01) && within(line.CornerMin().Y(), 1000, 0.01));
    QVERIFY(within(width(line), 2000, 0.01) && within(depth(line), 1000, 0.01));
    const doc::ObjectId a = s.box(-3000, 0, 1000, 1000, 500);
    s.w.setSelection({a});
    s.w.activateTool(ToolId::Move);
    s.click(s.at(-2500, 500, 500));
    s.keys(QStringLiteral("<300,-200,100>"));
    s.enter();
    QVERIFY2(s.w.lastError().isEmpty(), qPrintable(s.w.lastError()));
    const gp_Pnt at = s.bounds(a).CornerMin();
    QVERIFY2(at.Distance(gp_Pnt(-2700, -200, 100)) < 0.01, qPrintable(QStringLiteral("%1 %2 %3").arg(at.X()).arg(at.Y()).arg(at.Z())));
  }

  // A radius typed before the edge is clicked is that edge's (a number left over from drawing is dropped by a click).
  void aRadiusTypedBeforeTheEdgeStays() {
    Scene s;
    QVERIFY(s.setUp());
    const doc::ObjectId a = s.box(0, 0, 2000, 1000, 500);
    const double before = geom::volume(s.m().document().worldShape(a));
    s.vp->syncNow();
    s.w.activateTool(ToolId::Fillet);
    s.keys(QStringLiteral("100"));
    s.click(s.at(1000, 0, 500));  // the front top edge
    s.enter();
    const double cut = before - geom::volume(s.m().document().worldShape(a));
    QVERIFY2(within(cut, (100.0 * 100 - M_PI * 100 * 100 / 4) * 2000, 1), qPrintable(QString::number(cut)));
  }

  void rotateAndScaleTakeWhatIsClicked() {
    Scene s;
    QVERIFY(s.setUp());
    const doc::ObjectId a = s.box(0, 0, 2000, 1000, 500);
    s.w.setSelection({});
    s.w.activateTool(ToolId::Rotate);
    s.w.clearLastError();
    s.click(s.at(4000, 3000));  // beside it: told what to do, nothing begun
    QVERIFY(!s.w.lastError().isEmpty());
    QVERIFY(!s.w.activeTool()->underway());
    s.click(s.at(1000, 500, 500));
    QCOMPARE(s.w.selection(), std::vector<doc::ObjectId>{a});
    QVERIFY(s.w.activeTool()->underway());
    s.click(s.at(3000, 500, 500));
    s.move(s.at(1000, 2500, 500));
    QVERIFY2(s.vp->tipValue().endsWith(s8("°")), qPrintable(s.vp->tipValue()));
    s.keys(QStringLiteral("90"));
    s.enter();
    QVERIFY2(within(width(s.bounds(a)), 1000, 1) && within(depth(s.bounds(a)), 2000, 1), "turned by 90");
    s.vp->syncNow();
    s.w.activateTool(ToolId::Select);
    s.w.setSelection({});
    s.w.activateTool(ToolId::Scale);
    s.click(s.at(1000, 500, 500));
    QCOMPARE(s.w.selection(), std::vector<doc::ObjectId>{a});
    auto* scale = dynamic_cast<app::ScaleTool*>(s.w.activeTool());
    QVERIFY(scale && scale->hasGrips());
  }

  // Nearly as deep as wide, in free space: a square, and said.
  void aSquare() {
    Scene s;
    QVERIFY(s.setUp());
    s.w.activateTool(ToolId::Rectangle);
    s.click(s.at(0, 0));
    const QPoint corner = s.at(2500, 2500) + QPoint(1, 1);
    s.move(corner);
    QCOMPARE(s.vp->snapTip(), s8("正方形"));
    s.click(corner);
    QCOMPARE(s.count(), std::size_t(1));
    const Bnd_Box b = s.bounds(s.m().document().objects().front().id);
    QVERIFY2(within(width(b), depth(b), 1e-3), qPrintable(QStringLiteral("%1 x %2").arg(width(b)).arg(depth(b))));
    s.click(s.at(-3000, 0));
    s.move(s.at(-1000, 1500));
    QVERIFY(s.vp->snapTip() != s8("正方形"));
  }

  // A right click in the middle of a line asks about the line; what lies under the cursor is not selected, nor deleted.
  void rightClickWhileDrawing() {
    Scene s;
    QVERIFY(s.setUp());
    s.box(0, 0, 1000, 1000, 500);
    s.w.setSelection({});
    const auto steps = s.m().history().undoCount();
    s.w.activateTool(ToolId::Line);
    s.click(s.at(2000, 0));
    s.click(s.at(4000, 0));
    QMenu* menu = s.w.buildContextMenu(s.at(500, 400, 500));
    QVERIFY(s.w.selection().empty());
    auto* back = menu->findChild<QAction*>(QStringLiteral("drawingBackAction"));
    QVERIFY(back && menu->findChild<QAction*>(QStringLiteral("drawingFinishAction")));
    back->trigger();
    delete menu;
    QVERIFY(s.w.activeTool()->underway());
    menu = s.w.buildContextMenu(s.at(500, 400, 500));
    QVERIFY(!menu->findChild<QAction*>(QStringLiteral("drawingFinishAction")));  // one point is no line yet
    delete menu;
    s.click(s.at(4000, 1000));
    s.click(s.at(3000, 2500));
    menu = s.w.buildContextMenu(s.at(500, 400, 500));
    menu->findChild<QAction*>(QStringLiteral("drawingDropAction"))->trigger();
    delete menu;
    QVERIFY(!s.w.activeTool()->underway());
    QCOMPARE(s.m().history().undoCount(), steps);  // dropped: nothing kept
    s.click(s.at(2000, 0));
    s.click(s.at(4000, 0));
    menu = s.w.buildContextMenu(s.at(500, 400, 500));
    menu->findChild<QAction*>(QStringLiteral("drawingFinishAction"))->trigger();
    delete menu;
    QCOMPARE(s.m().history().undoCount(), steps + 1);
    menu = s.w.buildContextMenu(s.at(500, 400, 500));  // nothing drawn: the menu of the thing again
    QVERIFY(!s.w.selection().empty());
    delete menu;
  }

  // A double click with Offset: the last distance again, as Push / Pull's.
  void offsetAgainByADoubleClick() {
    Scene s;
    QVERIFY(s.setUp());
    s.rectangle(0, 0, 2000, 2000);
    const doc::ObjectId second = s.rectangle(3000, 0, 2000, 2000);
    s.vp->syncNow();
    s.w.activateTool(ToolId::Offset);
    s.click(s.at(500, 700));
    s.move(s.at(400, 700));
    s.keys(QStringLiteral("300"));
    s.enter();
    QVERIFY2(s.w.lastError().isEmpty(), qPrintable(s.w.lastError()));
    const std::size_t made = s.count();
    s.vp->syncNow();
    const QPoint there = s.at(3500, 700);
    s.click(there);
    s.send(QEvent::MouseButtonDblClick, there, Qt::LeftButton, Qt::LeftButton);
    s.send(QEvent::MouseButtonRelease, there, Qt::LeftButton, Qt::NoButton);
    QVERIFY2(s.w.lastError().isEmpty(), qPrintable(s.w.lastError()));
    QCOMPARE(s.count(), made + 1);
    int inner = 0;
    for (const auto& o : s.m().document().objects())
      if (within(width(s.bounds(o.id)), 1400, 1) && within(depth(s.bounds(o.id)), 1400, 1)) ++inner;
    QCOMPARE(inner, 2);
    QVERIFY(s.m().document().find(second));
  }

  // The AI's drag does what a person's does.
  void theAiDragsToo() {
    Scene s;
    QVERIFY(s.setUp());
    s.w.aiBridge()->setDebugMode(true);
    const auto run = [&](const char* command, const json& args) {
      return json::parse(s.w.aiBridge()->execute(json{{"command", command}, {"args", args}}.dump()));
    };
    QVERIFY(run("ui_tool", {{"tool", "rectangle"}}).value("ok", false));
    const json r = run("ui_view_drag", {{"from", {0, 0, 0}}, {"to", {3000, 2000, 0}}});
    QVERIFY2(r.value("ok", false), r.dump().c_str());
    QCOMPARE(s.count(), std::size_t(1));
  }
};

QTEST_MAIN(GuiModelTools1)
#include "test_modeltools1_gui.moc"
