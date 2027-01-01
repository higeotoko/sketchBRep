// Lane wallsfirst3 (docs/lanes/wallsfirst3.md): the same way as wallsfirst2 (a person draws walls, the commands do the rest) on
// houses harder to read: an upper storey hanging 455 mm over, a lean-to, a window under the upper storey's corner.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using nlohmann::json;

namespace {
constexpr double P = 910;

struct Use {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  json twice(const std::string& command, json args) {  // a preview, then the same call with its `apply`
    const json first = ok(command, args);
    EXPECT_TRUE(first.contains("apply")) << command << ": " << first.dump().substr(0, 800);
    args.update(first.value("apply", json::object()));
    return ok(command, args);
  }
};
bool has(const std::string& all, const std::string& words) { return all.find(words) != std::string::npos; }
json at(double x, double y) { return {x * P, y * P}; }

// Walls and windows alone, as a person draws them: the ground floor 6 x 5 bays (its last bay a lean-to), the upper floor 6 x 4
// and half a bay (455 mm) out over the south wall. A window of the ground floor stands under the upper storey's corner.
void drawWalls(Use& h, double windowY = 4, double southX = 2) {
  h.ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3450}}, {{"name", "桁天端"}, {"elevation", 6150}}}}});
  const auto wall = [&](json points, double base, double height, const char* type) {
    h.ok("create_wall", {{"points", points}, {"base", base}, {"height", height}, {"type", type}});
  };
  wall(json::array({at(0, 0), at(6, 0), at(6, 5), at(0, 5), at(0, 0)}), 600, 2850, "exterior_siding");
  wall(json::array({at(0, 3), at(6, 3)}), 600, 2850, "interior_board");
  wall(json::array({at(3, 3), at(3, 5)}), 600, 2850, "interior_board");
  wall(json::array({at(0, -.5), at(6, -.5), at(6, 4), at(0, 4), at(0, -.5)}), 3450, 2700, "exterior_siding");
  wall(json::array({at(3, -.5), at(3, 4)}), 3450, 2700, "interior_board");
  const auto window = [&](double x, double y, double z, double width) {
    h.ok("place_openings", {{"at", {x * P, y * P, z + 1200}}, {"width", width}, {"height", 900}, {"sill", 1100}, {"fitting", {{"type", "sliding_double"}}}});
  };
  window(0, windowY, 600, 740);
  window(southX, 0, 600, 1650);
  window(1, -.5, 3450, 1650);
}
std::string roofs(Use& h) {  // the lean-to's id
  h.ok("create_roof", {{"outline", {at(0, -.5), at(6, -.5), at(6, 4), at(0, 4)}}, {"kind", "gable"}, {"height", 6150}, {"pitch", 4}, {"eave", 450}});
  return h.ok("create_roof", {{"outline", {at(0, 4), at(6, 4), at(6, 5), at(0, 5)}}, {"kind", "shed"}, {"fall", {0, 1}}, {"height", 3450}, {"pitch", 2}, {"eave", 300}, {"wall_sides", "auto"}})["id"];
}
int walls(Use& h) {
  int n = 0;
  for (const auto& o : h.m.document().objects()) n += o.attributes.count("kind") && o.attributes.at("kind") == "wall";
  return n;
}
json spanOf(Use& h, const std::string& wall) {  // [y0, y1] of a wall's line along Y, in bays
  const auto line = doc::Modeler::wallReferenceLine(h.m.document(), *h.m.document().find(wall));
  return {std::min(line->first.Y(), line->second.Y()) / P, std::max(line->first.Y(), line->second.Y()) / P};
}

