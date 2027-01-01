// docs/lanes/codereview19.md: what came in after base517, looked at with another pair of eyes.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <BRepAlgoAPI_Common.hxx>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepAlgoAPI_Fuse.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepBuilderAPI_MakeSolid.hxx>
#include <BRepBuilderAPI_MakeVertex.hxx>
#include <BRepBuilderAPI_Sewing.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepClass3d_SolidClassifier.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <BRepLib.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <gp_Pln.hxx>

#include "../src/core/src/CheckMemo.h"
#include "../src/core/src/FlatSolid.h"
#include "ExampleHouse.h"
#include "sbr/ConstructionCheck.h"
#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionQuantity.h"
#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/JointDetails.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/StairWork.h"
#include "sbr/doc/WoodJointPlaces.h"
#include "sbr/doc/WoodJoints.h"
#include "sbr/geom/Measure.h"
#include "sbr/draw/Drawing.h"
#include "sbr/geom/Stair.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
// ---- shapes of flat faces, made at random ------------------------------------------------------------------------------------
TopoDS_Shape box(double x, double y, double z, double X, double Y, double Z) { return BRepPrimAPI_MakeBox(gp_Pnt(x, y, z), gp_Pnt(X, Y, Z)).Shape(); }
bool byOcct(const TopoDS_Shape& shape, const gp_Pnt& p, double tol) {  // as the check of the frame asks it (ConstructionCheck.cpp)
  for (TopExp_Explorer ex(shape, TopAbs_SOLID); ex.More(); ex.Next()) {
    BRepClass3d_SolidClassifier c(ex.Current(), p, tol);
    if (c.State() == TopAbs_IN || c.State() == TopAbs_ON) return true;
    BRepExtrema_DistShapeShape apart(BRepBuilderAPI_MakeVertex(p).Vertex(), ex.Current());
    if (apart.IsDone() && apart.Value() <= tol) return true;
  }
  return false;
}
// A timber, a board or a star-shaped prism; notches, mortises, holes, a hollow; a second piece that touches at an edge or a corner;
// turned, and up to 1 km (or 100 km) from the origin.
TopoDS_Shape oddSolid(std::mt19937& dice) {
  const auto real = [&](double a, double b) { return std::uniform_real_distribution<double>(a, b)(dice); };
  const auto whole = [&](int a, int b) { return std::uniform_int_distribution<int>(a, b)(dice); };
  const double x = whole(4, 40) * 10.0, y = whole(3, 20) * 10.0, z = whole(0, 3) == 0 ? real(0.6, 4.0) : whole(3, 20) * 10.0;
  TopoDS_Shape shape;
  if (whole(0, 3) == 0) {
    BRepBuilderAPI_MakePolygon ring;
    const int n = whole(5, 9);
    for (int k = 0; k < n; ++k) {
      const double a = 2 * M_PI * k / n, r = (k % 2 ? 0.35 : 1.0) * real(0.7, 1.0) * x;
      ring.Add(gp_Pnt(r * std::cos(a), r * std::sin(a), 0));
    }
    ring.Close();
    shape = BRepPrimAPI_MakePrism(BRepBuilderAPI_MakeFace(ring.Wire()).Face(), gp_Vec(real(-20, 20), real(-20, 20), z)).Shape();
  } else {
    shape = box(0, 0, 0, x, y, z);
  }
  for (int cuts = whole(0, 4); cuts > 0; --cuts) {
    TopoDS_Shape tool;
    const double w = x * real(0.1, 0.5), d = y * real(0.1, 0.6), at = real(0, x - w), by = real(0, y - d);
    switch (whole(0, 4)) {
      case 0: tool = box(at, by, -1, at + w, by + d, z + 1); break;                      // a hole through
      case 1: tool = box(at, -1, z * 0.5, at + w, y + 1, z + 1); break;                    // a notch
      case 2: tool = box(at, by, z * 0.4, at + w, by + d, z + 1); break;                   // a mortise
      case 3: tool = box(at, by, z * 0.3, at + w, by + d, z * 0.7); break;                 // a hollow inside
      default: {
        gp_Trsf t;
        t.SetRotation(gp_Ax1(gp_Pnt(at, by, z / 2), gp_Dir(real(-1, 1), real(-1, 1), real(0.1, 1))), real(0.1, 1.4));
        tool = BRepBuilderAPI_Transform(box(at, by, z * 0.5, at + w, by + d, z + 200), t, true).Shape();
      }
    }
    BRepAlgoAPI_Cut cut(shape, tool);
    if (cut.IsDone() && TopExp_Explorer(cut.Shape(), TopAbs_SOLID).More()) shape = cut.Shape();
  }
  if (whole(0, 4) == 0) {  // touching: along an edge, at a corner, or with a face
    const int how = whole(0, 2);
    BRepAlgoAPI_Fuse fuse(shape, box(x, how == 2 ? 0 : y, how == 1 ? z : 0, x + 60, y + 50, z + 70));
    if (fuse.IsDone()) shape = fuse.Shape();
  }
  gp_Trsf turn, move;
  if (whole(0, 1)) turn.SetRotation(gp_Ax1(gp_Pnt(0, 0, 0), gp_Dir(real(-1, 1), real(-1, 1), real(0.1, 1))), real(0, 6));
  if (whole(0, 4) == 0) {
    gp_Trsf mirror;
    mirror.SetMirror(gp_Ax2(gp_Pnt(10, 0, 0), gp_Dir(1, real(-1, 1), 0)));
    turn.PreMultiply(mirror);
  }
  const double far = whole(0, 3) == 0 ? 1e8 : whole(0, 1) ? 1e6 : 1e3;
  move.SetTranslation(gp_Vec(real(-far, far), real(-far, far), real(-5000, 5000)));
  turn.PreMultiply(move);
  return whole(0, 1) && !turn.IsNegative() ? shape.Moved(TopLoc_Location(turn)) : BRepBuilderAPI_Transform(shape, turn, true).Shape();
}
}  // namespace

