// What the cursor picks, at the display's scale (docs/lanes/dpi175.md). Run at 100 to 200 % by QT_SCALE_FACTOR.
#include <QImage>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest/QtTest>

#include <TopoDS.hxx>

#include <algorithm>
#include <array>
#include <cmath>

#include "MainWindow.h"
#include "Viewport.h"
#include "sbr/geom/Operations.h"

using namespace sbr;
using namespace sbr::app;

namespace {

// A box of 1 m seen from above in front, 22 mm to a pixel: its edges are some 40 pixels long, as in a whole house on the screen.
struct Scene {
  MainWindow window;
  Viewport* vp = nullptr;
  bool setUp() {
    window.resize(1000, 640);
    window.show();
    if (!QTest::qWaitForWindowExposed(&window)) return false;
    vp = &window.viewport();
    QTest::qWait(50);
    doc::CameraState camera;
    camera.eye = {500 - 6000, 500 - 8000, 9000};
    camera.target = {500, 500, 0};
    camera.up = {0, 0, 1};
    camera.perspective = false;
    camera.scale = 22.0 * vp->height();
    vp->restoreCamera(camera);
    auto id = window.modeler().createRectangle(geom::SketchPlane::ground(), 1000, 1000);
    if (!id || !window.modeler().extrude(*id, 1000).ok()) return false;
    vp->syncNow();
    vp->renderNow();
    return true;
  }
};

const std::array<gp_Pnt, 8> kCorner = {gp_Pnt(0, 0, 0),    gp_Pnt(1000, 0, 0),    gp_Pnt(1000, 1000, 0),    gp_Pnt(0, 1000, 0),
                                       gp_Pnt(0, 0, 1000), gp_Pnt(1000, 0, 1000), gp_Pnt(1000, 1000, 1000), gp_Pnt(0, 1000, 1000)};

// Points beside an edge as seen: `aside` widget pixels from it, towards `inside`.
std::vector<QPointF> beside(const Viewport& vp, int from, int to, double aside, const gp_Pnt& inside) {
  const auto a = vp.project(kCorner[static_cast<std::size_t>(from)]), b = vp.project(kCorner[static_cast<std::size_t>(to)]), c = vp.project(inside);
  const double length = std::hypot(b.x - a.x, b.y - a.y);
  double nx = -(b.y - a.y) / length, ny = (b.x - a.x) / length;
  if (nx * (c.x - a.x) + ny * (c.y - a.y) < 0) nx = -nx, ny = -ny;
  std::vector<QPointF> out;
  for (int k = 0; k < 12; ++k) {
    const double u = 0.35 + 0.3 * k / 11;
    out.emplace_back(a.x + u * (b.x - a.x) + nx * aside, a.y + u * (b.y - a.y) + ny * aside);
  }
  return out;
}

// Where the pointer says it is with its tip on the screen's pixel there.
QPoint pointedAt(const Viewport& vp, const QPointF& at) {
  const double ratio = vp.devicePixelRatioF();
  return QPointF(std::floor(at.x() * ratio) / ratio, std::floor(at.y() * ratio) / ratio).toPoint();
}

// A view whose screen's scale is told by the test: there is no second screen to carry the window to.
class CarriedView : public Viewport {
 public:
  using Viewport::Viewport;
  double ratio = 1.0;

 protected:
  int metric(PaintDeviceMetric what) const override {
    if (what == PdmDevicePixelRatio) return static_cast<int>(ratio);
    if (what == PdmDevicePixelRatioScaled) return static_cast<int>(ratio * devicePixelRatioFScale());
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    if (what == PdmDevicePixelRatioF_EncodedA || what == PdmDevicePixelRatioF_EncodedB) return encodeMetricF(what, ratio);
#endif
    return Viewport::metric(what);
  }
};

}  // namespace

