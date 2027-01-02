// Lane frame238b (docs/lanes/frame238b.md): what frame238 left.
// 1. COM-01 looks at every pair whose boxes overlap, with no cap by default: the pairs are found by a sweep, those apart
//    by their oriented boxes skip the solid test, and two convex members' shared solid is clipped instead of a general
//    Boolean (the same volume and vertices). An optional pair_budget leaves pairs unlooked at: they are not evaluated,
//    counted by role pair — never dropped silently.
// 2. A brace beside a column that rises past its storey (a 登り梁's 棟持ち柱) with no 横架材 at the storey's height ends
//    under the 横架材 that heads the column (例題N's BRC-01); the 母屋・棟木 are 横架材 for BRC-01.
// 3. The two exclusions that were outside checks.json clash_allowances (an end joint within 1.5 sections, a rafter's
//    seat) are rows of the table: a role pair not in it is a clash.
#include <gtest/gtest.h>

#include <BRepAlgoAPI_Common.hxx>
#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepGProp.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <TopTools_ListOfShape.hxx>
#include <gp_Ax1.hxx>
#include <gp_Trsf.hxx>

#include <cmath>
#include <nlohmann/json.hpp>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "sbr/ConstructionCheck.h"
#include "sbr/ConstructionGuide.h"
#include "sbr/ConstructionWall.h"
#include "sbr/ConvexOverlap.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct Frame238b : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string frameId;
  json check(json options = {{"rules", {"COM-01"}}}) {
    const auto result = construction::checkFrame(m.document(), options.dump());
    EXPECT_TRUE(result) << result.error();
    return result ? json::parse(*result) : json::object();
  }
  ObjectId member(gp_Pnt a, gp_Pnt b, const std::string& role, double width = 105, double depth = 105,
                  gp_Dir up = gp_Dir(0, 0, 1)) {
    Modeler::MemberSpec spec;
    spec.start = a;
    spec.end = b;
    spec.section.width = width;
    spec.section.depth = depth;
    spec.up = up;
    spec.role = role;
    spec.materialClass = "timber";
    const auto result = m.createMember(spec);
    EXPECT_TRUE(result) << result.error();
    return result ? *result : "";
  }
  json call(const std::string& command, json args) {
    const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json::object());
  }
  json frame(json inputs = json::object()) {
    json args = {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}};
    if (!frameId.empty()) args["replace"] = frameId;
    const json r = call("generate_frame", args);
    frameId = r.value("frame", frameId);
    return r;
  }
  static json summary(const json& report) {
    for (const auto& r : report.at("results"))
      if (r.at("rule") == "COM-01" && r.at("targets").empty()) return r;
    ADD_FAILURE() << "no COM-01 summary";
    return json::object();
  }
  static int count(const json& report, const std::string& rule, const std::string& status, const std::string& reason = "") {
    int n = 0;
    for (const auto& r : report.at("results"))
      if (r.at("rule") == rule && r.at("status") == status && !r.at("targets").empty() &&
          (reason.empty() || r.at("reason_code") == reason))
        ++n;
    return n;
  }
  const Object* byKey(const std::string& key) const {
    for (const auto& o : m.document().objects())
      if (o.attributes.count("frame_key") && o.attributes.at("frame_key") == key && !o.attributes.count("display_only")) return &o;
    return nullptr;
  }
};

// Two sets of beams crossing at mid-span (their ends far from the others): 2,500 clashes, more than the 2,000 pairs the check used to stop at.
void crossingBeams(Frame238b& t, int n) {
  for (int i = 0; i < n; ++i) t.member({-1000, i * 300.0, 0}, {n * 300.0 + 1000, i * 300.0, 0}, "beam");
  for (int i = 0; i < n; ++i) t.member({i * 300.0 + 150, -1000, 0}, {i * 300.0 + 150, n * 300.0 + 1000, 0}, "beam");
}
}  // namespace

