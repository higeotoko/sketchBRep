// Lane structload2 (docs/lanes/structurecalc.md): the upper floors of the model against what the beams, the columns and the foundation were
// given of them, and the 妻 that is not drawn the same in every chapter. The houses and the values are made up here.
#include <gtest/gtest.h>

#include <cmath>
#include <gp.hxx>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PostCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct StructLoad2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static json rect(double x0, double y0, double x1, double y1) { return json::array({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}); }
  void member(const char* role, gp_Pnt a, gp_Pnt b, double width = 120, double depth = 120) {
    Modeler::MemberSpec s;
    s.start = a, s.end = b, s.section.width = width, s.section.depth = depth, s.role = role, s.materialClass = "timber";
    if (std::abs(a.Z() - b.Z()) < 1e-6) s.up = gp::DZ(), s.anchor.up = 1;
    const auto made = m.createMember(s);
    ASSERT_TRUE(made) << made.error();
  }
  // Four columns, a ring of beams 3,640 x 3,640 with their tops at 3,300, a 床梁 in the middle along Y.
  void bay() {
    ok("set_levels", {{"levels", json::array({json{{"name", "1FL"}, {"elevation", 600}}, json{{"name", "2FL"}, {"elevation", 3324}}})}});
    const double w = 3640;
    for (const double y : {0.0, w}) {
      member("sill", {0, y, 540}, {w, y, 540});
      member("rim_beam", {0, y, 3300}, {w, y, 3300}, 120, 300);
      for (const double x : {0.0, w}) member("column", {x, y, 540}, {x, y, 3000}, 120, 120);
    }
    for (const double x : {0.0, w}) member("rim_beam", {x, 60, 3300}, {x, w - 60, 3300}, 120, 300);
    member("floor_beam", {w / 2, 60, 3300}, {w / 2, w - 60, 3300}, 120, 300);
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor_upper", {{"row", "floor_board"}}}}}});
  }
  void slab(const json& outline, double top) { ok("create_slab", {{"outline", outline}, {"thickness", 24}, {"top", top}}); }
  json posts() { return json::parse(postChecks(m.document())); }
  static bool says(const json& list, const char* words) { return list.dump().find(words) != std::string::npos; }
};
}  // namespace

// The floor's area x the live load of 令第85条 is what comes to the feet of the columns.
TEST_F(StructLoad2, TheWholeFloorComesToTheFeet) {
  bay();
  slab(rect(0, 0, 3640, 3640), 3324);
  const json balance = posts().at("balance");
  EXPECT_TRUE(balance.at("ok").get<bool>());
  EXPECT_TRUE(balance.at("floor").at("balanced").get<bool>()) << balance.dump();
  EXPECT_NEAR(balance.at("floor").at("floor_m2").get<double>(), 3.64 * 3.64, 0.3);
  EXPECT_EQ(balance.at("floor").at("twice_m2").get<double>(), 0) << balance.dump();
  EXPECT_NEAR(balance.at("arrived_p_kn").get<double>(), 3.64 * 3.64 * 1.3, 0.02);
}

// A floor 700 mm over the beams' tops is on none of them: it came to no column, and applied = arrived all the same.
TEST_F(StructLoad2, AFloorOnNoBeamLeavesTheColumnsUnjudged) {
  bay();
  slab(rect(0, 0, 1820, 3640), 3324);
  slab(rect(1820, 0, 3640, 3640), 4000);
  const json r = posts(), floor = r.at("balance").at("floor");
  EXPECT_TRUE(r.at("balance").at("ok").get<bool>());
  EXPECT_FALSE(floor.at("balanced").get<bool>());
  EXPECT_NEAR(floor.at("short_m2").get<double>(), 1.82 * 3.64, 0.4) << floor.dump();
  for (const auto& c : r.at("columns")) {
    EXPECT_NE(c.at("status"), "within");
    EXPECT_TRUE(says(c.at("missing"), "どの梁にも載っていない床")) << c.at("missing");
  }
}

// A 下屋's or a skipped floor lower than the level: beams of its own hold it, so it is on them and nothing is told.
TEST_F(StructLoad2, ALowerFloorOnItsOwnBeamsIsCountedOnce) {
  bay();
  slab(rect(0, 0, 3640, 3640), 3324);
  for (const double y : {4550.0, 6370.0}) {
    member("rim_beam", {0, y, 2700}, {3640, y, 2700}, 120, 300);
    for (const double x : {0.0, 3640.0}) member("column", {x, y, 540}, {x, y, 2400}, 120, 120);
  }
  slab(rect(0, 4550, 3640, 6370), 2724);
  const json balance = posts().at("balance");
  EXPECT_TRUE(balance.at("floor").at("balanced").get<bool>()) << balance.dump();
  EXPECT_NEAR(balance.at("arrived_p_kn").get<double>(), (3.64 * 3.64 + 3.64 * 1.82) * 1.3, 0.05);
}

