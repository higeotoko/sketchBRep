// Lane persona3a (docs/lanes/persona3a.md): what was drawn differently after a house was changed (ペルソナ 3、工務店).
#include <algorithm>
#include <cmath>
#include <vector>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <Bnd_Box.hxx>
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

namespace {
using json = nlohmann::json;
using sbr::api::CommandApi;
}  // namespace

// A probe for looking at a saved house by hand: SBR_PROBE_FILE (a .sbr) and SBR_PROBE_CMDS (a file of
// [{"command", "args"}]); prints each result.
TEST(Persona3aProbe, RunCommandsOnAFile) {
  const char* file = std::getenv("SBR_PROBE_FILE");
  const char* cmds = std::getenv("SBR_PROBE_CMDS");
  if (!file || !cmds) GTEST_SKIP() << "SBR_PROBE_FILE and SBR_PROBE_CMDS";
  sbr::doc::Modeler modeler;
  ASSERT_TRUE(modeler.load(file));
  CommandApi api{modeler};
  std::ifstream in(cmds);
  const json list = json::parse(in);
  for (const auto& c : list) std::cout << "== " << c.at("command") << "\n" << api.execute(c.dump()) << "\n";
}

// A probe of a saved house's sheets: SBR_PROBE_FILE and SBR_PROBE_SHEET (words in the sheets' names); prints each such
// sheet's dimension values with where they are (paper mm) and its closed 3-point heads' directions (tip from the back).
TEST(Persona3aProbe, SheetsOfAFile) {
  const char* file = std::getenv("SBR_PROBE_FILE");
  const char* wantFile = std::getenv("SBR_PROBE_SHEET");  // a file of UTF-8 words, one per line (any of them)
  if (!file || !wantFile) GTEST_SKIP() << "SBR_PROBE_FILE and SBR_PROBE_SHEET";
  std::vector<std::string> wants;
  {
    std::ifstream in(wantFile);
    for (std::string line; std::getline(in, line);)
      if (!line.empty()) wants.push_back(line.back() == '\r' ? line.substr(0, line.size() - 1) : line);
  }
  sbr::doc::Modeler modeler;
  ASSERT_TRUE(modeler.load(file));
  const auto set = sbr::doc::drawingSet(modeler.document(), sbr::doc::DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  for (std::size_t i = 0; i < set->sheets.size(); ++i) {
    if (std::none_of(wants.begin(), wants.end(), [&](const std::string& w) { return set->names[i].find(w) != std::string::npos; })) continue;
    std::cout << "== " << set->numbers[i] << " " << set->names[i] << "\n";
    for (const auto& item : set->sheets[i].items) {
      if (item.kind == sbr::draw::Item::Kind::Text && item.pen == sbr::draw::Pen::Dimension && !item.points.empty())
        std::cout << "  dim " << item.text << " @" << std::lround(item.points[0].X()) << "," << std::lround(item.points[0].Y()) << "\n";
      if (item.kind == sbr::draw::Item::Kind::Polyline && item.closed && item.points.size() == 3 && item.pen == sbr::draw::Pen::Visible) {
        const gp_XY back = (item.points[1].XY() + item.points[2].XY()) / 2, d = item.points[0].XY() - back;
        if (d.Modulus() < 0.5 || d.Modulus() > 300.0) continue;
        std::cout << "  head @" << std::lround(item.points[0].X()) << "," << std::lround(item.points[0].Y()) << " dir " << d.X() / d.Modulus()
                  << "," << d.Y() / d.Modulus() << "\n";
      }
      if (item.kind == sbr::draw::Item::Kind::Text && item.text.find("/10") != std::string::npos && !item.points.empty())
        std::cout << "  pitch " << item.text << " @" << std::lround(item.points[0].X()) << "," << std::lround(item.points[0].Y()) << "\n";
    }
  }
}

namespace {
struct Persona3a : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2000);
    return r.value("result", json::object());
  }
  // The wall whose world box is near (x0, y0, z0)-(x1, y1): its id, else empty.
  std::string wallAt(double x0, double y0, double x1, double y1, double z0) {
    for (const auto& o : modeler.document().objects()) {
      const auto k = o.attributes.find("kind");
      if (k == o.attributes.end() || k->second != "wall") continue;
      const Bnd_Box b = modeler.document().worldBounds(o);
      if (b.IsVoid()) continue;
      const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
      if (std::abs(lo.X() - x0) < 80 && std::abs(lo.Y() - y0) < 80 && std::abs(hi.X() - x1) < 80 && std::abs(hi.Y() - y1) < 80 &&
          std::abs(lo.Z() - z0) < 1)
        return o.id;
    }
    return {};
  }
  // A 2-storey box 8 x 6 m with its floors, and a 下屋 (a study) 3 x 3 m added on the east of the first storey later.
  void house(bool studySlab) {
    ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}, {"", "RFL", 6000}}));
    const json rect = {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}};
    ok("create_wall", {{"points", rect}, {"thickness", 120}, {"height", 3000}, {"type", "exterior_siding"}});
    ok("create_wall", {{"points", rect}, {"thickness", 120}, {"height", 3000}, {"base", 3000}, {"type", "exterior_siding"}});
    ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 150}});
    ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 3000}, {"thickness", 200}});
    ok("create_room", {{"at", {4000, 3000}}, {"name", "居間"}});
    ok("create_room", {{"at", {4000, 3000}}, {"base", 3000}, {"name", "寝室"}});
    ok("create_wall", {{"points", {{8000, 0}, {11000, 0}, {11000, 3000}, {8000, 3000}}}, {"thickness", 120}, {"height", 2500},
                       {"type", "exterior_siding"}});
    ok("create_room", {{"at", {9500, 1500}}, {"name", "書斎"}});
    if (studySlab) ok("create_slab", {{"outline", {{8000, 0}, {11000, 0}, {11000, 3000}, {8000, 3000}}}, {"top", 0}, {"thickness", 150}});
  }
};
}  // namespace

