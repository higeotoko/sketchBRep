// Lane houses6b (docs/lanes/houses6b.md): what two made-up houses (a snow country house, a big hip roof with a garage in it)
// brought out, each on a small model. Every figure here is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <Bnd_Box.hxx>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/MemberCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetailSheets.h"
#include "sbr/doc/ShadowRegulation.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910.0;
struct Houses6b : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  static json asked(api::CommandApi& to, const std::string& command, const json& args) {
    return json::parse(to.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = asked(api, command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
  json frame(const json& inputs, bool preview = false) {
    json args = {{"inputs", inputs}, {"preview", preview}};
    if (!preview) args["expected_revision"] = m.history().revision();
    return ok("generate_frame", args);
  }
  std::optional<PermitCheck> row(int stage, const std::string& part) const {
    for (const PermitCheck& c : permitChecks(m.document(), stage))
      if (has(c.item, part)) return c;
    return std::nullopt;
  }
  static std::string warning(const json& made, const std::string& part) {
    const json list = made.value("warnings", json::array());
    for (const auto& w : list)
      if (w.is_string() && has(w.get<std::string>(), part)) return w;
    return {};
  }
};
}  // namespace

// C-1: the first floor's layers all given by hand on a 1FL that is held: they were short of room and the answer said 0 mm short.
TEST_F(Houses6b, FloorLayersThatDoNotFitUnderTheFirstFloorAreSaid) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 560}}}}});
  const json inputs = {{"x_bays", 4}, {"y_bays", 4}, {"storeys", 1}, {"foundation_top", 350}, {"levels", {{"gl", 0}, {"first_fl", 560}}}, {"first_floor_system", "joistless"}, {"finish_thickness", 12}};
  json tight = inputs;
  tight["first_floor_board"] = 24;
  const json made = frame(tight, true);  // 350 + 20 + 105 + 28 + 12 = 515: under the 560
  EXPECT_NEAR(made.at("floor_buildup").value("shortfall_mm", -1.0), 0.0, 1e-9) << made.at("floor_buildup").dump();
  EXPECT_TRUE(warning(made, "1 階の床の層").empty()) << made.at("warnings").dump();
  tight["foundation_top"] = 415;  // 20 mm short
  const json over = frame(tight, true);
  EXPECT_GT(over.at("floor_buildup").value("shortfall_mm", 0.0), 0.5) << over.at("floor_buildup").dump();
  EXPECT_FALSE(warning(over, "1 階の床の層").empty()) << over.at("warnings").dump();
  // A board that a joistless floor has not is said, not dropped in silence.
  tight["first_floor_board"] = 12;
  EXPECT_FALSE(warning(frame(tight, true), "根太レスの 1 階の床には使いません").empty());
}

// C-2: 告示第1347号 第1第3項四号・第4項一号: 「凍結深度よりも深いもの」: the same depth is not deeper.
TEST_F(Houses6b, AFoundationAsDeepAsTheFrostIsNotDeeper) {
  const json made = frame({{"x_bays", 4}, {"y_bays", 4}, {"storeys", 1}});
  json args = {{"inputs", {{"type", "strip"}, {"frame", made.at("frame")}}}, {"preview", false}, {"expected_revision", m.history().revision()}};
  ok("generate_foundation", args);
  const auto resultOf = [&](double frost) {
    ok("set_foundation_ground", {{"frost_depth_mm", frost}, {"source", "架空"}});
    const json table = ok("foundation_ground_table");
    for (const auto& r : table.at("rows"))
      if (has(r.dump(), "凍結深度との比較")) return r;
    return json();
  };
  const json first = resultOf(1);
  ASSERT_FALSE(first.is_null());
  EXPECT_TRUE(has(first.dump(), "規定内")) << first.dump();
  // The depth itself, read back from the row's own words ("700 mm").
  double depth = 0;
  for (int mm = 100; mm <= 1500 && depth == 0; mm += 5) {
    const std::string a = std::to_string(mm) + " mm", b = std::to_string(mm / 1000) + "," + std::string(3 - std::to_string(mm % 1000).size(), '0') + std::to_string(mm % 1000) + " mm";
    if (has(first.dump(), "\"" + a) || (mm >= 1000 && has(first.dump(), "\"" + b))) depth = mm;
  }
  ASSERT_GT(depth, 0) << first.dump();
  EXPECT_TRUE(has(resultOf(depth).dump(), "規定外"));
  EXPECT_TRUE(has(resultOf(depth - 1).dump(), "規定内"));
}

