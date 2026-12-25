// Lane lawsafe1 (日影規制, 法第56条の2・別表第四, 令第135条の13, 令第2条): where the row said 対象外 although the building may be under it.
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/GroundLevel.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"

using json = nlohmann::json;
using namespace sbr;

namespace {
struct LawSafe1Shadow : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  // 18 m x 14 m from (-3000, -3500), as test_height2.
  void site() {
    const auto made = m.createPolygon({gp_Pnt(-3000, -3500, 0), gp_Pnt(15000, -3500, 0), gp_Pnt(15000, 10500, 0),
                                       gp_Pnt(-3000, 10500, 0)},
                                      "敷地");
    ASSERT_TRUE(made);
    ASSERT_TRUE(m.setSiteBoundary(doc::SiteBoundary{*made, "架空の地積測量図"}));
  }
  void yokohamaLowRise(int far) {
    ASSERT_TRUE(m.setProjectOutline({{"address", "横浜市架空区1-2-3"}}));
    ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "架空"}});
    ok("set_shadow_conditions", {{"far", far}, {"source", "架空の都市計画図"}});
  }
  void levels() { ASSERT_TRUE(m.setLevels({{"", "GL", 0}, {"", "1FL", 500}, {"", "2FL", 3400}})); }
  std::vector<std::string> walls(double top) {
    return ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 150}, {"height", top}})
        .at("ids")
        .get<std::vector<std::string>>();
  }
  // A box from z = 0 that counts as a part of that kind.
  std::string part(const std::string& kind, double top) {
    const std::string id = ok("create_box", {{"origin", {3000, 2000, 0}}, {"width", 1000}, {"depth", 1000}, {"height", top}}).at("id").get<std::string>();
    ok("set_attribute", {{"ids", {id}}, {"key", "kind"}, {"value", kind}});
    return id;
  }
  doc::ShadowRegulationResult check() { return doc::shadowRegulationCheck(m.document()); }
  static bool says(const doc::ShadowRegulationResult& r, const std::string& words) {
    return std::any_of(r.lines.begin(), r.lines.end(), [&](const std::string& l) { return l.find(words) != std::string::npos; });
  }
};
}  // namespace

// S1. 第一種低層・軒 6.5 m・2 階・高さ 10.5 m: not in 一の項, but a 対象建築物 of 令135条の13 (高さ 10 m 超): under the rule where its
// shadow falls on another 対象区域.
TEST_F(LawSafe1Shadow, OverTenMetresInALowRiseZoneMayStillCastOnAnother) {
  site();
  yokohamaLowRise(100);
  levels();
  walls(6500);
  part("roof", 10500);
  const auto r = check();
  EXPECT_EQ(r.result, "要確認") << r.summary;
  EXPECT_NE(r.summary.find("135条の13"), std::string::npos) << r.summary;
}

// S2. A 片流れ bearing at 6.0 m on its low side stands on walls up to 7.8 m on the other.
TEST_F(LawSafe1Shadow, AShedRoofsHighSideIsNotLeftOut) {
  site();
  levels();
  const auto ids = walls(6000);
  const std::string roof = ok("create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"kind", "shed"}, {"height", 6000},
                                              {"pitch", 3}, {"eave", 600}, {"fall", {0, -1}}}).at("id").get<std::string>();
  ok("fit_walls_to_roof", {{"roof", roof}, {"walls", ids}});
  const auto r = check();
  ASSERT_TRUE(r.measure.heightMm);
  ASSERT_LT(*r.measure.heightMm, 10000);
  EXPECT_EQ(r.result, "要確認") << r.summary;
  EXPECT_TRUE(says(r, "片流れは高い側")) << r.summary;
}

// S2. The frame's 桁 left at 6.5 m under a roof that bears at 7.5 m now.
TEST_F(LawSafe1Shadow, AnOldEaveBeamDoesNotHideAHigherRoof) {
  site();
  levels();
  walls(6500);
  part("eave_beam", 6500);
  ok("create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"kind", "gable"}, {"height", 7500}, {"pitch", 4}, {"eave", 600}});
  const auto r = check();
  EXPECT_EQ(r.result, "要確認") << r.summary;
  EXPECT_TRUE(says(r, "7.50 m ＞ 7 m")) << r.summary;
}

// S3. The contact with the ground differs by 4 m and no parts are given: no 地盤面 yet (令2条2項), the level GL is not one.
TEST_F(LawSafe1Shadow, MoreThanThreeMetresOfGroundWithoutPartsIsNotSettled) {
  site();
  ASSERT_TRUE(m.setLevels({{"", "GL", 2000}, {"", "1FL", 2500}, {"", "2FL", 5400}}));
  walls(8400);
  part("roof", 10500);
  const std::string contact =
      ok("create_polygon", {{"points", {{0, 0, 0}, {8000, 0, 0}, {8000, 6000, 0}, {0, 6000, 0}}}}).at("id").get<std::string>();
  ok("set_site_ground", {{"outline", contact}, {"datum", "BM"}, {"source", "架空の測量図"}, {"datum_z", 0},
                         {"samples", {{0, 0, 0}, {8000, 0, 0}, {8000, 6000, 4000}, {0, 6000, 4000}}}});
  ASSERT_EQ(doc::groundLevelStudy(m.document()).state, "区分が必要");
  const auto r = check();
  EXPECT_EQ(r.result, "要確認") << r.summary;
  EXPECT_TRUE(says(r, "地盤面が決まりません")) << r.summary;
}

// S3. No 地盤面 and no GL: measured from the model's z = 0 (here the 1FL).
TEST_F(LawSafe1Shadow, NoGroundAtAllIsNotSettled) {
  site();
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}, {"", "2FL", 2900}}));
  walls(6700);
  part("roof", 9000);
  const auto r = check();
  EXPECT_EQ(r.result, "要確認") << r.summary;
  EXPECT_TRUE(says(r, "地盤面が決まりません")) << r.summary;
}

