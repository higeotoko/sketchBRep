// Lane beam2 (docs/lanes/structurecalc.md): the 横架材 with their sections cut, the bearing walls standing on them, their joints' shear and
// the たわみ with its own loads. The house is made up here and every number is worked out by hand beside it; the inputs a person must
// give (how much a joint cuts, a metal's capacity, the limits) are made-up numbers, not anyone's table.
#include <gtest/gtest.h>

#include <gp.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/BeamDetailCheck.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Beam2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  void refused(json args, const std::string& word) {
    const json r = run("set_beam_detail", args);
    EXPECT_FALSE(r.value("ok", true)) << args.dump();
    EXPECT_NE(r.dump().find(word), std::string::npos) << r.dump();
  }
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width = 120, double depth = 0) {
    Modeler::MemberSpec s;
    s.start = a, s.end = b, s.section.width = width, s.section.depth = depth > 0 ? depth : width, s.role = role, s.materialClass = "timber";
    if (std::abs(a.Z() - b.Z()) < 1e-6) s.up = gp::DZ(), s.anchor.up = 1;
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  void post(double x, double y, double z0 = 540, double z1 = 2700) { member("column", {x, y, z0}, {x, y, z1}, 120); }
  // The second floor (top 3000) of a 4 m x 4 m house: two girders along X (y 0 and 4000, 120 x 300) on posts at their ends, a beam
  // across at x 0, 2000 and 4000 between them (120 x 240). The middle one butts into the girders from one side.
  ObjectId girder, other, across, edge;
  void floor() {
    ASSERT_TRUE(m.setLevels({{"", "GL", 0}, {"", "1FL", 540}, {"", "2FL", 3000}}));
    for (double x : {0.0, 4000.0})
      for (double y : {0.0, 4000.0}) post(x, y);
    girder = member("rim_beam", {0, 0, 3000}, {4000, 0, 3000}, 120, 300);
    other = member("rim_beam", {0, 4000, 3000}, {4000, 4000, 3000}, 120, 300);
    for (double x : {0.0, 2000.0, 4000.0}) {
      const auto id = member("floor_beam", {x, 60, 3000}, {x, 3940, 3000}, 120, 240);
      if (x == 2000) across = id;
      if (x == 0) edge = id;
    }
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}, {"e", 7000}, {"e_source", "試験の例"}}}}}});
    ok("set_member_check", {{"snow", {{"region", "general"}, {"depth_cm", 30}, {"source", "細則の例"}}}});
  }
  // The upper storey's bearing walls: 構造用合板 (2.5) unless told.
  bool complete = true;
  static json wall(std::string id, std::string direction, json start, json end, std::string spec = "plywood_n50_150") {
    return {{"id", id}, {"floor", "2"}, {"direction", direction}, {"spec", spec}, {"start", start}, {"end", end}, {"height_mm", 2800}, {"verified", true}};
  }
  void walls(json list) {
    const auto storey = [this](const char* id) {
      return json{{"id", id}, {"name", std::string(id) + "階"}, {"area_m2", 16}, {"weight_kn", 40}, {"wind_x_m2", 8}, {"wind_y_m2", 8}, {"walls_complete", complete}, {"plan", {{"x", {0, 4000}}, {"y", {0, 4000}}}}};
    };
    ok("set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
                                            {"floors", json::array({storey("1"), storey("2")})}, {"walls", list}}}});
  }
  void joints() {
    json all = json::object();
    for (const char* k : {"beam", "corner", "splice", "through_column"}) all[k] = {{"sizes", json::array({{{"b_mm", 100}, {"d_mm", 200}}})}, {"source", "仮の寸法"}};
    ok("set_beam_detail", {{"joints", all}});
  }
  json all() { return json::parse(beamDetailChecks(m.document())); }
  json beam(const std::string& id) {
    const json r = all();
    for (const auto& b : r.at("beams"))
      if (std::find(b.at("ids").begin(), b.at("ids").end(), json(id)) != b.at("ids").end()) return b;
    ADD_FAILURE() << "no beam " << id;
    return json::object();
  }
  static json check(const json& beam, const std::string& what, const std::string& which, const std::string& where, std::size_t span = 0) {
    for (const auto& c : beam.at("spans").at(span).at("checks"))
      if (c.at("what") == what && c.at("case") == which && c.at("where") == where) return c;
    ADD_FAILURE() << what << " " << which << " " << where << " not in " << beam.dump().substr(0, 3000);
    return {{"value", -1}, {"allowable", -1}, {"ratio", -1}, {"status", ""}};
  }
  static bool says(const json& beam, const std::string& text) { return beam.at("missing").dump().find(text) != std::string::npos; }
  // N/mm2 of the two loads a floor gives: the stresses' and the たわみ's (令第85条: 1800 and 600), with the 床 and 床ばり rows.
  static double floorLoad(bool sag) { return (loadTableRow("floor_tatami")->value + loadTableRow("floor_beam_4m")->value + (sag ? 600 : 1800)) / 1e6; }
};
}  // namespace

