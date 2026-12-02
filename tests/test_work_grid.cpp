// C9-1 (docs/406 §7, docs/lanes/ux4.md): the plan's drawing grid and work axis kept with the project, and how the
// snap uses them.
#include <cmath>

#include <gtest/gtest.h>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <TopoDS_Edge.hxx>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/WorkGrid.h"
#include "sbr/geom/Operations.h"
#include "sbr/geom/Profile.h"
#include "sbr/snap/Inference.h"

using namespace sbr;
using json = nlohmann::json;

namespace {
// Orthographic top view: 1 px == 10 mm, looking down -Z (as test_inference.cpp).
snap::SnapQuery topQuery(double px, double py) {
  snap::SnapQuery q;
  q.ray = snap::Ray{gp_Pnt(px * 10.0, -py * 10.0, 100000), gp_Dir(0, 0, -1)};
  q.cursor = snap::ScreenPoint{px, py};
  q.project = [](const gp_Pnt& p) { return snap::ScreenPoint{p.X() / 10.0, -p.Y() / 10.0}; };
  q.pixelTolerance = 8;
  return q;
}

json call(api::CommandApi& api, const std::string& command, const json& args = json::object()) {
  return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
}
}  // namespace

TEST(WorkGrid, DefaultsAndJson) {
  doc::Modeler m;
  const doc::WorkGrid g = doc::workGridOf(m.document());
  EXPECT_FALSE(g.snap);
  EXPECT_DOUBLE_EQ(g.pitch, 455.0);
  EXPECT_DOUBLE_EQ(g.axisAngle, 0.0);
  EXPECT_EQ(doc::workGridJson(g), "{}");  // the defaults leave the file as it was
  doc::WorkGrid h;
  h.snap = true;
  h.pitch = 910;
  EXPECT_EQ(doc::parseWorkGrid(doc::workGridJson(h)), h);
  EXPECT_THROW(doc::parseWorkGrid(R"({"pitch": 0})"), std::exception);
  EXPECT_FALSE(doc::workGridProblem(doc::WorkGrid{true, 5.0}).empty());
}

TEST(WorkGrid, OneUndoStepSavedWithTheProject) {
  doc::Modeler m;
  doc::WorkGrid g;
  g.snap = true;
  g.pitch = 910;
  const auto steps = m.history().revision();
  ASSERT_TRUE(doc::setWorkGrid(m, g));
  EXPECT_EQ(doc::workGridOf(m.document()), g);
  EXPECT_EQ(m.history().revision(), steps + 1);
  ASSERT_TRUE(doc::setWorkGrid(m, g));  // unchanged: no step
  EXPECT_EQ(m.history().revision(), steps + 1);
  EXPECT_FALSE(doc::setWorkGrid(m, doc::WorkGrid{true, 1e9}));  // refused, nothing changes
  EXPECT_EQ(doc::workGridOf(m.document()), g);
  // Saved and read back.
  const std::string text = doc::serializeDocument(m.document());
  EXPECT_NE(text.find("workGrid"), std::string::npos);
  doc::Document back;
  ASSERT_TRUE(doc::deserializeDocument(text, back));
  EXPECT_EQ(doc::workGridOf(back), g);
  // Undone: the default grid, and a file without the key.
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(doc::workGridOf(m.document()), doc::WorkGrid{});
  EXPECT_EQ(doc::serializeDocument(m.document()).find("workGrid"), std::string::npos);
}

