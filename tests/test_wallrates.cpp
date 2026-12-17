// Lane wallrates (docs/lanes/wallrates.md): the rows of 昭56建告1100号 (令6国交告447号改正) 別表第一・第二 the app lacked
// (木ずり, 15×90 の筋かい, たすき掛け 15・30・90, ハードボード … ラスシート), the 四分割法's proviso (第四 ただし書き: 偏心率 0.3
// 以下), and 令第43条第2項 (3 階建ての 1 階の柱 13.5 cm) and 第4項 (所要断面積の 1/3 以上の欠き取りは補強). The values read on
// the notice's PDF (国交省 新旧対照表 001746169.pdf pp.10-19) and e-Gov (令第43条), 2026-12-17.
#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/BearingWall.h"
#include "sbr/ConstructionWall.h"
#include "sbr/PanelWalls.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

json table() { return json::parse(construction::wallTables()); }

struct WallRates : testing::Test {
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

const PermitCheck* findCheck(const std::vector<PermitCheck>& checks, const std::string& part) {
  for (const auto& c : checks)
    if (c.item.find(part) != std::string::npos) return &c;
  return nullptr;
}
}  // namespace

// 別表第一 (447号 pp.12-13) and 別表第二 (pp.14-18): the rows the app lacked, with their ratios and items.
TEST(WallRateTable, TheNoticeRowsAreThere) {
  const json e = table().at("entries");
  const std::map<std::string, double> ratios = {
      {"lath_one_side", 0.5},          {"lath_both_sides", 1.0},        {"brace_15x90", 1.0},
      {"brace_cross_15x90", 2.0},      {"brace_cross_30x90", 3.0},      {"brace_cross_90x90", 5.0},
      {"hardboard_n50_150", 2.0},      {"cement_board_n50_150", 2.0},   {"magnesium_board_gnf40_150", 2.0},
      {"pulp_cement_gnf40_150", 1.5},  {"gypsum_structural_a_150", 1.7}, {"gypsum_structural_b_150", 1.2},
      {"gypsum_board_150", 0.9},       {"sheathing_sn40_100", 1.0},     {"lath_sheet_n38_150", 1.0}};
  for (const auto& [id, ratio] : ratios) {
    ASSERT_TRUE(e.contains(id)) << id;
    EXPECT_DOUBLE_EQ(e.at(id).at("ratio").get<double>(), ratio) << id;
    EXPECT_NE(e.at(id).at("conditions").get<std::string>().find("告示1100号"), std::string::npos) << id;
  }
  for (const char* id : {"brace_15x90", "brace_cross_15x90", "brace_cross_30x90", "brace_cross_90x90"})
    EXPECT_TRUE(e.at(id).at("brace").get<bool>()) << id;
  for (const char* id : {"lath_one_side", "lath_both_sides"}) {
    EXPECT_FALSE(e.at(id).at("brace").get<bool>()) << id;
    EXPECT_EQ(e.at(id).value("joint_table", std::string()), "lath") << id;  // 告示1460号 表一・表二の木ずりの行
  }
  const std::map<std::string, std::string> items = {
      {"hardboard_n50_150", "6"},  {"cement_board_n50_150", "7"},    {"magnesium_board_gnf40_150", "8"},
      {"pulp_cement_gnf40_150", "9"}, {"gypsum_structural_a_150", "10"}, {"gypsum_structural_b_150", "11"},
      {"gypsum_board_150", "12"},  {"sheathing_sn40_100", "13"},     {"lath_sheet_n38_150", "14"}};
  for (const auto& [id, item] : items) {
    EXPECT_EQ(e.at(id).value("table2_item", std::string()), item) << id;
    EXPECT_EQ(construction::panelItemOf(e.at(id), id), item) << id;
  }
}