// lane calcspeed1: whatever shape FlatSolids takes on, what it says is what OCCT says: near the faces, in their planes, on the edges'
// and the corners' lines, in the holes and the hollows.
TEST(CodeReview19, FlatSolidsSayWhatOcctSaysOfAnyShape) {
  const char* more = std::getenv("SBR_FLAT_SHAPES");
  const char* seed = std::getenv("SBR_FLAT_SEED");
  const int shapes = more ? std::atoi(more) : 80;
  std::mt19937 dice(seed ? std::atoi(seed) : 19);
  int taken = 0, asked = 0, sure = 0, in = 0, wrong = 0, occtFar = 0;
  for (int n = 0; n < shapes; ++n) {
    const TopoDS_Shape shape = oddSolid(dice);
    const auto flat = construction::FlatSolids::of(shape);
    if (!flat) continue;
    ++taken;
    std::vector<gp_Pnt> corners;
    for (TopExp_Explorer v(shape, TopAbs_VERTEX); v.More(); v.Next()) corners.push_back(BRep_Tool::Pnt(TopoDS::Vertex(v.Current())));
    const auto pick = [&] { return corners[std::uniform_int_distribution<std::size_t>(0, corners.size() - 1)(dice)]; };
    std::uniform_real_distribution<double> part(-0.4, 1.4), off(-40, 40), little(-1.5, 1.5);
    for (int k = 0; k < 40; ++k) {
      const gp_Pnt a = pick(), b = pick(), c = pick();
      gp_Pnt p = a.Translated(gp_Vec(a, b) * part(dice));             // on a line through two corners
      if (k % 4 > 0) p.Translate(gp_Vec(a, c) * part(dice));           // in a plane through three
      if (k % 4 == 2) p.Translate(gp_Vec(off(dice), off(dice), off(dice)));
      if (k % 4 == 3) p.Translate(gp_Vec(little(dice), little(dice), little(dice)));
      for (const double tol : {0.5, 1.0, 84.85}) {
        ++asked;
        const auto said = flat->within(p, tol);
        if (!said) continue;
        ++sure;
        const bool really = byOcct(shape, p, tol);
        in += really;
        if (*said == really) continue;
        // Far from the origin OCCT's classifier says "in" of a point its own distance puts 10 mm outside (82 km out): asked at the origin.
        gp_Trsf home;
        home.SetTranslation(gp_Vec(a, gp_Pnt(0, 0, 0)));
        if (byOcct(BRepBuilderAPI_Transform(shape, home, true).Shape(), p.Transformed(home), tol) == *said) {
          ++occtFar;
          continue;
        }
        if (++wrong > 12) continue;
        BRepExtrema_DistShapeShape apart(BRepBuilderAPI_MakeVertex(p).Vertex(), shape);
        ADD_FAILURE() << "shape " << n << " tol " << tol << " said " << *said << " OCCT " << really << " skin " << flat->toSkin(p) << " distance " << apart.Value() << " inner " << apart.InnerSolution() << " at " << p.X() << "," << p.Y() << "," << p.Z();
      }
    }
  }
  std::cout << "taken " << taken << " of " << shapes << ", sure " << sure << " of " << asked << ", in " << in << ", wrong " << wrong << ", OCCT wrong far out " << occtFar << "\n";
  EXPECT_EQ(wrong, 0);
  EXPECT_GT(taken, shapes / 2);
}

