// Lane wallframe (M-6, docs/lanes/wallframe.md): the timber frame made from the walls drawn (generate_frame
// {from_walls}): no grid drawn, the grid, the plans, the columns at the interior walls' corners / T / crosses / free ends,
// the sills, the openings and the second storey's columns over a room (on the beam) are read from the walls, and the
// frame is made by the same generator. Then add_bearing_wall puts bearing walls in until the wall quantity is enough and
// check_structure has no fail - all by commands. Small houses drawn here, not the examples.
#include <gtest/gtest.h>

#include <cstdlib>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/BearingWall.h"
#include "sbr/WallFrame.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
constexpr double FL1 = 600, FL2 = 3500, PLATE = 6200;

struct WallFrame : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  ObjectId south1, north1, west1, east1, x4, y3, stub, east2, x3up;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2500);
    return r.value("result", json::object());
  }
  void debug(const json& j) {
    if (const char* f = std::getenv("SBR_WF_DEBUG")) std::ofstream(f, std::ios::app) << j.dump(1) << "\n";
  }
  ObjectId wall(json points, double base, double height, const char* type = "interior_board", int index = 0) {
    return ok("create_wall", {{"points", points}, {"type", type}, {"base", base}, {"height", height}}).at("ids")[index];
  }
  // A two-storey house drawn with walls only (no grid, no frame): the first storey 6 x 4 bays with a window in the
  // south wall (X2〜X3), an interior wall on X4 (x = 3M, a door in it), one on Y3 (y = 2M) from the west wall to X4, and a
  // stub on X6 (x = 5M) from the south wall to y = 2M (a free end); the second storey the west 4 x 4 bays, its east
  // wall on X5 (x = 4M) over a room of the first (no wall under it), and an interior wall on X3 (x = 2M).
  void house() {
    const json outer = ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                          {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
    west1 = outer.at("ids")[0], north1 = outer.at("ids")[1], east1 = outer.at("ids")[2], south1 = outer.at("ids")[3];
    ok("place_openings", {{"host", south1}, {"face_normal", {0, -1, 0}}, {"at", {1.5 * M, 0, FL1 + 800 + 550}},
                          {"width", 780}, {"height", 1100}, {"sill", 800}});
    x4 = wall(json::array({{3 * M, 0}, {3 * M, 4 * M}}), FL1, FL2 - FL1);
    ok("place_openings", {{"host", x4}, {"face_normal", {1, 0, 0}}, {"at", {3 * M, 3.5 * M, FL1 + 1000}},
                          {"width", 700}, {"height", 2000}, {"sill", 0}});
    y3 = wall(json::array({{0, 2 * M}, {3 * M, 2 * M}}), FL1, FL2 - FL1);
    stub = wall(json::array({{5 * M, 0}, {5 * M, 2 * M}}), FL1, FL2 - FL1);
    const json up = ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {4 * M, 4 * M}, {4 * M, 0}, {0, 0}})},
                                       {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
    east2 = up.at("ids")[2];
    x3up = wall(json::array({{2 * M, 0}, {2 * M, 4 * M}}), FL2, PLATE - FL2);
  }
  // the roofs, as the examples draw them before the frame: a 切妻 over the second storey, a 片流れ over the first cut
  // by the second storey (the 下屋). With no roof drawn the generator makes the 下屋 as a rough lean-to whose beams run
  // into the second storey's wall (as from a grid: docs/lanes/wallframe.md §7).
  void roofs() {
    ok("create_roof", {{"outline", json::array({{0, 0}, {4 * M, 0}, {4 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                       {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
    const json low = ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "shed"},
                                        {"height", FL2}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"fall", {1, 0}}});
    ok("cut_roof_by_upper_storey", {{"id", low.at("id")}});
  }
  json make(json args = {{"from_walls", true}}) {
    const json preview = ok("generate_frame", args);
    args["preview"] = false;
    args["expected_revision"] = preview.value("revision", -1);
    return ok("generate_frame", args);
  }
  struct Column {
    double x, y, z0, z1;
    std::string kind;
  };
  std::vector<Column> columns() {
    std::vector<Column> out;
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind");
      if (k == o.attributes.end() || (k->second != "column" && k->second != "through_column")) continue;
      double a, b, c, d, e, f;
      m.document().worldBounds(o).Get(a, b, c, d, e, f);
      out.push_back({(a + d) / 2, (b + e) / 2, c, f, k->second});
    }
    return out;
  }
  int columnsAt(double x, double y, double z) {
    int n = 0;
    for (const auto& c : columns())
      if (std::abs(c.x - x) < 2 && std::abs(c.y - y) < 2 && z > c.z0 && z < c.z1) ++n;
    return n;
  }
  int count(const std::string& kind) {
    int n = 0;
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind");
      if (k != o.attributes.end() && k->second == kind) ++n;
    }
    return n;
  }
  std::map<std::string, int> fails() {
    std::map<std::string, int> out;
    const json s = ok("check_structure");
    for (const auto& r : s.at("checks"))
      if (r.at("status") == "fail") {
        ++out[r.at("rule").get<std::string>()];
        json keys = json::array();
        for (const auto& t : r.value("targets", json::array()))
          if (const Object* o = m.document().find(t.get<std::string>()))
            keys.push_back((o->attributes.count("frame_key") ? o->attributes.at("frame_key") : o->name));
        debug({{"rule", r.at("rule")}, {"keys", keys}});
      }
    return out;
  }
  json row(const std::string& floor, const std::string& direction) {
    const json q = ok("check_wall_quantity");
    for (const auto& r : q.at("rows"))
      if (r.at("floor") == floor && r.at("direction") == direction) return r;
    return json();
  }
};
bool listed(const json& list, const std::string& name) {
  for (const auto& v : list)
    if ((v.is_string() && v == name) || (v.is_object() && v.value("at", std::string()) == name)) return true;
  return false;
}
}  // namespace

