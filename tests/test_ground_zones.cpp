// A4-1 (docs/lanes/ground-zones.md): the ground level per part the designer divides the building into, where the
// contact positions differ by more than 3 m (建築基準法施行令 第2条第2項).
#include <gtest/gtest.h>

#include <algorithm>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/GroundLevel.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using nlohmann::json;

namespace {

// A 10 m x 6 m contact perimeter on a slope rising 5 m to the north: P1 (1000,1000) 0, P2 (11000,1000) 0,
// P3 (11000,7000) 5000, P4 (1000,7000) 5000 (mm from the datum). The whole range is 5 m.
struct Slope {
  doc::Modeler m;
  api::CommandApi api{m};
  std::string contact;

  json run(const json& command) {
    const auto r = json::parse(api.execute(command.dump()));
    return r;
  }
  json ok(const json& command) {
    const auto r = run(command);
    EXPECT_TRUE(r.value("ok", false)) << r.dump();
    return r.value("result", json::object());
  }
  void setUp() {
    const auto site = m.createRectangle(geom::SketchPlane::ground(), 14000, 10000);
    ASSERT_TRUE(site);
    ASSERT_TRUE(m.setSiteBoundary(doc::SiteBoundary{*site, "Survey"}));
    const auto c = m.createPolyline({gp_Pnt(1000, 1000, 0), gp_Pnt(11000, 1000, 0), gp_Pnt(11000, 7000, 0),
                                     gp_Pnt(1000, 7000, 0), gp_Pnt(1000, 1000, 0)});
    ASSERT_TRUE(c);
    contact = *c;
  }
  json ground(const json& zones = nullptr, double north = 5000) {
    json args = {{"outline", contact},
                 {"datum", "BM"},
                 {"source", "Synthetic survey"},
                 {"samples", {{1000, 1000, 0}, {11000, 1000, 0}, {11000, 7000, north}, {1000, 7000, north}}}};
    if (!zones.is_null()) args["zones"] = zones;
    return json{{"command", "set_site_ground"}, {"args", args}};
  }
  json table() { return ok({{"command", "ground_level_table"}, {"args", json::object()}}); }
};

// Divided by an east-west line at Y 4000: 南 runs from P4+3000 (on P4-P1, 3000 mm from P4) round by P1 and P2 to
// P2+3000; 北 the rest. Heights at the cut points are 2500 (each edge a straight line between its points).
json twoParts() {
  return json::array({{{"name", "南"}, {"spans", json::array({json::array({"P4+3000", "P2+3000"})})}},
                      {{"name", "北"}, {"spans", json::array({json::array({json::array({11000, 4000}), json::array({1000, 4000})})})}}});
}

}  // namespace

TEST(GroundZones, EachPartWithin3mGetsItsOwnLevel) {
  Slope s;
  s.setUp();
  s.ok(s.ground(twoParts()));
  const auto t = s.table();
  EXPECT_EQ(t["state"], "区分ごとに算出");
  ASSERT_TRUE(t.contains("zones"));
  ASSERT_EQ(t["zones"].size(), 2u);
  const auto& south = t["zones"][0];
  EXPECT_EQ(south["name"], "南");
  EXPECT_EQ(south["state"], "算出");
  // 3000 x 1250 + 10000 x 0 + 3000 x 1250 = 7.5 m², 16 m -> +0.46875 m.
  EXPECT_NEAR(south["length_m"].get<double>(), 16.0, 1e-9);
  EXPECT_NEAR(south["level_m"].get<double>(), 0.46875, 1e-9);
  EXPECT_NEAR(south["range_m"].get<double>(), 2.5, 1e-9);
  const auto& north = t["zones"][1];
  EXPECT_EQ(north["state"], "算出");
  // 3000 x 3750 + 10000 x 5000 + 3000 x 3750 = 72.5 m², 16 m -> +4.53125 m.
  EXPECT_NEAR(north["level_m"].get<double>(), 4.53125, 1e-9);
  EXPECT_EQ(north["spans"][0], "P2+3000–P4+3000");
  // The whole average stays as a reference.
  EXPECT_NEAR(t["level_m"].get<double>(), 2.5, 1e-9);
  // The table: each part's rows and its own formula in the notes.
  const auto& rows = t["rows"];
  EXPECT_TRUE(std::any_of(rows.begin(), rows.end(), [](const json& r) { return r[0] == "南 計" && r[5] == "7.500"; }));
  EXPECT_TRUE(std::any_of(rows.begin(), rows.end(), [](const json& r) { return r[0] == "南：P4+3000–P1" && r[2] == "2.500"; }));
  const auto notes = t["notes"].dump();
  EXPECT_NE(notes.find("区分 南：地盤面"), std::string::npos) << notes;
  EXPECT_NE(notes.find("+0.469 m"), std::string::npos) << notes;
  EXPECT_NE(notes.find("+4.531 m"), std::string::npos) << notes;
  EXPECT_NE(notes.find("区分の境"), std::string::npos) << notes;
  // The core study agrees with the API.
  const auto study = doc::groundLevelStudy(s.m.document());
  ASSERT_EQ(study.zones.size(), 2u);
  EXPECT_NEAR(study.zones[0].levelMm(), 468.75, 1e-9);
}