// Every pair is looked at with no cap (by default), and the report says so.
TEST_F(Frame238b, EveryPairIsLookedAtWithoutACap) {
  crossingBeams(*this, 50);
  const auto report = check();
  const auto s = summary(report);
  EXPECT_TRUE(report.at("complete").get<bool>());
  EXPECT_EQ(s.at("status"), "fail");
  EXPECT_EQ(s.at("measured").at("candidate_pairs").get<int>(), 2500);
  EXPECT_EQ(s.at("measured").at("collisions").get<int>(), 2500);
  EXPECT_EQ(s.at("measured").at("unchecked_pairs").get<int>(), 0);
  EXPECT_EQ(count(report, "COM-01", "fail", "solid_intersection"), 2500);
  EXPECT_TRUE(s.at("required").at("pair_budget").is_null());
  EXPECT_NE(s.at("message").get<std::string>().find("2500 組を全部見ました"), std::string::npos) << s.at("message");
}

// A cap given (pair_budget) leaves pairs unlooked at: told as not evaluated with their count by role pair, never a pass.
TEST_F(Frame238b, PairsPastABudgetAreToldNotDropped) {
  crossingBeams(*this, 20);
  const auto report = check({{"rules", {"COM-01"}}, {"pair_budget", 100}});
  const auto s = summary(report);
  EXPECT_FALSE(report.at("complete").get<bool>());
  EXPECT_EQ(s.at("status"), "not_evaluated");
  EXPECT_EQ(s.at("reason_code"), "collision_check_incomplete");
  EXPECT_EQ(s.at("measured").at("solid_checks").get<int>(), 100);
  EXPECT_EQ(s.at("measured").at("unchecked_pairs").get<int>(), 300);
  EXPECT_EQ(s.at("measured").at("unchecked_by_roles").at("beam×beam").get<int>(), 300);
  EXPECT_NE(s.at("message").get<std::string>().find("見ていない組 300"), std::string::npos) << s.at("message");
  // a budget is a whole number of 1 or more (no upper limit any more)
  EXPECT_FALSE(construction::checkFrame(m.document(), json{{"rules", {"COM-01"}}, {"pair_budget", 0}}.dump()));
  EXPECT_TRUE(construction::checkFrame(m.document(), json{{"rules", {"COM-01"}}, {"pair_budget", 50000}}.dump()));
}

// Two parallel braces of a long wall: their axis-aligned boxes overlap, their oriented boxes do not. No solid test.
TEST_F(Frame238b, OrientedBoxesSkipSlopedMembersApart) {
  member({0, 0, 0}, {2000, 0, 2700}, "brace", 90, 45, gp_Dir(0, 1, 0));
  member({600, 0, 0}, {2600, 0, 2700}, "brace", 90, 45, gp_Dir(0, 1, 0));
  const auto s = summary(check());
  EXPECT_EQ(s.at("measured").at("candidate_pairs").get<int>(), 1);
  EXPECT_EQ(s.at("measured").at("oriented_boxes_apart").get<int>(), 1);
  EXPECT_EQ(s.at("measured").at("solid_checks").get<int>(), 0);
  EXPECT_EQ(s.at("status"), "pass");
}

