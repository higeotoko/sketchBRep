// Lane houses5 (docs/lanes/houses5.md): what an AI new to the app ran into while it made a house (docs/lanes/houses4.md §5), each on a
// small model. Every figure here is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitIntake.h"
#include "sbr/doc/PlanPlaces.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Houses5 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  std::string refused(const std::string& command, json args) {
    const json r = run(command, args);
    EXPECT_FALSE(r.value("ok", true)) << command << ": " << r.dump().substr(0, 400);
    return r.value("error", std::string());
  }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
  void levels(const std::vector<std::pair<std::string, double>>& list) {
    json out = json::array();
    for (const auto& [name, z] : list) out.push_back({{"name", name}, {"elevation", z}});
    ok("set_levels", {{"levels", out}});
  }
  void box(double base, double height, double x = 8000, double y = 6000, double x0 = 0) {
    ok("create_wall", {{"points", {{x0, 0}, {x, 0}, {x, y}, {x0, y}, {x0, 0}}}, {"type", "exterior_siding"}, {"base", base}, {"height", height}});
  }
  std::optional<PermitCheck> row(int stage, const std::string& item) const {
    for (const PermitCheck& c : permitChecks(m.document(), stage))
      if (c.item == item) return c;
    return std::nullopt;
  }
  json frame(json args) {
    args["preview"] = false;
    args["expected_revision"] = m.history().revision();
    return ok("generate_frame", args);
  }
  double level(const json& made, const std::string& key) const {
    for (const auto& l : m.document().settings().levels)
      if (l.id == made.at("levels").at(key)) return l.elevation;
    ADD_FAILURE() << key;
    return 0;
  }
  static std::string warning(const json& result, const std::string& part) {
    for (const auto& w : result.value("warnings", json::array()))
      if (w.is_string() && has(w.get<std::string>(), part)) return w;
    return {};
  }
};
// 8 x 8 bays, two storeys, the line Y5 (y = 3,640) over a sill: the long beams get columns there on both storeys (lane struct3).
json longBeams(const json& more = json::object()) {
  json inputs = {{"x_bays", 8}, {"y_bays", 8}, {"roof", "gable"}, {"ridge_axis", "x"}, {"floor_beams", "grid"},
                 {"interior_sills", json::array({json{{"from", {0, 4}}, {"to", {8, 4}}}})}};
  inputs.update(more);
  return inputs;
}
}  // namespace

// 1. The columns put under the long beams by the app stand in the middle of the bedroom upstairs (a wall runs there on the first
// storey only): said with the room's name when the frame is made, short answer too, and by a row of stage 3 that has the columns.
TEST_F(Houses5, TheColumnsPutInARoomAreSaidWithItsName) {
  const json made = frame({{"inputs", longBeams()}});
  EXPECT_TRUE(warning(made, "壁の無い所").empty());  // no walls, no rooms: nothing to say
  const double first = level(made, "first_fl"), second = level(made, "second_fl");
  box(first, 2700, 7280, 7280);
  ok("create_wall", {{"points", {{0, 3640}, {7280, 3640}}}, {"type", "interior_board"}, {"base", first}, {"height", 2700}});
  box(second, 2600, 7280, 7280);
  ok("create_room", {{"at", {2000, 1500}}, {"base", first}, {"name", "居間"}});
  ok("create_room", {{"at", {2000, 5500}}, {"base", first}, {"name", "台所"}});
  ok("create_room", {{"at", {2000, 1500}}, {"base", second}, {"name", "主寝室"}});

  const auto standing = columnsInRooms(m.document());
  ASSERT_EQ(standing.size(), 7u);  // the second storey's; the first storey's are in the wall
  for (const RoomColumn& c : standing) {
    EXPECT_EQ(c.roomName, "主寝室");
    EXPECT_NEAR(c.y, 3640, 1);
    EXPECT_TRUE(c.joint);
  }
  const auto told = row(3, kRoomColumnsItem);
  ASSERT_TRUE(told);
  EXPECT_TRUE(told->attention);
  EXPECT_EQ(told->targets.size(), 7u);
  EXPECT_TRUE(has(told->details, "主寝室 の中（X 910・Y 3,640）")) << told->details;
  EXPECT_FALSE(has(told->details, "居間"));

  const json again = ok("generate_frame", {{"replace", made.at("frame")}, {"inputs", longBeams()}, {"preview", true}, {"brief", true}});
  EXPECT_TRUE(has(warning(again, "壁の無い所"), "主寝室")) << again.dump().substr(0, 900);
  // Asked for there, they are the person's own; and with the joints left as they are, there is none.
  json asked = json::array();
  for (int i = 1; i <= 7; ++i) asked.push_back({{"at", {i, 4}}, {"storey", 2}});
  const json kept = ok("generate_frame", {{"replace", made.at("frame")}, {"inputs", longBeams({{"columns", asked}})}, {"preview", true}});
  EXPECT_TRUE(warning(kept, "壁の無い所").empty()) << warning(kept, "壁の無い所");
  const json none = ok("generate_frame", {{"replace", made.at("frame")}, {"inputs", longBeams({{"beam_supports", "none"}})}, {"preview", true}});
  EXPECT_TRUE(warning(none, "壁の無い所").empty());
}

