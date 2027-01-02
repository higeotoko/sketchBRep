// docs/lanes/sitedraw.md (例題H の抜け 1・2・3・11・13・20): the 計画概要's zoning rows, 法54条 (外壁の後退距離) with its
// line on the site plan, the site plan's sides / distances / eaves / highest part, 横浜市's 法22条区域 and 不燃化推進地域,
// the fences on the elevations; the same for the AI (wall_setback, set_project_outline).
#include <gtest/gtest.h>

#include <algorithm>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/RegionOrdinances.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/Zoning.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
// 熊本の作成例の形：11.000 × 14.900 の敷地（北が 2項道路 4.0 m）、建物 7,280 角を西・東 1,860、南 2,500 に。
struct SiteDraw : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  void site() {
    const json outline = ok("create_polygon", {{"points", {{-1860, -2500, 0}, {9140, -2500, 0}, {9140, 12400, 0}, {-1860, 12400, 0}}}});
    ok("set_site_boundary", {{"outline", outline.at("id")}, {"source", "架空の測量図"}});
    ok("set_site_road", {{"start", {9140, 12400, 0}}, {"end", {-1860, 12400, 0}}, {"width_m", 4.0}, {"kind", "法42条2項道路"},
                         {"source", "架空の道路"}});
  }
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 7280}, {7280, 7280}, {7280, 0}, {0, 0}})},
                       {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
  }
  doc::PermitCheck row(const std::vector<doc::PermitCheck>& rows, const std::string& item) {
    for (const auto& c : rows)
      if (c.item == item) return c;
    ADD_FAILURE() << "no row " << item;
    return {};
  }
  std::string outlineCell(const std::string& label) {
    const draw::Table t = doc::scheduleTable(m.document(), 10);
    for (const auto& r : t.rows)
      if (!r.empty() && r[0] == label) return r[1];
    return "(no row)";
  }
};
}  // namespace

