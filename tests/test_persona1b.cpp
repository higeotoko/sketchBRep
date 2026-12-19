// Lane persona1b (docs/lanes/persona1b.md): the core side of the persona check's fixes (若手・平屋).
// F-15: a grid narrower than the opening is said once, quietly (no warning text). F-16: the grid lines crossing a wall
// are known for the opening tool; a 引違い window counts as one side for the reference ventilation area. F-17: the
// daylight factors the model gives show the reference daylight area. F-04: the help's timber guide has no makers' words.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/ConstructionGuide.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/OpeningFrame.h"
#include "sbr/doc/Schedules.h"
#include "sbr/Units.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct Persona1b : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
};
}  // namespace

// F-15・F-16: a 910 grid and a 1690 window on a wall on Y1.
TEST_F(Persona1b, NarrowGridIsSaidQuietlyAndGridLinesAreKnown) {
  ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {910, 910, 910, 910, 910, 910}}, {"y_spacings", {3640}}});
  const std::string wall =
      ok("create_wall", {{"points", {{0, 0}, {5460, 0}}}, {"thickness", 120}, {"height", 2800}, {"mitre", false}})["ids"][0];
  const sbr::doc::OpeningFrameProbe probe(modeler.document(), wall, gp_Dir(0, -1, 0), 900, 2100);
  ASSERT_TRUE(probe.foretold());
  // F-16: X1..X7 cross it, in order.
  ASSERT_EQ(probe.gridLines().size(), 7u);
  EXPECT_EQ(probe.gridLines()[2].second, "X3");
  // Sorted along the face.
  for (std::size_t i = 1; i < probe.gridLines().size(); ++i) EXPECT_LT(probe.gridLines()[i - 1].first, probe.gridLines()[i].first);
  // F-15: no bay between the columns-to-be holds 1690: no warning, a quiet note that says why.
  const double centre = probe.along(gp_Pnt(2730, 0, 0));
  const sbr::doc::OpeningFrameCheck c = probe.check(centre, 1690);
  EXPECT_FALSE(c.inOpening.empty());
  EXPECT_TRUE(c.text.empty()) << c.text;
  EXPECT_NE(c.narrowGridNote.find("開口の幅より狭い"), std::string::npos) << c.narrowGridNote;
  // A narrow window that fits a bay is still told with the move (as before).
  const sbr::doc::OpeningFrameCheck small = probe.check(probe.along(gp_Pnt(1000, 0, 0)), 600);
  EXPECT_NE(small.text.find("がこの開口の中を通ります"), std::string::npos) << small.text;
  EXPECT_TRUE(small.narrowGridNote.empty());
  // The AI is told either way (place_openings).
  const json r = ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"at", {2730, -60, 900}}, {"width", 1690},
                                       {"height", 1200}, {"sill", 900}});
  ASSERT_TRUE(r.contains("members_in_opening")) << r.dump();
  EXPECT_NE(r["members_in_opening"][0]["text"].get<std::string>().find("開口の幅より狭い"), std::string::npos);
}

