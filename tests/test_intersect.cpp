// Lane intersect (G-C, docs/lanes/intersect.md): Intersect Faces (the lines where objects meet divide their faces,
// the form stays) and Soften Edges (shallow edges hidden and smooth; not drawn on drawings but as outlines), from the
// modeler and from the command API.
#include <cmath>
#include <gtest/gtest.h>

#include <BRepCheck_Analyzer.hxx>
#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/display/DisplayMesh.h"
#include "sbr/draw/Drawing.h"
#include <BRep_Tool.hxx>
#include <Poly_Triangulation.hxx>

using json = nlohmann::json;
using namespace sbr;
using namespace sbr::doc;

namespace {

struct Intersect : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  std::string refused(const std::string& command, json args) {
    json r = call(command, args);
    EXPECT_FALSE(r.value("ok", true)) << command << ": " << r.dump();
    return r.value("error", std::string());
  }
  ObjectId box(double x, double y, double z, double size) {
    auto id = m.createRectangle(geom::SketchPlane::ground(), size, size);
    EXPECT_TRUE(id.ok());
    EXPECT_TRUE(m.extrude(*id, size).ok());
    EXPECT_TRUE(m.move({*id}, gp_Vec(x, y, z)).ok());
    return *id;
  }
  double volume(const ObjectId& id) {
    GProp_GProps props;
    BRepGProp::VolumeProperties(m.document().worldShape(id), props);
    return props.Mass();
  }
  int faces(const ObjectId& id) {
    TopTools_IndexedMapOfShape map;
    TopExp::MapShapes(m.document().worldShape(id), TopAbs_FACE, map);
    return map.Extent();
  }
  // The face of the object whose centre is at `at` (null: none).
  TopoDS_Face faceAt(const ObjectId& id, const gp_Pnt& at) {
    for (TopExp_Explorer e(m.document().worldShape(id), TopAbs_FACE); e.More(); e.Next()) {
      GProp_GProps props;
      BRepGProp::SurfaceProperties(e.Current(), props);
      if (props.CentreOfMass().Distance(at) < 1e-3) return TopoDS::Face(e.Current());
    }
    return {};
  }
  bool valid(const ObjectId& id) { return BRepCheck_Analyzer(m.document().worldShape(id)).IsValid(); }
};

// Two cubes overlapping by a corner: each one's faces are divided where the other passes through them (top, and two
// sides: 6 -> 9 faces), the form does not change, one undo step takes both back.
TEST_F(Intersect, TwoBoxesDivideEachOtherOneUndo) {
  const ObjectId a = box(0, 0, 0, 1000), b = box(500, 500, 500, 1000);
  const std::size_t steps = m.history().undoCount();
  auto outcome = m.intersectFaces({a, b}, false);
  ASSERT_TRUE(outcome) << outcome.error();
  ASSERT_EQ(outcome->divided.size(), 2u);
  EXPECT_EQ(faces(a), 9);
  EXPECT_EQ(faces(b), 9);
  EXPECT_NEAR(volume(a), 1e9, 1.0);
  EXPECT_NEAR(volume(b), 1e9, 1.0);
  EXPECT_TRUE(valid(a));
  EXPECT_TRUE(valid(b));
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_EQ(m.history().undoName(), "Intersect Faces");
  // The recipe makes the same: the lines are kept (regenerated, and saved and read back).
  auto again = regenerate(m.document().find(a)->recipe);
  ASSERT_TRUE(again) << again.error();
  TopTools_IndexedMapOfShape map;
  TopExp::MapShapes(*again, TopAbs_FACE, map);
  EXPECT_EQ(map.Extent(), 9);
  Document loaded;
  ASSERT_TRUE(deserializeDocument(serializeDocument(m.document()), loaded));
  TopTools_IndexedMapOfShape mapLoaded;
  TopExp::MapShapes(loaded.find(a)->shape, TopAbs_FACE, mapLoaded);
  EXPECT_EQ(mapLoaded.Extent(), 9);
  ASSERT_TRUE(m.history().undo());
  EXPECT_EQ(faces(a), 6);
  EXPECT_EQ(faces(b), 6);
}

