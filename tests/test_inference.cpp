#include <cmath>

#include <gtest/gtest.h>

#include <BRepBuilderAPI_MakeEdge.hxx>
#include <TopLoc_Location.hxx>
#include <TopoDS_Edge.hxx>

#include "sbr/geom/Operations.h"
#include "sbr/geom/Profile.h"
#include "sbr/snap/Inference.h"

using namespace sbr;
using namespace sbr::snap;

namespace {

// Orthographic top view: 1 px == 10 mm, looking down -Z.
struct TopView {
  double mmPerPixel = 10.0;
  Projector projector() const {
    return [s = mmPerPixel](const gp_Pnt& p) { return ScreenPoint{p.X() / s, -p.Y() / s}; };
  }
  Ray rayAt(double px, double py) const {
    return Ray{gp_Pnt(px * mmPerPixel, -py * mmPerPixel, 100000), gp_Dir(0, 0, -1)};
  }
  SnapQuery query(double px, double py) const {
    SnapQuery q;
    q.ray = rayAt(px, py);
    q.cursor = ScreenPoint{px, py};
    q.project = projector();
    q.pixelTolerance = 8;
    return q;
  }
};

TopoDS_Shape box() {
  auto face = geom::makeRectangleFace(geom::SketchPlane::ground(), 1000, 1000);
  return geom::extrudeFace(face.value(), 500).value();
}

}  // namespace

TEST(Inference, FallsBackToWorkPlane) {
  InferenceEngine engine;
  TopView view;
  const SnapResult r = engine.snap(view.query(250, -300));
  EXPECT_EQ(r.kind, SnapKind::WorkPlane);
  EXPECT_NEAR(r.point.X(), 2500, 1e-6);
  EXPECT_NEAR(r.point.Y(), 3000, 1e-6);
  EXPECT_NEAR(r.point.Z(), 0, 1e-6);
}

TEST(Inference, SnapsToOrigin) {
  InferenceEngine engine;
  TopView view;
  const SnapResult r = engine.snap(view.query(3, 2));
  EXPECT_EQ(r.kind, SnapKind::Origin);
  EXPECT_NEAR(r.point.Distance(gp_Pnt(0, 0, 0)), 0, 1e-9);
}

TEST(Inference, SnapsToExactVertexNotMesh) {
  InferenceEngine engine;
  engine.setShapes({box()});
  TopView view;
  // Corner (1000, 1000) is at pixel (100, -100); cursor is 3 px away.
  const SnapResult r = engine.snap(view.query(102, -98));
  EXPECT_EQ(r.kind, SnapKind::Endpoint);
  EXPECT_NEAR(r.point.X(), 1000, 1e-9);
  EXPECT_NEAR(r.point.Y(), 1000, 1e-9);
  EXPECT_EQ(r.shapeIndex, 0);
}

TEST(Inference, SnapsToMidpoint) {
  InferenceEngine engine;
  engine.setShapes({box()});
  TopView view;
  const SnapResult r = engine.snap(view.query(51, 1));
  EXPECT_EQ(r.kind, SnapKind::Midpoint);
  EXPECT_NEAR(r.point.X(), 500, 1e-9);
  EXPECT_NEAR(r.point.Y(), 0, 1e-9);
}

TEST(Inference, SnapsOnEdge) {
  InferenceEngine engine;
  engine.setShapes({box()});
  TopView view;
  const SnapResult r = engine.snap(view.query(23, 2));
  EXPECT_EQ(r.kind, SnapKind::OnEdge);
  EXPECT_NEAR(r.point.Y(), 0, 1e-6);
  EXPECT_NEAR(r.point.X(), 230, 1e-6);
}

TEST(Inference, HitsTopFaceWithNormal) {
  InferenceEngine engine;
  engine.setShapes({box()});
  TopView view;
  const SnapResult r = engine.snap(view.query(40, -60));
  EXPECT_EQ(r.kind, SnapKind::OnFace);
  EXPECT_NEAR(r.point.Z(), 500, 1e-6);
  ASSERT_TRUE(r.faceNormal);
  EXPECT_NEAR(r.faceNormal->Z(), 1.0, 1e-9);
  EXPECT_FALSE(r.face.IsNull());
}