// F-16: the reference ventilation area of a 引違い window with none given (one side of two); still 未評価.
TEST_F(Persona1b, SlidingWindowsGiveTheReferenceVentilationArea) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  const json walls = ok("create_wall", {{"points", {{0, 0}, {4000, 0}, {4000, 3000}, {0, 3000}, {0, 0}}}, {"thickness", 120}, {"height", 2800}})["ids"];
  ok("create_slab", {{"outline", {{0, 0}, {4000, 0}, {4000, 3000}, {0, 3000}}}, {"top", 0}, {"thickness", 200}});
  const std::string room = ok("create_room", {{"at", {2000, 1500}}, {"name", "洋室"}})["id"];
  ok("set_room_daylight", {{"id", room}, {"kind", "dwelling"}});
  ok("place_openings", {{"host", walls[0]}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 1690}, {"height", 1100}, {"sill", 900},
                        {"fitting", {{"type", "sliding_double"}}}});
  const auto inputs = sbr::doc::roomOpeningInputs(modeler.document());
  const sbr::doc::RoomOpeningInput* in = nullptr;
  for (const auto& r : inputs.rooms)
    if (r.room.id == room) in = &r;
  ASSERT_NE(in, nullptr);
  EXPECT_EQ(in->ventilationMissing, 1);
  EXPECT_EQ(in->ventilationEstimatesMissing, 0);
  EXPECT_NEAR(in->estimatedVentilation, 1690.0 * 1100.0 / 2.0, 1.0);
  const auto check = sbr::doc::roomDaylightCheck(*in);
  EXPECT_EQ(check.ventilationState, "未評価");
  EXPECT_NE(check.ventilationText.find("参考：引違いの窓を片側分"), std::string::npos) << check.ventilationText;
  // 0.93 m2 >= 12 m2 / 20 = 0.6 (the walls' centre lines: 4.0 x 3.0)
  EXPECT_NE(check.ventilationText.find("足りる見込み"), std::string::npos) << check.ventilationText;
}

// F-04: the help's guide: role names, no ids of kinds, no records' places, lanes or the AI's tools.
TEST(Persona1bGuide, HelpGuideHasNoMakersWords) {
  const std::string md = sbr::construction::guideMarkdownForPeople("timber");
  EXPECT_NE(md.find("隅木"), std::string::npos);
  EXPECT_NE(md.find("転び止め"), std::string::npos);
  for (const char* word : {"docs/", "レーン", "オーナーの答え", "set_construction_overrides", "generate_frame", "eave_beam", "| kind |",
                           "hip_rafter", "D-16"})
    EXPECT_EQ(md.find(word), std::string::npos) << word;
  // The AI's guide keeps its words (its own readers).
  EXPECT_NE(sbr::construction::guideMarkdown("timber").find("generate_frame"), std::string::npos);
}

// G-08: the outline's number fields (指定建蔽率・容積率（%）, 高さ（m）) take full-width digits and the unit, and refuse
// words, naming the field.
TEST_F(Persona1b, OutlineNumbersAreNumbers) {
  ok("set_project_outline", {{"items", {{"designated_far", "４００"}, {"designated_coverage", "80%"}, {"form_building_height", "7.32m"}}}});
  const auto outline = sbr::doc::projectOutline(modeler.document());
  EXPECT_EQ(outline.at("designated_far"), "400");
  EXPECT_EQ(outline.at("designated_coverage"), "80");
  EXPECT_EQ(outline.at("form_building_height"), "7.32");
  const json r = call("set_project_outline", {{"items", {{"designated_far", "二百"}}}});
  EXPECT_FALSE(r.value("ok", true));
  EXPECT_NE(r.dump().find("指定容積率"), std::string::npos) << r.dump();
  EXPECT_EQ(sbr::doc::projectOutline(modeler.document()).at("designated_far"), "400");  // nothing changed
  // A words field is as typed.
  ok("set_project_outline", {{"items", {{"project_name", "Ｓ邸 新築工事"}}}});
  EXPECT_EQ(sbr::doc::projectOutline(modeler.document()).at("project_name"), "Ｓ邸 新築工事");
}