// The frame from the walls: the grid read from them (910), the plans, the columns at the interior corners / T / free
// end, the second storey's east wall over a room (its columns on the beam, none under them in the room), the sills
// under the interior walls, the openings framed; the preview changes nothing; one undo step takes it all away.
TEST_F(WallFrame, MakesTheFrameFromTheWallsDrawn) {
  house();
  const auto before = m.document().objects().size();
  const json preview = ok("generate_frame", {{"from_walls", true}});
  EXPECT_EQ(m.document().objects().size(), before);  // preview: nothing changed
  ASSERT_TRUE(preview.contains("from_walls")) << preview.dump().substr(0, 1500);
  const json& r = preview.at("from_walls");
  debug(r);
  EXPECT_EQ(r.at("grid").at("from"), "walls");
  EXPECT_EQ(r.at("grid").at("module"), 910);
  EXPECT_EQ(r.at("storeys"), 2);
  EXPECT_EQ(r.at("first_floor"), json({{"x", {0, 6}}, {"y", {0, 4}}}));
  EXPECT_EQ(r.at("second_floor"), json({{"x", {0, 4}}, {"y", {0, 4}}}));
  EXPECT_EQ(r.at("axes").at("x").size(), 7u);  // X1..X7 at 0..6M (the walls' lines and the fill)
  EXPECT_EQ(r.at("axes").at("y").size(), 5u);
  // the interior walls' columns: Y3 meets X4 (a T), the stub's free end at X6/Y3; the second storey's X3 wall meets
  // the outline only (the generator's columns)
  EXPECT_TRUE(listed(r.at("columns"), "X4/Y3")) << r.at("columns").dump();
  EXPECT_TRUE(listed(r.at("columns"), "X6/Y3")) << r.at("columns").dump();
  // the second storey's east wall (X5) stands over a room: its inner points stand on the beam
  for (const char* p : {"X5/Y2", "X5/Y3", "X5/Y4"}) EXPECT_TRUE(listed(r.at("upper_columns_on_beams"), p)) << p;
  EXPECT_FALSE(r.at("upper_walls_over_rooms").empty());
  // every wall read, with its place
  int outline = 0, interior = 0;
  for (const auto& w : r.at("walls")) (w.at("place") == "outline" ? outline : interior)++;
  EXPECT_EQ(outline, 8);   // 4 + 4
  EXPECT_EQ(interior, 4);  // X4, Y3, the stub, the second storey's X3
  // the inputs: sills under the first storey's interior walls, the openings
  const json& in = r.at("inputs");
  EXPECT_EQ(in.at("interior_sills").size(), 3u) << in.at("interior_sills").dump();
  EXPECT_EQ(in.at("opening_hosts").size(), 2u);
  EXPECT_TRUE(in.at("omit_columns_in_openings").get<bool>());

  const auto revision = m.history().revision();
  const json made = make();
  EXPECT_FALSE(made.value("frame", std::string()).empty());
  // the members on each wall
  bool southHasLintel = false;
  for (const auto& w : made.at("from_walls").at("members"))
    if (w.at("wall") == south1) southHasLintel = w.at("members").value("lintel", 0) == 1 && w.at("members").value("window_sill", 0) == 1;
  EXPECT_TRUE(southHasLintel) << made.at("from_walls").at("members").dump();
  // columns: the T and the free end in the first storey; none in the room under the second storey's east wall, whose
  // column stands on the beam
  const double mid1 = FL1 + 1000, mid2 = FL2 + 1000;
  EXPECT_EQ(columnsAt(3 * M, 2 * M, mid1), 1);
  EXPECT_EQ(columnsAt(5 * M, 2 * M, mid1), 1);
  EXPECT_EQ(columnsAt(4 * M, 2 * M, mid1), 0);
  EXPECT_EQ(columnsAt(4 * M, 2 * M, mid2), 1);
  EXPECT_EQ(columnsAt(4 * M, 0, mid1), 1);  // the second storey's corner over the first storey's outline
  // no column in the door of X4 (3.5M) nor in the window
  EXPECT_EQ(columnsAt(3 * M, 3.5 * M, mid1), 0);
  EXPECT_GT(count("stud"), 0);
  EXPECT_GT(count("sill"), 0);
  EXPECT_GT(count("lintel"), 1);
  // the read-back
  const json back = ok("frame_from_walls");
  ASSERT_EQ(back.at("frames").size(), 1u);
  EXPECT_FALSE(back.at("frames")[0].at("stale").get<bool>()) << back.at("frames")[0].dump().substr(0, 800);
  // one undo step
  ok("undo");
  EXPECT_EQ(m.history().revision() <= revision + 1, true);
  EXPECT_EQ(count("column") + count("through_column"), 0);
}

