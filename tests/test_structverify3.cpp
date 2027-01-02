// Lane structverify3 (docs/lanes/structurecalc.md): the 許容応力度計算 against a calculation apart. The houses are made up here; the expected numbers are
// written out from the balance of forces (levers, areas of plan) and the net section's Z.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include <gp.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "LinkHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/BeamDetailCheck.h"
#include "sbr/doc/JointCheck.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PostCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct StructVerify3 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width = 120, double depth = 0) {
    Modeler::MemberSpec s;
    s.start = a, s.end = b, s.section.width = width, s.section.depth = depth > 0 ? depth : width, s.role = role, s.materialClass = "timber";
    if (std::abs(a.Z() - b.Z()) < 1e-6) s.up = gp::DZ(), s.anchor.up = 1;
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  void timber() {
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}}}}}});
    ok("set_member_check", {{"snow", {{"region", "general"}, {"depth_cm", 30}, {"source", "細則の例"}}}});
  }
  json checked(const std::string& id) {
    const json all = json::parse(allBeamChecks(m.document()));
    for (const auto& b : all.at("beams"))
      if (std::find(b.at("beams").begin(), b.at("beams").end(), json(id)) != b.at("beams").end()) return b;
    ADD_FAILURE() << "no beam " << id;
    return json::object();
  }
  json detail(const std::string& id) {
    const json all = json::parse(beamDetailChecks(m.document()));
    for (const auto& b : all.at("beams"))
      if (std::find(b.at("ids").begin(), b.at("ids").end(), json(id)) != b.at("ids").end()) return b;
    ADD_FAILURE() << "no beam " << id;
    return json::object();
  }
  static std::vector<double> places(const json& beam) {
    std::vector<double> at;
    for (const auto& s : beam.at("supports")) at.push_back(s.at("at_mm").get<double>());
    return at;
  }
};
}  // namespace

// A 片流れ 6,000 x 4,000 on three 登り梁 (x 0, 3000, 6000), a column under each and one between each pair. The middle 登り梁 has the roof halfway to its two
// neighbours and its columns half of that each; a column between two 登り梁 has none of it. (The roof went to the nearest 桁, all along it: a column under
// a 登り梁 was told half of what it holds, and was within.)
TEST_F(StructVerify3, TheColumnsUnderASlopedBeamHoldItsRoof) {
  constexpr double rise = 0.3, half = 90, eave = 400, side = 300;
  const double up = half * std::sqrt(1 + rise * rise);
  const auto roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}})}, {"kind", "shed"}, {"height", 3000 + 2 * up}, {"pitch", 3},
                                       {"eave", eave}, {"gable_eave", side}, {"fall", {0, -1}}}).at("id");
  ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  std::map<std::pair<int, int>, ObjectId> posts;
  for (const auto& [y, top] : {std::pair{0, 3000.0}, {4000, 4200.0}}) {
    for (int x : {0, 1500, 3000, 4500, 6000}) posts[{x, y}] = member("column", gp_Pnt(x, y, 540), gp_Pnt(x, y, top - 240));
    member("eave_beam", gp_Pnt(0, y, top), gp_Pnt(6000, y, top), 120, 240);
  }
  std::vector<ObjectId> sloped;
  for (double x : {0.0, 3000.0, 6000.0}) sloped.push_back(member("sloped_beam", {x, 0, 3000 + up}, {x, 4000, 4200 + up}, 120, 2 * half));
  timber();
  ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}}}});
  ok("set_seismic_inputs", {{"others", {{"roof_frame", {{"value", 5000}, {"source", "試験の仮の値"}}}}}});
  for (const auto& id : sloped) ASSERT_EQ(checked(id).at("status"), "within") << checked(id).dump();
  const auto snow = [&] {
    std::map<ObjectId, double> m2;
    for (const auto& c : columnAxials(m.document()).columns) {
      m2[c.id] = c.sum.snowM2;
      EXPECT_TRUE(c.missing.empty()) << json(c.missing).dump();
    }
    return m2;
  };
  const auto got = snow();
  const double deep = (4000 + 2 * eave) / 2 / 1000;                         // m of plan along the fall, to each end
  const double lever = side * side / 2 / 3000;                              // the けらば past the outer 登り梁 lifts the next one
  const double middle = (3000 - 2 * lever) / 1000 * deep, outer = (1500 + side + lever) / 1000 * deep;  // 7.13, 4.36 m2
  for (const int y : {0, 4000}) {
    EXPECT_NEAR(got.at(posts.at({3000, y})), middle, middle * 0.02) << y;
    for (const int x : {0, 6000}) { EXPECT_NEAR(got.at(posts.at({x, y})), outer, outer * 0.02) << x << " " << y; }
    for (const int x : {1500, 4500}) { EXPECT_NEAR(got.at(posts.at({x, y})), 0, 0.05) << x << " " << y; }
  }
  // what lies on one leaves it open, and then the columns under that roof too: never the old reading without a word
  member("purlin", {0, 2000, 3600 + 2 * up + 100}, {6000, 2000, 3600 + 2 * up + 100}, 105, 105);
  ASSERT_EQ(checked(sloped[1]).at("status"), "not_evaluated");
  for (const auto& c : columnAxials(m.document()).columns)
    if (c.id == posts.at({3000, 0})) { EXPECT_FALSE(c.missing.empty()); }
}