// A piece made by the intersection is pushed / pulled and deleted on its own.
TEST_F(Intersect, PiecesArePushedAndDeletedOnTheirOwn) {
  const ObjectId a = box(0, 0, 0, 1000), b = box(500, 500, 500, 1000);
  ASSERT_TRUE(m.intersectFaces({a, b}, false));
  // A's top: the quarter under B (750, 750) apart from the rest.
  const TopoDS_Face quarter = faceAt(a, gp_Pnt(750, 750, 1000));
  ASSERT_FALSE(quarter.IsNull());
  ASSERT_TRUE(m.remove({b}));  // out of the way
  auto pulled = m.pushPull(a, quarter, 200);
  ASSERT_TRUE(pulled) << pulled.error();
  EXPECT_NEAR(volume(a), 1e9 + 500.0 * 500 * 200, 1.0);
  EXPECT_TRUE(valid(a));
  // The other piece of the top (an L) is still there, at 1000.
  ASSERT_TRUE(m.history().undo());
  const TopoDS_Face piece = faceAt(a, gp_Pnt(750, 750, 1000));
  ASSERT_FALSE(piece.IsNull());
  auto gone = m.deleteFaces(a, {piece});
  ASSERT_TRUE(gone) << gone.error();
  EXPECT_EQ(m.document().find(a)->kind(), ObjectKind::Shell);
  EXPECT_EQ(faces(a), 8);
}

// "With the model": only the chosen object is divided; the others divide it but stay. "With each other" needs two.
TEST_F(Intersect, WithTheModelDividesOnlyTheChosen) {
  const ObjectId a = box(0, 0, 0, 1000), b = box(500, 500, 500, 1000);
  EXPECT_NE(refused("intersect_faces", {{"ids", {a}}}).find("2 つ以上"), std::string::npos);
  const json r = ok("intersect_faces", {{"ids", {a}}, {"with", "model"}});
  ASSERT_EQ(r.at("divided").size(), 1u);
  EXPECT_EQ(r.at("divided")[0].at("id"), a);
  EXPECT_EQ(r.at("divided")[0].at("faces_before"), 6);
  EXPECT_EQ(r.at("divided")[0].at("faces_after"), 9);
  EXPECT_EQ(faces(a), 9);
  EXPECT_EQ(faces(b), 6);
  // Read back: get_object lists the faces.
  EXPECT_EQ(ok("get_object", {{"id", a}}).at("faces").size(), 9u);
}

// Nothing meeting: refused, nothing changes. preview: the answer, nothing changes.
TEST_F(Intersect, NothingMeetsRefusedAndPreviewChangesNothing) {
  const ObjectId a = box(0, 0, 0, 1000), b = box(3000, 0, 0, 1000);
  const long long before = m.history().revision();
  EXPECT_NE(refused("intersect_faces", {{"ids", {a, b}}}).find("交わる所がありません"), std::string::npos);
  EXPECT_EQ(m.history().revision(), before);
  const ObjectId c = box(500, 500, 500, 1000);
  const json r = ok("intersect_faces", {{"ids", {a, c}}, {"preview", true}});
  EXPECT_EQ(r.at("divided").size(), 2u);
  EXPECT_TRUE(r.at("preview").get<bool>());
  EXPECT_EQ(faces(a), 6);
  EXPECT_EQ(faces(c), 6);
}

// Groups count as what they hold.
TEST_F(Intersect, GroupsCountAsWhatTheyHold) {
  const ObjectId a = box(0, 0, 0, 1000), b = box(500, 500, 500, 1000);
  auto group = m.group({b});
  ASSERT_TRUE(group) << group.error();
  ASSERT_TRUE(m.intersectFaces({a, *group}, false));
  EXPECT_EQ(faces(a), 9);
  EXPECT_EQ(faces(b), 9);
}