// 別表第二 (六)〜(十四) (ろ)欄 and (い)欄's conditions: nails, spacing, thickness, 屋外壁等以外, the JIS 区分.
TEST(WallRateTable, TheNewPanelRowsAreChecked) {
  using construction::panelProblems;
  // (六) ハードボード 5 mm, 450 or 350, N50 @150
  EXPECT_TRUE(panelProblems("6", {{"material", "hardboard"}, {"class", "450"}, {"thickness_mm", 5}, {"nail", "N50"},
                                  {"edge_spacing_mm", 150}, {"field_spacing_mm", 150}}).empty());
  EXPECT_EQ(panelProblems("6", {{"material", "hardboard"}, {"class", "250"}, {"thickness_mm", 5}, {"nail", "N50"},
                                {"edge_spacing_mm", 150}, {"field_spacing_mm", 150}}).size(), 1u);
  // (八) 炭酸マグネシウム板: GNF40 / GNC40 (not N50)
  EXPECT_TRUE(panelProblems("8", {{"material", "magnesium_carbonate_board"}, {"thickness_mm", 12}, {"nail", "GNC40"},
                                  {"edge_spacing_mm", 150}, {"field_spacing_mm", 150}}).empty());
  EXPECT_EQ(panelProblems("8", {{"material", "magnesium_carbonate_board"}, {"thickness_mm", 12}, {"nail", "N50"},
                                {"edge_spacing_mm", 150}, {"field_spacing_mm", 150}}).size(), 1u);
  // (十) 構造用せっこうボードA種 12 mm: WSN / DTSN taken; not on a 屋外壁等
  EXPECT_TRUE(panelProblems("10", {{"material", "structural_gypsum_a"}, {"thickness_mm", 12.5}, {"nail", "WSN"},
                                   {"edge_spacing_mm", 150}, {"field_spacing_mm", 150}}).empty());
  const auto outdoors = panelProblems("10", {{"material", "structural_gypsum_a"}, {"thickness_mm", 12.5}, {"nail", "DTSN"},
                                             {"exterior", true}, {"edge_spacing_mm", 150}, {"field_spacing_mm", 150}});
  ASSERT_EQ(outdoors.size(), 1u);
  EXPECT_NE(outdoors[0].find("屋外壁等以外"), std::string::npos) << outdoors[0];
  EXPECT_EQ(panelProblems("12", {{"material", "gypsum_board"}, {"thickness_mm", 9.5}, {"nail", "GNF40"},
                                 {"edge_spacing_mm", 150}, {"field_spacing_mm", 150}}).size(), 1u);  // 12 mm 以上
  // (十三) シージングボード SN40: 外周 100 以下、その他 200 以下
  EXPECT_TRUE(panelProblems("13", {{"material", "sheathing_board"}, {"thickness_mm", 12}, {"nail", "SN40"},
                                   {"edge_spacing_mm", 100}, {"field_spacing_mm", 200}}).empty());
  EXPECT_EQ(panelProblems("13", {{"material", "sheathing_board"}, {"thickness_mm", 12}, {"nail", "SN40"},
                                 {"edge_spacing_mm", 150}, {"field_spacing_mm", 200}}).size(), 1u);
  // (十四) ラスシート: 角波亜鉛鉄板 0.4 mm 以上、メタルラス 0.6 mm 以上
  EXPECT_TRUE(panelProblems("14", {{"material", "lath_sheet"}, {"thickness_mm", 0.4}, {"lath_thickness_mm", 0.6}, {"nail", "N38"},
                                   {"edge_spacing_mm", 150}, {"field_spacing_mm", 150}}).empty());
  EXPECT_EQ(panelProblems("14", {{"material", "lath_sheet"}, {"thickness_mm", 0.4}, {"lath_thickness_mm", 0.5}, {"nail", "NZ38"},
                                 {"edge_spacing_mm", 150}, {"field_spacing_mm", 150}}).size(), 1u);
  // The wall type's 石膏ボード layer fills a gypsum row's spec: inside of an outer wall is not the 屋外壁等's face.
  const json layers = json::array({{{"name", "窯業系サイディング"}, {"thickness", 16.0}, {"role", "finish"}},
                                   {{"name", "構造用合板"}, {"thickness", 9.0}, {"role", "other"}},
                                   {{"name", "石膏ボード"}, {"thickness", 12.5}, {"role", "finish"}}});
  const json g = construction::completePanel("12", json::object(), layers, true);
  EXPECT_EQ(g.at("material"), "gypsum_board");
  EXPECT_EQ(g.at("thickness_mm"), 12.5);
  EXPECT_EQ(g.at("side"), "inside");
  EXPECT_EQ(g.at("exterior"), false);
  EXPECT_TRUE(panelProblems("12", g).empty()) << g.dump();
  // ... and the plywood rows still take the 構造用合板 layer of the same wall (not the 石膏ボード before or after it).
  const json p = construction::completePanel("4", json::object(), layers, true);
  EXPECT_EQ(p.at("material"), "structural_plywood");
  EXPECT_EQ(p.at("side"), "outside");
  EXPECT_EQ(p.at("exterior"), true);
  // A row whose material the wall has not: the row's own, at the row's least thickness.
  const json s = construction::completePanel("13", json::object(), layers, true);
  EXPECT_EQ(s.at("material"), "sheathing_board");
  EXPECT_EQ(s.at("thickness_mm"), 12.0);
  EXPECT_EQ(s.at("nail"), "SN40");
  EXPECT_EQ(s.at("edge_spacing_mm"), 100);
  EXPECT_EQ(s.at("field_spacing_mm"), 200);
  EXPECT_TRUE(panelProblems("13", s).empty()) << s.dump();
  const json l = construction::completePanel("14", json::object(), json::array(), true);
  EXPECT_EQ(l.at("thickness_mm"), 0.4);
  EXPECT_EQ(l.at("lath_thickness_mm"), 0.6);
  EXPECT_TRUE(panelProblems("14", l).empty()) << l.dump();
}

