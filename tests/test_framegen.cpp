// Lane framegen (docs/lanes/framegen.md; the rules G-1〜G-7 of docs/lanes/framerules.md §5.1, the owner's answer
// 2026-12-11 「法規に沿って、合理的な対応をして」): generate_frame makes the members round the openings and at the braces'
// ends as the rules say, on any model (small ones here, not the examples):
// - G-1 / G-2: a lintel (まぐさ) and a window sill (窓台) run to the centre of the upright beside each edge: a column
//   there, else an upright made for it (まぐさ受け・窓台受け, the stud's section), inside the house as on the outline;
// - G-3: a door has no window sill;
// - G-4: a brace's end has a column of its storey, inside the plan too;
// - G-5: with omit_columns_in_openings a column at a brace's end stays (told), and a through column in a second-storey
//   window keeps its first-storey part as a 管柱;
// - G-6: an opening a little wider than the columns' clear span keeps its side columns (told);
// - G-7: a brace's head at the top of the column at that end;
// - M-8: the lintels' and the sills' own mark letters (MG・MD, roles.json mark_prefix).
#include <gtest/gtest.h>

#include <Bnd_Box.hxx>
#include <gp.hxx>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "sbr/ConstructionCheck.h"
#include "sbr/ConstructionQuantity.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
// A brace's box reaches past its axis's ends by its section across the slope (about 15 mm up and down, 45 mm along):
// what is compared with a brace's box allows that, far less than the differences under test (90 mm, 254 mm).
constexpr double kBox = 20;
struct FrameGen : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json made;  // the first frame (8 x 4 bays of 910, two storeys)
  json run(const std::string& command, const json& args) {
    const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json::object());
  }
  json frame(json args) {
    args["preview"] = false;
    args["expected_revision"] = m.history().revision();
    return run("generate_frame", args);
  }
  double elevation(const json& result, const std::string& level) const {
    const std::string id = result.at("levels").at(level);
    for (const auto& l : m.document().settings().levels)
      if (l.id == id) return l.elevation;
    ADD_FAILURE() << level;
    return 0;
  }
  void SetUp() override { made = frame({{"inputs", {{"x_bays", 8}, {"y_bays", 4}, {"roof", "gable"}, {"ridge_axis", "x"}}}}); }
  // A wall along X at y on the storey's floor level, from x0 to x1, with openings {centre x, width, height, sill}.
  ObjectId wallX(double y, double x0, double x1, int storey, const std::vector<std::array<double, 4>>& openings) {
    const double fl = elevation(made, storey == 1 ? "first_fl" : "second_fl");
    const auto walls = m.createWalls({{x0, y, fl}, {x1, y, fl}}, 120, 2400);
    EXPECT_TRUE(walls) << walls.error();
    if (!walls) return {};
    for (const auto& o : openings) {
      const auto placed = m.placeOpeningAt(walls->front(), gp::DY().Reversed(), gp_Pnt(o[0], y, fl + o[3] + o[2] / 2), o[1], o[2], o[3]);
      EXPECT_TRUE(placed) << placed.error();
    }
    return walls->front();
  }
  json regenerate(const std::vector<ObjectId>& hosts, json more = json::object()) {
    json inputs = {{"opening_hosts", hosts}, {"omit_columns_in_openings", true}};
    inputs.update(more);
    return frame({{"replace", made.at("frame")}, {"inputs", inputs}});
  }
  struct Part {
    const Object* o;
    Bnd_Box b;
    std::string kind;
  };
  std::map<std::string, Part> parts() const {
    std::map<std::string, Part> out;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("frame_key") && o.attributes.count("kind"))
        out[o.attributes.at("frame_key")] = {&o, m.document().worldBounds(o), o.attributes.at("kind")};
    return out;
  }
  static bool warns(const json& result, const std::string& text) {
    for (const auto& w : result.value("warnings", json::array()))
      if (w.is_string() && w.get<std::string>().find(text) != std::string::npos) return true;
    return false;
  }
  // The upright whose centre line is at the end of a lintel / sill along X at (x, y), reaching the member's underside
  // z (a column passing it, or an upright whose top is there). Empty when none.
  std::string uprightAt(const std::map<std::string, Part>& all, double x, double y, double z) const {
    for (const auto& [key, p] : all) {
      if (p.kind != "column" && p.kind != "through_column" && p.kind != "stud") continue;
      const double cx = (p.b.CornerMin().X() + p.b.CornerMax().X()) / 2, cy = (p.b.CornerMin().Y() + p.b.CornerMax().Y()) / 2;
      if (std::abs(cx - x) > 1 || std::abs(cy - y) > 1) continue;
      if (p.b.CornerMin().Z() <= z + 1 && p.b.CornerMax().Z() >= z - 1) return key;
    }
    return {};
  }
  // Both ends of every lintel and window sill on the line y bear on an upright (G-1, G-2).
  void endsBear(double y) const {
    const auto all = parts();
    int seen = 0;
    for (const auto& [key, p] : all) {
      if (p.kind != "lintel" && p.kind != "window_sill") continue;
      if (std::abs((p.b.CornerMin().Y() + p.b.CornerMax().Y()) / 2 - y) > 1) continue;
      ++seen;
      const double z = p.b.CornerMin().Z();
      for (const double x : {p.b.CornerMin().X(), p.b.CornerMax().X()})
        EXPECT_FALSE(uprightAt(all, x, y, z).empty()) << key << " end at x=" << x << " z=" << z;
    }
    EXPECT_GT(seen, 0);
  }
  // check_frame rows of a rule whose targets include one of the given parts.
  std::vector<json> rows(const std::string& rule, const std::set<std::string>& ids) const {
    const auto checked = construction::checkFrame(m.document(), json{{"rules", {rule}}}.dump());
    EXPECT_TRUE(checked) << checked.error();
    std::vector<json> out;
    if (!checked) return out;
    const json report = json::parse(*checked);
    for (const auto& row : report.at("results"))
      for (const auto& t : row.at("targets"))
        if (ids.count(t.get<std::string>())) {
          out.push_back(row);
          break;
        }
    return out;
  }
};
}  // namespace

