// Lane detailfix1 (docs/lanes/detailfix1.md): the step at a door onto an earth floor, and the former fitting's values that do
// not stay on another kind of fitting. Every figure here is 「計算テストの仮の値」, no product's.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <nlohmann/json.hpp>
#include <string>

#include <Bnd_Box.hxx>
#include <optional>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/StairWork.h"
#include "sbr/doc/WorkHeights.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
bool has(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }

struct DetailFix1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  double fl = 0;
  std::string entrance, hall, outer, inner;
  std::vector<std::string> innerWalls;
  json answer;
  json ok(const std::string& command, const json& args = json::object()) {
    answer = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(answer.value("ok", false)) << command << ": " << answer.dump().substr(0, 900);
    return answer.value("result", json::object());
  }
  // A 玄関 (2 × 2 bays of the south-east corner) and a hall round it, an inner door between them; on a frame and a foundation.
  void house() {
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false},
                                         {"expected_revision", m.history().revision()}});
    for (const auto& l : m.levels())
      if (l.id == f.at("levels").at("first_fl").get<std::string>()) fl = l.elevation;
    ok("create_slab", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"top", fl}, {"thickness", 24}});
    outer = ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"},
                               {"height", 2900}, {"base", fl - 200}}).at("ids")[0];
    innerWalls = ok("create_wall", {{"points", json::array({{4 * M, 0}, {4 * M, 2 * M}, {6 * M, 2 * M}})}, {"type", "interior_board"},
                               {"height", 2700}, {"base", fl}}).at("ids").get<std::vector<std::string>>();
    inner = innerWalls.front();
    ok("place_openings", {{"host", inner}, {"face_normal", {-1, 0, 0}}, {"at", {4 * M, M, fl + 1000}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
    ok("set_opening_fittings", {{"host", inner}, {"fitting", {{"type", "swing_single"}}}});
    entrance = ok("create_room", {{"at", {5 * M, M}}, {"base", fl}, {"name", "玄関"}}).at("id");
    hall = ok("create_room", {{"at", {2 * M, 3 * M}}, {"base", fl}, {"name", "ホール"}}).at("id");
    ok("generate_foundation", {{"inputs", {{"frame", f.at("frame")}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  // A window of 1650 × 1100 at 900 in a wall alone, with everything a person may give for it.
  std::string window(double sill = 900, const std::string& type = "sliding_double") {
    const std::string wall = ok("create_wall", {{"points", {{0, 0}, {6000, 0}}}, {"type", "exterior_siding"}, {"height", 2800}}).at("ids")[0];
    const std::string host = ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"at", {3000, 0, sill + 550}}, {"width", 1650}, {"height", 1100}, {"sill", sill}})["host"];
    ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", type}, {"cover", "amado"}}}});
    ok("set_opening_mark", {{"host", host}, {"openings", {1}}, {"mark", "AW9"}, {"product", "仮-123"}});
    ok("set_opening_daylight", {{"host", host}, {"factor", 2.0}, {"basis", "仮の根拠"}, {"glass_m2", 1.4}, {"ventilation_m2", 0.8}});
    ok("set_opening_veranda", {{"host", host}, {"veranda", true}});
    ok("set_opening_performance", {{"host", host}, {"u_value", 2.3}, {"glass", "仮の複層ガラス"}, {"source", "仮の資料"}});
    ok("set_opening_fire_equipment", {{"host", host}, {"spec", "仮の防火設備"}, {"certification", "仮-EB"}, {"source", "仮の資料"}});
    JoineryChange joinery;
    joinery.material = "仮の材", joinery.hardware = "仮の金物", joinery.note = "仮の備考";
    EXPECT_TRUE(m.setJoinerySpec({{host, 1}}, joinery));
    return host;
  }
  OpeningRow row() { return openingSchedule(m.document()).rows.at(0); }
};
}  // namespace

// The whole room an earth floor, its 床の高さ not given on the room: the step at the door is the earth floor's.
TEST_F(DetailFix1, TheStepAtADoorOntoTheEarthFloor) {
  house();
  ok("set_room_finish", {{"id", entrance}, {"floor", "タイル（架空）"}});
  ok("set_room_finish", {{"id", hall}, {"floor", "フローリング"}});
  EXPECT_EQ(floorChangeTable(m.document()).rows.at(0)[4], "なし");
  ok("make_earth_floor", {{"room", entrance}, {"floor_offset", -180}});
  auto t = floorChangeTable(m.document());
  ASSERT_EQ(t.rows.size(), 1u);
  EXPECT_TRUE(t.rows[0][4] == "玄関が -180" || t.rows[0][4] == "ホールが +180") << t.rows[0][4];
  // The same finish on both sides: the step alone brings the row.
  ok("set_room_finish", {{"id", entrance}, {"floor", "フローリング"}});
  EXPECT_EQ(floorChangeTable(m.document()).rows.size(), 1u);
}

// A part of the room an earth floor: the door onto that part has the step, a door onto the raised part has none.
TEST_F(DetailFix1, OnlyTheDoorOntoTheEarthPartHasTheStep) {
  house();
  const std::string north = innerWalls.back();
  ok("place_openings", {{"host", north}, {"face_normal", {0, 1, 0}}, {"at", {5 * M, 2 * M, fl + 1000}}, {"width", 700}, {"height", 2000}, {"sill", 0}});
  ok("set_opening_fittings", {{"host", north}, {"fitting", {{"type", "swing_single"}}}});
  ok("set_room_finish", {{"id", entrance}, {"floor", "フローリング"}});
  ok("set_room_finish", {{"id", hall}, {"floor", "フローリング"}});
  EXPECT_TRUE(floorChangeTable(m.document()).rows.empty());
  ok("make_earth_floor", {{"room", entrance}, {"floor_offset", -180}, {"finish", "モルタル（架空）"},
                          {"outline", json::array({{4 * M, 0}, {6 * M, 0}, {6 * M, 1.5 * M}, {4 * M, 1.5 * M}})}});
  const auto t = floorChangeTable(m.document());
  ASSERT_EQ(t.rows.size(), 2u) << "the door at the raised part changes nothing";
  // base499: the earth floor's edge inside the room, where no door is.
  EXPECT_TRUE(has(t.rows[1][1], "玄関（土間）／玄関") && has(t.rows[1][2], "上がり框") && has(t.rows[1][4], "+180")) << t.rows[1][1] << t.rows[1][2] << t.rows[1][4];
  EXPECT_TRUE(has(t.rows[0][1], "玄関（土間）")) << t.rows[0][1];
  EXPECT_TRUE(has(t.rows[0][3], "モルタル（架空）")) << t.rows[0][3];
  EXPECT_TRUE(has(t.rows[0][4], "180")) << t.rows[0][4];
}

// base499: a wall moved by a millimetre leaves no opening without its room (the outline's corners join walls that near, and its side
// was then a little off the wall's direction).
TEST_F(DetailFix1, AWallMovedAMillimetreLosesNoOpening) {
  house();
  ASSERT_TRUE(roomOpeningInputs(m.document()).unmatched.empty());
  std::vector<std::string> walls;
  for (const Object& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "wall") walls.push_back(o.id);
  for (const std::string& wall : walls)
    for (const json& by : {json{1, 0, 0}, json{0, 1, 0}, json{-0.6, 0, 0}, json{0, -0.9, 0}}) {
      const json moved = json::parse(api.execute(json{{"command", "move"}, {"args", {{"ids", {wall}}, {"vector", by}}}}.dump()));
      if (!moved.value("ok", false)) continue;
      EXPECT_TRUE(roomOpeningInputs(m.document()).unmatched.empty()) << by.dump();
      ok("undo");
    }
}

// base499: a floor slab that is the frame's 床下地合板 itself is told as that; one thicker than the boards is still not given.
TEST_F(DetailFix1, AFloorThatIsTheFramesBoardsIsToldAsThem) {
  house();
  std::optional<Bnd_Box> board;
  std::string slab;
  for (const Object& o : m.document().objects()) {
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end()) continue;
    if (k->second == "floor_sheathing" && !board) board = m.document().worldBounds(o);
    if (k->second == "slab") slab = o.id;
  }
  ASSERT_TRUE(board && !slab.empty());
  const double top = board->CornerMax().Z(), thick = top - board->CornerMin().Z();
  const auto words = [&](double thickness) {
    ok("delete", {{"ids", {slab}}});
    slab = ok("create_slab", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"top", top}, {"thickness", thickness}}).at("id");
    std::string all;
    for (const auto& r : buildUpTable(m.document()).rows)
      if (r[1] == "床の構造") all += r[2];
    return all;
  };
  EXPECT_TRUE(has(words(thick), "床下地合板（架構）")) << words(thick);
  EXPECT_FALSE(has(words(thick), "構成 未入力"));
  EXPECT_TRUE(has(words(thick + 15), "構成 未入力")) << words(thick + 15);
}

