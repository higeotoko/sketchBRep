// Lane framefix1 (docs/lanes/framefix1.md): the frame's floor openings: beams kept by hand beside a 吹抜け, openings side by side,
// a person's opening in a 吹抜け, a 吹抜け by its use in the floor area. Every figure here is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "sbr/ConstructionCheck.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetParts.h"
#include "sbr/doc/SiteFit.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910.0;
constexpr double FL1 = 550, FL2 = 3500, PLATE = 6200;
struct FrameFix1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string frameId;
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  void house(const json& upperWalls) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", FL1}}, {{"name", "2FL"}, {"elevation", FL2}}, {{"name", "桁天端"}, {"elevation", PLATE}}}}});
    const json round = {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}};
    ok("create_wall", {{"points", round}, {"thickness", 120}, {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_wall", {{"points", round}, {"thickness", 120}, {"base", FL2}, {"height", PLATE - FL2}});
    for (const auto& w : upperWalls) ok("create_wall", {{"points", w}, {"thickness", 120}, {"base", FL2}, {"height", PLATE - FL2}});
  }
  json frame(json inputs, bool preserve = false) {
    inputs["roof"] = "gable";
    json args = {{"from_walls", true}, {"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}};
    if (!frameId.empty()) args["replace"] = frameId;
    if (preserve) args["on_modified"] = "preserve";
    const json r = ok("generate_frame", args);
    frameId = r.value("frame", frameId);
    return r;
  }
  struct Part {
    std::string id, key;
    double b[6];
    bool along() const { return b[3] - b[0] > b[4] - b[1]; }
  };
  std::vector<Part> parts(const std::set<std::string>& kinds) {
    std::vector<Part> out;
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind"), key = o.attributes.find("frame_key");
      if (k == o.attributes.end() || key == o.attributes.end() || !kinds.count(k->second) || o.attributes.count("display_only")) continue;
      Part p{o.id, key->second, {}};
      Bnd_Box box = m.document().worldBounds(o);
      box.SetGap(0);
      box.Get(p.b[0], p.b[1], p.b[2], p.b[3], p.b[4], p.b[5]);
      out.push_back(p);
    }
    return out;
  }
  // The floor's timbers of the second storey on the line y (x0 to x1), left to right.
  std::vector<Part> onRow(double y, double x0, double x1) {
    std::vector<Part> out;
    for (const auto& p : parts({"floor_beam", "rim_beam"}))
      if (p.along() && std::abs((p.b[1] + p.b[4]) / 2 - y) < 1 && p.b[5] > FL2 - 400 && p.b[5] < FL2 + 50 && p.b[0] < x1 - 100 && p.b[3] > x0 + 100) out.push_back(p);
    std::sort(out.begin(), out.end(), [](const Part& a, const Part& b) { return a.b[0] < b.b[0]; });
    return out;
  }
  // What of the floor is within a box of the plan (inside its lines).
  std::string within(double x0, double y0, double x1, double y1) {
    std::string out;
    for (const auto& p : parts({"floor_beam", "floor_secondary_beam", "floor_sheathing", "joist", "rim_beam"}))
      if (p.b[5] > FL2 - 500 && p.b[5] < FL2 + 100 && p.b[0] < x1 - 100 && p.b[3] > x0 + 100 && p.b[1] < y1 - 100 && p.b[4] > y0 + 100) out += p.key + " ";
    return out;
  }
  std::string failed(bool floorsOnly = false) {
    const auto r = construction::checkFrame(m.document(), json{{"rules", {"COM-01", "COM-02", "TMB-02"}}}.dump());
    EXPECT_TRUE(r) << r.error();
    std::string out;
    const json read = r ? json::parse(*r) : json{{"results", json::array()}};
    for (const auto& row : read.at("results"))
      if (row.value("status", "") == "fail" && (!floorsOnly || row.at("measured").value("at", std::vector<double>{0, 0, 0}).at(2) < FL2 + 50)) out += row.dump().substr(0, 500) + "\n";
    return out;
  }
  static std::string warning(const json& made, const std::string& part) {
    for (const auto& w : made.value("warnings", json::array()))
      if (w.is_string() && w.get<std::string>().find(part) != std::string::npos) return w;
    return {};
  }
  std::string room(double x, double y, double base, const std::string& name) { return ok("create_room", {{"at", {x, y}}, {"base", base}, {"name", name}}).at("id"); }
};
const json kVoidWalls = {{{2 * M, 0}, {2 * M, 2 * M}, {4 * M, 2 * M}, {4 * M, 0}}, {{3 * M, 2 * M}, {3 * M, 4 * M}}};
}  // namespace

// A-1: a beam on the 吹抜け's edge moved by hand, the frame made again with on_modified: preserve: the beam beside it vanished
// (made one with the edited one, which is not made), or came twice.
TEST_F(FrameFix1, ABeamEditedByHandIsMadeOneWithNoOther) {
  for (const std::size_t edited : {std::size_t{0}, std::size_t{1}}) {
    SCOPED_TRACE(edited);
    m.newDocument();
    frameId.clear();
    house(kVoidWalls);
    room(3 * M, M, FL2, "吹抜け");
    frame({{"void_openings", "off"}});  // a frame of before: two beams on the line
    const auto was = onRow(2 * M, 2 * M, 4 * M);
    ASSERT_EQ(was.size(), 2u);
    ok("move", {{"ids", {was[edited].id}}, {"vector", {0, 0, -5}}});
    const json made = frame({{"void_openings", "auto"}}, true);
    const auto now = onRow(2 * M, 2 * M, 4 * M);
    ASSERT_EQ(now.size(), 2u) << made.at("warnings").dump().substr(0, 2000);
    for (std::size_t n = 0; n < 2; ++n) {
      EXPECT_EQ(now[n].key, was[n].key);
      EXPECT_NEAR(now[n].b[0], was[n].b[0], 1);
      EXPECT_NEAR(now[n].b[3], was[n].b[3], 1);
      EXPECT_NEAR(now[n].b[5], was[n].b[5] - (n == edited ? 5 : 0), 0.01);
    }
    EXPECT_FALSE(warning(made, "1 本にまとめず分けたまま").empty());
    EXPECT_FALSE(made.contains("merged_beams"));
  }
}

// And one made of two, edited after: it stands for both, however often the frame is made again; the id that ends is told.
TEST_F(FrameFix1, ABeamMadeOfTwoStandsForBothWhenKept) {
  house(kVoidWalls);
  room(3 * M, M, FL2, "吹抜け");
  frame({{"void_openings", "off"}});
  const auto was = onRow(2 * M, 2 * M, 4 * M);
  ASSERT_EQ(was.size(), 2u);
  json made = frame({{"void_openings", "auto"}});
  auto one = onRow(2 * M, 2 * M, 4 * M);
  ASSERT_EQ(one.size(), 1u);
  ASSERT_EQ(made.at("merged_beams").size(), 1u) << made.at("merged_beams").dump();
  EXPECT_EQ(made.at("merged_beams")[0].at("key"), one[0].key);
  // Lane sameid1's rule: the one that was more than half of it goes on as it; here two halves: a beam of its own, both ids told.
  EXPECT_NE(one[0].id, was[0].id);
  EXPECT_NE(one[0].id, was[1].id);
  EXPECT_EQ(made.at("merged_beams")[0].at("gone_ids").get<std::set<std::string>>(), (std::set<std::string>{was[0].id, was[1].id}));
  ok("move", {{"ids", {one[0].id}}, {"vector", {0, 0, -5}}});
  for (int time = 0; time < 2; ++time) {
    frame(json::object(), true);
    const auto now = onRow(2 * M, 2 * M, 4 * M);
    ASSERT_EQ(now.size(), 1u) << time << " " << now[0].key << " " << now.back().key << " (" << one[0].key << ")";
    EXPECT_NEAR(now[0].b[3] - now[0].b[0], one[0].b[3] - one[0].b[0], 1);
  }
  // The 吹抜け's opening taken back: still that one beam, no second one in it.
  frame({{"void_openings", "off"}}, true);
  EXPECT_EQ(onRow(2 * M, 2 * M, 4 * M).size(), 1u);
}

// A-2: a bent 吹抜け is made of two rectangles: the line between them had beams, in the opening said to have none.
TEST_F(FrameFix1, ABentVoidHasNothingInIt) {
  // x 2-5, y 0-2 and x 2-3, y 2-3
  house({{{2 * M, 0}, {2 * M, 3 * M}, {3 * M, 3 * M}, {3 * M, 2 * M}, {5 * M, 2 * M}, {5 * M, 0}}});
  room(3 * M, M, FL2, "吹抜け");
  const json made = frame(json::object());
  EXPECT_EQ(made.at("void_openings")[0].at("status"), "made") << made.at("void_openings").dump();
  EXPECT_EQ(within(2 * M, 0, 5 * M, 2 * M), "");
  EXPECT_EQ(within(2 * M, M, 3 * M, 3 * M), "");
  EXPECT_EQ(failed(), "");
}

// Two openings given side by side are one; with a wall of the storey on the line between them, its beam stays.
TEST_F(FrameFix1, OpeningsSideBySideAreOneButUnderAWall) {
  for (const bool wall : {false, true}) {
    SCOPED_TRACE(wall);
    m.newDocument();
    frameId.clear();
    house(wall ? json::array({{{4 * M, 0}, {4 * M, 4 * M}}}) : json::array());
    frame({{"floor_openings", {{{"storey", 2}, {"x", {2, 4}}, {"y", {1, 3}}}, {{"storey", 2}, {"x", {4, 5}}, {"y", {1, 3}}}}}});
    const std::string in = within(2 * M, M, 5 * M, 3 * M);
    if (wall) EXPECT_NE(in, "");
    else EXPECT_EQ(in, "");
    EXPECT_EQ(failed(), "");
  }
}

// A-3: a person's opening in part of a 吹抜け is not made larger when the frame is made again; that there is floor is told.
TEST_F(FrameFix1, APersonsOpeningInAVoidIsNotWidened) {
  house(kVoidWalls);
  room(3 * M, M, FL2, "吹抜け");
  const json made = frame({{"floor_openings", {{{"storey", 2}, {"x", {2, 3}}, {"y", {0, 2}}}}}});
  EXPECT_EQ(within(2 * M, 0, 3 * M, 2 * M), "");
  EXPECT_NE(within(3 * M, 0, 4 * M, 2 * M), "");
  EXPECT_FALSE(warning(made, "自動では広げていません").empty()) << made.at("warnings").dump().substr(0, 2000);
  EXPECT_EQ(made.at("void_openings")[0].at("status"), "given_in_part");
  // The whole of it given: nothing to tell.
  const json whole = frame({{"floor_openings", {{{"storey", 2}, {"x", {2, 4}}, {"y", {0, 2}}}}}});
  EXPECT_TRUE(warning(whole, "自動では広げていません").empty());
  EXPECT_EQ(within(2 * M, 0, 4 * M, 2 * M), "");
}

// A-4: a room that is a 吹抜け by its use only is out of the floor area, as one by its name is.
TEST_F(FrameFix1, AVoidByItsUseIsNoFloorArea) {
  house(kVoidWalls);
  room(M, 3 * M, FL2, "寝室");
  const std::string over = room(3 * M, M, FL2, "上部");
  const auto area = [&] {
    double sum = 0;
    for (const auto& r : areaTable(m.document()).rows) sum += r.legalFloor;
    return sum;
  };
  const double with = area();
  RoomFinish finish = roomFinishOf(*m.document().find(over));
  finish.use = "吹抜け";
  ASSERT_TRUE(m.setRoomFinish(over, finish));
  const double byUse = area();
  EXPECT_NEAR(byUse, with - (2 * M) * (2 * M), 1);
}

// B-5: the hole over a stair went on to the grid line past the stair's end, so there was no floor where one comes up. It ends
// at a 受け梁 at the stair's end now, the floor past it stays, and the hole goes with the stair when that is moved.
TEST_F(FrameFix1, AStairsHoleEndsAtTheStairAndGoesWithIt) {
  house(json::array());
  const double end = 3 * M + 250;  // 660 short of the line X5
  const std::string stair = ok("create_stair", {{"path", {{250, 1.5 * M}, {end, 1.5 * M}}}, {"base", FL1}, {"rise", FL2 - FL1}, {"width", 780}}).at("id");
  const auto look = [&](const json& made, int bay) {
    const json note = made.at("stair_openings")[0];
    ASSERT_EQ(note.at("x")[1], 4) << note.dump();
    ASSERT_EQ(note.at("y"), json::array({bay, bay + 1})) << note.dump();
    EXPECT_TRUE(note.contains("edge_beams")) << note.dump();
    EXPECT_FALSE(warning(made, "階段の端までにしました").empty());
    const double from = note.at("x")[0].get<int>() * M;
    std::vector<Part> edge;
    for (const auto& p : parts({"floor_beam"}))
      if (p.key.find("/stair_edge/") != std::string::npos) edge.push_back(p);
    ASSERT_EQ(edge.size(), 1u);
    EXPECT_NEAR(edge[0].b[0], end, 1.01);  // its near side at the stair's end
    EXPECT_NEAR(edge[0].b[4] - edge[0].b[1], M, 130);
    const double middle = (edge[0].b[0] + edge[0].b[3]) / 2;
    EXPECT_EQ(within(from, bay * M, end, (bay + 1) * M), "");
    // The floor past it: boards over the whole of the strip.
    double boards = 0;
    for (const auto& p : parts({"floor_sheathing"}))
      if (p.b[5] > FL2 - 200) boards += std::max(0.0, std::min(p.b[3], 4 * M) - std::max(p.b[0], middle)) * std::max(0.0, std::min(p.b[4], (bay + 1) * M) - std::max(p.b[1], bay * M));
    EXPECT_NEAR(boards, (4 * M - middle) * M, (4 * M - middle) * M * 0.02);
    EXPECT_EQ(failed(), "");
  };
  json made = frame(json::object());
  look(made, 1);
  const json bays = made.at("stair_openings")[0];
  // The same bays given by hand (as the examples have them): the same.
  made = frame({{"floor_openings", {{{"storey", 2}, {"x", bays.at("x")}, {"y", bays.at("y")}}}}});
  EXPECT_EQ(made.at("stair_openings")[0].at("status"), "given");
  look(made, 1);
  for (const auto& h : floorHoles(m.document(), "second_floor"))
    if (h.given) EXPECT_LT(h.at[2], end + 80);
  // The stair a bay aside: the hole with it, and floor where it was.
  ok("move", {{"ids", {stair}}, {"vector", {0, M, 0}}});
  made = frame(json::object());
  EXPECT_TRUE(made.at("stair_openings")[0].value("moved", false)) << made.at("stair_openings").dump();
  look(made, 2);
  EXPECT_NE(within(2 * M, M, 3 * M, 2 * M), "");
  // Up to the grid lines when asked.
  made = frame({{"stair_openings", "grid"}});
  EXPECT_FALSE(made.at("stair_openings")[0].contains("edge_beams"));
  EXPECT_EQ(within(3 * M, 2 * M, 4 * M, 3 * M), "");
}

// Another hole than the stair's own bays is a person's: as given.
TEST_F(FrameFix1, AWiderHoleOverAStairIsAsGiven) {
  house(json::array());
  ok("create_stair", {{"path", {{250, 1.5 * M}, {3 * M + 250, 1.5 * M}}}, {"base", FL1}, {"rise", FL2 - FL1}, {"width", 780}});
  const json made = frame({{"floor_openings", {{{"storey", 2}, {"x", {1, 4}}, {"y", {1, 3}}}}}});
  EXPECT_FALSE(made.at("stair_openings")[0].contains("edge_beams"));
  EXPECT_EQ(within(M, M, 4 * M, 3 * M), "");
}

// B-6: beside an earth floor a joist lay on the outer wall's line, across the front door. None there; the rest of it stays and
// its end is on the sill of the earth floor's side.
TEST_F(FrameFix1, NoJoistLiesAcrossTheDoorOfAnEarthFloor) {
  for (const bool corner : {true, false}) {
    SCOPED_TRACE(corner);
    m.newDocument();
    frameId.clear();
    house(json::array());
    const int x0 = corner ? 4 : 2;
    const json made = frame({{"first_floor_system", "joist"}, {"earth_floors", {{{"x", {x0, x0 + 2}}, {"y", {0, 2}}}}}});
    int beside = 0, inside = 0;
    for (const auto& p : parts({"joist"})) {
      if (p.b[2] > FL1 + 100) continue;
      const bool overlaps = p.b[0] < (x0 + 2) * M + 60 && p.b[3] > x0 * M - 60 && p.b[1] < 2 * M - 70 && p.b[4] > 70;
      const double mx = (p.b[0] + p.b[3]) / 2, my = (p.b[1] + p.b[4]) / 2;
      const bool inner = std::abs(mx - x0 * M) < 1 || std::abs(my - 2 * M) < 1 || (!corner && std::abs(mx - (x0 + 2) * M) < 1);
      inside += overlaps && !inner;
      beside += !overlaps;
    }
    EXPECT_EQ(inside, 0);
    EXPECT_GT(beside, 5);
    EXPECT_TRUE(warning(made, "土間の際で止めた根太").empty()) << warning(made, "土間の際で止めた根太");
    EXPECT_EQ(failed(), "");
  }
}

// The examples the two were found on: as they are saved nothing changes; made again (in memory) the floor comes up to the stair
// and no joist lies across the front door.
TEST_F(FrameFix1, TheExamplesMadeAgain) {
  for (const char* name : {"f", "g", "n"}) {
    SCOPED_TRACE(name);
    m.newDocument();
    ok("open", {{"path", std::string(SBR_SOURCE_DIR) + "/examples/example_" + name + ".sbr"}});
    const auto across = [&] {
      const auto fits = siteFits(m.document());
      return std::count_if(fits.begin(), fits.end(), [](const SiteFit& f) { return f.kind == "joist_across_entrance"; });
    };
    const auto told = [&] {  // the 模擬審査's own check of the hole
      const auto fits = siteFits(m.document());
      return std::count_if(fits.begin(), fits.end(), [](const SiteFit& f) { return f.kind == "stair_hole_wide"; });
    };
    const auto past = [&] {  // how far the frame's hole goes on past the stair, at the most
      double out = 0;
      for (const auto& o : m.document().objects()) {
        const auto kind = o.attributes.find("kind");
        if (kind == o.attributes.end() || kind->second != "stair") continue;
        Bnd_Box b = m.document().worldBounds(o);
        b.SetGap(0);
        double s[6];
        b.Get(s[0], s[1], s[2], s[3], s[4], s[5]);
        for (const auto& h : floorHoles(m.document(), "second_floor"))
          if (h.given && h.stair) out = std::max({out, s[0] - h.at[0], s[1] - h.at[1], h.at[2] - s[3], h.at[3] - s[4]});
      }
      return out;
    };
    const auto acrossWas = across();  // (1 and 600 to 840 mm as they were saved on 2026-12-26; the saved ones may be made again)
    const double pastWas = past();
    RecordProperty(std::string(name) + "_was", std::to_string(acrossWas) + " " + std::to_string(pastWas));
    for (const auto& o : m.document().objects())
      if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) frameId = o.id;
    ok("generate_frame", {{"replace", frameId}, {"inputs", json::object()}, {"preview", false}, {"expected_revision", m.history().revision()}});
    EXPECT_EQ(across(), 0);
    EXPECT_EQ(told(), 0);
    EXPECT_LT(past(), 300);
    EXPECT_EQ(failed(), "");
    ASSERT_TRUE(m.undo());
    EXPECT_EQ(across(), acrossWas);
    EXPECT_NEAR(past(), pastWas, 0.01);
  }
}

