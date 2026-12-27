// Lane stairfix1 (docs/lanes/stairfix1.md): the one opening over a stair (the frame's; the slab's, the ceiling's and the plans' go by
// it), what is left inside it, and the steps of a stair in a beam or a wall. Every figure here is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetParts.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/geom/Measure.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910.0, FL1 = 600, FL2 = 3500;
struct StairFix1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string stair, slab, frameId;
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  // A stair that turns back (as 例題K's): up along x 1300 from the line y = 2M, back along x 520 to `top`.
  json path(double top = 2 * M) { return {{1300, top}, {1300, 2 * M + 2275}, {520, 2 * M + 2275}, {520, top}}; }
  void house(double top = 2 * M) {
    ASSERT_TRUE(m.setLevels({{"", "1FL", FL1}, {"", "2FL", FL2}}));
    stair = ok("create_stair", {{"path", path(top)}, {"base", FL1}, {"top", FL2}, {"width", 780}, {"risers", 16}, {"turns", "landing"}, {"handrail", "both"}}).at("id");
    slab = ok("create_slab", {{"outline", {{0, 0}, {6 * M, 0}, {6 * M, 6 * M}, {0, 6 * M}}}, {"top", FL2}, {"thickness", 24}}).at("id");
    ok("open_floor_for_stair", {{"stair", stair}, {"slabs", {slab}}});
  }
  void frame(const json& more = json::object()) {
    json inputs = {{"x_bays", 6}, {"y_bays", 6}, {"storeys", 2}, {"levels", {{"first_fl", FL1}, {"second_fl", FL2}}}};
    inputs.update(more);
    json args = {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}};
    if (!frameId.empty()) args["replace"] = frameId;
    frameId = ok("generate_frame", args).value("frame", frameId);
  }
  double slabArea() { return geom::volume(m.document().worldShape(*m.document().find(slab))) / 24.0; }
  std::vector<SiteFit> told(const std::string& kind) {
    std::vector<SiteFit> out;
    for (const SiteFit& f : siteFits(m.document()))
      if (f.kind == kind) out.push_back(f);
    return out;
  }
};
constexpr double kFloor = 36 * M * M, kHole = 2 * M * 3 * M;  // the frame's hole: two bays by three
}  // namespace

// 例題K: the slab was open over the treads alone, the frame over whole bays. The slab goes with the frame's hole, in the frame's step.
TEST_F(StairFix1, TheSlabIsOpenWhereTheFrameIs) {
  house();
  const double alone = slabArea();
  EXPECT_GT(alone, kFloor - kHole + 100000.0);
  frame();
  bool there = false;
  for (const FloorHole& h : floorHoles(m.document(), "second_floor")) there |= h.stair && h.given && std::abs((h.at[2] - h.at[0]) * (h.at[3] - h.at[1]) - kHole) < 1.0;
  ASSERT_TRUE(there);
  EXPECT_NEAR(slabArea(), kFloor - kHole, 1.0);
  EXPECT_TRUE(told("stair_hole_floor").empty());
  ASSERT_TRUE(m.undo());
  EXPECT_NEAR(slabArea(), alone, 1.0);
  ASSERT_TRUE(m.redo());
  EXPECT_NEAR(slabArea(), kFloor - kHole, 1.0);
  // The stair changed inside the hole: the same hole. Out of it (the frame is still to be made again): over its own treads.
  ok("change_stair", {{"id", stair}, {"path", path(2 * M + 65)}});
  EXPECT_NEAR(slabArea(), kFloor - kHole, 1.0);
  json away = path();
  for (auto& p : away) p[0] = p[0].get<double>() + 2 * M;
  ok("change_stair", {{"id", stair}, {"path", away}});
  EXPECT_NEAR(slabArea(), alone, 1.0);
  frame();
  EXPECT_NEAR(slabArea(), kFloor - kHole, 1.0);
  // A frame that leaves the floor closed: over the treads alone.
  frame({{"stair_openings", "off"}});
  EXPECT_NEAR(slabArea(), alone, 1.0);
}

