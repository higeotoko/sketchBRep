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
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/doc/SheetNotes.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
const char* kPrefectures[] = {"01", "02", "04", "06", "07", "11", "12", "14", "16", "17", "18", "20", "21", "22", "24", "25",
                              "26", "27", "28", "30", "32", "33", "35", "37", "38", "39", "41", "42", "43", "44", "45", "46", "47"};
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
      const std::string checked = source.value("checked_on", "");
      EXPECT_TRUE(checked == "2026-12-24" || checked == "2026-12-31") << key << " " << checked;  // lawaudit2 read some again
      EXPECT_FALSE(source.value("citation", "").empty()) << key;
    }
    EXPECT_FALSE(r->raw.count("snow"));  // another lane's
    // Nothing given yet: each row asks, or says it does not apply; none claims to pass.
    for (const auto& c : sbr::doc::buildingOrdinanceChecks(modeler.document(), *r))
      EXPECT_TRUE(c.state == "未入力" || c.state == "対象外" || c.state == "要確認") << c.item << " " << c.state;
  }
}

// 佐賀県: lane lawaudit3 read the ordinance itself (docs/406 その 41): no 路地状・隅切り rule in it, and its 日影 (第27条の2).
TEST_F(Ordinance2, SagaIsReadFromTheOrdinanceItself) {
  site(4, 4);
  ok("set_site_ordinance", {{"cliff", {{"is", "yes"}, {"height_mm", 4000}, {"distance_mm", 5000}, {"side", "above"}}}});
  EXPECT_EQ(row("41", sbr::doc::kCliffItem).state, "要確認");
  EXPECT_EQ(row("41", sbr::doc::kFlagLotItem).state, "対象外");
  EXPECT_EQ(row("41", sbr::doc::kCornerItem).state, "対象外");
  const auto& shadow = sbr::doc::regionById("jp-41")->shadow;
  ASSERT_TRUE(shadow.known());
  ASSERT_EQ(shadow.rows.size(), 3u);
  for (const auto& s : shadow.rows) EXPECT_EQ(s.item, 2);  // (二) in every row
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

// docs/lanes/ordinance2.md §7: a town without a file is read with its prefecture's ordinance, with the caution, and
// never says 参考値内, nor 対象外 on the prefecture's word alone.
TEST_F(Ordinance2, ATownWithoutAFileTakesThePrefecturesOrdinanceWithTheCaution) {
  site(4, 4);
  ok("set_project_outline", {{"items", {{"address", "富山県高岡市架空町1-2"}, {"main_use", "一戸建ての住宅"}}}});
  const auto& d = modeler.document();
  const auto find = [&](const std::string& item) {
    for (const auto& c : sbr::doc::permitSiteChecks(d))
      if (c.item == item) return c;
    ADD_FAILURE() << "no row " << item;
    return sbr::doc::PermitCheck{};
  };
  const std::string caution = "高岡市の条例・細則は未確認";
  EXPECT_EQ(sbr::doc::regionOf(d), nullptr);  // the fee, the forms, the snow ... stay without a region
  auto region = find("地域のデータ");
  EXPECT_EQ(region.state, sbr::doc::kPrefectureOnlyState);
  EXPECT_TRUE(region.attention);
  EXPECT_TRUE(contains(region.details, caution) && contains(region.details, "富山県建築基準法施行条例") && contains(region.details, "角地の建蔽率")) << region.details;
  // Not given: asked for, with the caution.
  auto cliff = find(sbr::doc::kCliffItem);
  EXPECT_EQ(cliff.state, "未入力");
  EXPECT_TRUE(contains(cliff.details, caution)) << cliff.details;
  // No cliff on the site: out of any ordinance.
  ok("set_site_ordinance", {{"cliff", {{"is", "no"}}}, {"flag_lot", {{"is", "yes"}, {"length_mm", 15000}, {"width_mm", 2000}}}});
  EXPECT_EQ(find(sbr::doc::kCliffItem).state, "対象外");
  // The prefecture has no flag lot rule: the town may.
  EXPECT_EQ(find(sbr::doc::kFlagLotItem).state, "未確認");
  // Far from the cliff by the prefecture's rule, or a wall built: still to be checked.
  ok("set_site_ordinance", {{"cliff", {{"is", "yes"}, {"height_mm", 3000}, {"distance_mm", 50000}, {"side", "above"}}}});
  cliff = find(sbr::doc::kCliffItem);
  EXPECT_EQ(cliff.state, "要確認");
  EXPECT_TRUE(cliff.attention && contains(cliff.details, "対象外とは言いません") && contains(cliff.details, caution)) << cliff.details;
  ok("set_site_ordinance", {{"cliff", {{"distance_mm", 1000}, {"measure", "retaining_wall"}}}});
  cliff = find(sbr::doc::kCliffItem);
  EXPECT_EQ(cliff.state, "要確認");
  EXPECT_TRUE(contains(cliff.details, "参考値内とは言いません")) << cliff.details;
  // The AI and the papers say it too.
  const json r = ok("site_region");
  EXPECT_TRUE(r["region"].is_null());
  EXPECT_EQ(r["prefecture"]["id"], "jp-16");
  EXPECT_EQ(r["prefecture"]["municipality"], "高岡市");
  EXPECT_EQ(r["prefecture"]["items"].size(), 3u);
  EXPECT_TRUE(contains(r["prefecture"]["caution"].get<std::string>(), caution));
  EXPECT_TRUE(contains(ok("site_ordinance")["prefecture"]["caution"].get<std::string>(), caution));
  // The person's 「使わない」 stands.
  ok("set_project_outline", {{"items", {{"region", "none"}}}});
  EXPECT_EQ(sbr::doc::ordinanceRegionOf(d), nullptr);
}

TEST_F(Ordinance2, WhichSitesTakeThePrefecture) {
  site(4, 4);
  const auto of = [&](const char* address) {
    ok("set_project_outline", {{"items", {{"address", address}}}});
    const auto p = sbr::doc::prefectureOrdinanceOf(modeler.document());
    return p.region ? p.region->id : std::string();
  };
  EXPECT_EQ(of("高岡市架空町1-2"), "jp-16");          // the prefecture from the town's name
  EXPECT_EQ(of("富山県架空市架空町1-2"), "jp-16");    // a town not in the table
  EXPECT_EQ(of("東京都府中市架空町1-2"), "jp-13");
  EXPECT_EQ(of("府中市架空町1-2"), "");               // 東京都 or 広島県: not guessed
  EXPECT_EQ(of("愛知県豊田市架空町1-2"), "");         // the prefecture has no file
  EXPECT_EQ(of("架空県架空市1-2"), "");
  EXPECT_EQ(of("神奈川県横浜市西区架空町1-2"), "");   // its own file
  EXPECT_EQ(of("さいたま市浦和区架空町1-2"), "");     // its own file says 未確認
  EXPECT_EQ(of(""), "");
  // 広島県's file has a fee, a snow depth ...: only the ordinance's keys come.
  EXPECT_EQ(of("広島県呉市架空町1-2"), "jp-34");
  const sbr::doc::Region* r = sbr::doc::ordinanceRegionOf(modeler.document());
  ASSERT_TRUE(r);
  EXPECT_TRUE(r->confirmationFees.empty());
  for (const auto& [key, value] : r->raw)
    EXPECT_TRUE(key == "building_ordinance" || key == "shadow_regulation" || key == "corner_coverage") << key;
}

TEST_F(Ordinance2, ThePrefecturesShadowTableIsNotTheLastWord) {
  site(4, 4);
  ok("set_project_outline", {{"items", {{"address", "富山県高岡市架空町1-2"}}}});
  const auto wall = [&](double height) {
    ok("create_wall", {{"points", {{5000, 5000}, {9000, 5000}}}, {"base", 0}, {"height", height}, {"thickness", 150}});
    return sbr::doc::shadowRegulationCheck(modeler.document());
  };
  ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  // Lane lawsafe1: 対象外 only where the ground, the storeys and the roof are given (a wall alone has no height yet).
  EXPECT_EQ(wall(6000).result, "要確認");
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}, {{"name", "2FL"}, {"elevation", 3400}}}}});
  const std::string roof = ok("create_box", {{"origin", {6000, 6000, 0}}, {"width", 1000}, {"depth", 1000}, {"height", 6500}})["id"];
  ok("set_attribute", {{"ids", {roof}}, {"key", "kind"}, {"value", "roof"}});
  EXPECT_EQ(sbr::doc::shadowRegulationCheck(modeler.document()).result, "対象外");  // 7 m or less: whatever the ordinance
  const auto r = wall(8000);
  EXPECT_NE(r.result, "対象外") << r.summary;
  bool said = false;
  for (const auto& l : r.lines) said = said || contains(l, "高岡市の条例・細則は未確認");
  EXPECT_TRUE(said);
}

