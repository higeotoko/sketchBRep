// Lane floorfound (docs/lanes/floorfound.md, docs/453 §4.2 D-12・D-13・D-17・D-18・D-24・D-26): the floor framing's and the
// foundation's own rules - the 玄関's sill and stem, the underfloor's 人通口, the second floor's 大梁・小梁, the joints and
// the sills / columns on the 床伏図, the bathroom's floor, the floor's build-up - on small houses of these tests' own (not
// an example's), so they hold for any house.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/Modeler.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct FloorFound : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2500);
    return r.value("result", json::object());
  }
  json frame(json args) {
    args["preview"] = false;
    args["expected_revision"] = m.history().revision();
    return ok("generate_frame", args);
  }
  json foundation(json args) {
    args["preview"] = false;
    args["expected_revision"] = m.history().revision();
    return ok("generate_foundation", args);
  }
  double level(const json& made, const std::string& key) {
    const std::string id = made.at("levels").at(key);
    for (const auto& l : m.levels())
      if (l.id == id) return l.elevation;
    ADD_FAILURE() << key;
    return 0;
  }
  struct Part {
    std::string kind, key, id;
    double x0, y0, z0, x1, y1, z1;
    double cx() const { return (x0 + x1) / 2; }
    double cy() const { return (y0 + y1) / 2; }
    bool covers(double x, double y) const { return x > x0 - 1 && x < x1 + 1 && y > y0 - 1 && y < y1 + 1; }
  };
  std::vector<Part> parts(const std::string& kind, bool marks = false) {
    std::vector<Part> out;
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind");
      if (k == o.attributes.end() || k->second != kind) continue;
      const auto key = o.attributes.find("frame_key");
      if (!marks && (key == o.attributes.end() || o.attributes.count("display_only"))) continue;
      Part p{k->second, key == o.attributes.end() ? std::string() : key->second, o.id};
      m.document().worldBounds(o).Get(p.x0, p.y0, p.z0, p.x1, p.y1, p.z1);
      out.push_back(p);
    }
    return out;
  }
  const Object& object(const Part& p) { return *m.document().find(p.id); }
  // One storey of 6 × 4 bays, walls all round (FL at the frame's 1FL is not known before the frame: walls from 600).
  ObjectId north;
  void storey(double base = 600, double height = 2400) {
    ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})},
                       {"type", "exterior_siding"}, {"base", base}, {"height", height}});
    for (const auto& o : m.document().objects()) {
      if (!o.attributes.count("kind") || o.attributes.at("kind") != "wall") continue;
      double a, b, c, d, e, f;
      m.document().worldBounds(o).Get(a, b, c, d, e, f);
      if (b > 4 * M - 300) north = o.id;  // the north wall (its south face at y = 4M less half its thickness)
    }
  }
  ObjectId wall(json points, double base = 600, double height = 2400) {
    return ok("create_wall", {{"points", points}, {"type", "interior_board"}, {"base", base}, {"height", height}}).at("ids")[0];
  }
};
}  // namespace

