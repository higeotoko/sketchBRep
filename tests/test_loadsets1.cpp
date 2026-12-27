// Lane loadsets1 (docs/lanes/loadsets1.md): the loads the order's table has no row for, read from public documents: listed with
// their source, shown as candidates from the model's layers, taken only when chosen, and told with the results.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct LoadSets1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, const json& args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json::object());
  }
  static json partOf(const json& report, const std::string& key) {
    for (const auto& p : report.at("parts"))
      if (p.at("key") == key) return p;
    return json::object();
  }
  // Example H (slate roofs, 窯業系サイディング, せっこうボード) with no load given.
  void houseH() {
    ok("open", {{"path", std::string(SBR_SOURCE_DIR) + "/examples/example_h.sbr"}});
    ok("set_load_inputs", {{"parts", json::object()}});
  }
};

TEST_F(LoadSets1, ARowFromADocumentHasItsSourceAndWhatItHolds) {
  int sourced = 0;
  for (const auto& r : loadTableRows()) {
    const bool document = r.id.rfind("src_", 0) == 0;
    EXPECT_EQ(document, !r.source.empty()) << r.id;
    if (!document) continue;
    ++sourced;
    EXPECT_NE(r.url.find("https://"), std::string::npos) << r.id;
    EXPECT_FALSE(r.includes.empty()) << r.id;
    EXPECT_FALSE(r.excludes.empty()) << r.id;
    EXPECT_NE(r.source.find("Ver.1.01"), std::string::npos) << r.id;
    // Of the right group only, as the order's own rows.
    EXPECT_FALSE(loadInputsText({{r.group == "roof" ? "ceiling" : "roof:slate", LoadChoice{r.id, -1.0, ""}}})) << r.id;
  }
  EXPECT_EQ(sourced, 12);
}

TEST_F(LoadSets1, NothingIsTakenUntilItIsChosen) {
  houseH();
  const json report = ok("load_inputs");
  const std::pair<const char*, const char*> likely[] = {{"roof:slate", "src_roof_slate"}, {"wall_out:exterior_siding", "src_wall_siding_ply9"},
                                                        {"wall_in:exterior_siding", "src_wall_board_125"}, {"wall_out:interior_board", "src_wall_board_125"},
                                                        {"ceiling", "src_ceiling_board_95"}, {"purlin", "src_roof_frame"}};
  json choose = json::object();
  for (const auto& [key, row] : likely) {
    const json p = partOf(report, key);
    ASSERT_FALSE(p.empty()) << key;
    EXPECT_EQ(p.at("from"), "none") << key;
    EXPECT_TRUE(p.at("n_m2").is_null()) << key;
    ASSERT_FALSE(p.at("candidates").empty()) << key;
    EXPECT_EQ(p.at("candidates")[0].at("row"), row) << key;
    choose[key] = {{"row", row}};
  }
  choose["wall_in:interior_board"] = {{"row", "src_wall_board_125"}};
  // What choosing them would do is told, and nothing is changed by asking.
  const json trial = ok("load_inputs", {{"try", choose}}).at("trial").at("beams");
  EXPECT_EQ(m.document().settings().loadInputs, "{}");
  const json before = ok("check_beams");
  EXPECT_EQ(trial.at("now"), before.at("counts"));
  ok("set_load_inputs", {{"parts", choose}});
  const json after = ok("check_beams");
  EXPECT_EQ(trial.at("then"), after.at("counts"));
  EXPECT_GT(trial.at("settled").get<int>(), 20);
  EXPECT_LT(after.at("counts").at("not_evaluated").get<int>(), before.at("counts").at("not_evaluated").get<int>());
  // The choice and its source stay with the results.
  EXPECT_EQ(before.at("assumptions").dump().find("選んだ荷重の組"), std::string::npos);
  const std::string told = after.at("assumptions").dump();
  EXPECT_NE(told.find("窯業系サイディング"), std::string::npos);
  EXPECT_NE(told.find("Ver.1.01"), std::string::npos);
  EXPECT_NE(ok("check_upper_column_beams").at("assumptions").dump().find("選んだ荷重の組"), std::string::npos);
  const json roof = partOf(ok("load_inputs"), "roof:slate");
  EXPECT_EQ(roof.at("from"), "given");
  EXPECT_NE(roof.at("choice").at("source").get<std::string>().find("Ver.1.01"), std::string::npos);
}

TEST_F(LoadSets1, AValueWrittenByHandIsAnInputAgain) {
  houseH();
  ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "src_ceiling_board_95"}}}, {"roof:slate", {{"row", "src_roof_slate"}}}}}});
  ok("set_load_inputs", {{"parts", {{"ceiling", {{"n_m2", 135}, {"source", "計算テストの仮の値"}}}}}, {"keep_others", true}});
  json report = ok("load_inputs");
  const json ceiling = partOf(report, "ceiling");
  EXPECT_EQ(ceiling.at("n_m2").get<double>(), 135.0);
  EXPECT_NE(ceiling.at("text").get<std::string>().find("入力の値"), std::string::npos);
  EXPECT_EQ(ceiling.at("text").get<std::string>().find("Ver.1.01"), std::string::npos);
  EXPECT_EQ(partOf(report, "roof:slate").at("n_m2").get<double>(), 440.0);  // the other part as it stood
  ok("set_load_inputs", {{"parts", {{"ceiling", nullptr}}}, {"keep_others", true}});
  report = ok("load_inputs");
  EXPECT_EQ(partOf(report, "ceiling").at("from"), "none");
  EXPECT_EQ(partOf(report, "roof:slate").at("from"), "given");
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(partOf(ok("load_inputs"), "ceiling").at("n_m2").get<double>(), 135.0);
}

TEST_F(LoadSets1, WhereTheDocumentsReadTwoWaysNoCandidateIsShown) {
  const LoadCandidates metal = loadCandidates(m.document(), "wall_out:exterior_metal");
  EXPECT_TRUE(metal.rows.empty());
  EXPECT_NE(metal.note.find("分かれる"), std::string::npos);
  EXPECT_TRUE(loadCandidates(m.document(), "ceiling").rows.empty());  // no room tells what the ceiling is
  EXPECT_TRUE(loadCandidates(m.document(), "purlin").rows.empty());   // no purlin wider than the order's rows
  EXPECT_TRUE(loadCandidates(m.document(), "roof:metal_standing_seam_insulated").rows.empty());
  EXPECT_FALSE(loadValueFor(m.document(), "wall_out:exterior_metal").known);
}
}  // namespace