class GuiDpi175 : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void init() { QSettings().clear(); }

  // The reach beside a line, OCCT's own 3 pixels in it, is the same to the eye at every scale.
  void theReachGrowsWithTheScale() {
    QCOMPARE(Viewport::pickToleranceFor(1.0), 6);
    for (const double scale : {1.0, 1.25, 1.5, 1.75, 2.0, 2.5, 3.0})
      QVERIFY2(std::abs((Viewport::pickToleranceFor(scale) + 3) / scale - 9.0) < 0.5, qPrintable(QString::number(scale)));
    Scene s;
    QVERIFY(s.setUp());
    QCOMPARE(s.vp->pickTolerance(), Viewport::pickToleranceFor(s.vp->devicePixelRatioF()));
  }

  // The window carried to a screen of another scale: the reach was set once, as the view was made.
  void theReachFollowsTheScreen() {
    doc::Modeler modeler;
    CarriedView view(modeler);
    view.resize(400, 300);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    for (const double ratio : {1.0, 1.75, 1.25, 2.0, 1.0}) {
      view.ratio = ratio;
      QCOMPARE(view.devicePixelRatioF(), ratio);
      view.renderNow();
      QCOMPARE(view.pickTolerance(), Viewport::pickToleranceFor(ratio));
    }
  }

  // Push/pull, offset...: the face under the cursor, not the one beside it that comes nearer to the eye.
  void theFaceUnderTheCursorIsTaken() {
    Scene s;
    QVERIFY(s.setUp());
    const gp_Pnt top(500, 500, 1000);
    for (const bool faces : {true, false}) {
      s.vp->setPickMode(faces ? PickMode::Faces : PickMode::Elements);
      for (const auto& [from, to] : {std::pair{4, 5}, std::pair{5, 6}, std::pair{6, 7}, std::pair{7, 4}})
        for (double aside = 1.0; aside < 12.0; aside += 0.5)
          for (const QPointF& at : beside(*s.vp, from, to, aside, top)) {
            std::optional<TopoDS_Shape> taken;
            if (faces) {
              if (const auto pick = s.vp->pickFace(at.toPoint())) taken = pick->face;
            } else if (const auto pick = s.vp->pickElement(at.toPoint())) {
              if (pick->type == TopAbs_EDGE) continue;  // near enough to the line
              taken = s.vp->elementShape(*pick);
            }
            QVERIFY(taken);
            const auto normal = geom::planarFaceNormal(TopoDS::Face(*taken));
            QVERIFY2(normal && normal->Z() > 0.99, qPrintable(QStringLiteral("%1 edge %2-%3, %4 px in").arg(faces).arg(from).arg(to).arg(aside)));
          }
    }
  }

  // Beside a box and over nothing, a face within reach is still taken.
  void aFaceIsStillTakenFromJustOutside() {
    Scene s;
    QVERIFY(s.setUp());
    s.vp->setPickMode(PickMode::Faces);
    for (const QPointF& at : beside(*s.vp, 6, 7, -2.0, gp_Pnt(500, 500, 1000))) QVERIFY(s.vp->pickFace(at.toPoint()));
  }

  // The cursor on a drawn line takes the edge, also one on the far side of its face.
  void onTheLineItIsTheEdge() {
    Scene s;
    QVERIFY(s.setUp());
    for (const auto& [from, to] : {std::pair{4, 5}, std::pair{5, 6}, std::pair{6, 7}, std::pair{7, 4}, std::pair{0, 4}, std::pair{1, 5},
                                   std::pair{0, 1}, std::pair{0, 3}, std::pair{3, 7}}) {
      for (const double aside : {0.0, -1.0, -2.0, -3.0}) {
        for (const QPointF& at : beside(*s.vp, from, to, aside, gp_Pnt(500, 500, 500))) {
          const auto pick = s.vp->elementAt(pointedAt(*s.vp, at));
          QVERIFY2(pick && pick->type == TopAbs_EDGE, qPrintable(QStringLiteral("edge %1-%2, %3 px out").arg(from).arg(to).arg(-aside)));
        }
      }
    }
  }

  // A picture of the view is in the screen's pixels.
  void aPictureIsInTheScreensPixels() {
    Scene s;
    QVERIFY(s.setUp());
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("view.png"));
    QVERIFY(s.vp->dumpImage(path));
    const QImage picture(path);
    QCOMPARE(picture.size(), s.vp->viewSize());
    QVERIFY(std::abs(picture.width() - s.vp->width() * s.vp->devicePixelRatioF()) <= 1.0);
    QVERIFY(std::abs(picture.height() - s.vp->height() * s.vp->devicePixelRatioF()) <= 1.0);
  }
};

QTEST_MAIN(GuiDpi175)
#include "test_dpi175_gui.moc"
