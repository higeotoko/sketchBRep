// Lane codereview16 (docs/lanes/codereview16.md): the seams of ten lanes put together. One small house is made once; the tests each
// work on it and take back what they did.
#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PipeSleeves.h"
#include "sbr/doc/SiteFit.h"

using namespace sbr;
using nlohmann::json;

namespace {
constexpr double P = 910;

struct Use {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  json twice(const std::string& command, json args) {
    const json first = ok(command, args);
    args.update(first.value("apply", json::object()));
    return ok(command, args);
  }
};
// The roof under another row of the table, the rest as it was.
json roofRow(const char* row) { return {{"keep_others", true}, {"parts", {{"roof:metal_standing_seam", {{"row", row}}}}}}; }

struct Codereview16 : testing::Test {
  static std::unique_ptr<Use> made;
  static void SetUpTestSuite() {
    made = std::make_unique<Use>();
    Use& h = *made;
    h.ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "桁天端"}, {"elevation", 3400}}}}});
    const json side = {0, 0, 6 * P, 6 * P};
    const json finish = {{"floor", "フローリング"}, {"wall", "ビニルクロス"}, {"ceiling", "ビニルクロス"}, {"ceiling_height", 2400}, {"skirting", "木製巾木"}};
    h.ok("layout_storey", {{"level", "1FL"}, {"rooms", {{{"name", "居間"}, {"use", "居間"}, {"rect", side}, {"finish", finish}}}}});
    const json outline = {{0, 0}, {6 * P, 0}, {6 * P, 6 * P}, {0, 6 * P}};
    h.ok("create_slab", {{"outline", outline}, {"top", 600}, {"thickness", 24}});
    const std::string roof = h.ok("create_roof", {{"outline", outline}, {"kind", "gable"}, {"height", 3400}, {"pitch", 4}, {"eave", 450}})["id"];
    h.ok("set_roof_type", {{"ids", {roof}}, {"type", "metal_standing_seam"}});
    h.ok("fit_walls_to_roof", {{"roof", roof}});
    h.ok("make_ceilings");
    h.twice("generate_frame", {{"from_walls", true}, {"inputs", {{"roof", "gable"}, {"roof_pitch", 4}, {"stock_length", 6000}}}, {"brief", true}});
    h.ok("set_load_inputs", {{"suggested", true}, {"parts", {{"floor", {{"row", "floor_board"}}}}}});
  }
  static void TearDownTestSuite() { made.reset(); }
  void SetUp() override {
    ASSERT_FALSE(HasFailure());
    before = made->m.history().undoCount();
  }
  void TearDown() override {
    while (made->m.history().undoCount() > before) made->m.undo();
  }
  Use& h() { return *made; }
  json wallInputs() { return {{"from_model", true}, {"inputs", {{"co_designated", false}, {"wind_coefficient_cm_m2", 50}}}}; }
  json floorKept() { return json::parse(h().m.document().settings().wallCalculation).at("floors").at(0); }
  std::size_t before = 0;
};
std::unique_ptr<Use> Codereview16::made;
}  // namespace

// The Wd set_wall_calculation {from_model} wrote is the model's of that day: a heavier roof put on later is in the columns' size too
// (the old, smaller one made columns look enough).
TEST_F(Codereview16, AWdFromTheModelFollowsAHeavierModel) {
  h().ok("set_wall_calculation", wallInputs());
  const double old = floorKept().at("wd_n_m2").get<double>();
  auto rows = doc::columnRows(h().m.document());
  ASSERT_FALSE(rows.empty());
  ASSERT_TRUE(rows[0].wdNm2 && rows[0].requiredMm);
  EXPECT_NEAR(*rows[0].wdNm2, old, 0.5);
  h().ok("set_load_inputs", roofRow("roof_tile_earth"));
  rows = doc::columnRows(h().m.document());
  ASSERT_TRUE(rows[0].wdNm2 && rows[0].requiredMm);
  EXPECT_GT(*rows[0].wdNm2, old + 100);
  EXPECT_GT(*rows[0].requiredMm, 0.027 * rows[0].distanceMm + 22.5 * (old + 100) / rows[0].distanceMm);
  EXPECT_NE(rows[0].wdSource.find("今のモデル"), std::string::npos) << rows[0].wdSource;
  // Asked for again, it is the same one.
  const double now = *rows[0].wdNm2;
  h().ok("set_wall_calculation", wallInputs());
  EXPECT_NEAR(floorKept().at("wd_n_m2").get<double>(), now, 0.5);
}

// With the weights gone there is nothing the old figure can be held to: not evaluated, never enough.
TEST_F(Codereview16, AWdFromTheModelIsNotKeptWhenTheWeightsAreGone) {
  h().ok("set_wall_calculation", wallInputs());
  h().ok("set_load_inputs", {{"parts", json::object()}});
  for (const auto& r : doc::columnRows(h().m.document())) EXPECT_FALSE(r.requiredMm) << r.wdSource;
}

// The person's own Wd, with its own source, is theirs.
TEST_F(Codereview16, APersonsWdStays) {
  h().ok("set_wall_calculation", wallInputs());
  json inputs = wallInputs();
  inputs["inputs"]["floors"] = json::array({{{"id", floorKept().at("id")}, {"wd_n_m2", 1234}, {"wd_source", "荷重の計算書"}}});
  h().ok("set_wall_calculation", inputs);
  h().ok("set_load_inputs", roofRow("roof_tile_earth"));
  for (const auto& r : doc::columnRows(h().m.document())) EXPECT_TRUE(r.wdNm2 && *r.wdNm2 == 1234 && r.wdSource == "荷重の計算書");
}