// The south wall: a window 1,650 (1,450-3,100: the grid columns X3・X4 in it, left out) and a door 780 (4,615-5,395: no
// column in it, a stud at 5,005 cut). An interior wall on Y3 (y 1,820) with a door 780 at x 1,365 (no column near it:
// interior lines have none). Every lintel and sill bears on an upright at both ends; the door has no sill; the
// interior door's sides are まぐさ受け made for it; nothing new collides (COM-01), and no lintel end is "no bearing"
// (COM-02 fail).
TEST_F(FrameGen, LintelsAndSillsBearOnUprights) {
  const double fl = elevation(made, "first_fl");
  const ObjectId south = wallX(0, 0, 7280, 1, {{{2275, 1650, 1100, 900}}, {{5005, 780, 2000, 0}}});
  const ObjectId inner = wallX(1820, 0, 7280, 1, {{{1365, 780, 2000, 0}}});
  const auto r = regenerate({south, inner});
  const auto& notes = r.at("opening_framing");
  ASSERT_EQ(notes.size(), 3u) << notes.dump();
  int doors = 0;
  for (const auto& n : notes) {
    if (n.at("door").get<bool>()) {
      ++doors;
      EXPECT_TRUE(n.at("window_sill").is_null());
    } else {
      EXPECT_TRUE(n.at("window_sill").is_string());
    }
  }
  EXPECT_EQ(doors, 2);
  endsBear(0);
  endsBear(1820);
  const auto all = parts();
  // The door's bottom is the floor: no sill at its height on either line.
  int sills = 0;
  for (const auto& [key, p] : all) sills += p.kind == "window_sill";
  EXPECT_EQ(sills, 1);
  // The interior door: a まぐさ受け on each side, its face on the opening's edge (975 / 1,755), from the sill's top to
  // the door's head.
  std::set<std::string> made;
  int posts = 0;
  for (const auto& [key, p] : all) {
    // Lane framefix (D-1): the south door's sides are 戸の柱 of the columns' section (a sill under them, the 胴差 over
    // them); the interior door has no sill under it here (no interior_sills): 受け, as before (told).
    if (p.o->attributes.count("opening_post")) {
      made.insert(p.o->id);
      ++posts;
      EXPECT_EQ(p.kind, "column") << key;
      continue;
    }
    if (!p.o->attributes.count("opening_jack")) continue;
    made.insert(p.o->id);
    // A jack names its opening in opening_jack_of; opening_side stays for the optional side columns
    // (opening_side_columns: auto), so "no side columns" still counts none.
    EXPECT_FALSE(p.o->attributes.at("opening_jack_of").empty()) << key;
    EXPECT_FALSE(p.o->attributes.count("opening_side")) << key;
    if (std::abs((p.b.CornerMin().Y() + p.b.CornerMax().Y()) / 2 - 1820) > 1) continue;
    EXPECT_EQ(p.kind, "stud") << key;
    EXPECT_EQ(p.o->attributes.at("opening_jack"), "まぐさ受け") << key;
    const double x0 = p.b.CornerMin().X(), x1 = p.b.CornerMax().X();
    EXPECT_TRUE(std::abs(x1 - 975) < 1 || std::abs(x0 - 1755) < 1) << key << " " << x0 << "-" << x1;
    EXPECT_NEAR(p.b.CornerMax().Z(), fl + 2000, 1) << key;
  }
  EXPECT_GE(made.size(), 4u);  // two at the interior door, at least one each side of the south door's
  // Nothing made here collides; no lintel / sill end is left with no bearing.
  std::set<std::string> ours = made;
  for (const auto& [key, p] : all)
    if (p.kind == "lintel" || p.kind == "window_sill") ours.insert(p.o->id);
  for (const auto& row : rows("COM-01", ours)) ADD_FAILURE() << row.dump();
  for (const auto& row : rows("COM-02", ours)) EXPECT_NE(row.at("status"), "fail") << row.dump();
  EXPECT_TRUE(warns(r, "まぐさ受け・窓台受け")) << r.at("warnings").dump();
  EXPECT_GT(posts, 0);
  EXPECT_TRUE(warns(r, "開口の脇に柱が無い所に、柱と同じ断面の窓柱・戸の柱")) << r.at("warnings").dump();
  // A1-11 案 A told a window wider than 910 with no column at its sides; lane framefix (D-1): its sides are 窓柱 now.
  EXPECT_FALSE(warns(r, "要確認（未評価）：幅 910 を超える開口")) << r.at("warnings").dump();
}