// add_bearing_wall: the new brace rows make their braces (15×90 たすき掛け: two 15×90), a 木ずり row only the wall
// quantity's wall, each counted with its ratio; a gypsum row its sheets on the inside face of the outer wall (on the
// floor there: 床勝ち, not counted, as lane facepanel's rule); a シージングボード on the outside counted 1.0.
TEST_F(WallRates, BearingWallsOfTheNewRows) {
  house();
  ASSERT_TRUE(row("1", "X").at("existing_m").is_number() && row("1", "Y").at("existing_m").is_number()) << quantity().at("rows").dump().substr(0, 2000);
  const double x0 = existing("1", "X"), y0 = existing("1", "Y");
  const json cross = add({{"from", "X2/Y1"}, {"to", "X3/Y1"}, {"storey", 1}, {"kind", "brace_cross_15x90"}, {"verified", true}});
  ASSERT_EQ(cross.value("preview", true), false) << cross.dump().substr(0, 3000);
  const auto braces = parts(cross.at("id"), "brace");
  ASSERT_EQ(braces.size(), 2u);
  for (const auto* b : braces) {
    const json info = ok("member_info", {{"id", b->id}});
    EXPECT_NE(info.dump().find("15x90"), std::string::npos) << info.dump().substr(0, 800);
  }
  const json crossWall = quantityWall(cross.at("id"));
  ASSERT_TRUE(crossWall.value("ratio", json()).is_number()) << crossWall.dump().substr(0, 2000);
  EXPECT_NEAR(crossWall.at("ratio").get<double>(), 2.0, 1e-9);
  const json lath = add({{"from", "X4/Y1"}, {"to", "X5/Y1"}, {"storey", 1}, {"kind", "lath_both_sides"}, {"verified", true}});
  ASSERT_EQ(lath.value("preview", true), false) << lath.dump().substr(0, 3000);
  EXPECT_TRUE(parts(lath.at("id"), "wall_panel").empty());
  EXPECT_TRUE(parts(lath.at("id"), "brace").empty());
  EXPECT_TRUE(quantityWall(lath.at("id")).at("reasons").empty()) << quantityWall(lath.at("id")).dump();
  EXPECT_NEAR(existing("1", "X") - x0, (2.0 + 1.0) * M / 1000, 0.01);
  const json gypsum = add({{"from", "X1/Y2"}, {"to", "X1/Y3"}, {"storey", 1}, {"kind", "gypsum_structural_a_150"}, {"verified", true}});
  ASSERT_EQ(gypsum.value("preview", true), false) << gypsum.dump().substr(0, 3000);
  EXPECT_TRUE(gypsum.at("panel_problems").empty()) << gypsum.at("panel_problems").dump();
  EXPECT_EQ(gypsum.at("panel").at("side"), "inside");
  EXPECT_EQ(gypsum.at("panel").at("exterior"), false);
  const auto sheets = parts(gypsum.at("id"), "wall_panel");
  ASSERT_FALSE(sheets.empty());
  for (const auto* s : sheets) {
    EXPECT_EQ(a(s, "panel_material"), "structural_gypsum_a");
    EXPECT_EQ(a(s, "panel_nail"), "GNF40");
    double bx0, by0, bz0, bx1, by1, bz1;
    m.document().worldBounds(*s).Get(bx0, by0, bz0, bx1, by1, bz1);
    EXPECT_GT(bx0, 0) << "the sheet is on the inside face (x > 0)";
  }
  // the inside face of the first storey stands on the floor (床勝ち): put in, not counted (受材の仕様, 告示1100号 第一の別の号,
  // is not judged: lane facepanel's rule), told why
  bool onFloor = false;
  const json gypsumWall = quantityWall(gypsum.at("id"));
  for (const auto& why : gypsumWall.at("reasons")) onFloor |= why.get<std::string>().find("床勝ち") != std::string::npos;
  EXPECT_TRUE(onFloor) << quantityWall(gypsum.at("id")).dump().substr(0, 2000);
  const json out = ok("remove_bearing_wall", {{"id", gypsum.at("id")}});
  ok("remove_bearing_wall", {{"id", gypsum.at("id")}, {"preview", false}, {"expected_revision", out.at("revision")}});
  // (十三) シージングボード on the outside face (on the 土台): counted 1.0 with SN40 @100/200
  const json sheathing = add({{"from", "X1/Y3"}, {"to", "X1/Y4"}, {"storey", 1}, {"kind", "sheathing_sn40_100"}, {"verified", true}});
  ASSERT_EQ(sheathing.value("preview", true), false) << sheathing.dump().substr(0, 3000);
  EXPECT_TRUE(sheathing.at("panel_problems").empty()) << sheathing.at("panel_problems").dump();
  EXPECT_EQ(sheathing.at("panel").at("nail"), "SN40");
  EXPECT_EQ(sheathing.at("panel").at("side"), "outside");
  EXPECT_TRUE(quantityWall(sheathing.at("id")).at("reasons").empty()) << quantityWall(sheathing.at("id")).dump().substr(0, 2000);
  EXPECT_NEAR(existing("1", "Y") - y0, 1.0 * M / 1000, 0.01);
  // a gypsum row asked for on the outside of the outer wall: put in, not counted (屋外壁等以外に限る)
  const json outside = add({{"from", "X7/Y2"}, {"to", "X7/Y3"}, {"storey", 1}, {"kind", "gypsum_board_150"}, {"verified", true},
                            {"panel", {{"side", "outside"}}}});
  ASSERT_EQ(outside.value("preview", true), false) << outside.dump().substr(0, 3000);
  ASSERT_EQ(outside.at("panel_problems").size(), 1u) << outside.at("panel_problems").dump();
  EXPECT_FALSE(quantityWall(outside.at("id")).at("reasons").empty());
}

