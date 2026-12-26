// docs/lanes/kanto2.md: 相模原市 (its values by the former towns: V0 32/34, 垂直積雪量 35/40 cm, chosen by the person),
// さいたま市 (V0 by the former cities, the completion add by area) and 千葉市 (its bent slants, V0 36), each found from
// its 地名地番 with its prefecture's layer; the part of the city the same on the screen's rows and for the AI.
#include <gtest/gtest.h>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitIntake.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/RegionOrdinances.h"
#include "sbr/doc/RegionalRules.h"
#include "sbr/doc/Schedules.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct Kanto2 : testing::Test {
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
    ok("set_site_road", {{"start", {0, 0, 0}}, {"end", {20000, 0, 0}}, {"width_m", 4}, {"source", "架空の道路"}});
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

TEST_F(Kanto2, CitiesFoundWithTheirPrefectureLayers) {
  const auto layers = [](const char* id) {
    std::string out;
    for (const auto& l : sbr::doc::regionById(id)->stack) out += (out.empty() ? "" : "→") + l.name;
    return out;
  };
  EXPECT_EQ(layers("jp-14150"), "神奈川県→相模原市");
  EXPECT_EQ(layers("jp-11100"), "埼玉県→さいたま市");
  EXPECT_EQ(layers("jp-12100"), "千葉県→千葉市");
  EXPECT_EQ(sbr::doc::regionOfAddress("相模原市緑区架空1-2")->id, "jp-14150");
  EXPECT_EQ(sbr::doc::regionOfAddress("埼玉県さいたま市浦和区架空1")->id, "jp-11100");
  EXPECT_EQ(sbr::doc::regionOfAddress("千葉市中央区架空1-2")->id, "jp-12100");
  // The prefecture layers hold nothing yet: no prefecture rule shows in a city it may not reach (未確認 instead).
  for (const char* id : {"jp-11100", "jp-12100"})
    for (const auto& i : sbr::doc::regionItems(*sbr::doc::regionById(id)))
      if (i.key == "building_ordinance" || i.key == "shadow_regulation" || i.key == "law22_area") EXPECT_EQ(i.state, "未確認") << id << " " << i.key;
}

TEST_F(Kanto2, SagamiharaAsksForThePartOfTheCity) {
  site("神奈川県相模原市緑区架空1-2-3");
  auto part = row(sbr::doc::kSubAreaItem);
  EXPECT_EQ(part.state, "未入力");
  EXPECT_NE(part.details.find("旧津久井町・相模湖町・藤野町の区域：基準風速 V0 32 m/s・垂直積雪量 40 cm"), std::string::npos) << part.details;
  auto wind = sbr::doc::siteWind(modeler.document());
  EXPECT_EQ(wind.v0, 0);
  EXPECT_NE(wind.missing.find("区域がまだ選ばれていない"), std::string::npos) << wind.missing;
  // A wrong part is refused; the right one is kept (one undo step) and gives the part's V0.
  EXPECT_FALSE(call("set_site_ordinance", {{"area", {{"id", "omiya_yono"}}}}).value("ok", true));
  auto r = ok("set_site_ordinance", {{"area", {{"id", "tsukui_sagamiko_fujino"}}}});
  EXPECT_EQ(r["inputs"]["area"]["id"], "tsukui_sagamiko_fujino");
  EXPECT_EQ(r["wind"]["v0_mps"], 32);
  EXPECT_EQ(r["areas"].size(), 3u);
  EXPECT_EQ(row(sbr::doc::kSubAreaItem).state, "入力済み");
  wind = sbr::doc::siteWind(modeler.document());
  EXPECT_DOUBLE_EQ(wind.v0, 32);
  EXPECT_EQ(wind.part, "旧津久井町・相模湖町・藤野町の区域");
  ok("set_site_ordinance", {{"area", {{"id", "shiroyama"}}}});
  EXPECT_DOUBLE_EQ(sbr::doc::siteWind(modeler.document()).v0, 34);
  ASSERT_TRUE(modeler.undo());
  EXPECT_DOUBLE_EQ(sbr::doc::siteWind(modeler.document()).v0, 32);
}

TEST_F(Kanto2, SagamiharaRules) {
  site("相模原市中央区架空1-2-3");
  const sbr::doc::Region* s = sbr::doc::regionById("jp-14150");
  EXPECT_EQ(sbr::doc::regionConfirmationFee(*s, 120), 43000);
  EXPECT_EQ(s->completionEnergyDetachedAdd, 14000);
  EXPECT_EQ(row(sbr::doc::kFlagLotItem).state, "対象外");
  EXPECT_EQ(row(sbr::doc::kCornerItem).state, "対象外");
  ok("set_site_ordinance", {{"cliff", {{"is", "yes"}, {"height_mm", 3200}, {"distance_mm", 5000}}}});
  const auto cliff = row(sbr::doc::kCliffItem);
  EXPECT_EQ(cliff.state, "要確認") << cliff.details;
  EXPECT_NE(cliff.details.find("相模原市建築基準条例 第5条"), std::string::npos) << cliff.details;
  EXPECT_NE(cliff.details.find("勾配45度以下"), std::string::npos) << cliff.details;
  // 法22条区域 only on a figure: asked for, never a pass.
  auto fire = row(sbr::doc::kFireAreaItem);
  EXPECT_EQ(fire.state, "未入力") << fire.details;
  EXPECT_NE(fire.details.find("図で示されていて"), std::string::npos) << fire.details;
  ASSERT_TRUE(modeler.setProjectOutline({{"fire_zone", "article22"}}));
  EXPECT_EQ(row(sbr::doc::kFireAreaItem).state, "要確認");
  // 法52条5項 (第5条の2〜4): the lowest point; not a detached house.
  const auto o = sbr::doc::basementOrdinance(modeler.document());
  EXPECT_FALSE(o.applies);
  EXPECT_NE(o.text.find("共同住宅・長屋以外には適用しない"), std::string::npos) << o.text;
}