TEST_F(StairFix1, TheCeilingIsOpenWhereTheFrameIs) {
  house();
  const json round = {{0, 0}, {6 * M, 0}, {6 * M, 6 * M}, {0, 6 * M}, {0, 0}};
  ok("create_wall", {{"points", round}, {"thickness", 120}, {"base", FL1}, {"height", FL2 - FL1}});
  const json room = ok("create_room", {{"at", {4 * M, 1 * M}}, {"base", FL1}, {"name", "ホール"}}).at("id");
  ok("set_room_finish", {{"id", room}, {"ceiling_height", 2400}});
  ok("make_ceilings", {{"rooms", {room}}});
  const auto open = [&] {  // the ceiling's holes over the stair's bays
    double area = 0;
    for (const Object& o : m.document().objects()) {
      const auto it = o.attributes.find("ceiling_made");
      if (it == o.attributes.end()) continue;
      const json made = json::parse(it->second);
      for (const auto& h : made.value("holes", json::array())) area += (h[2].get<double>() - h[0].get<double>()) * (h[3].get<double>() - h[1].get<double>());
    }
    return area;
  };
  // The floor area is the storey's within its walls, with the stair in it, before and after.
  ok("create_wall", {{"points", round}, {"thickness", 120}, {"base", FL2}, {"height", 2700}});
  const auto upper = [&] { return ok("area_table").at("levels").at(1).at("legal_floor").get<double>(); };
  EXPECT_NEAR(upper(), kFloor / 1e6, 1e-3);
  frame();
  EXPECT_NEAR(open(), kHole, 1.0);
  EXPECT_NEAR(slabArea(), kFloor - kHole, 1.0);
  EXPECT_NEAR(upper(), kFloor / 1e6, 1e-3);
}

// The slab could not go with it (locked), and a low wall stands on it: both told, with their sizes. On the hole's edge: nothing.
TEST_F(StairFix1, WhatIsLeftInTheHoleIsSaid) {
  house();
  ok("set_locked", {{"ids", {slab}}, {"locked", true}});
  frame();
  auto fits = told("stair_hole_floor");
  ASSERT_EQ(fits.size(), 1u);
  EXPECT_NE(fits[0].text.find("床の板"), std::string::npos) << fits[0].text;
  EXPECT_FALSE(fits[0].workOnly);
  EXPECT_FALSE(siteFitNotes(siteFits(m.document()), "2階床伏図").empty());
  ok("set_locked", {{"ids", {slab}}, {"locked", false}});
  ok("open_floor_for_stair", {{"stair", stair}, {"slabs", {slab}}});
  EXPECT_TRUE(told("stair_hole_floor").empty());
  EXPECT_NEAR(slabArea(), kFloor - kHole, 1.0);
  const json wall = ok("create_wall", {{"points", {{2 * M, 3 * M + 102}, {M, 3 * M + 102}}}, {"thickness", 100}, {"base", FL2}, {"height", 1100}}).at("ids").at(0);
  fits = told("stair_hole_floor");
  ASSERT_EQ(fits.size(), 1u);
  EXPECT_NE(fits[0].text.find("長さ 910 mm"), std::string::npos) << fits[0].text;
  EXPECT_NE(fits[0].text.find("縁から 1012 mm"), std::string::npos) << fits[0].text;
  bool checked = false;
  const json set = ok("check_drawing_set", {{"content", false}});
  for (const auto& f : set.at("model")) checked |= f.value("kind", std::string()) == "stair_hole_floor";
  EXPECT_TRUE(checked);
  ok("move", {{"ids", {wall}}, {"vector", {0, -(M + 102), 0}}});
  EXPECT_TRUE(told("stair_hole_floor").empty());
}

