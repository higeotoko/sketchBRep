// docs/lanes/height2.md (A4-3 の (1)(2)): the zones of 令132条 on a corner site and the road slant run per zone, and
// whether the building is under the 日影規制 (法56条の2) from the region's ordinance and the measured heights.
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/RoadZones.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/draw/Drawing.h"

using json = nlohmann::json;
using namespace sbr;

namespace {
// The site of example F: 18 m x 14 m from (-3000, -3500), a 6 m road south and a 4.5 m road east.
struct Height2 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  doc::ObjectId outline;
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  std::string fails(const std::string& command, json args) {
    json r = call(command, args);
    EXPECT_FALSE(r.value("ok", true)) << command << ": " << r.dump();
    return r.value("error", std::string());
  }
  void site(bool twoRoads = true) {
    const auto made = m.createPolygon({gp_Pnt(-3000, -3500, 0), gp_Pnt(15000, -3500, 0), gp_Pnt(15000, 10500, 0),
                                       gp_Pnt(-3000, 10500, 0)},
                                      "敷地");
    ASSERT_TRUE(made);
    outline = *made;
    ASSERT_TRUE(m.setSiteBoundary(doc::SiteBoundary{outline, "架空の地積測量図"}));
    ok("set_site_road", {{"start", {-3000, -3500, 0}}, {"end", {15000, -3500, 0}}, {"kind", "法42条1項1号道路"},
                         {"width_m", 6.0}, {"source", "架空"}});
    if (twoRoads)
      ok("set_site_road", {{"start", {15000, -3500, 0}}, {"end", {15000, 10500, 0}}, {"kind", "法42条1項1号道路（東）"},
                           {"width_m", 4.5}, {"source", "架空"}, {"another", true}});
  }
  void study(json extra = json::object()) {
    json a{{"ground_z", 0}, {"road", {{"edge_z", 6000 * 1.25}, {"slope", 1.25}, {"width_m", 6}, {"distance_m", 20}}}};
    for (const auto& [k, v] : extra.items()) a[k] = v;
    ok("set_height_study", a);
  }
  std::string box(double x, double y, double w, double d, double h) {
    return ok("create_box", {{"origin", {x, y, 0}}, {"width", w}, {"depth", d}, {"height", h}})["id"];
  }
  std::optional<doc::CombinedHeightPartRow> compared(const std::string& id) {
    const auto s = doc::savedHeightStudy(m.document());
    if (!s) return std::nullopt;
    const auto c = doc::compareCombinedHeight(m.document(), *s, {id});
    EXPECT_TRUE(c) << c.error();
    if (!c || c->rows.empty()) return std::nullopt;
    return c->rows.front();
  }
};
std::optional<doc::PermitCheck> row(const std::vector<doc::PermitCheck>& rows, const std::string& item) {
  const auto it = std::find_if(rows.begin(), rows.end(), [&](const auto& r) { return r.item == item; });
  return it == rows.end() ? std::nullopt : std::optional<doc::PermitCheck>(*it);
}
}  // namespace

