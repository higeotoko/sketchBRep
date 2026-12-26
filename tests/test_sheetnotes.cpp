// docs/lanes/sheetnotes.md: the words the permit sheets were missing (example H against 熊本県's 作成例, docs/lanes/exampleh.md
// §7: 14-25): the 仕様表's articles, the plans' stair and fire-room lines, the finish schedule's columns, the whole house's
// ventilation, the 外部仕上表, the 仕様基準 checklist, the 見付面積算定図, the rafter ties and the inputs they need.
#include <algorithm>
#include <gtest/gtest.h>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/draw/Drawing.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct SheetNotes : testing::Test {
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
  // A two-storey box 8 x 6 m with one room on the ground floor.
  std::string house() {
    EXPECT_TRUE(modeler.setLevels({{"", "GL", -500}, {"", "1FL", 0}, {"", "2FL", 3000}}));
    EXPECT_TRUE(modeler.setProjectOutline({{"main_use", "一戸建ての住宅"}, {"structure", "木造"}}));
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 2800}});
    return ok("create_room", {{"at", {4000, 3000}}, {"name", "台所"}})["id"];
  }
  static bool has(const std::vector<std::string>& lines, const std::string& words) {
    return std::any_of(lines.begin(), lines.end(), [&](const std::string& l) { return l.find(words) != std::string::npos; });
  }
  static const std::vector<std::string>* row(const sbr::draw::Table& t, const std::string& first, std::size_t column = 0) {
    for (const auto& r : t.rows)
      if (r.size() > column && r[column].find(first) != std::string::npos) return &r;
    return nullptr;
  }
};
}  // namespace

TEST_F(SheetNotes, StructuralSpecsTakeTheNewLinesAndAirtightPacking) {
  ok("set_structural_specs", {{"underfloor_vent", "airtight"}, {"rafter_tie", "ひねり金物 ST-15"}, {"water_heater", "アンカー固定"},
                              {"supply_pipe", "架橋ポリエチレン管"}, {"drain_pipe", "硬質塩化ビニル管 1/100"}, {"source", "確認用"}});
  const auto s = sbr::doc::structuralSpecsOf(modeler.document());
  EXPECT_EQ(s.underfloorVent, "airtight");
  EXPECT_EQ(s.rafterTie, "ひねり金物 ST-15");
  EXPECT_EQ(s.waterHeater, "アンカー固定");
  EXPECT_EQ(s.supplyPipe, "架橋ポリエチレン管");
  EXPECT_EQ(s.drainPipe, "硬質塩化ビニル管 1/100");
  EXPECT_NE(sbr::doc::underfloorVentText(s).find("気密パッキン"), std::string::npos);
  EXPECT_FALSE(call("set_structural_specs", {{"underfloor_vent", "holes"}, {"source", "確認用"}}).value("ok", true));
}

TEST_F(SheetNotes, SpecificationRowsForTheArticles) {
  house();
  sbr::doc::StructuralSpecs specs;
  specs.waterHeater = "貯湯タンクを基礎にアンカーボルトで固定";
  specs.supplyPipe = "架橋ポリエチレン管";
  specs.source = "確認用";
  ASSERT_TRUE(modeler.setStructuralSpecs(specs));
  ASSERT_TRUE(modeler.setEquipment({{"hot_water", "電気ヒートポンプ給湯機", "XX-123", "", "確認用", 1, "", ""}}));
  const auto rows = sbr::doc::specificationLawRows(modeler.document());
  const auto find = [&](const std::string& part) -> const std::vector<std::string>* {
    for (const auto& r : rows)
      if (r[0].find(part) != std::string::npos) return &r;
    return nullptr;
  };
  // 令22条: the floor 500 above GL (1FL 0, GL -500).
  const auto* floor = find("令第22条");
  ASSERT_NE(floor, nullptr);
  EXPECT_NE((*floor)[2].find("500 mm"), std::string::npos) << (*floor)[2];
  // 令129条の2の3: the heater and how it is held.
  const auto* heater = find("令第129条の2の3");
  ASSERT_NE(heater, nullptr);
  EXPECT_NE((*heater)[2].find("電気ヒートポンプ給湯機（XX-123）"), std::string::npos);
  EXPECT_NE((*heater)[2].find("アンカーボルト"), std::string::npos);
  EXPECT_EQ((*heater)[3], "入力済み");
  // 令129条の2の4: the supply pipes given, the drain not.
  int pipes = 0;
  for (const auto& r : rows)
    if (r[0].find("令第129条の2の4") != std::string::npos) ++pipes;
  EXPECT_EQ(pipes, 2);
  // The 仕様表（建築基準法関係）has them.
  const auto table = sbr::doc::specificationLawTable(modeler.document());
  EXPECT_NE(row(table, "令第129条の2の3"), nullptr);
}