// G-12: an opening set out from a grid line: the distance from each line crossing the wall to its centre, and the
// offset that puts the centre where the person says (the wall's end has its finish, which no drawing gives).
TEST_F(Persona1b, OpeningSetOutFromAGridLine) {
  ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {910, 910, 910, 910}}, {"y_spacings", {3640}}});
  const std::string first =
      ok("create_wall", {{"points", {{-95.5, 0}, {3735.5, 0}}}, {"thickness", 191}, {"height", 2800}, {"mitre", false}})["ids"][0];
  const auto placed = modeler.placeOpeningAt(first, gp_Dir(0, -1, 0), gp_Pnt(1500, -95.5, 900), 780, 1100, 900);
  ASSERT_TRUE(placed);
  const std::string wall = *placed;
  const auto list = modeler.openings(wall);
  ASSERT_TRUE(list);
  ASSERT_EQ(list->size(), 1u);
  const auto& op = list->front();
  const auto lines = sbr::doc::openingGridDistances(modeler.document(), wall, op.center, op.normal, op.bottom, op.height, op.offset);
  ASSERT_EQ(lines.size(), 5u);
  // The nearest line first; the distance along the face from it to the centre.
  const auto& near = lines.front();
  EXPECT_NEAR(std::abs(near.fromLine), std::abs(op.center.X() - 1820.0), 1.0) << near.line;
  // Put the centre on X2 (910): the offset from the left end, given to place.
  const sbr::doc::OpeningGridDistance* x2 = nullptr;
  for (const auto& l : lines)
    if (l.line == "X2") x2 = &l;
  ASSERT_NE(x2, nullptr);
  ASSERT_TRUE(modeler.placeOpening(wall, op.index, x2->offsetFor(0.0), op.sill));
  const auto moved = modeler.openings(wall);
  ASSERT_TRUE(moved);
  EXPECT_NEAR(moved->front().center.X(), 910.0, 0.5);
  // And 455 to the right of X3 (seen from the face it was cut from).
  const auto again = sbr::doc::openingGridDistances(modeler.document(), wall, moved->front().center, moved->front().normal,
                                                    moved->front().bottom, moved->front().height, moved->front().offset);
  for (const auto& l : again)
    if (l.line == "X3") {
      ASSERT_TRUE(modeler.placeOpening(wall, op.index, l.offsetFor(455.0), op.sill));
      const auto there = modeler.openings(wall);
      const double expected = l.lineAlong + 455.0;
      const sbr::doc::OpeningFrameProbe probe(modeler.document(), wall, there->front().normal, there->front().bottom,
                                              there->front().bottom + there->front().height, false);
      EXPECT_NEAR(probe.along(there->front().center), expected, 0.5);
    }
}

// Lane wording (U-06): the app's own names are Japanese (壁 1・屋根 1・床 1・室 1); they and the English ones of older
// files are both the app's own (not written on the paper as a person's name).
TEST_F(Persona1b, OwnNamesAreJapanese) {
  const std::string wall =
      ok("create_wall", {{"points", {{0, 0}, {3640, 0}}}, {"thickness", 120}, {"height", 2800}, {"mitre", false}})["ids"][0];
  EXPECT_EQ(modeler.document().find(wall)->name.rfind("壁 ", 0), 0u) << modeler.document().find(wall)->name;
  EXPECT_TRUE(sbr::doc::isAppDefaultName("壁 12"));
  EXPECT_TRUE(sbr::doc::isAppDefaultName("屋根 1"));
  EXPECT_TRUE(sbr::doc::isAppDefaultName("Wall 27"));
  EXPECT_FALSE(sbr::doc::isAppDefaultName("南の外壁"));
  EXPECT_FALSE(sbr::doc::isAppDefaultName("壁"));
}

