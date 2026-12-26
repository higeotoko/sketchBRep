// Lane baywindow (docs/lanes/baywindow.md, docs/428 §4 の 5): a bay window (出窓) on a window opening of a wall, as one
// object; how it counts (昭和61年 住指発第115号 1(10) イ・ロ・ハ; 神奈川県建築基準法取扱基準 p34-35 1-2-10 (1)-(5), p57 2-2-6,
// read 2026-12-06): the floor area and the building area, the rows of the permit stages, the drawings; one undo step.
#include <gtest/gtest.h>

#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>

#include "sbr/OpeningSymbols.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/BayWindow.h"
#include "sbr/doc/Modeler.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct BayWindows : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string south;
  double wallHalf = 0;  // from the wall's outer face back to its line (壁芯, y = 0)
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  // GL 0, 1FL 600; the outer walls of 6 x 4 bays (drawn clockwise: west, north, east, south), a window 1650 x 1100 with
  // its foot 800 above the floor in the middle of the south wall.
  void house(double sill = 800, double width = 1650, double height = 1100) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
    const json w = ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                      {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
    south = w.at("ids")[3];
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {3 * M, 0, 600 + sill + height / 2}},
                          {"width", width}, {"height", height}, {"sill", sill}});
    ok("set_opening_fittings", {{"host", south}, {"fitting", {{"type", "sliding_double"}}}});
    const auto openings = Modeler::openingsIn(m.document(), south);
    wallHalf = -openings->front().center.Y();  // the opening's middle is on the outer face
  }
  double building() { return ok("area_table").at("building_area").get<double>() * 1e6; }
  double floor() { return ok("area_table").at("total_legal_floor").get<double>() * 1e6; }
  json bay(const std::string& id) {
    const json all = ok("bay_windows");  // kept: a range-for over a temporary's member would dangle
    for (const auto& b : all.at("bay_windows"))
      if (b.at("id") == id) return b;
    return json();
  }
  json row(int stage, const std::string& item) {
    const json all = ok("permit_checks", {{"stage", stage}});
    for (const auto& r : all.at("rows"))
      if (r.at("item") == item) return r;
    return json();
  }
};
bool has(const json& text, const std::string& what) { return text.get<std::string>().find(what) != std::string::npos; }
}  // namespace

// The three conditions of 住指発第115号 1(10) met: in neither area; the values it met are told.
TEST_F(BayWindows, ABoxBayThatMeetsTheNoticeIsNotCounted) {
  house();
  const double floor0 = floor(), building0 = building();
  const auto steps = m.history().undoCount();
  const json made = ok("make_bay_window", {{"host", south}, {"opening", 1}, {"room_ceiling", 2400}});
  EXPECT_EQ(made.at("bay_window").at("id"), made.at("id"));  // read from freed memory before lane robust1
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  const json b = bay(made.at("id"));
  ASSERT_TRUE(b.is_object());
  EXPECT_EQ(b.at("shape"), "box");
  EXPECT_NEAR(b.at("depth").get<double>(), 400, 1e-9);
  EXPECT_NEAR(b.at("outer_width").get<double>(), 1650 + 2 * 90, 1e-6);
  ASSERT_EQ(b.at("windows").size(), 1u);  // a box: the front alone, its sides walls
  EXPECT_EQ(b.at("windows")[0].at("face"), "front");
  EXPECT_TRUE(b.at("windows")[0].at("drawn_by_opening").get<bool>());
  const json& j = b.at("judgement");
  EXPECT_NEAR(j.at("h").get<double>(), 800, 1e-6);   // (1): the base's top, from the floor
  EXPECT_NEAR(j.at("d").get<double>(), 400, 1e-6);
  // (2): the outline's vertical projection: 1830 wide, from the roof's top at the wall (ceiling + 40 + 150) down to the
  // base's underside (- 100): 1100 + 290 = 1390 high. The front window 1650 x 1100.
  EXPECT_NEAR(j.at("face_m2").get<double>(), 1830.0 * 1390.0 / 1e6, 1e-6);
  EXPECT_NEAR(j.at("window_m2").get<double>(), 1650.0 * 1100.0 / 1e6, 1e-6);
  EXPECT_TRUE(j.at("height_ok").get<bool>());
  EXPECT_TRUE(j.at("depth_ok").get<bool>());
  EXPECT_TRUE(j.at("window_ok").get<bool>());
  EXPECT_TRUE(j.at("ceiling_ok").get<bool>());  // 1FL+1900 under the room's 2400
  EXPECT_FALSE(j.at("counted").get<bool>());
  EXPECT_EQ(j.at("state"), "入れない");
  EXPECT_NEAR(floor(), floor0, 1.0);
  EXPECT_NEAR(building(), building0, 1.0);
  // The rows of the stages.
  const std::string name = b.at("name");
  const json r3 = row(3, name + " の床面積");
  EXPECT_EQ(r3.at("state"), "入れない");
  EXPECT_TRUE(has(r3.at("details"), "住指発第115号"));
  EXPECT_TRUE(has(r3.at("details"), "h = 800"));
  EXPECT_TRUE(has(r3.at("details"), "d = 400"));
  EXPECT_TRUE(has(r3.at("details"), "神奈川県 建築基準法取扱基準"));
  EXPECT_TRUE(row(4, name + "（採光）").is_object());
  EXPECT_EQ(row(6, name + " の屋根・建築面積").at("state"), "入れない");
  EXPECT_EQ(row(9, name + "（外皮）").at("state"), "未評価");
  EXPECT_TRUE(has(row(10, name + "（立面・延焼・外壁後退）").at("details"), "法54条"));
  // The area table's note for the 求積図.
  const json table = ok("area_table");
  ASSERT_TRUE(table.contains("bay_windows"));
  EXPECT_TRUE(has(table.at("bay_windows")[0].at("note"), "イ h=800≧300、ロ d=400＜500、ハ 窓/見付け="));
  // It stands outside the wall: 400 out from its outer face, the base under the opening's foot, the roof over it.
  const Object* o = m.document().find(made.at("id").get<std::string>());
  ASSERT_NE(o, nullptr);
  const Bnd_Box box = m.document().worldBounds(*o);
  EXPECT_NEAR(box.CornerMin().Y(), -wallHalf - 400 - 50, 1.0);  // the roof hangs 50 over the front
  EXPECT_NEAR(box.CornerMax().Y(), -wallHalf, 1.0);
  EXPECT_NEAR(box.CornerMin().Z(), 600 + 800 - 100, 1.0);
  EXPECT_NEAR(box.CornerMax().Z(), 600 + 800 + 1100 + 40 + 150, 1.0);
  // One undo step.
  ok("undo");
  EXPECT_TRUE(ok("bay_windows").at("bay_windows").empty());
}