// C-3: in a 多雪区域 the beams' G + P is not all of the long-term: said, and never 「参考値内」 alone.
TEST_F(Houses6b, SnowNotInTheBeamsCheckIsSaid) {
  frame({{"x_bays", 6}, {"y_bays", 6}, {"storeys", 2}, {"roof", "gable"}});
  EXPECT_TRUE(snowNotCounted(m.document()).empty());
  EXPECT_FALSE(has(ok("check_beams").at("notice"), "積雪荷重は入っていません"));
  EXPECT_FALSE(row(1, "積雪"));
  ok("set_member_check", {{"snow", {{"region", "heavy"}, {"depth_cm", 200}, {"unit_n_m2_cm", 30}, {"source", "架空"}}}});
  EXPECT_TRUE(has(ok("check_beams").at("notice"), "積雪荷重は入っていません"));
  const auto beams = row(8, "横架材の検討（全部");
  ASSERT_TRUE(beams);
  EXPECT_NE(beams->state, "参考値内");
  EXPECT_TRUE(beams->attention);
  EXPECT_TRUE(has(beams->details, "0.7S")) << beams->details.substr(0, 600);
  // The depth given is told where no region's data has one.
  std::optional<PermitCheck> snow;
  for (int stage = 1; stage <= 12 && !snow; ++stage) snow = row(stage, "積雪");
  ASSERT_TRUE(snow);
  EXPECT_EQ(snow->state, "入力済み") << snow->details;
  EXPECT_TRUE(has(snow->details, "200 cm")) << snow->details;
}

// D-1: opened again, the beams have the loads they had. A roof cell half way between two 母屋 went to the one a rounding made nearer.
TEST_F(Houses6b, TheBeamsLoadsAreTheSameAfterTheFileIsOpenedAgain) {
  const json out = {{0, 0}, {10 * M, 0}, {10 * M, 7 * M}, {0, 7 * M}};
  json loop = out;
  loop.push_back(out[0]);
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 560}}}}});
  ok("create_wall", {{"points", loop}, {"type", "exterior_siding"}, {"base", 560}, {"height", 2900}});
  const std::string roof = ok("create_roof", {{"outline", out}, {"kind", "hip"}, {"height", 3460}, {"pitch", 4}, {"eave", 600}}).at("id");
  ok("set_roof_type", {{"ids", {roof}}, {"type", "slate"}});
  ok("generate_frame", {{"from_walls", true}, {"inputs", {{"roof", "gable"}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  const json wall = {{"n_m2", 200}, {"source", "計算テストの仮の値"}};
  ok("set_load_inputs", {{"parts", {{"roof:slate", {{"row", "roof_thick_slate"}}}, {"wall_out:exterior_siding", wall}, {"wall_in:exterior_siding", wall},
                                    {"ceiling", {{"row", "ceiling_board"}}}, {"floor", {{"row", "floor_board"}}}}}});
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}}}}}});
  const json before = ok("check_beams");
  ASSERT_FALSE(before.at("beams").empty());
  const std::string path = testing::TempDir() + "houses6b_reopen.sbr";
  ASSERT_TRUE(m.save(path));
  Modeler again;
  ASSERT_TRUE(again.load(path));
  api::CommandApi other{again};
  ASSERT_GT(before.at("counts").value("within", 0) + before.at("counts").value("over", 0), 20);  // with loads, all of them
  const json after = asked(other, "check_beams", json::object()).at("result");
  ASSERT_EQ(after.at("beams").size(), before.at("beams").size());
  for (std::size_t i = 0; i < before.at("beams").size(); ++i) {
    const json a = before.at("beams")[i].at("spans"), b = after.at("beams")[i].at("spans");
    ASSERT_EQ(a.size(), b.size());
    for (std::size_t k = 0; k < a.size(); ++k) EXPECT_EQ(a[k].value("load_kn", -1.0), b[k].value("load_kn", -1.0)) << i << "/" << k;
  }
}
// D-3: the opening for a garage's shutter (no fitting) stands on the garage's floor as a door does, and is back at the FL without it.
TEST_F(Houses6b, AnOpeningWithNoFittingStandsOnTheEarthFloor) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 560}}}}});
  ok("create_wall", {{"points", {{0, 0}, {4 * M, 0}, {4 * M, 6 * M}, {0, 6 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 560}, {"height", 2800}});
  std::string wall;  // the south one
  for (const Object& o : m.document().objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "wall") continue;
    const Bnd_Box b = m.document().worldBounds(o);
    if (b.CornerMin().Y() < 1 && b.CornerMax().X() - b.CornerMin().X() > 3 * M && (wall.empty() || b.CornerMax().Y() < 1000)) wall = o.id;
  }
  ASSERT_FALSE(wall.empty());
  ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"at", {2 * M, 0, 1560}}, {"width", 2700}, {"height", 2200}, {"sill", 0}});
  const std::string room = ok("create_room", {{"at", {2 * M, 3 * M}}, {"base", 560}, {"name", "車庫"}}).at("id");
  const auto bottom = [&] { return m.openings(wall).value().at(0).bottom; };
  ASSERT_NEAR(bottom(), 560, 1e-6);
  const json r = ok("make_earth_floor", {{"room", room}, {"floor_offset", -460}});
  EXPECT_EQ(r.at("doors_lowered"), 1) << r.dump();
  EXPECT_NEAR(bottom(), 100, 1e-6);
  EXPECT_NEAR(m.openings(wall).value().at(0).height, 2200, 1e-6);
  EXPECT_TRUE(has(r.at("notes").dump(), "開口")) << r.at("notes").dump();
  ok("remove_earth_floor", {{"room", room}});
  EXPECT_NEAR(bottom(), 560, 1e-6);
}

