// Lane twozones1 (docs/lanes/twozones1.md): a site in two 用途地域, each part of the building by the zone it stands in. The limits are
// worked out by hand in the comments from 建築基準法 第56条第5項・別表第三 備考一・第55条・第56条の2第5項・第58条・第65条・第91条 and
// 施行令 第130条の11・第135条の13. Every figure of the site is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitApplication.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/doc/SubmissionSet.h"
#include "sbr/doc/Zoning.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
const char* const kHeights = "高さ制限との照合";
const char* const kLow = "高さの限度（法第55条）";

// 8 m (x -1000 .. 7000) by 12.5 m (y -100 .. 12400) = 100 ㎡, the road on the south.
struct TwoZones1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  void outline(json items) { ok("set_project_outline", {{"items", items}}); }
  void site(const char* zone, double roadM = 4.0) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
    ok("set_site_boundary", {{"points", {{-1000, -100}, {7000, -100}, {7000, 12400}, {-1000, 12400}}}, {"source", "架空"}});
    ok("set_site_road", {{"start", {-1000, -100, 0}}, {"end", {7000, -100, 0}}, {"kind", "法42条1項1号道路"}, {"width_m", roadM}, {"frontage_m", 8}, {"source", "架空"}});
    ok("set_site_north", {{"angle", 0}, {"source", "架空"}});
    ok("set_site_height_conditions", {{"zone", zone}, {"district", "none"}, {"source", "架空"}});
    outline({{"designated_coverage", "60"}, {"designated_far", "200"}, {"main_use", "一戸建ての住宅"}, {"structure", "木造"}});
  }
  // The other zone beyond a line `metres` from the road (its area by hand: 8 m x the rest).
  void other(const char* zone, double metres, const char* far = "200") {
    outline({{"zone_straddle", "two"}, {"zone2_district", zone}, {"zone2_area", std::to_string(8 * (12.5 - metres))}, {"zone2_coverage", "60"}, {"zone2_far", far},
             {"zone2_height_district", "none"}, {"zone_line_from", "road"}, {"zone_line_distance", std::to_string(metres)}, {"zone_line_side", "main"}});
  }
  std::string wall(double y, double top) {
    return ok("create_wall", {{"points", {{0, y}, {6000, y}}}, {"thickness", 120}, {"height", top}}).at("ids").at(0);
  }
  void study(double slope, double distanceM, json more = json::object(), double roadM = 4.0) {
    json args = {{"ground_z", 0}, {"road", {{"edge_z", roadM * 1000 * slope}, {"slope", slope}, {"width_m", roadM}, {"distance_m", distanceM}}}};
    args.update(more);
    ok("set_height_study", args);
  }
  static json neighbours() {
    return json::array({{{7000, -100, 0}, {7000, 12400, 0}}, {{7000, 12400, 0}, {-1000, 12400, 0}}, {{-1000, 12400, 0}, {-1000, -100, 0}}});
  }
  PermitCheck row(const std::string& item, int stage = 10) {
    for (const PermitCheck& c : permitChecks(m.document(), stage))
      if (c.item == item) return c;
    return {};
  }
  std::optional<double> excess(const std::string& id) {
    const auto study = savedHeightStudy(m.document());
    if (!study) return std::nullopt;
    const auto c = compareCombinedHeight(m.document(), *study, {id});
    EXPECT_TRUE(c) << (c ? "" : c.error());
    return c ? c->rows.at(0).excessMm : std::nullopt;
  }
};
}  // namespace

// 法第56条第5項・別表第三 備考一. 第一種低層 up to 6 m from the road, 近隣商業 beyond it. A wall 19 m high at y 10000 stands in the 近隣商業:
// its road slant is 4 x 1.5 + 1.5 x (10000 + 100 - 60) = 6000 + 15060 = 21060 over the south face: 2060 within; no 北側斜線 there.
TEST_F(TwoZones1, EachPartOfTheBuildingHasItsOwnZonesSlants) {
  site("low_1");
  const std::string back = wall(10000, 19000);
  study(1.25, 20, {{"north_rise_m", 5}, {"boundaries", neighbours()}});
  // In one zone: 北側斜線 5 m + 1.25 x (12400 - 10060) = 7925 over its north face.
  ASSERT_TRUE(excess(back));
  EXPECT_NEAR(*excess(back), 19000 - 7925, 1.0);
  EXPECT_EQ(row(kHeights).state, "超過");
  outline({{"zone_straddle", "two"}});
  EXPECT_TRUE(has(row(kHeights).details, "まだ部分ごとに見ていません")) << row(kHeights).details;
  other("neighborhood_commercial", 6);
  ASSERT_TRUE(excess(back));
  EXPECT_NEAR(*excess(back), 19000 - 21060, 1.0);
  const PermitCheck c = row(kHeights);
  EXPECT_EQ(c.state, "参考値内") << c.details;
  EXPECT_TRUE(has(c.details, "勾配 1.50")) << c.details;
  // A wall in the 低層 part keeps that zone's: at y 3000 1.25 x 4000 + 1.25 x (3000 + 100 - 60) = 8800.
  const std::string front = wall(3000, 9000);
  EXPECT_NEAR(*excess(front), 200, 1.0);
  EXPECT_EQ(row(kHeights).state, "超過");
}