TEST_F(SheetNotes, PlanNotesForStairsAndTheRoomWithFire) {
  const std::string kitchen = house();
  ok("create_stair", {{"path", {{7000, 500}, {7000, 4000}}}, {"rise", 3000}, {"width", 800}});
  ASSERT_TRUE(modeler.placeDevice("cooking_appliance", gp_Pnt(3000, 2500, 850), std::nullopt, "ガスこんろ"));
  ASSERT_TRUE(modeler.placeDevice("range_hood", gp_Pnt(3000, 2500, 2000), gp_Dir(-1, 0, 0), "レンジフード"));
  for (const auto& d : sbr::doc::Modeler::devicesIn(modeler.document())) {
    sbr::doc::Modeler::DeviceVentilation v;
    if (d.kind == "cooking_appliance") v.fuel = "city_gas", v.heat = 8.6;
    if (d.kind == "range_hood") v.hood = "i", v.flowM3h = 400.0, v.flowSource = "カタログ";
    ASSERT_TRUE(modeler.setDeviceVentilation(d.id, v));
  }
  const auto notes = sbr::doc::planSheetNotes(modeler.document(), 0.0);
  EXPECT_TRUE(has(notes, "有効幅 800 mm")) << testing::PrintToString(notes);
  EXPECT_TRUE(has(notes, "蹴上"));
  EXPECT_TRUE(has(notes, "火気使用室（台所）")) << testing::PrintToString(notes);
  EXPECT_TRUE(has(notes, "30 × 7.998")) << testing::PrintToString(notes);  // V = 30 × 0.93 × 8.6
  EXPECT_TRUE(has(notes, "内装制限（令第128条の5第6項）")) << testing::PrintToString(notes);
  // Not on the upper floor.
  EXPECT_FALSE(has(sbr::doc::planSheetNotes(modeler.document(), 3000.0), "火気使用室"));
  // The finish schedule marks the room 準不燃.
  const auto finishes = sbr::doc::scheduleTable(modeler.document(), 3);
  ASSERT_FALSE(finishes.headers.empty());
  EXPECT_EQ(finishes.headers.back(), "内装制限");
  ASSERT_NE(row(finishes, "台所"), nullptr);
  EXPECT_EQ(row(finishes, "台所")->back(), "準不燃");
  (void)kitchen;
}

// Lane drawreview5 (例題K): the plan and the 仕上げ表 judge a kitchen's 内装制限 by one rule: an electric cooker uses no fire on
// both; a sealed one is out of the 換気 only, its 内装制限 on both.
TEST_F(SheetNotes, TheInteriorRestrictionIsOneOnThePlanAndTheSchedule) {
  house();
  ASSERT_TRUE(modeler.placeDevice("cooking_appliance", gp_Pnt(3000, 2500, 850), std::nullopt, "こんろ"));
  const std::string stove = sbr::doc::Modeler::devicesIn(modeler.document()).front().id;
  sbr::doc::Modeler::DeviceVentilation v;
  v.fuel = "electric";
  ASSERT_TRUE(modeler.setDeviceVentilation(stove, v));
  // Lane housefix2 (base490m): an electric cooker alone is not said to be outside the rule: 「要確認」, asked where it is filed.
  EXPECT_EQ(sbr::doc::interiorFireCheck(modeler.document()).state, "要確認");
  auto notes = sbr::doc::planSheetNotes(modeler.document(), 0.0);
  EXPECT_TRUE(has(notes, "火を使用する設備器具が無い")) << testing::PrintToString(notes);
  EXPECT_FALSE(has(notes, "内装制限")) << testing::PrintToString(notes);
  EXPECT_NE(sbr::doc::scheduleTable(modeler.document(), 3).headers.back(), "内装制限");
  v.fuel = "city_gas";
  v.heat = 8.6;
  v.sealed = true;
  ASSERT_TRUE(modeler.setDeviceVentilation(stove, v));
  notes = sbr::doc::planSheetNotes(modeler.document(), 0.0);
  EXPECT_FALSE(has(notes, "火を使用する設備器具が無い")) << testing::PrintToString(notes);
  EXPECT_TRUE(has(notes, "内装制限（令第128条の5第6項）")) << testing::PrintToString(notes);
  EXPECT_EQ(sbr::doc::scheduleTable(modeler.document(), 3).headers.back(), "内装制限");
}