TEST_F(Kanto2, SaitamaPartsAndTheCompletionAddByArea) {
  site("さいたま市大宮区架空1-2-3");
  EXPECT_EQ(row(sbr::doc::kSubAreaItem).state, "未入力");
  ok("set_site_ordinance", {{"area", {{"id", "omiya_yono"}}}});
  EXPECT_DOUBLE_EQ(sbr::doc::siteWind(modeler.document()).v0, 32);
  ok("set_site_ordinance", {{"area", {{"id", "urawa_iwatsuki"}}}});
  EXPECT_DOUBLE_EQ(sbr::doc::siteWind(modeler.document()).v0, 34);
  const sbr::doc::Region* s = sbr::doc::regionById("jp-11100");
  EXPECT_EQ(sbr::doc::regionConfirmationFee(*s, 120), 34000);
  EXPECT_EQ(sbr::doc::bracketFee(s->completionEnergyDetachedBrackets, 120), 6000);
  EXPECT_EQ(sbr::doc::bracketFee(s->completionEnergyDetachedBrackets, 30), 3000);
  EXPECT_TRUE(s->homeFireAlarms.extraPlaces.empty());  // no kitchen beyond the national rule
  EXPECT_FALSE(s->homeFireAlarms.source.url.empty());
  const auto d = sbr::doc::heightDistrictRule("saitama_15m");
  ASSERT_TRUE(d);
  EXPECT_DOUBLE_EQ(d->heightCapMm, 15000);
  EXPECT_TRUE(d->slant.empty());
  // The flag lot / cliff / corner: 未確認 (whether 埼玉県's ordinance reaches the city is not settled).
  EXPECT_EQ(row(sbr::doc::kFlagLotItem).state, "未確認");
}

TEST_F(Kanto2, SaitamaCompletionAddInTheIntakeFees) {
  site("さいたま市浦和区架空1-2-3");
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  for (double base : {0.0, 3000.0})
    ok("create_wall", {{"points", {{0, 0}, {10000, 0}, {10000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 150}, {"height", 3000},
                       {"base", base}});
  ASSERT_TRUE(modeler.setProjectOutline({{"energy_plan", "submitted"}, {"work_kind", "new"}}));
  const auto review = sbr::doc::intakeReview(modeler.document(), nullptr, "", true);
  ASSERT_EQ(review.fee.state, "候補") << review.fee.state;
  bool found = false;
  for (const auto& line : review.fee.inspections)
    if (line.item.find("完了検査の加算") != std::string::npos) {
      found = true;
      EXPECT_TRUE(line.applies);
      EXPECT_EQ(line.fee, 6000) << line.bracket;  // 100㎡を超え200㎡以下
    }
  EXPECT_TRUE(found);
}

TEST_F(Kanto2, ChibaBentSlantsAndOneWind) {
  site("千葉県千葉市中央区架空1-2-3");
  EXPECT_DOUBLE_EQ(sbr::doc::siteWind(modeler.document()).v0, 36);
  const auto one = sbr::doc::heightDistrictRule("chiba_20m_1");
  ASSERT_TRUE(one);
  EXPECT_DOUBLE_EQ(sbr::doc::slantHeightAt(one->slant, 4000), 10000);  // 1.25 × 4 + 5
  EXPECT_DOUBLE_EQ(sbr::doc::slantHeightAt(one->slant, 14000), 16000);  // 0.6 × 10 + 10
  EXPECT_TRUE(one->roadOppositeSide);
  const sbr::doc::Region* c = sbr::doc::regionById("jp-12100");
  EXPECT_EQ(sbr::doc::regionConfirmationFee(*c, 120), 35000);
  EXPECT_EQ(sbr::doc::bracketFee(c->completionFees, 120), 40000);
  EXPECT_EQ(sbr::doc::bracketFee(c->interimFees, 120), 32000);
  EXPECT_EQ(c->completionEnergyDetachedAdd, 0);
  ASSERT_EQ(c->homeFireAlarms.extraPlaces.size(), 1u);
  EXPECT_EQ(c->homeFireAlarms.extraPlaces[0].altKind, "定温式");
  // One value for the whole city: no part to choose.
  for (const auto& r : sbr::doc::permitSiteChecks(modeler.document())) EXPECT_NE(r.item, sbr::doc::kSubAreaItem);
}
