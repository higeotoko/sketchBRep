// Lane blankwalk4 (docs/lanes/blankwalk4.md): what a person could not clear or was not told in a site of two 用途地域 or of a 高度地区:
// the 高度地区's border line (規則第1条の3 表二), the other 用途地域's own 外壁の後退 (建築基準法 第54条第1項 「内においては」、令第135条の22), the
// 高さの限度's line on the sections (法第55条第1項). Every figure of the site is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/Zoning.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

// 8 m (x -1000 .. 7000) by 12.5 m (y -100 .. 12400), the road on the south.
struct BlankWalk4 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  void outline(json items) { ok("set_project_outline", {{"items", items}}); }
  void site(const char* zone, const char* district = "none") {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
    ok("set_site_boundary", {{"points", {{-1000, -100}, {7000, -100}, {7000, 12400}, {-1000, 12400}}}, {"source", "架空"}});
    ok("set_site_road", {{"start", {-1000, -100, 0}}, {"end", {7000, -100, 0}}, {"kind", "法42条1項1号道路"}, {"width_m", 4}, {"frontage_m", 8}, {"source", "架空"}});
    ok("set_site_north", {{"angle", 0}, {"source", "架空"}});
    ok("set_site_height_conditions", {{"zone", zone}, {"district", district}, {"source", "架空"}});
    outline({{"designated_coverage", "60"}, {"designated_far", "200"}, {"main_use", "一戸建ての住宅"}, {"structure", "木造"}});
  }
  void other(const char* zone, double metres) {  // beyond a line `metres` from the road
    outline({{"zone_straddle", "two"}, {"zone2_district", zone}, {"zone2_area", std::to_string(8 * (12.5 - metres))}, {"zone2_coverage", "60"}, {"zone2_far", "200"},
             {"zone_line_from", "road"}, {"zone_line_distance", std::to_string(metres)}, {"zone_line_side", "main"}});
  }
  void wall(double y, double height = 3000) { ok("create_wall", {{"points", {{0, y}, {6000, y}}}, {"thickness", 120}, {"height", height}}); }
  PermitCheck setback() {
    for (const PermitCheck& c : permitChecks(m.document(), 10))
      if (c.item == "外壁の後退距離（法54条）") return c;
    return {};
  }
  static std::string words(const draw::View& v) {
    std::string out;
    for (const auto& n : v.calculationNotes) out += n + "\n";
    for (const auto& k : v.bracingMarks) out += k.text + "\n";
    return out;
  }
  std::string sitePlan() {
    const auto v = draw::makeView(m.document(), draw::sitePlanView());
    EXPECT_TRUE(v);
    return v ? words(*v) : std::string();
  }
  std::string sections(int* limits = nullptr) {
    std::string out;
    const auto set = drawingSet(m.document(), DrawingSetSpec{});
    EXPECT_TRUE(set);
    if (limits) *limits = 0;
    for (std::size_t i = 0; set && i < set->names.size(); ++i) {
      if (!has(set->names[i], "断面図")) continue;
      for (const auto& item : set->sheets[i].items) {
        out += item.text;
        if (limits && item.kind == draw::Item::Kind::Line && item.pen == draw::Pen::HeightLimit) ++*limits;
      }
    }
    return out;
  }
};
}  // namespace