// A face whose corners are off its plane by less than FlatSolids allows (read from another program's file), and a point in that plane
// beside it, between the arms of a U: outside.
TEST(CodeReview19, FlatSolidsAPointInThePlaneOfARoughFaceIsOutside) {
  const double xs[8] = {0, 300, 300, 200, 200, 100, 100, 0}, ys[8] = {0, 0, 300, 300, 100, 100, 300, 300};
  std::mt19937 dice(3);
  std::uniform_real_distribution<double> rough(-8e-5, 8e-5), off(-8e-5, 8e-5), inX(110, 190), inY(110, 290);
  int asked = 0, wrong = 0;
  for (int n = 0; n < 40; ++n) {
    gp_Pnt low[8], high[8];
    for (int i = 0; i < 8; ++i) low[i] = gp_Pnt(xs[i], ys[i], 0), high[i] = gp_Pnt(xs[i], ys[i], 200 + (i ? rough(dice) : 0));
    BRepBuilderAPI_Sewing sew(1e-5);
    BRepBuilderAPI_MakePolygon bottom, top;
    for (int i = 7; i >= 0; --i) bottom.Add(low[i]);
    for (const gp_Pnt& p : high) top.Add(p);
    bottom.Close(), top.Close();
    sew.Add(BRepBuilderAPI_MakeFace(gp_Pln(gp_Pnt(0, 0, 0), gp_Dir(0, 0, -1)), bottom.Wire()).Face());
    sew.Add(BRepBuilderAPI_MakeFace(gp_Pln(gp_Pnt(0, 0, 200), gp_Dir(0, 0, 1)), top.Wire()).Face());
    for (int i = 0; i < 8; ++i) {
      const int j = (i + 1) % 8;
      sew.Add(BRepBuilderAPI_MakeFace(BRepBuilderAPI_MakePolygon(low[i], low[j], high[j], high[i], true).Wire(), true).Face());
    }
    sew.Perform();
    TopExp_Explorer shell(sew.SewedShape(), TopAbs_SHELL);
    ASSERT_TRUE(shell.More());
    TopoDS_Solid solid = BRepBuilderAPI_MakeSolid(TopoDS::Shell(shell.Current())).Solid();
    BRepLib::OrientClosedSolid(solid);
    const auto flat = construction::FlatSolids::of(solid);
    if (!flat) continue;
    for (int k = 0; k < 200; ++k) {
      const auto said = flat->within(gp_Pnt(inX(dice), inY(dice), 200 + off(dice)), 1.0);
      ++asked;
      wrong += said && *said;
    }
  }
  std::cout << "asked " << asked << ", said to be inside " << wrong << "\n";
  EXPECT_GT(asked, 0);
  EXPECT_EQ(wrong, 0);
}

// The same for "these two are clear of each other": said, the distance is over the gap and they share no volume.
TEST(CodeReview19, FlatSolidsClearOfEachOtherAreClearForOcct) {
  const char* more = std::getenv("SBR_FLAT_SHAPES");
  const char* seed = std::getenv("SBR_FLAT_SEED");
  const int pairs = more ? std::atoi(more) : 150;
  std::mt19937 dice(seed ? std::atoi(seed) + 7 : 7);
  std::uniform_real_distribution<double> off(-260, 260);
  int said = 0;
  for (int n = 0; n < pairs; ++n) {
    const TopoDS_Shape a = oddSolid(dice);
    TopoDS_Shape b = oddSolid(dice);
    const auto middle = [](const TopoDS_Shape& s) {
      TopExp_Explorer v(s, TopAbs_VERTEX);
      return BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
    };
    gp_Trsf t;
    t.SetTranslation(gp_Vec(middle(b), middle(a)) + gp_Vec(off(dice), off(dice), n % 3 ? off(dice) : 0));
    b = b.Moved(TopLoc_Location(t));
    const auto fa = construction::FlatSolids::of(a), fb = construction::FlatSolids::of(b);
    if (!fa || !fb) continue;
    BRepExtrema_DistShapeShape apart(a, b);
    ASSERT_TRUE(apart.IsDone());
    for (const double gap : {0.0, 1.0, 30.0})
      if (fa->clearOf(*fb, gap)) {
        ++said;
        EXPECT_GT(apart.Value(), gap - 1e-6) << "pair " << n << " gap " << gap;
      }
  }
  std::cout << "said clear " << said << " times of " << pairs * 3 << "\n";
  EXPECT_GT(said, pairs / 10);
}

