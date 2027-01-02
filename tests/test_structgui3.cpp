// Lane structgui3 (docs/lanes/structurecalc.md): the 許容応力度計算 as one road: what to give next in one list, one section tried, what an edit changed, and the
// proposals for what only this calculation finds over. All of it by the AI's commands alone.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>

#include "LinkHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/MemberResults.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralSteps.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct Way {
  doc::Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& c, json a = json::object()) {
    const json r = json::parse(api.execute(json{{"command", c}, {"args", a}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << c << ": " << r.dump().substr(0, 500);
    return r.value("result", json::object());
  }
  test::LinkCall call() {
    return [this](const std::string& c, json a) { return ok(c, a); };
  }
};
json stepIn(const json& all, const std::string& id) {
  for (const auto& s : all.at("steps"))
    if (s.at("id") == id) return s;
  return {};
}
doc::MemberState state(const char* key, const char* status, std::optional<double> ratio, const char* section = "105×105") {
  doc::MemberState s;
  s.key = key, s.group = "column", s.id = key, s.status = status, s.ratio = ratio, s.section = section;
  return s;
}
}  // namespace

TEST(StructGui3, TheSameThingAskedByFiveChaptersIsOneStep) {
  EXPECT_EQ(doc::structuralStepOf("木造架構 1 1FL：天井の重さ：天井に当たる令第84条の行か、値と出典が入っていません", "seismic"), "loads");
  EXPECT_EQ(doc::structuralStepOf("天井の重さ：天井に当たる令第84条の行が決まっていません", "posts"), "loads");
  EXPECT_EQ(doc::structuralStepOf("木造架構 1 2FL：小屋組の横架材 2.087 ㎥ の重さ：令第84条の表に行が無く、値（N/㎥）と出典が入っていません", "seismic"), "other_loads");
  EXPECT_EQ(doc::structuralStepOf("木造架構 1 1FL の上 X方向（地震時）：耐力壁線の負担せん断力 kN（木造架構 1 1FL Y1）", "diaphragm"), "follows");
  EXPECT_EQ(doc::structuralStepOf("壁「s18」の端（X 5005・Y 7280）に柱がありません（いちばん近い柱まで 455 mm）。壁の座標を柱の芯に合わせるか、柱を立てます", "joints"), "model");
  EXPECT_EQ(doc::structuralStepOf("引張りと面外の風の曲げが同時に働く時の検定（柱の材の引張りの基準強度 Ft が要ります。まだ計算していません）", "posts"), "beyond");
  EXPECT_EQ(doc::structuralStepOf("M12 アンカーボルトの定着長さが未入力です", "sill"), "anchors");
  EXPECT_EQ(doc::structuralStepOf("聞いた事の無い物", "nobody"), "others");  // never dropped
}

// Lane structfig1: what the open building, the wind's lift and the snow's short term ask for.
TEST(StructGui3, TheTextsOfTheWindAndTheSnowHaveTheirStep) {
  EXPECT_EQ(doc::structuralStepOf("開放型の建物のピーク内圧係数（告示第1458号 第2項 表六。本文を読めていないので、開放型の屋根ふき材は未評価）", "eaves"), "beyond");
  EXPECT_EQ(doc::structuralStepOf("屋根の風の吹上げ（地表面粗度区分）", "joints"), "roughness");
  EXPECT_EQ(doc::structuralStepOf("屋根の風の吹上げ（風圧力の計算）", "joints"), "follows");
  EXPECT_EQ(doc::structuralStepOf("階の風の検定比（暴風時の引抜き）", "joints"), "follows");
  EXPECT_EQ(doc::structuralStepOf("積雪時の短期（G＋P＋S）の接地圧に使う積雪荷重：垂直積雪量 d", "pressure"), "snow");
  EXPECT_EQ(doc::structuralStepOf("黒皮ボルトは、せん断の許容応力度が令第90条 表一で「―」（値なし）です", "sill"), "anchors");
}

// Lane structux1: a part the model has not got yet has its own step (it opened the window of the chapter that asked), and what no input settles is not one.
TEST(StructGui3, ThePartsAreAskedForBeforeTheValues) {
  EXPECT_EQ(doc::structuralStepOf("壁量の計算の入力がありません（N値は耐力壁の倍率と配置から求めます）", "joints"), "bearing_walls");
  EXPECT_EQ(doc::structuralStepOf("壁量計算に階と耐力壁の指定がありません（建築 › 木造の壁量 で入れます）", "wall_lines"), "bearing_walls");
  EXPECT_EQ(doc::structuralStepOf("架構 1 1FL の上 X方向：架構 1 1FL の X方向の耐力壁線が 2 本以上要ります（壁量計算の耐力壁か、耐力壁線の入力）", "diaphragm"), "bearing_walls");
  EXPECT_EQ(doc::structuralStepOf("基礎の立上りがモデルにありません（コーン状破壊の投影面積を出せません）", "sill"), "foundation_shape");
  EXPECT_EQ(doc::structuralStepOf("基礎のコンクリートの設計基準強度 Fc が未入力です", "sill"), "foundation");
  EXPECT_EQ(doc::structuralStepOf("「階の検定比」の入力が、前の章の計算より危ない側に違います（計算 0.80、入力 0.70）。どちらかにそろえます", "joints"), "differs");
  EXPECT_EQ(doc::structuralStepOf("屋根 1：垂木 6 本は、受ける材が 2 つ読めないので数えていません（配付け・谷ぎわなど）", "eaves"), "beyond");
  EXPECT_EQ(doc::structuralStepOf("桁（Y 10010）：上の屋根面と隣の受け材を読めないので、吹上げの検定に入っていません", "eaves"), "beyond");
  EXPECT_EQ(doc::structuralStepOf("コーン状破壊の長期の耐力（法令の本文に式も値も無く、入力の係数は短期の式の物です）", "sill"), "beyond");
  EXPECT_EQ(doc::structuralStepOf("耐風梁（X 0）に掛かる風の力が無いので、それを横に支える梁に入る軸力がありません", "members"), "follows");
  EXPECT_EQ(doc::structuralStepOf("コーン状破壊の式の係数が未入力です（法令の本文に無い値。出典つきで入れます）", "sill"), "anchors");  // (as it was)
}

TEST(StructGui3, TheRoadGoesOnWithEveryInput) {
  Way w;
  test::linkHouse(w.m, w.call(), true);
  const auto stamp = w.m.document().modelStamp();
  json now = w.ok("structural_steps");
  EXPECT_EQ(w.m.document().modelStamp(), stamp);  // read only
  EXPECT_EQ(now.at("status"), "not_evaluated");
  EXPECT_EQ(now.at("next"), "site");  // the address first
  const int first = now.at("todo");
  EXPECT_GT(first, 5);
  EXPECT_LT(first, 24);  // (the four lists asked for well over a hundred things)
  EXPECT_EQ(stepIn(now, "loads").at("waiting").size(), 4u);  // every group
  EXPECT_EQ(stepIn(now, "follows").at("state"), "todo");
  // Every need of every group is in one step, and only one.
  std::size_t needs = 0, asks = 0;
  std::set<std::string> texts;
  for (const auto& g : doc::memberResultGroups())
    for (const auto& n : doc::memberResults(w.m.document(), g.id).needs) texts.insert(n.text);
  needs = texts.size();
  for (const auto& s : now.at("steps")) {
    asks += s.at("asks").size();
    if (s.at("kind") == "input" && s.at("state") == "todo") EXPECT_FALSE(s.at("commands").empty()) << s.at("id");  // the AI knows what takes it
    if (s.at("state") == "done") EXPECT_LT(s.at("number"), stepIn(now, "site").at("number")) << s.at("id");       // nothing is called done with a step before it open
  }
  EXPECT_EQ(asks, needs);

  test::linkLoads(w.call());
  now = w.ok("structural_steps");
  EXPECT_LT(now.at("todo").get<int>(), first);
  for (const char* id : {"site", "snow", "roughness", "soil", "loads", "other_loads"}) EXPECT_EQ(stepIn(now, id).at("state"), "done") << id;
  EXPECT_EQ(now.at("next"), "beam_timber");
  EXPECT_NE(now.at("status"), "within");

  test::linkEverything(w.call());
  now = w.ok("structural_steps", {{"brief", true}});
  EXPECT_EQ(now.at("todo"), 0) << now.dump(1);
  EXPECT_TRUE(now.at("next").is_null());
  EXPECT_EQ(now.at("status"), "within");
  for (const auto& s : now.at("steps")) EXPECT_FALSE(s.contains("asks"));
}

TEST(StructGui3, WhatChangedIsToldByTheMember) {
  const auto changes = doc::memberChanges({state("a", "over", 1.4), state("b", "within", 0.5), state("c", "within", 0.5), state("d", "over", 1.2), state("e", "within", 0.9), state("f", "within", 0.3), state("g", "within", 0.301)},
                                          {state("a", "within", 0.9), state("b", "within", 0.6), state("c", "over", 1.1), state("d", "not_evaluated", 0.7), state("f", "within", 0.3, "120×120"), state("g", "within", 0.302), state("h", "within", 0.2)});
  std::string kinds;
  for (const auto& c : changes) kinds += c.any().key + ":" + c.kind + " ";
  EXPECT_EQ(kinds, "c:broken d:opened a:mended b:worse f:section h:new e:gone ");  // (over and now not known is not mended; g reads the same)
  const json all = json::parse(doc::memberChangesJson(changes, 2));
  EXPECT_EQ(all.at("changed"), 7);
  EXPECT_EQ(all.at("members").size(), 2u);
  EXPECT_EQ(all.at("not_listed"), 5);
}

// The walls of the 1st storey are over by 1.06 in the wind, though the 壁量 is enough: nothing was proposed before.
TEST(StructGui3, AWallOverByThisCalculationAloneGetsOneMoreWall) {
  Way w;
  test::linkHouse(w.m, w.call());
  test::linkLoads(w.call());
  const json over = w.ok("member_results", {{"group", "wall"}, {"status", "over"}, {"brief", true}});
  ASSERT_FALSE(over.at("members").empty());
  const std::string id = over.at("members").at(0).at("id");
  const json fixes = w.ok("propose_structure_fixes", {{"member", id}, {"group", "wall"}});
  ASSERT_FALSE(fixes.at("proposals").empty()) << fixes.dump(1);
  const json p = fixes.at("proposals").at(0);
  EXPECT_EQ(p.at("kind"), "bearing_wall");
  EXPECT_LT(p.at("effect").at("ratio_after").get<double>(), 1.0);
  EXPECT_NE(p.at("effect").at("status_after"), "over");
  EXPECT_GT(p.at("effect").at("changes").at("changed").get<int>(), 0);
  const json put = w.ok("apply_structure_fixes", {{"ids", {p.at("id")}}});
  EXPECT_EQ(put.at("effects").at(0).at("effect"), p.at("effect"));
  EXPECT_LT(w.ok("member_results", {{"group", "wall"}, {"status", "over"}, {"brief", true}}).at("members").size(), over.at("members").size());
  w.ok("undo");
  EXPECT_EQ(w.ok("member_results", {{"group", "wall"}, {"status", "over"}, {"brief", true}}).at("members").size(), over.at("members").size());
}

TEST(StructGui3, AJointOverByThisCalculationAloneIsRaised_AndASectionIsTried) {
  Way w;
  test::linkHouse(w.m, w.call(), true);
  test::linkLoads(w.call());
  test::linkEverything(w.call());
  // the 金物 (ち) of every end turns out weaker than its mark says: the N値 is still enough
  w.ok("set_column_joint_check", {{"capacity", {{"(ち)", {{"ta_kn", 1.0}, {"source", test::kLinkSource}}}}}});
  const json over = w.ok("member_results", {{"group", "column"}, {"status", "over"}});
  ASSERT_FALSE(over.at("members").empty());
  const std::string id = over.at("members").at(0).at("id");
  const json fixes = w.ok("propose_structure_fixes", {{"member", id}, {"group", "column"}});
  ASSERT_FALSE(fixes.at("proposals").empty()) << fixes.dump(1);
  EXPECT_EQ(fixes.at("proposals").at(0).at("kind"), "joint");
  EXPECT_NE(fixes.at("proposals").at(0).at("title").get<std::string>().find("(ち) → "), std::string::npos);
  EXPECT_LE(fixes.at("proposals").at(0).at("effect").at("ratio_after").get<double>(), 1.0);

  // a section the person chose: tried though the member is not over, and nothing is changed
  const json beams = w.ok("member_results", {{"group", "beam"}, {"brief", true}});
  json beam;
  for (const auto& b : beams.at("members"))
    if (b.at("section") == "120×240" || beam.is_null()) beam = b;
  const auto stamp = w.m.document().modelStamp();
  const json tried = w.ok("propose_structure_fixes", {{"member", beam.at("id")}, {"group", "beam"}, {"section", "TIMBER-120x300"}});
  EXPECT_EQ(w.m.document().modelStamp(), stamp);
  ASSERT_EQ(tried.at("proposals").size(), 1u) << tried.dump(1);
  const json e = tried.at("proposals").at(0).at("effect");
  EXPECT_NE(e.at("ratio_after"), e.at("ratio_before"));
  EXPECT_GT(e.at("changes").at("changed").get<int>(), 0);
  const json bad = json::parse(w.api.execute(json{{"command", "propose_structure_fixes"}, {"args", {{"member", beam.at("id")}, {"section", "TIMBER-1x1"}}}}.dump()));
  EXPECT_FALSE(bad.at("ok"));
}
