// Lane lawsafe1, chapter "Energy" (docs/lanes/lawsafe1.md): what the 仕様基準 (平成28年国土交通省告示第266号) and the reference UA / ηAC
// (基準省令 第1条第1項第2号) read on the unsafe side, each on a house of the test's own. Every value is 「架空の値」.
#include <gtest/gtest.h>

#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
const char* kFake = "架空の値";

struct LawSafe1Energy : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json walls;
  std::string south, inner, slab, west, east;

  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static bool has(const std::string& s, const char* word) { return s.find(word) != std::string::npos; }

  // GL -500, 1FL 0, 2FL 3000. Walls 8000 x 6000, 3000 high, one inner wall at x 2000: a bedroom (west) and a living room (east);
  // two south openings 1600 x 1200; a floor. On a site, north 0.
  void house(const std::string& route, int region = 6) {
    ASSERT_TRUE(m.setLevels({{"", "GL", -500}, {"", "1FL", 0}, {"", "2FL", 3000}}));
    walls = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}})["ids"];
    south = walls[0].get<std::string>();
    inner = ok("create_wall", {{"points", {{2000, 0}, {2000, 6000}}}, {"thickness", 100}, {"height", 3000}})["ids"][0].get<std::string>();
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"count", 2}, {"width", 1600}, {"height", 1200}, {"sill", 900}});
    slab = ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 200}})["id"].get<std::string>();
    west = ok("create_room", {{"at", {1000, 3000}}, {"name", "寝室"}})["id"].get<std::string>();
    east = ok("create_room", {{"at", {5000, 3000}}, {"name", "居間"}})["id"].get<std::string>();
    const std::string site = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {14000, -2000, 0}, {14000, 10000, 0}, {-2000, 10000, 0}}}})["id"].get<std::string>();
    ok("set_site_boundary", {{"outline", site}, {"source", kFake}});
    ok("set_energy_route", {{"route", route}, {"region", region}, {"source", kFake}});
    ok("set_site_north", {{"angle", 0}, {"source", kFake}});
  }
  void insulate(const json& ids, const char* material, double thickness, double lambda) {
    ok("set_insulation", {{"ids", ids}, {"material", material}, {"thickness_mm", thickness}, {"conductivity", lambda}, {"placement", "fill"}, {"source", kFake}});
  }
  void insulateWallsAndFloor() {
    insulate(walls, "グラスウール", 105, 0.038);                  // R 2.76
    insulate(json::array({slab}), "押出法ポリスチレンフォーム", 65, 0.028);  // R 2.32
    ok("set_envelope_inputs", {{"items", {{{"id", slab}, {"method", "rigid"}}}}});
  }
  void windows(double u = 2.33) {
    ok("set_opening_fittings", {{"host", south}, {"fitting", {{"type", "sliding_double"}}}});
    ok("set_opening_performance", {{"host", south}, {"u_value", u}, {"solar_gain", 0.40}, {"source", kFake}});
  }
  std::string roof() {
    return ok("create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"kind", "gable"}, {"height", 3000}, {"pitch", 4}, {"eave", 600}})["id"].get<std::string>();
  }
  // The verdict of a row of the 設計内容説明書 / the checklist (both have the part second and the verdict fifth).
  static std::string verdict(const draw::Table& t, const std::string& part) {
    for (const auto& r : t.rows)
      if (r.size() > 4 && r[1] == part) return r[4];
    return "(no row)";
  }
  std::string statement(const std::string& part) { return verdict(doc::energyDesignStatement(m.document()), part); }
  std::string checklist(const std::string& part) { return verdict(doc::energySpecChecklist(m.document()), part); }
  std::string stage9(const std::string& item) {
    for (const json& r : ok("permit_checks", {{"stage", 9}}).value("rows", json::array()))
      if (r.value("item", std::string()) == item) return r.value("state", std::string());
    return "(no row)";
  }
};
}  // namespace

// E1. 告示266号 1(1): the whole 外皮. One room's ceiling insulated, the other's not: the roof went out of the envelope as a whole.
TEST_F(LawSafe1Energy, ARoomWithoutCeilingInsulationIsNotHiddenByAnother) {
  house("spec");
  insulateWallsAndFloor();
  roof();
  ok("set_room_finish", {{"id", west}, {"ceiling_height", 2400}});
  ok("set_room_finish", {{"id", east}, {"ceiling_height", 2400}});
  ok("make_ceilings", {{"rooms", {west, east}}});
  std::string over;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("room") && o.attributes.at("room") == east && o.attributes.count("kind") && o.attributes.at("kind") == "ceiling") over = o.id;
  ASSERT_FALSE(over.empty());
  insulate(json::array({over}), "グラスウール", 155, 0.038);  // R 4.08 >= 4.0
  EXPECT_NE(statement("天井"), "適");
  EXPECT_NE(checklist("天井"), "適");
  EXPECT_EQ(stage9("床・屋根の断熱"), "未入力");
}

