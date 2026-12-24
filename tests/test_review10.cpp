// Lane review10 (docs/lanes/review10.md): what reading five houses' application sets as an examiner found, as rules for any house.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "ExampleHouse.h"
#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/DistrictPlan.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitApplication.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/SubmissionSet.h"
#include "sbr/doc/VentilationUnits.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
constexpr double M = 910.0;
struct Review10 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
  static std::string joined(const std::vector<std::string>& cells) {
    std::string out;
    for (const auto& c : cells) out += c + "|";
    return out;
  }
  static std::string rows(const draw::Table& t, const std::string& part) {
    std::string out;
    for (const auto& r : t.rows)
      if (const std::string row = joined(r); has(row, part)) out += row + "\n";
    return out;
  }
  static std::string notes(const draw::Table& t) { return joined(t.notes); }
  // Every item of the set's sheets whose name has `part`.
  static std::string words(const doc::DrawingSet& set, const std::string& part) {
    std::string out;
    for (std::size_t i = 0; i < set.names.size(); ++i)
      if (has(set.names[i], part))
        for (const auto& item : set.sheets[i].items) out += item.text;
    return out;
  }
  // A house of 6 × 4 bays: two storeys, or one.
  void house(bool two = true, double gl = 0) {
    json levels = json::array({{{"name", "GL"}, {"elevation", gl}}, {{"name", "1FL"}, {"elevation", 600}}});
    if (two) levels.push_back({{"name", "2FL"}, {"elevation", 3500}});
    ok("set_levels", {{"levels", levels}});
    const json outline = json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}});
    ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"base", 600}, {"height", 2900}});
    if (two) ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"base", 3500}, {"height", 2800}});
    ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                       {"height", two ? 6300 : 3500}, {"pitch", 4}, {"eave", 600}});
  }
  std::string frame(json more = json::object()) {
    json args = {{"from_walls", true}};
    args.merge_patch(more);
    args["expected_revision"] = ok("generate_frame", args).value("revision", -1);
    args["preview"] = false;
    return ok("generate_frame", args).value("frame", std::string());
  }
  void site() {
    const std::string s = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {9000, -3000, 0}, {9000, 7000, 0}, {-3000, 7000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", s}, {"source", "架空の測量図"}});
  }
  std::vector<doc::DrawingSetFinding> findings(const std::string& kind) {
    std::vector<doc::DrawingSetFinding> out;
    const auto set = doc::drawingSet(m.document(), doc::DrawingSetSpec{});
    EXPECT_TRUE(set) << set.error();
    if (set)
      for (const auto& f : doc::checkDrawingSetContents(m.document(), *set))
        if (f.kind == kind) out.push_back(f);
    return out;
  }
  static std::string foundation(const doc::Document& d, const std::string& item) {
    for (const auto& r : doc::foundationGroundStudy(d).rows)
      if (r.item == item) return r.result + "：" + r.value;
    return {};
  }
};
}  // namespace

// The four parts have four names, by the compass the elevations use, and no name of the program's own.
TEST_F(Review10, TheQuartersAreNamedByTheCompass) {
  EXPECT_EQ(construction::quarterSideWords("X", "low"), "南側");
  EXPECT_EQ(construction::quarterSideWords("X", "high"), "北側");
  EXPECT_EQ(construction::quarterSideWords("Y", "low"), "西側");
  EXPECT_EQ(construction::quarterSideWords("Y", "high"), "東側");
  EXPECT_EQ(construction::quarterSideWords("X", "other"), "other");
}

