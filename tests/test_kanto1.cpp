// docs/lanes/kanto1.md: 川崎市 (jp-14130) as data only, under 神奈川県: found from 「川崎市…」, its layers on stage 1,
// its fees, its four height districts (one slant each, from the road's far side), the kitchen alarm, the cliff of 3 m
// (no flag lot or corner rule: 対象外), the 法52条5項 ground, the 日影 table with 東急東横線の東西, 垂直積雪量 30 cm, V0 34.
#include <gtest/gtest.h>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/RegionOrdinances.h"
#include "sbr/doc/RegionalRules.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct Kanto1 : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  void site() {
    const auto outline = ok("create_polygon", {{"points", {{0, 0, 0}, {20000, 0, 0}, {20000, 30000, 0}, {0, 30000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
    ok("set_site_road", {{"start", {0, 0, 0}}, {"end", {20000, 0, 0}}, {"width_m", 4}, {"source", "架空の道路"}});
    ok("set_site_road", {{"start", {20000, 0, 0}}, {"end", {20000, 30000, 0}}, {"width_m", 4}, {"source", "架空の道路"},
                         {"another", true}});
    ok("set_project_outline", {{"items", {{"address", "川崎市中原区架空町1-2-3"}, {"main_use", "一戸建ての住宅"}}}});
  }
  sbr::doc::PermitCheck row(const std::vector<sbr::doc::PermitCheck>& rows, const std::string& item) {
    for (const auto& c : rows)
      if (c.item == item) return c;
    ADD_FAILURE() << "no row " << item;
    return {};
  }
};
}  // namespace

TEST_F(Kanto1, KawasakiIsFoundAndShowsItsLayers) {
  const sbr::doc::Region* k = sbr::doc::regionById("jp-14130");
  ASSERT_NE(k, nullptr);
  EXPECT_TRUE(k->isSite());
  EXPECT_EQ(k->fullName, "神奈川県川崎市");
  ASSERT_EQ(k->stack.size(), 2u);
  EXPECT_EQ(k->stack[0].name, "神奈川県");
  EXPECT_EQ(sbr::doc::regionOfAddress("川崎市中原区架空町1-2-3"), k);
  EXPECT_EQ(sbr::doc::regionOfAddress("神奈川県川崎市幸区架空町1"), k);
  EXPECT_EQ(sbr::doc::regionOfAddress("横浜市西区架空町1"), sbr::doc::regionById("jp-14100"));  // 横浜市 stays
  site();
  const auto stage1 = sbr::doc::permitSiteChecks(modeler.document());
  const auto region = row(stage1, "地域のデータ");
  EXPECT_EQ(region.state, "自動");
  EXPECT_NE(region.details.find("神奈川県川崎市（地名地番から）"), std::string::npos) << region.details;
  EXPECT_NE(region.details.find("国（法令） → 神奈川県 → 川崎市"), std::string::npos) << region.details;
  EXPECT_NE(region.details.find("区市の細則（垂直積雪量・道路の高低差の緩和）　川崎市"), std::string::npos) << region.details;
  // Still 未確認 where nothing was read (never a pass).
  for (const auto& i : sbr::doc::regionItems(*k)) {
    if (i.key == "law22_area" || i.key == "new_fire_rule_areas" || i.key == "basement_dwelling" || i.key == "fire_spread")
      EXPECT_EQ(i.state, "未確認") << i.key;
    if (i.key == "confirmation_fee" || i.key == "height_districts" || i.key == "home_fire_alarms" || i.key == "building_ordinance" ||
        i.key == "basement_ground" || i.key == "shadow_regulation" || i.key == "local_regulations")
      EXPECT_EQ(i.state, "データあり") << i.key;
  }
  EXPECT_DOUBLE_EQ(k->wind.v0Mps, 34);
}

TEST_F(Kanto1, FeesAsTheOrdinanceGivesThem) {
  const sbr::doc::Region* k = sbr::doc::regionById("jp-14130");
  std::string bracket;
  EXPECT_EQ(sbr::doc::regionConfirmationFee(*k, 30, &bracket), 15000);
  EXPECT_EQ(sbr::doc::regionConfirmationFee(*k, 120, &bracket), 43000);
  EXPECT_EQ(bracket, "100㎡を超え200㎡以内");
  EXPECT_EQ(sbr::doc::bracketFee(k->completionFees, 120), 39000);
  EXPECT_EQ(sbr::doc::bracketFee(k->completionFeesAfterInterim, 120), 38000);
  EXPECT_EQ(sbr::doc::bracketFee(k->interimFees, 120), 37000);
  EXPECT_EQ(k->completionEnergyDetachedAdd, 14000);
  EXPECT_DOUBLE_EQ(k->changeFactor, 0.5);
  EXPECT_EQ(k->energyReviewDetached.at("u"), (std::pair<int, int>{17000, 19000}));
}

TEST_F(Kanto1, HeightDistrictsOneSlantEachFromTheRoadsFarSide) {
  const auto one = sbr::doc::heightDistrictRule("kawasaki_1");
  ASSERT_TRUE(one);
  EXPECT_EQ(one->regionName, "川崎市");
  EXPECT_DOUBLE_EQ(one->heightCapMm, 10000);
  EXPECT_TRUE(one->roadOppositeSide);
  EXPECT_DOUBLE_EQ(sbr::doc::slantHeightAt(one->slant, 4000), 5000 + 0.6 * 4000);
  const auto two = sbr::doc::heightDistrictRule("kawasaki_2");
  EXPECT_DOUBLE_EQ(sbr::doc::slantHeightAt(two->slant, 4000), 7500 + 1.25 * 4000);
  EXPECT_DOUBLE_EQ(two->heightCapMm, 15000);
  EXPECT_EQ(sbr::doc::slantText(two->slant), "立上り 7.5 m・勾配 1.25");  // not rounded to 1.2
  const auto four = sbr::doc::heightDistrictRule("kawasaki_4");
  EXPECT_DOUBLE_EQ(sbr::doc::slantHeightAt(four->slant, 10000), 10000 + 0.6 * 10000);
  EXPECT_DOUBLE_EQ(four->heightCapMm, 20000);
  // Stage 10: the row named by the region, its relief in words.
  site();
  ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "kawasaki_1"}, {"source", "架空の計画図"}});
  const auto c = row(sbr::doc::permitElevationChecks(modeler.document()), "川崎市の高度地区");
  EXPECT_NE(c.details.find("最高高さ　10 m"), std::string::npos) << c.details;
  EXPECT_NE(c.details.find("立上り 5.0 m・勾配 0.6"), std::string::npos) << c.details;
  EXPECT_NE(c.details.find("道路の反対側"), std::string::npos) << c.details;
  EXPECT_NE(c.details.find("緩和（川崎市）"), std::string::npos) << c.details;
}

