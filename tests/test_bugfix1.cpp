// Lane bugfix1 (docs/lanes/bugfix1.md): the review of the week's merges (codereview_week.md: 確実 1〜6, ありそう 7・8)
// and the hands-on run's step 9 (handson.md 9-1, 9-2), each on a small house of these tests' own (not an example's), so
// the fixes hold for any house.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/SiteFit.h"
#include "../src/core/src/DrawingInternal.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
constexpr double FL1 = 550, FL2 = 3450, PLATE = 6300;

struct BugFix1 : testing::Test {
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
  ObjectId wall(json points, double base, double height, const char* type = "interior_board") {
    return ok("create_wall", {{"points", points}, {"type", type}, {"base", base}, {"height", height}}).at("ids")[0];
  }
  json make(json args = {{"from_walls", true}}) {
    const json preview = ok("generate_frame", args);
    args["preview"] = false;
    args["expected_revision"] = preview.value("revision", -1);
    return ok("generate_frame", args);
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
  struct Part {
    std::string kind, key, id;
    double x0, y0, z0, x1, y1, z1;
    double cx() const { return (x0 + x1) / 2; }
    double cy() const { return (y0 + y1) / 2; }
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
  std::string attr(const std::string& id, const std::string& key) {
    const Object* o = m.document().find(id);
    if (!o) return {};
    const auto a = o->attributes.find(key);
    return a == o->attributes.end() ? std::string() : a->second;
  }
  // The hands-on run's house (handson.md 段 1〜6, as the coordinator gave it): the first storey 7,280 × 5,460 (8 × 6
  // bays), the second 4,550 × 5,460 over its west part, a gable roof over the second storey and a 下屋 (片流れ) to the
  // east over the first; interior walls on both storeys.
  void handsOnHouse() {
    ok("create_wall", {{"points", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}})},
                       {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_wall", {{"points", json::array({{0, 0}, {5 * M, 0}, {5 * M, 6 * M}, {0, 6 * M}, {0, 0}})},
                       {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
    wall(json::array({{3 * M, 0}, {3 * M, 6 * M}}), FL1, FL2 - FL1);
    wall(json::array({{0, 3 * M}, {3 * M, 3 * M}}), FL1, FL2 - FL1);
    wall(json::array({{0, 3 * M}, {5 * M, 3 * M}}), FL2, PLATE - FL2);
    const json main = ok("create_roof", {{"outline", json::array({{0, 0}, {5 * M, 0}, {5 * M, 6 * M}, {0, 6 * M}})}, {"kind", "gable"},
                                         {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
    const json low = ok("create_roof", {{"outline", json::array({{5 * M, 0}, {8 * M, 0}, {8 * M, 6 * M}, {5 * M, 6 * M}})},
                                        {"kind", "shed"}, {"height", FL2}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450},
                                        {"fall", {1, 0}}, {"wall_sides", json::array({3})}});
    // as the hands-on run did (段 5): the walls fitted up to the roofs (壁の上端を屋根に合わせる)
    ok("fit_walls_to_roof", {{"roof", main.at("id")}});
    ok("fit_walls_to_roof", {{"roof", low.at("id")}});
    // a 掃き出し on the first storey's south wall under the second storey's south-east corner (x = 5M), and a window on
    // the second storey's south wall
    ObjectId south1, south2;
    for (const auto& o : m.document().objects()) {
      if (!o.attributes.count("kind") || o.attributes.at("kind") != "wall") continue;
      double a, b, c, d, e, f;
      m.document().worldBounds(o).Get(a, b, c, d, e, f);
      if (e < 300 && d > 7 * M && f < FL2 + 100) south1 = o.id;
      if (e < 300 && c > FL2 - 100) south2 = o.id;
    }
    ok("place_openings", {{"host", south1}, {"face_normal", {0, -1, 0}}, {"at", {5 * M, 0, FL1 + 1000}},
                          {"width", 1690}, {"height", 2000}, {"sill", 0}});
    ok("place_openings", {{"host", south2}, {"face_normal", {0, -1, 0}}, {"at", {1.5 * M, 0, FL2 + 1500}},
                          {"width", 1200}, {"height", 1100}, {"sill", 900}});
  }
  // The hands-on report's own house (handson.md 冒頭): 総 2 階 7,280 × 6,370, a gable roof.
  void boxHouse() {
    const json outline = json::array({{0, 0}, {8 * M, 0}, {8 * M, 7 * M}, {0, 7 * M}, {0, 0}});
    ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
    wall(json::array({{4 * M, 0}, {4 * M, 7 * M}}), FL1, FL2 - FL1);
    wall(json::array({{0, 4 * M}, {8 * M, 4 * M}}), FL2, PLATE - FL2);
    const json roof = ok("create_roof", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 7 * M}, {0, 7 * M}})}, {"kind", "gable"},
                                         {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
    ok("fit_walls_to_roof", {{"roof", roof.at("id")}});  // as the hands-on run did
  }
  // check_frame's fails: rule → "kindA×kindB" texts
  std::map<std::string, std::vector<std::string>> fails(json* all = nullptr) {
    std::map<std::string, std::vector<std::string>> out;
    const json c = ok("check_frame");
    if (all) *all = c;
    for (const auto& r : c.at("results")) {
      if (r.at("status") != "fail") continue;
      std::string kinds;
      for (const auto& t : r.value("targets", json::array())) kinds += (kinds.empty() ? "" : "×") + attr(t, "kind");
      out[r.at("rule").get<std::string>()].push_back(kinds + " " + r.value("reason_code", std::string()));
    }
    return out;
  }
};
}  // namespace

// handson 9-1: every row of check_frame whose measured value names a place ("at") also carries the list of its supports
// (the frame check panel counts them), whatever the reason of the row.
TEST_F(BugFix1, FrameCheckRowsWithAPlaceCarryTheirSupports) {
  handsOnHouse();
  make();
  json all;
  fails(&all);
  int withAt = 0;
  for (const auto& r : all.at("results")) {
    const json& measured = r.at("measured");
    if (!measured.is_object() || !measured.contains("at")) continue;
    ++withAt;
    EXPECT_TRUE(measured.contains("supports") && measured.at("supports").is_array()) << r.dump().substr(0, 600);
  }
  EXPECT_GT(withAt, 0);
}

// handson 9-2: a frame made from walls has, right after it is made, no fail its user cannot mend: no COM-01 (a volume
// overlap) between members the frame made itself - the 垂木 sit on the 桁 (their seat cut: 垂木の欠き・載せ掛け) also when
// the walls were fitted up to the roof (their tops slope across their thickness: the 桁天端 is read on their 芯).
TEST_F(BugFix1, FrameFromWallsHasNoOverlapOfItsOwnMembers) {
  for (int house = 0; house < 2; ++house) {
    SCOPED_TRACE(house ? "box house" : "hands-on house");
    m.newDocument();
    if (house) boxHouse(); else handsOnHouse();
    make();
    // no fail at all right after it is made (the person has nothing of the frame's own to mend); before this lane the
    // 桁 stood 26 mm over the 垂木's seat on walls fitted up to the roof: COM-01 on every 垂木 (45 and 57 here)
    const auto f = fails();
    EXPECT_TRUE(f.empty()) << json(f).dump().substr(0, 3000);
  }
}

// Review 1: the 人通口 added so every underfloor compartment is reached are the plan's record (manifest auto_passages),
// not the person's inputs: the same inputs made again are "unchanged", the 20 given at most do not count them, and a
// plan saved before (the added ones among inputs.passages, "auto": true) is read the same way.
TEST_F(BugFix1, AddedPassagesAreKeptApartFromTheInputs) {
  const json made = frame({{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1},
                                       {"interior_sills", json::array({{{"from", {3, 0}}, {"to", {3, 4}}}, {{"from", {0, 2}}, {"to", {3, 2}}}})}}}});
  const std::string id = made.at("frame");
  const json f = foundation({{"inputs", {{"frame", id}}}});
  ASSERT_EQ(f.at("underfloor_passages").at("added").size(), 2u) << f.dump().substr(0, 1500);
  for (const auto& p : f.at("inputs").value("passages", json::array())) EXPECT_FALSE(p.value("auto", false)) << p.dump();
  ASSERT_EQ(f.value("auto_passages", json::array()).size(), 2u) << f.dump().substr(0, 1500);
  const std::string plan = f.at("foundation");
  const auto manifest = [&] { return json::parse(m.document().find(plan)->attributes.at("foundation_plan")); };
  EXPECT_EQ(manifest().value("auto_passages", json::array()).size(), 2u);
  EXPECT_FALSE(manifest().at("inputs").contains("passages")) << manifest().at("inputs").dump();
  // the same inputs again (no replace): unchanged, not "同じ土台の基礎計画があります"
  const json same = foundation({{"inputs", {{"frame", id}}}});
  EXPECT_TRUE(same.value("unchanged", false)) << same.dump().substr(0, 600);
  // the 基礎・地盤説明書 and the stems still read the added ones
  bool told = false;
  const json table = ok("foundation_ground_table");
  for (const auto& r : table.at("rows"))
    if (r.size() > 2 && r[1] == "人通口") told = r[2].get<std::string>().find("足した物 2") != std::string::npos;
  EXPECT_TRUE(told) << table.dump().substr(0, 3000);
  // a plan saved before this lane: the added ones (here more than 20 with a given one) among inputs.passages
  json old = manifest();
  json rows = json::array({{{"at", {3 * M, 3 * M}}, {"width", 600}, {"height", 330}, {"along", {0, 1}}}});
  for (int k = 0; k < 10; ++k)
    for (const auto& a : old.at("auto_passages")) rows.push_back(a);
  old.at("inputs")["passages"] = rows;
  old.erase("auto_passages");
  ASSERT_TRUE(m.setAttribute({plan}, "foundation_plan", old.dump()));
  const json again = foundation({{"replace", plan}});
  ASSERT_EQ(again.at("inputs").at("passages").size(), 1u) << again.at("inputs").dump().substr(0, 800);
  EXPECT_EQ(again.at("auto_passages").size(), 1u) << again.dump().substr(0, 800);
  EXPECT_FALSE(json::parse(m.document().find(plan)->attributes.at("foundation_plan")).at("inputs").at("passages")[0].value("auto", false));
  // read before: the same inputs given again over an old record are unchanged too
  old = manifest();
  json legacy = old.at("inputs").at("passages");
  for (const auto& a : old.at("auto_passages")) legacy.push_back(a);
  old.at("inputs")["passages"] = legacy;
  old.erase("auto_passages");
  ASSERT_TRUE(m.setAttribute({plan}, "foundation_plan", old.dump()));
  const json legacySame = foundation({{"inputs", {{"frame", id}, {"passages", json::array({{{"at", {3 * M, 3 * M}}}})}}}});
  EXPECT_TRUE(legacySame.value("unchanged", false)) << legacySame.dump().substr(0, 600);
}

