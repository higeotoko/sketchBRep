// Lane houses2 (docs/lanes/houses2.md): faults found by drawing two houses unlike the examples (a one-storey hip house and
// a two-storey L with a lean-to, a balcony and a void). Each test failed before its fix.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
struct Houses2 : testing::Test {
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
  static json rect(const char* name, double x0, double y0, double x1, double y1, json openings = json::array()) {
    return {{"name", name}, {"rect", {x0 * M, y0 * M, x1 * M, y1 * M}}, {"openings", openings}};
  }
};
}  // namespace

// The lean-to's 桁 (eave_beam, 240) is not as deep as the second floor's beams (300): the first storey's columns, studs
// and braces under it reach its underside (before: 60 mm short, BRC-01 failed and the columns stood under nothing).
TEST_F(Houses2, UnderALeanToTheUprightsReachItsEaveBeam) {
  json inputs = {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2},
                 {"second_floor", {{"x", {0, 4}}, {"y", {0, 4}}}},
                 {"sections", {{"eave_beam", "TIMBER-120x240"}, {"roof_beam", "TIMBER-120x240"},
                               {"floor_beam", "TIMBER-120x300"}, {"rim_beam", "TIMBER-120x300"}}},
                 {"braces", {{{"storey", 1}, {"from", {6, 0}}, {"to", {6, 1}}}, {{"storey", 1}, {"from", {0, 0}}, {"to", {0, 1}}}}}};
  const json preview = ok("generate_frame", {{"inputs", inputs}});
  ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", preview.value("revision", -1)}});
  double eave = 0;
  const auto bounds = [&](const Object& o) {
    std::array<double, 6> b{};
    m.document().worldBounds(o).Get(b[0], b[1], b[2], b[3], b[4], b[5]);
    return b;
  };
  for (const auto& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "eave_beam" && o.attributes.at("frame_key").rfind("roof/lower/0/eaves/", 0) == 0) eave = bounds(o)[2];
  ASSERT_GT(eave, 0.0);
  int columns = 0, studs = 0;
  for (const auto& o : m.document().objects()) {
    if (!o.attributes.count("frame_key") || !o.attributes.count("kind")) continue;
    const std::string kind = o.attributes.at("kind"), key = o.attributes.at("frame_key");
    const auto b = bounds(o);
    if ((kind != "column" && kind != "stud") || (b[0] + b[3]) / 2 < 4 * M + 100 || b[2] > eave) continue;
    if (kind == "column") ++columns;
    if (kind == "stud") ++studs;
    EXPECT_NEAR(b[5], eave, 0.5) << key;
  }
  EXPECT_GE(columns, 7);
  EXPECT_GE(studs, 4);
  const json checks = ok("check_frame", {{"system", "timber"}, {"rules", {"BRC-01"}}});
  int braces = 0;
  for (const auto& r : checks.at("results")) {
    ++braces;
    EXPECT_NE(r.value("status", std::string()), "fail") << r.value("message", std::string());
  }
  EXPECT_GE(braces, 2);
}

// The middle of the north wall is where an inner wall meets it, end on, with the L's open side beyond: the wall's outside
// was not found (方位 未入力, so UA and ηAC could not be worked out).
TEST_F(Houses2, AnOuterWallWhoseMiddleMeetsAnInnerWallHasItsDirection) {
  ok("layout_storey", {{"base", 0}, {"height", 2700},
                       {"rooms", {rect("寝室", 0, 0, 4, 4), rect("ホール", 0, 4, 4, 11), rect("子供室", 4, 4, 8, 11)}}});
  ok("create_polygon", {{"points", {{-3000, -3000, 0}, {12000, -3000, 0}, {12000, 14000, 0}, {-3000, 14000, 0}}}, {"name", "敷地"}});
  std::string site;
  for (const auto& o : m.document().objects())
    if (o.name == "敷地") site = o.id;
  ok("set_site_boundary", {{"outline", site}, {"source", "架空"}});
  ok("set_site_north", {{"angle", 0}, {"source", "架空"}});
  int walls = 0, north = 0;
  const json inputs = ok("envelope_inputs");
  for (const auto& p : inputs.at("parts")) {
    if (p.value("part", std::string()) != "wall") continue;
    ++walls;
    EXPECT_FALSE(p.value("direction", std::string()).empty()) << p.dump();
    if (p.value("direction", std::string()) == "N") ++north;
  }
  EXPECT_EQ(walls, 6);
  EXPECT_EQ(north, 1);
}

// Of many openings, the refusal names the one that does not fit.
TEST_F(Houses2, ARefusedLayoutNamesTheOpening) {
  const json r = run("layout_storey",
                     {{"base", 0}, {"height", 2700},
                      {"rooms", {rect("寝室", 0, 0, 4, 4, {{{"name", "寝室 南"}, {"side", "south"}, {"at", 2 * M}, {"width", 1690}, {"height", 1800}, {"sill", 0}},
                                                           {{"name", "寝室 東"}, {"side", "east"}, {"at", 0.4 * M}, {"width", 1690}, {"height", 1100}, {"sill", 900}}})}}});
  EXPECT_FALSE(r.value("ok", true));
  EXPECT_NE(r.value("error", std::string()).find("寝室 東"), std::string::npos) << r.dump();
}