// The storey of a wall drawn before the levels were set is read by its foot: its windows were left out of the distance to the
// boundaries (法第2条6号), and the wall told as on no storey.
TEST(Wallsfirst3Walls, WallsDrawnBeforeTheLevelsAreReadOnTheirStorey) {
  Use h;
  h.ok("create_wall", {{"points", json::array({at(0, 0), at(4, 0), at(4, 4), at(0, 4), at(0, 0)})}, {"base", 600}, {"height", 2850}, {"type", "exterior_siding"}});
  h.ok("create_wall", {{"points", json::array({at(0, 0), at(4, 0), at(4, 4), at(0, 4), at(0, 0)})}, {"base", 3450}, {"height", 2700}, {"type", "exterior_siding"}});
  for (const double z : {600.0, 3450.0})
    h.ok("place_openings", {{"at", {2 * P, 0, z + 1200}}, {"width", 1650}, {"height", 900}, {"sill", 900}, {"fitting", {{"type", "sliding_double"}}}});
  h.ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3450}}, {{"name", "桁天端"}, {"elevation", 6150}}}}});
  const auto& document = h.m.document();
  const json permit = h.ok("permit_checks", {{"all", true}});
  EXPECT_FALSE(has(permit.dump(), "どの階の高さにも立っていない"));
  std::set<std::string> levels;
  for (const auto& row : doc::openingSchedule(document).rows) levels.insert(row.level);
  EXPECT_EQ(levels, (std::set<std::string>{"1FL", "2FL"}));
  const std::string source = "架空の例";
  h.ok("set_project_outline", {{"items", {{"fire_zone", "quasi_fire"}}}});
  h.ok("set_site_boundary", {{"points", {{-1000, -2000}, {5000, -2000}, {5000, 6000}, {-1000, 6000}}}, {"source", source}});
  h.ok("set_site_road", {{"start", {-1000, -2000}}, {"end", {5000, -2000}}, {"kind", "法42条1項1号"}, {"width_m", 6}, {"frontage_m", 6}, {"surface_z", 0}, {"source", source}});
  h.ok("set_fire_spread_conditions", {{"boundaries", {{{"start", {5000, -2000}}, {"end", {5000, 6000}}}, {{"start", {5000, 6000}}, {"end", {-1000, 6000}}}, {{"start", {-1000, 6000}}, {"end", {-1000, -2000}}}}},
                                      {"parallel_road_confirmed", true}, {"source", source}});
  const json fire = h.ok("check_drawing_set", {{"purpose", "submit"}});
  EXPECT_FALSE(has(fire.dump(), "fire_opening_unread")) << fire.dump().substr(0, 2000);
}

// The same house with its frame, foundation and loads: made once.
struct Wallsfirst3 : testing::Test {
  static std::unique_ptr<Use> made;
  static std::string frame;
  static void SetUpTestSuite() {
    made = std::make_unique<Use>();
    Use& h = *made;
    drawWalls(h, 3.5);
    const std::string shed = roofs(h);
    h.ok("set_roof_type", {{"ids", {shed}}, {"type", "metal_standing_seam"}});
    h.ok("create_slab", {{"outline", {at(0, 0), at(6, 0), at(6, 5), at(0, 5)}}, {"top", 600}, {"thickness", 24}});
    h.ok("create_slab", {{"outline", {at(0, -.5), at(6, -.5), at(6, 4), at(0, 4)}}, {"top", 3450}, {"thickness", 24}});
    h.ok("fit_walls_to_roof", {{"roof", shed}, {"split", true}});
    frame = h.twice("generate_frame", {{"from_walls", true}, {"inputs", {{"roof", "gable"}, {"roof_pitch", 4}, {"stock_length", 6000}}}, {"brief", true}}).value("frame", std::string());
    h.twice("generate_foundation", {{"inputs", {{"frame", frame}, {"type", "mat"}}}});
    h.ok("set_load_inputs", {{"suggested", true}, {"parts", {{"floor", {{"row", "floor_board"}}}, {"floor_upper", {{"row", "floor_board"}}}}}});
    h.ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/beimatsu/E110"}}}}}});
  }
  static void TearDownTestSuite() { made.reset(); }
  Use& h() { return *made; }
};
std::unique_ptr<Use> Wallsfirst3::made;
std::string Wallsfirst3::frame;
}  // namespace