// Review 6: an added passage keeps 50 mm clear of the face of the column standing on its run, whatever the column's
// section (a 120 角 here, not the 105 the planning assumed). The passages 1,615 wide (the given one's size): on X4
// between the column at Y3 and the outer stem the stretch held 1,617.5 with a 105 column: the passage left 43.75 mm.
TEST_F(BugFix1, AddedPassagesKeepClearOfTheColumnsOwnFace) {
  ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})},
                     {"type", "exterior_siding"}, {"base", 600}, {"height", 2400}});
  wall(json::array({{3 * M, 0}, {3 * M, 4 * M}}), 600, 2400);
  wall(json::array({{0, 2 * M}, {3 * M, 2 * M}}), 600, 2400);
  const json made = make({{"from_walls", true}, {"inputs", {{"sections", {{"column", "TIMBER-120x120"}}}}}});
  const json f = foundation({{"inputs", {{"frame", made.at("frame")}, {"passages", json::array({{{"at", {1.5 * M, 2 * M}}, {"width", 1615}}})}}}});
  const auto columns = parts("column");
  int onRuns = 0;
  for (const auto& a : f.at("underfloor_passages").at("added")) {
    const double x = a.at("at")[0], y = a.at("at")[1], w = a.at("width");
    const bool alongY = std::abs(a.at("along")[1].get<double>()) > .5;
    for (const auto& c : columns) {
      const double half = (alongY ? c.y1 - c.y0 : c.x1 - c.x0) / 2;
      if (alongY ? std::abs(c.cx() - x) > 1 : std::abs(c.cy() - y) > 1) continue;  // not on its run
      ++onRuns;
      const double apart = alongY ? std::abs(c.cy() - y) : std::abs(c.cx() - x);
      EXPECT_GE(apart, w / 2 + half + 50 - 1) << "a passage " << apart << " from a column of half " << half << ": " << a.dump();
    }
  }
  // with the 120 column's face kept 50 clear no stretch of X4 holds 1,615: none added, told (a 105 assumed: one, 43.75 off)
  EXPECT_TRUE(f.at("underfloor_passages").at("added").empty()) << f.at("underfloor_passages").dump().substr(0, 600);
  EXPECT_FALSE(f.at("underfloor_passages").at("joined").get<bool>());
  (void)onRuns;
}

