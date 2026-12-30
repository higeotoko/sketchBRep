// docs/lanes/fence.md: the site's fences (塀): kept, compared with 令第62条の8 / 令第61条, drawn on the site plan and in
// the 仕様表, read back by the AI.
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFence.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
// A 15 m x 12 m site, the road on the south edge.
struct Site {
  doc::Modeler m;
  api::CommandApi api{m};
  Site() {
    const auto made = m.createPolygon({gp_Pnt(0, 0, 0), gp_Pnt(15000, 0, 0), gp_Pnt(15000, 12000, 0), gp_Pnt(0, 12000, 0)}, "敷地");
    EXPECT_TRUE(made);
    EXPECT_TRUE(m.setSiteBoundary(doc::SiteBoundary{*made, "架空の地積測量図"}));
  }
  json set(const json& args) {
    return json::parse(api.execute(json{{"command", "set_site_fences"}, {"args", args}}.dump()));
  }
  // One new fence along the north edge with the given properties.
  json fence(json f) {
    f["points"] = json::array({json::array({0, 12000}), json::array({15000, 12000})});
    if (!f.contains("status")) f["status"] = "new";
    return f;
  }
  std::vector<doc::PermitCheck> stage(int n) const { return doc::permitChecks(m.document(), n); }
};

const doc::PermitCheck* row(const std::vector<doc::PermitCheck>& rows, const std::string& item) {
  const auto it = std::find_if(rows.begin(), rows.end(), [&](const auto& r) { return r.item == item; });
  return it == rows.end() ? nullptr : &*it;
}

bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

// Whether a fence's row makes the site plan a study (配置図（検討用）).
bool fenceBlocks(const doc::Document& document) {
  const auto t = doc::sitePlanTitle(document);
  return std::any_of(t.blocking.begin(), t.blocking.end(), [](const auto& b) { return has(b, "塀"); });
}

bool hasMark(const draw::View& view, const std::string& text) {
  return std::any_of(view.bracingMarks.begin(), view.bracingMarks.end(), [&](const auto& m) { return has(m.text, text); });
}

// The 熊本県 作成例 0-3's new block fence: 補強CB H1,200, t150, D10 @800, 控え壁なし, A 種, かぎ掛け.
json kumamotoFence() {
  return {{"structure", "reinforced_cb"}, {"wall_height_mm", 1200}, {"thickness_mm", 150}, {"no_buttress", true},
          {"bar_diameter_mm", 10},        {"bar_spacing_mm", 800},  {"edge_bars", true},     {"bar_anchor", "hook"},
          {"block_class", "A"}};
}
}  // namespace

TEST(SiteFence, InputIsChecked) {
  EXPECT_EQ(*doc::normalizeSiteFences("{}"), "{}");
  EXPECT_FALSE(doc::normalizeSiteFences(R"({"fences": [{"points": [[0, 0]], "structure": "fence"}]})"));
  EXPECT_FALSE(doc::normalizeSiteFences(R"({"fences": [{"points": [[0, 0], [1000, 0]], "structure": "wood"}]})"));
  EXPECT_FALSE(doc::normalizeSiteFences(R"({"fences": [{"points": [[0, 0], [1000, 0]], "structure": "fence", "status": "old"}]})"));
  // a fence alone takes its own height; a block fence with a fence on it is cb_fence
  EXPECT_FALSE(doc::normalizeSiteFences(R"({"fences": [{"points": [[0, 0], [1000, 0]], "structure": "fence", "wall_height_mm": 400}]})"));
  EXPECT_FALSE(doc::normalizeSiteFences(R"({"fences": [{"points": [[0, 0], [1000, 0]], "structure": "reinforced_cb", "fence_height_mm": 800}]})"));
  EXPECT_FALSE(doc::normalizeSiteFences(R"({"fences": [{"points": [[0, 0], [1000, 0]], "structure": "masonry", "calculated": true}]})"));
  EXPECT_FALSE(doc::normalizeSiteFences(R"({"fences": [{"points": [[0, 0], [1000, 0]], "structure": "reinforced_cb", "wall_height_mm": -1}]})"));
  EXPECT_FALSE(doc::normalizeSiteFences(R"({"fences": [{"points": [[0, 0], [1000, 0]], "structure": "fence"}], "none": true})"));
  const auto kept = doc::normalizeSiteFences(
      R"({"fences": [{"points": [[0, 0], [1000, 0]], "structure": "reinforced_cb", "wall_height_mm": 1200, "thickness_mm": 0}]})");
  ASSERT_TRUE(kept);
  const auto j = json::parse(*kept);
  EXPECT_EQ(j["fences"][0]["status"], "new");          // new unless said
  EXPECT_FALSE(j["fences"][0].contains("thickness_mm"));  // 0: not given
}