// ---- the mechanics

TEST(Beam2Mechanics, TheSectionLeftIsWorkedOutAsItIs) {
  const NetSection whole = netSection(120, 240, {});
  EXPECT_NEAR(whole.modulus, 120.0 * 240 * 240 / 6, 1e-6);
  EXPECT_NEAR(whole.inertia, 120.0 * 240 * 240 * 240 / 12, 1e-3);
  // 30 x 150 off one side: 90 x 150 over 120 x 90. The axis at (13500 x 75 + 10800 x 195) / 24300 = 128.33 from the top.
  const NetSection side = netSection(120, 240, {{0, 30, 0, 150}});
  const double axis = 3118500.0 / 24300;
  const double inertia = 90 * std::pow(150, 3) / 12 + 13500 * std::pow(axis - 75, 2) + 120 * std::pow(90, 3) / 12 + 10800 * std::pow(195 - axis, 2);
  EXPECT_NEAR(side.area, 24300, 1e-6);
  EXPECT_NEAR(side.inertia, inertia, 1e-3);
  EXPECT_NEAR(side.modulus, inertia / axis, 1e-6);
  // two cuts that lie over each other count once
  EXPECT_NEAR(netSection(120, 240, {{0, 30, 0, 150}, {0, 30, 0, 150}}).modulus, side.modulus, 1e-6);
  EXPECT_NEAR(netSection(120, 240, {{0, 30, 0, 150}, {20, 50, 0, 60}}).area, 24300 - 20 * 60, 1e-6);
  // the whole of the top 40 gone: a beam of 200
  EXPECT_NEAR(netSection(120, 240, {{0, 120, 0, 40}}).modulus, 120.0 * 200 * 200 / 6, 1e-6);
  EXPECT_EQ(netSection(120, 240, {{0, 120, 0, 240}}).area, 0);
}