// Lane sameid1's lines with this lane's parts: a wall drawn on a line of its own puts a line in the grid, and every key after it counts
// one more. The 受け梁 at the stair, the joists cut at the earth floor and the beam made of several keep their ids where they are;
// one edited by hand stays the one part there, one deleted by hand stays away, and nothing beside them goes.
struct FrameFix1Lines : FrameFix1 {
  std::string stair;
  static constexpr double END = 3 * M + 250;
  void begin() {
    // a 吹抜け x 4-6, y 2-4 with a wall ending on its edge (two beams made one); a stair in y 1-2; an earth floor x 4-6, y 0-2
    house({{{4 * M, 4 * M}, {4 * M, 2 * M}, {6 * M, 2 * M}}, {{5 * M, 2 * M}, {5 * M, 0}}});
    room(5 * M, 3 * M, FL2, "吹抜け");
    stair = ok("create_stair", {{"path", {{250, 1.5 * M}, {END, 1.5 * M}}}, {"base", FL1}, {"rise", FL2 - FL1}, {"width", 780}}).at("id");
    frame({{"first_floor_system", "joist"}, {"earth_floors", {{{"x", {4, 6}}, {"y", {0, 2}}}}}});
  }
  void line(double x) { ok("create_wall", {{"points", {{x, 2 * M}, {x, 4 * M}}}, {"thickness", 120}, {"base", FL1}, {"height", FL2 - FL1}}); }
  std::map<std::string, Part> timbers() {
    std::map<std::string, Part> out;
    for (const auto& p : parts({"floor_beam", "rim_beam", "joist", "column", "through_column", "floor_girder", "sill", "floor_sheathing"})) out.emplace(p.id, p);
    return out;
  }
  static bool sameBox(const Part& a, const Part& b, double by = 0.5) {
    for (int n = 0; n < 6; ++n)
      if (std::abs(a.b[n] - b.b[n]) > by) return false;
    return true;
  }
  const Part& find(const std::map<std::string, Part>& all, const std::function<bool(const Part&)>& which) {
    for (const auto& [id, p] : all)
      if (which(p)) return p;
    ADD_FAILURE() << "no such part";
    static const Part none{};
    return none;
  }
  // Every part that stood at a place and one stands there now is that one; no two at one place; no key twice.
  void onePerPlace(const std::map<std::string, Part>& was, const std::map<std::string, Part>& now) {
    std::set<std::string> keys;
    for (const auto& [id, p] : now) {
      EXPECT_TRUE(keys.insert(p.key).second) << p.key;
      for (const auto& [other, q] : now)
        if (other < id && p.key.substr(0, 5) == q.key.substr(0, 5)) EXPECT_FALSE(sameBox(p, q, 8)) << p.key << " " << q.key;
      for (const auto& [before, q] : was)
        if (sameBox(p, q)) EXPECT_EQ(id, before) << p.key << " was " << q.key;
    }
  }
};
TEST_F(FrameFix1Lines, TheIdsStayWhereThePartsAre) {
  begin();
  const auto was = timbers();
  const auto edge = [](const Part& p) { return p.key.find("/stair_edge/") != std::string::npos; };
  const auto cut = [](const Part& p) { return p.key.find("joists/") != std::string::npos && p.key.find("/opening/") != std::string::npos && p.b[0] > 3 * M;  /* lane subfloor1: the 際根太 */ };
  const std::string beam = find(was, edge).id, joist = find(was, cut).id;
  std::string one;
  for (const auto& p : onRow(2 * M, 4 * M, 6 * M)) one = p.id;
  ASSERT_FALSE(one.empty());
  line(1.5 * M);
  const json made = frame({{"first_floor_system", "joist"}});
  const auto now = timbers();
  onePerPlace(was, now);
  EXPECT_NE(find(was, cut).key, find(now, cut).key);  // (the line did count)
  for (const std::string& id : {beam, joist, one}) {
    ASSERT_TRUE(now.count(id)) << was.at(id).key;
    EXPECT_TRUE(sameBox(was.at(id), now.at(id))) << now.at(id).key;
  }
  EXPECT_FALSE(made.at("stair_openings")[0].value("moved", false));
  EXPECT_EQ(failed(true), "");  // (the roof over a line at half a module is not this lane's)
}
TEST_F(FrameFix1Lines, WhatWasDoneByHandStaysToo) {
  const std::vector<std::function<bool(const Part&)>> which = {
      [](const Part& p) { return p.key.find("/stair_edge/") != std::string::npos; },
      [](const Part& p) { return p.key.find("joists/") != std::string::npos && p.key.find("/opening/") != std::string::npos && p.b[0] > 3 * M;  /* lane subfloor1: the 際根太 */ },
      [](const Part& p) { return p.along() && std::abs((p.b[1] + p.b[4]) / 2 - 2 * M) < 1 && p.b[5] > FL2 - 400 && p.b[3] > 5 * M && p.b[0] < 5 * M && p.key.find("ply") == std::string::npos; }};
  for (std::size_t n = 0; n < which.size(); ++n)
    for (const bool drop : {false, true}) {
      SCOPED_TRACE(std::to_string(n) + (drop ? " deleted" : " edited"));
      m.newDocument();
      frameId.clear();
      begin();
      auto was = timbers();
      const Part part = find(was, which[n]);
      if (drop) ok("delete", {{"ids", {part.id}}});
      else ok("move", {{"ids", {part.id}}, {"vector", {0, 0, -5}}});
      was = timbers();
      for (int time = 0; time < 3; ++time) {  // a line more; the same again; and the line gone again
        SCOPED_TRACE(time);
        if (time == 0) line(1.5 * M);
        if (time == 2) {
          std::string drawn;
          for (const auto& o : m.document().objects())
            if (const auto k = o.attributes.find("frame_key"); k == o.attributes.end() && !o.shape.IsNull()) {
              const auto b = m.document().worldBounds(o);
              if (std::abs((b.CornerMin().X() + b.CornerMax().X()) / 2 - 1.5 * M) < 1 && b.CornerMax().X() - b.CornerMin().X() < 200) drawn = o.id;
            }
          ASSERT_FALSE(drawn.empty());
          ok("delete", {{"ids", {drawn}}});
        }
        const json made = frame({{"first_floor_system", "joist"}}, true);
        const auto now = timbers();
        onePerPlace(was, now);
        for (const auto& [id, q] : was) {  // what was there in the lines not touched is there
          if (q.b[0] < 4 * M - 200) continue;
          EXPECT_TRUE(now.count(id)) << q.key;
        }
        if (drop) {
          for (const auto& [id, p] : now) EXPECT_FALSE(sameBox(p, part)) << p.key;
        } else {
          ASSERT_TRUE(now.count(part.id));
          EXPECT_NEAR(now.at(part.id).b[5], part.b[5] - 5, 0.01);
        }
        EXPECT_EQ(warning(made, "前の通り芯の番号で覚えている"), "");
        EXPECT_EQ(warning(made, "元の場所が今の計画にありません"), "");
        was = now;
      }
    }
}

