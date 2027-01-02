// Lane sashmodel1 (docs/lanes/sashmodel1.md): the sash as solids put together from its section, and the wall shown with the
// frame's outline cut out while the model keeps its opening.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include <BRepAlgoAPI_Cut.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepClass3d_SolidClassifier.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <BRepPrimAPI_MakeSphere.hxx>
#include <BRepTools.hxx>
#include <BRep_Tool.hxx>
#include <Poly_Triangulation.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>
#include <nlohmann/json.hpp>

#include "sbr/OpeningSymbols.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/IfcExport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SashCatalog.h"
#include "sbr/doc/SashSolids.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Operations.h"
#include "sbr/geom/StraightMesh.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Box {
  double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9, z0 = 1e9, z1 = -1e9;
  void add(const TopoDS_Shape& s) {
    const Bnd_Box b = geom::exactBounds(s);
    x0 = std::min(x0, b.CornerMin().X()), x1 = std::max(x1, b.CornerMax().X());
    y0 = std::min(y0, b.CornerMin().Y()), y1 = std::max(y1, b.CornerMax().Y());
    z0 = std::min(z0, b.CornerMin().Z()), z1 = std::max(z1, b.CornerMax().Z());
  }
};
SashSolidsAsk window(SashWay way, double W = 1690, double H = 1170) {
  SashSolidsAsk a;
  a.sash.way = way, a.sash.W = W, a.sash.H = H, a.trimInto = 60;
  return a;
}
int count(const TopoDS_Shape& s, TopAbs_ShapeEnum what) {
  TopTools_IndexedMapOfShape m;
  TopExp::MapShapes(s, what, m);
  return m.Extent();
}

struct SashModel1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string south;
  void SetUp() override {
#ifdef _WIN32
    _putenv_s("SBR_SASH_SECTIONS_DIR", "none");
#else
    setenv("SBR_SASH_SECTIONS_DIR", "none", 1);
#endif
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  void house() {
    const json w = ok("create_wall", {{"points", json::array({{0, 0}, {0, 7280}, {9100, 7280}, {9100, 0}, {0, 0}})}, {"type", "exterior_siding"},
                                      {"thickness", 120}, {"base", 500}, {"height", 2700}});
    south = w.at("ids")[3];
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {4550, 0, 1950}}, {"width", 1650}, {"height", 1100}, {"sill", 900},
                          {"fitting", {{"type", "sliding_double"}}}});
  }
  void product() {
    ok("set_opening_sash", {{"host", south}, {"index", 1}, {"product", "lixil-fgh-sliding-zairai-mado-16511"}, {"grade", "網入り"}, {"frame", "ブリッジ枠"}, {"glass", 0}});
  }
};
}  // namespace

TEST_F(SashModel1, EveryWayIsWholeSolids) {
  for (const SashWay way : {SashWay::Fixed, SashWay::Sliding, SashWay::Casement, SashWay::Awning, SashWay::Hung, SashWay::GlassDoor, SashWay::EntranceDoor}) {
    SCOPED_TRACE(static_cast<int>(way));
    const bool door = way == SashWay::GlassDoor || way == SashWay::EntranceDoor;
    for (const SashForm form : {SashForm::Outer, SashForm::Plain, SashForm::Exchange, SashForm::Small, SashForm::Middle}) {
      SashSolidsAsk ask = window(way, door ? 900 : 1690, door ? 2330 : 1170);
      ask.sash.toFloor = door, ask.form = form;
      const auto pieces = sashSolids(ask);
      ASSERT_FALSE(pieces->empty());
      int metal = 0;
      for (const SashPiece& p : *pieces) {
        EXPECT_TRUE(BRepCheck_Analyzer(p.shape).IsValid());
        EXPECT_GT(geom::volume(p.shape), 0);
        metal += p.fitment != SashFitment::None;
      }
      EXPECT_EQ(metal > 0, (form == SashForm::Outer || form == SashForm::Exchange) && way != SashWay::Fixed) << "no hardware on the drawings";
    }
  }
}

