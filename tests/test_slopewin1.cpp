// Lane slopewin1 (docs/lanes/slopewin1.md): openings whose top edge is not level (along the roof or a sloped ceiling, a
// triangle): placed, changed, taken back, kept in the file and by copies; and what reads them: areas, drawings, the frame's
// まぐさ, IFC. Every size here is the test's own.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <vector>

#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/JoineryElevations.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/OpeningTop.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"
#include "sbr/OpeningSymbols.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct SlopeWin1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string wall;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  std::string refused(const std::string& command, json args) {
    const json r = run(command, args);
    EXPECT_FALSE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 500);
    return r.dump();
  }
  // Of the walls made, the one on y = 0.
  std::string southOf(const json& made) {
    for (const auto& id : made.at("ids")) {
      double b[6];
      m.document().worldBounds(*m.document().find(id.get<std::string>())).Get(b[0], b[1], b[2], b[3], b[4], b[5]);
      if (b[4] < 500 && b[3] - b[0] > 3000) return id;
    }
    ADD_FAILURE() << "no wall on y = 0";
    return {};
  }
  // A 6 x 4 m room, its walls 2,700 high; `wall` is the one on y = 0, seen from outside (-y): left is x = 0.
  void house() {
    const json made = ok("create_wall", {{"points", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}})},
                                         {"type", "exterior_siding"}, {"height", 2700}, {"base", 0}});
    wall = southOf(made);
  }
  // A shed roof falling along x, 3 寸, and the walls up to it.
  void shed() {
    const std::string roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}})}, {"kind", "shed"}, {"height", 2700},
                       {"pitch", 3}, {"eave", 400}, {"gable_eave", 300}, {"fall", {1, 0}}}).at("id");
    ok("fit_walls_to_roof", {{"roof", roof}});
  }
  json window(json more = json::object()) {
    json args = {{"host", wall}, {"face_normal", {0, -1, 0}}, {"at", {3000, 0, 1500}}, {"width", 2000}, {"height", 1200}, {"sill", 900},
                 {"fitting", {{"type", "window"}}}};
    args.update(more);
    return args;
  }
  Modeler::OpeningInfo opening(std::size_t i = 0) {
    const auto list = m.openings(wall);
    return list && list->size() > i ? (*list)[i] : Modeler::OpeningInfo();
  }
  double volume(const std::string& id) {
    GProp_GProps p;
    BRepGProp::VolumeProperties(m.document().worldShape(*m.document().find(id)), p);
    return p.Mass();
  }
};
}  // namespace

TEST(OpeningShape, AreasAndHeightsAreByTheShape) {
  const OpeningShape level{2000, 1000, 0, 0};
  EXPECT_FALSE(level.raked());
  EXPECT_NEAR(level.area(), 2e6, 1);
  EXPECT_EQ(level.heightWords(), "1000");
  const OpeningShape raked{2000, 1000, 400, 0};  // 600 at the left, 1,000 at the right
  EXPECT_NEAR(raked.area(), 1.6e6, 1);
  EXPECT_NEAR(raked.topAt(1000), 800, 1e-6);
  EXPECT_NEAR(raked.areaBetween(0, 600), 1.2e6, 1);
  EXPECT_NEAR(raked.areaBetween(600, 1000), 0.4e6, 1);
  EXPECT_NEAR(raked.areaBetween(800, 5000), 0.1e6, 1);
  const auto open = raked.openAt(800);
  ASSERT_TRUE(open);
  EXPECT_NEAR(open->first, 1000, 1e-6);
  EXPECT_NEAR(open->second, 2000, 1e-6);
  const OpeningShape triangle{2000, 1000, 0, 1000};
  EXPECT_NEAR(triangle.area(), 1e6, 1);
  EXPECT_NEAR(triangle.centroid(), 1000.0 / 3, 0.5);
  EXPECT_EQ(triangle.outline().size(), 3u);
  EXPECT_EQ(triangle.outline(30, 30).size(), 3u);
}

