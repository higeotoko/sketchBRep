// Lane grade1 (docs/lanes/grade1.md): 耐震等級（倒壊等防止）2・3 and 耐風等級 2 by 評価方法基準's 壁量等による方法. Two made-up houses
// worked by hand (the working is in the record), and the tables of the notice row by row.
#include <gtest/gtest.h>

#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/SeismicGrade.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
const char* kFake = "計算テストの仮の値";

struct Grade1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  int walls = 0;
  json run(const std::string& command, const json& args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  std::string refused(const json& inputs) {
    const json r = run("seismic_grade", {{"inputs", inputs}});
    EXPECT_FALSE(r.value("ok", true)) << inputs.dump();
    return r.value("error", std::string());
  }
  // 1 m of 構造用合板 (壁倍率 2.5) from `from`, on the line `at`.
  json wall(const char* floor, const char* direction, double at, double from, const char* spec = "plywood_n50_150") {
    const bool x = std::string(direction) == "X";
    return {{"id", "w" + std::to_string(++walls)}, {"floor", floor}, {"direction", direction}, {"spec", spec}, {"height_mm", 2700}, {"verified", true},
            {"start", x ? json{from, at} : json{at, from}}, {"end", x ? json{from + 1000, at} : json{at, from + 1000}}};
  }
  void put(json& list, const char* floor, const char* direction, double at, int count, const char* spec = "plywood_n50_150") {
    for (int i = 0; i < count; ++i) list.push_back(wall(floor, direction, at, i * 1000, spec));
  }
  static json storey(const char* id, double x, double y, double lw, double windX, double windY) {
    return {{"id", id}, {"name", std::string(id) + "階"}, {"area_m2", x * y / 1e6}, {"lw_cm_m2", lw}, {"lw_source", kFake}, {"wind_x_m2", windX},
            {"wind_y_m2", windY}, {"walls_complete", true}, {"plan", {{"x", {0, x}}, {"y", {0, y}}}}};
  }
  static json calculation(double height, json floors, json list) {
    return {{"height_m", height}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力（実建物ではない）"},
            {"floors", floors}, {"walls", list}};
  }
  static json site() { return {{"z", {{"value", 1.0}, {"source", kFake}}}, {"v0", {{"value", 34}, {"source", kFake}}}}; }
  static json region(double x0, double x1, double y0, double y1, json more) {
    more["x"] = {x0, x1}, more["y"] = {y0, y1};
    return more;
  }
  static json rows(std::initializer_list<const char*> names) {
    json c = json::array();
    for (const char* n : names) c.push_back({{"row", n}});
    return {{"construction", c}};
  }

  // 平屋 8 m (X) x 6 m (Y) = 48 m2, Lw 20; 3 m of boards on each side: 7.5 m a side, 15 m each way.
  json flatCalculation(double lw = 20, double x = 8000, const char* spec = "plywood_n50_150") {
    json list = json::array();
    put(list, "1", "X", 0, 3), put(list, "1", "X", 6000, 3), put(list, "1", "Y", 0, 3, spec), put(list, "1", "Y", x, 3, spec);
    return calculation(4.5, json::array({storey("1", x, 6000, lw, 12, 16)}), list);
  }
  json flatInputs(const json& roof) {
    json in = site();
    in["floors"] = json::array({{{"id", "1"}, {"diaphragms", json::array({region(0, 8000, 0, 6000, roof)})}}});
    return in;
  }
  // 2 階建て: 1st 9 x 8 m = 72 m2, 2nd 6 x 8 m = 48 m2 (x 0-6 m), Lw 30 and 18. 2nd: lines on its four sides and at y = 4 m.
  // 1st: y 0 and 8 m; x 0, 6 m and 9 m (one wall only: 2.5 m < 0.6 x 8 = 4.8 m).
  json tallCalculation() {
    json list = json::array();
    put(list, "1", "X", 0, 7), put(list, "1", "X", 8000, 7), put(list, "1", "Y", 0, 6), put(list, "1", "Y", 6000, 6), put(list, "1", "Y", 9000, 1);
    put(list, "2", "X", 0, 2), put(list, "2", "X", 4000, 2), put(list, "2", "X", 8000, 2), put(list, "2", "Y", 0, 3), put(list, "2", "Y", 6000, 3);
    return calculation(7.5, json::array({storey("1", 9000, 8000, 30, 30, 36), storey("2", 6000, 8000, 18, 14, 16)}), list);
  }
  // Above the 1st: the board floor 3.0 but a 吹抜け 3 x 4 m in the corner; above the 2nd: 屋根 0.5 + 火打 0.3.
  json tallInputs() {
    json in = site();
    in["floors"] = json::array({{{"id", "1"}, {"diaphragms", json::array({region(0, 3000, 0, 4000, {{"void", "吹抜け"}}), region(3000, 9000, 0, 4000, rows({"5"})),
                                                                          region(0, 9000, 4000, 8000, rows({"5"}))})}},
                                {{"id", "2"}, {"diaphragms", json::array({region(0, 6000, 0, 8000, rows({"11", "16"}))})}}});
    return in;
  }
  json grade(const json& inputs = json::object()) { return ok("seismic_grade", {{"inputs", inputs}}); }
  static json item(const json& report, const std::string& key, const std::string& target = "", const std::string& floor = "", const std::string& direction = "") {
    json found;
    int count = 0;
    for (const auto& i : report.at("items"))
      if (i.at("key") == key && (target.empty() || i.value("target", "") == target) && (floor.empty() || i.value("floor", "") == floor) &&
          (direction.empty() || i.value("direction", "") == direction))
        found = i, ++count;
    EXPECT_EQ(count, 1) << key << " " << target << " " << floor << direction;
    return count == 1 ? found : json{{"answer", ""}, {"missing", json::array()}, {"zones", json::array()}, {"needed", -1}, {"existing", -1}};
  }
  static json target(const json& report, const std::string& key) {
    for (const auto& t : report.at("targets"))
      if (t.at("key") == key) return t;
    ADD_FAILURE() << key;
    return json::object();
  }
  static bool says(const json& list, const std::string& words) { return list.dump().find(words) != std::string::npos; }
  static bool parts(const json& one, const std::string& key) {
    for (const auto& r : one.value("readings", json::array()))
      if (r.at("key") == key) return true;
    return false;
  }
};
json row(const char* n) { return json::array({{{"row", n}}}); }
json row(const char* n, const char* of) { return json::array({{{"row", n}, {"of", of}}}); }
}  // namespace