// Each condition missed: all of it (within the walls' centre lines) in the floor area and the building area.
TEST_F(BayWindows, MissingAConditionCountsAsFloorAndBuildingArea) {
  house();
  const double floor0 = floor(), building0 = building();
  const json made = ok("make_bay_window", {{"host", south}, {"opening", 1}, {"room_ceiling", 2400}});
  std::string id = made.at("id");
  const auto counted = [&](double depth) { return (1650.0 + 90.0) * (wallHalf + depth - 45.0); };
  // ロ: 500 out is not "under 50 cm".
  id = ok("change_bay_window", {{"id", id}, {"depth", 500}}).at("id");
  EXPECT_FALSE(bay(id).at("judgement").at("depth_ok").get<bool>());
  EXPECT_NEAR(floor() - floor0, counted(500), 2.0);
  EXPECT_NEAR(building() - building0, counted(500), 2.0);
  EXPECT_EQ(row(3, bay(id).at("name").get<std::string>() + " の床面積").at("state"), "入れる");
  EXPECT_EQ(row(6, bay(id).at("name").get<std::string>() + " の屋根・建築面積").at("state"), "入れる");
  EXPECT_TRUE(has(bay(id).at("judgement").at("note"), "d=500≧500"));
  // 499: under.
  id = ok("change_bay_window", {{"id", id}, {"depth", 499}}).at("id");
  EXPECT_TRUE(bay(id).at("judgement").at("depth_ok").get<bool>());
  EXPECT_NEAR(floor(), floor0, 1.0);
  // ハ: the front window half as high: 1650 x 500 against 1830 x 1390 (under 1/2).
  id = ok("change_bay_window", {{"id", id}, {"depth", 400}, {"front", {{"height", 500}}}}).at("id");
  EXPECT_FALSE(bay(id).at("judgement").at("window_ok").get<bool>());
  EXPECT_NEAR(floor() - floor0, counted(400), 2.0);
  id = ok("change_bay_window", {{"id", id}, {"front", {{"height", 0}}}}).at("id");
  EXPECT_NEAR(floor(), floor0, 1.0);
  // (3): its ceiling at the room's ceiling or over it.
  id = ok("change_bay_window", {{"id", id}, {"room_ceiling", 1900}}).at("id");
  EXPECT_FALSE(bay(id).at("judgement").at("ceiling_ok").get<bool>());
  EXPECT_NEAR(floor() - floor0, counted(400), 2.0);
  id = ok("change_bay_window", {{"id", id}, {"room_ceiling", 2400}}).at("id");
  // (3): one with the building's roof (no lean-to of its own).
  id = ok("change_bay_window", {{"id", id}, {"roof", "integrated"}}).at("id");
  EXPECT_FALSE(bay(id).at("judgement").at("roof_ok").get<bool>());
  EXPECT_NEAR(building() - building0, counted(400), 2.0);
  id = ok("change_bay_window", {{"id", id}, {"roof", "flat"}}).at("id");
  EXPECT_NEAR(building(), building0, 1.0);
  // (5): a cupboard under it.
  id = ok("change_bay_window", {{"id", id}, {"under", "storage"}}).at("id");
  EXPECT_FALSE(bay(id).at("judgement").at("under_ok").get<bool>());
  EXPECT_NEAR(floor() - floor0, counted(400), 2.0);
  id = ok("change_bay_window", {{"id", id}, {"under", "open"}}).at("id");
  // (4): a shelf of its own 500 wide at the left: that part alone.
  id = ok("change_bay_window", {{"id", id}, {"shelf", {{"width", 500}, {"side", "left"}}}, {"front", {{"width", 1100}}}}).at("id");
  EXPECT_EQ(bay(id).at("judgement").at("state"), "一部入れる");
  EXPECT_NEAR(floor() - floor0, 500.0 * (wallHalf + 400 - 45.0), 2.0);
  EXPECT_NEAR(building() - building0, 500.0 * (wallHalf + 400 - 45.0), 2.0);
  // The room's ceiling not known: told (要確認), not counted, not passed in silence.
  id = ok("change_bay_window", {{"id", id}, {"shelf", 0}, {"front", {{"width", 0}}}, {"room_ceiling", nullptr}}).at("id");
  const json unknown = bay(id);
  EXPECT_TRUE(unknown.at("judgement").at("ceiling_ok").is_null());
  EXPECT_EQ(unknown.at("judgement").at("state"), "要確認");
  EXPECT_TRUE(row(3, unknown.at("name").get<std::string>() + " の床面積").at("attention").get<bool>());
}