// A storey more or less: what was given of the floors before is not carried over (a weight is of all above it), and that is said.
TEST_F(Codereview16, FloorsInputsNotCarriedOverAreTold) {
  const json two = json::array({{{"id", "1"}, {"name", "1階"}, {"area_m2", 29.8}, {"weight_kn", 150}, {"walls_complete", true}},
                                {{"id", "2"}, {"name", "2階"}, {"area_m2", 20}, {"weight_kn", 60}, {"walls_complete", true}}});
  h().ok("set_wall_calculation", {{"inputs", {{"input_basis", "試し"}, {"floors", two}, {"walls", json::array()}}}});
  const json r = h().ok("set_wall_calculation", wallInputs());
  const std::string give = r.at("from_model").at("to_give").dump();
  EXPECT_NE(give.find("1階"), std::string::npos) << give;
  EXPECT_NE(give.find("weight_kn"), std::string::npos) << give;
  EXPECT_NE(give.find("2階"), std::string::npos) << give;
  // The same number of storeys: kept, and nothing to say.
  EXPECT_EQ(h().ok("set_wall_calculation", wallInputs()).at("from_model").at("to_give").dump().find("引き継"), std::string::npos);
}

// Asked for 3 times what is required, and enough for once only: that the margin is not reached is said.
TEST_F(Codereview16, AMarginNotReachedIsTold) {
  h().ok("set_wall_calculation", wallInputs());
  const json kinds = json::array({"brace_45x90"});
  const json plain = h().ok("layout_bearing_walls", {{"kinds", kinds}});
  ASSERT_EQ(plain.value("status", std::string()), "ok") << plain.dump().substr(0, 1500);
  EXPECT_FALSE(plain.contains("margin_short"));
  const json r = h().ok("layout_bearing_walls", {{"kinds", json::array({"brace_15x90"})}, {"margin", 3.0}});
  bool less = false;
  for (const auto& row : r.at("rows"))
    if (row.at("required_m").is_number() && row.at("existing_m").is_number()) less = less || row.at("existing_m").get<double>() < 3 * row.at("required_m").get<double>() - 1e-6;
  ASSERT_TRUE(less) << r.at("rows").dump();
  ASSERT_TRUE(r.contains("margin_short")) << r.dump().substr(0, 1500);
  EXPECT_FALSE(r["margin_short"].empty());
}

// The supply's diagram has every tap on the plan: the 散水栓 of the site as the 屋外水栓.
TEST_F(Codereview16, TheGroundTapIsOnTheSupplysDiagram) {
  const std::string wall = h().ok("place_device", {{"kind", "outdoor_tap"}, {"position", {-3000, 1000, 0}}})["id"];
  const std::string ground = h().ok("place_device", {{"kind", "ground_tap"}, {"position", {-3000, 3000, 0}}})["id"];
  const doc::PlumbingSystem s = doc::plumbingSystem(h().m.document());
  for (const std::string& id : {wall, ground}) {
    int found = 0;
    for (const auto& n : s.supply) found += n.id == id && n.kind == "tap";
    EXPECT_EQ(found, 1) << id;
  }
}

// A pipe that comes through the stem and turns along its face, its side in the concrete: the sleeve is of the hole only. With the
// sleeve's size and bars given, the side was told nowhere.
TEST(Codereview16Pipes, ASideInTheStemIsNotTheSleeves) {
  Use h;
  h.ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
  const auto put = [&](const char* command, json inputs) {
    return h.ok(command, {{"inputs", inputs}, {"preview", false}, {"expected_revision", h.m.history().revision()}});
  };
  const json frame = put("generate_frame", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}});
  put("generate_foundation", {{"type", "strip"}, {"frame", frame.at("frame")}});
  double top = 0;
  for (const doc::Object& o : h.m.document().objects())
    if (const auto it = o.attributes.find("foundation_plan"); it != o.attributes.end()) top = json::parse(it->second).at("top_z").get<double>();
  const double z = top - 200;
  const auto stems = [&] {
    std::vector<doc::PipeClash> out;
    for (doc::PipeClash& c : doc::pipeClashes(h.m.document()))
      if (c.kind == "stem") out.push_back(std::move(c));
    return out;
  };
  const auto pipe = [&](double out) {  // through the stem at y = 0, then along it, its centre `out` from the stem's middle
    return h.ok("set_pipe_run", {{"system", "drain"}, {"points", {{1365, -600, z}, {1365, out, z}, {1765, out, z}}}, {"size", "100φ"}, {"sleeve", "150φ"}, {"sleeve_bars", "斜め 4-D13"}})["id"].get<std::string>();
  };
  const std::string beside = pipe(100);
  ASSERT_EQ(doc::pipeSleeves(h.m.document()).sleeves.size(), 1u);
  const auto told = stems();
  ASSERT_EQ(told.size(), 1u) << doc::pipeClashSummary(told, 20);
  EXPECT_EQ(told[0].inside, 0);
  EXPECT_EQ(told[0].decide.find("スリーブ"), std::string::npos) << told[0].decide;
  EXPECT_NE(told[0].decide.find("コンクリートの外へ"), std::string::npos) << told[0].decide;
  // Clear of the face: the hole alone, with its sleeve decided.
  h.ok("set_pipe_run", {{"id", beside}, {"points", {{1365, -600, z}, {1365, 160, z}, {1765, 160, z}}}});
  EXPECT_TRUE(stems().empty());
}
