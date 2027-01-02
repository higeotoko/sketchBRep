// Lane gable1 (docs/lanes/gable1.md): a 妻's wall weighed by its own shape in Σwi, a girder under 小梁 with the floor once, the たわみ's live load
// all the way down, an end past its support; and the single braces that all lean one way, told without changing a row. All dimensions and
// values here are made up; what is expected is worked out by hand beside it.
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

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const char* kTest = "計算テストの仮の値";

struct Gable1 : testing::Test {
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
TEST_F(Gable1, AGirderUnderFloorBeamsHasTheFloorOnce) {
  bay(3000, 5);
  const double q = kFloor + 1800, end = q * 1.0 * 3.0 / 2;
  EXPECT_NEAR(load(joist), 2 * end, 2 * end * 0.01);
  EXPECT_NEAR(load(girder[0]), 4 * end, 4 * end * 0.01);  // with the two end beams' halves, right over its posts
  const double moment = 1.5 * end * 2000 - end * 1000;
  EXPECT_NEAR(stress(girder[0]), moment / kZ, moment / kZ * 0.01);
}

// The たわみ's live load (600) of what comes through the 小梁 too.
TEST_F(Gable1, AGirdersSagTakesItsOwnLiveLoadThroughTheFloorBeams) {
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
TEST_F(Gable1, TheBeamsOfABayTogetherHaveItsFloor) {
  bay(3000, 5);
  const double all = load(girder[0]) + load(girder[1]);
  const double want = (kFloor + 1800) * 4.0 * 3.0;
  EXPECT_NEAR(all, want, want * 0.01);
}

// An end past the last support: a side counts where the beam beside it goes that far too. At 0 the beam ends on the line; at 4000 it does not.
TEST_F(Gable1, AnEndPastItsSupportHasNoFloorWhereTheBeamBesideItEnds) {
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
TEST_F(Gable1, ASquareBaysFloorGoesToTheShallowerPair) {
  bay(2000, 3);  // 2000 x 2000 each side of the one 小梁 at 2000
  const double end = (kFloor + 1800) * 2.0 * 2.0 / 2;
  EXPECT_NEAR(load(joist), 2 * end, 2 * end * 0.01);
  EXPECT_NEAR(stress(girder[0]), end * 4000 / 4 / kZ, end * 4000 / 4 / kZ * 0.01);
}
TEST_F(Gable1, ASquareBayOfEvenDepthsIsHalvedBothWays) {
  bay(2000, 3, 270);
  const double end = (kFloor + 1800) * 2.0 * 2.0 / 2;
  EXPECT_NEAR(load(joist), end, end * 0.01);  // half of its 2 x 2 m
  const double moment = end / 2 * 4000 / 4 + (kFloor + 1800) * 1.0 / 2 / 1000 * 4000 * 4000 / 8;
  EXPECT_NEAR(stress(girder[0]), moment / kZ, moment / kZ * 0.01);
}

// A bay whose beams are all on posts stands as it was: each way the whole.
TEST_F(Gable1, ABayOnPostsIsTakenByEachWay) {
  bay(3000, 2);
  const double want = (kFloor + 1800) * 1.5 / 1000 * 4000 * 4000 / 8 / kZ;
  EXPECT_NEAR(stress(girder[0]), want, want * 0.01);
  EXPECT_NEAR(load(find0()), (kFloor + 1800) * 3.0 * 2.0, (kFloor + 1800) * 3.0 * 2.0 * 0.01);
}


// ---- Σwi of a two-storey house with a gable roof
namespace {
struct Gable1House : Gable1 {
  double fl1 = 0, fl2 = 0, eave = 0;
  // 7.28 x 5.46 m, a gable roof 4/10 with its ridge along X: 0.4 x 2.73 m over the eaves in the middle of the 妻.
  void house(bool fit) {
    const json made = ok("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    for (const auto& l : m.levels()) {
      if (l.id == made.at("levels").at("first_fl").get<std::string>()) fl1 = l.elevation;
      if (l.id == made.at("levels").at("second_fl").get<std::string>()) fl2 = l.elevation;
      if (l.id == made.at("levels").at("eave_top").get<std::string>()) eave = l.elevation;
    }
    const std::string roof = ok("create_roof", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}})}, {"kind", "gable"}, {"height", eave},
                                                {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}}).at("id");
    const json ring = json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}});
    ok("create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", fl2 - fl1}, {"base", fl1}});
    ok("create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", eave - fl2}, {"base", fl2}});
    if (fit) ok("fit_walls_to_roof", {{"roof", roof}});
    inputs();
  }
  double lengthOf(double base) {  // of the walls standing at `base`, as they are drawn
    double sum = 0;
    for (const auto& o : m.document().objects()) {
      if (const auto kind = o.attributes.find("kind"); kind == o.attributes.end() || kind->second != "wall") continue;
      double x0, y0, z0, x1, y1, z1;
      m.document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
      if (std::abs(z0 - base) < 300) sum += std::max(x1 - x0, y1 - y0) / 1000;
    }
    return sum;
  }
  // The walls' weight of each storey's own weight, kN.
  std::vector<double> walls() {
    std::vector<SeismicStorey> storeys(2);
    storeys[0].elevation = fl1, storeys[1].elevation = fl2;
    const json r = json::parse(seismicStoreyLoads(m.document(), storeys));
    std::vector<double> out;
    for (const auto& s : r.at("storeys")) {
      double sum = 0;
      for (const auto& p : s.at("parts"))
        if (p.at("part").get<std::string>().rfind("壁", 0) == 0) sum += p.at("kn").get<double>();
      out.push_back(sum);
    }
    return out;
  }
  // The 2nd storey: the upper half of its walls and the triangles; the 1st: the lower half of those and the upper half of its own.
  void expected(double tolerance, bool drawn) {
    const double unit = wallUnit() / 1000, up = (eave - fl2) / 1000, low = (fl2 - fl1) / 1000, triangles = drawn ? 5.46 * (0.4 * 2.73) / 2 * 2 : 0;
    const auto got = walls();
    ASSERT_EQ(got.size(), 2u);
    const double top = unit * (lengthOf(fl2) * up / 2 + triangles), under = unit * (lengthOf(fl2) * up / 2 + lengthOf(fl1) * low / 2);
    EXPECT_NEAR(got[1], top, top * tolerance);
    EXPECT_NEAR(got[0], under, under * tolerance);
  }
};
}  // namespace

