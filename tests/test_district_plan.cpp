// Lane district (docs/406 その 13 の 2): 地区計画・建築協定 — the inputs (set_district_plan / set_building_agreement), the
// permit rows of stages 1 and 10, the wall position measured with a limit per side (wallSetbackCheck made general), and
// the values of the research note chikukeikaku-source.md (横浜市 日向山地区 A地区・栄長尾台地区 A地区, 条例の別表
// 2026.10.01 内容現在) on the 例題H-shaped site and on a site of another shape.
#include <gtest/gtest.h>

#include <algorithm>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/DistrictPlan.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/Zoning.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct District : testing::Test {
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
  // 例題H の形：11.000 × 14.850 = 163.35 ㎡（北が 2項道路 4.0 m）、建物 7,280 角を西・東 1,860、南 2,500 に。
  void siteH() {
    const json outline = ok("create_polygon", {{"points", {{-1860, -2500, 0}, {9140, -2500, 0}, {9140, 12350, 0}, {-1860, 12350, 0}}}});
    ok("set_site_boundary", {{"outline", outline.at("id")}, {"source", "架空の測量図"}});
    ok("set_site_road", {{"start", {9140, 12350, 0}}, {"end", {-1860, 12350, 0}}, {"width_m", 4.0}, {"kind", "法42条2項道路"},
                         {"source", "架空の道路"}});
  }
  void house(double x0 = 0, double y0 = 0, double x1 = 7280, double y1 = 7280) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
    ok("create_wall", {{"points", json::array({{x0, y0}, {x0, y1}, {x1, y1}, {x1, y0}, {x0, y0}})},
                       {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
  }
  const doc::PermitCheck* row(const std::vector<doc::PermitCheck>& rows, const std::string& item) {
    static doc::PermitCheck found;
    for (const auto& c : rows)
      if (c.item == item) return &(found = c);
    return nullptr;
  }
  std::vector<doc::PermitCheck> stage(int n) { return doc::permitChecks(m.document(), n); }
  static json source() {
    return {{"title", "横浜市地区計画の区域内における建築物等の制限に関する条例 別表"}, {"version", "2026.10.01 内容現在"},
            {"checked_on", "2026-12-07"}, {"note", "テストのために借りた値。実在の区域ではない"}};
  }
  // 日向山地区 A地区 (chikukeikaku-source.json hyuugayama_A).
  static json hyuugayama() {
    return {{"status", "inside"}, {"name", "日向山地区地区計画"}, {"subarea", "A地区"}, {"source", source()},
            {"items",
             {{"use", {{"text", "次に掲げる建築物以外のもの 1 住宅 …"}}},
              {"min_site_area", {{"m2", 165}, {"per_unit_m2", 65}}},
              {"wall_position", {{"road_m", 1.0}, {"neighbor_m", 1.0}, {"exceptions", {"centerline_3m", "storage_2_3m_5m2", "carport_2_3m"}}}},
              {"max_height", {{"abs_m", 9}, {"north", {{{"eave_max_m", 7}, {"a", 0.6}, {"b_m", 5}}, {{"eave_over_m", 7}, {"a", 0.5}, {"b_m", 4}}}}}},
              {"max_coverage_pct", "none"}, {"max_far_pct", "none"},
              {"fence", {{"open_required", true}, {"road_only", false}}}}},
            {"notification_only", {{{"item", "形態又は意匠"}, {"text", "建築物の屋根及び外壁は、刺激的な色彩又は装飾を用いないものとする。"}}}}};
  }
  // 栄長尾台地区 A地区 (chikukeikaku-source.json sakae_nagaodai_A).
  static json nagaodai() {
    return {{"status", "inside"}, {"name", "栄長尾台地区地区計画"}, {"subarea", "A地区"}, {"source", source()},
            {"items",
             {{"use", {{"text", "次に掲げる建築物以外のもの 1 住宅 …"}, {"verdict", "ok"}}},
              {"min_site_area", {{"m2", 150}, {"per_unit_m2", 75}}},
              {"wall_position", {{"road_m", 1.0}, {"neighbor_m", 0.6}, {"exceptions", {"centerline_3m", "storage_2_3m_5m2", "carport_2_3m"}}}},
              {"max_height", "none"}, {"max_coverage_pct", "none"}, {"max_far_pct", "none"},
              {"fence", {{"open_required", true}, {"road_only", true}}}}},
            {"procedures", {{"notification", "planned"}, {"notification_month", "2027年1月"}}}};
  }
};
}  // namespace

