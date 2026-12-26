// Lane wallrates2 (docs/lanes/wallrates2.md): 面材 standing on the floor (床勝ち) as 昭56建告1100号 第一第六号 writes it
// (令6国交告447号 新旧対照表 001746169.pdf p.5, 別表第四 pp.24-27, read 2026-12-18): a 受け材 of 3 cm × 4 cm at least
// (6 cm wide for 別表第四 (一)〜(三)) nailed through the floor board into the 横架材 with N75 / NZ75 (at 12 / 20 / 30 cm at
// most), the 面材 nailed to it and to the columns, studs and the beam over; the ratio of 別表第四 (gypsum A 1.6, B 1.0,
// not 別表第二's 1.7, 1.2). The frame makes the 受け材; the wall quantity counts the wall when they are there.
#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/BearingWall.h"
#include "sbr/ConstructionCheck.h"
#include "sbr/ConstructionWall.h"
#include "sbr/PanelWalls.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

json table() { return json::parse(construction::wallTables()); }

struct FloorReceiver : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  ObjectId interior, frame;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2000);
    return r.value("result", json::object());
  }
  double level(const std::string& suffix) {
    for (const auto& l : m.document().settings().levels)
      if (l.name.size() >= suffix.size() && l.name.compare(l.name.size() - suffix.size(), suffix.size(), suffix) == 0)
        return l.elevation;
    ADD_FAILURE() << "no level " << suffix;
    return 0;
  }
  static json floor(std::string id, double area, double weight) {
    return json{{"id", id}, {"name", id + "階"}, {"area_m2", area}, {"weight_kn", weight}, {"wind_x_m2", 12},
                {"wind_y_m2", 12}, {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
  }
  static json wall(std::string id, std::string floor, std::string direction, json start, json end) {
    return {{"id", id}, {"floor", floor}, {"direction", direction}, {"spec", "brace_45x90"}, {"start", start},
            {"end", end}, {"height_mm", 2700}, {"verified", true}};
  }
  json given;
  // The house of tests/test_facepanel.cpp: a 6 x 4 bays two-storey frame (braces at two corners each way), its 布基礎,
  // the outline drawn as 外壁 (構造用合板 9 and 石膏ボード 12.5 layers), an interior wall on X4, the wall calculation.
  void house(double weight1 = 40, double weight2 = 20) {
    const auto br = [](int storey, int i, int j, int u, int v) {
      return json{{"storey", storey}, {"from", {i, j}}, {"to", {u, v}}};
    };
    json inputs = {{"x_bays", 6}, {"y_bays", 4},
                   {"braces", json::array({br(1, 0, 0, 1, 0), br(1, 5, 4, 6, 4), br(1, 0, 0, 0, 1), br(1, 6, 3, 6, 4),
                                           br(2, 0, 0, 1, 0), br(2, 5, 4, 6, 4), br(2, 0, 0, 0, 1), br(2, 6, 3, 6, 4)})}};
    const json made = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    frame = made.value("frame", std::string());
    ok("generate_foundation", {{"inputs", {{"frame", frame}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    const double fl1 = level("1FL"), fl2 = level("2FL");
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                       {"type", "exterior_siding"}, {"height", fl2 - fl1}, {"base", fl1}});
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                       {"type", "exterior_siding"}, {"height", 2600}, {"base", fl2}});
    interior = ok("create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"},
                                  {"height", fl2 - fl1}, {"base", fl1}}).at("ids")[0];
    given = {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
             {"input_basis", "計算テストの仮想入力（実建物ではない）"},
             {"floors", {floor("1", 19.87, weight1), floor("2", 19.87, weight2)}},
             {"walls", {wall("a", "1", "X", {0, 0}, {M, 0}), wall("b", "1", "X", {5 * M, 4 * M}, {6 * M, 4 * M}),
                        wall("c", "1", "Y", {0, 0}, {0, M}), wall("d", "1", "Y", {6 * M, 3 * M}, {6 * M, 4 * M}),
                        wall("e", "2", "X", {0, 0}, {M, 0}), wall("f", "2", "X", {5 * M, 4 * M}, {6 * M, 4 * M}),
                        wall("g", "2", "Y", {0, 0}, {0, M}), wall("h", "2", "Y", {6 * M, 3 * M}, {6 * M, 4 * M})}}};
    ok("set_wall_calculation", {{"inputs", given}});
  }
  json add(json args) {
    const json preview = ok("add_bearing_wall", args);
    if (preview.value("status", std::string()) != "ok") return preview;
    args["preview"] = false;
    args["expected_revision"] = preview.at("revision");
    return ok("add_bearing_wall", args);
  }
  std::vector<const Object*> parts(const std::string& wallId, const std::string& kind) {
    std::vector<const Object*> out;
    for (const auto& o : m.document().objects()) {
      const auto w = o.attributes.find("bearing_wall"), k = o.attributes.find("kind");
      if (w != o.attributes.end() && w->second == wallId && k != o.attributes.end() && k->second == kind) out.push_back(&o);
    }
    return out;
  }
  std::string a(const Object* o, const std::string& key) {
    const auto it = o->attributes.find(key);
    return it == o->attributes.end() ? "" : it->second;
  }
  json quantity() { return ok("check_wall_quantity"); }
  json quarters() { return quantity().at("quarter_balance"); }
  double existing(const std::string& floor, const std::string& direction) {
    const json r = row(floor, direction);
    if (!r.value("existing_m", json()).is_number()) {
      ADD_FAILURE() << floor << direction << " " << r.dump().substr(0, 3000);
      return -1e9;
    }
    return r.at("existing_m").get<double>();
  }
  json quantityWall(const std::string& id) {
    const json q = quantity();  // kept: the loop refers into it
    for (const auto& w : q.at("walls"))
      if (w.at("id") == id) return w;
    return json();
  }
  json row(const std::string& floor, const std::string& direction) {
    const json q = quantity();
    for (const auto& r : q.at("rows"))
      if (r.at("floor") == floor && r.at("direction") == direction) return r;
    return json();
  }
};

}  // namespace