// S3. The model's GL at -400 and a frame's own GL left at 0: 6.8 m from the one, 7.2 m from the other.
TEST_F(LawSafe1Shadow, TheLowerOfTwoGroundLevelsIsHeldAgainstTheResult) {
  site();
  ASSERT_TRUE(m.setLevels({{"", "GL", -400}, {"", "木造架構 1 GL", 0}, {"", "1FL", 500}, {"", "2FL", 3400}}));
  walls(6800);
  part("roof", 9000);
  const auto r = check();
  EXPECT_EQ(r.result, "要確認") << r.summary;
  EXPECT_TRUE(says(r, "7.20 m")) << r.summary;
}

// S4. The 10.5 m roof hidden: it is there all the same.
TEST_F(LawSafe1Shadow, AHiddenRoofIsSaid) {
  site();
  levels();
  walls(6400);
  const std::string roof = part("roof", 10500);
  EXPECT_NE(check().result, "対象外");
  ok("hide", {{"ids", {roof}}});
  const auto r = check();
  EXPECT_EQ(r.result, "要確認") << r.summary;
  EXPECT_TRUE(says(r, "隠している")) << r.summary;
}

// S5. No storey level: 階数 0 is not 「＜ 3」.
TEST_F(LawSafe1Shadow, NoStoreyLevelsIsNotTwoStoreysOrLess) {
  site();
  ASSERT_TRUE(m.setLevels({{"", "GL", 0}}));
  walls(6900);
  part("roof", 9200);
  const auto r = check();
  EXPECT_EQ(r.measure.storeys, 0);
  EXPECT_EQ(r.result, "要確認") << r.summary;
  EXPECT_TRUE(says(r, "階数が分かりません")) << r.summary;
}

// S6. 120 % in the 日影規制's conditions, 100 % in the 計画概要: the ordinance's row depends on which is right.
TEST_F(LawSafe1Shadow, TwoFloorAreaRatiosThatDifferAreAskedFor) {
  site();
  yokohamaLowRise(120);
  ok("set_project_outline", {{"items", {{"address", "横浜市架空区1-2-3"}, {"designated_far", "100"}}}});
  levels();
  walls(7500);
  part("roof", 9500);
  const auto r = check();
  EXPECT_EQ(r.result, "要確認") << r.summary;
  EXPECT_TRUE(says(r, "計画概要の指定容積率 100 %")) << r.summary;
}

// S7. 「対象区域から除く区域に当たる」 answered for one city's ordinance is not an answer for another's.
TEST_F(LawSafe1Shadow, TheExcludedAreaAnswerIsNotKeptForAnotherRegion) {
  site();
  yokohamaLowRise(100);
  ok("set_shadow_conditions", {{"excluded", "yes"}});
  levels();
  walls(7500);
  part("roof", 9500);
  ASSERT_EQ(check().result, "対象外");
  ASSERT_TRUE(m.setProjectOutline({{"address", "相模原市架空区1-2-3"}}));
  const auto r = check();
  ASSERT_EQ(r.regionName, "神奈川県相模原市");
  EXPECT_EQ(r.result, "対象") << r.summary;
  EXPECT_EQ(doc::shadowConditions(m.document()).excluded, "");
}

// S8. Walls only: the height is not known before there is a roof.
TEST_F(LawSafe1Shadow, WallsWithoutARoofHaveNoHeightYet) {
  site();
  levels();
  walls(6400);
  const auto r = check();
  EXPECT_EQ(r.result, "要確認") << r.summary;
  EXPECT_TRUE(says(r, "屋根がまだ無い")) << r.summary;
}

// S10. An answer to an exception of 世田谷区 is dropped in 横浜市, not in the way of every other answer; one that is asked for nowhere is
// refused as before.
TEST_F(LawSafe1Shadow, AnotherRegionsAnswersAreDropped) {
  site();
  ASSERT_TRUE(m.setProjectOutline({{"address", "東京都世田谷区架空町1-2-3"}}));
  ok("set_site_height_conditions", {{"zone", "neighborhood_commercial"}, {"district", "none"}, {"source", "架空"}});
  ok("set_shadow_conditions", {{"far", 300}, {"areas", {{"別表第五 6の項", "yes"}}}});
  EXPECT_EQ(doc::shadowConditions(m.document()).areas.size(), 1u);
  ASSERT_TRUE(m.setProjectOutline({{"address", "横浜市架空区1-2-3"}}));
  EXPECT_TRUE(doc::shadowConditions(m.document()).areas.empty());
  ok("set_shadow_conditions", {{"far", 100}});
  EXPECT_EQ(doc::shadowConditions(m.document()).farPercent, 100);
  doc::ShadowConditions wrong = doc::shadowConditions(m.document());
  wrong.areas["別表第五 6の項"] = "yes";
  EXPECT_FALSE(doc::setShadowConditions(m, wrong));
}