// K-02: a room added without its floor (slab) is in the floor area on the first storey as on any storey (it was left out
// on 1F and counted on a storey with no floor at all), and stage 3 and the 求積図's notes say so.
TEST_F(Persona3a, ARoomWithoutItsFloorIsCountedAndSaid) {
  house(false);
  const auto table = sbr::doc::areaTable(modeler.document());
  ASSERT_GE(table.rows.size(), 2u);
  const auto& first = table.rows[0];
  ASSERT_EQ(first.level, "1FL");
  EXPECT_NEAR(first.legalFloor / 1e6, 48.0 + 9.0, 1e-6) << "the study counted";
  ASSERT_EQ(first.roomsWithoutFloor, std::vector<std::string>{"書斎"});
  EXPECT_NEAR(first.roomsWithoutFloorArea / 1e6, 9.0, 1e-6);
  EXPECT_NEAR(table.legalTotal / 1e6, 57.0 + 48.0, 1e-6);
  bool said = false;
  for (const auto& n : table.legalNotes) said |= n.find("書斎") != std::string::npos && n.find("床として数えた") != std::string::npos;
  EXPECT_TRUE(said);
  bool stage3 = false;
  for (const auto& c : sbr::doc::permitPlanChecks(modeler.document()))
    if (c.item == "1FL の平面") {
      stage3 = true;
      EXPECT_EQ(c.state, "要確認");
      EXPECT_NE(c.details.find("床（スラブ）の無い室：書斎"), std::string::npos) << c.details;
      EXPECT_NE(c.details.find("法の床面積 57.00 m²"), std::string::npos) << c.details;
    }
  EXPECT_TRUE(stage3);
}

// K-02: drawn with its floor, nothing is said; a void beside a floor (no room in it) stays out.
TEST_F(Persona3a, ARoomWithItsFloorIsNotSaidAndAVoidStaysOut) {
  house(true);
  auto table = sbr::doc::areaTable(modeler.document());
  EXPECT_TRUE(table.rows[0].roomsWithoutFloor.empty());
  EXPECT_NEAR(table.rows[0].legalFloor / 1e6, 57.0, 1e-6);
  for (const auto& c : sbr::doc::permitPlanChecks(modeler.document()))
    if (c.item == "1FL の平面") EXPECT_EQ(c.state, "入力済み") << c.details;
  // a 吹抜け: a region of its own with no room and no floor on the second storey
  ok("create_wall", {{"points", {{5000, 0}, {5000, 6000}}}, {"thickness", 120}, {"height", 3000}, {"base", 3000}, {"type", "interior_board"}});
  table = sbr::doc::areaTable(modeler.document());
  ASSERT_GE(table.rows.size(), 2u);
  EXPECT_TRUE(table.rows[1].roomsWithoutFloor.empty()) << "the room's region has its floor";
}

