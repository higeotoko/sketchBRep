// Lane structload1 (docs/lanes/structurecalc.md): every load once. A 妻's wall by its own shape, the floor over a stair, a girder under 小梁, the
// たわみ's live load all the way down, the 小屋束's own weight. All dimensions and values here are made up; what is expected is worked out by
// hand beside it, and held within 1 %.
#include <gtest/gtest.h>

#include <Bnd_Box.hxx>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <gp.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/BeamDetailCheck.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const char* kTest = "計算テストの仮の値";

struct StructLoad1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  static json value(const char* key, double v) { return {{key, v}, {"source", kTest}}; }
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width, double depth) {
    Modeler::MemberSpec s;
    s.start = a, s.end = b, s.section.width = width, s.section.depth = depth, s.role = role, s.materialClass = "timber";
    if (std::hypot(a.X() - b.X(), a.Y() - b.Y()) > 1) s.up = gp::DZ(), s.anchor.up = 1;
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  // Floor 400, 床ばり 100, 天井 200 N/m2; the walls 150 + the lath and mortar's row + 100.
  void inputs() {
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}, {"e", 7000}, {"e_source", kTest}}}}}});
    ok("set_member_check", {{"snow", {{"region", "general"}, {"depth_cm", 30}, {"source", kTest}}}});
    ok("set_load_inputs", {{"parts", {{"ceiling", value("n_m2", 200)}, {"floor", value("n_m2", 400)}, {"floor_upper", value("n_m2", 400)}, {"floor_beam_upper", value("n_m2", 100)},
                                      {"wall_in:exterior_lath_mortar", value("n_m2", 100)}}}});
  }
  static double wallUnit() { return 150 + loadTableRow("wall_lath_mortar")->value + 100; }
  static json find(const json& result, const char* ids, const std::string& id) {
    for (const auto& b : result.at("beams"))
      if (std::find(b.at(ids).begin(), b.at(ids).end(), json(id)) != b.at(ids).end()) return b;
    ADD_FAILURE() << "no beam " << id;
    return json::object();
  }
  json checked(const std::string& id) { return find(json::parse(allBeamChecks(m.document())), "beams", id); }
  json detail(const std::string& id) { return find(json::parse(beamDetailChecks(m.document())), "ids", id); }
  double load(const std::string& id) { return checked(id).at("worst_span").at("load_kn").get<double>() * 1000; }
  double stress(const std::string& id) { return checked(id).at("worst_span").at("bending").at("stress").get<double>(); }
  void post(double x, double y, double depth) { member("column", {x, y, 540}, {x, y, 3000 - depth}, 120, 120); }
  // A bay 4000 x `across`: girders 120 x 270 along X on posts at its corners, and along Y `lines` beams 120 x 180; those between the ends stand
  // on the girders, those at the ends on the posts.
  ObjectId girder[2], joist;
  ObjectId find0() const { return joist; }
  void bay(double across, int lines, double joistDepth = 180) {
    for (int i = 0; i < 2; ++i) {
      for (double x : {0.0, 4000.0}) post(x, i * across, 270);
      girder[i] = member("girder", {0, i * across, 3000}, {4000, i * across, 3000}, 120, 270);
    }
    for (int i = 0; i < lines; ++i) {
      const auto made = member("floor_beam", {4000.0 * i / (lines - 1), 0, 3000}, {4000.0 * i / (lines - 1), across, 3000}, 120, joistDepth);
      if (i == 1) joist = made;
    }
    inputs();
  }
};
constexpr double kFloor = 400 + 100 + 200;  // N/m2, and the live load's 1800 or 600
constexpr double kZ = 120.0 * 270 * 270 / 6, kI = 120.0 * 270 * 270 * 270 / 12;
}  // namespace

// 小梁 1000 apart, 3000 long, standing on the girders: the girder has their three ends, and nothing straight from the floor.
TEST_F(StructLoad1, AGirderUnderFloorBeamsHasTheFloorOnce) {
  bay(3000, 5);
  const double q = kFloor + 1800, end = q * 1.0 * 3.0 / 2;
  EXPECT_NEAR(load(joist), 2 * end, 2 * end * 0.01);
  EXPECT_NEAR(load(girder[0]), 4 * end, 4 * end * 0.01);  // with the two end beams' halves, right over its posts
  const double moment = 1.5 * end * 2000 - end * 1000;
  EXPECT_NEAR(stress(girder[0]), moment / kZ, moment / kZ * 0.01);
}