TEST(Inference, InfersAxisFromAnchor) {
  InferenceEngine engine;
  TopView view;
  SnapQuery q = view.query(300, -205);  // close to the X axis through (0, 2000)
  q.anchor = gp_Pnt(0, 2000, 0);
  const SnapResult r = engine.snap(q);
  EXPECT_EQ(r.kind, SnapKind::AxisX);
  EXPECT_NEAR(r.point.Y(), 2000, 1e-6);
  EXPECT_NEAR(r.point.X(), 3000, 1e-6);
}

TEST(Inference, ShiftLockConstrainsToDirection) {
  InferenceEngine engine;
  TopView view;
  SnapQuery q = view.query(300, -150);  // far from the axis
  q.anchor = gp_Pnt(0, 0, 0);
  q.lockedDirection = gp_Dir(1, 0, 0);
  const SnapResult r = engine.snap(q);
  EXPECT_EQ(r.kind, SnapKind::Locked);
  EXPECT_NEAR(r.point.Y(), 0, 1e-6);
  EXPECT_NEAR(r.point.X(), 3000, 1e-6);
}

TEST(Inference, ClosestPointOnLineToRay) {
  const Ray ray{gp_Pnt(500, 100, 1000), gp_Dir(0, 0, -1)};
  const gp_Pnt p = closestPointOnLineToRay(gp_Pnt(0, 0, 0), gp_Dir(1, 0, 0), ray);
  EXPECT_NEAR(p.X(), 500, 1e-9);
  EXPECT_NEAR(p.Y(), 0, 1e-9);
}

TEST(Inference, FromTrackedPoint) {
  InferenceEngine engine;
  TopView view;
  SnapQuery q = view.query(203, -150);  // near the Y axis line through (2000, 0)
  q.trackedPoints = {gp_Pnt(2000, 0, 0)};
  const SnapResult r = engine.snap(q);
  EXPECT_EQ(r.kind, SnapKind::FromPoint);
  EXPECT_NEAR(r.point.X(), 2000, 1e-6);
  EXPECT_NEAR(r.point.Y(), 1500, 1e-6);
  ASSERT_TRUE(r.referencePoint);
}

TEST(Inference, AnchorAxisMeetsTrackedPoint) {
  InferenceEngine engine;
  TopView view;
  // Drawing along X from the origin, aligned with a point at (2500, 1800).
  SnapQuery q = view.query(252, -3);
  q.anchor = gp_Pnt(0, 0, 0);
  q.trackedPoints = {gp_Pnt(2500, 1800, 0)};
  const SnapResult r = engine.snap(q);
  EXPECT_EQ(r.kind, SnapKind::AxisX);
  EXPECT_NEAR(r.point.X(), 2500, 1e-9);
  EXPECT_NEAR(r.point.Y(), 0, 1e-9);
  ASSERT_TRUE(r.referencePoint);
}

TEST(Inference, ParallelAndPerpendicularToTrackedEdge) {
  InferenceEngine engine;
  TopView view;
  const gp_Dir diagonal(1, 1, 0);
  SnapQuery q = view.query(100, -101);  // on the 45 degree line from the origin
  q.anchor = gp_Pnt(0, 0, 0);
  q.trackedDirections = {diagonal};
  SnapResult r = engine.snap(q);
  EXPECT_EQ(r.kind, SnapKind::Parallel);
  EXPECT_NEAR(r.point.X(), r.point.Y(), 1e-6);

  q = view.query(-100, -99);  // on the -45 degree line
  q.anchor = gp_Pnt(0, 0, 0);
  q.trackedDirections = {diagonal};
  r = engine.snap(q);
  EXPECT_EQ(r.kind, SnapKind::Perpendicular);
  EXPECT_NEAR(r.point.X(), -r.point.Y(), 1e-6);
}

TEST(Inference, EdgeSnapReportsDirection) {
  InferenceEngine engine;
  engine.setShapes({box()});
  TopView view;
  const SnapResult r = engine.snap(view.query(23, 2));
  ASSERT_EQ(r.kind, SnapKind::OnEdge);
  ASSERT_TRUE(r.edgeDirection);
  EXPECT_NEAR(std::abs(r.edgeDirection->X()), 1.0, 1e-12);
}

