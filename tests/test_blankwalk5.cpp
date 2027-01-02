// Lane blankwalk5 (docs/lanes/blankwalk5.md): what the screen needs of the core to say what to do next: when a field of the 計画概要 is
// wanted, what the openings still lack for the 自然換気, the slants of 法第56条・別表第三 for a site, the R and the 層 of an insulation,
// the gap between a long outer wall and a lean-to. Every figure of the houses is made up for the test.
#include <gtest/gtest.h>

#include <map>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionFoundation.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetAgreement.h"
#include "sbr/doc/SheetNotes.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct BlankWalk5 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  void levels() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 550}}, {{"name", "2FL"}, {"elevation", 3450}}}}});
  }
  void site(const char* zone, double road = 4) {
    ok("set_site_boundary", {{"points", {{0, 0}, {12000, 0}, {12000, 14000}, {0, 14000}}}, {"source", "架空"}});
    ok("set_site_road", {{"start", {0, 0, 0}}, {"end", {12000, 0, 0}}, {"kind", "法42条1項1号道路"}, {"width_m", road}, {"frontage_m", 12}, {"source", "架空"}});
    ok("set_site_north", {{"angle", 0}, {"source", "架空"}});
    ok("set_site_height_conditions", {{"zone", zone}, {"district", "none"}, {"source", "架空"}});
    ok("set_project_outline", {{"items", {{"designated_coverage", "60"}, {"designated_far", "200"}}}});
  }
};
}  // namespace

// Every field has its place, none is lost, and what is counted as left follows the answers given.
TEST_F(BlankWalk5, TheOutlineSaysWhenEachFieldIsWanted) {
  std::map<OutlineWhen, int> count;
  for (const ProjectOutlineField& f : projectOutlineFields()) ++count[projectOutlineWhen(f.key)];
  EXPECT_GT(count[OutlineWhen::Now], 10);
  EXPECT_GT(count[OutlineWhen::Known], 10);
  EXPECT_EQ(projectOutlineWhen("use_district"), OutlineWhen::Now);
  EXPECT_EQ(projectOutlineWhen("zone2_coverage"), OutlineWhen::Now);
  EXPECT_EQ(projectOutlineWhen("supply_water"), OutlineWhen::Known);
  EXPECT_EQ(projectOutlineWhen("form_periodic_survey"), OutlineWhen::Later);
  EXPECT_TRUE(projectOutlineAsked("designated_far", {}));
  EXPECT_FALSE(projectOutlineAsked("height_limit", {{"use_district", "residential_1"}}));
  EXPECT_TRUE(projectOutlineAsked("height_limit", {{"use_district", "low_1"}}));
  EXPECT_FALSE(projectOutlineAsked("zone2_district", {{"zone_straddle", "one"}}));
  EXPECT_TRUE(projectOutlineAsked("zone2_district", {{"zone_straddle", "two"}}));
  int left = 0;
  const json outline = ok("project_outline");
  for (const auto& f : outline.at("fields")) {
    EXPECT_TRUE(f.contains("when"));
    left += f.contains("left");
  }
  EXPECT_GE(left, 8);
}

// 引違い by its half, 片開き by the whole, すべり出し left to the person by name; one undo step; the second time nothing is left to give.
TEST_F(BlankWalk5, TheVentilationIsGivenByTheFittings) {
  levels();
  const auto wall = ok("create_wall", {{"points", {{0, 0}, {8000, 0}}}, {"type", "exterior_siding"}, {"height", 2900}, {"base", 550}}).at("ids").at(0);
  const auto window = [&](double at, double width, double height, double sill, const char* type) {
    ok("place_openings", {{"host", wall}, {"at", {at, 0, 550 + sill + height / 2}}, {"width", width}, {"height", height}, {"sill", sill}, {"fitting", {{"type", type}}}});
  };
  window(1300, 1600, 1200, 900, "sliding_double");
  window(3400, 800, 2000, 0, "swing_single");
  window(5300, 600, 900, 900, "projected");
  const auto before = ventilationAreasToGive(m.document());
  ASSERT_EQ(before.size(), 3u);
  EXPECT_NEAR(before[0].m2, 0.96, 1e-9);
  EXPECT_NEAR(before[1].m2, 1.6, 1e-9);
  EXPECT_LT(before[2].m2, 0);
  const std::size_t steps = m.history().undoCount();
  const auto given = applyVentilationAreas(m);
  ASSERT_TRUE(given) << given.error();
  EXPECT_EQ(*given, 2);
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  const auto after = ventilationAreasToGive(m.document());
  ASSERT_EQ(after.size(), 1u);
  EXPECT_EQ(after[0].name, before[2].name);
}