// F6: the places walls enclose and no room names are told, and named by a point alone.
TEST(Wallsfirst3Walls, TheEnclosedPlacesWithoutARoomAreToldAndNamedByAPoint) {
  Use h;
  drawWalls(h);
  json open = h.ok("list_rooms").at("without_room");
  ASSERT_EQ(open.size(), 5u) << open.dump().substr(0, 800);
  double first = 0;
  json rooms = json::array();
  for (const auto& r : open) {
    EXPECT_TRUE(h.ok("room_at", {{"at", r["at"]}, {"base", r["base"]}}).value("closed", false));
    if (r["base"].get<double>() < 1000) first += r["area_centre"].get<double>(), rooms.push_back({{"name", "室" + std::to_string(rooms.size() + 1)}, {"at", r["at"]}});
  }
  EXPECT_NEAR(first, 30 * .91 * .91, 0.01);
  ASSERT_EQ(rooms.size(), 3u);
  const int before = walls(h);
  const json laid = h.ok("layout_storey", {{"level", "1FL"}, {"rooms", rooms}});
  EXPECT_EQ(walls(h), before) << "its walls stand already";
  EXPECT_TRUE(laid.value("not_in_plan", json::array()).empty()) << laid.dump().substr(0, 600);
  EXPECT_EQ(h.ok("list_rooms").at("without_room").size(), 2u) << "the upper storey's two are left";
  EXPECT_FALSE(h.run("layout_storey", {{"level", "1FL"}, {"rooms", {{{"name", "外"}, {"at", at(20, 20)}}}}}).value("ok", true));
}

// F5: a wall along the house and its lean-to is told, parted where asked, and its part fitted; never silently left.
TEST(Wallsfirst3Walls, AWallPartlyUnderTheLeanToIsToldAndPartedWhenAsked) {
  Use h;
  drawWalls(h);
  const std::string shed = roofs(h);
  json r = h.ok("fit_walls_to_roof", {{"roof", shed}});
  ASSERT_TRUE(r.contains("left")) << r.dump();
  ASSERT_EQ(r["left"].size(), 2u) << r.dump();
  for (const auto& l : r["left"]) EXPECT_NEAR(l["at"][0][1].get<double>(), 4 * P, 1) << l.dump();
  // the window under the corner is in the way: nothing changed, and how far it has to go is said
  const int before = walls(h);
  const std::size_t undos = h.m.history().undoCount();
  const json no = h.run("fit_walls_to_roof", {{"roof", shed}, {"split", true}});
  ASSERT_FALSE(no.value("ok", true));
  EXPECT_TRUE(has(no.dump(), "move_opening")) << no.dump();
  EXPECT_TRUE(has(no.dump(), "Y 方向に -370 mm")) << no.dump();
  EXPECT_EQ(walls(h), before);
  EXPECT_EQ(h.m.history().undoCount(), undos);
  std::string west;
  for (const auto& l : r["left"])
    if (l["at"][0][0].get<double>() < 1) west = l["wall"];
  ASSERT_FALSE(west.empty());
  h.ok("move_opening", {{"host", west}, {"opening", 1}, {"by", {0, -P / 2, 0}}});
  r = h.ok("fit_walls_to_roof", {{"roof", shed}, {"split", true}});
  EXPECT_FALSE(r.contains("left")) << r.dump();
  ASSERT_EQ(r["split"].size(), 2u);
  EXPECT_EQ(walls(h), before + 2);
  for (const auto& s : r["split"]) {
    ASSERT_EQ(s["walls"].size(), 2u);
    std::set<double> ends;
    for (const auto& id : s["walls"]) {
      const json span = spanOf(h, id);
      ends.insert(std::round(span[0].get<double>() * 2) / 2), ends.insert(std::round(span[1].get<double>() * 2) / 2);
    }
    EXPECT_EQ(ends, (std::set<double>{0, 4, 5})) << s.dump();
  }
  int windows = 0;
  for (const auto& s : r["split"])
    for (const auto& id : s["walls"])
      if (const auto list = h.m.openings(id.get<std::string>())) windows += static_cast<int>(list->size());
  EXPECT_EQ(windows, 1) << "the window once, in its own piece";
  h.m.undo();
  EXPECT_EQ(walls(h), before) << "one undo step";
}