// イ: a base under 30 cm above the floor counts.
TEST_F(BayWindows, ALowBaseCounts) {
  house(250);
  const double floor0 = floor();
  const json made = ok("make_bay_window", {{"host", south}, {"opening", 1}, {"room_ceiling", 2400}});
  const json b = bay(made.at("id"));
  EXPECT_FALSE(b.at("judgement").at("height_ok").get<bool>());
  EXPECT_TRUE(b.at("judgement").at("counted").get<bool>());
  EXPECT_GT(floor() - floor0, 1e5);
  EXPECT_TRUE(has(b.at("judgement").at("note"), "h=250＜300"));
}

// The shapes: a trapezoid's and a triangle's sides are windows, seen square to the wall (鉛直投影, 図1-40).
TEST_F(BayWindows, TrapezoidAndTriangle) {
  house();
  const json t = ok("make_bay_window", {{"host", south}, {"opening", 1}, {"shape", "trapezoid"}, {"room_ceiling", 2400}});
  const json tb = bay(t.at("id"));
  ASSERT_EQ(tb.at("windows").size(), 3u);
  double projected = 0;
  for (const auto& w : tb.at("windows")) projected += w.at("projected_width").get<double>();
  EXPECT_GT(projected, 1650.0 * 0.9);  // the three faces together: the opening's width less the corners
  EXPECT_LE(projected, 1650.0 + 1e-6);
  EXPECT_FALSE(tb.at("judgement").at("counted").get<bool>());
  EXPECT_TRUE(tb.at("problems").empty());
  ok("undo");
  const json g = ok("make_bay_window", {{"host", south}, {"opening", 1}, {"shape", "triangle"}, {"room_ceiling", 2400}});
  const json gb = bay(g.at("id"));
  ASSERT_EQ(gb.at("windows").size(), 2u);
  EXPECT_EQ(gb.at("windows")[0].at("face"), "right");
  EXPECT_FALSE(gb.at("judgement").at("counted").get<bool>());
  // A triangle has no front: the wall opening's fitting is not drawn at all; the bay draws its own glass.
  draw::SymbolOptions symbols;
  symbols.z = 600 + 800 + 500;
  EXPECT_TRUE(draw::openingSymbols(m.document(), symbols).empty());
  std::size_t glass = 0;
  for (const auto& f : draw::fittingSolids(m.document())) glass += f.part == "glass";
  EXPECT_EQ(glass, 2u);
  // Refused: nothing changes.
  EXPECT_FALSE(run("make_bay_window", {{"host", south}, {"opening", 1}}).value("ok", true));  // one bay per opening
  EXPECT_FALSE(run("change_bay_window", {{"id", g.at("id")}, {"depth", 50}}).value("ok", true));
  EXPECT_FALSE(run("change_bay_window", {{"id", g.at("id")}, {"shape", "round"}}).value("ok", true));
  EXPECT_EQ(ok("bay_windows").at("bay_windows").size(), 1u);
}