// The volume its triangles enclose (positive: they look outwards), and that each stands on its face's own plane or round.
double meshVolume(const TopoDS_Shape& s) {
  double six = 0;
  for (TopExp_Explorer f(s, TopAbs_FACE); f.More(); f.Next()) {
    TopLoc_Location at;
    const auto mesh = BRep_Tool::Triangulation(TopoDS::Face(f.Current()), at);
    if (mesh.IsNull()) return -1;
    for (int i = 1; i <= mesh->NbTriangles(); ++i) {
      int a = 0, b = 0, c = 0;
      mesh->Triangle(i).Get(a, b, c);
      if (f.Current().Orientation() == TopAbs_REVERSED) std::swap(b, c);
      const gp_XYZ p = mesh->Node(a).Transformed(at.Transformation()).XYZ(), q = mesh->Node(b).Transformed(at.Transformation()).XYZ(), r = mesh->Node(c).Transformed(at.Transformation()).XYZ();
      six += p.Dot(q.Crossed(r));
      // The normal of its corners looks the way the triangle does.
      const gp_Vec n = gp_Vec(mesh->Normal(mesh->Triangle(i).Value(1)).Transformed(at.Transformation())) * (f.Current().Orientation() == TopAbs_REVERSED ? -1.0 : 1.0);
      EXPECT_GT(gp_Vec((q - p).Crossed(r - p)).Dot(n), 0);
    }
  }
  return six / 6;
}

// The screen's triangles are made straight from the corners: of every member of every sash, the shapes as they were.
TEST_F(SashModel1, TheTrianglesMadeStraightCloseTheSolids) {
  for (const SashWay way : {SashWay::Fixed, SashWay::Sliding, SashWay::Casement, SashWay::Awning, SashWay::Hung, SashWay::GlassDoor, SashWay::EntranceDoor}) {
    const bool door = way == SashWay::GlassDoor || way == SashWay::EntranceDoor;
    SashSolidsAsk ask = window(way, door ? 911 : 1691, door ? 2331 : 1171);  // a size no other test has meshed
    ask.sash.toFloor = door;
    const auto pieces = sashSolids(ask);
    ASSERT_FALSE(pieces->empty());
    for (const SashPiece& p : *pieces) {
      SCOPED_TRACE(std::to_string(static_cast<int>(way)) + " role " + std::to_string(static_cast<int>(p.role)) + " fitment " + std::to_string(static_cast<int>(p.fitment)));
      const double volume = geom::volume(p.shape);
      ASSERT_TRUE(geom::meshStraight(p.shape, 0.5, 0.5));
      EXPECT_TRUE(BRepTools::Triangulation(p.shape, 0.5)) << "taken as it is by the screen: every face, every edge on it";
      EXPECT_EQ(geom::volume(p.shape), volume);
      EXPECT_TRUE(BRepCheck_Analyzer(p.shape).IsValid());
      const bool flat = p.fitment == SashFitment::None;
      EXPECT_NEAR(meshVolume(p.shape), volume, flat ? volume * 1e-6 : volume * 0.05);
      EXPECT_FALSE(geom::meshStraight(p.shape, 0.5, 0.5)) << "not twice";
    }
  }
}

TEST_F(SashModel1, AHoleIsLeftOpenAndAnotherSurfaceIsNotTaken) {
  const TopoDS_Shape box = BRepPrimAPI_MakeBox(gp_Pnt(10, 20, 30), 100, 80, 20).Shape();
  TopoDS_Shape plate = BRepAlgoAPI_Cut(box, BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(40, 60, 0), gp_Dir(0, 0, 1)), 15, 100).Shape()).Shape();
  plate = BRepAlgoAPI_Cut(plate, BRepPrimAPI_MakeBox(gp_Pnt(70, 40, 0), 20, 40, 100).Shape()).Shape();
  TopExp_Explorer solid(plate, TopAbs_SOLID);
  ASSERT_TRUE(solid.More());
  ASSERT_TRUE(geom::meshStraight(solid.Current(), 0.1, 0.2));
  EXPECT_TRUE(BRepTools::Triangulation(solid.Current(), 0.1));
  EXPECT_NEAR(meshVolume(solid.Current()), geom::volume(plate), geom::volume(plate) * 0.002);
  const TopoDS_Shape ball = BRepPrimAPI_MakeSphere(50).Shape();
  EXPECT_FALSE(geom::meshStraight(ball, 0.5, 0.5));
  TopLoc_Location at;
  EXPECT_TRUE(BRep_Tool::Triangulation(TopoDS::Face(TopExp_Explorer(ball, TopAbs_FACE).Current()), at).IsNull()) << "left for the general mesher";
}