// F5: split_wall itself, and layout_storey's split_at on a wall that stands.
TEST(Wallsfirst3Walls, AWallIsPartedAtPointsWithItsWindowsInTheirPieces) {
  Use h;
  drawWalls(h, 3.5);
  h.ok("create_room", {{"at", at(3, 1)}, {"base", 600}, {"name", "居間"}});
  const double area = h.ok("list_rooms")["rooms"][0]["area_centre"];
  std::string south;
  for (const auto& w : doc::Modeler::wallsAtPoint(h.m.document(), gp_Pnt(4.5 * P, 0, 1000)))
    if (w.inside) south = w.wall;
  ASSERT_FALSE(south.empty());
  EXPECT_FALSE(h.run("split_wall", {{"wall", south}, {"at", at(2, 0)}}).value("ok", true)) << "in the window";
  EXPECT_FALSE(h.run("split_wall", {{"wall", south}, {"at", at(4, 2)}}).value("ok", true)) << "not on it";
  const json parts = h.ok("split_wall", {{"wall", south}, {"at", json::array({at(4, 0), at(5, 0)})}})["walls"];
  ASSERT_EQ(parts.size(), 3u);
  EXPECT_EQ(parts[0], south);
  EXPECT_NEAR(h.ok("list_rooms")["rooms"][0]["area_centre"].get<double>(), area, 1e-6);
  const json laid = h.ok("layout_storey", {{"level", "1FL"}, {"rooms", {{{"name", "居間"}, {"at", at(3, 1)}}}}, {"others", "keep"}, {"split_at", {at(6, 4)}}});
  ASSERT_TRUE(laid.contains("split_walls")) << laid.dump().substr(0, 600);
  EXPECT_EQ(laid["split_walls"][0]["walls"].size(), 2u);
}

// F1, F10: the bays are counted from the walls, not from the edge that hangs half a bay over; a window under the upper storey's
// corner is proposed a place beside it (the corner's through column stays).
TEST(Wallsfirst3Walls, TheGridFollowsTheWallsAndTheCornerColumnIsKept) {
  Use h;
  drawWalls(h);
  roofs(h);
  json r = h.ok("generate_frame", {{"from_walls", true}, {"inputs", {{"roof", "gable"}, {"roof_pitch", 4}}}});
  const json lines = r.at("from_walls").at("axes").at("y");
  EXPECT_LE(lines.size(), 7u) << "-455, 0, 910 ... 4550: " << lines.dump();
  ASSERT_TRUE(r.contains("opening_alignment")) << r.dump().substr(0, 600);
  json corner;
  for (const auto& o : r["opening_alignment"])
    if (o.contains("corner_column")) corner = o;
  ASSERT_TRUE(corner.is_object()) << r["opening_alignment"].dump().substr(0, 1200);
  EXPECT_EQ(std::abs(corner["shift_mm"].get<int>()), 455) << corner.dump();
  EXPECT_TRUE(has(corner["text"].get<std::string>(), "通し柱"));
}