// 法第56条・別表第三 (e-Gov 325AC0000000201): 第一種住居, 200 %: 20 m, 1.25; 隣地 20 m + 1.25; no 北側. 第一種低層: no 隣地, 北側 5 m.
TEST_F(BlankWalk5, TheSlantsAreProposedFromTheSite) {
  levels();
  site("residential_1");
  ok("create_wall", {{"points", {{2000, 3000}, {8000, 3000}}}, {"thickness", 120}, {"height", 3000}, {"justification", "center"}});
  const auto made = proposedHeightStudy(m.document(), 0);
  ASSERT_TRUE(made) << made.error();
  ASSERT_TRUE(made->study.road.has_value());
  EXPECT_NEAR(made->study.road->slope, 1.25, 1e-9);
  EXPECT_NEAR(made->study.road->range.applicationDistanceMm, 20000, 1e-6);
  EXPECT_NEAR(made->study.road->edgeHeightMm, 5000, 1e-6);  // 4 m x 1.25 over the road's centre at 0
  EXPECT_NEAR(made->study.road->range.buildingSetbackMm, 2940, 1.0);
  ASSERT_TRUE(made->study.neighbor.has_value());
  EXPECT_NEAR(made->study.neighbor->riseMm, 20000, 1e-6);
  EXPECT_FALSE(made->study.northRiseMm.has_value());
  // A balcony out over the road's side is a part of the building too: the setback is to it (the check beside it says so).
  const auto front = ok("create_wall", {{"points", {{2000, 4000}, {8000, 4000}}}, {"thickness", 120}, {"height", 2900}, {"base", 3450}}).at("ids").at(0);
  ok("create_balcony", {{"host", front}, {"at", {5000, 3000}}, {"width", 2730}, {"depth", 1820}, {"top", 3400}});
  const auto out = proposedHeightStudy(m.document(), 0);
  ASSERT_TRUE(out);
  EXPECT_LT(out->study.road->range.buildingSetbackMm, 2500);
  ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "架空"}});
  const auto low = proposedHeightStudy(m.document(), 0);
  ASSERT_TRUE(low);
  EXPECT_FALSE(low->study.neighbor.has_value());
  ASSERT_TRUE(low->study.northRiseMm.has_value());
  EXPECT_NEAR(*low->study.northRiseMm, 5000, 1e-9);
  // The study it makes is one the rest takes.
  HeightLimitStudy study = made->study;
  study.neighbor.reset();
  EXPECT_TRUE(heightLimitPreview(m.document(), study));
}

// Lane codereview21: the 高度地区 not answered is not 「指定なし」: it is told, not left out without a word.
TEST_F(BlankWalk5, AHeightDistrictNotGivenIsTold) {
  levels();
  site("residential_1");
  const auto told = [&] {
    const auto made = proposedHeightStudy(m.document(), 0);
    EXPECT_TRUE(made);
    return made && std::any_of(made->doubts.begin(), made->doubts.end(), [](const std::string& s) { return has(s, "高度地区"); });
  };
  EXPECT_FALSE(told());  // given as none
  ok("set_site_height_conditions", {{"zone", "residential_1"}, {"district", ""}, {"source", "架空"}});
  EXPECT_TRUE(told());
}

TEST_F(BlankWalk5, NoZoneNoProposal) {
  levels();
  const auto made = proposedHeightStudy(m.document(), 0);
  ASSERT_FALSE(made);
  EXPECT_TRUE(has(made.error(), "用途地域"));
}

// 告示第266号 1(2)ロ(イ), 木造軸組 6 地域; and the studs' 105 mm.
TEST_F(BlankWalk5, WhatAnInsulationNeedsIsTold) {
  EXPECT_NEAR(insulationNeeded(6, "wall", "fill", false), 2.2, 1e-9);
  EXPECT_NEAR(insulationNeeded(6, "slab", "fill", false), 2.2, 1e-9);
  EXPECT_NEAR(insulationNeeded(6, "slab", "fill", true), 3.3, 1e-9);
  EXPECT_NEAR(insulationNeeded(6, "roof", "fill", false), 4.6, 1e-9);
  EXPECT_LT(insulationNeeded(6, "roof", "inside", false), 0);
  EXPECT_LT(insulationNeeded(0, "roof", "fill", false), 0);
  levels();
  const auto wall = ok("create_wall", {{"points", {{0, 0}, {4000, 0}}}, {"type", "exterior_siding"}, {"height", 2900}, {"base", 550}}).at("ids").at(0);
  EXPECT_NEAR(insulationLayerDepth(m.document(), *m.document().find(wall.get<std::string>())), 105, 1e-6);
}

