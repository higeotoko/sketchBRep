// Lane gable2 (docs/lanes/gable2.md): the outer wall up to the roof that is not drawn (妻の三角, the high side of a 片流れ) in Σwi and in
// the lean-to's weight, by the same reading as check_beams'; and a balcony's live load in the たわみ of the beams under the upper columns.
// All dimensions and values here are made up; what is expected is worked out by hand beside it.
#include <gtest/gtest.h>

#include <Bnd_Box.hxx>
#include <algorithm>
#include <array>
#include <cmath>
#include <gp.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const char* kTest = "計算テストの仮の値";
const char* kAdded = "壁（描いていない妻の壁）";

struct Gable2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  static json value(double v) { return {{"n_m2", v}, {"source", kTest}}; }
  static double unit() { return 150 + loadTableRow("wall_lath_mortar")->value + 100; }  // N/m2 of wall
  static json rectangle(double x0, double y0, double x1, double y1) { return json::array({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}); }
  void wall(json points, double base, double top) {
    ok("create_wall", {{"points", std::move(points)}, {"type", "exterior_lath_mortar"}, {"height", top - base}, {"base", base}});
  }
  // Two storeys, 7.28 x 5.46 m, the walls drawn to 3,000 and from there to the plates at 6,000.
  static constexpr double kFl1 = 500, kFl2 = 3000, kEave = 6000;
  std::string roof;
  void house(const char* kind, double pitch) {
    json ring = rectangle(0, 0, 8 * M, 6 * M);
    ring.push_back(ring[0]);
    wall(ring, kFl1, kFl2), wall(ring, kFl2, kEave);
    json made = {{"outline", rectangle(0, 0, 8 * M, 6 * M)}, {"kind", kind}, {"height", kEave}, {"pitch", pitch}, {"eave", 600}};
    if (std::string(kind) != "hip") made["gable_eave"] = 450;
    if (std::string(kind) == "shed") made["fall"] = {0, 1};
    roof = ok("create_roof", made).at("id");
    ok("set_load_inputs", {{"parts", {{"wall_in:exterior_lath_mortar", value(100)}}}});
  }
  json storeys() {
    std::vector<SeismicStorey> list(2);
    list[0].elevation = kFl1, list[1].elevation = kFl2;
    list[0].name = "1階", list[1].name = "2階";
    return json::parse(seismicStoreyLoads(m.document(), list)).at("storeys");
  }
  static double sum(const json& of, const std::string& part, const char* what) {
    double out = 0;
    for (const auto& p : of.at("parts"))
      if (p.at("part") == part) out += p.at(what).get<double>();
    return out;
  }
  static double added(const json& storey) { return sum(storey, kAdded, "area_m2"); }
  static double walls(const json& storey) { return sum(storey, "壁", "kn") + sum(storey, kAdded, "kn"); }
};
}  // namespace

// Two triangles, 5.46 m wide and 0.4 x 2.73 m high, all of them the 2nd storey's.
TEST_F(Gable2, TheTrianglesNotDrawnAreAdded) {
  house("gable", 4);
  const json s = storeys();
  const double area = 5.46 * 0.4 * 2.73 / 2 * 2;
  EXPECT_NEAR(added(s[1]), area, area * 0.01);
  EXPECT_NEAR(sum(s[1], kAdded, "kn"), unit() * area / 1000, unit() * area / 1000 * 0.01);
  EXPECT_EQ(added(s[0]), 0);
  EXPECT_NE(s[1].dump().find("描いていない妻の壁を足した"), std::string::npos);
}

// Fitted to the roof they are drawn: nothing is added, and the sum is what it was with them added.
TEST_F(Gable2, FittedToTheRoofNothingIsAdded) {
  house("gable", 4);
  const json open = storeys();
  ok("fit_walls_to_roof", {{"roof", roof}});
  const json fitted = storeys();
  for (const auto& s : fitted) EXPECT_EQ(added(s), 0);
  for (std::size_t k = 0; k < 2; ++k) EXPECT_NEAR(walls(fitted[k]), walls(open[k]), walls(open[k]) * 0.01) << k;
}