// A 居室 whose air does not get to the 24-hour exhaust on the plan is not 「必要量以上」 for the machine's figure.
TEST_F(Review10, AWayThatDoesNotReachTheExhaustIsToBeLookedAt) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}}}});
  ok("create_wall", {{"points", {{0, 0}, {18000, 0}, {18000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
  ok("create_wall", {{"points", {{9000, 0}, {9000, 6000}}}, {"thickness", 120}, {"height", 2800}});
  const std::string bed = ok("create_room", {{"at", {4000, 3000}}, {"name", "寝室"}})["id"];
  const std::string study = ok("create_room", {{"at", {15000, 3000}}, {"name", "書斎"}})["id"];
  for (const auto& id : {bed, study}) {
    ok("set_room_finish", {{"id", id}, {"ceiling_height", 2400}});
    ASSERT_TRUE(m.setRoomDaylight(id, "dwelling", "equipment"));
    ASSERT_TRUE(m.setRoomVentilation(id, "", 500.0, std::string("第3種換気")));
  }
  // No 換気扇 on the plan: nothing to go by, as before.
  EXPECT_TRUE(doc::ventilationUnits(m.document())[0].cutOff.empty());
  ok("place_device", {{"kind", "exhaust_fan"}, {"position", {17500, 3000, 2300}}, {"airflow", {1, 0}}, {"flow_m3h", 500}, {"flow_source", "架空の品番"}});
  auto units = doc::ventilationUnits(m.document());
  ASSERT_EQ(units.size(), 1u);
  EXPECT_EQ(units[0].cutOffNames, std::vector<std::string>{"寝室"});
  EXPECT_TRUE(has(rows(doc::ventilationVolumeTable(m.document()), "判定"), "経路は要確認"));
  const auto state = [&](const std::string& id) {
    for (const auto& r : doc::roomOpeningInputs(m.document()).rooms)
      if (r.room.id == id) return doc::roomDaylightCheck(r).mechanicalState;
    return std::string();
  };
  EXPECT_EQ(state(bed), "要確認");
  EXPECT_EQ(state(study), "参考値内");
  // Lane reviewfix1: with a cooking appliance and no exhaust of its own it is cut off all the same (only the appliance was told).
  ok("place_device", {{"kind", "cooking_appliance"}, {"position", {1000, 5000, 850}}, {"note", "IH 5.8kW"}});
  units = doc::ventilationUnits(m.document());
  ASSERT_EQ(units.size(), 1u);
  EXPECT_EQ(units[0].cutOffNames, std::vector<std::string>{"寝室"});
  EXPECT_EQ(state(bed), "要確認");
  for (const auto& p : doc::ventilationPaths(m.document()))
    if (p.room == bed) {
      EXPECT_FALSE(p.reaches);
      EXPECT_TRUE(has(p.note, "令第20条の3") && has(p.note, "経路もつながっていません")) << p.note;
    }
  // Joined by an undercut: all right.
  ok("place_device", {{"kind", "undercut"}, {"position", {9000, 3000, 0}}, {"airflow", {1, 0}}});
  units = doc::ventilationUnits(m.document());
  EXPECT_TRUE(units[0].cutOff.empty());
  EXPECT_EQ(state(bed), "参考値内");
  EXPECT_TRUE(has(rows(doc::ventilationVolumeTable(m.document()), "判定"), "必要量以上"));
}

// 法55条: in a low-rise zone the height given in the outline is on the section; not in another zone, nor when not given.
TEST_F(Review10, TheLowRiseZonesHeightIsOnTheSection) {
  house();
  site();
  const auto envelope = [&] {
    draw::ViewSpec view = draw::sectionView(gp_Pnt(3 * M, 2 * M, 0), gp_Dir(1, 0, 0));
    doc::appendLowRiseHeightEnvelope(m.document(), view);
    return view.heightEnvelope;
  };
  ok("set_height_study", {{"ground_z", 0}, {"road", {{"edge_z", 5000}, {"slope", 1.25}, {"width_m", 4}, {"distance_m", 20}}}});
  ok("set_project_outline", {{"items", {{"height_limit", "10"}}}});
  ok("set_site_height_conditions", {{"zone", "residential_1"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  EXPECT_TRUE(envelope().empty());
  ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  const auto spans = envelope();
  ASSERT_EQ(spans.size(), 1u);
  EXPECT_EQ(spans[0].source, doc::kLowRiseHeightSource);
  EXPECT_NEAR(spans[0].a.Y(), 10000, 1e-6);
  EXPECT_NEAR(std::abs(spans[0].b.X() - spans[0].a.X()), 10000, 1.0);  // the site, along the cut
  const auto set = doc::drawingSet(m.document(), doc::DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  EXPECT_TRUE(has(words(*set, "B-B 断面図"), "絶対高さ（法55条） +10,000")) << words(*set, "B-B 断面図");
  EXPECT_FALSE(has(words(*set, "B-B 断面図"), "隣地斜線は近似"));  // not among the limits here
}

// The corners are the second storey's; a 下屋's corner is told beside, not counted among them. The 仕様表 and the 構造詳細図 say the same.
TEST_F(Review10, TheCornersAreTheTwoStoreyPartsOwn) {
  test::exampleHouse(m, "h");
  const auto corners = doc::cornerColumns(m.document());
  ASSERT_TRUE(corners.applies);
  EXPECT_GE(corners.corners, 4);
  EXPECT_LE(corners.through, corners.corners);
  EXPECT_GT(corners.oneStorey, 0);  // the house has a one-storey part
  const std::string said = doc::cornerColumnWords(corners);
  EXPECT_TRUE(has(rows(doc::specificationTable(m.document()), "隅柱"), said));
  EXPECT_TRUE(has(rows(doc::structuralSpecTable(m.document()), "隅柱"), said));
  // Where the 火打梁 are, the 0 of the floor said too.
  EXPECT_TRUE(has(rows(doc::specificationTable(m.document()), "床組・小屋ばり組"), "2階の床組 "));
}

// 規定外 on a sheet is an error of the check; under 300 mm at the high ground is to be looked at.
TEST_F(Review10, WhatATableSaysIsOutsideTheCheckTells) {
  house();
  const std::string f = frame();
  ok("generate_foundation", {{"inputs", {{"frame", f}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  ok("set_foundation_ground", {{"survey_method", "スクリューウエイト貫入試験"}, {"allowable_kn_m2", 50}, {"source", "架空の調査"}});
  ASSERT_EQ(foundation(m.document(), "立上りの地上部分の高さ").rfind("規定内", 0), 0u) << foundation(m.document(), "立上りの地上部分の高さ");
  for (const auto& x : findings("outside_rule")) EXPECT_FALSE(has(x.text, "根入れ")) << x.text;
  // The ground at the building 200 mm higher on one side.
  site();
  const std::string contact =
      ok("create_polygon", {{"points", {{0, 0, 0}, {6 * M, 0, 0}, {6 * M, 4 * M, 0}, {0, 4 * M, 0}}}})["id"];
  ok("set_site_ground", {{"outline", contact}, {"datum", "GL"}, {"source", "架空の測量図"}, {"datum_z", 0},
                         {"samples", {{0, 0, 200}, {6 * M, 0, 200}, {6 * M, 4 * M, 0}, {0, 4 * M, 0}}}});
  const std::string high = foundation(m.document(), "立上りの地上部分の高さ");
  EXPECT_TRUE(has(high, "地盤の高い所（GL+200）では")) << high;
  EXPECT_EQ(high.rfind("要確認", 0), 0u) << high;
  // And 600 mm lower on the other: the 根入れ is outside, told by the check as an error.
  ok("set_site_ground", {{"outline", contact}, {"datum", "GL"}, {"source", "架空の測量図"}, {"datum_z", 0},
                         {"samples", {{0, 0, 0}, {6 * M, 0, 0}, {6 * M, 4 * M, -600}, {0, 4 * M, -600}}}});
  EXPECT_EQ(foundation(m.document(), "根入れの深さ").rfind("規定外", 0), 0u) << foundation(m.document(), "根入れの深さ");
  bool told = false;
  for (const auto& x : findings("outside_rule")) told |= has(x.text, "根入れの深さが規定外") && x.severity == "error";
  EXPECT_TRUE(told);
}

// A name on roofs of two pitches: a row for each; a 寄棟 has no けらば.
TEST_F(Review10, RoofsOfOneNameAndTwoPitchesAreTwoRows) {
  const auto roof = [&](double y, const char* kind, double pitch) {
    const std::string id = ok("create_roof", {{"outline", json::array({{0, y}, {6000, y}, {6000, y + 4000}, {0, y + 4000}})},
                                              {"kind", kind}, {"height", 3000}, {"pitch", pitch}, {"eave", 600}})["id"];
    ASSERT_TRUE(m.setAttribute({id}, "type_name", "屋根A"));
  };
  roof(0, "hip", 4);
  roof(8000, "gable", 1.5);
  const auto table = doc::scheduleTable(m.document(), 4);
  const std::string said = rows(table, "屋根A");
  EXPECT_EQ(std::count(said.begin(), said.end(), '\n'), 2) << said;
  EXPECT_TRUE(has(said, "4.0 寸")) << said;
  EXPECT_TRUE(has(said, "1.5 寸")) << said;
  EXPECT_TRUE(has(said, "|600|—|")) << said;
  EXPECT_FALSE(has(said, "1 つ目の値")) << said;
}

// The rooms' table gives the 天井高 the plans' notes send the reader to it for.
TEST_F(Review10, TheRoomsTableHasTheCeilingHeight) {
  house(false);
  const std::string id = ok("create_room", {{"at", {2000, 2000}}, {"name", "居間"}})["id"];
  auto table = doc::scheduleTable(m.document(), 1);
  const auto at = std::find(table.headers.begin(), table.headers.end(), "天井高 (mm)");
  ASSERT_NE(at, table.headers.end());
  const auto column = static_cast<std::size_t>(at - table.headers.begin());
  EXPECT_EQ(table.rows[0][column], "未入力");
  ok("set_room_finish", {{"id", id}, {"ceiling_height", 2450}});
  table = doc::scheduleTable(m.document(), 1);
  EXPECT_EQ(table.rows[0][column], "2450");
  for (const auto& r : table.rows) EXPECT_EQ(r.size(), table.headers.size());
}

// 神奈川県's 取扱基準 is a reference elsewhere; the place unknown, nothing is said.
TEST_F(Review10, AnotherPrefecturesRuleIsAReference) {
  EXPECT_EQ(doc::kanagawaRuleAside(m.document()), "");
  ok("set_project_outline", {{"items", {{"address", "神奈川県横浜市架空区1-1"}}}});
  EXPECT_EQ(doc::kanagawaRuleAside(m.document()), "");
  ok("set_project_outline", {{"items", {{"address", "千葉県架空市1-1"}}}});
  EXPECT_TRUE(has(doc::kanagawaRuleAside(m.document()), "参考"));
}

// The 計画概要 has the 高度地区 the application form has; a gas cooker is a ガス設備; the cover claims no way of the structure not given.
TEST_F(Review10, TheOutlineTheFormAndTheCoverAgree) {
  house();
  site();
  ok("set_site_height_conditions", {{"zone", "residential_1"}, {"district", "yokohama_5"}, {"source", "架空の都市計画図"}});
  EXPECT_TRUE(has(doc::otherZonesOf(m.document(), ""), "高度地区"));
  EXPECT_EQ(doc::otherZonesOf(m.document(), "高度地区（架空）"), "高度地区（架空）");
  const auto cover = [&] { return joined(doc::coverNotes(m.document())); };
  EXPECT_TRUE(has(cover(), "構造の確かめ方は未入力")) << cover();
  ok("set_project_outline", {{"items", {{"structural_method", "specification"}}}});
  EXPECT_TRUE(has(cover(), "構造は仕様規定")) << cover();
}

// Insulation that does not go in its layer is not 「満たす」 on its R.
TEST_F(Review10, InsulationThickerThanItsLayerIsNotSaidToMeet) {
  house(false);
  site();
  ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "架空の資料"}});
  std::string roof;
  for (const auto& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "roof") roof = o.id;
  ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  const auto give = [&](double thickness, double lambda) {
    ok("set_insulation", {{"ids", json::array({roof})}, {"material", "高性能グラスウール 14K"}, {"thickness_mm", thickness},
                          {"conductivity", lambda}, {"placement", "fill"}, {"source", "確認用"}});
    return rows(doc::insulationSpecificationTable(m.document()), "屋根|高性能");
  };
  EXPECT_TRUE(has(give(190, 0.038), "要確認（層に納まらない）")) << give(190, 0.038);
  EXPECT_TRUE(has(give(50, 0.010), "満たす"));   // it goes in, R = 5
  EXPECT_TRUE(has(give(190, 0.100), "不足"));    // short is short
}

// A single-storey house has no 2 階以上 line, and a set that leaves the framing plans out does not say they are in.
TEST_F(Review10, OneStoreyAndNoFramingPlansAreNotSaidToHaveThem) {
  const doc::SubmissionRules rules(m.document());
  for (const auto& n : rules.listNotes("submit", {}, false)) EXPECT_FALSE(has(n, "伏図・軸組図も提出用に入れています")) << n;
}
