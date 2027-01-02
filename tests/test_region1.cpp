// Lane region1 (docs/lanes/region1.md): a site's region values filled from its municipality, each from its primary source
// (assets/national/jp-municipal-values.json): 地震地域係数 Z (昭55建告1793), 基準風速 V0 (平12建告1454), 省エネの地域の区分
// (平28国交告265 別表第10), and the 特定行政庁's 垂直積雪量・凍結深度 where read. Each is a 候補 (candidate) with its source
// until the person confirms it (one call, one undo step); a value typed by hand wins; a town split by its former
// municipalities needs the former one chosen, a value by district or height above sea level stays 未判定, and an
// unverified row is never confirmed.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RegionOrdinances.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct Region1 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2500);
    return r.value("result", json::object());
  }
  void site(const std::string& address) {
    const std::string s = ok("create_polygon", {{"points", {{0, 0, 0}, {12000, 0, 0}, {12000, 10000, 0}, {0, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", s}, {"source", "確認用"}});
    ok("set_project_outline", {{"items", {{"address", address}}}});
  }
  // the 省エネ region kept by set_energy_route (0: none)
  int energyRegion() {
    const json route = ok("site_info").value("energy_route", json());
    return route.is_object() ? route.value("region", 0) : 0;
  }
  static json item(const json& region, const std::string& key) {
    for (const auto& c : region.value("candidates", json::array()))
      if (c.value("key", std::string()) == key) return c;
    return json();
  }
};
}  // namespace

// 横浜市（例題 E〜H の敷地）: every value a candidate with its source; one call confirms them all (one undo step); the 省エネ
// region not typed yet is filled, the 垂直積雪量 is then the 細則's 30 cm, and the frost depth is 「定め無し」.
TEST_F(Region1, YokohamaValuesAreCandidatesUntilConfirmed) {
  site("横浜市青葉区架空町8番1");
  const json r = ok("site_region");
  ASSERT_TRUE(r.contains("municipality")) << r.dump().substr(0, 600);
  EXPECT_EQ(r["municipality"].value("code", std::string()), "14100");
  EXPECT_EQ(r["municipality"].value("how", std::string()), "地名地番から");
  const json z = item(r, "seismic_z"), v0 = item(r, "wind_v0"), zone = item(r, "energy_zone"), snow = item(r, "snow"),
             frost = item(r, "frost");
  EXPECT_EQ(z.value("state", std::string()), "候補") << z.dump();
  EXPECT_DOUBLE_EQ(z.value("value", 0.0), 1.0);
  EXPECT_NE(z.value("source", std::string()).find("昭和55年建設省告示第1793号"), std::string::npos) << z.dump();
  EXPECT_TRUE(z.value("verified", false));
  EXPECT_DOUBLE_EQ(v0.value("value", 0.0), 34);
  EXPECT_DOUBLE_EQ(zone.value("value", 0.0), 6);
  EXPECT_DOUBLE_EQ(snow.value("value", 0.0), 0.30);
  EXPECT_NE(snow.value("source", std::string()).find("第7条の4"), std::string::npos) << snow.dump();
  EXPECT_EQ(frost.value("state", std::string()), "定め無し") << frost.dump();
  // a candidate is not used before it is confirmed
  EXPECT_EQ(doc::siteSnow(m.document()).depthM, 0.0);
  EXPECT_EQ(energyRegion(), 0);

  const auto before = m.history().revision();
  const json done = ok("set_site_region", {{"accept", "all"}});
  EXPECT_EQ(item(done, "seismic_z").value("state", std::string()), "確定");
  EXPECT_DOUBLE_EQ(doc::siteSnow(m.document()).depthM, 0.30);
  EXPECT_NE(doc::siteSnow(m.document()).basis.find("第7条の4"), std::string::npos);
  EXPECT_EQ(doc::siteEnergyZone(m.document()).zone, 6);
  EXPECT_EQ(energyRegion(), 6);
  EXPECT_DOUBLE_EQ(doc::siteWind(m.document()).v0, 34);
  ASSERT_TRUE(ok("site_info").contains("region_values"));
  ok("undo");  // one step back takes all of it away
  EXPECT_EQ(m.history().revision(), before);
  EXPECT_EQ(doc::siteSnow(m.document()).depthM, 0.0);
  EXPECT_EQ(energyRegion(), 0);
}

// A value typed by hand wins: the 省エネ region typed 5 stays 5 when the candidate (6) is confirmed, and both are said.
TEST_F(Region1, ValuesTypedByHandWin) {
  site("神奈川県横浜市西区架空町2番3");
  ok("set_energy_route", {{"route", "spec"}, {"region", 5}, {"source", "手で入れた値"}});
  const json r = ok("site_region");
  const json zone = item(r, "energy_zone");
  EXPECT_EQ(zone.value("state", std::string()), "入力と候補が違う") << zone.dump();
  EXPECT_DOUBLE_EQ(zone.value("given", 0.0), 5);
  ok("set_site_region", {{"accept", {"energy_zone"}}});
  EXPECT_EQ(energyRegion(), 5);
}

// 熊本市: Z and V0 differ by the former municipality (1980 / 2000 names): 未判定 until the former one is chosen, then a
// candidate; confirming before that is refused. The 省エネ region (7) is one value.
TEST_F(Region1, ASplitTownNeedsItsFormerMunicipality) {
  site("熊本県熊本市北区植木町岩野1番");
  const json r = ok("site_region");
  EXPECT_EQ(r["municipality"].value("code", std::string()), "43100");
  const json z = item(r, "seismic_z");
  EXPECT_EQ(z.value("state", std::string()), "旧市町村が要る") << z.dump();
  EXPECT_TRUE(z["value"].is_null());
  bool ueki = false;
  for (const auto& p : z.value("parts", json::array())) ueki = ueki || p.value("former", std::string()) == "植木町";
  EXPECT_TRUE(ueki) << z.dump();
  EXPECT_FALSE(run("set_site_region", {{"accept", {"seismic_z"}}}).value("ok", true));
  ok("set_site_region", {{"former", {{"seismic_z", "植木町"}, {"wind_v0", "植木町"}}}});
  const json after = ok("site_region");
  EXPECT_DOUBLE_EQ(item(after, "seismic_z").value("value", 0.0), 0.8);
  EXPECT_DOUBLE_EQ(item(after, "wind_v0").value("value", 0.0), 32);
  EXPECT_DOUBLE_EQ(item(after, "energy_zone").value("value", 0.0), 7);
  ok("set_site_region", {{"accept", {"seismic_z", "wind_v0"}}});
  EXPECT_DOUBLE_EQ(doc::siteWind(m.document()).v0, 32);
}

// A value by district and height above sea level (熊本県 細則 第18条の3) stays 未判定 with what is needed; a whole-town one
// (荒尾市 20 cm) is a candidate.
TEST_F(Region1, ASnowValueByDistrictAndHeightStaysUndecided) {
  site("熊本県山鹿市架空町1番");
  const json snow = item(ok("site_region"), "snow");
  EXPECT_EQ(snow.value("state", std::string()), "入力が要る") << snow.dump();
  EXPECT_FALSE(run("set_site_region", {{"accept", {"snow"}}}).value("ok", true));
  ok("set_project_outline", {{"items", {{"address", "熊本県荒尾市架空町1番"}}}});
  EXPECT_DOUBLE_EQ(item(ok("site_region"), "snow").value("value", 0.0), 0.20);
}

// An unverified row (a village of the 北方領土, whose 郡 no list read here gives) is never a candidate and never confirmed.
// (Lane region2: 当別町 and 北海道's other towns, unverified here before, have their values now: test_region2b.cpp.)
TEST_F(Region1, AnUnverifiedRowIsNeverUsed) {
  site("北海道色丹郡色丹村架空1番");
  const json r = ok("site_region");
  EXPECT_EQ(r["municipality"].value("code", std::string()), "01695");
  const json z = item(r, "wind_v0");
  EXPECT_EQ(z.value("state", std::string()), "未確認") << z.dump();
  EXPECT_FALSE(z.value("verified", true));
  EXPECT_FALSE(run("set_site_region", {{"accept", {"wind_v0"}}}).value("ok", true));
  ok("set_site_region", {{"accept", "all"}});  // everything confirmable: not this one
  EXPECT_DOUBLE_EQ(doc::siteWind(m.document()).v0, 0.0);
}