// D-12: a 玄関 door in the outer wall over an earth floor: the sill is cut over the door's width (no sill in the
// doorway), each cut end held by an anchor bolt; the foundation made from the frame lowers its stem there under the 土間
// concrete (its top the earth floor's top less its thickness) and goes on round (the footing is not cut).
TEST_F(FloorFound, AnEntranceDoorCutsTheSillAndLowersTheStem) {
  storey();
  // the door in the north wall, x = 5M (the earth floor's bays 4..6 × 3..4), 900 wide, to the floor
  ok("place_openings", {{"host", north}, {"face_normal", {0, 1, 0}}, {"at", {5 * M, 4 * M, 1600}}, {"width", 900},
                        {"height", 2000}, {"sill", 0}});
  const json first = frame({{"from_walls", true}});
  const std::string id = first.at("frame");
  const json made = frame({{"replace", id}, {"inputs", {{"earth_floors", json::array({{{"x", {4, 6}}, {"y", {3, 4}}}})}}}});
  ASSERT_EQ(made.at("entrance_cuts").size(), 1u) << made.at("entrance_cuts").dump();
  bool under = false, west = false, east = false;
  for (const auto& s : parts("sill")) {
    if (s.covers(5 * M, 4 * M)) under = true;
    if (s.covers(5 * M - 500, 4 * M)) west = true;
    if (s.covers(5 * M + 500, 4 * M)) east = true;
  }
  EXPECT_FALSE(under) << "a sill under the 玄関 door";
  EXPECT_TRUE(west && east) << "the sill either side of the door";
  int nearCuts = 0;
  for (const auto& b : parts("anchor_bolt", true)) {
    if (std::abs(b.cy() - 4 * M) > 100) continue;
    EXPECT_FALSE(b.cx() > 5 * M - 450 && b.cx() < 5 * M + 450) << "a bolt in the doorway at x " << b.cx();
    // docs/406 その 30: 200 from the middle of the door's side column (or from the cut where none stands)
    double way = b.cx() < 5 * M ? -1 : 1, from = 5 * M + way * 450;
    for (const auto& c : parts("column"))
      if (std::abs(c.cy() - 4 * M) < 1 && std::abs(c.cx() - from) < 70 && c.z0 < b.z1 + 50) from = c.cx();
    if (std::abs(b.cx() - (from + way * 200)) < 5) ++nearCuts;
  }
  EXPECT_EQ(nearCuts, 2) << "a bolt 200 mm in from each door column's middle";
  // the foundation, with the earth floor's concrete (its top 180 under the FL)
  const double fl = level(made, "first_fl");
  const json f = foundation({{"inputs", {{"frame", id},
                                         {"earth_floors", json::array({{{"outline", json::array({{4 * M, 3 * M}, {6 * M, 3 * M}, {6 * M, 4 * M}, {4 * M, 4 * M}})},
                                                                        {"top_z", fl - 180}}})}}}});
  ASSERT_EQ(f.value("entrances", json::array()).size(), 1u) << f.dump().substr(0, 1500);
  EXPECT_NEAR(f.at("entrances")[0].at("stem_top_z").get<double>(), fl - 180 - 150, 1e-6);
  // the stem's top in the doorway is that (its top elsewhere the foundation's)
  const auto stems = parts("foundation_stem", true);
  ASSERT_EQ(stems.size(), 1u);
  EXPECT_NEAR(stems[0].z1, f.at("top_z").get<double>(), 1e-6);
  const auto footings = parts("foundation_footing", true);
  ASSERT_EQ(footings.size(), 1u);
}

// D-13: the underfloor's compartments (parted by the interior stems) all reached through 人通口: as few as join them,
// on interior runs clear of the columns standing there; given ones kept, the added ones made again each time (not piled
// up), passages_auto false leaves them out.
TEST_F(FloorFound, EveryUnderfloorCompartmentIsReached) {
  const json made = frame({{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1},
                                       {"interior_sills", json::array({{{"from", {3, 0}}, {"to", {3, 4}}}, {{"from", {0, 2}}, {"to", {3, 2}}}})}}}});
  const std::string id = made.at("frame");
  const json f = foundation({{"inputs", {{"frame", id}}}});
  ASSERT_TRUE(f.contains("underfloor_passages")) << f.dump().substr(0, 1500);
  const json p = f.at("underfloor_passages");
  EXPECT_EQ(p.at("compartments"), 3);
  EXPECT_TRUE(p.at("joined").get<bool>()) << p.dump();
  ASSERT_EQ(p.at("added").size(), 2u) << p.dump();
  std::vector<std::pair<double, double>> columns;
  for (const auto& c : parts("column")) columns.push_back({c.cx(), c.cy()});
  for (const auto& a : p.at("added")) {
    const double x = a.at("at")[0], y = a.at("at")[1];
    EXPECT_TRUE(std::abs(x - 3 * M) < 1 || std::abs(y - 2 * M) < 1) << a.dump();  // on an interior run
    EXPECT_TRUE(a.value("auto", false));
    for (const auto& [cx, cy] : columns)
      if (std::abs(cx - x) < 1 || std::abs(cy - y) < 1)
        EXPECT_GE(std::hypot(cx - x, cy - y), 300 + 52.5 + 50 - 1) << "a passage under a column " << a.dump();
  }
  // made again: the same two, not four
  const std::string plan = f.at("foundation");
  const json again = foundation({{"replace", plan}});
  EXPECT_EQ(again.at("underfloor_passages").at("added").size(), 2u);
  // lane bugfix1 (review 1): the added ones are the plan's record (auto_passages), not its inputs
  EXPECT_FALSE(again.at("inputs").contains("passages")) << again.at("inputs").dump().substr(0, 800);
  EXPECT_EQ(again.at("auto_passages").size(), 2u);
  // a passage given on X4 joins two: one more is added
  const json given = foundation({{"replace", plan}, {"inputs", {{"passages", json::array({{{"at", {3 * M, 3 * M}}}})}}}});
  EXPECT_EQ(given.at("underfloor_passages").at("added").size(), 1u) << given.at("underfloor_passages").dump();
  EXPECT_EQ(given.at("inputs").at("passages").size(), 1u);
  EXPECT_EQ(given.at("auto_passages").size(), 1u);
  // none added when asked so
  const json off = foundation({{"replace", plan}, {"inputs", {{"passages_auto", false}}}});
  EXPECT_FALSE(off.contains("underfloor_passages"));
  EXPECT_EQ(off.at("inputs").at("passages").size(), 1u);
}

