// Lane wallsafe1 (docs/lanes/wallsafe1.md): what the wall quantity (令第46条, 告示1100号) and the N value (告示1460号) read on the
// unsafe side, each on a house of the test's own; and the examples E to N held against what they were before.
// Every weight and strength the table does not give is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/ConstructionAssist.h"
#include "sbr/ConstructionWall.h"
#include "sbr/LimitText.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const char* kFake = "計算テストの仮の値";

struct WallSafe1 : testing::Test {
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
  // 8 x 6 bays, two storeys, a gable roof, walls round both storeys up to the eaves, the loads the weight asks for.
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
  json floorRow(const char* id, const std::string& name) const {
    return {{"id", id}, {"name", name}, {"wind_x_m2", 30}, {"wind_y_m2", 30}, {"walls_complete", true}};
  }
  // The 1st storey's row (X) of the wall quantity with these storeys, no weight given: Σwi from the model.
  json quantity(const json& floors) {
    const json in = {{"height_m", 7}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", kFake}, {"floors", floors}, {"walls", json::array()}};
    const auto r = construction::checkWallQuantity(m.document(), json{{"inputs", in}}.dump());
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? json::parse(*r).at("rows").at(0) : json::object();
  }

  // ---- the N value
  static json bearing(const std::string& id, const std::string& floor, const std::string& dir, double x0, double y0, double x1, double y1,
                      const std::string& spec = "plywood_n50_150") {
    return {{"id", id}, {"floor", floor}, {"direction", dir}, {"start", {x0 * M, y0 * M}}, {"end", {x1 * M, y1 * M}}, {"height_mm", 2700}, {"spec", spec}, {"verified", true}};
  }
  // plan2 null: the second storey's plan is not given.
  void walls(const json& list, const json& plan2, double bx, double by) {
    json one = {{"id", "1"}, {"name", n1}, {"area_m2", 30}, {"weight_kn", 60}, {"wind_x_m2", 30}, {"wind_y_m2", 30}, {"walls_complete", true},
                {"plan", {{"x", {0, bx * M}}, {"y", {0, by * M}}}}};
    json two = {{"id", "2"}, {"name", n2}, {"area_m2", 30}, {"weight_kn", 30}, {"wind_x_m2", 15}, {"wind_y_m2", 15}, {"walls_complete", true}};
    if (!plan2.is_null()) two["plan"] = plan2;
    json t = json::parse(construction::wallTables());
    t["version"] = "wallsafe1-test-v1";
    t["normative"] = "user";
    t["source"]["name"] = "計算テストの独自表（実の資料ではない）";
    t["entries"]["board5"] = {{"name", "面材（計算テスト 5.0）"}, {"ratio", 5.0}, {"brace", false}, {"conditions", "計算テスト"}};
    const auto set = m.setWallCalculation(json{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", kFake},
                                               {"floors", {one, two}}, {"walls", list}, {"table_snapshot", t}}.dump());
    ASSERT_TRUE(set) << set.message();
  }
  json column(const std::string& floor, double x, double y) {
    const auto made = construction::columnNValues(m.document());
    EXPECT_TRUE(made);
    const json r = json::parse(*made);
    for (const auto& c : r.at("columns"))
      if (c.at("floor") == floor && std::hypot(c.at("at")[0].get<double>() - x * M, c.at("at")[1].get<double>() - y * M) < 1) return c;
    ADD_FAILURE() << floor << " " << x << "," << y << " " << r.dump().substr(0, 2000);
    return json::object();
  }
  // The 2nd storey's column with `left` and `right` at its sides along X.
  json between(const std::string& left, const std::string& right) {
    walls(json::array({bearing("l", "2", "X", 1, 0, 2, 0, left), bearing("r", "2", "X", 2, 0, 3, 0, right)}), json{{"x", {0, 4 * M}}, {"y", {0, 2 * M}}}, 4, 2);
    return column(n2, 2, 0).at("directions").at("X");
  }
};
}  // namespace