// gable_sides on a right-angled L: the south end and the east end are the gables, the outer corner a hip. (Before: kept on
// the roof, not used: gables at all the ends of the two strips, a valley running down to the outer corner.)
TEST_F(Houses2, GableSidesOfARightAngledLAreUsed) {
  const json outline = {{0, 0}, {4 * M, 0}, {4 * M, 4 * M}, {8 * M, 4 * M}, {8 * M, 11 * M}, {0, 11 * M}};
  const json roof = ok("create_roof", {{"outline", outline}, {"kind", "gable"}, {"height", 6000}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 300}, {"gable_sides", {0, 3}}});
  EXPECT_EQ(roof.at("gable_sides"), json({0, 3}));
  // the overhang: 300 past the gables (sides 0 and 3), 600 past the others
  const Object* o = m.document().find(roof.at("id").get<std::string>());
  ASSERT_TRUE(o);
  double x0, y0, z0, x1, y1, z1;
  m.document().worldBounds(*o).Get(x0, y0, z0, x1, y1, z1);
  EXPECT_NEAR(x0, -600, 1);
  EXPECT_NEAR(y0, -300, 1);
  EXPECT_NEAR(x1, 8 * M + 300, 1);
  EXPECT_NEAR(y1, 11 * M + 600, 1);
  // a rectangle: the gables on the long sides when they are chosen, the ridge across
  const json box = {{0, 0}, {8 * M, 0}, {8 * M, 4 * M}, {0, 4 * M}};
  const auto ridge = [&](json sides) {
    return ok("create_roof", {{"outline", box}, {"kind", "gable"}, {"height", 3000}, {"pitch", 4}, {"eave", 600}, {"gable_sides", sides}}).value("ridge_height", 0.0);
  };
  EXPECT_NEAR(ridge({0, 2}) - ridge({1, 3}), 0.4 * 2 * M, 1);
}

// The second floor's plan of the drawing set: the first storey's columns under shallow floor beams (300: their heads within
// the 400 the plan looks under its floor) are not on it. (Before: empty squares in the middle of its rooms.)
TEST_F(Houses2, ThePlanOfAnUpperFloorHasNoColumnsOfTheStoreyBelow) {
  json inputs = {{"x_bays", 4}, {"y_bays", 4}, {"storeys", 2}, {"finish_thickness", 12},
                 {"sections", {{"floor_beam", "TIMBER-120x300"}, {"rim_beam", "TIMBER-120x300"}, {"eave_beam", "TIMBER-120x240"}}},
                 {"columns", {{{"at", {2, 2}}, {"storey", 1}}}}};
  const json preview = ok("generate_frame", {{"inputs", inputs}});
  ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", preview.value("revision", -1)}});
  double floor2 = 0, head = 0;
  for (const auto& o : m.document().objects()) {
    if (!o.attributes.count("frame_key")) continue;
    std::array<double, 6> b{};
    if (o.shape.IsNull()) continue;
    m.document().worldBounds(o).Get(b[0], b[1], b[2], b[3], b[4], b[5]);
    if (o.attributes.at("frame_key") == "column/2/2/1") head = b[5];
    if (o.attributes.at("frame_key").rfind("floor/2/cell/", 0) == 0) floor2 = std::max(floor2, b[5]);
  }
  floor2 += 12;
  ASSERT_GT(head, floor2 - 400.0);  // within what the plan looks at
  draw::ViewSpec spec;
  spec.kind = draw::ViewKind::Plan;
  spec.frame = gp_Ax3(gp_Pnt(0, 0, floor2 + 1100), gp_Dir(0, 0, 1), gp_Dir(1, 0, 0));
  spec.depth = 1500;
  spec.wallsBelow = floor2;
  spec.excludeTags = {"2階床組", "小屋組", "金物"};
  const auto squares = [&] {
    const auto view = draw::makeView(m.document(), spec);
    EXPECT_TRUE(view) << (view ? "" : view.error());
    int n = 0;
    if (view)
      for (const auto& i : view->items)
        for (const auto& p : i.points)
          if (std::abs(std::abs(p.X() - 2 * M) - 60) < 1 && std::abs(std::abs(p.Y() - 2 * M) - 60) < 1) ++n;
    return n;
  };
  EXPECT_EQ(squares(), 0);
}

