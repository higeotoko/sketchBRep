// docs/lanes/ordinance2.md: 33 prefectures' building ordinances as layers (がけ・路地状・隅切り・日影・角地の建蔽率): every
// layer reads with its source, no value shows in a city it is not known to reach, and the forms added for them (a larger
// floor area's rows, a cliff rule shown by its words, a cut by the leg's length, one narrow road) are judged.
#include <cmath>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/RegionOrdinances.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
const char* kPrefectures[] = {"01", "02", "04", "06", "07", "11", "12", "14", "16", "17", "18", "20", "21", "22", "24", "25",
                              "26", "27", "28", "30", "32", "33", "35", "37", "38", "39", "42", "43", "44", "45", "46", "47"};
struct Ordinance2 : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  json ok(const std::string& command, json args = json::object()) {
    json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  // A corner site: roads along y = 0 (width a) and x = 0 (width b).
  void site(double a, double b) {
    const auto outline = ok("create_polygon", {{"points", {{0, 0, 0}, {20000, 0, 0}, {20000, 30000, 0}, {0, 30000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
    ok("set_site_road", {{"start", {0, 0, 0}}, {"end", {20000, 0, 0}}, {"width_m", a}, {"source", "架空の道路"}});
    ok("set_site_road", {{"start", {0, 0, 0}}, {"end", {0, 30000, 0}}, {"width_m", b}, {"source", "架空の道路"}, {"another", true}});
  }
  sbr::doc::PermitCheck row(const char* prefecture, const std::string& item) {
    const sbr::doc::Region* r = sbr::doc::regionById(std::string("jp-") + prefecture);
    if (r)
      for (const auto& c : sbr::doc::buildingOrdinanceChecks(modeler.document(), *r))
        if (c.item == item) return c;
    ADD_FAILURE() << prefecture << " no row " << item;
    return {};
  }
};
bool contains(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
}  // namespace

TEST_F(Ordinance2, EveryLayerReadsWithItsSource) {
  site(4, 4);
  for (const char* p : kPrefectures) {
    SCOPED_TRACE(p);
    const sbr::doc::Region* r = sbr::doc::regionById(std::string("jp-") + p);
    ASSERT_TRUE(r);
    EXPECT_FALSE(r->isSite());
    ASSERT_TRUE(r->raw.count("building_ordinance"));
    const json bo = json::parse(r->raw.at("building_ordinance"));
    for (const char* key : {"flag_lot", "cliff", "corner_cut"}) {
      ASSERT_TRUE(bo.contains(key)) << key;
      const json& v = bo.at(key);
      EXPECT_TRUE(v.value("none", false) ? !v.value("note", "").empty() : !v.value("article", "").empty()) << key;
    }
    if (!bo.at("cliff").value("none", false)) EXPECT_FALSE(bo.at("cliff_text").value("rule", "").empty());
    if (!bo.at("corner_cut").value("none", false)) EXPECT_FALSE(bo.at("corner_text").value("rule", "").empty());
    EXPECT_TRUE(r->shadow.known());
    EXPECT_EQ(r->shadow.defaultPlaneM, 4.0);
    for (const auto& s : r->shadow.rows) {
      EXPECT_FALSE(s.zones.empty());
      EXPECT_TRUE(s.item >= 1 && s.item <= 3);
    }
    for (const char* key : {"building_ordinance", "shadow_regulation", "corner_coverage"}) {
      if (!r->raw.count(key)) continue;
      const json source = json::parse(r->raw.at(key)).at("source");
      EXPECT_EQ(source.value("url", "").rfind("http", 0), 0u) << key;
      EXPECT_EQ(source.value("checked_on", ""), "2026-12-24") << key;
      EXPECT_FALSE(source.value("citation", "").empty()) << key;
    }
    EXPECT_FALSE(r->raw.count("snow"));  // another lane's
    // Nothing given yet: each row asks, or says it does not apply; none claims to pass.
    for (const auto& c : sbr::doc::buildingOrdinanceChecks(modeler.document(), *r))
      EXPECT_TRUE(c.state == "未入力" || c.state == "対象外" || c.state == "要確認") << c.item << " " << c.state;
  }
}

// 佐賀県: only the cliff's article could be read; the rest says 未確認, not 「無し」.
TEST_F(Ordinance2, SagaHasTheCliffOnly) {
  site(4, 4);
  ok("set_site_ordinance", {{"cliff", {{"is", "yes"}, {"height_mm", 4000}, {"distance_mm", 5000}, {"side", "above"}}}});
  EXPECT_EQ(row("41", sbr::doc::kCliffItem).state, "要確認");
  EXPECT_EQ(row("41", sbr::doc::kFlagLotItem).state, "未確認");
  EXPECT_EQ(row("41", sbr::doc::kCornerItem).state, "未確認");
  EXPECT_FALSE(sbr::doc::regionById("jp-41")->shadow.known());
}

TEST_F(Ordinance2, NoPrefectureValueShowsInACityItIsNotKnownToReach) {
  for (const char* id : {"jp-11100", "jp-12100", "jp-14100", "jp-14130", "jp-14150"}) {
    const sbr::doc::Region* r = sbr::doc::regionById(id);
    ASSERT_TRUE(r) << id;
    int seen = 0;
    for (const auto& i : sbr::doc::regionItems(*r)) {
      if (i.key == "corner_coverage") {
        ++seen;
        EXPECT_EQ(i.state, "未確認") << id;
      }
      if (i.key == "building_ordinance" || i.key == "shadow_regulation") EXPECT_FALSE(contains(i.from, "県")) << id << " " << i.key;
    }
    EXPECT_EQ(seen, 1) << id;
  }
  EXPECT_EQ(sbr::doc::siteRegions().size(), 10u);
}

TEST_F(Ordinance2, CornerCoverageIsShownNotJudged) {
  for (const auto& i : sbr::doc::regionItems(*sbr::doc::regionById("jp-26")))
    if (i.key == "corner_coverage") {
      EXPECT_EQ(i.state, "データあり");
      EXPECT_TRUE(contains(i.text, "第20条") && contains(i.text, "135 度以下") && contains(i.text, "判定はしていません")) << i.text;
    }
}

TEST_F(Ordinance2, FlagLotByLengthAndFloorArea) {
  site(4, 8);
  ok("set_site_ordinance", {{"flag_lot", {{"is", "yes"}, {"length_mm", 15000}, {"width_mm", 2600}}}});
  EXPECT_EQ(row("01", sbr::doc::kFlagLotItem).state, "参考値内");  // 15 m 以下: 2 m
  EXPECT_EQ(row("11", sbr::doc::kFlagLotItem).state, "要確認");    // 15 m 以上 20 m 未満: 3 m
  EXPECT_EQ(row("25", sbr::doc::kFlagLotItem).state, "要確認");    // 10 m を超え 20 m 以下: 3 m
  EXPECT_EQ(row("26", sbr::doc::kFlagLotItem).state, "参考値内");  // 20 m 以下: 2 m
  EXPECT_EQ(row("02", sbr::doc::kFlagLotItem).state, "対象外");    // not a detached house
  // Over 200 ㎡ in all: 北海道's 2 m becomes 3 m, whatever the structure; 福島県's limit is 500 ㎡.
  ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 3000}}}}});
  for (const double z : {0.0, 3000.0})
    ok("create_wall", {{"points", {{4000, 4000}, {16000, 4000}, {16000, 14000}, {4000, 14000}, {4000, 4000}}}, {"base", z}, {"height", 2800}, {"thickness", 150}});
  EXPECT_EQ(row("07", sbr::doc::kFlagLotItem).state, "参考値内");
  const auto large = row("01", sbr::doc::kFlagLotItem);
  EXPECT_TRUE(contains(large.details, "延べ面積 200 ㎡ を超える時は")) << large.details;
  EXPECT_EQ(large.state, "要確認") << large.details;
  EXPECT_TRUE(contains(large.details, "広い方の幅員です")) << large.details;
  EXPECT_FALSE(contains(large.details, "耐火・準耐火建築物でなく")) << large.details;
}