// The たわみ's live load (600) of what comes through the 小梁 too.
TEST_F(StructLoad1, AGirdersSagTakesItsOwnLiveLoadThroughTheFloorBeams) {
  bay(3000, 5);
  const double end = (kFloor + 600) * 1.0 * 3.0 / 2, a = 1000, l = 4000, ei = 7000 * kI;
  const double sag = (end * l * l * l + 2 * end * a * (3 * l * l - 4 * a * a)) / (48 * ei);
  const json b = checked(girder[0]);
  ASSERT_TRUE(b.at("worst_span").at("deflection_ratio").is_number()) << b.dump().substr(0, 1500);
  const std::string text = b.at("worst_span").at("deflection");
  const auto at = text.find("1/");
  ASSERT_NE(at, std::string::npos) << text;
  std::string digits;
  for (const char c : text.substr(at + 2, 12))
    if (std::isdigit(static_cast<unsigned char>(c)) || c == '.') digits += c;
    else if (c != ',') break;
  EXPECT_NEAR(std::stod(digits), l / (sag * 2), l / (sag * 2) * 0.01) << text;
}

// Nothing goes missing: what the two girders hand to their posts is the floor.
TEST_F(StructLoad1, TheBeamsOfABayTogetherHaveItsFloor) {
  bay(3000, 5);
  const double all = load(girder[0]) + load(girder[1]);
  const double want = (kFloor + 1800) * 4.0 * 3.0;
  EXPECT_NEAR(all, want, want * 0.01);
}

// An end past the last support: a side counts where the beam beside it goes that far too. At 0 the beam ends on the line; at 4000 it does not.
TEST_F(StructLoad1, AnEndPastItsSupportHasNoFloorWhereTheBeamBesideItEnds) {
  inputs();
  ObjectId middle;
  for (double x : {0.0, 2000.0, 4000.0}) {
    for (double y : {0.0, 3000.0}) post(x, y, 180);
    const auto made = member("floor_beam", {x, x > 0 ? -900.0 : 0.0, 3000}, {x, 3000, 3000}, 120, 180);
    if (x == 2000) middle = made;
  }
  const double want = (kFloor + 1800) * (2.0 * 3.0 + 1.0 * 0.9);
  EXPECT_NEAR(load(middle), want, want * 0.01);
}

// A square bay: to the shallower pair; as deep: half each way. The girders' and the beams' total is the floor either way.
TEST_F(StructLoad1, ASquareBaysFloorGoesToTheShallowerPair) {
  bay(2000, 3);  // 2000 x 2000 each side of the one 小梁 at 2000
  const double end = (kFloor + 1800) * 2.0 * 2.0 / 2;
  EXPECT_NEAR(load(joist), 2 * end, 2 * end * 0.01);
  EXPECT_NEAR(stress(girder[0]), end * 4000 / 4 / kZ, end * 4000 / 4 / kZ * 0.01);
}
TEST_F(StructLoad1, ASquareBayOfEvenDepthsIsHalvedBothWays) {
  bay(2000, 3, 270);
  const double end = (kFloor + 1800) * 2.0 * 2.0 / 2;
  EXPECT_NEAR(load(joist), end, end * 0.01);  // half of its 2 x 2 m
  const double moment = end / 2 * 4000 / 4 + (kFloor + 1800) * 1.0 / 2 / 1000 * 4000 * 4000 / 8;
  EXPECT_NEAR(stress(girder[0]), moment / kZ, moment / kZ * 0.01);
}

// A bay whose beams are all on posts stands as it was: each way the whole.
TEST_F(StructLoad1, ABayOnPostsIsTakenByEachWay) {
  bay(3000, 2);
  const double want = (kFloor + 1800) * 1.5 / 1000 * 4000 * 4000 / 8 / kZ;
  EXPECT_NEAR(stress(girder[0]), want, want * 0.01);
  EXPECT_NEAR(load(find0()), (kFloor + 1800) * 3.0 * 2.0, (kFloor + 1800) * 3.0 * 2.0 * 0.01);
}