TEST_F(District, UncheckedIsNeverAPassAndKeepsTheSitePlanAStudy) {
  siteH();
  house();
  const auto rows = stage(1);
  const auto* area = row(rows, doc::kDistrictAreaItem);
  ASSERT_TRUE(area);
  EXPECT_EQ(area->state, "未入力");
  EXPECT_TRUE(area->attention);
  ASSERT_TRUE(row(rows, doc::kAgreementItem));
  EXPECT_EQ(row(rows, doc::kAgreementItem)->state, "未確認");
  const auto title = doc::sitePlanTitle(m.document());
  EXPECT_TRUE(std::any_of(title.blocking.begin(), title.blocking.end(),
                          [](const std::string& b) { return b.find("地区計画の区域") != std::string::npos; }));
  for (const auto& c : stage(10)) EXPECT_EQ(c.item.rfind("地区計画", 0), std::string::npos) << c.item;
}

TEST_F(District, OutsideNeedsItsSourceAndAddsNoMoreRows) {
  siteH();
  house();
  const std::size_t before1 = stage(1).size(), before10 = stage(10).size();
  ok("set_district_plan", {{"status", "outside"}});
  EXPECT_EQ(row(stage(1), doc::kDistrictAreaItem)->state, "入力不足");  // the source is required
  ok("set_district_plan", {{"status", "outside"}, {"source", "架空の地番のため照合していない（例題の前提）"}});
  ok("set_building_agreement", {{"status", "outside"}, {"source", "架空の地番のため照合していない（例題の前提）"}});
  const auto rows = stage(1);
  EXPECT_EQ(row(rows, doc::kDistrictAreaItem)->state, "対象外");
  EXPECT_FALSE(row(rows, doc::kDistrictAreaItem)->attention);
  EXPECT_EQ(row(rows, doc::kAgreementItem)->state, "対象外");
  EXPECT_EQ(rows.size(), before1);
  EXPECT_EQ(stage(10).size(), before10);
  for (const auto& b : doc::sitePlanTitle(m.document()).blocking) EXPECT_EQ(b.find("地区計画"), std::string::npos) << b;
  // inside_no_rules: no rules, no rows of values.
  ok("set_district_plan", {{"status", "inside_no_rules"}, {"name", "日向山地区地区計画"}, {"subarea", "C地区"}, {"source", source()}});
  EXPECT_EQ(row(stage(1), doc::kDistrictAreaItem)->state, "対象外");
  EXPECT_EQ(stage(1).size(), before1);
}

TEST_F(District, HyuugayamaASiteIsShortOfTheMinimumArea) {
  siteH();
  house();
  ok("set_district_plan", hyuugayama());
  const auto rows = stage(1);
  ASSERT_TRUE(row(rows, doc::kDistrictAreaItem));
  EXPECT_EQ(row(rows, doc::kDistrictAreaItem)->state, "区域内");
  const auto* area = row(rows, doc::kDistrictSiteAreaItem);
  ASSERT_TRUE(area);
  EXPECT_EQ(area->state, "規定外") << area->details;  // 163.35 < 165
  EXPECT_NE(area->details.find("163.35"), std::string::npos) << area->details;
  EXPECT_NE(area->details.find("1.65 ㎡ 足りない"), std::string::npos) << area->details;
  // the use is the person's judgement: 要確認 until given
  EXPECT_EQ(row(rows, doc::kDistrictUseItem)->state, "要確認");
  // 建蔽率・容積率: both 定めなし → no row
  EXPECT_FALSE(row(rows, doc::kDistrictRatioItem));
  // the plan's item not in the ordinance: listed as 届出で確認, not judged
  const auto* notice = row(rows, doc::kDistrictNoticeItem);
  ASSERT_TRUE(notice);
  EXPECT_NE(notice->details.find("届出で確認"), std::string::npos);
  // stage 10: the wall position (1.0 both sides): the walls are 1,7xx from the sides → 参考値内
  const auto s10 = stage(10);
  const auto* wall = row(s10, doc::kDistrictWallItem);
  ASSERT_TRUE(wall);
  EXPECT_EQ(wall->state, "参考値内") << wall->details;
  ASSERT_TRUE(row(s10, doc::kDistrictHeightItem));
  ASSERT_TRUE(row(s10, doc::kDistrictFenceItem));
  EXPECT_EQ(row(s10, doc::kDistrictFenceItem)->state, "未入力");  // no fence given
  // the site plan stays a study (規定外)
  EXPECT_TRUE(doc::sitePlanTitle(m.document()).study);
}