// Review 2・3: a balcony on an east (or west) wall is read as on that wall (not on the Y line its width starts at) and
// carried on cantilevers; the beams run out are of the floor beams' (大梁) section, none a 小梁 (D-17's 幅×150).
TEST_F(BugFix1, ABalconyOnAnEastWallIsCarriedOnMainBeams) {
  const json outline = json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}});
  ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
  ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
  ObjectId east2;
  for (const auto& o : m.document().objects()) {
    if (!o.attributes.count("kind") || o.attributes.at("kind") != "wall") continue;
    double a, b, c, d, e, f;
    m.document().worldBounds(o).Get(a, b, c, d, e, f);
    if (a > 6 * M - 300 && c > FL2 - 100) east2 = o.id;
  }
  ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                     {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
  // its width Y1..Y3 (y = M..3M), 910 out to the east
  ok("create_balcony", {{"host", east2}, {"at", {6 * M + 500, 2 * M}}, {"top", FL2 - 30}, {"width", 2 * M}, {"depth", 910}});
  const json made = make();
  json note;
  for (const auto& n : made.at("overhang_members"))
    if (n.at("kind") == "balcony") note = n;
  ASSERT_TRUE(note.is_object() && note.contains("beams")) << made.at("overhang_members").dump() << made.at("warnings").dump().substr(0, 2000);
  EXPECT_GE(note.at("beams").size(), 2u) << note.dump();
  double mainDepth = 0;
  for (const auto& p : parts("floor_beam"))
    if (attr(p.id, "overhang").empty() && attr(p.id, "floor_beam_grade").empty() && p.key.rfind("floor2/", 0) == 0)
      mainDepth = std::max(mainDepth, p.z1 - p.z0);
  ASSERT_GT(mainDepth, 150);
  int out = 0;
  for (const auto& p : parts("floor_beam")) {
    if (attr(p.id, "overhang") != "cantilever" && !(p.x1 > 6 * M + 300 && p.x0 < 6 * M)) continue;
    if (attr(p.id, "overhang") == "carried") continue;
    ++out;
    EXPECT_GT(p.x1, 6 * M + 700) << p.key << " out under the balcony";
    EXPECT_NE(attr(p.id, "floor_beam_grade"), "小梁") << p.key;
    EXPECT_NEAR(p.z1 - p.z0, mainDepth, 1) << p.key << ": a cantilever of the 大梁's section";
  }
  EXPECT_GE(out, 2);
  const auto f = fails();
  EXPECT_TRUE(!f.count("COM-01")) << json(f).dump().substr(0, 2000);
}