// The choices for the properties panel and the window: the new rows in the notice's order, the 面材 rows with their
// materials and nails (14 of 別表第二).
TEST_F(WallRates, ChoicesInTheNoticeOrder) {
  house();
  const json c = construction::bearingWallChoices(m, {interior});
  std::vector<std::string> ids;
  int panels = 0;
  for (const auto& k : c.at("kinds")) {
    ids.push_back(k.at("id"));
    if (k.contains("panel")) ++panels;
  }
  EXPECT_EQ(panels, 14) << c.dump().substr(0, 2000);
  const auto at = [&](const std::string& id) { return std::find(ids.begin(), ids.end(), id) - ids.begin(); };
  EXPECT_LT(at("brace_15x90"), at("brace_30x90"));
  EXPECT_LT(at("brace_90x90"), at("brace_cross_15x90"));
  EXPECT_LT(at("brace_cross_45x90"), at("brace_cross_90x90"));
  EXPECT_LT(at("brace_cross_90x90"), at("lath_one_side"));
  EXPECT_LT(at("lath_both_sides"), at("pb_mdf_n50_75"));
  EXPECT_LT(at("pb_mdf_n50_75"), at("plywood_n50_150"));
  EXPECT_LT(at("particleboard_n50_150"), at("hardboard_n50_150"));
  EXPECT_LT(at("gypsum_board_150"), at("lath_sheet_n38_150"));
  for (const auto& k : c.at("kinds"))
    if (k.at("id") == "gypsum_structural_a_150") {
      const auto nails = k.at("panel").at("nails");
      EXPECT_NE(std::find(nails.begin(), nails.end(), json("WSN")), nails.end()) << nails.dump();
    }
}