// A shutter on the entrance's earth floor is not told as the 玄関の戸; the door beside it is.
TEST_F(DetailFix1, AShutterIsNotTheEntrancesDoor) {
  house();
  ok("make_earth_floor", {{"room", entrance}, {"floor_offset", -180}});
  ok("place_openings", {{"face_normal", {1, 0, 0}}, {"at", {6 * M, M, fl + 900}}, {"width", 1300}, {"height", 2200}, {"sill", 20}});
  std::string host;
  for (const auto& r : openingSchedule(m.document()).rows)
    if (!r.inner) host = r.host;
  ASSERT_FALSE(host.empty());
  const auto door = [&]() -> std::string {
    for (const auto& d : partialDetails(m.document()))
      for (const auto& r : d.table.rows)
        if (r[0] == "玄関の戸") return r[1];
    return "(none)";
  };
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "swing_double"}}}});
  EXPECT_TRUE(has(door(), "両開き")) << door();
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "shutter"}}}});
  EXPECT_TRUE(has(door(), "未入力（土間に面した")) << door();
}

// A window made a shutter: what was the window's goes, told by name; the place's stays; one undo step brings all back.
TEST_F(DetailFix1, AShutterKeepsNothingOfTheWindow) {
  const std::string host = window();
  const auto before = m.document().find(host)->attributes;
  OpeningRow r = row();
  ASSERT_EQ(r.product, "仮-123");
  ASSERT_GT(r.glassM2, 0);
  ASSERT_FALSE(r.fireSpec.empty());
  const auto steps = m.history().undoCount();
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "shutter"}}}});
  const std::string said = answer.dump();
  for (const char* w : {"ガラスの面積", "換気に有効な面積", "熱貫流率", "防火設備の記録", "品番", "材質", "金物", "雨戸"}) EXPECT_TRUE(has(said, w)) << w << said;
  r = row();
  EXPECT_LT(r.glassM2, 0);
  EXPECT_LT(r.ventilationM2, 0);
  EXPECT_LT(r.uValue, 0);
  EXPECT_FALSE(r.performanceStale);
  EXPECT_TRUE(r.glass.empty() && r.fireSpec.empty() && r.fireCertification.empty() && r.product.empty() && r.material.empty() && r.hardware.empty());
  EXPECT_FALSE(r.noDaylight.empty());
  EXPECT_EQ(r.mark, "AW9");
  EXPECT_EQ(r.daylightFactor, 2.0);
  EXPECT_TRUE(r.veranda);
  EXPECT_EQ(r.joineryNote, "仮の備考");
  EXPECT_EQ(r.width, 1650);
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(m.document().find(host)->attributes, before);
}