// K-04: the wall quantity's inputs kept as they were (a 下屋 added): the floor area against the model's is said on the rows
// (input_differs, model_differs) and the stage 7 row is 要確認 when it would have passed.
TEST_F(Persona3a, WallQuantityInputsOlderThanTheModelAreSaid) {
  house(true);
  const json floors = {{{"id", "1"}, {"name", "1FL"}, {"area_m2", 48.0}, {"weight_kn", 300}},
                       {{"id", "2"}, {"name", "2FL"}, {"area_m2", 48.0}, {"weight_kn", 150}}};
  json inputs = {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
                 {"floors", floors}, {"walls", json::array()}};
  ok("set_wall_calculation", {{"inputs", inputs}});
  json q = ok("check_wall_quantity");
  ASSERT_TRUE(q.contains("model_differs"));
  ASSERT_EQ(q.at("model_differs").size(), 1u) << q.at("model_differs").dump();
  EXPECT_EQ(q.at("model_differs")[0].at("key"), "area_m2");
  EXPECT_DOUBLE_EQ(q.at("model_differs")[0].at("model").get<double>(), 57.0);
  int said = 0;
  for (const auto& r : q.at("rows")) said += r.contains("input_differs") && r.at("floor") == "1";
  EXPECT_EQ(said, 2) << "both directions of the first storey";
  // given again as the model is: nothing said
  inputs["floors"][0]["area_m2"] = 57.0;
  ok("set_wall_calculation", {{"inputs", inputs}});
  q = ok("check_wall_quantity");
  EXPECT_TRUE(q.at("model_differs").empty()) << q.at("model_differs").dump();
}

// K-08: a door between two rooms in a wall that was an outer one (a 下屋 added against it) is an inner door (WD); with the
// marks fixed, an opening added later does not move the marks already given out.
TEST_F(Persona3a, AddedOpeningsDoNotMoveFixedMarks) {
  house(true);
  const std::string east = wallAt(7940, -60, 8060, 6060, 0), south = wallAt(-60, -60, 8060, 60, 0);
  ASSERT_FALSE(east.empty());
  ASSERT_FALSE(south.empty());
  // two windows on the south (one size), a door to the outside on the east's northern part
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {2000, -60, 1400}}, {"width", 1650}, {"height", 1100}, {"sill", 900}});
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {6000, -60, 1400}}, {"width", 1650}, {"height", 1100}, {"sill", 900}});
  ok("set_opening_fittings", {{"host", south}, {"fitting", {{"type", "sliding_double"}}}});
  ok("place_openings", {{"host", east}, {"face_normal", {1, 0, 0}}, {"at", {8060, 4500, 1000}}, {"width", 900}, {"height", 2000}, {"sill", 0}});
  ok("set_opening_fittings", {{"host", east}, {"fitting", {{"type", "swing_single"}}}});
  auto marks = [&] {
    std::map<std::string, std::string> out;  // by where it is
    for (const auto& r : sbr::doc::openingSchedule(modeler.document()).rows)
      out[std::to_string(std::lround(r.center.X() / 100)) + "," + std::to_string(std::lround(r.center.Y() / 100))] = r.mark;
    return out;
  };
  const auto print = [](const std::map<std::string, std::string>& m) {
    std::string t;
    for (const auto& [k, v] : m) t += k + "=" + v + " ";
    return t;
  };
  const auto before = marks();
  ASSERT_TRUE(before.count("81,45") && before.count("20,-1")) << print(before);
  EXPECT_EQ(before.at("81,45"), "AD1");
  EXPECT_EQ(before.at("20,-1"), "AW1");
  EXPECT_EQ(ok("fix_opening_marks").at("changed"), 3);
  // a door into the study, through the old outer wall (rooms on both sides: WD), smaller than the outer door
  ok("place_openings", {{"host", east}, {"face_normal", {1, 0, 0}}, {"at", {8060, 1500, 1000}}, {"width", 780}, {"height", 2000}, {"sill", 0}});
  ok("set_opening_fittings", {{"host", east}, {"openings", {2}}, {"fitting", {{"type", "swing_single"}}}});
  // a window like the south ones, and a smaller door to the outside (it sorted first and moved AD1 before)
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {4000, -60, 1400}}, {"width", 1650}, {"height", 1100}, {"sill", 900}});
  ok("set_opening_fittings", {{"host", south}, {"openings", {3}}, {"fitting", {{"type", "sliding_double"}}}});
  const std::string north = wallAt(-60, 5940, 8060, 6060, 0);
  ASSERT_FALSE(north.empty());
  ok("place_openings", {{"host", north}, {"face_normal", {0, 1, 0}}, {"at", {1000, 6060, 1000}}, {"width", 700}, {"height", 2000}, {"sill", 0}});
  ok("set_opening_fittings", {{"host", north}, {"fitting", {{"type", "swing_single"}}}});
  auto after = marks();
  ASSERT_TRUE(after.count("10,61") && after.count("40,-1") && after.count("81,15")) << print(after);
  EXPECT_EQ(after.at("10,61"), "AD2") << "numbered after the fixed ones";
  EXPECT_EQ(after.at("40,-1"), "AW1") << "the same as a fixed mark's: takes it";
  EXPECT_EQ(after.at("81,45"), "AD1") << "the outer door keeps its mark";
  EXPECT_EQ(after.at("20,-1"), "AW1");
  EXPECT_EQ(after.at("81,15"), "WD1") << "a door between rooms";
  // released: worked out again
  EXPECT_EQ(ok("fix_opening_marks", {{"release", true}}).at("changed"), 3);
}