TEST_F(Gable2, UnderAHipRoofNothingIsAdded) {
  house("hip", 4);
  for (const auto& s : storeys()) EXPECT_EQ(added(s), 0);
}

// Falls to +Y: at y 0 the roof is 0.3 x 5.46 m over the plates along 7.28 m, and a triangle on each side.
TEST_F(Gable2, TheHighSideOfAShedRoof) {
  house("shed", 3);
  const double high = 0.3 * 5.46, area = 7.28 * high + 2 * 5.46 * high / 2;
  EXPECT_NEAR(added(storeys()[1]), area, area * 0.04);  // (to the walls' faces)
}

// The triangle of one 妻 drawn as a wall of its own on the other's head is not added again.
TEST_F(Gable2, AWallDrawnOnTheOtherIsNotCountedTwice) {
  house("gable", 4);
  const double both = added(storeys()[1]);
  wall(json::array({{0, 6 * M}, {0, 0}}), kEave, kEave + 1000);
  EXPECT_NEAR(added(storeys()[1]), both / 2, both * 0.05);
}

// A lean-to 4.0 x 2.0 m on the north: its shed roof rises 0.3 x 2.0 m to the house's wall. Its two side walls have a triangle each.
TEST_F(Gable2, ALeanTosTrianglesAreOnce) {
  house("gable", 4);
  const json before = storeys();
  const double y0 = 6 * M, y1 = y0 + 2000;
  wall(json::array({{0, y0}, {0, y1}, {4000, y1}, {4000, y0}}), kFl1, 2300);
  ok("create_roof", {{"outline", rectangle(0, y0, 4000, y1)}, {"kind", "shed"}, {"height", 2300}, {"pitch", 3}, {"eave", 300}, {"gable_eave", 200}, {"fall", {0, 1}}});
  const double area = 2 * 2.0 * 0.6 / 2;
  const json after = storeys();
  EXPECT_NEAR(added(after[0]), area, area * 0.12);  // (to the walls' faces)
  EXPECT_NEAR(added(after[1]), added(before[1]), 0.01);
  const json lean = json::parse(leanToLoad(m.document(), std::array<double, 4>{0, 8 * M, 0, y0}, 8));
  EXPECT_NEAR(sum(lean, kAdded, "area_m2"), area, area * 0.12) << lean.dump();
}

// A sloped ceiling is the room's, not a wall.
TEST_F(Gable2, ASlopedCeilingChangesNothing) {
  house("gable", 4);
  const json before = storeys();
  const std::string room = ok("create_room", {{"at", {3000, 2500}}, {"base", kFl2}, {"name", "室"}}).at("id");
  ok("set_room_finish", {{"id", room}, {"ceiling_shape", "sloped"}});
  EXPECT_NEAR(walls(storeys()[1]), walls(before[1]), 1e-6);
}

// A roof pushed by hand is read by its underside; one whose underside is not flat is not, and that is said.
TEST_F(Gable2, ARoofReshapedByHand) {
  house("gable", 4);
  const double area = added(storeys()[1]);
  ok("push_pull", {{"id", roof}, {"face", {{"normal", {1, 0, 0}}}}, {"distance", 10}});
  ASSERT_FALSE(Modeler::roofSpecIn(m.document(), roof));
  EXPECT_NEAR(added(storeys()[1]), area, area * 0.05);
  ok("fillet_edges", {{"id", roof}, {"edges", json::array({1})}, {"radius", 10}});
  const json s = storeys();
  EXPECT_EQ(added(s[1]), 0);
  EXPECT_NE(s[1].at("parts").dump().find("要確認：屋根"), std::string::npos) << s[1].dump().substr(0, 2000);
  EXPECT_NE(s[1].at("parts").dump().find("入っていません"), std::string::npos);
  EXPECT_EQ(s[1].at("status"), "not_evaluated");
}

