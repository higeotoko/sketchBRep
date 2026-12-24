// Lane guidefix1 (docs/lanes/guidefix1.md): the faults found when the guide house was made from the first page to the last
// (docs/lanes/guide2.md 「見つけた不具合」), each with what it does now.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <string>

#include <Bnd_Box.hxx>

#include "sbr/BearingWall.h"
#include "sbr/ConstructionAssist.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/OpeningFrame.h"
#include "sbr/doc/Schedules.h"
#include "sbr/snap/Inference.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
struct GuideFixModel {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 700);
    return r.value("result", json::object());
  }
  std::string refused(const std::string& command, json args) {
    const json r = run(command, args);
    EXPECT_FALSE(r.value("ok", true)) << command;
    return r.value("error", std::string());
  }
  json frame(json inputs, const std::string& replace = {}) {
    json a = {{"inputs", std::move(inputs)}, {"preview", false}, {"expected_revision", m.history().revision()}};
    if (!replace.empty()) a["replace"] = replace;
    return ok("generate_frame", a);
  }
  std::string roof() {
    return ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"}, {"height", 3000}, {"pitch", 4}})
        .at("id");
  }
  json part(const std::string& key) {
    const json all = ok("load_inputs");
    for (const auto& p : all.at("parts"))
      if (p.at("key") == key) return p;
    return json();
  }
  // X1..X9, Y1..Y9 at 910, a storey 1FL.
  void grid() {
    ok("create_grid", {{"x_spacings", std::vector<double>(8, M)}, {"y_spacings", std::vector<double>(8, M)}});
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3500}}}}});
  }
  json layout(json rooms, bool preview = false) {
    return {{"level", "1FL"}, {"rooms", std::move(rooms)}, {"preview", preview}};
  }
};
struct GuideFix : testing::Test, GuideFixModel {};
}  // namespace

// ---- 4: loads entered, then the build-up chosen ----
TEST_F(GuideFix, ALoadEnteredBeforeTheRoofTypeGoesOnWithIt) {
  const std::string id = roof();
  ok("set_load_inputs", {{"parts", {{"roof:", {{"n_m2", 350}, {"source", "製品の資料"}}}}}});
  const json r = ok("set_roof_type", {{"ids", {id}}, {"type", "slate"}});
  EXPECT_NE(r.value("loads_note", std::string()).find("引き継ぎました"), std::string::npos) << r.dump();
  const json now = part("roof:slate");
  ASSERT_FALSE(now.is_null());
  EXPECT_NEAR(now.at("n_m2").get<double>(), 350, 1e-9) << now.dump();
  EXPECT_NE(now.dump().find("構成を選ぶ前に入れた値"), std::string::npos);
  // One step: undone together.
  ASSERT_TRUE(m.undo());
  EXPECT_TRUE(part("roof:slate").is_null());
  EXPECT_NEAR(part("roof:").at("n_m2").get<double>(), 350, 1e-9);
}

TEST_F(GuideFix, ALoadOfAnotherBuildUpIsNotTakenAndIsTold) {
  const std::string id = roof();
  ok("set_roof_type", {{"ids", {id}}, {"type", "slate"}});
  ok("set_load_inputs", {{"parts", {{"roof:slate", {{"n_m2", 350}, {"source", "製品の資料"}}}}}});
  const json r = ok("set_roof_type", {{"ids", {id}}, {"type", "metal_standing_seam"}});
  EXPECT_NE(r.value("loads_note", std::string()).find("使いません"), std::string::npos) << r.dump();
  // Nothing of the person's: nothing said.
  Modeler other;
  api::CommandApi b{other};
  const auto call = [&](const char* c, json a) { return json::parse(b.execute(json{{"command", c}, {"args", a}}.dump())); };
  const std::string plain = call("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"}, {"height", 3000}, {"pitch", 4}})["result"]["id"];
  EXPECT_FALSE(call("set_roof_type", {{"ids", {plain}}, {"type", "slate"}})["result"].contains("loads_note"));
}

