// Lane mirror (G-E, docs/lanes/mirror.md), on the screen: the 鏡像 and 配列 tools in the palette and the Tools menu
// (keys that leave typed values alone), a box mirrored by two clicks (then Ctrl: a mirrored copy), and an array made
// by clicks and typed counts ("/3", then a third click and "3": one undo step all along).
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

#include "MainWindow.h"
#include "MirrorTools.h"
#include "ToolPalette.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"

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

doc::ObjectId box(doc::Modeler& m, double size) {
  const auto r = m.createRectangle(geom::SketchPlane::ground(), size, size);
  if (!r || !m.extrude(*r, size).ok()) return {};
  return *r;
}
}  // namespace

class MirrorGui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // Two buttons in the palette (no panel), in the Tools menu with the hands tick, keys clear of typed values.
  void toolsInPaletteAndMenu() {
    Scene s;
    QVERIFY(s.setUp(gp_Pnt(0, 0, 10000), gp_Pnt(0, 0, 0), 8000));
    QAction* mirror = toolAction(s.window, QStringLiteral("鏡像"));
    QAction* array = toolAction(s.window, QStringLiteral("配列"));
    QVERIFY(mirror);
    QVERIFY(array);
    QCOMPARE(mirror->shortcut(), QKeySequence(QStringLiteral("Shift+M")));
    QCOMPARE(array->shortcut(), QKeySequence(QStringLiteral("Shift+A")));
    // The characters a typed value begins with (Viewport::valueLeadingChars on lane trimedit).
    const QString leading = QStringLiteral("0123456789.,;-+*/xX");
    for (QAction* a : {mirror, array}) {
      const QChar c(static_cast<char16_t>(int(a->shortcut()[0].key())));
      QVERIFY(!leading.contains(c) && !leading.contains(c.toLower()));
    }
    auto* menu = s.window.findChild<QMenu*>(QStringLiteral("drawingToolsMenu"));
    QVERIFY(menu);
    QVERIFY(menu->actions().contains(mirror));
    QVERIFY(menu->actions().contains(array));
    auto* hands = s.window.findChild<QAction*>(QStringLiteral("mirrorFlipHandsAction"));
    QVERIFY(hands);
    QVERIFY(hands->isCheckable());
    auto* settings = s.window.findChild<QMenu*>(QStringLiteral("toolSettingsMenu"));
    QVERIFY(settings && settings->actions().contains(hands));
    QVERIFY(!menu->actions().contains(hands));  // the drawing menu holds the palette's tools only
    auto* palette = s.window.findChild<QDockWidget*>(QStringLiteral("toolsPalette"));
    QVERIFY(palette);
    int found = 0;
    for (QToolButton* b : palette->findChildren<QToolButton*>())
      if (b->defaultAction() == mirror || b->defaultAction() == array) ++found;
    QCOMPARE(found, 2);
    mirror->trigger();
    QVERIFY(s.window.statusText().contains(QStringLiteral("選んで")));
  }

  // A box selected, two clicks on a line beside it: mirrored there (one step); Ctrl, then two clicks: a copy.
  void boxMirroredByTwoClicksThenCopied() {
    Scene s;
    QVERIFY(s.setUp(gp_Pnt(1500, 500, 10000), gp_Pnt(1500, 500, 0), 8000));
    auto& m = s.window.modeler();
    const doc::ObjectId b = box(m, 1000);
    QVERIFY(!b.empty());
    s.vp->syncNow();
    QTest::qWait(50);
    s.window.setSelection({b});
    s.window.activateTool(MainWindow::ToolId::Mirror);
    const std::size_t steps = m.history().undoCount();
    click(s.vp, s.vp->toWidget(gp_Pnt(2000, -500, 0)));
    move(s.vp, s.vp->toWidget(gp_Pnt(2000, 800, 0)));
    click(s.vp, s.vp->toWidget(gp_Pnt(2000, 1500, 0)));
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(std::abs(s.bounds(b).CornerMin().X() - 3000) < 30);
    QVERIFY(std::abs(s.bounds(b).CornerMax().X() - 4000) < 30);
    QCOMPARE(m.document().objects().size(), std::size_t(1));

    QTest::keyClick(s.vp, Qt::Key_Control);
    QVERIFY(s.window.statusText().contains(QStringLiteral("コピー")));
    click(s.vp, s.vp->toWidget(gp_Pnt(2000, -500, 0)));
    click(s.vp, s.vp->toWidget(gp_Pnt(2000, 1500, 0)));
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 2);
    QCOMPARE(m.document().objects().size(), std::size_t(2));
    QVERIFY(std::abs(s.bounds(b).CornerMin().X() - 3000) < 30);  // the one mirrored before stays
  }

  // Base point, second point: one copy; "/3": three between; a third click: a second row; "3": three rows.
  // All one undo step.
  void arrayByClicksAndCounts() {
    Scene s;
    QVERIFY(s.setUp(gp_Pnt(1500, 1500, 10000), gp_Pnt(1500, 1500, 0), 9000));
    auto& m = s.window.modeler();
    const doc::ObjectId b = box(m, 500);
    QVERIFY(!b.empty());
    s.vp->syncNow();
    QTest::qWait(50);
    s.window.setSelection({b});
    s.window.activateTool(MainWindow::ToolId::Array);
    const std::size_t steps = m.history().undoCount();
    click(s.vp, s.vp->toWidget(gp_Pnt(0, 0, 0)));
    move(s.vp, s.vp->toWidget(gp_Pnt(1500, 0, 0)));
    click(s.vp, s.vp->toWidget(gp_Pnt(3000, 0, 0)));
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QCOMPARE(m.document().objects().size(), std::size_t(2));
    type(s.vp, QStringLiteral("/3"));
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QCOMPARE(m.document().objects().size(), std::size_t(4));
    QCOMPARE(m.history().undoCount(), steps + 1);
    move(s.vp, s.vp->toWidget(gp_Pnt(0, 1000, 0)));
    click(s.vp, s.vp->toWidget(gp_Pnt(0, 1500, 0)));
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QCOMPARE(m.document().objects().size(), std::size_t(8));
    type(s.vp, QStringLiteral("3"));
    QVERIFY2(s.window.lastError().isEmpty(), qPrintable(s.window.lastError()));
    QCOMPARE(m.document().objects().size(), std::size_t(16));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(m.history().undo());
    QCOMPARE(m.document().objects().size(), std::size_t(1));
  }
};

QTEST_MAIN(MirrorGui)
#include "test_mirror_gui.moc"