// F7: words people use are answered; nothing found says what to do.
TEST(Wallsfirst3Words, TheWordsOfPeopleWhoMakeHousesFindTheCommands) {
  Use h;
  const std::pair<const char*, const char*> asked[] = {{"筋かいを入れる", "layout_bearing_walls"}, {"直下率", "column_stacking"},      {"玄関の土間", "make_earth_floor"},
                                                       {"囲まれた領域の一覧", "list_rooms"},        {"壁で囲まれた所に室を作る", "create_room"}, {"オーバーハング", "generate_frame"},
                                                       {"壁を分ける", "split_wall"},                {"小屋組の横架材 単位体積重量", "set_seismic_inputs"}};
  for (const auto& [query, command] : asked) {
    const json found = h.ok("find_commands", {{"query", query}, {"limit", 5}})["commands"];
    EXPECT_TRUE(std::any_of(found.begin(), found.end(), [&, c = command](const json& f) { return f["name"] == c; })) << query << ": " << found.dump().substr(0, 400);
    for (const auto& f : found) EXPECT_NE(f["what"].get<std::string>().rfind("docs/", 0), 0u) << f.dump();
  }
  EXPECT_TRUE(has(h.ok("find_commands", {{"query", "ぬるぽ"}})["next"], "work_order"));
}

// F8: the command beside a row is the one to call now.
TEST(Wallsfirst3Words, TheCommandBesideAPermitRowIsTheOneToCallNow) {
  Use h;
  drawWalls(h);
  const auto command = [&](int stage, const std::string& item) {
    const json all = h.ok("permit_checks", {{"all", true}});
    for (const auto& s : all.at("stages"))
      for (const auto& row : s.at("rows"))
        if (s["stage"] == stage && row["item"].get<std::string>().rfind(item, 0) == 0) return row.value("command", std::string("-"));
    return std::string("no row");
  };
  EXPECT_EQ(command(6, "屋根"), "create_roof");
  EXPECT_EQ(command(2, "通り芯"), "generate_frame") << "from_walls makes the grid";
  roofs(h);
  EXPECT_NE(command(6, "屋根"), "create_roof");
}

// F2: the upper storey's columns on the tips of the 跳ね出し梁 have their way down, told as a cantilever and never as a pass of its
// size; the cantilevers are read as cantilevers.
TEST_F(Wallsfirst3, TheColumnsOnAnOverhangStandOnItsCantilevers) {
  const json rows = h().ok("check_foundation_supports")["rows"];
  int tips = 0;
  for (const auto& r : rows)
    if (r.value("cantilever", false)) {
      ++tips;
      EXPECT_TRUE(has(r.dump(), "未評価")) << r.dump();
    }
  EXPECT_GE(tips, 2);
  const json checks = h().ok("check_structure")["checks"];
  for (const auto& c : checks) EXPECT_FALSE(c["rule"] == "SUPPORT" && c["status"] == "fail") << c.dump().substr(0, 600);
  EXPECT_TRUE(std::any_of(checks.begin(), checks.end(), [](const json& c) { return c["reason_code"] == "on_cantilever" && c["status"] == "not_evaluated"; }));
  const json beams = h().ok("check_beams")["beams"];
  for (const auto& b : beams)
    for (const auto& id : b["beams"]) {
      const doc::Object* o = h().m.document().find(id.get<std::string>());
      if (o && b["status"] != "not_evaluated" && o->attributes.count("overhang") && o->attributes.at("overhang") == "cantilever") {
        EXPECT_TRUE(has(b.dump(), "跳ね出し") || has(b.dump(), "片持ち")) << b.dump().substr(0, 800);
      }
    }
}

