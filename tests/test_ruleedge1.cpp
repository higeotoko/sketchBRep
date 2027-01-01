// Lane ruleedge1 (docs/lanes/ruleedge1.md): every judgement at its boundary (the limit itself, 1 mm or 0.01 m2 to either side and
// the part of a millimetre a rounding would hide), and one house turned, mirrored and moved: only what should change changes.
// Every site, road and city plan here is made up for the test.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/ConstructionFrame.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/DistrictPlan.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/FireSpread.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitApplication.h"
#include "sbr/doc/RegionalRules.h"
#include "sbr/doc/RoadZones.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/doc/Zoning.h"
#include "sbr/geom/Stair.h"

using namespace sbr;
using nlohmann::json;

namespace {
// The plan turned by `turn` degrees (counter-clockwise) about the origin, mirrored first (x -> -x) when asked, then moved.
struct Placed {
  double turn = 0;
  bool mirror = false;
  double dx = 0, dy = 0;
  json dir(double x, double y) const {
    if (mirror) x = -x;
    const double a = turn * std::acos(-1.0) / 180.0;
    const bool square = std::abs(std::remainder(turn, 90.0)) < 1e-12;
    const double c = square ? std::round(std::cos(a)) : std::cos(a), s = square ? std::round(std::sin(a)) : std::sin(a);
    return json::array({x * c - y * s, x * s + y * c});
  }
  json at(double x, double y) const {
    json p = dir(x, y);
    return json::array({p[0].get<double>() + dx, p[1].get<double>() + dy});
  }
  json normal(double x, double y) const {
    json n = dir(x, y);
    n.push_back(0.0);
    return n;
  }
  json at(double x, double y, double z) const {
    json p = at(x, y);
    p.push_back(z);
    return p;
  }
  // set_site_north: clockwise from +Y to the true north, which stood `north` clockwise from the plan's +Y.
  double north(double north) const { return std::remainder((mirror ? -north : north) - turn, 360.0); }
};

struct RuleEdge1 : testing::Test {
  std::unique_ptr<doc::Modeler> m;
  std::unique_ptr<sbr::api::CommandApi> api;
  Placed p;
  RuleEdge1() { fresh(); }
  void fresh() {  // an empty document
    api.reset();
    m = std::make_unique<doc::Modeler>();
    api = std::make_unique<sbr::api::CommandApi>(*m);
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api->execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  json points(const std::vector<std::array<double, 2>>& in) const {
    json out = json::array();
    for (const auto& q : in) out.push_back(p.at(q[0], q[1]));
    return out;
  }
  json ring(double x0, double y0, double x1, double y1) const { return points({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}, {x0, y0}}); }
  json edge(double x0, double y0, double x1, double y1) const { return json::array({p.at(x0, y0, 0), p.at(x1, y1, 0)}); }
  std::vector<std::string> wall(const json& line, double base, double height, double thickness = 120) {
    return ok("create_wall", {{"points", line}, {"thickness", thickness}, {"height", height}, {"base", base}}).at("ids").get<std::vector<std::string>>();
  }
  void site(double x0, double y0, double x1, double y1, double road = 6.0) {
    ok("set_site_boundary", {{"points", points({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}})}, {"source", "架空の測量図"}});
    ok("set_site_road", {{"start", p.at(x0, y0, 0)}, {"end", p.at(x1, y0, 0)}, {"kind", "法42条1項1号道路"}, {"width_m", road},
                         {"frontage_m", (x1 - x0) / 1000}, {"source", "架空"}});
  }
  void zone(const std::string& code) { ok("set_site_height_conditions", {{"zone", code}, {"district", "none"}, {"source", "架空の都市計画図"}}); }
  void outline(const json& items) { ok("set_project_outline", {{"items", items}}); }
  void district(const json& items) {
    ok("set_district_plan", {{"status", "inside"}, {"name", "架空の地区計画"},
                             {"source", {{"title", "架空の条例"}, {"version", "架空"}, {"checked_on", "2026-12-25"}}},
                             {"items", items}});
  }
  std::string room(double x, double y, double z, const std::string& name, const std::string& kind = "dwelling") {
    const json at = p.at(x, y);
    const std::string id = ok("create_room", {{"at", at}, {"base", z}, {"name", name}}).at("id");
    ok("set_room_daylight", {{"id", id}, {"kind", kind}});
    return id;
  }
  doc::PermitCheck row(int stage, const std::string& item) {
    for (const auto& c : doc::permitChecks(m->document(), stage))
      if (c.item == item) return c;
    ADD_FAILURE() << "no row " << item;
    return doc::PermitCheck{};
  }
  doc::PermitCheck districtRow(const std::string& item) {
    for (const auto& c : doc::districtSiteChecks(m->document()))
      if (c.item == item) return c;
    for (int stage = 1; stage <= 12; ++stage)
      for (const auto& c : doc::permitChecks(m->document(), stage))
        if (c.item == item) return c;
    ADD_FAILURE() << "no row " << item;
    return doc::PermitCheck{};
  }
};