// 7. A first-storey column asked for where no sill runs: said when it is made, with the ways out; none over a sill.
TEST_F(Houses5, AColumnWithNoSillUnderItIsSaid) {
  const json off = ok("generate_frame", {{"inputs", longBeams({{"columns", json::parse("[[3, 2]]")}, {"beam_supports", "none"}})}, {"preview", true}});
  EXPECT_FALSE(warning(off, "下に土台がありません").empty()) << off.at("warnings").dump();
  const json on = ok("generate_frame", {{"inputs", longBeams({{"columns", json::parse("[[3, 4]]")}, {"beam_supports", "none"}})}, {"preview", true}});
  EXPECT_TRUE(warning(on, "下に土台がありません").empty()) << on.at("warnings").dump();
}

// 3. A device's answer says its room; one far off the house, or in no room, is said, and a far one is a row of stage 3.
TEST_F(Houses5, ADevicesPlaceIsSaid) {
  levels({{"GL", 0}, {"1FL", 500}, {"2FL", 3400}});
  box(500, 2800);
  ok("create_room", {{"at", {3000, 3000}}, {"base", 500}, {"name", "居間"}});
  EXPECT_EQ(ok("place_device", {{"kind", "smoke_detector"}, {"position", {3000, 2000, 2850}}}).at("room").at("name"), "居間");
  // On the centre line of each wall: in the room its air comes to.
  const std::vector<std::pair<json, json>> walls{{{4000, 0, 2600}, {0, 1}}, {{8000, 3000, 2600}, {-1, 0}}, {{4000, 6000, 2600}, {0, -1}}, {{0, 3000, 2600}, {1, 0}}};
  for (const auto& [at, way] : walls) {
    const json r = ok("place_device", {{"kind", "supply_vent"}, {"position", at}, {"airflow", way}});
    ASSERT_TRUE(r.at("room").is_object()) << at.dump();
    EXPECT_EQ(r.at("room").at("name"), "居間");
    EXPECT_FALSE(r.contains("note"));
  }
  const json devices = ok("list_devices");  // kept: a temporary's .at() is gone in the loop
  for (const json& d : devices.at("devices")) EXPECT_TRUE(d.at("room").is_object()) << d.dump();
  EXPECT_FALSE(row(3, kStrayDevicesItem));

  const json far = ok("place_device", {{"devices", {{{"kind", "exhaust_fan"}, {"position", {2000, 100, 2600}}, {"airflow", {0, -1}}},
                                                    {{"kind", "supply_vent"}, {"position", {809100, 3000, 2600}}, {"airflow", {-1, 0}}}}}});
  EXPECT_EQ(far.at("rooms"), json::parse(R"(["居間", null])"));
  ASSERT_EQ(far.at("notes").size(), 1u);
  EXPECT_TRUE(has(far.at("notes")[0], "devices 2：建物から")) << far.dump();
  const auto told = row(3, kStrayDevicesItem);
  ASSERT_TRUE(told);
  ASSERT_EQ(told->targets.size(), 1u);
  EXPECT_EQ(told->targets[0], far.at("ids")[1].get<std::string>());
  EXPECT_TRUE(has(told->details, "給気口")) << told->details;
  ok("change_device", {{"id", far.at("ids")[1]}, {"position", {8000, 3000, 2600}}});
  EXPECT_FALSE(row(3, kStrayDevicesItem));
  // A meter by the road is where meters are.
  ok("place_device", {{"kind", "water_meter"}, {"position", {4000, -5000, 0}}});
  EXPECT_FALSE(row(3, kStrayDevicesItem));
}

// 2. Forty letters are forty letters in Japanese too, and every build-up the app lists can be taken.
TEST_F(Houses5, ANameIsMeasuredInLetters) {
  EXPECT_EQ(letterCount("屋根A"), 3u);
  std::string forty;
  for (int i = 0; i < 40; ++i) forty += "壁";
  const auto define = [&](const std::string& name) { return json{{"name", name}, {"part", "roof"}, {"layers", {{{"name", name}, {"thickness", 20}}}}}; };
  ok("define_type", define(forty));
  EXPECT_TRUE(has(refused("define_type", define(forty + "壁")), "40 文字")) << "41";
  levels({{"GL", 0}, {"1FL", 500}});
  const std::string roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}})}, {"kind", "gable"}, {"height", 3300}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 400}}).at("id");
  const json types = ok("roof_types");
  for (const json& t : types.at("types")) ok("set_roof_type", {{"ids", json::array({roof})}, {"type", t.at("id")}});
}