// The clipped shared solid of two convex members is the Boolean's: the same volume and the same box of vertices, for
// boxes turned every way and prisms with a sloped end cut; a shape that is not convex gets none (it goes to the Boolean).
TEST(Frame238bConvex, ClippingGivesTheBooleansSharedSolid) {
  std::mt19937 rng(238);
  std::uniform_real_distribution<double> u(-1, 1);
  const auto turned = [&](const TopoDS_Shape& s) {
    gp_Trsf r1, r2, t;
    r1.SetRotation(gp_Ax1(gp_Pnt(0, 0, 0), gp_Dir(u(rng), u(rng), u(rng) + 2)), u(rng) * M_PI);
    t.SetTranslation(gp_Vec(u(rng) * 60, u(rng) * 60, u(rng) * 60));
    r2 = t * r1;
    return BRepBuilderAPI_Transform(s, r2, true).Shape();
  };
  const auto prism = [&]() {
    // a 105 x 105 member 800 long with one end cut at a slope
    BRepBuilderAPI_MakePolygon p(gp_Pnt(0, 0, 0), gp_Pnt(800, 0, 0), gp_Pnt(800 - 105 * 0.6, 0, 105), gp_Pnt(0, 0, 105), true);
    return BRepPrimAPI_MakePrism(BRepBuilderAPI_MakeFace(p.Wire()).Face(), gp_Vec(0, 105, 0)).Shape();
  };
  int compared = 0, overlapping = 0;
  for (int k = 0; k < 60; ++k) {
    const TopoDS_Shape a = turned(k % 2 ? prism() : BRepPrimAPI_MakeBox(gp_Pnt(-400, -52.5, -52.5), 800, 105, 105).Shape());
    const TopoDS_Shape b = turned(BRepPrimAPI_MakeBox(gp_Pnt(-50, -150, -22.5), 100, 300, 45).Shape());
    const auto ca = construction::convexSolid(a), cb = construction::convexSolid(b);
    ASSERT_TRUE(ca && cb);
    const auto o = construction::convexOverlap(*ca, *cb);
    TopTools_ListOfShape args, tools;
    args.Append(a);
    tools.Append(b);
    BRepAlgoAPI_Common common;
    common.SetArguments(args);
    common.SetTools(tools);
    common.SetNonDestructive(true);
    common.Build();
    ASSERT_TRUE(common.IsDone());
    GProp_GProps props;
    BRepGProp::VolumeProperties(common.Shape(), props);
    const double volume = std::abs(props.Mass());
    EXPECT_NEAR(o.volume, volume, 1e-6 * std::max(1.0, volume)) << k;
    ++compared;
    if (volume <= 1) continue;
    ++overlapping;
    Bnd_Box exact, clipped;
    BRepBndLib::AddOptimal(common.Shape(), exact, false, false);
    for (const auto& p : o.points) clipped.Add(p);
    double e[6], c[6];
    exact.Get(e[0], e[1], e[2], e[3], e[4], e[5]);
    clipped.Get(c[0], c[1], c[2], c[3], c[4], c[5]);
    for (int i = 0; i < 6; ++i) EXPECT_NEAR(e[i], c[i], 1e-6) << k << " " << i;
  }
  EXPECT_EQ(compared, 60);
  EXPECT_GT(overlapping, 20);  // the comparison saw real overlaps, not only empty ones
  // an L-shaped prism is not convex
  BRepBuilderAPI_MakePolygon l(gp_Pnt(0, 0, 0), gp_Pnt(200, 0, 0), gp_Pnt(200, 0, 100), gp_Pnt(100, 0, 100), true);
  l.Add(gp_Pnt(100, 0, 200));
  l.Add(gp_Pnt(0, 0, 200));
  l.Close();
  EXPECT_FALSE(construction::convexSolid(BRepPrimAPI_MakePrism(BRepBuilderAPI_MakeFace(l.Wire()).Face(), gp_Vec(0, 100, 0)).Shape()));
  // faces only touching: no volume
  const auto c1 = construction::convexSolid(BRepPrimAPI_MakeBox(gp_Pnt(0, 0, 0), 100, 100, 100).Shape());
  const auto c2 = construction::convexSolid(BRepPrimAPI_MakeBox(gp_Pnt(100, 0, 0), 100, 100, 100).Shape());
  EXPECT_LT(construction::convexOverlap(*c1, *c2).volume, 1e-6);
}

