// Lane effects1 (docs/lanes/effects1.md): what an edit did to the checks, beside the edit's answer.
#include <gtest/gtest.h>

#include <map>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/EditEffects.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
EffectRow row(const std::string& id, const std::string& state, const std::string& text, std::vector<ObjectId> ids = {}) {
  EffectRow r;
  r.id = id, r.source = "permit_checks", r.stage = 7, r.title = id.substr(id.find('|') + 1), r.state = state, r.text = text, r.ids = std::move(ids);
  r.rank = permitRowRank(state, state == "要確認");
  return r;
}
EffectReading reading(std::vector<EffectRow> rows) {
  EffectReading r;
  r.rows = std::move(rows);
  return r;
}

class Effects1 : public testing::Test {
 protected:
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, const json& args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << " " << r.dump().substr(0, 600);
    return r.value("result", json());
  }
  // Two rooms' worth of walls on 1FL, the room not named yet.
  std::vector<ObjectId> walls;
  void house() {
    ASSERT_TRUE(m.setLevels({{"", "1FL", 500}, {"", "軒高", 3300}}));
    const auto made = m.createWalls({{0, 0, 500}, {3640, 0, 500}, {3640, 2730, 500}, {0, 2730, 500}, {0, 0, 500}}, 120, 2400);
    ASSERT_TRUE(made) << made.error();
    walls = *made;
  }
  static const json* find(const json& list, const std::string& part) {
    for (const json& r : list)
      if (r.at("id").get<std::string>().find(part) != std::string::npos) return &r;
    return nullptr;
  }
};
}  // namespace

TEST(Effects1Compare, WhatIsMoreWhatIsLessAndWhatIsAnother) {
  const auto e = compareEffects(
      reading({row("stage7|1階 X 方向の壁量", "参考値内", "存在壁量 33.45 m　必要壁量 20.00 m\n根拠"), row("stage7|消える物", "要確認", "a"),
               row("stage7|直る物", "要確認", "b"), row("stage7|同じ物", "要確認", "c"), row("stage7|値だけ", "参考値内", "壁率比 0.80\n同じ行"),
               row("stage7|済みの物", "入力済み", "d"), row("stage7|まだ読めない物", "未評価", "e")}),
      reading({row("stage7|1階 X 方向の壁量", "要確認", "存在壁量 18.00 m　必要壁量 20.00 m\n根拠"), row("stage7|直る物", "参考値内", "b2"),
               row("stage7|同じ物", "要確認", "c"), row("stage7|値だけ", "参考値内", "壁率比 0.71\n同じ行"), row("stage7|新しい物", "要確認", "f"),
               row("stage7|足した済みの物", "参考値内", "g"), row("stage7|まだ読めない物", "要確認", "e")}));
  ASSERT_EQ(e.worse.size(), 2u);
  EXPECT_EQ(e.worse[0].before.state, "参考値内");
  EXPECT_EQ(e.worse[0].was, std::vector<std::string>{"存在壁量 33.45 m　必要壁量 20.00 m"});
  EXPECT_EQ(e.worse[0].is, std::vector<std::string>{"存在壁量 18.00 m　必要壁量 20.00 m"});
  EXPECT_EQ(e.worse[1].after.title, "まだ読めない物");
  ASSERT_EQ(e.added.size(), 1u);
  EXPECT_EQ(e.added[0].title, "新しい物");
  ASSERT_EQ(e.gone.size(), 1u);
  EXPECT_EQ(e.gone[0].title, "消える物");
  ASSERT_EQ(e.better.size(), 1u);
  EXPECT_EQ(e.better[0].after.title, "直る物");
  ASSERT_EQ(e.changed.size(), 1u);
  EXPECT_EQ(e.changed[0].is, std::vector<std::string>{"壁率比 0.71"});
  EXPECT_EQ(e.more(), 3u);
  EXPECT_EQ(e.less(), 2u);
}