TEST_F(Grade1, TheTablesOfTheNotice) {
  using namespace construction;
  EXPECT_DOUBLE_EQ(*seismicGradeFactor(1), 1.0);
  EXPECT_DOUBLE_EQ(*seismicGradeFactor(2), 1.25);
  EXPECT_DOUBLE_EQ(*seismicGradeFactor(3), 1.5);
  EXPECT_FALSE(seismicGradeFactor(4));
  const double wind[][2] = {{30, 53}, {32, 60}, {34, 67}, {36, 76}, {38, 84}, {40, 93}, {42, 103}, {44, 113}, {46, 123}};
  for (const auto& w : wind) EXPECT_DOUBLE_EQ(*windGrade2Coefficient(w[0]), w[1]);
  EXPECT_FALSE(windGrade2Coefficient(33));  // nothing between the table's speeds
  EXPECT_FALSE(windGrade2Coefficient(48));
  const std::pair<const char*, double> own[] = {{"1", 1},    {"2", 0.7},  {"5", 3},    {"6", 1.2},  {"7", 0.3},   {"8", 0.2}, {"11", 0.5},
                                                {"12", 0.7}, {"13", 0.1}, {"14", 0.2}, {"15", 0.15}, {"16", 0.3}, {"17", 0.5}};
  for (const auto& [n, v] : own) EXPECT_DOUBLE_EQ(floorMultiplier(row(n)), v) << n;
  EXPECT_NEAR(floorMultiplier(row("3", "1")), 1.6, 1e-12);
  EXPECT_NEAR(floorMultiplier(row("3", "2")), 1.12, 1e-12);
  EXPECT_NEAR(floorMultiplier(row("4", "1")), 2.0, 1e-12);
  EXPECT_NEAR(floorMultiplier(row("4", "2")), 1.4, 1e-12);
  EXPECT_NEAR(floorMultiplier(row("9", "7")), 0.36, 1e-12);
  EXPECT_NEAR(floorMultiplier(row("10", "8")), 0.26, 1e-12);
  EXPECT_NEAR(floorMultiplier(row("18", "15")), 0.18, 1e-12);
  EXPECT_NEAR(floorMultiplier(row("19", "17")), 0.8, 1e-12);
  EXPECT_NEAR(floorMultiplier(json::array({{{"row", "1"}}, {{"row", "12"}}, {{"row", "18"}, {"of", "16"}}})), 1 + 0.7 + 0.36, 1e-12);  // (20)
  for (const json& bad : {row("1", "2"), row("3"), row("3", "5"), row("9", "1"), row("18", "11"), row("20"), row("0"), row("x"), json::array(), json("5"),
                          json::array({{{"row", "1"}}, {{"row", "5"}}})})
    EXPECT_THROW(floorMultiplier(bad), std::invalid_argument) << bad.dump();
  const double joints[] = {0.7, 1.0, 1.4, 1.6, 1.9, 3.0, 1.8, 2.8, 3.7, 4.7, 5.6};
  for (int i = 0; i < 11; ++i) EXPECT_DOUBLE_EQ(*jointMultiplier(std::to_string(i + 1)), joints[i]);
  EXPECT_FALSE(jointMultiplier("12"));
  EXPECT_NEAR(neededJointMultiplier(1.2, 6), 1.332, 1e-12);
  EXPECT_DOUBLE_EQ(neededJointMultiplier(0.3, 6), 0.7);  // 0.333: 0.7 at least
}