// The catalogue's files are read side by side: the families stay in the order of the files' names.
TEST_F(SashModel1, TheCatalogueKeepsTheOrderOfItsFiles) {
  std::vector<std::filesystem::path> files;
  for (const auto& e : std::filesystem::directory_iterator(std::filesystem::u8path(sashCatalogFolder())))
    if (e.is_regular_file() && e.path().extension() == ".json") files.push_back(e.path());
  std::sort(files.begin(), files.end());
  std::vector<std::string> want, got;
  std::vector<std::size_t> wantProducts, gotProducts;
  for (const auto& f : files) {
    std::ifstream in(f, std::ios::binary);
    const json j = json::parse(in, nullptr, false);
    if (j.is_object() && j.contains("family")) want.push_back(j.at("family")), wantProducts.push_back(j.value("products", json::array()).size());
  }
  for (const auto& f : sashCatalog()) got.push_back(f.id), gotProducts.push_back(f.products.size());
  EXPECT_GT(want.size(), 50u);
  EXPECT_EQ(got, want);
  EXPECT_EQ(gotProducts, wantProducts);
}

TEST_F(SashModel1, TheRightLeafIsNearerToTheRoomAndTheStilesRunThrough) {
  const auto pieces = sashSolids(window(SashWay::Sliding));
  std::map<int, Box> leaves, panes;
  for (const SashPiece& p : *pieces) {
    if (p.fitment != SashFitment::None) continue;
    if (p.role == SashRole::Leaf) leaves[p.leaf].add(p.shape);
    if (p.role == SashRole::Glass) panes[p.leaf].add(p.shape);
  }
  ASSERT_EQ(leaves.size(), 2u);
  EXPECT_GT(leaves[1].x1, leaves[0].x1 + 500) << "the inner one is on the right as seen from the room";
  EXPECT_LT(leaves[1].y0, leaves[0].y0) << "and nearer to the room";
  EXPECT_LT(panes[1].y1, panes[0].y0) << "in another track";
  EXPECT_GT(leaves[0].x1, leaves[1].x0) << "they overlap where they meet";
  // 縦勝ち: a stile is as tall as its leaf, a rail shorter than the leaf is wide.
  for (const auto& [leaf, all] : leaves) {
    double tall = 0, wide = 0;
    for (const SashPiece& p : *pieces) {
      if (p.role != SashRole::Leaf || p.leaf != leaf || p.fitment != SashFitment::None || p.material == SashMaterial::Resin) continue;
      Box b;
      b.add(p.shape);
      tall = std::max(tall, b.z1 - b.z0), wide = std::max(wide, b.x1 - b.x0);
    }
    EXPECT_NEAR(tall, all.z1 - all.z0, 1.0);
    EXPECT_LT(wide, all.x1 - all.x0 - 20);
  }
}

TEST_F(SashModel1, FourLeavesMeetInTheMiddleNearerToTheRoom) {
  SashSolidsAsk ask = window(SashWay::Sliding, 2600, 2030);
  ask.panels = 4;
  std::map<int, Box> leaves;
  for (const SashPiece& p : *sashSolids(ask)) {
    EXPECT_TRUE(BRepCheck_Analyzer(p.shape).IsValid());
    EXPECT_GT(geom::volume(p.shape), 0);
    if (p.role == SashRole::Leaf && p.fitment == SashFitment::None) leaves[p.leaf].add(p.shape);
  }
  ASSERT_EQ(leaves.size(), 4u);
  EXPECT_NEAR(leaves[1].x1, 1299, 0.6);
  EXPECT_NEAR(leaves[2].x0, 1301, 0.6);
  EXPECT_LT(leaves[1].y0, leaves[0].y0);
  EXPECT_LT(leaves[2].y0, leaves[3].y0);
  EXPECT_NEAR(leaves[0].x0, 2600 - leaves[3].x1, 0.6);
}

TEST_F(SashModel1, TheSameAskSharesItsShapes) {
  const auto a = sashSolids(window(SashWay::Sliding)), b = sashSolids(window(SashWay::Sliding)), c = sashSolids(window(SashWay::Sliding, 1700));
  EXPECT_EQ(a.get(), b.get());
  EXPECT_NE(a.get(), c.get());
}

// The frame stands out before the wall; the product's outline is W x H about the opening cut to its inner size.
TEST_F(SashModel1, InAnOuterWallTheFrameStandsOut) {
  house(), product();
  const Box wall = [&] {
    Box b;
    b.add(m.document().worldShape(*m.document().find(south)));
    return b;
  }();
  Box frame;
  for (const auto& s : draw::fittingSolids(m.document()))
    if (s.host == south && s.part == "frame" && s.finish.empty()) frame.add(s.shape);
  EXPECT_LT(frame.y0, wall.y0 - 5);
  EXPECT_GT(frame.x1 - frame.x0, 1650);
}

