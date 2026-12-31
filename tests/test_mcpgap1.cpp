// Lane mcpgap1 (docs/lanes/mcpgap1.md): an answer that says what was not done, the names there are after a refusal, and what
// only the screen gave (提出図書の照合, 高さ制限の根拠図).
#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SubmissionDocuments.h"
#include "sbr/doc/WallCore.h"

using namespace sbr;
using nlohmann::json;

namespace {
constexpr const char* kNobody = "00000000-0000-4000-8000-000000000000";
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
struct Mcpgap1 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2000);
    return r.value("result", json::object());
  }
  std::string refused(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_FALSE(r.value("ok", true)) << command;
    return r.value("error", std::string());
  }
  std::string wall() {
    const json w = ok("create_wall", {{"points", {{0, 0}, {5460, 0}}}, {"base", 0}, {"height", 2800}, {"type", "exterior_siding"}});
    return w.contains("id") ? w["id"].get<std::string>() : w["ids"][0].get<std::string>();
  }
  void site() {
    ok("set_site_boundary", {{"points", {{-3000, -3000}, {12000, -3000}, {12000, 12000}, {-3000, 12000}}}, {"source", "架空の測量図"}});
  }
  std::size_t undos() { return m.history().undoCount(); }
  static bool saidUnchanged(const json& r) { return r.value("changed", true) == false && has(r.value("notes", json::array()).dump(), "モデルは変わっていません"); }
};
json rowOf(const json& review, const std::string& name) {
  for (const json& r : review["submission"]["rows"])
    if (r["name"] == name) return r;
  return {};
}
}  // namespace

// ---- 変わっていないのに ok
TEST_F(Mcpgap1, AnOkThatChangedNothingSaysSo) {
  const std::string id = wall();
  json r = run("rename", {{"id", id}, {"name", "南の壁"}});
  EXPECT_FALSE(r.contains("changed")) << r;
  const std::size_t steps = undos();
  r = run("set_attribute", {{"ids", {id}}, {"key", "kind"}, {"value", "wall"}});
  EXPECT_TRUE(r.value("ok", false)) << r;
  EXPECT_TRUE(saidUnchanged(r)) << r;
  EXPECT_EQ(undos(), steps);
}

TEST_F(Mcpgap1, InABatchTheStepThatChangedNothingIsSaid) {
  const std::string id = wall();
  const json r = run("batch", {{"commands", {{{"command", "rename"}, {"args", {{"id", id}, {"name", "A"}}}}, {{"command", "set_attribute"}, {"args", {{"ids", {id}}, {"key", "kind"}, {"value", "wall"}}}}}}});
  ASSERT_TRUE(r.value("ok", false)) << r;
  EXPECT_FALSE(r["result"]["results"][0].contains("changed")) << r;
  EXPECT_EQ(r["result"]["results"][1].value("changed", true), false) << r;
  EXPECT_TRUE(has(r.value("notes", json::array()).dump(), "set_attribute")) << r;
}

TEST_F(Mcpgap1, AReadOrAPreviewSaysNothingOfIt) {
  wall();
  EXPECT_FALSE(run("list_objects").contains("changed"));
  EXPECT_FALSE(run("other_laws").contains("changed"));
  EXPECT_FALSE(run("undo").contains("changed"));
  using E = api::CommandApi::Effect;
  const auto effect = [&](const char* command, json args) { return api.effectOf(json{{"command", command}, {"args", args}}.dump()); };
  EXPECT_EQ(effect("trim", {{"id", "x"}, {"at", {0, 0, 0}}, {"preview", true}}), E::Read);
  EXPECT_EQ(effect("trim", {{"id", "x"}, {"at", {0, 0, 0}}}), E::ModelWrite);
  EXPECT_EQ(effect("permit_intake_review", json::object()), E::Read);
  EXPECT_EQ(effect("permit_intake_review", {{"folder", "/tmp"}}), E::ExternalIo);  // the folder's names: with the leave for files
}