// A 小屋束 1.5 m high in the middle of a 小屋梁: 105 x 105 x 1.5 m x 5000 N/m3 more on it, and on the 棟木 over it nothing.
TEST_F(StructLoad1, ARoofPostsOwnWeightIsOnTheBeamUnderIt) {
  const auto roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}})}, {"kind", "gable"}, {"height", 3000},
                                       {"pitch", 8}, {"eave", 400}, {"gable_eave", 300}}).at("id");
  ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  for (double y : {0.0, 4000.0}) {
    for (double x : {0.0, 3000.0, 6000.0}) member("column", {x, y, 540}, {x, y, 2760}, 120, 120);
    member("eave_beam", {0, y, 3000}, {6000, y, 3000}, 120, 240);
  }
  ObjectId tie;
  for (double x : {0.0, 3000.0, 6000.0}) {
    const auto made = member("roof_beam", {x, 0, 3000}, {x, 4000, 3000}, 120, 240);
    if (x == 3000) tie = made;
    member("roof_post", {x, 2000, 3000}, {x, 2000, 4500}, 105, 105);
  }
  const auto ridge = member("ridge", {0, 2000, 4605}, {6000, 2000, 4605}, 105, 105);
  inputs();
  ok("set_seismic_inputs", {{"others", {{"roof_frame", {{"value", 1000}, {"source", kTest}}}}}});
  const double light = load(tie), over = load(ridge), z = 120.0 * 240 * 240 / 6, bare = stress(tie);
  ok("set_seismic_inputs", {{"others", {{"roof_frame", {{"value", 51000}, {"source", kTest}}}}}});  // (heavier than wood, to be read to 1 %)
  const double post = 0.105 * 0.105 * 1.5 * 50000, own = 0.12 * 0.24 * 4.0 * 50000, whole = load(tie);
  EXPECT_NEAR(whole - light, post + own, (post + own) * 0.01) << checked(tie).dump().substr(0, 1500);
  EXPECT_NEAR(stress(tie) - bare, (post * 4000 / 4 + own * 4000 / 8) / z, (post * 4000 / 4 + own * 4000 / 8) / z * 0.01);
  EXPECT_NEAR(load(ridge), over, over * 0.1 + 0.105 * 0.105 * 6 * 50000);  // its own at most: no post's
}

// ---- a house: the 妻's walls by their own shape, and the floor over a stair
namespace {
struct StructLoad1House : StructLoad1 {
  double fl1 = 0, fl2 = 0, eave = 0;
  std::string frame;
  // 7.28 x 5.46 m, two storeys, a gable roof 4/10 with its ridge along X: 0.4 x 2.73 m over the eaves in the middle of the 妻.
  void house(bool fit) {
    const json grid = {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}};
    const json first = ok("generate_frame", {{"inputs", grid}, {"preview", false}, {"expected_revision", m.history().revision()}});
    const auto level = [&](const char* key) {
      for (const auto& l : m.levels())
        if (l.id == first.at("levels").at(key).get<std::string>()) return l.elevation;
      return 0.0;
    };
    fl1 = level("first_fl"), fl2 = level("second_fl"), eave = level("eave_top");
    const json outline = json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}});
    const std::string roof = ok("create_roof", {{"outline", outline}, {"kind", "gable"}, {"height", eave}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}}).at("id");
    ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
    const json ring = json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}});
    ok("create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", fl2 - fl1}, {"base", fl1}});
    ok("create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", eave - fl2}, {"base", fl2}});
    if (fit) ok("fit_walls_to_roof", {{"roof", roof}});
    const json made = ok("generate_frame", {{"replace", first.at("frame")}, {"preview", false}, {"expected_revision", m.history().revision()}});
    frame = made.at("frame");
    ok("generate_foundation", {{"inputs", {{"frame", frame}, {"type", "strip"}, {"footing_width", 450}, {"footing_thickness", 150}, {"stem_width", 150}}},
                               {"preview", false}, {"expected_revision", m.history().revision()}});
    inputs();
    ok("set_seismic_inputs", {{"others", {{"roof_frame", {{"value", 0}, {"source", kTest}}}}}, {"heavy_snow", {{"is", false}, {"source", kTest}}}});
    ok("set_foundation_ground", {{"allowable_kn_m2", 60}, {"source", kTest}});
    ok("set_ground_stress", {{"loads", {{"soil_kn", 12}, {"source", kTest}}}});
    ok("set_foundation_pressure", {{"concrete_unit", value("kn_m3", 23)}, {"first_floor", {{"to", "strip"}, {"source", kTest}}}});
  }
  double kn(const char* part, const char* key = "long_kn") {
    double sum = 0;
    const json r = ok("foundation_pressure");
    for (const auto& w : r.at("weights"))
      if (w.at("part").get<std::string>().rfind(part, 0) == 0) sum += w.at(key).get<double>();
    return sum;
  }
  // The walls' lengths as they are drawn (their corners counted by both, as the outside of the house goes round) x the height to the eaves.
  double drawn() {
    double m2 = 0;
    for (const auto& o : m.document().objects()) {
      if (const auto kind = o.attributes.find("kind"); kind == o.attributes.end() || kind->second != "wall") continue;
      double x0, y0, z0, x1, y1, z1;
      m.document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
      m2 += std::max(x1 - x0, y1 - y0) * (std::min(z1, eave) - std::max(z0, fl1)) / 1e6;
    }
    return m2;
  }
  double seismicKn() {  // the lowest storey's own weight
    double sum = 0;
    const json r = ok("seismic_load");
    for (const auto& p : r.at("storeys").at(0).at("parts")) sum += p.at("kn").get<double>();
    return sum;
  }
};
}  // namespace

