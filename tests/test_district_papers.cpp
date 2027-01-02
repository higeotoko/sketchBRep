// Lane district2 (docs/lanes/district2.md): the 地区計画 on the papers — the site plan's 壁面の位置の限度の線, the faces'
// positions and the 垣・さく's structure (細則 別表第1 (65)(68)), the sections' height limit line ((66)), the 計画概要's row and
// 第三面 5, the 地区計画の照合表, the 建築協定等手続状況届出書 第二面's fields, the 提出図書; the site across the district's edge
// (条例第11条). On the 例題H-shaped site, on a site of another shape, inside, outside and unchecked.
#include <gtest/gtest.h>

#include <algorithm>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/DistrictPlan.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/Zoning.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct DistrictPapers : testing::Test {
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
  // 例題H の形：11.000 × 14.850（北が 2項道路 4.0 m）、建物 7,280 角.
  void siteH() {
    const json outline = ok("create_polygon", {{"points", {{-1860, -2500, 0}, {9140, -2500, 0}, {9140, 12350, 0}, {-1860, 12350, 0}}}});
    ok("set_site_boundary", {{"outline", outline.at("id")}, {"source", "架空の測量図"}});
    ok("set_site_road", {{"start", {9140, 12350, 0}}, {"end", {-1860, 12350, 0}}, {"width_m", 4.0}, {"kind", "法42条2項道路"},
                         {"source", "架空の道路"}});
  }
  void house(double x0 = 0, double y0 = 0, double x1 = 7280, double y1 = 7280, double height = 2700) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
    ok("create_wall", {{"points", json::array({{x0, y0}, {x0, y1}, {x1, y1}, {x1, y0}, {x0, y0}})},
                       {"type", "exterior_siding"}, {"height", height}, {"base", 600}});
  }
  void fences() {  // 北の道路側に既存 CB＋フェンス、南の隣地側にフェンス
    ok("set_site_fences", {{"fences", json::array({{{"points", json::array({json::array({-1860, 12350}), json::array({9140, 12350})})},
                                                    {"structure", "cb_fence"}, {"status", "existing"}, {"wall_height_mm", 400},
                                                    {"fence_height_mm", 1100}},
                                                   {{"points", json::array({json::array({-1860, -2500}), json::array({9140, -2500})})},
                                                    {"structure", "fence"}, {"status", "new"}, {"fence_height_mm", 1200}}})}});
  }
  static json source() {
    return {{"title", "横浜市地区計画の区域内における建築物等の制限に関する条例 別表"}, {"version", "2026.10.01 内容現在"},
            {"checked_on", "2026-12-07"}, {"note", "テストのために借りた値。実在の区域ではない"}};
  }
  static json nagaodai() {  // 栄長尾台地区 A地区 (chikukeikaku-source.json)
    return {{"status", "inside"}, {"name", "栄長尾台地区地区計画"}, {"subarea", "A地区"}, {"source", source()},
            {"items",
             {{"use", {{"text", "次に掲げる建築物以外のもの 1 住宅 2 住宅で事務所、店舗その他これらに類する用途を兼ねるもの …"}, {"verdict", "ok"}}},
              {"min_site_area", {{"m2", 150}, {"per_unit_m2", 75}}},
              {"wall_position", {{"road_m", 1.0}, {"neighbor_m", 0.6}, {"exceptions", {"centerline_3m"}}}},
              {"max_height", "none"}, {"max_coverage_pct", "none"}, {"max_far_pct", "none"},
              {"fence", {{"open_required", true}, {"road_only", true}, {"text", "生け垣、フェンスその他これらに類する開放性のあるもの"}}}}},
            {"notification_only", {{{"item", "形態又は意匠"}, {"text", "建築物の屋根、外壁及び屋外広告物の色彩は、刺激的なものは用いないものとする。"}}}},
            {"procedures", {{"notification", "planned"}, {"notification_month", "2027年1月"}}}};
  }
  draw::View view(draw::ViewSpec spec) {
    spec.paperScale = 100;
    auto v = draw::makeView(m.document(), spec);
    EXPECT_TRUE(v) << v.error();
    return v ? *v : draw::View{};
  }
  static bool noted(const draw::View& v, const std::string& words) {
    return std::any_of(v.calculationNotes.begin(), v.calculationNotes.end(), [&](const auto& n) { return n.find(words) != std::string::npos; });
  }
  static int marked(const draw::View& v, const std::string& words) {
    return static_cast<int>(std::count_if(v.bracingMarks.begin(), v.bracingMarks.end(),
                                          [&](const auto& b) { return b.text.find(words) != std::string::npos; }));
  }
  static int limitLines(const draw::View& v) {
    return static_cast<int>(std::count_if(v.items.begin(), v.items.end(), [](const auto& i) {
      return i.pen == draw::Pen::Hidden && (i.legend.find("外壁後退ライン") == 0 || i.legend.find("壁面の位置の限度の線") == 0);
    }));
  }
  std::string outlineCell(const std::string& label) {
    const draw::Table t = doc::scheduleTable(m.document(), 10);
    for (const auto& r : t.rows)
      if (!r.empty() && r[0] == label) return r[1];
    return "(no row)";
  }
  std::string outlineBasis(const std::string& label) {
    const draw::Table t = doc::scheduleTable(m.document(), 10);
    for (const auto& r : t.rows)
      if (!r.empty() && r[0] == label) return r[2];
    return "(no row)";
  }
  std::size_t outlineRows() { return doc::scheduleTable(m.document(), 10).rows.size(); }
};
}  // namespace