// The other way round, and what is not given: a wall within the 近隣商業's limits is over the 低層's in the north part.
TEST_F(TwoZones1, AWallInTheLowRisePartIsOverThoughTheSitesZoneLetsIt) {
  site("neighborhood_commercial");
  const std::string back = wall(10000, 9000);
  study(1.5, 20, {{"boundaries", neighbours()}});
  EXPECT_EQ(row(kHeights).state, "参考値内") << row(kHeights).details;
  outline({{"zone_straddle", "two"}});  // not where, nor which
  EXPECT_EQ(row(kHeights).state, "要確認") << row(kHeights).details;
  other("low_1", 6);
  outline({{"zone_line_distance", ""}});
  EXPECT_EQ(row(kHeights).state, "要確認");
  EXPECT_TRUE(has(row(kHeights).details, "境の線の辺からの距離")) << row(kHeights).details;
  outline({{"zone_line_distance", "6"}});
  EXPECT_NEAR(*excess(back), 9000 - 7925, 1.0);  // 北側斜線, as above
  EXPECT_EQ(row(kHeights).state, "超過");
  // The line 11 m from the road: the wall (to y 10060) is in the 近隣商業's part again.
  outline({{"zone_line_distance", "11"}, {"zone2_area", "12"}});
  EXPECT_EQ(row(kHeights).state, "参考値内") << row(kHeights).details;
  outline({{"zone2_area", "52"}});  // not the area the line cuts
  EXPECT_EQ(row(kHeights).state, "要確認") << row(kHeights).details;
  EXPECT_TRUE(has(row(kHeights).details, "合いません"));
}

// 令第130条の11: the distance is that of the zone on the road's side. 300 %, a road 16 m wide, 第一種住居 (25 m) on the road and 近隣商業
// (20 m, slope 1.5) behind. At y 8000 the south face is 16000 + 8040 = 24040 from the far side: within 25 m, so the slant holds:
// 16 x 1.5 + 1.5 x 8.04 = 36.06 m.
TEST_F(TwoZones1, TheRoadsDistanceIsByTheZoneOnItsSide) {
  site("residential_1", 16);
  outline({{"designated_far", "300"}});
  const std::string back = wall(8000, 37000);
  study(1.25, 25, json::object(), 16);
  other("neighborhood_commercial", 6, "300");
  ASSERT_TRUE(excess(back));
  EXPECT_NEAR(*excess(back), 37000 - 36060, 1.0);
}

// 隣地斜線 (第1項第2号): 20 m + 1.25 in the 住居, 31 m + 2.5 in the 商業. A wall 28 m high 1 m from the east line... over by its own zone only.
TEST_F(TwoZones1, TheNeighboursSlantIsByThePart) {
  site("residential_1");
  outline({{"designated_far", "200"}});
  const std::string back = wall(10000, 24000);  // its end is 1000 from the east line, 1000 from the west; its north face 2340 from the north
  study(1.25, 20, {{"neighbor", {{"rise_m", 20}, {"slope", 1.25}}}, {"boundaries", neighbours()}});
  // 20000 + 1.25 x 1000 = 21250, and the road 5000 + 1.25 x 10040 = 17550: the road decides.
  EXPECT_NEAR(*excess(back), 24000 - 17550, 1.0);
  other("neighborhood_commercial", 6);
  // the road 6000 + 1.5 x 10040 = 21060; 隣地 31000 + 2.5 x 1000 = 33500.
  EXPECT_NEAR(*excess(back), 24000 - 21060, 1.0);
}