TEST(WorkGrid, TheAiReadsAndSetsIt) {
  doc::Modeler m;
  api::CommandApi api{m};
  json r = call(api, "work_grid");
  ASSERT_TRUE(r.value("ok", false)) << r.dump();
  EXPECT_EQ(r["result"]["snap"], false);
  EXPECT_EQ(r["result"]["pitch"], 455.0);
  r = call(api, "set_work_grid", {{"snap", true}, {"pitch", 455}});
  ASSERT_TRUE(r.value("ok", false)) << r.dump();
  EXPECT_EQ(r["result"]["snap"], true);
  EXPECT_TRUE(doc::workGridOf(m.document()).snap);
  // Keys not given stay; a pitch out of range changes nothing.
  r = call(api, "set_work_grid", {{"pitch", 3}});
  EXPECT_FALSE(r.value("ok", false));
  EXPECT_DOUBLE_EQ(doc::workGridOf(m.document()).pitch, 455.0);
  r = call(api, "set_work_grid", {{"pitch", 600}});
  ASSERT_TRUE(r.value("ok", false)) << r.dump();
  EXPECT_TRUE(doc::workGridOf(m.document()).snap);
  EXPECT_DOUBLE_EQ(doc::workGridOf(m.document()).pitch, 600.0);
  // Read only for the AI's effect check.
  EXPECT_EQ(api.effectOf(json{{"command", "work_grid"}, {"args", json::object()}}.dump()), api::CommandApi::Effect::Read);
}

TEST(WorkGrid, NearestNode) {
  doc::WorkGrid g;
  g.pitch = 455;
  const gp_Pnt p = doc::nearestGridNode(g, gp_Pnt(1000, -240, 3000));
  EXPECT_NEAR(p.X(), 910, 1e-9);
  EXPECT_NEAR(p.Y(), -455, 1e-9);
  EXPECT_NEAR(p.Z(), 3000, 1e-9);
}

TEST(WorkGridSnap, FreePointsGoToTheNearestNode) {
  snap::InferenceEngine engine;
  snap::SnapQuery q = topQuery(103, -48);  // (1030, 480)
  q.grid = snap::SnapQuery::Grid{gp_Ax3(gp_Pnt(0, 0, 0), gp_Dir(0, 0, 1), gp_Dir(1, 0, 0)), 455.0};
  const snap::SnapResult r = engine.snap(q);
  EXPECT_EQ(r.kind, snap::SnapKind::GridPoint);
  EXPECT_NEAR(r.point.X(), 910, 1e-6);
  EXPECT_NEAR(r.point.Y(), 455, 1e-6);
  // Without a grid: the plane, where the pointer is.
  q.grid.reset();
  EXPECT_EQ(engine.snap(q).kind, snap::SnapKind::WorkPlane);
}

TEST(WorkGridSnap, GeometryComesFirst) {
  snap::InferenceEngine engine;
  engine.setShapes({TopoDS_Shape(BRepBuilderAPI_MakeEdge(gp_Pnt(1000, 0, 0), gp_Pnt(1000, 2000, 0)).Edge())});
  snap::SnapQuery q = topQuery(101, -48);  // 10 mm from the line
  q.grid = snap::SnapQuery::Grid{gp_Ax3(gp_Pnt(0, 0, 0), gp_Dir(0, 0, 1), gp_Dir(1, 0, 0)), 455.0};
  EXPECT_EQ(engine.snap(q).kind, snap::SnapKind::OnEdge);
}

TEST(WorkGridSnap, AlongAnAxisInGridSteps) {
  snap::InferenceEngine engine;
  snap::SnapQuery q = topQuery(140, 0);  // (1400, 0), on the red axis from the anchor
  q.anchor = gp_Pnt(0, 0, 0);
  q.grid = snap::SnapQuery::Grid{gp_Ax3(gp_Pnt(0, 0, 0), gp_Dir(0, 0, 1), gp_Dir(1, 0, 0)), 455.0};
  const snap::SnapResult r = engine.snap(q);
  EXPECT_EQ(r.kind, snap::SnapKind::AxisX);
  EXPECT_NEAR(r.point.X(), 1365, 1e-6);  // 3 x 455
  EXPECT_NEAR(r.point.Y(), 0, 1e-6);
}

// 段3: a guide (a grid line) under a solid is snapped to through it when asked (the plan), not otherwise.
TEST(WorkGridSnap, GuidesUnderSolidsWhenAsked) {
  snap::InferenceEngine engine;
  auto face = geom::makeRectangleFace(geom::SketchPlane::ground(), 1000, 1000);
  engine.setShapes({geom::extrudeFace(face.value(), 500).value()});  // a box over the guide
  engine.setGuides({gp_Lin(gp_Pnt(500, -5000, 0), gp_Dir(0, 1, 0))});
  snap::SnapQuery q = topQuery(50, -50);  // (500, 500): over the box's top, on the guide
  EXPECT_EQ(engine.snap(q).kind, snap::SnapKind::OnFace);  // hidden: the box's top
  q.guidesSeeThrough = true;
  const snap::SnapResult r = engine.snap(q);
  EXPECT_EQ(r.kind, snap::SnapKind::OnEdge);
  EXPECT_NEAR(r.point.X(), 500, 1e-6);
  EXPECT_NEAR(r.point.Z(), 0, 1e-6);
}