TEST_F(DistrictPapers, TheSitePlanShowsTheWallPositionLineTheFacesAndTheFence) {
  siteH();
  house();
  fences();
  ok("set_district_plan", nagaodai());
  const auto v = view(draw::sitePlanView());
  std::string all;
  for (const auto& n : v.calculationNotes) all += n + " / ";
  for (const auto& b : v.bracingMarks) all += b.text + " | ";
  SCOPED_TRACE(all);
  // (65) the limit's line (法54条 not given: one line), its words, the faces on each side (lane siteplan1: in the note, not as
  // dimensions over the walls' distances)
  EXPECT_EQ(limitLines(v), 1);
  EXPECT_TRUE(noted(v, "外壁後退ライン（地区計画）：道路側 1.0 m・隣地側 0.6 m。外壁・柱の面から境界線まで最短 道路側 "));
  EXPECT_TRUE(std::none_of(v.dimensions.begin(), v.dimensions.end(), [](const auto& d) { return d.text.rfind("面 ", 0) == 0; }));
  // the north wall's face: 12,350 − 2,000 (2項 road's setback line) − 7,280 − half the wall
  const auto r = doc::measureWallPosition(m.document(), 1000, 600, true);
  ASSERT_TRUE(r.closestRoad && r.closestNeighbor);
  EXPECT_GT(r.closestRoad->roadMm, 1000.0);
  EXPECT_GT(r.closestNeighbor->neighborMm, 600.0);
  EXPECT_LT(r.closestNeighbor->neighborMm, 1860.0);  // the face, nearer than the centre line
  // (68) the fence the item is for says its structure in its own words (lane siteplan1), the elevation's note names the item
  EXPECT_EQ(marked(v, "垣・さくの構造："), 0);
  // the north elevation says it too
  auto northSpec = draw::elevationView(m.document(), 2);
  northSpec.heightDims = true;  // as the drawing set
  const auto north = view(northSpec);
  std::string notes;
  for (const auto& n : north.calculationNotes) notes += n + " / ";
  EXPECT_TRUE(noted(north, "垣又はさくの構造（地区計画、細則 別表第1 (68)）")) << notes;
}

TEST_F(DistrictPapers, WithLaw54OneLineTheStricterPerSide) {
  siteH();
  house();
  ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  ok("set_project_outline", {{"items", {{"wall_setback", "1.0"}}}});
  ok("set_district_plan", nagaodai());
  const auto v = view(draw::sitePlanView());
  EXPECT_EQ(limitLines(v), 1);  // 法54条 1.0 m all round, 地区計画 1.0 / 0.6: the stricter, 1.0 m all round (lane siteplan1)
  EXPECT_TRUE(noted(v, "外壁後退ライン（法54条・地区計画の厳しい方）：1.0 m。"));
  json plan_ = nagaodai();
  plan_["items"]["wall_position"] = {{"road_m", 2.0}, {"neighbor_m", 0.6}};
  ok("set_district_plan", plan_);
  EXPECT_TRUE(noted(view(draw::sitePlanView()), "外壁後退ライン（法54条・地区計画の厳しい方）：道路側 2.0 m・隣地側 1.0 m。"));
  for (const auto& n : v.calculationNotes) EXPECT_LT(n.size(), 320u) << n;  // short: the notes column decides the scale
  // the same limits: one line, one word for both
  json plan = nagaodai();
  plan["items"]["wall_position"] = {{"road_m", 1.0}, {"neighbor_m", 1.0}};
  ok("set_district_plan", plan);
  const auto same = view(draw::sitePlanView());
  EXPECT_EQ(limitLines(same), 1);
  EXPECT_TRUE(noted(same, "外壁後退ライン（法54条・地区計画の厳しい方）：1.0 m。"));
}

