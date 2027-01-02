// Lane loads (docs/lanes/loads.md): the loads of 令第84条・第85条 as a table, which row each part of the model takes,
// the lean-to's weight summed from the model (for the 四分割's single-storey value) and each steel floor post's load
// against its product's long-term allowable load.
#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct Loads : testing::Test {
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
  std::string refused(const std::string& command, json args) {
    const json r = run(command, args);
    EXPECT_FALSE(r.value("ok", true)) << command;
    return r.value("error", std::string());
  }
  json part(const std::string& key) {
    const json all = ok("load_inputs");  // a named value: a temporary's member must not be iterated
    for (const auto& p : all.at("parts"))
      if (p.at("key") == key) return p;
    return json();
  }
  double level(const json& frame, const char* key) const {
    const std::string id = frame.at("levels").at(key);
    for (const auto& l : m.levels())
      if (l.id == id) return l.elevation;
    return 0;
  }
  // A two-storey frame 12 x 8 bays, its second floor on the west 8 bays, a 片流れ lean-to on the east 4 with its roof
  // (金属板 立平葺き) and three outer walls (ラスモルタル); the frame made again so its 小屋組 follows the roof.
  json leanToModel() {
    const json inputs = {{"x_bays", 12}, {"y_bays", 8}, {"storeys", 2}, {"second_floor", {{"x", {0, 8}}, {"y", {0, 8}}}}};
    const json first = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    const double fl1 = level(first, "first_fl"), fl2 = level(first, "second_fl");
    const std::string roof = ok("create_roof", {{"outline", json::array({{8 * M, 0}, {12 * M, 0}, {12 * M, 8 * M}, {8 * M, 8 * M}})},
                                               {"kind", "shed"}, {"height", fl2}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450},
                                               {"fall", {1, 0}}, {"wall_sides", json::array({3})}}).at("id");
    ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
    ok("create_wall", {{"points", json::array({{8 * M, 0}, {12 * M, 0}, {12 * M, 8 * M}, {8 * M, 8 * M}})},
                       {"type", "exterior_lath_mortar"}, {"height", fl2 - fl1}, {"base", fl1}});
    ok("generate_frame", {{"replace", first.at("frame")}, {"preview", false}, {"expected_revision", m.history().revision()}});
    return {{"roof", roof}, {"fl1", fl1}, {"fl2", fl2}};
  }
  static std::array<double, 4> upperPlan() { return {0, 8 * M, 0, 8 * M}; }
};
}  // namespace

// The table is the article's: the rows for timber buildings, each with its value and what it is per.
TEST_F(Loads, TheTableIsTheArticles) {
  const auto value = [](const char* id) {
    const auto* r = loadTableRow(id);
    return r ? r->value : -1.0;
  };
  EXPECT_EQ(value("roof_tile"), 640);
  EXPECT_EQ(value("roof_tile_earth"), 980);
  EXPECT_EQ(value("roof_corrugated"), 50);
  EXPECT_EQ(value("roof_thin_steel"), 200);
  EXPECT_EQ(value("roof_glass"), 290);
  EXPECT_EQ(value("roof_thick_slate"), 440);
  EXPECT_EQ(value("purlin_2m"), 50);
  EXPECT_EQ(value("purlin_4m"), 100);
  EXPECT_EQ(value("ceiling_saobuchi"), 100);
  EXPECT_EQ(value("ceiling_board"), 150);
  EXPECT_EQ(value("ceiling_wood_wool"), 200);
  EXPECT_EQ(value("ceiling_gobuchi"), 290);
  EXPECT_EQ(value("ceiling_plaster"), 390);
  EXPECT_EQ(value("ceiling_mortar"), 590);
  EXPECT_EQ(value("floor_board"), 150);
  EXPECT_EQ(value("floor_tatami"), 340);
  EXPECT_EQ(value("floor_beam_4m"), 100);
  EXPECT_EQ(value("floor_beam_6m"), 170);
  EXPECT_EQ(value("floor_beam_8m"), 250);
  EXPECT_EQ(value("wall_frame"), 150);
  EXPECT_EQ(value("wall_board"), 100);
  EXPECT_EQ(value("wall_lath_plaster"), 340);
  EXPECT_EQ(value("wall_lath_mortar"), 640);
  EXPECT_EQ(value("wall_komai"), 830);
  EXPECT_EQ(value("live_dwelling_floor"), 1800);
  EXPECT_EQ(value("live_dwelling_seismic"), 600);  // lane lw1: 令第85条 (一)(は) 地震力を計算する場合
  // lane loadsets1: the article's rows are these 26; every other row says which public document it is from.
  std::size_t article = 0;
  for (const auto& r : loadTableRows())
    if (r.source.empty()) ++article;
  EXPECT_EQ(article, 26u);
  EXPECT_EQ(loadTableRow("roof_thin_steel")->per, "屋根面");
  EXPECT_NE(loadTableBasis().find("第84条"), std::string::npos);
  EXPECT_NE(loadTableBasis().find("e-Gov"), std::string::npos);
}