// 告示1100号 第四 ただし書き (447号 p.11): 偏心率 0.3 以下を各階・張り間方向及び桁行方向で確かめた時は、四分割法によらない.
TEST_F(WallRates, EccentricityWithinPointThreeExemptsTheQuarterRule) {
  house();
  bool anyFail = false;
  for (const auto& q : quarters()) anyFail |= q.at("status") == "fail";
  // the frame's braces are at two corners only: some side part is short
  json in = given;
  in["eccentricity"] = {{"checked", true}, {"basis", "構造計算書 第3章（令82条の6第2号ロ）"},
                        {"rows", {{{"floor", "1"}, {"direction", "X"}, {"ratio", 0.12}}, {{"floor", "1"}, {"direction", "Y"}, {"ratio", 0.3}},
                                  {{"floor", "2"}, {"direction", "X"}, {"ratio", 0.05}}, {{"floor", "2"}, {"direction", "Y"}, {"ratio", 0.21}}}}};
  ok("set_wall_calculation", {{"inputs", in}});
  for (const auto& q : quarters()) {
    EXPECT_EQ(q.at("status"), "pass") << q.dump().substr(0, 1500);
    ASSERT_TRUE(q.contains("exempt")) << q.dump().substr(0, 1500);
    EXPECT_NE(q.at("basis").get<std::string>().find("偏心率"), std::string::npos);
  }
  // one storey and direction over 0.3: the proviso does not hold; the quarter rule as before (told why)
  in["eccentricity"]["rows"][3]["ratio"] = 0.31;
  ok("set_wall_calculation", {{"inputs", in}});
  bool told = false, failAgain = false;
  for (const auto& q : quarters()) {
    EXPECT_FALSE(q.contains("exempt"));
    failAgain |= q.at("status") == "fail";
    told |= q.value("eccentricity_note", std::string()).find("0.3") != std::string::npos;
  }
  EXPECT_EQ(failAgain, anyFail);
  EXPECT_TRUE(told);
  // a storey and direction missing: not exempted either
  in["eccentricity"]["rows"].erase(3);
  ok("set_wall_calculation", {{"inputs", in}});
  for (const auto& q : quarters()) EXPECT_FALSE(q.contains("exempt"));
  // the basis is needed (the person's structural calculation)
  in["eccentricity"] = {{"checked", true}, {"rows", json::array()}};
  EXPECT_FALSE(run("set_wall_calculation", {{"inputs", in}}).value("ok", true));
}