TEST(SiteFence, NothingGivenDoesNotHoldUpTheSitePlan) {
  Site s;
  const auto rows = s.stage(1);
  const auto* fence = row(rows, "塀");
  ASSERT_TRUE(fence);
  EXPECT_EQ(fence->state, "入力なし");
  EXPECT_FALSE(fence->attention);
  EXPECT_FALSE(fenceBlocks(s.m.document()));
  ASSERT_TRUE(row(s.stage(11), "塀（配置図・仕様表）"));
  EXPECT_EQ(row(s.stage(11), "塀（配置図・仕様表）")->state, "入力なし");
  for (const auto& r : doc::specificationTable(s.m.document()).rows) EXPECT_FALSE(has(r[0], "塀"));
  ASSERT_TRUE(s.set({{"none", true}}).value("ok", false));
  EXPECT_EQ(row(s.stage(1), "塀")->state, "なし");
}

TEST(SiteFence, KumamotoNewBlockFenceIsWithinTheValues) {
  Site s;
  const auto kept = s.set({{"fences", json::array({s.fence(kumamotoFence())})}});
  ASSERT_TRUE(kept.value("ok", false)) << kept.dump();
  ASSERT_TRUE(kept["result"].contains("fences")) << kept.dump();
  const auto rows = s.stage(1);
  const auto* f = row(rows, "塀 1");
  ASSERT_TRUE(f);
  EXPECT_EQ(f->state, "令の値内") << f->details;
  EXPECT_FALSE(f->attention);
  EXPECT_FALSE(has(f->details, "適合")) << f->details;  // the values are compared, 適合 is not said
  EXPECT_TRUE(has(f->details, "五 控壁：高さ 1.2 m 以下のため除く")) << f->details;
  EXPECT_TRUE(has(f->details, "七 基礎の丈・根入れ：高さ 1.2 m 以下のため除く"));
  EXPECT_TRUE(has(f->details, "低い側の地盤から"));
  EXPECT_TRUE(has(f->details, "2026-12-05"));
  // The 仕様表 (熊本 0-3 の形), even without a frame or foundation.
  const auto table = doc::specificationTable(s.m.document());
  const auto cell = [&](const std::string& item) {
    for (const auto& r : table.rows)
      if (r.size() >= 3 && has(r[0], "令第62条の8") && r[1] == item) return r[2];
    return std::string("(なし)");
  };
  EXPECT_EQ(cell("控壁"), "控え壁なし（高さ 1.2 m 以下：第5号を除く）");
  EXPECT_EQ(cell("材料の種別"), "建築用コンクリートブロック A 種");
  EXPECT_EQ(cell("壁の厚さ"), "150");
  EXPECT_TRUE(has(cell("補強筋"), "縦横に 800 間隔に 径 10"));
  EXPECT_EQ(cell("補強筋端部"), "端部はかぎ状に折り曲げ、交差する鉄筋にかぎ掛け");
  EXPECT_TRUE(std::any_of(table.notes.begin(), table.notes.end(), [](const auto& n) { return has(n, "令第62条の8"); }));
  // The site plan: the line, its words and the legend.
  const auto plan = draw::makeView(s.m.document(), draw::sitePlanView());
  ASSERT_TRUE(plan);
  EXPECT_TRUE(hasMark(*plan, "塀（新設・補強CB造 H=1,200 t=150）"));
  EXPECT_TRUE(std::any_of(plan->items.begin(), plan->items.end(), [](const auto& i) { return has(i.legend, "ブロック等の塀（二重線は壁の厚さ）"); }))
      << "lane marks1: a row of the legend, not a note";
  EXPECT_EQ(row(s.stage(11), "塀（配置図・仕様表）")->state, "入力済み");
  // read back by the AI
  const auto info = json::parse(s.api.execute(R"({"command": "site_info", "args": {}})"));
  EXPECT_EQ(info["result"]["fences"]["fences"][0]["wall_height_mm"], 1200) << info.dump();
}