// The inputs: a row of the part's own group, or a value with its source; what the model has is listed with what it
// takes; a part not given takes a row only where the table names it; one undo step; saved with the model.
TEST_F(Loads, InputsAreARowOrAValueWithItsSource) {
  leanToModel();
  // The model's parts: its roof's type, its wall's type (both faces), the ceiling, the floor, the floor's live load.
  EXPECT_EQ(part("roof:metal_standing_seam").value("from", std::string()), "default");
  EXPECT_EQ(part("roof:metal_standing_seam").value("n_m2", 0.0), 200);
  EXPECT_NE(part("roof:metal_standing_seam").value("text", std::string()).find("鋼板"), std::string::npos);
  EXPECT_EQ(part("wall_out:exterior_lath_mortar").value("n_m2", 0.0), 640);
  EXPECT_EQ(part("wall_in:exterior_lath_mortar").value("from", std::string()), "none");
  EXPECT_TRUE(part("wall_in:exterior_lath_mortar").at("n_m2").is_null());
  EXPECT_EQ(part("ceiling").value("from", std::string()), "none");
  EXPECT_EQ(part("floor").value("from", std::string()), "none");
  EXPECT_EQ(part("floor_live").value("n_m2", 0.0), 1800);
  const json ceilingRows = part("ceiling").at("rows");
  std::size_t ceilings = 0;  // the article's; the public documents' rows (lane loadsets1) come after them
  for (const auto& id : ceilingRows)
    if (loadTableRow(id.get<std::string>())->source.empty()) ++ceilings;
  EXPECT_EQ(ceilings, 6u);
  // Refused, with what to give instead; the model is as it was.
  const auto revision = m.history().revision();
  EXPECT_NE(refused("set_load_inputs", {{"parts", {{"ceiling", {{"row", "roof_tile"}}}}}}).find("ceiling_board"), std::string::npos);
  EXPECT_NE(refused("set_load_inputs", {{"parts", {{"ceiling", {{"n_m2", 120}}}}}}).find("出典"), std::string::npos);
  EXPECT_NE(refused("set_load_inputs", {{"parts", {{"attic", {{"row", "roof_tile"}}}}}}).find("部位"), std::string::npos);
  EXPECT_NE(refused("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}, {"n_m2", 1}, {"source", "x"}}}}}}).find("どちらか"),
            std::string::npos);
  EXPECT_NE(refused("set_load_inputs", {{"parts", {{"floor", {{"n_m2", -5}, {"source", "x"}}}}}}).find("0 以上"), std::string::npos);
  EXPECT_EQ(m.history().revision(), revision);
  // Given: a row, and a value of the person's own.
  ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}},
                                    {"wall_in:exterior_lath_mortar", {{"n_m2", 110}, {"source", "計算テストの仮の値（製品の資料ではない）"}}}}}});
  EXPECT_EQ(part("ceiling").value("from", std::string()), "given");
  EXPECT_EQ(part("ceiling").value("n_m2", 0.0), 150);
  EXPECT_EQ(part("wall_in:exterior_lath_mortar").value("n_m2", 0.0), 110);
  EXPECT_NE(part("wall_in:exterior_lath_mortar").value("text", std::string()).find("計算テストの仮の値"), std::string::npos);
  // Saved and read back.
  const auto path = std::filesystem::temp_directory_path() / "sbr_loads_inputs.sbr";
  ASSERT_TRUE(m.saveCopy(path.string()));
  Modeler other;
  api::CommandApi otherApi{other};
  ASSERT_TRUE(other.load(path.string()));
  const json again = json::parse(otherApi.execute(R"({"command":"load_inputs","args":{}})")).at("result");
  bool kept = false;
  for (const auto& p : again.at("parts")) kept = kept || (p.at("key") == "ceiling" && p.value("n_m2", 0.0) == 150);
  EXPECT_TRUE(kept);
  std::filesystem::remove(path);
  // One undo step takes it back.
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(part("ceiling").value("from", std::string()), "none");
}

