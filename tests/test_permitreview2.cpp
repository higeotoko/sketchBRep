// Lane permitreview2 (docs/lanes/permitreview2.md): what a plan examiner would have asked of the examples' 提出用 sheets, each on
// a house of the test's own.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <optional>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }

struct PermitReview2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  void levels() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 561}}}}});
  }
  std::string foundation(const char* type, double damp) {
    json args = {{"inputs", {{"x_bays", 8}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}};
    const json made = ok("generate_frame", args);
    // The outer walls: the sections write the ground's notes for a building, not for a bare frame.
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}, {0, 0}}}, {"thickness", 120}, {"base", 561}, {"height", 2700}});
    json inputs = {{"type", type}, {"frame", made.at("frame")}, {"top_z", 400}};
    if (damp > 0) inputs["damp_proof_thickness"] = damp;
    return ok("generate_foundation", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("foundation");
  }
  // The lines of a drawing's notes that start with `start`, one to a line.
  std::string notes(const draw::ViewSpec& spec, const std::string& start) {
    const auto view = draw::makeView(m.document(), spec);
    EXPECT_TRUE(view) << view.error();
    std::string out;
    if (view)
      for (const auto& n : view->calculationNotes)
        if (n.rfind(start, 0) == 0) out += n + "\n";
    return out;
  }
  std::string section() {
    draw::ViewSpec spec = draw::sectionView(gp_Pnt(3500, 1500, 0), gp_Dir(1, 0, 0));
    spec.heightDims = true;
    return notes(spec, "最下階の床の高さ");
  }
  std::string lawRow() {
    for (const auto& r : specificationLawRows(m.document()))
      if (r.size() > 2 && has(r[1], "防湿方法")) return r[2];
    return {};
  }

  // K and LD, 1FL of two storeys, a wall with one opening (`door`: a hinged door in it) between them.
  std::string wall;
  void kitchenHouse(bool door) {
    ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 3000}}}}});
    ok("set_project_outline", {{"items", {{"main_use", "一戸建ての住宅"}}}});
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 120}, {"height", 2700}});
    wall = ok("create_wall", {{"points", {{3000, 0}, {3000, 5000}}}, {"thickness", 120}, {"height", 2700}})["ids"][0];
    ok("place_openings", {{"host", wall}, {"face_normal", {1, 0, 0}}, {"count", 1}, {"width", 900}, {"height", 2000}, {"sill", 0}});
    if (door) ok("set_opening_fittings", {{"host", wall}, {"fitting", {{"type", "swing_single"}}}});
    const std::string k = ok("create_room", {{"at", {1500, 2500}}, {"name", "台所"}})["id"];
    const std::string ld = ok("create_room", {{"at", {5500, 2500}}, {"name", "居間"}})["id"];
    kitchen = k, living = ld;
    ASSERT_TRUE(m.placeDevice("cooking_appliance", gp_Pnt(1500, 1500, 850), std::nullopt, "ガスこんろ"));
    ok("set_interior_materials", {{"items", {{{"name", "クロス"}, {"class", "exempt"}, {"fire", "quasi_noncombustible"}, {"source", "架空"}},
                                             {{"name", "板"}, {"class", "exempt"}, {"fire", "none"}, {"source", "架空"}}}}});
    ok("set_room_finish", {{"id", k}, {"wall", "クロス"}, {"ceiling", "クロス"}});
  }
  std::string kitchen, living;
  void livingFinish(const char* wallFinish) { ok("set_room_finish", {{"id", living}, {"wall", wallFinish}, {"ceiling", "クロス"}}); }
};
}  // namespace

// 例題E・F・N (規則第1条の3 表二（十六）「二面以上の断面図」：最下階の居室の床の高さ及び防湿方法・換気孔・ねずみよけ): the sections
// had none of them, and the 仕様表's row 「床の高さ・防湿方法」 did not say the 防湿コンクリート.
TEST_F(PermitReview2, TheSectionsSayTheFloorsHeightAndItsDampProofing) {
  levels();
  EXPECT_EQ(underfloorSectionNote(m.document()), "");  // no foundation yet: nothing to say
  foundation("strip", 60);
  ok("set_structural_specs", {{"underfloor_vent", "packing"}, {"packing_cm2_per_m", 75}, {"rodent_guard", true}, {"source", "架空の仕様書"}});
  const std::string text = section();
  EXPECT_TRUE(has(text, "GL から 561 mm")) << text;
  EXPECT_TRUE(has(text, "防湿コンクリート（土間） 60 mm")) << text;
  EXPECT_TRUE(has(text, "基礎パッキン 有効換気面積 75")) << text;
  EXPECT_TRUE(has(text, "ねずみの侵入を防ぐ設備あり")) << text;
  EXPECT_TRUE(has(text, "位置：外壁の下の土台と基礎の間")) << text;
  EXPECT_FALSE(has(text, "伏図")) << text;  // the 提出用 set may leave the framing plans out
  EXPECT_FALSE(has(text, "未入力")) << text;
  EXPECT_TRUE(has(lawRow(), "防湿コンクリート（土間） 60 mm")) << lawRow();
  ok("set_structural_specs", {{"underfloor_vent", "vents"}, {"vent_spacing_mm", 4000}, {"vent_area_cm2", 300}, {"rodent_guard", true}, {"source", "架空の仕様書"}});
  EXPECT_TRUE(has(section(), "換気孔 4000 mm ごと")) << section();
  EXPECT_TRUE(has(section(), "位置：外壁の下の基礎の立上り")) << section();
}