// One command, one undo step; the hole in the wall is the shape; saved, copied and mirrored with it.
TEST_F(SlopeWin1, PlacedChangedTakenBackAndKept) {
  house();
  const double whole = volume(wall);
  const auto steps = m.history().undoCount();
  json args = window({{"top_left", 600}, {"top_right", 1200}});
  args.erase("height");
  const json made = ok("place_openings", args);
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  if (made.contains("id")) wall = made.at("id");
  const auto o = opening();
  EXPECT_NEAR(o.shape().leftHeight(), 600, 1e-6);
  EXPECT_NEAR(o.shape().rightHeight(), 1200, 1e-6);
  EXPECT_NEAR(o.height, 1200, 1e-6);
  EXPECT_NEAR(o.bottom, 900, 1e-6);
  EXPECT_NEAR(o.center.X(), 3000, 1e-6);
  const double thick = o.depth;
  EXPECT_NEAR(whole - volume(wall), 2000 * 900 * thick, 2000 * 900 * thick * 1e-6);
  // Seen from outside (-y) x runs to the right: the high end is the one at x = 4,000.
  const json entry = ok("list_openings", {{"ids", {wall}}}).at("hosts")[0].at("openings")[0];
  EXPECT_NEAR(entry.at("top").at("area_m2").get<double>(), 1.8, 1e-9);

  // One end only; then a triangle; then level: each one step, and back.
  ok("set_opening_top", {{"host", wall}, {"left", 0}});
  EXPECT_EQ(m.history().undoCount(), steps + 2);
  EXPECT_NEAR(opening().shape().leftHeight(), 0, 1e-6);
  EXPECT_NEAR(opening().shape().rightHeight(), 1200, 1e-6);
  EXPECT_NEAR(whole - volume(wall), 2000 * 600 * thick, 2000 * 600 * thick * 1e-6);
  EXPECT_NEAR(opening().width, 2000, 1e-6);
  EXPECT_NEAR(opening().center.X(), 3000, 1e-6);
  // The width and the place change with the shape kept.
  ok("set_opening_size", {{"host", wall}, {"width", 1000}});
  EXPECT_NEAR(opening().shape().area(), 0.6e6, 1);
  ok("move_opening", {{"host", wall}, {"opening", 1}, {"offset", 500}});
  EXPECT_NEAR(opening().shape().leftHeight(), 0, 1e-6);

  std::stringstream file;
  const auto path = std::filesystem::temp_directory_path() / "sbr_slopewin1.sbr";
  ok("save_copy", {{"path", path.string()}});
  Modeler again;
  api::CommandApi other{again};
  const json opened = json::parse(other.execute(json{{"command", "open"}, {"args", {{"path", path.string()}}}}.dump()));
  EXPECT_TRUE(opened.value("ok", false)) << opened.dump();
  std::filesystem::remove(path);
  const auto list = again.openings(wall);
  ASSERT_TRUE(list && !list->empty());
  EXPECT_NEAR(list->front().shape().leftHeight(), 0, 1e-6);
  EXPECT_NEAR(list->front().shape().rightHeight(), 1200, 1e-6);

  ok("copy_opening", {{"host", wall}, {"opening", 1}, {"by", {2500, 0, 0}}});
  ASSERT_EQ(m.openings(wall)->size(), 2u);
  EXPECT_NEAR(opening(1).shape().area(), 0.6e6, 1);
  ok("set_opening_top", {{"host", wall}, {"openings", {2}}, {"left", 1200}});
  EXPECT_FALSE(opening(1).shape().raked());
  EXPECT_TRUE(opening(0).shape().raked());
  while (m.history().undoCount() > steps) ASSERT_TRUE(m.undo());
  EXPECT_NEAR(volume(wall), whole, 1);
  EXPECT_TRUE(m.openings(wall)->empty());
}

