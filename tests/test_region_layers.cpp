// docs/lanes/region-layers.md: the regions' data as layers (国 → 都道府県 → 消防 → 市区町村), 世田谷区 as the second
// region (its fees, its height districts whose slant bends at 8 m, 東京都's alarms in every 居室), the region found from
// the 地名地番 either way it is written, and the same for the AI (site_region / set_site_region).
#include <map>

#include <gtest/gtest.h>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitIntake.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/RegionalRules.h"
#include "sbr/doc/Schedules.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct RegionLayers : testing::Test {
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
  std::string device(const char* kind, double x, double y, double z) {
    const auto id = modeler.placeDevice(kind, gp_Pnt(x, y, z), std::nullopt, "");
    EXPECT_TRUE(id) << id.error();
    return id ? *id : std::string();
  }
};
}  // namespace

TEST_F(RegionLayers, LayersComposeAndSayWhereEachItemCameFrom) {
  const sbr::doc::Region* setagaya = sbr::doc::regionById("jp-13112");
  ASSERT_NE(setagaya, nullptr);
  EXPECT_TRUE(setagaya->isSite());
  EXPECT_EQ(setagaya->fullName, "東京都世田谷区");
  ASSERT_EQ(setagaya->stack.size(), 3u);
  EXPECT_EQ(setagaya->stack[0].name, "東京都");
  EXPECT_EQ(setagaya->stack[0].kind, "prefecture");
  EXPECT_EQ(setagaya->stack[1].name, "東京消防庁");
  EXPECT_EQ(setagaya->stack[1].kind, "fire");
  EXPECT_EQ(setagaya->stack[2].id, "jp-13112");
  EXPECT_EQ(setagaya->layerOf("home_fire_alarms"), "東京消防庁");
  EXPECT_EQ(setagaya->layerOf("building_ordinance"), "東京都");
  EXPECT_EQ(setagaya->layerOf("confirmation_fee"), "世田谷区");
  EXPECT_EQ(setagaya->layerOf("fire_spread"), "");
  EXPECT_EQ(setagaya->buildingOrdinance.title, "東京都建築安全条例（昭和25年東京都条例第89号）");
  // 横浜市 on an empty 神奈川県: everything its own, as before.
  const sbr::doc::Region* yokohama = sbr::doc::regionById("jp-14100");
  ASSERT_NE(yokohama, nullptr);
  ASSERT_EQ(yokohama->stack.size(), 2u);
  EXPECT_EQ(yokohama->stack[0].name, "神奈川県");
  EXPECT_EQ(yokohama->layerOf("home_fire_alarms"), "横浜市");
  EXPECT_EQ(yokohama->confirmationFees.size(), 12u);
  // The layers are not sites.
  ASSERT_NE(sbr::doc::regionById("jp-13"), nullptr);
  EXPECT_FALSE(sbr::doc::regionById("jp-13")->isSite());
  EXPECT_FALSE(sbr::doc::regionById("jp-13-fire")->isSite());
  EXPECT_EQ(sbr::doc::siteRegions().size(), 10u);  // docs/lanes/kanto1.md・kanto2.md・kanto3.md・regionhiro.md
  // Items: from a layer, a link only, or 未確認 with what is missing.
  const auto items = sbr::doc::regionItems(*setagaya);
  const auto find = [&](const std::string& key) {
    for (const auto& i : items)
      if (i.key == key) return i;
    return sbr::doc::RegionItem{};
  };
  EXPECT_EQ(find("confirmation_fee").state, "データあり");
  EXPECT_EQ(find("home_fire_alarms").from, "東京消防庁");
  EXPECT_EQ(find("building_ordinance").state, "データあり");  // docs/lanes/region2.md: its values are checked now
  EXPECT_EQ(find("fire_spread").state, "未確認");
  EXPECT_NE(find("fire_spread").text.find("この地域のデータにまだ無い"), std::string::npos);
  EXPECT_EQ(find("law22_area").state, "データあり");         // docs/lanes/region2.md
  EXPECT_EQ(find("basement_dwelling").state, "データあり");  // docs/lanes/region2.md
}

