// docs/lanes/drawreview7b.md: what is beside a wall, outside or a part of the house with no room made yet: one answer for the
// daylight, the envelope, the 矩計図 (and the windows' details) and 延焼. Every value is 「架空」.
#include <gtest/gtest.h>

#include <array>
#include <nlohmann/json.hpp>
#include <string>
#include <tuple>
#include <vector>

#include <gp.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/OpenAir.h"
#include "sbr/doc/SectionDetails.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const char* kFake = "架空（openair1）";

struct OpenAir1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};

  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  std::string wall(std::vector<std::array<double, 2>> points, double base = 0, double height = 2700) {
    json p = json::array();
    for (const auto& [x, y] : points) p.push_back({x * M, y * M});
    return ok("create_wall", {{"points", p}, {"thickness", 120}, {"height", height}, {"base", base}})["ids"][0];
  }
  void box(double x0, double y0, double x1, double y1, double base = 0) {
    wall({{x0, y0}, {x1, y0}}, base), wall({{x1, y0}, {x1, y1}}, base), wall({{x1, y1}, {x0, y1}}, base), wall({{x0, y1}, {x0, y0}}, base);
  }
  void room(double x, double y, const char* name, double base = 0) { ok("create_room", {{"at", {x * M, y * M}}, {"base", base}, {"name", name}}); }
  // A cover over the plan, a hole in it left open.
  void over(const char* kind, double x0, double y0, double x1, double y1, double z) {
    const json made = ok("create_box", {{"origin", {x0 * M, y0 * M, z}}, {"width", (x1 - x0) * M}, {"depth", (y1 - y0) * M}, {"height", 150}});
    ok("set_attribute", {{"ids", json::array({made.contains("id") ? made["id"] : made["ids"][0]})}, {"key", "kind"}, {"value", kind}});
  }
  void site() {
    ok("set_site_boundary", {{"points", {{-9000, -9000}, {20000, -9000}, {20000, 20000}, {-9000, 20000}}}, {"source", kFake}});
    ok("set_site_zone", {{"zone", "residential"}, {"source", kFake}});
    ok("set_site_north", {{"angle", 90}, {"source", kFake}});
  }
  void window(const std::string& host) {
    ok("place_openings", {{"host", host}, {"face_normal", {1, 0, 0}}, {"count", 1}, {"width", 1200}, {"height", 900}, {"sill", 1000}, {"fitting", {{"type", "sliding_double"}}}});
  }
  json lightOf(const std::string& host) {
    const json all = ok("daylight_factor_estimates");
    for (const auto& e : all.at("openings"))
      if (e.value("host", "") == host) return e;
    ADD_FAILURE() << "no opening of " << host;
    return json::object();
  }
  bool section(const std::string& host) {
    for (const auto& c : kanabakariCandidates(m.document()))
      if (c.wall == host) return true;
    return false;
  }
  // The same answer everywhere: 1 outside, 0 inside, -1 not told.
  void expect(const std::string& host, int answer) {
    EXPECT_EQ(section(host), answer == 1);
    const json undecided = ok("detail_drawings").at("kanabakari").at("undecided");
    EXPECT_EQ(undecided.dump().find(host) != std::string::npos, answer == -1) << undecided.dump();
    const json light = lightOf(host);
    EXPECT_EQ(light.contains("factor"), answer == 1) << light.dump();
    EXPECT_EQ(light.dump().find("決められません") != std::string::npos, answer == -1) << light.dump();
    bool row = false;
    const json envelope = ok("envelope_inputs");
    for (const auto& p : envelope.at("parts"))
      if (p.at("part") == "wall" && p.dump().find(host) != std::string::npos) row = true;
    EXPECT_EQ(row, answer == 1);
    if (answer == -1) EXPECT_NE(envelope.dump().find("決められません"), std::string::npos);
  }
  // Two rooms wide, one of them made: the partition between, with a window in it.
  std::string halfMade(double roomX) {
    site();
    box(0, 0, 8, 4);
    const std::string between = wall({{4, 0}, {4, 4}});
    room(roomX, 2, "居間");
    window(between);
    return between;
  }
  // ロの字: a house round a court.
  std::string ring(bool marks) {
    site();
    box(0, 0, 10, 10);
    wall({{3, 3}, {7, 3}}), wall({{7, 3}, {7, 7}}), wall({{7, 7}, {3, 7}});
    const std::string west = wall({{3, 7}, {3, 3}});
    if (marks) room(1.5, 5, "廊下");
    window(west);
    return west;
  }
  void ringRoof(double eaves, double z) {
    over("roof", -0.5, -0.5, 10.5, 3 + eaves, z), over("roof", -0.5, 7 - eaves, 10.5, 10.5, z);
    over("roof", -0.5, 3, 3 + eaves, 7, z), over("roof", 7 - eaves, 3, 10.5, 7, z);
  }
};
}  // namespace