// Nothing given: nothing is 範囲内, each thing named; and the whole never is (the text has no figures for the foundation ...).
TEST_F(Grade1, WithNothingGivenNothingIsWithin) {
  const auto revision = m.history().revision();
  json r = grade();
  ASSERT_EQ(r.at("targets").size(), 3u);
  for (const auto& t : r.at("targets")) EXPECT_EQ(t.at("answer"), "未評価");
  for (const auto& i : r.at("items")) EXPECT_EQ(i.at("answer"), "未評価") << i.dump();
  EXPECT_TRUE(says(target(r, "quake2").at("missing"), "set_wall_calculation"));

  ok("set_wall_calculation", {{"inputs", flatCalculation()}});
  const auto saved = m.history().revision();
  r = grade();
  for (const auto& i : r.at("items"))
    if (i.at("key") != "wall_lines") EXPECT_EQ(i.at("answer"), "未評価") << i.dump();
  EXPECT_TRUE(says(item(r, "wall_quantity", "quake2", "1", "X").at("missing"), "地震地域係数 Z"));
  EXPECT_TRUE(says(item(r, "wall_quantity", "wind2", "1", "X").at("missing"), "基準風速 V0"));
  EXPECT_TRUE(says(item(r, "floor_multiplier", "quake2", "1", "X").at("missing"), "diaphragms"));
  EXPECT_TRUE(says(item(r, "edge_joints").at("missing"), "joints_complete"));
  for (const char* key : {"foundation", "horizontal_members", "building_code"}) EXPECT_EQ(item(r, key).at("missing").size(), 1u) << key;
  EXPECT_NE(r.at("notice").get<std::string>().find("参考の確かめ"), std::string::npos);
  EXPECT_NE(r.at("screen").get<std::string>().find("まだありません"), std::string::npos);
  EXPECT_EQ(m.history().revision(), saved);  // read only
  EXPECT_NE(saved, revision);
}