// 法第55条第1項: 10 m holds inside the low-rise zone only.
TEST_F(TwoZones1, TheTenMetresHoldInTheLowRisePart) {
  site("neighborhood_commercial");
  wall(3000, 12000);
  wall(10000, 8000);
  EXPECT_EQ(row(kLow).state, "");  // no low-rise zone
  other("low_1", 6);
  EXPECT_EQ(row(kLow).state, "未入力") << row(kLow).details;  // 10 or 12
  outline({{"zone2_height_limit", "10"}});
  EXPECT_EQ(row(kLow).state, "参考値内") << row(kLow).details;
  EXPECT_TRUE(has(row(kLow).details, "8,000")) << row(kLow).details;
  outline({{"zone_line_side", ""}});
  EXPECT_EQ(row(kLow).state, "要確認") << row(kLow).details;
  outline({{"zone_line_side", "main"}, {"zone_line_distance", "2"}, {"zone2_area", "84"}});
  EXPECT_EQ(row(kLow).state, "規定外") << row(kLow).details;
  outline({{"zone2_height_limit", "12"}, {"zone_line_side", ""}});  // wherever the line is
  EXPECT_EQ(row(kLow).state, "参考値内") << row(kLow).details;
}

// 法第58条: the other part's own 高度地区. 横浜市 第3種: the cap and the slant of its data.
TEST_F(TwoZones1, TheOtherPartsHeightDistrictIsItsOwn) {
  site("neighborhood_commercial");
  const std::string back = wall(10000, 14000);
  study(1.5, 20, {{"boundaries", neighbours()}, {"single_north_road", false}});
  other("neighborhood_commercial", 6);
  EXPECT_EQ(row(kHeights).state, "参考値内") << row(kHeights).details;
  outline({{"zone2_height_district", ""}});
  EXPECT_EQ(row(kHeights).state, "要確認");
  EXPECT_TRUE(has(row(kHeights).details, "高度地区が未入力")) << row(kHeights).details;
  std::string code;
  double cap = 0;
  for (const auto& [key, label] : heightDistrictChoices())
    if (const auto rule = heightDistrictRule(key); rule && rule->heightCapMm > 0 && rule->heightCapMm < 13000) code = key, cap = rule->heightCapMm;
  ASSERT_FALSE(code.empty());
  outline({{"zone2_height_district", code}});
  ASSERT_TRUE(excess(back));
  EXPECT_GE(*excess(back), 14000 - cap - 1.0) << code;
  EXPECT_EQ(row(kHeights).state, "超過");
}

// 法第56条の2第5項・令第135条の13: in the 近隣商業 alone not asked; with a 低層 part it is, where the eaves are over 7 m.
TEST_F(TwoZones1, TheShadowRuleIsAskedOfEachZone) {
  site("commercial");
  outline({{"address", "横浜市架空区1-2-3"}});
  ok("create_wall", {{"points", {{0, 7000}, {6000, 7000}, {6000, 11000}, {0, 11000}, {0, 7000}}}, {"thickness", 120}, {"height", 7500}});
  ok("create_roof", {{"outline", {{0, 7000}, {6000, 7000}, {6000, 11000}, {0, 11000}}}, {"kind", "gable"}, {"height", 7500}, {"pitch", 3}, {"eave", 300}});
  EXPECT_EQ(shadowRegulationCheck(m.document()).result, "対象外");
  outline({{"zone_straddle", "two"}});
  EXPECT_EQ(shadowRegulationCheck(m.document()).result, "要確認") << shadowRegulationCheck(m.document()).summary;
  other("low_1", 6, "100");  // the building (from y 6700) is all in the 低層's part (from y 5900)
  const auto r = shadowRegulationCheck(m.document());
  EXPECT_EQ(r.result, "対象") << r.summary;
  EXPECT_TRUE(has(r.lines.at(0), "第一種低層")) << r.lines.at(0);
  outline({{"zone_line_distance", "11.7"}, {"zone2_area", "6.4"}});  // none of it is (to y 11300 + the eaves; the line at 11600)
  EXPECT_EQ(shadowRegulationCheck(m.document()).result, "対象外") << shadowRegulationCheck(m.document()).summary;
  outline({{"zone_line_distance", "9"}, {"zone2_area", "28"}});  // across it: the part's own eaves
  EXPECT_EQ(shadowRegulationCheck(m.document()).result, "要確認") << shadowRegulationCheck(m.document()).summary;
}