// Lane examplefix6 (例題H X5・Y1、X8・Y1): the 胴差 deeper than the 跳ね出し梁. The column at the wall the cantilever turns on reaches
// it, the 胴差's ends let into its sides; it stopped at the 胴差's underside before, the beam in the air over it.
TEST_F(BugFix1, AColumnReachesTheCantileverItCarriesUnderADeeperRim) {
  const json outline = json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}});
  ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
  ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
  ObjectId east2;
  for (const auto& o : m.document().objects()) {
    if (!o.attributes.count("kind") || o.attributes.at("kind") != "wall") continue;
    double a, b, c, d, e, f;
    m.document().worldBounds(o).Get(a, b, c, d, e, f);
    if (a > 6 * M - 300 && c > FL2 - 100) east2 = o.id;
  }
  ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                     {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
  ok("create_balcony", {{"host", east2}, {"at", {6 * M + 500, 2 * M}}, {"top", FL2 - 30}, {"width", 2 * M}, {"depth", 910}});
  const json made = make({{"from_walls", true}, {"inputs", {{"sections", {{"rim_beam", "TIMBER-105x300"}, {"floor_beam", "TIMBER-105x240"}}}}}});
  int seated = 0, others = 0;
  for (const auto& b : parts("floor_beam")) {
    if (attr(b.id, "overhang") != "cantilever" && attr(b.id, "cantilever_run").empty()) continue;
    for (const auto& c : parts("column")) {
      if (c.z0 > FL1 || std::abs(c.cx() - 6 * M) > 1 || std::abs(c.cy() - b.cy()) > 1) continue;
      ++seated;
      EXPECT_NEAR(c.z1, b.z0, 0.5) << c.key << " under " << b.key;
    }
  }
  EXPECT_GE(seated, 2) << made.at("overhang_members").dump();
  for (const auto& r : parts("rim_beam"))  // away from the balcony the columns stay under the 胴差
    for (const auto& c : parts("column"))
      if (std::abs(r.cx()) < 1 && std::abs(c.cx()) < 1 && c.z0 < FL1 && c.cy() > r.y0 + 1 && c.cy() < r.y1 - 1) {
        ++others;
        EXPECT_NEAR(c.z1, r.z0, 0.5) << c.key;
      }
  EXPECT_GE(others, 1);
  for (const auto& f : siteFits(m.document())) EXPECT_NE(f.kind, "column_short") << f.text;
  const auto f = fails();
  EXPECT_TRUE(!f.count("COM-01") && !f.count("BRC-01")) << json(f).dump().substr(0, 2000);
}