// ---- a balcony on a 小屋梁 that a 胴差 holds
// The たわみ takes the live load as 600 N/m2 whether 600 is given for everything or the table's 1,800 is used for the stresses.
TEST_F(Gable2, ABalconysLiveLoadInTheSag) {
  const auto member = [&](const char* role, gp_Pnt a, gp_Pnt b, double width, double depth) {
    Modeler::MemberSpec s;
    s.start = a, s.end = b, s.section.width = width, s.section.depth = depth, s.role = role, s.materialClass = "timber";
    if (std::hypot(a.X() - b.X(), a.Y() - b.Y()) > 1) s.up = gp::DZ(), s.anchor.up = 1;
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : ObjectId();
  };
  ObjectId rim;
  for (const double y : {0.0, 3000.0}) {
    const auto sill = member("sill", {-200, y, 540}, {4200, y, 540}, 120, 120);
    const auto f = m.generateFoundation(json{{"inputs", {{"sources", {sill}}}}}.dump());
    ASSERT_TRUE(f) << f.error();
    for (const double x : {0.0, 4000.0}) member("column", {x, y, 540}, {x, y, 2700}, 120, 120);
    const auto made = member("rim_beam", {0, y, 3000}, {4000, y, 3000}, 120, 300);
    if (y == 0) rim = made;
  }
  const auto front = member("sill", {0, -2000, 540}, {4000, -2000, 540}, 120, 120);
  ASSERT_TRUE(m.generateFoundation(json{{"inputs", {{"sources", {front}}}}}.dump()));
  for (const double x : {1000.0, 3000.0}) member("column", {x, -2000, 540}, {x, -2000, 2760}, 120, 120);
  member("eave_beam", {1000, -2000, 3000}, {3000, -2000, 3000}, 120, 240);
  member("roof_beam", {2000, -2000, 3000}, {2000, 0, 3000}, 120, 240);
  member("column", {2000, -1000, 3000}, {2000, -1000, 5600}, 105, 105);
  const auto over = ok("create_roof", {{"outline", rectangle(0, -2000, 4000, 3000)}, {"kind", "shed"}, {"height", 5600}, {"pitch", 3}, {"eave", 0}, {"gable_eave", 0}, {"fall", {0, 1}}}).at("id");
  ok("set_roof_type", {{"ids", json::array({over})}, {"type", "metal_standing_seam"}});
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}, {"e", 7000}, {"e_source", kTest}}}}}});
  ok("create_wall", {{"points", json::array({{0, 0}, {4000, 0}})}, {"type", "exterior_lath_mortar"}, {"height", 2500}, {"base", 3000}});
  const auto parts = [&](bool given) {
    json p = {{"ceiling", value(200)}, {"floor", value(400)}, {"floor_upper", value(400)}, {"floor_beam_upper", value(100)}, {"wall_in:exterior_lath_mortar", value(100)}};
    if (given) p["floor_live"] = value(600);
    ok("set_load_inputs", {{"parts", p}});
  };
  const auto upper = [&] {
    const json all = json::parse(upperColumnBeamChecks(m.document()));
    for (const auto& b : all.at("beams"))
      if (std::find(b.at("beams").begin(), b.at("beams").end(), json(rim)) != b.at("beams").end()) return b;
    ADD_FAILURE() << all.at("beams").dump().substr(0, 900);
    return json::object();
  };
  parts(false);
  const json bare = upper();
  ObjectId host;
  for (const auto& o : m.document().objects())
    if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "wall") host = o.id;
  ok("create_balcony", {{"host", host}, {"at", {2000, -500}}, {"width", 600}, {"depth", 1900}, {"top", 3000}});
  ok("set_seismic_inputs", {{"others", {{"balcony", {{"value", 600}, {"source", kTest}}}}}});
  const json table = upper();
  parts(true);
  const json given = upper();
  for (const json* b : {&bare, &table, &given}) ASSERT_TRUE(b->at("deflection").contains("delta_mm")) << b->dump().substr(0, 2500);
  const double sag = given.at("deflection").at("delta_mm").get<double>();
  EXPECT_GT(sag, bare.at("deflection").at("delta_mm").get<double>());
  EXPECT_NEAR(table.at("deflection").at("delta_mm").get<double>(), sag, 0.011);
  EXPECT_GT(table.at("bending").at("stress").get<double>(), given.at("bending").at("stress").get<double>());
}