// The two exclusions that were outside the table are rows of it now, each with its kind, range and basis, and the
// table is all the check reads: a beam's end in another beam is the row horizontal_end_in_member; a rafter on a 桁 is
// the row rafter_seat; the same end joint between roles the table does not list is a clash.
TEST_F(Frame238b, TheOldExclusionsAreRowsOfTheTable) {
  const json guide = json::parse(construction::guideData("timber", "{}"));
  const auto& entries = guide.at("checks").at("clash_allowances").at("entries");
  std::set<std::string> ids;
  for (const auto& e : entries) {
    ids.insert(e.at("id").get<std::string>());
    EXPECT_FALSE(e.at("range").get<std::string>().empty());
    EXPECT_FALSE(e.at("basis").at("text").get<std::string>().empty());
  }
  for (const auto* id : {"rafter_seat", "column_end_in_member", "horizontal_end_in_member", "brace_end_in_horizontal",
                         "rafter_ends_meet", "rafter_end_in_upper_wall", "floor_layer_cut"})
    EXPECT_TRUE(ids.count(id)) << id;
  EXPECT_EQ(guide.at("checks").at("clash_allowances").at("extra_roles").count("beam"), 1u);

  // a beam framed into another's side (its end 50 into it)
  member({0, 0, 0}, {0, 2000, 0}, "beam");
  member({0, 1000, 0}, {1500, 1000, 0}, "beam");
  auto s = summary(check());
  EXPECT_EQ(s.at("status"), "not_evaluated");
  EXPECT_EQ(s.at("reason_code"), "end_connection_specification_missing");
  EXPECT_EQ(s.at("measured").at("allowances").at("horizontal_end_in_member").get<int>(), 1);

  // a rafter seated on a 桁 (the support's uphill top edge in the rafter by the slope's rise across half its width)
  ASSERT_TRUE(m.undo());
  ASSERT_TRUE(m.undo());
  // the 桁 along Y, its top at 52.5; the rafter along X at 4 寸, its underside through the middle of the 桁's top, so
  // the 桁's downhill top edge is in it by the slope's rise across half the 桁's width
  const double slope = 0.4;
  member({0, -200, 0}, {0, 200, 0}, "eave_beam", 105, 105);
  const double lift = 45 / 2.0 * std::sqrt(1 + slope * slope);  // the rafter's axis over its underside, vertically
  member({-500, 0, 52.5 + lift - 500 * slope}, {500, 0, 52.5 + lift + 500 * slope}, "rafter", 45, 45, gp_Dir(-slope, 0, 1));
  const auto seated = check();
  s = summary(seated);
  EXPECT_EQ(count(seated, "COM-01", "fail"), 0) << s.dump();
  EXPECT_EQ(s.at("measured").at("rafter_seats").get<int>(), 1) << s.dump();
  EXPECT_EQ(s.at("measured").at("allowances").at("rafter_seat").get<int>(), 1);

  // the same end joint between roles the table does not list (a 転び止め's end in a 根太): a clash
  ASSERT_TRUE(m.undo());
  ASSERT_TRUE(m.undo());
  member({0, 0, 0}, {0, 2000, 0}, "joist");
  member({0, 1000, 0}, {1500, 1000, 0}, "blocking");
  const auto report = check();
  EXPECT_EQ(count(report, "COM-01", "fail", "solid_intersection"), 1) << report.dump();
}