// The lean-to's weight: not summed while a part has no value (each is named); summed part by part once they have.
TEST_F(Loads, TheLeanTosWeightIsSummedFromTheModel) {
  const json model = leanToModel();
  const double fl1 = model.at("fl1"), fl2 = model.at("fl2");
  const double leanArea = 4 * M * 8 * M / 1e6;
  json load = json::parse(leanToLoad(m.document(), upperPlan(), leanArea));
  EXPECT_EQ(load.at("status"), "not_evaluated");
  EXPECT_TRUE(load.at("weight_kn").is_null());
  const std::string missing = load.at("missing").dump();
  EXPECT_NE(missing.find("天井"), std::string::npos) << missing;
  EXPECT_NE(missing.find("内側の仕上げ"), std::string::npos) << missing;
  EXPECT_EQ(missing.find("屋根「"), std::string::npos) << missing;  // the roof has its row (金属板 → 薄鉄板ぶき)
  EXPECT_NE(load.value("how", std::string()).find("荷重"), std::string::npos);
  // With the ceiling's row and the inner finish's value: every part with its row, area and kN.
  ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}},
                                    {"wall_in:exterior_lath_mortar", {{"n_m2", 110}, {"source", "計算テストの仮の値"}}}}}});
  load = json::parse(leanToLoad(m.document(), upperPlan(), leanArea));
  ASSERT_EQ(load.at("status"), "ok") << load.dump();
  std::map<std::string, json> by;
  for (const auto& p : load.at("parts")) by[p.at("part").get<std::string>()] = p;
  // 屋根: the roof's surface, eaves included: plan (4 bays + 600) x (8 bays + 2 x 450) along the slope of 4/10.
  const double slope = (4 * M + 600) * (8 * M + 900) * std::sqrt(1.16) / 1e6;
  EXPECT_NEAR(by["屋根"].at("area_m2").get<double>(), slope, 0.01);
  EXPECT_EQ(by["屋根"].at("unit_n_m2"), 200);
  EXPECT_NEAR(by["屋根"].at("kn").get<double>(), 200 * slope / 1000, 0.01);
  // もや: the frame's purlins on posts a bay apart (2 m or less): 50.
  EXPECT_EQ(by["もや"].at("unit_n_m2"), 50);
  EXPECT_NEAR(by["もや"].at("kn").get<double>(), 50 * slope / 1000, 0.01);
  EXPECT_NE(by["もや"].at("name").get<std::string>().find("支点間"), std::string::npos);
  // 天井: the lean-to's floor area.
  EXPECT_NEAR(by["天井"].at("area_m2").get<double>(), leanArea, 0.01);
  EXPECT_EQ(by["天井"].at("unit_n_m2"), 150);
  // 壁: the three outer walls (4 + 8 + 4 bays), the upper half of their height, 軸組 150 + 640 + 110.
  EXPECT_EQ(by["壁"].at("unit_n_m2"), 900);
  EXPECT_NEAR(by["壁"].at("area_m2").get<double>(), 16 * M * (fl2 - fl1) / 2 / 1e6, 0.6);
  double sum = 0;
  for (const auto& p : load.at("parts")) sum += p.at("kn").get<double>();
  EXPECT_NEAR(load.at("weight_kn").get<double>(), sum, 0.01);
  EXPECT_NE(load.value("not_included", std::string()).find("横架材"), std::string::npos);
  EXPECT_NE(load.value("text", std::string()).find("kN"), std::string::npos);
  // No upper floor's plan: not summed, said.
  EXPECT_EQ(json::parse(leanToLoad(m.document(), std::nullopt, leanArea)).at("status"), "not_evaluated");
}