// Several rooms at once: the refusal names the room that has nothing to place (it told only 「rooms 2」).
TEST_F(Houses2, RoomsWithNothingToPlaceAreNamed) {
  json closet = rect("食品庫", 4, 0, 5, 1);
  closet["use"] = "収納";
  ok("layout_storey", {{"base", 0}, {"height", 2700}, {"rooms", {rect("寝室", 0, 0, 4, 4), closet}}});
  const json r = run("apply_room_devices", {{"rooms", {{{"room", "寝室"}}, {{"room", "食品庫"}}}}});
  EXPECT_FALSE(r.value("ok", true));
  EXPECT_NE(r.value("error", std::string()).find("「食品庫」"), std::string::npos) << r.dump();
  ok("apply_room_devices", {{"rooms", json::array({{{"room", "寝室"}}})}});
}

// No slab on the second floor: the 吹抜け is not floor (before: counted, while the note told that it is not), and the
// ceiling of the room under it is open there (before: right across it).
TEST_F(Houses2, AVoidIsNoFloorAndHasNoCeilingUnderIt) {
  m.setLevels({{"", "1FL", 0.0}, {"", "2FL", 2900.0}});
  json living = rect("LDK", 0, 0, 8, 4);
  living["finish"] = {{"ceiling_height", 2400}};
  ok("layout_storey", {{"base", 0}, {"height", 2900}, {"rooms", json::array({living})}});
  ok("layout_storey", {{"base", 2900}, {"height", 2700}, {"rooms", {rect("寝室", 0, 0, 5, 4), rect("吹抜け", 5, 0, 8, 4)}}});
  const json areas = ok("area_table");
  double upper = -1;
  for (const auto& r : areas.value("rows", json::array()))
    if (r.dump().find("2FL") != std::string::npos) upper = r.at("legal_floor").is_number() ? r.at("legal_floor").get<double>() : -1;
  EXPECT_NEAR(upper, 5 * 4 * M * M / 1e6, 0.01) << areas.dump().substr(0, 1500);
  const json made = ok("make_ceilings");
  bool seen = false;
  for (const auto& id : made.at("ids")) {
    const Object* board = m.document().find(id.get<std::string>());
    ASSERT_NE(board, nullptr);
    std::array<double, 6> b{};
    m.document().worldBounds(*board).Get(b[0], b[1], b[2], b[3], b[4], b[5]);
    if (b[2] > 2900) continue;
    seen = true;
    EXPECT_LT(b[3], 5 * M + 1.0);
  }
  EXPECT_TRUE(seen);
}

// 'at' that is on two walls to the other room (one along x, one along y): told which was taken.
TEST_F(Houses2, AnOpeningThatFitsTwoWallsIsTold) {
  const auto points = [](std::initializer_list<std::pair<double, double>> list) {
    json out = json::array();
    for (const auto& [x, y] : list) out.push_back({x * M, y * M});
    return out;
  };
  const json hall = {{"name", "ホール"}, {"points", points({{0, 0}, {8, 0}, {8, 4}, {4, 4}, {4, 8}, {0, 8}})}};
  const json door = {{"name", "洋室の戸"}, {"to", "ホール"}, {"at", 5.5 * M}};
  const json r = ok("layout_storey", {{"base", 0}, {"height", 2700}, {"rooms", {hall, rect("洋室", 4, 4, 8, 8, json::array({door}))}}});
  EXPECT_NE(r.value("issues", json::array()).dump().find("2 つ以上の壁"), std::string::npos) << r.dump().substr(0, 800);
  json sided = door;
  sided["side"] = "south";
  Modeler other;
  api::CommandApi second{other};
  const json q = json::parse(second.execute(json{{"command", "layout_storey"}, {"args", {{"base", 0}, {"height", 2700},
      {"rooms", {hall, rect("洋室", 4, 4, 8, 8, json::array({sided}))}}}}}.dump()));
  ASSERT_TRUE(q.value("ok", false)) << q.dump().substr(0, 800);
  EXPECT_EQ(q.dump().find("2 つ以上の壁"), std::string::npos);
}

// The timber's default kind (すぎ) is not a sheet's (before: 「面材（耐力壁） すぎ・無等級」 on the 使用構造材料一覧表).
TEST_F(Houses2, TheDefaultTimberIsNotASheetsMaterial) {
  json inputs = {{"x_bays", 4}, {"y_bays", 4}, {"storeys", 1}, {"sections", {{"floor_sheathing", "PLYWOOD-24"}}}};
  const json preview = ok("generate_frame", {{"inputs", inputs}});
  ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", preview.value("revision", -1)}});
  ok("set_structural_materials", {{"items", {{{"role", "default"}, {"material", "すぎ"}, {"grade", "無等級"}, {"source", "架空"}}}}});
  int sheets = 0, timbers = 0;
  for (const auto& row : structuralMaterialTable(m.document()).rows) {
    const bool sheet = row.at(1).find("PLYWOOD") != std::string::npos || row.at(0).find("合板") != std::string::npos ||
                       row.at(0).find("下地") != std::string::npos;
    sheet ? ++sheets : ++timbers;
    EXPECT_EQ(row.at(3), sheet ? "未入力" : "すぎ") << row.at(0) << " " << row.at(1);
  }
  EXPECT_GT(sheets, 0);
  EXPECT_GT(timbers, 0);
}
