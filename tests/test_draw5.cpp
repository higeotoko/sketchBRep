// Lane draw5 (docs/lanes/draw5.md): a 法42条2項 road entered as it is now (under 4 m): the part between the setback line
// (2 m from the road's centre line) and the road is not counted in the site's area (令第2条第1項第1号 ただし書), on every
// paper that gives the site's area (site_info, the 計画概要, the 面積の表 and its 建蔽率・容積率, the 敷地面積求積図); a road
// entered as set back already (4 m: the site's edge is the setback line) is not taken off again.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
// The site: 9,460 along the road (its south side) × 9,000 deep = 85.140 m²; a 3.6 m 2項 road takes 0.2 m × 9.46 m =
// 1.892 m² off it (83.248 m²).
constexpr double kOutline = 9460.0 * 9000.0 / 1e6, kSetback = 9460.0 * 200.0 / 1e6;

struct Draw5 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2500);
    return r.value("result", json::object());
  }
  void house(double roadWidthM) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
    ok("create_wall", {{"points", json::array({{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}, {0, 0}})}, {"type", "exterior_siding"},
                       {"base", 500}, {"height", 2700}});
    const std::string s = ok("create_polygon", {{"points", {{-2000, -3000, 0}, {7460, -3000, 0}, {7460, 6000, 0}, {-2000, 6000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", s}, {"source", "確認用"}});
    ok("set_site_road", {{"start", {-2000, -3000, 0}}, {"end", {7460, -3000, 0}}, {"kind", "法42条2項道路（確認用）"}, {"width_m", roadWidthM},
                         {"frontage_m", 9.46}, {"source", "確認用"}});
  }
  double siteArea() {
    const auto g = m.document().siteBoundaryGeometry(m.document().settings().siteBoundary->outline);
    EXPECT_TRUE(g);
    return g ? g->areaMm2 / 1e6 : 0.0;
  }
  static std::string cell(const draw::Table& t, const std::string& row) {
    for (const auto& r : t.rows)
      if (!r.empty() && r.front() == row) return r.size() > 1 ? r[1] : std::string();
    return {};
  }
  static std::string last(const draw::Table& t, const std::string& row) {
    for (const auto& r : t.rows)
      if (!r.empty() && r.front() == row) return r.back();
    return {};
  }
};
}  // namespace

TEST_F(Draw5, ASecondRoadUnderFourMetresTakesItsSetbackOffTheSite) {
  house(3.6);
  const double net = kOutline - kSetback;  // 83.248
  EXPECT_NEAR(siteArea(), net, 1e-3);
  const auto g = m.document().siteBoundaryGeometry(m.document().settings().siteBoundary->outline);
  ASSERT_TRUE(g);
  EXPECT_NEAR(g->outlineAreaMm2 / 1e6, kOutline, 1e-3);
  EXPECT_NEAR(g->setbackMm2 / 1e6, kSetback, 1e-3);
  // site_info
  const json info = ok("site_info");
  EXPECT_NEAR(info["boundary"].value("area_m2", 0.0), net, 1e-3) << info.dump().substr(0, 600);
  EXPECT_NEAR(info["boundary"].value("setback_area_m2", 0.0), kSetback, 1e-3);
  // the 計画概要's 敷地面積 (written cut to two places: 83.24)
  EXPECT_EQ(cell(scheduleTable(m.document(), 10), "敷地面積").rfind("83.24", 0), 0u) << cell(scheduleTable(m.document(), 10), "敷地面積");
  // the 面積の表's 敷地面積 and its 建蔽率 (19.87 m² / 83.24 = 23.8707 %: cut up at the 3rd place, lane sheets3 N-3 → 23.88 %)
  draw::Table areas;
  for (int which = 0; which < 40 && areas.title != "面積の表"; ++which) areas = scheduleTable(m.document(), which);
  ASSERT_EQ(areas.title, "面積の表");
  EXPECT_EQ(last(areas, "敷地面積").rfind("83.24", 0), 0u) << last(areas, "敷地面積");
  EXPECT_EQ(last(areas, "建蔽率").rfind("23.88", 0), 0u) << last(areas, "建蔽率");
  // the 敷地面積求積図: S parts of the counted site, the setback part a row not counted, the total the same
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  std::size_t i = 0;
  while (i < set->names.size() && set->names[i].find("敷地面積求積図") == std::string::npos) ++i;
  ASSERT_LT(i, set->names.size());
  const auto has = [&](const std::string& words) {
    return std::any_of(set->sheets[i].items.begin(), set->sheets[i].items.end(),
                       [&](const draw::Item& it) { return it.kind == draw::Item::Kind::Text && it.text.find(words) != std::string::npos; });
  };
  EXPECT_TRUE(has("83.248")) << "the total";
  EXPECT_TRUE(has("道路後退部分（算入しない）"));
  EXPECT_TRUE(has("1.892"));
}

// The 2 m taken is said where the setback was taken off (the 求積図 and the 計画概要): the 6 m district's 3 m and the
// one-sided setback are for the 特定行政庁 to confirm (法第42条第2項); not said when nothing was taken off.
TEST_F(Draw5, TheTwoMetresTakenAreSaidToBeConfirmed) {
  const auto noted = [&](bool expected) {
    const std::string words = "後退距離は 2 m で計算";
    std::string outline;
    for (const auto& r : scheduleTable(m.document(), 10).rows)
      if (!r.empty() && r.front() == "敷地面積") outline = r.back();
    EXPECT_EQ(outline.find(words) != std::string::npos, expected) << outline;
    EXPECT_EQ(outline.find("法第42条第2項") != std::string::npos, expected) << outline;
    const auto set = drawingSet(m.document(), DrawingSetSpec{});
    ASSERT_TRUE(set) << set.error();
    std::size_t i = 0;
    while (i < set->names.size() && set->names[i].find("敷地面積求積図") == std::string::npos) ++i;
    ASSERT_LT(i, set->names.size());
    // the note's words on the sheet (a long note is broken into lines, where the room beside the drawing ends: read on)
    std::string written;
    for (const draw::Item& it : set->sheets[i].items)
      if (it.kind == draw::Item::Kind::Text) written += it.text;
    const bool onSheet = written.find(words) != std::string::npos;
    EXPECT_EQ(onSheet, expected);
  };
  house(3.6);
  noted(true);
  ok("set_site_road", {{"start", {-2000, -3000, 0}}, {"end", {7460, -3000, 0}}, {"kind", "法42条2項道路（確認用）"}, {"width_m", 4.0},
                       {"frontage_m", 9.46}, {"source", "確認用"}});
  noted(false);
}

TEST_F(Draw5, ASecondRoadGivenAsSetBackIsNotTakenOffAgain) {
  house(4.0);
  EXPECT_NEAR(siteArea(), kOutline, 1e-3);
  const auto g = m.document().siteBoundaryGeometry(m.document().settings().siteBoundary->outline);
  ASSERT_TRUE(g);
  EXPECT_NEAR(g->setbackMm2, 0.0, 1e-6);
  EXPECT_EQ(cell(scheduleTable(m.document(), 10), "敷地面積").rfind("85.14", 0), 0u);
}

TEST_F(Draw5, AFirstClassRoadUnderFourMetresIsNotSetBack) {
  // 法42条1項 roads are their own boundary (no みなし境界線), whatever their width
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
  const std::string s = ok("create_polygon", {{"points", {{-2000, -3000, 0}, {7460, -3000, 0}, {7460, 6000, 0}, {-2000, 6000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", s}, {"source", "確認用"}});
  ok("set_site_road", {{"start", {-2000, -3000, 0}}, {"end", {7460, -3000, 0}}, {"kind", "法42条1項1号道路"}, {"width_m", 3.6},
                       {"frontage_m", 9.46}, {"source", "確認用"}});
  EXPECT_NEAR(siteArea(), kOutline, 1e-3);
}