// A wall is not divided (its parameters make its form): the reason comes back; it still divides the box.
TEST_F(Intersect, BuildingElementsAreNotDividedButDivideOthers) {
  auto walls = m.createWalls({gp_Pnt(0, 0, 0), gp_Pnt(4000, 0, 0)}, 120, 2400);
  ASSERT_TRUE(walls) << walls.error();
  const ObjectId wall = walls->front();
  const ObjectId a = box(1000, -500, 1000, 1000);  // through the wall
  const int wallFaces = faces(wall);
  const json r = ok("intersect_faces", {{"ids", {wall, a}}});
  ASSERT_EQ(r.at("divided").size(), 1u);
  EXPECT_EQ(r.at("divided")[0].at("id"), a);
  ASSERT_EQ(r.at("skipped").size(), 1u);
  EXPECT_EQ(r.at("skipped")[0].at("id"), wall);
  EXPECT_NE(r.at("skipped")[0].at("reason").get<std::string>().find("建築の物"), std::string::npos);
  EXPECT_EQ(faces(wall), wallFaces);
  EXPECT_GT(faces(a), 6);
  // Only the wall: refused with the reason, nothing changes.
  const long long before = m.history().revision();
  EXPECT_NE(refused("intersect_faces", {{"ids", {wall}}, {"with", "model"}}).find("建築の物"), std::string::npos);
  EXPECT_EQ(m.history().revision(), before);
}

// A loose face with a box standing through it: the face is divided (an open shape of two pieces).
TEST_F(Intersect, LooseFaceIsDivided) {
  auto ground = m.createRectangle(geom::SketchPlane::ground(), 3000, 3000);
  ASSERT_TRUE(ground);
  const ObjectId a = box(1000, 1000, -500, 1000);
  ASSERT_TRUE(m.intersectFaces({*ground}, true));
  EXPECT_EQ(faces(*ground), 2);
  EXPECT_EQ(m.document().find(*ground)->kind(), ObjectKind::Shell);
  EXPECT_EQ(faces(a), 6);  // only the chosen face is divided ("with the model")
  ASSERT_TRUE(m.intersectFaces({a}, true));
  EXPECT_EQ(faces(a), 10);  // its four sides divided at the ground: each in two (the bottom and top stay)
}

// A 24-sided prism: soften at 20 degrees hides its 24 side edges (15 degrees apart), not the top and bottom ones
// (90); 10 degrees softens none; unsoften shows them again; one undo step each. Read back: get_object soft_edges.
TEST_F(Intersect, SoftenByAngle) {
  auto prism = m.createRegularPolygon(geom::SketchPlane::ground(), 1000, 24);
  ASSERT_TRUE(prism);
  ASSERT_TRUE(m.extrude(*prism, 2000));
  const std::size_t steps = m.history().undoCount();
  json r = ok("soften_edges", {{"ids", {*prism}}, {"angle", 20}});
  EXPECT_EQ(r.at("soft_edges"), 24);
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_EQ(ok("get_object", {{"id", *prism}}).at("soft_edges").size(), 24u);
  EXPECT_EQ(ok("get_object", {{"id", *prism}}).at("hidden_edges").size(), 24u);
  r = ok("soften_edges", {{"ids", {*prism}}, {"angle", 10}});
  EXPECT_EQ(r.at("soft_edges"), 0);
  EXPECT_FALSE(ok("get_object", {{"id", *prism}}).contains("soft_edges"));
  ASSERT_TRUE(m.history().undo());
  EXPECT_EQ(softEdgeIndices(*m.document().find(*prism)).size(), 24u);
  ok("unsoften_edges", {{"ids", {*prism}}});
  EXPECT_TRUE(softEdgeIndices(*m.document().find(*prism)).empty());
  EXPECT_NE(refused("soften_edges", {{"ids", {*prism}}, {"angle", 200}}).find("0〜180"), std::string::npos);
  // Saved and read back.
  ok("soften_edges", {{"ids", {*prism}}, {"angle", 20}});
  Document loaded;
  ASSERT_TRUE(deserializeDocument(serializeDocument(m.document()), loaded));
  EXPECT_EQ(softEdgeIndices(*loaded.find(*prism)).size(), 24u);
}