// ---- 未評価：何を入れれば評価できるか
TEST_F(Mcpgap1, AReadingNotEvaluatedNamesTheCommandsItsInputsGoInBy) {
  wall();
  std::vector<std::string> there;
  for (const json& one : json::parse(api.schemaJson())) there.push_back(one["name"]);
  EXPECT_FALSE(run("list_objects").contains("notes"));
  for (const char* reading : {"column_n_values", "ground_stress", "fire_envelope", "load_inputs", "beam_timber", "area_table", "check_frame",
                              "get_site_ground_status", "site_passage", "other_laws"}) {
    const json r = run(reading);
    const std::string notes = r.value("notes", json::array()).dump();
    EXPECT_TRUE(has(notes, "入れる所")) << reading << ": " << notes << r["result"].dump().substr(0, 600);
    // Every command named is one there is.
    for (std::size_t at = notes.find("set_"); at != std::string::npos; at = notes.find("set_", at + 1)) {
      std::size_t end = at;
      while (end < notes.size() && (std::islower(static_cast<unsigned char>(notes[end])) || notes[end] == '_')) ++end;
      EXPECT_NE(std::find(there.begin(), there.end(), notes.substr(at, end - at)), there.end()) << notes.substr(at, end - at);
    }
  }
}

// ---- 捨てた値・残した値
TEST_F(Mcpgap1, ANameTheInputDoesNotKeepIsSaid) {
  site();
  json r = run("set_site_fences", {{"fences", {{{"points", {{-3000, -3000}, {12000, -3000}}}, {"structure", "fence"}, {"fence_height_mm", 1200}, {"hight_mm", 900}}}}});
  ASSERT_TRUE(r.value("ok", false)) << r;
  EXPECT_TRUE(has(r.value("notes", json::array()).dump(), "fences[0].hight_mm")) << r;
  r = run("set_site_fences", {{"fences", {{{"points", {{-3000, -3000}, {12000, -3000}}}, {"structure", "fence"}, {"fence_height_mm", 1100}}}}});
  EXPECT_FALSE(r.contains("notes")) << r;
}

TEST_F(Mcpgap1, TheVicinityMapKeepsWhatIsNotGiven) {
  site();
  ok("set_vicinity_map", {{"lat", 35.45}, {"lon", 139.6}, {"zoom", 17}, {"layer", "pale"}, {"marks", {{{"name", "架空駅"}, {"lat", 35.451}, {"lon", 139.601}}}}});
  ok("set_vicinity_map", {{"lat", 35.4501}});
  auto map = doc::vicinityMapOf(m.document());
  ASSERT_TRUE(map);
  EXPECT_NEAR(map->lat, 35.4501, 1e-9);
  EXPECT_NEAR(map->lon, 139.6, 1e-9);
  EXPECT_EQ(map->zoom, 17);
  EXPECT_EQ(map->layer, "pale");
  EXPECT_EQ(map->marks.size(), 1u);
  ok("set_vicinity_map", {{"marks", json::array()}});
  EXPECT_TRUE(doc::vicinityMapOf(m.document())->marks.empty());
}

TEST_F(Mcpgap1, ANewBuildUpKeepsEachWallsPosts) {
  const auto made = [&](double y, double core) {
    return ok("create_wall", {{"points", {{0, y}, {3640, y}}}, {"height", 2800}, {"type", "exterior_siding"}, {"core", core}})["ids"][0].get<std::string>();
  };
  const std::string thin = made(0, 105), thick = made(5000, 120);
  const std::size_t steps = undos();
  ok("set_wall_type", {{"ids", {thin, thick}}, {"type", "exterior_metal"}});
  EXPECT_EQ(undos(), steps + 1);
  EXPECT_EQ(doc::wallCore(m.document(), thin), 105.0);
  EXPECT_EQ(doc::wallCore(m.document(), thick), 120.0);
  // Refused half way: neither is changed.
  EXPECT_FALSE(doc::setWallTypeOnPosts(m, {thin, thick}, "brick", std::nullopt, 105));
  EXPECT_EQ(m.document().find(thin)->attributes.at("wall_type"), "exterior_metal");
  EXPECT_EQ(undos(), steps + 1);
}

