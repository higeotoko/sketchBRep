// Lane lawsafe1, chapter "Wall": what the wall quantity (令第46条, 告示1100号), the 四分割 (同 第四), the N value (令第47条,
// 告示1460号) and the 柱の小径 (令第43条, 告示1349号) still read on the unsafe side after wallsafe1. Each test fails before the
// fix of report.md with the same number (W1 to W11). Every weight and strength is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const char* kFake = "計算テストの仮の値";

struct LawSafe1Wall : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string n1 = "1FL", n2 = "2FL";
  double fl1 = 0, fl2 = 0, eave = 0;

  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static json ring(double x, double y) { return json::array({{0, 0}, {x, 0}, {x, y}, {0, y}, {0, 0}}); }
  void wall(const json& points, double base, double top) {
    ok("create_wall", {{"points", points}, {"type", "exterior_lath_mortar"}, {"height", top - base}, {"base", base}});
  }
  json generate(const json& inputs) {
    const json made = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    for (const auto& l : m.levels()) {
      const json& at = made.at("levels");
      if (at.contains("first_fl") && l.id == at.at("first_fl")) n1 = l.name, fl1 = l.elevation;
      if (at.contains("second_fl") && l.id == at.at("second_fl")) n2 = l.name, fl2 = l.elevation;
      if (at.contains("eave_top") && l.id == at.at("eave_top")) eave = l.elevation;
    }
    return made;
  }
  // As WallSafe1's: 8 x 6 bays, two storeys, a gable roof, walls round both storeys, the loads the weight asks for.
  void house() {
    const json first = generate({{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}});
    const std::string roof = ok("create_roof", {{"outline", {{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}}}, {"height", eave}, {"pitch", 4}, {"eave", 600},
                                                {"gable_eave", 450}, {"kind", "gable"}}).at("id");
    ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
    wall(ring(8 * M, 6 * M), fl1, fl2);
    wall(ring(8 * M, 6 * M), fl2, eave);
    ok("generate_frame", {{"replace", first.at("frame")}, {"preview", false}, {"expected_revision", m.history().revision()}});
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor_upper", {{"row", "floor_board"}}}, {"purlin", {{"row", "purlin_2m"}}},
                                      {"floor_beam_upper", {{"row", "floor_beam_4m"}}}, {"wall_in:exterior_lath_mortar", {{"n_m2", 100}, {"source", kFake}}}}}});
  }
  static json floorRow(const std::string& id, const std::string& name) {
    return {{"id", id}, {"name", name}, {"wind_x_m2", 10}, {"wind_y_m2", 10}, {"walls_complete", true}};
  }
  // in bays
  static json bearing(const std::string& id, const std::string& floor, const std::string& dir, double x0, double y0, double x1, double y1,
                      const std::string& spec = "plywood_n50_150") {
    return {{"id", id}, {"floor", floor}, {"direction", dir}, {"start", {x0 * M, y0 * M}}, {"end", {x1 * M, y1 * M}}, {"height_mm", 2700}, {"spec", spec}, {"verified", true}};
  }
  static json inputs(const json& floors, const json& walls) {
    return {{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", kFake}, {"floors", floors}, {"walls", walls}};
  }
  json report(const json& in) {
    const auto r = construction::checkWallQuantity(m.document(), json{{"inputs", in}}.dump());
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? json::parse(*r) : json{{"rows", json::array()}, {"walls", json::array()}, {"quarter_balance", json::array()}, {"model_differs", json::array()}, {"complete", false}};
  }
  static json rowOf(const json& rows, const std::string& floor, const std::string& direction) {
    for (const auto& r : rows)
      if (r.at("floor") == floor && r.at("direction") == direction) return r;
    ADD_FAILURE() << "no row " << floor << " " << direction;
    return json{{"status", ""}, {"earthquake_m", nullptr}};
  }
  // Floors with everything given, plans in bays from 0,0.
  static json given(const std::string& id, const std::string& name, double weight, double bx, double by) {
    json f = floorRow(id, name);
    f["area_m2"] = 30;
    f["weight_kn"] = weight;
    f["plan"] = {{"x", {0, bx * M}}, {"y", {0, by * M}}};
    return f;
  }
  void save(const json& in) {
    const auto set = m.setWallCalculation(in.dump());
    ASSERT_TRUE(set) << set.message();
  }
  json nValues() {
    const auto made = construction::columnNValues(m.document());
    EXPECT_TRUE(made) << (made ? "" : made.error());
    return made ? json::parse(*made) : json{{"columns", json::array()}, {"status", ""}};
  }
  json column(const std::string& floor, double x, double y) {
    const json r = nValues();
    for (const auto& c : r.at("columns"))
      if (c.at("floor") == floor && std::hypot(c.at("at")[0].get<double>() - x * M, c.at("at")[1].get<double>() - y * M) < 1) return c;
    ADD_FAILURE() << floor << " " << x << "," << y << " " << r.dump().substr(0, 2000);
    return json::object();
  }
  void member(double x, double y, double z0, double z1) {
    Modeler::MemberSpec c;
    c.start = {x, y, z0};
    c.end = {x, y, z1};
    c.section.width = c.section.depth = 120;
    c.up = gp::DX();
    c.role = "column";
    c.materialClass = "timber";
    ASSERT_TRUE(m.createMember(c));
  }
};
}  // namespace

