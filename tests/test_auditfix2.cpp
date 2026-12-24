// Lane auditfix2 (docs/lanes/auditfix2.md): what the examiner's reading of the application sets found (review9), as rules for any
// house: a ventilation unit against the sum of what it serves (A-2), the 付近見取図 and the forms' empty items told (A-8, A-9), and the
// application form saying what the drawings say (B).
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "ExampleHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitApplication.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/VentilationUnits.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct AuditFix2 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  // Two rooms and a hall between them (8 x 6, 6 x 6, 4 x 6 m, 2,400 high): 寝室 -> ホール -> 書斎 with the 換気扇.
  std::string bed, hall, study;
  void rooms() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {18000, 0}, {18000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
    for (const double x : {8000.0, 12000.0}) ok("create_wall", {{"points", {{x, 0}, {x, 6000}}}, {"thickness", 120}, {"height", 2800}});
    bed = ok("create_room", {{"at", {4000, 3000}}, {"name", "寝室"}})["id"];
    hall = ok("create_room", {{"at", {10000, 3000}}, {"name", "ホール"}})["id"];
    study = ok("create_room", {{"at", {15000, 3000}}, {"name", "書斎"}})["id"];
    for (const auto& id : {bed, hall, study}) ok("set_room_finish", {{"id", id}, {"ceiling_height", 2400}});
    ASSERT_TRUE(m.setRoomDaylight(bed, "dwelling", "equipment"));
    ASSERT_TRUE(m.setRoomDaylight(study, "dwelling", "equipment"));
    ok("place_device", {{"kind", "supply_vent"}, {"position", {500, 3000, 2000}}, {"airflow", {1, 0}}});
    ok("place_device", {{"kind", "undercut"}, {"position", {8000, 3000, 0}}, {"airflow", {1, 0}}});
    ok("place_device", {{"kind", "undercut"}, {"position", {12000, 3000, 0}}, {"airflow", {1, 0}}});
    ok("place_device", {{"kind", "exhaust_fan"}, {"position", {17500, 3000, 2300}}, {"airflow", {1, 0}}});
  }
  static const std::vector<std::string>* row(const draw::Table& t, const std::string& first, const std::string& second) {
    for (const auto& r : t.rows)
      if (r.size() > 1 && r[0] == first && r[1].find(second) != std::string::npos) return &r;
    return nullptr;
  }
  static std::string item(const doc::PermitFormFace& f, const std::string& label) {
    for (const auto& r : f.table.rows)
      if (r[0].find(label) != std::string::npos) return r[1];
    return "(no item)";
  }
  std::string faceItem(const std::string& face, const std::string& label) {
    for (const auto& f : doc::permitApplicationFaces(m.document()))
      if (f.title.find(face) != std::string::npos) return item(f, label);
    return "(no face)";
  }
};
}  // namespace

// A-2: the hall on the way (28.8 m3/h) is in the unit's sum: 57.6 + 43.2 + 28.8 = 129.6. A unit of 110 has enough for the two
// 居室 (100.8) only: every sheet and check says it is short, with the one figure.
TEST_F(AuditFix2, AUnitIsComparedWithItsRoomsAndTheWayToTheExhaust) {
  rooms();
  for (const auto& id : {bed, study}) ASSERT_TRUE(m.setRoomVentilation(id, "", 110.0, std::string("第3種換気")));
  const auto units = doc::ventilationUnits(m.document());
  ASSERT_EQ(units.size(), 1u);
  EXPECT_NEAR(units[0].required, 129.6, 0.05);
  EXPECT_EQ(units[0].served(), "寝室・書斎・ホール（経路）");
  EXPECT_FALSE(units[0].enough());
  const auto volume = doc::ventilationVolumeTable(m.document());
  const auto* judged = row(volume, "判定", "第3種換気");
  ASSERT_NE(judged, nullptr);
  EXPECT_NE((*judged)[7].find("足りない"), std::string::npos) << (*judged)[7];
  EXPECT_EQ((*judged)[6], "129.60");
  const auto paths = doc::scheduleTable(m.document(), 14);
  const auto* way = row(paths, "1FL", "寝室");
  ASSERT_NE(way, nullptr);
  EXPECT_NE((*way)[7].find("129.6"), std::string::npos) << (*way)[7];
  EXPECT_NE((*way)[8].find("有効換気量が必要換気量より小さい"), std::string::npos) << (*way)[8];
  EXPECT_EQ((*row(paths, "1FL", "ホール"))[6], "28.8（経路）");
  for (const auto& in : doc::roomOpeningInputs(m.document()).rooms)
    if (in.room.id == bed) {
      EXPECT_EQ(doc::roomDaylightCheck(in).mechanicalState, "参考値を外れる");
      EXPECT_NE(doc::roomDaylightCheck(in).mechanicalText.find("129.6"), std::string::npos);
    }
  for (const auto& id : {bed, study}) ASSERT_TRUE(m.setRoomVentilation(id, "", 130.0, std::string("第3種換気")));
  EXPECT_TRUE(doc::ventilationUnits(m.document())[0].enough());
}