// The house of one storey by hand.
// 必要壁量: 20 x 1.25 x 48 / 100 = 12.0 m, x 1.5: 14.4 m; the wind 12 x 67 / 100 = 8.04 m, 16 x 67 / 100 = 10.72 m; 15 m there is.
// 床倍率: CE = 20 x 1.25 / 200 = 0.125; X (l = 6 m) 0.75, Y (l = 8 m) 1.0; grade 3: 0.9 and 1.2.
// The wind: 67 x 0.014 = 0.938; X 0.938 x 6 / 8 = 0.7035, Y 0.938 x 8 / 6 = 1.25067. The roof 0.7 + 0.5 = 1.2.
TEST_F(Grade1, AHouseOfOneStoreyByHand) {
  ok("set_wall_calculation", {{"inputs", flatCalculation()}});
  const json before = ok("check_wall_quantity");
  json in = flatInputs(rows({"12", "17"}));
  in["joints"] = json::array({{{"name", "南の軒桁の継手"}, {"floor", "1"}, {"direction", "X"}, {"at_mm", 3000}, {"place", "iii"}, {"row", "3"}},
                              {{"name", "東の妻梁の継手"}, {"floor", "1"}, {"direction", "Y"}, {"at_mm", 4000}, {"place", "iii"}, {"row", "7"}},
                              {{"name", "その他"}, {"place", "other"}, {"row", "1"}}});
  in["joints_complete"] = true;
  json r = grade(in);
  for (const char* d : {"X", "Y"}) {
    json q = item(r, "wall_quantity", "quake2", "1", d);
    EXPECT_NEAR(q.at("needed").get<double>(), 12.0, 1e-9);
    EXPECT_NEAR(q.at("existing").get<double>(), 15.0, 1e-9);
    EXPECT_EQ(q.at("answer"), "範囲内") << q.dump();
    q = item(r, "wall_quantity", "quake3", "1", d);
    EXPECT_NEAR(q.at("needed").get<double>(), 14.4, 1e-9);
    EXPECT_EQ(q.at("answer"), "範囲内");
    const json lines = item(r, "wall_lines", "", "1", d);
    EXPECT_NEAR(lines.at("existing").get<double>(), d[0] == 'X' ? 6 : 8, 1e-9);
    EXPECT_DOUBLE_EQ(lines.at("needed").get<double>(), 12);  // no 筋かい
    EXPECT_EQ(lines.at("answer"), "範囲内") << lines.dump();
  }
  EXPECT_NEAR(item(r, "wall_quantity", "wind2", "1", "X").at("needed").get<double>(), 8.04, 1e-9);
  EXPECT_NEAR(item(r, "wall_quantity", "wind2", "1", "Y").at("needed").get<double>(), 10.72, 1e-9);
  const auto floor = [&](const char* t, const char* d, double needed, const char* answer) {
    const json f = item(r, "floor_multiplier", t, "1", d);
    ASSERT_EQ(f.at("zones").size(), 1u) << f.dump();
    EXPECT_NEAR(f.at("zones")[0].at("needed").get<double>(), needed, 1e-5) << t << d;
    EXPECT_DOUBLE_EQ(f.at("zones")[0].at("alpha").get<double>(), 1);
    EXPECT_NEAR(f.at("zones")[0].at("existing").get<double>(), 1.2, 1e-12);
    EXPECT_EQ(f.at("answer"), answer) << f.dump();
  };
  floor("quake2", "X", 0.75, "範囲内");
  floor("quake2", "Y", 1.0, "範囲内");
  floor("quake3", "X", 0.9, "範囲内");
  floor("quake3", "Y", 1.2, "範囲内");  // just as much as is needed
  floor("wind2", "X", 0.7035, "範囲内");
  floor("wind2", "Y", 1.25067, "未評価");  // 1.0 x: short, 0.5 x: enough. Not chosen
  EXPECT_TRUE(parts(item(r, "floor_multiplier", "wind2", "1", "Y"), "alpha_single_storey"));
  // 接合部: 0.185 x 1.2 x 6 = 1.332 <= 1.4; 0.185 x 1.2 x 8 = 1.776 <= 1.8
  const json joints = item(r, "edge_joints");
  EXPECT_EQ(joints.at("answer"), "範囲内") << joints.dump();
  EXPECT_NEAR(joints.at("joints")[0].at("needed").get<double>(), 1.332, 1e-9);
  EXPECT_NEAR(joints.at("joints")[1].at("needed").get<double>(), 1.776, 1e-9);
  for (const auto& i : r.at("items")) EXPECT_NE(i.at("key"), "girt_joints");  // two storeys' only
  // The whole: everything worked out is within, and it is still not said to be.
  EXPECT_EQ(target(r, "quake3").at("answer"), "未評価");
  EXPECT_TRUE(says(target(r, "quake3").at("missing"), "基礎の耐力"));
  EXPECT_EQ(target(r, "quake3").at("counts").at("over"), 0);
  EXPECT_EQ(ok("check_wall_quantity"), before);  // the law's own answer is as it was
  // One joint weaker: over, with its name's answer.
  in["joints"][1]["row"] = "4";  // 1.6
  EXPECT_EQ(item(grade(in), "edge_joints").at("answer"), "超える");
}

