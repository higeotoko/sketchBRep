// Lane lawsafe1, chapter height: rows of the legal heights (建築基準法 第54条・第55条・第56条・第58条, 施行令 第2条・第132条) that read
// as satisfied while the building is over the limit or the truth is not known. The figures are worked out in calc_height.py.
// Every site, road and city plan here is made up for the test.
#include <gtest/gtest.h>

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/DistrictPlan.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoadZones.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/doc/Zoning.h"

using namespace sbr;
using nlohmann::json;

namespace {
const char* kCompared = "高さ制限との照合";

struct LawSafe1Height : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static json at(double x, double y) { return json::array({x, y, 0}); }
  static json edge(double x0, double y0, double x1, double y1) { return json::array({at(x0, y0), at(x1, y1)}); }
  // 18 m x 14 m, x -3000..15000, y -3500..10500; a 6 m road on the south, a 4.5 m one on the east when asked for. North is +Y.
  void site(bool twoRoads = false) {
    ok("set_site_boundary", {{"points", json::array({json::array({-3000, -3500}), json::array({15000, -3500}), json::array({15000, 10500}),
                                                     json::array({-3000, 10500})})},
                             {"source", "架空の測量図"}});
    ok("set_site_road", {{"start", at(-3000, -3500)}, {"end", at(15000, -3500)}, {"kind", "法42条1項1号道路"}, {"width_m", 6.0}, {"source", "架空"}});
    if (twoRoads)
      ok("set_site_road", {{"start", at(15000, -3500)}, {"end", at(15000, 10500)}, {"kind", "法42条1項1号道路"}, {"width_m", 4.5},
                           {"source", "架空"}, {"another", true}});
    ok("set_site_north", {{"angle", 0}, {"source", "架空の測量図"}});
  }
  void zone(const std::string& code) {
    ok("set_site_height_conditions", {{"zone", code}, {"district", "none"}, {"source", "架空の都市計画図"}});
  }
  void levels() { ASSERT_TRUE(m.setLevels({{"", "GL", 0}, {"", "1FL", 500}})); }
  static json road(double slope = 1.25) {
    return {{"edge_z", 6000 * slope}, {"slope", slope}, {"width_m", 6}, {"distance_m", 20}};
  }
  // The three edges that are no road.
  static json neighbours() {
    return json::array({edge(15000, -3500, 15000, 10500), edge(15000, 10500, -3000, 10500), edge(-3000, 10500, -3000, -3500)});
  }
  std::vector<std::string> wall(const json& points, double height) {
    return ok("create_wall", {{"points", points}, {"thickness", 120}, {"height", height}}).at("ids").get<std::vector<std::string>>();
  }
  // A closed run of walls whose centre lines are the rectangle's.
  void walls(double x0, double y0, double x1, double y1, double height) {
    wall(json::array({json::array({x0, y0}), json::array({x1, y0}), json::array({x1, y1}), json::array({x0, y1}), json::array({x0, y0})}), height);
  }
  static json line(double x0, double y0, double x1, double y1) {
    return json::array({json::array({x0, y0}), json::array({x1, y1})});
  }
  doc::PermitCheck row(const std::string& item) {
    for (const auto& c : doc::permitElevationChecks(m.document()))
      if (c.item == item) return c;
    ADD_FAILURE() << "no row " << item;
    return doc::PermitCheck{};
  }
  // The note of the 計画概要's row of 法55条.
  std::string heightNote() {
    for (const auto& r : doc::zoningOutlineRows(m.document(), std::nullopt, std::nullopt))
      if (r.size() > 2 && r[0] == "高さの限度・外壁後退・日影") return r[2];
    ADD_FAILURE() << "no row";
    return {};
  }
};
}  // namespace

