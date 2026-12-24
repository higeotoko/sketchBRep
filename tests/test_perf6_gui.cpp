// Lane perf6 (docs/lanes/perf6.md), on the screen: in a model with many walls the moved wall's shadow follows the mouse at
// once, the walls that go along are shown a moment later (worked out on another thread), and letting go - before or after they
// are shown - makes the very move Modeler::transform makes.
#include <QtTest/QtTest>
#include <QMouseEvent>
#include <QStandardPaths>

#include <Bnd_Box.hxx>
#include <gp_Trsf.hxx>

#include <sstream>

#include <BinTools.hxx>

#include "FollowGhost.h"
#include "MainWindow.h"
#include "Tools.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/geom/Measure.h"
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
}
std::string shapesOf(const doc::Document& d) {
  std::ostringstream o(std::ios::out | std::ios::binary);
  for (const doc::Object& each : d.objects())
    if (!each.shape.IsNull())
      BinTools::Write(d.worldShape(each), o, Standard_False, Standard_False, BinTools_FormatVersion_CURRENT);
  return o.str();
}
const QString kAlong = QStringLiteral("つながっている壁も付いて来ます");

// Six rooms in a row, 24 walls: more than are tried while the mouse waits.
struct Rooms {
  MainWindow window;
  Viewport* vp = nullptr;
  doc::ObjectId south;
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
    for (int k = 0; k < 6; ++k) {
      const double x = 20000.0 * k;
      const auto walls = m.createWalls({gp_Pnt(x, 0, 0), gp_Pnt(x + 6000, 0, 0), gp_Pnt(x + 6000, 4000, 0), gp_Pnt(x, 4000, 0), gp_Pnt(x, 0, 0)}, 200, 3000, 0);
      if (!walls || walls->size() != 4) return false;
      if (k == 0) south = walls->front();
    }
    vp->syncNow();
    QTest::qWait(50);
    return true;
  }
  void grab() {
    window.activateTool(MainWindow::ToolId::Move);
    window.setSelection({south});
    click(vp, vp->toWidget(gp_Pnt(3000, -100, 0)));
  }
  QPoint at(double y) const { return vp->toWidget(gp_Pnt(3000, y, 0)); }
};
}  // namespace

class Perf6Gui : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theWallsThatGoAlongComeAMomentLater() {
    Rooms r;
    QVERIFY(r.setUp());
    auto& m = r.window.modeler();
    const auto steps = m.history().undoCount();
    const std::string start = shapesOf(m.document());
    r.grab();
    QTest::qWait(200);
    const int before = FollowGhost::madeBeside();
    // At once: the wall's own shadow, not the others'.
    move(r.vp, r.at(-1100));
    QCOMPARE(FollowGhost::madeBeside(), before);
    QVERIFY(!r.vp->previewShape().IsNull());
    QVERIFY(geom::exactBounds(r.vp->previewShape()).CornerMin().Y() < -900);
    QVERIFY(!r.window.statusText().contains(kAlong));
    // The mouse stays: the east and west walls as long as they will be, up to the north wall.
    QTRY_VERIFY(r.window.statusText().contains(kAlong));
    QCOMPARE(FollowGhost::madeBeside(), before + 1);
    const Bnd_Box box = geom::exactBounds(r.vp->previewShape());
    QVERIFY2(box.CornerMax().Y() > 3800, qPrintable(QString::number(box.CornerMax().Y())));
    QVERIFY2(box.CornerMin().Y() < -900, qPrintable(QString::number(box.CornerMin().Y())));
    // On to another place: the shadow of the last one is not left standing.
    move(r.vp, r.at(-2100));
    QVERIFY(!r.window.statusText().contains(kAlong));
    QVERIFY(geom::exactBounds(r.vp->previewShape()).CornerMax().Y() < 0);
    QTRY_VERIFY(r.window.statusText().contains(kAlong));
    QCOMPARE(m.history().undoCount(), steps);
    QVERIFY(shapesOf(m.document()) == start);
    QTest::keyClick(r.vp, Qt::Key_Escape);
    QVERIFY(r.vp->previewShape().IsNull());
    QTest::qWait(200);
    QVERIFY(r.vp->previewShape().IsNull());  // nothing comes after
    QCOMPARE(m.history().undoCount(), steps);
  }

  // Let go at once, while the shadow is being made, and after it is shown: the same model as moved without any shadow.
  void lettingGoMakesTheMoveWheneverItIs() {
    Rooms r;
    QVERIFY(r.setUp());
    auto& m = r.window.modeler();
    const auto steps = m.history().undoCount();
    const std::string start = shapesOf(m.document());
    for (const int wait : {0, 62, 80, 400}) {
      r.grab();
      move(r.vp, r.at(-700));
      move(r.vp, r.at(-1100));
      if (wait > 0) QTest::qWait(wait);
      click(r.vp, r.at(-1100));
      QCOMPARE(m.history().undoCount(), steps + 1);
      const std::string made = shapesOf(m.document());
      QVERIFY(made != start);
      const double moved = m.document().find(r.south)->transform.TranslationPart().Y();
      QVERIFY(m.undo());
      QVERIFY(shapesOf(m.document()) == start);
      const double was = m.document().find(r.south)->transform.TranslationPart().Y();
      gp_Trsf delta;
      delta.SetTranslation(gp_Vec(0, moved - was, 0));
      QVERIFY(std::abs(moved - was) > 500);
      QVERIFY(m.transform({r.south}, delta, "plain").ok());
      QVERIFY2(shapesOf(m.document()) == made, qPrintable(QString::number(wait)));
      QVERIFY(m.undo());
      QTest::qWait(200);
      QCOMPARE(m.history().undoCount(), steps);
    }
  }

  // The model changed by another hand (the AI) while a wall is held, and the window closed with a shadow being made.
  void theModelChangedUnderIt() {
    Rooms r;
    QVERIFY(r.setUp());
    auto& m = r.window.modeler();
    r.grab();
    move(r.vp, r.at(-1100));
    QVERIFY(m.createWalls({gp_Pnt(0, 9000, 0), gp_Pnt(6000, 9000, 0)}, 200, 3000, 0));
    QTest::qWait(300);
    move(r.vp, r.at(-1200));
    QTRY_VERIFY(r.window.statusText().contains(kAlong));
    QVERIFY(geom::exactBounds(r.vp->previewShape()).CornerMax().Y() < 8000);  // the new wall stays where it is
    move(r.vp, r.at(-1500));
    QTest::qWait(70);
  }
};

QTEST_MAIN(Perf6Gui)
#include "test_perf6_gui.moc"