namespace {
struct StructLoad2House : StructLoad2 {
  static constexpr double M = 910;
  double fl1 = 0, fl2 = 0, eave = 0;
  std::string roof;
  // 7.28 x 5.46 m, two storeys, a gable roof 4/10 (ridge along X), the walls drawn to the eaves.
  void house() {
    const json first = ok("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    const auto level = [&](const char* key) {
      for (const auto& l : m.levels())
        if (l.id == first.at("levels").at(key).get<std::string>()) return l.elevation;
      return 0.0;
    };
    fl1 = level("first_fl"), fl2 = level("second_fl"), eave = level("eave_top");
    roof = ok("create_roof", {{"outline", rect(0, 0, 8 * M, 6 * M)}, {"kind", "gable"}, {"height", eave}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}}).at("id");
    ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
    json ring = rect(0, 0, 8 * M, 6 * M);
    ring.push_back(json::array({0, 0}));
    ok("create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", fl2 - fl1}, {"base", fl1}});
    ok("create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", eave - fl2}, {"base", fl2}});
    const std::string frame = ok("generate_frame", {{"replace", first.at("frame")}, {"preview", false}, {"expected_revision", m.history().revision()}}).at("frame");
    ok("generate_foundation", {{"inputs", {{"frame", frame}, {"type", "mat"}, {"slab_thickness", 150}, {"stem_width", 150}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor", {{"row", "floor_board"}}}, {"floor_upper", {{"row", "floor_board"}}},
                                      {"floor_beam_upper", {{"row", "floor_beam_4m"}}}, {"wall_in:exterior_lath_mortar", {{"row", "wall_board"}}}}}});
  }
  std::vector<SeismicStorey> storeys() const { return {{"1", "1FL", fl1, 39.75}, {"2", "2FL", fl2, 39.75}}; }
  void takeOut() {  // the 2nd floor's boards past y 3,640
    std::vector<std::string> boards;
    for (const auto& o : m.document().objects())
      if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "floor_sheathing" && m.document().worldBounds(o).CornerMax().Y() > 4 * M) boards.push_back(o.id);
    ASSERT_FALSE(boards.empty());
    ok("delete", {{"ids", boards}});
  }
  double foundation(const char* words, const char* key) {
    double sum = 0;
    const json r = ok("foundation_pressure");
    for (const auto& w : r.at("weights"))
      if (says(w.at("name"), words)) sum += w.at(key).get<double>();
    return sum;
  }
};
}  // namespace

// The triangles of the two 妻: 5.46 x 1.092 / 2 each. In the 地震力, on the beams' way to the columns and in the foundation the same.
TEST_F(StructLoad2House, TheGableNotDrawnIsTheSameInEveryChapter) {
  house();
  double m2 = 0;
  for (const auto& w : wallsUnderRoofs(m.document(), storeys())) m2 += w.areaM2;
  EXPECT_NEAR(m2, 5.46 * 1.092, 0.25);
  double shares = 0;
  for (const auto& s : seismicWallShares(m.document(), storeys()))
    if (s.undrawn) shares += s.areaM2;
  EXPECT_NEAR(shares, m2, 1e-6);
  double seismic = 0, unit = 0;
  const json base = json::parse(seismicStoreyLoads(m.document(), storeys()));
  for (const auto& p : base.at("storeys").at(1).at("parts"))
    if (says(p.at("part"), "描いていない妻の壁")) seismic += p.at("kn").get<double>(), unit = p.at("unit_n_m2");
  EXPECT_NEAR(seismic, m2 * unit / 1000, 0.01);
  EXPECT_NEAR(foundation("描いていない妻の壁", "dead_kn"), seismic, 0.01);
  const double before = posts().at("balance").at("applied_g_kn");
  ok("fit_walls_to_roof", {{"roof", roof}});  // drawn: the walls' own weight now, not twice
  double after = 0;
  for (const auto& w : wallsUnderRoofs(m.document(), storeys())) after += w.areaM2;
  EXPECT_NEAR(after, 0, 1e-6);
  EXPECT_NEAR(posts().at("balance").at("applied_g_kn").get<double>(), before, 5.46 * 1.092 * unit / 1000 * 0.12);
}

// Every upper floor of the frame's house is on the beams once, and the foundation has the live load of both floors.
TEST_F(StructLoad2House, TheFloorsGoToTheGroundOnce) {
  house();
  const json floor = posts().at("balance").at("floor");
  EXPECT_TRUE(floor.at("balanced").get<bool>()) << floor.dump();
  EXPECT_LE(floor.at("twice_m2").get<double>(), 0.01) << floor.dump();
  const double live = foundation("積載", "long_kn"), want = 2 * 7.28 * 5.46 * 1.3;
  EXPECT_NEAR(live, want, want * 0.03);
}

// Boards taken out where the walls still make it 床面積: the 地震力 weighs that floor, and so do the columns and the 底盤 (lane structload3).
TEST_F(StructLoad2House, AFloorNotDrawnIsWeighedWhereItIsOpen) {
  house();
  const double live = foundation("積載", "long_kn");
  const json was = posts().at("balance");
  takeOut();
  const json now = posts().at("balance"), r = ok("foundation_pressure");
  EXPECT_NEAR(now.at("floor").at("at_feet_m2").get<double>(), now.at("floor").at("law_m2").get<double>(), 0.05) << now.dump();
  EXPECT_NEAR(now.at("applied_p_kn").get<double>(), now.at("floor").at("law_m2").get<double>() * 1.3, 0.1) << was.dump();
  const double law = r.at("floor_balance").at("law_m2");
  EXPECT_NEAR(r.at("floor_balance").at("on_regions_m2").get<double>(), law, 0.05);
  EXPECT_NEAR(foundation("積載", "long_kn"), live - (7.28 * 5.46 - law) * 1.3, live * 0.01);
}

// The same place with a floor 500 mm down: at no storey's height, the 区画 cannot have it: named, however small.
TEST_F(StructLoad2House, AFloorTheFoundationCannotReadIsNamed) {
  house();
  EXPECT_FALSE(says(ok("foundation_pressure").at("missing"), "300 mm を超えて違う床"));
  takeOut();
  ok("create_slab", {{"outline", {{100, 4 * M + 100}, {1100, 4 * M + 100}, {1100, 4 * M + 1100}, {100, 4 * M + 1100}}}, {"top", fl2 - 500}, {"thickness", 24}});
  const json r = ok("foundation_pressure");
  EXPECT_TRUE(says(r.at("missing"), "300 mm を超えて違う床 1㎡")) << r.at("missing").dump();
}
