// Lane lw1 (docs/lanes/lw1.md): the required wall quantity's Lw (告示1100号 第三 第1項第一号, 令和7年国交告第215号)
// worked out from the model's own loads: Σwi from the parts (令第84条 rows, 令第85条 (は) for the floors' live load),
// Ai of 昭和55年告示1793号 第三, C0, Afi. A part with no row or value leaves Lw 未評価 with the input named; the person's
// Lw or Σw wins when given; the ways that are not the law are off by default.
#include <gtest/gtest.h>

#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct Lw1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  double level(const json& frame, const char* key) const {
    const std::string id = frame.at("levels").at(key);
    for (const auto& l : m.levels())
      if (l.id == id) return l.elevation;
    return 0;
  }
  // A two-storey frame of 8 x 6 bays, both storeys the whole plan, a gable roof (金属板 立平葺き) on the eaves, outer walls
  // (ラスモルタル) on both storeys; the frame made again so its 小屋組 follows the roof.
  void house() {
    const json inputs = {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}};
    const json first = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    fl1 = level(first, "first_fl");
    fl2 = level(first, "second_fl");
    eave = level(first, "eave_top");
    const json outline = json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}});
    const std::string roof = ok("create_roof", {{"outline", outline}, {"kind", "gable"}, {"height", eave}, {"pitch", 4}, {"eave", 600},
                                               {"gable_eave", 450}}).at("id");
    ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
    const json ring = json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}});
    ok("create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", fl2 - fl1}, {"base", fl1}});
    ok("create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", eave - fl2}, {"base", fl2}});
    ok("generate_frame", {{"replace", first.at("frame")}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  // Every part the house has, a row or a value with its source (計算テストの仮の値).
  void allLoads() {
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}},
                                      {"floor_upper", {{"row", "floor_board"}}},
                                      {"wall_in:exterior_lath_mortar", {{"n_m2", 100}, {"source", "計算テストの仮の値"}}}}}});
  }
  json inputs(bool withWeights) const {
    json f1 = {{"id", "1"}, {"name", "1FL"}, {"wind_x_m2", 30}, {"wind_y_m2", 30}, {"walls_complete", true}};
    json f2 = {{"id", "2"}, {"name", "2FL"}, {"wind_x_m2", 15}, {"wind_y_m2", 15}, {"walls_complete", true}};
    if (withWeights) {
      f1["weight_kn"] = 200;
      f1["area_m2"] = 45.22;
      f2["weight_kn"] = 80;
      f2["area_m2"] = 45.22;
    }
    return {{"height_m", 7}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
            {"floors", json::array({f1, f2})}, {"walls", json::array()}};
  }
  json report(const json& in) const {
    const auto r = construction::checkWallQuantity(m.document(), json{{"inputs", in}}.dump());
    EXPECT_TRUE(r) << r.error();
    return r ? json::parse(*r) : json();
  }
  static json row(const json& report, const std::string& floor) {
    for (const auto& r : report.at("rows"))
      if (r.at("floor") == floor && r.at("direction") == "X") return r;
    return json();
  }
  double fl1 = 0, fl2 = 0, eave = 0;
};
}  // namespace