TEST_F(Grade1, ShortIsToldAndAHalfAnswerIsNot) {
  ok("set_wall_calculation", {{"inputs", flatCalculation(21)}});  // 21 x 1.5 x 48 / 100 = 15.12 > 15
  json r = grade(flatInputs(rows({"16"})));                       // 0.3 < 0.5 x 1.05
  EXPECT_EQ(item(r, "wall_quantity", "quake2", "1", "X").at("answer"), "範囲内");
  const json q = item(r, "wall_quantity", "quake3", "1", "X");
  EXPECT_NEAR(q.at("needed").get<double>(), 15.12, 1e-9);
  EXPECT_EQ(q.at("answer"), "超える");
  EXPECT_EQ(item(r, "floor_multiplier", "quake2", "1", "Y").at("answer"), "超える");
  EXPECT_EQ(target(r, "quake3").at("answer"), "超える");
  EXPECT_FALSE(target(r, "quake3").at("over").empty());
  // Z lower: the needed comes down with it.
  json low = flatInputs(rows({"16"}));
  low["z"]["value"] = 0.9;
  EXPECT_NEAR(item(grade(low), "wall_quantity", "quake3", "1", "X").at("needed").get<double>(), 13.608, 1e-9);
  // The walls not told to be all there: not 範囲内, not 超える.
  json c = flatCalculation(21);
  c["floors"][0]["walls_complete"] = false;
  ok("set_wall_calculation", {{"inputs", c}});
  r = grade(flatInputs(rows({"5"})));
  for (const char* key : {"wall_quantity", "floor_multiplier"}) EXPECT_EQ(item(r, key, "quake3", "1", "X").at("answer"), "未評価") << key;
  EXPECT_EQ(item(r, "wall_lines", "", "1", "X").at("answer"), "未評価");
  // A wall not counted (its make not verified): what is short without it is not said to be 超える.
  c = flatCalculation(21);
  c["walls"][0]["verified"] = false;  // X: 12.5 m
  ok("set_wall_calculation", {{"inputs", c}});
  r = grade(flatInputs(rows({"5"})));
  EXPECT_EQ(item(r, "wall_quantity", "quake3", "1", "X").at("answer"), "未評価");
  EXPECT_TRUE(says(item(r, "wall_quantity", "quake3", "1", "X").at("missing"), "数えていない耐力壁"));
  EXPECT_EQ(item(r, "wall_quantity", "quake3", "1", "Y").at("answer"), "超える");
}