// G-4: braces on interior lines, in the first storey (Y3, X3-X4) and the second (Y3, X5-X6): a column of that storey at
// each end, told (interior_brace_columns). Before, columns stood on the outline only.
TEST_F(FrameGen, InteriorBraceEndsGetColumns) {
  const auto r = frame({{"replace", made.at("frame")},
                        {"inputs", {{"braces", {{{"from", {2, 2}}, {"to", {3, 2}}, {"storey", 1}},
                                                {{"from", {4, 2}}, {"to", {5, 2}}, {"storey", 2}}}}}}});
  EXPECT_EQ(r.at("interior_brace_columns").size(), 4u) << r.at("interior_brace_columns").dump();
  const auto all = parts();
  for (const char* key : {"column/2/2/1", "column/3/2/1", "column/4/2/2", "column/5/2/2"}) {
    ASSERT_TRUE(all.count(key)) << key;
    EXPECT_EQ(all.at(key).kind, "column");
  }
  // The first-storey ones stand in the first storey only, the second-storey ones in the second.
  const double fl2 = elevation(r, "second_fl");
  EXPECT_LT(all.at("column/2/2/1").b.CornerMax().Z(), fl2);
  EXPECT_FALSE(all.count("column/2/2/2"));
  EXPECT_GT(all.at("column/4/2/2").b.CornerMin().Z(), fl2 - 400);
  EXPECT_FALSE(all.count("column/4/2/1"));
  // Each brace: a column at both ends, reaching from its foot to its head.
  for (const auto& [key, p] : all) {
    if (p.kind != "brace") continue;
    for (const double x : {p.b.CornerMin().X(), p.b.CornerMax().X()}) {
      bool found = false;
      for (const auto& [ck, c] : all)
        if ((c.kind == "column" || c.kind == "through_column") &&
            std::abs((c.b.CornerMin().X() + c.b.CornerMax().X()) / 2 - x) < 60 &&
            std::abs((c.b.CornerMin().Y() + c.b.CornerMax().Y()) / 2 - 1820) < 1 &&
            c.b.CornerMin().Z() <= p.b.CornerMin().Z() + kBox && c.b.CornerMax().Z() >= p.b.CornerMax().Z() - kBox)
          found = true;
      EXPECT_TRUE(found) << key << " end x=" << x;
    }
  }
}