// ---- 2: a point on a grid line keeps to the drawing grid ----
TEST(GuideFixSnap, AlongAGridLineInGridSteps) {
  snap::InferenceEngine engine;
  engine.setGuides({gp_Lin(gp_Pnt(910, 0, 0), gp_Dir(0, 1, 0))});
  snap::SnapQuery q;
  q.ray = snap::Ray{gp_Pnt(912, 473.78, 100000), gp_Dir(0, 0, -1)};
  q.cursor = snap::ScreenPoint{91.2, -47.378};
  q.project = [](const gp_Pnt& p) { return snap::ScreenPoint{p.X() / 10.0, -p.Y() / 10.0}; };
  q.pixelTolerance = 8;
  q.grid = snap::SnapQuery::Grid{gp_Ax3(gp_Pnt(0, 0, 0), gp_Dir(0, 0, 1), gp_Dir(1, 0, 0)), 455.0};
  const auto r = engine.snap(q);
  EXPECT_NEAR(r.point.X(), 910, 1e-6);
  EXPECT_NEAR(r.point.Y(), 455, 1e-6);
  q.grid.reset();  // no grid: where the pointer is, on the line
  EXPECT_NEAR(engine.snap(q).point.Y(), 473.78, 1e-6);
}

// ---- 7: only the floor beams deeper ----
TEST_F(GuideFix, FloorBeamsDeeperThanTheRimLeaveNoBraceShort) {
  const json braces = json::array({{{"storey", 1}, {"from", {2, 0}}, {"to", {3, 0}}}, {{"storey", 1}, {"from", {0, 3}}, {"to", {0, 4}}},
                                   {{"storey", 1}, {"from", {4, 8}}, {"to", {5, 8}}}});
  const auto fails = [&](const json& sections) {
    GuideFixModel fresh;
    json in = {{"x_bays", 8}, {"y_bays", 8}, {"storeys", 2}, {"braces", braces}};
    if (!sections.empty()) in["sections"] = sections;
    fresh.frame(in);
    std::map<std::string, int> out;
    const json check = fresh.ok("check_frame");
    for (const auto& r : check.at("results"))
      if (r.at("status") == "fail") ++out[r.value("rule_id", std::string("?")) + " " + r.value("reason_code", std::string())];
    return out;
  };
  EXPECT_TRUE(fails(json::object()).empty());
  for (const json& sections : {json{{"floor_beam", "TIMBER-120x300"}}, json{{"rim_beam", "TIMBER-120x300"}},
                               json{{"floor_beam", "TIMBER-120x300"}, {"rim_beam", "TIMBER-120x300"}}}) {
    const auto f = fails(sections);
    std::string told;
    for (const auto& [rule, n] : f) told += rule + "×" + std::to_string(n) + " ";
    EXPECT_TRUE(f.empty()) << sections.dump() << ": " << told;
  }
}

// ---- 5, 6: the wall calculation's first values ----
TEST_F(GuideFix, WallCalculationStartsFromTheDrawingsFigures) {
  grid();
  ok("layout_storey", layout(json::array({{{"name", "LDK"}, {"rect", {"X1", "Y1", "X9", "Y5"}}}, {{"name", "寝室"}, {"rect", {"X1", "Y5", "X9", "Y9"}}}})));
  const json a = json::parse(*construction::structureAssist(m.document(), "{}"));
  const json* first = nullptr;
  for (const auto& f : a.at("suggested_wall_floors"))
    if (f.contains("area_m2") && f.at("area_m2").is_number()) { first = &f; break; }
  ASSERT_NE(first, nullptr) << a.at("suggested_wall_floors").dump();
  EXPECT_NEAR(first->at("area_m2").get<double>(), 7.28 * 7.28, 0.01);
  EXPECT_EQ(first->at("plan").at("x"), json::array({0.0, 7280.0}));
  EXPECT_EQ(first->at("plan").at("y"), json::array({0.0, 7280.0}));
}
TEST_F(GuideFix, WindAreaIsTheDrawingsSum) {
  ok("create_box", {{"origin", {0, 0, 0}}, {"width", 6000}, {"depth", 4000}, {"height", 6000}});
  const auto x = construction::windStoreyAreas(m.document(), true, {1350, 4350});
  ASSERT_EQ(x.size(), 2u);
  EXPECT_NEAR(x[0] / 1e6, 4.0 * (6.0 - 1.35), 0.01);
  EXPECT_NEAR(x[1] / 1e6, 4.0 * (6.0 - 4.35), 0.01);
}