// ②: 8 m with a 筋かい, 12 m without. 9 m between the lines.
TEST_F(Grade1, TheLinesMayBeTwelveApartOnlyWithoutBraces) {
  ok("set_wall_calculation", {{"inputs", flatCalculation(20, 9000)}});
  EXPECT_EQ(item(grade(site()), "wall_lines", "", "1", "Y").at("answer"), "範囲内");
  ok("set_wall_calculation", {{"inputs", flatCalculation(20, 9000, "brace_cross_45x90")}});
  json y = item(grade(site()), "wall_lines", "", "1", "Y");
  EXPECT_NEAR(y.at("existing").get<double>(), 9, 1e-9);
  EXPECT_DOUBLE_EQ(y.at("needed").get<double>(), 8);
  EXPECT_EQ(y.at("answer"), "超える") << y.dump();
  // A line of 4 m (1 m x 4.0) at x = 5 m makes two of them; 3.0 m would not.
  json c = flatCalculation(20, 9000, "brace_cross_45x90");
  c["walls"].push_back(wall("1", "Y", 5000, 0, "brace_cross_45x90"));
  ok("set_wall_calculation", {{"inputs", c}});
  y = item(grade(site()), "wall_lines", "", "1", "Y");
  EXPECT_NEAR(y.at("existing").get<double>(), 5, 1e-9) << y.dump();
  EXPECT_EQ(y.at("answer"), "範囲内");
  c["walls"].back()["spec"] = "plywood_n50_150";  // 2.5 m < 4 m: no line
  ok("set_wall_calculation", {{"inputs", c}});
  EXPECT_EQ(item(grade(site()), "wall_lines", "", "1", "Y").at("answer"), "超える");
}

// 準耐力壁等: half of the needed (the grade's) by the 耐力壁 alone.
TEST_F(Grade1, TheBearingWallsAloneGiveHalf) {
  json list = json::array();
  for (const double at : {0.0, 6000.0}) {
    put(list, "1", "X", at, 1);  // 5 m of 耐力壁 both lines together
    for (int i = 0; i < 4; ++i) {
      json w = wall("1", "X", at, 2000 + i * 1000);
      w["semi"] = {{"clear_height_mm", 2700}, {"layers", json::array({{{"material", "board"}, {"table2_item", "4"}, {"base_ratio", 2.5}, {"base_source", kFake}, {"heights_mm", {2700}}}})}};
      list.push_back(w);  // 0.6 x 2.5 = 1.5
    }
  }
  put(list, "1", "Y", 0, 3), put(list, "1", "Y", 8000, 3);
  ok("set_wall_calculation", {{"inputs", calculation(4.5, json::array({storey("1", 8000, 6000, 18, 12, 16)}), list)}});
  const json r = grade(site());
  // 18 x 1.25 x 48 / 100 = 10.8 (half 5.4); 5 + 8 x 1.5 = 17 m in all, 5 m of 耐力壁
  EXPECT_EQ(item(r, "wall_quantity", "quake2", "1", "X").at("answer"), "範囲内");
  const json half = item(r, "semi_walls", "quake2", "1", "X");
  EXPECT_NEAR(half.at("needed").get<double>(), 5.4, 1e-9);
  EXPECT_NEAR(half.at("existing").get<double>(), 5.0, 1e-9);
  EXPECT_EQ(half.at("answer"), "超える");
}