// ---- the houses -------------------------------------------------------------------------------------------------------------
namespace {
constexpr double M = 910;
std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
struct House {
  Modeler m;
  api::CommandApi api{m};
  std::vector<json> answers;
  std::string failed;
  json last;
  json run(const std::string& command, const json& args = json::object()) { return last = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  void outer(const char* how) {
    json args = {{"outer_beams", how}};
    const json preview = ok("align_outer_beams", args);
    args["preview"] = false, args["expected_revision"] = preview.value("revision", m.history().revision());
    ok("align_outer_beams", args);
  }
  double level(const std::string& suffix) {
    for (const auto& l : m.document().settings().levels)
      if (l.name.size() >= suffix.size() && l.name.compare(l.name.size() - suffix.size(), suffix.size(), suffix) == 0) return l.elevation;
    ADD_FAILURE() << "no level " << suffix;
    return 0;
  }
  const Object* only(const std::string& kind) const {
    for (const auto& o : m.document().objects())
      if (attr(o, "kind") == kind) return &o;
    return nullptr;
  }
  // mm3 of the outline's timbers inside the stair
  double intoStair() const {
    double v = 0;
    const Object* thing = only("stair");
    if (!thing) return -1;
    const TopoDS_Shape a = m.document().worldShape(*thing);
    for (const auto& o : m.document().objects()) {
      const std::string k = attr(o, "kind");
      if ((k != "rim_beam" && k != "eave_beam" && k != "through_column" && k != "sill") || o.shape.IsNull()) continue;
      BRepAlgoAPI_Common c(a, m.document().worldShape(o));
      if (c.IsDone() && !c.Shape().IsNull()) v += std::abs(geom::volume(c.Shape()));
    }
    return v;
  }
  json stair() { return ok("stair_info", {{"id", only("stair")->id}}); }
};
}  // namespace

// lane outerface2: a stair in a part of the house one bay wide, an outer wall on each side: cut on both, its clear width is less by both.
TEST(CodeReview19, AStairCutOnBothSidesLosesBothFromItsWidth) {
  House h;
  h.ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 1}}}, {"preview", false}, {"expected_revision", h.m.history().revision()}});
  const double fl1 = h.level("1FL"), fl2 = h.level("2FL");
  h.ok("create_stair", {{"path", {{1000, M / 2}, {4600, M / 2}}}, {"base", fl1}, {"rise", fl2 - fl1}, {"width", 786}});
  EXPECT_LT(h.intoStair(), 1);
  h.outer("column_face");
  EXPECT_LT(h.intoStair(), 1);
  // What is really left between the faces.
  double lo = -1e300, hi = 1e300;
  for (const auto& o : h.m.document().objects()) {
    if (!o.attributes.count("member_anchor_side") || attr(o, "kind") == "sill") continue;
    const Bnd_Box b = h.m.document().worldBounds(o);
    if (b.CornerMax().X() - b.CornerMin().X() < 500 || b.CornerMin().X() > 4000) continue;
    (b.CornerMax().Y() < M / 2 ? lo : hi) = b.CornerMax().Y() < M / 2 ? std::max(lo, b.CornerMax().Y()) : std::min(hi, b.CornerMin().Y());
  }
  const double left = std::min(hi, M / 2 + 393) - std::max(lo, M / 2 - 393);
  EXPECT_NEAR(h.stair().at("clear_width").get<double>(), left, 0.15);
}

// The same stair in a group of the person's own: moved with it, it is made whole or cut again where it stands.
TEST(CodeReview19, AStairMovedWithItsGroupIsCutWhereItStands) {
  House h;
  h.ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}}}, {"preview", false}, {"expected_revision", h.m.history().revision()}});
  const double fl1 = h.level("1FL"), fl2 = h.level("2FL"), y = 62 + 390;
  const std::string id = h.ok("create_stair", {{"path", {{1000, y}, {4600, y}}}, {"base", fl1}, {"rise", fl2 - fl1}, {"width", 780}}).at("id");
  h.outer("column_face");
  const double cut = h.stair().at("clear_width");
  EXPECT_LT(cut, 775);
  const auto group = h.m.group({id});
  ASSERT_TRUE(group) << group.error();
  h.ok("move", {{"ids", {*group}}, {"vector", {0, 100, 0}}});
  EXPECT_NEAR(h.stair().at("clear_width").get<double>(), 780, 0.01);
  h.ok("move", {{"ids", {*group}}, {"vector", {0, -100, 0}}});
  EXPECT_NEAR(h.stair().at("clear_width").get<double>(), cut, 0.01);
  EXPECT_LT(h.intoStair(), 1);
}