// 1) The 2nd storey's walls do not close: no storey to the area table. With the 1st alone in the inputs it was a one-storey house's weight.
TEST_F(WallSafe1, AStoreyThatIsNotReadIsNamedInTheWeight) {
  house();
  const json both = json::array({floorRow("1", n1), floorRow("2", n2)}), one = json::array({floorRow("1", n1)});
  EXPECT_TRUE(quantity(both).at("seismic_weight").at("sum_kn").is_number()) << quantity(both).at("seismic_weight").at("missing").dump();
  for (const auto& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "wall" && std::abs(m.document().worldBounds(o).CornerMin().Z() - fl2) < 5) {
      ok("delete", {{"ids", json::array({o.id})}});
      break;
    }
  for (const json& floors : {both, one}) {
    const json r = quantity(floors);
    EXPECT_TRUE(r.at("seismic_weight").at("sum_kn").is_null()) << floors.size() << " " << r.at("seismic_weight").at("sum_kn").dump();
    EXPECT_NE(r.at("status"), "pass");
    EXPECT_TRUE(r.at("earthquake_m").is_null());
    EXPECT_NE(r.at("seismic_weight").at("missing").dump().find(n2 + "：壁が立っているのに"), std::string::npos) << r.at("seismic_weight").at("missing").dump();
  }
}
// The same with a 2nd storey that is read, and not in the inputs.
TEST_F(WallSafe1, AStoreyNotInTheInputsIsNamedInTheWeight) {
  house();
  const json r = quantity(json::array({floorRow("1", n1)}));
  EXPECT_TRUE(r.at("seismic_weight").at("sum_kn").is_null()) << r.at("seismic_weight").at("sum_kn").dump();
  EXPECT_NE(r.at("seismic_weight").at("missing").dump().find(n2), std::string::npos) << r.at("seismic_weight").at("missing").dump();
}