TEST(Beam2Mechanics, WallsOnABeamByHand) {
  // One wall from a post to the middle of 4 m: 5 kN/m x 2.8 m = 14 kN at the middle: PL/4 and P/2.
  PanelEffect f = panelsOnBeam(4000, {{0, 2000, 5, 2800}});
  EXPECT_NEAR(f.momentKnm, 14, 1e-9);
  EXPECT_NEAR(f.shearKn, 7, 1e-9);
  EXPECT_NEAR(f.onStartKn, -7, 1e-9);  // -14 at the post itself, +7 of the middle's
  EXPECT_NEAR(f.onEndKn, 7, 1e-9);
  // Two walls side by side, 1 m and 3 m: the difference of the two at the joint: P a b / L.
  f = panelsOnBeam(4000, {{0, 1000, 5, 2800}, {1000, 4000, 2, 2800}});
  EXPECT_NEAR(f.momentKnm, (5 - 2) * 2.8 * 1 * 3 / 4, 1e-9);
  EXPECT_NEAR(f.startKn, (5 - 2) * 2.8 * 3 / 4, 1e-9);
  EXPECT_NEAR(f.endKn, (5 - 2) * 2.8 * 1 / 4, 1e-9);
  // From support to support: nothing in the beam, all in the supports.
  f = panelsOnBeam(4000, {{-500, 4700, 5, 2800}});
  EXPECT_NEAR(f.momentKnm, 0, 1e-9);
  EXPECT_NEAR(f.shearKn, 0, 1e-9);
  EXPECT_NEAR(f.onEndKn, 14, 1e-9);
  // In the middle, away from both posts: -14 at 1 m, +14 at 3 m: 7 up at the start; the shear between is 14 - 7.
  f = panelsOnBeam(4000, {{1000, 3000, 5, 2800}});
  EXPECT_NEAR(f.startKn, 7, 1e-9);
  EXPECT_NEAR(f.shearKn, 7, 1e-9);
  EXPECT_NEAR(f.momentKnm, 7, 1e-9);
  EXPECT_NEAR(jointArea(12000, 180, 240), 9000, 1e-9);
}

// ---- the section cut at the joints

TEST_F(Beam2, TheBeamsAndPostsOnABeamAreReadAndTheirCutsAsked) {
  floor();
  post(2000, 0, 3000, 5600);
  json b = beam(girder);
  ASSERT_EQ(b.at("spans").size(), 1u) << b.dump();
  ASSERT_EQ(b.at("spans")[0].at("places").size(), 1u) << b.dump();
  json p = b.at("spans")[0].at("places")[0];
  EXPECT_EQ(p.at("left"), "");
  EXPECT_NE(p.at("right"), "");
  EXPECT_EQ(p.at("post"), "柱");
  EXPECT_NEAR(p.at("at_mm").get<double>(), 2000, 1);
  EXPECT_TRUE(p.at("factor").is_null());
  EXPECT_NE(b.at("status"), "within");
  EXPECT_TRUE(says(b, "横から掛かる梁の仕口"));
  EXPECT_TRUE(says(b, "ほぞ穴"));
  // by the size on the drawing: 24 x 180 off the side, a 30 x 90 hole in the middle of the top
  ok("set_beam_detail", {{"notches", {{"bolt", {{"diameter_mm", 0}}}, {"beam_side", {{"across_mm", 24}, {"down_mm", 180}}}, {"post_top", {{"across_mm", 30}, {"down_mm", 90}}}}}});
  b = beam(girder);
  const double left = netSection(120, 300, {{96, 120, 0, 180}, {45, 75, 0, 90}}).modulus, z = 120.0 * 300 * 300 / 6;
  EXPECT_NEAR(b.at("spans")[0].at("places")[0].at("factor").get<double>(), left / z, 1e-4);
  const json whole = check(b, "bending", "long_always", "欠き取りの無い断面"), cut = check(b, "bending", "long_always", "X 2000");
  EXPECT_NEAR(cut.at("value").get<double>() / whole.at("value").get<double>(), z / left, 2e-3);  // the largest is at the middle
  EXPECT_NEAR(cut.at("allowable").get<double>(), 1.1 / 3 * 22.2, 1e-3);
  EXPECT_NEAR(check(b, "bending", "short_snow", "X 2000").at("allowable").get<double>(), 2.0 / 3 * 0.8 * 22.2, 1e-3);
  // by shares: added; not for a shallower beam than they are for
  ok("set_beam_detail", {{"notches", {{"beam_side", {{"loss", 0.2}, {"source", "仮の割合"}}}, {"post_top", {{"loss", 0.1}, {"source", "仮の割合"}}}}}});
  EXPECT_NEAR(beam(girder).at("spans")[0].at("places")[0].at("factor").get<double>(), 0.7, 1e-9);
  ok("set_beam_detail", {{"notches", {{"beam_side", {{"loss", 0.2}, {"least_depth_mm", 330}, {"source", "仮の割合"}}}}}});
  EXPECT_TRUE(says(beam(girder), "330 mm 以上"));
}

