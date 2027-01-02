// Lane energyext (docs/lanes/energyext.md): floors and foundation stems given as 外気に接する部分 / その他の部分 in the
// insulation input (set_insulation 'exposure'), so that the 設計内容説明書's 床 and 基礎壁 rows get 適 / 不適 against
// 告示第266号 1(2)ロ(イ)'s values (木造軸組構法: 床 外気 充填 5.2・5.2・3.3・3.3, 基礎壁 その他 1.2・1.2・0.5・0.5, read in the
// notice's text p.6); and its 記入日 is the drawings' date.
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/draw/Drawing.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct EnergyExt : testing::Test {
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
  std::string floorOver, floorOther, stemOut, stemIn;
  // A box 8 x 6 m on 6 地域 by the 仕様基準; two floors (one over a piloti), two foundation stems (outer and inner).
  void house() {
    EXPECT_TRUE(modeler.setLevels({{"", "GL", -500}, {"", "1FL", 0}, {"", "2FL", 3000}}));
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 2800}});
    const std::string site = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {14000, -2000, 0}, {14000, 10000, 0}, {-2000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "確認用"}});
    ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "確認用"}});
    floorOther = ok("create_slab", {{"outline", {{0, 0}, {5000, 0}, {5000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 200}})["id"];
    floorOver = ok("create_slab", {{"outline", {{5000, 0}, {8000, 0}, {8000, 6000}, {5000, 6000}}}, {"top", 0}, {"thickness", 200}})["id"];
    stemOut = ok("create_box", {{"origin", {-75, -75, -450}}, {"width", 150}, {"depth", 6150}, {"height", 350}})["id"];
    stemIn = ok("create_box", {{"origin", {4925, 0, -450}}, {"width", 150}, {"depth", 6000}, {"height", 350}})["id"];
    ASSERT_TRUE(modeler.setAttributeValues("kind", {{stemOut, "foundation_stem"}, {stemIn, "foundation_stem"}}));
    // 押出法ポリスチレンフォーム 3種 λ 0.028: 65 mm → R 2.32 (その他 2.2 を満たす、外気 3.3 に足りない); 100 mm → R 3.57.
    ok("set_insulation", {{"ids", {floorOther, floorOver}}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 65},
                          {"conductivity", 0.028}, {"placement", "fill"}, {"source", "確認用"}});
    // 基礎断熱 R = 50 / 1000 / 0.028 = 1.79 (外気 1.7 を満たす), 20 mm → R 0.71 (その他 0.5 を満たす、外気 1.7 に足りない)
    ok("set_insulation", {{"ids", {stemOut}}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 50},
                          {"conductivity", 0.028}, {"placement", "fill"}, {"source", "確認用"}});
    ok("set_insulation", {{"ids", {stemIn}}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 20},
                          {"conductivity", 0.028}, {"placement", "fill"}, {"source", "確認用"}});
  }
  static const std::vector<std::string>* row(const sbr::draw::Table& t, const std::string& item) {
    for (const auto& r : t.rows)
      if (r.size() > 1 && r[1] == item) return &r;
    return nullptr;
  }
};
}  // namespace

// Not given: the two rows are 要確認 (as before); given, each part is compared with its own value.
TEST_F(EnergyExt, FloorsAndStemsAreComparedByTheirExposure) {
  house();
  auto t = sbr::doc::energyDesignStatement(modeler.document());
  ASSERT_NE(row(t, "床（外気に接する部分）"), nullptr);
  ASSERT_NE(row(t, "基礎壁（その他の部分）"), nullptr);
  EXPECT_EQ((*row(t, "床（外気に接する部分）"))[4], "要確認");
  EXPECT_EQ((*row(t, "基礎壁（その他の部分）"))[4], "要確認");
  // Given: the floor over the piloti is 外気に接する (R 2.32 < 3.3: 不適), the other その他 (適); the inner stem その他
  // (R 0.71 ≧ 0.5: 適), the outer 外気に接する (R 1.79 ≧ 1.7: 適).
  ok("set_insulation", {{"ids", {floorOver}}, {"exposure", "outside_air"}});
  ok("set_insulation", {{"ids", {floorOther}}, {"exposure", "other"}});
  ok("set_insulation", {{"ids", {stemIn}}, {"exposure", "other"}});
  ok("set_insulation", {{"ids", {stemOut}}, {"exposure", "outside_air"}});
  t = sbr::doc::energyDesignStatement(modeler.document());
  EXPECT_EQ((*row(t, "床（外気に接する部分）"))[4], "不適") << (*row(t, "床（外気に接する部分）"))[2];
  EXPECT_NE((*row(t, "床（外気に接する部分）"))[3].find("3.3"), std::string::npos);
  EXPECT_EQ((*row(t, "床（その他の部分）"))[4], "適");
  EXPECT_EQ((*row(t, "基礎壁（外気に接する部分）"))[4], "適");
  EXPECT_EQ((*row(t, "基礎壁（その他の部分）"))[4], "適");
  EXPECT_EQ((*row(t, "基礎壁（その他の部分）"))[3], "R≧0.5");
  EXPECT_EQ(t.rows.back()[4].find("要確認"), std::string::npos) << t.rows.back()[4];
  // The insulation stays as it was when the exposure alone is given; thicker, the floor over the piloti meets 3.3.
  ok("set_insulation", {{"ids", {floorOver}}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 100},
                        {"conductivity", 0.028}, {"placement", "fill"}, {"source", "確認用"}});
  t = sbr::doc::energyDesignStatement(modeler.document());
  EXPECT_EQ((*row(t, "床（外気に接する部分）"))[4], "適") << "the exposure kept when the insulation is given again";
  // The 断熱仕様表 and the checklist say the floor's own row too.
  bool tableRow = false;
  for (const auto& r : sbr::doc::insulationSpecificationTable(modeler.document()).rows) tableRow |= r[0] == "床（外気に接する部分）" && r[5] == "R≧3.3";
  EXPECT_TRUE(tableRow);
  // Only floors and stems; a wrong word refused.
  std::string wall;
  for (const auto& o : modeler.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "wall") wall = o.id;
  EXPECT_FALSE(call("set_insulation", {{"ids", {wall}}, {"exposure", "outside_air"}}).value("ok", true));
  EXPECT_FALSE(call("set_insulation", {{"ids", {floorOver}}, {"exposure", "outdoor"}}).value("ok", true));
}

// A floor given as 外気に接する without any insulation: 未入力 (not silently left out).
TEST_F(EnergyExt, AnOutsideAirFloorWithoutInsulationIsSaid) {
  house();
  ok("set_insulation", {{"ids", {floorOver}}, {"material", ""}, {"exposure", "outside_air"}});
  const auto t = sbr::doc::energyDesignStatement(modeler.document());
  EXPECT_EQ((*row(t, "床（外気に接する部分）"))[4], "未入力");
  EXPECT_NE((*row(t, "床（外気に接する部分）"))[2].find("断熱材の入力なし"), std::string::npos);
}

// The 記入日 is the drawings' date (the title block's); none given: 未入力.
TEST_F(EnergyExt, TheDateIsTheDrawingsDate) {
  house();
  EXPECT_EQ((*row(sbr::doc::energyDesignStatement(modeler.document()), "記入日"))[2].rfind("未入力", 0), 0u);
  EXPECT_EQ((*row(sbr::doc::energyDesignStatement(modeler.document(), "2026-12-18"), "記入日"))[2], "2026-12-18");
}