// The same for a window made a door that swings; the same kind given again, another hand, takes nothing away.
TEST_F(DetailFix1, ADoorKeepsNothingOfTheWindow) {
  const std::string host = window(0, "window");
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "window"}}}});
  EXPECT_FALSE(has(answer.dump(), "外しました")) << answer.dump();
  EXPECT_EQ(row().product, "仮-123");
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "swing_single"}}}});
  EXPECT_TRUE(has(answer.dump(), "外しました"));
  OpeningRow r = row();
  EXPECT_TRUE(r.product.empty() && r.fireSpec.empty() && r.glassM2 < 0 && r.uValue < 0);
  EXPECT_EQ(r.cover, "amado") << "a 雨戸 can stand on it";
  EXPECT_TRUE(r.wholeDoorCounted()) << "asks for its glass again";
  ok("set_opening_fire_equipment", {{"host", host}, {"spec", "仮の防火戸"}, {"source", "仮の資料"}});
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "swing_single"}, {"hinge", "right"}, {"swing", "out"}}}});
  EXPECT_EQ(row().fireSpec, "仮の防火戸");
}

// By the mark, and by a registered type made another kind: the same, in one step.
TEST_F(DetailFix1, ByTheMarkAndByTheTypeToo) {
  const std::string host = window();
  ok("change_opening_type", {{"mark", "AW9"}, {"fitting", {{"type", "shutter"}}}, {"product", "仮-シャッター"}});
  EXPECT_TRUE(row().fireSpec.empty());
  EXPECT_EQ(row().product, "仮-シャッター") << "the one given with it";
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(row().fireSpec, "仮の防火設備");
  ASSERT_TRUE(m.defineFittingType("仮の型", R"({"type":"sliding_double"})", host, 1));
  EXPECT_EQ(row().product, "仮-123");
  ASSERT_TRUE(m.defineFittingType("仮の型", R"({"type":"swing_double"})", {}, 1));
  EXPECT_TRUE(row().product.empty() && row().fireSpec.empty() && row().glassM2 < 0);
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(row().product, "仮-123");
}

// One figure for a riser on every sheet: 2,900 / 16 = 181.25.
TEST(DetailFix1Words, ARiserIsWrittenOneWay) {
  char text[16];
  std::snprintf(text, sizeof text, "%.1f", 181.25);
  EXPECT_EQ(stairTenth(181.25), text);
  EXPECT_EQ(stairTenth(200.0), "200");
}