// The width written on the sheets of a stair so cut: the plan's note, the part detail's table and notes, the check.
TEST(CodeReview19, TheStairsWidthIsTheSameOnEverySheet) {
  House h;
  h.ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}}}, {"preview", false}, {"expected_revision", h.m.history().revision()}});
  const double fl1 = h.level("1FL"), fl2 = h.level("2FL"), y = 62 + 376;
  h.ok("create_wall", {{"points", {{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}}}, {"type", "exterior_siding"}, {"height", fl2 - fl1}, {"base", fl1}});
  h.ok("create_stair", {{"path", {{1000, y}, {4600, y}}}, {"base", fl1}, {"rise", fl2 - fl1}, {"width", 752}, {"handrail", "right"}});
  h.outer("column_face");
  const double clear = h.stair().at("clear_width");
  EXPECT_LT(clear, 750);
  std::string notes;
  for (const auto& n : planSheetNotes(h.m.document(), fl1)) notes += n + "\n";
  EXPECT_TRUE(has(notes, "有効幅 746.5 mm")) << notes;
  for (const auto& p : partialDetails(h.m.document())) {
    if (!has(p.name, "階段")) continue;
    std::string all = p.name + "\n";
    for (const auto& r : p.table.rows) {
      for (const auto& c : r) all += c + "|";
      all += "\n";
    }
    for (const auto& n : p.view.calculationNotes) all += n + "\n";
    for (const auto& i : p.view.items)
      if (i.kind == draw::Item::Kind::Text && has(i.text, "幅")) all += i.text + "\n";
    for (const auto& d : p.view.dimensions)
      if (has(d.text, "幅")) all += d.text + "\n";
    if (has(all, "階段の幅 752") || has(all, "　幅 752")) EXPECT_TRUE(has(all, "746.5")) << all;
  }
}

// 749.5 is under the law's 750: never written as 750 (the check said NG beside 「有効幅 750 mm」).
TEST(CodeReview19, AWidthJustUnderTheLawsIsNotRoundedUpToIt) {
  House h;
  h.ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}}}, {"preview", false}, {"expected_revision", h.m.history().revision()}});
  const double fl1 = h.level("1FL"), fl2 = h.level("2FL"), y = 62 + 377.5;
  h.ok("create_stair", {{"path", {{1000, y}, {4600, y}}}, {"base", fl1}, {"rise", fl2 - fl1}, {"width", 755}});
  h.outer("column_face");
  const json info = h.stair();
  EXPECT_NEAR(info.at("clear_width").get<double>(), 749.5, 0.01);
  EXPECT_FALSE(has(info.dump(), "幅が 750 mm")) << info.dump();
  std::string notes;
  for (const auto& n : planSheetNotes(h.m.document(), fl1)) notes += n + "\n";
  EXPECT_TRUE(has(notes, "有効幅 749.5 mm")) << notes;
  EXPECT_FALSE(has(notes, "有効幅 750 mm")) << notes;
}

// lane stairrail1: a side board outside the width on the left alone, balusters on both sides: those on the right stand on the treads, and
// the part details do not say they are let into the board.
TEST(CodeReview19, TheBalustersOfTheSideWithoutABoardAreOnTheTreads) {
  for (const char* board : {"left", "right"}) {
    SCOPED_TRACE(board);
    House h;
    h.ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
    h.ok("create_wall", {{"points", {{3000, -500}, {3000, 4000}}}, {"thickness", 130}, {"height", 5400}});
    h.ok("create_stair", {{"path", {{400, 0}, {400, 2940}}}, {"width", 780}, {"rise", 2900}, {"risers", 15}, {"style", "boards"}, {"stringer", board}, {"handrail", "both"}, {"balusters", "both"}});
    const auto made = geom::makeStair(h.m.stairInfo(h.only("stair")->id)->spec);
    ASSERT_TRUE(made);
    std::map<bool, std::string> on;
    for (const auto& p : made->posts)
      if (p.kind == "baluster") on[p.left] = p.on;
    EXPECT_NE(on[true], on[false]);
    // a and b are drawn of the rail on the left.
    std::string words;
    for (const auto& p : partialDetails(h.m.document()))
      if (has(p.name, "階段"))
        for (const auto& i : p.view.items)
          if (i.kind == draw::Item::Kind::Text && has(i.text, "ほぞ差し")) words += i.text + "\n";
    EXPECT_FALSE(words.empty());
    for (const auto& p : partialDetails(h.m.document())) {
      if (!has(p.name, "階段") || has(p.name, "側板")) continue;  // a and b alone
      std::string own;
      for (const auto& i : p.view.items)
        if (i.kind == draw::Item::Kind::Text && has(i.text, "ほぞ差し")) own += i.text + "\n";
      EXPECT_EQ(has(own, "側板へ"), on[true] == "board") << own;
      EXPECT_EQ(has(own, "踏板へ"), on[true] == "tread") << own;
    }
  }
}

