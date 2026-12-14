// Lane trimedit (G-D, docs/lanes/trimedit.md), on the screen: the 辺に点 and トリム・延長 tools in the palette and the
// Tools menu, a point clicked on an edge and "/4" typed (one undo step), the Move tool's Alt+click inside an edge
// lifting a point there, and the trim tool's click (trim) and Shift+click (extend) with the plan in the status bar.
#include <QtTest/QtTest>
#include <QAction>
#include <QDockWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QStandardPaths>
#include <QToolButton>
#include <cmath>

#include <TopExp.hxx>
#include <TopTools_IndexedMapOfShape.hxx>

#include "MainWindow.h"
#include "ToolPalette.h"
#include "Tools.h"
#include "TrimTools.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Validation.h"

using namespace sbr;
using namespace sbr::app;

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
    cam.up = {0, 0, 1};
    if (std::abs(eye.X() - target.X()) < 1e-6 && std::abs(eye.Y() - target.Y()) < 1e-6) cam.up = {0, 1, 0};
    cam.perspective = false;
    cam.scale = scale;
    vp->restoreCamera(cam);
    return true;
  }
  int corners(const doc::ObjectId& id) {
    TopTools_IndexedMapOfShape map;
    TopExp::MapShapes(window.modeler().document().worldShape(id), TopAbs_VERTEX, map);
    return map.Extent();
  }
};

QAction* toolAction(MainWindow& w, const QString& text) {
  for (QAction* a : w.findChildren<QAction*>())
    if (a->text() == text) return a;
  return nullptr;
}
}  // namespace

class TrimEditGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // Two buttons in the palette (no panel, no room taken), in the Tools menu, with keys.
  void toolsInPaletteAndMenu() {
    Scene s;
    QVERIFY(s.setUp(gp_Pnt(-3000, -8000, 6000), gp_Pnt(500, 500, 0), 6000));
    QAction* trim = toolAction(s.window, QStringLiteral("トリム・延長"));
    QAction* point = toolAction(s.window, QStringLiteral("辺に点"));
    QVERIFY(trim);
    QVERIFY(point);
    QCOMPARE(trim->shortcut(), QKeySequence(QStringLiteral("K")));
    QCOMPARE(point->shortcut(), QKeySequence(QStringLiteral("Shift+K")));
    QVERIFY(trim->toolTip().contains(QStringLiteral("(K)")));
    QVERIFY(point->toolTip().contains(QStringLiteral("(Shift+K)")));
    auto* menu = s.window.findChild<QMenu*>(QStringLiteral("drawingToolsMenu"));
    QVERIFY(menu);
    QVERIFY(menu->actions().contains(trim));
    QVERIFY(menu->actions().contains(point));
    auto* palette = s.window.findChild<QDockWidget*>(QStringLiteral("toolsPalette"));
    QVERIFY(palette);
    int found = 0;
    for (QToolButton* b : palette->findChildren<QToolButton*>())
      if (b->defaultAction() == trim || b->defaultAction() == point) ++found;
    QCOMPARE(found, 2);
    trim->trigger();
    QVERIFY(s.window.statusText().contains(QStringLiteral("トリム")));
    point->trigger();
    QVERIFY(s.window.statusText().contains(QStringLiteral("点")));
  }

  // No one-key shortcut (a key alone or with Shift) on a character a typed value can begin with:
  // "x4" / "*4" after a copy, "/4" after a move, digits and signs. The trim tool sat on X once and
  // took the x of "x4" (GuiPhase1::moveCopyAndArray). Every action of the window is checked, then
  // each of those characters is typed into the view: the tool in use must stay the same.
  void oneKeyShortcutsLeaveTypedValuesAlone() {
    Scene s;
    QVERIFY(s.setUp(gp_Pnt(-3000, -8000, 6000), gp_Pnt(500, 500, 0), 6000));
    const QString leading = Viewport::valueLeadingChars();
    for (QAction* a : s.window.findChildren<QAction*>()) {
      for (const QKeySequence& seq : a->shortcuts()) {
        if (seq.isEmpty()) continue;
        const QKeyCombination k = seq[0];
        if (k.keyboardModifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) continue;
        const int key = int(k.key());
        if (key <= 0 || key > 0xffff) continue;
        const QChar c(static_cast<char16_t>(key));
        QVERIFY2(!leading.contains(c) && !leading.contains(c.toLower()),
                 qPrintable(QStringLiteral("「%1」の %2 が数の入力の字とぶつかる").arg(a->text(), seq.toString())));
      }
    }
    QAction* move = toolAction(s.window, QStringLiteral("移動"));
    QVERIFY(move);
    for (const QChar c : leading) {
      move->trigger();
      QVERIFY(move->isChecked());
      s.vp->setFocus();
      QTest::keyClick(s.vp, c.toLatin1());
      QVERIFY2(move->isChecked(), qPrintable(QStringLiteral("「%1」で道具が変わった").arg(c)));
      QTest::keyClick(s.vp, Qt::Key_Escape);
    }
  }

  // A point clicked on the front top edge of a box, then "/4": three points instead (one undo step).
  void edgePointClickedThenDivided() {
    Scene s;
    QVERIFY(s.setUp(gp_Pnt(-3000, -8000, 6000), gp_Pnt(500, 500, 500), 4000));
    auto& m = s.window.modeler();
    const auto r = m.createRectangle(geom::SketchPlane::ground(), 1000, 1000);
    QVERIFY(r && m.extrude(*r, 1000).ok());
    const doc::ObjectId box = *r;
    s.vp->syncNow();
    QTest::qWait(50);
    s.window.activateTool(MainWindow::ToolId::EdgePoint);
    const std::size_t steps = m.history().undoCount();
    click(s.vp, s.vp->toWidget(gp_Pnt(300, 0, 1000)));
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QCOMPARE(s.corners(box), 9);
    QCOMPARE(m.history().undoCount(), steps + 1);
    type(s.vp, QStringLiteral("/4"));
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QCOMPARE(s.corners(box), 11);
    QCOMPARE(m.history().undoCount(), steps + 1);  // the same step, revised
    QVERIFY(std::abs(geom::volume(m.document().worldShape(box)) - 1e9) < 1e-3);

    // The Move tool: Alt+click the point at a quarter, lift it with the blue axis held.
    s.window.activateTool(MainWindow::ToolId::Move);
    const QPoint grab = s.vp->toWidget(gp_Pnt(250, 0, 1000));
    move(s.vp, grab, Qt::AltModifier);
    send(s.vp, QEvent::MouseButtonPress, grab, Qt::LeftButton, Qt::LeftButton, Qt::AltModifier);
    send(s.vp, QEvent::MouseButtonRelease, grab, Qt::LeftButton, Qt::NoButton, Qt::AltModifier);
    QTest::qWait(20);
    QTest::keyClick(s.vp, Qt::Key_Up);
    move(s.vp, s.vp->toWidget(gp_Pnt(250, 0, 2500)));
    type(s.vp, QStringLiteral("400"));
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QCOMPARE(m.document().find(box)->kind(), doc::ObjectKind::Solid);
    QVERIFY(geom::validateShape(m.document().worldShape(box), true).valid);
    QVERIFY(geom::volume(m.document().worldShape(box)) > 1e9 + 1.0);
  }

  // The Move tool's Alt+click inside an edge (not at its middle): a point is made there and moves, one step.
  void moveToolAltClickInsideAnEdge() {
    Scene s;
    QVERIFY(s.setUp(gp_Pnt(-3000, -8000, 6000), gp_Pnt(500, 500, 500), 4000));
    auto& m = s.window.modeler();
    const auto r = m.createRectangle(geom::SketchPlane::ground(), 1000, 1000);
    QVERIFY(r && m.extrude(*r, 1000).ok());
    s.vp->syncNow();
    QTest::qWait(50);
    s.window.activateTool(MainWindow::ToolId::Move);
    const std::size_t steps = m.history().undoCount();
    const QPoint grab = s.vp->toWidget(gp_Pnt(300, 0, 1000));
    move(s.vp, grab, Qt::AltModifier);
    send(s.vp, QEvent::MouseButtonPress, grab, Qt::LeftButton, Qt::LeftButton, Qt::AltModifier);
    send(s.vp, QEvent::MouseButtonRelease, grab, Qt::LeftButton, Qt::NoButton, Qt::AltModifier);
    QTest::qWait(20);
    QTest::keyClick(s.vp, Qt::Key_Up);
    move(s.vp, s.vp->toWidget(gp_Pnt(300, 0, 2500)));
    QVERIFY2(s.window.constraintText().contains(QStringLiteral("辺の途中の点")), qPrintable(s.window.constraintText()));
    type(s.vp, QStringLiteral("300"));
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QCOMPARE(s.corners(*r), 9);
    QVERIFY(geom::validateShape(m.document().worldShape(*r), true).valid);
  }

  // Lines in a plan: Shift+click extends to the line across, a click trims back; the status bar says what first.
  void trimToolTrimsAndExtends() {
    Scene s;
    QVERIFY(s.setUp(gp_Pnt(2000, 0, 10000), gp_Pnt(2000, 0, 0), 8000));
    auto& m = s.window.modeler();
    QVERIFY(m.createPolyline({gp_Pnt(3000, -1500, 0), gp_Pnt(3000, 1500, 0)}).ok());
    const auto line = m.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(1500, 0, 0)});
    QVERIFY(line.ok());
    s.vp->syncNow();
    QTest::qWait(50);
    auto end = [&] {
      const auto* p = std::get_if<doc::PolylineCurve>(&m.document().find(*line)->recipe.base);
      return p ? p->points.back().X() : -1.0;
    };
    s.window.activateTool(MainWindow::ToolId::Trim);
    const QPoint nearEnd = s.vp->toWidget(gp_Pnt(1300, 0, 0));
    move(s.vp, nearEnd, Qt::ShiftModifier);
    QVERIFY2(s.window.statusText().contains(QStringLiteral("延ばす")), qPrintable(s.window.statusText()));
    click(s.vp, nearEnd, Qt::ShiftModifier);
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QVERIFY2(std::abs(end() - 3000) < 1e-6, qPrintable(QString::number(end())));
    // Draw it on past the line across, then click the part beyond: cut back to it.
    QVERIFY(m.undo());
    const auto longer = m.createPolyline({gp_Pnt(0, 500, 0), gp_Pnt(4500, 500, 0)});
    QVERIFY(longer.ok());
    s.vp->syncNow();
    QTest::qWait(50);
    const QPoint beyond = s.vp->toWidget(gp_Pnt(4000, 500, 0));
    move(s.vp, beyond);
    QVERIFY2(s.window.statusText().contains(QStringLiteral("切る")), qPrintable(s.window.statusText()));
    const std::size_t steps = m.history().undoCount();
    click(s.vp, beyond);
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    const auto* p = std::get_if<doc::PolylineCurve>(&m.document().find(*longer)->recipe.base);
    QVERIFY(p);
    QVERIFY(std::abs(p->points.back().X() - 3000) < 1e-6);
  }
};

QTEST_MAIN(TrimEditGui)
#include "test_trimedit_gui.moc"
