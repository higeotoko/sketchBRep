// Lane wallpart1 (docs/lanes/wallpart1.md, docs/406 その 33): the wall quantity with the bearing walls left out that cannot be told to
// count or not. Enough without them: said so, with their names; short without them: 要確認, not 不足; the balance and the columns at
// them are never told to be enough. Every load is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Overlays.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const char* kFake = "計算テストの仮の値";
const char* kEnough = "足りる（数えていない壁 1 枚を除いて）";

bool has(const std::string& all, const std::string& part) { return all.find(part) != std::string::npos; }

struct WallPart1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  double fl = 0;

  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static json wall(const char* id, const char* floor, const char* dir, json a, json b, bool verified = true) {
    return {{"id", id}, {"floor", floor}, {"direction", dir}, {"spec", "plywood_n50_150"}, {"start", a}, {"end", b}, {"height_mm", 2700}, {"verified", verified}};
  }
  static json floorRow(const char* id, const char* name, double lw) {
    return {{"id", id}, {"name", name}, {"area_m2", 20}, {"lw_cm_m2", lw}, {"lw_source", kFake}, {"wind_x_m2", 8.1}, {"wind_y_m2", 8.1},
            {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
  }
  static json inputs(const json& floors, const json& walls) {
    return {{"height_m", 4}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", kFake}, {"floors", floors}, {"walls", walls}};
  }
  // 6 x 4 bays, one storey. Two walls each way at the outer lines, 1.82 x 2.5 = 4.55 m each (9.10 m a direction); one X wall's
  // specification not confirmed (`counted` false). The need is lw x 20 / 100, or the wind's 8.1 x 50 / 100 = 4.05.
  void house(double lw, bool counted, const json& more = json::object()) {
    if (fl == 0) {
      const json made = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false},
                                              {"expected_revision", m.history().revision()}});
      for (const auto& l : m.levels())
        if (l.id == made.at("levels").at("first_fl").get<std::string>()) fl = l.elevation;
    }
    json in = inputs(json::array({floorRow("1", "1階", lw)}), {wall("a", "1", "X", {0, 0}, {2 * M, 0}, counted), wall("b", "1", "X", {4 * M, 4 * M}, {6 * M, 4 * M}),
                                                  wall("c", "1", "Y", {0, 0}, {0, 2 * M}), wall("d", "1", "Y", {6 * M, 2 * M}, {6 * M, 4 * M})});
    in.merge_patch(more);
    const auto set = m.setWallCalculation(in.dump());
    ASSERT_TRUE(set) << set.message();
  }
  json row(const char* list, const char* direction) {
    const json r = ok("check_wall_quantity");
    for (const auto& one : r.at(list))
      if (one.at("direction") == direction) return one;
    ADD_FAILURE() << list << " " << direction;
    return json::object();
  }
  PermitCheck stage(const std::string& item) {
    for (const auto& c : permitBraceChecks(m.document()))
      if (c.item == item) return c;
    ADD_FAILURE() << item;
    return {};
  }
  // Every cell and note of a table.
  std::string table(int which) {
    const auto t = scheduleTable(m.document(), which);
    std::string out;
    for (const auto& r : t.rows) {
      for (const auto& c : r) out += c + "|";
      out += "\n";
    }
    for (const auto& n : t.notes) out += n + "\n";
    return out;
  }
  // The 耐力壁配置図's notes and marks.
  std::string plan() {
    draw::ViewSpec v = draw::planView(fl + 1100);
    v.bracingFloor = "1";
    v.paperScale = 100;
    const auto view = draw::makeView(m.document(), v);
    EXPECT_TRUE(view) << (view ? "" : view.error());
    std::string out;
    if (!view) return out;
    for (const auto& n : view->calculationNotes) out += n + "\n";
    for (const auto& k : view->bracingMarks) out += k.text + "\n";
    return out;
  }
  json column(const std::string& floor, double x, double y) {
    const auto made = construction::columnNValues(m.document());
    EXPECT_TRUE(made) << (made ? "" : made.error());
    const json r = made ? json::parse(*made) : json{{"columns", json::array()}};
    for (const auto& c : r.at("columns"))
      if (c.at("floor_id") == floor && std::hypot(c.at("at")[0].get<double>() - x * M, c.at("at")[1].get<double>() - y * M) < 1) return c;
    ADD_FAILURE() << floor << " " << x << "," << y << " " << r.dump().substr(0, 1500);
    return {{"status", ""}, {"reasons", json::array()}, {"table_way", json::object()}};
  }
};
}  // namespace

