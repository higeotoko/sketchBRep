// Lane persona1a (docs/lanes/persona1a.md): what the persona run 「若手・平屋」 found on the frame and the levels, as rules
// for every house. F-10: a frame made on a model with its own 1FL stands on it (no second 「木造架構 1 1FL」 counted as a
// storey); F-11・F-12: the window's start from the model (grid, storeys, 軒高, the walls with openings); F-13: a roof
// fits only the walls on its outline; F-19: the bedroom's detector counted (one 1FL); F-25: the levels row says levels,
// not storeys, and two levels of one storey's name are told.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionFrame.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RegionalRules.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct Persona1a : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string grid, inner, south;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2000);
    return r.value("result", json::object());
  }
  // A one-storey house as the persona drew it: levels GL 0・1FL `fl`・軒高 fl + 2700, a 6 x 4 grid, the outer walls and a
  // partition on X4 on the 1FL, a bedroom with a smoke detector on its ceiling (2400), a window in the south wall.
  void house(double fl = 500) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", fl}},
                                  {{"name", "軒高"}, {"elevation", fl + 2700}}}}});
    ASSERT_TRUE(m.setProjectOutline({{"main_use", "一戸建ての住宅"}, {"region", "jp-14100"}}));
    const json g = ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {M, M, M, M, M, M}}, {"y_spacings", {M, M, M, M}}});
    grid = g.value("grid", std::string());
    const json outer = ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})},
                                          {"type", "exterior_siding"}, {"height", 2700}, {"base", fl}});
    for (const auto& id : outer.at("ids")) {  // the south wall: the one along y = 0
      double a0, b0, c0, a1, b1, c1;
      m.document().worldBounds(*m.document().find(id.get<std::string>())).Get(a0, b0, c0, a1, b1, c1);
      if (b0 < 1 && b1 < 300 && a1 - a0 > 3 * M) south = id.get<std::string>();
    }
    ASSERT_FALSE(south.empty()) << outer.dump();
    inner = ok("create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"}, {"height", 2400},
                               {"base", fl}}).at("ids")[0];
    const json room = ok("create_room", {{"at", {1.5 * M, 2 * M}}, {"base", fl}, {"name", "寝室"}});
    ok("set_room_finish", {{"id", room.at("id")}, {"ceiling_height", 2400}});
    ok("place_device", {{"kind", "smoke_detector"}, {"position", {1.5 * M, 2 * M, fl + 2400}}, {"mount", "ceiling"}});
    double x0, y0, z0, x1, y1, z1;
    m.document().worldBounds(*m.document().find(south)).Get(x0, y0, z0, x1, y1, z1);
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {4.5 * M, y0, fl + 800}}, {"width", 1650},
                          {"height", 1100}, {"sill", 800}});
  }
  json frame(json inputs) {
    inputs["storeys"] = 1;
    inputs["grid"] = grid;
    return ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  std::vector<std::string> floorLevels() {
    std::vector<std::string> out;
    for (const auto& l : m.document().settings().levels)
      if (isFloorLevelName(l.name)) out.push_back(l.name);
    return out;
  }
  double levelZ(const std::string& name) {
    for (const auto& l : m.document().settings().levels)
      if (l.name == name) return l.elevation;
    ADD_FAILURE() << "no level " << name;
    return 0;
  }
  const PermitCheck* gridCheck(const std::string& item) {
    static std::vector<PermitCheck> checks;
    checks = permitGridChecks(m.document());
    for (const auto& c : checks)
      if (c.item == item) return &c;
    return nullptr;
  }
};
}  // namespace

// F-10・F-19・F-25: the frame stands on the model's 1FL (500): one floor level, the foundation under it, the bedroom's
// detector counted, the levels row says 1 storey of 3 levels.
TEST_F(Persona1a, AFrameStandsOnTheModelsFirstFloorLevel) {
  house(500);
  const json made = frame(json::object());
  ASSERT_TRUE(made.contains("frame")) << made.dump().substr(0, 2000);
  EXPECT_EQ(floorLevels(), std::vector<std::string>{"1FL"});
  for (const auto& l : m.document().settings().levels) EXPECT_NE(l.name, "木造架構 1 GL") << "the model's GL is taken";
  EXPECT_LT(levelZ("木造架構 1 土台天端"), 500.0);
  EXPECT_LT(levelZ("木造架構 1 基礎天端"), levelZ("木造架構 1 土台天端"));
  EXPECT_NEAR(levelZ("木造架構 1 桁天端"), 500.0 + 2700.0, 1.0) << "the eave over the model's 1FL";
  bool told = false;
  for (const auto& w : made.value("warnings", json::array())) told |= w.get<std::string>().find("モデルの階のレベル") != std::string::npos;
  EXPECT_TRUE(told) << made.value("warnings", json::array()).dump();
  // F-19: the bedroom and its detector on one storey
  const auto alarms = homeFireAlarms(m.document());
  bool counted = false;
  for (const auto& p : alarms.places)
    if (p.what.find("寝室") != std::string::npos) counted = p.smoke == 1;
  EXPECT_TRUE(counted);
  // F-25: levels, not storeys; no duplicate
  const auto* row = gridCheck("階（レベル）");
  ASSERT_NE(row, nullptr);
  EXPECT_NE(row->details.find("うち階として数える物 1"), std::string::npos) << row->details;
  EXPECT_EQ(gridCheck("同じ階のレベルが 2 つ以上"), nullptr);
  // made again: it stays on the same levels
  const json again = ok("generate_frame", {{"replace", made.at("frame")}, {"inputs", {{"storeys", 1}, {"grid", grid}}},
                                           {"preview", false}, {"expected_revision", m.history().revision()}});
  EXPECT_EQ(floorLevels(), std::vector<std::string>{"1FL"});
}