// G-5: a second-storey window (1,450-3,100) over the through columns X3・X4 of the south side, which are the ends of a
// first-storey brace. With omit_columns_in_openings, before: the whole through columns went (the brace stood on none).
// Now only their second-storey part goes: the first-storey part stays a 管柱 under the 胴差, told.
TEST_F(FrameGen, ThroughColumnInASecondStoreyWindowKeepsItsLowerPart) {
  const ObjectId upper = wallX(0, 0, 7280, 2, {{{2275, 1650, 1100, 900}}});
  const auto r = regenerate({upper}, {{"braces", json::array({{{"from", {2, 0}}, {"to", {3, 0}}, {"storey", 1}}})},
                                      {"through_columns", "perimeter"}});  // lane posts (D-15): the through columns as before (the default is key now)
  const auto all = parts();
  const double fl2 = elevation(r, "second_fl");
  for (const char* key : {"column/2/0/1", "column/3/0/1"}) {
    ASSERT_TRUE(all.count(key)) << key << " " << r.at("warnings").dump();
    EXPECT_EQ(all.at(key).kind, "column") << key;
    EXPECT_LT(all.at(key).b.CornerMax().Z(), fl2) << key;
    EXPECT_EQ(all.at(key).o->attributes.at("kept_from_through_column"), key);
  }
  EXPECT_FALSE(all.count("column/2/0/2"));
  EXPECT_FALSE(all.count("column/3/0/2"));
  int kept = 0;
  for (const auto& n : r.at("opening_columns")) kept += n.at("kind") == "through_column_lower_kept";
  EXPECT_EQ(kept, 2) << r.at("opening_columns").dump();
  EXPECT_TRUE(warns(r, "2階の部分だけを省き")) << r.at("warnings").dump();
  // The brace's ends and head: at the 管柱's tops.
  for (const auto& [key, p] : all)
    if (p.kind == "brace") EXPECT_NEAR(p.b.CornerMax().Z(), all.at("column/3/0/1").b.CornerMax().Z(), kBox) << key;
}

// G-5 in one storey: a first-storey window over X3・X4, the ends of a first-storey brace: the columns stay (told as a
// conflict of the opening and the brace; which to move is the designer's). The lintel runs on to them.
TEST_F(FrameGen, BraceEndColumnsInAnOpeningStay) {
  const ObjectId south = wallX(0, 0, 7280, 1, {{{2275, 1650, 1100, 900}}});
  const auto r = regenerate({south}, {{"braces", {{{"from", {2, 0}}, {"to", {3, 0}}, {"storey", 1}}}}});
  const auto all = parts();
  EXPECT_TRUE(all.count("column/2/0/1") && all.count("column/3/0/1")) << r.at("warnings").dump();
  EXPECT_TRUE(warns(r, "開口と筋かいの競合")) << r.at("warnings").dump();
  int told = 0;
  for (const auto& n : r.at("opening_columns")) told += n.at("kind") == "brace_end_in_opening";
  EXPECT_EQ(told, 2);
}

// G-6: a door 924 wide between X5 and X6 (3,633-4,557, the columns' centres 3,640 and 4,550 7 mm inside it, as example
// G's entrance): with omit_columns_in_openings the columns stay as its side columns (told), and its lintel runs to
// their centres.
TEST_F(FrameGen, DoorAlittleWiderThanTheClearSpanKeepsItsSideColumns) {
  const ObjectId south = wallX(0, 0, 7280, 1, {{{4095, 924, 2000, 0}}});
  const auto r = regenerate({south}, {{"through_columns", "perimeter"}});  // lane posts (D-15): the through columns as before (the default is key now) (120 角の通し柱)
  const auto all = parts();
  EXPECT_TRUE(all.count("column/4/0/1") && all.count("column/5/0/1")) << r.at("warnings").dump();
  EXPECT_TRUE(warns(r, "開口の幅が柱の内法を超えます")) << r.at("warnings").dump();
  int told = 0;
  for (const auto& n : r.at("opening_columns"))
    if (n.at("kind") == "opening_edge_in_column") {
      ++told;
      EXPECT_EQ(n.at("overlap_mm"), 67) << n.dump();  // the door reaches (924 - 790) / 2 = 67 into each 120 column
    }
  EXPECT_EQ(told, 2) << r.at("opening_columns").dump();
  ASSERT_TRUE(all.count("opening/0/head"));
  const Bnd_Box lintel = all.at("opening/0/head").b;
  EXPECT_NEAR(lintel.CornerMin().X(), 3640, 1);
  EXPECT_NEAR(lintel.CornerMax().X(), 4550, 1);
  EXPECT_FALSE(all.count("opening/0/sill"));
  // On the columns: COM-02 passes at both ends.
  const auto checked = rows("COM-02", {all.at("opening/0/head").o->id});
  ASSERT_EQ(checked.size(), 2u);
  for (const auto& row : checked) EXPECT_EQ(row.at("status"), "pass") << row.dump();
}