// Spec 07 §5.1: nearby candidates do not flicker.
TEST(Inference, StickyPointHysteresis) {
  InferenceEngine engine;
  // Two end points 12 px apart on screen.
  // (Their edges run far away, so no midpoint is near.)
  engine.setShapes({TopoDS_Shape(BRepBuilderAPI_MakeEdge(gp_Pnt(2000, 0, 0), gp_Pnt(2000, 3000, 0)).Edge()),
                    TopoDS_Shape(BRepBuilderAPI_MakeEdge(gp_Pnt(2120, 0, 0), gp_Pnt(2120, 3000, 0)).Edge())});
  TopView view;
  SnapQuery q = view.query(207, 0);  // 7 px from A, 5 px from B
  EXPECT_NEAR(engine.snap(q).point.X(), 2120, 1e-6);
  q.stickyPoint = gp_Pnt(2000, 0, 0);  // A was the previous result
  EXPECT_NEAR(engine.snap(q).point.X(), 2000, 1e-6);
  SnapQuery far = view.query(213, 0);  // beyond 1.5x tolerance of A
  far.stickyPoint = gp_Pnt(2000, 0, 0);
  EXPECT_NEAR(engine.snap(far).point.X(), 2120, 1e-6);
}

TEST(Inference, GuidesSnapAlongTheirWholeLengthAndAtCrossings) {
  InferenceEngine engine;
  engine.setShapes({box()});
  engine.setGuides({gp_Lin(gp_Pnt(0, 3000, 0), gp::DX()), gp_Lin(gp_Pnt(5000, 0, 0), gp::DY()),
                    gp_Lin(gp_Pnt(300, -2000, 500), gp::DY())});
  TopView view;

  // Far out along a guide: no end, still on it, with its direction.
  SnapResult r = engine.snap(view.query(2000, -302));
  EXPECT_EQ(r.kind, SnapKind::OnEdge);
  EXPECT_NEAR(r.point.Y(), 3000, 1e-6);
  ASSERT_TRUE(r.edgeDirection);
  EXPECT_TRUE(r.edgeDirection->IsParallel(gp::DX(), 1e-9));

  // Two guides crossing.
  r = engine.snap(view.query(502, -298));
  EXPECT_EQ(r.kind, SnapKind::Intersection);
  EXPECT_NEAR(r.point.Distance(gp_Pnt(5000, 3000, 0)), 0, 1e-6);

  // A guide crossing a model edge (top front edge of the box).
  r = engine.snap(view.query(31, 1));
  EXPECT_EQ(r.kind, SnapKind::Intersection);
  EXPECT_NEAR(r.point.Distance(gp_Pnt(300, 0, 500)), 0, 1e-6);

  // Guides go away again.
  engine.setGuides({});
  EXPECT_NE(engine.snap(view.query(502, -298)).kind, SnapKind::Intersection);
}

// Lane persona1b (F-01・F-14): a grid crossing wins over a shape's end 20 mm beside it (a grid dimension's extension
// line), which the screen cannot tell apart; an end far enough away on the screen is still taken.
TEST(Inference, GridCrossingBeforeANearbyEnd) {
  InferenceEngine engine;
  // The extension line of a grid dimension, ending at (0, -20).
  engine.setShapes({BRepBuilderAPI_MakeEdge(gp_Pnt(0, -20, 0), gp_Pnt(0, -800, 0)).Edge()});
  engine.setGuides({gp_Lin(gp_Pnt(0, 0, 0), gp::DX()), gp_Lin(gp_Pnt(0, 0, 0), gp::DY())});
  TopView view;  // 1 px = 10 mm: the end is 2 px from the crossing
  SnapResult r = engine.snap(view.query(0, 2.5));  // the cursor nearer the end than the crossing
  EXPECT_EQ(r.kind, SnapKind::Intersection);
  EXPECT_NEAR(r.point.Distance(gp_Pnt(0, 0, 0)), 0, 1e-6);
  // Zoomed in (1 px = 1 mm): the end is 20 px away, the person aims at it.
  view.mmPerPixel = 1.0;
  r = engine.snap(view.query(0, 20));
  EXPECT_EQ(r.kind, SnapKind::Endpoint);
  EXPECT_NEAR(r.point.Y(), -20, 1e-6);
}

