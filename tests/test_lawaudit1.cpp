// Lane lawaudit1 (docs/lanes/lawaudit1.md): the values and conditions corrected when the whole of src/core and assets was
// set against the notices' and laws' own text (e-Gov 法令検索・国交省 告示データベース, read 2026-12-24).
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/AttachmentExemption.h"
#include "sbr/doc/EnergyDocuments.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RegionValues.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/Zoning.h"

using json = nlohmann::json;
using namespace sbr;

namespace {
struct LawAudit : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2000);
    return r.value("result", json::object());
  }
  static doc::PermitCheck row(const std::vector<doc::PermitCheck>& rows, const std::string& item) {
    for (const auto& r : rows)
      if (r.item == item) return r;
    return {};
  }
  void site() {
    const std::string s = ok("create_polygon", {{"points", {{-2000, -4000, 0}, {14000, -4000, 0}, {14000, 12000, 0}, {-2000, 12000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", s}, {"source", "架空の測量図"}});
  }
};
constexpr const char* kEvacuation = "避難施設の規定（令第5章第2節）";

// One wall of the calculation, its reasons in one string.
json wallOf(const json& wall) {
  doc::Modeler m;
  const json in{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                {"input_basis", "計算テストの仮想入力（実建物ではない）"},
                {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 50}, {"weight_kn", 100}, {"wind_x_m2", 12},
                             {"wind_y_m2", 12}, {"walls_complete", true}, {"plan", {{"x", {0, 10000}}, {"y", {0, 5000}}}}}}},
                {"walls", {wall}}};
  const auto r = construction::checkWallQuantity(m.document(), json{{"inputs", in}}.dump());
  if (!r) return json{{"error", r.error()}};
  return json::parse(*r).at("walls").at(0);
}
json bearing(const std::string& spec, const std::string& spec2) {
  return {{"id", "w"}, {"floor", "1"}, {"direction", "X"}, {"spec", spec}, {"spec2", spec2}, {"start", {0, 0}},
          {"end", {1820, 0}}, {"height_mm", 2700}, {"verified", true}};
}
json semi(const std::string& item, double ratio) {
  return {{"id", "s"}, {"floor", "1"}, {"direction", "Y"}, {"spec", "準耐力壁（構造用合板）"}, {"start", {0, 0}},
          {"end", {0, 2100}}, {"verified", true},
          {"semi", {{"layers", {{{"material", "board"}, {"base_ratio", ratio}, {"base_source", "試験の入力"}, {"faces", 1},
                                 {"heights_mm", {2100}}, {"table2_item", item}}}},
                    {"clear_height_mm", 2600}, {"ends_continue", false}}}};
}
}  // namespace

// 告示1100号 第一第十三号・別表第十一: the 土塗壁 of 第一第七号 has no pair with a 筋かい; the one of 別表第一(一) (0.5) has.
TEST_F(LawAudit, TheMudWallOfItemSevenIsNotCountedWithABrace) {
  const json seven = wallOf(bearing("mud_wall_both_70", "brace_45x90"));
  EXPECT_NE(seven.value("status", std::string()), "evaluated") << seven.dump();
  EXPECT_NE(seven.dump().find("第一第七号"), std::string::npos) << seven.dump();
  const json reversed = wallOf(bearing("brace_45x90", "mud_wall_both_70"));
  EXPECT_NE(reversed.value("status", std::string()), "evaluated") << reversed.dump();
  const json half = wallOf(bearing("mud_wall", "brace_45x90"));
  EXPECT_EQ(half.value("status", std::string()), "evaluated") << half.dump();
  EXPECT_NEAR(half.value("ratio", 0.0), 2.5, 1e-9) << half.dump();
}

// 告示1100号 別表第十(一): the (は) value of 別表第二 (四)・(五) is 2.5, of (十二) 0.9.
TEST_F(LawAudit, ASemiBearingBoardTakesItsItemsOwnValue) {
  EXPECT_EQ(wallOf(semi("4", 2.5)).value("status", std::string()), "evaluated");
  EXPECT_EQ(wallOf(semi("5", 2.5)).value("status", std::string()), "evaluated");
  EXPECT_EQ(wallOf(semi("12", 0.9)).value("status", std::string()), "evaluated");
  for (const auto& w : {semi("4", 3.7), semi("5", 4.3), semi("12", 2.5)}) {
    const json r = wallOf(w);
    EXPECT_NE(r.value("status", std::string()), "evaluated") << r.dump();
  }
}