// E2. 第四節 付録B.4: an eave over part of the width only counts as none (as the reference calculation does for "partial").
TEST_F(LawSafe1Energy, AShortEaveOverPartOfTheWindowGivesNoShade) {
  house("performance");
  insulateWallsAndFloor();
  windows();
  ok("set_envelope_inputs", {{"items", {{{"id", south}, {"index", 1}, {"frame", "wood_resin"}}, {{"id", south}, {"index", 2}, {"frame", "wood_resin"}}}}});
  double x = 0;
  for (const auto& r : doc::openingSchedule(m.document()).rows)
    if (r.host == south && r.index == 2) x = r.center.X() - 10;
  ASSERT_GT(x, 0);
  // 300 out, underside 2300: H 1400, 0.3 H = 420 > 300; over three of the five points.
  ok("create_slab", {{"outline", {{x, -400}, {x + 2000, -400}, {x + 2000, -100}, {x, -100}}}, {"top", 2400}, {"thickness", 100}});
  json window;
  const json in = ok("envelope_inputs");
  for (const json& p : in["parts"])
    if (p["part"] == "window" && p["index"] == 2) window = p;
  ASSERT_FALSE(window.is_null()) << in.dump();
  EXPECT_EQ(window["overhang"], "partial") << window.dump();
  const std::string xml = ok("energy_web_info")["xml"].get<std::string>();
  EXPECT_TRUE(has(xml, "HasShade=\"No\"")) << xml;
  EXPECT_FALSE(has(xml, "HasShade=\"Yes\"")) << xml;
}

// E3. A skylight is an opening of the 外皮: UA is not worked out while it is counted as an insulated roof.
TEST_F(LawSafe1Energy, ASkylightIsNotAnInsulatedRoof) {
  house("performance");
  insulateWallsAndFloor();
  windows();
  const std::string r = roof();
  insulate(json::array({r}), "フェノールフォーム", 90, 0.020);
  ASSERT_NE(ok("envelope_performance")["ua"]["status"], "not_evaluated");
  ok("add_roof_part", {{"kind", "skylight"}, {"roof", r}, {"at", {4000, 1200}}, {"width", 800}, {"length", 1000}});
  EXPECT_EQ(ok("envelope_performance")["ua"]["status"], "not_evaluated");
  EXPECT_FALSE(ok("energy_web_info")["can_send"].get<bool>());
}

// E3. 告示266号 1(3)イ: a skylight's U too.
TEST_F(LawSafe1Energy, ASkylightIsOnTheOpeningsOfTheSpecification) {
  house("spec");
  windows();
  const std::string r = roof();
  ASSERT_EQ(statement("窓：熱貫流率 U が最大の窓"), "適");
  ok("add_roof_part", {{"kind", "skylight"}, {"roof", r}, {"at", {4000, 1200}}, {"width", 800}, {"length", 1000}});
  EXPECT_NE(statement("窓：熱貫流率 U が最大の窓"), "適");
  EXPECT_NE(checklist("窓"), "適");
}

// E4. No roof and no ceiling in the model: not 「該当なし」 (which counts as met).
TEST_F(LawSafe1Energy, AHouseWithNoRoofIsNotOneThatNeedsNone) {
  house("spec");
  EXPECT_EQ(checklist("天井"), "未入力");
  EXPECT_EQ(statement("天井"), "未入力");
}

// E5. 告示266号 1(2)ロ(イ): a floor over the outside air 3.3 (fill, 5 to 7), not 2.2.
TEST_F(LawSafe1Energy, AnUpperFloorOverTheOutsideAirIsNotComparedAsAnother) {
  house("spec");
  insulateWallsAndFloor();
  ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 8000}, {0, 8000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}, {"base", 3000}});
  ok("create_room", {{"at", {4000, 4000}}, {"name", "子供室"}, {"base", 3000}});
  const std::string upper = ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 8000}, {0, 8000}}}, {"top", 3000}, {"thickness", 200}})["id"].get<std::string>();
  insulate(json::array({upper}), "押出法ポリスチレンフォーム", 65, 0.028);  // R 2.32
  EXPECT_NE(checklist("床（その他の部分）"), "適");
  bool open = false;
  for (const auto& r : doc::insulationSpecificationTable(m.document()).rows) open = open || (has(r[0], "床") && has(r[6], "要確認"));
  EXPECT_TRUE(open);
}