TEST(Inference, XRaySeesThroughFaces) {
  InferenceEngine engine;
  engine.setShapes({box()});
  const Ray down{gp_Pnt(500, 500, 100000), gp_Dir(0, 0, -1)};
  const gp_Pnt bottom(500, 500, 0);  // under the top face
  EXPECT_FALSE(engine.isVisible(bottom, down));
  engine.setSeeThrough(true);
  EXPECT_TRUE(engine.isVisible(bottom, down));
  engine.setClip(gp_Pln(gp_Pnt(0, 0, -1), gp::DZ()));  // a section still cuts
  EXPECT_FALSE(engine.isVisible(bottom, down));
}

TEST(Inference, KeyedShapesUpdateIncrementally) {
  InferenceEngine engine;
  TopView view;
  // Guides alone (no shapes yet) are snapped to.
  engine.setGuides({gp_Lin(gp_Pnt(0, 3000, 0), gp::DX())});
  EXPECT_EQ(engine.snap(view.query(2000, -302)).kind, SnapKind::OnEdge);

  engine.setShape("a", box());
  EXPECT_EQ(engine.shapeCount(), 1u);
  EXPECT_EQ(engine.snap(view.query(100, -100)).kind, SnapKind::Endpoint);  // corner (1000, 1000)
  // Replacing the shape under the same key re-indexes only it.
  gp_Trsf t;
  t.SetTranslation(gp_Vec(5000, 0, 0));
  engine.setShape("a", box().Moved(TopLoc_Location(t)));
  EXPECT_EQ(engine.shapeCount(), 1u);
  EXPECT_NE(engine.snap(view.query(100, -100)).kind, SnapKind::Endpoint);
  EXPECT_EQ(engine.snap(view.query(600, -100)).kind, SnapKind::Endpoint);
  engine.setShape("b", box());
  engine.removeShape("a");
  EXPECT_EQ(engine.shapeCount(), 1u);
  EXPECT_NE(engine.snap(view.query(600, -100)).kind, SnapKind::Endpoint);
  EXPECT_EQ(engine.snap(view.query(100, -100)).kind, SnapKind::Endpoint);
  // Hidden-point test still sees the (lazily indexed) faces.
  EXPECT_FALSE(engine.isVisible(gp_Pnt(500, 500, 0), Ray{gp_Pnt(500, 500, 100000), gp_Dir(0, 0, -1)}));
}

// Performance step 3: the bounding volume hierarchy must find exactly what
// a full scan finds, in a large grid and with shapes behind a perspective eye.
TEST(Inference, HierarchyFindsTheSameSnapsInLargeModels) {
  InferenceEngine engine;
  constexpr int kSide = 30;  // 900 boxes, 1000 mm apart
  for (int i = 0; i < kSide; ++i) {
    for (int j = 0; j < kSide; ++j) {
      gp_Trsf t;
      t.SetTranslation(gp_Vec(i * 2000.0, j * 2000.0, 0));
      engine.setShape(std::to_string(i) + "/" + std::to_string(j), box().Moved(TopLoc_Location(t)));
    }
  }
  TopView view;
  for (int i = 0; i < kSide; i += 7) {
    for (int j = 0; j < kSide; j += 5) {
      // In a top view a box's upper and lower corners coincide on screen;
      // what matters is that the right box's corner is found.
      const gp_Pnt corner(i * 2000.0 + 1000, j * 2000.0 + 1000, 500);
      const SnapResult r = engine.snap(view.query(corner.X() / 10 + 2, -corner.Y() / 10 - 1));
      ASSERT_EQ(r.kind, SnapKind::Endpoint) << i << "," << j;
      EXPECT_NEAR(r.point.X(), corner.X(), 1e-9);
      EXPECT_NEAR(r.point.Y(), corner.Y(), 1e-9);
    }
  }
  // Removing and re-adding keeps the index consistent.
  engine.removeShape("0/0");
  EXPECT_NE(engine.snap(view.query(100 + 2, -100 - 1)).kind, SnapKind::Endpoint);
  engine.setShape("0/0", box());
  EXPECT_EQ(engine.snap(view.query(100 + 2, -100 - 1)).kind, SnapKind::Endpoint);

  // Perspective from inside the grid: boxes behind the eye are not culled
  // wrongly (and do not break the query); a box in front is found.
  const gp_Pnt eye(30000, 30000, 1500);
  const gp_Dir forward(1, 0, 0);
  SnapQuery q;
  const double f = 800;  // focal length in pixels
  q.project = [&](const gp_Pnt& p) {
    const gp_Vec v(eye, p);
    const double depth = v.Dot(gp_Vec(forward));
    return ScreenPoint{f * v.Y() / depth, -f * v.Z() / depth};
  };
  const gp_Pnt corner(35000, 31000, 500);
  q.cursor = q.project(corner);
  q.ray = Ray{eye, gp_Dir(gp_Vec(eye, corner))};
  q.pixelTolerance = 8;
  q.viewDirection = forward;
  const SnapResult r = engine.snap(q);
  EXPECT_EQ(r.kind, SnapKind::Endpoint);
  EXPECT_NEAR(r.point.Distance(corner), 0, 1e-9);
}