TEST_F(Ordinance2, CliffByEachPrefecturesMeasure) {
  site(4, 8);
  const auto cliff = [&](const char* side, double height, double distance) {
    ok("set_site_ordinance", {{"cliff", {{"is", "yes"}, {"height_mm", height}, {"distance_mm", distance}, {"side", side}}}});
  };
  cliff("above", 3000, 5000);
  EXPECT_EQ(row("12", sbr::doc::kCliffItem).state, "対象外");  // 千葉県 above: 1.5 x 3 m = 4.5 m
  EXPECT_EQ(row("16", sbr::doc::kCliffItem).state, "要確認");  // 富山県: 2 x 3 m
  EXPECT_EQ(row("17", sbr::doc::kCliffItem).state, "対象外");  // 石川県: over 3 m only
  EXPECT_EQ(row("37", sbr::doc::kCliffItem).state, "要確認");  // 香川県: 3 m 以上
  EXPECT_EQ(row("38", sbr::doc::kCliffItem).state, "対象外");  // 愛媛県 above: over 3 m
  cliff("below", 4000, 7000);
  EXPECT_EQ(row("12", sbr::doc::kCliffItem).state, "要確認");  // 千葉県 below: 2 x 4 m
  EXPECT_EQ(row("33", sbr::doc::kCliffItem).state, "対象外");  // 岡山県 below: 5 m 以上
  EXPECT_EQ(row("47", sbr::doc::kCliffItem).state, "対象外");  // 沖縄県: 1.5 x 4 m
  // Measured another way: the words, nothing judged, whatever the distance.
  cliff("below", 4000, 90000);
  for (const char* p : {"02", "21", "28"}) {
    const auto c = row(p, sbr::doc::kCliffItem);
    EXPECT_EQ(c.state, "要確認") << p;
    EXPECT_TRUE(contains(c.details, "数字では判定していません")) << c.details;
  }
  EXPECT_EQ(row("27", sbr::doc::kCliffItem).state, "対象外");  // 大阪府: no such rule
}