TEST_F(PermitReview2, WhatIsNotGivenUnderTheFloorIsSaidSo) {
  levels();
  foundation("strip", 0);
  const std::string text = section();
  EXPECT_TRUE(has(text, "床下の防湿方法 未入力")) << text;
  EXPECT_TRUE(has(text, "換気孔・ねずみよけ 未入力")) << text;
  EXPECT_FALSE(has(lawRow(), "防湿コンクリート")) << lawRow();
}

TEST_F(PermitReview2, AMatCoversTheGroundUnderTheFloor) {
  levels();
  foundation("mat", 0);
  const std::string text = section();
  EXPECT_TRUE(has(text, "べた基礎のコンクリートで覆う")) << text;
  EXPECT_FALSE(has(text, "未入力")) << text;
}

// 例題H: 「擁壁：なし」 alone on the 地盤面算出表's plan beside the 配置図's 「擁壁：なし　がけ：高さ 2.1 m…」.
TEST_F(PermitReview2, TheCliffIsOnBothOfTheSitesPlans) {
  levels();
  ok("create_wall", {{"points", {{1000, 1000}, {9000, 1000}, {9000, 7000}, {1000, 7000}, {1000, 1000}}}, {"thickness", 120}, {"height", 2700}});
  const std::string site = ok("create_polygon", {{"points", {{0, 0, 0}, {14000, 0, 0}, {14000, 12000, 0}, {0, 12000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
  draw::ViewSpec ground = draw::sitePlanView();
  ground.title = "地盤面算出表";
  EXPECT_EQ(notes(ground, "がけ"), "");
  ok("set_site_ordinance", {{"cliff", {{"is", "yes"}, {"height_mm", 2100}, {"side", "above"}, {"place", "南の隣地との境"}}}});
  EXPECT_EQ(notes(ground, "がけ"), notes(draw::sitePlanView(), "がけ"));
  EXPECT_TRUE(has(notes(ground, "がけ"), "高さ 2.1 m、位置 南の隣地との境")) << notes(ground, "がけ");
}

// 例題H: the kitchen 「準不燃」, the 食堂・居間 over an opening without a door 「対象外」, and no word of the two as one room.
TEST_F(PermitReview2, ARoomOpenToTheKitchenWithoutADoorIsLookedAtToo) {
  kitchenHouse(false);
  EXPECT_EQ(roomsThroughDoorlessOpenings(m.document(), kitchen), std::vector<ObjectId>{living});
  livingFinish("クロス");
  PermitCheck c = interiorFireCheck(m.document());
  EXPECT_EQ(c.state, "参考値内") << c.details;
  EXPECT_TRUE(has(c.details, "戸の無い開口でつながる「居間」も一つの室と見る扱いなら：壁 クロス")) << c.details;
  // The schedule keeps 「対象外」 for it and says why.
  const draw::Table t = scheduleTable(m.document(), 3);
  std::string all;
  for (const auto& n : t.notes) all += n + "\n";
  EXPECT_TRUE(has(all, "「居間」は、火を使用する室「台所」と戸の無い開口でつながります")) << all;
  livingFinish("板");
  c = interiorFireCheck(m.document());
  EXPECT_EQ(c.state, "要確認") << c.details;  // never a pass, nor out of the rule: asked where it is filed
}

TEST_F(PermitReview2, ARoomBehindADoorIsNotPartOfTheKitchen) {
  kitchenHouse(true);
  livingFinish("板");
  EXPECT_TRUE(roomsThroughDoorlessOpenings(m.document(), kitchen).empty());
  const PermitCheck c = interiorFireCheck(m.document());
  EXPECT_EQ(c.state, "参考値内") << c.details;
  EXPECT_FALSE(has(c.details, "戸の無い開口")) << c.details;
}
