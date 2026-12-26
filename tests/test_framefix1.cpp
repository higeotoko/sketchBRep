// Lane framefix1 (docs/lanes/framefix1.md): the frame's floor openings: beams kept by hand beside a 吹抜け, openings side by side,
// a person's opening in a 吹抜け, a 吹抜け by its use in the floor area. Every figure here is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "sbr/ConstructionCheck.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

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
  std::string failed() {
    const auto r = construction::checkFrame(m.document(), json{{"rules", {"COM-01", "COM-02", "TMB-02"}}}.dump());
    EXPECT_TRUE(r) << r.error();
    std::string out;
    const json read = r ? json::parse(*r) : json{{"results", json::array()}};
    for (const auto& row : read.at("results"))
      if (row.value("status", "") == "fail") out += row.dump().substr(0, 500) + "\n";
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
  EXPECT_EQ(made.at("merged_beams")[0].at("gone_ids"), json::array({was[0].id, was[1].id}));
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