// Enough without the wall: one result, the same words and numbers in every place; the balance and the wall's columns to be confirmed.
TEST_F(WallPart1, EnoughWithoutTheWall) {
  house(10, true);  // need 4.05 m
  const json before = row("rows", "X"), otherWay = row("rows", "Y"), otherBalance = row("quarter_balance", "Y");
  EXPECT_EQ(before.at("status"), "pass") << before.dump();
  EXPECT_NEAR(before.at("existing_m").get<double>(), 9.10, 1e-9);
  house(10, false);
  const json x = row("rows", "X");
  EXPECT_EQ(x.at("status"), "pass") << x.dump();
  EXPECT_NEAR(x.at("existing_m").get<double>(), 4.55, 1e-9);
  EXPECT_EQ(x.at("required_m"), before.at("required_m"));  // the need does not change
  EXPECT_EQ(x.at("state_text"), kEnough);
  EXPECT_FALSE(x.contains("to_confirm"));
  ASSERT_EQ(x.at("walls_left_out").size(), 1u);
  const json& left = x.at("walls_left_out")[0];
  EXPECT_EQ(left.at("id"), "a");
  EXPECT_EQ(left.at("place"), "(0, 0)〜(1820, 0)");
  EXPECT_TRUE(has(left.at("text"), "未確認")) << left.dump();
  // the other direction is as it was
  EXPECT_EQ(row("rows", "Y"), otherWay);
  EXPECT_EQ(row("quarter_balance", "Y"), otherBalance);
  // the balance: 要確認, though the numbers are there
  const json q = row("quarter_balance", "X");
  EXPECT_EQ(q.at("status"), "not_evaluated") << q.dump();
  EXPECT_TRUE(q.value("to_confirm", false)) << q.dump();
  EXPECT_FALSE(ok("check_wall_quantity").at("complete").get<bool>());
  // the stage, the sheets, the plan, the overlay and the set's check
  const PermitCheck quantity = stage("1階 X 方向の壁量"), balance = stage("1階 X 方向の四分割");
  EXPECT_EQ(quantity.state, "参考値内") << quantity.details;
  EXPECT_TRUE(has(quantity.details, kEnough) && has(quantity.details, "a（(0, 0)〜(1820, 0)）")) << quantity.details;
  EXPECT_EQ(balance.state, "要確認") << balance.details;
  for (const int which : {7, 13}) EXPECT_TRUE(has(table(which), kEnough) && has(table(which), "a（(0, 0)〜(1820, 0)）")) << table(which);
  EXPECT_TRUE(has(table(7), "|455.00|")) << table(7);
  EXPECT_TRUE(has(table(8), "数えていない")) << table(8);
  EXPECT_TRUE(has(table(9), "要確認")) << table(9);
  const std::string sheet = plan();
  EXPECT_TRUE(has(sheet, kEnough) && has(sheet, "a（(0, 0)〜(1820, 0)）")) << sheet;
  EXPECT_TRUE(has(sheet, "　要確認") && !has(sheet, "　不足")) << sheet;
  const json shown = ok("check_structure");
  EXPECT_TRUE(has(shown.dump(), "数えていない壁を除いて足りる")) << shown.at("checks").dump().substr(0, 3000);
  bool enough = false, grey = false;
  for (const auto& i : overlayOf(m.document(), "walls").items) {
    if (i.label == "1 X 方向") enough = has(i.detail, kEnough);
    if (i.label == "1 X 方向の数えていない壁") grey = i.grading.least == "unknown" && i.lines.size() == 1;
  }
  EXPECT_TRUE(enough && grey);
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  int told = 0;
  for (const auto& f : checkDrawingSetContents(m.document(), *set))
    if (f.kind == "walls_left_out") {
      ++told;
      EXPECT_EQ(f.severity, "warning");
      EXPECT_TRUE(has(f.text, kEnough)) << f.text;
    }
  EXPECT_EQ(told, 1);
  // the columns at the wall's two ends: no joint told; the others as before
  for (const double at : {0.0, 2.0}) {
    const json c = column("1", at, 0);
    EXPECT_EQ(c.at("status"), "not_evaluated") << c.dump();
    EXPECT_NE(c.at("table_way").value("status", std::string()), "evaluated") << c.dump();
  }
  EXPECT_EQ(column("1", 6, 4).at("status"), "evaluated") << column("1", 6, 4).dump();
}

// Short without the wall: 要確認 with the numbers and what is still needed, nowhere 不足.
TEST_F(WallPart1, ShortWithoutTheWallIsToBeConfirmed) {
  house(25, false);  // need 5.00 m, 4.55 m without the wall
  const json x = row("rows", "X");
  EXPECT_EQ(x.at("status"), "not_evaluated") << x.dump();
  EXPECT_TRUE(x.value("to_confirm", false));
  EXPECT_NEAR(x.at("existing_m").get<double>(), 4.55, 1e-9);
  EXPECT_NEAR(x.at("required_m").get<double>(), 5.0, 1e-9);
  EXPECT_NEAR(x.at("shortage_m").get<double>(), 0.45, 1e-9);
  const std::string words = "要確認（数えていない壁 1 枚を除くと、あと 0.45 m 要る）";
  EXPECT_EQ(x.at("state_text"), words);
  EXPECT_TRUE(row("quarter_balance", "X").value("to_confirm", false));
  const PermitCheck quantity = stage("1階 X 方向の壁量");
  EXPECT_EQ(quantity.state, "要確認");
  EXPECT_TRUE(quantity.attention);
  EXPECT_TRUE(has(quantity.details, words)) << quantity.details;
  EXPECT_FALSE(has(quantity.details, "不足")) << quantity.details;
  EXPECT_TRUE(has(table(7), "|要確認|" + words)) << table(7);
  EXPECT_TRUE(has(plan(), words)) << plan();
  // the same shortage with every wall counted is a shortage, as before
  house(50, true);
  EXPECT_EQ(row("rows", "X").at("status"), "fail");
}