// base505: the shares of a prefecture's published span table are an input ready to pass, taken only when it is passed.
TEST_F(Beam2, ThePublishedSharesAreAnInputThatNamesItsTable) {
  floor();
  const json published = all().at("published");
  EXPECT_TRUE(says(beam(girder), "欠き取り")) << "nothing is put in by itself";
  ok("set_beam_detail", published);
  const json g = beam(girder);
  EXPECT_FALSE(says(g, "欠き取り")) << g.at("missing").dump();
  const json place = g.at("spans").at(0).at("places").at(0);
  EXPECT_NEAR(place.at("factor").get<double>(), 0.9, 1e-6) << place.dump();
  EXPECT_NE(place.at("text").get<std::string>().find("群馬県産横架材スパン表"), std::string::npos);
  // the end of the 120 x 240 across: 1.5 Q / (0.6 x 120 x 240)
  const json a = beam(across);
  EXPECT_NE(a.at("spans").at(0).at("ends").at("start").at("text").get<std::string>().find("17280"), std::string::npos) << a.at("spans").at(0).at("ends").dump();
}
TEST_F(Beam2, AGivenPlaceStandsInForWhatIsRead) {
  floor();
  ok("set_beam_detail", {{"places", {{"member:" + girder, json::array({{{"at_mm", 2000}, {"loss", 0}}, {{"at_mm", 1000}, {"along_mm", 200}, {"cuts", json::array({{{"face", "bottom"}, {"across_mm", 120}, {"down_mm", 60}}})}}})}}}});
  const json b = beam(girder);
  const json places = b.at("spans")[0].at("places");
  ASSERT_EQ(places.size(), 2u);
  EXPECT_NEAR(places[0].at("factor").get<double>(), 240.0 * 240 / (300.0 * 300), 1e-4);  // 60 off the whole of the bottom
  EXPECT_NEAR(places[1].at("factor").get<double>(), 1, 1e-12);
  EXPECT_FALSE(says(b, "欠き取り"));
  EXPECT_NE(b.at("warnings").dump().find("令第44条"), std::string::npos);
  // the largest moment within the notch's 200 mm: its inner edge
  const json whole = check(b, "bending", "long_always", "欠き取りの無い断面"), cut = check(b, "bending", "long_always", "X 1000");
  EXPECT_GT(cut.at("value").get<double>(), whole.at("value").get<double>() * 0.5);
}

// ---- the loads of the stresses and of the たわみ