// 令第136条の2: 防火地域 counts the 階数 (地階も), 準防火地域 the 地階を除く階数; the roof's level is no storey.
TEST_F(LawAudit, TheFireDistrictCountsTheStoreysItsClauseNames) {
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
  const auto clause = [&](const char* zone, std::vector<doc::FloorLevel> levels) {
    EXPECT_TRUE(m.setLevels(levels));
    EXPECT_TRUE(m.setProjectOutline({{"fire_zone", zone}, {"structure", "木造"}, {"main_use", "一戸建ての住宅"}}));
    return doc::fireDistrictClause(m.document());
  };
  const std::vector<doc::FloorLevel> basement{{"", "B1FL", -3000}, {"", "1FL", 0}, {"", "2FL", 3000}};
  auto c = clause("quasi_fire", basement);  // 地階を除く階数 2, 500 m² or less: 第三号 (it was 3 storeys: 第二号)
  EXPECT_EQ(c.clause, 3) << c.scale;
  EXPECT_NE(c.scale.find("地上 2 階・地下 1 階"), std::string::npos) << c.scale;
  EXPECT_EQ(clause("fire", basement).clause, 1);  // 階数 3
  EXPECT_EQ(clause("quasi_fire", {{"", "1FL", 0}, {"", "2FL", 3000}, {"", "RFL", 6000}}).clause, 3);
  EXPECT_EQ(clause("fire", {{"", "1FL", 0}, {"", "2FL", 3000}, {"", "RFL", 6000}}).clause, 2);
  EXPECT_EQ(clause("quasi_fire", {{"", "1FL", 0}, {"", "2FL", 3000}, {"", "3FL", 6000}}).clause, 2);
}

// 令第117条: 階数 3 以上. A frame's own levels and the roof's are not more storeys.
TEST_F(LawAudit, TheEvacuationSectionCountsEachStoreyOnce) {
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
  ASSERT_TRUE(m.setProjectOutline({{"main_use", "一戸建ての住宅"}}));
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}, {"", "木造架構 1 1FL", 0}, {"", "木造架構 1 2FL", 3000}, {"", "RFL", 6000}}));
  auto r = row(doc::permitRoomLawChecks(m.document()), kEvacuation);
  // Two storeys give no reason of 令第117条; with no 居室 yet the row waits (lane codereview3), it is not 対象外.
  EXPECT_EQ(r.state, "未評価") << r.details;
  EXPECT_EQ(r.details.find("階数"), std::string::npos) << r.details;
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}, {"", "3FL", 6000}}));
  r = row(doc::permitRoomLawChecks(m.document()), kEvacuation);
  EXPECT_EQ(r.state, "要確認") << r.details;
  EXPECT_NE(r.details.find("階数 3"), std::string::npos) << r.details;
}

// 法第52条第2項: 幅員 × 4/10 has no rounding: 5.47 m → 218.8 %, not 219 %.
// The storeys every article asks for (buildingStoreys): one per storey, a frame's own levels the same ones, no RFL.
TEST_F(LawAudit, TheStoreysAreCountedOnceForEveryArticle) {
  const auto names = [&](std::vector<doc::FloorLevel> levels) {
    EXPECT_TRUE(m.setLevels(std::move(levels)));
    std::string out;
    for (const auto& l : doc::buildingStoreys(m.document())) out += (out.empty() ? "" : ",") + l.name;
    return out;
  };
  const auto level = [](const std::string& name, double z) {
    doc::FloorLevel l;
    l.id = name;
    l.name = name;
    l.elevation = z;
    return l;
  };
  EXPECT_EQ(names({level("GL", -500), level("1FL", 0), level("2FL", 2900), level("木造架構 1 1FL", 20), level("木造架構 1 2FL", 2920),
                   level("RFL", 5800)}),
            "1FL,2FL");
  EXPECT_EQ(names({level("B1FL", -2800), level("1FL", 0)}), "B1FL,1FL");
  EXPECT_EQ(names({level("床FL", 0)}), "床FL");
  EXPECT_EQ(names({level("GL", 0)}), "");
}

// 令第117条, the other side of TheEvacuationSectionCountsEachStoreyOnce: with a 居室 whose windows are enough the row is 対象外, on two
// storeys (the frame's own levels are not more); the same room without its window is not.
TEST_F(LawAudit, TheEvacuationSectionIsNotAskedOfALitHouseOfTwoStoreys) {
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
  ASSERT_TRUE(m.setProjectOutline({{"main_use", "一戸建ての住宅"}}));
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}, {"", "木造架構 1 1FL", 0}, {"", "木造架構 1 2FL", 3000}, {"", "RFL", 6000}}));
  const std::string living = ok("create_room", {{"at", {3000, 2500}}, {"base", 0}, {"name", "居間"}})["id"];
  ok("set_room_daylight", {{"id", living}, {"kind", "dwelling"}});
  auto r = row(doc::permitRoomLawChecks(m.document()), kEvacuation);
  EXPECT_EQ(r.state, "要確認") << r.details;
  ok("place_openings", {{"at", {3000, 0, 2000}}, {"width", 2600}, {"height", 1800}});
  site();
  r = row(doc::permitRoomLawChecks(m.document()), kEvacuation);
  EXPECT_EQ(r.state, "対象外") << r.details;
  EXPECT_NE(r.details.find("階数 2"), std::string::npos) << r.details;
}

