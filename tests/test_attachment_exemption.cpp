// Lane smallfix7 (docs/lanes/smallfix7.md): the documents a 新3号 building designed by a 建築士 need not attach
// (法第6条の4第1項第3号 → 令第10条第3号・第4号 → 施行規則 第1条の3 第5項第2号 表二). The class and the 建築士 are the
// person's inputs; the model's storeys and floor area are told beside them. Houses of other shapes than the examples.
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/AttachmentExemption.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitIntake.h"
#include "sbr/doc/Schedules.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct Exemption : testing::Test {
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
  // An L-shaped one-storey house: 12 m × 6 m and 5 m × 4 m (92 ㎡ within the wall lines).
  void lHouse(int storeys = 1) {
    std::vector<sbr::doc::FloorLevel> levels;
    for (int i = 0; i < storeys; ++i) levels.push_back({"", std::to_string(i + 1) + "FL", 2900.0 * i});
    ASSERT_TRUE(modeler.setLevels(levels));
    const json l = {{0, 0}, {12000, 0}, {12000, 6000}, {5000, 6000}, {5000, 10000}, {0, 10000}, {0, 0}};
    for (int i = 0; i < storeys; ++i)
      ok("create_wall", {{"points", l}, {"thickness", 120}, {"height", 2900}, {"base", 2900.0 * i}});
  }
  const sbr::doc::ExemptDocument& doc(const sbr::doc::AttachmentExemption& e, const std::string& kind) {
    const auto* d = sbr::doc::exemptDocument(e, kind);
    EXPECT_TRUE(d) << kind;
    static const sbr::doc::ExemptDocument none;
    return d ? *d : none;
  }
};
}  // namespace

TEST_F(Exemption, TheModelsSizeIsToldNotPutInThePlaceOfTheInput) {
  lHouse();
  auto e = sbr::doc::attachmentExemption(modeler.document());
  EXPECT_EQ(e.buildingClass.input, "");
  EXPECT_EQ(e.buildingClass.model, "3");
  EXPECT_EQ(e.buildingClass.storeys, 1);
  EXPECT_NEAR(e.buildingClass.floorM2, 92.0, 1.0);
  EXPECT_NE(e.buildingClass.modelBasis.find("階数 1"), std::string::npos) << e.buildingClass.modelBasis;
  EXPECT_NE(e.buildingClass.modelBasis.find("㎡（モデルの床面積）"), std::string::npos) << e.buildingClass.modelBasis;
  // No 建築士 given: 要確認, the documents still shown (if a 建築士 designs it).
  EXPECT_EQ(e.state, "要確認");
  EXPECT_FALSE(e.documents.empty());
  ASSERT_FALSE(e.reasons.empty());
  EXPECT_NE(e.reasons.front().find("建築士の設計"), std::string::npos);
  // A 建築士 given, the class not: 候補 (the model's size only).
  ASSERT_TRUE(modeler.setProjectOutline({{"architect_designed", "yes"}, {"main_use", "一戸建ての住宅"}, {"fire_zone", "none"}}));
  e = sbr::doc::attachmentExemption(modeler.document());
  EXPECT_EQ(e.state, "候補");
  EXPECT_EQ(e.rule, "令第10条第3号");
}