TEST_F(DistrictPapers, OutsideAndUncheckedDrawNothingNew) {
  siteH();
  house();
  fences();
  const auto before = view(draw::sitePlanView());
  EXPECT_EQ(outlineBasis("その他の区域、地域、地区又は街区").find("地区計画 未確認／建築協定 未確認") != std::string::npos, true);
  ok("set_district_plan", {{"status", "outside"}, {"source", "架空の地番のため照合していない（例題の前提）"}});
  ok("set_building_agreement", {{"status", "outside"}, {"source", "架空の地番のため照合していない（例題の前提）"}});
  const auto after = view(draw::sitePlanView());
  EXPECT_EQ(after.items.size(), before.items.size());
  EXPECT_EQ(after.bracingMarks.size(), before.bracingMarks.size());
  EXPECT_EQ(after.calculationNotes, before.calculationNotes);
  EXPECT_EQ(outlineBasis("その他の区域、地域、地区又は街区").find("地区計画 区域外／建築協定 区域外") != std::string::npos, true);
  EXPECT_TRUE(doc::districtCheckTable(m.document()).rows.empty());
  EXPECT_TRUE(doc::districtSubmissions(m.document()).empty());
  ok("set_project_outline", {{"items", {{"other_zones", "法第22条区域"}}}});
  EXPECT_EQ(outlineCell("その他の区域、地域、地区又は街区"), "法第22条区域");
  const auto side2 = doc::agreementFormSide2(m.document());
  EXPECT_EQ(side2.count("check_agreement_not_required"), 1u);
  EXPECT_EQ(side2.count("check_district_not_required"), 1u);
  EXPECT_EQ(side2.count("district_area_name"), 0u);
}

TEST_F(DistrictPapers, TheOutlineTheTableTheFormAndTheSubmissions) {
  siteH();
  house();
  fences();
  ok("set_project_outline", {{"items", {{"other_zones", "法第22条区域"}, {"address", "横浜市栄区架空町1番"}, {"main_use", "一戸建ての住宅"}}}});
  ok("set_district_plan", nagaodai());
  ok("set_building_agreement", {{"status", "inside"}, {"name", "架空の建築協定"}, {"consulted", "in_progress"}, {"source", "テスト"}});
  EXPECT_EQ(outlineBasis("その他の区域、地域、地区又は街区").find("地区計画 区域内（A地区）・届出予定／建築協定 架空の建築協定") != std::string::npos, true);
  EXPECT_EQ(outlineCell("地区計画・建築協定"), "(no row)");  // no row of its own: the outline stays on its sheet
  EXPECT_EQ(outlineCell("その他の区域、地域、地区又は街区"), "法第22条区域、栄長尾台地区地区計画（A地区）");
  // given already: not twice
  ok("set_project_outline", {{"items", {{"other_zones", "栄長尾台地区地区計画（A地区）"}}}});
  EXPECT_EQ(outlineCell("その他の区域、地域、地区又は街区"), "栄長尾台地区地区計画（A地区）");
  // 照合表: the rows of stages 1・10, the 届出で確認 row, the notification
  const draw::Table t = doc::districtCheckTable(m.document());
  ASSERT_EQ(t.title, "地区計画の照合表");
  const auto rowOf = [&](const std::string& item) -> std::vector<std::string> {
    for (const auto& r : t.rows)
      if (r[0] == item) return r;
    return {};
  };
  ASSERT_EQ(rowOf("敷地面積の最低限度").size(), 5u);
  EXPECT_EQ(rowOf("敷地面積の最低限度")[3], "参考値内");
  EXPECT_EQ(rowOf("建築物の用途")[3], "適合（人の判定）");
  EXPECT_EQ(rowOf("建築物の用途")[2], "一戸建ての住宅");
  EXPECT_EQ(rowOf("高さの最高限度")[1], "定めなし");
  EXPECT_EQ(rowOf("垣又はさくの構造")[3], "要確認");
  EXPECT_EQ(rowOf("形態又は意匠")[3], "届出で確認");
  EXPECT_EQ(rowOf("形態又は意匠")[4], "×（届出）");
  EXPECT_NE(rowOf("壁面の位置")[2].find("道路側"), std::string::npos);
  EXPECT_FALSE(rowOf("行為の届出（都市計画法 第58条の2）").empty());
  for (const auto& r : t.rows) {
    EXPECT_EQ(r.size(), t.headers.size());
    for (const auto& c : r) EXPECT_EQ(c.find("—"), std::string::npos) << c;  // not in Shift_JIS (DXF): 「―」
  }
  EXPECT_EQ(rowOf("壁面の位置")[1], "道路側 1.0 m・隣地側 0.6 m");
  // the long words in a note
  EXPECT_TRUE(std::any_of(t.notes.begin(), t.notes.end(), [](const auto& n) { return n.rfind("注1：", 0) == 0; }));
  // in the drawing set
  const auto set = doc::drawingSet(m.document(), {});
  ASSERT_TRUE(set) << set.error();
  EXPECT_TRUE(std::any_of(set->sheets.begin(), set->sheets.end(), [](const auto& s) { return s.title.find("地区計画の照合表") != std::string::npos; }));
  // 第二面
  const auto side2 = doc::agreementFormSide2(m.document());
  EXPECT_EQ(side2.count("check_agreement_consulted_in_progress"), 1u);
  EXPECT_EQ(side2.at("agreement_name"), "架空の建築協定");
  EXPECT_EQ(side2.count("check_district_planned"), 1u);
  EXPECT_EQ(side2.at("district_planned_month"), "2027年1月");
  EXPECT_EQ(side2.at("district_area_name"), "栄長尾台地区地区計画　A地区");
  // 提出図書: the 届出書 with the region's page (URL only)
  const auto subs = doc::districtSubmissions(m.document());
  ASSERT_EQ(subs.size(), 1u);
  EXPECT_NE(subs[0].name.find("行為の届出書"), std::string::npos);
  EXPECT_NE(subs[0].url.find("todokede"), std::string::npos);
  json plan = nagaodai();
  plan["items"]["greening_min_pct"] = 10;
  plan["items"]["design_text"] = "色彩は刺激的でないもの";
  plan["procedures"] = {{"notification", "done"}};
  ok("set_district_plan", plan);
  EXPECT_EQ(doc::districtSubmissions(m.document()).size(), 3u);
  EXPECT_EQ(doc::agreementFormSide2(m.document()).count("check_district_notified"), 1u);
  // the AI reads the same
  const json j = ok("district_plan");
  EXPECT_EQ(j.at("papers").at("submissions").size(), 3u);
  EXPECT_EQ(j.at("papers").at("check_table").at("title"), "地区計画の照合表");
}

