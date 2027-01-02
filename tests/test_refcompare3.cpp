// Lane refcompare3 (docs/lanes/refcompare3.md): the construction set's walls on the grid (展開図), a wall that ends in a room, the
// vents on the walls, the earth floor at the walls' foot; the foundation under the ground and the 地業 on the upright drawings.
// A small house, none an example.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "../src/core/src/GroundWork.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/InteriorDetailSheets.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SpecInputs.h"

using namespace sbr;
using nlohmann::json;
using draw::Item;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct RefCompare3 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  std::string room, frame;
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  // One room 5460 x 3640 on a grid of 1820, a wall ending in it when asked.
  void oneRoom(bool stub) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {1820, 1820, 1820}}, {"y_spacings", {1820, 1820}}});
    ok("create_wall", {{"points", {{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}, {0, 0}}}, {"thickness", 120}, {"height", 2700}});
    if (stub) ok("create_wall", {{"points", {{3640, 3640}, {3640, 2730}}}, {"thickness", 120}, {"height", 2700}});
    room = ok("create_room", {{"at", {1800, 1500}}, {"name", "台所"}})["id"];
    ok("set_room_finish", {{"id", room}, {"ceiling_height", 2400}});
  }
  static int words(const draw::View& v, const std::string& text) {
    return static_cast<int>(std::count_if(v.items.begin(), v.items.end(), [&](const Item& i) { return i.kind == Item::Kind::Text && i.text == text; }));
  }
  static int dimensions(const draw::View& v, const std::string& text) {
    return static_cast<int>(std::count_if(v.dimensions.begin(), v.dimensions.end(), [&](const auto& d) { return d.text == text; }));
  }
  static bool noted(const draw::View& v, const std::string& text) {
    return std::any_of(v.calculationNotes.begin(), v.calculationNotes.end(), [&](const std::string& n) { return has(n, text); });
  }
  static bool says(const draw::Sheet& sheet, const std::string& text) {
    return std::any_of(sheet.items.begin(), sheet.items.end(), [&](const Item& i) { return i.kind == Item::Kind::Text && has(i.text, text); });
  }
  void framed() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
    ok("create_roof", {{"outline", {{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}}}, {"kind", "gable"}, {"height", 2700}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
    room = ok("create_room", {{"at", {1800, 1500}}, {"name", "居間"}})["id"];
    json args = {{"from_walls", true}};
    args["expected_revision"] = ok("generate_frame", args).value("revision", -1);
    args["preview"] = false;
    const json made = ok("generate_frame", args);
    frame = made.value("frame", std::string());
    ok("generate_foundation", {{"inputs", {{"frame", frame}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  doc::DrawingSet set(const std::string& purpose) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    const auto made = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return made ? *made : doc::DrawingSet{};
  }
};
}  // namespace

TEST_F(RefCompare3, EveryWallIsFoundOnTheGrid) {
  oneRoom(false);
  const auto sheets = doc::interiorDetailSheets(m.document());
  ASSERT_EQ(sheets.size(), 1u);
  const draw::View& v = sheets[0].view;
  for (const char* name : {"X1", "X2", "X3", "X4", "Y1", "Y2", "Y3"}) EXPECT_EQ(words(v, name), 2) << name;  // on the two walls it meets
  EXPECT_EQ(dimensions(v, "1,820"), 2 * 3 + 2 * 2);
  EXPECT_EQ(dimensions(v, "5,340"), 2);  // the room's width between its walls' faces stays
  EXPECT_EQ(std::count_if(v.items.begin(), v.items.end(), [](const Item& i) { return i.pen == draw::Pen::Grid; }), 2 * 4 + 2 * 3);
}

TEST_F(RefCompare3, AWallEndingInTheRoomLeavesItsWidthBetweenTheFaces) {
  oneRoom(true);
  const auto info = m.roomAt(gp_Pnt(1800, 1500, 0));
  ASSERT_TRUE(info.closed);
  EXPECT_FALSE(info.innerKnown);  // its area stays not given
  EXPECT_TRUE(info.inner.empty());
  EXPECT_EQ(info.faces.size(), 4u);
  const auto sheets = doc::interiorDetailSheets(m.document());
  ASSERT_FALSE(sheets.empty());
  EXPECT_GE(dimensions(sheets[0].view, "5,340"), 1);
  EXPECT_EQ(dimensions(sheets[0].view, "5,460"), 0);
}

TEST_F(RefCompare3, TheVentIsOnTheWallItsAirComesThrough) {
  oneRoom(false);
  ok("place_device", {{"kind", "supply_vent"}, {"position", {2000, 100, 2100}}, {"airflow", {0, 1, 0}}, {"note", "100φ"}});  // in by the south wall
  const auto sheets = doc::interiorDetailSheets(m.document());
  ASSERT_EQ(sheets.size(), 1u);
  EXPECT_EQ(words(sheets[0].view, "給気口 H2,100"), 1);
  EXPECT_TRUE(noted(sheets[0].view, "が壁を通る所"));
  EXPECT_EQ(dimensions(sheets[0].view, "1,940"), 1);  // from the inner face: 2000 - 60
}

TEST_F(RefCompare3, TheEarthFloorIsAtTheWallsFoot) {
  oneRoom(false);
  ok("make_earth_floor", {{"room", room}, {"outline", {{0, 0}, {1820, 0}, {1820, 1820}, {0, 1820}}}, {"floor_offset", -180}});
  const auto sheets = doc::interiorDetailSheets(m.document());
  ASSERT_EQ(sheets.size(), 1u);
  EXPECT_EQ(words(sheets[0].view, "土間 FL-180"), 2);  // the south and the west walls
}

TEST(RefCompare3Words, TheThicknessIsReadOnlyWhenTheWordsGiveIt) {
  EXPECT_EQ(doc::thicknessIn("砕石 厚 120"), 120.0);
  EXPECT_EQ(doc::thicknessIn("厚さ=45 転圧"), 45.0);
  EXPECT_EQ(doc::thicknessIn("コンクリート t45"), 45.0);
  EXPECT_EQ(doc::thicknessIn("砕石 120mm 敷き"), 120.0);
  EXPECT_FALSE(doc::thicknessIn("砕石を敷いて転圧"));
  EXPECT_FALSE(doc::thicknessIn("なし"));
  EXPECT_FALSE(doc::thicknessIn("JIS A5001"));
}

TEST_F(RefCompare3, TheFoundationUnderTheGroundIsOnTheConstructionSheetsOnly) {
  framed();
  const auto depth = doc::foundationDepth(m.document());
  ASSERT_TRUE(depth);
  ASSERT_TRUE(depth->ground);
  const std::string deep = "根入れ深さ " + std::to_string(std::llround(*depth->ground - depth->bottom));
  const doc::DrawingSet before = set("submit");
  const auto look = [&](const doc::DrawingSet& s, const std::string& kind, const std::string& text) {
    int sheets = 0, saying = 0;
    for (std::size_t k = 0; k < s.names.size(); ++k)
      if (has(s.names[k], kind)) ++sheets, saying += says(s.sheets[k], text);
    return std::make_pair(sheets, saying);
  };
  const doc::DrawingSet open = set("construction");
  for (const char* kind : {"通り軸組図", "矩計図"}) {
    const auto [sheets, saying] = look(open, kind, deep);
    EXPECT_GT(sheets, 0) << kind;
    EXPECT_EQ(sheets, saying) << kind;
  }
  EXPECT_GT(look(open, "通り軸組図", "基礎の下端").second, 0);
  EXPECT_GT(look(open, "の断面）", "捨てコンクリート（標準）").second, 0);  // lane basestd1
  EXPECT_GT(look(open, "特記仕様書", "地業（砕石など）").second, 0);
  // Given: the layers with a thickness are drawn and named, in one undo step.
  const int steps = m.history().undoCount();
  ok("set_spec_inputs", {{"items", {{"ground_base", "砕石 厚 120"}, {"ground_blinding", "厚 45"}, {"ground_damp", "なし"}}}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  const doc::DrawingSet given = set("construction");
  EXPECT_GT(look(given, "の断面）", "捨てコンクリート 厚 45").second, 0);
  EXPECT_GT(look(given, "の断面）", "地業 砕石 厚 120").second, 0);
  EXPECT_EQ(look(given, "の断面）", "捨てコンクリート（標準）").second, 0);
  // Nothing of it on the sheets for the application.
  const doc::DrawingSet after = set("submit");
  int sections = 0;
  ASSERT_EQ(before.names, after.names);
  for (std::size_t k = 0; k < after.names.size(); ++k) {
    if (has(after.names[k], "の断面）") && says(after.sheets[k], "砕石 厚 120")) {
      // Lane plainframe1 (6): the layers given are on the application's section too; what is not given is not.
      EXPECT_FALSE(says(before.sheets[k], "砕石")) << after.names[k];
      EXPECT_FALSE(says(after.sheets[k], "（標準）")) << after.names[k];
      EXPECT_FALSE(says(after.sheets[k], "防湿シート")) << after.names[k];
      ++sections;
      continue;
    }
    EXPECT_EQ(before.sheets[k].items.size(), after.sheets[k].items.size()) << after.names[k];
    EXPECT_FALSE(says(after.sheets[k], "基礎の下端")) << after.names[k];
    // (lane plainelev1: the 矩計図 has what is laid under the foundation, the owner's word)
    if (!has(after.names[k], "矩計図")) EXPECT_FALSE(says(after.sheets[k], "地業")) << after.names[k];
  }
  EXPECT_GE(sections, 1);
}
