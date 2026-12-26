// docs/lanes/regionhiro.md: 広島県 → 備北地区消防組合 → 庄原市 from the 地名地番; the 省エネ 地域の区分 and the
// 垂直積雪量's formula by the former towns (the part found from the address's town, or chosen); the formula asks for the
// site's height above sea level; the cliff rule with different heights above and below (広島県: over 2 m / 5 m or more),
// while the rules of the regions already there give what they gave.
#include <gtest/gtest.h>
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
struct RegionHiro : testing::Test {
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
  void site(const std::string& address) {
    const auto outline = ok("create_polygon", {{"points", {{0, 0, 0}, {20000, 0, 0}, {20000, 30000, 0}, {0, 30000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
    ok("set_site_road", {{"start", {0, 0, 0}}, {"end", {20000, 0, 0}}, {"width_m", 6}, {"source", "架空の道路"}});
    ok("set_project_outline", {{"items", {{"address", address}, {"main_use", "一戸建ての住宅"}}}});
  }
  bool has(const std::string& item) {
    for (const auto& c : sbr::doc::permitSiteChecks(modeler.document()))
      if (c.item == item) return true;
    return false;
  }
  sbr::doc::PermitCheck row(const std::string& item) {
    for (const auto& c : sbr::doc::permitSiteChecks(modeler.document()))
      if (c.item == item) return c;
    ADD_FAILURE() << "no row " << item;
    return {};
  }
  const sbr::doc::RegionItem* itemOf(const std::vector<sbr::doc::RegionItem>& items, const std::string& key) {
    for (const auto& i : items)
      if (i.key == key) return &i;
    return nullptr;
  }
};
}  // namespace

TEST_F(RegionHiro, ShobaraLayersAndItems) {
  const sbr::doc::Region* r = sbr::doc::regionOfAddress("広島県庄原市三日市町496番地1");
  ASSERT_TRUE(r);
  EXPECT_EQ(r->id, "jp-34210");
  EXPECT_EQ(sbr::doc::regionOfAddress("庄原市三日市町1-2")->id, "jp-34210");
  std::string layers;
  for (const auto& l : r->stack) layers += (layers.empty() ? "" : "→") + l.name;
  EXPECT_EQ(layers, "広島県→備北地区消防組合→庄原市");
  EXPECT_DOUBLE_EQ(r->wind.v0Mps, 30);
  EXPECT_FALSE(r->homeFireAlarms.source.url.empty());
  EXPECT_TRUE(r->homeFireAlarms.extraPlaces.empty());  // no place beyond the national ones (台所 is only an effort)
  EXPECT_EQ(r->homeFireAlarms.exemption.article, "第29条の5");
  const auto items = sbr::doc::regionItems(*r);
  const auto state = [&](const char* key) { return itemOf(items, key) ? itemOf(items, key)->state : std::string("(none)"); };
  const auto from = [&](const char* key) { return itemOf(items, key) ? itemOf(items, key)->from : std::string("(none)"); };
  EXPECT_EQ(state("building_ordinance"), "データあり");
  EXPECT_EQ(from("building_ordinance"), "広島県");
  EXPECT_EQ(state("home_fire_alarms"), "データあり");
  EXPECT_EQ(from("home_fire_alarms"), "備北地区消防組合");
  EXPECT_EQ(state("basement_ground"), "無し（確かめ済み）");
  EXPECT_EQ(state("law22_area"), "データあり");
  EXPECT_EQ(state("local_regulations"), "データあり");
  EXPECT_EQ(state("energy_zone"), "データあり");
  EXPECT_EQ(from("energy_zone"), "庄原市");
  EXPECT_EQ(state("seismic_z"), "データあり");
  EXPECT_EQ(from("seismic_z"), "広島県");
  // Looked for and not confirmed: 未確認 with why, and the layer.
  for (const char* key : {"confirmation_fee", "shadow_regulation", "fire_spread", "height_districts"}) {
    EXPECT_EQ(state(key), "未確認") << key;
    EXPECT_NE(itemOf(items, key)->text.find("調べたが確かめていない"), std::string::npos) << key << " " << itemOf(items, key)->text;
  }
  EXPECT_EQ(from("confirmation_fee"), "広島県");
  int unconfirmed = 0;
  for (const auto& i : items) unconfirmed += i.key == "unconfirmed" ? 1 : 0;
  EXPECT_EQ(unconfirmed, 10);
  // The other regions: the new items are said 未確認 (no data), never a value.
  const auto yokohama = sbr::doc::regionItems(*sbr::doc::regionById("jp-14100"));
  EXPECT_EQ(itemOf(yokohama, "energy_zone")->state, "未確認");
  EXPECT_EQ(itemOf(yokohama, "seismic_z")->state, "未確認");
}

TEST_F(RegionHiro, PartFromTheTownEnergyZoneAndSnowFormula) {
  site("広島県庄原市三日市町496番地1");
  // The part is found from the town (三日市町 = 旧庄原市), never asked.
  const auto part = row(sbr::doc::kSubAreaItem);
  EXPECT_EQ(part.state, "自動") << part.details;
  EXPECT_NE(part.details.find("旧庄原市の区域（地名地番から）"), std::string::npos) << part.details;
  EXPECT_DOUBLE_EQ(sbr::doc::siteWind(modeler.document()).v0, 30);
  auto zone = sbr::doc::siteEnergyZone(modeler.document());
  EXPECT_EQ(zone.zone, 5);
  EXPECT_EQ(zone.part, "旧庄原市の区域");
  // The 地域の区分 not yet given: asked; given 5: agrees; 4: to be looked at.
  EXPECT_EQ(row(sbr::doc::kEnergyZoneItem).state, "未入力");
  ok("set_energy_route", {{"route", "spec"}, {"region", 5}, {"source", "架空"}});
  EXPECT_EQ(row(sbr::doc::kEnergyZoneItem).state, "参考値内");
  ok("set_energy_route", {{"route", "spec"}, {"region", 4}, {"source", "架空"}});
  EXPECT_EQ(row(sbr::doc::kEnergyZoneItem).state, "要確認");
  // 垂直積雪量: a formula of the site's height: the height is asked for.
  auto snow = sbr::doc::siteSnow(modeler.document());
  EXPECT_EQ(snow.depthM, 0);
  EXPECT_TRUE(snow.byFormula);
  EXPECT_NE(snow.missing.find("敷地の標高の入力が要ります"), std::string::npos) << snow.missing;
  EXPECT_EQ(row(sbr::doc::kSnowItem).state, "入力不足");
  auto r = ok("set_site_ordinance", {{"snow", {{"site_elevation_m", 330}}}});
  EXPECT_NEAR(r["snow"]["depth_m"].get<double>(), 0.95 + 0.0036 * 5, 1e-9);
  EXPECT_EQ(r["site_area"]["how"], "地名地番から");
  EXPECT_EQ(r["energy_zone"]["zone"], 5);
  EXPECT_EQ(row(sbr::doc::kSnowItem).state, "値あり");
  ok("set_site_ordinance", {{"snow", {{"site_elevation_m", 200}}}});
  EXPECT_NEAR(sbr::doc::siteSnow(modeler.document()).depthM, 0.95 - 0.0036 * 125, 1e-9);
  ok("set_site_ordinance", {{"snow", {{"site_elevation_m", 0}}}});
  EXPECT_NEAR(sbr::doc::siteSnow(modeler.document()).depthM, 0.2, 1e-9);  // never under 0.20 m
  ASSERT_TRUE(modeler.undo());
  EXPECT_NEAR(sbr::doc::siteSnow(modeler.document()).depthM, 0.95 - 0.0036 * 125, 1e-9);
  ok("set_site_ordinance", {{"snow", {{"site_elevation_m", nullptr}}}});
  EXPECT_EQ(sbr::doc::siteSnow(modeler.document()).depthM, 0);
  EXPECT_FALSE(call("set_site_ordinance", {{"snow", {{"site_elevation_m", "330"}}}}).value("ok", true));
  EXPECT_FALSE(call("set_site_ordinance", {{"snow", {{"height", 330}}}}).value("ok", true));
  // The person's choice wins over the town: 旧東城町 is 4 地域, its formula not confirmed (未確認, never a value).
  ok("set_site_ordinance", {{"area", {{"id", "tojo"}}}, {"snow", {{"site_elevation_m", 330}}}});
  EXPECT_EQ(sbr::doc::siteEnergyZone(modeler.document()).zone, 4);
  EXPECT_EQ(row(sbr::doc::kSnowItem).state, "未確認");
  EXPECT_EQ(sbr::doc::siteSnow(modeler.document()).depthM, 0);
}

TEST_F(RegionHiro, TownNotListedAsksForThePart) {
  site("広島県庄原市架空町1番");
  EXPECT_EQ(row(sbr::doc::kSubAreaItem).state, "未入力");
  EXPECT_EQ(row(sbr::doc::kEnergyZoneItem).state, "未入力");
  EXPECT_NE(row(sbr::doc::kEnergyZoneItem).details.find("区域がまだ決まっていません"), std::string::npos);
  EXPECT_EQ(row(sbr::doc::kSnowItem).state, "未入力");
  EXPECT_DOUBLE_EQ(sbr::doc::siteWind(modeler.document()).v0, 30);  // the same in every part
}

TEST_F(RegionHiro, HiroshimaCliffAboveAndBelow) {
  site("広島県庄原市三日市町496番地1");
  const auto cliff = [&] { return row(sbr::doc::kCliffItem); };
  EXPECT_EQ(cliff().state, "未入力");
  EXPECT_NE(cliff().details.find("上に建てる時は高さ 2 m を超えるがけ、下に建てる時は高さ 5 m 以上のがけ"), std::string::npos) << cliff().details;
  // 3 m and no side: the side decides (above: in, below: out).
  ok("set_site_ordinance", {{"cliff", {{"is", "yes"}, {"height_mm", 3000}}}});
  EXPECT_EQ(cliff().state, "入力不足") << cliff().details;
  EXPECT_NE(cliff().details.find("建物ががけの上か下か"), std::string::npos) << cliff().details;
  ok("set_site_ordinance", {{"cliff", {{"side", "below"}}}});
  EXPECT_EQ(cliff().state, "対象外") << cliff().details;
  EXPECT_NE(cliff().details.find("5 m 未満"), std::string::npos) << cliff().details;
  ok("set_site_ordinance", {{"cliff", {{"side", "above"}}}});
  EXPECT_EQ(cliff().state, "入力不足") << cliff().details;  // the distance
  ok("set_site_ordinance", {{"cliff", {{"distance_mm", 5000}}}});
  EXPECT_EQ(cliff().state, "要確認") << cliff().details;  // 3 × 1.7 = 5.1 m
  EXPECT_NE(cliff().details.find("範囲（高さ×1.7）は 5.1 m"), std::string::npos) << cliff().details;
  ok("set_site_ordinance", {{"cliff", {{"distance_mm", 5200}}}});
  EXPECT_EQ(cliff().state, "対象外") << cliff().details;
  // Exactly 2 m above: not over 2 m. Exactly 5 m below: 5 m or more, from the top.
  ok("set_site_ordinance", {{"cliff", {{"height_mm", 2000}, {"distance_mm", 1000}}}});
  EXPECT_EQ(cliff().state, "対象外") << cliff().details;
  ok("set_site_ordinance", {{"cliff", {{"height_mm", 5000}, {"side", "below"}, {"distance_mm", 8000}}}});
  EXPECT_EQ(cliff().state, "要確認") << cliff().details;
  EXPECT_NE(cliff().details.find("上端から建物まで 8 m"), std::string::npos) << cliff().details;
  const json read = ok("site_ordinance");
  EXPECT_TRUE(read["cliff_rule"]["sides_differ"].get<bool>());
  EXPECT_EQ(read["cliff_rule"]["below"]["height_m"], 5);
  EXPECT_TRUE(read["cliff_rule"]["below"]["inclusive"].get<bool>());
  EXPECT_FALSE(read["cliff_rule"]["above"]["inclusive"].get<bool>());
  EXPECT_EQ(read["cliff_rule"]["below_from"], "top");
  // 広島県 has no 法52条5項 ordinance (read through): said so.
  EXPECT_NE(sbr::doc::basementOrdinance(modeler.document()).text.find("その条例は無い"), std::string::npos)
      << sbr::doc::basementOrdinance(modeler.document()).text;
}

// The regions already there: one height for both sides, the same rows as before, and no new rows where the data has
// no 地域の区分 or 垂直積雪量.
TEST_F(RegionHiro, OtherRegionsUnchanged) {
  site("横浜市西区架空町2番3");
  EXPECT_FALSE(has(sbr::doc::kEnergyZoneItem));
  EXPECT_FALSE(has(sbr::doc::kSnowItem));
  ok("set_site_ordinance", {{"cliff", {{"is", "yes"}, {"height_mm", 3200}, {"distance_mm", 5000}}}});
  EXPECT_EQ(row(sbr::doc::kCliffItem).state, "要確認") << row(sbr::doc::kCliffItem).details;  // no side needed: one height
  ok("set_site_ordinance", {{"cliff", {{"height_mm", 3000}}}});
  EXPECT_EQ(row(sbr::doc::kCliffItem).state, "対象外");  // 3 m is not over 3 m
  EXPECT_FALSE(ok("site_ordinance")["cliff_rule"]["sides_differ"].get<bool>());
  EXPECT_TRUE(ok("site_ordinance")["energy_zone"]["zone"].is_null());
  // 東京都 (世田谷区): its cliff over 2 m, both sides.
  ASSERT_TRUE(modeler.setProjectOutline({{"address", "東京都世田谷区太子堂二丁目1番"}}));
  ok("set_site_ordinance", {{"cliff", {{"height_mm", 2500}, {"distance_mm", 4000}, {"side", "below"}}}});
  EXPECT_EQ(row(sbr::doc::kCliffItem).state, "要確認") << row(sbr::doc::kCliffItem).details;
  EXPECT_NE(row(sbr::doc::kCliffItem).details.find("範囲（高さ×2）は 5 m"), std::string::npos) << row(sbr::doc::kCliffItem).details;
  // 川崎市: its 垂直積雪量 30 cm (a number) now shown as a row.
  ASSERT_TRUE(modeler.setProjectOutline({{"address", "川崎市中原区架空1-2"}}));
  EXPECT_EQ(row(sbr::doc::kSnowItem).state, "値あり");
  EXPECT_NEAR(sbr::doc::siteSnow(modeler.document()).depthM, 0.3, 1e-9);
}