// To be looked at, the wall's hole is as wide as the frame: the same faces in the same order; the model is not touched.
TEST_F(SashModel1, TheWallIsShownWithTheFramesOutlineCutOut) {
  house(), product();
  const std::string before = ok("list_openings", {{"host", south}}).dump(), areas = ok("opening_schedule").dump();
  const TopoDS_Shape wall = m.document().worldShape(*m.document().find(south));
  draw::FrameHoles holes;
  const auto shown = draw::fittingSolids(m.document(), nullptr, draw::FittingUse::Screen, &holes);
  ASSERT_EQ(holes.count(south), 1u);
  ASSERT_EQ(holes[south].size(), 1u);
  const draw::FrameHole h = holes[south].front();
  EXPECT_GT(h.side, 5);
  const TopoDS_Shape seen = draw::wallAsShown(wall, holes[south]);
  EXPECT_TRUE(BRepCheck_Analyzer(seen).IsValid());
  for (const auto what : {TopAbs_FACE, TopAbs_EDGE, TopAbs_VERTEX}) EXPECT_EQ(count(seen, what), count(wall, what));
  // Outside to the frame's outline, in the room to the 額縁's (between the two evenly).
  EXPECT_LT(h.roomSide, h.side);
  const auto area = [&](double side, double up) { return (h.w + 2 * side) * (h.h + up); };
  const double hole = h.w * h.h, out = h.head + h.below, in = h.roomHead + h.roomBelow;
  const double wide = (area(h.side, out) + 4 * area((h.side + h.roomSide) / 2, (out + in) / 2) + area(h.roomSide, in)) / 6;
  Box b;
  b.add(wall);
  EXPECT_NEAR(geom::volume(wall) - geom::volume(seen), (wide - hole) * (b.y1 - b.y0), 1.0);
  TopTools_IndexedMapOfShape was, now;
  TopExp::MapShapes(wall, TopAbs_FACE, was);
  TopExp::MapShapes(seen, TopAbs_FACE, now);
  for (int i = 1; i <= was.Extent(); ++i) {
    const auto p = geom::planarFaceNormal(TopoDS::Face(was(i))), q = geom::planarFaceNormal(TopoDS::Face(now(i)));
    ASSERT_TRUE(p && q);
    EXPECT_TRUE(p->IsEqual(*q, 0.3)) << i;
  }
  // The frame's own width is then its section's: nothing of it covers the wall. Without asking for the holes it does.
  double narrow = 0, covered = 0;
  for (const auto& s : shown)
    if (s.part == "frame") narrow += geom::volume(s.shape);
  for (const auto& s : draw::fittingSolids(m.document()))
    if (s.part == "frame") covered += geom::volume(s.shape);
  EXPECT_LT(narrow, covered);
  EXPECT_EQ(ok("list_openings", {{"host", south}}).dump(), before);
  EXPECT_EQ(ok("opening_schedule").dump(), areas);
}

// Something of the wall in the way: it is shown as it is.
TEST_F(SashModel1, AHoleWithNoRoomBesideItIsNotWidened) {
  house();
  const TopoDS_Shape wall = m.document().worldShape(*m.document().find(south));
  draw::FrameHole h;
  h.foot = gp_Pnt(4550, 0, 1400), h.along = gp_Vec(1, 0, 0), h.w = 1650, h.h = 1100, h.side = 20, h.head = 30, h.below = 40;
  EXPECT_FALSE(draw::widened(wall, h).IsNull());
  h.side = 5000;
  EXPECT_TRUE(draw::widened(wall, h).IsNull());
  h.side = 20, h.w = 1600;
  EXPECT_TRUE(draw::widened(wall, h).IsNull()) << "no such hole";
}

TEST_F(SashModel1, TheLeavesOfAPlanAreTheSame) {
  house();
  draw::SymbolOptions o;
  o.z = 1900;
  // From the room (north, looking south) right is west: the leaf on the west is the one nearer to the room.
  double west = 0, east = 0;
  int w = 0, e = 0;
  for (const TopoDS_Edge& edge : draw::openingSymbols(m.document(), o)) {
    Box b;
    b.add(edge);
    if (b.x1 - b.x0 < 600) continue;
    ((b.x0 + b.x1) / 2 < 4550 ? west : east) += (b.y0 + b.y1) / 2;
    ++((b.x0 + b.x1) / 2 < 4550 ? w : e);
  }
  ASSERT_TRUE(w && e);
  EXPECT_GT(west / w, east / e);
}

TEST_F(SashModel1, TheIfcHasTheSash) {
  house(), product();
  const auto text = ifcText(m, "s.ifc");
  ASSERT_TRUE(text) << text.error();
  EXPECT_NE(text->find("IFCWINDOW("), std::string::npos);
}