// The number printed on either side of a comparison never says the contrary: 「1,000 mm ＜ 1,000 mm」.
void saysNoContradiction(const std::string& text, const std::string& contradiction) {
  EXPECT_EQ(text.find(contradiction), std::string::npos) << text;
}
}  // namespace

// ---------------------------------------------------------------------------------------------- 法54条・地区計画の壁面の位置

// 法54条1項「〇メートル以上でなければならない」: the outer face 0.4 mm short of 1 m is short.
TEST_F(RuleEdge1, TheWallSetbackIsHeldToTheLimitItself) {
  const std::pair<double, const char*> cases[] = {{1001, "参考値内"}, {1000, "参考値内"}, {999.6, "規定外"}, {999, "規定外"}};
  for (const auto& [distance, state] : cases) {
    fresh();
    site(-6000, -6000, 14000, 12000);
    zone("low_1");
    outline({{"wall_setback", "1.0"}});
    wall(ring(-6000 + distance + 60, 0, 8000, 6000), 0, 2800);
    const auto r = doc::wallSetbackCheck(m->document());
    EXPECT_EQ(r.state, state) << distance << ": " << r.summary;
    saysNoContradiction(r.summary, "最短 1,000 mm）");
  }
}

// 地区計画 (令136条の2の5第1項5号) reads the same measure.
TEST_F(RuleEdge1, TheDistrictsWallLineIsHeldToTheLimitItself) {
  site(-6000, -6000, 14000, 12000);
  district({{"wall_position", {{"road_m", 1.0}, {"neighbor_m", 1.0}}}});
  const auto ids = wall(ring(-5000.4 + 60, 0, 8000, 6000), 0, 2800);
  const auto c = districtRow(doc::kDistrictWallItem);
  EXPECT_EQ(c.state, "規定外") << c.details;
  saysNoContradiction(c.details, " 1,000 mm ＜");
}

// 令136条の2の5: 門・塀 「高さ二メートルを超える」: 2,000 is not, 2,000.4 is.
TEST_F(RuleEdge1, AFenceOverTwoMetresByLessThanAMillimetre) {
  site(-6000, -6000, 14000, 12000);
  district({{"wall_position", {{"road_m", 1.0}, {"neighbor_m", 1.0}}}});
  wall(ring(0, 0, 8000, 6000), 0, 2800);
  for (const auto& [height, state] : std::initializer_list<std::pair<double, const char*>>{{2000, "参考値内"}, {2000.4, "要確認"}, {2001, "要確認"}}) {
    ok("set_site_fences", {{"fences", json::array({{{"points", json::array({p.at(-5900, 0), p.at(-5900, 6000)})}, {"structure", "reinforced_cb"},
                                                    {"wall_height_mm", height}, {"thickness_mm", 150}, {"status", "new"}}})}});
    const auto c = districtRow(doc::kDistrictWallItem);
    EXPECT_EQ(c.state, state) << height << ": " << c.details;
  }
}

// 令136条の2第五号: 「高さ二メートルを超える門又は塀」 in a 防火地域, or by a wooden building in a 準防火地域: the fence's own
// row (令62条の8) says nothing of it.
TEST_F(RuleEdge1, AFenceOverTwoMetresInAFireDistrictIsSaid) {
  site(-6000, -6000, 14000, 12000);
  const auto state = [&](double height, const json& items) {
    outline(items);
    ok("set_site_fences", {{"fences", json::array({{{"points", json::array({p.at(-5900, 0), p.at(-5900, 6000)})}, {"structure", "fence"},
                                                    {"fence_height_mm", height}, {"status", "new"}}})}});
    for (const auto& c : doc::permitChecks(m->document(), 1))
      if (c.item == "2 m を超える塀（防火・準防火地域）") return c.state;
    return std::string("-");
  };
  EXPECT_EQ(state(2001, {{"structure", "木造"}}), "未入力");
  EXPECT_EQ(state(2000, {{"structure", "木造"}, {"fire_zone", "quasi_fire"}}), "-");
  EXPECT_EQ(state(2001, {{"structure", "木造"}, {"fire_zone", "quasi_fire"}}), "要確認");
  EXPECT_EQ(state(2001, {{"structure", "鉄骨造"}, {"fire_zone", "quasi_fire"}}), "-");
  EXPECT_EQ(state(2001, {{"structure", "鉄骨造"}, {"fire_zone", "fire"}}), "要確認");
  EXPECT_EQ(state(2001, {{"structure", "木造"}, {"fire_zone", "article22"}}), "-");
}

