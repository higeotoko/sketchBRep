// Lane wallframe2 (docs/lanes/wallframe2.md): the rest of M-6 (generate_frame {from_walls}).
#include <gtest/gtest.h>

#include <cstdlib>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
constexpr double FL1 = 600, FL2 = 3500, PLATE = 6200;

struct WallFrame2 : testing::Test {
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
  void debug(const json& j) {
    if (const char* f = std::getenv("SBR_WF_DEBUG")) std::ofstream(f, std::ios::app) << j.dump(1) << "\n";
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
  struct Part {
    std::string kind, key, id;
    double x0, y0, z0, x1, y1, z1;
  };
  std::vector<Part> parts(const std::string& kind = "") {
    std::vector<Part> out;
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind");
      if (k == o.attributes.end() || (!kind.empty() && k->second != kind)) continue;
      const auto key = o.attributes.find("frame_key");
      if (key == o.attributes.end()) continue;
      Part p{k->second, key->second, o.id};
      m.document().worldBounds(o).Get(p.x0, p.y0, p.z0, p.x1, p.y1, p.z1);
      out.push_back(p);
    }
    return out;
  }
  std::map<std::string, std::vector<std::string>> failKeys;  // rule -> the failing parts' frame keys
  std::map<std::string, int> fails() {
    std::map<std::string, int> out;
    failKeys.clear();
    const json s = ok("check_structure");
    for (const auto& r : s.at("checks"))
      if (r.at("status") == "fail") {
        ++out[r.at("rule").get<std::string>()];
        json keys = json::array();
        for (const auto& t : r.value("targets", json::array()))
          if (const Object* o = m.document().find(t.get<std::string>()))
            keys.push_back((o->attributes.count("frame_key") ? o->attributes.at("frame_key") : o->name));
        for (const auto& k : keys) failKeys[r.at("rule").get<std::string>()].push_back(k.get<std::string>());
        debug({{"rule", r.at("rule")}, {"keys", keys}, {"text", r.value("text", json())}});
      }
    return out;
  }
  // 1F 6 x 4 bays; 2F the west 4 x 4 bays. Over rooms of the first storey (no wall under them): the second storey's
  // interior X wall on Y3 (y = 2M) from the west wall to X3 (x = 2M), and an interior Y wall on X2.5 (x = 1.5M, a half
  // module: a secondary line) from the south wall to Y3. The first storey has one interior wall, on X4 (x = 3M).
  ObjectId upperX, upperY, lowerY;
  void house() {
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                       {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
    lowerY = wall(json::array({{3 * M, 0}, {3 * M, 4 * M}}), FL1, FL2 - FL1);
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {4 * M, 4 * M}, {4 * M, 0}, {0, 0}})},
                       {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
    upperX = wall(json::array({{0, 2 * M}, {2 * M, 2 * M}}), FL2, PLATE - FL2);
    upperY = wall(json::array({{1.5 * M, 0}, {1.5 * M, 2 * M}}), FL2, PLATE - FL2);
    // a first storey's wall on X3.5 (x = 2.5M, another half module) under the second storey, with no wall over it: its
    // line has no floor beam, so the cross beams on Y3 run on across it
    half1 = wall(json::array({{2.5 * M, 0}, {2.5 * M, 1 * M}}), FL1, FL2 - FL1);
    // the roofs as the examples draw them (docs/lanes/wallframe.md: with none the 下屋 is a rough lean-to)
    ok("create_roof", {{"outline", json::array({{0, 0}, {4 * M, 0}, {4 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                       {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
    const json low = ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "shed"},
                                        {"height", FL2}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"fall", {1, 0}}});
    ok("cut_roof_by_upper_storey", {{"id", low.at("id")}});
  }
  ObjectId half1;
  // the fails of these rules, but for the 小屋束 on a half-module line (roof/...: a 小屋組 matter, as before this lane -
  // the same house made by the build before it fails the same 6) and SUPPORT (no foundation drawn here)
  int ruleFails(const std::map<std::string, int>&, const std::set<std::string>& rules) {
    int n = 0;
    for (const auto& [r, keys] : failKeys)
      if (rules.count(r))
        for (const auto& k : keys) n += k.rfind("roof/", 0) != 0;
    return n;
  }
};
}  // namespace


// The second storey's interior walls over rooms of the first have a beam under them: along Y, a floor beam on its line
// (made for the wall on a half-module line, rim to rim); along X, the cross beams from floor beam to floor beam (never
// ending on a line with no beam). The cross beams frame into the new beam's sides (horizontal_end_in_member): no new
// clash, no beam end on nothing.
TEST_F(WallFrame2, BeamsUnderTheSecondStoreysInteriorWalls) {
  house();
  const json made = make();
  const json& r = made.at("from_walls");
  debug(r.at("upper_walls_over_rooms"));
  ASSERT_FALSE(r.at("upper_walls_over_rooms").empty());
  for (const auto& w : r.at("upper_walls_over_rooms"))
    EXPECT_EQ(w.at("carried_by").get<std::string>().find("要確認"), std::string::npos) << w.dump();
  ASSERT_TRUE(r.at("inputs").contains("upper_wall_beams")) << r.at("inputs").dump().substr(0, 1500);
  // along Y on X2.5 (a half-module line): one floor beam, rim to rim, at the second floor
  int alongY = 0, acrossHalf = 0, endsOnHalf = 0;
  for (const auto& p : parts("floor_beam")) {
    if (p.z1 < FL2 - 600 || p.z0 > FL2) continue;
    const double cx = (p.x0 + p.x1) / 2, cy = (p.y0 + p.y1) / 2;
    if (std::abs(cx - 1.5 * M) < 60 && p.y1 - p.y0 > 3 * M) ++alongY;
    // the cross beams on Y3 (y = 2M): one runs across X3.5 (x = 2.5M: no floor beam there), none ends on it
    if (std::abs(cy - 2 * M) < 60 && p.x1 - p.x0 > p.y1 - p.y0) {
      if (p.x0 < 2.5 * M - 100 && p.x1 > 2.5 * M + 100) ++acrossHalf;
      if (std::abs(p.x0 - 2.5 * M) < 100 || std::abs(p.x1 - 2.5 * M) < 100) ++endsOnHalf;
    }
  }
  EXPECT_EQ(alongY, 1);
  EXPECT_EQ(acrossHalf, 1);
  EXPECT_EQ(endsOnHalf, 0);
  // no clash, no unsupported beam end, no column foot on nothing from these beams
  const auto f = fails();
  EXPECT_EQ(ruleFails(f, {"COM-01", "COM-02", "TMB-01", "TMB-02"}), 0) << json(f).dump();
  // one undo step takes it away
  ok("undo");
  EXPECT_TRUE(parts("floor_beam").empty());
}

// The interior walls have studs like the outline (one in the middle of each bay), on what is under them (the interior
// sill on the first storey, the floor beam on the second) up to the beam over them; a bay with no beam over it is told.
TEST_F(WallFrame2, StudsInTheInteriorWalls) {
  house();
  const json made = make();
  const json& notes = made.value("interior_studs", json::object());
  debug(notes);
  EXPECT_GT(notes.value("made", 0), 0) << made.dump().substr(0, 800);
  const auto studsOn = [&](bool alongX, double c, double z) {
    int n = 0;
    for (const auto& p : parts("stud")) {
      if (p.key.find("/inner/") == std::string::npos) continue;
      const double across = alongX ? (p.y0 + p.y1) / 2 : (p.x0 + p.x1) / 2;
      if (std::abs(across - c) < 30 && z > p.z0 && z < p.z1) ++n;
    }
    return n;
  };
  EXPECT_EQ(studsOn(false, 3 * M, FL1 + 1000), 4);    // the first storey's X4: 4 bays
  EXPECT_EQ(studsOn(true, 2 * M, FL2 + 1000), 3);     // the second storey's Y3 (x 0..2M): 3 bays (X2.5 splits one)
  EXPECT_EQ(studsOn(false, 1.5 * M, FL2 + 1000), 2);  // the second storey's X2.5 (y 0..2M): 2 bays
  // each stands on a sill / a floor beam and reaches the beam over it
  for (const auto& p : parts("stud")) {
    if (p.key.find("/inner/") == std::string::npos) continue;
    bool foot = false, head = false;
    for (const auto& q : parts()) {
      if (q.kind != "sill" && q.kind != "floor_beam" && q.kind != "rim_beam" && q.kind != "eave_beam" && q.kind != "roof_beam") continue;
      const double cx = (p.x0 + p.x1) / 2, cy = (p.y0 + p.y1) / 2;
      if (cx < q.x0 - 1 || cx > q.x1 + 1 || cy < q.y0 - 1 || cy > q.y1 + 1) continue;
      foot = foot || std::abs(q.z1 - p.z0) < 2;
      head = head || std::abs(q.z0 - p.z1) < 2;
    }
    EXPECT_TRUE(foot) << p.key;
    // on the first storey the second floor's beams are over them, but on X3.5 (x = 2.5M: no floor beam on that line);
    // on the second storey a 小屋梁 only where one crosses: the others told (no_head), stopped at the storey's head
    if (p.z0 < FL2 - 500 && std::abs((p.x0 + p.x1) / 2 - 2.5 * M) > 30) EXPECT_TRUE(head) << p.key;
  }
  EXPECT_FALSE(notes.at("no_head").empty());
  bool toldFirst = false;
  for (const auto& b : notes.at("no_head")) toldFirst = toldFirst || b.at("storey") == 1;
  EXPECT_TRUE(toldFirst) << notes.at("no_head").dump();
  // made again over it, asked not to: none (the frame's inputs are taken first: the key is written empty)
  const json without = make({{"from_walls", {{"interior_studs", false}}}, {"replace", made.at("frame")}, {"on_modified", "preserve"}});
  json inner = json::array();
  for (const auto& p : parts("stud"))
    if (p.key.find("/inner/") != std::string::npos) inner.push_back(p.key);
  EXPECT_TRUE(inner.empty()) << inner.dump() << without.value("preserved", json()).dump();
  const auto f = fails();
  EXPECT_EQ(ruleFails(f, {"COM-01", "COM-02"}), 0) << json(f).dump();
}

// A window in an interior wall: one upright each side (lane framefix D-1: a 窓柱 of the columns' section where no column
// stands there; a 受け only where none can stand), no interior stud left beside it (docs/452 の補足).
TEST_F(WallFrame2, OneUprightEachSideOfAnInteriorWindow) {
  house();
  ok("place_openings", {{"host", lowerY}, {"face_normal", {1, 0, 0}}, {"at", {3 * M, 1.5 * M, FL1 + 800 + 550}},
                        {"width", 780}, {"height", 1100}, {"sill", 800}});
  const json made = make();
  std::vector<double> jacks;
  for (const auto& p : parts())
    if (std::abs((p.x0 + p.x1) / 2 - 3 * M) < 30 && (m.document().find(p.id)->attributes.count("opening_jack") ||
                                                     m.document().find(p.id)->attributes.count("opening_post")))
      jacks.push_back((p.y0 + p.y1) / 2);
  ASSERT_FALSE(jacks.empty());
  for (const auto& p : parts("stud")) {
    if (std::abs((p.x0 + p.x1) / 2 - 3 * M) > 30 || m.document().find(p.id)->attributes.count("opening_jack")) continue;
    if (p.z0 > FL1 + 800 + 1100 + 50) continue;  // its part over the lintel stays
    for (const double j : jacks) EXPECT_GE(std::abs((p.y0 + p.y1) / 2 - j), M / 4 - 1) << p.key;
  }
}

// A column each side of a wide opening (opening_side_columns: auto) stands on the half module: the generator marks it as
// the designed exception and check_frame's MOD-01 takes it so (not a fail); a column moved off the grid by hand still
// fails.
TEST_F(WallFrame2, OpeningSideColumnsAndModuleCheck) {
  ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                     {"type", "exterior_siding"}, {"base", FL1}, {"height", 2700}});
  ObjectId south;
  for (const auto& o : m.document().objects()) {
    if (!o.attributes.count("kind") || o.attributes.at("kind") != "wall") continue;
    double a, b, c, d, e, f;
    m.document().worldBounds(o).Get(a, b, c, d, e, f);
    if (e < 300) south = o.id;
  }
  ASSERT_FALSE(south.empty());
  // edges at 715 and 2015: the first half-module points clear of it, 455 and 2275, have no column of the grid
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {1.5 * M, 0, FL1 + 1000}},
                        {"width", 1300}, {"height", 2000}, {"sill", 0}});
  const json made = make({{"from_walls", {{"opening_side_columns", "auto"}}}});
  const json added = made.value("added_side_columns", json::array());
  ASSERT_EQ(added.size(), 2u) << made.value("warnings", json()).dump();
  const json checks = ok("check_frame", {{"system", "timber"}, {"rules", {"MOD-01"}}});
  int fail = 0, exception = 0;
  for (const auto& r : checks.at("results")) {
    if (r.value("rule", std::string()) != "MOD-01") continue;
    fail += r.value("status", std::string()) == "fail";
    exception += r.value("reason_code", std::string()) == "explicit_exception";
  }
  EXPECT_EQ(fail, 0) << checks.dump().substr(0, 1500);
  EXPECT_EQ(exception, 2);
}


// Lane gui2 (docs/453 §2.3): a stud told no_head is kept by its frame key, and member_info answers why (frame_notes) -
// the same the properties panel shows when it is clicked; a stud with a beam over it has no note.
TEST_F(WallFrame2, NoHeadStudsAreToldWhenClicked) {
  house();
  const json made = make();
  const json noHead = made.at("interior_studs").at("no_head");
  json keyed = json::array();
  for (const auto& n : noHead)
    if (n.contains("key")) keyed.push_back(n.at("key"));
  ASSERT_FALSE(keyed.empty()) << noHead.dump();
  for (const auto& p : parts("stud")) {
    if (p.key.find("/inner/") == std::string::npos) continue;
    const json info = ok("member_info", {{"id", p.id}});
    bool told = false;
    for (const auto& n : info.value("frame_notes", json::object()).value("notes", json::array()))
      told = told || n.value("code", std::string()) == "no_head";
    bool listed = false;
    for (const auto& k : keyed) listed = listed || p.key.rfind(k.get<std::string>() + "/", 0) == 0;  // its pieces: key/0...
    EXPECT_EQ(told, listed) << p.key << " " << info.value("frame_notes", json()).dump();
  }
}