// The pull of a column on the end of a 跳ね出し: by the beam's lever 1 + a / L of it at the column it goes on over, and a / L the other way at the next one.
TEST_F(StructVerify3, AColumnOnAnOverhangPullsByTheBeamsLever) {
  ObjectId near1, far1, upper;
  for (double y : {0.0, 2000.0}) {
    const auto a = member("column", {0, y, 540}, {0, y, 2700}), b = member("column", {4000, y, 540}, {4000, y, 2700});
    member("floor_beam", {0, y, 3000}, {4900, y, 3000}, 120, 300);
    member("column", {0, y, 3000}, {0, y, 5700});
    const auto c = member("column", {4900, y, 3000}, {4900, y, 5700});
    member("roof_beam", {0, y, 6000}, {4900, y, 6000}, 120, 300);
    if (y == 0) far1 = a, near1 = b, upper = c;
  }
  timber();
  const ColumnAxials made = columnAxials(m.document());
  const auto it = std::find_if(made.stands.begin(), made.stands.end(), [&](const ColumnStand& s) { return s.id == upper; });
  ASSERT_NE(it, made.stands.end());
  EXPECT_FALSE(it->guessed);
  ASSERT_EQ(it->on.size(), 2U);
  for (const auto& s : it->on) {
    EXPECT_TRUE(s.id == near1 || s.id == far1);
    EXPECT_NEAR(s.share, s.id == near1 ? 4900.0 / 4000 : -900.0 / 4000, 1e-6);  // 1.225, -0.225
  }
  // 5 kN/m over 2.7 m pushed so that the upper column is pulled: 13.5 x B 0.5 of it
  PullColumn lowFar, lowNear, high;
  lowFar.storey = 1, lowNear.storey = 1, lowNear.x = 4000, high.storey = 2, high.x = 4900, high.corner = false;
  high.dir[0] = PullDirection{{5, 5}, {0, 0}, 2.7};
  const std::vector<PullColumn> columns{lowFar, lowNear, high};
  const PullPaths plain = pullPaths(columns), levers = pullPaths(columns, {{}, {}, {{0, -0.225}, {1, 1.225}}});
  EXPECT_FALSE(plain.lost.empty());
  EXPECT_TRUE(levers.lost.empty());
  const std::map<int, double> none[2];
  const PullFactors f;
  const double own = 5 * 2.7 * f.b;
  const auto foot = [&](std::size_t i) {
    std::pair<double, double> both{1e300, -1e300};
    for (const auto& c : pullCases(columns, levers, i, f, none)) both = {std::min(both.first, c.upperKn), std::max(both.second, c.upperKn)};
    return both;
  };
  EXPECT_NEAR(foot(1).second, 1.225 * own, 1e-9);
  EXPECT_NEAR(foot(0).second, 0.225 * own, 1e-9);  // pulled when the other is pressed
}

