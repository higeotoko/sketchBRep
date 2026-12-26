// Lane fuzz1, second round (docs/lanes/fuzz1.md): what an accepted command did without a word (tools/fuzz/Watch.h), each in its
// fewest steps.
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"

namespace {
using nlohmann::json;

struct Plain {
  sbr::doc::Modeler m;
  sbr::api::CommandApi api{m};
  json call(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  std::string saved() const { return sbr::doc::serializeDocument(m.document()); }
  std::vector<std::string> of(const std::string& kind) const {
    std::vector<std::string> out;
    for (const auto& o : m.document().objects())
      if (const auto it = o.attributes.find("kind"); it != o.attributes.end() && it->second == kind) out.push_back(o.id);
    return out;
  }
};
}  // namespace

// change_balcony, change_canopy, change_bay_window and change_porch deleted the thing and made another: a saved selection with it
// was empty, and the section chosen for the beam under a balcony (inputs.member_sections, by the balcony's id) was lost when the
// frame was made again.
TEST(Fuzz3, AThingChangedByItsToolStaysTheSameThing) {
  Plain p;
  p.ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
  const json walls = p.ok("create_wall", {{"points", {{0, 0}, {0, 3640}, {5460, 3640}, {5460, 0}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}}).at("ids");
  const std::string south = walls[3], north = walls[1], east = walls[2];
  p.ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {2730, 0, 1600}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
  p.ok("place_openings", {{"host", north}, {"face_normal", {0, 1, 0}}, {"at", {2730, 3640, 2000}}, {"width", 1690}, {"height", 1100}, {"sill", 900}});
  p.ok("make_porch", {{"host", south}, {"opening", 1}, {"canopy", {{"depth", 1000}}}});
  p.ok("make_bay_window", {{"host", north}, {"opening", 1}, {"room_ceiling", 2400}});
  p.ok("create_balcony", {{"host", east}, {"along", 1820}, {"side", -1}, {"width", 1820}});
  p.ok("create_box", {{"origin", {9000, 0, 0}}, {"width", 600}, {"depth", 600}, {"height", 900}});
  const struct { const char *kind, *command; json change; } cases[] = {{"balcony", "change_balcony", {{"depth", 700}}},
                                                                       {"canopy", "change_canopy", {{"depth", 700}}},
                                                                       {"baywindow", "change_bay_window", {{"depth", 350}}},
                                                                       {"porch", "change_porch", {{"depth", 1500}}}};
  for (const auto& c : cases) {
    const auto was = p.of(c.kind);
    ASSERT_EQ(was.size(), 1u) << c.kind;
    const auto place = p.m.document().indexOf(was[0]);
    p.ok("save_selection", {{"name", c.kind}, {"ids", was}});
    const std::string before = p.saved();
    const auto steps = p.m.history().undoCount();
    json args = c.change;
    args["id"] = was[0];
    EXPECT_EQ(p.ok(c.command, args).at("id"), was[0]);
    EXPECT_EQ(p.of(c.kind), was);
    EXPECT_EQ(p.m.document().indexOf(was[0]), place);
    EXPECT_EQ(p.m.history().undoCount(), steps + 1);
    const std::string after = p.saved();
    EXPECT_NE(after, before) << c.command;
    ASSERT_TRUE(p.m.undo());
    EXPECT_EQ(p.saved(), before) << c.command;
    ASSERT_TRUE(p.m.redo());
    EXPECT_EQ(p.saved(), after) << c.command;
  }
  const json kept = p.ok("saved_selections").at("selections");
  ASSERT_EQ(kept.size(), 4u);
  for (const json& s : kept) EXPECT_EQ(s.at("missing"), 0) << s.dump();
}

// A frame and its foundation made again as they are gave every part a new id: a saved selection of columns came back empty, and
// what followed a column was let go.
TEST(Fuzz3, AFrameMadeAgainHasTheSameParts) {
  Plain p;
  const std::string frame = p.ok("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 3}}}, {"preview", false}, {"expected_revision", p.m.history().revision()}}).at("frame");
  const std::string foundation = p.ok("generate_foundation", {{"inputs", {{"frame", frame}, {"type", "strip"}}}, {"preview", false}, {"expected_revision", p.m.history().revision()}}).at("foundation");
  const auto columns = p.of("column"), sills = p.of("sill"), stems = p.of("foundation_stem");
  ASSERT_GT(columns.size(), 3u);
  ASSERT_EQ(stems.size(), 1u);
  p.ok("save_selection", {{"name", "柱と土台"}, {"ids", {columns[0], columns[3], sills[0], stems[0]}}});
  const std::string box = p.ok("create_box", {{"origin", {200, 200, 1000}}, {"width", 100}, {"depth", 100}, {"height", 100}}).at("id");
  p.ok("set_follow", {{"ids", {box}}, {"host", columns[0]}});
  const std::string before = p.saved();
  for (const auto& [command, id] : {std::pair{"generate_frame", frame}, std::pair{"generate_foundation", foundation}}) {
    p.ok(command, {{"replace", id}, {"inputs", json::object()}, {"preview", false}, {"expected_revision", p.m.history().revision()}});
    EXPECT_EQ(p.of("column"), columns) << command;
    EXPECT_EQ(p.of("sill"), sills) << command;
    EXPECT_EQ(p.of("foundation_stem"), stems) << command;
    EXPECT_EQ(p.ok("saved_selections").at("selections").at(0).at("missing"), 0) << command;
  }
  // A bay less: the parts still there are the same ones, and undo gives the first frame again.
  p.ok("generate_frame", {{"replace", frame}, {"inputs", {{"x_bays", 3}}}, {"preview", false}, {"expected_revision", p.m.history().revision()}});
  EXPECT_NE(p.m.document().find(columns[0]), nullptr);
  const std::string fewer = p.saved();
  while (p.saved() != before && p.m.undo()) {}
  EXPECT_EQ(p.saved(), before);
  while (p.m.redo()) {}
  EXPECT_EQ(p.saved(), fewer);
}

// set_levels with names and heights alone made new levels of the same names: the walls stayed where they were, and the frame
// could never be made again ("Unknown level").
TEST(Fuzz3, LevelsGivenByNameAreTheSameLevels) {
  Plain p;
  const std::string frame = p.ok("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 3}}}, {"preview", false}, {"expected_revision", p.m.history().revision()}}).at("frame");
  const json had = p.ok("get_levels").at("levels");
  ASSERT_GT(had.size(), 3u);
  json byName = json::array();
  for (const json& l : had) byName.push_back({{"name", l.at("name")}, {"elevation", l.at("elevation").get<double>() + 10}});
  const json now = p.ok("set_levels", {{"levels", byName}}).at("levels");
  ASSERT_EQ(now.size(), had.size());
  for (std::size_t i = 0; i < had.size(); ++i) EXPECT_EQ(now[i].at("id"), had[i].at("id"));
  p.ok("generate_frame", {{"replace", frame}, {"inputs", json::object()}, {"preview", false}, {"expected_revision", p.m.history().revision()}});
  // One of the frame's taken away: refused, with the frame's name.
  json fewer = now;
  fewer.erase(fewer.size() - 1);
  const std::string before = p.saved();
  const json refused = p.call("set_levels", {{"levels", fewer}});
  EXPECT_FALSE(refused.value("ok", true));
  EXPECT_NE(refused.value("error", "").find("木造架構 1"), std::string::npos) << refused.dump();
  EXPECT_EQ(p.saved(), before);
  // A name given with another level's id is a rename; a new name a new level.
  json renamed = now;
  renamed[0]["name"] = "地面";
  renamed.push_back({{"name", now[0].at("name")}, {"elevation", -900}});
  const json after = p.ok("set_levels", {{"levels", renamed}}).at("levels");
  EXPECT_EQ(after.size(), had.size() + 1);
}

// Another kind of window takes away the ventilation area given for the one before (lane lawsafe1, on purpose): said beside the
// answer, and nothing said when there was none.
TEST(Fuzz3, ValuesGoneWithTheirWindowAreTold) {
  Plain p;
  const std::string wall = p.ok("create_wall", {{"points", {{0, 0}, {6000, 0}}}, {"thickness", 120}, {"height", 2700}, {"base", 0}}).at("ids").at(0);
  p.ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"at", {3000, 0, 1500}}, {"width", 900}, {"height", 1100}, {"sill", 900}});
  const auto kind = [&](const char* type) { return p.call("set_opening_fittings", {{"host", wall}, {"fitting", {{"type", type}}}}); };
  EXPECT_FALSE(kind("window").contains("notes"));
  p.ok("set_opening_daylight", {{"host", wall}, {"openings", {1}}, {"ventilation_m2", 0.4}});
  const json said = kind("sliding_double");
  ASSERT_TRUE(said.contains("notes")) << said.dump();
  EXPECT_NE(said.at("notes").dump().find("換気に有効な面積"), std::string::npos) << said.dump();
  EXPECT_FALSE(kind("projected").contains("notes"));
}

// A wall moved: the ceiling made again with it was another object each time, and what followed it (a lamp) was let go.
TEST(Fuzz3, ACeilingThatFollowsItsWallsStaysTheSame) {
  Plain p;
  const json walls = p.ok("create_wall", {{"points", {{0, 0}, {0, 3640}, {5460, 3640}, {5460, 0}, {0, 0}}}, {"thickness", 120}, {"height", 2700}, {"base", 0}}).at("ids");
  const std::string room = p.ok("create_room", {{"name", "居間"}, {"at", {2000, 2000, 0}}}).at("id");
  p.ok("set_room_finish", {{"id", room}, {"ceiling_height", 2400}});
  p.ok("make_ceilings");
  const auto was = p.of("ceiling");
  ASSERT_EQ(was.size(), 1u);
  const std::string lamp = p.ok("create_box", {{"origin", {2000, 2000, 2300}}, {"width", 100}, {"depth", 100}, {"height", 100}}).at("id");
  p.ok("set_follow", {{"ids", {lamp}}, {"host", was[0]}});
  const std::string before = p.saved();
  const auto place = p.m.document().indexOf(was[0]);
  p.ok("move", {{"ids", {walls[2]}}, {"vector", {910, 0, 0}}});
  EXPECT_EQ(p.of("ceiling"), was);
  EXPECT_EQ(p.m.document().indexOf(was[0]), place);
  EXPECT_GT(p.m.document().worldBounds(*p.m.document().find(was[0])).CornerMax().X(), 6000);
  const std::string after = p.saved();
  ASSERT_TRUE(p.m.undo());
  EXPECT_EQ(p.saved(), before);
  ASSERT_TRUE(p.m.redo());
  EXPECT_EQ(p.saved(), after);
}

// A curve chosen twice made a surface of no area, and after that no face could be drawn in its plane.
TEST(Fuzz3, TheSameCurveTwiceMakesNoSurface) {
  Plain p;
  const std::string curve = p.ok("create_curve", {{"points", {{0, 0, 0}, {3640, 0, 0}, {3640, 2730, 0}, {0, 2730, 0}}}}).at("id");
  const std::string before = p.saved();
  EXPECT_FALSE(p.call("edge_surface", {{"curves", {curve, curve}}}).value("ok", true));
  EXPECT_EQ(p.saved(), before);
  p.ok("create_regular_polygon", {{"center", {0, 0, 0}}, {"radius", 500}, {"sides", 8}});
}

// The grid a frame stands on was let go into loose lines by ungroup: the frame could never be made again, and nothing was said.
TEST(Fuzz3, WhatAFrameStandsOnIsNotLetGoUnsaid) {
  Plain p;
  const std::string grid = p.ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {1820, 1820}}, {"y_spacings", {1820, 1820}}}).at("grid");
  const std::string frame = p.ok("generate_frame", {{"inputs", {{"grid", grid}}}, {"preview", false}, {"expected_revision", p.m.history().revision()}}).at("frame");
  p.ok("generate_foundation", {{"inputs", {{"frame", frame}, {"type", "strip"}}}, {"preview", false}, {"expected_revision", p.m.history().revision()}});
  const std::string before = p.saved();
  const json refused = p.call("ungroup", {{"id", grid}});
  EXPECT_FALSE(refused.value("ok", true));
  EXPECT_NE(refused.dump().find("ほどけません"), std::string::npos) << refused.dump();
  EXPECT_EQ(p.saved(), before);
  // Taken away or let go on purpose: done, and said.
  for (const json& call : {json{{"command", "delete"}, {"args", {{"ids", {grid}}}}}, json{{"command", "ungroup"}, {"args", {{"id", frame}}}}}) {
    const json done = p.call(call.at("command"), call.at("args"));
    EXPECT_TRUE(done.value("ok", false)) << done.dump();
    EXPECT_NE(done.value("notes", json::array()).dump().find("作り直せなく"), std::string::npos) << done.dump().substr(0, 500);
    ASSERT_TRUE(p.m.undo());
    EXPECT_EQ(p.saved(), before);
  }
}

