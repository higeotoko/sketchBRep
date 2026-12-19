// Lane wallrates3 (docs/lanes/wallrates3.md): the rest of 昭56建告1100号 第一 as the 447号 新旧対照表 writes it
// (001746169.pdf pp.3-8, 別表第三 pp.19-24, read 2026-12-20) and 別表第五 (447号: 「(略)」, the 改正前 別表第四 of the
// MLIT notice DB 00006627.pdf p.9, read 2026-12-20): 第三号 胴縁 0.5, 第四号 真壁の受け材 (別表第三 (は)), 第五号 貫
// (別表第三 (に)), 第七号 土塗壁 (別表第五), and 鉄筋の筋かい (別表第一 (二)) counted without the frame's braces.
#include <gtest/gtest.h>

#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/BearingWall.h"
#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
struct NoticeRows : testing::Test {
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

json entries() { return json::parse(construction::wallTables()).at("entries"); }
}  // namespace

// The rows and their ratios, as the notice's tables write them.
TEST(NoticeRowsTable, TheRatios) {
  const json e = entries();
  const std::map<std::string, double> ratios = {
      {"rebar_brace_9", 1.0},  {"rebar_brace_cross_9", 2.0},  {"furring_n32_150", 0.5},
      // 別表第三 (は) 欄（第一第四号）
      {"shinkabe_pb_mdf_n50_75", 4.0},  {"shinkabe_plywood_cn50_75_9", 3.3}, {"shinkabe_osb_n50_75_9", 3.3},
      {"shinkabe_plywood_n50_150", 2.5}, {"shinkabe_particleboard_n50_150", 2.5}, {"shinkabe_pb_mdf_n50_150", 2.5},
      {"shinkabe_lath_board_gnf32_150", 1.5}, {"shinkabe_gypsum_a_150", 1.5}, {"shinkabe_gypsum_b_150", 1.3},
      {"shinkabe_gypsum_board_150", 1.0},
      // 別表第三 (に) 欄（第一第五号）
      {"nuki_plywood_n50_150", 1.5}, {"nuki_particleboard_n50_150", 1.5}, {"nuki_lath_board_gnf32_150", 1.0},
      {"nuki_gypsum_a_150", 0.8}, {"nuki_gypsum_b_150", 0.7}, {"nuki_gypsum_board_150", 0.5},
      // 別表第五（第一第七号）
      {"mud_wall_both_70", 1.5}, {"mud_wall_both_55", 1.0}, {"mud_wall_one_55", 1.0}};
  for (const auto& [id, ratio] : ratios) {
    ASSERT_TRUE(e.contains(id)) << id;
    EXPECT_DOUBLE_EQ(e.at(id).at("ratio").get<double>(), ratio) << id;
    EXPECT_FALSE(e.at(id).contains("table2_item")) << id << ": not a 別表第二 row (the frame makes no sheets for it)";
  }
  EXPECT_TRUE(e.at("rebar_brace_9").at("brace").get<bool>());
  EXPECT_FALSE(e.at("rebar_brace_9").value("frame_member", true));
  EXPECT_FALSE(e.at("shinkabe_pb_mdf_n50_75").at("brace").get<bool>());
  // 別表第三 (一)(二)(三)(六) の (に) 欄は「―」: no 貫 rows for them.
  for (const char* id : {"nuki_pb_mdf_n50_75", "nuki_plywood_cn50_75_9", "nuki_osb_n50_75_9", "nuki_pb_mdf_n50_150"})
    EXPECT_FALSE(e.contains(id)) << id;
}