// D-4: 令第128条の4第1項第二号 has no storey in it: a one-storey house with a garage is not 「対象外」 alone.
TEST_F(Houses6b, AGarageInAOneStoreyHouseIsAskedAboutItsLining) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 560}}}}});
  ASSERT_TRUE(m.setProjectOutline({{"main_use", "一戸建ての住宅"}}));
  ok("create_wall", {{"points", {{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 560}, {"height", 2800}});
  const std::string room = ok("create_room", {{"at", {2 * M, 3 * M}}, {"base", 560}, {"name", "居間"}}).at("id");
  EXPECT_EQ(interiorFireCheck(m.document()).state, "対象外");
  ok("set_room_finish", {{"id", room}, {"ratio_part", "garage"}});
  const PermitCheck c = interiorFireCheck(m.document());
  EXPECT_EQ(c.state, "要確認");
  EXPECT_TRUE(c.attention);
  EXPECT_TRUE(has(c.details, "令第128条の4第1項第二号")) << c.details;
  EXPECT_TRUE(has(c.details, "仕上げ未入力")) << c.details;
}

// D-5: the neighbours' sides given with the ground's heights at their ends are the outline's sides.
TEST_F(Houses6b, ANeighboursSideIsMatchedInPlan) {
  ok("set_site_boundary", {{"points", {{0, 0}, {12000, 0}, {12000, 14000}, {0, 14000}}}, {"source", "架空の測量図"}});
  const auto geometry = m.document().siteBoundaryGeometry(m.document().settings().siteBoundary->outline);
  ASSERT_TRUE(geometry);
  const auto edge = geometry->matchEdge(gp_Pnt(12000, 0, 0), gp_Pnt(12000, 14000, -1200));
  ASSERT_TRUE(edge);
  EXPECT_NEAR((*edge)[1].Z(), geometry->vertices[2].Z(), 1e-9);  // the outline's own points come back
  EXPECT_FALSE(geometry->matchEdge(gp_Pnt(12000, 0, 0), gp_Pnt(12000, 13000, 0)));
}

// C-4: deep footings (a frost depth) took the 防湿コンクリート on them far under the ground, and nothing said it. It can be laid
// higher, on a fill, and the sheet's note says which.
TEST_F(Houses6b, TheDampProofSlabOverDeepFootingsIsSaidAndCanBeRaised) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 561}}}}});
  const json made = frame({{"x_bays", 8}, {"y_bays", 4}, {"storeys", 1}, {"interior_sills", json::array({{{"from", {0, 2}}, {"to", {8, 2}}}})}});
  json inputs = {{"type", "strip"}, {"frame", made.at("frame")}, {"top_z", 400}, {"stem_height", 1000}, {"damp_proof_thickness", 60}};
  const auto generate = [&](const json& change, const json& replace = json()) {
    json args = {{"inputs", change}, {"preview", false}, {"expected_revision", m.history().revision()}};
    if (!replace.is_null()) args["replace"] = replace;
    return ok("generate_foundation", args);
  };
  const auto top = [&](const json& r, const char* kind) {
    double x0, y0, z0, x1, y1, z1;
    const Object* o = m.document().find(r.at("quantities").at(kind).at("ids").at(0).get<std::string>());
    m.document().worldBounds(*o).Get(x0, y0, z0, x1, y1, z1);
    return z1;
  };
  const json deep = generate(inputs);
  EXPECT_NEAR(top(deep, "foundation_damp_proof"), -540, 1.0);
  EXPECT_TRUE(has(deep.at("warnings").dump(), "GL より 540 mm 低く")) << deep.at("warnings").dump();
  EXPECT_FALSE(deep.at("quantities").contains("foundation_earth_fill"));
  ASSERT_FALSE(deep.value("auto_passages", json::array()).empty()) << deep.dump().substr(0, 900);
  const json raised = generate({{"damp_proof_top_z", 50}}, deep.at("foundation"));
  EXPECT_NEAR(top(raised, "foundation_damp_proof"), 50, 1.0);
  EXPECT_NEAR(top(raised, "foundation_earth_fill"), -10, 1.0);
  EXPECT_FALSE(has(raised.at("warnings").dump(), "低く")) << raised.at("warnings").dump();
  EXPECT_FALSE(has(raised.at("warnings").dump(), "ふさがります")) << raised.at("warnings").dump();
  // The section names the fill, cut in the concrete's grey.
  const auto cutWords = [&] {
    draw::View cut;
    cut.spec.frame = gp_Ax3(gp_Pnt(3.5 * M, 0, 0), gp_Dir(1, 0, 0), gp_Dir(0, 1, 0));
    std::string all;
    for (const auto& k : sectionDetailMarks(m.document(), cut)) all += k.text + "\n";
    return all;
  };
  EXPECT_TRUE(has(cutWords(), "防湿コンクリート（土間） 60（下は埋め戻し）")) << cutWords();
  // Up over the lower edge of the passages (330 down from the stems' top at 400): told, not silent.
  const json high = generate({{"damp_proof_top_z", 150}}, raised.at("foundation"));
  EXPECT_TRUE(has(high.at("warnings").dump(), "ふさがります")) << high.at("warnings").dump();
  // The slab taken out takes its height with it.
  const json none = generate({{"damp_proof_thickness", nullptr}}, high.at("foundation"));
  EXPECT_FALSE(none.at("quantities").contains("foundation_damp_proof"));
  EXPECT_FALSE(none.at("quantities").contains("foundation_earth_fill"));
}