// A unit with airflow to spare does not make up for another's shortage; a hall on the ways of both is counted for the two together.
TEST_F(AuditFix2, OneUnitDoesNotMakeUpForAnother) {
  rooms();
  ASSERT_TRUE(m.setRoomVentilation(bed, "", 40.0, std::string("甲")));
  ASSERT_TRUE(m.setRoomVentilation(study, "", 200.0, std::string("乙")));
  const auto t = doc::ventilationVolumeTable(m.document());
  ASSERT_NE(row(t, "判定", "甲"), nullptr);
  EXPECT_NE((*row(t, "判定", "甲"))[7].find("必要量に足りない"), std::string::npos);
  EXPECT_NE((*row(t, "判定", "乙"))[7].find("必要量以上"), std::string::npos);
  // The hall on the ways of two units (the study's fan taken out: both rooms end at a fan in the hall).
  doc::VentilationUnitNeed a;
  a.airflow = 50, a.required = 40, a.groupAirflow = 100, a.groupRequired = 110;
  EXPECT_FALSE(a.enough());
  a.groupRequired = 90;
  EXPECT_TRUE(a.enough());
}

// B-13: a way that ends at a range hood only is not a 24-hour exhaust.
TEST_F(AuditFix2, ARangeHoodAloneIsNotTheTwentyFourHourExhaust) {
  rooms();
  std::string fan;
  for (const auto& d : doc::Modeler::devicesIn(m.document()))
    if (d.kind == "exhaust_fan") fan = d.id;
  ok("delete", {{"ids", {fan}}});
  ok("place_device", {{"kind", "range_hood"}, {"position", {17500, 3000, 2000}}, {"airflow", {1, 0}}});
  bool told = false;
  for (const auto& p : doc::ventilationPaths(m.document()))
    if (p.name == "寝室") told = p.attention && p.note.find("レンジフードだけ") != std::string::npos;
  EXPECT_TRUE(told);
}