// 令132条1項: within 2 x 6 m of the south road, and over 10 m from the east road's centre line, both roads at 6 m;
// 同3項: the corner beyond, only the east road at its own 4.5 m.
TEST_F(Height2, CornerSiteIsCutIntoTheZonesOf132) {
  site();
  study();
  const auto s = doc::savedHeightStudy(m.document());
  ASSERT_TRUE(s);
  const auto z = doc::roadZoning(m.document(), *s);
  ASSERT_TRUE(z) << z.error();
  ASSERT_EQ(z->roads.size(), 2u);
  EXPECT_EQ(z->roads[0].name, "道路1（南）");
  EXPECT_EQ(z->roads[1].name, "道路2（東）");
  EXPECT_EQ(z->reference, 0u);
  ASSERT_EQ(z->areas.size(), 2u);
  EXPECT_EQ(z->areas[0].name, "区域A（令132条1項）");
  EXPECT_NEAR(z->areas[0].areaMm2 / 1e6, 252.0 - 15.5, 0.01);
  EXPECT_NE(z->areas[0].uses.find("道路2（東） 6.0 m（4.5 m を広い方の幅員とみなす）"), std::string::npos) << z->areas[0].uses;
  EXPECT_EQ(z->areas[1].name, "区域B（令132条3項）");
  EXPECT_NEAR(z->areas[1].areaMm2 / 1e6, 7.75 * 2.0, 0.01);  // x 7,250〜15,000 (east centre within 10 m), y 8,500〜10,500
  EXPECT_EQ(z->areas[1].uses, "道路2（東） 4.5 m");
  // The level of road 2 was not given: road 1's, to be confirmed.
  ASSERT_EQ(z->reviews.size(), 1u);
  EXPECT_NE(z->reviews[0].find("道路2（東）の路面の中心の高さ"), std::string::npos);
  // Only the border of A and B is drawn: x = 7,250 from y 8,500 up, and y = 8,500 from x 7,250 east (the 2 x 4.5 m
  // line, x = 6,000, cuts no zone in two).
  ASSERT_EQ(z->lines.size(), 2u);
  for (const auto& l : z->lines) EXPECT_NEAR(l[0].Distance(l[1]), l[0].X() == l[1].X() ? 2000 : 7750, 60);
}

// The composite limit: in zone A the east road (taken as 6 m) controls near the east; in zone B the east road at its
// own 4.5 m, the south road no longer counting.
TEST_F(Height2, TheRoadSlantRunsPerZoneAndTheLowestWins) {
  site();
  study();
  // Zone A, x 11,000〜13,000 (east station 2,000〜4,000), y −1,000〜1,000 (south 2,500〜4,500): the east road at 6 m,
  // 1.25 × (2,000 + 6,000) = 10,000 (the south road alone gave 1.25 × (2,500 + 6,000) = 10,625).
  const auto a = compared(box(11000, -1000, 2000, 2000, 10500));
  ASSERT_TRUE(a);
  ASSERT_TRUE(a->excessMm);
  EXPECT_NEAR(*a->excessMm, 500, 1);
  ASSERT_TRUE(a->controllingSource);
  EXPECT_EQ(*a->controllingSource, doc::HeightLimitSource::Road);
  // Zone B, x 12,500〜13,500 (east 1,500〜2,500), y 9,000〜10,000: the east road at 4.5 m, 1.25 × (1,500 + 4,500) = 7,500.
  const auto b = compared(box(12500, 9000, 1000, 1000, 8000));
  ASSERT_TRUE(b);
  ASSERT_TRUE(b->excessMm);
  EXPECT_NEAR(*b->excessMm, 500, 1);
  // The preview carries the zones for the 3D view.
  const auto preview = doc::heightLimitPreview(m.document(), *doc::savedHeightStudy(m.document()));
  ASSERT_TRUE(preview) << preview.error();
  ASSERT_EQ(preview->roadZones.size(), 2u);
  EXPECT_EQ(preview->roadZoneNames[0].rfind("区域A（令132条1項）", 0), 0u);
}

// One road: the study is as before (no zones), and the row of two roads is not there.
TEST_F(Height2, OneRoadStaysAsItWas) {
  site(false);
  study();
  const auto preview = doc::heightLimitPreview(m.document(), *doc::savedHeightStudy(m.document()));
  ASSERT_TRUE(preview);
  EXPECT_TRUE(preview->roadZones.empty());
  // x 11,000〜13,000, y −1,000〜1,000: the south road, 1.25 × (2,500 + 6,000) = 10,625.
  const auto a = compared(box(11000, -1000, 2000, 2000, 10500));
  ASSERT_TRUE(a && a->excessMm);
  EXPECT_NEAR(*a->excessMm, -125, 1);
  EXPECT_FALSE(row(doc::permitElevationChecks(m.document()), doc::kRoadZonesCheckItem));
  EXPECT_FALSE(ok("road_zones")["zoned"].get<bool>());
}