// lane jointsize1: the building's kind is changed after a place was given a size of its own: a size that kind has not is not told of it.
TEST(CodeReview19, AnotherKindOfTheBuildingsDoesNotKeepAPlacesSizes) {
  House h;
  h.ok("generate_frame", {{"inputs", {{"x_bays", 12}, {"y_bays", 6}, {"storeys", 2}}}, {"preview", false}, {"expected_revision", h.m.history().revision()}});
  h.ok("set_wood_joints", {{"values", {{"beam_splice_kind", "腰掛け鎌継ぎ"}, {"beam_splice_neck", 61}}}, {"sources", {{"beam_splice", "架空の加工図"}}}});
  std::string joint;
  for (const auto& p : woodJointPlaces(h.m.document()))
    if (p.group == "beam_splice" && joint.empty()) joint = p.joint;
  ASSERT_FALSE(joint.empty());
  h.ok("set_wood_joint_places", {{"ids", {joint}}, {"values", {{"beam_splice_neck", 75}}}, {"source", "架空の加工図 2"}});
  h.ok("set_wood_joints", {{"values", {{"beam_splice_kind", "腰掛け蟻継ぎ"}, {"beam_splice_neck", ""}, {"beam_splice_tail", 40}}}, {"sources", {{"beam_splice", "架空の加工図 3"}}}});
  for (const auto& p : woodJointPlaces(h.m.document())) {
    if (p.joint != joint) {
      if (p.group == "beam_splice") EXPECT_EQ(p.kind.conflict, "");
      continue;
    }
    EXPECT_TRUE(has(p.kind.conflict, "75")) << p.kind.conflict;  // told to the person, not dropped without a word
    EXPECT_TRUE(has(p.kind.words, "蟻"));
    EXPECT_FALSE(has(p.words(), "75")) << p.words();
  }
}

// Every sill's splice given another kind than the building's, one by one: the figure is of that kind and of its sizes alone, as the table.
TEST(CodeReview19, TheSillsFigureHasNoSizeOfTheBuildingsOtherKind) {
  House h;
  h.ok("generate_frame", {{"inputs", {{"x_bays", 12}, {"y_bays", 6}, {"storeys", 2}}}, {"preview", false}, {"expected_revision", h.m.history().revision()}});
  h.ok("set_wood_joints", {{"values", {{"sill_splice_kind", "腰掛け鎌継ぎ"}, {"sill_splice_neck", 51}, {"sill_splice_head", 52}, {"sill_splice_seat", 17}, {"sill_splice_depth", "70"}}}, {"sources", {{"sill_splice", "架空の加工図"}}}});
  json ids = json::array();
  for (const auto& p : woodJointPlaces(h.m.document()))
    if (p.group == "sill_splice") ids.push_back(p.joint);
  ASSERT_FALSE(ids.empty());
  h.ok("set_wood_joint_places", {{"ids", ids}, {"values", {{"sill_splice_kind", "蟻継ぎ"}, {"sill_splice_tail", 43}}}, {"source", "架空の加工図 2"}});
  std::string figure, table;
  for (const draw::View& v : jointDetailViews(h.m.document())) {
    std::string all;
    for (const auto& i : v.items)
      if (i.kind == draw::Item::Kind::Text) all += i.text + "\n";
    for (const auto& n : v.calculationNotes) all += n + "\n";
    for (const auto& d : v.dimensions) all += "[" + d.text + "]\n";
    std::stringstream in(all);
    std::string line;
    while (std::getline(in, line))
      if (has(line, "土台の継手") || has(line, "蟻") || has(line, "鎌") || has(line, "腰掛け")) figure += line + "\n";
  }
  draw::Table t = structuralSpecTable(h.m.document());
  addWoodJointRows(h.m.document(), t);
  for (const auto& r : t.rows)
    if (has(r[0], "土台の継手")) table += r[1] + "|" + r[3] + "\n";
  EXPECT_TRUE(has(table, "43"));
  EXPECT_FALSE(has(table, "17")) << table;
  EXPECT_FALSE(has(figure, "17")) << figure;
  EXPECT_FALSE(has(figure, "深さ 70")) << figure;
}

// ---- kept results -----------------------------------------------------------------------------------------------------------
namespace {
std::vector<std::string> allAnswers(const Document& d) {
  std::vector<std::string> out;
  for (int stage = 1; stage <= 12; ++stage)
    for (const PermitCheck& c : permitChecks(d, stage)) {
      std::string row = std::to_string(stage) + "|" + c.item + "|" + c.state + "|" + c.details + "|" + (c.attention ? "!" : "");
      for (const auto& t : c.targets) row += "|" + t;
      out.push_back(row);
    }
  const std::function<void(json&)> timeless = [&](json& j) {
    if (j.is_object()) j.erase("elapsed_ms");
    if (j.is_structured())
      for (auto& part : j) timeless(part);
  };
  for (const auto& r : {construction::checkFrame(d, "{}"), construction::checkWallQuantity(d), construction::columnNValues(d), construction::foundationSupports(d, "{}")}) {
    json said = json::parse(r ? *r : r.error(), nullptr, false);
    timeless(said);
    out.push_back(said.is_discarded() ? (r ? *r : r.error()) : said.dump());
  }
  std::vector<std::string> fits;
  for (const SiteFit& f : siteFits(d)) fits.push_back("fit|" + f.kind + "|" + f.text + "|" + std::to_string(f.storey));
  out.insert(out.end(), fits.begin(), fits.end());
  return out;
}
void sameAnswers(const Modeler& m, const std::string& when) {
  const Document fresh(m.document());
  const auto kept = allAnswers(m.document()), anew = allAnswers(fresh);
  ASSERT_EQ(kept.size(), anew.size()) << when;
  for (std::size_t i = 0; i < kept.size(); ++i) {
    const auto part = std::mismatch(kept[i].begin(), kept[i].end(), anew[i].begin(), anew[i].end());
    const std::size_t from = static_cast<std::size_t>(std::max<std::ptrdiff_t>(0, part.first - kept[i].begin() - 150));
    EXPECT_TRUE(kept[i] == anew[i]) << when << " " << i << "\nkept: " << kept[i].substr(from, 300) << "\nanew: " << anew[i].substr(std::min(from, anew[i].size()), 300);
  }
}
}  // namespace