// F-10: a 1FL too low for the sill and the floor over the GL: the frame makes its own 1FL as before, says so, and stage 2
// tells the two levels of one storey's name.
TEST_F(Persona1a, AFirstFloorTooLowIsToldNotTaken) {
  house(150);
  const json made = frame(json::object());
  ASSERT_TRUE(made.contains("frame")) << made.dump().substr(0, 2000);
  EXPECT_EQ(floorLevels().size(), 2u);
  bool told = false;
  for (const auto& w : made.value("warnings", json::array())) told |= w.get<std::string>().find("1FL が 2 つ") != std::string::npos;
  EXPECT_TRUE(told) << made.value("warnings", json::array()).dump();
  const auto* dup = gridCheck("同じ階のレベルが 2 つ以上");
  ASSERT_NE(dup, nullptr);
  EXPECT_TRUE(dup->attention);
  EXPECT_NE(dup->details.find("木造架構 1 1FL"), std::string::npos) << dup->details;
}

// A 1FL given to the frame wins over the model's (as before).
TEST_F(Persona1a, AGivenFirstFloorLevelWins) {
  house(500);
  frame({{"levels", {{"first_fl", 700}}}});
  EXPECT_NEAR(levelZ("木造架構 1 1FL"), 700.0, 1e-6);
}

// F-11・F-12: what the window starts from: the model's only grid and its bays, one storey, 軒高 − 1FL, the wall with an
// opening.
TEST_F(Persona1a, TheWindowStartsFromTheModel) {
  house(500);
  const json s = construction::frameStartFromModel(m, "");
  EXPECT_EQ(s.value("grid", std::string()), grid);
  EXPECT_EQ(s.value("x_bays", 0), 6);
  EXPECT_EQ(s.value("y_bays", 0), 4);
  EXPECT_EQ(s.value("storeys", 0), 1);
  EXPECT_NEAR(s.value("eave_height", 0.0), 2700.0, 1e-6);
  const json hosts = s.at("opening_hosts");
  EXPECT_NE(std::find(hosts.begin(), hosts.end(), json(south)), hosts.end()) << s.dump();
  EXPECT_EQ(std::find(hosts.begin(), hosts.end(), json(inner)), hosts.end());
  // with them, no column or stud stands in the window
  EXPECT_EQ(s.value("omit_columns_in_openings", false), true);
  frame({{"opening_hosts", hosts}, {"omit_columns_in_openings", true}});
  const auto plan = permitPlanChecks(m.document());
  for (const auto& c : plan)
    if (c.item == "開口を通る柱・間柱・筋かい") EXPECT_EQ(c.state, "入力済み") << c.details;
}

// F-13: a roof fits the walls on its outline; the partition inside keeps its height.
TEST_F(Persona1a, ARoofFitsOnlyTheWallsOnItsOutline) {
  house(500);
  const json roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                                       {"height", 3200}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  const auto under = m.wallsUnderRoof(roof.at("id"));
  EXPECT_EQ(std::find(under.begin(), under.end(), inner), under.end()) << "the partition is not fitted by default";
  EXPECT_NE(std::find(under.begin(), under.end(), south), under.end());
  const json fitted = ok("fit_walls_to_roof", {{"roof", roof.at("id")}});
  EXPECT_EQ(std::find(fitted.at("walls").begin(), fitted.at("walls").end(), json(inner)), fitted.at("walls").end());
  // named, an inner wall is fitted
  ok("fit_walls_to_roof", {{"roof", roof.at("id")}, {"walls", {inner}}});
}