// 段4: the work axis turns red and green (and the grid with it); the AI sets it; one turn is the same axis.
TEST(WorkGrid, WorkAxisFromTheAi) {
  doc::Modeler m;
  api::CommandApi api{m};
  json r = call(api, "set_work_grid", {{"axis_angle", 390}, {"origin", {1000, 500}}});
  ASSERT_TRUE(r.value("ok", false)) << r.dump();
  EXPECT_NEAR(r["result"]["axis_angle"].get<double>(), 30.0, 1e-9);  // 390 = 30
  const doc::WorkGrid g = doc::workGridOf(m.document());
  EXPECT_TRUE(g.rotated());
  const gp_Ax3 f = doc::workAxisFrame(g);
  EXPECT_NEAR(f.XDirection().X(), std::cos(M_PI / 6), 1e-12);
  EXPECT_NEAR(f.XDirection().Y(), std::sin(M_PI / 6), 1e-12);
  EXPECT_NEAR(f.Location().X(), 1000, 1e-12);
  // The grid's nodes are the work axis' (a node 2 pitches along red from the origin).
  doc::WorkGrid h = g;
  h.pitch = 910;
  const gp_Pnt along = f.Location().Translated(gp_Vec(f.XDirection()) * 1830 + gp_Vec(f.YDirection()) * 20);
  EXPECT_LT(doc::nearestGridNode(h, along).Distance(f.Location().Translated(gp_Vec(f.XDirection()) * 1820)), 1e-6);
  // Only the setting changed: no object, no true north.
  EXPECT_TRUE(m.document().objects().empty());
  EXPECT_FALSE(m.document().settings().siteNorth.has_value());
  r = call(api, "set_work_grid", {{"reset_axis", true}});
  ASSERT_TRUE(r.value("ok", false)) << r.dump();
  EXPECT_FALSE(doc::workGridOf(m.document()).rotated());
}

TEST(WorkGridSnap, RedAndGreenFollowTheWorkAxis) {
  snap::InferenceEngine engine;
  const double a = M_PI / 6;  // 30 degrees
  const gp_Dir red(std::cos(a), std::sin(a), 0), green(-std::sin(a), std::cos(a), 0);
  // The pointer 1500 mm along the turned red axis from the anchor (a pixel off it).
  const gp_Pnt p(1500 * std::cos(a), 1500 * std::sin(a) + 5, 0);
  snap::SnapQuery q = topQuery(p.X() / 10.0, -p.Y() / 10.0);
  q.anchor = gp_Pnt(0, 0, 0);
  EXPECT_NE(engine.snap(q).kind, snap::SnapKind::AxisX);  // the model's red axis is far
  q.axisX = red;
  q.axisY = green;
  const snap::SnapResult r = engine.snap(q);
  EXPECT_EQ(r.kind, snap::SnapKind::AxisX);
  ASSERT_TRUE(r.axis.has_value());
  EXPECT_TRUE(r.axis->IsParallel(red, 1e-9));
  EXPECT_NEAR(gp_Vec(r.point.XYZ()).Crossed(gp_Vec(red)).Magnitude(), 0, 1e-6);  // on the turned red axis
  // With the turned grid: in 455 steps along it.
  q.grid = snap::SnapQuery::Grid{gp_Ax3(gp_Pnt(0, 0, 0), gp_Dir(0, 0, 1), red), 455.0};
  const snap::SnapResult s = engine.snap(q);
  EXPECT_EQ(s.kind, snap::SnapKind::AxisX);
  EXPECT_NEAR(gp_Vec(s.point.XYZ()).Magnitude(), 1365, 1e-6);
}
