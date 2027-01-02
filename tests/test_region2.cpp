// docs/lanes/region2.md: the region's rules on the site checked against the region data — 東京都建築安全条例 (路地状
// 敷地・がけ・角敷地) for 世田谷区, 横浜市建築基準条例 for 横浜市 (its own values; no corner rule), the 法22条区域 and 新たな
// 防火規制 candidates from the 地名地番's 丁目, 世田谷区斜面地条例 第9条・第7条, the height district's relief and minimum
// height, the 30 m2 wall-mounted alarm of 東京都; the same for the AI (site_ordinance / set_site_ordinance).
#include <gtest/gtest.h>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/RegionOrdinances.h"
#include "sbr/doc/RegionalRules.h"
#include "sbr/doc/Schedules.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct Region2 : testing::Test {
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
  // A 20 x 30 m site with roads south (4 m) and east (5 m) meeting at its south-east corner.
  void site(const std::string& address, double southWidth = 4, double eastWidth = 5) {
    const auto outline = ok("create_polygon", {{"points", {{0, 0, 0}, {20000, 0, 0}, {20000, 30000, 0}, {0, 30000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
    ok("set_site_road", {{"start", {0, 0, 0}}, {"end", {20000, 0, 0}}, {"width_m", southWidth}, {"source", "架空の道路"}});
    ok("set_site_road", {{"start", {20000, 0, 0}}, {"end", {20000, 30000, 0}}, {"width_m", eastWidth}, {"source", "架空の道路"},
                         {"another", true}});
    ok("set_project_outline", {{"items", {{"address", address}, {"main_use", "一戸建ての住宅"}}}});
  }
  sbr::doc::PermitCheck row(const std::string& item) {
    for (const auto& c : sbr::doc::permitSiteChecks(modeler.document()))
      if (c.item == item) return c;
    ADD_FAILURE() << "no row " << item;
    return {};
  }
};
}  // namespace

TEST_F(Region2, TokyoFlagLotCliffAndCornerFromTheSafetyOrdinance) {
  site("東京都世田谷区太子堂二丁目1番2号");
  // Nothing said yet: asked for, with the rule in words.
  auto flag = row(sbr::doc::kFlagLotItem);
  EXPECT_EQ(flag.state, "未入力");
  EXPECT_NE(flag.details.find("東京都建築安全条例"), std::string::npos) << flag.details;
  EXPECT_NE(flag.details.find("長さ 20 m 以下は幅員 2 m 以上"), std::string::npos) << flag.details;
  EXPECT_TRUE(flag.attention);
  // A passage 22 m long and 2.5 m wide: over 20 m it needs 3 m.
  ok("set_site_ordinance", {{"flag_lot", {{"is", "yes"}, {"length_mm", 22000}, {"width_mm", 2500}}}});
  flag = row(sbr::doc::kFlagLotItem);
  EXPECT_EQ(flag.state, "要確認") << flag.details;
  EXPECT_NE(flag.details.find("要る幅員 3 m"), std::string::npos) << flag.details;
  EXPECT_NE(flag.details.find("0.5 m 足りません"), std::string::npos) << flag.details;
  // 2.5 m < 4 m: a 2-storey house may be built (第3条の2).
  EXPECT_NE(flag.details.find("2 まで建てられます"), std::string::npos) << flag.details;
  ok("set_site_ordinance", {{"flag_lot", {{"width_mm", 3000}}}});
  EXPECT_EQ(row(sbr::doc::kFlagLotItem).state, "参考値内");
  ok("set_site_ordinance", {{"flag_lot", {{"is", "no"}}}});
  EXPECT_EQ(row(sbr::doc::kFlagLotItem).state, "対象外");

  // A cliff 2.5 m high (over 2 m), the building 4 m from its foot (within 2 x 2.5 = 5 m).
  ok("set_site_ordinance", {{"cliff", {{"is", "yes"}, {"height_mm", 2500}, {"distance_mm", 4000}, {"side", "below"}}}});
  auto cliff = row(sbr::doc::kCliffItem);
  EXPECT_EQ(cliff.state, "要確認") << cliff.details;
  EXPECT_NE(cliff.details.find("範囲（高さ×2）は 5 m"), std::string::npos) << cliff.details;
  ok("set_site_ordinance", {{"cliff", {{"measure", "retaining_wall"}}}});
  EXPECT_EQ(row(sbr::doc::kCliffItem).state, "参考値内");
  ok("set_site_ordinance", {{"cliff", {{"distance_mm", 6000}}}});
  EXPECT_EQ(row(sbr::doc::kCliffItem).state, "対象外");
  ok("set_site_ordinance", {{"cliff", {{"height_mm", 1800}, {"distance_mm", 1000}}}});
  EXPECT_EQ(row(sbr::doc::kCliffItem).state, "対象外");  // 2 m or less

  // The corner: roads of 4 m and 5 m (both under 6 m) at 90° need a 2 m cut.
  const auto corners = sbr::doc::siteCorners(modeler.document());
  ASSERT_EQ(corners.size(), 1u);
  EXPECT_NEAR(corners[0].angleDeg, 90, 1e-6);
  EXPECT_TRUE(corners[0].needsCut);
  ASSERT_EQ(corners[0].triangle.size(), 3u);
  // legs = 2 / (2 sin 45°) = 1.414 m
  EXPECT_NEAR(corners[0].triangle[1].Distance(corners[0].triangle[0]), 1414.2, 0.5);
  auto corner = row(sbr::doc::kCornerItem);
  EXPECT_EQ(corner.state, "要確認") << corner.details;  // the cut not said yet
  ok("set_site_ordinance", {{"corner", {{"cut", "yes"}}}});
  EXPECT_EQ(row(sbr::doc::kCornerItem).state, "参考値内") << row(sbr::doc::kCornerItem).details;
  // A wall reaching into the cut.
  ok("create_wall", {{"points", {{18000, 500}, {19800, 500}}}, {"thickness", 200}, {"height", 2800}});
  corner = row(sbr::doc::kCornerItem);
  EXPECT_EQ(corner.state, "要確認") << corner.details;
  EXPECT_NE(corner.details.find("隅切りに入っています"), std::string::npos) << corner.details;
}

TEST_F(Region2, WideRoadOrWideAngleNeedsNoCut) {
  site("東京都世田谷区架空町1-2", 6, 4);
  const auto c = sbr::doc::siteCorners(modeler.document());
  ASSERT_EQ(c.size(), 1u);
  EXPECT_FALSE(c[0].needsCut);
  EXPECT_EQ(row(sbr::doc::kCornerItem).state, "対象外");
}

TEST_F(Region2, YokohamaUsesItsOwnValuesAndHasNoCornerRule) {
  site("横浜市中区架空町1-2");
  ok("set_site_ordinance", {{"flag_lot", {{"is", "yes"}, {"length_mm", 14000}, {"width_mm", 2000}}},
                            {"cliff", {{"is", "yes"}, {"height_mm", 2500}, {"distance_mm", 1000}}}});
  auto flag = row(sbr::doc::kFlagLotItem);
  EXPECT_EQ(flag.state, "参考値内") << flag.details;  // 15 m or less: no width added
  EXPECT_NE(flag.details.find("横浜市建築基準条例"), std::string::npos) << flag.details;
  ok("set_site_ordinance", {{"flag_lot", {{"length_mm", 20000}}}});
  flag = row(sbr::doc::kFlagLotItem);
  EXPECT_EQ(flag.state, "要確認") << flag.details;  // over 15 m: 3 m
  EXPECT_NE(flag.details.find("第4条第2項"), std::string::npos) << flag.details;  // the exemption said
  // 横浜市：2.5 m is not over 3 m.
  EXPECT_EQ(row(sbr::doc::kCliffItem).state, "対象外");
  const auto corner = row(sbr::doc::kCornerItem);
  EXPECT_EQ(corner.state, "対象外");
  EXPECT_NE(corner.details.find("隅切りの決まりは無い"), std::string::npos) << corner.details;
  // Fire areas (lane sitedraw): 横浜市's data has the 法22条区域 (横浜市一円) and the 不燃化推進地域; the 防火地域 not given
  // yet: 未入力 (never a pass).
  EXPECT_EQ(row(sbr::doc::kFireAreaItem).state, "未入力");
  // The region's items: building ordinance and the fire areas with values, the rest still 未確認.
  const auto* yokohama = sbr::doc::regionById("jp-14100");
  for (const auto& i : sbr::doc::regionItems(*yokohama)) {
    if (i.key == "building_ordinance" || i.key == "law22_area" || i.key == "new_fire_rule_areas") EXPECT_EQ(i.state, "データあり") << i.key;
    if (i.key == "basement_dwelling") EXPECT_EQ(i.state, "未確認") << i.key;
  }
}

TEST_F(Region2, FireAreasFromTheAddressChome) {
  using sbr::doc::addressChome;
  EXPECT_EQ(addressChome("東京都世田谷区太子堂二丁目1番2号").town, "太子堂");
  EXPECT_EQ(addressChome("東京都世田谷区太子堂二丁目1番2号").chome, 2);
  EXPECT_EQ(addressChome("世田谷区三軒茶屋一丁目").town, "三軒茶屋");
  EXPECT_EQ(addressChome("世田谷区三軒茶屋一丁目").chome, 1);
  EXPECT_EQ(addressChome("東京都世田谷区若林4-5-6").chome, 4);
  EXPECT_EQ(addressChome("東京都世田谷区若林４－５").chome, 4);
  EXPECT_EQ(addressChome("東京都世田谷区世田谷三丁目").town, "世田谷");
  EXPECT_EQ(addressChome("東京都世田谷区上祖師谷十一丁目").chome, 11);

  site("東京都世田谷区太子堂二丁目1番2号");
  auto fire = row(sbr::doc::kFireAreaItem);
  EXPECT_EQ(fire.state, "未入力") << fire.details;  // 防火地域 not given
  ASSERT_TRUE(modeler.setProjectOutline({{"fire_zone", "quasi_fire"}}));
  fire = row(sbr::doc::kFireAreaItem);
  EXPECT_EQ(fire.state, "要確認") << fire.details;
  EXPECT_NE(fire.details.find("太子堂二丁目は区域の候補"), std::string::npos) << fire.details;
  // Another 丁目: not a candidate; 指定なし → 法22条区域 asked for.
  ASSERT_TRUE(modeler.setProjectOutline({{"address", "東京都世田谷区成城6-1"}, {"fire_zone", "none"}}));
  fire = row(sbr::doc::kFireAreaItem);
  EXPECT_EQ(fire.state, "要確認") << fire.details;
  EXPECT_NE(fire.details.find("「指定なし（法22条区域）」にします"), std::string::npos) << fire.details;
  EXPECT_NE(fire.details.find("成城六丁目は区域の一覧"), std::string::npos) << fire.details;
  ASSERT_TRUE(modeler.setProjectOutline({{"fire_zone", "article22"}}));
  EXPECT_EQ(row(sbr::doc::kFireAreaItem).state, "参考値内");
}

TEST_F(Region2, SetagayaBasementDwellingAndGroundOrdinance) {
  ASSERT_TRUE(modeler.setLevels({{"", "B1FL", -2500}, {"", "GL", 0}, {"", "1FL", 500}}));
  ASSERT_TRUE(modeler.setProjectOutline({{"main_use", "一戸建ての住宅"}, {"address", "東京都世田谷区架空町1-2-3"}}));
  for (double base : {-2500.0, 500.0})
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 150}, {"height", 3000},
                       {"base", base}});
  const std::string below = ok("create_room", {{"at", {3000, 3000}}, {"base", -2500}, {"name", "書斎"}})["id"];
  ok("set_room_finish", {{"id", below}, {"kind", "other_habitable"}});
  const json levels = ok("area_table")["levels"];
  ASSERT_FALSE(levels.empty());
  EXPECT_TRUE(levels[0]["basement_check"].value("basement", false)) << levels.dump().substr(0, 2000);
  const auto find = [&](int stage, const std::string& item) {
    const json rows = ok("permit_checks", {{"stage", stage}})["rows"];  // kept: a temporary's member dangles
    for (const auto& c : rows)
      if (c["item"] == item) return c;
    return json();
  };
  auto r = find(3, sbr::doc::kBasementDwellingItem);
  ASSERT_FALSE(r.is_null()) << "no basement dwelling row";
  EXPECT_EQ(r["state"], "要確認") << r.dump();  // no 居室 above
  EXPECT_NE(r["details"].get<std::string>().find("第9条"), std::string::npos);
  const std::string above = ok("create_room", {{"at", {3000, 3000}}, {"base", 500}, {"name", "居間"}})["id"];
  ok("set_room_finish", {{"id", above}, {"kind", "living"}});
  r = find(3, sbr::doc::kBasementDwellingItem);
  EXPECT_NE(r["state"], "要確認") << r.dump();
  // 法52条5項 (第7条): a detached house is not a 斜面地建築物.
  const auto o = sbr::doc::basementOrdinance(modeler.document());
  EXPECT_FALSE(o.applies);
  EXPECT_NE(o.text.find("斜面地建築物"), std::string::npos) << o.text;
  (void)below;
}