// Review 4: two 玄関 doors on one sill line (a front door and a door to the 土間収納 side by side): the foundation's
// stem is lowered under each door's width only, not from the first door to the second (the sill between them left over
// a lowered stem).
TEST_F(BugFix1, TwoEntranceDoorsOnOneLineEachLowerTheirOwnWidth) {
  ok("create_wall", {{"points", json::array({{0, 0}, {4 * M, 0}, {4 * M, 3 * M}, {0, 3 * M}, {0, 0}})},
                     {"type", "exterior_siding"}, {"base", 600}, {"height", 2400}});
  ObjectId north;
  for (const auto& o : m.document().objects()) {
    if (!o.attributes.count("kind") || o.attributes.at("kind") != "wall") continue;
    double a, b, c, d, e, f;
    m.document().worldBounds(o).Get(a, b, c, d, e, f);
    if (b > 3 * M - 300) north = o.id;
  }
  ok("place_openings", {{"host", north}, {"face_normal", {0, 1, 0}}, {"at", {1.6 * M, 3 * M, 1600}}, {"width", 780},
                        {"height", 2000}, {"sill", 0}});
  ok("place_openings", {{"host", north}, {"face_normal", {0, 1, 0}}, {"at", {3.2 * M, 3 * M, 1600}}, {"width", 780},
                        {"height", 2000}, {"sill", 0}});
  const json first = frame({{"from_walls", true}});
  const std::string id = first.at("frame");
  const json made = frame({{"replace", id}, {"inputs", {{"earth_floors", json::array({{{"x", {1, 4}}, {"y", {2, 3}}}})}}}});
  ASSERT_EQ(made.at("entrance_cuts").size(), 2u) << made.at("entrance_cuts").dump();
  // (the run is shorter than the stock: no joint between the doors, one piece of sill between them)
  const double fl = [&] {
    const std::string l = made.at("levels").at("first_fl");
    for (const auto& v : m.levels())
      if (v.id == l) return v.elevation;
    return 0.0;
  }();
  const json f = foundation({{"inputs", {{"frame", id},
                                         {"earth_floors", json::array({{{"outline", json::array({{1 * M, 2 * M}, {4 * M, 2 * M}, {4 * M, 3 * M}, {1 * M, 3 * M}})},
                                                                        {"top_z", fl - 180}}})}}}});
  ASSERT_EQ(f.value("entrances", json::array()).size(), 2u) << f.value("entrances", json()).dump();
  std::vector<std::pair<double, double>> spans;
  for (const auto& e : f.at("entrances")) {
    const double a = e.at("from")[0], b = e.at("to")[0];
    spans.push_back({std::min(a, b), std::max(a, b)});
  }
  std::sort(spans.begin(), spans.end());
  std::vector<std::pair<double, double>> doors;
  for (const auto& c : made.at("entrance_cuts")) doors.push_back({c.at("from").get<double>(), c.at("to").get<double>()});
  std::sort(doors.begin(), doors.end());
  for (std::size_t k = 0; k < 2; ++k) {
    EXPECT_NEAR(spans[k].first, doors[k].first, 1) << k;
    EXPECT_NEAR(spans[k].second, doors[k].second, 1) << k;
  }
}

