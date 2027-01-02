// Lane energyfix (docs/lanes/energyfix.md): the permit sheets that said different things of one house, on a house of the
// test's own. Only CommandApi calls and what was public before the lane: the file builds on the code before it, and fails.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/EnergyDocuments.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {

bool has(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }
bool anyHas(const std::vector<std::string>& lines, const std::string& what) {
  for (const auto& l : lines)
    if (has(l, what)) return true;
  return false;
}

struct EnergyFix : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  std::string south, room, roof, wall;
  json call(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json());
  }
  // One storey 6,370 x 4,550 (28.98 m²): 居間 with one 引違い (0.33 m² inside the 排煙 band: 無窓).
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -450}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    const json w = ok("create_wall", {{"points", {{0, 0}, {0, 4550}, {6370, 4550}, {6370, 0}, {0, 0}}}, {"type", "exterior_siding"},
                                      {"thickness", 120}, {"base", 0}, {"height", 2700}});
    wall = w.at("ids")[0];
    south = w.at("ids")[3];
    room = ok("create_room", {{"at", {3000, 2000}}, {"base", 0}, {"name", "居間"}})["id"];
    ok("set_room_daylight", {{"id", room}, {"kind", "dwelling"}, {"ventilation", "window"}});
    ok("set_room_finish", {{"id", room}, {"ceiling_height", 2400}});
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {3185, 0, 1450}}, {"width", 1650},
                          {"height", 1100}, {"sill", 900}, {"fitting", {{"type", "sliding_double"}}}});
    roof = ok("create_roof", {{"outline", {{0, 0}, {6370, 0}, {6370, 4550}, {0, 4550}}}, {"kind", "gable"}, {"height", 2700},
                              {"pitch", 4}, {"eave", 600}})["id"];
    ok("set_project_outline", {{"items", {{"main_use", "一戸建ての住宅"}}}});
  }
  // Four foundation stems under the walls, insulated inside (R = 50 / 1000 / 0.028 = 1.79), 6 地域, 仕様基準.
  std::vector<std::string> stems;
  void foundation(double thickness = 50) {
    const std::string site = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {10000, -3000, 0}, {10000, 9000, 0}, {-3000, 9000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "確認用"}});
    ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "確認用"}});
    const auto stem = [&](double x, double y, double w, double d) {
      stems.push_back(ok("create_box", {{"origin", {x, y, -600}}, {"width", w}, {"depth", d}, {"height", 450}})["id"]);
    };
    stem(-75, -75, 6520, 150);
    stem(-75, 4475, 6520, 150);
    stem(-75, 75, 150, 4400);
    stem(6295, 75, 150, 4400);
    std::vector<std::pair<doc::ObjectId, std::string>> kinds;
    for (const auto& id : stems) kinds.emplace_back(id, "foundation_stem");
    ASSERT_TRUE(m.setAttributeValues("kind", kinds));
    ok("set_insulation", {{"ids", stems}, {"material", "押出法ポリスチレンフォーム 3種bA"}, {"thickness_mm", thickness},
                          {"conductivity", 0.028}, {"placement", "inside"}, {"source", "確認用"}});
  }
  json row(int stage, const std::string& prefix) {
    const json all = ok("permit_checks", {{"stage", stage}});
    for (const auto& r : all.value("rows", json::array()))
      if (r.value("item", std::string()).rfind(prefix, 0) == 0) return r;
    return json::object();
  }
  // The findings of check_drawing_set's 'model' of a kind.
  std::vector<std::string> findings(const std::string& kind) {
    std::vector<std::string> out;
    const json r = ok("check_drawing_set", {{"content", false}});
    EXPECT_EQ(r.value("model", json::array()).is_array(), true);
    for (const auto& f : r.at("model"))
      if (f.value("kind", std::string()) == kind) {
        EXPECT_EQ(f.value("severity", std::string()), "warning");
        out.push_back(f.value("text", std::string()));
      }
    return out;
  }
  static const std::vector<std::string>* line(const draw::Table& t, std::size_t column, const std::string& words) {
    for (const auto& r : t.rows)
      if (r.size() > column && has(r[column], words)) return &r;
    return nullptr;
  }
  std::string daylightCell() {
    const auto t = doc::scheduleTable(m.document(), 6);
    const auto* r = line(t, 10, "排煙");
    return r ? (*r)[10] : std::string();
  }
};

}  // namespace