// The 四分割 takes the sum when the person gave no weight; the person's value comes first and both are shown.
TEST_F(Loads, TheQuarterBalanceUsesTheSumAndThePersonsValueComesFirst) {
  const json made = leanToModel();
  // Lane wallmove1: the wall the left braces stand in (a bearing wall with no wall drawn is not counted).
  ok("create_wall", {{"points", json::array({{0, 8 * M}, {0, 0}})}, {"type", "exterior_lath_mortar"},
                     {"height", made.at("fl2").get<double>() - made.at("fl1").get<double>()}, {"base", made.at("fl1")}});
  const double leanArea = 4 * M * 8 * M / 1e6, upperArea = 8 * M * 8 * M / 1e6;
  const auto wall = [](std::string id, json a, json b) {
    return json{{"id", id}, {"floor", "1"}, {"direction", "Y"}, {"spec", "brace_45x90"}, {"start", a}, {"end", b}, {"height_mm", 2800}, {"verified", true}};
  };
  // Lane framecheck: the frame has the braces of the two walls (the wall quantity counts a brace wall as the frame has it).
  {
    const auto br = [](int i, int j, int u, int v) { return json{{"storey", 1}, {"from", {i, j}}, {"to", {u, v}}}; };
    std::string frameId;
    for (const auto& o : m.document().objects())
      if (const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) frameId = o.id;
    ASSERT_FALSE(frameId.empty());
    const json inputs = {{"x_bays", 12}, {"y_bays", 8}, {"storeys", 2}, {"second_floor", {{"x", {0, 8}}, {"y", {0, 8}}}},
                         {"braces", json::array({br(0, 0, 0, 1), br(0, 1, 0, 2), br(12, 0, 12, 1), br(12, 1, 12, 2)})}};
    ok("generate_frame", {{"replace", frameId}, {"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  json in = {{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
             {"floors", json::array({{{"id", "1"}, {"name", "1階"}, {"area_m2", leanArea + upperArea}, {"weight_kn", 150}, {"wind_x_m2", 30}, {"wind_y_m2", 30},
                                      {"walls_complete", true}, {"plan", {{"x", {0, 12 * M}}, {"y", {0, 8 * M}}}}},
                                     {{"id", "2"}, {"name", "2階"}, {"area_m2", upperArea}, {"weight_kn", 60}, {"wind_x_m2", 20}, {"wind_y_m2", 20},
                                      {"walls_complete", true}, {"plan", {{"x", {0, 8 * M}}, {"y", {0, 8 * M}}}}}})},
             {"walls", json::array({wall("l", {0, 0}, {0, 2 * M}), wall("r", {12 * M, 0}, {12 * M, 2 * M})})}};
  const auto row = [&] {
    const auto r = construction::checkWallQuantity(m.document(), json{{"inputs", in}}.dump());
    EXPECT_TRUE(r) << r.error();
    const json report = json::parse(*r);
    for (const auto& q : report.at("quarter_balance"))
      if (q.at("floor") == "1" && q.at("direction") == "Y") return q;
    return json();
  };
  // Not summed yet (the ceiling and the walls' inner finish have no value): not evaluated, with what is missing and
  // where to give it; the weight by hand is still named.
  json y = row();
  EXPECT_EQ(y.at("status"), "not_evaluated");
  const std::string why = y.at("reasons").dump();
  EXPECT_NE(why.find("lean_to_weight_kn"), std::string::npos) << why;
  EXPECT_NE(why.find("天井"), std::string::npos) << why;
  EXPECT_NE(why.find("構造・材料の入力 › 荷重"), std::string::npos) << why;
  EXPECT_EQ(y.at("lean_to_load").at("status"), "not_evaluated");
  // Summed: Lw = 1 x 0.2 x Σw / (0.0196 x Af) with the model's Σw.
  ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}},
                                    {"wall_in:exterior_lath_mortar", {{"n_m2", 110}, {"source", "計算テストの仮の値"}}}}}});
  y = row();
  ASSERT_NE(y.at("status"), "not_evaluated") << y.dump();
  const double weight = y.at("lean_to_load").at("weight_kn");
  EXPECT_GT(weight, 10);
  EXPECT_NEAR(y.at("strips")[1].at("lw_cm_m2").get<double>(), 0.2 * weight / (0.0196 * leanArea), 1e-6);
  const std::string basis = y.at("strips")[1].at("lw_basis");
  EXPECT_NE(basis.find("モデルからの積み上げ"), std::string::npos) << basis;
  EXPECT_NE(basis.find("第84条"), std::string::npos) << basis;
  // The person's weight comes first; the model's sum stays beside it.
  in["floors"][0]["lean_to_weight_kn"] = 29.4;
  y = row();
  EXPECT_NEAR(y.at("strips")[1].at("lw_cm_m2").get<double>(), 0.2 * 29.4 / (0.0196 * leanArea), 1e-6);
  const std::string both = y.at("strips")[1].at("lw_basis");
  EXPECT_NE(both.find("入力の値 lean_to_weight_kn"), std::string::npos) << both;
  EXPECT_NE(both.find("モデルからの積み上げ"), std::string::npos) << both;
  EXPECT_NEAR(y.at("lean_to_load").at("weight_kn").get<double>(), weight, 1e-9);
  // A storey the upper floor covers wholly has no lean-to: nothing is summed and no row asks for it.
  in["floors"][0].erase("lean_to_weight_kn");
  in["floors"][1]["plan"] = in["floors"][0]["plan"];
  y = row();
  EXPECT_FALSE(y.contains("lean_to_load")) << y.dump().substr(0, 400);
  EXPECT_NE(y.at("status"), "not_evaluated");
}

