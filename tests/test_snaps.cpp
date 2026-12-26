// Lane snaps (docs/lanes/snaps.md): the new inferences (centre, crossing and apparent crossing, extension,
// perpendicular foot, tangent) and turning kinds of inference on and off (SnapFilter).
#include <gtest/gtest.h>

#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRep_Builder.hxx>
#include <TopoDS_Compound.hxx>
#include <gp_Ax2.hxx>
#include <gp_Circ.hxx>

#include "sbr/geom/Operations.h"
#include "sbr/geom/Profile.h"
#include "sbr/snap/Inference.h"

using namespace sbr;
using namespace sbr::snap;

namespace {

// Orthographic top view: 1 px == 10 mm, looking down -Z.
SnapQuery top(double px, double py) {
  SnapQuery q;
  q.ray = Ray{gp_Pnt(px * 10.0, -py * 10.0, 100000), gp_Dir(0, 0, -1)};
  q.cursor = ScreenPoint{px, py};
  q.project = [](const gp_Pnt& p) { return ScreenPoint{p.X() / 10.0, -p.Y() / 10.0}; };
  q.pixelTolerance = 8;
  return q;
}

TopoDS_Shape line(const gp_Pnt& a, const gp_Pnt& b) { return BRepBuilderAPI_MakeEdge(a, b).Edge(); }
TopoDS_Shape circle(const gp_Pnt& c, double r) {
  return BRepBuilderAPI_MakeEdge(gp_Circ(gp_Ax2(c, gp_Dir(0, 0, 1)), r)).Edge();
}
TopoDS_Shape box() {
  return geom::extrudeFace(geom::makeRectangleFace(geom::SketchPlane::ground(), 1000, 1000).value(), 500).value();
}
void near(const gp_Pnt& p, double x, double y, double z) {
  EXPECT_NEAR(p.X(), x, 1e-6);
  EXPECT_NEAR(p.Y(), y, 1e-6);
  EXPECT_NEAR(p.Z(), z, 1e-6);
}

}  // namespace

TEST(Snaps, CentreOfACircle) {
  InferenceEngine engine;
  engine.setShapes({circle(gp_Pnt(2000, 0, 0), 500)});
  SnapQuery q = top(201, 1);
  SnapResult r = engine.snap(q);
  EXPECT_EQ(r.kind, SnapKind::Center);
  near(r.point, 2000, 0, 0);
  q.filter.set(SnapToggle::Center, false);
  EXPECT_NE(engine.snap(q).kind, SnapKind::Center);
}

TEST(Snaps, WhereTwoEdgesCross) {
  InferenceEngine engine;
  engine.setShapes({line(gp_Pnt(0, 1000, 0), gp_Pnt(3000, 1000, 0)), line(gp_Pnt(1000, 0, 0), gp_Pnt(1000, 3000, 0))});
  SnapQuery q = top(102, -101);
  SnapResult r = engine.snap(q);
  EXPECT_EQ(r.kind, SnapKind::Intersection);
  near(r.point, 1000, 1000, 0);
  EXPECT_EQ(toggleOf(r), SnapToggle::Intersection);
  q.filter.set(SnapToggle::Intersection, false);
  EXPECT_EQ(engine.snap(q).kind, SnapKind::OnEdge);
}

TEST(Snaps, ApparentCrossingIsOnTheNearerEdge) {
  InferenceEngine engine;
  // In plan they cross; the second runs 300 above the first.
  engine.setShapes({line(gp_Pnt(0, 1000, 0), gp_Pnt(3000, 1000, 0)), line(gp_Pnt(1000, 0, 300), gp_Pnt(1000, 3000, 300))});
  const SnapResult r = engine.snap(top(101, -102));
  EXPECT_EQ(r.kind, SnapKind::ApparentIntersection);
  near(r.point, 1000, 1000, 300);
  EXPECT_EQ(toggleOf(r), SnapToggle::Intersection);
}

TEST(Snaps, ExtensionBeyondAnEndPausedOn) {
  InferenceEngine engine;
  engine.setShapes({line(gp_Pnt(0, 0, 0), gp_Pnt(1000, 1000, 0))});
  SnapQuery q = top(151, -150);
  q.trackedPoints = {gp_Pnt(1000, 1000, 0)};
  SnapResult r = engine.snap(q);
  EXPECT_EQ(r.kind, SnapKind::Extension);
  EXPECT_NEAR(r.point.X(), r.point.Y(), 1e-6);
  EXPECT_GT(r.point.X(), 1000);
  ASSERT_TRUE(r.referencePoint);
  near(*r.referencePoint, 1000, 1000, 0);
  // not before the end, and not when turned off
  q.filter.set(SnapToggle::Extension, false);
  EXPECT_NE(engine.snap(q).kind, SnapKind::Extension);
  SnapQuery inside = top(50, -50);
  inside.trackedPoints = q.trackedPoints;
  EXPECT_NE(engine.snap(inside).kind, SnapKind::Extension);
}

TEST(Snaps, FootOfThePerpendicularFromTheAnchor) {
  InferenceEngine engine;
  engine.setShapes({line(gp_Pnt(0, 2000, 0), gp_Pnt(3000, -1000, 0))});
  SnapQuery q = top(101, -99);
  q.anchor = gp_Pnt(0, 0, 0);
  SnapResult r = engine.snap(q);
  EXPECT_EQ(r.kind, SnapKind::PerpendicularFoot);
  near(r.point, 1000, 1000, 0);
  ASSERT_TRUE(r.axis);
  EXPECT_TRUE(r.axis->IsParallel(gp_Dir(1, 1, 0), 1e-9));
  q.filter.set(SnapToggle::PerpendicularFoot, false);
  EXPECT_EQ(engine.snap(q).kind, SnapKind::OnEdge);
}