// 令135条の22第一号: the centre lines' length 「三メートル以下」, whatever way the wall runs: a slanted wall is not shorter.
TEST_F(RuleEdge1, TheShortPartsLengthIsTheSameTurned) {
  for (const double turn : {0.0, 90.0, 45.0, 30.0}) {
    for (const auto& [length, state] : std::initializer_list<std::pair<double, const char*>>{{3000, "要確認"}, {3020, "規定外"}, {4000, "規定外"}}) {
      fresh();
      p.turn = turn;
      site(-6000, -6000, 14000, 12000);
      zone("low_1");
      outline({{"wall_setback", "1.0"}});
      ASSERT_TRUE(m->setLevels({{"", "GL", 0}, {"", "1FL", 0}, {"", "2FL", 2800}}));
      wall(points({{-5500, 0}, {-5500, length}}), 0, 2800);
      wall(points({{-5500, 0}, {-5500, length}}), 2800, 2800);  // the 2nd storey's, over it: once in plan
      const auto r = doc::wallSetbackCheck(m->document());
      EXPECT_EQ(r.state, state) << turn << " deg, " << length << ": " << r.summary;
      EXPECT_NEAR(r.underLengthMm, length, 1.0) << turn;
    }
  }
}

// ------------------------------------------------------------------------------------------------------------- 絶対高さ

// 地区計画の高さの最高限度 「9 m 以下」.
TEST_F(RuleEdge1, TheDistrictsHeightIsHeldToTheLimitItself) {
  for (const auto& [height, state] : std::initializer_list<std::pair<double, const char*>>{{8999, "参考値内"}, {9000, "参考値内"}, {9000.4, "規定外"}, {9001, "規定外"}}) {
    fresh();
    ASSERT_TRUE(m->setLevels({{"", "GL", 0}, {"", "1FL", 0}}));
    site(-6000, -6000, 14000, 12000);
    district({{"max_height", {{"abs_m", 9}}}});
    wall(ring(0, 0, 8000, 6000), 0, height);
    const auto c = districtRow(doc::kDistrictHeightItem);
    EXPECT_EQ(c.state, state) << height << ": " << c.details;
    saysNoContradiction(c.details, "9,000 ＞ 9,000");
  }
}

// ------------------------------------------------------------------------------------------------------- 道路斜線の後退

// 法56条2項: the setback given is not more than the building's own.
TEST_F(RuleEdge1, ASetbackAFewMillimetresTooLongIsSaid) {
  site(-3000, -3500, 15000, 10500);
  ok("set_site_road", {{"start", p.at(15000, -3500, 0)}, {"end", p.at(15000, 10500, 0)}, {"kind", "法42条1項1号道路"}, {"width_m", 4.5}, {"source", "架空"}, {"another", true}});
  ok("set_site_north", {{"angle", 0}, {"source", "架空の測量図"}});
  wall(points({{0, 0}, {10000, 0}}), 0, 3000);  // its face 3,440 from road 1; its end 5,000 from road 2
  const auto differs = [&](double first, double second) {
    ok("set_height_study", {{"ground_z", 0}, {"road", {{"edge_z", 7500}, {"slope", 1.25}, {"width_m", 6}, {"distance_m", 20}, {"setback_m", first}}},
                            {"roads", json::array({{{"road", 2}, {"road_z", 0}, {"setback_m", second}}})}});
    const auto c = row(10, doc::kRoadZonesCheckItem);
    bool own = false;
    for (const auto& d : doc::inputDiffers(m->document())) own = own || d.kind == "road_setback_differs";
    return std::pair<bool, bool>{own, c.details.find("より大きい") != std::string::npos};
  };
  EXPECT_EQ(differs(3.440, 5.000), std::make_pair(false, false));
  EXPECT_EQ(differs(3.442, 5.000), std::make_pair(true, false));
  EXPECT_EQ(differs(3.440, 5.002), std::make_pair(false, true));
}