// Lines dividing a flat face stay (drawn on purpose), and edges hidden by hand stay hidden after unsoften.
TEST_F(Intersect, SoftenKeepsDividingLinesAndHandHiddenEdges) {
  const ObjectId a = box(0, 0, 0, 1000), b = box(500, 500, 500, 1000);
  ASSERT_TRUE(m.intersectFaces({a}, true));
  ASSERT_TRUE(m.remove({b}));
  const auto all = m.softenEdges({a}, 180);
  ASSERT_TRUE(all) << all.error();
  // The cube's corners (90 degrees; 3 of its 12 split in two where the new lines end: 15) are softened at 180; the 6
  // lines dividing its faces (an L on each of 3 faces) are not.
  EXPECT_EQ(all->softened, 15);
  const std::size_t edgeCount = [&] {
    TopTools_IndexedMapOfShape map;
    TopExp::MapShapes(m.document().find(a)->shape, TopAbs_EDGE, map);
    return static_cast<std::size_t>(map.Extent());
  }();
  EXPECT_EQ(edgeCount, 21u);
  ASSERT_TRUE(m.unsoftenEdges({a}));
  // One edge hidden by hand: soften and unsoften leave it hidden.
  TopTools_IndexedMapOfShape edges;
  TopExp::MapShapes(m.document().worldShape(a), TopAbs_EDGE, edges);
  ASSERT_TRUE(m.setEdgesHidden(a, {TopoDS::Edge(edges(1))}, true));
  ASSERT_TRUE(m.softenEdges({a}, 180));
  ASSERT_TRUE(m.unsoftenEdges({a}));
  EXPECT_EQ(hiddenEdgeIndices(*m.document().find(a)).size(), 1u);
}

// Drawings: a softened prism's side edges are not drawn in an elevation, but its outline (the two sides seen edge on)
// is.
TEST_F(Intersect, SoftenedEdgesAreNotDrawnButOutlinesAre) {
  auto prism = m.createRegularPolygon(geom::SketchPlane::ground(), 1000, 24);
  ASSERT_TRUE(prism);
  ASSERT_TRUE(m.extrude(*prism, 2000));
  auto verticals = [&] {
    const auto view = draw::makeView(m.document(), draw::elevationView(m.document(), 0));
    EXPECT_TRUE(view) << view.error();
    int n = 0;
    if (!view) return n;
    for (const draw::Item& i : view->items) {
      if (i.pen != draw::Pen::Visible || i.kind != draw::Item::Kind::Line) continue;
      const gp_Vec2d d(i.points[0], i.points[1]);
      if (d.Magnitude() > 1000 && std::abs(d.X()) < 1e-3) ++n;
    }
    return n;
  };
  const int before = verticals();
  EXPECT_GE(before, 10);  // the side edges seen from the south (half of 24 and the outline)
  ASSERT_TRUE(m.softenEdges({*prism}, 20));
  EXPECT_EQ(verticals(), 2);  // the outline, left and right
  ASSERT_TRUE(m.history().undo());
  EXPECT_EQ(verticals(), before);
}

// The window shades softened edges smooth: the 24 side faces get normals that agree where they meet (the average of
// the two sides, pointing out); the top and bottom stay flat.
TEST_F(Intersect, SoftenedFacesAreShadedSmooth) {
  auto prism = m.createRegularPolygon(geom::SketchPlane::ground(), 1000, 24);
  ASSERT_TRUE(prism);
  ASSERT_TRUE(m.extrude(*prism, 2000));
  ASSERT_TRUE(m.softenEdges({*prism}, 20));
  const Object& o = *m.document().find(*prism);
  const TopoDS_Shape display = display::makeDisplayCopy(m.document().worldShape(o));
  EXPECT_EQ(display::smoothAcrossSoftEdges(display, softEdgeIndices(o), display::DisplayQuality::normal()), 24);
  int sides = 0;
  for (TopExp_Explorer e(display, TopAbs_FACE); e.More(); e.Next()) {
    const TopoDS_Face face = TopoDS::Face(e.Current());
    TopLoc_Location loc;
    const Handle(Poly_Triangulation) tri = BRep_Tool::Triangulation(face, loc);
    ASSERT_FALSE(tri.IsNull());
    if (!tri->HasNormals()) continue;
    ++sides;
    for (int n = 1; n <= tri->NbNodes(); ++n) {
      gp_Dir d = tri->Normal(n);
      if (face.Orientation() == TopAbs_REVERSED) d.Reverse();
      const gp_Pnt p = tri->Node(n);
      // Smooth: the normal points out from the axis, through the node (a corner of the 24-gon).
      const gp_Vec radial(p.X(), p.Y(), 0);
      EXPECT_LT(d.Angle(gp_Dir(radial)), 1e-6) << "node " << n;
    }
  }
  EXPECT_EQ(sides, 24);
}

}  // namespace
