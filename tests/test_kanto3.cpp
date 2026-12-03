// docs/lanes/kanto3.md: 茨城県・栃木県・群馬県 as layers and 水戸市・宇都宮市・前橋市 under them. A prefecture's rules
// (がけ・路地状・日影・県の手数料) stay in its layer; a city whose reach is not settled marks them 未確認 in its own file
// ("unknown"), so they never show as the city's. 路地状 rows bounded by 「未満」 (茨城県), がけ measured from the top for a
// building below (栃木・群馬・茨城), 前橋市's snow by road-bounded areas, the completion add by area (前橋市).
#include <gtest/gtest.h>
#include <tuple>
#include <vector>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/RegionOrdinances.h"
#include "sbr/doc/Schedules.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct Kanto3 : testing::Test {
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
    ok("set_project_outline", {{"items", {{"address", address}, {"main_use", "一戸建ての住宅"}}}});
  }
  sbr::doc::PermitCheck row(const std::string& item) {
    for (const auto& c : sbr::doc::permitSiteChecks(modeler.document()))
      if (c.item == item) return c;
    ADD_FAILURE() << "no row " << item;
    return {};
  }
  std::string state(const char* region, const char* key) {
    for (const auto& i : sbr::doc::regionItems(*sbr::doc::regionById(region)))
      if (i.key == key) return i.state;
    return "?";
  }
};
}  // namespace

TEST_F(Kanto3, LayersAndAddresses) {
  for (const auto& [id, layer, address] : std::vector<std::tuple<std::string, std::string, std::string>>{
           {"jp-08201", "茨城県", "水戸市架空町1-2"}, {"jp-09201", "栃木県", "栃木県宇都宮市架空町1"}, {"jp-10201", "群馬県", "前橋市架空町1-2"}}) {
    const sbr::doc::Region* r = sbr::doc::regionById(id);
    ASSERT_NE(r, nullptr) << id;
    ASSERT_EQ(r->stack.size(), 2u);
    EXPECT_EQ(r->stack[0].name, layer);
    EXPECT_EQ(sbr::doc::regionOfAddress(address), r) << address;
  }
  // The prefecture's rules do not show for the city (未確認), though the layer has them.
  for (const char* id : {"jp-08201", "jp-09201", "jp-10201"}) {
    EXPECT_EQ(state(id, "building_ordinance"), "未確認") << id;
    EXPECT_EQ(state(id, "shadow_regulation"), "未確認") << id;
  }
  EXPECT_TRUE(sbr::doc::regionById("jp-08")->shadow.known());
  EXPECT_TRUE(sbr::doc::regionById("jp-10")->shadow.known());
  EXPECT_FALSE(sbr::doc::regionById("jp-08201")->shadow.known());
  EXPECT_EQ(state("jp-08201", "confirmation_fee"), "未確認");  // 水戸市: only the city's page was read
  EXPECT_EQ(state("jp-08201", "home_fire_alarms"), "未確認");
  EXPECT_DOUBLE_EQ(sbr::doc::regionById("jp-08201")->wind.v0Mps, 32);
  EXPECT_DOUBLE_EQ(sbr::doc::regionById("jp-09201")->wind.v0Mps, 30);
  // The site rows say why, in the city's words.
  site("茨城県水戸市架空町1-2-3");
  const auto flag = row(sbr::doc::kFlagLotItem);
  EXPECT_EQ(flag.state, "未確認");
  EXPECT_NE(flag.details.find("茨城県建築基準条例が水戸市に掛かるか"), std::string::npos) << flag.details;
}