// E6. A wall to a garage given as the envelope: its door is one of the envelope's openings.
TEST_F(LawSafe1Energy, ADoorInAWallGivenAsTheEnvelopeIsCounted) {
  house("spec");
  windows();
  ok("place_openings", {{"host", inner}, {"face_normal", {1, 0, 0}}, {"count", 1}, {"width", 800}, {"height", 2000}, {"sill", 0}});
  ok("set_opening_fittings", {{"host", inner}, {"fitting", {{"type", "swing_single"}, {"hinge", "left"}, {"swing", "out"}}}});
  ok("set_envelope_inputs", {{"items", {{{"id", inner}, {"adjacent", "open"}}}}});
  int doors = 0;
  for (const auto& r : doc::openingSpecificationTable(m.document()).rows) doors += r[0] == "ドア";
  EXPECT_EQ(doors, 1);
}

// E7. An outer opening with no fitting stands on the table: the checklist and the statement read it too.
TEST_F(LawSafe1Energy, AnOuterOpeningWithoutAFittingIsNotPassedOver) {
  house("spec");
  ok("set_opening_fittings", {{"host", south}, {"openings", {1}}, {"fitting", {{"type", "sliding_double"}}}});
  ok("set_opening_performance", {{"host", south}, {"openings", {1}}, {"u_value", 2.33}, {"solar_gain", 0.40}, {"source", kFake}});
  EXPECT_NE(checklist("窓"), "適");
  EXPECT_NE(statement("窓：熱貫流率 U が最大の窓"), "適");
}

// E8. The U given for one fitting is not another fitting's: taken away with it (lane detailfix1; it was kept, 「要確認」).
TEST_F(LawSafe1Energy, APerformanceGivenForAnotherFittingIsSaid) {
  house("spec");
  windows();
  ASSERT_EQ(checklist("窓"), "適");
  ok("set_opening_fittings", {{"host", south}, {"fitting", {{"type", "swing_single"}, {"hinge", "left"}, {"swing", "out"}}}});
  EXPECT_EQ(checklist("窓"), "要確認");
  EXPECT_LT(doc::openingSchedule(m.document()).rows.at(0).uValue, 0);
}

// E9. U = 0 is no value (the spin box gives 0.00 one step from 未入力).
TEST_F(LawSafe1Energy, AZeroUIsNotAValue) {
  house("spec");
  ok("set_opening_fittings", {{"host", south}, {"fitting", {{"type", "sliding_double"}}}});
  EXPECT_FALSE(call("set_opening_performance", {{"host", south}, {"u_value", 0}, {"solar_gain", 0.4}, {"source", kFake}}).value("ok", true));
  EXPECT_NE(checklist("窓"), "適");
}

// E10. 告示266号 2(3)イ: a heat-exchange ventilator's figure is divided by its 有効換気量率 first.
TEST_F(LawSafe1Energy, AHeatExchangeVentilatorNeedsItsEffectiveRate) {
  house("spec");
  const auto of = [&](const char* value) {
    ok("set_equipment", {{"items", json::array({{{"kind", "ventilation"}, {"name", "熱交換型換気扇"}, {"value", value}}})}});
    return checklist("換気設備");
  };
  EXPECT_NE(of("比消費電力 0.28"), "適");
  EXPECT_NE(of("比消費電力 0.28 有効換気量率 0.85"), "適");  // 0.329
  EXPECT_EQ(of("比消費電力 0.24 有効換気量率 0.85"), "適");  // 0.282
}

// E11. 基準省令 第1条第1項第2号イ: for a 増築・改築 the envelope is shown by (2) only, not by UA / ηAC.
TEST_F(LawSafe1Energy, AnExtensionIsNotShownByUA) {
  house("performance");
  insulateWallsAndFloor();
  windows();
  const std::string r = roof();
  insulate(json::array({r}), "フェノールフォーム", 90, 0.020);
  ASSERT_EQ(stage9("外皮の参考計算（UA・ηAC）"), "参考値");
  ok("set_project_outline", {{"items", {{"work_kind", "extension"}}}});
  EXPECT_EQ(stage9("外皮の参考計算（UA・ηAC）"), "要確認");
}

// E12. R left as it was when the thickness was changed: the two disagree.
TEST_F(LawSafe1Energy, AResistanceThatIsNotThicknessOverLambdaIsSaid) {
  house("spec");
  ok("set_insulation", {{"ids", walls}, {"material", "グラスウール"}, {"thickness_mm", 50}, {"conductivity", 0.038}, {"resistance", 2.76},
                        {"placement", "fill"}, {"source", kFake}});  // 50 / 0.038 = 1.32 < 2.2
  EXPECT_EQ(checklist("壁"), "要確認");
}