// 法第65条: the stricter 防火地域 for the whole; the form marks both.
TEST_F(TwoZones1, TheStricterFireZoneHoldsForTheWhole) {
  const char* const item = "防火地域のまたがり（法第65条・第24条）";
  site("residential_1");
  outline({{"fire_zone", "article22"}});
  EXPECT_EQ(strictFireZone(m.document()), "article22");
  EXPECT_EQ(row(item, 1).state, "");
  other("neighborhood_commercial", 6);
  EXPECT_EQ(row(item, 1).state, "未入力") << row(item, 1).details;
  outline({{"fire_zone2", "quasi_fire"}});
  EXPECT_EQ(strictFireZone(m.document()), "quasi_fire");
  EXPECT_TRUE(has(row(item, 1).details, "準防火地域")) << row(item, 1).details;
  const auto form = permitFormTransfer(m.document(), true);
  EXPECT_EQ(form.values.count("check_fire_quasi_fire"), 1u);
  EXPECT_EQ(form.values.count("check_fire_none"), 1u);
  EXPECT_TRUE(has(permitOtherZones(m.document()), "22条"));
  outline({{"fire_zone2", "fire"}});
  EXPECT_EQ(strictFireZone(m.document()), "fire");
  outline({{"fire_zone", "quasi_fire"}, {"fire_zone2", "none"}});
  EXPECT_EQ(strictFireZone(m.document()), "quasi_fire");
  outline({{"fire_zone2", "same"}});
  EXPECT_EQ(row(item, 1).state, "対象外");
}

// 法第91条: 52 of 100 ㎡ are in the other zone: its uses for the whole.
TEST_F(TwoZones1, TheUseIsByTheZoneTheMostOfTheSiteIsIn) {
  const char* const item = "用途の制限（法第48条・第91条）";
  site("quasi_industrial");
  EXPECT_EQ(row(item, 1).state, "");
  other("exclusive_industrial", 6);
  EXPECT_EQ(row(item, 1).state, "規定外") << row(item, 1).details;  // 別表第二（わ）第二号
  outline({{"zone_line_distance", "7"}, {"zone2_area", "44"}});
  EXPECT_EQ(row(item, 1).state, "参考値内") << row(item, 1).details;
  outline({{"main_use", "飲食店"}});
  EXPECT_EQ(row(item, 1).state, "要確認");
  outline({{"zone2_area", "50"}});
  EXPECT_EQ(row(item, 1).state, "要確認");
}

// The line itself: from an edge by its side of the drawing, or by two points; one that misses the site is told.
TEST_F(TwoZones1, TheLineIsGivenFromAnEdgeOrByTwoPoints) {
  site("low_1");
  other("residential_1", 6);
  ZoneBorder b = zoneBorder(m.document());
  ASSERT_TRUE(b.open.empty()) << b.open;
  EXPECT_NEAR(b.areaM2[0], 48, 1e-6);
  EXPECT_NEAR(b.areaM2[1], 52, 1e-6);
  ASSERT_EQ(b.lines.size(), 1u);
  EXPECT_NEAR(b.lines[0][0].Y(), 5900, 1e-6);
  EXPECT_LT(b.side(gp_Pnt(0, 5000, 0)), 0);
  outline({{"zone_line_from", "west"}, {"zone_line_distance", "3"}, {"zone_line_side", "other"}});  // the other zone is the west 3 m
  b = zoneBorder(m.document());
  EXPECT_NEAR(b.areaM2[1], 37.5, 1e-6) << b.open;
  EXPECT_GT(b.side(gp_Pnt(0, 5000, 0)), 0);
  outline({{"zone_line_from", "points"}, {"zone_line_points", "-1000, 5900, 7000, 5900"}, {"zone_line_side", "other"}});  // left of it: the north
  b = zoneBorder(m.document());
  EXPECT_NEAR(b.areaM2[1], 52, 1e-6) << b.open;
  outline({{"zone_line_points", "-1000, 20000, 7000, 20000"}});
  EXPECT_TRUE(has(zoneBorder(m.document()).open, "横切りません"));
  outline({{"zone_line_points", "1, 2"}});
  EXPECT_TRUE(has(zoneBorder(m.document()).open, "2 点の座標"));
}

// 4: the same thing left on two sheets is one; a bare 「未入力」 is the cell's own.
TEST(TwoZones1Count, TheSameWordsOnTwoSheetsAreOneThingLeft) {
  const auto sheet = [](const std::vector<std::string>& words) {
    draw::Sheet s;
    double y = 0;
    for (const auto& w : words) {
      draw::Item i;
      i.kind = draw::Item::Kind::Text;
      i.text = w;
      i.height = 2.5;
      i.points = {gp_Pnt2d(0, y -= 2000)};
      s.items.push_back(i);
    }
    return s;
  };
  const std::string bath = "要確認：浴室の下は未決定（ユニットバスを基礎の上に据えるか、床を組むか）";
  std::set<std::string> said;
  EXPECT_EQ(unfinishedWords(sheet({"注1　" + bath, "未入力"}), &said), (std::pair<int, int>{1, 1}));
  EXPECT_EQ(unfinishedWords(sheet({"注3　" + bath, "未入力"}), &said), (std::pair<int, int>{1, 0}));
  EXPECT_EQ(unfinishedWords(sheet({"注3　" + bath, "未入力"})), (std::pair<int, int>{1, 1}));
}