// W1) An L: 10 x 4 m and 5 x 4 m over it (60 m2 in a rectangle of 80). Lw = 0.2 x 117.6 / (0.0196 x 60) = 20 cm/m2. X walls: the low part
// 20 m2 (4.0 m), the high one 10 m2 (2.0 m). 3.6 m and 3.8 m there: 0.90 and 1.90, 壁率比 0.47. With the rectangle: 0.90 and 0.95, 0.95.
TEST_F(LawSafe1Wall, W1TheSidePartsOfAnLAreNotTheRectanglesQuarters) {
  json f = {{"id", "1"}, {"name", "1階"}, {"area_m2", 60}, {"weight_kn", 117.6}, {"wind_x_m2", 1}, {"wind_y_m2", 1}, {"walls_complete", true},
            {"plan", {{"x", {0, 10000}}, {"y", {0, 8000}}}}};
  json low = bearing("low", "1", "X", 0, 0, 1, 0), high = bearing("high", "1", "X", 0, 0, 1, 0);
  low["end"] = {1440, 0};
  high["start"] = {0, 8000};
  high["end"] = {1520, 8000};
  const json walls = json::array({low, high});
  const json bare = rowOf(report(inputs(json::array({f}), walls)).at("quarter_balance"), "1", "X");
  EXPECT_NE(bare.at("status"), "pass") << bare.dump();
  // With the side parts' own areas: short.
  f["side_areas_m2"] = {{"X", {20, 10}}, {"Y", {20, 10}}};
  const json known = rowOf(report(inputs(json::array({f}), walls)).at("quarter_balance"), "1", "X");
  EXPECT_EQ(known.at("status"), "fail") << known.dump();
  EXPECT_NEAR(known.at("wall_ratio").get<double>(), 0.9 / 1.9, 1e-9);
}

// W2) The model's own 1FL a little under the frame's: 「2 階」 was read at the frame's 1FL, so a 下屋's column had a storey over it (L 1.6).
TEST_F(LawSafe1Wall, W2TwoLevelsOfOneStoreyAreNotTwoStoreys) {
  generate({{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}});
  json levels = json::array();
  for (const auto& l : m.levels()) levels.push_back({{"id", l.id}, {"name", l.name}, {"elevation", l.elevation}});
  levels.push_back({{"name", "1FL"}, {"elevation", fl1 - 50}});
  ok("set_levels", {{"levels", levels}});
  wall(ring(8 * M, 6 * M), fl1, fl2);
  wall(ring(4 * M, 6 * M), fl2, fl2 + 2700);
  save(inputs(json::array({given("1", n1, 60, 8, 6), given("2", n2, 30, 4, 6)}), json::array({bearing("n", "1", "X", 6, 6, 7, 6)})));
  const json c = column(n1, 6, 6);
  EXPECT_EQ(c.at("second_floor_above"), false) << c.dump();
  EXPECT_NEAR(c.value("N", -99.0), 2.5 * 0.5 - 0.6, 1e-9) << c.dump();
}