// Stage 10's row: 未入力 without a study, then the zones; the parts over the zoned road slant selected; the per-road
// figures from the AI (set_height_study roads) kept when the other limits are set again.
TEST_F(Height2, StageTenRowAndTheAiSeeTheSame) {
  site();
  auto c = row(doc::permitElevationChecks(m.document()), doc::kRoadZonesCheckItem);
  ASSERT_TRUE(c);
  EXPECT_EQ(c->state, "未入力");
  study();
  const std::string over = box(12500, 9000, 1000, 1000, 8000);
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}}}, {"thickness", 120}, {"height", 3000}});
  c = row(doc::permitElevationChecks(m.document()), doc::kRoadZonesCheckItem);
  ASSERT_TRUE(c);
  // The box is no wall: only walls and roofs are compared. The level of road 2 is to be confirmed.
  EXPECT_EQ(c->state, "要確認") << c->details;
  EXPECT_NE(c->details.find("区域A（令132条1項）"), std::string::npos) << c->details;
  EXPECT_NE(c->details.find("区域B（令132条3項）"), std::string::npos);
  ok("set_attribute", {{"ids", {over}}, {"key", "kind"}, {"value", "wall"}});
  ok("set_height_study", {{"ground_z", 0}, {"road", {{"edge_z", 7500}, {"slope", 1.25}, {"width_m", 6}, {"distance_m", 20}}},
                          {"roads", {{{"road", 2}, {"road_z", 0}, {"setback_m", 0}}}}});
  c = row(doc::permitElevationChecks(m.document()), doc::kRoadZonesCheckItem);
  ASSERT_TRUE(c);
  EXPECT_EQ(c->state, "超過") << c->details;
  EXPECT_EQ(c->targets, std::vector<doc::ObjectId>{over});
  // The same for the AI.
  const json zones = ok("road_zones");
  EXPECT_TRUE(zones["zoned"].get<bool>());
  ASSERT_EQ(zones["areas"].size(), 2u);
  EXPECT_EQ(zones["areas"][1]["article"], 3);
  EXPECT_EQ(zones["roads"][1]["road_z_given"], true);
  EXPECT_EQ(zones["check"]["state"], "超過");
  EXPECT_EQ(zones["check"]["targets"][0], over);
  // Setting the study again without 'roads' keeps them; a bad road is refused and nothing changes.
  study({{"north_rise_m", 10}});
  EXPECT_EQ(ok("height_study")["stored"]["roads"].size(), 1u);
  EXPECT_NE(fails("set_height_study", {{"road", {{"edge_z", 7500}, {"slope", 1.25}, {"width_m", 6}, {"distance_m", 20}}},
                                       {"roads", {{{"road", 3}}}}})
                .find("道路 3 はありません"),
            std::string::npos);
  EXPECT_EQ(ok("height_study")["stored"]["roads"].size(), 1u);
}

// 令134条2項 (an option): a park across the east road; the zone of 1項 is measured from it.
TEST_F(Height2, Article134TwoIsTheDesignersChoice) {
  site();
  study({{"roads", {{{"road", 2}, {"road_z", 0}, {"park_m", 10}}}}, {"park_134", true}});
  const auto z = doc::roadZoning(m.document(), *doc::savedHeightStudy(m.document()));
  ASSERT_TRUE(z) << z.error();
  EXPECT_TRUE(z->park134);
  EXPECT_EQ(z->reference, 1u);
  ASSERT_FALSE(z->areas.empty());
  EXPECT_EQ(z->areas[0].name, "区域A（令134条2項）");
  // 2 x (4.5 + 10) = 29 m from the east road covers the whole 18 m site: one zone, every road at 4.5 m and the park.
  EXPECT_EQ(z->areas.size(), 1u);
  EXPECT_NE(z->areas[0].uses.find("公園など 10.0 m"), std::string::npos) << z->areas[0].uses;
}

// The site plan draws the zones' lines and names.
TEST_F(Height2, SitePlanShowsTheZones) {
  site();
  study();
  const auto plan = draw::makeView(m.document(), draw::sitePlanView());
  ASSERT_TRUE(plan);
  const bool named = std::any_of(plan->items.begin(), plan->items.end(),
                                 [](const auto& i) { return i.text.find("区域B（令132条3項）") != std::string::npos; });
  EXPECT_TRUE(named);
}