// ---- codereview12: 1 a beam that only passes under is no support, 2 a floor beam that stops partway, 3 a slanting beam beside
namespace {
struct Gable2Floor : Gable2 {
  static constexpr double kQ = 400 + 100 + 200 + 1800;  // N/m2 with the 積載荷重
  static constexpr double kZ300 = 120.0 * 300 * 300 / 6;
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width, double depth) {
    Modeler::MemberSpec s;
    s.start = a, s.end = b, s.section.width = width, s.section.depth = depth, s.role = role, s.materialClass = "timber";
    if (std::hypot(a.X() - b.X(), a.Y() - b.Y()) > 1) s.up = gp::DZ(), s.anchor.up = 1;
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  void post(double x, double y, double head = 2700) { member("column", {x, y, 540}, {x, y, head}, 120, 120); }
  void inputs() {
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}, {"e", 7000}, {"e_source", kTest}}}}}});
    ok("set_load_inputs", {{"parts", {{"ceiling", value(200)}, {"floor", value(400)}, {"floor_upper", value(400)}, {"floor_beam_upper", value(100)}}}});
  }
  void slab(double x, double y) { ok("create_slab", {{"outline", rectangle(0, 0, x, y)}, {"top", 3000}, {"thickness", 24}}); }
  json all() { return json::parse(allBeamChecks(m.document())); }
  json beam(const std::string& id) {
    const json made = all();
    for (const auto& b : made.at("beams"))
      if (std::find(b.at("beams").begin(), b.at("beams").end(), json(id)) != b.at("beams").end()) return b;
    ADD_FAILURE() << "no beam " << id;
    return json::object();
  }
  static double stress(const json& b) { return b.at("worst_span").is_object() ? b.at("worst_span").at("bending").at("stress").get<double>() : -1; }
  static bool says(const json& b, const char* words) { return b.at("missing").dump().find(words) != std::string::npos; }
  // Two girders 3,640 long, 1,820 apart, on posts; between them a beam at x 2,730 let down by `drop`, from side to side.
  ObjectId girder;
  void lowered(double drop) {
    m.newDocument();
    for (const double y : {0.0, 1820.0}) {
      for (const double x : {0.0, 3640.0}) post(x, y);
      const auto made = member("girder", {0, y, 3000}, {3640, y, 3000}, 120, 300);
      if (y == 0) girder = made;
    }
    member("floor_beam", {2730, 60, 3000 - drop}, {2730, 1760, 3000 - drop}, 120, 180);
    slab(3640, 1820), inputs();
  }
};
}  // namespace

TEST_F(Gable2Floor, ABeamLetDownIsNoSupportOfTheOneAboveIt) {
  const double right = kQ * 0.91 * 3.64 * 3.64 / 8 * 1000 / kZ300;  // the girder's own half of the floor over its whole span
  for (const double drop : {100.0, 150.0, 200.0, 250.0, 290.0, 300.0}) {
    SCOPED_TRACE(drop);
    lowered(drop);
    const json b = beam(girder);
    EXPECT_EQ(b.at("status"), "not_evaluated") << b.at("text");  // (it hangs on the girder, or may: what it brings is not known)
  }
  for (const double drop : {340.0, 400.0}) {  // passing under
    SCOPED_TRACE(drop);
    lowered(drop);
    const json b = beam(girder);
    ASSERT_EQ(b.at("status"), "within") << b.at("text");
    EXPECT_NEAR(stress(b), right, right * 0.01);
  }
}