// H1 (法第56条第1項第3号): a low-rise zone, the study holds the road slant alone. 9 m high 0.5 m from the north boundary: the
// limit is 5 + 1.25 x 0.5 = 5.625 m.
TEST_F(LawSafe1Height, AStudyWithoutTheNorthSlantOfTheZoneIsNotWithin) {
  site();
  zone("low_1");
  walls(0, 5000, 8000, 9940, 9000);
  ok("set_height_study", {{"ground_z", 0}, {"road", road()}});
  const auto c = row(kCompared);
  EXPECT_EQ(c.state, "要確認") << c.details;
  EXPECT_TRUE(c.attention);
  EXPECT_NE(c.details.find("北側斜線"), std::string::npos) << c.details;
}

// H2 (法第56条第1項第3号): 10 m given where the zone's figure is 5 m.
TEST_F(LawSafe1Height, TheNorthRiseOfAnotherZoneIsNotWithin) {
  site();
  zone("low_1");
  walls(0, 5000, 8000, 9940, 9000);
  ok("set_height_study", {{"ground_z", 0}, {"road", road()}, {"north_rise_m", 10}, {"boundaries", neighbours()}});
  const auto c = row(kCompared);
  EXPECT_EQ(c.state, "要確認") << c.details;
}

// H2 (法別表第三 一の項): the road slant at 1.5 where it is 1.25. 9 m high 0.5 m from the road: 8.75 m with its setback.
TEST_F(LawSafe1Height, TheRoadSlopeOfAnotherZoneIsNotWithin) {
  site();
  zone("low_1");
  walls(0, -2940, 8000, 1000, 9000);
  ok("set_height_study", {{"ground_z", 0}, {"road", road(1.5)}, {"north_rise_m", 5}, {"boundaries", neighbours()}});
  const auto c = row(kCompared);
  EXPECT_EQ(c.state, "要確認") << c.details;
}

// H3 (令第2条第1項第6号・第2項): the 地盤面 is 1 m lower than the study's ground. 5 m high 0.5 m from the north boundary: within
// 5.625 m by the study, over 4.625 m from the 地盤面.
TEST_F(LawSafe1Height, AStudyFromAHigherGroundIsNotWithin) {
  site();
  zone("low_1");
  walls(0, 5000, 8000, 9940, 5000);
  ok("set_height_study", {{"ground_z", 0}, {"road", road()}, {"north_rise_m", 5}, {"boundaries", neighbours()}});
  EXPECT_EQ(row(kCompared).state, "参考値内") << row(kCompared).details;  // no other ground known: as before
  ok("set_site_ground", {{"datum", "架空のBM"}, {"source", "架空の高低測量"}, {"datum_z", -1000},
                         {"samples", json::array({at(0, 5000), at(8000, 5000), at(8000, 9940), at(0, 9940)})}});
  EXPECT_NEAR(doc::shadowMeasure(m.document()).groundZ, -1000, 1e-6);
  const auto c = row(kCompared);
  EXPECT_EQ(c.state, "要確認") << c.details;
}

// H4 (令第132条): a hidden wall is not compared; the row of the two roads said no part is over.
TEST_F(LawSafe1Height, AHiddenPartIsNotWithinTheRoadZones) {
  site(true);
  wall(line(0, 0, 6000, 0), 3000);
  const auto tall = wall(line(12500, 9000, 13500, 9000), 9500);
  ok("set_height_study", {{"ground_z", 0}, {"road", road()}, {"roads", json::array({{{"road", 2}, {"road_z", 0}}})}});
  EXPECT_EQ(row(doc::kRoadZonesCheckItem).state, "超過") << row(doc::kRoadZonesCheckItem).details;
  ok("hide", {{"ids", tall}});
  const auto c = row(doc::kRoadZonesCheckItem);
  EXPECT_EQ(c.state, "要確認") << c.details;
  EXPECT_TRUE(c.attention);
}

// H5 (法第56条): a part wholly off the site has no limit over it, which is not a part within.
TEST_F(LawSafe1Height, APartOffTheSiteIsNotWithin) {
  site();
  wall(line(0, 0, 6000, 0), 3000);
  wall(line(16000, 0, 18000, 0), 3000);
  ok("set_height_study", {{"ground_z", 0}, {"road", road()}});
  const auto c = row(kCompared);
  EXPECT_EQ(c.state, "要確認") << c.details;
}