// The front beam of a 跳ね出し lies on the tips of two beams that reach out past their columns, and is as long as they are: they hold it. (Neither held the
// other: what stood on the corner was on no beam's end.)
TEST_F(StructVerify3, TheFrontBeamIsHeldByTheTipsOfBeamsAsLongAsItself) {
  std::vector<ObjectId> sides;
  for (double x : {0.0, 5000.0}) {
    for (double y : {1000.0, 5000.0}) member("column", {x, y, 540}, {x, y, 2760});
    sides.push_back(member("rim_beam", {x, 0, 3000}, {x, 5000, 3000}, 120, 240));
  }
  const auto front = member("rim_beam", {0, 0, 3000}, {5000, 0, 3000}, 120, 240);
  member("rim_beam", {0, 5000, 3000}, {5000, 5000, 3000}, 120, 240);
  const auto post = member("column", {2500, 0, 3000}, {2500, 0, 5700});
  timber();
  const json f = checked(front);
  ASSERT_EQ(places(f).size(), 2U) << f.dump();
  for (const auto& s : f.at("supports")) EXPECT_TRUE(s.at("on") == sides[0] || s.at("on") == sides[1]) << f.dump();
  for (const auto& id : sides) {
    const auto at = places(checked(id));
    ASSERT_EQ(at.size(), 2U) << checked(id).dump();
    EXPECT_NEAR(at[0], 1000, 1);
    EXPECT_NEAR(at[1], 5000, 1);
  }
  // a column at the front's middle: half to each tip, and 5000 / 4000 of that to the column there
  const ColumnAxials made = columnAxials(m.document());
  const auto it = std::find_if(made.stands.begin(), made.stands.end(), [&](const ColumnStand& s) { return s.id == post; });
  ASSERT_NE(it, made.stands.end());
  ASSERT_EQ(it->on.size(), 4U);
  for (const auto& s : it->on) EXPECT_NEAR(s.share, s.y < 2000 ? 0.625 : -0.125, 1e-6) << s.x << " " << s.y;
}

// A short 持ち出し whose moment is 0.12 of the span's, and a deep ほぞ穴 over the last post: what is left there is 0.24 of Z, so it bends half as much as the
// span does, and is looked at. Without the cut's size it waits. (Under 0.3 of the span's moment the root was left out, whatever was cut.)
TEST_F(StructVerify3, TheRootOfAShortOverhangIsLookedAtByWhatIsLeftOfIt) {
  constexpr double past = 700, span = 4000, b = 120, h = 300, wide = 100, down = 240;
  ObjectId beam;
  for (double y : {0.0, 2000.0}) {
    for (double x : {0.0, span}) member("column", {x, y, 540}, {x, y, 3000 - h});
    const auto one = member("floor_beam", {0, y, 3000}, {span + past, y, 3000}, b, h);
    if (y == 0) beam = one;
  }
  timber();
  ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}}}});
  const auto src = [](json j) { return j["source"] = "計算テストの仮の値", j; };
  const auto cuts = [&](bool known) {
    json notches = {{"beam_side", src({{"across_mm", 15}, {"down_mm", 150}})}, {"bolt", src({{"diameter_mm", 0}})}};
    notches["post_top"] = known ? src({{"across_mm", wide}, {"down_mm", down}}) : json(nullptr);
    ok("set_beam_detail", {{"notches", notches}, {"joints", {{"beam", src({{"hardware_kn", 25}})}, {"through_column", src({{"hardware_kn", 25}})}, {"splice", src({{"hardware_kn", 25}})}, {"corner", src({{"hardware_kn", 25}})}}}});
  };
  cuts(true);
  const json d = detail(beam);
  double moment = 0, most = 0;
  for (const auto& s : beamSpanForces(m.document(), std::nullopt))
    if (s.id == d.at("id")) moment = s.pastMomentNmm[1], most = s.momentNmm;
  ASSERT_GT(moment, 0.05 * most);
  ASSERT_LT(moment, 0.3 * most);
  const double a1 = b * (h - down), a2 = (b - wide) * down, c1 = (h - down) / 2, c2 = h - down / 2, y = (a1 * c1 + a2 * c2) / (a1 + a2);  // flange and web, from the top
  const double i = b * std::pow(h - down, 3) / 12 + a1 * std::pow(y - c1, 2) + (b - wide) * std::pow(down, 3) / 12 + a2 * std::pow(c2 - y, 2), z = i / std::max(y, h - y);
  EXPECT_NEAR(z / (b * h * h / 6), 0.238, 0.002);
  bool seen = false;
  for (const auto& c : d.at("spans")[0].at("checks"))
    if (c.at("what") == "bending" && c.at("case") == "long_always" && c.at("where").get<std::string>().find("付け根") != std::string::npos) {
      seen = true;
      EXPECT_NEAR(c.at("value").get<double>(), moment / z, moment / z * 0.005) << c;
    }
  EXPECT_TRUE(seen) << d.dump().substr(0, 2500);
  cuts(false);
  EXPECT_EQ(detail(beam).at("status"), "not_evaluated");
  EXPECT_NE(detail(beam).at("missing").dump().find("欠き取り"), std::string::npos) << detail(beam).at("missing");
}