// 別表第四 (一)〜(八): the rows, ratios, 受け材 widths and nail spacings.
TEST(FloorReceiverTable, TheNoticeRows) {
  const json t = construction::panelData().at("floor_receiver");
  const std::map<std::string, std::tuple<double, double, double>> rows = {
      {"1", {4.3, 60, 120}}, {"2", {3.7, 60, 120}}, {"3", {3.7, 60, 120}}, {"4", {2.5, 40, 200}},
      {"5", {2.5, 40, 200}}, {"10", {1.6, 40, 300}}, {"11", {1.0, 40, 300}}, {"12", {0.9, 40, 300}}};
  for (const auto& [item, v] : rows) {
    ASSERT_TRUE(t.at("items").contains(item)) << item;
    const json& r = t.at("items").at(item);
    EXPECT_DOUBLE_EQ(r.at("ratio").get<double>(), std::get<0>(v)) << item;
    EXPECT_DOUBLE_EQ(r.at("receiver_width_min_mm").get<double>(), std::get<1>(v)) << item;
    EXPECT_DOUBLE_EQ(r.at("nail_spacing_max_mm").get<double>(), std::get<2>(v)) << item;
  }
  for (const char* item : {"6", "7", "8", "9", "13", "14"}) EXPECT_FALSE(t.at("items").contains(item)) << item;
  EXPECT_DOUBLE_EQ(t.at("receiver_thickness_min_mm").get<double>(), 30);
}

// A plywood (四) wall on the inner line over the floor: the frame makes the 受け材 between the uprights on the floor, the
// sheets stand on them, PNL-02 passes, and the wall is counted at 別表第四 (四) 2.5.
TEST_F(FloorReceiver, AnInnerWallOnTheFloorIsCounted) {
  house();
  const double before = existing("1", "Y");
  const json r = add({{"wall", interior}, {"from", "X4/Y3"}, {"to", "X4/Y4"}, {"kind", "plywood_n50_150"}, {"verified", true}});
  ASSERT_EQ(r.value("preview", true), false) << r.value("refused", json()).dump().substr(0, 3000);
  int receivers = 0;
  for (const auto& o : m.document().objects())
    if (a(&o, "bearing_wall") == r.at("id").get<std::string>() && a(&o, "panel_support") == "floor_receiver") {
      ++receivers;
      EXPECT_EQ(a(&o, "receiver_nail"), "N75");
      EXPECT_EQ(a(&o, "receiver_nail_spacing_mm"), "200");
    }
  EXPECT_GT(receivers, 0);
  const json w = quantityWall(r.at("id"));
  EXPECT_TRUE(w.at("reasons").empty()) << w.dump().substr(0, 2000);
  EXPECT_NEAR(w.value("ratio", 0.0), 2.5, 1e-9);
  EXPECT_NEAR(existing("1", "Y") - before, 2.5 * M / 1000, 0.01);
  const json c = ok("check_frame", {{"rules", {"PNL-02"}}});
  for (const auto& row : c.at("results"))
    if (row.at("rule") == "PNL-02") EXPECT_EQ(row.at("status"), "pass") << row.dump().substr(0, 1500);
}

// A 構造用せっこうボードA種 on the inside of the outer wall stands on the floor: counted at 別表第四 (六) 1.6 (not 別表第二's 1.7).
TEST_F(FloorReceiver, GypsumOnTheFloorTakesTheFourthTablesRatio) {
  house();
  const double before = existing("1", "Y");
  const json r = add({{"from", "X1/Y2"}, {"to", "X1/Y3"}, {"storey", 1}, {"kind", "gypsum_structural_a_150"}, {"verified", true}});
  ASSERT_EQ(r.value("preview", true), false) << r.value("refused", json()).dump().substr(0, 3000);
  const json w = quantityWall(r.at("id"));
  EXPECT_TRUE(w.at("reasons").empty()) << w.dump().substr(0, 2000);
  EXPECT_NEAR(w.value("ratio", 0.0), 1.6, 1e-9);
  EXPECT_NEAR(existing("1", "Y") - before, 1.6 * M / 1000, 0.01);
}

// A row 別表第四 has not (シージングボード) on the floor: not counted, told why.
TEST_F(FloorReceiver, ARowTheFourthTableHasNotIsNotCounted) {
  house();
  const json r = add({{"wall", interior}, {"from", "X4/Y3"}, {"to", "X4/Y4"}, {"kind", "sheathing_sn40_100"}, {"verified", true}});
  ASSERT_EQ(r.value("preview", true), false) << r.value("refused", json()).dump().substr(0, 3000);
  const json w = quantityWall(r.at("id"));
  bool told = false;
  for (const auto& why : w.at("reasons")) told |= why.get<std::string>().find("別表第四") != std::string::npos;
  EXPECT_TRUE(told) << w.dump().substr(0, 2000);
}

// 別表第一 (一) の土塗壁 0.5 (447号 p.12, read 2026-12-18): a row of the wall table, not a frame part (as 木ずり).
TEST(FloorReceiverTable, MudWallOfTheFirstTable) {
  const json e = json::parse(construction::wallTables()).at("entries");
  ASSERT_TRUE(e.contains("mud_wall"));
  EXPECT_DOUBLE_EQ(e.at("mud_wall").at("ratio").get<double>(), 0.5);
  EXPECT_FALSE(e.at("mud_wall").at("brace").get<bool>());
  EXPECT_EQ(e.at("mud_wall").value("table1_item", std::string()), "1");
}
