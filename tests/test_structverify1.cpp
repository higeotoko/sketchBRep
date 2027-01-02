// Lane structverify1 (docs/lanes/structurecalc.md): what an independent calculation (tools/structverify) found, kept from coming back.
#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
// A floor of 4 x 3 bays of 900 on eight columns: three long beams, and short pieces between them. `turned`: the same, X and Y changed over.
struct BeamFloor {
  Modeler m;
  api::CommandApi api{m};
  bool turned;
  explicit BeamFloor(bool t) : turned(t) {}
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  gp_Pnt at(double x, double y, double z) const { return turned ? gp_Pnt(y, x, z) : gp_Pnt(x, y, z); }
  void member(const char* role, gp_Pnt a, gp_Pnt b, double width, double depth) {
    Modeler::MemberSpec s;
    s.start = a, s.end = b, s.section.width = width, s.section.depth = depth, s.role = role, s.materialClass = "timber";
    if (std::abs(a.Z() - b.Z()) < 1e-6) s.up = gp::DZ(), s.anchor.up = 1;
    const auto r = m.createMember(s);
    ASSERT_TRUE(r) << r.error();
  }
  // The columns' G and P by their places, "x,y" of the floor before it is turned; and whether a support had to be guessed.
  std::pair<std::map<std::string, std::array<double, 2>>, bool> build() {
    ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3324}}}}});
    const double end = 3600, wide = 2700;
    for (const double x : {0.0, end}) member("sill", at(x, 0, 540), at(x, wide, 540), 120, 120), member("rim_beam", at(x, 0, 3300), at(x, wide, 3300), 120, 240);
    for (int k = 0; k <= 3; ++k) {
      const double y = 900.0 * k;
      for (const double x : {0.0, end}) member("column", at(x, y, 540), at(x, y, 3060), 105, 105);
      member(k == 0 || k == 3 ? "rim_beam" : "floor_beam", at(60, y, 3300), at(end - 60, y, 3300), 120, 240);
    }
    // The pieces between the long beams, on one line.
    for (int i = 1; i < 4; ++i)
      for (int k = 0; k < 3; ++k) member("floor_beam", at(900.0 * i, 900.0 * k + 60, 3300), at(900.0 * i, 900.0 * k + 840, 3300), 120, 240);
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor_upper", {{"row", "floor_tatami"}}}}}});
    const json checks = ok("column_post_checks");
    std::map<std::string, std::array<double, 2>> loads;
    for (const json& c : checks.at("columns")) {
      double x = c.at("at")[0], y = c.at("at")[1];
      if (turned) std::swap(x, y);
      loads[std::to_string(std::lround(x)) + "," + std::to_string(std::lround(y))] = {c.at("axial").at("g_kn").get<double>(), c.at("axial").at("p_kn").get<double>()};
    }
    return {loads, checks.dump().find("支えが読めない") != std::string::npos};
  }
};
}  // namespace

// The short pieces' load comes down through the long beams, whichever way the floor lies. (They were taken as holding each other up, end to
// end, and their load went to the nearest column instead: the columns of the long beams had too little.)
TEST(StructVerify1, PiecesBetweenLongBeamsHangOnThemWhicheverWayTheFloorLies) {
  const auto [along, guessed] = BeamFloor(false).build();
  const auto [turned, guessedTurned] = BeamFloor(true).build();
  EXPECT_FALSE(guessed);
  EXPECT_FALSE(guessedTurned);
  ASSERT_EQ(along.size(), 8u);
  ASSERT_EQ(turned.size(), 8u);
  double all = 0;
  for (const auto& [place, load] : along) {
    ASSERT_TRUE(turned.count(place)) << place;
    EXPECT_NEAR(turned.at(place)[0], load[0], 0.02) << place;
    EXPECT_NEAR(turned.at(place)[1], load[1], 0.02) << place;
    all += load[1];
  }
  // By hand: 1300 N/㎡ (令第85条, 大ばり・柱) on 3.6 x 2.7 m; a middle column has the half of a strip 0.9 m wide.
  EXPECT_NEAR(all, 1.3 * 3.6 * 2.7, 0.05);
  EXPECT_NEAR(along.at("0,900")[1], 1.3 * 0.9 * 1.8, 0.05);
  EXPECT_NEAR(turned.at("3600,1800")[1], 1.3 * 0.9 * 1.8, 0.05);
}