// docs/lanes/heightstale.md (docs/417 A2): widening road 1 from 6 m to 8 m after the study was kept: the study is not
// used with its old 6 m; stage 10's rows, road_zones, height_study and the site plan say the road changed and where
// to open it again. Saved again: current; road 2 changed and back: stale, then current.
TEST_F(Height2, ChangingARoadMakesTheKeptStudyStale) {
  site();
  study();
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}}}, {"thickness", 120}, {"height", 3000}});
  EXPECT_EQ(doc::heightStudyStatus(m.document()).state, doc::HeightStudyState::Current);
  const auto before = row(doc::permitElevationChecks(m.document()), "高さ制限との照合");
  ASSERT_TRUE(before);
  EXPECT_NE(before->state, "条件変更") << before->details;
  EXPECT_NE(before->state, "未入力") << before->details;
  EXPECT_EQ(ok("height_study")["state"], "current");

  ok("set_site_road", {{"start", {-3000, -3500, 0}}, {"end", {15000, -3500, 0}}, {"kind", "法42条1項1号道路"},
                       {"width_m", 8.0}, {"source", "架空"}});
  const auto status = doc::heightStudyStatus(m.document());
  EXPECT_EQ(status.state, doc::HeightStudyState::RoadChanged);
  ASSERT_EQ(status.changes.size(), 1u);
  EXPECT_EQ(status.changes[0], "道路1 の幅員 6.00 m → 8.00 m");
  EXPECT_NE(status.issue.find("道路の条件が変わりました"), std::string::npos);
  EXPECT_NE(status.issue.find("合成する条件を選ぶ"), std::string::npos) << status.issue;  // where to open it again
  EXPECT_FALSE(doc::savedHeightStudy(m.document()));
  const auto rows = doc::permitElevationChecks(m.document());
  for (const std::string item : {std::string("高さ制限との照合"), std::string(doc::kRoadZonesCheckItem)}) {
    const auto c = row(rows, item);
    ASSERT_TRUE(c) << item;
    EXPECT_EQ(c->state, "条件変更") << item;
    EXPECT_NE(c->details.find("道路1 の幅員 6.00 m → 8.00 m"), std::string::npos) << c->details;
    EXPECT_TRUE(c->attention);
  }
  EXPECT_TRUE(doc::sitePlanTitle(m.document()).study);  // not "配置図" while the heights are not checked
  const json zones = ok("road_zones");
  EXPECT_FALSE(zones["zoned"].get<bool>());
  EXPECT_EQ(zones["study_state"], "road_changed");
  EXPECT_EQ(zones["check"]["state"], "条件変更");
  EXPECT_NE(zones["reason"].get<std::string>().find("道路の条件が変わりました"), std::string::npos);
  const json kept = ok("height_study");
  EXPECT_FALSE(kept["current"].get<bool>());
  EXPECT_EQ(kept["state"], "road_changed");
  EXPECT_EQ(kept["changes"][0], "道路1 の幅員 6.00 m → 8.00 m");
  const auto plan = draw::makeView(m.document(), draw::sitePlanView());
  ASSERT_TRUE(plan);
  const auto has = [&](const std::string& text) {
    return std::any_of(plan->items.begin(), plan->items.end(), [&](const auto& i) { return i.text.find(text) != std::string::npos; });
  };
  EXPECT_FALSE(has("区域A"));
  EXPECT_TRUE(std::any_of(plan->calculationNotes.begin(), plan->calculationNotes.end(),
                          [](const std::string& n) { return n.find("道路の条件が変わりました") != std::string::npos; }));
  // To open again: the kept figures with road 1 at its width now.
  const auto reopen = doc::heightStudyToReopen(m.document());
  ASSERT_TRUE(reopen && reopen->road);
  EXPECT_DOUBLE_EQ(reopen->road->range.roadWidthMm, 8000);

  // Saved again for the 8 m road (as the dialog or the AI does): current, the zones at 8 m.
  ok("set_height_study", {{"ground_z", 0}, {"road", {{"edge_z", 10000}, {"slope", 1.25}, {"width_m", 8}, {"distance_m", 20}}}});
  EXPECT_EQ(doc::heightStudyStatus(m.document()).state, doc::HeightStudyState::Current);
  const json again = ok("road_zones");
  EXPECT_TRUE(again["zoned"].get<bool>());
  EXPECT_DOUBLE_EQ(again["roads"][0]["width_m"].get<double>(), 8.0);

  // Road 2 narrowed: the record of the roads tells it too; widened back: current.
  ok("set_site_road", {{"start", {15000, -3500, 0}}, {"end", {15000, 10500, 0}}, {"kind", "法42条1項1号道路（東）"},
                       {"width_m", 4.0}, {"source", "架空"}, {"another", true}});
  EXPECT_EQ(doc::heightStudyStatus(m.document()).changes, std::vector<std::string>{"道路2 の幅員 4.50 m → 4.00 m"});
  ok("set_site_road", {{"start", {15000, -3500, 0}}, {"end", {15000, 10500, 0}}, {"kind", "法42条1項1号道路（東）"},
                       {"width_m", 4.5}, {"source", "架空"}, {"another", true}});
  EXPECT_EQ(doc::heightStudyStatus(m.document()).state, doc::HeightStudyState::Current);
}