// 例題E・K: the steps end on the line of the beam: told with how far, and what to take off the path. That much off: nothing.
TEST_F(StairFix1, StepsInABeamAreSaid) {
  house();
  frame();
  auto fits = told("stair_meets_frame");
  ASSERT_EQ(fits.size(), 1u);
  EXPECT_NE(fits[0].text.find("床梁"), std::string::npos) << fits[0].text;
  const auto at = fits[0].todo.find("上の端を ");
  ASSERT_NE(at, std::string::npos) << fits[0].todo;
  const double back = std::stod(fits[0].todo.substr(at + std::string("上の端を ").size()));
  EXPECT_GE(back, 45.0);
  EXPECT_LE(back, 75.0);
  EXPECT_NE(fits[0].text.find("横 " + std::to_string(static_cast<int>(back)) + " mm"), std::string::npos) << fits[0].text;
  EXPECT_FALSE(siteFitNotes(siteFits(m.document()), "2FL 平面詳細図").empty());
  ok("change_stair", {{"id", stair}, {"path", path(2 * M + back)}});
  EXPECT_TRUE(told("stair_meets_frame").empty()) << told("stair_meets_frame")[0].text;
  // A wall under the top step.
  ok("create_wall", {{"points", {{0, 2 * M + 30}, {M, 2 * M + 30}}}, {"thickness", 130}, {"base", FL1}, {"height", FL2 - FL1}});
  fits = told("stair_meets_frame");
  ASSERT_EQ(fits.size(), 1u);
  EXPECT_NE(fits[0].text.find("壁「"), std::string::npos) << fits[0].text;
  // A wall of the store under the stair, up to the underside of the steps: not in them (the block is drawn full to the floor).
  m.undo();
  ok("create_wall", {{"points", {{130, 3 * M}, {M, 3 * M}}}, {"thickness", 105}, {"base", FL1}, {"height", 1800}});
  EXPECT_TRUE(told("stair_meets_frame").empty()) << told("stair_meets_frame")[0].text;
}

// 例題H: a store of its own walls under the way back up, its ceiling as high as the hall's: told with how far. With no ceiling, or one
// under the lowest step: nothing. The hall the stair starts in is not one.
TEST_F(StairFix1, ACeilingUnderTheStepsIsSaid) {
  house(2 * M + 65);
  ok("create_wall", {{"points", {{0, 0}, {6 * M, 0}, {6 * M, 6 * M}, {0, 6 * M}, {0, 0}}}, {"thickness", 120}, {"base", FL1}, {"height", FL2 - FL1}});
  ok("create_wall", {{"points", {{0, 2 * M + 200}, {M, 2 * M + 200}, {M, 4 * M}, {0, 4 * M}}}, {"thickness", 100}, {"base", FL1}, {"height", FL2 - FL1}});
  const json hall = ok("create_room", {{"at", {4 * M, M}}, {"base", FL1}, {"name", "ホール"}}).at("id");
  const json store = ok("create_room", {{"at", {M / 2, 3 * M}}, {"base", FL1}, {"name", "物入"}}).at("id");
  ok("set_room_finish", {{"id", hall}, {"ceiling_height", 2400}});
  EXPECT_TRUE(told("stair_through_ceiling").empty());
  ok("set_room_finish", {{"id", store}, {"ceiling_height", 2400}});
  const auto fits = told("stair_through_ceiling");
  ASSERT_EQ(fits.size(), 1u);
  EXPECT_EQ(fits[0].ids.at(0), store.get<std::string>());
  const auto number = [&](const std::string& after) {
    const auto at = fits[0].text.find(after);
    return at == std::string::npos ? -1.0 : std::stod(fits[0].text.substr(at + after.size()));
  };
  const double in = number("最大 "), low = number("床から ");
  EXPECT_GT(in, 300.0) << fits[0].text;
  EXPECT_NEAR(in + low, 2400.0, 1.0) << fits[0].text;
  EXPECT_FALSE(siteFitNotes(siteFits(m.document()), "1FL 天井伏図").empty());
  EXPECT_TRUE(siteFitNotes(siteFits(m.document()), "2FL 天井伏図").empty());
  ok("set_room_finish", {{"id", store}, {"ceiling_height", low}});
  EXPECT_TRUE(told("stair_through_ceiling").empty());
  ok("set_room_finish", {{"id", store}, {"ceiling_height", low + 50}});
  EXPECT_EQ(told("stair_through_ceiling").size(), 1u);
  ok("set_room_finish", {{"id", store}, {"ceiling_height", 0}, {"no_ceiling", true}});
  EXPECT_TRUE(told("stair_through_ceiling").empty());
  // Its height is 「天井なし」 in the finishes' table, not a thing still to be given.
  bool said = false;
  for (const auto& row : scheduleTable(m.document(), 3).rows) said |= row[0] == "物入" && std::find(row.begin(), row.end(), "天井なし") != row.end();
  EXPECT_TRUE(said);
}