// ---- コンポーネントの中を、画面と同じに直す
TEST_F(Mcpgap1, ABatchInsideAComponentReachesEveryPlacement) {
  const std::string box = ok("create_box", {{"origin", {0, 0, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}})["id"];
  const std::string one = ok("make_component", {{"ids", {box}}, {"name", "台"}})["id"];
  ok("copy_array", {{"ids", {one}}, {"vector", {1000, 0, 0}}, {"count", 1}});
  std::string two;
  for (const doc::Object& o : m.document().objects())
    if (o.id != one) two = o.id;
  ASSERT_FALSE(two.empty());
  const std::size_t steps = undos();
  const auto top = [&](const std::string& id) { return ok("get_object", {{"id", id}})["bounds"]["max"][2].get<double>(); };
  EXPECT_NEAR(top(two), 100, 1e-6);

  // Read only: its objects' ids, nothing changed.
  const json read = run("batch", {{"inside", one}, {"commands", json::array()}});
  ASSERT_TRUE(read.value("ok", false)) << read;
  ASSERT_EQ(read["result"]["inside"].size(), 1u) << read;
  const std::string part = read["result"]["inside"][0]["id"];
  EXPECT_EQ(undos(), steps);
  EXPECT_TRUE(m.document().find(one));

  const json done = run("batch", {{"inside", one}, {"commands", {{{"command", "create_box"}, {"args", {{"origin", {0, 0, 100}}, {"width", 50}, {"depth", 50}, {"height", 200}}}}, {{"command", "move"}, {"args", {{"ids", {part}}, {"vector", {0, 0, 10}}}}}}}});
  ASSERT_TRUE(done.value("ok", false)) << done;
  EXPECT_NEAR(top(one), 300, 1e-6);
  EXPECT_NEAR(top(two), 300, 1e-6);
  EXPECT_EQ(undos(), steps + 1);
  EXPECT_TRUE(m.activeGroup().empty());
  ASSERT_TRUE(m.undo());
  EXPECT_NEAR(top(one), 100, 1e-6);
  EXPECT_NEAR(top(two), 100, 1e-6);

  // Refused: all of it back, nothing left open.
  EXPECT_TRUE(has(refused("batch", {{"inside", one}, {"commands", {{{"command", "delete"}, {"args", {{"ids", {part}}}}}}}}), "empty"));
  EXPECT_TRUE(has(refused("batch", {{"inside", one}, {"commands", {{{"command", "rename"}, {"args", {{"id", kNobody}, {"name", "x"}}}}}}}), "step 1"));
  EXPECT_TRUE(has(refused("batch", {{"inside", kNobody}, {"commands", json::array()}}), "list_objects"));
  EXPECT_TRUE(m.activeGroup().empty());
  EXPECT_FALSE(m.history().inGroup());
  EXPECT_TRUE(m.document().find(one));
  EXPECT_NEAR(top(two), 100, 1e-6);
}

TEST_F(Mcpgap1, ABatchInsideAGroupPutsWhatItMakesIn) {
  const std::string box = ok("create_box", {{"origin", {0, 0, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}})["id"];
  EXPECT_TRUE(has(refused("batch", {{"inside", box}, {"commands", json::array()}}), "グループでも"));
  const std::string group = ok("group", {{"ids", {box}}})["id"];
  const json r = ok("batch", {{"inside", group}, {"commands", {{{"command", "create_box"}, {"args", {{"origin", {500, 0, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}}}}}}});
  EXPECT_EQ(m.document().find(r["results"][0]["result"]["id"].get<std::string>())->parent, group);
  EXPECT_TRUE(m.activeGroup().empty());
}

// ---- 断る時に、ある物を言う
TEST_F(Mcpgap1, ASheetThatIsNotThereIsAnsweredWithTheOnesThatAre) {
  wall();
  const std::string said = refused("check_drawing_set", {{"sheet", "無い図"}});
  EXPECT_TRUE(has(said, "無い図")) << said;
  EXPECT_TRUE(has(said, "平面図")) << said;
}

// ---- 提出図書を照合
TEST_F(Mcpgap1, TheSubmissionTableIsRead) {
  wall();
  json r = ok("permit_intake_review");
  EXPECT_EQ(rowOf(r, "各階平面図")["delivery"], "未照合") << r["submission"];
  EXPECT_TRUE(has(rowOf(r, "各階平面図")["model"].get<std::string>(), "枚の候補")) << r["submission"];
  EXPECT_EQ(rowOf(r, "確認申請書")["model"], "提出ファイルで確認");
  EXPECT_EQ(rowOf(r, "確認申請手数料算定表")["model"], "工事種別・申請部分を確認");

  r = ok("permit_intake_review", {{"files", {"01_確認申請書.docx", "意匠_設備_受付チェックシート.xlsx", "1階平面図.pdf", "2階平面図.pdf"}}});
  EXPECT_EQ(rowOf(r, "確認申請書")["delivery"], "1件の候補");
  EXPECT_EQ(rowOf(r, "意匠・設備受付チェックシート")["delivery"], "1件の候補");
  EXPECT_EQ(rowOf(r, "各階平面図")["files"].size(), 2u);
  EXPECT_EQ(rowOf(r, "建築計画概要書")["delivery"], "候補ファイルなし");
  EXPECT_EQ(rowOf(r, "省エネの根拠図書・適判書類")["delivery"], "該当時に確認");
  EXPECT_EQ(r["submission"]["files_seen"], 4);
}

TEST_F(Mcpgap1, TheSubmissionFolderIsReadByItsNames) {
  const auto folder = std::filesystem::temp_directory_path() / std::filesystem::u8path("sbr_mcpgap1_提出");
  std::filesystem::remove_all(folder);
  std::filesystem::create_directories(folder / "sub");
  for (const char* name : {"配置図.PDF", "memo.txt", "sub/断面図.pdf"}) std::ofstream(folder / std::filesystem::u8path(name)) << "x";
  const json r = ok("permit_intake_review", {{"folder", folder.u8string()}});
  EXPECT_EQ(r["submission"]["files_seen"], 1) << r["submission"];
  EXPECT_EQ(rowOf(r, "配置図")["files"], json({"配置図.PDF"}));
  EXPECT_EQ(rowOf(r, "断面図")["delivery"], "候補ファイルなし");
  std::filesystem::remove_all(folder);
  EXPECT_TRUE(has(refused("permit_intake_review", {{"folder", folder.u8string()}}), "提出フォルダを読めません"));
  EXPECT_TRUE(has(refused("permit_intake_review", {{"folder", "x"}, {"files", json::array()}}), "どちらか 1 つ"));
}

// ---- 高さ制限の根拠図
TEST_F(Mcpgap1, TheHeightEvidenceNeedsItsStudyAndSaysSo) {
  wall();
  site();
  const auto none = doc::savedHeightEvidence(m.document(), {}, false, std::nullopt);
  ASSERT_FALSE(none);
  EXPECT_TRUE(has(none.error(), "set_height_study")) << none.error();
  ok("set_height_study", {{"ground_z", 0}, {"neighbor", {{"rise_m", 20}, {"slope", 1.25}}},
                          {"boundaries", {{{-3000, 12000, 0}, {12000, 12000, 0}}}}});
  const auto section = doc::savedHeightEvidence(m.document(), {}, true, std::nullopt);
  ASSERT_FALSE(section);
  EXPECT_TRUE(has(section.error(), "set_section")) << section.error();
  const auto made = doc::savedHeightEvidence(m.document(), {}, false, std::nullopt);
  ASSERT_TRUE(made) << made.error();
  EXPECT_FALSE(made->tables.empty());

  const auto folder = std::filesystem::temp_directory_path() / "sbr_mcpgap1_set";
  std::filesystem::remove_all(folder);
  std::filesystem::create_directories(folder);
  const std::size_t plain = ok("export_drawing_set", {{"folder", folder.u8string()}, {"prefix", "A-"}})["sheets"].size();
  const json with = ok("export_drawing_set", {{"folder", folder.u8string()}, {"prefix", "B-"}, {"height_evidence", true}});
  EXPECT_GT(with["sheets"].size(), plain) << with["sheets"];
  std::filesystem::remove_all(folder);
}