// 法56条1項1号・2項: one road: the study's own width and setback against the site's road and the building.
TEST_F(RuleEdge1, TheStudysRoadIsHeldAgainstTheSites) {
  site(-3000, -3500, 15000, 10500, 4.5);
  ok("set_site_north", {{"angle", 0}, {"source", "架空の測量図"}});
  zone("residential_1");
  outline({{"designated_far", "200"}});
  wall(ring(0, -2940, 8000, 1000), 0, 6500);  // its face 500 from the road: 1.25 x (0.5 + 4.5 + 0.5) = 6.875 m there
  const auto state = [&](double width, double setback) {
    ok("set_height_study", {{"ground_z", 0}, {"road", {{"edge_z", width * 1250}, {"slope", 1.25}, {"width_m", width}, {"distance_m", 20}, {"setback_m", setback}}}});
    return row(10, "高さ制限との照合");
  };
  EXPECT_EQ(state(4.5, 0.5).state, "参考値内") << state(4.5, 0.5).details;
  EXPECT_EQ(state(6.0, 0.5).state, "要確認") << state(6.0, 0.5).details;  // 6 m where the road is 4.5 m
  EXPECT_EQ(state(4.5, 3.0).state, "要確認") << state(4.5, 3.0).details;  // set back 3 m where the wall is 0.5 m from it
}

// 法55条1項「十メートル又は十二メートル…を超えてはならない」: a row of its own when it is not kept, or cannot be told.
TEST_F(RuleEdge1, TheLowRiseHeightLimitHasItsRow) {
  const auto read = [&](double height, const json& items, const char* code = "low_1") {
    fresh();
    EXPECT_TRUE(m->setLevels({{"", "GL", 0}, {"", "1FL", 0}}));
    site(-6000, -6000, 14000, 12000);
    zone(code);
    outline(items);
    wall(ring(0, 0, 8000, 6000), 0, height);
    std::string state = "-";
    for (const auto& c : doc::permitChecks(m->document(), 10))
      if (c.item == "高さの限度（法第55条）") state = c.state + (c.attention ? " !" : "");
    return state;
  };
  EXPECT_EQ(read(10000, {{"height_limit", "10"}}), "参考値内");  // docs/406 その 46 E
  EXPECT_EQ(read(10000.4, {{"height_limit", "10"}}), "規定外 !");
  EXPECT_EQ(read(10001, {{"height_limit", "10"}}), "規定外 !");
  EXPECT_EQ(read(11000, {{"height_limit", "12"}}), "参考値内");
  EXPECT_EQ(read(9000, {{"main_use", "一戸建ての住宅"}}), "未入力 !");
  EXPECT_EQ(read(11000, {{"main_use", "一戸建ての住宅"}}, "residential_1"), "-");
}

// 法53条: the 建築面積 or the limit not known is not silence.
TEST_F(RuleEdge1, TheCoverageNotComparedIsSaid) {
  site(-6000, -6000, 14000, 12000);
  zone("residential_1");
  wall(ring(0, 0, 8000, 6000), 0, 2800);
  EXPECT_EQ(row(10, "建蔽率（法第53条）").state, "未入力");
}

// --------------------------------------------------------------------------------------------- 省エネ：ひさし・軒等の出

// 告示266号 (仕様基準): 出 ≧ 0.3 × 高さ: 2,000 needs 600; 599.6 is short of it (600 when rounded first).
TEST_F(RuleEdge1, TheOverhangIsNotRoundedBeforeItIsCompared) {
  // (597.7 under 1,993.3: 597.99 is needed; both rounded to the mm, 598 met 597.9.)
  struct Case {
    double depth, top;
    const char* verdict;
  };
  for (const auto& [depth, top, verdict] : {Case{602, 2850, "meets"}, Case{600, 2850, "meets"}, Case{599.6, 2850, "short"}, Case{598, 2850, "short"}, Case{597.7, 2843.3, "short"}}) {
    fresh();
    const auto w = wall(ring(0, 0, 8000, 6000), 0, 2800);
    ok("place_openings", {{"host", w[0]}, {"face_normal", p.normal(0, -1)}, {"count", 1}, {"width", 1600}, {"height", 1200}, {"sill", 700}});
    // A board over it: its under side 2,000 above the sill (0.3 x 2,000 = 600), `depth` out of the wall's face.
    const json made = ok("create_slab", {{"outline", points({{2000, -60 - depth}, {6000, -60 - depth}, {6000, -60}, {2000, -60}})}, {"top", top}, {"thickness", 150}});
    const auto rows = doc::overhangChecks(m->document());
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_NEAR(rows[0].height, top - 850, 0.5) << rows[0].problem << made.dump();
    EXPECT_EQ(rows[0].verdict, verdict) << depth << " read " << rows[0].depth;
  }
}

// ---------------------------------------------------------------------------------------------------------- 住宅用火災警報器