// The house of two storeys by hand (the working is in docs/lanes/grade1.md).
TEST_F(Grade1, AHouseOfTwoStoreysByHand) {
  ok("set_wall_calculation", {{"inputs", tallCalculation()}});
  json r = grade(tallInputs());
  const auto wallsAre = [&](const char* t, const char* f, const char* d, double needed, double existing, const char* answer) {
    const json q = item(r, "wall_quantity", t, f, d);
    EXPECT_NEAR(q.at("needed").get<double>(), needed, 1e-9) << t << f << d;
    EXPECT_NEAR(q.at("existing").get<double>(), existing, 1e-9) << t << f << d;
    EXPECT_EQ(q.at("answer"), answer) << q.dump();
  };
  wallsAre("quake2", "1", "X", 27.0, 35.0, "範囲内");    // 30 x 1.25 x 72 / 100
  wallsAre("quake2", "1", "Y", 27.0, 32.5, "範囲内");
  wallsAre("quake3", "1", "X", 32.4, 35.0, "範囲内");    // 30 x 1.5 x 72 / 100
  wallsAre("quake3", "1", "Y", 32.4, 32.5, "範囲内");
  wallsAre("quake3", "2", "X", 12.96, 15.0, "範囲内");   // 18 x 1.5 x 48 / 100
  wallsAre("quake3", "2", "Y", 12.96, 15.0, "範囲内");
  wallsAre("wind2", "1", "X", 20.1, 35.0, "範囲内");     // 30 x 67 / 100
  wallsAre("wind2", "1", "Y", 24.12, 32.5, "範囲内");    // 36 x 67 / 100
  EXPECT_NEAR(item(r, "wall_lines", "", "1", "X").at("existing").get<double>(), 8, 1e-9);
  EXPECT_NEAR(item(r, "wall_lines", "", "1", "Y").at("existing").get<double>(), 6, 1e-9);
  EXPECT_NEAR(item(r, "wall_lines", "", "2", "X").at("existing").get<double>(), 4, 1e-9);
  const auto zone = [&](const char* t, const char* f, const char* d, std::size_t n, std::size_t of, double alpha, double needed, double existing) {
    const json z = item(r, "floor_multiplier", t, f, d).at("zones");
    ASSERT_EQ(z.size(), of) << z.dump();
    EXPECT_DOUBLE_EQ(z[n].at("alpha").get<double>(), alpha) << t << f << d << n;
    EXPECT_NEAR(z[n].at("needed").get<double>(), needed, 1e-4) << t << f << d << n;
    EXPECT_NEAR(z[n].at("existing").get<double>(), existing, 1e-9) << t << f << d << n;
  };
  // CE = 30 x 1.25 / 200 = 0.1875 (1st), 18 x 1.25 / 200 = 0.1125 (2nd)
  zone("quake2", "1", "X", 0, 1, 1.0, 1.5, 2.0);      // the 2nd storey's line at y = 4 m is between; (0 x 3 + 3 x 6) / 9
  zone("quake2", "1", "Y", 0, 2, 0.5, 0.5625, 1.5);   // none between: 0.5; (0 x 4 + 3 x 4) / 8
  zone("quake2", "1", "Y", 1, 2, 2.0, 1.125, 3.0);    // the outer line at x = 9 m is weak: 2.0
  zone("quake2", "2", "X", 0, 2, 1.0, 0.45, 0.8);
  zone("quake2", "2", "Y", 0, 1, 1.0, 0.675, 0.8);
  zone("quake3", "1", "X", 0, 1, 1.0, 1.8, 2.0);
  zone("quake3", "2", "Y", 0, 1, 1.0, 0.81, 0.8);     // short
  zone("wind2", "1", "X", 0, 1, 1.0, 1.66756, 2.0);   // 67 x 0.028 x 8 / 9
  zone("wind2", "2", "Y", 0, 1, 1.0, 0.7035, 0.8);    // 67 x 0.014 x 6 / 8
  for (const char* d : {"X", "Y"}) {
    EXPECT_EQ(item(r, "floor_multiplier", "quake2", "1", d).at("answer"), "範囲内") << d;
    EXPECT_EQ(item(r, "floor_multiplier", "quake2", "2", d).at("answer"), "範囲内") << d;
  }
  EXPECT_EQ(item(r, "floor_multiplier", "quake3", "2", "Y").at("answer"), "超える");
  EXPECT_EQ(target(r, "quake2").at("answer"), "未評価");
  EXPECT_EQ(target(r, "quake3").at("answer"), "超える");
  EXPECT_EQ(item(r, "girt_joints").at("answer"), "未評価");
  json in = tallInputs();
  in["girt_joints"] = {{"checked", true}, {"basis", kFake}};
  EXPECT_EQ(item(grade(in), "girt_joints").at("answer"), "範囲内");
  // A part of the floor not given: not worked out as if it were 0 or the rest's.
  in["floors"][0]["diaphragms"].erase(1);
  const json f = item(grade(in), "floor_multiplier", "quake2", "1", "X");
  EXPECT_EQ(f.at("answer"), "未評価");
  EXPECT_TRUE(says(f.at("missing"), "埋めていません"));
  // The floor weaker in the strip by the weak line: 2.0 or 0.5 for α: not chosen.
  in = tallInputs();
  in["floors"][0]["diaphragms"] = json::array({region(0, 6000, 0, 8000, rows({"5"})), region(6000, 9000, 0, 8000, rows({"1"}))});
  const json y = item(grade(in), "floor_multiplier", "quake2", "1", "Y");  // 1.0 < 1.125, > 0.28125
  EXPECT_EQ(y.at("answer"), "未評価") << y.dump();
  EXPECT_TRUE(parts(y, "alpha_overlap"));
}