// H6 (法第55条): the hidden part is the highest. 12 m against 10 m.
TEST_F(LawSafe1Height, AHiddenHigherPartIsNotUnderTheAbsoluteHeight) {
  site();
  zone("low_1");
  ok("set_project_outline", {{"items", {{"height_limit", "10"}}}});
  levels();
  walls(0, 0, 6000, 4000, 3000);
  ok("hide", {{"ids", wall(line(7000, 0, 9000, 0), 12000)}});
  EXPECT_EQ(heightNote().find("≦ 限度"), std::string::npos) << heightNote();
}

// H6 (法第54条): the wall 0.24 m from the boundary is hidden. The limit is 1 m.
TEST_F(LawSafe1Height, AHiddenWallIsNotBehindTheSetbackLine) {
  site();
  zone("low_1");
  ok("set_project_outline", {{"items", {{"wall_setback", "1.0"}}}});
  levels();
  walls(0, 0, 6000, 4000, 3000);
  const auto close = wall(line(14700, 0, 14700, 4000), 3000);
  EXPECT_EQ(doc::wallSetbackCheck(m.document()).state, "規定外");
  ok("hide", {{"ids", close}});
  const auto s = doc::wallSetbackCheck(m.document());
  EXPECT_EQ(s.state, "要確認") << s.summary;
}

// H6 (地区計画 高さの最高限度, 法第68条の2): the same for the district plan's 9 m.
TEST_F(LawSafe1Height, AHiddenHigherPartIsNotUnderTheDistrictPlansHeight) {
  site();
  levels();
  walls(0, 0, 6000, 4000, 3000);
  const auto tall = wall(line(7000, 0, 9000, 0), 12000);
  ok("hide", {{"ids", tall}});
  ok("set_district_plan", {{"status", "inside"}, {"name", "架空の地区計画"},
                           {"source", {{"title", "架空の条例"}, {"version", "架空"}, {"checked_on", "2026-12-25"}}},
                           {"items", {{"max_height", {{"abs_m", 9}}}}}});
  auto c = row(doc::kDistrictHeightItem);
  EXPECT_EQ(c.state, "要確認") << c.details;
  // Hidden and higher than what is seen, but under the 9 m all the same: nothing to look at.
  ok("delete", {{"ids", tall}});
  ok("hide", {{"ids", wall(line(7000, 0, 9000, 0), 8000)}});
  c = row(doc::kDistrictHeightItem);
  EXPECT_EQ(c.state, "参考値内") << c.details;
}

// H7 (令第2条第2項): of two parts of the contact perimeter the lower one is over 3 m, so it has no 地盤面. The height was
// measured from the upper part's (7.619 m): 4.381 m for a wall of 12 m, "≦ 限度".
TEST_F(LawSafe1Height, TheLowestPartWithoutALevelIsNotLeftOut) {
  site();
  zone("low_1");
  ok("set_project_outline", {{"items", {{"height_limit", "10"}}}});
  walls(0, 0, 10000, 6000, 12000);
  const auto corner = [](double x, double y, double h) { return json::array({x, y, h}); };
  ok("set_site_ground", {{"datum", "架空のBM"}, {"source", "架空の高低測量"}, {"datum_z", 0},
                         {"samples", json::array({corner(0, 0, 0), corner(10000, 0, 0), corner(10000, 6000, 8000), corner(0, 6000, 8000)})},
                         {"zones", json::array({{{"name", "南"}, {"spans", json::array({json::array({"P4+2000", "P2+4000"})})}},
                                                {{"name", "北"}, {"spans", json::array({json::array({"P2+4000", "P4+2000"})})}}})}});
  const auto measure = doc::shadowMeasure(m.document());
  ASSERT_TRUE(measure.heightMm);
  EXPECT_GE(*measure.heightMm, 12000.0 - 1.0) << measure.groundName;
  EXPECT_EQ(heightNote().find("≦ 限度"), std::string::npos) << heightNote();
}

