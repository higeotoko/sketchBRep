// Lane structaudit2 (wall): 鉛直構面, a second look by another hand: walls the word of a person counts and the model does not have (twice in one
// place, over a door, where no column is), and values that cannot be so. The houses and the values are made up here.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/WallLineCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct StructAudit2Wall : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static json wall(std::string id, std::string floor, std::string direction, json start, json end, std::string spec = "plywood_n50_150", double height = 2800) {
    return {{"id", id}, {"floor", floor}, {"direction", direction}, {"spec", spec}, {"start", start}, {"end", end}, {"height_mm", height}, {"verified", true}};
  }
  static json storey(std::string id, double area = 48) {
    return {{"id", id}, {"name", id + "階"}, {"area_m2", area}, {"weight_kn", 100}, {"wind_x_m2", 12}, {"wind_y_m2", 12},
            {"walls_complete", true}, {"plan", {{"x", {0, 8000}}, {"y", {0, 6000}}}}};
  }
  void walls(json list, json floors = json::array()) {
    if (floors.empty()) floors.push_back(storey("1"));
    ok("set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
                                            {"floors", floors}, {"walls", list}}}});
  }
  // 8 m x 6 m: X walls on y = 0 and y = 6 m, Y walls on x = 0 and x = 8 m.
  static json four(const std::string& floor = "1") {
    return json::array({wall(floor + "a", floor, "X", {0, 0}, {4000, 0}), wall(floor + "b", floor, "X", {0, 6000}, {4000, 6000}),
                        wall(floor + "c", floor, "Y", {0, 0}, {0, 3000}), wall(floor + "d", floor, "Y", {8000, 0}, {8000, 3000})});
  }
  static json both() {
    json list = four("1");
    for (const auto& w : four("2")) list.push_back(w);
    return list;
  }
  static json forces(double qe, double qw = 1) {
    return {{"center", {{"x_mm", 4000}, {"y_mm", 3000}, {"source", "仮"}}}, {"qe_kn", qe}, {"qe_source", "仮"}, {"qwx_kn", qw}, {"qwy_kn", qw}, {"qw_source", "仮"}};
  }
  static json inputs(json storeys) { return {{"drift", {{"board_brace", 100}, {"source", "仮"}}}, {"storeys", storeys}}; }
  json check(const json& in) {
    ok("set_wall_line_inputs", {{"inputs", in}});
    return ok("check_wall_lines");
  }
  static json by(const json& list, const char* key, const json& value) {
    for (const auto& e : list)
      if (e.at(key) == value) return e;
    ADD_FAILURE() << "no " << value << " in " << list.dump().substr(0, 500);
    return json::object();
  }
  static bool told(const json& list, const std::string& text) { return list.dump().find(text) != std::string::npos; }
  void member(const char* role, gp_Pnt a, gp_Pnt b, double width = 105, double depth = 105) {
    Modeler::MemberSpec s;
    s.start = a, s.end = b, s.section.width = width, s.section.depth = depth, s.role = role, s.materialClass = "timber";
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
  }
  // A column under both ends of each of the four walls.
  void posts(double low, double high) {
    for (const auto& [x, y] : std::vector<std::pair<double, double>>{{0, 0}, {4000, 0}, {0, 6000}, {4000, 6000}, {0, 3000}, {8000, 0}, {8000, 3000}})
      member("column", {x, y, low}, {x, y, high});
  }
};
}  // namespace

// The same wall put in twice, 1 mm off, was two walls: twice the strength.
TEST_F(StructAudit2Wall, AWallTwiceInOnePlaceIsNotTwoWalls) {
  json list = four();
  walls(list);
  EXPECT_EQ(check(inputs({{"1", forces(12)}})).at("status"), "within");
  list.push_back(wall("again", "1", "X", {0, 1}, {4000, 1}));
  walls(list);
  const json r = ok("check_wall_lines");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_TRUE(told(r.at("missing"), "重複"));
  // another wall a metre off is another wall
  list.back() = wall("again", "1", "X", {0, 1000}, {4000, 1000});
  walls(list);
  EXPECT_EQ(ok("check_wall_lines").at("status"), "within");
}