// K-09: one worked-out mark over windows of different product numbers (one without): stage 11 and the schedule say it.
TEST_F(Persona3a, OneMarkOverDifferentProductsIsSaid) {
  house(true);
  const std::string south = wallAt(-60, -60, 8060, 60, 0);
  ASSERT_FALSE(south.empty());
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {2000, -60, 1400}}, {"width", 1650}, {"height", 1100}, {"sill", 900}});
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {6000, -60, 1400}}, {"width", 1650}, {"height", 1100}, {"sill", 900}});
  ok("set_opening_fittings", {{"host", south}, {"fitting", {{"type", "sliding_double"}}}});
  ok("set_opening_mark", {{"host", south}, {"openings", {1}}, {"product", "TEST-16511"}});
  const json s = ok("opening_schedule");
  ASSERT_EQ(s.at("types").size(), 1u);
  EXPECT_EQ(s.at("types")[0].at("products").size(), 2u) << s.at("types")[0].dump();
  bool said = false;
  for (const auto& c : sbr::doc::permitSetChecks(modeler.document()))
    if (c.item == "建具の品番") said = c.state == "要確認" && c.details.find("品番なし（1 か所）") != std::string::npos;
  EXPECT_TRUE(said);
}

// K-11: a balcony's waterproofing and drainage are asked for (stage 6) until given; given, they are kept when it is changed.
TEST_F(Persona3a, ABalconysWaterproofingAndDrainAreAskedFor) {
  house(true);
  const std::string south2 = wallAt(-60, -60, 8060, 60, 3000);
  ASSERT_FALSE(south2.empty());
  const json b = ok("create_balcony", {{"host", south2}, {"at", {4000, -1000}}, {"width", 3640}, {"depth", 910}, {"top", 3000}});
  const auto stage = [&](const std::string& item) {
    for (const auto& c : sbr::doc::permitRoofChecks(modeler.document()))
      if (c.item == item) return c;
    return sbr::doc::PermitCheck{};
  };
  EXPECT_EQ(stage("バルコニーの防水・排水").state, "未入力");
  const json changed = ok("change_balcony", {{"id", b.at("id")}, {"waterproof", "FRP防水 2層"}, {"drain", "ドレン・オーバーフロー管"}});
  EXPECT_EQ(changed.at("waterproof"), "FRP防水 2層");
  EXPECT_TRUE(stage("バルコニーの防水・排水").item.empty()) << "given: not asked for";
  const json again = ok("change_balcony", {{"id", changed.at("id")}, {"width", 2730}});
  EXPECT_EQ(again.at("drain"), "ドレン・オーバーフロー管") << "kept when changed";
}

// Lane bugfix2 (コードレビュー 13): a fixed mark (fix_opening_marks) that an opening of another product joins later says so too
// (products), as a worked-out mark does (K-09).
TEST_F(Persona3a, AFixedMarkOverDifferentProductsIsSaid) {
  house(true);
  const std::string south = wallAt(-60, -60, 8060, 60, 0);
  ASSERT_FALSE(south.empty());
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {2000, -60, 1400}}, {"width", 1650}, {"height", 1100}, {"sill", 900}});
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {6000, -60, 1400}}, {"width", 1650}, {"height", 1100}, {"sill", 900}});
  ok("set_opening_fittings", {{"host", south}, {"fitting", {{"type", "sliding_double"}}}});
  ok("fix_opening_marks");
  // a third like them, added later with a product number of its own: it takes the fixed mark AW1
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {4000, -60, 1400}}, {"width", 1650}, {"height", 1100}, {"sill", 900}});
  ok("set_opening_fittings", {{"host", south}, {"openings", {3}}, {"fitting", {{"type", "sliding_double"}}}});
  ok("set_opening_mark", {{"host", south}, {"openings", {3}}, {"product", "TEST-16511"}});
  const json s = ok("opening_schedule");
  bool told = false;
  for (const auto& t : s.at("types"))
    if (t.at("mark") == "AW1") told = t.at("products").size() == 2u;
  EXPECT_TRUE(told) << s.dump().substr(0, 1500);
}