// Σwi of each storey from the model's parts and Lw = Ai·C0·Σwi/(0.0196·Afi), with no weight or area given.
TEST_F(Lw1, LwIsWorkedOutFromTheModelsLoads) {
  house();
  allLoads();
  const json rep = report(inputs(false));
  const json r1 = row(rep, "1"), r2 = row(rep, "2");
  ASSERT_EQ(r1.value("lw_route", std::string()), "model") << r1.dump().substr(0, 1500);
  ASSERT_EQ(r2.value("lw_route", std::string()), "model") << r2.dump().substr(0, 1500);
  // Σwi: the storey's own w plus the storeys above it; w the sum of its parts.
  const json w1 = r1.at("seismic_weight"), w2 = r2.at("seismic_weight");
  double own2 = 0;
  for (const auto& p : w2.at("own_parts")) own2 += p.value("kn", 0.0);
  EXPECT_NEAR(w2.at("own_kn").get<double>(), own2, 0.01);
  EXPECT_NEAR(w1.at("sum_kn").get<double>(), w1.at("own_kn").get<double>() + w2.at("own_kn").get<double>(), 1e-9);
  // The parts as the reading says: the roof, its もや and the 2nd storey's ceiling on the 2nd; the 2nd floor, its 床ばり
  // and the live load (令第85条 (は) 600) on the 1st; walls by halves on both.
  std::string parts1, parts2;
  for (const auto& p : w1.at("own_parts")) parts1 += p.value("part", std::string()) + "/";
  for (const auto& p : w2.at("own_parts")) parts2 += p.value("part", std::string()) + "/";
  EXPECT_NE(parts2.find("屋根"), std::string::npos) << parts2;
  EXPECT_EQ(parts1.find("屋根"), std::string::npos) << parts1;
  for (const char* p : {"床/", "床ばり", "積載", "壁", "天井"}) EXPECT_NE(parts1.find(p), std::string::npos) << p << " " << parts1;
  bool live600 = false;
  for (const auto& p : w1.at("own_parts"))
    if (p.value("part", std::string()) == "積載") live600 = p.at("unit_n_m2").get<double>() == 600;
  EXPECT_TRUE(live600);
  // The formula, as the 告示 writes it.
  const double a1 = r1.at("seismic_weight").at("sum_kn"), a2 = r2.at("seismic_weight").at("sum_kn");
  const double t = 0.03 * 7, alpha = a2 / a1, ai = 1 + (1 / std::sqrt(alpha) - alpha) * 2 * t / (1 + 3 * t);
  EXPECT_NEAR(r2.at("ai").get<double>(), ai, 1e-9);
  EXPECT_NEAR(r1.at("ai").get<double>(), 1.0, 1e-9);
  const double area = 8 * M * 6 * M / 1e6;
  EXPECT_NEAR(r2.at("earthquake_cm_m2").get<double>(), ai * 0.2 * a2 / (0.0196 * area), 0.05) << r2.at("lw_basis");
  EXPECT_NEAR(r1.at("earthquake_cm_m2").get<double>(), 0.2 * a1 / (0.0196 * area), 0.05);
  const std::string basis = r2.at("lw_basis");
  for (const char* w : {"Σwi", "Ai", "Lw = Ai·C0·Σwi / (0.0196·Afi)", "1793号", "モデルの法の床面積"})
    EXPECT_NE(basis.find(w), std::string::npos) << w << "\n" << basis;
}

// A part with no row or value: Lw is not evaluated and the missing input is named; nothing is assumed.
TEST_F(Lw1, APartWithNoRowLeavesLwUnevaluatedAndNamesIt) {
  house();
  ok("set_load_inputs", {{"parts", {{"floor_upper", {{"row", "floor_board"}}},
                                    {"wall_in:exterior_lath_mortar", {{"n_m2", 100}, {"source", "計算テストの仮の値"}}}}}});
  const json rep = report(inputs(false));
  for (const char* f : {"1", "2"}) {
    const json r = row(rep, f);
    EXPECT_EQ(r.at("status"), "not_evaluated");
    EXPECT_TRUE(r.at("earthquake_m").is_null()) << r.dump().substr(0, 800);
    EXPECT_EQ(r.value("lw_route", std::string()), "none");
    EXPECT_NE(r.at("reasons").dump().find("天井"), std::string::npos) << r.at("reasons").dump();
    EXPECT_EQ(r.at("lw_model").at("status"), "not_evaluated");
  }
  // The 2nd floor's own floor too: named on the storey under it.
  ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}},
                                    {"wall_in:exterior_lath_mortar", {{"n_m2", 100}, {"source", "計算テストの仮の値"}}}}}});
  const json again = report(inputs(false));
  EXPECT_NE(row(again, "1").at("reasons").dump().find("2階より上の床"), std::string::npos);
  // The 2nd storey's own parts are all there, but its αi needs the whole building's weight (Σw of the 1st, 1793号 第三):
  // not evaluated either, and it says so.
  const json r2 = row(again, "2");
  EXPECT_EQ(r2.value("lw_route", std::string()), "none");
  EXPECT_TRUE(r2.at("seismic_weight").at("own_kn").is_number());
  EXPECT_NE(r2.at("reasons").dump().find("αi の分母"), std::string::npos) << r2.at("reasons").dump();
}