TEST_F(Exemption, ClassThreeByAnArchitectLeavesTheStructuralDrawings) {
  lHouse();
  ASSERT_TRUE(modeler.setProjectOutline({{"building_class", "3"}, {"architect_designed", "yes"}, {"main_use", "一戸建ての住宅"},
                                         {"fire_zone", "article22"}, {"city_planning", "non_divided"}}));
  const auto e = sbr::doc::attachmentExemption(modeler.document());
  EXPECT_EQ(e.state, "適用");
  EXPECT_EQ(e.rule, "令第10条第3号");
  for (const char* kind : {"基礎伏図", "各階床伏図", "小屋伏図", "構造詳細図", "2面以上の軸組図", "基礎・地盤説明書", "施工方法等計画書",
                           "仕様表", "地盤面算出表", "開口部の採光に有効な部分の面積を算定した際の計算書", "室内仕上げ表"})
    EXPECT_EQ(doc(e, kind).state, "添付不要") << kind;
  for (const char* kind : {"附近見取図", "配置図", "各階平面図", "容積率に関する図書（敷地面積求積図など）",
                           "有効換気量又は有効換気換算量を算定した際の計算書"})
    EXPECT_EQ(doc(e, kind).state, "添付が要る") << kind;
  // Lane lawaudit1: the energy documents are out (建築物省エネ法 第10条第2項 ただし書), the other 関係規定's are not.
  EXPECT_EQ(doc(e, "省エネ基準の図書（建築物省エネ法）").state, "添付不要");
  for (const char* kind : {"2面以上の立面図", "2面以上の断面図", "床面積求積図", "使用建築材料表", "建築基準関係規定の図書"})
    EXPECT_EQ(doc(e, kind).state, "一部添付不要") << kind;
  ASSERT_EQ(e.notShown.size(), 3u);
  EXPECT_EQ(e.notShown[2], "延焼のおそれのある部分の外壁の構造");
  EXPECT_NE(e.citation.find("325M50004000040_20261101_508M60000800085"), std::string::npos);
  // The table for the screen and the AI.
  const auto t = sbr::doc::attachmentExemptionTable(e);
  EXPECT_EQ(t.headers.size(), 4u);
  EXPECT_EQ(t.rows.size(), e.documents.size());
}

TEST_F(Exemption, QuasiFireZoneOrNotAHouseIsArticleTenFour) {
  lHouse();
  ASSERT_TRUE(modeler.setProjectOutline({{"building_class", "3"}, {"architect_designed", "yes"}, {"main_use", "一戸建ての住宅"},
                                         {"fire_zone", "quasi_fire"}}));
  auto e = sbr::doc::attachmentExemption(modeler.document());
  EXPECT_EQ(e.rule, "令第10条第4号");
  EXPECT_EQ(doc(e, "室内仕上げ表").state, "添付が要る");
  EXPECT_EQ(doc(e, "耐火構造等の構造詳細図").state, "一部添付不要");
  EXPECT_EQ(doc(e, "基礎伏図").state, "添付不要");
  EXPECT_EQ(e.notShown.size(), 2u);
  ASSERT_TRUE(modeler.setProjectOutline({{"fire_zone", "none"}, {"main_use", "事務所"}}));
  EXPECT_EQ(sbr::doc::attachmentExemption(modeler.document()).rule, "令第10条第4号");
  // Not given: the narrower one, said so.
  ASSERT_TRUE(modeler.setProjectOutline({{"main_use", ""}}));
  e = sbr::doc::attachmentExemption(modeler.document());
  EXPECT_EQ(e.rule, "令第10条第4号");
  bool said = false;
  for (const auto& r : e.reasons) said |= r.find("狭い方") != std::string::npos;
  EXPECT_TRUE(said);
}

TEST_F(Exemption, NotAnArchitectOrNotClassThree) {
  lHouse();
  ASSERT_TRUE(modeler.setProjectOutline({{"building_class", "3"}, {"architect_designed", "no"}}));
  EXPECT_EQ(sbr::doc::attachmentExemption(modeler.document()).state, "適用しない");
  ASSERT_TRUE(modeler.setProjectOutline({{"building_class", "2"}, {"architect_designed", "yes"}}));
  auto e = sbr::doc::attachmentExemption(modeler.document());
  EXPECT_EQ(e.state, "適用しない");
  EXPECT_TRUE(e.documents.empty());
  // Class 3 given and the model agrees: 適用 (the narrower 第4号 without the use and the zone).
  ASSERT_TRUE(modeler.setProjectOutline({{"building_class", "3"}}));
  e = sbr::doc::attachmentExemption(modeler.document());
  EXPECT_EQ(e.state, "適用");
  EXPECT_EQ(e.rule, "令第10条第4号");
}