TEST_F(LawAudit, TheRoadsRatioIsNotRoundedUp) {
  EXPECT_EQ(doc::ratioLimitText(218.8), "218.8");
  EXPECT_EQ(doc::ratioLimitText(160), "160");
  EXPECT_EQ(doc::ratioLimitText(200.25), "200.25");
  site();
  ok("set_site_road", {{"start", {-2000, -4000, 0}}, {"end", {14000, -4000, 0}}, {"width_m", 5.47}, {"kind", "法42条1項1号道路"}, {"source", "架空の道路台帳"}});
  ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  const auto r = doc::roadFloorAreaRatio(m.document());
  EXPECT_NEAR(r.percent, 218.8, 1e-9);
  EXPECT_NE(r.note.find("218.8 %"), std::string::npos) << r.note;
}

// 別表第四(に): the hours in 「道の区域」 are the ones in brackets.
TEST_F(LawAudit, HokkaidoHasItsOwnShadowHours) {
  EXPECT_NE(doc::shadowHoursText("low_1", 1).find("3 時間"), std::string::npos);
  const std::string one = doc::shadowHoursText("low_1", 1, true), two = doc::shadowHoursText("low_1", 2, true),
                    three = doc::shadowHoursText("low_1", 3, true);
  EXPECT_NE(one.find("2 時間"), std::string::npos) << one;
  EXPECT_NE(one.find("1.5 時間"), std::string::npos) << one;
  EXPECT_EQ(one.find("3 時間"), std::string::npos) << one;
  EXPECT_NE(two.find("3 時間"), std::string::npos) << two;
  EXPECT_NE(three.find("2.5 時間"), std::string::npos) << three;
}

// 告示266号 2: 適 only when every machine of the kind meets it.
TEST_F(LawAudit, EveryMachineOfAKindMustMeetTheSpecification) {
  site();
  ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "架空の案内"}});
  const auto verdict = [&](json items, const std::string& part) {
    ok("set_equipment", {{"items", items}});
    for (const auto& r : doc::energySpecChecklist(m.document()).rows)
      if (r[1].find(part) != std::string::npos) return r[4];
    return std::string("(none)");
  };
  const json led{{"kind", "lighting"}, {"name", "LED ダウンライト"}}, bulb{{"kind", "lighting"}, {"name", "白熱灯"}};
  EXPECT_EQ(verdict({led}, "照明設備"), "適");
  EXPECT_NE(verdict({led, bulb}, "照明設備"), "適");
  const json pump{{"kind", "hot_water"}, {"name", "エコキュート"}}, gas{{"kind", "hot_water"}, {"name", "ガス給湯機"}, {"value", "モード熱効率 70%"}};
  EXPECT_EQ(verdict({pump}, "給湯設備"), "適");
  EXPECT_NE(verdict({pump, gas}, "給湯設備"), "適");
  const json good{{"kind", "ventilation"}, {"name", "換気扇"}, {"value", "比消費電力 0.3"}}, poor{{"kind", "ventilation"}, {"name", "換気扇"}, {"value", "比消費電力 0.4"}};
  EXPECT_EQ(verdict({good}, "換気設備"), "適");
  EXPECT_NE(verdict({good, poor}, "換気設備"), "適");
}