TEST(Snaps, TangentFromTheAnchor) {
  InferenceEngine engine;
  engine.setShapes({circle(gp_Pnt(3000, 0, 0), 1000)});
  const double cosA = 1.0 / 3.0, sinA = std::sqrt(1 - cosA * cosA);
  const gp_Pnt t(3000 - 1000 * cosA, 1000 * sinA, 0);
  SnapQuery q = top(t.X() / 10.0 + 1, -t.Y() / 10.0);
  q.anchor = gp_Pnt(0, 0, 0);
  SnapResult r = engine.snap(q);
  EXPECT_EQ(r.kind, SnapKind::Tangent);
  near(r.point, t.X(), t.Y(), 0);
  q.filter.set(SnapToggle::Tangent, false);
  EXPECT_NE(engine.snap(q).kind, SnapKind::Tangent);
}

// The switches: each kind, and the master switch (only the work plane is left).
TEST(Snaps, KindsTurnedOffAreNotOffered) {
  InferenceEngine engine;
  engine.setShapes({box()});
  SnapQuery q = top(99, -99);  // by the corner (1000, 1000) on top
  EXPECT_EQ(engine.snap(q).kind, SnapKind::Endpoint);
  q.filter.set(SnapToggle::Endpoint, false);
  EXPECT_EQ(engine.snap(q).kind, SnapKind::OnEdge);
  q.filter.set(SnapToggle::OnEdge, false);
  EXPECT_EQ(engine.snap(q).kind, SnapKind::OnFace);
  q.filter.set(SnapToggle::OnFace, false);
  EXPECT_EQ(engine.snap(q).kind, SnapKind::WorkPlane);
  SnapQuery all = top(99, -99);
  all.filter.enabled = false;
  EXPECT_EQ(engine.snap(all).kind, SnapKind::WorkPlane);
  // midpoints and the origin
  SnapQuery mid = top(51, 1);
  EXPECT_EQ(engine.snap(mid).kind, SnapKind::Midpoint);
  mid.filter.set(SnapToggle::Midpoint, false);
  EXPECT_NE(engine.snap(mid).kind, SnapKind::Midpoint);
  InferenceEngine empty;
  SnapQuery origin = top(2, 1);
  EXPECT_EQ(empty.snap(origin).kind, SnapKind::Origin);
  origin.filter.set(SnapToggle::Origin, false);
  EXPECT_EQ(empty.snap(origin).kind, SnapKind::WorkPlane);
}

TEST(Snaps, AxesGuidesAndGridCanBeTurnedOff) {
  InferenceEngine engine;
  engine.setGuides({gp_Lin(gp_Pnt(0, 3000, 0), gp_Dir(1, 0, 0))});
  SnapQuery g = top(150, -301);
  SnapResult r = engine.snap(g);
  EXPECT_EQ(r.kind, SnapKind::OnEdge);
  EXPECT_EQ(toggleOf(r), SnapToggle::Guide);
  g.filter.set(SnapToggle::Guide, false);
  EXPECT_EQ(engine.snap(g).kind, SnapKind::WorkPlane);
  SnapQuery a = top(150, 1);
  a.anchor = gp_Pnt(0, 0, 0);
  EXPECT_EQ(engine.snap(a).kind, SnapKind::AxisX);
  a.filter.set(SnapToggle::Axis, false);
  EXPECT_EQ(engine.snap(a).kind, SnapKind::WorkPlane);
  SnapQuery grid = top(47, -47);
  grid.grid = SnapQuery::Grid{gp_Ax3(), 910.0};
  r = engine.snap(grid);
  EXPECT_EQ(r.kind, SnapKind::GridPoint);
  grid.filter.set(SnapToggle::Grid, false);
  EXPECT_EQ(engine.snap(grid).kind, SnapKind::WorkPlane);
}

TEST(Snaps, ToggleIdsRoundTrip) {
  for (int i = 0; i < kSnapToggleCount; ++i) {
    const auto t = static_cast<SnapToggle>(i);
    const std::string id = toggleId(t);
    EXPECT_FALSE(id.empty());
    EXPECT_EQ(toggleFromId(id), t) << id;
  }
  EXPECT_FALSE(toggleFromId("nonsense"));
  SnapFilter f;
  f.set(SnapToggle::Grid, false);
  EXPECT_FALSE(f.on(SnapToggle::Grid));
  EXPECT_TRUE(f.on(SnapToggle::Endpoint));
  f.set(SnapToggle::Grid, true);
  EXPECT_EQ(f, SnapFilter{});
}

// Corners, midpoints and centres keep coming first: a crossing of edges right beside a midpoint does not take it
// (gui_wall_corners: a wall drawn from a corner's point went to a crossing next to it).
TEST(Snaps, PointsComeBeforeCrossingsBesideThem) {
  InferenceEngine engine;
  // A's midpoint (1000, 1000); B crosses A 30 mm (3 px) beside it.
  engine.setShapes({line(gp_Pnt(0, 1000, 0), gp_Pnt(2000, 1000, 0)), line(gp_Pnt(1030, 0, 0), gp_Pnt(1030, 3000, 0))});
  SnapQuery q = top(101.5, -100);
  SnapResult r = engine.snap(q);
  EXPECT_EQ(r.kind, SnapKind::Midpoint);
  near(r.point, 1000, 1000, 0);
  // without midpoints the crossing is offered there
  q.filter.set(SnapToggle::Midpoint, false);
  r = engine.snap(q);
  EXPECT_EQ(r.kind, SnapKind::Intersection);
  near(r.point, 1030, 1000, 0);
}