// The south wall stands 1,240 from the road line and 1,000 from the sides (its ends); the north one's face 1,340 from the north line.
// In the 低層 1 m zone alone both are within; the north part under 1.5 m is short of it along all its 6 m.
TEST_F(BlankWalk4, EachZonesSetbackHoldsInItsOwnPart) {
  site("low_1");
  wall(1200);
  wall(11000);
  outline({{"wall_setback", "1.0"}});
  EXPECT_EQ(setback().state, "参考値内") << setback().details;
  other("low_2", 6);
  EXPECT_EQ(setback().state, "未入力") << setback().details;  // the other zone's own
  EXPECT_EQ(setback().details.rfind("もう一つの", 0), 0u) << setback().details;
  outline({{"zone2_wall_setback", "1.5"}});
  EXPECT_EQ(setback().state, "規定外") << setback().details;
  EXPECT_TRUE(has(setback().details, "第二種低層住居専用地域の部分")) << setback().details;
  // The south wall alone is short of 1.5 m too, but stands in the 1 m zone.
  outline({{"zone2_wall_setback", "1.0"}});
  EXPECT_EQ(setback().state, "参考値内") << setback().details;
  outline({{"wall_setback", "1.5"}, {"zone2_wall_setback", "none"}});
  EXPECT_EQ(setback().state, "規定外") << setback().details;
  const auto r = wallSetbackCheck(m.document());
  for (const auto& p : r.under) EXPECT_LT(p.nearest[0].Y(), 5900) << p.name;
  ASSERT_FALSE(r.limitPieces.empty());
  for (const auto& [points, limit] : r.limitPieces) {
    EXPECT_NEAR(limit, 1500, 1e-6);
    for (const auto& p : points) EXPECT_LT(p.Y(), 5901);
  }
  EXPECT_TRUE(has(sitePlan(), "外壁後退ライン 1.5 m")) << sitePlan();
  // No line between the zones yet: within the stricter it is within both, else it is to be looked at by part.
  outline({{"zone_line_side", ""}, {"zone2_wall_setback", "1.0"}});
  EXPECT_EQ(setback().state, "要確認") << setback().details;
  outline({{"wall_setback", "1.0"}});
  EXPECT_EQ(setback().state, "参考値内") << setback().details;
}

TEST_F(BlankWalk4, ABuildingInTheOtherPartOnlyIsNotUnderTheLowRiseZonesSetback) {
  site("low_1");
  wall(11000);
  outline({{"wall_setback", "1.5"}});
  EXPECT_EQ(setback().state, "規定外") << setback().details;
  other("neighborhood_commercial", 6);
  EXPECT_EQ(setback().state, "対象外") << setback().details;
}

// 規則第1条の3 表二 「高度地区の境界線」: the person can answer it.
TEST_F(BlankWalk4, TheHeightDistrictsBorderCanBeAnswered) {
  site("neighborhood_commercial", "yokohama_5");
  wall(1200);
  EXPECT_TRUE(has(sitePlan(), "地区の境界線は未入力")) << sitePlan();
  outline({{"height_district_line", "none"}});
  EXPECT_FALSE(has(sitePlan(), "未入力（計画概要")) << sitePlan();
  EXPECT_TRUE(has(sitePlan(), "境界線は敷地を通らない")) << sitePlan();
  // In two 用途地域 with another 高度地区 in the other part: the line given between them is this one's.
  outline({{"height_district_line", ""}});
  other("neighborhood_commercial", 6);
  outline({{"zone2_height_district", "yokohama_3"}});
  EXPECT_TRUE(has(sitePlan(), "用途地域・高度地区の境界線")) << sitePlan();
  EXPECT_TRUE(has(sitePlan(), "地区の境界線は用途地域の境界線と同じ")) << sitePlan();
  outline({{"zone2_height_district", "same"}});
  EXPECT_TRUE(has(sitePlan(), "境界線は敷地を通らない")) << sitePlan();
}

// 法第55条第1項 on the sections: drawn in the low-rise part; without the line between the zones, said.
TEST_F(BlankWalk4, TheSectionSaysTheLimitsLineIsNotDrawn) {
  site("neighborhood_commercial");
  wall(3000, 8000);
  wall(10000, 8000);
  other("low_1", 6);
  outline({{"zone2_height_limit", "10"}, {"zone_line_side", ""}});
  int drawn = 0;
  EXPECT_TRUE(has(sections(&drawn), "線は描いていない"));
  EXPECT_EQ(drawn, 0);
  outline({{"zone_line_side", "main"}});
  EXPECT_FALSE(has(sections(&drawn), "限度（法第55条）の線は描いていない"));
  EXPECT_GT(drawn, 0);
}