TEST(SiteFence, TallBlockFenceNeedsButtressesAndFooting) {
  Site s;
  json f = kumamotoFence();
  f["wall_height_mm"] = 1600;
  f.erase("no_buttress");
  ASSERT_TRUE(s.set({{"fences", json::array({s.fence(f)})}}).value("ok", false));
  auto rows = s.stage(1);
  EXPECT_EQ(row(rows, "塀 1")->state, "入力不足") << row(rows, "塀 1")->details;
  EXPECT_TRUE(has(row(rows, "塀 1")->details, "基礎の丈：未入力"));
  EXPECT_TRUE(fenceBlocks(s.m.document()));  // the site plan is a study until settled
  f["buttress_spacing_mm"] = 3400;
  f["buttress_projection_mm"] = 320;  // 1,600 / 5
  f["footing_depth_mm"] = 350;
  f["embedment_mm"] = 300;
  ASSERT_TRUE(s.set({{"fences", json::array({s.fence(f)})}}).value("ok", false));
  EXPECT_EQ(row(s.stage(1), "塀 1")->state, "令の値内") << row(s.stage(1), "塀 1")->details;
  for (const auto& [key, value] : std::vector<std::pair<std::string, double>>{
           {"buttress_projection_mm", 300}, {"buttress_spacing_mm", 3500}, {"footing_depth_mm", 340},
           {"embedment_mm", 290}, {"bar_spacing_mm", 900}, {"bar_diameter_mm", 8}}) {
    json g = f;
    g[key] = value;
    ASSERT_TRUE(s.set({{"fences", json::array({s.fence(g)})}}).value("ok", false));
    EXPECT_EQ(row(s.stage(1), "塀 1")->state, "規定外") << key;
  }
  json none = f;
  none.erase("buttress_spacing_mm");
  none.erase("buttress_projection_mm");
  none["no_buttress"] = true;
  ASSERT_TRUE(s.set({{"fences", json::array({s.fence(none)})}}).value("ok", false));
  EXPECT_EQ(row(s.stage(1), "塀 1")->state, "規定外");
  EXPECT_EQ(row(s.stage(11), "塀（配置図・仕様表）")->state, "要確認");
}

TEST(SiteFence, BlockFenceHeightAndThickness) {
  Site s;
  const auto stateOf = [&](double h, double t) {
    json f = kumamotoFence();
    f["wall_height_mm"] = h;
    f["thickness_mm"] = t;
    f.erase("no_buttress");
    f["buttress_spacing_mm"] = 3400;
    f["buttress_projection_mm"] = 500;
    f["footing_depth_mm"] = 350;
    f["embedment_mm"] = 300;
    EXPECT_TRUE(s.set({{"fences", json::array({s.fence(f)})}}).value("ok", false));
    return row(s.stage(1), "塀 1")->state;
  };
  EXPECT_EQ(stateOf(2000, 100), "令の値内");  // 高さ 2 m 以下は 10 cm
  EXPECT_EQ(stateOf(2100, 100), "規定外");    // over 2 m: 15 cm
  EXPECT_EQ(stateOf(2200, 150), "令の値内");
  EXPECT_EQ(stateOf(2300, 150), "規定外");    // 一 2.2 m 以下
}