TEST_F(OpenAir1, APartitionBesideARoomNotMadeIsNoOuterWall) {
  const std::string between = halfMade(2);
  over("roof", -0.5, -0.5, 8.5, 4.5, 2700);
  expect(between, 0);
}
TEST_F(OpenAir1, TheSameWithTheOtherRoomMade) {
  const std::string between = halfMade(6);
  over("roof", -0.5, -0.5, 8.5, 4.5, 2700);
  expect(between, 0);
}
TEST_F(OpenAir1, WithNoRoofYetItIsAsked) {
  expect(halfMade(2), -1);
}
TEST_F(OpenAir1, UnderTheFloorOfTheStoreyAboveItIsIndoors) {
  const std::string between = halfMade(2);
  over("slab", 0, 0, 8, 4, 2750);
  expect(between, 0);
}
// 吹抜け: the 2nd storey's floor leaves it out, the roof is over it.
TEST_F(OpenAir1, AVoidUnderTheRoofIsIndoors) {
  const std::string between = halfMade(2);
  over("slab", 0, 0, 4, 4, 2750);
  over("roof", -0.5, -0.5, 8.5, 4.5, 5600);
  expect(between, 0);
}
// The upper storey's wall on the 吹抜け, the room below it marked on the 1st floor only.
TEST_F(OpenAir1, TheUpperWallOnAVoidIsAnInnerOne) {
  site();
  box(0, 0, 8, 4), box(0, 0, 8, 4, 2900);
  const std::string between = wall({{4, 0}, {4, 4}}, 2900);
  room(2, 2, "寝室", 2900), room(6, 2, "居間");
  window(between);
  over("slab", 0, 0, 4, 4, 2750);
  over("roof", -0.5, -0.5, 8.5, 4.5, 5600);
  expect(between, 0);
}
// A balcony behind low walls, the roof over it.
TEST_F(OpenAir1, ABalconyUnderTheRoofIsOutside) {
  site();
  box(0, 0, 4, 4);
  wall({{4, 0}, {6, 0}}, 0, 1100), wall({{6, 0}, {6, 4}}, 0, 1100), wall({{6, 4}, {4, 4}}, 0, 1100);
  room(2, 2, "寝室");
  over("roof", -0.5, -0.5, 6.5, 4.5, 2700);
  EXPECT_EQ(OpenAir(m.document()).beside({4 * M, 2 * M, 0}, gp::DX(), 0), Beside::Outside);
  EXPECT_EQ(OpenAir(m.document()).beside({4 * M, 2 * M, 0}, gp::DX().Reversed(), 0), Beside::Inside);
}
// 延焼: a wall given an outer build-up towards a place no room is made in is not passed without a word.
TEST_F(OpenAir1, TheFireReviewAsksToo) {
  const auto note = [&](const std::string& host) {
    const json all = ok("fire_spread_review");
    for (const auto& o : all.at("openings"))
      if (o.dump().find(host) != std::string::npos) return o.dump();
    return std::string();
  };
  const std::string between = halfMade(2);
  ok("set_fire_spread_conditions", {{"boundaries", {{{"start", {20000, -9000}}, {"end", {20000, 20000}}}}}, {"source", kFake}});
  ok("set_wall_type", {{"ids", json::array({between})}, {"type", "exterior_siding"}, {"outside", "right"}});
  EXPECT_NE(note(between).find("決められません"), std::string::npos) << note(between);
  over("roof", -0.5, -0.5, 8.5, 4.5, 2700);
  EXPECT_NE(note(between).find("囲まれた中"), std::string::npos) << note(between);
}
TEST_F(OpenAir1, AWindowOnTheOpenSideOfAUFacesOutside) {
  site();
  wall({{0, 0}, {9, 0}}), wall({{9, 0}, {9, 8}}), wall({{9, 8}, {6, 8}}), wall({{6, 8}, {6, 2}}), wall({{6, 2}, {3, 2}});
  const std::string court = wall({{3, 2}, {3, 8}});
  wall({{3, 8}, {0, 8}}), wall({{0, 8}, {0, 0}});
  room(1.5, 5, "居間");
  window(court);
  expect(court, 1);  // (not enclosed: told without a roof)
  over("roof", -0.5, -0.5, 9.5, 2.5, 2700), over("roof", -0.5, 2.5, 3.5, 8.5, 2700), over("roof", 5.5, 2.5, 9.5, 8.5, 2700);
  expect(court, 1);
}
TEST_F(OpenAir1, ACourtUnderTheSkyIsOutside) {
  const std::string west = ring(true);
  ringRoof(0.5, 2700);
  expect(west, 1);
}
TEST_F(OpenAir1, ACourtWithNoRoofDrawnYetIsAsked) {
  expect(ring(true), -1);
}
TEST_F(OpenAir1, ACourtGivenARoomIsIndoors) {
  const std::string west = ring(true);
  ringRoof(0.5, 2700);
  room(5, 5, "サンルーム");
  expect(west, 0);
}
// 光庭: a small one, two storeys deep.
TEST_F(OpenAir1, ALightWellIsOutside) {
  site();
  box(0, 0, 8, 6);
  wall({{3, 2}, {5, 2}}), wall({{5, 2}, {5, 4}}), wall({{5, 4}, {3, 4}});
  const std::string west = wall({{3, 4}, {3, 2}});
  room(1, 3, "居間");
  window(west);
  for (const auto& [kind, z, out] : {std::tuple{"slab", 2750.0, 0.0}, std::tuple{"roof", 5600.0, 0.5}}) {
    over(kind, -out, -out, 8 + out, 2 + out, z), over(kind, -out, 4 - out, 8 + out, 6 + out, z);
    over(kind, -out, 2, 3 + out, 4, z), over(kind, 5 - out, 2, 8 + out, 4, z);
  }
  expect(west, 1);
}