TEST_F(Gable1House, AGablesTriangleIsATriangleAndAllOfTheUpperStorey) {
  house(true);
  expected(0.02, true);
}
// Not drawn up to the roof, the triangles are added all the same (lane gable2; more in tests/test_gable2.cpp).
TEST_F(Gable1House, AGableNotDrawnIsAdded) {
  house(false);
  expected(0.02, true);
}

// Σwi given by the person is what the calculation uses, whatever the walls' shapes are.
TEST_F(Gable1House, AWeightThePersonGaveIsNotTouched) {
  house(true);
  const auto row = [&](json floorMore) {
    json floor = {{"id", "2"}, {"name", "2階"}, {"area_m2", 39.75}, {"wind_x_m2", 1}, {"wind_y_m2", 1}, {"walls_complete", true}, {"plan", {{"x", {0, 8 * M}}, {"y", {0, 6 * M}}}}};
    floor.update(floorMore);
    json first = floor;
    first["id"] = "1", first["name"] = "1階", first["weight_kn"] = 200;
    ok("set_wall_calculation", {{"inputs", {{"height_m", 7}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", kTest}, {"floors", {first, floor}}, {"walls", json::array()}}}});
    const json r = ok("check_wall_quantity");
    for (const auto& one : r.at("rows"))
      if (one.at("floor") == "2" && one.at("direction") == "X") return one;
    return json::object();
  };
  const json given = row({{"weight_kn", 100}});
  EXPECT_EQ(given.at("lw_route"), "given_weight") << given.dump().substr(0, 800);
  const double before = given.at("required_m").get<double>();
  for (const auto& o : std::vector<Object>(m.document().objects().begin(), m.document().objects().end()))
    if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "wall") {
      ok("delete", {{"ids", json::array({o.id})}});
      break;
    }
  EXPECT_DOUBLE_EQ(row({{"weight_kn", 100}}).at("required_m").get<double>(), before);
}

// ---- the single braces' directions
namespace {
struct Gable1Braces : Gable1 {
  // 6 x 4 bays, one storey, a 45x90 brace wall on each side; `turned`: the north and the east one lean the other way.
  void house(bool turned, bool secondOnSouth = false) {
    const auto brace = [](int i, int j, int u, int v) { return json{{"storey", 1}, {"from", {i, j}}, {"to", {u, v}}}; };
    json braces = json::array({brace(0, 0, 1, 0), turned ? brace(6, 4, 5, 4) : brace(5, 4, 6, 4), brace(0, 0, 0, 1), turned ? brace(6, 4, 6, 3) : brace(6, 3, 6, 4)});
    json walls = json::array({wall("a", "X", {0, 0}, {M, 0}), wall("b", "X", {5 * M, 4 * M}, {6 * M, 4 * M}), wall("c", "Y", {0, 0}, {0, M}), wall("d", "Y", {6 * M, 3 * M}, {6 * M, 4 * M})});
    if (secondOnSouth) braces.push_back(brace(3, 0, 4, 0)), walls.push_back(wall("e", "X", {3 * M, 0}, {4 * M, 0}));
    ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"braces", braces}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    ok("set_wall_calculation", {{"inputs", {{"height_m", 4}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", kTest}, {"walls", walls},
                                            {"floors", json::array({{{"id", "1"}, {"name", "1階"}, {"area_m2", 19.87}, {"weight_kn", 40}, {"wind_x_m2", 6}, {"wind_y_m2", 6},
                                                                     {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}}})}}}});
  }
  static json wall(const char* id, const char* direction, json a, json b) {
    return {{"id", id}, {"floor", "1"}, {"direction", direction}, {"spec", "brace_45x90"}, {"start", a}, {"end", b}, {"height_mm", 2700}, {"verified", true}};
  }
  json notices() { return ok("check_wall_quantity").at("brace_notices"); }
};
}  // namespace

TEST_F(Gable1Braces, AllOneWayIsToldTheSameOnTheSheetTheCheckAndTheAnswer) {
  house(false);
  const json r = ok("check_wall_quantity"), told = r.at("brace_notices");
  ASSERT_EQ(told.size(), 2u) << told.dump();
  EXPECT_EQ(told[0].at("status"), "要確認");
  EXPECT_EQ(told[0].at("scope"), "storey");
  EXPECT_EQ(told[0].at("direction"), "X");
  EXPECT_EQ(told[0].at("upper_end"), "+X");
  EXPECT_EQ(told[0].at("walls"), json::array({"a", "b"}));
  EXPECT_EQ(told[0].at("proposal").at("turn_walls"), json::array({"b"}));
  const std::string text = told[0].at("text");
  for (const char* word : {"要確認", "設計の注意", "条文による判定ではありません", "合否は変えていません", "案："}) EXPECT_NE(text.find(word), std::string::npos) << text;
  EXPECT_EQ(ok("check_structure").at("wall_quantity").at("brace_notices"), told);

  double fl = 0;
  for (const auto& l : m.levels())
    if (l.name.find("1FL") != std::string::npos) fl = l.elevation;
  draw::ViewSpec spec = draw::planView(fl + 1100);
  spec.depth = 1500, spec.bracingFloor = "1";
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view);
  // lane plainframe1 (10): a 要確認 is in the check's list, not on the paper
  const std::string onSheet = told[0].at("sheet_text");
  EXPECT_EQ(std::count(view->calculationNotes.begin(), view->calculationNotes.end(), onSheet), 0);
  EXPECT_TRUE(std::any_of(view->leftOutWords.begin(), view->leftOutWords.end(), [&](const std::string& w) { return w.find(onSheet) != std::string::npos || onSheet.find(w) != std::string::npos; }));
  EXPECT_EQ(text.rfind(told[0].at("sheet_text").get<std::string>(), 0), 0u);  // the same words

  DrawingSet set;
  int found = 0;
  for (const auto& f : checkDrawingSetContents(m.document(), set))
    if (f.kind == "braces_one_way") {
      ++found;
      EXPECT_EQ(f.severity, "warning");
      EXPECT_TRUE(f.text == text || f.text == told[1].at("text").get<std::string>()) << f.text;
    }
  EXPECT_EQ(found, 2);
}

// Nothing is told of braces leaning both ways, and the rows are the same numbers either way.
TEST_F(Gable1Braces, BothWaysIsNotToldAndTheRowsStayAsTheyAre) {
  house(false);
  const json one = ok("check_wall_quantity").at("rows");
  struct Other : Gable1Braces {
    void TestBody() override {}
  } other;
  other.house(true);
  const json r = other.ok("check_wall_quantity");
  EXPECT_TRUE(r.at("brace_notices").empty()) << r.at("brace_notices").dump();
  ASSERT_EQ(r.at("rows").size(), one.size());
  for (std::size_t i = 0; i < one.size(); ++i)
    for (const char* key : {"status", "existing_m", "required_m"}) EXPECT_EQ(r.at("rows")[i].at(key), one[i].at(key)) << key;
}

// The storey leans both ways, but the south line's two the same way: told by the line.
TEST_F(Gable1Braces, OneLineIsToldWhereTheStoreyLeansBothWays) {
  house(true, true);
  const json told = notices();
  ASSERT_EQ(told.size(), 1u) << told.dump();
  EXPECT_EQ(told[0].at("scope"), "line");
  EXPECT_EQ(told[0].at("walls"), json::array({"a", "e"}));
  EXPECT_NE(told[0].at("text").get<std::string>().find("同じ通り"), std::string::npos);
}

// The proposal carried out by the commands the answer names: the wall taken out and put in with its ends exchanged.
TEST_F(Gable1Braces, TurningTheWallTheProposalNamesEndsTheNotice) {
  ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 540}});
  ok("set_wall_calculation", {{"inputs", {{"height_m", 4}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", kTest}, {"walls", json::array()},
                                          {"floors", json::array({{{"id", "1"}, {"name", "1階"}, {"area_m2", 19.87}, {"weight_kn", 40}, {"wind_x_m2", 6}, {"wind_y_m2", 6},
                                                                   {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}}})}}}});
  const auto add = [&](const char* from, const char* to) {
    const json r = ok("add_bearing_wall", {{"from", from}, {"to", to}, {"kind", "brace_45x90"}, {"verified", true}, {"preview", false}, {"expected_revision", m.history().revision()}});
    EXPECT_EQ(r.at("status"), "ok") << r.dump().substr(0, 1500);
    return r.value("id", std::string());
  };
  add("X1/Y1", "X2/Y1");
  const std::string second = add("X4/Y5", "X5/Y5");
  const json told = notices();
  ASSERT_EQ(told.size(), 1u) << ok("check_wall_quantity").at("walls").dump().substr(0, 1500);
  EXPECT_EQ(told[0].at("proposal").at("turn_walls"), json::array({second}));
  ok("remove_bearing_wall", {{"id", second}, {"preview", false}, {"expected_revision", m.history().revision()}});
  add("X5/Y5", "X4/Y5");
  EXPECT_TRUE(notices().empty()) << notices().dump();
}