TEST_F(Beam2, TheSagHasItsOwnLoadsAllTheWayDown) {
  floor();
  ok("set_beam_detail", {{"notches", {{"bolt", {{"diameter_mm", 0}}}, {"beam_side", {{"across_mm", 24}, {"down_mm", 180}}}}}});
  joints();
  // The beam across takes 1 m on each side: q x 2000 mm; its supports are the girders' lines, 4000 apart.
  const double span = 4000, i = 120 * std::pow(240, 3) / 12;
  json b = beam(across);
  EXPECT_NEAR(check(b, "bending", "long_always", "欠き取りの無い断面").at("value").get<double>(), floorLoad(false) * 2000 * span * span / 8 / (120.0 * 240 * 240 / 6), 0.01);
  const double sag = 5 * floorLoad(true) * 2000 * std::pow(span, 4) / (384 * 7000 * i);
  EXPECT_NEAR(b.at("spans")[0].at("deflection").at("mm").get<double>(), sag, sag * 0.002);
  json c = check(b, "deflection", "long_always", "告示第1459号 1/250");  // 240 / 4000 < 1/12
  EXPECT_NEAR(c.at("value").get<double>(), sag * 2, sag * 0.005);
  EXPECT_NEAR(c.at("allowable").get<double>(), 16, 1e-9);
  // The girder: the beam's end at its middle with the たわみ's live load, not the stresses'; its section at the middle taken for the whole
  // length. The floor spans the 2000 between the beams across, not the 4000 between the girders, and comes through the beam only
  // (lane structload1: half the floor to the other girder was on it a second time).
  b = beam(girder);
  const double p = floorLoad(true) * 2000 * span / 2, ig = 120 * std::pow(300, 3) / 12;
  const double left = netSection(120, 300, {{96, 120, 0, 180}}).inertia / ig;
  const double both = p * std::pow(span, 3) / 48 / (7000 * ig * left);
  EXPECT_NEAR(b.at("spans")[0].at("deflection").at("mm").get<double>(), both, both * 0.002);
  const double ps = floorLoad(false) * 2000 * span / 2;
  EXPECT_NEAR(check(b, "bending", "long_always", "欠き取りの無い断面").at("value").get<double>(), ps * span / 4 / (120.0 * 300 * 300 / 6), 0.01);
  // 5.0 N/mm2 of the 8.14, and 7 mm of the 16: with its floor once this girder holds
  EXPECT_EQ(b.at("missing").size(), 0u) << b.at("missing").dump();
  EXPECT_EQ(b.at("status"), "within");
  EXPECT_NEAR(check(b, "bending", "long_always", "欠き取りの無い断面").at("ratio").get<double>(), ps * span / 4 / (120.0 * 300 * 300 / 6) / (1.1 / 3 * 22.2), 0.002);
  // the person's limit, and the share left given with its source
  ok("set_beam_detail", {{"sag_limits", {{"floor", {{"long", {{"ratio", 400}, {"abs_mm", 5}}}, {"short_snow", {{"ratio", 200}, {"creep", 1}}}}}, {"source", "仮の限度"}}}, {"sag_section", {{"other", 0.5}, {"source", "仮の残り"}}}});
  b = beam(girder);
  EXPECT_NEAR(check(b, "deflection", "long_always", "入力の限度 1/400").at("allowable").get<double>(), 10, 1e-9);
  EXPECT_NEAR(check(b, "deflection", "long_always", "入力の限度 5 mm").at("value").get<double>(), both * left / 0.5 * 2, both * 0.02);
  EXPECT_NEAR(check(b, "deflection", "short_snow", "入力の限度 1/200").at("value").get<double>(), both * left / 0.5, both * 0.01);  // no roof: no S
}

TEST_F(Beam2, SharesOfTheModulusDoNotTellTheInertia) {
  floor();
  joints();
  ok("set_beam_detail", {{"notches", {{"beam_side", {{"loss", 0.2}, {"source", "仮の割合"}}}}}});
  EXPECT_TRUE(says(beam(girder), "断面二次モーメントの割合"));
  EXPECT_NE(beam(girder).at("status"), "within");
}

// ---- the joints