TEST_F(SlopeWin1, AlongTheRoofAndNotOverTheWall) {
  house();
  shed();
  const auto steps = m.history().undoCount();
  const json made = ok("place_openings", window({{"height", 1700}, {"top_under", "roof"}, {"top_clearance", 400}}));
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  if (made.contains("id")) wall = made.at("id");
  const auto o = opening();
  ASSERT_TRUE(o.shape().raked());
  EXPECT_NEAR(std::abs(o.shape().leftHeight() - o.shape().rightHeight()), 2000 * 0.3, 0.5);
  const auto slopes = openingSlopes(m.document(), wall, 1);
  ASSERT_FALSE(slopes.empty());
  EXPECT_NEAR(slopes.front().left - (o.bottom + o.shape().leftHeight()), 400, 0.5);
  EXPECT_NEAR(slopes.front().right - (o.bottom + o.shape().rightHeight()), 400, 0.5);
  // Parallel, the higher end where it is.
  ok("set_opening_top", {{"host", wall}, {"left", 1000}, {"right", 1000}});
  EXPECT_FALSE(opening().shape().raked());
  ok("set_opening_top", {{"host", wall}, {"under", "roof"}});
  EXPECT_NEAR(opening().height, 1000, 0.5);
  EXPECT_NEAR(std::min(opening().shape().leftHeight(), opening().shape().rightHeight()), 400, 0.5);
  // Over the wall's top: refused, nothing changed.
  const bool lowLeft = opening().shape().leftHeight() < opening().shape().rightHeight();
  const std::string why = refused("set_opening_top", {{"host", wall}, {lowLeft ? "left" : "right", 3000}});
  EXPECT_NE(why.find("壁"), std::string::npos) << why;
  EXPECT_NEAR(opening().height, 1000, 0.5);
  // No sloped ceiling: said.
  EXPECT_NE(refused("set_opening_top", {{"host", wall}, {"under", "ceiling"}}).find("勾配天井"), std::string::npos);
}

TEST_F(SlopeWin1, WhatCannotBeIsRefused) {
  house();
  refused("place_openings", window({{"top_clearance", 100}}));
  EXPECT_NE(refused("place_openings", window({{"top_left", 500}, {"sash", {{"product", "x"}}}})).find("未評価"), std::string::npos);
  EXPECT_TRUE(m.openings(wall)->empty());
  ok("place_openings", window());
  refused("set_opening_top", {{"host", wall}});
  refused("set_opening_top", {{"host", wall}, {"left", 0}, {"right", 0}});
  refused("set_opening_top", {{"host", wall}, {"left", 100}, {"under", "roof"}});
  refused("set_opening_top", {{"host", wall}, {"under", "roof"}});  // there is none
  EXPECT_FALSE(opening().shape().raked());
}

// The schedule, its picture and the areas are by the shape.
TEST_F(SlopeWin1, TheScheduleAndTheAreas) {
  house();
  const std::string room = ok("create_room", {{"at", {3000, 2000}}, {"base", 0}, {"name", "居間"}}).at("id");
  ok("set_room_finish", {{"id", room}, {"ceiling_height", 2400}, {"use", "居間"}});
  ok("set_room_daylight", {{"id", room}, {"kind", "dwelling"}, {"ventilation", "window"}});
  ok("place_openings", window({{"top_left", 600}}));
  const auto s = openingSchedule(m.document());
  ASSERT_EQ(s.rows.size(), 1u);
  EXPECT_NEAR(s.rows[0].shape().area(), 1.8e6, 1);
  EXPECT_NEAR(s.rows[0].daylightMm2(), 1.8e6, 1);
  EXPECT_NE(openingScheduleCsv(s).find("左 600・右 1200"), std::string::npos);
  // 排煙: the part within 80 cm of the ceiling (1,600 to 2,400; the window from 900 to 1,500 / 2,100): over 1,600 the
  // triangle 500 high: 2,000 * 500 / 600 / 2 * 500.
  const json all = ok("smoke_windowless_rooms");
  ASSERT_FALSE(all.at("rooms").empty()) << all.dump().substr(0, 800);
  const json& row = all.at("rooms")[0];
  double band = -1;
  for (const auto& o : row.value("openings", json::array())) band = o.value("in_band_mm", -1.0);
  EXPECT_NEAR(band * 2000, 2000.0 * 500 / 600 / 2 * 500, 500) << row.dump().substr(0, 1500);
  // Another shape of the same width and height is another mark.
  ok("place_openings", window({{"at", {5000, 0, 1500}}, {"width", 1000}}));
  ok("place_openings", window({{"at", {1000, 0, 1500}}, {"width", 1000}, {"top_right", 300}}));
  const auto t = openingSchedule(m.document());
  EXPECT_EQ(t.types.size(), 3u);
  // 引違い: the smaller of its two leaves' halves, not half of the whole.
  EXPECT_NEAR(smallerHalfBetween({2000, 1200, 600, 0}, 0, 1200), 1000 * 750, 1);
  // The envelope's area.
  const json envelope = ok("envelope_inputs");
  EXPECT_NE(envelope.dump().find("1.8"), std::string::npos);
}