TEST_F(District, NagaodaiAPassesAndItsRoadFenceIsToBeChecked) {
  siteH();
  house();
  ok("set_district_plan", nagaodai());
  // 北の道路側に既存 CB 2 段＋フェンス、南の隣地側にフェンス（道路に面しない）.
  ok("set_site_fences", {{"fences", json::array({{{"points", json::array({json::array({-1860, 12350}), json::array({9140, 12350})})},
                                                  {"structure", "cb_fence"}, {"status", "existing"}, {"wall_height_mm", 400},
                                                  {"fence_height_mm", 1100}},
                                                 {{"points", json::array({json::array({-1860, -2500}), json::array({9140, -2500})})},
                                                  {"structure", "fence"}, {"status", "new"}, {"fence_height_mm", 1200}},
                                                 // the east side's CB: it ends at the road's corner but does not face the road
                                                 {{"points", json::array({json::array({9140, -2500}), json::array({9140, 12350})})},
                                                  {"structure", "reinforced_cb"}, {"status", "existing"}, {"wall_height_mm", 400},
                                                  {"thickness_mm", 120}}})}});
  const auto rows = stage(1);
  EXPECT_EQ(row(rows, doc::kDistrictSiteAreaItem)->state, "参考値内");  // 163.35 ≧ 150
  EXPECT_EQ(row(rows, doc::kDistrictUseItem)->state, "適合（人の判定）");
  EXPECT_EQ(row(rows, doc::kDistrictNoticeItem)->state, "知らせ");
  const auto s10 = stage(10);
  EXPECT_EQ(row(s10, doc::kDistrictWallItem)->state, "参考値内");
  EXPECT_FALSE(row(s10, doc::kDistrictHeightItem));  // 定めなし
  const auto* fence = row(s10, doc::kDistrictFenceItem);
  ASSERT_TRUE(fence);
  EXPECT_EQ(fence->state, "要確認") << fence->details;
  EXPECT_NE(fence->details.find("道路に面しないので対象外"), std::string::npos) << fence->details;
  // two fences do not face the road (south, east), one does (north)
  std::size_t count = 0;
  for (std::size_t at = fence->details.find("道路に面しないので対象外"); at != std::string::npos;
       at = fence->details.find("道路に面しないので対象外", at + 1))
    ++count;
  EXPECT_EQ(count, 2u) << fence->details;
  // the AI reads the same, with the limit's line for lane B
  const json j = ok("district_plan");
  EXPECT_EQ(j.at("status"), "inside");
  EXPECT_EQ(j.at("wall_position").at("limit_line").size(), 4u);
  EXPECT_EQ(j.at("wall_position").at("road_mm").get<double>(), 1000.0);
  EXPECT_EQ(j.at("wall_position").at("neighbor_mm").get<double>(), 600.0);
}

TEST_F(District, TheWallPositionHasALimitPerSideOnASiteOfAnotherShape) {
  // A trapezoid: the road on the slanted west side, the house 800 from the east neighbour.
  const json outline = ok("create_polygon", {{"points", {{0, 0, 0}, {12000, 0, 0}, {12000, 10000, 0}, {2000, 12000, 0}}}});
  ok("set_site_boundary", {{"outline", outline.at("id")}, {"source", "架空の測量図"}});
  ok("set_site_road", {{"start", {2000, 12000, 0}}, {"end", {0, 0, 0}}, {"width_m", 6.0}, {"kind", "法42条1項1号道路"}, {"source", "架空の道路"}});
  house(3000, 1000, 11200, 8000);
  json plan = hyuugayama();
  plan["items"]["min_site_area"] = "none";
  plan["items"]["wall_position"] = {{"road_m", 1.0}, {"neighbor_m", 1.0}, {"exceptions", {"centerline_3m"}}};
  ok("set_district_plan", plan);
  // east wall (7 m long) nearer the neighbour than 1.0 m: 規定外
  auto r = doc::measureWallPosition(m.document(), 1000, 1000, true);
  ASSERT_TRUE(r.state.empty()) << r.summary;
  ASSERT_FALSE(r.under.empty());
  EXPECT_FALSE(r.under.front().road);
  EXPECT_GT(r.underLengthMm, 3000.0);
  EXPECT_EQ(row(stage(10), doc::kDistrictWallItem)->state, "規定外");
  // the neighbour's limit 0.6: clear; the road's 3.0: the house's west corner (about 2.8 m from the road) is under it
  plan["items"]["wall_position"] = {{"road_m", 3.0}, {"neighbor_m", 0.6}, {"exceptions", {"centerline_3m"}}};
  ok("set_district_plan", plan);
  r = doc::measureWallPosition(m.document(), 3000, 600, true);
  ASSERT_FALSE(r.under.empty());
  EXPECT_TRUE(r.under.front().road);
  EXPECT_LT(r.under.front().againstMm, 3000.0);
  EXPECT_EQ(r.limitLine.size(), 4u);
  const json j = ok("district_plan");
  ASSERT_FALSE(j.at("wall_position").at("under").empty());
  EXPECT_TRUE(j.at("wall_position").at("under").at(0).at("road").get<bool>());
  // With one limit on every side the measuring is 法54条's as before.
  const auto same = doc::measureWallPosition(m.document(), 1000, 1000, false);
  ASSERT_TRUE(same.closest);
  EXPECT_DOUBLE_EQ(same.closest->distanceMm, same.closest->againstMm);
}