// 1. The 採光・換気計算表 says how a 無窓 room is handled when it is given, and that it is missing when not; the app never
// takes the exemption by itself, even when the model meets its conditions.
TEST_F(EnergyFix, AWindowlessRoomsHandlingIsOnTheTableOrSaidToBeMissing) {
  house();
  ok("set_opening_daylight", {{"host", south}, {"ventilation_m2", 1.5}});  // 1/20 of the floor: 告示1436号 第三号イ's conditions met
  EXPECT_TRUE(has(daylightCell(), "排煙 無窓（扱い 未入力）")) << daylightCell();
  EXPECT_TRUE(anyHas(doc::scheduleTable(m.document(), 6).notes, "居間（1FL）　未入力"));
  EXPECT_EQ(row(4, "排煙設備").value("state", std::string()), "未入力");
  const auto missing = findings("smoke_handling_missing");
  ASSERT_EQ(missing.size(), 1u);
  EXPECT_TRUE(has(missing[0], "居間"));
  // Given: the decision with its source.
  ok("set_room_smoke", {{"id", room}, {"exemption", "notice1436_3i"}, {"source", "確認用の出どころ"}});
  EXPECT_TRUE(has(daylightCell(), "排煙 無窓（告示1436号 第三号イ）")) << daylightCell();
  EXPECT_TRUE(anyHas(doc::scheduleTable(m.document(), 6).notes, "確認用の出どころ"));
  EXPECT_TRUE(findings("smoke_handling_missing").empty());
  ok("set_room_smoke", {{"id", room}, {"exemption", "equipment"}, {"source", "確認用の出どころ"}});
  EXPECT_TRUE(has(daylightCell(), "排煙 無窓（排煙設備を設ける）")) << daylightCell();
}

// 2. One stem insulation, the same on every sheet: the 断熱仕様表, the checklist, the 設計内容説明書, the 断熱範囲図 (plan and
// section) and the 矩計図.
TEST_F(EnergyFix, TheFoundationsInsulationIsTheSameOnEverySheet) {
  house();
  foundation();
  const auto check = [&](const std::string& tables, const std::string& papers) {
    const auto spec = doc::insulationSpecificationTable(m.document());
    const auto* s = line(spec, 0, "基礎壁");
    ASSERT_NE(s, nullptr) << "no 基礎壁 in the 断熱仕様表";
    EXPECT_TRUE(has((*s)[1], "押出法ポリスチレンフォーム 3種bA"));
    EXPECT_EQ((*s)[4], "4");
    EXPECT_EQ((*s)[6], tables);
    const auto checklist = doc::energySpecChecklist(m.document());
    const auto* c = line(checklist, 1, "基礎壁（外気に接する部分）");
    ASSERT_NE(c, nullptr);
    EXPECT_EQ((*c)[4], papers);
    const auto statement = doc::energyDesignStatement(m.document());
    const auto* d = line(statement, 1, "基礎壁（外気に接する部分）");
    ASSERT_NE(d, nullptr);
    EXPECT_EQ((*d)[4], papers) << (*d)[2];
    EXPECT_EQ((*c)[3], (*d)[2]);
  };
  // Which part it is not given: R 1.79 is over both values (1.7 and 0.5), the missing input named.
  check("満たす", "適");
  EXPECT_TRUE(has((*line(doc::energyDesignStatement(m.document()), 1, "基礎壁（外気に接する部分）"))[2], "入力が無い基礎壁 4"));
  // lane reviewfix1 (review10 §2 の 6): the other part's row says it is met, not 「未入力」 with 「適」
  const auto statement = doc::energyDesignStatement(m.document());
  const auto* other = line(statement, 1, "基礎壁（その他の部分）");
  ASSERT_NE(other, nullptr);
  EXPECT_TRUE(has((*other)[2], "どちらの部分の基準でも満たす")) << (*other)[2];
  EXPECT_FALSE(has((*other)[2], "未入力")) << (*other)[2];
  EXPECT_EQ((*other)[4], "適");
  // 25 mm: R 0.89, between them: which part it is decides, 要確認 on every sheet.
  ok("set_insulation", {{"ids", stems}, {"material", "押出法ポリスチレンフォーム 3種bA"}, {"thickness_mm", 25},
                        {"conductivity", 0.028}, {"placement", "inside"}, {"source", "確認用"}});
  check("要確認", "要確認");
  // 10 mm: R 0.36, under both.
  ok("set_insulation", {{"ids", stems}, {"material", "押出法ポリスチレンフォーム 3種bA"}, {"thickness_mm", 10},
                        {"conductivity", 0.028}, {"placement", "inside"}, {"source", "確認用"}});
  check("不足", "不適");
  ok("set_insulation", {{"ids", stems}, {"material", "押出法ポリスチレンフォーム 3種bA"}, {"thickness_mm", 50},
                        {"conductivity", 0.028}, {"placement", "inside"}, {"source", "確認用"}});
  // The 断熱範囲図: the storey over the foundation, and a section across it.
  draw::ViewSpec plan = draw::planView(1200.0);
  plan.insulation = true;
  const auto planView = draw::makeView(m.document(), plan);
  ASSERT_TRUE(planView) << planView.error();
  EXPECT_TRUE(anyHas(planView->calculationNotes, "基礎の立上りの断熱　押出法ポリスチレンフォーム 3種bA 50 mm"));
  draw::ViewSpec cut = draw::sectionView(gp_Pnt(3185, 2275, 0), gp_Dir(0, -1, 0));
  cut.insulation = true;
  const auto section = draw::makeView(m.document(), cut);
  ASSERT_TRUE(section) << section.error();
  EXPECT_TRUE(anyHas(section->calculationNotes, "基礎の断熱　押出法ポリスチレンフォーム 3種bA 50 mm（内張り）（この断面で切る物 2 個）"));
  // docs/467 §5: a plain section draws it too, a band 50 mm thick on the inner face of either outer stem, and the 省エネ仕様の
  // 表 has its row.
  cut.insulation = false;
  const auto plain = draw::makeView(m.document(), cut);
  ASSERT_TRUE(plain) << plain.error();
  EXPECT_EQ(plain->stemInsulationAt.size(), 2u);
  int bands = 0;
  for (const auto& i : plain->items)
    if (i.closed && i.points.size() == 4 && std::abs(i.width - 0.13) < 1e-9) {
      ++bands;
      EXPECT_NEAR(std::abs(i.points[1].X() - i.points[0].X()), 50.0, 1e-6);
    }
  EXPECT_EQ(bands, 2);
}