// 令第43条第2項：地階を除く階数が 2 を超える建築物の 1 階の柱は 13.5 cm 以上（ただし書き：ボルト締等＋構造計算）.
TEST_F(WallRates, ThreeStoreysAskForColumnsOf135) {
  house();
  auto checks = permitBraceChecks(m.document());
  EXPECT_EQ(findCheck(checks, "令第43条第2項"), nullptr) << "two storeys: the paragraph does not apply";
  const auto two = columnArticle43(m.document());
  EXPECT_EQ(two.storeys, 2);
  EXPECT_FALSE(two.secondApplies);
  // a third floor level: the first storey's columns (105 of the frame) are under 13.5 cm
  std::vector<json> levels;
  for (const auto& l : m.document().settings().levels) levels.push_back({{"id", l.id}, {"name", l.name}, {"elevation", l.elevation}});
  levels.push_back({{"name", "3FL"}, {"elevation", level("2FL") + 2900}});
  ok("set_levels", {{"levels", levels}});
  const auto three = columnArticle43(m.document());
  EXPECT_EQ(three.storeys, 3);
  EXPECT_TRUE(three.secondApplies);
  EXPECT_GT(three.under135, 0);
  checks = permitBraceChecks(m.document());
  const auto* c = findCheck(checks, "令第43条第2項");
  ASSERT_NE(c, nullptr);
  EXPECT_EQ(c->state, "規定外");
  EXPECT_TRUE(c->attention);
  EXPECT_NE(c->details.find("ボルト締"), std::string::npos) << c->details;
  // marked a basement, the lowest storey is not counted: two storeys above ground again
  std::string first;
  for (const auto& l : m.document().settings().levels)
    if (l.name.size() >= 3 && l.name.compare(l.name.size() - 3, 3, "1FL") == 0) first = l.name;
  ASSERT_FALSE(first.empty());
  ok("set_level_basement", {{"level", first}, {"basement", "yes"}});
  EXPECT_EQ(columnArticle43(m.document()).storeys, 2);
}

// 令第43条第4項：所要断面積の 1/3 以上を欠き取る時は補強。欠き込みの形はモデルに無い: 未評価, with the 1/3 of each row's
// 所要断面積; the person's word (column_size.notch_checked + notch_basis) makes it 入力済み.
TEST_F(WallRates, NotchesOfColumnsAreAskedFor) {
  house();
  auto checks = permitBraceChecks(m.document());
  const auto* c = findCheck(checks, "令第43条第4項");
  ASSERT_NE(c, nullptr);
  EXPECT_EQ(c->state, "未評価");
  EXPECT_NE(c->details.find("1/3"), std::string::npos) << c->details;
  EXPECT_NE(c->details.find("mm²"), std::string::npos) << c->details;
  const auto art = columnArticle43(m.document());
  EXPECT_FALSE(art.notchChecked);
  EXPECT_FALSE(art.notchRows.empty());
  json in = given;
  in["column_size"] = {{"notch_checked", true}};
  EXPECT_FALSE(run("set_wall_calculation", {{"inputs", in}}).value("ok", true)) << "the basis is needed";
  in["column_size"] = {{"notch_checked", true}, {"notch_basis", "通し柱の胴差の差し口は 1/3 未満（伏図の仕口の寸法）"}};
  ok("set_wall_calculation", {{"inputs", in}});
  checks = permitBraceChecks(m.document());
  c = findCheck(checks, "令第43条第4項");
  ASSERT_NE(c, nullptr);
  EXPECT_EQ(c->state, "入力済み");
  EXPECT_NE(c->details.find("胴差の差し口"), std::string::npos);
  // column_table carries both paragraphs
  const json t = ok("column_table");
  ASSERT_TRUE(t.contains("article43")) << t.dump().substr(0, 500);
  EXPECT_EQ(t.at("article43").at("paragraph2").at("applies"), false);
  EXPECT_EQ(t.at("article43").at("paragraph4").at("checked"), true);
}