// Enough by the 見付面積 given, not by the drawing's parts (審査 A-1): with a wall left out that is 要確認 too, not 不足.
TEST_F(WallPart1, ASmallWindAreaIsNotToldShortWithoutTheWall) {
  const json small = {{"wind_coefficient_cm_m2", 60}};
  house(10, false, small);
  json in = json::parse(m.document().settings().wallCalculation);
  in["floors"][0]["wind_x_m2"] = 0.5;
  ASSERT_TRUE(m.setWallCalculation(in.dump()));
  EXPECT_EQ(row("rows", "X").at("status"), "pass");
  const PermitCheck quantity = stage("1階 X 方向の壁量");
  EXPECT_EQ(quantity.state, "要確認") << quantity.details;
  EXPECT_TRUE(has(quantity.details, "（数えていない壁 1 枚を除く）で、要確認")) << quantity.details;
  EXPECT_FALSE(has(quantity.details, "不足")) << quantity.details;
}

// The loads' side missing: 未評価 as before, not mixed with the walls' 要確認.
TEST_F(WallPart1, MissingLoadsStayNotEvaluated) {
  house(10, false, {{"wind_coefficient_cm_m2", nullptr}});
  const json x = row("rows", "X");
  EXPECT_EQ(x.at("status"), "not_evaluated");
  EXPECT_FALSE(x.contains("to_confirm")) << x.dump();
  EXPECT_FALSE(x.contains("state_text")) << x.dump();
  EXPECT_EQ(x.at("walls_left_out").size(), 1u);
  EXPECT_EQ(stage("1階 X 方向の壁量").state, "未評価");
}

// No wall left out: none of the words and keys anywhere.
TEST_F(WallPart1, NothingChangesWithEveryWallCounted) {
  house(10, true);
  const std::string all = ok("check_wall_quantity").dump() + table(7) + table(8) + table(9) + table(13) + plan();
  for (const char* word : {"walls_left_out", "to_confirm", "state_text", "数えていない壁"}) EXPECT_FALSE(has(all, word)) << word;
}

// 第四 ただし書き: a 偏心率 given is of the walls taken to resist: with one that may not count it does not make the balance pass.
TEST_F(WallPart1, AnEccentricityGivenDoesNotSettleIt) {
  const json given = {{"eccentricity", {{"checked", true}, {"basis", kFake},
                                        {"rows", {{{"floor", "1"}, {"direction", "X"}, {"ratio", 0.1}}, {{"floor", "1"}, {"direction", "Y"}, {"ratio", 0.1}}}}}}};
  house(10, true, given);
  EXPECT_EQ(row("quarter_balance", "X").at("status"), "pass");
  EXPECT_TRUE(row("quarter_balance", "X").contains("exempt"));
  house(10, false, given);
  const json q = row("quarter_balance", "X");
  EXPECT_EQ(q.at("status"), "not_evaluated") << q.dump();
  EXPECT_TRUE(q.value("to_confirm", false)) << q.dump();
  EXPECT_FALSE(row("quarter_balance", "Y").contains("exempt"));
}

// A second-storey wall left out: the first-storey columns under its ends too (their N value takes the wall over them).
TEST_F(WallPart1, TheColumnsUnderAnUpperWallLeftOut) {
  ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  const auto walls = [](bool counted) {
    return json{wall("a", "1", "X", {0, 0}, {M, 0}), wall("b", "1", "X", {5 * M, 4 * M}, {6 * M, 4 * M}), wall("c", "2", "X", {0, 0}, {M, 0}, counted),
                wall("d", "2", "X", {5 * M, 4 * M}, {6 * M, 4 * M})};
  };
  const json floors = {floorRow("1", "1階", 10), floorRow("2", "2階", 5)};
  ASSERT_TRUE(m.setWallCalculation(inputs(floors, walls(true)).dump()));
  EXPECT_EQ(column("1", 0, 0).at("status"), "evaluated") << column("1", 0, 0).dump();
  ASSERT_TRUE(m.setWallCalculation(inputs(floors, walls(false)).dump()));
  EXPECT_EQ(column("1", 0, 0).at("status"), "not_evaluated") << column("1", 0, 0).dump();
  EXPECT_EQ(column("2", 0, 0).at("status"), "not_evaluated");
  EXPECT_EQ(column("1", 6, 4).at("status"), "evaluated");
}