TEST(Inference, CoincidentSilhouettePointsAndEdgesPreferTheNearerSurface) {
  InferenceEngine engine;TopView view;engine.setShapes({box()});
  // Top and bottom edges coincide on screen and are both on a silhouette.
  for(const auto& pos:std::vector<ScreenPoint>{{0,0},{0,-50},{0,-35}}) {
    const auto r=engine.snap(view.query(pos.x,pos.y));
    EXPECT_NEAR(r.point.Z(),500,1e-6);
    EXPECT_NEAR(r.point.X(),0,1e-6);
  }
}

TEST(Inference, InteriorFaceQueriesIgnoreGeometryBehindTheEye) {
  InferenceEngine engine;
  gp_Trsf shift; shift.SetTranslation(gp_Vec(0, 2000, 0));
  engine.setShapes({box(), box().Moved(TopLoc_Location(shift))});
  SnapQuery query;
  query.project = [](const gp_Pnt& p) { return ScreenPoint{p.X(), p.Z()}; };
  query.cursor = {500, 250};
  query.pixelTolerance = 0;
  for (bool section : {false, true}) {
    engine.setClip(section ? std::optional<gp_Pln>(gp_Pln(gp_Pnt(0, 0, 1000), gp::DZ())) : std::nullopt);
    query.ray = {gp_Pnt(500, 500, 250), gp::DY()}; // inside the first solid
    auto hit = engine.snap(query);
    ASSERT_EQ(hit.kind, SnapKind::OnFace);
    EXPECT_NEAR(hit.point.Y(), 1000, 1e-6);
    query.ray.origin.SetY(1500); // in between the two solids
    hit = engine.snap(query);
    ASSERT_EQ(hit.kind, SnapKind::OnFace);
    EXPECT_NEAR(hit.point.Y(), 2000, 1e-6);
    query.ray.origin.SetY(3500); // both solids are now behind the eye
    EXPECT_NE(engine.snap(query).kind, SnapKind::OnFace);
    EXPECT_FALSE(engine.isVisible(gp_Pnt(500, 1000, 250), query.ray));
  }
  engine.setSeeThrough(true);
  EXPECT_FALSE(engine.isVisible(gp_Pnt(500, 1000, 250), query.ray));
}

// docs/260: no midpoint for an edge shorter on the screen than three times the snap distance; the
// point under the cursor (on the edge) is taken instead. Long edges keep their midpoints.
TEST(Inference, NoMidpointOnEdgesShortOnTheScreen) {
  InferenceEngine engine;
  auto face = geom::makeRectangleFace(geom::SketchPlane::ground(), 200, 1000);  // a 200 mm side: 20 px
  engine.setShapes({face.value()});
  TopView view;
  const SnapResult shortSide = engine.snap(view.query(11, 0));  // 1 px from the short side's middle
  EXPECT_NE(shortSide.kind, SnapKind::Midpoint);
  EXPECT_NEAR(shortSide.point.X(), 110, 10.0);
  const SnapResult longSide = engine.snap(view.query(1, -51));  // 1 px from the long side's middle
  EXPECT_EQ(longSide.kind, SnapKind::Midpoint);
  EXPECT_NEAR(longSide.point.Y(), 500, 1e-6);
}