TEST_F(Ordinance2, CornerCutByLegAndRoadWidths) {
  const auto needs = [&](const char* p) {
    const auto corners = sbr::doc::siteCorners(modeler.document(), *sbr::doc::regionById(std::string("jp-") + p));
    return corners.size() == 1 && corners[0].needsCut;
  };
  site(4, 8);
  EXPECT_TRUE(needs("07"));   // 福島県: one road under 6 m
  EXPECT_TRUE(needs("27"));   // 大阪府: under 6 m and under 10 m
  EXPECT_FALSE(needs("26"));  // 京都府: both under 6 m
  EXPECT_FALSE(needs("30"));
  EXPECT_FALSE(needs("12"));  // none
  EXPECT_TRUE(contains(row("26", sbr::doc::kCornerItem).details, "幅員が 6 m 以上の道路がある"));
}

TEST_F(Ordinance2, CornerCutTriangleAndTheWholeHeight) {
  site(4, 5);
  const auto leg = sbr::doc::siteCorners(modeler.document(), *sbr::doc::regionById("jp-26"));
  const auto base = sbr::doc::siteCorners(modeler.document(), *sbr::doc::regionById("jp-30"));
  ASSERT_EQ(leg.size(), 1u);
  ASSERT_EQ(base.size(), 1u);
  ASSERT_EQ(leg[0].triangle.size(), 3u);
  ASSERT_EQ(base[0].triangle.size(), 3u);
  EXPECT_NEAR(leg[0].triangle[0].Distance(leg[0].triangle[1]), 2000, 1e-6);
  EXPECT_NEAR(leg[0].triangle[1].Distance(leg[0].triangle[2]), 2000 * std::sqrt(2.0), 1e-6);
  EXPECT_NEAR(base[0].triangle[1].Distance(base[0].triangle[2]), 2000, 1e-6);
  const auto text = row("26", sbr::doc::kCornerItem);
  EXPECT_TRUE(contains(text.details, "隅角をはさむ辺 2 m の二等辺三角形")) << text.details;
  EXPECT_FALSE(contains(text.details, "地盤から 0 m")) << text.details;
  // A canopy-high slab over the corner (6 m up) is in the cut: no height limit in the rule.
  ok("create_slab", {{"outline", {{200, 200}, {3000, 200}, {3000, 3000}, {200, 3000}}}, {"top", 6000}, {"thickness", 150}});
  EXPECT_TRUE(sbr::doc::siteCorners(modeler.document(), *sbr::doc::regionById("jp-26"))[0].buildingInside);
}