// The walls' lines are the outline; the 妻's triangle is 5.46 x 1.092 / 2 on each side, drawn to the roof or taken as not drawn.
TEST_F(StructLoad1House, AGablesWallIsWeighedByItsShape) {
  house(true);
  const double unit = wallUnit() / 1000, triangles = 5.46 * (0.4 * 2.73) / 2 * 2, want = unit * (drawn() + triangles);
  EXPECT_NEAR(kn("壁"), want, want * 0.01);
}
TEST_F(StructLoad1House, AGableNotDrawnWeighsTheSame) {
  house(false);
  const double unit = wallUnit() / 1000, want = unit * (drawn() + 5.46 * (0.4 * 2.73) / 2 * 2);
  EXPECT_NEAR(kn("壁"), want, want * 0.01);
}

// A stair 3.64 x 0.91 m up to the 2nd floor and the floor opened over it: the floor and the live load stay whole.
TEST_F(StructLoad1House, TheFloorOverAStairIsCounted) {
  house(true);
  std::vector<std::string> boards;  // the slab's shape in place of the frame's 床板: a slab can be opened
  for (const auto& o : m.document().objects())
    if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "floor_sheathing") boards.push_back(o.id);
  if (!boards.empty()) ok("delete", {{"ids", boards}});
  ok("create_slab", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}})}, {"thickness", 24}, {"top", fl2}});
  const double floors = kn("床"), live = kn("積載");
  const double quake = seismicKn();
  const std::string stair = ok("create_stair", {{"path", {{M, 1.5 * M}, {5 * M, 1.5 * M}}}, {"base", fl1}, {"top", fl2}, {"width", M - 100}}).at("id");
  ok("open_floor_for_stair", {{"stair", stair}});
  EXPECT_GT(floors, 1);
  EXPECT_GT(quake, 1);
  EXPECT_NEAR(kn("床"), floors, floors * 0.01);
  EXPECT_NEAR(kn("積載"), live, live * 0.01);
  EXPECT_NEAR(seismicKn(), quake, quake * 0.01);
  EXPECT_NE(ok("foundation_pressure").dump().find("の階段の穴"), std::string::npos);
}

// The walls' 断熱材: the 地震力 leaves the lower half of the 1st storey out (it goes to the foundation), the foundation has all of it.
TEST_F(StructLoad1House, TheFoundationHasAllOfTheWallsInsulation) {
  house(true);
  std::vector<std::string> walls;
  for (const auto& o : m.document().objects())
    if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "wall") walls.push_back(o.id);
  ok("set_insulation", {{"ids", walls}, {"material", "計算テストの断熱材"}, {"thickness_mm", 100}, {"placement", "fill"}, {"source", kTest}});
  ok("set_seismic_inputs", {{"others", {{"insulation_wall", {{"value", 100}, {"source", kTest}}}}}});
  double insulation = 0;
  const json r = ok("foundation_pressure");
  for (const auto& w : r.at("weights"))
    if (w.at("name").get<std::string>().rfind("壁の断熱材", 0) == 0) insulation += w.at("long_kn").get<double>();
  const double want = (drawn() + 5.46 * (0.4 * 2.73) / 2 * 2) * 100 / 1000;
  EXPECT_NEAR(insulation, want, want * 0.01) << r.at("weights").dump().substr(0, 3000);
}