// The grid a frame drew for itself was another one after each remake: the walls pinned to it no longer went with it.
TEST(Fuzz3, WallsPinnedToAFramesOwnGridStayPinned) {
  Plain p;
  const std::string frame = p.ok("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 3}}}, {"preview", false}, {"expected_revision", p.m.history().revision()}}).at("frame");
  const std::string wall = p.ok("create_wall", {{"points", {{910, 910}, {910, 1820}}}, {"thickness", 120}, {"height", 2700}, {"base", 0}}).at("ids")[0];
  p.ok("pin_to_grid", {{"ids", {wall}}});
  const std::string pin = p.m.document().find(wall)->attributes.at("wall_grid_pin"), grid = json::parse(pin).at("grid");
  ASSERT_TRUE(p.m.gridSpec(grid));
  const json again = {{"replace", frame}, {"inputs", json::object()}, {"preview", false}};
  const auto make = [&](json inputs) {
    json a = again;
    a["inputs"] = std::move(inputs), a["expected_revision"] = p.m.history().revision();
    return p.call("generate_frame", a);
  };
  const std::string before = p.saved();
  EXPECT_TRUE(make(json::object()).value("ok", false));
  EXPECT_TRUE(p.m.gridSpec(grid));
  EXPECT_EQ(p.m.document().find(wall)->attributes.at("wall_grid_pin"), pin);
  ASSERT_TRUE(p.m.undo());
  EXPECT_EQ(p.saved(), before);
  // Other lines: it cannot stay the same grid, and what is let go of is said.
  const json more = make({{"x_bays", 5}});
  ASSERT_TRUE(more.value("ok", false)) << more.dump().substr(0, 400);
  EXPECT_NE(more.value("notes", json::array()).dump().find("前の通り芯に付けてあった 1 個"), std::string::npos) << more.value("notes", json::array()).dump();
}

TEST(Fuzz3, AGridTakenAwaySaysWhatWasPinnedToIt) {
  Plain p;
  const std::string grid = p.ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {1820, 1820}}, {"y_spacings", {1820, 1820}}}).at("grid");
  const std::string wall = p.ok("create_wall", {{"points", {{1820, 0}, {1820, 1820}}}, {"thickness", 120}, {"height", 2700}, {"base", 0}}).at("ids")[0];
  p.ok("pin_to_grid", {{"ids", {wall}}});
  for (const json& call : {json{{"command", "delete"}, {"args", {{"ids", {grid}}}}}, json{{"command", "ungroup"}, {"args", {{"id", grid}}}}}) {
    const json done = p.call(call.at("command"), call.at("args"));
    EXPECT_TRUE(done.value("ok", false)) << done.dump();
    EXPECT_NE(done.value("notes", json::array()).dump().find("付けてあった 1 個"), std::string::npos) << done.dump().substr(0, 500);
    ASSERT_TRUE(p.m.undo());
  }
}

// Overlaps of one volume came in the order the sweep met them, which the last digit of a place decides: the ids decide now.
TEST(Fuzz3, OverlapsOfOneVolumeHaveOneOrder) {
  Plain p;
  for (int i = 5; i >= 0; --i)
    for (const double off : {0.0, 50.0}) p.ok("create_box", {{"origin", {i * 1000.0 + off, 0, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}});
  const json clashes = p.ok("check_interference").at("clashes");
  ASSERT_EQ(clashes.size(), 6u);
  for (std::size_t i = 1; i < clashes.size(); ++i)
    EXPECT_LT(clashes[i - 1].at("a").get<std::string>(), clashes[i].at("a").get<std::string>());
}