TEST(GroundZones, APartOver3mIsSaidSo) {
  Slope s;
  s.setUp();
  // Cut at P2 and P4: 南 = P4-P1-P2 (5000 -> 0 -> 0), 北 = P2-P3-P4 (0 -> 5000 -> 5000).
  const json zones = json::array({{{"name", "南"}, {"spans", json::array({json::array({"P4", "P2"})})}},
                                  {{"name", "北"}, {"spans", json::array({json::array({"P2", "P4"})})}}});
  s.ok(s.ground(zones));
  const auto t = s.table();
  EXPECT_EQ(t["state"], "区分の高低差が 3 m を超える");
  EXPECT_EQ(t["zones"][0]["state"], "区分の高低差が 3 m を超える");
  EXPECT_FALSE(t["zones"][0].contains("level_m"));
  const auto notes = t["notes"].dump();
  EXPECT_NE(notes.find("区分の高低差が 3 m を超える"), std::string::npos) << notes;
}

TEST(GroundZones, ThreePartsWithAMiddlePartOfTwoSpans) {
  Slope s;
  s.setUp();
  // Two lines across, at Y 3000 and Y 5000: the middle part touches the ground on the east and the west side.
  const json zones = json::array(
      {{{"name", "A"}, {"spans", json::array({json::array({"P4+4000", "P2+2000"})})}},
       {{"name", "B"}, {"spans", json::array({json::array({"P2+2000", "P2+4000"}), json::array({"P4+2000", "P4+4000"})})}},
       {{"name", "C"}, {"spans", json::array({json::array({"P2+4000", "P4+2000"})})}}});
  s.ok(s.ground(zones));
  const auto t = s.table();
  EXPECT_EQ(t["state"], "区分ごとに算出");
  ASSERT_EQ(t["zones"].size(), 3u);
  // B: 2 m at 1667..3333 on each side: average 2500.
  EXPECT_NEAR(t["zones"][1]["level_m"].get<double>(), 2.5, 1e-9);
  EXPECT_NEAR(t["zones"][1]["length_m"].get<double>(), 4.0, 1e-9);
}

TEST(GroundZones, PartsMustCoverThePerimeterOnce) {
  Slope s;
  s.setUp();
  s.ok(s.ground());
  // A gap: nothing between P2+3000 and P3.
  const json gap = json::array({{{"name", "南"}, {"spans", json::array({json::array({"P4+3000", "P2+3000"})})}},
                                {{"name", "北"}, {"spans", json::array({json::array({"P3", "P4+3000"})})}}});
  auto r = s.run(s.ground(gap));
  EXPECT_FALSE(r.value("ok", true));
  EXPECT_NE(r.dump().find("区分"), std::string::npos) << r.dump();
  // An overlap.
  const json overlap = json::array({{{"name", "南"}, {"spans", json::array({json::array({"P4+3000", "P3"})})}},
                                    {{"name", "北"}, {"spans", json::array({json::array({"P2+3000", "P4+3000"})})}}});
  EXPECT_FALSE(s.run(s.ground(overlap)).value("ok", true));
  // A point off the perimeter.
  const json off = json::array(
      {{{"name", "南"}, {"spans", json::array({json::array({json::array({5000, 4000}), "P2+3000"})})}},
       {{"name", "北"}, {"spans", json::array({json::array({"P2+3000", json::array({5000, 4000})})})}}});
  EXPECT_FALSE(s.run(s.ground(off)).value("ok", true));
  // Nothing changed: no parts.
  EXPECT_EQ(s.table()["state"], "区分が必要");
}

TEST(GroundZones, SetSeparatelyKeptOnSaveAndUndone) {
  Slope s;
  s.setUp();
  s.ok(s.ground());
  EXPECT_EQ(s.table()["state"], "区分が必要");
  s.ok({{"command", "set_ground_zones"}, {"args", {{"zones", twoParts()}}}});
  EXPECT_EQ(s.table()["state"], "区分ごとに算出");
  {
    doc::Document restored;
    ASSERT_TRUE(doc::deserializeDocument(doc::serializeDocument(s.m.document()), restored));
    EXPECT_EQ(doc::groundLevelStudy(restored).state, "区分ごとに算出");
    ASSERT_TRUE(restored.settings().siteBoundary && restored.settings().siteBoundary->ground);
    EXPECT_EQ(restored.settings().siteBoundary->ground->zones, s.m.document().settings().siteBoundary->ground->zones);
  }
  // The heights again without zones: the parts that still fit are kept (nothing changes, no undo step).
  s.ok(s.ground());
  EXPECT_EQ(s.table()["state"], "区分ごとに算出");
  ASSERT_TRUE(s.m.undo());
  EXPECT_EQ(s.table()["state"], "区分が必要");
  // Clear.
  s.ok({{"command", "set_ground_zones"}, {"args", {{"zones", twoParts()}}}});
  s.ok({{"command", "set_ground_zones"}, {"args", {{"clear", true}}}});
  EXPECT_EQ(s.table()["state"], "区分が必要");
}

TEST(GroundZones, UnderThreeMetresOneLevelAndTheZonesUnused) {
  Slope s;
  s.setUp();
  s.ok(s.ground(twoParts(), 2000));
  const auto t = s.table();
  EXPECT_EQ(t["state"], "算出");
  EXPECT_NEAR(t["level_m"].get<double>(), 1.0, 1e-9);
  EXPECT_NE(t["notes"].dump().find("区分は使っていません"), std::string::npos) << t["notes"].dump();
}

TEST(GroundZones, HeightChecksSayNotEvaluated) {
  Slope s;
  s.setUp();
  s.ok(s.ground(twoParts()));
  const auto checks = s.ok({{"command", "permit_checks"}, {"args", {{"stage", 10}}}});
  const auto& rows = checks["rows"];
  const auto row = std::find_if(rows.begin(), rows.end(), [](const json& r) { return r["item"] == "区分ごとの地盤面"; });
  ASSERT_NE(row, rows.end()) << checks.dump();
  EXPECT_EQ((*row)["state"], "未評価");
  EXPECT_NE((*row)["details"].get<std::string>().find("南"), std::string::npos);
}