// Lane draftfix2 (製図レビュー A-10): the 下地・巾木・廻り縁 always (they were only when some room had one), 「―」 when not given.
TEST_F(SheetNotes, FinishScheduleColumnsOnlyWhenGiven) {
  const std::string room = house();
  auto t = sbr::doc::scheduleTable(modeler.document(), 3);
  const auto before = t.headers;
  EXPECT_EQ(std::count(before.begin(), before.end(), "巾木"), 1);
  ok("set_room_finish", {{"id", room}, {"floor", "フローリング t15"}, {"floor_base", "構造用合板 t24"}, {"skirting", "木製 H60"},
                         {"cornice", "塩ビ製"}});
  t = sbr::doc::scheduleTable(modeler.document(), 3);
  const auto at = [&](const std::string& h) { return std::find(t.headers.begin(), t.headers.end(), h) - t.headers.begin(); };
  ASSERT_LT(static_cast<std::size_t>(at("床の下地")), t.headers.size());
  EXPECT_EQ(at("床の下地"), at("床") + 1);
  EXPECT_EQ(at("巾木"), at("床の下地") + 1);
  EXPECT_EQ(at("廻り縁"), at("天井の下地") + 1) << testing::PrintToString(t.headers);
  ASSERT_EQ(std::count(t.headers.begin(), t.headers.end(), "壁の下地"), 1);  // nobody gave one: shown, 「未入力」
  ASSERT_NE(row(t, "台所"), nullptr);
  EXPECT_EQ((*row(t, "台所"))[static_cast<std::size_t>(at("巾木"))], "木製 H60");
  EXPECT_EQ((*row(t, "台所"))[static_cast<std::size_t>(at("壁の下地"))], "未入力");
}

TEST_F(SheetNotes, WholeHouseVentilationTable) {
  const std::string room = house();
  EXPECT_TRUE(sbr::doc::ventilationVolumeTable(modeler.document()).rows.empty());
  ok("set_room_finish", {{"id", room}, {"ceiling_height", 2400}});
  ASSERT_TRUE(modeler.setRoomDaylight(room, "dwelling", "equipment"));
  ASSERT_TRUE(modeler.setRoomVentilation(room, "", 60.0, std::string("第3種 換気扇")));
  ASSERT_TRUE(modeler.setEquipment({{"ventilation", "ダクト式第3種換気", "VD-15", "", "確認用", 1, "", ""}}));
  ASSERT_TRUE(modeler.setProjectOutline({{"power_frequency", "50"}}));
  const auto t = sbr::doc::ventilationVolumeTable(modeler.document());
  ASSERT_FALSE(t.rows.empty());
  const auto* total = row(t, "合計");
  ASSERT_NE(total, nullptr);
  EXPECT_EQ((*total)[7], "60.0");
  const auto* judged = row(t, "判定");
  ASSERT_NE(judged, nullptr);
  EXPECT_EQ((*judged)[7], "60.0：必要量以上（参考）");  // lane auditfix2: per unit; 0.5 x 7.8 x 5.8 x 2.4 = 54.3 <= 60
  EXPECT_TRUE(has(t.notes, "品番 VD-15"));
  EXPECT_TRUE(has(t.notes, "電源周波数：50 Hz"));
}