// A study kept before this lane (no record of the roads, as the distributed examples E, F and G): read as before
// while road 1 is the width of its road slant; road 2 changed: still current (its width is read from the road as it
// is now, as before); road 1 changed: stale.
TEST_F(Height2, AStudyKeptBeforeTheRoadRecordReadsAsBefore) {
  site();
  study({{"roads", {{{"road", 2}, {"road_z", 0}}}}});
  auto j = json::parse(m.document().settings().heightStudy);
  ASSERT_TRUE(j.contains("site_roads"));
  j.erase("site_roads");
  ASSERT_TRUE(m.setHeightStudyText(j.dump()));
  EXPECT_EQ(doc::heightStudyStatus(m.document()).state, doc::HeightStudyState::Current);
  ASSERT_TRUE(doc::savedHeightStudy(m.document()));
  EXPECT_TRUE(ok("road_zones")["zoned"].get<bool>());

  ok("set_site_road", {{"start", {15000, -3500, 0}}, {"end", {15000, 10500, 0}}, {"kind", "法42条1項1号道路（東）"},
                       {"width_m", 5.0}, {"source", "架空"}, {"another", true}});
  EXPECT_EQ(doc::heightStudyStatus(m.document()).state, doc::HeightStudyState::Current);

  ok("set_site_road", {{"start", {-3000, -3500, 0}}, {"end", {15000, -3500, 0}}, {"kind", "法42条1項1号道路"},
                       {"width_m", 8.0}, {"source", "架空"}});
  const auto status = doc::heightStudyStatus(m.document());
  EXPECT_EQ(status.state, doc::HeightStudyState::RoadChanged);
  EXPECT_EQ(status.changes, std::vector<std::string>{"道路1 の幅員 6.00 m（高さの検討）→ 8.00 m（道路・接道情報）"});
  // set_height_study without 'roads' keeps the figures per road typed before.
  ok("set_height_study", {{"ground_z", 0}, {"road", {{"edge_z", 10000}, {"slope", 1.25}, {"width_m", 8}, {"distance_m", 20}}}});
  EXPECT_EQ(ok("height_study")["stored"]["roads"].size(), 1u);
  EXPECT_EQ(ok("height_study")["state"], "current");
}