// The front window's fitting (the wall opening's) is drawn at the bay's front; the plan says what the bay is.
TEST_F(BayWindows, TheFittingStandsAtTheFrontAndThePlanSaysIt) {
  house();
  draw::SymbolOptions symbols;
  symbols.z = 600 + 800 + 500;
  const auto yRange = [&] {
    double lo = 1e300, hi = -1e300;
    for (const auto& e : draw::openingSymbols(m.document(), symbols)) {
      Bnd_Box box;
      BRepBndLib::Add(e, box);
      lo = std::min(lo, box.CornerMin().Y());
      hi = std::max(hi, box.CornerMax().Y());
    }
    return std::pair{lo, hi};
  };
  const auto before = yRange();
  EXPECT_GT(before.first, -2 * wallHalf - 60);  // in the wall
  const json made = ok("make_bay_window", {{"host", south}, {"opening", 1}, {"left", true}, {"right", true}});
  const auto after = yRange();
  EXPECT_LT(after.second, -wallHalf - 400 + 90 + 60);  // in the bay's front wall (its outer face 400 out)
  EXPECT_GT(after.first, -wallHalf - 400 - 60);
  // The fitting's solids: at the front too; the side windows' glass from the bay.
  std::size_t glass = 0;
  for (const auto& f : draw::fittingSolids(m.document())) {
    if (f.part != "glass") continue;
    ++glass;
    Bnd_Box box;
    BRepBndLib::Add(f.shape, box);
    EXPECT_LT(box.CornerMax().Y(), -wallHalf + 1.0);
  }
  EXPECT_GE(glass, 4u);  // 引違い's two panes and the two sides
  // The plan: its words, the side windows' glass lines.
  const auto view = draw::makeView(m.document(), draw::planView(symbols.z));
  ASSERT_TRUE(view) << view.error();
  bool words = false;
  for (const auto& mark : view->bracingMarks) words |= mark.text.find("出窓 出400 台FL+800") != std::string::npos;
  EXPECT_TRUE(words);
  // An elevation and a section draw (the bay is in them as a solid).
  const auto elevation = draw::makeView(m.document(), draw::elevationView(m.document(), 0));
  EXPECT_TRUE(elevation) << elevation.error();
}

// Its opening changed or the bay moved by hand: told, and change_bay_window builds it again where the opening is now.
TEST_F(BayWindows, ProblemsAreTold) {
  house();
  const json made = ok("make_bay_window", {{"host", south}, {"opening", 1}, {"room_ceiling", 2400}});
  ok("set_opening_size", {{"host", south}, {"openings", {1}}, {"width", 1200}});
  const json b = bay(made.at("id"));
  ASSERT_FALSE(b.at("problems").empty());
  EXPECT_TRUE(row(3, b.at("name").get<std::string>() + " の床面積").at("attention").get<bool>());
  const json again = ok("change_bay_window", {{"id", made.at("id")}});
  const json fixed = bay(again.at("id"));
  EXPECT_TRUE(fixed.at("problems").empty());
  EXPECT_NEAR(fixed.at("outer_width").get<double>(), 1200 + 180, 1e-6);
  EXPECT_EQ(fixed.at("name"), b.at("name"));
  ok("move", {{"ids", {again.at("id")}}, {"vector", {100, 0, 0}}});
  EXPECT_FALSE(bay(again.at("id")).at("problems").empty());
}

// 'at' picks the nearest opening; the 延焼ライン's distance and the daylight estimate still read the opening behind.
TEST_F(BayWindows, AtPicksTheOpening) {
  house();
  const json made = ok("make_bay_window", {{"at", {3 * M, -100}}, {"shape", "trapezoid"}, {"inset", 300}});
  const json b = bay(made.at("id"));
  EXPECT_EQ(b.at("host"), south);
  const auto outline = bayWindowOutlineAt(m.document(), south, b.at("opening").get<std::string>());
  ASSERT_EQ(outline.size(), 4u);
  double far = 0;
  for (const gp_Pnt& p : outline) far = std::min(far, p.Y());
  EXPECT_NEAR(far, -wallHalf - 400, 1e-6);
  EXPECT_FALSE(run("make_bay_window", {{"at", {0, 3 * M + 5000}}}).value("ok", true));
}