// 3. The 機器表 against the fans on the plans: the count and the rooms.
TEST_F(EnergyFix, TheEquipmentTableIsComparedWithTheDevicesOnThePlans) {
  house();
  ok("create_wall", {{"points", {{3185, 0}, {3185, 4550}}}, {"type", "interior_board"}, {"base", 0}, {"height", 2400}});
  ok("delete", {{"ids", {room}}});
  ok("create_room", {{"at", {1500, 2000}}, {"base", 0}, {"name", "トイレ"}});
  ok("create_room", {{"at", {4800, 2000}}, {"base", 0}, {"name", "洗面室"}});
  const auto fans = ok("place_device", {{"devices",
                      {{{"kind", "exhaust_fan"}, {"position", {1500, 150, 2100}}, {"airflow", {0, -1}}, {"note", "24h"}},
                       {{"kind", "exhaust_fan"}, {"position", {1000, 150, 2100}}, {"airflow", {0, -1}}, {"note", "24h"}}}}});
  const auto equipment = [&](int count, const std::string& location) {
    return ok("set_equipment", {{"items", {{{"kind", "ventilation"}, {"name", "壁付式第三種換気設備"}, {"count", count},
                                            {"location", location}, {"source", "確認用"}}}}});
  };
  const json given = equipment(1, "トイレ・洗面室 壁付け");
  ASSERT_EQ(given.value("differs", json::array()).size(), 2u) << given.dump();
  const json stage = row(9, "機器表と平面図の機器");
  EXPECT_EQ(stage.value("state", std::string()), "要確認");
  EXPECT_TRUE(has(stage.value("details", std::string()), "機器表 1 台、平面図の換気扇（排気） 2 か所")) << stage.dump();
  EXPECT_TRUE(has(stage.value("details", std::string()), "「洗面室」に、平面図では換気扇（排気）が置かれていません")) << stage.dump();
  EXPECT_EQ(findings("equipment_differs").size(), 2u);
  EXPECT_TRUE(anyHas(doc::equipmentTable(m.document()).notes, "台数が違います"));
  // Put right: nothing said. One ducted unit with several grilles: not compared.
  EXPECT_FALSE(equipment(2, "トイレ 壁付け").contains("differs"));
  EXPECT_TRUE(row(9, "機器表と平面図の機器").empty());
  EXPECT_FALSE(ok("set_equipment", {{"items", {{{"kind", "ventilation"}, {"name", "ダクト式第三種換気設備"}, {"count", 1}, {"source", "確認用"}}}}}).contains("differs"));
}

// 4. 充填 thicker than the layer it goes in is told, for a roof and a wall; what fits, or lies outside, is not.
TEST_F(EnergyFix, FilledInsulationThickerThanItsLayerIsTold) {
  house();
  ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  const auto give = [&](const std::string& id, double thickness, const char* placement) {
    return ok("set_insulation", {{"ids", json::array({id})}, {"material", "高性能グラスウール 14K"}, {"thickness_mm", thickness},
                                 {"conductivity", 0.038}, {"placement", placement}, {"source", "確認用"}});
  };
  const json over = give(roof, 190, "fill");
  EXPECT_TRUE(has(over.value("warning", std::string()), "190 mm")) << over.dump();
  EXPECT_TRUE(has(over.value("warning", std::string()), "厚く、納まりません")) << over.dump();
  const json stage = row(9, "充填断熱の厚さと層");
  EXPECT_EQ(stage.value("state", std::string()), "要確認");
  EXPECT_EQ(findings("insulation_over_layer").size(), 1u);
  EXPECT_TRUE(anyHas(doc::insulationSpecificationTable(m.document()).notes, "納まりません"));
  EXPECT_FALSE(give(roof, 190, "outside").contains("warning"));
  EXPECT_FALSE(give(roof, 45, "fill").contains("warning"));
  EXPECT_TRUE(give(wall, 200, "fill").contains("warning"));
  EXPECT_FALSE(give(wall, 90, "fill").contains("warning"));
  EXPECT_TRUE(findings("insulation_over_layer").empty());
}