// ---- 10, 24: the rooms ----
TEST_F(GuideFix, LShapedRoomFromRectangles) {
  grid();
  ok("layout_storey", layout(json::array({{{"name", "ホール"}, {"rects", {{"X1", "Y1", "X5", "Y3"}, {"X1", "Y3", "X3", "Y5"}}}},
                                          {{"name", "洋室"}, {"rect", {"X3", "Y3", "X5", "Y5"}}}})));
  std::map<std::string, double> area;
  const json rooms = ok("list_rooms");
  for (const auto& r : rooms.at("rooms")) area[r.at("name")] = r.at("area_centre");
  EXPECT_NEAR(area["ホール"], 12 * 0.91 * 0.91, 1e-3);
  EXPECT_NEAR(area["洋室"], 4 * 0.91 * 0.91, 1e-3);
  const std::string apart = refused("layout_storey", layout(json::array({{{"name", "離れ"}, {"rects", {{"X6", "Y6", "X7", "Y7"}, {"X8", "Y8", "X9", "Y9"}}}}})));
  EXPECT_NE(apart.find("つながっていません"), std::string::npos) << apart;
}
TEST_F(GuideFix, OpeningsByGridLineAndWithoutADoorLeaf) {
  grid();
  const json two = json::array({{{"side", "south"}, {"kind", "window"}, {"width", 780}, {"height", 900}, {"at", "X3"}},
                                {{"side", "south"}, {"kind", "window"}, {"width", 780}, {"height", 900}, {"at", 5460}},
                                {{"to", "廊下"}, {"kind", "door"}, {"width", 780}, {"no_fitting", true}}});
  ok("layout_storey", layout(json::array({{{"name", "居間"}, {"rect", {"X1", "Y1", "X9", "Y5"}}, {"openings", two}}, {{"name", "廊下"}, {"rect", {"X1", "Y5", "X9", "Y7"}}}})));
  std::vector<double> xs;
  int bare = 0;
  for (const Object& o : m.document().objects()) {
    const auto openings = Modeler::openingsIn(m.document(), o.id);
    if (!openings) continue;
    for (const auto& op : *openings) {
      if (std::abs(op.center.Y()) < 200) xs.push_back(op.center.X());
    }
    const auto f = o.attributes.find("opening_no_fitting");  // 建具なし（決めた）, and no fitting drawn
    if (f != o.attributes.end() && f->second.find("true") != std::string::npos && !o.attributes.count("opening_fittings")) ++bare;
  }
  std::sort(xs.begin(), xs.end());
  ASSERT_EQ(xs.size(), 2u);
  EXPECT_NEAR(xs[0], 2 * M, 1);
  EXPECT_NEAR(xs[1], 5460, 1);
  EXPECT_EQ(bare, 1);
  // two in one place are told, not made one
  const json same = json::array({{{"side", "south"}, {"kind", "window"}}, {{"side", "south"}, {"kind", "window"}}});
  GuideFixModel fresh;
  fresh.grid();
  EXPECT_NE(fresh.refused("layout_storey", layout(json::array({{{"name", "居間"}, {"rect", {"X1", "Y1", "X9", "Y5"}}, {"openings", same}}}))).find("同じ所に開口が 2 つ"), std::string::npos);
}
TEST_F(GuideFix, PointsByGridNames) {
  grid();
  ok("layout_storey", layout(json::array({{{"name", "納戸"}, {"points", json::parse(R"([["X1","Y1"],["X3","Y1"],["X3","Y3"],["X1","Y3"]])")}}})));
  const std::string why = refused("layout_storey", layout(json::array({{{"name", "納戸2"}, {"points", json::parse(R"([["X1","Y4"],["X99","Y4"],["X3","Y6"],["X1","Y6"]])")}}})));
  EXPECT_NE(why.find("X99"), std::string::npos) << why;
  EXPECT_EQ(why.find("json.exception"), std::string::npos) << why;
}