TEST_F(DistrictPapers, TheSectionDrawsTheHeightLimitOnlyWhenThereIsOne) {
  siteH();
  house(0, 0, 7280, 7280, 5800);  // eave about 6.4 m
  json plan = nagaodai();
  ok("set_district_plan", plan);  // 高さ：定めなし
  ok("set_height_study", {{"ground_z", 0}, {"north_rise_m", 5}, {"single_north_road", true},
                          {"boundaries", json::array({json::array({json::array({-1860, -2500, 0}), json::array({9140, -2500, 0})}),
                                                      json::array({json::array({9140, -2500, 0}), json::array({9140, 12350, 0})}),
                                                      json::array({json::array({-1860, 12350, 0}), json::array({-1860, -2500, 0})})})}});
  auto across = draw::sectionView(gp_Pnt(3640, 3640, 0), gp_Dir(1, 0, 0));  // B-B: the cut runs north-south
  doc::appendDistrictHeightEnvelope(m.document(), across);
  EXPECT_TRUE(across.heightEnvelope.empty());
  // 日向山 A の形：9 m、軒 ≦ 7 m は 0.6 × 距離 ＋ 5 m
  plan["items"]["max_height"] = {{"abs_m", 9}, {"north", {{{"eave_max_m", 7}, {"a", 0.6}, {"b_m", 5}}, {{"eave_over_m", 7}, {"a", 0.5}, {"b_m", 4}}}}};
  ok("set_district_plan", plan);
  across = draw::sectionView(gp_Pnt(3640, 3640, 0), gp_Dir(1, 0, 0));
  doc::appendDistrictHeightEnvelope(m.document(), across);
  // without the site's north: the absolute height alone (the north slant cannot be measured)
  ASSERT_FALSE(across.heightEnvelope.empty());
  for (const auto& s : across.heightEnvelope) EXPECT_NEAR(s.a.Y(), 9000.0, 1.0);
  ok("set_site_north", {{"angle", 0}, {"source", "架空の測量図"}});
  across = draw::sectionView(gp_Pnt(3640, 3640, 0), gp_Dir(1, 0, 0));
  doc::appendDistrictHeightEnvelope(m.document(), across);
  ASSERT_FALSE(across.heightEnvelope.empty());
  bool slanted = false, capped = false;
  for (const auto& s : across.heightEnvelope) {
    EXPECT_EQ(s.source, doc::kDistrictHeightSource);
    EXPECT_LE(std::max(s.a.Y(), s.b.Y()), 9000.0 + 1.0);
    EXPECT_GE(std::min(s.a.Y(), s.b.Y()), 5000.0 - 1.0);
    if (std::abs(s.a.Y() - s.b.Y()) > 100.0) slanted = true;
    if (std::abs(s.a.Y() - 9000.0) < 1.0 && std::abs(s.b.Y() - 9000.0) < 1.0) capped = true;
  }
  EXPECT_TRUE(slanted);
  EXPECT_TRUE(capped);
  // the drawing names it in a note
  across.heightDims = true;  // as the drawing set
  const auto v = view(across);
  EXPECT_TRUE(noted(v, "細則 別表第1 (66)"));
  const json j = ok("district_plan");
  EXPECT_EQ(j.at("papers").at("section_height_limit").at("abs_mm").get<double>(), 9000.0);
}