// A wall of 6 m with a lean-to over its last 3 m: the row, the stretch raised, the rest as it was; let go of, as before.
TEST_F(BlankWalk5, OnlyTheStretchUnderTheLeanToGoesUp) {
  levels();
  const auto wall = ok("create_wall", {{"points", {{0, 0}, {0, 6000}}}, {"type", "exterior_siding"}, {"height", 2900}, {"base", 550}}).at("ids").at(0).get<std::string>();
  const auto roof = ok("create_roof", {{"outline", json::array({{0, 3000}, {4000, 3000}, {4000, 6000}, {0, 6000}})}, {"kind", "shed"}, {"height", 3450},
                                       {"pitch", 2.5}, {"eave", 400}, {"gable_eave", 300}, {"fall", {0, 1}}})
                        .at("id").get<std::string>();
  const auto gaps = Modeler::wallsWithGapUnderRoof(m.document(), roof);
  ASSERT_EQ(gaps.size(), 1u);
  EXPECT_EQ(gaps[0], wall);
  const auto row = [&] {
    for (const PermitCheck& c : permitChecks(m.document(), 6))
      if (has(c.item, "壁と屋根のすき間")) return c.attention;
    return false;
  };
  EXPECT_TRUE(row());
  const double top = m.document().worldBounds(*m.document().find(wall)).CornerMax().Z();
  const Status s = m.fitWallsToRoof(gaps, roof);
  ASSERT_TRUE(s) << s.message();
  EXPECT_FALSE(row());
  const double raised = m.document().worldBounds(*m.document().find(wall)).CornerMax().Z();
  EXPECT_GT(raised, top + 300);
  EXPECT_LT(raised, top + 1200);
  ASSERT_TRUE(m.releaseWallsFromRoof({wall}));
  EXPECT_NEAR(m.document().worldBounds(*m.document().find(wall)).CornerMax().Z(), top, 1.0);
}

// The line across the middle of a wall runs out through an 掃き出し窓 of the wall across: which side is out is still known.
TEST_F(BlankWalk5, TheOutsideIsKnownAcrossALargeOpening) {
  levels();
  const auto walls = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2900}, {"base", 550}});
  const auto& ids = walls.at("ids");
  for (const auto& id : ids) ok("set_insulation", {{"ids", {id}}, {"material", "架空の断熱材"}, {"thickness_mm", 105}, {"conductivity", 0.038}, {"source", "架空"}});
  ok("place_openings", {{"at", {4000, 0, 550 + 1450}}, {"width", 2600}, {"height", 2880}, {"sill", 0}, {"fitting", {{"type", "sliding_double"}}}});
  ok("place_openings", {{"at", {4000, 6000, 550 + 1450}}, {"width", 2600}, {"height", 2880}, {"sill", 0}, {"fitting", {{"type", "sliding_double"}}}});
  const json inputs = ok("envelope_inputs");
  int rows = 0;
  for (const auto& p : inputs.at("parts")) {
    if (p.at("part") != "wall" && p.at("part") != "window") continue;
    ++rows;
    for (const auto& what : p.value("missing", json::array())) EXPECT_FALSE(has(what.get<std::string>(), "外側")) << p.dump().substr(0, 400);
  }
  EXPECT_GE(rows, 6);
}

// A long outer wall raised to the lean-to's roof at one end, with the upper storey's wall standing on it at its middle: a level line
// near its top starts inside that upper wall. Its outside is still told.
TEST_F(BlankWalk5, TheOutsideIsKnownUnderTheUpperStoreysWall) {
  levels();
  const auto ring = [&](double x, double base) {
    return ok("create_wall", {{"points", {{0, 0}, {x, 0}, {x, 6000}, {0, 6000}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2900}, {"base", base}}).at("ids");
  };
  const auto lower = ring(10000, 550);
  ring(7000, 3450);
  const auto roof = ok("create_roof", {{"outline", json::array({{10000, 0}, {10000, 6000}, {7000, 6000}, {7000, 0}})}, {"kind", "shed"}, {"height", 3450},
                                       {"pitch", 2.5}, {"eave", 400}, {"gable_eave", 300}, {"fall", {1, 0}}}).at("id").get<std::string>();
  const auto gaps = Modeler::wallsWithGapUnderRoof(m.document(), roof);
  ASSERT_EQ(gaps.size(), 2u);
  ASSERT_TRUE(m.fitWallsToRoof(gaps, roof));
  double high = 0;
  for (const auto& id : lower) high = std::max(high, m.document().worldBounds(*m.document().find(id.get<std::string>())).CornerMax().Z());
  ASSERT_GT(high, 3650);
  ASSERT_LT(high, 4600);
  const json inputs = ok("envelope_inputs");
  for (const auto& p : inputs.at("parts"))
    for (const auto& what : p.value("missing", json::array())) EXPECT_FALSE(has(what.get<std::string>(), "外側")) << p.dump().substr(0, 400);
}
