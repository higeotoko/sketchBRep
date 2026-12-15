// Lane stretch (G-F, docs/lanes/stretch.md), on the screen: the 伸縮 tool in the palette and the Tools menu
// (a key that leaves typed values alone), a box stretched by a window and two clicks (then a length typed changes
// it, the same undo step), and a room lengthened north by a typed distance (the walls' corners kept).
#include <QtTest/QtTest>
#include <QAction>
#include <QDockWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QStandardPaths>
#include <QToolButton>
#include <cmath>

#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "MainWindow.h"
#include "StretchTools.h"
#include "ToolPalette.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::app;
using json = nlohmann::json;

namespace {
void send(QWidget* w, QEvent::Type type, const QPoint& pos, Qt::MouseButton button, Qt::MouseButtons buttons,
          Qt::KeyboardModifiers mods = Qt::NoModifier) {
  QMouseEvent event(type, QPointF(pos), QPointF(w->mapToGlobal(pos)), button, buttons, mods);
  QApplication::sendEvent(w, &event);
}
void move(QWidget* w, const QPoint& pos, Qt::KeyboardModifiers mods = Qt::NoModifier) {
  send(w, QEvent::MouseMove, pos, Qt::NoButton, Qt::NoButton, mods);
}
void click(QWidget* w, const QPoint& pos, Qt::KeyboardModifiers mods = Qt::NoModifier) {
  move(w, pos, mods);
  send(w, QEvent::MouseButtonPress, pos, Qt::LeftButton, Qt::LeftButton, mods);
  send(w, QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton, mods);
  QTest::qWait(20);
}
void type(QWidget* w, const QString& text) {
  QTest::keyClicks(w, text);
  QTest::keyClick(w, Qt::Key_Return);
  QTest::qWait(50);
}

struct Scene {
  MainWindow window;
  Viewport* vp = nullptr;
  bool setUp(const gp_Pnt& eye, const gp_Pnt& target, double scale) {
    window.resize(1280, 860);
    window.show();
    if (!QTest::qWaitForWindowExposed(&window)) return false;
    vp = &window.viewport();
    doc::CameraState cam;
    cam.eye = {eye.X(), eye.Y(), eye.Z()};
    cam.target = {target.X(), target.Y(), target.Z()};
    cam.up = {0, 1, 0};
    cam.perspective = false;
    cam.scale = scale;
    vp->restoreCamera(cam);
    return true;
  }
  Bnd_Box bounds(const doc::ObjectId& id) {
    Bnd_Box b;
    BRepBndLib::AddOptimal(window.modeler().document().worldShape(id), b, false, false);
    return b;
  }
};

QAction* toolAction(MainWindow& w, const QString& text) {
  for (QAction* a : w.findChildren<QAction*>())
    if (a->text() == text) return a;
  return nullptr;
}

double wallField(api::CommandApi& api, const std::string& id, const std::string& key) {
  const json r = json::parse(api.execute(json{{"command", "member_info"}, {"args", {{"id", id}}}}.dump()));
  for (const json& f : r["result"]["fields"])
    if (f["key"] == key) return f["value"].get<double>();
  return -1;
}
}  // namespace

class StretchGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // A button in the palette, in the drawing tools menu, Shift+N (clear of typed values); it asks for the region.
  void toolInPaletteAndMenu() {
    Scene s;
    QVERIFY(s.setUp(gp_Pnt(0, 0, 10000), gp_Pnt(0, 0, 0), 8000));
    QAction* stretch = toolAction(s.window, QStringLiteral("伸縮"));
    QVERIFY(stretch);
    QCOMPARE(stretch->shortcut(), QKeySequence(QStringLiteral("Shift+N")));
    const QString leading = Viewport::valueLeadingChars();
    const QChar c(static_cast<char16_t>(int(stretch->shortcut()[0].key())));
    QVERIFY(!leading.contains(c) && !leading.contains(c.toLower()));
    auto* menu = s.window.findChild<QMenu*>(QStringLiteral("drawingToolsMenu"));
    QVERIFY(menu && menu->actions().contains(stretch));
    auto* palette = s.window.findChild<QDockWidget*>(QStringLiteral("toolsPalette"));
    QVERIFY(palette);
    int found = 0;
    for (QToolButton* b : palette->findChildren<QToolButton*>())
      if (b->defaultAction() == stretch) ++found;
    QCOMPARE(found, 1);
    stretch->trigger();
    QVERIFY(s.window.statusText().contains(QStringLiteral("範囲")));
  }

  // Window round the box's right side, base point, a point 500 to the right: the box is 500 longer. Then "800"
  // typed: 800 longer instead, still one undo step.
  void boxStretchedByWindowThenTyped() {
    Scene s;
    QVERIFY(s.setUp(gp_Pnt(1500, 1500, 10000), gp_Pnt(1500, 1500, 0), 9000));
    auto& m = s.window.modeler();
    const auto r = m.createRectangle(geom::SketchPlane::ground(), 1000, 1000);
    QVERIFY(r.ok() && m.extrude(*r, 1000).ok());
    const doc::ObjectId b = *r;
    s.vp->syncNow();
    QTest::qWait(50);
    s.window.setSelection({});
    s.window.activateTool(MainWindow::ToolId::Stretch);
    const std::size_t steps = m.history().undoCount();
    click(s.vp, s.vp->toWidget(gp_Pnt(800, -400, 0)));
    move(s.vp, s.vp->toWidget(gp_Pnt(1300, 1400, 0)));
    click(s.vp, s.vp->toWidget(gp_Pnt(1300, 1400, 0)));
    QVERIFY(s.window.statusText().contains(QStringLiteral("基点")));
    click(s.vp, s.vp->toWidget(gp_Pnt(3000, 3000, 0)));
    move(s.vp, s.vp->toWidget(gp_Pnt(3300, 3000, 0)));
    click(s.vp, s.vp->toWidget(gp_Pnt(3500, 3000, 0)));
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY2(std::abs(s.bounds(b).CornerMax().X() - 1500) < 30, qPrintable(QString::number(s.bounds(b).CornerMax().X())));
    QVERIFY(std::abs(s.bounds(b).CornerMin().X()) < 1);
    type(s.vp, QStringLiteral("800"));
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY2(std::abs(s.bounds(b).CornerMax().X() - 1800) < 1, qPrintable(QString::number(s.bounds(b).CornerMax().X())));
    QVERIFY(m.history().undo());
    QVERIFY(std::abs(s.bounds(b).CornerMax().X() - 1000) < 1);
  }

  // A room: a drag frames its north half, a base point, the cursor north, "455" typed: the north wall moves,
  // the east and west walls are 455 longer.
  void roomLengthenedByATypedDistance() {
    Scene s;
    QVERIFY(s.setUp(gp_Pnt(3000, 2000, 20000), gp_Pnt(3000, 2000, 0), 14000));
    auto& m = s.window.modeler();
    api::CommandApi api(m);
    const json made = json::parse(api.execute(
        json{{"command", "create_wall"},
             {"args", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"thickness", 120}, {"height", 3000}}}}
            .dump()));
    QVERIFY2(made.value("ok", false), made.dump().c_str());
    const std::string east = made["result"]["ids"][1], west = made["result"]["ids"][3];
    const double eastBefore = wallField(api, east, "length"), westBefore = wallField(api, west, "length");
    s.vp->syncNow();
    QTest::qWait(50);
    s.window.setSelection({});
    s.window.activateTool(MainWindow::ToolId::Stretch);
    const QPoint a = s.vp->toWidget(gp_Pnt(-800, 3000, 0)), b = s.vp->toWidget(gp_Pnt(6800, 4800, 0));
    move(s.vp, a);
    send(s.vp, QEvent::MouseButtonPress, a, Qt::LeftButton, Qt::LeftButton);
    send(s.vp, QEvent::MouseMove, b, Qt::NoButton, Qt::LeftButton);
    send(s.vp, QEvent::MouseButtonRelease, b, Qt::LeftButton, Qt::NoButton);
    QTest::qWait(20);
    auto* tool = dynamic_cast<StretchTool*>(s.window.activeTool());
    QVERIFY(tool && tool->region());
    click(s.vp, s.vp->toWidget(gp_Pnt(3000, 6000, 0)));
    move(s.vp, s.vp->toWidget(gp_Pnt(3000, 6800, 0)));
    QVERIFY2(s.window.statusText().contains(QStringLiteral("壁 2 枚")), qPrintable(s.window.statusText()));
    type(s.vp, QStringLiteral("455"));
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QVERIFY(std::abs(wallField(api, east, "length") - (eastBefore + 455)) < 1e-3);
    QVERIFY(std::abs(wallField(api, west, "length") - (westBefore + 455)) < 1e-3);
  }
};

QTEST_MAIN(StretchGui)
#include "test_stretch_gui.moc"