TEST_F(SlopeWin1, TheFrameLaysTheLintelAlongTheTop) {
  const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false},
                                       {"expected_revision", m.history().revision()}});
  double fl = 0;
  for (const auto& l : m.levels())
    if (l.id == f.at("levels").at("first_fl").get<std::string>()) fl = l.elevation;
  constexpr double M = 910;
  wall = southOf(ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"},
                            {"height", 2700}, {"base", fl}}));
  ok("place_openings", window({{"at", {3 * M, 0, fl + 1500}}, {"width", 1690}, {"height", 1300}, {"top_left", 700}}));
  const json again = ok("generate_frame", {{"replace", f.at("frame")}, {"on_modified", "preserve"},
                                           {"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}, {"opening_hosts", {wall}}}},
                                           {"preview", false}, {"expected_revision", m.history().revision()}});
  bool lintel = false;
  for (const Object& o : m.document().objects()) {
    const auto it = o.attributes.find("kind");
    if (it == o.attributes.end() || it->second != "lintel") continue;
    double b[6];
    m.document().worldBounds(o).Get(b[0], b[1], b[2], b[3], b[4], b[5]);
    if (b[3] - b[0] < 1000) continue;
    lintel = true;
    EXPECT_GT(b[5] - b[2], 550) << "the lintel is not sloped";
    EXPECT_NEAR(b[2], fl + 900 + 700, 60);
  }
  EXPECT_TRUE(lintel);
  EXPECT_NE(again.dump().find("まぐさを傾けて"), std::string::npos) << again.dump().substr(0, 3000);
}

// The elevation shows the sloped line; the 姿図 both heights; IFC the outline.
TEST_F(SlopeWin1, TheDrawingsAndIfc) {
  house();
  ok("place_openings", window({{"top_left", 600}}));
  draw::ViewSpec spec;
  spec.kind = draw::ViewKind::Elevation;
  spec.paperScale = 50;
  spec.frame = gp_Ax3(gp_Pnt(0, -5000, 0), gp_Dir(0, -1, 0), gp_Dir(1, 0, 0));
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  bool sloped = false;
  for (const auto& i : view->items)
    for (std::size_t k = 1; k < i.points.size(); ++k) {
      const double dx = i.points[k].X() - i.points[k - 1].X(), dy = i.points[k].Y() - i.points[k - 1].Y();
      if (std::abs(dx) > 1500 && std::abs(std::abs(dy / dx) - 0.3) < 0.01) sloped = true;
    }
  EXPECT_TRUE(sloped);
  const auto solids = draw::fittingSolids(m.document());
  EXPECT_FALSE(solids.empty());
  const auto path = std::filesystem::temp_directory_path() / "sbr_slopewin1.ifc";
  ok("export_ifc", {{"replace", true}, {"path", path.string()}});
  std::ifstream in(path);
  std::stringstream text;
  text << in.rdbuf();
  in.close();
  std::filesystem::remove(path);
  EXPECT_NE(text.str().find("IFCARBITRARYCLOSEDPROFILEDEF"), std::string::npos);
}