TEST_F(Kanto3, FeesAsTheOrdinancesGiveThem) {
  const sbr::doc::Region* u = sbr::doc::regionById("jp-09201");
  EXPECT_EQ(sbr::doc::regionConfirmationFee(*u, 120), 28000);
  EXPECT_DOUBLE_EQ(u->changeFactor, 0);  // 計画変更の 1/2 was not read: not in the data
  const sbr::doc::Region* m = sbr::doc::regionById("jp-10201");
  EXPECT_EQ(sbr::doc::regionConfirmationFee(*m, 30), 10000);
  EXPECT_EQ(sbr::doc::regionConfirmationFee(*m, 120), 26000);
  EXPECT_EQ(sbr::doc::bracketFee(m->completionFees, 120), 26000);
  EXPECT_EQ(sbr::doc::bracketFee(m->completionFeesAfterInterim, 120), 25000);
  EXPECT_EQ(sbr::doc::bracketFee(m->interimFees, 120), 20000);
  EXPECT_EQ(sbr::doc::bracketFee(m->completionEnergyDetachedBrackets, 120), 5000);
  EXPECT_EQ(sbr::doc::bracketFee(m->completionEnergyDetachedBrackets, 300), 8000);
  EXPECT_TRUE(m->homeFireAlarms.extraPlaces.empty());  // 台所 is only 努力義務 (第38条の7)
  EXPECT_EQ(sbr::doc::regionConfirmationFee(*sbr::doc::regionById("jp-08"), 120), 34000);  // 茨城県's own
}

TEST_F(Kanto3, MaebashiSnowByRoadBoundedAreas) {
  site("群馬県前橋市架空町1-2-3");
  auto part = row(sbr::doc::kSubAreaItem);
  EXPECT_EQ(part.state, "未入力");
  EXPECT_NE(part.details.find("国道353号線以北の区域：垂直積雪量は告示式による数値"), std::string::npos) << part.details;
  EXPECT_NE(part.details.find("その他の区域：垂直積雪量 35 cm・又は告示式による数値"), std::string::npos) << part.details;
  // V0 is one for the whole city: given whatever the part.
  EXPECT_DOUBLE_EQ(sbr::doc::siteWind(modeler.document()).v0, 30);
  ok("set_site_ordinance", {{"area", {{"id", "other"}}}});
  EXPECT_EQ(row(sbr::doc::kSubAreaItem).state, "入力済み");
}

// 路地状 rows bounded by 「未満」 (茨城県 第3条) and by 「以下」 (東京都 第3条): the bound itself falls on different sides.
TEST_F(Kanto3, FlagLotUnderAndUpToBounds) {
  const json ib = json::parse(sbr::doc::regionById("jp-08")->raw.at("building_ordinance")).at("flag_lot").at("rows");
  EXPECT_DOUBLE_EQ(sbr::doc::flagLotWidthFor(ib.dump(), 19999), 2000);
  EXPECT_DOUBLE_EQ(sbr::doc::flagLotWidthFor(ib.dump(), 20000), 3000);  // 20 m 以上 40 m 未満
  EXPECT_DOUBLE_EQ(sbr::doc::flagLotWidthFor(ib.dump(), 39999), 3000);
  EXPECT_DOUBLE_EQ(sbr::doc::flagLotWidthFor(ib.dump(), 40000), 4000);
  EXPECT_EQ(sbr::doc::flagLotRowsText(ib.dump()),
            "長さ 20 m 未満は幅員 2 m 以上、長さ 20 m 以上 40 m 未満は幅員 3 m 以上、40 m 以上は幅員 4 m 以上");
  const json tk = json::parse(sbr::doc::regionById("jp-13")->raw.at("building_ordinance")).at("flag_lot").at("rows");
  EXPECT_DOUBLE_EQ(sbr::doc::flagLotWidthFor(tk.dump(), 20000), 2000);  // 20 m 以下
  EXPECT_DOUBLE_EQ(sbr::doc::flagLotWidthFor(tk.dump(), 20001), 3000);
  EXPECT_EQ(sbr::doc::flagLotRowsText(tk.dump()), "長さ 20 m 以下は幅員 2 m 以上、20 m を超えると幅員 3 m 以上");
}