TEST_F(SheetNotes, ExteriorFinishTableFromTheOutlineWords) {
  house();
  EXPECT_TRUE(sbr::doc::exteriorFinishTable(modeler.document()).rows.empty());
  EXPECT_TRUE(sbr::doc::elevationFinishNote(modeler.document()).empty());
  ok("set_project_outline", {{"items", {{"ext_soffit", "ケイ酸カルシウム板 t6"}, {"ext_gutter", "塩ビ製 半丸"}}}});
  const auto t = sbr::doc::exteriorFinishTable(modeler.document());
  ASSERT_NE(row(t, "軒天"), nullptr);
  EXPECT_EQ((*row(t, "軒天"))[1], "ケイ酸カルシウム板 t6");
  EXPECT_NE(sbr::doc::elevationFinishNote(modeler.document()).find("雨樋 塩ビ製 半丸"), std::string::npos);
  EXPECT_FALSE(call("set_project_outline", {{"items", {{"power_frequency", "55"}}}}).value("ok", true));
}

TEST_F(SheetNotes, EnergyChecklistFromTheSpecTables) {
  house();
  const std::string site = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {14000, -2000, 0}, {14000, 10000, 0}, {-2000, 10000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "確認用"}});
  // Before the route: no checklist, stage 9 still says what is not compared.
  EXPECT_TRUE(sbr::doc::energySpecChecklist(modeler.document()).rows.empty());
  ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "確認用"}});
  std::vector<std::string> walls;
  for (const auto& o : modeler.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "wall") walls.push_back(o.id);
  ok("set_insulation", {{"ids", walls}, {"material", "グラスウール 16K"}, {"thickness_mm", 105}, {"conductivity", 0.038},
                        {"placement", "fill"}, {"source", "確認用"}});
  ASSERT_TRUE(modeler.setEquipment({{"hot_water", "エコキュート", "", "", "確認用", 1, "", ""},
                                    {"lighting", "LED 照明", "", "", "確認用", 1, "", ""}}));
  const auto t = sbr::doc::energySpecChecklist(modeler.document());
  ASSERT_FALSE(t.rows.empty());
  const auto* wall = row(t, "壁", 1);
  ASSERT_NE(wall, nullptr);
  EXPECT_EQ((*wall)[2], "R≧2.2");
  EXPECT_EQ((*wall)[4], "適");  // 0.105 / 0.038 = 2.76
  EXPECT_EQ((*row(t, "屋根", 1))[4], "該当なし");
  EXPECT_EQ((*row(t, "給湯設備", 1))[4], "適");
  EXPECT_EQ((*row(t, "照明設備", 1))[4], "適");
  EXPECT_EQ((*row(t, "暖冷房設備", 1))[4], "未入力");
  EXPECT_EQ(t.rows.back()[4], "要確認あり");
  const auto stage = sbr::doc::permitEnergyChecks(modeler.document());
  const auto summary = std::find_if(stage.begin(), stage.end(), [](const auto& c) { return c.item == "仕様基準の照合（チェックリスト）"; });
  ASSERT_NE(summary, stage.end());
  EXPECT_EQ(summary->state, "未入力");  // the heating and ventilation are not given
  EXPECT_TRUE(summary->attention);
  const auto rest = std::find_if(stage.begin(), stage.end(), [](const auto& c) { return c.item == "まだ確かめていない事"; });
  ASSERT_NE(rest, stage.end());
  EXPECT_EQ(rest->state, "参考");
}

TEST_F(SheetNotes, CoverWordsOnTheSheetListAndTheApiTool) {
  house();
  const auto cover = sbr::doc::coverNotes(modeler.document());
  ASSERT_EQ(cover.size(), 2u);
  EXPECT_NE(cover[0].find("一戸建ての住宅・木造・地上 2 階"), std::string::npos) << cover[0];
  EXPECT_NE(cover[1].find("凡例"), std::string::npos);
  const json r = ok("sheet_note_tables");
  EXPECT_EQ(r["cover"].size(), 2u);
  EXPECT_TRUE(r.contains("energy_checklist"));
}