// The same overhang on a beam it lies over (渡りあご): the cut in its foot there is asked for, and is taken off the root.
TEST_F(StructVerify3, AnOverhangOverABeamAsksForTheCutInItsFoot) {
  for (double x : {0.0, 4000.0}) {
    for (double y : {0.0, 2000.0}) member("column", {x, y, 540}, {x, y, 2460});
    member("floor_beam", {x, 0, 2700}, {x, 2000, 2700}, 120, 240);
  }
  ObjectId beam;
  for (double y : {600.0, 1400.0}) {
    const auto one = member("floor_beam", {0, y, 3000}, {5000, y, 3000}, 120, 300);
    if (y == 600) beam = one;
  }
  timber();
  ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}}}});
  const json open = detail(beam);
  EXPECT_EQ(open.at("status"), "not_evaluated");
  EXPECT_NE(open.at("missing").dump().find("渡りあご"), std::string::npos) << open.at("missing");
  ok("set_beam_detail", {{"notches", {{"crossing", {{"down_mm", 60}, {"source", "計算テストの仮の値"}}}}}});
  double moment = 0;
  for (const auto& s : beamSpanForces(m.document(), std::nullopt))
    if (s.id == open.at("id")) moment = s.pastMomentNmm[1];
  ASSERT_GT(moment, 0);
  bool seen = false;
  const json cut = detail(beam);
  for (const auto& c : cut.at("spans")[0].at("checks"))
    if (c.at("what") == "bending" && c.at("case") == "long_always" && c.at("where").get<std::string>().find("付け根") != std::string::npos) {
      seen = true;
      EXPECT_NEAR(c.at("value").get<double>(), moment / (120.0 * 240 * 240 / 6), moment / (120.0 * 240 * 240 / 6) * 0.005) << c;
    }
  EXPECT_TRUE(seen) << cut.dump().substr(0, 2000);
}

// A wall inside the house with no column on its line: its end's pull goes to the columns of the lines on both sides of it, and both wait (one did).
TEST_F(StructVerify3, AWallsLooseEndOnNoColumnsLineStopsTheColumnsOnBothSides) {
  const auto made = m.generateFrame(json{{"inputs", {{"x_bays", 4}, {"y_bays", 2}, {"braces", json::array()}}}}.dump());
  ASSERT_TRUE(made) << made.error();
  const auto floor = [](std::string id, double weight) {
    return json{{"id", id}, {"name", id + "階"}, {"area_m2", 6.62}, {"weight_kn", weight}, {"wind_x_m2", 10}, {"wind_y_m2", 10}, {"walls_complete", true}, {"plan", {{"x", {0, 3640}}, {"y", {0, 1820}}}}};
  };
  const json wall = {{"id", "loose"}, {"floor", "1"}, {"direction", "X"}, {"spec", "plywood_n50_150"}, {"start", {910, 800}}, {"end", {1820, 800}}, {"height_mm", 2800}, {"verified", true}};
  ASSERT_TRUE(m.setWallCalculation(json{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力（実建物ではない）"},
                                        {"floors", {floor("1", 60), floor("2", 30)}}, {"walls", {wall}}}.dump()));
  const json r = json::parse(api.execute(json{{"command", "column_joint_checks"}, {"args", json::object()}}.dump())).at("result");
  const auto waits = [&](double x, double y) {
    for (const auto& c : r.at("columns"))
      if (c.at("storey") == 1 && std::hypot(c.at("at")[0].get<double>() - x, c.at("at")[1].get<double>() - y) < 1) return c.dump().find("loose") != std::string::npos;
    return false;
  };
  for (const double y : {0.0, 1820.0}) { EXPECT_TRUE(waits(910, y)) << y << " " << r.dump().substr(0, 1500); }
  EXPECT_FALSE(waits(3640, 0));
}