// docs/lanes/lawaudit2.md: where a prefecture's ordinance says itself that it does not apply (大津市・京都市 are named in
// it; 茨城県: the cities with a 建築主事 that the rules name), a town without a file is told so with the caution.
TEST_F(Ordinance2, WhereThePrefecturesOrdinanceItselfDoesNotApplyIsSaid) {
  site(4, 4);
  const auto caution = [&](const char* address) {
    ok("set_project_outline", {{"items", {{"address", address}}}});
    return sbr::doc::prefectureOrdinanceOf(modeler.document()).caution;
  };
  EXPECT_TRUE(contains(caution("滋賀県大津市架空町1-2"), "大津市の区域には適用しない（第36条の2第1項）")) << caution("滋賀県大津市架空町1-2");
  EXPECT_TRUE(contains(caution("京都府京都市左京区架空町1-2"), "京都市の区域には適用しない（第20条）"));
  EXPECT_TRUE(contains(caution("茨城県つくば市架空町1-2"), "第46条の7第1項"));
  EXPECT_TRUE(contains(caution("茨城県つくば市架空町1-2"), "日影の表（第46条の6）は") && contains(caution("茨城県つくば市架空町1-2"), "同条第2項"));
  EXPECT_TRUE(contains(caution("埼玉県川越市架空町1-2"), "第2条第2項"));
  EXPECT_TRUE(contains(caution("大阪府堺市架空町1-2"), "第80条"));
  for (const char* address : {"北海道函館市架空町1-2", "岐阜県岐阜市架空町1-2", "三重県津市架空町1-2"})
    EXPECT_TRUE(contains(caution(address), "適用しない（第")) << caution(address);
  for (const char* town : {"熊本市", "八代市", "天草市"})
    EXPECT_TRUE(contains(caution((std::string("熊本県") + town + "架空町1-2").c_str()), "熊本市・八代市・天草市の区域には適用しない（第1条の3・細則 第1条の2）")) << town;
  EXPECT_TRUE(contains(caution("兵庫県神戸市中央区架空町1-2"), "神戸市の区域には適用しない（第27条の12）"));
  EXPECT_TRUE(contains(caution("岡山県倉敷市架空町1-2"), "適用しない（第14条）"));
  EXPECT_TRUE(contains(caution("宮城県石巻市架空町1-2"), "適用しない（第25条第1項）"));
  EXPECT_TRUE(contains(caution("福島県郡山市架空町1-2"), "適用しない（第2条）"));
  EXPECT_TRUE(contains(caution("石川県小松市架空町1-2"), "適用しない（第2条）"));
  EXPECT_TRUE(contains(caution("神奈川県藤沢市架空町1-2"), "適用しない（第53条）"));
  EXPECT_TRUE(contains(caution("東京都府中市架空町1-2"), "適用しない（第1条の3）"));
  EXPECT_FALSE(contains(caution("富山県高岡市架空町1-2"), "適用しない（第"));  // nothing read of it: only the general words
}

