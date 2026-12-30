// docs/397: the permit's small items (A7-2, A7-3, A1-8), in a file of their own (the lanes add theirs elsewhere).
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using nlohmann::json;
using sbr::api::CommandApi;
using sbr::doc::Modeler;

namespace {
struct PermitSmall : testing::Test {
  Modeler m;
  CommandApi api{m};
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
};
}  // namespace

// docs/397 (A7-2, 令第22条): the outer walls' underfloor ventilation from the structural specifications: vents every
// 5 m or less of 300 cm² or more with a rat guard; a foundation packing read as 60 cm² per metre (said to be a reading).
TEST_F(PermitSmall, UnderfloorVentilationIsCheckedFromTheSpecifications) {
  ASSERT_TRUE(m.setLevels({{"", "GL", -600}, {"", "1FL", 0}, {"", "2FL", 3000}}));
  auto row = sbr::doc::permitFloorHeightCheck(m.document());
  EXPECT_EQ(row.state, "要確認");
  EXPECT_NE(row.details.find("未入力"), std::string::npos) << row.details;
  ok("set_structural_specs", {{"underfloor_vent", "vents"}, {"vent_spacing_mm", 4000}, {"vent_area_cm2", 300},
                              {"rodent_guard", true}, {"source", "架空の仕様書"}});
  row = sbr::doc::permitFloorHeightCheck(m.document());
  EXPECT_EQ(row.state, "参考値内") << row.details;
  EXPECT_FALSE(row.attention);
  ok("set_structural_specs", {{"underfloor_vent", "vents"}, {"vent_spacing_mm", 5500}, {"vent_area_cm2", 300},
                              {"rodent_guard", true}, {"source", "架空の仕様書"}});
  row = sbr::doc::permitFloorHeightCheck(m.document());
  EXPECT_EQ(row.state, "規定外");
  EXPECT_NE(row.details.find("5 m 以下"), std::string::npos);
  ok("set_structural_specs", {{"underfloor_vent", "packing"}, {"packing_cm2_per_m", 75}, {"rodent_guard", true},
                              {"source", "架空の仕様書"}});
  row = sbr::doc::permitFloorHeightCheck(m.document());
  EXPECT_EQ(row.state, "参考値内");
  EXPECT_NE(row.details.find("読み替え"), std::string::npos);
  ok("set_structural_specs", {{"underfloor_vent", "packing"}, {"packing_cm2_per_m", 50}, {"source", "架空の仕様書"}});
  EXPECT_EQ(sbr::doc::permitFloorHeightCheck(m.document()).state, "規定外");
  EXPECT_FALSE(call("set_structural_specs", {{"underfloor_vent", "fan"}, {"source", "架空"}}).value("ok", true));
  // On the 構造詳細図（仕様）.
  bool listed = false;
  for (const auto& r : sbr::doc::structuralSpecTable(m.document()).rows) listed = listed || r[0] == "外壁の床下部分の換気孔";
  EXPECT_TRUE(listed);
  // The floor itself under 45 cm stays 規定外 whatever the vents.
  ASSERT_TRUE(m.setLevels({{"", "GL", -300}, {"", "1FL", 0}}));
  ok("set_structural_specs", {{"underfloor_vent", "vents"}, {"vent_spacing_mm", 4000}, {"vent_area_cm2", 300},
                              {"rodent_guard", true}, {"source", "架空の仕様書"}});
  EXPECT_EQ(sbr::doc::permitFloorHeightCheck(m.document()).state, "規定外");
}

// docs/397 (A7-3, 令第126条): when the evacuation section may apply (令第117条: three storeys here), the balconies on the
// 2nd floor or above have their parapets or rails checked at 1.1 m; one without a rail, or lower, is 規定外 (selected).
TEST_F(PermitSmall, BalconyRailsAreCheckedWhenTheEvacuationSectionMayApply) {
  ASSERT_TRUE(m.setLevels({{"", "GL", -600}, {"", "1FL", 0}, {"", "2FL", 3000}, {"", "3FL", 6000}}));
  const json walls = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}},
                                        {"thickness", 120}, {"height", 9000}})["ids"];
  const std::string south = walls[0];
  const std::string balcony = ok("create_balcony", {{"host", south}, {"at", {4000, -500}}, {"top", 3000}, {"rail_height", 1000}})["id"];
  const auto row = [&] {
    for (const auto& c : sbr::doc::permitRoomLawChecks(m.document()))
      if (c.item == "バルコニー等の手すり（令第126条）") return c;
    return sbr::doc::PermitCheck{};
  };
  EXPECT_EQ(row().state, "規定外");
  EXPECT_EQ(row().targets, std::vector<std::string>{balcony});
  EXPECT_NE(row().details.find("1,100 mm 未満"), std::string::npos) << row().details;
  ok("change_balcony", {{"id", balcony}, {"rail_height", 1100}});
  EXPECT_EQ(row().state, "参考値内");
  // A two-storey house (the section not applying): no row. (A building whose use is not given may still be a special
  // building: then the row stays.)
  ASSERT_TRUE(m.setLevels({{"", "GL", -600}, {"", "1FL", 0}, {"", "2FL", 3000}}));
  EXPECT_FALSE(row().item.empty());
  ASSERT_TRUE(m.setProjectOutline({{"main_use", "一戸建ての住宅"}}));
  EXPECT_TRUE(row().item.empty());
}