// A 跳ね出し梁 over a wide window of the wall it turns on: held there by a 受け梁 over the window (it hung from the next wall,
// metres inside).
TEST(Wallsfirst3Beams, ACantileverOverAWideWindowIsHeldOnTheWallItTurnsOn) {
  Use h;
  drawWalls(h, 3.5, 3);
  h.ok("place_openings", {{"at", {5.5 * P, 0, 1800}}, {"width", 780}, {"height", 2200}, {"sill", 0}, {"fitting", {{"type", "swing_single"}, {"hinge", "left"}}}});  // a tall door further on
  roofs(h);
  const std::string frame = h.twice("generate_frame", {{"from_walls", true}, {"inputs", {{"roof", "gable"}, {"roof_pitch", 4}}}, {"brief", true}}).value("frame", std::string());
  int reaching = 0;
  const json list1 = h.ok("check_beams")["beams"];
  for (const auto& b : list1)
    for (const auto& id : b["beams"]) {
      const doc::Object* o = h.m.document().find(id.get<std::string>());
      if (!o || !o->attributes.count("overhang") || o->attributes.at("overhang") != "cantilever") continue;
      ++reaching;
      ASSERT_FALSE(b["spans"].empty()) << b.dump().substr(0, 800);
      EXPECT_NEAR(b["spans"][0]["from_mm"].get<double>(), 0, 70) << "its first support is on the wall at y = 0: " << b.dump().substr(0, 800);
    }
  EXPECT_GE(reaching, 4);
  int under = 0;
  for (const auto& b : list1)
    for (const auto& id : b["beams"]) {
      const doc::Object* o = h.m.document().find(id.get<std::string>());
      if (!o || !o->attributes.count("beam_support")) continue;
      ++under;
      EXPECT_EQ(b["status"], "not_evaluated") << b.dump();  // (the floor beside it is not read: never said to be 以内)
    }
  EXPECT_GE(under, 1);
  // a brace coming to the top of the column at its end from the next bay is not in its way: the 受け梁 stays
  const json brace = {{"storey", 1}, {"from", {1, 1}}, {"to", {2, 1}}};
  h.twice("generate_frame", {{"from_walls", true}, {"replace", frame}, {"brief", true}, {"inputs", {{"roof", "gable"}, {"roof_pitch", 4}, {"braces", json::array({brace})}}}});
  int braces = 0;
  for (const auto& o : h.m.document().objects()) braces += o.attributes.count("kind") && o.attributes.at("kind") == "brace";
  ASSERT_EQ(braces, 1);
  int after = 0;
  for (const auto& o : h.m.document().objects()) after += o.attributes.count("beam_support") && o.attributes.at("kind") == "floor_beam";
  EXPECT_GE(after, 1);
}

// The upper columns over a lower one, as a figure and never a verdict.
TEST_F(Wallsfirst3, TheStackingOfTheColumnsIsAFigure) {
  const json r = h().ok("column_stacking");
  ASSERT_EQ(r["status"], "reference") << r.dump();
  const int all = r["upper_columns"], on = r["stacked"];
  EXPECT_GT(all, 8);
  EXPECT_EQ(static_cast<int>(r["not_stacked"].size()), all - on);
  EXPECT_NEAR(r["rate"].get<double>(), static_cast<double>(on) / all, 0.006);
  EXPECT_TRUE(std::any_of(r["not_stacked"].begin(), r["not_stacked"].end(), [](const json& c) { return std::abs(c["at"][1].get<double>() + P / 2) < 1; })) << "the overhang's";
  Use bare;
  EXPECT_EQ(bare.ok("column_stacking")["status"], "not_evaluated");
}

// F9: two timbers in one place are named, with where.
TEST_F(Wallsfirst3, AClashIsToldWithItsMembersAndItsPlace) {
  const std::size_t undos = h().m.history().undoCount();
  std::string beam;
  for (const auto& o : h().m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "floor_beam") beam = o.id;
  ASSERT_FALSE(beam.empty());
  h().m.setFrameFollows(false);
  ASSERT_TRUE(h().m.transform({beam}, [] { gp_Trsf t; t.SetTranslation(gp_Vec(0, 0, -400)); return t; }()));
  h().m.setFrameFollows(true);
  int clashes = 0;
  const json list2 = h().ok("check_structure")["checks"];
  for (const auto& c : list2) {
    if (c["status"] != "fail") continue;
    EXPECT_FALSE(c["at"].empty() && !c["targets"].empty()) << c.dump().substr(0, 500);
    if (c["rule"] != "COM-01" || c["targets"].empty()) continue;  // (the row of the whole check has none)
    ASSERT_TRUE(c.contains("members")) << c.dump().substr(0, 500);
    ++clashes;
    EXPECT_EQ(c["members"].size(), c["targets"].size()) << c.dump().substr(0, 500);
  }
  EXPECT_GT(clashes, 0) << h().ok("check_structure").dump().substr(0, 3000);
  while (h().m.history().undoCount() > undos) h().m.undo();
}