TEST_F(Beam2, TheShearAtAnEndIsAgainstWhatIsLeftThere) {
  floor();
  EXPECT_TRUE(says(beam(across), "梁に掛ける仕口"));
  // the beam at the edge has half the floor: nothing over, not evaluated until its joints are known
  EXPECT_EQ(beam(edge).at("status"), "not_evaluated");
  joints();
  EXPECT_EQ(beam(edge).at("status"), "within") << beam(edge).at("reason");
  json b = beam(across);
  EXPECT_EQ(b.at("spans")[0].at("ends").at("start").at("joint"), "beam");
  const double q = floorLoad(false) * 2000 * 4000 / 2 / 1000;  // kN
  json c = check(b, "shear", "long_always", "始端");
  const double qa = 1.1 / 3 * 1.8 * (100 * 200 * 200.0 / 240) / 1.5 / 1000;
  EXPECT_NEAR(c.at("value").get<double>(), q, 0.01);
  EXPECT_NEAR(c.at("allowable").get<double>(), qa, 2e-3);
  EXPECT_NEAR(c.at("ratio").get<double>(), q / qa, 0.005);
  EXPECT_NEAR(check(b, "shear", "short_snow", "終端").at("allowable").get<double>(), qa * (2.0 / 3 * 0.8) / (1.1 / 3), 2e-3);
  // on the posts, where the edge beams end too: which goes on is not known
  EXPECT_EQ(beam(girder).at("spans")[0].at("ends").at("start").at("joint"), "corner");
  // the person tells an end apart: over the post, and a metal at the other
  ok("set_beam_detail", {{"ends", {{"member:" + across + "/1/start", {{"section", true}}}, {"member:" + across + "/1/end", {{"hardware_kn", 20}, {"source", "仮の耐力"}}}}}});
  b = beam(across);
  EXPECT_NEAR(check(b, "shear", "long_always", "始端").at("allowable").get<double>(), 1.1 / 3 * 1.8 * 120 * 240 / 1.5 / 1000, 2e-3);
  EXPECT_NEAR(check(b, "shear", "long_always", "終端・金物").at("allowable").get<double>(), 11, 1e-9);
  EXPECT_NEAR(check(b, "shear", "short_snow", "終端・金物").at("allowable").get<double>(), 16, 1e-9);
  // a size for this depth goes before one for every depth; a joint wider than the beam is not taken
  ok("set_beam_detail", {{"ends", {{"member:" + across + "/1/start", {{"sizes", json::array({{{"b_mm", 50}, {"d_mm", 50}}, {{"depth_mm", 240}, {"ae_mm2", 9000}}})}, {"source", "仮"}}}}}});
  EXPECT_NEAR(check(beam(across), "shear", "long_always", "始端").at("allowable").get<double>(), 1.1 / 3 * 1.8 * 9000 / 1.5 / 1000, 1e-3);
  ok("set_beam_detail", {{"ends", {{"member:" + across + "/1/start", {{"sizes", json::array({{{"b_mm", 130}, {"d_mm", 50}}})}, {"source", "仮"}}}}}});
  EXPECT_TRUE(says(beam(across), "より大きい"));
}

// ---- the walls on the beams

TEST_F(Beam2, AWallWhoseEndHasNoPostUnderItBendsTheBeam) {
  floor();
  joints();
  ok("set_beam_detail", {{"notches", {{"beam_side", {{"loss", 0}, {"source", "仮"}}}, {"post_top", {{"loss", 0}, {"source", "仮"}}}}}});
  post(2000, 0, 3000, 5600);
  EXPECT_TRUE(says(beam(girder), "壁量計算の入力が無い"));
  walls(json::array({wall("a", "X", {0, 0}, {2000, 0}), wall("b", "X", {0, 4000}, {4000, 4000})}));
  json b = beam(girder);
  EXPECT_EQ(b.at("missing").size(), 0u) << b.at("missing").dump();
  const double pair = 2.5 * 1.96 * 2.8;  // kN: 13.72 at the middle of 4 m
  const json w = b.at("spans")[0].at("walls");
  EXPECT_NEAR(w.at("moment_knm").get<double>(), pair * 4 / 4, 1e-3);
  EXPECT_NEAR(w.at("shear_kn").get<double>(), pair / 2, 1e-3);
  const double z = 120.0 * 300 * 300 / 6;
  const double before = check(b, "bending", "long_always", "欠き取りの無い断面").at("value");
  const json c = check(b, "bending", "short_wall", "欠き取りの無い断面");
  EXPECT_NEAR(c.at("value").get<double>(), before + pair * 1e6 / z, 0.01);
  EXPECT_NEAR(c.at("allowable").get<double>(), 2.0 / 3 * 22.2, 1e-3);
  const double q = check(b, "shear", "long_always", "始端").at("value");
  EXPECT_NEAR(check(b, "shear", "short_wall", "始端").at("value").get<double>(), q + pair / 2, 0.01);
  EXPECT_NEAR(check(b, "shear", "short_wall", "中間部").at("allowable").get<double>(), 2.0 / 3 * 1.8 * 120 * 300 / 1.5 / 1000, 0.01);
  // the wall from post to post puts nothing in its beam
  EXPECT_NEAR(beam(other).at("spans")[0].at("walls").at("moment_knm").get<double>(), 0, 1e-9);
  // another calculation's strength, and the person's over it
  BeamDetailSources given;
  given.walls["a"] = {10, 6};
  given.wallSource = "別の計算";
  const auto moment = [&](const json& r) {
    for (const auto& x : r.at("beams"))
      if (x.at("id") == girder) return x.at("spans")[0].at("walls").at("moment_knm").get<double>();
    return -1.0;
  };
  EXPECT_NEAR(moment(json::parse(beamDetailChecks(m.document(), given))), 10 * 2.8, 1e-3);
  ok("set_beam_detail", {{"walls", {{"a", {{"plus_kn_m", 3}, {"minus_kn_m", 4}, {"source", "仮の値"}}}}}});
  EXPECT_NEAR(moment(json::parse(beamDetailChecks(m.document(), given))), 4 * 2.8, 1e-3);
}