// G-01 (ペルソナ点検 総 2 階): a two-storey frame on a model with 1FL and 2FL stands on both: two storeys, not four.
TEST_F(Persona1a, ATwoStoreyFrameStandsOnBothFloorLevels) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}},
                                {{"name", "2FL"}, {"elevation", 3400}}}}});
  grid = ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {M, M, M, M, M}}, {"y_spacings", {M, M, M, M}}}).value("grid", std::string());
  ok("create_wall", {{"points", json::array({{0, 0}, {5 * M, 0}, {5 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"},
                     {"height", 2900}, {"base", 500}});
  ok("create_wall", {{"points", json::array({{0, 0}, {5 * M, 0}, {5 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"},
                     {"height", 2900}, {"base", 3400}});
  const json made = ok("generate_frame", {{"inputs", {{"storeys", 2}, {"grid", grid}}}, {"preview", false},
                                          {"expected_revision", m.history().revision()}});
  ASSERT_TRUE(made.contains("frame")) << made.dump().substr(0, 1500);
  EXPECT_EQ(floorLevels(), (std::vector<std::string>{"1FL", "2FL"}));
  EXPECT_LT(levelZ("木造架構 1 土台天端"), 500.0);
  EXPECT_EQ(gridCheck("同じ階のレベルが 2 つ以上"), nullptr);
  const auto* row = gridCheck("階（レベル）");
  ASSERT_NE(row, nullptr);
  EXPECT_NE(row->details.find("うち階として数える物 2"), std::string::npos) << row->details;
}

// K-03 (ペルソナ点検 工務店): a first-storey brace on an inner line stands on a sill by default (令第45条: 横架材から横架材);
// sills_under_braces: false leaves it out, told.
TEST_F(Persona1a, AnInnerBraceStandsOnASill) {
  house(500);
  const auto sillsOnX3 = [&] {
    int n = 0;
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind");
      if (k == o.attributes.end() || k->second != "sill") continue;
      double x0, y0, z0, x1, y1, z1;
      m.document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
      if (x0 < 3 * M && x1 > 3 * M && y1 - y0 > 300 && y0 < M && y1 > 1) ++n;
    }
    return n;
  };
  const json braces = json::array({{{"storey", 1}, {"from", {3, 0}}, {"to", {3, 1}}}});
  const json made = frame({{"braces", braces}});
  EXPECT_GT(sillsOnX3(), 0);
  const json without = ok("generate_frame", {{"replace", made.at("frame")}, {"inputs", {{"storeys", 1}, {"grid", grid}, {"braces", braces},
                                                                                           {"sills_under_braces", false}}},
                                             {"preview", false}, {"expected_revision", m.history().revision()}});
  EXPECT_EQ(sillsOnX3(), 0);
  bool told = false;
  for (const auto& w : without.value("warnings", json::array())) told |= w.get<std::string>().find("下に土台がありません") != std::string::npos;
  EXPECT_TRUE(told);
}

// K-01 (ペルソナ点検 工務店): a kept interior sill now on the outline (the plan changed) is the perimeter's, told, not refused;
// one given on the outline for a new frame is refused in words for a person.
TEST_F(Persona1a, AnInteriorSillOnTheOutlineIsToldInJapanese) {
  house(500);
  const json r = run("generate_frame", {{"inputs", {{"storeys", 1}, {"grid", grid}, {"interior_sills", json::array({{{"from", {6, 0}}, {"to", {6, 4}}}})}}},
                                        {"preview", true}});
  EXPECT_FALSE(r.value("ok", true));
  EXPECT_NE(r.value("error", std::string()).find("外周の上"), std::string::npos) << r.dump();
  // made with an interior sill on X4, then again on a plan of 3 bays across (X4 now the outline): told, made
  const json first = frame({{"interior_sills", json::array({{{"from", {3, 0}}, {"to", {3, 4}}}})}});
  ASSERT_TRUE(first.contains("frame")) << first.dump().substr(0, 1500);
  const json again = run("generate_frame", {{"replace", first.at("frame")}, {"inputs", {{"storeys", 1}, {"grid", grid}, {"first_floor", {{"x", {0, 3}}, {"y", {0, 4}}}}}},
                                            {"on_modified", "preserve"}, {"preview", true}});
  ASSERT_TRUE(again.value("ok", false)) << again.dump().substr(0, 1500);
  bool told = false;
  for (const auto& w : again.at("result").value("warnings", json::array())) told |= w.get<std::string>().find("外周の土台にしました") != std::string::npos;
  EXPECT_TRUE(told) << again.at("result").value("warnings", json::array()).dump().substr(0, 2000);
}

// K-05 (ペルソナ点検 工務店): a lean-to's roof does not fit the first storey's wall that carries the upper storey's wall.
TEST_F(Persona1a, ALeanToRoofLeavesTheWallUnderTheUpperWall) {
  ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 3000}}}}});
  ok("create_wall", {{"points", json::array({{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}})}, {"thickness", 200}, {"height", 3000}});
  const std::string under = ok("create_wall", {{"points", json::array({{4000, 0}, {4000, 6000}})}, {"thickness", 200}, {"height", 3000}}).at("ids")[0];
  ok("create_wall", {{"points", json::array({{0, 0}, {4000, 0}, {4000, 6000}, {0, 6000}, {0, 0}})}, {"thickness", 200}, {"height", 2800},
                     {"base", 3000}});
  const json lean = ok("create_roof", {{"outline", json::array({{4000, 0}, {8000, 0}, {8000, 6000}, {4000, 6000}})}, {"kind", "shed"},
                                       {"height", 3000}, {"pitch", 3}, {"eave", 450}, {"fall", {1, 0}}, {"wall_sides", json::array({3})}});
  const auto walls = m.wallsUnderRoof(lean.at("id"));
  EXPECT_EQ(std::find(walls.begin(), walls.end(), under), walls.end()) << "the wall under the upper storey's wall";
  EXPECT_FALSE(walls.empty());
}