// ---- 11: bearing walls of several walls ----
TEST_F(GuideFix, BearingWallChoicesOfSeveralWalls) {
  const json walls = ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"closed", true}, {"thickness", 120}, {"height", 2700}, {"base", 600}});
  std::vector<std::string> ids;
  for (const auto& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "wall") ids.push_back(o.id);
  ASSERT_GE(ids.size(), 2u) << walls.dump();
  frame({{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}});
  const json a = construction::bearingWallChoices(m, {ids[0]}), b = construction::bearingWallChoices(m, {ids[1]}), both = construction::bearingWallChoices(m, {ids[0], ids[1]});
  ASSERT_FALSE(a.at("intervals").empty()) << a.dump();
  EXPECT_EQ(both.at("intervals").size(), a.at("intervals").size() + b.at("intervals").size());
}

// ---- 12: rooms' finishes together ----
TEST_F(GuideFix, FinishOfSeveralRoomsIsOneStep) {
  grid();
  ok("layout_storey", layout(json::array({{{"name", "A"}, {"rect", {"X1", "Y1", "X5", "Y5"}}, {"finish", {{"wall", "クロス"}}}}, {{"name", "B"}, {"rect", {"X5", "Y1", "X9", "Y5"}}}})));
  json ids = json::array();
  const json rooms = ok("list_rooms");
  for (const auto& r : rooms.at("rooms")) ids.push_back(r.at("id"));
  ASSERT_EQ(ids.size(), 2u);
  const json done = ok("set_room_finish", {{"ids", ids}, {"floor", "フローリング"}, {"ceiling_height", 2400}});
  EXPECT_EQ(done.at("items").size(), 2u);
  for (const auto& id : ids) {
    const auto f = roomFinishOf(*m.document().find(id.get<std::string>()));
    EXPECT_EQ(f.floor, "フローリング");
    EXPECT_EQ(f.ceilingHeight, 2400);
  }
  EXPECT_EQ(roomFinishOf(*m.document().find(ids[0].get<std::string>())).wall.empty() && roomFinishOf(*m.document().find(ids[1].get<std::string>())).wall.empty(), false);
  ASSERT_TRUE(m.undo());
  for (const auto& id : ids) EXPECT_TRUE(roomFinishOf(*m.document().find(id.get<std::string>())).floor.empty());
}

// ---- 16: the step stays at the earth floor's edge ----
// Found while checking 15: selecting a foundation stem with a cut from above raised gp_Dir's exception here.
TEST_F(GuideFix, AHoleFromAboveHasNoPlaceAlongAWall) {
  std::string wall;
  for (const auto& o : m.document().objects())
    if (!o.shape.IsNull()) wall = o.id;
  EXPECT_TRUE(doc::openingGridDistances(m.document(), wall, gp_Pnt(0, 0, 0), gp::DZ(), 0, 100, 0).empty());
}