TEST_F(SiteDraw, WallSetbackIsComparedOnlyWhereTheCityPlanSetsIt) {
  site();
  house();
  // No zone: not known whether 法54条 applies (not a pass).
  EXPECT_EQ(doc::wallSetbackCheck(m.document()).state, "未評価");
  ok("set_site_height_conditions", {{"zone", "mid_high_1"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  EXPECT_EQ(row(doc::permitElevationChecks(m.document()), "外壁の後退距離（法54条）").state, "対象外");
  ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  auto r = row(doc::permitElevationChecks(m.document()), "外壁の後退距離（法54条）");
  EXPECT_EQ(r.state, "未入力") << r.details;  // never guessed from the zone
  EXPECT_TRUE(r.attention);
  ok("set_project_outline", {{"items", {{"wall_setback", "none"}}}});
  EXPECT_EQ(doc::wallSetbackCheck(m.document()).state, "対象外");
  ok("set_project_outline", {{"items", {{"wall_setback", "1.0"}}}});
  auto s = doc::wallSetbackCheck(m.document());
  EXPECT_EQ(s.state, "参考値内") << s.summary;
  ASSERT_TRUE(s.closest);
  // The face of the west / east walls: 1,860 less half the wall's thickness.
  EXPECT_LT(s.closest->distanceMm, 1860.0);
  EXPECT_GT(s.closest->distanceMm, 1700.0);
  EXPECT_EQ(s.limitLine.size(), 4u);
  // A wall 2 m long 640 from the east boundary: under the limit, its centre line 3 m or less (令135条の22 第一号).
  ok("create_wall", {{"points", json::array({{8500, 0}, {8500, 2000}})}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
  s = doc::wallSetbackCheck(m.document());
  EXPECT_EQ(s.state, "要確認") << s.summary;
  EXPECT_GT(s.underLengthMm, 1500.0);
  EXPECT_LE(s.underLengthMm, 3000.0);
  // Longer than 3 m: 規定外.
  ok("create_wall", {{"points", json::array({{8500, 2000}, {8500, 5000}})}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
  s = doc::wallSetbackCheck(m.document());
  EXPECT_EQ(s.state, "規定外") << s.summary;
  // The AI reads the same.
  const json j = ok("wall_setback");
  EXPECT_EQ(j.at("state"), "規定外");
  EXPECT_EQ(j.at("limit_mm").get<double>(), 1000.0);
  EXPECT_EQ(j.at("limit_line").size(), 4u);
  EXPECT_FALSE(j.at("under").empty());
}

TEST_F(SiteDraw, TheOutlineHasTheZoningRowsOfTheKumamotoExample) {
  site();
  house();
  EXPECT_EQ(outlineCell("用途地域・高度地区・風致"), "未入力／未入力／未入力");
  ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  ok("set_project_outline", {{"items", {{"designated_coverage", "50"}, {"designated_far", "100"}, {"height_limit", "10"},
                                        {"wall_setback", "1.0"}, {"scenic_district", "指定なし"}, {"supply_gas", "都市ガス13A"}}}});
  EXPECT_EQ(outlineCell("用途地域・高度地区・風致"), "第一種低層住居専用地域／指定なし／指定なし");
  // Lane draftfix (A-6): the plan's ratio and the designated one (計画／指定), a row each.
  EXPECT_NE(outlineCell("建蔽率／容積率（計画と指定）").find(" 50 %／"), std::string::npos) << outlineCell("建蔽率／容積率（計画と指定）");
  EXPECT_NE(outlineCell("建蔽率／容積率（計画と指定）").find(" 100 %"), std::string::npos);
  EXPECT_EQ(outlineCell("高さの限度・外壁後退・日影").rfind("10 m／1.0 m／", 0), 0u);
  {
    const draw::Table t = doc::scheduleTable(m.document(), 10);
    EXPECT_TRUE(std::any_of(t.notes.begin(), t.notes.end(), [](const auto& n) { return n.find("ガス：都市ガス13A") != std::string::npos; }));
  }
  // The legal heights from the ground (as 日影規制 measures them).
  EXPECT_NE(outlineCell("最高の高さ・軒の高さ"), "(no row)");
  {
    // The 計画概要 stays on one sheet with these rows.
    const draw::Table t = doc::scheduleTable(m.document(), 10);
    std::string rows;
    for (const auto& r : t.rows) rows += r[0] + "｜" + r[1] + "｜" + r[2] + " / ";
    const auto pages = draw::fitTable(t, draw::SheetSpec{});
    EXPECT_EQ(pages.size(), 1u) << rows;
    if (pages.size() > 1) {
      std::string first;
      for (const auto& h : pages[0].headers) first += h + ",";
      ADD_FAILURE() << "page 1 headers " << first << " rows " << pages[0].rows.size();
    }
  }
  // Not a low-rise zone: no absolute height.
  ok("set_site_height_conditions", {{"zone", "residential_1"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  EXPECT_EQ(outlineCell("高さの限度・外壁後退・日影").rfind("―／―／", 0), 0u);
}

TEST_F(SiteDraw, TheSitePlanShowsSidesDistancesAndTheSetbackLine) {
  site();
  house();
  ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  ok("set_project_outline", {{"items", {{"wall_setback", "1.0"}}}});
  ok("create_roof", {{"outline", json::array({{0, 0}, {7280, 0}, {7280, 7280}, {0, 7280}})}, {"kind", "hip"}, {"height", 3300},
                     {"pitch", 4}, {"eave", 750}});
  auto spec = draw::sitePlanView();
  spec.paperScale = 100;
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  std::string all;
  for (const auto& d : view->dimensions) all += d.text + " | ";
  for (const auto& n : view->calculationNotes) all += n + " / ";
  const auto has = [&](const std::string& text) {
    return std::any_of(view->dimensions.begin(), view->dimensions.end(), [&](const auto& d) { return d.text == text; });
  };
  SCOPED_TRACE(all);
  EXPECT_TRUE(has("道路境界線 11,000"));  // the sides, each with its name (lane refcompare1)
  EXPECT_TRUE(has("隣地境界線 14,900"));
  EXPECT_TRUE(has("1,860"));   // (lane siteplan1: once, in the chain outside) boundary to the walls' centre lines
  EXPECT_TRUE(has("2,500"));
  EXPECT_TRUE(has("750"));     // the eaves
  const auto noted = [&](const std::string& words) {
    return std::any_of(view->calculationNotes.begin(), view->calculationNotes.end(),
                       [&](const auto& n) { return n.find(words) != std::string::npos; });
  };
  EXPECT_TRUE(noted("外壁後退ライン")) << "setback line";
  EXPECT_TRUE(noted("敷地境界線から壁芯まで"));
  const bool line = std::any_of(view->items.begin(), view->items.end(), [](const auto& i) {
    return i.kind == draw::Item::Kind::Polyline && i.pen == draw::Pen::Hidden && i.legend == "外壁後退ライン（法54条）";
  });
  EXPECT_TRUE(line);
  const bool words = std::any_of(view->items.begin(), view->items.end(),  // on the line (lane siteplan1)
                                 [](const auto& i) { return i.text == "外壁後退ライン 1.0 m"; });
  EXPECT_TRUE(words);
}

TEST_F(SiteDraw, TheElevationDrawsTheFences) {
  site();
  house();
  // A new fence (CB 2 段 + フェンス) along the south boundary, in front of the south elevation.
  ok("set_site_fences", {{"fences", json::array({{{"points", json::array({json::array({-1860, -2500}), json::array({9140, -2500})})},
                                                  {"structure", "cb_fence"}, {"status", "new"}, {"wall_height_mm", 400},
                                                  {"fence_height_mm", 1100}, {"thickness_mm", 120}, {"no_buttress", true}}})}});
  auto spec = draw::elevationView(m.document(), 0);
  spec.heightDims = true;  // as the drawing set
  spec.paperScale = 100;
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  std::string all;
  for (const auto& b : view->bracingMarks) all += b.text + " | ";
  for (const auto& n : view->calculationNotes) all += n + " / ";
  SCOPED_TRACE(all);
  const bool label = std::any_of(view->bracingMarks.begin(), view->bracingMarks.end(),
                                 [](const auto& b) { return b.text.find("フェンス") != std::string::npos; });
  EXPECT_TRUE(label);
  const bool noted = std::any_of(view->calculationNotes.begin(), view->calculationNotes.end(),
                                 [](const auto& n) { return n.find("塀：入力した塀") != std::string::npos; });
  EXPECT_TRUE(noted);
}

TEST_F(SiteDraw, YokohamaFireAreasFromItsData) {
  site();
  const auto fire = [&]() {
    for (const auto& c : doc::permitSiteChecks(m.document()))
      if (c.item == doc::kFireAreaItem) return c;
    return doc::PermitCheck{};
  };
  // 法22条区域：横浜市一円（防火・準防火の外）.
  ok("set_project_outline", {{"items", {{"address", "横浜市青葉区架空町8番1"}, {"fire_zone", "article22"}}}});
  auto f = fire();
  EXPECT_EQ(f.state, "参考値内") << f.details;
  EXPECT_NE(f.details.find("横浜市一円"), std::string::npos) << f.details;
  // A whole town without 丁目 in the 不燃化推進地域.
  ok("set_project_outline", {{"items", {{"address", "横浜市中区柏葉10番"}, {"fire_zone", "quasi_fire"}}}});
  f = fire();
  EXPECT_EQ(f.state, "要確認") << f.details;
  EXPECT_NE(f.details.find("中区柏葉は区域の一覧にあります"), std::string::npos) << f.details;
  EXPECT_NE(f.details.find("不燃化推進地域"), std::string::npos) << f.details;
  // A whole 丁目, and a part of one.
  ok("set_project_outline", {{"items", {{"address", "横浜市西区西戸部町2丁目3"}}}});
  EXPECT_NE(fire().details.find("一覧にあります"), std::string::npos) << fire().details;
  ok("set_project_outline", {{"items", {{"address", "横浜市南区大岡二丁目4"}}}});
  EXPECT_NE(fire().details.find("候補です"), std::string::npos) << fire().details;
  // 防火地域: the rule does not apply there.
  ok("set_project_outline", {{"items", {{"address", "横浜市中区柏葉10番"}, {"fire_zone", "fire"}}}});
  EXPECT_NE(fire().details.find("防火地域なので、不燃化推進地域の規制"), std::string::npos) << fire().details;
  // Elsewhere in 横浜市: not in the list.
  ok("set_project_outline", {{"items", {{"address", "横浜市青葉区架空町8番1"}, {"fire_zone", "quasi_fire"}}}});
  EXPECT_EQ(fire().state, "参考値内") << fire().details;
}