// From walls only to a frame that stands: bearing walls put in by add_bearing_wall one by one (where the wall quantity
// is short), the joints of the long members chosen (set_frame_joints) - all by commands - until the wall quantity is
// enough in each storey and direction and check_structure has no fail.
TEST_F(WallFrame, FromWallsOnlyToAFrameThatStands) {
  house();
  roofs();
  const json made = make();
  // the 布基礎 from the frame (by command; add_bearing_wall makes it again with each new sill)
  const json fp = ok("generate_foundation", {{"inputs", {{"frame", made.at("frame")}}}});
  ok("generate_foundation", {{"inputs", {{"frame", made.at("frame")}}}, {"preview", false}, {"expected_revision", fp.at("revision")}});
  json given{{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
             {"input_basis", "計算テストの仮想入力（実建物ではない）"},
             {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 19.87}, {"weight_kn", 40}, {"wind_x_m2", 10}, {"wind_y_m2", 10},
                          {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}},
                         {{"id", "2"}, {"name", "2階"}, {"area_m2", 13.25}, {"weight_kn", 20}, {"wind_x_m2", 6}, {"wind_y_m2", 6},
                          {"walls_complete", true}, {"plan", {{"x", {0, 4 * M}}, {"y", {0, 4 * M}}}}}}}};
  ok("set_wall_calculation", {{"inputs", given}});
  json roles = json::object();
  for (const char* r : {"sill", "floor_girder", "rim_beam", "floor_beam", "eave_beam", "roof_beam", "purlin", "ridge", "lintel", "window_sill"})
    roles[r] = {{"spec", "koshikake_kama_bolt"}};
  ok("set_frame_joints", {{"input", {{"roles", roles}}}});
  // the second storey's outline walls (found by the choices)
  std::vector<ObjectId> upperX, upperY;
  for (const auto& o : m.document().objects()) {
    if (!o.attributes.count("kind") || o.attributes.at("kind") != "wall") continue;
    double a, b, c, d, e, f;
    m.document().worldBounds(o).Get(a, b, c, d, e, f);
    if (c < FL2 - 1) continue;
    if (std::abs(d - a) > std::abs(e - b) && (std::abs(b) < 200 || std::abs(e - 4 * M) < 200)) upperX.push_back(o.id);
    if (std::abs(e - b) > std::abs(d - a) && (std::abs(a) < 200 || std::abs(d - 4 * M) < 200)) upperY.push_back(o.id);
  }
  int put = 0, refused = 0;
  const auto balanced = [&](const std::string& floor, const std::string& dir) {
    const json q = ok("check_wall_quantity");
    for (const auto& r : q.value("quarter_balance", json::array()))
      if (r.at("floor") == floor && r.at("direction") == dir) return r.at("status") == "pass";
    return false;
  };
  // round robin over the walls of a direction (both sides), each wall's intervals from its ends inward
  const auto fill = [&](const std::string& floor, const std::string& dir, const std::vector<ObjectId>& on) {
    std::vector<std::vector<json>> lists;
    for (const auto& w : on) {
      std::vector<json> ivs;
      const json choices = construction::bearingWallChoices(m, {w});
      if (choices.contains("problem")) debug(choices);
      for (const auto& iv : choices.at("intervals"))
        if (!iv.contains("blocked") && !iv.contains("taken")) ivs.push_back(iv.at("args"));
      std::vector<json> order;
      for (std::size_t i = 0, j = ivs.size(); i < j; ++i) {
        order.push_back(ivs[i]);
        if (--j > i) order.push_back(ivs[j]);
      }
      lists.push_back(order);
    }
    for (std::size_t k = 0;; ++k) {
      bool any = false;
      for (auto& list : lists) {
        if (k >= list.size()) continue;
        any = true;
        if (row(floor, dir).at("status") == "pass" && balanced(floor, dir)) return;
        json args = list[k];
        args["kind"] = "brace_cross_45x90";
        args["verified"] = true;
        const json preview = ok("add_bearing_wall", args);
        if (preview.value("status", std::string()) != "ok") {
          ++refused;
          debug(preview.value("refused", json()));
          continue;
        }
        args["preview"] = false;
        args["expected_revision"] = preview.at("revision");
        ok("add_bearing_wall", args);
        ++put;
      }
      if (!any) return;
    }
  };
  fill("1", "X", {south1, north1});
  fill("1", "Y", {west1, east1});
  fill("2", "X", upperX);
  fill("2", "Y", upperY);
  EXPECT_GT(put, 3);
  for (const auto& [f, d] : std::vector<std::pair<std::string, std::string>>{{"1", "X"}, {"1", "Y"}, {"2", "X"}, {"2", "Y"}})
    EXPECT_EQ(row(f, d).at("status"), "pass") << f << d << row(f, d).dump().substr(0, 600);
  const auto f = fails();
  EXPECT_TRUE(f.empty()) << json(f).dump();
  const json s = ok("check_structure");
  debug(s.value("verdict", json()));
}