// Review 5: BRC-03 reads a brace's storey from its frame's levels: a house whose first storey has no brace (its bearing
// walls all 面材) still has its second storey's braces told (here none under them: 要確認).
TEST_F(BugFix1, UpperBracesAreToldWhenTheFirstStoreyHasNone) {
  frame({{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 2},
                     {"braces", json::array({{{"storey", 2}, {"from", {2, 0}}, {"to", {3, 0}}},
                                             {{"storey", 2}, {"from", {0, 1}}, {"to", {0, 2}}}})}}}});
  int rows = 0;
  const json all = ok("check_frame", {{"rules", {"BRC-03"}}});
  for (const auto& r : all.at("results")) {
    if (r.at("rule") != "BRC-03") continue;
    ++rows;
    EXPECT_EQ(r.at("status"), "not_evaluated") << r.dump().substr(0, 600);
  }
  EXPECT_EQ(rows, 2);
}

// Review 8: on the second storey's plan, a 下屋 (its roof wholly off the second storey's floor) is seen from above whole;
// a roof of one sheet from over the second storey down to the first storey's eaves is this storey's own too (cut).
TEST_F(BugFix1, AOneSheetRoofOverTheUpperStoreyIsNotALeanTo) {
  ok("create_wall", {{"points", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}})},
                     {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
  ok("create_wall", {{"points", json::array({{0, 0}, {5 * M, 0}, {5 * M, 6 * M}, {0, 6 * M}, {0, 0}})},
                     {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
  const json lean = ok("create_roof", {{"outline", json::array({{5 * M, 0}, {8 * M, 0}, {8 * M, 6 * M}, {5 * M, 6 * M}})},
                                       {"kind", "shed"}, {"height", FL2}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450},
                                       {"fall", {1, 0}}});
  const json sheet = ok("create_roof", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}})},
                                        {"kind", "shed"}, {"height", FL2}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450},
                                        {"fall", {1, 0}}});
  const auto floor = draw::detail::storeyFloorOf(m.document(), FL2, FL2 + 1500);
  using Part = draw::detail::LowerStoreyPart;
  EXPECT_EQ(draw::detail::lowerStoreyPart(m.document(), *m.document().find(lean.at("id")), floor), Part::SeenFromAbove);
  EXPECT_EQ(draw::detail::lowerStoreyPart(m.document(), *m.document().find(sheet.at("id")), floor), Part::AsBefore);
}

// Review 7: the second floor's 大梁 are laid by distance (the last line within 1,820 of the one before), not on every
// second line by count: on a 1,820 grid every line inside carries one, and no 小梁 spans more than 1,820.
TEST_F(BugFix1, SecondaryBeamsSpanNoMoreThanTwoModules) {
  frame({{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 2}, {"module", 1820}}}});
  int secondary = 0;
  for (const auto& p : parts("floor_beam")) {
    if (attr(p.id, "floor_beam_grade") != "小梁") continue;
    ++secondary;
    EXPECT_LE(std::max(p.x1 - p.x0, p.y1 - p.y0), 1820 + 1) << p.key;
  }
  EXPECT_GT(secondary, 0);
}

// The owner's rule (decided by the usual practice): the uprights beside an opening (D-1's 窓柱・戸の柱) on the second
// storey stand on the 胴差 without the 上階柱 / 受け梁 marks; the beams' reference check still counts them.
TEST_F(BugFix1, OpeningPostsAreNoUpperColumnsOnBeams) {
  const json outline = json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}});
  ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
  ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
  ObjectId south2;
  for (const auto& o : m.document().objects()) {
    if (!o.attributes.count("kind") || o.attributes.at("kind") != "wall") continue;
    double a, b, c, d, e, f;
    m.document().worldBounds(o).Get(a, b, c, d, e, f);
    if (e < 300 && c > FL2 - 100) south2 = o.id;
  }
  ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                     {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
  ok("place_openings", {{"host", south2}, {"face_normal", {0, -1, 0}}, {"at", {2.5 * M, 0, FL2 + 1500}},
                        {"width", 1200}, {"height", 1100}, {"sill", 900}});
  const json made = make();
  std::set<std::string> posts;
  for (const auto& p : parts("column"))
    if (!attr(p.id, "opening_post").empty()) {
      posts.insert(p.key);
      EXPECT_TRUE(attr(p.id, "upper_column_on_beam").empty()) << p.key;
      EXPECT_TRUE(attr(p.id, "beam_over_opening").empty()) << p.key;
    }
  ASSERT_FALSE(posts.empty()) << "no 窓柱 made";
  for (const auto& n : made.value("upper_columns_on_beams", json::array())) EXPECT_FALSE(posts.count(n.at("column"))) << n.dump();
  for (const auto& kind : {"rim_beam", "floor_beam"})
    for (const auto& b : parts(kind))
      for (const auto& key : posts) EXPECT_EQ(attr(b.id, "carries_columns").find(key), std::string::npos) << b.key;
}