// A steel floor post's load: the area it holds up x the floor's loads, against the product's long-term allowable load;
// not evaluated (with the reason) without a product or without that value in its source.
TEST_F(Loads, ASteelFloorPostsLoadIsComparedWithItsProduct) {
  ok("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  json loads = ok("floor_post_loads");
  ASSERT_FALSE(loads.at("posts").empty());
  const int posts = static_cast<int>(loads.at("posts").size());
  EXPECT_EQ(loads.at("counts").at("not_evaluated"), posts);
  for (const auto& p : loads.at("posts")) EXPECT_NE(p.value("reason", std::string()).find("未選定"), std::string::npos) << p.dump();
  // A product whose source gives no long-term allowable load: not evaluated, said so.
  ok("set_floor_post_products", {{"products", json::array({{{"name", "鋼製束 A"}, {"adjust_min_mm", 200}, {"adjust_max_mm", 700}, {"source", "計算テストの仮の資料"}}})},
                                 {"use", "鋼製束 A"}});
  loads = ok("floor_post_loads");
  EXPECT_EQ(loads.at("counts").at("not_evaluated"), posts);
  EXPECT_NE(loads.at("posts")[0].value("reason", std::string()).find("製品の許容荷重が資料に無い"), std::string::npos);
  // The load is there all the same: (畳敷 340 as no floor finish is chosen + 床ばり 100 + 1,800) x the area.
  const json first = loads.at("posts")[0];
  ASSERT_TRUE(first.at("area_m2").is_number()) << first.dump();
  const double area = first.at("area_m2");
  EXPECT_EQ(first.at("load_n_m2"), 2240);
  EXPECT_NEAR(first.at("load_kn").get<double>(), 2240 * area / 1000, 0.01);
  EXPECT_NEAR(area, (first.at("along_mm")[0].get<double>() + first.at("along_mm")[1].get<double>()) / 2 *
                        (first.at("across_mm")[0].get<double>() + first.at("across_mm")[1].get<double>()) / 2 / 1e6, 0.002);
  EXPECT_NE(loads.at("assumptions").dump().find("畳敷"), std::string::npos);
  // With the value: within or over, post by post.
  double most = 0;
  for (const auto& p : loads.at("posts")) most = std::max(most, p.value("load_kn", 0.0));
  ASSERT_GT(most, 0.5);
  ok("set_floor_post_products", {{"products", json::array({{{"name", "鋼製束 A"}, {"adjust_min_mm", 200}, {"adjust_max_mm", 700}, {"load_kn", most - 0.1},
                                                             {"source", "計算テストの仮の資料"}}})},
                                 {"use", "鋼製束 A"}});
  loads = ok("floor_post_loads");
  EXPECT_GE(loads.at("counts").at("over").get<int>(), 1);
  EXPECT_EQ(loads.at("counts").at("not_evaluated"), 0);
  bool said = false;
  for (const auto& p : loads.at("posts"))
    said = said || (p.at("status") == "over" && p.value("text", std::string()).find("＞ 製品の長期許容圧縮耐力") != std::string::npos);
  EXPECT_TRUE(said);
  // The floor chosen 板張 (150): (150 + 100 + 1,800) x the area; with a higher allowable load every post is within.
  ok("set_load_inputs", {{"parts", {{"floor", {{"row", "floor_board"}}}}}});
  ok("set_floor_post_products", {{"products", json::array({{{"name", "鋼製束 A"}, {"adjust_min_mm", 200}, {"adjust_max_mm", 700}, {"load_kn", most},
                                                             {"source", "計算テストの仮の資料"}}})},
                                 {"use", "鋼製束 A"}});
  loads = ok("floor_post_loads");
  EXPECT_EQ(loads.at("posts")[0].at("load_n_m2"), 2050);
  EXPECT_EQ(loads.at("counts").at("within"), posts);
  EXPECT_TRUE(loads.at("assumptions").dump().find("畳敷 340") == std::string::npos);
  // Stage 8 has the row, with what it compared and the posts that are not within.
  bool row = false;
  for (const auto& c : permitFoundationChecks(m.document()))
    if (c.item == "鋼製束の耐力") {
      row = true;
      EXPECT_EQ(c.state, "参考値内");
      EXPECT_NE(c.details.find("負担の一番大きい束"), std::string::npos) << c.details;
      EXPECT_NE(c.details.find("第84条"), std::string::npos);
    }
  EXPECT_TRUE(row);
}

// docs/lanes/smallfix4.md (A1-9): stage 7's 下屋の重さ row says which value the side part uses: the sum from the model
// when nothing is given, the weight given by hand first, and the single-storey value given by hand (lean_to_cm_m2)
// before any weight.
TEST_F(Loads, TheStageRowSaysWhichValueTheSidePartUses) {
  leanToModel();
  ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}},
                                    {"wall_in:exterior_lath_mortar", {{"n_m2", 110}, {"source", "計算テストの仮の値"}}}}}});
  const double leanArea = 4 * M * 8 * M / 1e6, upperArea = 8 * M * 8 * M / 1e6;
  json in = {{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
             {"floors", json::array({{{"id", "1"}, {"name", "1階"}, {"area_m2", leanArea + upperArea}, {"weight_kn", 150}, {"wind_x_m2", 30}, {"wind_y_m2", 30},
                                      {"walls_complete", true}, {"plan", {{"x", {0, 12 * M}}, {"y", {0, 8 * M}}}}},
                                     {{"id", "2"}, {"name", "2階"}, {"area_m2", upperArea}, {"weight_kn", 60}, {"wind_x_m2", 20}, {"wind_y_m2", 20},
                                      {"walls_complete", true}, {"plan", {{"x", {0, 8 * M}}, {"y", {0, 8 * M}}}}}})},
             {"walls", json::array()}};
  const auto details = [&] {
    ok("set_wall_calculation", {{"inputs", in}});
    for (const auto& c : permitBraceChecks(m.document()))
      if (c.item.find(" 下屋の重さ") != std::string::npos) return c.details;
    return std::string();
  };
  std::string d = details();
  ASSERT_FALSE(d.empty());
  EXPECT_NE(d.find("（必要壁量に使います）"), std::string::npos) << d;
  EXPECT_EQ(d.find("平屋としての必要壁量"), std::string::npos) << d;
  in["floors"][0]["lean_to_weight_kn"] = 29.4;
  d = details();
  EXPECT_NE(d.find("入力の値 29.4 kN（人が入れた値を先に使います）"), std::string::npos) << d;
  EXPECT_NE(d.find("（参考）"), std::string::npos) << d;
  in["floors"][0]["lean_to_cm_m2"] = 12.0;
  d = details();
  EXPECT_EQ(d.rfind("平屋としての必要壁量 12.0 cm/m² が入っています", 0), 0u) << d;
  EXPECT_NE(d.find("入力の値 29.4 kN（参考）"), std::string::npos) << d;
}