TEST_F(RegionLayers, TheAddressFindsTheRegionEitherWay) {
  EXPECT_EQ(sbr::doc::regionOfAddress("東京都世田谷区架空町1-2-3")->id, "jp-13112");
  EXPECT_EQ(sbr::doc::regionOfAddress("世田谷区架空町1-2-3")->id, "jp-13112");
  EXPECT_EQ(sbr::doc::regionOfAddress("神奈川県横浜市西区架空町2番3")->id, "jp-14100");
  EXPECT_EQ(sbr::doc::regionOfAddress("横浜市西区架空町2番3")->id, "jp-14100");
  // The same name under another prefecture is not it.
  EXPECT_EQ(sbr::doc::regionOfAddress("架空県世田谷区1-2-3"), nullptr);
  EXPECT_EQ(sbr::doc::regionOfAddress(""), nullptr);
  // Stage 1's row: the region, how, the layers stacked, each item's layer.
  ok("set_project_outline", {{"items", {{"address", "世田谷区架空町1-2-3"}}}});
  const auto c = sbr::doc::regionCheck(modeler.document());
  EXPECT_EQ(c.state, "自動");
  EXPECT_NE(c.details.find("東京都世田谷区（地名地番から）"), std::string::npos) << c.details;
  EXPECT_NE(c.details.find("重ねた層　国（法令） → 東京都 → 東京消防庁 → 世田谷区"), std::string::npos) << c.details;
  EXPECT_NE(c.details.find("住宅用火災警報器（火災予防条例）　東京消防庁："), std::string::npos) << c.details;
  EXPECT_NE(c.details.find("延焼のおそれのある部分の取扱い　未確認：この地域のデータにまだ無い"), std::string::npos) << c.details;
}

TEST_F(RegionLayers, SetagayaFeesFromTheWardsOrdinance) {
  const sbr::doc::Region* r = sbr::doc::regionById("jp-13112");
  std::string bracket;
  EXPECT_EQ(sbr::doc::regionConfirmationFee(*r, 120, &bracket), 21000);
  EXPECT_EQ(bracket, "100㎡を超え200㎡以内");
  EXPECT_EQ(sbr::doc::regionConfirmationFee(*r, 30, nullptr), 6900);
  EXPECT_EQ(sbr::doc::regionConfirmationFee(*r, 60000, nullptr), 474000);
  EXPECT_EQ(sbr::doc::bracketFee(r->completionFees, 120), 25000);
  EXPECT_EQ(sbr::doc::bracketFee(r->completionFeesAfterInterim, 120), 23000);
  EXPECT_EQ(sbr::doc::bracketFee(r->interimFees, 120), 15000);
  EXPECT_EQ(r->completionEnergyDetachedAdd, 0);
  EXPECT_TRUE(r->energyReviewDetached.empty());
  EXPECT_DOUBLE_EQ(r->changeFactor, 0.5);
}