// The site itself changed (the study typed for another outline): stage 10 says so instead of 未入力.
TEST_F(Height2, AnotherSiteIsToldToo) {
  site(false);
  study();
  auto j = json::parse(m.document().settings().heightStudy);
  j["site"]["points"][0][0] = -2000.0;
  ASSERT_TRUE(m.setHeightStudyText(j.dump()));
  EXPECT_EQ(doc::heightStudyStatus(m.document()).state, doc::HeightStudyState::SiteChanged);
  const auto c = row(doc::permitElevationChecks(m.document()), "高さ制限との照合");
  ASSERT_TRUE(c);
  EXPECT_EQ(c->state, "条件変更");
  EXPECT_NE(c->details.find("敷地の条件"), std::string::npos);
  EXPECT_FALSE(doc::heightStudyToReopen(m.document()));
}

namespace {
struct Shadow : Height2 {
  void building(double eave, double top) {
    ASSERT_TRUE(m.setLevels({{"", "GL", 0}, {"", "1FL", 500}, {"", "2FL", 3400}}));
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 150}, {"height", eave}});
    if (top > eave)  // a part over the eaves (as a roof's ridge)
      ok("set_attribute", {{"ids", {box(3000, 2000, 1000, 1000, top)}}, {"key", "kind"}, {"value", "roof"}});
  }
  doc::ShadowRegulationResult check() { return doc::shadowRegulationCheck(m.document()); }
};
}  // namespace

// 軒の高さ ≦ 7 m, 2 storeys, 高さ ≦ 10 m: 対象外 wherever the site is (no ordinance needed).
TEST_F(Shadow, AnOrdinaryTwoStoreyHouseIsOutWhateverTheRegion) {
  site(false);
  building(6400, 9200);
  const auto r = check();
  EXPECT_EQ(r.result, "対象外");
  EXPECT_NE(r.summary.find("軒の高さ 6.40 m ≦ 7 m"), std::string::npos) << r.summary;
  EXPECT_NE(r.summary.find("地域・条例によらず"), std::string::npos);
  EXPECT_EQ(r.measure.storeys, 2);
  const auto c = row(doc::permitElevationChecks(m.document()), doc::kShadowCheckItem);
  ASSERT_TRUE(c);
  EXPECT_EQ(c->state, "対象外");
  EXPECT_FALSE(c->attention);
}

// 横浜市・第一種低層・軒の高さ 7.5 m: the 容積率 decides the row; with it, 対象 at (一) and 1.5 m.
TEST_F(Shadow, YokohamaLowRiseWithHighEavesIsInOnceTheRatioIsGiven) {
  site(false);
  ASSERT_TRUE(m.setProjectOutline({{"address", "横浜市架空区1-2-3"}}));
  ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "架空"}});
  building(7500, 9500);
  auto r = check();
  EXPECT_EQ(r.result, "要確認");
  EXPECT_EQ(r.fix, "shadow_conditions");
  ASSERT_FALSE(r.missing.empty());
  EXPECT_NE(r.missing[0].find("容積率"), std::string::npos);
  const json after = ok("set_shadow_conditions", {{"far", 100}, {"source", "架空の都市計画図"}});
  EXPECT_EQ(after["result"], "対象");
  EXPECT_EQ(after["item"], 1);
  EXPECT_DOUBLE_EQ(after["plane_m"].get<double>(), 1.5);
  EXPECT_NE(after["hours"].get<std::string>().find("5 m 超 10 m 以内 3 時間、10 m 超 2 時間"), std::string::npos);
  EXPECT_NE(after["ordinance"].get<std::string>().find("横浜市建築基準条例 第4条の4"), std::string::npos);
  const auto c = row(doc::permitElevationChecks(m.document()), doc::kShadowCheckItem);
  ASSERT_TRUE(c);
  EXPECT_EQ(c->state, "対象（日影図は未評価）");
  EXPECT_NE(c->details.find("等時間日影図"), std::string::npos);
  EXPECT_FALSE(c->targets.empty());  // the wall that gives the eaves
  // 容積率 120 % is in no row: the site is out of the 対象区域, and 9.5 m is not over 10 m.
  ok("set_shadow_conditions", {{"far", 120}});
  r = check();
  EXPECT_EQ(r.result, "対象外");
  // One undo step: back to 100 %.
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(doc::shadowConditions(m.document()).farPercent, 100);
}