TEST(SiteFence, MasonryFence) {
  Site s;
  const auto stateOf = [&](json f) {
    f["structure"] = "masonry";
    EXPECT_TRUE(s.set({{"fences", json::array({s.fence(f)})}}).value("ok", false));
    return row(s.stage(1), "塀 1")->state;
  };
  // t 150 ≥ 1.5 × 1,000 / 10: no buttress needed
  EXPECT_EQ(stateOf({{"wall_height_mm", 1000}, {"thickness_mm", 150}, {"embedment_mm", 200}}), "令の値内");
  EXPECT_EQ(stateOf({{"wall_height_mm", 1300}, {"thickness_mm", 150}, {"embedment_mm", 200}}), "規定外");  // 一 1.2 m
  EXPECT_EQ(stateOf({{"wall_height_mm", 1000}, {"thickness_mm", 90}, {"embedment_mm", 200}}), "規定外");   // 二 1/10
  EXPECT_EQ(stateOf({{"wall_height_mm", 1000}, {"thickness_mm", 150}, {"embedment_mm", 150}}), "規定外");  // 四 20 cm
  // t 100: buttresses @ ≤ 4 m, projecting ≥ 1.5 t
  EXPECT_EQ(stateOf({{"wall_height_mm", 1000}, {"thickness_mm", 100}, {"embedment_mm", 200}, {"no_buttress", true}}), "規定外");
  EXPECT_EQ(stateOf({{"wall_height_mm", 1000}, {"thickness_mm", 100}, {"embedment_mm", 200},
                     {"buttress_spacing_mm", 4000}, {"buttress_projection_mm", 150}}),
            "令の値内");
  EXPECT_EQ(stateOf({{"wall_height_mm", 1000}, {"thickness_mm", 100}, {"embedment_mm", 200},
                     {"buttress_spacing_mm", 4000}, {"buttress_projection_mm", 140}}),
            "規定外");
}

TEST(SiteFence, ExistingRemovedAndFenceAloneAreNotCompared) {
  Site s;
  // example H (熊本の配置図): the existing 2-course block wall stays with a new 1,500 fence on it; the 8-course wall goes.
  const json fences = json::array(
      {{{"points", json::array({json::array({0, 0}), json::array({0, 12000})})}, {"structure", "cb_fence"}, {"status", "new"},
        {"base_existing", true}, {"wall_height_mm", 400}, {"fence_height_mm", 1500}, {"name", "西"}},
       {{"points", json::array({json::array({0, 12000}), json::array({15000, 12000})})}, {"structure", "reinforced_cb"},
        {"status", "remove"}, {"wall_height_mm", 1600}, {"name", "北"}},
       {{"points", json::array({json::array({15000, 12000}), json::array({15000, 0})})}, {"structure", "fence"},
        {"status", "new"}, {"fence_height_mm", 1200}, {"name", "東"}},
       {{"points", json::array({json::array({15000, 0}), json::array({8000, 0})})}, {"structure", "reinforced_cb"},
        {"status", "existing"}, {"wall_height_mm", 600}, {"name", "南"}}});
  ASSERT_TRUE(s.set({{"fences", fences}, {"source", "架空の現況測量図"}}).value("ok", false));
  const auto rows = s.stage(1);
  EXPECT_EQ(row(rows, "塀 西")->state, "既存");
  EXPECT_TRUE(has(row(rows, "塀 西")->details, "既存CB＋新設フェンス・補強CB造＋フェンス"));
  EXPECT_EQ(row(rows, "塀 北")->state, "撤去");
  EXPECT_EQ(row(rows, "塀 東")->state, "対象外");
  EXPECT_EQ(row(rows, "塀 南")->state, "既存");
  EXPECT_TRUE(has(row(rows, "塀 南")->details, "既存の塀は令の値と照らしていません"));
  EXPECT_FALSE(fenceBlocks(s.m.document()));
  const auto plan = draw::makeView(s.m.document(), draw::sitePlanView());
  ASSERT_TRUE(plan);
  EXPECT_TRUE(hasMark(*plan, "西 塀（既存CB＋新設フェンス・CB H=400＋フェンス H=1,500）"));
  EXPECT_TRUE(hasMark(*plan, "北 塀（撤去・補強CB造 H=1,600）"));
  EXPECT_TRUE(std::any_of(plan->calculationNotes.begin(), plan->calculationNotes.end(),
                          [](const auto& n) { return has(n, "破線と× 撤去"); }));
  const auto stage11 = s.stage(11);
  const auto set = row(stage11, "塀（配置図・仕様表）");
  EXPECT_EQ(set->state, "入力済み");
  EXPECT_TRUE(has(set->details, "新設 2・既存 1・撤去 1"));
}