// 省令138号4条3号: 「床面積が七平方メートル以上である居室が五以上」: exactly 7 m2, far from the origin and turned.
TEST_F(RuleEdge1, FiveRoomsOfSevenSquareMetresAreFiveTurnedAndFar) {
  for (const Placed& place : {Placed{}, Placed{90}, Placed{37, false, 1.0e6, 2.0e6}, Placed{12, true, -3.0e6, 1.0e6}}) {
    fresh();
    p = place;
    ASSERT_TRUE(m->setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    outline({{"main_use", "一戸建ての住宅"}, {"region", "jp-14100"}});
    wall(ring(0, 0, 14000, 2500), 0, 2800);
    for (int i = 1; i < 5; ++i) wall(points({{2800.0 * i, 0}, {2800.0 * i, 2500}}), 0, 2800);
    wall(points({{0, 2500}, {0, 3500}, {14000, 3500}, {14000, 2500}}), 0, 2800);
    wall(ring(0, 0, 14000, 2500), 3000, 2800);
    for (int i = 0; i < 5; ++i) room(1400 + 2800.0 * i, 1250, 0, "居間");
    room(7000, 3000, 0, "廊下", "none");
    room(1400, 1250, 3000, "寝室");
    int fifth = 0;
    for (const auto& place3 : doc::homeFireAlarms(m->document()).places) fifth += place3.basis.find("第4条第3号") != std::string::npos;
    const auto study = doc::homeFireAlarms(m->document());
    std::string said;
    for (const auto& q : study.places) said += q.what + " " + q.basis + "\n";
    for (const auto& n : study.notes) said += n + "\n";
    EXPECT_GE(fifth, 1) << p.turn << " " << p.dx << "\n" << said;
  }
}

// ------------------------------------------------------------------------------------------ 境目が正しかった物（そのまま守る）

// 令23条・24条 (住宅の階段): 蹴上げ 230 以下, 踏面 150 以上, 幅 750 以上.
TEST_F(RuleEdge1, AStairAtItsLimits) {
  const auto state = [](double riser, double going, double width, const std::string& item) {
    geom::StairSpec s;
    s.path = {gp_Pnt(0, 0, 0), gp_Pnt(going * 9, 0, 0)};
    s.width = width;
    s.rise = riser * 10;
    s.risers = 10;
    const auto made = geom::makeStair(s);
    EXPECT_TRUE(made) << (made ? "" : made.error());
    if (made)
      for (const auto& c : made->checks)
        if (c.item == item) return c.state;
    return std::string("-");
  };
  EXPECT_EQ(state(230, 200, 800, "riser"), "ok");
  EXPECT_EQ(state(230.1, 200, 800, "riser"), "ng");
  EXPECT_EQ(state(200, 150, 800, "going"), "ok");
  EXPECT_EQ(state(200, 149.9, 800, "going"), "ng");
  EXPECT_EQ(state(200, 200, 750, "width"), "ok");
  EXPECT_EQ(state(200, 200, 749.9, "width"), "ng");
}

// 告示1347号 第一第3項三号: the stem 「地上部分で三十センチメートル以上」, by the frame's levels.
TEST_F(RuleEdge1, TheFoundationsRiseAtItsLimit) {
  const json made = ok("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}}}, {"preview", false},
                                          {"expected_revision", m->history().revision()}});
  const auto top = made.at("levels").at("foundation_top").get<std::string>(), gl = made.at("levels").at("gl").get<std::string>();
  for (const auto& [rise, short_] : std::initializer_list<std::pair<double, bool>>{{300, false}, {299.6, true}, {299, true}}) {
    auto levels = m->levels();
    double ground = 0;
    for (const auto& l : levels)
      if (l.id == gl) ground = l.elevation;
    for (auto& l : levels)
      if (l.id == top) l.elevation = ground + rise;
    ASSERT_TRUE(m->setLevels(levels));
    const auto issues = construction::foundationRiseIssues(m->document());
    ASSERT_EQ(!issues.empty(), short_) << rise;
    if (short_) saysNoContradiction(construction::foundationRiseText(issues[0]), "GL+300 mm で");
  }
}

// 令21条1項 「二・一メートル以上」.
TEST_F(RuleEdge1, ACeilingAtItsLimit) {
  ASSERT_TRUE(m->setLevels({{"", "GL", 0}, {"", "1FL", 500}}));
  wall(ring(0, 0, 4000, 4000), 500, 2800);
  const auto id = room(2000, 2000, 500, "洋間");
  for (const auto& [height, state] : std::initializer_list<std::pair<double, const char*>>{{2100, "参考値内"}, {2099.6, "規定外"}, {2099, "規定外"}}) {
    ok("set_room_finish", {{"id", id}, {"ceiling_height", height}});
    const auto c = row(4, "居室の天井の高さ");
    EXPECT_EQ(c.state, state) << height << ": " << c.details;
  }
}

