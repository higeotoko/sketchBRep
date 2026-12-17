// Lane persona1b (docs/lanes/persona1b.md): the screen fixes the persona check (若手・平屋) asked for.
// F-02: a room's name typed right after it is placed takes the letters too (LDK), not the tools' shortcuts.
#include <QtTest/QtTest>
#include <QApplication>
#include <QLineEdit>
#include <QMouseEvent>
#include <QStandardPaths>
#include <nlohmann/json.hpp>
#include "MainWindow.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using app::MainWindow;
using app::Viewport;

namespace {
void send(QWidget* w, QEvent::Type type, const QPoint& pos, Qt::MouseButton button, Qt::MouseButtons buttons) {
  QMouseEvent event(type, QPointF(pos), QPointF(w->mapToGlobal(pos)), button, buttons, Qt::NoModifier);
  QApplication::sendEvent(w, &event);
}
void click(QWidget* w, const QPoint& at) {
  send(w, QEvent::MouseMove, at, Qt::NoButton, Qt::NoButton);
  send(w, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
  send(w, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton);
  QTest::qWait(30);
}

// A closed box of walls 6000 x 4000 on 1FL 500, seen from above.
struct House {
  MainWindow window;
  Viewport* vp = nullptr;
  bool setUp() {
    window.resize(1280, 860);
    window.show();
    if (!QTest::qWaitForWindowExposed(&window)) return false;
    vp = &window.viewport();
    auto& m = window.modeler();
    if (!m.setLevels({{"", "1FL", 500}, {"", "軒高", 3200}})) return false;
    if (!m.createTypedWalls({gp_Pnt(0, 0, 500), gp_Pnt(6000, 0, 500), gp_Pnt(6000, 4000, 500), gp_Pnt(0, 4000, 500), gp_Pnt(0, 0, 500)},
                            2700, "exterior_siding", 105, false))
      return false;
    doc::CameraState cam;
    cam.eye = {3000, 2000, 20000};
    cam.target = {3000, 2000, 0};
    cam.up = {0, 1, 0};
    cam.perspective = false;
    cam.scale = 10000;
    vp->restoreCamera(cam);
    vp->lockView(Viewport::StandardView::Top);
    vp->setPlanCut(1600);
    vp->setWorkOffset(500);
    vp->syncNow();
    QTest::qWait(50);
    return true;
  }
  QPoint at(double x, double y) { return vp->toWidget(gp_Pnt(x, y, 500)); }
};
}  // namespace

class Persona1b : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // F-02: 「LDK」 typed after the room is placed becomes its name; the tool stays the room tool. After Enter the letters
  // are shortcuts again.
  void roomNameTakesLetters() {
    House h;
    QVERIFY(h.setUp());
    h.window.activateTool(MainWindow::ToolId::Room);
    h.vp->setFocus();
    click(h.vp, h.at(3000, 2000));
    QCOMPARE(h.window.modeler().rooms().size(), std::size_t(1));
    QVERIFY(h.window.activeTool() && h.window.activeTool()->waitsForWords());
    QTest::keyClicks(h.vp, QStringLiteral("LDK"));
    QCOMPARE(h.window.measurementBox()->text(), QStringLiteral("LDK"));
    QTest::keyClick(h.vp, Qt::Key_Return);
    QTest::qWait(30);
    QCOMPARE(QString::fromStdString(h.window.modeler().rooms().front().name), QStringLiteral("LDK"));
    QCOMPARE(h.window.activeTool()->name(), QStringLiteral("室"));
    QVERIFY(!h.window.activeTool()->waitsForWords());
  }
};

QTEST_MAIN(Persona1b)
#include "test_persona1b_gui.moc"