TEST(SiteFence, FenceOnRetainingWallAndOnBlocksAreToBeAsked) {
  Site s;
  ASSERT_TRUE(s.m.setSiteDrainage(R"({"retaining_walls": [{"points": [[0, 12000], [15000, 12000]], "height_mm": 1000}],
                                      "source": "架空の現況測量図"})"));
  json f = kumamotoFence();
  ASSERT_TRUE(s.set({{"fences", json::array({s.fence(f)})}}).value("ok", false));
  // along the retaining wall but not marked: asked to mark it
  auto rows = s.stage(1);
  auto ask = row(rows, "擁壁の上の塀");
  ASSERT_TRUE(ask);
  EXPECT_TRUE(has(ask->details, "擁壁の上の塀：高さの取り方は確認検査機関に確かめる"));
  EXPECT_TRUE(has(ask->details, "擁壁の線に沿っています"));
  f["on_retaining_wall"] = true;
  ASSERT_TRUE(s.set({{"fences", json::array({s.fence(f)})}}).value("ok", false));
  rows = s.stage(1);
  ask = row(rows, "擁壁の上の塀");
  ASSERT_TRUE(ask);
  EXPECT_TRUE(has(ask->details, "擁壁の天端から測った高さで照らしました"));
  EXPECT_TRUE(has(row(s.stage(1), "塀 1")->details, "擁壁の天端から"));
  // a new block fence with a fence on it
  f["structure"] = "cb_fence";
  f["fence_height_mm"] = 600;
  ASSERT_TRUE(s.set({{"fences", json::array({s.fence(f)})}}).value("ok", false));
  ASSERT_TRUE(row(s.stage(1), "CB の上のフェンス"));
  EXPECT_EQ(row(s.stage(1), "塀 1")->state, "令の値内");  // the block part (1,200) as compared
  EXPECT_TRUE(has(row(s.stage(1), "塀 1")->details, "全体 1,800 mm"));
}

TEST(SiteFence, KeptSavedAndUndone) {
  Site s;
  ASSERT_TRUE(s.set({{"fences", json::array({s.fence(kumamotoFence())})}}).value("ok", false));
  const std::string path = ::testing::TempDir() + "site-fence.sbr";
  ASSERT_TRUE(s.m.save(path));
  doc::Modeler loaded;
  ASSERT_TRUE(loaded.load(path));
  EXPECT_EQ(loaded.document().settings().siteFences, s.m.document().settings().siteFences);
  ASSERT_TRUE(s.m.undo());
  EXPECT_EQ(s.m.document().settings().siteFences, "{}");
  ASSERT_TRUE(s.m.redo());
  EXPECT_NE(s.m.document().settings().siteFences, "{}");
  // a bad input changes nothing
  const auto bad = s.set({{"fences", json::array({{{"points", json::array({json::array({0, 0})})}, {"structure", "fence"}}})}});
  EXPECT_FALSE(bad.value("ok", true)) << bad.dump();
  EXPECT_NE(s.m.document().settings().siteFences, "{}");
}