TEST_F(DistrictPapers, ASiteAcrossTheDistrictsEdge) {
  // Another shape: an L-ish pentagon, the road east; the district's edge runs across it east-west.
  const json outline = ok("create_polygon", {{"points", {{0, 0, 0}, {14000, 0, 0}, {14000, 16000, 0}, {6000, 16000, 0}, {0, 10000, 0}}}});
  ok("set_site_boundary", {{"outline", outline.at("id")}, {"source", "架空の測量図"}});
  ok("set_site_road", {{"start", {14000, 0, 0}}, {"end", {14000, 16000, 0}}, {"width_m", 6.0}, {"kind", "法42条1項1号道路"}, {"source", "架空の道路"}});
  house(2000, 2000, 10000, 9000);
  json plan = nagaodai();
  plan["straddle"] = {{"other", "outside"}, {"majority", "other"}, {"line", {{0, 12000}, {14000, 12000}}}};
  ok("set_district_plan", plan);
  const auto rows = doc::permitChecks(m.document(), 1);
  const auto find = [](const std::vector<doc::PermitCheck>& list, const std::string& item) {
    for (const auto& c : list)
      if (c.item == item) return c;
    return doc::PermitCheck{};
  };
  EXPECT_EQ(find(rows, doc::kDistrictSiteAreaItem).state, "対象外");  // 条例第11条: the greater part outside
  EXPECT_EQ(find(rows, doc::kDistrictUseItem).state, "対象外");
  EXPECT_NE(find(rows, doc::kDistrictAreaItem).details.find("条例第11条"), std::string::npos);
  const auto wall = find(doc::permitChecks(m.document(), 10), doc::kDistrictWallItem);
  EXPECT_EQ(wall.state, "要確認") << wall.details;  // 部分ごと：未確定
  const auto v = view(draw::sitePlanView());
  EXPECT_EQ(marked(v, "地区計画の区域の境界（向こう側：区域外）"), 1);
  EXPECT_TRUE(std::any_of(v.items.begin(), v.items.end(), [](const auto& i) { return i.kind == draw::Item::Kind::Polyline && i.pen == draw::Pen::Grid; }));
  EXPECT_NE(outlineBasis("その他の区域、地域、地区又は街区").find("（敷地の一部）"), std::string::npos);
  // the greater part here: the rows as without, with the article said
  plan["straddle"]["majority"] = "this";
  ok("set_district_plan", plan);
  const auto here = find(doc::permitChecks(m.document(), 1), doc::kDistrictSiteAreaItem);
  EXPECT_EQ(here.state, "参考値内");
  EXPECT_NE(here.details.find("条例第11条：過半がこの地区"), std::string::npos);
  // another subarea
  plan["straddle"] = {{"other", "B地区"}, {"majority", "other"}};
  ok("set_district_plan", plan);
  EXPECT_EQ(find(doc::permitChecks(m.document(), 1), doc::kDistrictSiteAreaItem).state, "要確認");
  // wrong inputs refused, nothing changed
  const std::string kept = m.document().settings().districtPlan;
  plan["straddle"] = {{"other", "outside"}, {"majority", "most"}};
  EXPECT_FALSE(run("set_district_plan", plan).value("ok", true));
  plan["straddle"] = {{"other", "outside"}, {"majority", "this"}, {"line", {{0, 1}}}};
  EXPECT_FALSE(run("set_district_plan", plan).value("ok", true));
  plan["straddle"] = {{"majority", "this"}};
  EXPECT_FALSE(run("set_district_plan", plan).value("ok", true));
  EXPECT_EQ(m.document().settings().districtPlan, kept);
}