// What does lie on another beam still stands on it, when that one is held itself.
TEST_F(Gable2Floor, ABeamLyingOnAHeldBeamStandsOnIt) {
  for (const bool held : {true, false})
    for (const double notch : {0.0, 30.0}) {
      SCOPED_TRACE(std::to_string(held) + " " + std::to_string(notch));
      m.newDocument();
      for (const double y : {0.0, 1820.0}) {
        for (const double x : {0.0, 3640.0}) post(x, y);
        const auto made = member("girder", {0, y, 3000}, {3640, y, 3000}, 120, 300);
        if (y == 0) girder = made;
      }
      member("beam", {1820, -910, 2700 + notch}, {1820, 2730, 2700 + notch}, 120, 300);
      if (held)
        for (const double y : {-910.0, 910.0, 2730.0}) post(1820, y, 2400 + notch);
      slab(3640, 1820), inputs();
      const json b = beam(girder);
      if (held) {
        ASSERT_EQ(b.at("status"), "within") << b.at("text");
        const double half = kQ * 0.91 * 1.82 * 1.82 / 8 * 1000 / kZ300;
        EXPECT_NEAR(stress(b), half, half * 0.01);
      } else {
        EXPECT_EQ(b.at("status"), "not_evaluated") << b.at("text");
        if (notch == 0) EXPECT_TRUE(says(b, "支えが 2 つ読めない")) << b.at("missing");
      }
    }
}

// Girders 5,460 long, 1,820 apart, a beam across at the middle, and a 小梁 half way between them on the left half only.
TEST_F(Gable2Floor, TheFloorPastTheEndOfAFloorBeamIsOnTheGirders) {
  ObjectId g[2];
  for (const int n : {0, 1}) {
    for (const double x : {0.0, 5460.0}) post(x, n * 1820.0);
    g[n] = member("girder", {0, n * 1820.0, 3000}, {5460, n * 1820.0, 3000}, 120, 300);
  }
  for (const double x : {0.0, 2730.0, 5460.0}) member("floor_beam", {x, 0, 3000}, {x, 1820, 3000}, 120, 240);
  member("floor_beam", {0, 910, 3000}, {2730, 910, 3000}, 120, 180);
  slab(5460, 1820), inputs();
  // On the girder: 455 mm of floor on the left half, 910 on the right, and in the middle a quarter of the 小梁's 2.73 x 0.91 m.
  const double q = kQ, w1 = 0.455 * q, w2 = 0.91 * q, p = 2.73 * 0.91 * q / 4;
  const double left = w1 * 2.73 * 0.75 + w2 * 2.73 * 0.25 + p / 2, moment = left * 2.73 - w1 * 2.73 * 2.73 / 2;
  for (const auto& id : g) {
    const json b = beam(id);
    ASSERT_EQ(b.at("status"), "within") << b.at("text");
    EXPECT_NEAR(stress(b), moment * 1000 / kZ300, moment * 1000 / kZ300 * 0.01);
  }
  const json balance = all().at("floor_balance");
  EXPECT_TRUE(balance.at("balanced")) << balance;
  EXPECT_NEAR(balance.at("both_ways_m2").get<double>(), 0, 0.05) << balance;
}

// A slanting beam in the bay: whoever is beside it is not worked out, and is not read as having no floor there.
TEST_F(Gable2Floor, TheBeamsBesideASlantingBeamAreNotEvaluated) {
  std::vector<ObjectId> beside;
  for (const double y : {0.0, 2730.0}) {
    for (const double x : {0.0, 5460.0}) post(x, y);
    beside.push_back(member("girder", {0, y, 3000}, {5460, y, 3000}, 120, 300));
  }
  const auto edge = member("floor_beam", {0, 0, 3000}, {0, 2730, 3000}, 120, 180);
  member("floor_beam", {5460, 0, 3000}, {5460, 2730, 3000}, 120, 180);
  for (const double x : {910.0, 4550.0}) beside.push_back(member("floor_beam", {x, 0, 3000}, {x, 2730, 3000}, 120, 180));
  member("floor_beam", {1820, 0, 3000}, {3640, 2730, 3000}, 120, 180);
  slab(5460, 2730), inputs();
  for (const auto& id : beside) {
    const json b = beam(id);
    EXPECT_EQ(b.at("status"), "not_evaluated") << b.at("text");
    EXPECT_TRUE(says(b, "斜めの梁")) << b.at("missing");
  }
  EXPECT_EQ(beam(edge).at("status"), "within") << beam(edge).at("text");  // (its bay has none)
}