TEST_F(Kanto1, SiteRulesCliffOnlyAndTheGroundOrdinance) {
  site();
  const auto in = [&] { return sbr::doc::permitSiteChecks(modeler.document()); };
  EXPECT_EQ(row(in(), sbr::doc::kFlagLotItem).state, "対象外");  // no flag lot rule in the ordinance
  EXPECT_EQ(row(in(), sbr::doc::kCornerItem).state, "対象外");   // nor a corner cut
  EXPECT_EQ(row(in(), sbr::doc::kCliffItem).state, "未入力");
  ok("set_site_ordinance", {{"cliff", {{"is", "yes"}, {"height_mm", 2500}, {"distance_mm", 1000}}}});
  EXPECT_EQ(row(in(), sbr::doc::kCliffItem).state, "対象外");  // 3 m or less
  ok("set_site_ordinance", {{"cliff", {{"height_mm", 3500}, {"distance_mm", 5000}}}});
  const auto cliff = row(in(), sbr::doc::kCliffItem);
  EXPECT_EQ(cliff.state, "要確認") << cliff.details;
  EXPECT_NE(cliff.details.find("川崎市建築基準条例 第5条"), std::string::npos) << cliff.details;
  EXPECT_NE(cliff.details.find("範囲（高さ×2）は 7 m"), std::string::npos) << cliff.details;
  // 法52条5項 (第6条の2): a detached house is not one of its uses.
  const auto o = sbr::doc::basementOrdinance(modeler.document());
  EXPECT_FALSE(o.applies);
  EXPECT_NE(o.text.find("川崎市建築基準条例 第6条の2"), std::string::npos) << o.text;
  EXPECT_NE(o.text.find("一戸建ての住宅は対象外"), std::string::npos) << o.text;
  // Fire areas: not in the data.
  EXPECT_EQ(row(in(), sbr::doc::kFireAreaItem).state, "未確認");
}

TEST_F(Kanto1, KitchenAlarmAsInYokohama) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}}));
  ASSERT_TRUE(modeler.setProjectOutline({{"main_use", "一戸建ての住宅"}, {"address", "川崎市中原区架空町1-2-3"}}));
  ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 2800}});
  const std::string ldk = ok("create_room", {{"at", {3000, 3000}}, {"name", "LDK"}})["id"];
  ok("set_room_finish", {{"id", ldk}, {"kind", "kitchen"}});
  ASSERT_TRUE(modeler.placeDevice("heat_detector", gp_Pnt(3000, 3000, 2700), std::nullopt, ""));
  bool kitchen = false;
  for (const auto& p : sbr::doc::homeFireAlarms(modeler.document()).places)
    if (p.what.find("（台所）") != std::string::npos) {
      kitchen = true;
      EXPECT_EQ(p.state, "参考値内") << p.note;  // 定温式 where smoke other than a fire may set it off
      EXPECT_NE(p.basis.find("川崎市火災予防条例 第32条の3"), std::string::npos) << p.basis;
    }
  EXPECT_TRUE(kitchen);
}

TEST_F(Kanto1, ShadowTableByTheTokyuToyokoLine) {
  site();
  ok("set_site_height_conditions", {{"zone", "mid_high_1"}, {"district", "kawasaki_2"}, {"source", "架空"}});
  ASSERT_TRUE(modeler.setLevels({{"", "GL", 0}, {"", "1FL", 500}, {"", "2FL", 3400}}));
  ok("create_wall", {{"points", {{2000, 2000}, {10000, 2000}, {10000, 8000}, {2000, 8000}, {2000, 2000}}}, {"thickness", 150},
                     {"height", 11000}});
  auto r = sbr::doc::shadowRegulationCheck(modeler.document());
  EXPECT_EQ(r.result, "要確認") << r.summary;  // which side of the line: asked for
  bool asked = false;
  for (const auto& m : r.missing) asked = asked || m.find("tokyu_toyoko_side") != std::string::npos;
  EXPECT_TRUE(asked);
  ok("set_shadow_conditions", {{"inputs", {{"tokyu_toyoko_side", "east"}}}});
  r = sbr::doc::shadowRegulationCheck(modeler.document());
  EXPECT_EQ(r.result, "対象") << r.summary;
  EXPECT_EQ(r.item, 2);
  EXPECT_DOUBLE_EQ(r.planeM, 4.0);
  ok("set_shadow_conditions", {{"inputs", {{"tokyu_toyoko_side", "west"}}}});
  r = sbr::doc::shadowRegulationCheck(modeler.document());
  EXPECT_EQ(r.item, 1);
}