TEST_F(Beam2, AWallOnABeamThatHangsOnAnotherReachesThatOne) {
  floor();
  joints();
  ok("set_beam_detail", {{"notches", {{"beam_side", {{"loss", 0}, {"source", "仮"}}}, {"post_top", {{"loss", 0}, {"source", "仮"}}}}}});
  walls(json::array({wall("c", "Y", {2000, 0}, {2000, 4000})}));
  // along the whole of the beam across: nothing in it, the pair's 13.72 kN on each girder's middle (up on one, down on the other)
  const double pair = 2.5 * 1.96 * 2.8;
  EXPECT_NEAR(beam(across).at("spans")[0].at("walls").at("moment_knm").get<double>(), 0, 1e-9);
  for (const auto& id : {girder, other}) {
    const json w = beam(id).at("spans")[0].at("walls");
    EXPECT_NEAR(w.at("moment_knm").get<double>(), pair * 4 / 4, 1e-3);
    EXPECT_NEAR(w.at("shear_kn").get<double>(), pair / 2, 1e-3);
    EXPECT_EQ(w.at("carried").size(), 2u);  // Y+ and Y-
  }
}

// Not every wall is told: a beam with a post on it, and the beam that carries that one, are not told to be within.
TEST_F(Beam2, WallsNotAllGivenLeaveTheBeamsOpen) {
  floor();
  joints();
  ok("set_beam_detail", {{"notches", {{"beam_side", {{"loss", 0}, {"source", "仮"}}}, {"post_top", {{"loss", 0}, {"source", "仮"}}}}}});
  post(2000, 2000, 3000, 5600);  // on the beam across, which the girders carry
  for (const auto& id : {across, girder, other}) EXPECT_TRUE(says(beam(id), "壁量計算の入力が無い")) << beam(id).at("missing").dump();
  EXPECT_FALSE(says(beam(edge), "壁量計算"));
  complete = false;
  walls(json::array({wall("b", "X", {0, 4000}, {4000, 4000})}));
  for (const auto& id : {across, girder, other}) EXPECT_TRUE(says(beam(id), "全部入れた"));
  complete = true;
  walls(json::array({wall("b", "X", {0, 4000}, {4000, 4000})}));
  for (const auto& id : {across, girder, other}) EXPECT_EQ(beam(id).at("missing").size(), 0u) << beam(id).at("missing").dump();
}