// A sheet wall with a door in its interval was counted for its whole length.
TEST_F(StructAudit2Wall, AWallOfSheetsWithADoorInItIsNotCounted) {
  ASSERT_TRUE(m.setLevels({{"", "GL", -500}, {"", "1FL", 0}}));
  walls(four());
  const json in = inputs({{"1", forces(12)}});
  const std::string host = ok("create_wall", {{"points", {{0, 0}, {8000, 0}}}, {"type", "exterior_siding"}, {"base", 0}, {"height", 2800}}).at("ids")[0];
  // The other sides drawn too: with some walls drawn, a bearing wall with none at it is not counted (lane wallmove1).
  ok("create_wall", {{"points", {{8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 0}, {"height", 2800}});
  EXPECT_EQ(check(in).at("status"), "within");
  ok("place_openings", {{"host", host}, {"face_normal", {0, -1, 0}}, {"at", {6000, 0, 1000}}, {"width", 900}, {"height", 2000}, {"sill", 0}});
  EXPECT_EQ(ok("check_wall_lines").at("status"), "within");  // beside the wall
  ok("place_openings", {{"host", host}, {"face_normal", {0, -1, 0}}, {"at", {2000, 0, 1000}}, {"width", 900}, {"height", 2000}, {"sill", 0}});
  const json r = ok("check_wall_lines");
  EXPECT_EQ(by(r.at("walls"), "id", "1a").at("status"), "not_evaluated");
  EXPECT_EQ(by(r.at("walls"), "id", "1b").at("status"), "evaluated");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_TRUE(told(r.at("missing"), "開口"));
}

// A wall where the frame has no column is not taken on the word alone; a model with no columns keeps the word.
TEST_F(StructAudit2Wall, AWallWhereTheFrameHasNoColumnIsNotCounted) {
  ASSERT_TRUE(m.setLevels({{"", "GL", -500}, {"", "1FL", 0}}));
  json list = four();
  list.push_back(wall("ghost", "1", "X", {1500, 3000}, {3500, 3000}));
  walls(list);
  const json in = inputs({{"1", forces(12)}});
  EXPECT_EQ(check(in).at("status"), "within");
  posts(0, 2700);
  json r = ok("check_wall_lines");
  EXPECT_EQ(by(r.at("walls"), "id", "ghost").at("status"), "not_evaluated");
  EXPECT_EQ(by(r.at("walls"), "id", "1a").at("status"), "evaluated") << r.dump().substr(0, 2000);
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_TRUE(told(r.at("missing"), "両端の柱"));
  member("column", {1500, 3000, 0}, {1500, 3000, 2700});  // one end: counted, told
  r = ok("check_wall_lines");
  EXPECT_EQ(r.at("status"), "within");
  EXPECT_TRUE(told(r.at("assumptions"), "片方の端"));
}

// 「どの端の下にも柱がある」 against a model whose lower storey has none there: Ck was 1.
TEST_F(StructAudit2Wall, UpperWallsSaidToStandOnPostsAreLookedAtInTheModel) {
  ASSERT_TRUE(m.setLevels({{"", "GL", -500}, {"", "1FL", 0}, {"", "2FL", 2900}}));
  posts(0, 2700);
  json list = both();
  const json floors = json::array({storey("1"), storey("2")});
  json in = inputs({{"1", forces(12)}, {"2", forces(6)}});
  in["upper_on_posts"] = {{"checked", true}, {"basis", "仮"}};
  walls(list, floors);
  EXPECT_EQ(check(in).at("status"), "within");
  list.push_back(wall("mid", "2", "X", {1000, 2000}, {3000, 2000}));
  walls(list, floors);
  const json r = ok("check_wall_lines");
  EXPECT_EQ(by(r.at("walls"), "id", "mid").at("status"), "not_evaluated");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_TRUE(told(r.at("missing"), "upper_on_posts"));
}

// The middle of the plan's rectangle is not the middle of an L, nor of a storey with a smaller one to one side of it.
TEST_F(StructAudit2Wall, ThePlansMiddleIsNoCentreOfAnLOrOfAStoreySetAside) {
  walls(four());
  json in = inputs({{"1", forces(12)}});
  in["storeys"]["1"]["center"] = {{"plan", true}};
  EXPECT_EQ(check(in).at("status"), "within");
  walls(four(), json::array({storey("1", 36)}));
  json r = ok("check_wall_lines");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_TRUE(told(r.at("missing"), "平面の中心と見る事はできません"));
  json upper = storey("2", 24);
  upper["plan"]["y"] = {0, 3000};
  walls(four(), json::array({storey("1"), upper}));
  r = ok("check_wall_lines");
  EXPECT_TRUE(r.at("storeys")[0].at("center").is_null());
  EXPECT_NE(r.at("status"), "within");
}

// 令第88条: a storey's shear holds the storeys' over it.
TEST_F(StructAudit2Wall, AStoreyTakesNoLessThanTheOneOverIt) {
  walls(both(), json::array({storey("1"), storey("2")}));
  json in = inputs({{"1", forces(6)}, {"2", forces(9)}});
  in["upper_on_posts"] = {{"checked", true}, {"basis", "仮"}};
  json r = check(in);
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_TRUE(told(r.at("missing"), "層せん断力です"));
  in["storeys"]["1"] = forces(12, 1);
  EXPECT_EQ(check(in).at("status"), "within");
  in["storeys"]["2"] = forces(9, 3);  // the wind
  r = check(in);
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_TRUE(told(r.at("missing"), "qwx_kn"));
}

// The person's value under the one worked out: taken first as before, and told.
TEST_F(StructAudit2Wall, AValueUnderTheOneWorkedOutIsTold) {
  walls(four());
  check(inputs({{"1", forces(1.2)}}));
  StoreyForce f;
  f.floor = "1", f.qeKn = 12.0, f.qwxKn = 1.0, f.qwyKn = 1.0, f.source = "別の計算";
  EXPECT_TRUE(told(json::parse(wallLineChecks(m.document(), {f})).at("assumptions"), "地震力の入力の値"));
  f.qeKn = 1.2;
  EXPECT_FALSE(told(json::parse(wallLineChecks(m.document(), {f})).at("assumptions"), "地震力の入力の値"));
}

// 筋かい in two bays of one wall: the narrow one was hidden by the wide one, and a bay_mm wider than the frame's lessened αh too little.
TEST_F(StructAudit2Wall, TheNarrowestBracedBayCounts) {
  ASSERT_TRUE(m.setLevels({{"", "GL", -500}, {"", "1FL", 0}}));
  for (const double x : {0.0, 910.0, 1820.0, 2275.0, 4095.0}) member("column", {x, 0, 0}, {x, 0, 3250});
  const auto brace = [&](double from, double to) { member("brace", {from, 0, 50}, {to, 0, 3200}, 45, 90); };
  brace(0, 910), brace(910, 1820), brace(1820, 2275), brace(2275, 4095);
  const auto lone = [&](double from, double to, double height, double bay) {
    json w = wall("w", "1", "X", {from, 0}, {to, 0}, "brace_45x90", height);
    if (bay > 0) w["bay_mm"] = bay;
    walls(json::array({w}));
    json in = inputs({{"1", forces(12)}});
    in["braces"] = {{"brace_45x90", {{"compression", 2.2}, {"tension", 1.8}, {"source", "仮"}}}};
    in["brace_length"] = {{"standard_mm", 9000}, {"compression_exponent", 2}, {"tension_exponent", 1}, {"source", "仮"}};
    return by(check(in).at("walls"), "id", "w");
  };
  EXPECT_EQ(lone(0, 1820, 3100, 0).at("status"), "evaluated");
  EXPECT_TRUE(told(lone(1820, 4095, 3100, 0).at("reasons"), "90 cm 未満"));
  EXPECT_EQ(lone(0, 1820, 3600, 910).at("status"), "evaluated");
  lone(0, 1820, 3600, 1820);
  const json quantity = by(ok("check_wall_quantity").at("walls"), "id", "w");
  EXPECT_EQ(quantity.at("status"), "not_evaluated");
  EXPECT_TRUE(told(quantity.at("reasons"), "bay_mm"));
}

// 筋かい the frame has: one that leans the other way than the input says, and one no wall counts.
TEST_F(StructAudit2Wall, TheFramesOwnBracesAreLookedAt) {
  ASSERT_TRUE(m.setLevels({{"", "GL", -500}, {"", "1FL", 0}}));
  for (const double x : {0.0, 910.0, 1820.0}) member("column", {x, 0, 0}, {x, 0, 2700});
  member("brace", {0, 0, 50}, {910, 0, 2650}, 45, 90);  // rises to +
  walls(json::array({wall("w", "1", "X", {0, 0}, {910, 0}, "brace_45x90", 2700)}));
  json in = inputs({{"1", forces(12)}});
  in["braces"] = {{"brace_45x90", {{"compression", 2.2}, {"tension", 1.8}, {"source", "仮"}}}};
  in["brace_length"] = {{"standard_mm", 9000}, {"compression_exponent", 2}, {"tension_exponent", 1}, {"source", "仮"}};
  json r = check(in);
  EXPECT_EQ(by(r.at("walls"), "id", "w").at("status"), "evaluated") << r.dump().substr(0, 2000);
  EXPECT_FALSE(told(r.at("assumptions"), "数えている耐力壁に入っていません"));
  in["walls"] = {{"w", {{"lean", "plus"}}}};
  EXPECT_EQ(by(check(in).at("walls"), "id", "w").at("status"), "evaluated");
  in["walls"]["w"]["lean"] = "minus";
  r = check(in);
  EXPECT_EQ(by(r.at("walls"), "id", "w").at("status"), "not_evaluated");
  EXPECT_TRUE(told(r.at("missing"), "逆です"));
  member("brace", {910, 0, 50}, {1820, 0, 2650}, 45, 90);
  EXPECT_TRUE(told(ok("check_wall_lines").at("assumptions"), "数えている耐力壁に入っていません"));
}

// height_mm against the columns at the wall's ends: 1500 where they are 2700 made the wall stiffer; a 下屋's low wall has low columns.
TEST_F(StructAudit2Wall, AWallsHeightIsHeldAgainstItsColumns) {
  ASSERT_TRUE(m.setLevels({{"", "GL", -500}, {"", "1FL", 0}}));
  json list = four();
  walls(list);
  const json in = inputs({{"1", forces(12)}});
  EXPECT_TRUE(told(check(in).at("assumptions"), "モデルに柱が無い"));
  posts(0, 2700);
  for (const double x : {1000.0, 3000.0}) member("column", {x, 3000, 0}, {x, 3000, 2000});
  list.push_back(wall("lean", "1", "X", {1000, 3000}, {3000, 3000}, "plywood_n50_150", 2050));
  walls(list);
  json r = ok("check_wall_lines");
  EXPECT_EQ(r.at("status"), "within") << r.dump().substr(0, 2000);
  EXPECT_FALSE(told(r.at("assumptions"), "柱の長さと比べて"));
  list[0]["height_mm"] = 1500;
  walls(list);
  r = ok("check_wall_lines");
  EXPECT_EQ(by(r.at("walls"), "id", "1a").at("status"), "not_evaluated");
  EXPECT_EQ(by(r.at("walls"), "id", "lean").at("status"), "evaluated");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_TRUE(told(r.at("missing"), "入力 1500mm") && told(r.at("missing"), "モデル 2700mm")) << r.at("missing").dump();
  // a 筋かい: the wall calculation itself, for the reduction over 3200 mm
  for (const double x : {5000.0, 5910.0}) member("column", {x, 3000, 0}, {x, 3000, 3600});
  member("brace", {5000, 3000, 50}, {5910, 3000, 3550}, 45, 90);
  const auto tall = [&](double height) {
    json w = wall("tall", "1", "X", {5000, 3000}, {5910, 3000}, "brace_45x90", height);
    w["bay_mm"] = 910;
    walls(json::array({w}));
    return by(ok("check_wall_quantity").at("walls"), "id", "tall");
  };
  EXPECT_EQ(tall(3700).at("status"), "evaluated");
  EXPECT_EQ(tall(3100).at("status"), "not_evaluated");
  EXPECT_TRUE(told(tall(3100).at("reasons"), "3600mm"));
  // a column on up to the ridge is cut by the beam over the wall
  member("roof_beam", {5000, 3000, 3000}, {5910, 3000, 3000}, 105, 105);
  EXPECT_EQ(tall(3100).at("status"), "evaluated");
}

// 告示1100号 第四 ただし書き on the person's 偏心率, where the app's own says otherwise. X walls: Σ D (4 + 4) on y = 0 and 6 m, Y (3 + 3) on x = 0 and 8 m:
// re = √((8·9 + 6·16) / 8) = √21 m for X.
TEST_F(StructAudit2Wall, ThePersonsEccentricityIsHeldAgainstTheAppsOwn) {
  json calc = {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"}, {"floors", json::array({storey("1")})}, {"walls", four()}};
  const auto row = [&](double centre, double ratio) {
    json rows = json::array();
    for (const char* direction : {"X", "Y"}) rows.push_back({{"floor", "1"}, {"direction", direction}, {"ratio", ratio}});
    calc["eccentricity"] = {{"checked", true}, {"basis", "仮の計算書"}, {"rows", rows}};
    ok("set_wall_calculation", {{"inputs", calc}});
    json f = forces(12);
    if (centre > 0) f["center"]["y_mm"] = centre;
    else f.erase("center");
    ok("set_wall_line_inputs", {{"inputs", inputs({{"1", f}})}});
    const json made = ok("check_wall_quantity");
    return by(made.at("quarter_balance"), "direction", "X");
  };
  EXPECT_TRUE(row(3000, 0.05).contains("exempt"));
  json r = row(4600, 0.1);  // the app's 1.6 / √21 = 0.349
  EXPECT_FALSE(r.contains("exempt"));
  EXPECT_NE(r.at("status"), "pass");
  EXPECT_TRUE(told(r.at("reasons"), "0.349")) << r.at("reasons").dump();
  EXPECT_FALSE(row(3500, 0.05).contains("exempt"));  // 0.109
  EXPECT_TRUE(row(3500, 0.1).contains("exempt"));
  r = row(0, 0.05);  // no 重心: nothing to hold it against, told
  EXPECT_TRUE(r.contains("exempt"));
  EXPECT_TRUE(told(r.at("eccentricity_note"), "比べていません"));
  // the 鉛直構面 chapter still answers (the two ask each other once)
  EXPECT_TRUE(ok("check_wall_lines").contains("storeys"));
}

// 四分割: the plan 8 x 6 m with a corner gone (36 of 48 m2). The Y = 0 side has 4 m of wall, the other 8 m: 0.5 by the rectangle, but the other side
// may be half as large: 0.25.
TEST_F(StructAudit2Wall, TheSidePartsOfAnLAreAskedFor) {
  const json list = json::array({wall("a", "1", "X", {0, 0}, {1000, 0}), wall("b", "1", "X", {0, 6000}, {2000, 6000}), wall("c", "1", "Y", {0, 0}, {0, 1000}),
                                 wall("d", "1", "Y", {8000, 0}, {8000, 1000})});
  const auto side = [&](double area, json given) {
    json floor = storey("1", area);
    floor["lw_cm_m2"] = 60, floor["lw_source"] = "仮";
    if (!given.is_null()) floor["side_areas_m2"] = given;
    walls(list, json::array({floor}));
    const json made = ok("check_wall_quantity");
    for (const auto& r : made.at("quarter_balance"))
      if (r.at("direction") == "X") return r;
    return json::object();
  };
  EXPECT_EQ(side(48, nullptr).at("status"), "pass");  // 0.5
  const json r = side(36, nullptr);
  EXPECT_EQ(r.at("status"), "not_evaluated") << r.dump();
  EXPECT_TRUE(told(r.at("reasons"), "side_areas_m2"));
  EXPECT_EQ(side(36, {{"X", {12, 6}}, {"Y", {12, 9}}}).at("status"), "fail");  // 0.25
}