// The dialog's list: 第三号, 第四号, 第五号, 第七号 after 別表第二, each in its table's order.
TEST_F(NoticeRows, ChoicesInTheNoticesOrder) {
  house();
  const json kinds = construction::bearingWallChoices(m, {}).at("kinds");
  std::map<std::string, std::size_t> at;
  for (std::size_t i = 0; i < kinds.size(); ++i) at[kinds[i].at("id")] = i;
  for (const char* id : {"lath_sheet_n38_150", "furring_n32_150", "shinkabe_pb_mdf_n50_75", "shinkabe_gypsum_board_150",
                         "nuki_plywood_n50_150", "nuki_gypsum_board_150", "mud_wall_both_70", "mud_wall_one_55", "rebar_brace_9"})
    ASSERT_TRUE(at.count(id)) << id;
  EXPECT_LT(at["lath_sheet_n38_150"], at["furring_n32_150"]);
  EXPECT_LT(at["furring_n32_150"], at["shinkabe_pb_mdf_n50_75"]);
  EXPECT_LT(at["shinkabe_pb_mdf_n50_75"], at["shinkabe_gypsum_board_150"]);
  EXPECT_LT(at["shinkabe_gypsum_board_150"], at["nuki_plywood_n50_150"]);
  EXPECT_LT(at["nuki_gypsum_board_150"], at["mud_wall_both_70"]);
  EXPECT_LT(at["mud_wall_both_70"], at["mud_wall_one_55"]);
  EXPECT_LT(at["rebar_brace_9"], at["lath_sheet_n38_150"]);
}

// 鉄筋の筋かい: put in with add_bearing_wall, no brace made in the frame, counted at 1.0 (not compared with the frame's
// braces), said so with the wall.
TEST_F(NoticeRows, RebarBraceIsCountedWithoutTheFrame) {
  house();
  const double before = existing("1", "X");
  std::size_t braces = 0;
  for (const auto& o : m.document().objects()) braces += a(&o, "kind") == "brace";
  const json r = add({{"from", "X3/Y1"}, {"to", "X4/Y1"}, {"storey", 1}, {"kind", "rebar_brace_9"}, {"verified", true}});
  ASSERT_EQ(r.value("preview", true), false) << r.dump().substr(0, 3000);
  std::size_t after = 0;
  for (const auto& o : m.document().objects()) after += a(&o, "kind") == "brace";
  EXPECT_EQ(after, braces);
  const json w = quantityWall(r.at("id"));
  EXPECT_TRUE(w.at("reasons").empty()) << w.dump().substr(0, 2000);
  EXPECT_NEAR(w.value("ratio", 0.0), 1.0, 1e-9);
  EXPECT_TRUE(w.contains("frame_note")) << w.dump().substr(0, 2000);
  EXPECT_NEAR(existing("1", "X") - before, 1.0 * M / 1000, 0.01);
}

// 真壁の受け材 (第一第四号・別表第三 (一)) 4.0, 貫 (第一第五号・別表第三 (四)) 1.5, 土塗壁 (第一第七号・別表第五 (一)) 1.5,
// 胴縁 (第一第三号) 0.5: walls of the wall quantity (no frame parts), counted at the tables' ratios.
TEST_F(NoticeRows, WallsOfTheOtherItemsAreCounted) {
  house();
  struct Case { const char* kind; const char* from; const char* to; const char* dir; double ratio; };
  for (const Case& c : {Case{"shinkabe_pb_mdf_n50_75", "X3/Y1", "X4/Y1", "X", 4.0}, Case{"nuki_plywood_n50_150", "X3/Y5", "X4/Y5", "X", 1.5},
                        Case{"mud_wall_both_70", "X1/Y3", "X1/Y4", "Y", 1.5}, Case{"furring_n32_150", "X7/Y2", "X7/Y3", "Y", 0.5}}) {
    const double before = existing("1", c.dir);
    const json r = add({{"from", c.from}, {"to", c.to}, {"storey", 1}, {"kind", c.kind}, {"verified", true}});
    ASSERT_EQ(r.value("preview", true), false) << c.kind << " " << r.dump().substr(0, 3000);
    EXPECT_TRUE(parts(r.at("id"), "wall_panel").empty()) << c.kind;
    const json w = quantityWall(r.at("id"));
    EXPECT_TRUE(w.at("reasons").empty()) << c.kind << " " << w.dump().substr(0, 2000);
    EXPECT_NEAR(w.value("ratio", 0.0), c.ratio, 1e-9) << c.kind;
    EXPECT_NEAR(existing("1", c.dir) - before, c.ratio * M / 1000, 0.01) << c.kind;
  }
}