// lanes calcspeed1, blankwalk2: every kind of device there is, put inside and outside, turned into a group, undone and done again; then
// another file opened and this one again. Whatever is kept is what is worked out anew.
TEST(CodeReview19, NoAnswerIsLeftOverFromBeforeADevice) {
  const char* name = std::getenv("SBR_HOUSE");
  Modeler m;
  test::exampleHouse(m, name ? name : "f");
  (void)allAnswers(m.document());
  const auto rooms = Modeler::roomsIn(m.document());
  ASSERT_FALSE(rooms.empty());
  std::vector<ObjectId> put;
  std::size_t at = 0;
  for (const auto& [kind, label] : Modeler::deviceKinds()) {
    const gp_Pnt p = rooms[at++ % rooms.size()].at;
    const bool flows = kind == "exhaust_fan" || kind == "range_hood" || kind == "supply_vent" || kind == "undercut";
    const auto id = m.placeDevice(kind, at % 5 == 0 ? gp_Pnt(-3000, -3000, 100) : gp_Pnt(p.X() + 300, p.Y(), p.Z() + 2000), flows ? std::optional<gp_Dir>(gp_Dir(1, 0, 0)) : std::nullopt, kind == "cooking_appliance" ? "ガスこんろ 都市ガス 10.78kW" : "");
    ASSERT_TRUE(id) << kind << " " << id.error();
    put.push_back(*id);
  }
  sameAnswers(m, "put");
  const auto group = m.group({put[0], put[1]});
  ASSERT_TRUE(group) << group.error();
  sameAnswers(m, "grouped");
  ASSERT_TRUE(m.move({*group}, gp_Vec(900, 0, 0)));
  sameAnswers(m, "moved in their group");
  m.undo();
  m.undo();
  ASSERT_TRUE(m.remove({put.begin(), put.begin() + 5}));
  sameAnswers(m, "five taken away");
  m.undo();
  sameAnswers(m, "undone");
  m.redo();
  sameAnswers(m, "done again");
  test::exampleHouse(m, "g");
  sameAnswers(m, "another file");
  test::exampleHouse(m, name ? name : "f");
  sameAnswers(m, "this file again");
}

// lane calcspeed1: after edits of every sort (moved, turned, taken away, undone, done again), the checks with what they remember
// are the checks worked out in full.
TEST(CodeReview19, TheRememberedAnswersAreTheFullOnesAfterAnyEdit) {
  const char* name = std::getenv("SBR_HOUSE");
  const char* seed = std::getenv("SBR_EDIT_SEED");
  const char* more = std::getenv("SBR_EDITS");
  Modeler m;
  test::exampleHouse(m, name ? name : "f");
  const auto answers = [](const Document& d) {
    std::vector<std::string> out;
    for (const auto& r : {construction::checkFrame(d, "{}"), construction::foundationSupports(d, "{}"), construction::takeOff(d, "{}"), construction::checkWallQuantity(d)}) {
      json said = json::parse(r ? *r : r.error(), nullptr, false);
      const std::function<void(json&)> timeless = [&](json& j) {
        if (j.is_object()) j.erase("elapsed_ms");
        if (j.is_structured())
          for (auto& part : j) timeless(part);
      };
      timeless(said);
      out.push_back(said.is_discarded() ? (r ? *r : r.error()) : said.dump());
    }
    return out;
  };
  std::vector<ObjectId> timbers;
  for (const auto& o : m.document().objects())
    if (!o.shape.IsNull() && (attr(o, "frame_key").size() || attr(o, "kind") == "footing" || attr(o, "kind") == "foundation_stem")) timbers.push_back(o.id);
  ASSERT_FALSE(timbers.empty());
  (void)answers(m.document());
  std::mt19937 dice(seed ? std::atoi(seed) : 19);
  const auto real = [&](double a, double b) { return std::uniform_real_distribution<double>(a, b)(dice); };
  const int edits = more ? std::atoi(more) : 2;
  for (int n = 0; n < edits; ++n) {
    std::string what;
    for (int k = 0; k < 6; ++k) {
      const ObjectId id = timbers[std::uniform_int_distribution<std::size_t>(0, timbers.size() - 1)(dice)];
      const Object* o = m.document().find(id);
      if (!o) continue;
      const int how = std::uniform_int_distribution<int>(0, 4)(dice);
      const gp_Pnt at = m.document().worldBounds(*o).CornerMin();
      what += std::to_string(how);
      if (how == 0) (void)m.move({id}, gp_Vec(real(-40, 40), real(-40, 40), real(-15, 15)));
      else if (how == 1) (void)m.rotate({id}, gp_Ax1(at, gp_Dir(0, 0, 1)), real(-0.3, 0.3));
      else if (how == 2) (void)m.remove({id});
      else if (how == 3) m.undo();
      else m.undo(), m.redo();
    }
    const auto kept = answers(m.document());
    construction::checkmemo::setEnabled(false);
    const auto full = answers(Document(m.document()));
    construction::checkmemo::setEnabled(true);
    for (std::size_t i = 0; i < kept.size(); ++i) {
      const auto part = std::mismatch(kept[i].begin(), kept[i].end(), full[i].begin(), full[i].end());
      const std::size_t from = static_cast<std::size_t>(std::max<std::ptrdiff_t>(0, part.first - kept[i].begin() - 150));
      EXPECT_TRUE(kept[i] == full[i]) << "edits " << n << " (" << what << ") " << i << "\nkept: " << kept[i].substr(from, 300) << "\nfull: " << full[i].substr(std::min(from, full[i].size()), 300);
    }
  }
}