TEST_F(Region2, HeightDistrictReliefAndMinimumHeight) {
  const auto outline = ok("create_polygon", {{"points", {{0, 0, 0}, {20000, 0, 0}, {20000, 30000, 0}, {0, 30000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
  ASSERT_TRUE(modeler.setSiteNorth({0, "架空の測量図", "2026-12-03"}));
  ok("set_project_outline", {{"items", {{"address", "東京都世田谷区架空町1-2-3"}}}});
  ok("set_site_height_conditions", {{"zone", "mid_high_1"}, {"district", "setagaya_2"}, {"source", "架空の計画図"}});
  const json north = {{"start", {20000, 30000, 0}}, {"end", {0, 30000, 0}}};
  json args{{"boundaries", json::array({north})}, {"points", {{10000, 27000, 0}}}, {"ground_z_mm", 0}};
  EXPECT_NEAR(ok("yokohama_height_district_at", args)["samples"][0]["limit_z_mm"].get<double>(), 5000 + 1.25 * 3000, 1e-6);
  // Water 4 m wide north: the boundary 2 m further; ground north 2 m higher: raised (2 − 1) / 2 = 0.5 m.
  ok("set_site_ordinance", {{"height", {{"north_water_mm", 4000}, {"north_ground_higher_mm", 2000}}}});
  EXPECT_NEAR(ok("yokohama_height_district_at", args)["samples"][0]["limit_z_mm"].get<double>(), 500 + 5000 + 1.25 * 5000, 1e-6);
  // Past the bend: 10 m north + 2 m = 12 m → 15 + 0.6 × 4 = 17.4 m (+ 0.5).
  args["points"] = {{10000, 20000, 0}};
  EXPECT_NEAR(ok("yokohama_height_district_at", args)["samples"][0]["limit_z_mm"].get<double>(), 500 + 15000 + 0.6 * 4000, 1e-6);
  bool relief = false, minimum = false;
  for (const auto& c : sbr::doc::permitElevationChecks(modeler.document())) {
    if (c.item == "世田谷区の高度地区") {
      relief = true;
      EXPECT_NE(c.details.find("北側の距離を 2 m 足して"), std::string::npos) << c.details;
      EXPECT_NE(c.details.find("斜線を 0.5 m 上げて"), std::string::npos) << c.details;
    }
    if (c.item == sbr::doc::kMinimumHeightItem) {
      minimum = true;
      EXPECT_EQ(c.state, "未入力");
    }
  }
  EXPECT_TRUE(relief);
  EXPECT_TRUE(minimum);
  ok("create_wall", {{"points", {{2000, 2000}, {8000, 2000}}}, {"thickness", 200}, {"height", 6000}});
  ok("set_site_ordinance", {{"height", {{"minimum_area", "yes"}}}});
  std::vector<sbr::doc::PermitCheck> rows;
  sbr::doc::addMinimumHeightCheck(modeler.document(), rows);
  ASSERT_EQ(rows.size(), 1u);
  EXPECT_EQ(rows[0].state, "要確認") << rows[0].details;  // 6 m < 7 m
}

TEST_F(Region2, TokyoWallAlarmInALargeRoomIsSmoke) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}}));
  ASSERT_TRUE(modeler.setProjectOutline({{"main_use", "一戸建ての住宅"}, {"address", "東京都世田谷区架空町1-2-3"}}));
  ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 2800}});
  const std::string ldk = ok("create_room", {{"at", {3000, 3000}}, {"name", "LDK"}})["id"];
  ok("set_room_finish", {{"id", ldk}, {"kind", "kitchen"}, {"ceiling_height", 2400}});
  const auto id = modeler.placeDevice("heat_detector", gp_Pnt(100 + 50, 3000, 2400 - 300), std::nullopt, "", "wall");
  ASSERT_TRUE(id) << id.error();
  const auto a = sbr::doc::homeFireAlarms(modeler.document());
  ASSERT_FALSE(a.misplaced.empty());
  bool said = false;
  for (const auto& n : a.notes) said = said || n.find("壁付けは煙式") != std::string::npos;
  EXPECT_TRUE(said);
  (void)ldk;
}