// G-6 the other way: a window off the middle of X2-X3 (1,015-1,795) reaches 35 into X3's 120 column (1,760-1,880),
// whose centre is outside it: told too (example E's Y1 window), as the plan stage's 開口の縁がかかる柱 row lists it.
TEST_F(FrameGen, WindowOffTheMiddleReachingIntoAColumnIsTold) {
  const ObjectId south = wallX(0, 0, 7280, 1, {{{1405, 780, 1100, 900}}});
  const auto r = regenerate({south}, {{"through_columns", "perimeter"}});  // lane posts (D-15): the through columns as before (the default is key now) (120 角の通し柱)
  const auto all = parts();
  ASSERT_TRUE(all.count("column/2/0/1"));
  EXPECT_TRUE(all.at("column/2/0/1").o->attributes.count("opening_edge_in_column"));
  EXPECT_FALSE(all.at("column/1/0/1").o->attributes.count("opening_edge_in_column"));
  int told = 0;
  for (const auto& n : r.at("opening_columns"))
    if (n.at("kind") == "opening_edge_in_column") {
      ++told;
      EXPECT_EQ(n.at("at"), "X3Y1") << n.dump();
      EXPECT_EQ(n.at("overlap_mm"), 35) << n.dump();
    }
  EXPECT_EQ(told, 1) << r.at("opening_columns").dump();
  EXPECT_TRUE(warns(r, "開口の幅が柱の内法を超えます")) << r.at("warnings").dump();
  bool listed = false;
  for (const auto& c : sbr::doc::permitPlanChecks(m.document()))
    if (c.item == "開口の縁がかかる柱")
      listed = std::find(c.targets.begin(), c.targets.end(), all.at("column/2/0/1").o->id) != c.targets.end();
  EXPECT_TRUE(listed);
}

// G-7: a deeper second-floor beam over an interior first-storey brace (member_sections) lowers the columns under it;
// the brace's head follows its column's top (it went into the beam before: example F's Y5 X3).
TEST_F(FrameGen, BraceHeadFollowsItsColumnsTop) {
  const auto plain = frame({{"replace", made.at("frame")}, {"inputs", {{"braces", {{{"from", {3, 1}}, {"to", {3, 2}}, {"storey", 1}}}}}}});
  const auto before = parts();
  ASSERT_TRUE(before.count("column/3/2/1"));
  const double headBefore = before.at("column/3/2/1").b.CornerMax().Z();
  const auto r = frame({{"replace", plain.at("frame")}, {"inputs", {{"member_sections", {{"floor/2/beam/3", "TIMBER-105x330"}}}}}});
  const auto all = parts();
  const double top = all.at("column/3/2/1").b.CornerMax().Z();
  EXPECT_NEAR(top, headBefore - 90, 1) << r.at("member_sections").dump();
  int braces = 0;
  for (const auto& [key, p] : all)
    if (p.kind == "brace") {
      ++braces;
      EXPECT_NEAR(p.b.CornerMax().Z(), top, kBox) << key;
    }
  EXPECT_EQ(braces, 1);
  EXPECT_EQ(r.at("brace_heads").size(), 1u) << r.at("brace_heads").dump();
}

// M-8: the lintels and the window sills have their own mark letters (MG・MD), apart from the beams' B.
TEST_F(FrameGen, LintelAndSillMarks) {
  const ObjectId south = wallX(0, 0, 7280, 1, {{{2275, 1650, 1100, 900}}});
  regenerate({south});
  const auto taken = construction::takeOff(m.document(), "{}");
  ASSERT_TRUE(taken) << taken.error();
  const json report = json::parse(*taken);
  std::map<std::string, std::string> marks;
  for (const auto& row : report.at("rows")) marks[row.at("role").get<std::string>()] = row.at("mark");
  EXPECT_EQ(marks.at("lintel").substr(0, 2), "MG");
  EXPECT_EQ(marks.at("window_sill").substr(0, 2), "MD");
}