TEST_F(RegionLayers, SetagayaSlantBendsAtEightMetres) {
  const auto two = sbr::doc::heightDistrictRule("setagaya_2");
  ASSERT_TRUE(two);
  EXPECT_EQ(two->regionName, "世田谷区");
  EXPECT_EQ(two->label, "高度地区");
  EXPECT_TRUE(two->roadOppositeSide);
  EXPECT_EQ(two->heightCapMm, 0);
  ASSERT_EQ(two->slant.size(), 2u);
  EXPECT_DOUBLE_EQ(sbr::doc::slantHeightAt(two->slant, 0), 5000);
  EXPECT_DOUBLE_EQ(sbr::doc::slantHeightAt(two->slant, 8000), 15000);
  EXPECT_DOUBLE_EQ(sbr::doc::slantHeightAt(two->slant, 10000), 16200);
  EXPECT_EQ(sbr::doc::slantText(two->slant), "真北方向の距離 8 m まで ×1.25＋5 m、8 m から ×0.6＋15 m");
  const auto one = sbr::doc::heightDistrictRule("setagaya_15m_1");
  EXPECT_EQ(one->heightCapMm, 15000);
  EXPECT_DOUBLE_EQ(sbr::doc::slantHeightAt(one->slant, 10000), 11000);
  EXPECT_EQ(sbr::doc::slantText(one->slant), "立上り 5.0 m・勾配 0.6");
  const auto three = sbr::doc::heightDistrictRule("setagaya_45m_3");
  EXPECT_DOUBLE_EQ(sbr::doc::slantHeightAt(three->slant, 4000), 15000);
  EXPECT_DOUBLE_EQ(sbr::doc::slantHeightAt(three->slant, 18000), 26000);

  // At points: the bend, the absolute height, a road north measured to its far side (no confirmation asked).
  const auto site = ok("create_polygon", {{"points", {{0,0,0},{20000,0,0},{20000,30000,0},{0,30000,0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
  ASSERT_TRUE(modeler.setSiteNorth({0, "架空の測量図", "2026-12-03"}));
  ok("set_site_height_conditions", {{"zone", "mid_high_1"}, {"district", "setagaya_2"}, {"source", "架空の計画図"}});
  const json north = {{"start", {20000,30000,0}}, {"end", {0,30000,0}}};
  json args{{"boundaries", json::array({north})}, {"points", {{10000,27000,0},{10000,0,0}}}, {"ground_z_mm", -500}};
  // docs/lanes/smallfix3.md: the region-neutral names; the first names (from 横浜市) still answer the same.
  auto r = ok("height_district_at", args);
  EXPECT_EQ(ok("yokohama_height_district_at", args), r);
  EXPECT_TRUE(r["height_cap_mm"].is_null());
  EXPECT_EQ(r["region"], "世田谷区");
  EXPECT_EQ(r["slant"].size(), 2u);
  EXPECT_EQ(r["north_road"], "opposite_side");
  EXPECT_EQ(r["samples"][0]["status"], "north_slant");
  EXPECT_NEAR(r["samples"][0]["limit_z_mm"].get<double>(), 8250, 1e-6);
  EXPECT_NEAR(r["samples"][1]["limit_z_mm"].get<double>(), 27700, 1e-6);
  ok("set_site_height_conditions", {{"zone", "mid_high_1"}, {"district", "setagaya_16m_2"}, {"source", "架空の計画図"}});
  r = ok("yokohama_height_district_at", args);
  EXPECT_EQ(r["samples"][1]["status"], "height_cap");
  EXPECT_NEAR(r["samples"][1]["limit_z_mm"].get<double>(), 15500, 1e-6);
  // The parts compared with the bent slant (the preview's faces cut at 8 m).
  ok("set_site_height_conditions", {{"zone", "mid_high_1"}, {"district", "setagaya_2"}, {"source", "架空の計画図"}});
  const auto nearPart = ok("create_box", {{"origin", {5000,20000,0}}, {"width",10000}, {"depth",5000}, {"height",12000}})["id"];
  const auto farPart = ok("create_box", {{"origin", {5000,10000,0}}, {"width",10000}, {"depth",5000}, {"height",20000}})["id"];
  const json compare{{"boundaries", json::array({north})}, {"ids", {nearPart, farPart}}, {"ground_z_mm", -500}};
  const auto rows = ok("compare_height_district", compare)["rows"];
  EXPECT_EQ(ok("compare_yokohama_height_district", compare)["rows"], rows);
  ASSERT_EQ(rows.size(), 2u);
  for (const auto& row : rows) {
    EXPECT_EQ(row["state"], "超過") << row.dump();
    // near: 12000 − (−500 + 5000 + 1.25×5000) = 1250; far: 20000 − (−500 + 15000 + 0.6×7000) = 1300
    EXPECT_NEAR(row["excess_mm"].get<double>(), row["id"] == nearPart ? 1250 : 1300, 0.5) << row.dump();
  }
  const std::vector<std::array<gp_Pnt, 2>> confirmed{{gp_Pnt(20000,30000,0), gp_Pnt(0,30000,0)}};
  EXPECT_TRUE(sbr::doc::heightDistrictPreview(modeler.document(), confirmed, -500, false));
  // A road north: its far side (6 m), no confirmation needed.
  auto road = north;
  road["width_m"] = 6;
  road["source"] = "架空の道路";
  ok("set_site_road", road);
  args["boundaries"] = json::array();
  r = ok("yokohama_height_district_at", args);
  EXPECT_EQ(r["samples"][0]["status"], "north_slant");
  EXPECT_NEAR(r["samples"][0]["limit_z_mm"].get<double>(), -500 + 15000 + 0.6 * 1000, 1e-6);
  // Stage 10's row names the region's own label and the bent slant.
  bool found = false;
  for (const auto& c : sbr::doc::permitElevationChecks(modeler.document()))
    if (c.item == "世田谷区の高度地区") {
      found = true;
      EXPECT_NE(c.details.find("最高高さ　なし（斜線だけ）"), std::string::npos) << c.details;
      EXPECT_NE(c.details.find("×1.25＋5 m"), std::string::npos) << c.details;
      EXPECT_NE(c.details.find("道路の反対側"), std::string::npos) << c.details;
    }
  EXPECT_TRUE(found);
}

TEST_F(RegionLayers, TokyoAlarmsInEveryHabitableRoomAndTheKitchenEitherKind) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  ASSERT_TRUE(modeler.setProjectOutline({{"main_use", "一戸建ての住宅"}, {"address", "東京都世田谷区架空町1-2-3"}}));
  for (double base : {0.0, 3000.0})
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 2800},
                       {"base", base}});
  const std::string ldk = ok("create_room", {{"at", {3000, 3000}}, {"name", "LDK"}})["id"];
  ok("create_room", {{"at", {3000, 3000}}, {"base", 3000}, {"name", "寝室"}});
  ok("create_stair", {{"path", {{7000, 500}, {7000, 4000}}}, {"rise", 3000}, {"width", 800}});
  ASSERT_TRUE(modeler.placeDevice("cooking_appliance", gp_Pnt(2000, 1000, 850), std::nullopt, "ガスこんろ"));
  device("smoke_detector", 3000, 3000, 5700);
  device("smoke_detector", 7000, 4600, 5700);
  // A heat alarm in the LDK: the kitchen may have it (東京都: 光電式か定温式), the 居室 may not.
  device("heat_detector", 4000, 3000, 2700);
  const auto a = sbr::doc::homeFireAlarms(modeler.document());
  bool room = false, kitchen = false;
  for (const auto& p : a.places) {
    if (p.target != ldk) continue;
    if (p.what.find("（居室）") != std::string::npos) {
      room = true;
      EXPECT_EQ(p.state, "要確認") << p.note;
      EXPECT_NE(p.basis.find("東京消防庁"), std::string::npos) << p.basis;
    }
    if (p.what.find("（台所）") != std::string::npos) {
      kitchen = true;
      EXPECT_EQ(p.state, "参考値内") << p.note;
      EXPECT_NE(p.note.find("定温式"), std::string::npos) << p.note;
    }
  }
  EXPECT_TRUE(room);
  EXPECT_TRUE(kitchen);
  const auto c = sbr::doc::homeFireAlarmCheck(modeler.document());
  EXPECT_EQ(c.state, "要確認");
  EXPECT_NE(c.details.find("東京消防庁"), std::string::npos) << c.details;
  // A smoke alarm in the LDK too: every place met.
  device("smoke_detector", 2500, 2500, 2700);
  for (const auto& p : sbr::doc::homeFireAlarms(modeler.document()).places) EXPECT_EQ(p.state, "参考値内") << p.what << " " << p.note;
}

TEST_F(RegionLayers, TheAiReadsAndChoosesTheRegion) {
  auto r = ok("site_region");
  EXPECT_TRUE(r["region"].is_null());
  EXPECT_EQ(r["how"], "該当なし");
  EXPECT_EQ(r["choices"].size(), 11u);  // docs/lanes/kanto1.md・kanto2.md・kanto3.md・regionhiro.md
  ok("set_project_outline", {{"items", {{"address", "東京都世田谷区架空町1-2-3"}}}});
  r = ok("site_region");
  EXPECT_EQ(r["region"]["id"], "jp-13112");
  EXPECT_EQ(r["how"], "地名地番から");
  ASSERT_EQ(r["layers"].size(), 4u);
  EXPECT_EQ(r["layers"][0]["name"], "国");
  EXPECT_EQ(r["layers"][2]["name"], "東京消防庁");
  bool alarms = false;
  for (const auto& i : r["items"])
    if (i["key"] == "home_fire_alarms") alarms = i["from"] == "東京消防庁";
  EXPECT_TRUE(alarms);
  // Chosen by hand: one undo step, read back.
  const auto steps = modeler.history().undoCount();
  r = ok("set_site_region", {{"region", "jp-14100"}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  EXPECT_EQ(r["region"]["id"], "jp-14100");
  EXPECT_EQ(r["how"], "選択");
  r = ok("set_site_region", {{"region", "auto"}});
  EXPECT_EQ(r["region"]["id"], "jp-13112");
  r = ok("set_site_region", {{"region", "none"}});
  EXPECT_TRUE(r["region"].is_null());
  EXPECT_FALSE(call("set_site_region", {{"region", "jp-13"}}).value("ok", true));
  EXPECT_FALSE(call("set_site_region", {{"region", "jp-99999"}}).value("ok", true));
}

// docs/lanes/smallfix3.md: the height district commands under names that do not depend on the region. Both names are
// listed (the first ones kept for earlier scripts, their description pointing to the new), and both only read.
TEST_F(RegionLayers, HeightDistrictCommandsHaveRegionNeutralNames) {
  const json list = json::parse(api.schemaJson());
  std::map<std::string, std::string> descriptions;
  for (const auto& tool : list) descriptions[tool.value("name", "")] = tool.value("description", "");
  for (const auto& [name, old] : std::map<std::string, std::string>{
           {"height_district_at", "yokohama_height_district_at"},
           {"compare_height_district", "compare_yokohama_height_district"}}) {
    ASSERT_TRUE(descriptions.count(name)) << name;
    ASSERT_TRUE(descriptions.count(old)) << old;
    // The new name's description leads with what it does, not with the first name (that comes last, once).
    EXPECT_EQ(descriptions[name].find("The first name"), std::string::npos) << descriptions[name];
    EXPECT_NE(descriptions[name].find(old + " is the same command"), std::string::npos) << descriptions[name];
    EXPECT_NE(descriptions[old].find("use " + name), std::string::npos) << descriptions[old];
    EXPECT_EQ(api.effectOf(json{{"command", name}, {"args", json::object()}}.dump()), CommandApi::Effect::Read);
    EXPECT_EQ(api.effectOf(json{{"command", old}, {"args", json::object()}}.dump()), CommandApi::Effect::Read);
  }
}