// The guard: a floor no beam takes makes the beams round it 未評価, and the answer says how much.
TEST_F(Gable2Floor, AFloorOnNoBeamIsTold) {
  ObjectId g[2];
  for (const int n : {0, 1}) {
    for (const double x : {0.0, 3640.0}) post(x, n * 1820.0);
    g[n] = member("girder", {0, n * 1820.0, 3000}, {3640, n * 1820.0, 3000}, 120, 300);
  }
  for (const double x : {0.0, 1000.0}) post(x, 3640);
  member("girder", {0, 3640, 3000}, {1000, 3640, 3000}, 120, 300);
  slab(3640, 3640), inputs();
  EXPECT_EQ(beam(g[0]).at("status"), "within") << beam(g[0]).at("text");
  const json b = beam(g[1]), balance = all().at("floor_balance");
  EXPECT_EQ(b.at("status"), "not_evaluated") << b.at("text");
  EXPECT_TRUE(says(b, "どの梁にも載っていません")) << b.at("missing");
  EXPECT_FALSE(balance.at("balanced"));
  EXPECT_NEAR(balance.at("short_m2").get<double>(), 2.58 * 0.91, 0.1) << balance;  // (3640 - 1060) x 910
}

// The examples: every floor is on the beams; and with a room's floor let down in each of the three ways no beam of the floor is told as
// lighter than before (unless the frame made again has put a new column under it).
TEST_F(Gable2Floor, TheExamplesFloorsAreAllOnBeams) {
  for (const char* name : {"e", "f", "g", "h", "j", "k", "n"}) {
    SCOPED_TRACE(name);
    m.newDocument();
    ok("open", {{"path", std::string(SBR_SOURCE_DIR) + "/examples/example_" + name + ".sbr"}});
    const json balance = all().at("floor_balance");
    EXPECT_TRUE(balance.at("balanced")) << balance;
  }
}

TEST_F(Gable2Floor, NoBeamIsLighterWhenAFloorIsLetDown) {
  struct Way {
    const char *example, *method;
    double drop;
  };
  const auto columns = [&] {
    std::map<std::string, std::array<double, 2>> out;
    for (const auto& o : m.document().objects()) {
      const Object* of = &o;  // (a frame's column is one of a definition's)
      if (const auto* instance = std::get_if<ComponentInstance>(&o.recipe.base))
        if (const auto* def = m.document().findDefinition(instance->definitionId); def && def->objects.size() == 1 && !o.attributes.count("kind")) of = &def->objects[0];
      const auto kind = of->attributes.find("kind");
      if (kind == of->attributes.end() || (kind->second != "column" && kind->second != "through_column")) continue;
      double b[6];
      m.document().worldBounds(o).Get(b[0], b[1], b[2], b[3], b[4], b[5]);
      out[o.id] = {(b[0] + b[3]) / 2, (b[1] + b[4]) / 2};
    }
    return out;
  };
  int looked = 0;
  for (const Way& way : {Way{"f", "beams", 100}, Way{"f", "beams", 200}, Way{"f", "beams", 250}, Way{"g", "beams", 200}, Way{"g", "beams", 250}, Way{"f", "layers", 12}, Way{"g", "layers", 12}}) {
    SCOPED_TRACE(std::string(way.example) + " " + way.method + " " + std::to_string(way.drop));
    m.newDocument();
    ok("open", {{"path", std::string(SBR_SOURCE_DIR) + "/examples/example_" + way.example + ".sbr"}});
    std::string room;
    const json rooms = ok("list_rooms");
    for (const auto& r : rooms.is_array() ? rooms : rooms.at("rooms"))
      if (r.value("name", std::string()) == "主寝室") room = r.at("id");
    ASSERT_FALSE(room.empty());
    // Lane framefix3: the frame made again first, as lower_floor makes it: what this version makes otherwise than the saved one (a
    // column up to the beam over a 受け梁's end) is not the lowered floor's doing.
    std::string frame;
    for (const auto& o : m.document().objects())
      if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) frame = o.id;
    ok("generate_frame", {{"replace", frame}, {"inputs", json::object()}, {"preview", false}, {"expected_revision", m.history().revision()}});
    const json before = all();
    const auto stood = columns();
    ok("lower_floor", {{"room", room}, {"drop", way.drop}, {"method", way.method}});
    std::vector<std::array<double, 2>> added;
    for (const auto& [id, at] : columns())
      if (!stood.count(id)) added.push_back(at);
    const json after = all();
    for (const auto& b : after.at("beams")) {
      if (b.at("status") != "within" || (b.at("kind") != "floor_beam" && b.at("kind") != "rim_beam")) continue;
      const bool x = b.at("axis") == "x";
      const double line = b.at("line_mm"), from = b.at("start_mm"), to = b.at("end_mm");
      if (std::any_of(added.begin(), added.end(), [&](const auto& c) { return std::abs(c[x ? 1 : 0] - line) < 150 && c[x ? 0 : 1] > from - 150 && c[x ? 0 : 1] < to + 150; })) continue;
      for (const auto& was : before.at("beams"))
        if (was.at("id") == b.at("id") && was.at("status") == "within") {
          EXPECT_GE(stress(b), stress(was) * 0.97 - 0.02) << b.at("text") << "\n" << was.at("text");
          ++looked;
        }
    }
  }
  EXPECT_GT(looked, 50);
}