// 例題N's BRC-01: a 登り梁 house's braced wall on the line under the 棟木. Its columns rise to the 棟木. Lane framefix
// (D-4, docs/453 §4.2; the owner's pick of wallframe2 問い 2 案 B): a 頭つなぎ runs along the braced wall at the 桁's
// height, cut at those columns, and the brace runs from the sill to it (横架材 to 横架材), no longer up to the 棟木
// (frame238b's rule, kept for a column rising with no 横架材 at all: BRC-01 counts the 棟木 as the 横架材 there).
TEST_F(Frame238b, ABraceUnderTheRidgeOfASlopedBeamRoofEndsAtTheHeadTie) {
  json inputs = {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "x"},
                 {"columns", json::array({{2, 3}, {3, 3}, {4, 3}, {6, 3}})},
                 {"braces", json::array({{{"storey", 1}, {"from", {2, 3}}, {"to", {3, 3}}}})}};
  const json made = frame(inputs);
  const std::string eaveId = made.at("levels").at("eave_top");
  double eaveTop = 0;
  for (const auto& l : m.levels())
    if (l.id == eaveId) eaveTop = l.elevation;
  call("create_roof", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}})},
                       {"kind", "gable"}, {"height", eaveTop}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  json result = frame({{"roof_framing", "noboribari"}});
  for (const auto& z : result.value("noboribari", json::array()))
    if (z.contains("roof_adjust") && z.at("roof_adjust").is_object()) call("change_roof", z.at("roof_adjust").at("change_roof"));
  result = frame();
  const Object* ridge = nullptr;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "ridge" && !o.attributes.count("display_only")) ridge = &o;
  ASSERT_NE(ridge, nullptr);
  double rx, ry, rz, rX, rY, rZ;
  m.document().worldBounds(*ridge).Get(rx, ry, rz, rX, rY, rZ);
  const Object* brace = byKey("brace/0");
  ASSERT_NE(brace, nullptr);
  double bx, by, bz, bX, bY, bZ;
  m.document().worldBounds(*brace).Get(bx, by, bz, bX, bY, bZ);
  EXPECT_GT(rz, eaveTop);  // the 棟木 is above the eaves: the columns under it rise past the storey
  ASSERT_FALSE(result.value("head_ties", json::array()).empty()) << result.value("warnings", json()).dump().substr(0, 1500);
  double tieUnder = 1e300;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("head_tie") && !o.attributes.count("display_only")) {
      double tx, ty, tz, tX, tY, tZ;
      m.document().worldBounds(o).Get(tx, ty, tz, tX, tY, tZ);
      EXPECT_NEAR(tZ, eaveTop, 1) << "the 頭つなぎ's top with the 桁's";
      tieUnder = std::min(tieUnder, tz);
    }
  EXPECT_NEAR(bZ, tieUnder, 30) << "the brace's head at the 頭つなぎ's underside";
  const auto report = check({{"rules", {"BRC-01", "BRC-02", "COM-01"}}});
  EXPECT_EQ(count(report, "BRC-01", "fail"), 0) << report.dump().substr(0, 2000);
  EXPECT_EQ(count(report, "BRC-01", "pass"), 1);
  EXPECT_EQ(count(report, "BRC-02", "fail"), 0);
  EXPECT_EQ(count(report, "COM-01", "fail"), 0) << report.dump().substr(0, 3000);
}

// list_wall_bays reads the 母屋・棟木 as 横架材 too (as BRC-01): a wall under a 棟木 (a 登り梁's 棟持ち柱 line) has it over
// its bay.
TEST_F(Frame238b, AWallBayUnderARidgeHasItsTop) {
  ASSERT_TRUE(m.createWalls({{0, 0, 0}, {M, 0, 0}}, 120, 3000));
  member({0, 0, 0}, {0, 0, 3000}, "column", 105, 105, gp_Dir(0, 1, 0));
  member({M, 0, 0}, {M, 0, 3000}, "column", 105, 105, gp_Dir(0, 1, 0));
  member({-200, 0, -52.5}, {M + 200, 0, -52.5}, "sill");          // top at the wall's foot
  member({-200, 0, 3052.5}, {M + 200, 0, 3052.5}, "ridge");       // underside at the wall's top
  const auto result = construction::wallBayCandidates(m);
  ASSERT_TRUE(result) << result.error();
  const auto bays = json::parse(*result).at("bays");
  ASSERT_EQ(bays.size(), 1u) << bays.dump();
  const auto& supports = bays[0].at("supports");
  EXPECT_EQ(supports.at("top").at("status"), "detected") << supports.dump();
  EXPECT_EQ(supports.at("bottom").at("status"), "detected") << supports.dump();
}