// F12: a beam made as deep as the check says is not over again (its たわみ too).
TEST(Wallsfirst3Beams, TheDepthSaidIsEnoughForTheSagToo) {
  for (const double span : {5460.0, 4550.0}) {
    double depth = 180;
    std::string fix;
    for (int round = 0; round < 2; ++round) {
      Use h;
      const auto member = [&](const char* role, gp_Pnt a, gp_Pnt b, double width, double deep) {
        doc::Modeler::MemberSpec s;
        s.start = a, s.end = b, s.section.width = width, s.section.depth = deep, s.role = role, s.materialClass = "timber";
        if (std::abs(a.Z() - b.Z()) < 1e-6) s.up = gp::DZ(), s.anchor.up = 1;
        return *h.m.createMember(s);
      };
      std::string beam;
      for (int line = 0; line < 3; ++line) {
        const double y = line * 910.0;
        for (const double x : {0.0, span}) member("column", {x, y, 540}, {x, y, 3000 - depth}, 105, 105);
        const std::string one = member("floor_beam", {0, y, 3000}, {span, y, 3000}, 120, depth);
        if (line == 1) beam = one;
      }
      h.ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/beimatsu/E110"}}}}}});
      const json list3 = h.ok("check_beams")["beams"];
      for (const auto& b : list3) {
        if (std::find(b["beams"].begin(), b["beams"].end(), beam) == b["beams"].end()) continue;
        if (round == 0) {
          ASSERT_EQ(b["status"], "over") << b.dump().substr(0, 800);
          fix = b["fix"];
          EXPECT_TRUE(has(fix, "たわみも入れた大きさ")) << fix;
          const std::string mark = "せいを ";
          depth = std::atof(fix.substr(fix.find(mark) + mark.size()).c_str());
          ASSERT_GT(depth, 180);
        } else {
          EXPECT_EQ(b["status"], "within") << depth << ": " << b.dump().substr(0, 800);
        }
      }
    }
  }
}

// F3: a floor beam over a wide door rests on the 受け梁 there: the floor beams' row is found, the heaviest, and said so.
TEST(Wallsfirst3Beams, ABeamHeldByABeamOverADoorHasItsRow) {
  for (const bool held : {true, false}) {
    Use h;
    drawWalls(h, 3.5);
    roofs(h);
    const auto member = [&](const char* role, gp_Pnt a, gp_Pnt b, double deep) {
      doc::Modeler::MemberSpec s;
      s.start = a, s.end = b, s.section.width = 105, s.section.depth = deep, s.role = role, s.materialClass = "timber";
      if (std::abs(a.Z() - b.Z()) < 1e-6) s.up = gp::DZ(), s.anchor.up = 1;
      ASSERT_TRUE(h.m.createMember(s));
    };
    for (const double y : {0.0, 8190.0}) member("column", {1820, y, 540}, {1820, y, 3170}, 105);
    member("floor_beam", {1820, 0, 3410}, {1820, 8190, 3410}, 240);
    if (held) {
      for (const double x : {910.0, 2730.0}) member("column", {x, 4550, 540}, {x, 4550, 2930}, 105);
      member("floor_beam", {910, 4550, 3170}, {2730, 4550, 3170}, 240);
    }
    const std::string all = h.ok("seismic_load").dump();
    EXPECT_EQ(has(all, "令第84条の床ばりの行（8 m 以下まで）にありません"), !held);
    EXPECT_EQ(has(all, "いちばん重い行（8 m 以下）で数えた"), held);
  }
}