// The owner's rule: a frame made before the week's defaults changed (its record without defaults_version), made again,
// keeps the new defaults and is told which it took, with the inputs that give the old layout; a frame made now is not.
TEST_F(BugFix1, AFrameMadeBeforeTellsTheDefaultsThatChanged) {
  const json made = frame({{"inputs", {{"x_bays", 4}, {"y_bays", 3}, {"storeys", 2}}}});
  const std::string id = made.at("frame");
  const json now = frame({{"replace", id}});
  EXPECT_FALSE(now.contains("defaults_changed")) << now.at("defaults_changed").dump();
  // the same frame as a file saved before: its record without defaults_version
  json file = json::parse(doc::serializeDocument(m.document()));
  int found = 0;
  std::function<void(json&)> strip = [&](json& j) {
    if (j.is_object()) {
      for (auto& [k, v] : j.items()) {
        if (k == "constructionFrame" && v.is_string()) {
          json manifest = json::parse(v.get<std::string>());
          if (manifest.erase("defaults_version")) ++found;
          v = manifest.dump();
        } else strip(v);
      }
    } else if (j.is_array())
      for (auto& v : j) strip(v);
  };
  strip(file);
  ASSERT_EQ(found, 1);
  const std::string path = testing::TempDir() + "bugfix1_old_frame.sbr";
  {
    std::FILE* f = std::fopen(path.c_str(), "wb");
    ASSERT_TRUE(f);
    const std::string text = file.dump();
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
  }
  ASSERT_TRUE(m.load(path));
  const json again = frame({{"replace", id}});
  ASSERT_TRUE(again.contains("defaults_changed")) << again.value("warnings", json()).dump().substr(0, 1500);
  const json& changed = again.at("defaults_changed");
  EXPECT_EQ(changed.at("restore_inputs").value("through_columns", std::string()), "perimeter");
  EXPECT_EQ(changed.at("restore_inputs").value("floor_beams", std::string()), "grid");
  bool warned = false;
  for (const auto& w : again.at("warnings")) warned |= w.get<std::string>().find("既定が変わった") != std::string::npos;
  EXPECT_TRUE(warned);
  // given back: the old layout, and nothing more is told
  const json back = frame({{"replace", id}, {"inputs", changed.at("restore_inputs")}});
  EXPECT_FALSE(back.contains("defaults_changed"));
}