// Lane wording2 (U-06 の残り): an older file's English names said in Japanese where they are read (the file keeps them),
// and the AI's name filter finds a name by either language; a person's own name as it is.
TEST_F(Persona1b, OlderEnglishNamesAreSaidInJapanese) {
  using sbr::doc::nameHas;
  using sbr::doc::shownName;
  using sbr::doc::shownNames;
  EXPECT_EQ(shownName("Wall 27"), "壁 27");
  EXPECT_EQ(shownName("Flashing 1"), "雨押さえ 1");
  EXPECT_EQ(shownName("Wall A"), "Wall A");
  EXPECT_EQ(shownName("南の外壁"), "南の外壁");
  EXPECT_EQ(shownName("壁 3"), "壁 3");
  EXPECT_EQ(shownNames("Slab 1 と Roof 2（Wallpaper 3 は人の名前）"), "床 1 と 屋根 2（Wallpaper 3 は人の名前）");
  EXPECT_TRUE(nameHas("Wall 27", "壁"));
  EXPECT_TRUE(nameHas("壁 3", "Wall"));
  EXPECT_TRUE(nameHas("壁 3", "Wall 3"));
  EXPECT_FALSE(nameHas("南の外壁", "Wall"));
  const std::string old =
      ok("create_wall", {{"points", {{0, 0}, {3640, 0}}}, {"thickness", 120}, {"height", 2800}, {"mitre", false}})["ids"][0];
  ok("rename", {{"id", old}, {"name", "Wall 27"}});  // as an older file has it
  const std::string now =
      ok("create_wall", {{"points", {{0, 2000}, {3640, 2000}}}, {"thickness", 120}, {"height", 2800}, {"mitre", false}})["ids"][0];
  EXPECT_EQ(modeler.document().find(old)->name, "Wall 27");  // the file keeps it
  EXPECT_EQ(ok("get_object", {{"id", old}})["name"], "壁 27");
  for (const char* part : {"Wall", "壁"}) {
    const json r = ok("query_objects", {{"name", part}, {"fields", {"id", "name"}}});
    std::set<std::string> ids;
    for (const json& o : r["objects"]) ids.insert(o["id"].get<std::string>());
    EXPECT_TRUE(ids.count(old) && ids.count(now)) << part << ": " << r.dump();
  }
}

// G-18: the north as a survey gives it, and said by its side.
TEST(Persona1bUnits, BearingInDegreesAndMinutes) {
  using sbr::units::formatBearing;
  using sbr::units::parseBearing;
  EXPECT_NEAR(*parseBearing("5°15′"), 5.25, 1e-9);
  EXPECT_NEAR(*parseBearing("5°15'30\""), 5.0 + 15.0 / 60 + 30.0 / 3600, 1e-9);
  EXPECT_NEAR(*parseBearing("西へ 5°15′"), -5.25, 1e-9);
  EXPECT_NEAR(*parseBearing("東5度15分"), 5.25, 1e-9);
  EXPECT_NEAR(*parseBearing("-5.25"), -5.25, 1e-9);
  EXPECT_NEAR(*parseBearing("5 15 30"), 5.0 + 15.0 / 60 + 30.0 / 3600, 1e-9);
  EXPECT_FALSE(parseBearing("5°75′"));
  EXPECT_FALSE(parseBearing("西へ -5"));
  EXPECT_FALSE(parseBearing("北"));
  EXPECT_FALSE(parseBearing(""));
  EXPECT_EQ(formatBearing(-5.25), "西へ 5°15′");
  EXPECT_EQ(formatBearing(5.0 + 15.0 / 60 + 30.0 / 3600), "東へ 5°15′30″");
  EXPECT_EQ(formatBearing(12.0), "東へ 12°");
  EXPECT_EQ(formatBearing(0.0), "0°");
}

// G-18・F-25: the outline says the north by its side; stage 2 counts the levels and the storeys apart.
TEST_F(Persona1b, NorthBySideAndLevelsApartFromStoreys) {
  ASSERT_TRUE(modeler.setSiteNorth({-5.25, "測量図", "2026-12-18"}));
  ASSERT_TRUE(modeler.setLevels({{"", "GL", 0}, {"", "1FL", 500}, {"", "軒高", 3200}}));
  bool north = false;
  for (const auto& row : sbr::doc::scheduleTable(modeler.document(), 10).rows)
    if (row.size() > 1 && row[0] == "真北") {
      north = true;
      EXPECT_EQ(row[1], "図面の上から西へ 5°15′");
    }
  EXPECT_TRUE(north);
  bool levels = false;
  for (const auto& c : sbr::doc::permitGridChecks(modeler.document()))
    if (c.item == "階（レベル）") {
      levels = true;
      EXPECT_NE(c.details.find("レベル 3 つ（うち階として数える物 1"), std::string::npos) << c.details;
    }
  EXPECT_TRUE(levels);
}