// 建築物省エネ法 第10条第2項 ただし書・第11条第1項, 規則第1条の3 表二（八十五の二）: a 新3号 house by a 建築士.
TEST_F(LawAudit, TheSmallHouseByAnArchitectHasNoEnergyReview) {
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}}));
  ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 120}, {"height", 2900}});
  site();
  ok("set_energy_route", {{"route", "performance"}, {"region", 6}, {"source", "架空の案内"}});
  constexpr const char* item = "省エネ適判の図書（規則第3条）";
  EXPECT_TRUE(doc::energyDocumentReview(m.document(), nullptr).required);
  EXPECT_NE(row(doc::energyDocumentChecks(m.document()), item).state, "対象外");
  ASSERT_TRUE(m.setProjectOutline({{"building_class", "3"}, {"architect_designed", "yes"}, {"main_use", "一戸建ての住宅"},
                                   {"fire_zone", "none"}, {"city_planning", "non_divided"}}));
  const auto review = doc::energyDocumentReview(m.document(), nullptr);
  EXPECT_FALSE(review.required);
  EXPECT_TRUE(review.smallExempt);
  const auto check = row(doc::energyDocumentChecks(m.document()), item);
  EXPECT_EQ(check.state, "対象外");
  EXPECT_NE(check.details.find("適合させる義務は残ります"), std::string::npos) << check.details;
  // 規則第3条 表（い）: 各部詳細図's 縮尺 is one of its 事項.
  EXPECT_TRUE(std::any_of(review.rows.begin(), review.rows.end(),
                          [](const auto& r) { return r.document == "各部詳細図" && r.matter == "縮尺"; }));
  // The documents of the 確認申請: the energy ones not attached, the other 関係規定's needed.
  const auto e = doc::attachmentExemption(m.document());
  const auto* energy = doc::exemptDocument(e, "省エネ基準の図書（建築物省エネ法）");
  ASSERT_TRUE(energy);
  EXPECT_EQ(energy->state, "添付不要");
  EXPECT_EQ(doc::exemptDocument(e, "建築基準関係規定の図書")->state, "一部添付不要");
}

// 告示1347号 第1第4項二号 ただし書: with 基礎ぐい the table of the 底盤の幅 does not apply.
TEST_F(LawAudit, AStripFoundationOnPilesHasNoFootingWidth) {
  const std::string frame = ok("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}}}, {"preview", false},
                                                  {"expected_revision", m.history().revision()}})["frame"];
  const auto width = [&](json inputs) {
    inputs["frame"] = frame;
    ok("generate_foundation", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    doc::FoundationGround g;
    g.surveyMethod = "スクリューウエイト貫入試験";
    g.allowableKNm2 = 30;
    g.source = "架空の地盤調査報告書";
    EXPECT_TRUE(m.setFoundationGround(g));
    std::string out;
    for (const auto& r : doc::foundationGroundStudy(m.document()).rows)
      if (r.item == "底盤の幅") out = r.result;
    return out;
  };
  const std::string plain = width(json::object());
  EXPECT_NE(plain, "");
  EXPECT_NE(plain, "対象外");
  ok("undo");
  ok("undo");
  const json spec{{"kind", "steel_pipe"}, {"method", "試験の工法"}, {"install", "rotary"}, {"approval", "certified"},
                  {"pipe_d", 114.3}, {"pipe_t", 4.5}, {"wing_d", 300}, {"wing_t", 9}, {"length", 4000}, {"count_spec", 2},
                  {"source", "テストの杭の図"}};
  EXPECT_EQ(width({{"piles", {{"spec", spec}, {"at", {{0, 0}, {3640, 0}}}}}}), "対象外");
}

// 告示1793号 第1 (Z): 宮崎県 and the rest of 大分県 are in （二）, not （三）; 八雲町 was in 山越郡 (Z （二）, V0 36 of 告示1454号).
TEST(LawAuditRegion, TheValuesOfTheTownsAsTheNoticesListThem) {
  const auto value = [](const char* code, const char* key) -> const doc::MunicipalValue& {
    const doc::Municipality* town = doc::municipalityByCode(code);
    static const doc::MunicipalValue none;
    if (!town || !town->values.count(key)) {
      ADD_FAILURE() << code << " " << key;
      return none;
    }
    return town->values.at(key);
  };
  const auto is = [&](const char* code, const char* key, double want) {
    const auto& v = value(code, key);
    ASSERT_TRUE(v.value) << code << " " << key;
    EXPECT_NEAR(*v.value, want, 1e-9) << code << " " << key;
  };
  int miyazaki = 0;
  for (const auto& town : doc::municipalities())
    if (town.prefecture == "宮崎県") {
      ++miyazaki;
      is(town.code.c_str(), "seismic_z", 0.9);
    }
  EXPECT_EQ(miyazaki, 26);
  is("44201", "seismic_z", 0.9);  // 大分市
  is("44203", "seismic_z", 0.8);  // 中津市: （三）
  is("01346", "seismic_z", 0.9);  // 八雲町
  is("01346", "wind_v0", 36);
  is("01347", "wind_v0", 36);  // 長万部町: 山越郡
  const auto& hita = value("44204", "seismic_z");  // 日田市 of 1980 is in （三）; the towns of 日田郡 joined later are not
  ASSERT_EQ(hita.parts.size(), 6u);
  for (const auto& [name, z] : hita.parts) EXPECT_NEAR(z, name == "日田市" ? 0.8 : 0.9, 1e-9) << name;
}