// W3) The same two levels: the 1st storey's columns took the 2nd's Wd. 0.027 x 2900 + 22.5 x 6200 / 2900 = 126.4 mm (120: short), not 94.6.
TEST_F(LawSafe1Wall, W3AColumnTakesItsOwnStoreysWd) {
  ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 500}}, {{"name", "木造架構 1 1FL"}, {"elevation", 550}},
                                {{"name", "2FL"}, {"elevation", 3600}}, {{"name", "木造架構 1 2FL"}, {"elevation", 3650}}}}});
  for (const double x : {0.0, 7280.0})
    for (const double y : {0.0, 5460.0}) {
      member(x, y, 500, 3400);
      member(x, y, 3650, 6350);
    }
  json one = {{"id", "1"}, {"name", "1階"}, {"area_m2", 39.7}, {"lw_cm_m2", 29}, {"lw_source", kFake}, {"wd_n_m2", 6200}, {"wd_source", kFake}};
  json two = {{"id", "2"}, {"name", "2階"}, {"area_m2", 39.7}, {"lw_cm_m2", 15}, {"lw_source", kFake}, {"wd_n_m2", 2100}, {"wd_source", kFake}};
  ok("set_wall_calculation", {{"inputs", inputs(json::array({one, two}), json::array())}});
  bool lower = false, upper = false;
  for (const ColumnRow& r : columnRows(m.document())) {
    if (std::abs(r.distanceMm - 2900) < 1) {
      lower = true;
      ASSERT_TRUE(r.wdNm2);
      EXPECT_DOUBLE_EQ(*r.wdNm2, 6200);
      ASSERT_TRUE(r.requiredMm);
      EXPECT_NEAR(*r.requiredMm, 0.027 * 2900 + 22.5 * 6200 / 2900, 1e-6);
    } else if (std::abs(r.distanceMm - 2700) < 1) {
      upper = true;
      ASSERT_TRUE(r.wdNm2);
      EXPECT_DOUBLE_EQ(*r.wdNm2, 2100);
    }
  }
  EXPECT_TRUE(lower);
  EXPECT_TRUE(upper);
}

// W4) A frame of two storeys, the 1st alone in the inputs: it was a one-storey house's N (L 0.6, no A2), 「evaluated」.
TEST_F(LawSafe1Wall, W4AStoreyLeftOutOfTheInputsIsNotNoStoreyAbove) {
  generate({{"x_bays", 4}, {"y_bays", 2}, {"storeys", 2}, {"braces", json::array()}});
  save(inputs(json::array({given("1", n1, 60, 4, 2)}), json::array({bearing("a", "1", "X", 2, 0, 3, 0)})));
  const json c = column(n1, 2, 0);
  EXPECT_NE(c.value("status", std::string()), "evaluated") << c.dump();
  EXPECT_NE(nValues().at("status"), "evaluated");
}

// W5) The floors given from the top: the 1st storey's Σwi was its own weight alone.
TEST_F(LawSafe1Wall, W5FloorsGivenFromTheTopAreNotReadAsFromTheBottom) {
  house();
  const json one = floorRow("1", n1), two = floorRow("2", n2);
  const json right = rowOf(report(inputs(json::array({one, two}), json::array())).at("rows"), "1", "X");
  ASSERT_TRUE(right.at("earthquake_m").is_number()) << right.dump().substr(0, 2000);
  const json wrong = rowOf(report(inputs(json::array({two, one}), json::array())).at("rows"), "1", "X");
  if (wrong.at("earthquake_m").is_number() && wrong.at("status") != "not_evaluated") {
    EXPECT_GE(wrong.at("earthquake_m").get<double>(), right.at("earthquake_m").get<double>() - 1e-9);
  }
}

// W6) たすき掛け (4.0) in the inputs, one 筋かい in the frame.
TEST_F(LawSafe1Wall, W6ACrossOfWhichOneBraceIsLeftIsNotCountedAsACross) {
  const json up = {{"storey", 1}, {"from", {1, 0}}, {"to", {2, 0}}}, down = {{"storey", 1}, {"from", {2, 0}}, {"to", {1, 0}}};
  const json in = inputs(json::array({given("1", "1階", 60, 4, 2), given("2", "2階", 30, 4, 2)}), json::array({bearing("c", "1", "X", 1, 0, 2, 0, "brace_cross_45x90")}));
  const json made = generate({{"x_bays", 4}, {"y_bays", 2}, {"storeys", 2}, {"braces", json::array({up})}});
  const json single = report(in).at("walls").at(0);
  EXPECT_EQ(single.at("status"), "not_evaluated") << single.dump();
  // both of them there: counted as before
  ok("generate_frame", {{"replace", made.at("frame")}, {"inputs", {{"x_bays", 4}, {"y_bays", 2}, {"storeys", 2}, {"braces", json::array({up, down})}}},
                        {"preview", false}, {"expected_revision", m.history().revision()}});
  const json both = report(in).at("walls").at(0);
  EXPECT_EQ(both.at("status"), "evaluated") << both.dump();
}