// The third way (joists hung between the beams) on a small house: the beams round the room keep their supports.
TEST_F(Gable2Floor, AFloorHungBetweenTheBeamsChangesNoSupport) {
  const json made = ok("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}, {"stock_length", 12000}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  double fl1 = 0, fl2 = 0;
  for (const auto& l : m.levels()) {
    if (l.id == made.at("levels").at("first_fl")) fl1 = l.elevation;
    if (l.id == made.at("levels").at("second_fl")) fl2 = l.elevation;
  }
  ASSERT_GT(fl2, fl1 + 2000);
  json ring = rectangle(0, 0, 8 * M, 6 * M);
  ring.push_back(ring[0]);
  wall(ring, fl1, fl1 + 2500), wall(ring, fl2, fl2 + 2500);
  ok("create_wall", {{"points", json::array({{6 * M, 0}, {6 * M, 2 * M}, {8 * M, 2 * M}})}, {"type", "interior_board"}, {"height", 2400}, {"base", fl2}});
  ok("create_slab", {{"outline", rectangle(0, 0, 8 * M, 6 * M)}, {"top", fl2}, {"thickness", 24}});
  ok("create_room", {{"at", {M, M}}, {"base", fl1}, {"name", "BELOW"}});
  ok("create_room", {{"at", {M, M}}, {"base", fl2}, {"name", "WIDE"}});
  const std::string room = ok("create_room", {{"at", {7 * M, M}}, {"base", fl2}, {"name", "WET"}}).at("id");
  ok("set_room_finish", {{"id", room}, {"ceiling_height", 2200}});
  inputs();
  std::map<std::string, double> was;
  const json before = all();
  for (const auto& b : before.at("beams"))
    if (b.at("status") == "within" && (b.at("kind") == "floor_beam" || b.at("kind") == "rim_beam")) was[b.at("id")] = b.at("max_span_mm");
  ASSERT_FALSE(was.empty());
  ok("lower_floor", {{"room", room}, {"drop", 60}, {"method", "hung"}});
  const json after = all();
  for (const auto& b : after.at("beams"))
    if (const auto it = was.find(b.at("id").get<std::string>()); it != was.end() && b.at("status") == "within") EXPECT_GE(b.at("max_span_mm").get<double>(), it->second - 1) << b.at("text");
}