// E13. 4.704 is over 4.7 (the statement read the value back from two decimals).
TEST_F(LawSafe1Energy, AUJustOverIsNotRoundedIn) {
  house("spec");
  windows(4.704);
  ASSERT_EQ(checklist("窓"), "不適");
  EXPECT_EQ(statement("窓：熱貫流率 U が最大の窓"), "不適");
}

// E14. Two walls both written R=2.20 (2.203 and 2.198): the short one is not lost in the first one's row.
TEST_F(LawSafe1Energy, AShortWallIsNotJoinedToOneThatMeets) {
  house("spec");
  insulate(json::array({walls[0], walls[1], walls[2]}), "グラスウール", 100, 0.0454);
  insulate(json::array({walls[3]}), "グラスウール", 100, 0.0455);
  EXPECT_EQ(checklist("壁"), "不適");
}

// E4. UA / ηAC of a house with no roof and no ceiling yet: not 「基準値以下」.
TEST_F(LawSafe1Energy, UaOfAHouseWithNoRoofIsNotEvaluated) {
  house("performance");
  insulateWallsAndFloor();
  windows();
  const json before = ok("envelope_performance");
  EXPECT_EQ(before["ua"]["status"], "not_evaluated");
  EXPECT_EQ(before["eta_ac"]["status"], "not_evaluated");
  EXPECT_TRUE(has(before["ua"]["missing"].dump(), "屋根・天井がまだ無い")) << before["ua"].dump();
  EXPECT_FALSE(has(before["ua"]["missing"].dump(), "床がまだ無い"));
  insulate(json::array({roof()}), "フェノールフォーム", 90, 0.020);
  EXPECT_EQ(ok("envelope_performance")["ua"]["status"], "meets");
}

// E8. The same on the performance route: no UA from the former fitting's figures (lane detailfix1).
TEST_F(LawSafe1Energy, UaFromAnotherFittingsFiguresIsToBeLookedAt) {
  house("performance");
  insulateWallsAndFloor();
  windows();
  insulate(json::array({roof()}), "フェノールフォーム", 90, 0.020);
  ASSERT_EQ(stage9("外皮の参考計算（UA・ηAC）"), "参考値");
  ok("set_opening_fittings", {{"host", south}, {"fitting", {{"type", "swing_single"}, {"hinge", "left"}, {"swing", "out"}}}});
  EXPECT_NE(ok("envelope_performance")["ua"]["status"], "meets");
  EXPECT_NE(stage9("外皮の参考計算（UA・ηAC）"), "参考値");
  windows();  // the first fitting and its figures again
  EXPECT_EQ(stage9("外皮の参考計算（UA・ηAC）"), "参考値");
}

// E12. The foundation's stems by the same reading (基礎壁 1.7 in region 6).
TEST_F(LawSafe1Energy, AStemsResistanceThatIsNotThicknessOverLambdaIsSaid) {
  house("spec");
  const std::string stem = ok("create_box", {{"origin", {-75, -75, -450}}, {"width", 150}, {"depth", 6150}, {"height", 350}})["id"].get<std::string>();
  ASSERT_TRUE(m.setAttributeValues("kind", {{stem, "foundation_stem"}}));
  const auto given = [&](double thickness) {
    ok("set_insulation", {{"ids", {stem}}, {"material", "押出法ポリスチレンフォーム"}, {"thickness_mm", thickness}, {"conductivity", 0.028}, {"resistance", 1.79},
                          {"placement", "outside"}, {"source", kFake}});
    return checklist("土間床等の外周部分の基礎壁（外気に接する部分）");
  };
  EXPECT_EQ(given(50), "適");      // 50 / 0.028 = 1.79
  EXPECT_EQ(given(25), "要確認");  // 0.89
}

// A finished house: what it said before.
TEST_F(LawSafe1Energy, AFinishedHouseSaysNoMoreThanBefore) {
  house("spec");
  insulateWallsAndFloor();
  windows();
  insulate(json::array({roof()}), "フェノールフォーム", 95, 0.020);  // R 4.75: 屋根（充填）4.6 以上
  for (const char* part : {"屋根", "壁", "床（その他の部分）", "窓"}) EXPECT_EQ(checklist(part), "適") << part;
  EXPECT_EQ(checklist("天井"), "該当なし");
  EXPECT_EQ(statement("天井"), "該当なし");
  EXPECT_EQ(statement("屋根"), "適");
  EXPECT_EQ(statement("窓：熱貫流率 U が最大の窓"), "適");
  EXPECT_EQ(stage9("床・屋根の断熱"), "入力済み");
}