TEST_F(Exemption, TwoStoreysGivenAsClassThreeIsToCheck) {
  lHouse(2);
  ASSERT_TRUE(modeler.setProjectOutline({{"building_class", "3"}, {"architect_designed", "yes"}, {"main_use", "一戸建ての住宅"},
                                         {"fire_zone", "none"}}));
  const auto e = sbr::doc::attachmentExemption(modeler.document());
  EXPECT_EQ(e.buildingClass.model, "2");
  EXPECT_EQ(e.state, "要確認");
  bool said = false;
  for (const auto& r : e.reasons) said |= r.find("第3号と入力、モデルの値は階数 2") != std::string::npos;
  EXPECT_TRUE(said) << (e.reasons.empty() ? "" : e.reasons.front());
  // Nothing given: the model's class 2, the special case not offered.
  ASSERT_TRUE(modeler.setProjectOutline({{"building_class", ""}}));
  EXPECT_EQ(sbr::doc::attachmentExemption(modeler.document()).state, "適用しない");
}

TEST_F(Exemption, OverTwoHundredSquareMetresIsClassTwo) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}}));
  ok("create_wall", {{"points", {{0, 0}, {16000, 0}, {16000, 13000}, {0, 13000}, {0, 0}}}, {"thickness", 120}, {"height", 2900}});
  const auto e = sbr::doc::attachmentExemption(modeler.document());
  EXPECT_EQ(e.buildingClass.model, "2");
  EXPECT_GT(e.buildingClass.floorM2, 200.0);
}

TEST_F(Exemption, IntakeRowsAndTheAiSayIt) {
  lHouse();
  ok("set_project_outline", {{"items", {{"address", "横浜市架空区1-2-3"}, {"building_class", "3"}, {"architect_designed", "yes"},
                                        {"main_use", "一戸建ての住宅"}, {"fire_zone", "none"}}}});
  EXPECT_FALSE(call("set_project_outline", {{"items", {{"building_class", "4"}}}}).value("ok", true));
  const auto review = sbr::doc::intakeReview(modeler.document(), nullptr, "", false);
  EXPECT_EQ(review.exemption.state, "適用");
  bool foundation = false, site = false;
  for (const auto& r : review.rows) {
    if (r.kind == "基礎伏図") {
      foundation = true;
      EXPECT_EQ(r.note.rfind("【新3号・建築士の設計】添付不要", 0), 0u) << r.note;
    }
    if (r.kind == "配置図") {
      site = true;
      EXPECT_EQ(r.note.find("新3号"), std::string::npos) << r.note;
    }
  }
  EXPECT_TRUE(foundation);
  EXPECT_TRUE(site);
  const json out = ok("permit_intake_review");
  const json& e = out["attachment_exemption"];
  EXPECT_EQ(e["state"], "適用");
  EXPECT_EQ(e["building_class_from_model"], "3");
  EXPECT_EQ(e["rule"], "令第10条第3号");
  bool sheeted = false;
  for (const auto& d : e["documents"])
    if (d["kind"] == "各階平面図") sheeted = !d["sheets"].empty();
  EXPECT_TRUE(sheeted) << e.dump();  // the drawing set's plan named
}

TEST_F(Exemption, TheListNotesTheSheetsNotToAttach) {
  lHouse();
  EXPECT_EQ(sbr::doc::attachmentExemptionListNote(modeler.document(), {"A-05"}, {"基礎伏図"}), "");  // not given: no note
  ASSERT_TRUE(modeler.setProjectOutline({{"building_class", "3"}, {"architect_designed", "yes"}, {"main_use", "一戸建ての住宅"},
                                         {"fire_zone", "none"}}));
  const auto note = sbr::doc::attachmentExemptionListNote(modeler.document(), {"A-03", "A-05", "A-06", "A-07"},
                                                          {"1FL 平面図", "基礎伏図", "立面図・断面図", "小屋伏図"});
  EXPECT_NE(note.find("添付を要しない図面：A-05・A-07。"), std::string::npos) << note;
  EXPECT_NE(note.find("令第10条第3号"), std::string::npos);
  // The drawing set's list carries it.
  sbr::doc::DrawingSetSpec spec;
  const auto set = sbr::doc::drawingSet(modeler.document(), spec);
  ASSERT_TRUE(set) << set.error();
  ASSERT_GE(set->sheets.size(), 2u);
  bool listed = false;
  for (const auto& item : set->sheets[1].items) listed |= item.text.find("新3号（法第6条第1項第3号）") != std::string::npos;
  EXPECT_TRUE(listed);
}