// One storey, an L of walls with no grid: the L is read (first_floor's rectangles), its walls framed.
TEST_F(WallFrame, OneStoreyL) {
  ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {3 * M, 4 * M}, {3 * M, 2 * M}, {6 * M, 2 * M}, {6 * M, 0}, {0, 0}})},
                     {"type", "exterior_siding"}, {"base", FL1}, {"height", 2700}});
  const json made = make();
  const json& r = made.at("from_walls");
  EXPECT_EQ(r.at("storeys"), 1);
  ASSERT_TRUE(r.at("first_floor").contains("rectangles")) << r.at("first_floor").dump();
  // the concave corner X4/Y3 has a column
  EXPECT_EQ(columnsAt(3 * M, 2 * M, FL1 + 1000), 1);
  EXPECT_EQ(columnsAt(5 * M, 3 * M, FL1 + 1000), 0);  // outside the L
}

// An existing grid is used as it is when the walls stand on its lines; walls off the module make a line of their own
// (secondary when it carries no outline).
TEST_F(WallFrame, UsesTheGridWhenTheWallsStandOnIt) {
  ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", json::array({M, M, M, M})}, {"y_spacings", json::array({M, M, M})}});
  ok("create_wall", {{"points", json::array({{0, 0}, {0, 3 * M}, {4 * M, 3 * M}, {4 * M, 0}, {0, 0}})},
                     {"type", "exterior_siding"}, {"base", FL1}, {"height", 2700}});
  const json r = ok("generate_frame", {{"from_walls", true}});
  EXPECT_EQ(r.at("from_walls").at("grid").at("from"), "grid") << r.at("from_walls").at("grid").dump();
  // a wall off the grid: read from the walls instead, told
  wall(json::array({{1.5 * M, 0}, {1.5 * M, 3 * M}}), FL1, 2700);
  const json again = ok("generate_frame", {{"from_walls", true}});
  EXPECT_EQ(again.at("from_walls").at("grid").at("from"), "walls");
  bool secondary = false;
  for (const auto& a : again.at("from_walls").at("axes").at("x"))
    if (std::abs(a.at("at").get<double>() - 1.5 * M) < 1) secondary = a.at("secondary").get<bool>();
  EXPECT_TRUE(secondary);
}