// A lean-to (下屋) against the upper storey's wall, with a brace in that wall: every rafter's upper end stops at the
// wall's face (it ran to the wall's centre line, through the brace: 例題F・N), and is told on the part; the 2-storey
// frame has no clash.
TEST_F(Frame238b, LeanToRaftersStopAtTheUpperWallsFace) {
  const json made = frame({{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"},
                           {"second_floor", {{"x", {0, 8}}, {"y", {0, 4}}}},
                           {"braces", json::array({{{"storey", 2}, {"from", {2, 4}}, {"to", {3, 4}}},
                                                   {{"storey", 2}, {"from", {5, 4}}, {"to", {6, 4}}}})}});
  const std::string fl2 = made.at("levels").at("second_fl");
  double low = 0;
  for (const auto& l : m.levels())
    if (l.id == fl2) low = l.elevation;
  call("create_roof", {{"outline", json::array({{0, 4 * M}, {8 * M, 4 * M}, {8 * M, 6 * M}, {0, 6 * M}})}, {"kind", "shed"},
                       {"height", low}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"fall", json::array({0, 1})},
                       {"wall_sides", json::array({0})}});
  frame();
  int rafters = 0, stopped = 0;
  for (const auto& o : m.document().objects()) {
    if (!o.attributes.count("kind") || o.attributes.at("kind") != "rafter" || o.attributes.count("display_only")) continue;
    if (o.attributes.at("frame_key").rfind("roof/fit/", 0) != 0) continue;
    double x0, y0, z0, x1, y1, z1;
    m.document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
    if (x1 <= 0 || x0 >= 8 * M) continue;  // in the gable's overhang, past the wall's ends: no wall there
    ++rafters;
    EXPECT_GE(y0, 4 * M + 52.5 - 1) << o.attributes.at("frame_key") << " is in the wall";  // the wall's face: its columns' half
    stopped += o.attributes.count("upper_wall_end") && o.attributes.at("upper_wall_end") != "";
  }
  EXPECT_GT(rafters, 10);
  EXPECT_EQ(stopped, rafters);
  const auto report = check({{"rules", {"COM-01"}}});
  EXPECT_EQ(count(report, "COM-01", "fail"), 0) << report.dump().substr(0, 3000);
  EXPECT_TRUE(report.at("complete").get<bool>());
}

// 例題H's shape: a gable lean-to whose 棟木 runs into the upper storey's wall between its columns, where the wall has a
// brace. The 棟木 stops at the wall's face (it ran through the brace, and its 束 stood in the wall); what carries that
// end, a 受け材 on the wall, is not modelled: COM-02 tells it not evaluated (never a pass), no clash.
TEST_F(Frame238b, ALeanTosRidgeStopsAtTheUpperWallBetweenItsColumns) {
  const json made = frame({{"x_bays", 9}, {"y_bays", 14}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"},
                           {"second_floor", {{"x", {0, 9}}, {"y", {0, 4}}}},
                           {"braces", json::array({{{"storey", 2}, {"from", {4, 4}}, {"to", {5, 4}}}})}});
  const std::string fl2 = made.at("levels").at("second_fl");
  double low = 0;
  for (const auto& l : m.levels())
    if (l.id == fl2) low = l.elevation;
  call("create_roof", {{"outline", json::array({{0, 4 * M}, {9 * M, 4 * M}, {9 * M, 14 * M}, {0, 14 * M}})}, {"kind", "gable"},
                       {"height", low}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"wall_sides", json::array({0})}});
  frame();
  const Object* ridge = nullptr;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "ridge" && !o.attributes.count("display_only") &&
        o.attributes.at("frame_key").rfind("roof/fit/", 0) == 0)
      ridge = &o;
  ASSERT_NE(ridge, nullptr);
  double x0, y0, z0, x1, y1, z1;
  m.document().worldBounds(*ridge).Get(x0, y0, z0, x1, y1, z1);
  ASSERT_LT(x1 - x0, 200) << "the ridge runs across the wall";
  EXPECT_GE(y0, 4 * M + 52.5 - 1);  // at the wall's face
  ASSERT_TRUE(ridge->attributes.count("upper_wall_end"));
  const auto report = check({{"rules", {"COM-01", "COM-02"}}});
  EXPECT_EQ(count(report, "COM-01", "fail"), 0) << report.dump().substr(0, 3000);
  int told = 0;
  for (const auto& r : report.at("results"))
    if (r.at("rule") == "COM-02" && r.at("targets").size() == 1 && r.at("targets")[0] == ridge->id &&
        r.at("measured").at("at")[1].get<double>() < 4 * M + 200) {  // the end at the wall (the other may run out: a pass)
      EXPECT_EQ(r.at("status"), "not_evaluated") << r.dump();
      told += r.at("reason_code") == "upper_wall_support_not_modelled";
    }
  EXPECT_EQ(told, 1);
}