// W7) A wall 30 mm off the columns' line is in the 存在壁量 and no column of it is in the N values: not all evaluated.
TEST_F(LawSafe1Wall, W7AWallWithNoColumnAtItsEndsIsSaidInTheNValues) {
  generate({{"x_bays", 4}, {"y_bays", 2}, {"storeys", 2}, {"braces", json::array()}});
  const double off = 30 / M;
  save(inputs(json::array({given("1", n1, 60, 4, 2), given("2", n2, 30, 4, 2)}),
              json::array({bearing("a", "1", "X", 0, 0, 1, 0), bearing("b", "1", "X", 2, off, 3, off)})));
  const json r = nValues();
  EXPECT_NE(r.at("status"), "evaluated") << r.at("reasons").dump();
  EXPECT_NE(r.at("reasons").dump().find("柱がありません"), std::string::npos) << r.at("reasons").dump();
}

// W8) The same wall entered twice, 5 mm apart.
TEST_F(LawSafe1Wall, W8OneWallEnteredTwiceAFewMillimetresApartIsNotTwo) {
  const double off = 5 / M;
  const json r = report(inputs(json::array({given("1", "1階", 60, 4, 2)}), json::array({bearing("a", "1", "X", 0, 0, 1, 0), bearing("b", "1", "X", 0, off, 1, off)})));
  for (const auto& w : r.at("walls")) EXPECT_EQ(w.at("status"), "not_evaluated") << w.dump();
  EXPECT_EQ(rowOf(r.at("rows"), "1", "X").at("status"), "not_evaluated");
}

// W9) The plan kept from a house two bays shorter, the area left to the model: the 四分割's strips are of the old house.
TEST_F(LawSafe1Wall, W9APlanThatIsNotTheModelsIsSaid) {
  house();
  json one = floorRow("1", n1), two = floorRow("2", n2);
  one["plan"] = two["plan"] = {{"x", {0, 6 * M}}, {"y", {0, 6 * M}}};
  const json stale = report(inputs(json::array({one, two}), json::array()));
  bool said = false;
  for (const auto& d : stale.at("model_differs")) said = said || d.at("key") == "plan";
  EXPECT_TRUE(said) << stale.at("model_differs").dump();
  one["plan"] = two["plan"] = {{"x", {0, 8 * M}}, {"y", {0, 6 * M}}};
  const json now = report(inputs(json::array({one, two}), json::array()));
  for (const auto& d : now.at("model_differs")) EXPECT_NE(d.at("key"), "plan") << d.dump();
}

// W10) The weight given by hand and the 2nd storey not in the inputs: nothing said that it has no row.
TEST_F(LawSafe1Wall, W10AStoreyWithNoRowKeepsTheCalculationOpen) {
  house();
  const json r = report(inputs(json::array({given("1", n1, 60, 8, 6)}), json::array()));
  EXPECT_EQ(r.at("complete"), false);
  bool named = false;
  for (const auto& row : r.at("rows"))
    if (row.at("status") == "not_evaluated" && row.at("reasons").dump().find(n2) != std::string::npos) named = true;
  EXPECT_TRUE(named);
}

// W11) A window put in the interval of a 面材 wall afterwards (a 筋かい there is seen already: lane auditfix1).
TEST_F(LawSafe1Wall, W11ABoardWallWithAWindowInItIsNotCounted) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
  const std::string host = ok("create_wall", {{"points", {{0, 0}, {4 * M, 0}}}, {"type", "exterior_siding"}, {"base", 0}, {"height", 2900}}).at("ids")[0];
  const json in = inputs(json::array({given("1", "1FL", 60, 4, 2)}), json::array({bearing("in", "1", "X", 1, 0, 2, 0), bearing("beside", "1", "X", 3, 0, 4, 0)}));
  const json before = report(in);
  ASSERT_EQ(before.at("walls").size(), 2u);
  for (const auto& w : before.at("walls")) EXPECT_EQ(w.at("status"), "evaluated") << w.dump();
  ok("place_openings", {{"host", host}, {"face_normal", {0, -1, 0}}, {"at", {1.5 * M, 0, 1450}}, {"sill", 900}, {"width", 700}, {"height", 1100}});
  const json after = report(in);
  for (const auto& w : after.at("walls"))
    EXPECT_EQ(w.at("status"), w.at("id") == "in" ? "not_evaluated" : "evaluated") << w.dump();
}