TEST(Effects1Compare, AThingMovedIsTheSameThingAndAnotherPlaceIsNot) {
  // the same things, its place (in the name) and its figures others: a change, not one gone and one come
  auto moved = compareEffects(reading({row("stage3|納まらない所|joint@0,0,0", "要確認", "継手（柱から 40 mm）", {"a"})}),
                              reading({row("stage3|納まらない所|joint@455,0,0", "要確認", "継手（柱から 60 mm）", {"a"})}));
  // (the title of a row is of its id in this test: the digits do not count)
  EXPECT_EQ(moved.more() + moved.less(), 0u);
  EXPECT_EQ(moved.changed.size(), 1u);
  // of other things: one is gone and another came
  auto other = compareEffects(reading({row("stage3|納まらない所|joint@0,0,0", "要確認", "継手（柱から 40 mm）", {"a"})}),
                              reading({row("stage3|納まらない所|joint@455,0,0", "要確認", "継手（柱から 40 mm）", {"b"})}));
  EXPECT_EQ(other.more(), 1u);
  EXPECT_EQ(other.less(), 1u);
}

TEST(Effects1Compare, APartNotReadIsNotSaidToBeGone) {
  auto after = reading({row("stage8|ある", "要確認", "a")});
  after.unread = {"stage7|"};
  after.notLooked = {"工程 7（読めませんでした：x）"};
  const auto e = compareEffects(reading({row("stage7|壁量", "要確認", "a"), row("stage8|ある", "要確認", "a")}), after);
  EXPECT_TRUE(e.none());
  EXPECT_EQ(e.notLooked, after.notLooked);
}

TEST_F(Effects1, OnlyWhenAskedAndTheSameAsTheChecks) {
  house();
  const json plain = run("move", {{"ids", {walls[0]}}, {"vector", {0, 0, 0.0}}});
  EXPECT_FALSE(plain.value("result", json::object()).contains("effects"));
  std::map<std::string, std::string> before;
  const auto rows = [&] {
    std::map<std::string, std::string> out;
    for (int s = 1; s <= 9; ++s)
      for (const auto& c : permitChecks(m.document(), s, false)) out[std::to_string(s) + "|" + c.item] = c.state;
    return out;
  };
  before = rows();
  // An opening with no fitting, in a wall: stage 3 asks for it, and the plan's stage counts it.
  const json answer = ok("place_openings", {{"host", walls[0]}, {"face_normal", {0, -1, 0}}, {"at", {1820, 0, 1500}}, {"width", 1650}, {"height", 1100}, {"sill", 900}, {"effects", true}});
  ASSERT_TRUE(answer.contains("effects")) << answer.dump().substr(0, 600);
  const json& e = answer.at("effects");
  EXPECT_EQ(e.at("level"), "quick");
  EXPECT_GE(e.at("not_looked_at").size(), 3u);
  EXPECT_GE(e.at("counts").at("added").get<int>() + e.at("counts").at("changed").get<int>(), 1) << e.dump(1);
  // every row it names is so in the checks now, and was so before
  const auto now = rows();
  for (const char* list : {"added", "changed"})
    for (const json& r : e.at(list)) {
      if (r.at("check") != "permit_checks") continue;
      const std::string key = std::to_string(r.at("stage").get<int>()) + "|" + r.at("title").get<std::string>();
      if (!now.count(key)) continue;  // (a place of a row of several)
      EXPECT_EQ(now.at(key), r.at("after")) << key;
      if (!r.at("before").is_null()) EXPECT_EQ(before.at(key), r.at("before")) << key;
    }
  // and none left out: every row with another state is there
  for (const auto& [key, state] : now)
    if (!before.count(key) || before.at(key) != state) {
      if (!before.count(key) && permitRowRank(state, false) == 0) continue;
      bool named = false;
      for (const char* list : {"added", "changed", "gone"})
        for (const json& r : e.at(list))
          named = named || (r.contains("stage") && key == std::to_string(r["stage"].get<int>()) + "|" + r["title"].get<std::string>());
      EXPECT_TRUE(named) << key << " " << state;
    }
  // taken back: the same rows, the other way round (要確認 → 未評価 is not said to be gone: only another state)
  const auto total = [](const json& c) { return c["added"].get<int>() + c["gone"].get<int>() + c["changed"].get<int>(); };
  const json back = ok("undo", {{"effects", true}});
  ASSERT_TRUE(back.contains("effects"));
  EXPECT_EQ(total(back["effects"]["counts"]), total(e["counts"]));
  EXPECT_GE(back["effects"]["counts"]["gone"].get<int>(), 1);
  EXPECT_LE(back["effects"]["counts"]["gone"], e["counts"]["added"]);
}