// Lane framefix2 (docs/lanes/codereview11.md 1 and 2; docs/lanes/framefix2.md): what was done by hand to a part at a floor opening,
// when another opening is given or the stair is moved. The same house without the hand's change, taken along the same way, says what
// is to be there: every point of it once, but where the part was deleted, and nothing else but the part kept.
struct FrameFix2 : FrameFix1 {
  Modeler plainModel;
  api::CommandApi plainApi{plainModel};
  std::string stair;
  json both(const std::string& command, const json& args) {
    const json r = json::parse(plainApi.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << "plain " << command << ": " << r.dump().substr(0, 800);
    return ok(command, args);
  }
  void open(const std::string& name) {
    m.newDocument(), plainModel.newDocument();
    both("open", {{"path", std::string(SBR_SOURCE_DIR) + "/examples/example_" + name + ".sbr"}});
    stair.clear();
    for (const auto& o : m.document().objects()) {
      if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) frameId = o.id;
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "stair") stair = o.id;
    }
    ASSERT_FALSE(stair.empty());
  }
  json again(const json& inputs = json::object()) {
    const auto args = [&](Modeler& of) {
      return json{{"replace", frameId}, {"inputs", inputs}, {"preview", false}, {"on_modified", "preserve"}, {"expected_revision", of.history().revision()}};
    };
    const json r = json::parse(plainApi.execute(json{{"command", "generate_frame"}, {"args", args(plainModel)}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << r.dump().substr(0, 800);
    return ok("generate_frame", args(m));
  }
  void moveStair(double dy) { both("move", {{"ids", {stair}}, {"vector", {0, dy, 0}}}); }
  struct Timber : Part { std::string kind, section; };
  static std::vector<Timber> floorOf(const Modeler& of) {
    std::vector<Timber> out;
    for (const auto& o : of.document().objects()) {
      const auto said = [&](const char* k) { const auto it = o.attributes.find(k); return it == o.attributes.end() ? std::string() : it->second; };
      const std::string kind = said("kind");
      if (kind != "floor_beam" && kind != "rim_beam" && kind != "joist" && kind != "floor_sheathing") continue;
      Timber t;
      t.id = o.id, t.key = said("frame_key"), t.kind = kind == "rim_beam" ? "floor_beam" : kind, t.section = said("section_override");
      Bnd_Box box = of.document().worldBounds(o);
      box.SetGap(0);
      box.Get(t.b[0], t.b[1], t.b[2], t.b[3], t.b[4], t.b[5]);
      out.push_back(t);
    }
    return out;
  }
  // How many of `all` like `t` are at the point (a beam's: on its line).
  static int at(const std::vector<Timber>& all, const Timber& t, double x, double y) {
    return static_cast<int>(std::count_if(all.begin(), all.end(), [&](const Timber& o) {
      if (o.kind != t.kind || std::abs(o.b[5] - t.b[5]) > 60) return false;
      if (t.kind != "floor_sheathing" && (o.along() != t.along() || std::abs(t.along() ? o.b[1] + o.b[4] - 2 * y : o.b[0] + o.b[3] - 2 * x) > 60)) return false;
      return x > o.b[0] && x < o.b[3] && y > o.b[1] && y < o.b[4];
    }));
  }
  static void points(const Timber& t, const std::function<void(double, double)>& each) {
    const bool board = t.kind == "floor_sheathing";
    const auto steps = [](double a, double b, bool many) {
      std::vector<double> out;
      if (!many) return std::vector<double>{(a + b) / 2};
      for (double v = a + 13; v < b - 6; v += 97) out.push_back(v);
      return out;
    };
    for (const double x : steps(t.b[0], t.b[3], board || t.along()))
      for (const double y : steps(t.b[1], t.b[4], board || !t.along())) each(x, y);
  }
  // `hand`: the part as it was planned.
  void asPlanned(const Timber& hand, bool dropped) {
    const auto now = floorOf(m), plain = floorOf(plainModel);
    std::set<std::string> keys, bad;
    for (const Timber& t : now)
      if (!keys.insert(t.key).second) bad.insert("two of " + t.key);
    const std::vector<Timber> there{hand};
    for (const Timber& t : plain)
      points(t, [&](double x, double y) {
        const int n = at(now, t, x, y), want = dropped && at(there, t, x, y) ? 0 : 1;
        // (the 受け梁 under the joint of a beam longer than its stock: none where the hand's part makes that beam two short ones)
        if (n == 0 && t.key.rfind("support/", 0) == 0) return;
        if (n != want) bad.insert(t.key + " " + std::to_string(n) + " for " + std::to_string(want));
      });
    for (const Timber& t : now)
      points(t, [&](double x, double y) {
        if (at(plain, t, x, y) == 0 && (dropped || at(there, t, x, y) == 0)) bad.insert(t.key + " is not in the plan");
      });
    std::string all;
    for (const auto& b : bad) all += b + "\n";
    EXPECT_EQ(all, "");
    const auto kept = std::find_if(now.begin(), now.end(), [&](const Timber& t) { return t.id == hand.id; });
    EXPECT_EQ(kept != now.end(), !dropped);
    if (kept != now.end()) EXPECT_NEAR(kept->b[5], hand.b[5] - 5, 0.01);
  }
  // The part, edited (5 mm down) or deleted with its fittings.
  Timber byHand(const std::function<bool(const Timber&)>& which, bool drop) {
    const auto all = floorOf(m);
    const auto it = std::find_if(all.begin(), all.end(), which);
    if (it == all.end()) {
      ADD_FAILURE() << "no such part";
      return {};
    }
    if (!drop) {
      ok("move", {{"ids", {it->id}}, {"vector", {0, 0, -5}}});
      return *it;
    }
    json ids = {it->id};
    for (const auto& o : m.document().objects())
      if (const auto k = o.attributes.find("frame_key"); k != o.attributes.end() && k->second.rfind(it->key + "/fitting/", 0) == 0) ids.push_back(o.id), fittings.push_back(centre(o));
    ok("delete", {{"ids", ids}});
    return *it;
  }
  std::vector<gp_Pnt> fittings;  // where those deleted were
  gp_Pnt centre(const Object& o) const {
    const auto b = m.document().worldBounds(o);
    return gp_Pnt((b.CornerMin().XYZ() + b.CornerMax().XYZ()) / 2);
  }
  int fittingsOf(const std::string& id) const {  // the fittings now by the deleted part's key, at its old ends
    int n = 0;
    for (const auto& o : m.document().objects())
      if (const auto k = o.attributes.find("frame_key"); k != o.attributes.end() && k->second.rfind(id + "/fitting/", 0) == 0)
        for (const auto& p : fittings) n += centre(o).Distance(p) < 1;
    return n;
  }
};
// 1: example F, the 受け梁 at the stair's end, then an opening of a person's: it was made twice (the key counted the openings).
TEST_F(FrameFix2, TheBeamAtTheStairWithAnOpeningMore) {
  for (const bool drop : {false, true}) {
    SCOPED_TRACE(drop ? "deleted" : "edited");
    open("f");
    again({{"floor_openings", json::array()}});
    const Timber beam = byHand([](const Timber& t) { return t.key.find("/stair_edge/") != std::string::npos; }, drop);
    asPlanned(beam, drop);
    const json more = {{"floor_openings", {{{"storey", 2}, {"x", {0, 2}}, {"y", {0, 1}}}}}};
    for (const json& inputs : {more, json::object(), json{{"floor_openings", json::array()}}}) {
      SCOPED_TRACE(inputs.dump());
      const json made = again(inputs);
      asPlanned(beam, drop);
      EXPECT_EQ(warning(made, "元の場所が今の計画にありません"), "");
    }
  }
}
// As a frame of the version before has it: the key by the opening's number, with and without the parts' places in the record.
TEST_F(FrameFix2, AFrameOfBeforeWithTheNumberInItsKey) {
  for (const bool places : {true, false})
    for (const bool drop : {false, true}) {
      SCOPED_TRACE(std::string(places ? "places " : "keys ") + (drop ? "deleted" : "edited"));
      open("f");
      again({{"floor_openings", json::array()}});
      const Timber beam = byHand([](const Timber& t) { return t.key.find("/stair_edge/") != std::string::npos; }, drop);
      const auto path = std::filesystem::temp_directory_path() / "sbr_framefix2_before.sbr";
      ok("save", {{"replace", true}, {"path", path.string()}});
      json file;
      std::ifstream(path) >> file;
      const auto old = [&](std::string text) {
        const std::string now = "floor/opening/2/" + stair + "/";
        for (std::size_t at = text.find(now); at != std::string::npos; at = text.find(now, at)) text.replace(at, now.size(), "floor/opening/2/0/");
        return text;
      };
      file = json::parse(old(file.dump()));
      if (!places) {
        const std::function<void(json&)> take = [&](json& j) {
          if (j.is_string() && j.get<std::string>().find("\"part_places\"") != std::string::npos) {
            json record = json::parse(j.get<std::string>());
            record.erase("part_places");
            j = record.dump();
          } else if (j.is_structured()) {
            if (j.is_object()) j.erase("part_places");
            for (auto& each : j) take(each);
          }
        };
        take(file);
      }
      std::ofstream(path) << file.dump();
      ok("open", {{"path", path.string()}, {"discard", true}});
      std::filesystem::remove(path);
      if (!places) again();  // as it is: then it has them
      again({{"floor_openings", {{{"storey", 2}, {"x", {0, 2}}, {"y", {0, 1}}}}}});
      asPlanned(beam, drop);
    }
}
// 2: example G, a beam the stair's hole cut, then the stair moved: the change went to the piece that had its number.
TEST_F(FrameFix2, APieceLeftByAnOpeningWithTheStairMoved) {
  for (const bool drop : {false, true}) {
    SCOPED_TRACE(drop ? "deleted" : "edited");
    fittings.clear();
    open("g");
    again();
    moveStair(-M);
    again();
    const Timber piece = byHand([](const Timber& t) { return t.key == "floor/2/beam/9/opening/1"; }, drop);
    if (drop) EXPECT_EQ(fittings.size(), 2u);
    for (const double dy : {-4 * M, 0.0, 4 * M, M, -M}) {
      SCOPED_TRACE(dy);
      if (dy != 0) moveStair(dy);
      again();
      asPlanned(piece, drop);
      for (const auto& t : floorOf(plainModel))
        if (drop && t.key == piece.key) EXPECT_EQ(fittingsOf(piece.key), 0);
    }
  }
}
// Every piece the hole leaves, one after another: beams, joists and boards.
TEST_F(FrameFix2, EveryPieceAtTheHole) {
  struct Go { const char* name; double first[2], then[2]; };
  std::set<std::string> kinds;
  for (const Go& go : {Go{"g", {0, -M}, {0, -4 * M}}, Go{"f", {-300, 0}, {-400, 0}}, Go{"f", {0, 0}, {500, 0}}}) {
    SCOPED_TRACE(std::string(go.name) + " " + std::to_string(go.then[0]));
    open(go.name);
    again();
    if (go.first[0] != 0 || go.first[1] != 0) both("move", {{"ids", {stair}}, {"vector", {go.first[0], go.first[1], 0}}});
    again();
    std::vector<std::string> keys;
    for (const auto& t : floorOf(m))
      if (t.key.find("/opening/") != std::string::npos && t.b[5] > 2500 && t.key.rfind("floor/opening/", 0) != 0) keys.push_back(t.key), kinds.insert(t.kind);
    std::sort(keys.begin(), keys.end());
    EXPECT_FALSE(keys.empty());
    for (const auto& key : keys)
      for (const bool drop : {false, true}) {
        SCOPED_TRACE(key + (drop ? " deleted" : " edited"));
        const Timber piece = byHand([&](const Timber& t) { return t.key == key; }, drop);
        both("move", {{"ids", {stair}}, {"vector", {go.then[0], go.then[1], 0}}});
        again();
        asPlanned(piece, drop);
        for (int n = 0; n < 3; ++n) ASSERT_TRUE(m.undo());
        for (int n = 0; n < 2; ++n) ASSERT_TRUE(plainModel.undo());
      }
  }
  EXPECT_TRUE(kinds.count("floor_beam") && kinds.count("floor_sheathing"));
}
// The 受け梁 and the stair moved: the one kept stays where it is, told, and the stair has its own; the one deleted stays away.
TEST_F(FrameFix2, TheBeamAtAStairThatWentOn) {
  for (const bool drop : {false, true}) {
    SCOPED_TRACE(drop ? "deleted" : "edited");
    open("g");
    again();
    const Timber beam = byHand([](const Timber& t) { return t.key.find("/stair_edge/") != std::string::npos; }, drop);
    moveStair(-M);
    const json made = again();
    int edges = 0;
    for (const auto& t : floorOf(m)) edges += t.key.find("/stair_edge/") != std::string::npos;
    EXPECT_EQ(edges, drop ? 0 : 2);
    EXPECT_EQ(warning(made, "元の場所が今の計画にありません").empty(), drop);
    moveStair(M);
    again();
    asPlanned(beam, drop);
  }
}
// A section chosen for a piece goes with the piece, never to another that has its number.
TEST_F(FrameFix2, ASectionChosenForAPiece) {
  open("g");
  again();
  moveStair(-M);
  again();
  const std::string key = "floor/2/beam/9/opening/1", section = "TIMBER-120x330";
  again({{"member_sections", {{key, section}}}});
  const auto with = [&] {
    std::vector<Timber> out;
    for (const auto& t : floorOf(m))
      if (t.section == section) out.push_back(t);
    return out;
  };
  ASSERT_EQ(with().size(), 1u);
  const Timber chosen = with().front();
  for (const double dy : {-4 * M, 4 * M}) {
    moveStair(dy);
    again();
    for (const auto& t : with()) {  // the same part, or none
      EXPECT_EQ(t.id, chosen.id) << t.key;
      EXPECT_NEAR(t.b[4], chosen.b[4], 1) << t.key;
    }
  }
}