// The owner (2026-12-14): a brace that reaches past its storey's 横架材 height (here to the 棟木) is told 要確認 (BRC-02
// not evaluated) with the fix of a 横架材 at the eaves; the wall quantity counts it as before. A brace of the usual
// height in the same frame stays a pass. (Lane framefix: the generator now puts that 横架材, a 頭つなぎ, under such a
// wall; head_ties: false leaves it out, as a frame edited by hand may be.)
TEST_F(Frame238b, ABraceAboveItsStoreyIsToldToReview) {
  json inputs = {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 1}, {"roof", "gable"}, {"ridge_axis", "x"}, {"head_ties", false},
                 {"columns", json::array({{2, 3}, {3, 3}, {4, 3}, {6, 3}})},
                 {"braces", json::array({{{"storey", 1}, {"from", {2, 3}}, {"to", {3, 3}}},
                                         {{"storey", 1}, {"from", {0, 0}}, {"to", {1, 0}}}})}};
  const json made = frame(inputs);
  const std::string eaveId = made.at("levels").at("eave_top");
  double eaveTop = 0;
  for (const auto& l : m.levels())
    if (l.id == eaveId) eaveTop = l.elevation;
  call("create_roof", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}})},
                       {"kind", "gable"}, {"height", eaveTop}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  json result = frame({{"roof_framing", "noboribari"}});
  for (const auto& z : result.value("noboribari", json::array()))
    if (z.contains("roof_adjust") && z.at("roof_adjust").is_object()) call("change_roof", z.at("roof_adjust").at("change_roof"));
  frame();
  const Object* tall = byKey("brace/0");
  const Object* usual = byKey("brace/1");
  ASSERT_TRUE(tall && usual);
  const auto report = check({{"rules", {"BRC-01", "BRC-02"}}});
  int told = 0, plain = 0;
  for (const auto& r : report.at("results")) {
    if (r.at("rule") != "BRC-02" || r.at("targets").empty()) continue;
    if (r.at("targets")[0] == tall->id) {
      EXPECT_EQ(r.at("status"), "not_evaluated") << r.dump();
      EXPECT_EQ(r.at("reason_code"), "brace_above_storey_height");
      EXPECT_NE(r.at("message").get<std::string>().find("横架材（梁）を足す"), std::string::npos);
      EXPECT_EQ(r.at("required").at("basis").at("type"), "practice");
      EXPECT_GT(r.at("measured").at("above_storey").get<double>(), 0);
      ++told;
    }
    if (r.at("targets")[0] == usual->id) {
      EXPECT_EQ(r.at("status"), "pass") << r.dump();
      ++plain;
    }
  }
  EXPECT_EQ(told, 1);
  EXPECT_EQ(plain, 1);
  EXPECT_EQ(count(report, "BRC-01", "fail"), 0);
}

// A two-storey frame's braces of the usual height (the upper storey's feet on the floor beam, under the floor board,
// a little under 2FL) are not told as tall.
TEST_F(Frame238b, BracesOfTheUsualHeightInTwoStoreysAreNotTall) {
  frame({{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2},
         {"braces", json::array({{{"storey", 1}, {"from", {0, 0}}, {"to", {1, 0}}}, {{"storey", 2}, {"from", {0, 0}}, {"to", {1, 0}}}})}});
  const auto report = check({{"rules", {"BRC-02"}}});
  int braces = 0;
  for (const auto& r : report.at("results"))
    if (r.at("rule") == "BRC-02" && !r.at("targets").empty()) {
      ++braces;
      EXPECT_EQ(r.at("status"), "pass") << r.dump();
    }
  EXPECT_EQ(braces, 2);
}