// 法53条: the 建築面積 60 ㎡ on 100 ㎡ at 60 %; 1 mm more of a 10 m side is 0.01 ㎡.
TEST_F(RuleEdge1, TheCoverageAtItsLimit) {
  for (const auto& [width, over] : std::initializer_list<std::pair<double, bool>>{{5999, false}, {6000, false}, {6001, true}}) {
    for (const double turn : {0.0, 90.0, 33.0}) {
      fresh();
      p.turn = turn;
      ASSERT_TRUE(m->setLevels({{"", "GL", 0}, {"", "1FL", 500}}));
      site(-1000, -100, 7000, 12400);  // 100 m2
      zone("residential_1");
      outline({{"designated_coverage", "60"}, {"designated_far", "200"}});
      wall(ring(0, 0, width, 10000), 500, 2800);
      std::string said;  // docs/406 その 46 E: the row stands within the limit too
      for (const auto& c : doc::permitChecks(m->document(), 10))
        if (c.item == "建蔽率（法第53条）") said = c.state;
      EXPECT_EQ(said, over ? "限度を超える" : "参考値内") << width << " at " << turn;
    }
  }
}

// The same 建蔽率 on the stage's row, the 計画概要, the 申請書 and the MCP's permit_checks: 60.01 % over 60 %.
TEST_F(RuleEdge1, TheCoverageIsTheSameEverywhere) {
  ASSERT_TRUE(m->setLevels({{"", "GL", 0}, {"", "1FL", 500}}));
  site(-1000, -100, 7000, 12400);
  zone("residential_1");
  outline({{"designated_coverage", "60"}, {"designated_far", "200"}, {"main_use", "一戸建ての住宅"}, {"work_kind", "new"}});
  wall(ring(0, 0, 6001, 10000), 500, 2800);
  const auto& d = m->document();
  EXPECT_NE(row(10, "建蔽率（法第53条）").details.find("60.01"), std::string::npos);
  const json checks = ok("permit_checks", {{"stage", 10}});
  EXPECT_NE(checks.dump().find("計画の建蔽率 60.01 %"), std::string::npos) << checks.dump().substr(0, 1500);
  const auto areas = doc::areaTable(d);
  const double percent = doc::permitRatioPercent(d, areas.buildingArea, 100e6);
  std::string content;
  for (const auto& r : doc::zoningOutlineRows(d, percent, std::nullopt))
    for (const auto& cell : r) content += cell + "\n";
  EXPECT_NE(content.find("60.01 % ＞ 60 %"), std::string::npos) << content;
  std::string form;
  for (const auto& f : doc::permitApplicationFaces(d))
    for (const auto& r : f.table.rows)
      for (const auto& cell : r) form += cell + "\n";
  EXPECT_NE(form.find("60.01"), std::string::npos) << form.substr(0, 3000);
}

// 法別表第四: 軒の高さ 「七メートルを超える」・高さ 「十メートルを超える」.
TEST_F(RuleEdge1, TheShadowRulesHeightsAtTheirLimits) {
  for (const auto& [height, over] : std::initializer_list<std::pair<double, bool>>{{7000, false}, {7000.4, true}, {7001, true}}) {
    fresh();
    ASSERT_TRUE(m->setLevels({{"", "GL", 0}, {"", "1FL", 0}}));
    site(-6000, -6000, 14000, 12000);
    zone("low_1");
    outline({{"region", "jp-14100"}});
    wall(ring(0, 0, 8000, 6000), 0, height);
    const auto r = doc::shadowRegulationCheck(m->document());
    std::string text = r.summary;
    for (const auto& l : r.lines) text += "\n" + l;
    EXPECT_EQ(text.find("＞ 7 m") != std::string::npos, over) << height << ": " << text;
    EXPECT_EQ(text.find("≦ 7 m") != std::string::npos, !over) << height << ": " << text;
    saysNoContradiction(text, "7.00 m ＞ 7 m");
  }
}

// 令136条の2: 準防火 「五百平方メートル以下」, 防火 「百平方メートル以下」.
TEST_F(RuleEdge1, TheFireDistrictsClauseAtItsAreas) {
  const auto clause = [&](const char* code, double width, double depth) {
    fresh();
    EXPECT_TRUE(m->setLevels({{"", "GL", 0}, {"", "1FL", 500}}));
    outline({{"main_use", "一戸建ての住宅"}, {"structure", "木造"}, {"fire_zone", code}});
    wall(ring(0, 0, width, depth), 500, 2800);
    return doc::fireDistrictClause(m->document()).clause;
  };
  EXPECT_EQ(clause("fire", 10000, 10000), 2);
  EXPECT_EQ(clause("fire", 10001, 10000), 1);
  EXPECT_EQ(clause("quasi_fire", 25000, 20000), 3);
  EXPECT_EQ(clause("quasi_fire", 25001, 20000), 2);
}