TEST_F(Beam2, ASingleBraceNeedsItsTwoWays) {
  floor();
  joints();
  post(2000, 0, 3000, 5600);
  json w = wall("a", "X", {0, 0}, {2000, 0}, "brace_45x90");
  w["bay_mm"] = 2000;
  walls(json::array({w}));
  EXPECT_TRUE(says(beam(girder), "壁 a")) << beam(girder).at("missing").dump();
  ok("set_beam_detail", {{"walls", {{"a", {{"plus_kn_m", 3}, {"minus_kn_m", 5}, {"source", "仮の値"}}}}}});
  EXPECT_FALSE(says(beam(girder), "壁 a"));
  EXPECT_NEAR(beam(girder).at("spans")[0].at("walls").at("moment_knm").get<double>(), 5 * 2.8, 1e-3);
}

// ---- the inputs

TEST_F(Beam2, TheInputsAreCheckedKeptAndUndone) {
  floor();
  refused({{"notches", {{"beam_side", {{"loss", 0.2}}}}}}, "出典");
  refused({{"notches", {{"beam_side", {{"loss", 0.2}, {"across_mm", 20}, {"down_mm", 100}, {"source", "仮"}}}}}}, "どちらか一方");
  refused({{"notches", {{"side", {{"loss", 0.2}, {"source", "仮"}}}}}}, "beam_side");
  refused({{"notch", json::object()}}, "notch");
  refused({{"joints", {{"beam", {{"sizes", json::array({{{"b_mm", 100}}})}, {"source", "仮"}}}}}}, "d_mm");
  refused({{"joints", {{"beam", {{"hardware_kn", 10}}}}}}, "出典");
  refused({{"ends", {{"member:none/1/start", {{"section", true}}}}}}, "member:");
  refused({{"ends", {{"member:" + girder + "/x/start", {{"section", true}}}}}}, "番号");
  refused({{"sag_limits", {{"floor", {{"long", {{"ratio", 200}}}}}, {"source", "仮"}}}}, "1/250");
  refused({{"sag_limits", {{"roof", {{"short_snow", {{"ratio", 150}}}}}, {"source", "仮"}}}}, "creep");
  refused({{"walls", {{"a", {{"plus_kn_m", 3}, {"source", "仮"}}}}}}, "minus_kn_m");
  const auto before = m.history().undoCount();
  const std::string empty = m.document().settings().projectOutline;
  joints();
  EXPECT_EQ(m.history().undoCount(), before + 1);
  ok("set_beam_detail", {{"notches", {{"post_top", {{"across_mm", 30}, {"down_mm", 90}}}}}, {"joints", {{"splice", nullptr}}}});
  const json in = ok("beam_detail_checks").at("input");
  EXPECT_EQ(in.at("joints").size(), 3u);
  EXPECT_TRUE(in.at("notches").contains("post_top"));
  const std::string path = testing::TempDir() + "beam2.sbr";
  ASSERT_TRUE(saveDocument(m.document(), path));
  Document read;
  ASSERT_TRUE(loadDocument(read, path));
  EXPECT_EQ(json::parse(beamDetailChecks(read)).at("input"), in);
  ASSERT_TRUE(m.undo());
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(m.document().settings().projectOutline, empty);
  // the lists narrowed
  EXPECT_EQ(ok("beam_detail_checks", {{"key", girder}}).at("beams").size(), 1u);
  EXPECT_EQ(ok("beam_detail_checks", {{"kind", "floor_beam"}}).at("beams").size(), 3u);
}

// The long-term numbers without a cut are check_beams' own.
TEST_F(Beam2, WithNothingCutTheBendingIsCheckBeams) {
  floor();
  const json now = all(), old = json::parse(allBeamChecks(m.document()));
  int compared = 0;
  for (const auto& b : old.at("beams")) {
    if (!b.contains("worst_span")) continue;
    for (const auto& r : now.at("beams"))
      if (r.at("id") == b.at("id")) {
        EXPECT_NEAR(check(r, "bending", "long_always", "欠き取りの無い断面").at("ratio").get<double>(), b.at("worst_span").at("bending").at("ratio").get<double>(), 0.006);
        ++compared;
      }
  }
  EXPECT_EQ(compared, 5);
}