// 2) Walls up to the eaves only: the gable's triangle, and a 片流れ's high side, are the building's face to the wind.
TEST_F(WallSafe1, TheGableTriangleIsInTheWindArea) {
  wall(ring(8000, 6000), 0, 3000);
  ok("create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"height", 3000}, {"pitch", 4}, {"eave", 0}, {"gable_eave", 0}, {"kind", "gable"}});
  const double hand = 6000.0 * 3000 + 6000.0 * 1200 / 2;  // the wall and the triangle; the roof's own thickness is over it
  const double area = construction::windStoreyAreas(m.document(), true, {0}).at(0);
  EXPECT_GE(area, hand - 6000 * 25);
  // the rough estimate beside it (structure_assist's 'wind'), of the same bodies
  const json r = ok("structure_assist", {{"storeys", {{{"id", "1"}, {"fl", 0}}}}, {"wind_cut_mm", 0}});
  EXPECT_GE(r.at("wind")[0].at("wind_x_m2").get<double>(), (hand - 6000 * 25) / 1e6) << r.at("wind").dump();
}
TEST_F(WallSafe1, TheHighSideOfAShedRoofIsInTheWindArea) {
  wall(ring(8000, 6000), 0, 3000);
  ok("create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"height", 3000}, {"pitch", 4}, {"eave", 0}, {"gable_eave", 0}, {"kind", "shed"}, {"fall", {0, 1}}});
  const double end = 6000.0 * 3000 + 6000.0 * 2400 / 2, side = 8000.0 * 5400;  // the wind along X meets the triangle, along Y the high side
  const auto x = construction::windStoreyAreas(m.document(), true, {0}), y = construction::windStoreyAreas(m.document(), false, {0});
  EXPECT_GE(x.at(0), end - 6000 * 25);
  EXPECT_GE(y.at(0), side - 8000 * 25);
  const json r = ok("structure_assist", {{"storeys", {{{"id", "1"}, {"fl", 0}}}}, {"wind_cut_mm", 0}});
  EXPECT_GE(r.at("wind")[0].at("wind_x_m2").get<double>(), (end - 6000 * 25) / 1e6) << r.at("wind").dump();
  EXPECT_GE(r.at("wind")[0].at("wind_y_m2").get<double>(), (side - 8000 * 25) / 1e6) << r.at("wind").dump();
}

// The wind pressure's faces (令第87条) are made of the same bodies: the triangle and the high side meet the wind there too.
TEST_F(WallSafe1, TheOpenEndsUnderARoofMeetTheWindPressure) {
  for (const char* kind : {"gable", "shed"}) {
    Modeler model;
    api::CommandApi here{model};
    const auto done = [&](const std::string& command, const json& args) {
      const json r = json::parse(here.execute(json{{"command", command}, {"args", args}}.dump()));
      EXPECT_TRUE(r.value("ok", false)) << kind << " " << command << ": " << r.dump().substr(0, 600);
      return r.value("result", json::object());
    };
    done("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    done("create_wall", {{"points", ring(8000, 6000)}, {"type", "exterior_lath_mortar"}, {"height", 3000}, {"base", 0}});
    json roof = {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"height", 3000}, {"pitch", 4}, {"eave", 0}, {"gable_eave", 0}, {"kind", kind}};
    if (std::string(kind) == "shed") roof["fall"] = {0, 1};
    done("create_roof", roof);
    const json r = done("set_wind_load", {{"roughness", "III"}, {"split", "fl1350"}});
    const double wall = 6000.0 * (3000 - 1350), triangle = 6000.0 * (std::string(kind) == "shed" ? 2400 : 1200) / 2;
    for (const auto& x : r.at("rows")) {
      if (x.at("direction") == "X") EXPECT_GE(x.at("area_m2").get<double>(), (wall + triangle - 6000 * 25) / 1e6) << kind << " " << x.dump();
      if (x.at("direction") == "Y" && std::string(kind) == "shed") EXPECT_GE(x.at("area_m2").get<double>(), 8000.0 * (5400 - 1350 - 25) / 1e6) << x.dump();
    }
  }
}

// 3) A 筋かい 45×90 (2.0) with its top on the column at the left, 面材 at the right. Toward the right the 筋かい is pulled (1.5) and presses the
// column down, the 面材 pulls it up: 5.0 − 1.5 = 3.5 (it was |2.0 ＋ 0.5 − 5.0| = 2.5), and 2.5 − 1.5 = 1.0 (it was 0).
TEST_F(WallSafe1, ABraceAndABoardOnTheOtherSideDoNotCancelOut) {
  generate({{"x_bays", 4}, {"y_bays", 2}, {"braces", json::array({{{"storey", 2}, {"from", {1, 0}}, {"to", {2, 0}}}})}});
  json x = between("brace_45x90", "board5");
  EXPECT_EQ(x.at("brace_left"), "柱頭に筋かい") << x.dump();
  EXPECT_NEAR(x.at("A1").get<double>(), 3.5, 1e-9) << x.dump();
  EXPECT_NEAR(x.at("N").get<double>(), 3.5 * 0.5 - 0.6, 1e-9);
  x = between("brace_45x90", "plywood_n50_150");
  EXPECT_NEAR(x.at("A1").get<double>(), 1.0, 1e-9) << x.dump();
}
TEST_F(WallSafe1, ABraceAndABoardMirrored) {
  generate({{"x_bays", 4}, {"y_bays", 2}, {"braces", json::array({{{"storey", 2}, {"from", {3, 0}}, {"to", {2, 0}}}})}});
  const json x = between("board5", "brace_45x90");
  EXPECT_EQ(x.at("brace_right"), "柱頭に筋かい") << x.dump();
  EXPECT_NEAR(x.at("A1").get<double>(), 3.5, 1e-9) << x.dump();
}
// Its foot on the column: toward the right it is pressed (2.5): 5.0 − 2.5; toward the left pulled (1.5): 1.5 − 5.0. The table's way: |2.0 − 0.5 − 5.0| = 3.5.
TEST_F(WallSafe1, ABracesFootAndABoardAreNotLessThanBefore) {
  generate({{"x_bays", 4}, {"y_bays", 2}, {"braces", json::array({{{"storey", 2}, {"from", {2, 0}}, {"to", {1, 0}}}})}});
  const json x = between("brace_45x90", "board5");
  EXPECT_EQ(x.at("brace_left"), "柱脚に筋かい") << x.dump();
  EXPECT_NEAR(x.at("A1").get<double>(), 3.5, 1e-9) << x.dump();
}

// 4) The second storey an L in its rectangle: over the notch there is none (L 0.6, not 1.6).
TEST_F(WallSafe1, UnderTheNotchOfTheSecondStoreyThereIsNoStoreyAbove) {
  generate({{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}});
  wall(ring(8 * M, 6 * M), fl1, fl2);
  wall(json::array({{0, 0}, {8 * M, 0}, {8 * M, 3 * M}, {4 * M, 3 * M}, {4 * M, 6 * M}, {0, 6 * M}, {0, 0}}), fl2, fl2 + 2700);
  walls(json::array({bearing("n", "1", "X", 6, 6, 7, 6), bearing("s", "1", "X", 2, 0, 3, 0), bearing("u", "2", "X", 2, 0, 3, 0)}),
        json{{"x", {0, 8 * M}}, {"y", {0, 6 * M}}}, 8, 6);
  const json notch = column(n1, 6, 6);
  EXPECT_EQ(notch.at("second_floor_above"), false) << notch.dump();
  EXPECT_NEAR(notch.at("N").get<double>(), 2.5 * 0.5 - 0.6, 1e-9);
  EXPECT_EQ(column(n1, 2, 0).at("second_floor_above"), true);
}
// Neither the second storey's walls nor its plan: whether a storey is above is not known (it was 「no」, and A2 left out).
TEST_F(WallSafe1, AStoreyAboveThatIsNotKnownIsNotNone) {
  generate({{"x_bays", 4}, {"y_bays", 2}, {"braces", json::array()}});
  const json list = json::array({bearing("a", "1", "X", 0, 0, 1, 0), bearing("b", "2", "X", 0, 0, 1, 0), bearing("c", "1", "X", 2, 0, 3, 0)});
  walls(list, json{{"x", {0, 4 * M}}, {"y", {0, 2 * M}}}, 4, 2);
  EXPECT_NEAR(column(n1, 0, 0).at("N").get<double>(), 2.5 * 0.8 * 2 - 1.0, 1e-9);
  walls(list, json(), 4, 2);
  EXPECT_NE(column(n1, 0, 0).value("status", std::string()), "evaluated") << column(n1, 0, 0).dump();
  EXPECT_NE(column(n1, 2, 0).value("status", std::string()), "evaluated") << column(n1, 2, 0).dump();
}

// 5) A wall from under the 1st floor (from the foundation's top) up to the 2nd is weighed (lane codereview1); a low fence is not.
TEST_F(WallSafe1, AWallFromUnderTheFirstFloorIsWeighed) {
  house();
  const std::vector<SeismicStorey> storeys = {{"1", n1, fl1, 39.75}, {"2", n2, fl2, 39.75}};
  const auto total = [&] {
    double a = 0;
    for (const auto& w : seismicWallShares(m.document(), storeys))
      if (w.storey == 0) a += w.areaM2;
    return a;
  };
  const double before = total();
  wall(json::array({{0, 9000}, {4000, 9000}}), fl1 - 250, fl2);
  EXPECT_GE(total() - before, 4 * (fl2 - fl1) / 2 / 1000);
}

// 6) A number a little beyond its limit is not written as the limit.
TEST(WallSafe1Text, ANumberBeyondItsLimitIsNotWrittenAsTheLimit) {
  EXPECT_EQ(besideLimit(1.004, 1, 2, true), "1.004");
  EXPECT_EQ(besideLimit(1.004, 1, 2, false), "1.00");
  EXPECT_EQ(besideLimit(100.3, 100, 0, true), "100.3");
  EXPECT_EQ(besideLimit(0.4996, 0.5, 2, true), "0.4996");
  EXPECT_EQ(besideLimit(12.344, 12.3449, 2, true), "12.344");  // the two written with the same digits
  EXPECT_EQ(besideLimit(12.3449, 12.344, 2, true), "12.345");
  EXPECT_EQ(besideLimit(1.2, 1, 2, true), "1.20");
  EXPECT_DOUBLE_EQ(ratioRounded(1.0004, 3), 1.001);
  EXPECT_DOUBLE_EQ(ratioRounded(1.0, 3), 1.0);
  EXPECT_DOUBLE_EQ(ratioRounded(0.9996, 3), 1.0);
}

// The examples as they are saved: the wall quantity, the 四分割, the N values and the 見付面積, against tests/data/wallsafe1_examples.json
// (made before this lane's changes; each value changed since is named in docs/lanes/wallsafe1.md).
namespace {
json numberAt(const json& j, const char* key) {
  if (!j.contains(key) || !j.at(key).is_number()) return nullptr;
  return std::round(j.at(key).get<double>() * 1000) / 1000;
}
json summary(Modeler& m) {
  json out = {{"rows", json::object()}, {"quarter", json::object()}, {"n", json::object()}, {"wind", json::object()}};
  const auto made = construction::checkWallQuantity(m.document());
  if (!made) return {{"error", made.error()}};
  const json r = json::parse(*made);
  for (const auto& x : r.at("rows")) {
    json weight = nullptr;
    if (x.contains("seismic_weight")) weight = numberAt(x.at("seismic_weight"), "sum_kn");
    out["rows"][x.value("name", std::string()) + " " + x.value("direction", std::string())] = {x.at("status"), numberAt(x, "required_m"), numberAt(x, "existing_m"), weight};
  }
  for (const auto& x : r.value("quarter_balance", json::array()))
    out["quarter"][x.value("name", x.value("floor", std::string())) + " " + x.value("direction", std::string())] = {x.value("status", std::string()), numberAt(x, "wall_ratio")};
  if (const auto n = construction::columnNValues(m.document())) {
    const json v = json::parse(*n);
    for (const auto& c : v.at("columns"))
      out["n"][c.value("floor", std::string()) + " #" + c.at("number").dump()] = {c.value("status", std::string()), numberAt(c, "N"), c.value("joint", std::string()), c.value("second_floor_above", json())};
  }
  if (const auto a = construction::structureAssist(m.document())) {
    const json v = json::parse(*a);
    for (const char* key : {"suggested_wall_floors", "wind"})
      for (const auto& f : v.value(key, json::array())) out["wind"][key].push_back({numberAt(f, "wind_x_m2"), numberAt(f, "wind_y_m2")});
  }
  return out;
}
class WallSafe1Examples : public testing::TestWithParam<const char*> {};
}  // namespace

TEST_P(WallSafe1Examples, AreAsWritten) {
  const std::string name = GetParam();
  const std::filesystem::path root = SBR_SOURCE_DIR;
  Modeler m;
  api::CommandApi api(m);
  const json opened = json::parse(api.execute(json{{"command", "open"}, {"args", {{"path", (root / "examples" / ("example_" + name + ".sbr")).string()}}}}.dump()));
  ASSERT_TRUE(opened.value("ok", false)) << opened.dump().substr(0, 500);
  const json now = summary(m);
  json before = json::object();
  std::ifstream file(root / "tests" / "data" / "wallsafe1_examples.json", std::ios::binary);
  if (file) before = json::parse(file).value(name, json::object());
  // Every line on its own, so that the log of a failure is the record.
  int differ = 0;
  for (const char* part : {"rows", "quarter", "n", "wind"}) {
    const json a = before.value(part, json::object()), b = now.value(part, json::object());
    for (const auto& [key, value] : b.items())
      if (!a.contains(key) || a.at(key) != value) ++differ, std::cout << "WS1 " << name << "|" << part << "|" << key << "|" << (a.contains(key) ? a.at(key).dump() : "-") << "|" << value.dump() << "\n";
    for (const auto& [key, value] : a.items())
      if (!b.contains(key)) ++differ, std::cout << "WS1 " << name << "|" << part << "|" << key << "|" << value.dump() << "|-\n";
  }
  EXPECT_EQ(differ, 0) << now.value("error", std::string());
}
INSTANTIATE_TEST_SUITE_P(EtoN, WallSafe1Examples, testing::Values("e", "f", "g", "h", "i", "j", "k", "n"));