// 横浜市・第一種中高層・軒 8 m・高さ 9.5 m: ロ (高さ 10 m 超) only, 対象外.
TEST_F(Shadow, MidHighZonesLookAtTheHeightOnly) {
  site(false);
  ASSERT_TRUE(m.setProjectOutline({{"address", "横浜市架空区1-2-3"}}));
  ok("set_site_height_conditions", {{"zone", "mid_high_1"}, {"district", "none"}, {"source", "架空"}});
  ok("set_shadow_conditions", {{"far", 200}});
  building(8000, 9500);
  const auto r = check();
  EXPECT_EQ(r.result, "対象外");
  EXPECT_EQ(r.building, "ro");
  EXPECT_EQ(r.item, 2);
  EXPECT_DOUBLE_EQ(r.planeM, 4.0);
}

// 世田谷区（東京都の条例）: the height district's class from the region's codes; 別表第三 35の項 (区の全域) changes the
// 号; 別表第五 6の項 (南烏山五丁目) is the person's answer.
TEST_F(Shadow, SetagayaUsesTokyosTableAndItsExceptions) {
  site(false);
  ASSERT_TRUE(m.setProjectOutline({{"address", "東京都世田谷区架空町1-2-3"}}));
  ok("set_site_height_conditions", {{"zone", "mid_high_1"}, {"district", "setagaya_2"}, {"source", "架空"}});
  ok("set_shadow_conditions", {{"far", 300}});
  building(9000, 12000);
  auto r = check();
  EXPECT_EQ(r.result, "対象");
  EXPECT_EQ(r.item, 2);  // 別表第一 (一) → 35の項 (二)
  EXPECT_DOUBLE_EQ(r.planeM, 4.0);
  ASSERT_FALSE(r.candidates.empty());
  EXPECT_EQ(r.candidates[0].article, "別表第三 35の項");
  // A neighbourhood commercial zone at 300 % with no height district has no row of 別表第一: 別表第五 6の項 may add it.
  ok("set_site_height_conditions", {{"zone", "neighborhood_commercial"}, {"district", "none"}, {"source", "架空"}});
  r = check();
  EXPECT_EQ(r.result, "要確認") << r.summary;
  ASSERT_EQ(r.candidates.size(), 1u);
  EXPECT_EQ(r.candidates[0].article, "別表第五 6の項");
  ok("set_shadow_conditions", {{"areas", {{"別表第五 6の項", "yes"}}}});
  r = check();
  EXPECT_EQ(r.result, "対象");
  EXPECT_EQ(r.item, 2);
  ok("set_shadow_conditions", {{"areas", {{"別表第五 6の項", "no"}}}});
  r = check();
  EXPECT_EQ(r.result, "要確認");  // out of the 対象区域, but over 10 m (法56条の2第4項)
  EXPECT_NE(r.summary.find("法56条の2第4項"), std::string::npos);
  // An article the region does not have is refused.
  EXPECT_NE(fails("set_shadow_conditions", {{"areas", {{"別表第三 1の項", "yes"}}}}).find("ありません"), std::string::npos);
}

// The region's data says where it came from (stage 1's 地域のデータ).
TEST_F(Shadow, RegionItemsNameTheOrdinance) {
  const doc::Region* setagaya = doc::regionById("jp-13112");
  ASSERT_NE(setagaya, nullptr);
  EXPECT_TRUE(setagaya->shadow.known());
  EXPECT_EQ(setagaya->layerOf("shadow_regulation"), "東京都");
  EXPECT_EQ(setagaya->shadow.districtClass.at("setagaya_16m_2"), "second");
  const doc::Region* yokohama = doc::regionById("jp-14100");
  ASSERT_NE(yokohama, nullptr);
  EXPECT_EQ(yokohama->shadow.rows.size(), 10u);
  EXPECT_DOUBLE_EQ(yokohama->shadow.defaultPlaneM, 4.0);
  bool listed = false;
  for (const auto& i : doc::regionItems(*yokohama)) listed |= i.key == "shadow_regulation" && i.state == "データあり";
  EXPECT_TRUE(listed);
}