// A 小屋梁 whose far end nothing holds: what the column at its near end takes of it can not be told (all of it went to the column nearest its middle,
// and the near one was within with nothing of it). The same when a beam holds that end: the columns under that beam.
TEST_F(StructVerify3, TheSupportThatIsReadUnderABeamWithOnlyOneIsOpenToo) {
  const auto at = [&](double x, double y) { return member("column", {x, y, 540}, {x, y, 2700}); };
  const auto own = at(0, 0), under1 = at(0, 3000), under2 = at(0, 5000), away = at(0, 8000), middle = at(2000, 4600);
  member("floor_beam", {0, 0, 2940}, {4000, 0, 2940}, 120, 240);        // on a column, its far end on nothing
  member("girder", {0, 3000, 2940}, {0, 5000, 2940}, 120, 240);         // holds the next one's near end
  member("floor_beam", {60, 4000, 2940}, {4000, 4000, 2940}, 120, 240);
  const auto far = at(4000, 8000);
  member("floor_beam", {0, 8000, 2940}, {4000, 8000, 2940}, 120, 240);  // held at both ends
  timber();
  std::map<ObjectId, std::vector<std::string>> missing;
  for (const auto& c : columnAxials(m.document()).columns) missing[c.id] = c.missing;
  const auto open = [&](const ObjectId& id) {
    return std::any_of(missing.at(id).begin(), missing.at(id).end(), [](const std::string& s) { return s.find("支えが読めず") != std::string::npos; });
  };
  for (const auto& id : {own, under1, under2, middle}) { EXPECT_TRUE(open(id)) << json(missing.at(id)).dump(); }
  for (const auto& id : {away, far}) { EXPECT_FALSE(open(id)) << json(missing.at(id)).dump(); }
}

// The weight of the roof's own timbers, not given: the beams and the earthquake were open, the columns under those beams within with it left out. Only
// what those beams stand on: a column under a floor beam alone has none of it.
TEST_F(StructVerify3, TheColumnsUnderARoofBeamOfNoWeightAreOpen) {
  std::vector<ObjectId> roof, floor;
  for (const double x : {0.0, 3000.0}) roof.push_back(member("column", {x, 0, 540}, {x, 0, 2700})), floor.push_back(member("column", {x, 4000, 540}, {x, 4000, 2700}));
  member("roof_beam", {0, 0, 2940}, {3000, 0, 2940}, 120, 240);
  member("floor_beam", {0, 4000, 2940}, {3000, 4000, 2940}, 120, 240);
  timber();
  const auto read = [&] {
    std::map<ObjectId, std::pair<bool, double>> out;  // (the weight is asked for, G)
    for (const auto& c : columnAxials(m.document()).columns)
      out[c.id] = {std::any_of(c.missing.begin(), c.missing.end(), [](const std::string& s) { return s.find("小屋組の横架材") != std::string::npos; }), c.sum.g};
    return out;
  };
  const auto before = read();
  for (const auto& id : roof) { EXPECT_TRUE(before.at(id).first); }
  for (const auto& id : floor) { EXPECT_FALSE(before.at(id).first); }
  ok("set_seismic_inputs", {{"others", {{"roof_frame", {{"value", 5000}, {"source", "試験の仮の値"}}}}}});
  const auto after = read();
  for (const auto& id : roof) {
    EXPECT_FALSE(after.at(id).first);
    EXPECT_NEAR(after.at(id).second - before.at(id).second, 5000 * 0.12 * 0.24 * 3.0 / 2, 1);  // 216 N: half of 5 kN/m3 of it
  }
}