// The person's Lw, then Σw, win when given; the model's value is shown beside them. Saved, the table says which.
TEST_F(Lw1, ThePersonsValuesWinAndTheModelsIsShownBeside) {
  house();
  allLoads();
  json in = inputs(true);
  json rep = report(in);
  json r1 = row(rep, "1");
  EXPECT_EQ(r1.value("lw_route", std::string()), "given_weight");
  EXPECT_NEAR(r1.at("earthquake_cm_m2").get<double>(), 0.2 * 200 / (0.0196 * 45.22), 1e-6);
  ASSERT_EQ(r1.at("lw_model").at("status"), "ok");
  EXPECT_GT(r1.at("lw_model").at("lw_cm_m2").get<double>(), 0);
  EXPECT_NE(r1.at("lw_basis").get<std::string>().find("入力の値 weight_kn"), std::string::npos);
  in["floors"][0]["lw_cm_m2"] = 33;
  in["floors"][0]["lw_source"] = "計算テストの仮の値";
  rep = report(in);
  r1 = row(rep, "1");
  EXPECT_EQ(r1.value("lw_route", std::string()), "given_lw");
  EXPECT_DOUBLE_EQ(r1.at("earthquake_cm_m2").get<double>(), 33);
  EXPECT_EQ(r1.at("lw_model").at("status"), "ok");
  // Saved without weights: the 壁量計算表 writes the lines of the storeys worked out from the model.
  ok("set_wall_calculation", {{"inputs", inputs(false)}});
  std::string notes;
  for (const auto& n : scheduleTable(m.document(), 7).notes) notes += n + "\n";
  EXPECT_NE(notes.find("モデルの荷重から計算"), std::string::npos) << notes;
  EXPECT_NE(notes.find("Σwi ="), std::string::npos) << notes;
  EXPECT_NE(notes.find("w の内訳："), std::string::npos) << notes;  // base501: which wall, N/㎡ and ㎡
  EXPECT_NE(notes.find("の壁の上半分"), std::string::npos) << notes;
  EXPECT_NE(notes.find("Ai = "), std::string::npos) << notes;
  // MCP reads it back the same.
  const json mcp = ok("check_wall_quantity");
  EXPECT_EQ(row(mcp, "2").value("lw_route", std::string()), "model");
}

// The ways that are not the law: off by default; each, when ticked, said as such.
TEST_F(Lw1, TheOptionsAreNotTheLawAndOffByDefault) {
  house();
  allLoads();
  json in = inputs(false);
  const double plain = row(report(in), "2").at("earthquake_cm_m2");
  EXPECT_NE(std::floor(plain), plain);  // not rounded by default
  in["lw_options"] = {{"round_up", true}};
  json r2 = row(report(in), "2");
  EXPECT_DOUBLE_EQ(r2.at("earthquake_cm_m2").get<double>(), std::ceil(plain));
  EXPECT_NE(r2.at("lw_basis").get<std::string>().find("法ではない（安全側の選び方）"), std::string::npos);
  // Snow: without its value, not evaluated and named; with it, Σwi is larger.
  in["lw_options"] = {{"snow", true}};
  r2 = row(report(in), "2");
  EXPECT_EQ(r2.value("lw_route", std::string()), "none");
  EXPECT_NE(r2.at("reasons").dump().find("積雪荷重"), std::string::npos);
  in["floors"][1]["snow_kn"] = 20;
  in["floors"][1]["snow_source"] = "計算テストの仮の値";
  in["floors"][0]["snow_kn"] = 0;
  in["floors"][0]["snow_source"] = "計算テストの仮の値";
  r2 = row(report(in), "2");
  EXPECT_GT(r2.at("earthquake_cm_m2").get<double>(), plain);
  // Without the option the snow given is not used (the law: no snow in Σwi, 令和7年国交告第215号).
  in.erase("lw_options");
  EXPECT_NEAR(row(report(in), "2").at("earthquake_cm_m2").get<double>(), plain, 1e-9);
  // The 住宅性能表示 area: Lw the same, the area it is multiplied by larger by the area given.
  in["floors"][0]["performance_extra_m2"] = 5;
  in["floors"][0]["performance_extra_source"] = "計算テストの仮の値（オーバーハング）";
  const json before = row(report(in), "1");
  in["lw_options"] = {{"performance_area", true}};
  const json after = row(report(in), "1");
  EXPECT_NEAR(after.at("earthquake_cm_m2").get<double>(), before.at("earthquake_cm_m2").get<double>(), 1e-9);
  EXPECT_NEAR(after.at("earthquake_m").get<double>() - before.at("earthquake_m").get<double>(),
              before.at("earthquake_cm_m2").get<double>() * 5 / 100, 1e-6);
  EXPECT_NE(after.at("lw_basis").get<std::string>().find("審査マニュアル 2025 p.86"), std::string::npos);
  // A value without its source is refused.
  json bad = inputs(false);
  bad["floors"][0]["extra_kn"] = 3;
  EXPECT_FALSE(run("set_wall_calculation", {{"inputs", bad}}).value("ok", true));
}

// 令第85条 (は) is a row of the table, and the new parts are keys a person can give.
TEST_F(Lw1, TheSeismicLiveLoadIsTheArticlesRow) {
  const auto* row = loadTableRow("live_dwelling_seismic");
  ASSERT_NE(row, nullptr);
  EXPECT_EQ(row->value, 600);
  EXPECT_NE(row->name.find("地震力を計算する場合"), std::string::npos);
  for (const char* key : {"floor_upper", "floor_live_seismic", "purlin", "floor_beam_upper"}) {
    const auto checked = loadInputsText({{key, LoadChoice{"", 123, "計算テストの仮の値"}}});
    EXPECT_TRUE(checked) << key << " " << (checked ? std::string() : checked.error());
  }
}