TEST_F(District, TheAbsoluteHeightIsCompared) {
  siteH();
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
  ok("create_wall", {{"points", json::array({{0, 0}, {0, 7280}, {7280, 7280}, {7280, 0}, {0, 0}})}, {"type", "exterior_siding"},
                     {"height", 9500}, {"base", 600}});
  json plan = hyuugayama();
  plan["items"]["max_height"] = {{"abs_m", 9}};
  ok("set_district_plan", plan);
  const auto* h = row(stage(10), doc::kDistrictHeightItem);
  ASSERT_TRUE(h);
  // 10,100 mm over the ground > 9 m (or not measurable: never a pass)
  EXPECT_NE(h->state, "参考値内") << h->details;
  EXPECT_TRUE(h->attention);
  const json j = ok("district_plan");
  EXPECT_TRUE(j.contains("height"));
}

TEST_F(District, WrongInputsAreRefusedAndNothingChanges) {
  siteH();
  ok("set_district_plan", {{"status", "outside"}, {"source", "架空"}});
  const std::string kept = m.document().settings().districtPlan;
  EXPECT_FALSE(run("set_district_plan", {{"status", "somewhere"}}).value("ok", true));
  EXPECT_FALSE(run("set_district_plan", {{"status", "inside"}, {"items", {{"height", 9}}}}).value("ok", true));  // unknown item
  EXPECT_FALSE(run("set_district_plan", {{"status", "inside"}, {"items", {{"use", {{"text", ""}}}}}}).value("ok", true));
  EXPECT_FALSE(run("set_district_plan", {{"status", "inside"}, {"items", {{"wall_position", {{"road_m", 0}}}}}}).value("ok", true));
  EXPECT_FALSE(run("set_building_agreement", {{"status", "inside"}, {"consulted", "maybe"}}).value("ok", true));
  EXPECT_EQ(m.document().settings().districtPlan, kept);
}

TEST_F(District, KeptSavedAndUndone) {
  siteH();
  ok("set_district_plan", nagaodai());
  ok("set_building_agreement", {{"status", "inside"}, {"name", "架空の建築協定"}, {"consulted", "in_progress"}});
  EXPECT_EQ(row(stage(1), doc::kAgreementItem)->state, "知らせ");
  EXPECT_NE(row(stage(1), doc::kAgreementItem)->details.find("確認の対象外"), std::string::npos);
  const std::string path = ::testing::TempDir() + "district-plan.sbr";
  ASSERT_TRUE(m.save(path));
  doc::Modeler loaded;
  ASSERT_TRUE(loaded.load(path));
  EXPECT_EQ(loaded.document().settings().districtPlan, m.document().settings().districtPlan);
  ASSERT_TRUE(m.undo());  // the agreement
  EXPECT_EQ(doc::agreementStatus(m.document()), "unchecked");
  EXPECT_EQ(doc::districtStatus(m.document()), "inside");
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(m.document().settings().districtPlan, "{}");
  // {} takes the part away
  ASSERT_TRUE(m.redo());
  ok("set_district_plan", json::object());
  EXPECT_EQ(doc::districtStatus(m.document()), "unchecked");
}