TEST_F(Effects1, ABatchSaysItOnceForTheWhole) {
  house();
  const auto step = [](const std::string& command, const json& args) { return json{{"command", command}, {"args", args}}; };
  const json r = ok("batch", {{"commands", {step("move", {{"ids", {walls[0]}}, {"vector", {0, -455, 0}}, {"effects", true}}),
                                            step("move", {{"ids", {walls[0]}}, {"vector", {0, 455, 0}}})}}});
  ASSERT_TRUE(r.contains("effects")) << r.dump().substr(0, 500);
  const std::string text = r.dump();
  EXPECT_EQ(text.find("\"not_looked_at\""), text.rfind("\"not_looked_at\""));
  EXPECT_EQ(r["effects"]["counts"]["added"], 0) << r["effects"].dump(1);  // there and back
  EXPECT_EQ(r["effects"]["counts"]["gone"], 0) << r["effects"].dump(1);
  EXPECT_FALSE(r.contains("notes"));
}

TEST_F(Effects1, RefusedReadOnlyAndFailedCallsSaySo) {
  house();
  const auto revision = m.history().revision();
  const json bad = run("move", {{"ids", {walls[0]}}, {"vector", {0, 0, 10}}, {"effects", "everything"}});
  EXPECT_FALSE(bad.value("ok", true));
  EXPECT_EQ(m.history().revision(), revision);
  EXPECT_TRUE(ok("list_objects", {{"effects", true}})["effects"].contains("none"));
  const json failed = run("move", {{"ids", {"no-such-thing"}}, {"vector", {0, 0, 10}}, {"effects", true}});
  EXPECT_FALSE(failed.value("ok", true));
  EXPECT_FALSE(failed.contains("effects"));
  EXPECT_EQ(m.history().revision(), revision);
  // off is off
  EXPECT_FALSE(ok("move", {{"ids", {walls[0]}}, {"vector", {0, 0, 10}}, {"effects", false}}).contains("effects"));
}

TEST_F(Effects1, StagesAndTheDrawingSetWhenAsked) {
  house();
  const json stages = ok("move", {{"ids", {walls[0]}}, {"vector", {0, -100, 0}}, {"effects", "stages"}})["effects"];
  EXPECT_EQ(stages["level"], "stages");
  EXPECT_EQ(stages["not_looked_at"].size(), 1u) << stages["not_looked_at"].dump();
  const json all = ok("move", {{"ids", {walls[0]}}, {"vector", {0, 100, 0}}, {"effects", "all"}})["effects"];
  EXPECT_EQ(all["not_looked_at"].size(), 0u) << all["not_looked_at"].dump();
}

TEST_F(Effects1, EveryCommandThatChangesTheModelTakesIt) {
  int takes = 0;
  for (const json& c : json::parse(api.schemaJson())) {
    const bool has = c["input_schema"].value("properties", json::object()).contains("effects");
    EXPECT_EQ(has, c["effect"] == "model_write") << c["name"];
    takes += has;
  }
  EXPECT_GT(takes, 100);
}