TEST_F(Region2, TheAiReadsAndWritesTheSiteConditions) {
  EXPECT_FALSE(call("set_site_ordinance", {{"flag_lot", {{"is", "yes"}}}}).value("ok", true));  // no site yet
  site("東京都世田谷区太子堂二丁目1番2号");
  auto r = ok("set_site_ordinance", {{"flag_lot", {{"is", "yes"}, {"length_mm", 10000}, {"width_mm", 2000}}}, {"source", "架空の測量図"}});
  EXPECT_EQ(r["inputs"]["flag_lot"]["is"], "yes");
  EXPECT_EQ(r["inputs"]["source"], "架空の測量図");
  EXPECT_EQ(r["region"], "東京都世田谷区");
  EXPECT_EQ(r["address_chome"]["chome"], 2);
  EXPECT_EQ(r["corners"].size(), 1u);
  bool flagRow = false;
  for (const auto& row : r["rows"]) flagRow = flagRow || (row["item"] == sbr::doc::kFlagLotItem && row["state"] == "参考値内");
  EXPECT_TRUE(flagRow) << r["rows"].dump();
  // One undo step.
  ASSERT_TRUE(modeler.undo());
  EXPECT_TRUE(ok("site_ordinance")["inputs"].empty());
  // Wrong values are refused, nothing changes.
  EXPECT_FALSE(call("set_site_ordinance", {{"flag_lot", {{"is", "maybe"}}}}).value("ok", true));
  EXPECT_FALSE(call("set_site_ordinance", {{"cliff", {{"height_mm", -1}}}}).value("ok", true));
  EXPECT_FALSE(call("set_site_ordinance", {{"garden", {{"x", 1}}}}).value("ok", true));
  // The read-back is declared.
  for (const json& c : json::parse(api.schemaJson()))
    if (c.at("name") == "set_site_ordinance") EXPECT_EQ(c.value("read_back", std::string()), "site_ordinance");
}