// D-17: the second floor's beams: 大梁 along Y on every second grid line (@1,820) and on a wall's line, the beams across
// them 小梁 (one direction, @910, a smaller section, marked), a wall's row 大梁; nothing on a secondary (半間) row; nothing
// clashes. floor_beams "grid" keeps the old layout.
TEST_F(FloorFound, TheSecondFloorHasMainBeamsAndSecondaryBeamsOneWay) {
  const json made = frame({{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2},
                                       {"interior_sills", json::array({{{"from", {0, 2}}, {"to", {6, 2}}}})}}}});
  std::set<int> lines;
  for (const auto& b : parts("floor_beam"))
    if (b.key.rfind("floor/2/beam/", 0) == 0) lines.insert(static_cast<int>(std::lround(b.cx() / M)));
  EXPECT_EQ(lines, (std::set<int>{1, 3, 5}));
  int secondary = 0, main = 0;
  for (const auto& b : parts("floor_beam")) {
    if (b.key.rfind("floor2/cross/", 0) != 0) continue;
    const int row = static_cast<int>(std::lround(b.cy() / M));
    const double depth = b.z1 - b.z0;
    if (row == 2) {
      EXPECT_NEAR(depth, 240, 1) << b.key;  // under the interior sill's line (a wall): 大梁
      ++main;
    } else {
      EXPECT_NEAR(depth, 150, 1) << b.key;
      EXPECT_EQ(object(b).attributes.count("floor_beam_grade") ? object(b).attributes.at("floor_beam_grade") : "", "小梁");
      ++secondary;
    }
  }
  EXPECT_EQ(main, 4);        // row 2: 0-1, 1-3, 3-5, 5-6
  EXPECT_EQ(secondary, 8);   // rows 1 and 3
  EXPECT_EQ(made.at("floor_beams").at("cross_secondary"), 8);
  const json checked = ok("check_frame");
  EXPECT_EQ(checked.at("counts").at("fail"), 0) << checked.dump().substr(0, 2500);
  // the old layout
  const json grid = frame({{"replace", made.at("frame")}, {"inputs", {{"floor_beams", "grid"}}}});
  lines.clear();
  for (const auto& b : parts("floor_beam")) {
    if (b.key.rfind("floor/2/beam/", 0) == 0) lines.insert(static_cast<int>(std::lround(b.cx() / M)));
    if (b.key.rfind("floor2/cross/", 0) == 0) EXPECT_NEAR(b.z1 - b.z0, 240, 1) << b.key;
  }
  EXPECT_EQ(lines, (std::set<int>{1, 2, 3, 4, 5}));
  EXPECT_EQ(grid.at("floor_beams").at("layout"), "grid");
}

// D-18・D-24: the 床伏図 and 小屋伏図 mark the joints of their horizontal members (not the sills' only), and the 1階床伏図
// outlines the sills and marks the columns standing on them.
TEST_F(FloorFound, TheFramingPlansMarkJointsSillsAndColumns) {
  // 8 × 5 bays (7,280 and 4,550 > the 4,000 stock): the long horizontal members have joints
  frame({{"inputs", {{"x_bays", 8}, {"y_bays", 5}, {"storeys", 2}}}});
  for (const char* preset : {"first_floor", "second_floor", "roof"}) {
    const auto spec = draw::framingView(m.document(), preset, "", false, {});
    ASSERT_TRUE(spec.ok()) << preset;
    const auto view = draw::makeView(m.document(), *spec);
    ASSERT_TRUE(view.ok()) << preset;
    EXPECT_TRUE(view->symbols.count("member_joint")) << preset;
    if (std::string(preset) == "first_floor") {
      EXPECT_TRUE(view->symbols.count("floor_plan_sill"));
      // lane structdraw (S3 の凡例): the 1階柱 a square, a through column's in its large ring
      EXPECT_TRUE(view->symbols.count("frame_column") || view->symbols.count("frame_through"));
    } else {
      EXPECT_FALSE(view->symbols.count("floor_plan_sill")) << preset;
    }
  }
}