TEST_F(Grade1, WhatIsOutsideTheMethodIsNotLookedAt) {
  // 延べ 300 m2 を超える（法第20条第1項第三号）
  json c = tallCalculation();
  c["floors"][0]["area_m2"] = 260;
  ok("set_wall_calculation", {{"inputs", c}});
  const json r = grade(site());
  for (const auto& i : r.at("items")) EXPECT_EQ(i.at("answer"), "未評価") << i.at("key");
  EXPECT_TRUE(says(target(r, "quake2").at("missing"), "300 m²"));
}

// Found by the words a person uses, and told to be a read without a screen's entry.
TEST_F(Grade1, TheCommandIsFoundByWords) {
  for (const char* words : {"耐震等級", "耐風等級", "床倍率"}) EXPECT_NE(ok("find_commands", {{"query", words}}).dump().find("seismic_grade"), std::string::npos) << words;
  const json one = ok("find_commands", {{"names", {"seismic_grade"}}}).at("commands").at(0);
  EXPECT_EQ(one.value("effect", ""), "read") << one.dump().substr(0, 400);
  EXPECT_NE(one.dump().find("no entry for this yet"), std::string::npos);
}

TEST_F(Grade1, WrongInputsAreRefusedInWords) {
  ok("set_wall_calculation", {{"inputs", flatCalculation()}});
  json in = site();
  in["z"].erase("source");
  EXPECT_NE(refused(in).find("source"), std::string::npos);
  in = site();
  in["zz"] = 1;
  EXPECT_NE(refused(in).find("zz"), std::string::npos);
  in = flatInputs(rows({"1", "5"}));
  EXPECT_NE(refused(in).find("1 つまで"), std::string::npos);
  in = flatInputs(rows({"5"}));
  in["floors"][0]["id"] = "9";
  EXPECT_NE(refused(in).find("9"), std::string::npos);
  in = flatInputs(rows({"5"}));
  in["floors"][0]["diaphragms"].push_back(region(7000, 8000, 0, 1000, rows({"5"})));
  EXPECT_NE(refused(in).find("重なって"), std::string::npos);
  in = flatInputs({{"void", "物入"}});
  EXPECT_NE(refused(in).find("階段室"), std::string::npos);
  in = site();
  in["joints"] = json::array({{{"name", "a"}, {"place", "other"}, {"row", "12"}}});
  EXPECT_NE(refused(in).find("④b"), std::string::npos);
  EXPECT_FALSE(run("seismic_grade", {{"targets", {"quake1"}}}).value("ok", true));
  // A speed that is not in the table: not the next row's.
  in = flatInputs(rows({"5"}));
  in["v0"]["value"] = 33;
  EXPECT_EQ(item(grade(in), "wall_quantity", "wind2", "1", "X").at("answer"), "未評価");
}