// 4. A detector high on the first storey's ceiling, within the depth the second storey's plan looks down, is on its own plan only.
TEST_F(Houses5, ADetectorIsOnItsOwnStoreysPlanOnly) {
  levels({{"GL", 0}, {"1FL", 600}, {"2FL", 3570}});
  box(600, 2900);
  box(3570, 2600);
  const std::string below = ok("create_room", {{"at", {3000, 3000}}, {"base", 600}, {"name", "居間"}}).at("id");
  const std::string above = ok("create_room", {{"at", {3000, 3000}}, {"base", 3570}, {"name", "主寝室"}}).at("id");
  for (const std::string& id : {below, above}) ok("set_room_finish", {{"id", id}, {"ceiling_height", 2600}});
  const auto marks = [&](double cut) {
    draw::ViewSpec spec = draw::planView(cut);
    spec.depth = 1500;
    spec.paperScale = 100;
    const auto view = draw::makeView(m.document(), spec);
    EXPECT_TRUE(view) << view.error();
    return view ? std::count_if(view->items.begin(), view->items.end(), [](const draw::Item& i) { return i.kind == draw::Item::Kind::Text && i.text == "煙"; }) : -1;
  };
  ok("place_device", {{"kind", "smoke_detector"}, {"position", {5000, 4000, 3170}}});
  EXPECT_EQ(marks(600 + 1000), 1);
  EXPECT_EQ(marks(3570 + 1000), 0);
  ok("place_device", {{"kind", "smoke_detector"}, {"position", {2000, 2000, 6100}}});
  EXPECT_EQ(marks(3570 + 1000), 1);
}

// 5. What stage 1 leaves is among the stages left at 11 and 12.
TEST_F(Houses5, TheSitesStageIsCountedAtTheEnd) {
  levels({{"GL", 0}, {"1FL", 500}});
  box(500, 2800);
  const std::string lot = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {11000, -3000, 0}, {11000, 9000, 0}, {-3000, 9000, 0}}}}).at("id");
  ok("set_site_boundary", {{"outline", lot}, {"source", "計算テストの仮の値"}});
  const auto map = row(1, "付近見取図");
  ASSERT_TRUE(map);
  EXPECT_EQ(map->state, "未入力");
  const auto sum = row(11, "1 敷地");
  ASSERT_TRUE(sum);
  EXPECT_TRUE(sum->attention);
  const auto hold = row(12, "申請用出力");
  ASSERT_TRUE(hold);
  EXPECT_TRUE(has(hold->details, "1 敷地：残り")) << hold->details;
}

// 9. The refusals name the command, and how it is written where there is no 北側斜線.
TEST_F(Houses5, TheHeightRefusalsSayTheWayOut) {
  const std::string lot = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {11000, -3000, 0}, {11000, 9000, 0}, {-3000, 9000, 0}}}}).at("id");
  ok("set_site_boundary", {{"outline", lot}, {"source", "計算テストの仮の値"}});
  EXPECT_TRUE(has(refused("road_height_table_values", {{"floor_area_limit_percent", 200}}), "set_site_height_conditions"));
  EXPECT_TRUE(has(refused("set_height_study", {{"ground_z", 0}, {"north_rise_m", 0}}), "書きません"));
}

// 15 of docs/lanes/codereview4.md: a room whose floor is at no storey's height (raised 300 over it) is no storey: the application writes
// the floor area the 計画概要 writes, not an empty one. A 中2階 is not known in either.
TEST_F(Houses5, ARoomAtNoStoreysLevelLeavesTheFloorAreaKnown) {
  levels({{"GL", 0}, {"1FL", 500}, {"2FL", 3400}});
  box(500, 2800);
  ok("create_room", {{"at", {3000, 3000}}, {"base", 500}, {"name", "居間"}});
  ASSERT_TRUE(applicationFloorAreaKnown(areaTable(m.document())));
  const std::string raised = ok("create_room", {{"at", {3000, 3000}}, {"base", 800}, {"name", "小上がり"}}).at("id");
  const AreaTable areas = areaTable(m.document());
  ASSERT_TRUE(std::any_of(areas.rows.begin(), areas.rows.end(), [](const AreaRow& r) { return !r.enclosedKnown && !r.legalKnown; }))
      << "the model has no row off the storeys";
  EXPECT_TRUE(legalFloorKnown(areas));
  EXPECT_TRUE(applicationFloorAreaKnown(areas));
  ok("delete", {{"ids", json::array({raised})}});
  ok("create_room", {{"at", {3000, 3000}}, {"base", 2000}, {"name", "中2階"}});
  EXPECT_FALSE(legalFloorKnown(areaTable(m.document())));
  EXPECT_FALSE(applicationFloorAreaKnown(areaTable(m.document())));
}