// A-2, A-8, A-9 in check_drawing_set: the shortage and the missing 付近見取図 are errors, the forms' items name where they are given.
TEST_F(AuditFix2, TheSetCheckTellsWhatStopsTheApplication) {
  rooms();
  for (const auto& id : {bed, study}) ASSERT_TRUE(m.setRoomVentilation(id, "", 110.0, std::string("第3種換気")));
  const std::string site = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {21000, -3000, 0}, {21000, 9000, 0}, {-3000, 9000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
  const auto finding = [&](const std::string& kind, const std::string& about) -> std::string {
    doc::DrawingSetSpec spec;
    spec.purpose = "submit";
    const auto set = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(set) << set.error();
    if (!set) return {};
    for (const auto& f : doc::checkDrawingSetContents(m.document(), *set))
      if (f.kind == kind && f.other.find(about) != std::string::npos) return f.severity + "：" + f.text;
    return {};
  };
  EXPECT_EQ(finding("ventilation_short", "第3種換気").rfind("error", 0), 0u);
  const std::string map = finding("statement_missing", "付近見取図");
  EXPECT_EQ(map.rfind("error", 0), 0u) << map;
  EXPECT_NE(map.find("付近見取図の位置"), std::string::npos);
  const std::string form = finding("statement_missing", "申請書の主な欄");
  EXPECT_EQ(form.rfind("warning", 0), 0u) << form;
  EXPECT_NE(form.find("地名地番（計画概要の項目）"), std::string::npos) << form;
  ok("set_vicinity_map", {{"lat", 35.5}, {"lon", 139.5}});
  EXPECT_EQ(finding("statement_missing", "付近見取図"), "");
}

// A-9: another work than a new building: the site, the storeys and the heights are written, the areas' totals with the 申請部分 still
// to give; a 改築 of the whole building as a new one.
TEST_F(AuditFix2, ARebuildingIsWrittenOnTheForm) {
  test::exampleHouse(m, "i");
  ok("set_project_outline", {{"items", {{"work_kind", "rebuild"}, {"work_extent", ""}, {"form_building_above", "1"}, {"form_building_below", "0"}}}});
  EXPECT_NE(faceItem("確認申請書（第三面）", "【イ．敷地面積】").find("104.97"), std::string::npos) << faceItem("確認申請書（第三面）", "【イ．敷地面積】");
  EXPECT_NE(faceItem("確認申請書（第三面）", "【ロ．用途地域等】").find("第一種住居地域"), std::string::npos);
  const std::string part = faceItem("確認申請書（第三面）", "【イ．建築物全体】");
  EXPECT_NE(part.find("（合計）49.27"), std::string::npos) << part;
  EXPECT_NE(part.find("未入力の所あり"), std::string::npos) << part;
  EXPECT_EQ(faceItem("確認申請書（第三面）", "【ロ．階数】地上"), "1");
  ok("set_project_outline", {{"items", {{"work_extent", "whole"}}}});
  const std::string whole = faceItem("確認申請書（第三面）", "【イ．建築物全体】");
  EXPECT_NE(whole.find("（申請部分）49.27"), std::string::npos) << whole;
  EXPECT_EQ(whole.find("未入力"), std::string::npos) << whole;
  EXPECT_NE(faceItem("確認申請書（第四面）", "【3．工事種別】").find("■改築"), std::string::npos);
}

// B-1, B-2, B-3, B-14, B-16 on 例題F and H: the form and the diagrams say what the drawings do.
TEST_F(AuditFix2, TheFormSaysWhatTheDrawingsSay) {
  test::exampleHouse(m, "f");
  EXPECT_NE(faceItem("確認申請書（第三面）", "【5．その他の区域").find("第3種高度地区"), std::string::npos);
  EXPECT_EQ(faceItem("確認申請書（第三面）", "【5．その他の区域").find("横浜市"), std::string::npos);
  const std::string services = faceItem("確認申請書（第四面）", "【10．建築設備の種類】");
  for (const char* w : {"電気設備", "給水設備", "排水設備", "換気設備"}) EXPECT_NE(services.find(w), std::string::npos) << services;
  EXPECT_EQ(faceItem("確認申請書（第四面）", "【17．便所の種類】"), "水洗（案）");
  // B-3: 横架材間の垂直距離 under the 階高 (2.900 m): to the 胴差's underside.
  std::string clear;
  for (const auto& f : doc::permitApplicationFaces(m.document()))
    if (f.title.find("第五面・1階") != std::string::npos) clear = item(f, "横架材間の垂直距離");
  ASSERT_NE(clear.find(" m"), std::string::npos) << clear;
  EXPECT_LT(std::stod(clear), 2.9) << clear;
  // B-14: the basins in the order of the 汚水管, the last on the 公共ます.
  const auto down = doc::drainBasinsDownstream(m.document());
  int toPublic = 0, basins = 0;
  const auto system = doc::plumbingSystem(m.document());
  std::string publicKey;
  for (const auto& b : doc::drainBasins(m.document()))
    if (b.kind == "public_basin") publicKey = "basin:" + std::to_string(b.number);
  for (const auto& n : system.drain)
    if (n.kind == "basin" && n.id != publicKey) ++basins, toPublic += n.parent == publicKey;
  if (basins > 1) EXPECT_EQ(toPublic, 1) << down.size();
  // B-16: a 土間 in the model: its stems' insulation 未入力, not 「該当部位なし」.
  bool open = false;
  for (const auto& r : doc::energySpecChecklist(m.document()).rows)
    for (const auto& c : r) open = open || c.find("未入力（土間「") != std::string::npos;
  EXPECT_TRUE(open);
}