// H8 (法第56条第1項第2号): the east edge, 0.5 m from the wall, is not among the neighbour edges given. 22 m high: 21.25 m there.
TEST_F(LawSafe1Height, ANeighbourEdgeLeftOutIsNotWithin) {
  site();
  zone("residential_1");
  walls(10000, 8500, 14440, 9500, 22000);
  ok("set_height_study", {{"ground_z", 0}, {"road", road()}, {"neighbor", {{"rise_m", 20}, {"slope", 1.25}}},
                          {"boundaries", json::array({edge(-3000, 10500, -3000, -3500)})}});
  const auto c = row(kCompared);
  EXPECT_EQ(c.state, "要確認") << c.details;
  EXPECT_NE(c.details.find("隣地"), std::string::npos) << c.details;
}

// H9 (法第56条第2項): road 2's setback given as 3 m, the wall is 0.5 m from it. 9.5 m high: 8.75 m there.
TEST_F(LawSafe1Height, TheSecondRoadsSetbackIsHeldAgainstTheModel) {
  site(true);
  wall(line(14440, 1000, 14440, 5000), 9500);
  ok("set_height_study", {{"ground_z", 0}, {"road", road()}, {"roads", json::array({{{"road", 2}, {"road_z", 0}, {"setback_m", 3}}})}});
  const auto c = row(doc::kRoadZonesCheckItem);
  EXPECT_EQ(c.state, "要確認") << c.details;
  EXPECT_TRUE(c.attention);
}

// H9: a wall turned 45 degrees is measured as it stands: its corner is 1.9576 m from road 2 (13,042.4 against 15,000).
TEST_F(LawSafe1Height, ATurnedPartIsMeasuredAsItStands) {
  site(true);
  wall(line(10000, 2000, 13000, 5000), 3000);
  const auto withSetback = [&](double metres) {
    ok("set_height_study", {{"ground_z", 0}, {"road", road()}, {"roads", json::array({{{"road", 2}, {"road_z", 0}, {"setback_m", metres}}})}});
    return row(doc::kRoadZonesCheckItem);
  };
  EXPECT_EQ(withSetback(1.957).state, "参考値内") << withSetback(1.957).details;
  EXPECT_EQ(withSetback(1.97).state, "要確認");
}

// H9: on an L-shaped site the line of road 2's edge runs on past the edge; the distance is to the edge. Road 2 is on the short edge x 15000,
// y -3500..0; the wall at x 13000 stands 5 m north of its end: sqrt(1940^2 + 5000^2) = 5363 mm, not 1940.
TEST_F(LawSafe1Height, TheSetbackIsMeasuredToTheRoadsEdge) {
  ok("set_site_boundary", {{"points", json::array({json::array({-3000, -3500}), json::array({15000, -3500}), json::array({15000, 0}),
                                                   json::array({14000, 0}), json::array({14000, 10500}), json::array({-3000, 10500})})},
                           {"source", "架空の測量図"}});
  ok("set_site_road", {{"start", at(-3000, -3500)}, {"end", at(15000, -3500)}, {"kind", "法42条1項1号道路"}, {"width_m", 6.0}, {"source", "架空"}});
  ok("set_site_road", {{"start", at(15000, -3500)}, {"end", at(15000, 0)}, {"kind", "法42条1項1号道路"}, {"width_m", 4.5}, {"source", "架空"},
                       {"another", true}});
  wall(line(13000, 5000, 13000, 8000), 3000);
  ok("set_height_study", {{"ground_z", 0}, {"road", road()}, {"roads", json::array({{{"road", 2}, {"road_z", 0}, {"setback_m", 5}}})}});
  const auto c = row(doc::kRoadZonesCheckItem);
  EXPECT_EQ(c.state, "参考値内") << c.details;
}