// D-24: a bathroom (a unit bath): no floor framing inside it (girders, joists, boards, floor posts), a sill on each of its
// sides; given by grid indices, or found from a room that is a bathroom alone.
TEST_F(FloorFound, NoFloorFramingUnderTheBathroom) {
  storey();
  wall(json::array({{0, 3 * M}, {2 * M, 3 * M}, {2 * M, 4 * M}}));
  const json first = frame({{"from_walls", true}});
  const double fl = level(first, "first_fl");
  (void)fl;
  ok("create_room", {{"at", {M, 3.5 * M}}, {"base", 600}, {"name", "浴室"}});
  const json made = frame({{"replace", first.at("frame")}});
  ASSERT_EQ(made.at("bath_floors").size(), 1u) << made.at("bath_floors").dump();
  EXPECT_EQ(made.at("bath_floors")[0].at("status"), "made") << made.at("bath_floors").dump();
  EXPECT_EQ(made.at("bath_floors")[0].at("x"), json::array({0, 2}));
  EXPECT_EQ(made.at("bath_floors")[0].at("y"), json::array({3, 4}));
  // a part reaching into the bathroom (past its sides by more than half a joist's width: one on a side line stays, as
  // along an earth floor's)
  const auto inside = [](const Part& p) { return p.x1 > 30 && p.x0 < 2 * M - 30 && p.y1 > 3 * M + 30 && p.y0 < 4 * M - 30; };
  for (const char* kind : {"floor_girder", "joist", "floor_sheathing"})
    for (const auto& p : parts(kind))
      if (p.key.rfind("floor/1", 0) == 0 || p.key.rfind("floor/post", 0) == 0) EXPECT_FALSE(inside(p)) << kind << " " << p.key;
  for (const auto& p : parts("floor_post", true)) EXPECT_FALSE(inside(p)) << p.key;
  bool southSide = false, eastSide = false;
  for (const auto& s : parts("sill")) {
    if (s.covers(M, 3 * M)) southSide = true;
    if (s.covers(2 * M, 3.5 * M)) eastSide = true;
  }
  EXPECT_TRUE(southSide && eastSide);
  // bath_floors false: the floor framing as before
  const json kept = frame({{"replace", made.at("frame")}, {"inputs", {{"bath_floors", false}}}});
  EXPECT_TRUE(kept.at("bath_floors").empty());
  bool any = false;
  for (const auto& p : parts("joist")) any |= inside(p);
  EXPECT_TRUE(any);
}

// D-26: the floor's build-up: told in the result (sill top to 1FL, the layers); floor_buildup "standard" stacks a 12 mm
// board and a 12 mm finish on the joists (1FL 24 mm higher); "as_given" leaves the levels as they were (lane ownerans1:
// "standard" is the default now, docs/lanes/ownerans1.md).
TEST_F(FloorFound, TheFloorBuildUpIsStacked) {
  const json given = frame({{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"floor_buildup", "as_given"}}}});
  const double sill = level(given, "sill_top"), fl = level(given, "first_fl");
  EXPECT_NEAR(fl - sill, 60, 1e-6);
  EXPECT_FALSE(given.at("floor_buildup").at("complete").get<bool>());
  // a frame made with it (a frame made again keeps the levels it stands on: set_levels moves them)
  ok("delete", {{"ids", json::array({given.at("frame")})}});
  const json standard = frame({{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"floor_buildup", "standard"}}}});
  EXPECT_NEAR(level(standard, "first_fl") - level(standard, "sill_top"), 60 + 12 + 12, 1e-6);
  EXPECT_TRUE(standard.at("floor_buildup").at("complete").get<bool>());
  // the board's top under the finish: the joists' top + 12, the FL 12 over it
  for (const auto& b : parts("floor_sheathing")) EXPECT_NEAR(b.z1, level(standard, "first_fl") - 12, 1e-6) << b.key;
}