// ------------------------------------------------------------------------------------------------- 向き・位置で変わらない

namespace {
// Every row (state) of the stages 1 to 10 and the figures the papers write, of one house placed as asked.
std::map<std::string, std::string> houseRows(const Placed& place, bool twoRoads, bool slanted) {
  struct House : RuleEdge1 {
    void TestBody() override {}
  } h;
  h.p = place;
  auto& m = h.m;
  EXPECT_TRUE(m->setLevels({{"", "GL", 0}, {"", "1FL", 500}, {"", "2FL", 3400}}));
  // The site: 16 m x 14 m, or with its west side slanted.
  const double lean = slanted ? 1500 : 0;
  h.ok("set_site_boundary", {{"points", h.points({{-3000 - lean, -4000}, {13000, -4000}, {13000, 10000}, {-3000, 10000}})}, {"source", "架空の測量図"}});
  h.ok("set_site_road", {{"start", h.p.at(-3000 - lean, -4000, 0)}, {"end", h.p.at(13000, -4000, 0)}, {"kind", "法42条1項1号道路"}, {"width_m", 6.0},
                         {"frontage_m", 16}, {"surface_z", 0}, {"source", "架空"}});
  if (twoRoads)
    h.ok("set_site_road", {{"start", h.p.at(13000, -4000, 0)}, {"end", h.p.at(13000, 10000, 0)}, {"kind", "法42条1項1号道路"}, {"width_m", 4.5},
                           {"frontage_m", 14}, {"surface_z", 0}, {"source", "架空"}, {"another", true}});
  h.ok("set_site_north", {{"angle", h.p.north(10)}, {"source", "架空の測量図"}, {"checked_on", "2026-12-30"}});
  h.ok("set_site_zone", {{"zone", "residential"}, {"source", "架空の都市計画図"}});
  h.zone("low_1");
  h.outline({{"main_use", "一戸建ての住宅"}, {"structure", "木造"}, {"wall_setback", "1.0"}, {"height_limit", "10"}, {"designated_coverage", "50"},
             {"designated_far", "100"}, {"fire_zone", "quasi_fire"}, {"region", "jp-14100"}});
  h.district({{"wall_position", {{"road_m", 1.0}, {"neighbor_m", 0.5}}}, {"max_height", {{"abs_m", 9}}}, {"max_coverage_pct", 50}, {"max_far_pct", 80}});
  const auto lower = h.wall(h.ring(0, 0, 8190, 6370), 500, 2900), upper = h.wall(h.ring(0, 0, 8190, 5460), 3400, 2700);
  h.wall(h.points({{4550, 0}, {4550, 6370}}), 500, 2900);
  h.wall(h.points({{4550, 0}, {4550, 5460}}), 3400, 2700);
  const auto window = [&](const std::string& host, double nx, double ny, double w, double height, double sill, int count) {
    h.ok("place_openings", {{"host", host}, {"face_normal", h.p.normal(nx, ny)}, {"count", count}, {"width", w}, {"height", height}, {"sill", sill}});
  };
  window(lower[0], 0, -1, 1690, 1800, 200, 2);
  window(lower[2], 0, 1, 1190, 900, 1100, 2);
  window(upper[0], 0, -1, 1690, 1100, 900, 2);
  window(upper[1], 1, 0, 700, 900, 1100, 1);
  h.room(2000, 2500, 500, "LDK");
  h.room(6300, 2500, 500, "和室");
  h.room(2000, 2500, 3400, "寝室");
  h.room(6300, 2500, 3400, "洋室");
  for (const auto& r : doc::roomSchedule(m->document()).rows) h.ok("set_room_finish", {{"id", r.id}, {"ceiling_height", 2400}});
  h.ok("create_stair", {{"path", h.points({{4000, 5800}, {900, 5800}})}, {"base", 500}, {"top", 3400}, {"width", 780}, {"risers", 14}});
  h.ok("create_roof", {{"outline", h.points({{0, 0}, {8190, 0}, {8190, 5460}, {0, 5460}})}, {"kind", "gable"}, {"height", 6100}, {"pitch", 4}, {"eave", 600},
                       {"gable_eave", 450}, {"ridge", "long"}});
  h.ok("set_site_ground", {{"datum", "架空のBM"}, {"source", "架空の高低測量"}, {"datum_z", 0},
                           {"samples", json::array({h.p.at(0, 0, 0), h.p.at(8190, 0, 0), h.p.at(8190, 6370, 0), h.p.at(0, 6370, 0)})}});
  json sides = json::array({h.edge(13000, 10000, -3000, 10000), h.edge(-3000, 10000, -3000 - lean, -4000)});
  if (!twoRoads) sides.push_back(h.edge(13000, -4000, 13000, 10000));
  h.ok("set_fire_spread_conditions", {{"boundaries", [&] {
                                         json b = json::array();
                                         for (const auto& s : sides) b.push_back({{"start", s[0]}, {"end", s[1]}});
                                         return b;
                                       }()},
                                      {"parallel_road_confirmed", true}, {"source", "架空の調査票"}});
  json study{{"ground_z", 0}, {"road", {{"edge_z", 7500}, {"slope", 1.25}, {"width_m", 6}, {"distance_m", 20}, {"setback_m", 3.3}}}, {"north_rise_m", 5},
             {"district", false}, {"single_north_road", true}, {"boundaries", sides}};
  if (twoRoads) study["roads"] = json::array({{{"road", 2}, {"road_z", 0}, {"setback_m", 4.3}}});
  h.ok("set_height_study", study);
  h.ok("apply_daylight_factors");
  std::map<std::string, std::string> out;
  for (int stage = 1; stage <= 10; ++stage) {
    std::map<std::string, int> seen;
    for (const auto& c : doc::permitChecks(m->document(), stage)) {
      const std::string key = std::to_string(stage) + "|" + c.item + "#" + std::to_string(seen[c.item]++);
      out[key] = c.state + (c.attention ? " !" : "");
      if (std::getenv("RULEEDGE1_PRINT")) std::cout << "RE1 " << key << " | " << out[key] << " | " << json(c.details).dump() << "\n";
    }
  }
  const auto areas = doc::areaTable(m->document());
  const auto fixed = [](double v, int n) {
    char b[48];
    std::snprintf(b, sizeof b, "%.*f", n, std::abs(v) < 1e-9 ? 0.0 : v);
    return std::string(b);
  };
  out["床面積"] = fixed(doc::permitTotalFloorArea(m->document(), areas), 2);
  out["建築面積"] = fixed(doc::permitAreaValue(m->document(), areas.buildingArea), 2);
  int n = 0;
  for (const auto& e : doc::daylightFactorEstimates(m->document())) out["採光補正 " + std::to_string(n++)] = fixed(e.factor, 3) + e.problem;
  n = 0;
  for (const auto& e : doc::overhangChecks(m->document())) out["ひさし " + std::to_string(n++)] = e.verdict + " " + fixed(e.depth, 0) + "/" + fixed(e.height, 0);
  const auto setback = doc::wallSetbackCheck(m->document());
  out["外壁後退"] = setback.closest ? fixed(setback.closest->distanceMm, 1) : "-";
  if (const auto study2 = doc::savedHeightStudy(m->document())) {
    std::vector<doc::ObjectId> parts;
    for (const auto& o : m->document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && (k->second == "wall" || k->second == "roof")) parts.push_back(o.id);
    n = 0;
    const auto c = doc::compareCombinedHeight(m->document(), *study2, parts);
    EXPECT_TRUE(c) << (c ? "" : c.error());
    std::vector<std::string> rows;  // sorted: the parts come in the order of their (random) ids
    if (c)
      for (const auto& r : c->rows) rows.push_back(r.state + " " + (r.excessMm ? fixed(*r.excessMm, 0) : std::string("?")));
    std::sort(rows.begin(), rows.end());
    for (const auto& r : rows) out["斜線"] += r + "/";
  }
  return out;
}

void same(const std::map<std::string, std::string>& a, const std::map<std::string, std::string>& b, const std::string& what) {
  for (const auto& [k, v] : a) {
    const auto it = b.find(k);
    EXPECT_TRUE(it != b.end()) << what << ": no " << k;
    if (it != b.end()) EXPECT_EQ(v, it->second) << what << ": " << k;
  }
  EXPECT_EQ(a.size(), b.size()) << what;
}
}  // namespace

class RuleEdge1Placed : public testing::TestWithParam<int> {};
TEST_P(RuleEdge1Placed, TheSameHouseReadsTheSame) {
  const bool twoRoads = GetParam() & 1, slanted = GetParam() & 2;
  const auto base = houseRows({}, twoRoads, slanted);
  EXPECT_GT(base.size(), 40u);
  same(base, houseRows({90}, twoRoads, slanted), "90 deg");
  same(base, houseRows({0, true}, twoRoads, slanted), "mirrored");
  same(base, houseRows({0, false, 1.0e6, -2.0e6}, twoRoads, slanted), "far");
  same(base, houseRows({33, true, 3.0e5, 1.0e5}, twoRoads, slanted), "33 deg, mirrored, moved");
}
INSTANTIATE_TEST_SUITE_P(Sites, RuleEdge1Placed, testing::Values(0, 1, 2, 3));