// 熊本県建築基準条例 第24条の2: 田園住居地域 is in the first row with the 低層 zones (the prefecture's page had left it out).
TEST_F(Ordinance2, KumamotoShadowTableHasTheRuralResidentialZone) {
  int found = 0;
  for (const auto& s : sbr::doc::regionById("jp-43")->shadow.rows)
    for (const auto& z : s.zones)
      if (z == "rural_residential") {
        ++found;
        EXPECT_EQ(s.item, 2);
      }
  EXPECT_EQ(found, 1);
  EXPECT_TRUE(contains(sbr::doc::regionById("jp-43")->shadow.excludedNote, "天草市"));
}

// 埼玉県: the exception is what the rules name (細則 第6条の5), and the article reaches the 法56条の2の2第1項 zones too.
TEST_F(Ordinance2, SaitamaFlagLotExceptionIsTheRules) {
  const json bo = json::parse(sbr::doc::regionById("jp-11")->raw.at("building_ordinance"));
  const std::string exempt = bo.at("flag_lot").value("exempt", "");
  EXPECT_TRUE(contains(exempt, "安全上及び防火上支障がないもの")) << exempt;
  EXPECT_TRUE(contains(exempt, "細則 第6条の5")) << exempt;
  EXPECT_TRUE(contains(exempt, "第56条の2の2第1項")) << exempt;
}

// 東京都日影条例 別表第三 31・34・37 の項: every 丁目 by its name (21・18・14 of them), not a count.
TEST_F(Ordinance2, SetagayaShadowExceptionsNameEveryChome) {
  const json rows = json::parse(sbr::doc::regionById("jp-13112")->raw.at("shadow_regulation_exceptions")).at("exceptions");
  const auto area = [&](const std::string& article) {
    for (const json& r : rows)
      if (r.value("article", "") == article) return r.value("area", "");
    return std::string();
  };
  const auto count = [](const std::string& s) {
    int n = 0;
    const std::string part = "丁目";
    for (auto at = s.find(part); at != std::string::npos; at = s.find(part, at + part.size())) ++n;
    return n;
  };
  EXPECT_EQ(count(area("別表第三 31の項")), 21) << area("別表第三 31の項");
  EXPECT_EQ(count(area("別表第三 34の項")), 18) << area("別表第三 34の項");
  EXPECT_EQ(count(area("別表第三 37の項")), 14) << area("別表第三 37の項");
  EXPECT_TRUE(contains(area("別表第三 34の項"), "砧六丁目") && contains(area("別表第三 37の項"), "若林一丁目"));
  for (const json& r : rows) EXPECT_FALSE(contains(r.value("area", ""), "ほか計")) << r.dump();
}