// D-12: a 玄関 door whose edges run into the grid columns beside it (a 924 door between two columns 910 apart: the
// columns stay as its side columns): the sill is kept under each column (the cut stops at their faces).
TEST_F(FloorFound, TheSillStaysUnderTheColumnsAtTheDoorsEdges) {
  storey();
  ok("place_openings", {{"host", north}, {"face_normal", {0, 1, 0}}, {"at", {4.5 * M, 4 * M, 1600}}, {"width", 924},
                        {"height", 2000}, {"sill", 0}});
  const json first = frame({{"from_walls", true}});
  const json made = frame({{"replace", first.at("frame")}, {"inputs", {{"earth_floors", json::array({{{"x", {4, 6}}, {"y", {3, 4}}}})}}}});
  ASSERT_EQ(made.at("entrance_cuts").size(), 1u) << made.at("entrance_cuts").dump();
  const double from = made.at("entrance_cuts")[0].at("from"), to = made.at("entrance_cuts")[0].at("to");
  EXPECT_GT(from, 4 * M + 50) << "the column at X5 keeps its sill";
  EXPECT_LT(to, 5 * M - 50) << "the column at X6 keeps its sill";
  bool middle = false;
  for (const auto& s : parts("sill")) middle |= s.covers(4.5 * M, 4 * M);
  EXPECT_FALSE(middle);
  const json checked = ok("check_frame");
  EXPECT_EQ(checked.at("counts").at("fail"), 0) << checked.dump().substr(0, 2000);
}

// D-17: a stairwell in the second floor: its sides are 大梁 (no trimmer hangs off a 小梁's side), and nothing clashes or
// is left without a support.
TEST_F(FloorFound, AStairwellIsFramedByMainBeams) {
  const json made = frame({{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2},
                                       {"floor_openings", json::array({{{"storey", 2}, {"x", {2, 4}}, {"y", {1, 3}}}})}}}});
  std::set<int> lines;
  for (const auto& b : parts("floor_beam")) {
    if (b.key.rfind("floor/2/beam/", 0) == 0) lines.insert(static_cast<int>(std::lround(b.cx() / M)));
    if (b.key.rfind("floor2/cross/", 0) == 0) {
      const int row = static_cast<int>(std::lround(b.cy() / M));
      if ((row == 1 || row == 3) && b.cx() > 2 * M && b.cx() < 4 * M) EXPECT_NEAR(b.z1 - b.z0, 240, 1) << b.key;
    }
    EXPECT_EQ(b.key.find("floor/opening/"), std::string::npos) << b.key;
  }
  EXPECT_TRUE(lines.count(2) && lines.count(4));
  const json checked = ok("check_frame");
  EXPECT_EQ(checked.at("counts").at("fail"), 0) << checked.dump().substr(0, 2000);
}

// Lane drawreview5: the stem lowered under the 玄関's door has a row of its own in the 基礎・地盤説明書 (never 規定内 under
// 300 mm), and the section's sheet says where it is lowered.
TEST_F(FloorFound, TheLoweredStemIsToldOnTheFoundationSheets) {
  storey();
  ok("place_openings", {{"host", north}, {"face_normal", {0, 1, 0}}, {"at", {5 * M, 4 * M, 1600}}, {"width", 900},
                        {"height", 2000}, {"sill", 0}});
  const json first = frame({{"from_walls", true}});
  const std::string id = first.at("frame");
  const json made = frame({{"replace", id}, {"inputs", {{"earth_floors", json::array({{{"x", {4, 6}}, {"y", {3, 4}}}})}}}});
  const double fl = level(made, "first_fl");
  const json f = foundation({{"inputs", {{"frame", id},
                                         {"earth_floors", json::array({{{"outline", json::array({{4 * M, 3 * M}, {6 * M, 3 * M}, {6 * M, 4 * M}, {4 * M, 4 * M}})},
                                                                        {"top_z", fl - 180}}})}}}});
  const double low = f.at("top_z").get<double>() - f.at("entrances")[0].at("stem_top_z").get<double>();
  ASSERT_GT(low, 1.0);
  const std::string words = "基礎天端より " + std::to_string(std::lround(low)) + " mm 低い";
  int rows = 0;
  for (const auto& r : foundationGroundStudy(m.document()).rows) {
    if (r.item != "玄関の戸の下で下げた立上りの地上部分の高さ") continue;
    ++rows;
    EXPECT_NE(r.value.find(words), std::string::npos) << r.value;
    EXPECT_TRUE(r.result == "要確認" || r.result == "未入力") << r.value << " " << r.result;
  }
  EXPECT_EQ(rows, 1);
  const auto detail = foundationDetailView(m.document());
  ASSERT_TRUE(detail);
  bool told = false;
  for (const auto& n : detail->calculationNotes) told = told || (n.find("玄関の戸の下は、立上りをこの断面より下げています") == 0 && n.find(words) != std::string::npos);
  EXPECT_TRUE(told);
}