// lane stairrail1: a stair and its mirror image have the same widths, posts and checks (left for right), straight, with a landing, with
// winders and turned back; and its note says the check's width.
TEST(CodeReview19, AMirroredStairHasTheSameWidthsAndPosts) {
  const std::vector<std::vector<gp_Pnt>> paths = {{gp_Pnt(0, 0, 0), gp_Pnt(3300, 0, 0)},
                                                  {gp_Pnt(0, 0, 0), gp_Pnt(2200, 0, 0), gp_Pnt(2200, 1900, 0)},
                                                  {gp_Pnt(0, 0, 0), gp_Pnt(2200, 0, 0), gp_Pnt(2200, 910, 0), gp_Pnt(0, 910, 0)}};
  const auto other = [](const std::string& s) { return s == "left" ? std::string("right") : s == "right" ? std::string("left") : s; };
  int made = 0;
  for (std::size_t p = 0; p < paths.size(); ++p)
    for (const int turns : {1, 2, 3})
      for (const char* style : {"block", "boards"})
        for (const char* inside : {"none", "left", "both"})
          for (const char* posts : {"none", "left", "right", "both"}) {
            if (p == 0 && turns > 1) continue;
            if (!std::getenv("SBR_ALL_STAIRS") && (std::string(style) == "block" || (std::string(inside) == "both") != (std::string(posts) != "right"))) continue;
            geom::StairSpec s;
            s.path = paths[p], s.rise = 2900, s.width = 800, s.risers = 15, s.turns = {turns}, s.style = style;
            s.stringerInside = inside, s.stringer = inside;
            s.balusters = posts, s.handrail = std::string(posts) == "none" ? "right" : posts;
            geom::StairSpec t = s;
            for (gp_Pnt& q : t.path) q.SetY(-q.Y());
            t.stringerInside = other(s.stringerInside), t.stringer = other(s.stringer), t.balusters = other(s.balusters), t.handrail = other(s.handrail);
            const auto a = geom::makeStair(s), b = geom::makeStair(t);
            const std::string what = std::to_string(p) + "/" + std::to_string(turns) + "/" + style + "/" + inside + "/" + posts;
            ASSERT_EQ(static_cast<bool>(a), static_cast<bool>(b)) << what << " " << a.error() << " | " << b.error();
            if (!a) {
              std::cout << what << ": " << a.error() << "\n";
              continue;
            }
            ++made;
            EXPECT_NEAR(a->clearWidth, b->clearWidth, 1e-6) << what;
            EXPECT_EQ(a->posts.size(), b->posts.size()) << what;
            EXPECT_NEAR(geom::volume(a->solid), geom::volume(b->solid), 1.0) << what;
            for (const auto& c : a->checks)
              if (c.item == "width") EXPECT_EQ(c.value, a->clearWidth) << what;
            if (a->clearWidth < 799.9) EXPECT_TRUE(has(stairWorkNote("", s), "有効な幅 " + stairTenth(a->clearWidth))) << stairWorkNote("", s);
            // Each baluster stands in its tread's height range and under the rail, none outside the stair's box.
            for (const auto& q : a->posts) {
              EXPECT_GT(q.top, q.at.Z() + 300) << what << " " << q.kind;
              EXPECT_LT(q.top, s.rise + 1300) << what;
            }
          }
  std::cout << "made " << made << "\n";
  EXPECT_GT(made, 15);
}