// D-8: the wall between a house and its lean-to, fitted to the main roof and then to the lean-to's, stood up through the main
// roof to its ridge's height.
TEST_F(Houses6b, AWallBetweenAHouseAndItsLeanToStaysUnderTheMainRoof) {
  constexpr double base = 561, plate = 3561;
  const json walls = ok("create_wall", {{"points", {{0, 6 * M}, {10 * M, 6 * M}}}, {"type", "interior_board"}, {"base", base}, {"height", plate - base}});
  std::string wall;
  for (const Object& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "wall") wall = o.id;
  ASSERT_FALSE(wall.empty()) << walls.dump();
  const std::string main = ok("create_roof", {{"outline", {{0, 0}, {10 * M, 0}, {10 * M, 6 * M}, {0, 6 * M}}}, {"kind", "hip"}, {"height", plate}, {"pitch", 4}, {"eave", 600}}).at("id");
  const std::string lean = ok("create_roof", {{"outline", {{0, 6 * M}, {10 * M, 6 * M}, {10 * M, 8 * M}, {0, 8 * M}}}, {"kind", "shed"}, {"fall", {0, 1}},
                                              {"wall_sides", {0}}, {"height", base + 2200}, {"pitch", 1.5}, {"eave", 450}}).at("id");
  const auto top = [&] {
    double x0, y0, z0, x1, y1, z1;
    m.document().worldBounds(*m.document().find(wall)).Get(x0, y0, z0, x1, y1, z1);
    return z1;
  };
  ok("fit_walls_to_roof", {{"roof", main}});
  EXPECT_LT(top(), plate + 100);
  EXPECT_TRUE(m.wallsUnderRoof(lean).empty());  // the main roof's
  ok("fit_walls_to_roof", {{"roof", lean}, {"walls", {wall}}});  // named: still not up through the main roof
  EXPECT_LT(top(), plate + 100);
  EXPECT_EQ(m.wallsUnderRoof(main).size(), 1u);  // and the main roof takes it back
}

// C-5: the h of the period typed into the wall quantity (T = h x 0.03) was printed beside elevations that said another 最高の高さ.
TEST_F(Houses6b, AWallQuantityHeightThatIsNotTheModelsIsTold) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
  ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 500}});
  ok("create_roof", {{"outline", {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}}}, {"kind", "gable"}, {"height", 3200}, {"pitch", 4}, {"eave", 600}});
  const auto measured = shadowMeasure(m.document());
  ASSERT_TRUE(measured.known && measured.heightMm);
  const auto said = [&](double h) {
    ok("set_wall_calculation", {{"inputs", {{"height_m", h}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮の値"},
                                             {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 19.87}, {"weight_kn", 50}, {"wind_x_m2", 5}, {"wind_y_m2", 5},
                                                          {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}}}},
                                             {"walls", json::array({{{"id", "a"}, {"floor", "1"}, {"direction", "X"}, {"spec", "brace_45x90"}, {"start", {0, 0}}, {"end", {M, 0}},
                                                                     {"height_mm", 2700}, {"verified", true}}})}}}});
    return ok("check_wall_quantity").dump();
  };
  const double right = *measured.heightMm / 1000;
  EXPECT_FALSE(has(said(right), "モデルの最高の高さは")) << said(right);
  const std::string wrong = said(right - 0.27);
  EXPECT_TRUE(has(wrong, "モデルの最高の高さは")) << wrong;
}