// What does not make a frame is refused with the reason and the fix; nothing changes.
TEST_F(WallFrame, RefusesWallsThatDoNotClose) {
  ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}})},  // three sides
                     {"type", "exterior_siding"}, {"base", FL1}, {"height", 2700}});
  const json r = run("generate_frame", {{"from_walls", true}});
  EXPECT_FALSE(r.value("ok", true));
  EXPECT_NE(r.value("error", std::string()).find("閉じていません"), std::string::npos) << r.dump();
  EXPECT_NE(r.value("error", std::string()).find("直し方"), std::string::npos);
  // a second storey wholly off the first (lane upperfree: an L and an overhang are made, test_upperfree.cpp)
  Modeler other;
  api::CommandApi otherApi{other};
  const auto call = [&](const std::string& c, json a) {
    return json::parse(otherApi.execute(json{{"command", c}, {"args", a}}.dump()));
  };
  call("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                       {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
  call("create_wall", {{"points", json::array({{6 * M, 0}, {6 * M, 4 * M}, {8 * M, 4 * M}, {8 * M, 0}, {6 * M, 0}})},
                       {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
  const json l = call("generate_frame", {{"from_walls", true}});
  EXPECT_FALSE(l.value("ok", true));
  EXPECT_NE(l.value("error", std::string()).find("1 階がありません"), std::string::npos) << l.dump();
}

// The inputs given beside from_walls win; frame_from_walls tells when the walls changed since.
TEST_F(WallFrame, GivenInputsWinAndStaleIsTold) {
  house();
  const json made = make({{"from_walls", true}, {"inputs", json::object({{"roof", "shed"}})}});
  EXPECT_EQ(made.at("from_walls").at("inputs").at("roof"), "shed");
  EXPECT_EQ(made.at("from_walls").at("inputs_given"), json::array({"roof"}));
  // a new interior wall: the walls no longer read as they did
  wall(json::array({{3 * M, 2 * M}, {6 * M, 2 * M}}), FL1, FL2 - FL1);
  const json back = ok("frame_from_walls");
  ASSERT_EQ(back.at("frames").size(), 1u);
  EXPECT_TRUE(back.at("frames")[0].at("stale").get<bool>());
  // made again from the walls, replacing the frame
  const json again = make({{"from_walls", true}, {"replace", made.at("frame")}, {"on_modified", "preserve"}});
  EXPECT_FALSE(ok("frame_from_walls").at("frames")[0].at("stale").get<bool>());
  EXPECT_EQ(columnsAt(5 * M, 2 * M, FL1 + 1000), 1);  // the stub's end and the new wall: a T
}

// The beams carrying a second storey's column over a room are sized from the table when the timber is known
// (check_upper_column_beams), else 要確認.
TEST_F(WallFrame, SizesTheBeamsUnderUpperColumnsOrAsks) {
  house();
  const json r = ok("generate_frame", {{"from_walls", true}});
  bool asked = false;
  for (const auto& b : r.at("from_walls").value("beams", json::array())) asked = asked || b.at("status") == "要確認";
  EXPECT_TRUE(asked) << r.at("from_walls").value("beams", json()).dump().substr(0, 1500);
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "visual/beimatsu/ko2"}}}}}});
  const json sized = ok("generate_frame", {{"from_walls", true}});
  const json beams = sized.at("from_walls").value("beams", json::array());
  debug(beams);
  ASSERT_FALSE(beams.empty());
  for (const auto& b : beams) EXPECT_TRUE(b.at("status") == "chosen" || b.at("status") == "要確認") << b.dump();
}

// Lane guide2 (docs/lanes/guide2.md, 3 回目): a window moved with its columns leaves a frame made from the walls in step with
// them (no 「架構を壁に合わせる」 to press); one column that could not give way, and it says so still.
TEST_F(WallFrame, AWindowMovedWithItsColumnsLeavesTheFrameInStepWithTheWalls) {
  house();
  roofs();
  make();
  const auto stale = [&] { return ok("frame_from_walls").at("frames").at(0).value("stale", true); };
  ASSERT_FALSE(stale());
  int moved = 0;
  for (const double by : {455.0, M, 1.5 * M, 2.5 * M, -300.0}) {
    const json r = run("move_opening", {{"host", south1}, {"opening", 1}, {"by", {by, 0, 0}}});
    if (!r.value("ok", false)) continue;
    ++moved;
    bool inTheWay = false;
    for (const auto& s : r["result"].value("frame_followed", json::object()).value("stays", json::array())) inTheWay |= s.value("in_the_opening", false);
    if (!inTheWay) {
      EXPECT_FALSE(stale()) << by << " " << r["result"].dump().substr(0, 1500);
    }
    ok("undo");
    EXPECT_FALSE(stale());
  }
  EXPECT_GE(moved, 3);
}