TEST_F(GuideFix, NoStepInTheMiddleOfAnEarthFloor) {
  grid();
  ok("layout_storey", layout(json::array({{{"name", "LDK"}, {"rect", {"X1", "Y1", "X7", "Y5"}}, {"openings", {{{"to", "玄関"}, {"kind", "door"}, {"width", 780}}}}},
                                          {{"name", "玄関"}, {"rect", {"X7", "Y1", "X9", "Y9"}}}})));
  std::string hall;
  const json rooms = ok("list_rooms");
  for (const auto& r : rooms.at("rooms"))
    if (r.at("name") == "玄関") hall = r.at("id");
  frame({{"x_bays", 8}, {"y_bays", 8}, {"storeys", 1}});
  const json r = ok("make_earth_floor", {{"room", hall}, {"outline", {{5460, 0}, {7280, 0}, {7280, 1820}, {5460, 1820}}}, {"floor_offset", -180}});
  ASSERT_FALSE(r.at("steps").empty());
  for (const auto& s : r.at("steps")) {
    double x0, y0, z0, x1, y1, z1;
    m.document().worldBounds(*m.document().find(s.at("id").get<std::string>())).Get(x0, y0, z0, x1, y1, z1);
    const bool atDoor = std::abs((x0 + x1) / 2 - 5460) < 300, atEdge = std::abs((y0 + y1) / 2 - 1820) < 300 && x1 - x0 > y1 - y0;
    EXPECT_TRUE(atDoor || atEdge) << x0 << "-" << x1 << ", " << y0 << "-" << y1;
    if (!atEdge) EXPECT_LE(y1, 1820 + 1) << "past the earth floor";
  }
}

// ---- 18: the ground and the building ----
TEST_F(GuideFix, TheFirstFrameIsRelatedToTheGround) {
  const std::string site = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {10000, -3000, 0}, {10000, 10000, 0}, {-3000, 10000, 0}}}}).at("id");
  ok("set_site_boundary", {{"outline", site}, {"source", "測量図"}});
  const std::string ground = ok("create_polygon", {{"points", {{0, 0, 0}, {8 * M, 0, 0}, {8 * M, 8 * M, 0}, {0, 8 * M, 0}}}}).at("id");
  const json samples = {{0, 0, 0}, {8 * M, 0, 0}, {8 * M, 8 * M, 0}, {0, 8 * M, 0}};
  const auto given = [&] { return json{{"outline", ground}, {"datum", "KBM"}, {"source", "測量図"}, {"samples", samples}}; };
  ok("set_site_ground", given());
  EXPECT_FALSE(m.document().settings().siteBoundary->ground->placement);
  const std::string id = frame({{"x_bays", 8}, {"y_bays", 8}}).at("frame");
  ASSERT_TRUE(m.document().settings().siteBoundary->ground->placement);
  EXPECT_EQ(m.document().settings().siteBoundary->ground->placement->building, id);
  EXPECT_TRUE(m.document().checkSiteGroundPlacement(*m.document().settings().siteBoundary->ground));
  ASSERT_TRUE(m.undo());  // one step
  EXPECT_FALSE(m.document().settings().siteBoundary->ground->placement);
  // The other way round: the ground given to a model with its frame.
  ok("set_site_ground", {{"clear", true}});
  const std::string again = frame({{"x_bays", 8}, {"y_bays", 8}}).at("frame");
  EXPECT_EQ(ok("set_site_ground", given()).value("building", std::string()), again);
  ok("set_site_ground", {{"clear", true}});
  json none = given();
  none["building"] = "";
  ok("set_site_ground", none);
  EXPECT_FALSE(m.document().settings().siteBoundary->ground->placement);
}

// ---- 23, 25, 27: the words ----
TEST_F(GuideFix, WordsAreJapaneseAndOfTheMenusNow) {
  const std::string wall = ok("create_wall", {{"points", json::array({{0, 0}, {3640, 0}})}, {"thickness", 120}, {"height", 2700}}).dump();
  std::string id;
  for (const auto& o : m.document().objects()) id = o.id;
  const std::string why = refused("set_opening_performance", {{"host", id}, {"u_value", 2.33}, {"source", "x"}});
  EXPECT_NE(why.find("開口がありません"), std::string::npos) << why;
  const std::string schema = api.schemaJson();
  EXPECT_EQ(schema.find("図面一式を書き出す"), std::string::npos);
  EXPECT_NE(schema.find("designated_coverage"), std::string::npos);
  ok("set_project_outline", {{"items", {{"designated_coverage", "60"}, {"designated_far", "200"}}}});
}