// research_wall_column 1: 告示1100号 第三第一号's 1/2 (the 耐力壁 other than 準耐力壁等) is of the 必要壁量 that item defines
// (「以下この号において「必要壁量」という」: the earthquake's), not the larger of it and the wind's (令6国交告447号 p.9).
TEST(BugFix1Law, TheHalfRuleOfSemiWallsIsOfTheEarthquakesQuantity) {
  Modeler m;
  const auto brace = [](std::string id, json a, json b) {
    return json{{"id", id}, {"floor", "1"}, {"direction", "Y"}, {"spec", "brace_45x90"}, {"start", a}, {"end", b},
                {"height_mm", 3000}, {"verified", true}};
  };
  const auto semi = [](std::string id, json a, json b) {
    return json{{"id", id}, {"floor", "1"}, {"direction", "Y"}, {"spec", "準耐力壁（構造用合板）"}, {"start", a}, {"end", b},
                {"verified", true},
                {"semi", {{"layers", json::array({{{"material", "board"}, {"base_ratio", 2.5},
                                                   {"base_source", "告示1100号 別表第二(四)項 (は)欄（試験の入力）"}, {"faces", 2},
                                                   {"heights_mm", {2600}}, {"table2_item", "4"}}})},
                          {"clear_height_mm", 2600}, {"ends_continue", false}}}};
  };
  // wind on the Y walls larger than the earthquake: 見付面積 40 m² both ways
  const json floor = {{"id", "1"}, {"name", "1階"}, {"area_m2", 50}, {"weight_kn", 98}, {"wind_x_m2", 40}, {"wind_y_m2", 40},
                      {"walls_complete", true}, {"plan", {{"x", {0, 10000}}, {"y", {0, 4000}}}}};
  const json in = {{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                   {"input_basis", "計算テストの仮想入力（実建物ではない）"}, {"floors", json::array({floor})},
                   {"walls", json::array({brace("a", {0, 0}, {0, 1500}), brace("b", {10000, 0}, {10000, 1500}),
                                          semi("s", {5000, 0}, {5000, 2100}), semi("t", {3000, 0}, {3000, 2100}),
                                          semi("u", {7000, 0}, {7000, 2100})})}};
  const json r = json::parse(*construction::checkWallQuantity(m.document(), json{{"inputs", in}}.dump()));
  json y;
  for (const auto& row : r.at("rows"))
    if (row["floor"] == "1" && row["direction"] == "Y") y = row;
  ASSERT_TRUE(y.is_object()) << r.dump().substr(0, 1500);
  ASSERT_GT(y["wind_m"].get<double>(), y["earthquake_m"].get<double>()) << y.dump();
  const double bearing = y["bearing_m"].get<double>();
  ASSERT_GE(bearing, y["earthquake_m"].get<double>() / 2) << y.dump();
  ASSERT_LT(bearing, y["wind_m"].get<double>() / 2) << y.dump();
  ASSERT_GE(y["existing_m"].get<double>(), y["required_m"].get<double>()) << y.dump();
  EXPECT_EQ(y["semi_rule"], "耐力壁だけで必要壁量の1/2以上") << y.dump();
  EXPECT_EQ(y["status"], "pass") << y.dump();
}

// research_wall_column 3: N値 (柱頭・柱脚) may take the 準耐力壁等 at 0 (but over 1.5) only while, on every storey both ways,
// the 準耐力壁等 counted are 1/2 of the 必要壁量 or less (国住指第147号 第4 3); over it, all of them count.
TEST(BugFix1Law, SemiWallsCountInTheNValuesWhenOverHalf) {
  Modeler m;
  const auto semi = [](std::string id, double a, double b) {
    return json{{"id", id}, {"floor", "1"}, {"direction", "X"}, {"spec", "準耐力壁（構造用合板）"}, {"start", {a, 0}}, {"end", {b, 0}},
                {"verified", true},
                {"semi", {{"layers", json::array({{{"material", "board"}, {"base_ratio", 2.5},
                                                   {"base_source", "告示1100号 別表第二(四)項 (は)欄（試験の入力）"}, {"faces", 1},
                                                   {"heights_mm", {2100}}, {"table2_item", "4"}}})},
                          {"clear_height_mm", 2600}, {"ends_continue", false}}}};
  };
  const auto brace = [](std::string id, double a, double b) {
    return json{{"id", id}, {"floor", "1"}, {"direction", "X"}, {"spec", "brace_45x90"}, {"start", {a, 0}}, {"end", {b, 0}},
                {"height_mm", 2700}, {"verified", true}};
  };
  const auto run = [&](json walls) {
    const json floor = {{"id", "1"}, {"name", "1階"}, {"area_m2", 13.25}, {"weight_kn", 30}, {"wind_x_m2", 10}, {"wind_y_m2", 10},
                        {"walls_complete", true}, {"plan", {{"x", {0, 7280}}, {"y", {0, 1820}}}}};
    const json in = {{"height_m", 4}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"semi_brittle_checked", true},
                     {"semi_brittle_basis", "試験の入力"}, {"input_basis", "計算テストの仮想入力（実建物ではない）"},
                     {"floors", json::array({floor})}, {"walls", walls}};
    EXPECT_TRUE(m.setWallCalculation(in.dump()));
    const auto r = construction::columnNValues(m.document());
    EXPECT_TRUE(r) << r.error();
    return r ? json::parse(*r) : json();
  };
  const json little = run(json::array({brace("a", 0, 1820), semi("s", 3640, 4550)}));
  EXPECT_EQ(little.value("semi_walls_as_zero", json()), json(true)) << little.dump().substr(0, 800);
  const json much = run(json::array({brace("a", 0, 1820), semi("s", 1820, 7280)}));
  EXPECT_EQ(much.value("semi_walls_as_zero", json()), json(false)) << much.dump().substr(0, 800);
}