// docs/397 (A1-8): on the bracing plan a 準耐力壁等 is drawn apart from the 耐力壁 (its thick line with ticks across),
// with its own legend row.
TEST_F(PermitSmall, SemiBearingWallsAreDrawnApartOnTheBracingPlan) {
  const auto wall = [](std::string id, std::string direction, json start, json end) {
    return json{{"id", id}, {"floor", "1"}, {"direction", direction}, {"spec", "brace_45x90"},
                {"start", start}, {"end", end}, {"height_mm", 3000}, {"verified", true}};
  };
  json semi = wall("s", "Y", {10000, 0}, {10000, 2100});
  semi["spec"] = "準耐力壁（構造用合板）";
  semi["semi"] = {{"clear_height_mm", 2600}, {"ends_continue", false},
                  {"layers", {{{"material", "board"}, {"base_ratio", 2.5}, {"base_source", "試験の入力"}, {"faces", 1},
                               {"heights_mm", {2600}}, {"table2_item", "4"}}}}};
  const json in = {{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                   {"input_basis", "計算テストの仮想入力"},
                   {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 50}, {"weight_kn", 98}, {"wind_x_m2", 30},
                                {"wind_y_m2", 6}, {"walls_complete", true}, {"plan", {{"x", {0, 10000}}, {"y", {0, 4000}}}}}}},
                   {"walls", {wall("c", "Y", {0, 0}, {0, 2000}), semi}}};
  ok("set_wall_calculation", {{"inputs", in}});
  sbr::draw::ViewSpec spec = sbr::draw::planView(1100.0);
  spec.bracingFloor = "1";
  spec.paperScale = 100;
  const auto view = sbr::draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  EXPECT_TRUE(view->symbols.count("semi_bearing_wall"));
  EXPECT_TRUE(view->symbols.count("bearing_wall"));  // the braced wall c
  int ticks = 0;
  for (const auto& i : view->items)
    if (i.kind == sbr::draw::Item::Kind::Line && i.pen == sbr::draw::Pen::Visible && i.points.size() == 2 &&
        std::abs(i.points[0].Y() - i.points[1].Y()) < 1e-6 && std::abs(std::abs(i.points[0].X() - i.points[1].X()) - 160.0) < 1e-6)
      ++ticks;
  EXPECT_EQ(ticks, 7);  // 2100 long, a tick every 300 from 150
  const auto sheet = sbr::draw::layoutSheet(*view, sbr::draw::SheetSpec{});
  ASSERT_TRUE(sheet);
  bool legend = false;
  for (const auto& i : sheet->items) legend = legend || i.text == "準耐力壁等（腰壁・垂れ壁を含む）";
  EXPECT_TRUE(legend);
}

// docs/400 (A5-4, 横浜市手数料条例 第139号の23): the energy review's fee for a detached house by the route (仕様基準: ウ
// 17,000 / 19,000; 性能基準: ア 34,000 / 38,000 with イ said), only when the outline says the plan is submitted.
TEST_F(PermitSmall, EnergyReviewFeeFollowsTheRoute) {
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}}));
  ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 120}, {"height", 3000}});
  ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 150}});
  ASSERT_TRUE(m.setProjectOutline({{"address", "横浜市架空区1-2-3"}, {"work_kind", "new"}, {"main_use", "一戸建ての住宅"}}));
  const auto line = [&]() -> json {
    const json r = ok("permit_intake_review", {{"whole_floor_for_fee", true}});
    for (const auto& l : r["fee"]["inspections"])
      if (l["item"] == "省エネ適合判定の判定手数料") return l;
    ADD_FAILURE() << r["fee"].dump();
    return json();
  };
  EXPECT_FALSE(line()["applies"].get<bool>());  // not submitted
  ASSERT_TRUE(m.setProjectOutline({{"energy_plan", "submitted"}}));
  EXPECT_NE(line()["basis"].get<std::string>().find("適用ルート"), std::string::npos);  // no route yet
  const std::string site = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {12000, -2000, 0}, {12000, 9000, 0}, {-2000, 9000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
  ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "架空"}});
  EXPECT_EQ(line()["fee_yen"], 17000);  // 48 m2: under 200
  ok("set_energy_route", {{"route", "performance"}, {"region", 6}, {"source", "架空"}});
  EXPECT_EQ(line()["fee_yen"], 34000);
  EXPECT_NE(line()["basis"].get<std::string>().find("イ"), std::string::npos);
}

// Lane jointdraw1: the anchor bolts given through the command, kept with the document and said as given; a wrong one is refused.
TEST_F(PermitSmall, AnchorBoltsAreGivenThroughTheCommand) {
  EXPECT_NE(sbr::doc::anchorSpecOf(m.document()).holdWords().find("標準の例"), std::string::npos);
  ok("set_structural_specs", {{"anchor_embed_mm", 300}, {"anchor_washer", "W6.0×60"}, {"hold_down_dia_mm", 20}, {"hold_down_embed_mm", 480},
                              {"hold_down_offset_mm", 100}, {"source", "架空の仕様書"}});
  const auto given = sbr::doc::anchorSpecOf(m.document());
  EXPECT_EQ(given.sillEmbed, 300);
  EXPECT_EQ(given.washerWide, 60);
  EXPECT_NE(given.holdWords().find("M20・埋込み 480・柱の芯から 100（入力）"), std::string::npos) << given.holdWords();
  EXPECT_FALSE(call("set_structural_specs", {{"hold_down_dia_mm", 17}, {"source", "架空の仕様書"}}).value("ok", true));
  EXPECT_FALSE(call("set_structural_specs", {{"anchor_washer", "丸い座金"}, {"source", "架空の仕様書"}}).value("ok", true));
  EXPECT_EQ(sbr::doc::structuralSpecsOf(m.document()).holdDownEmbedMm, 480);
}
