// Lane houses6a (docs/lanes/houses6a.md): what two made-up houses (an L of two storeys on 登り梁 with 腕木; a low house with a sunk
// living room and windows in its gable) ran into, each on a small model. Every figure here is the test's own.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <vector>

#include "sbr/draw/Drawing.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/JoineryKeyPlan.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct Houses6 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
  void levels(const std::vector<std::pair<std::string, double>>& list) {
    json out = json::array();
    for (const auto& [name, z] : list) out.push_back({{"name", name}, {"elevation", z}});
    ok("set_levels", {{"levels", out}});
  }
  void walls(json points, double base, double height, const std::string& type = "exterior_siding") {
    if (points.size() > 2) points.push_back(points[0]);
    ok("create_wall", {{"points", points}, {"type", type}, {"base", base}, {"height", height}});
  }
  json frame(json inputs = json::object()) {
    json all = {{"roof", "gable"}, {"roof_pitch", 4}, {"omit_columns_in_openings", true}};
    all.update(inputs);
    return ok("generate_frame", {{"from_walls", true}, {"inputs", all}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  std::vector<json> fails(std::vector<std::string> rules) {
    std::vector<json> out;
    const json found = ok("check_frame", {{"rules", rules}});
    for (const auto& row : found.at("results"))
      if (row.at("status") == "fail") out.push_back(row);
    return out;
  }
  std::string nameOf(const json& id) const {
    const Object* o = m.document().find(id.get<std::string>());
    return o ? o->name : std::string();
  }
  static json bearing(double x0, double y0, double x1, double y1, const std::string& side = "") {
    json w = {{"kind", "plywood_n50_150"}, {"storey", 1}, {"from", {x0 * M, y0 * M}}, {"to", {x1 * M, y1 * M}}, {"verified", true}};
    if (!side.empty()) w["side"] = side;
    return w;
  }
};
}  // namespace

// A 下屋's gable roof against the upper storey: its last 登り梁 stands beside that wall, not in its columns; the room under the
// roof, raised over the 2FL for the 登り梁, has its 勾配天井.
TEST_F(Houses6, ALeanToAgainstTheUpperWall) {
  const double fl = 550, fl2 = 3500;
  levels({{"GL", 0}, {"1FL", fl}, {"2FL", fl2}, {"桁天端", fl2 + 2700}});
  const json low = {{0, 0}, {4 * M, 0}, {4 * M, 4 * M}, {0, 4 * M}}, up = {{4 * M, 0}, {8 * M, 0}, {8 * M, 4 * M}, {4 * M, 4 * M}};
  walls({{0, 0}, {8 * M, 0}, {8 * M, 4 * M}, {0, 4 * M}}, fl, fl2 - fl);
  walls({{4 * M, 0}, {4 * M, 4 * M}}, fl, fl2 - fl, "interior_board");
  walls(up, fl2, 2700);
  const std::string room = ok("create_room", {{"at", {M, M}}, {"base", fl}, {"name", "LIVING"}}).at("id");
  ok("create_roof", {{"outline", up}, {"kind", "gable"}, {"ridge", "long"}, {"height", fl2 + 2700}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  const std::string roof = ok("create_roof", {{"outline", low}, {"kind", "gable"}, {"gable_sides", {1, 3}}, {"wall_sides", {1}}, {"height", fl2 + 200},
                                              {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}}).at("id");
  // the walls under the 下屋 are the storey's below: not the upper storey's wall beside it (that one went up to the ridge of a
  // roof it is not under, through its own), and the gable end of the 下屋 is among them
  const json fitted = ok("fit_walls_to_roof", {{"roof", roof}});
  EXPECT_GE(fitted.at("walls").size(), 1u);
  for (const auto& id : fitted.at("walls")) {
    double x0, y0, z0, x1, y1, z1;
    m.document().worldBounds(*m.document().find(id.get<std::string>())).Get(x0, y0, z0, x1, y1, z1);
    EXPECT_LT(z0, fl2 - 500) << nameOf(id);
  }
  ok("set_room_finish", {{"id", room}, {"ceiling_shape", "sloped"}, {"ceiling_height", 0}});
  const json made = frame({{"roof_framing", {{"main", "wagoya"}, {"lower", "noboribari"}}}});
  const auto wrong = fails({"COM-01"});
  EXPECT_TRUE(wrong.empty()) << wrong.size() << " " << (wrong.empty() ? "" : wrong.front().dump().substr(0, 600));
  int beside = 0;
  for (const Object& o : m.document().objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "sloped_beam" || o.shape.IsNull()) continue;
    double x0, y0, z0, x1, y1, z1;
    auto box = m.document().worldBounds(o);
    box.SetGap(0);
    box.Get(x0, y0, z0, x1, y1, z1);
    EXPECT_LE(x1, 4 * M - 52.5 - 9);  // clear of the columns (105) and of a sheet on them
    beside += x1 > 4 * M - 52.5 - 30;
  }
  EXPECT_EQ(beside, 2);  // one for each fall
  const json ceilings = ok("make_ceilings");
  EXPECT_EQ(ceilings.at("ids").size(), 1u);
  EXPECT_TRUE(ceilings.at("left").empty()) << ceilings.dump();
  // on the 1st storey's plan, and on it alone: a window in the 下屋's gable over the 2FL, and a detector on the 勾配天井 there
  ok("place_openings", {{"at", {0, 2.5 * M, fl2 + 350}}, {"width", 700}, {"height", 500}, {"sill", fl2 + 120 - fl}, {"top_under", "roof"},
                        {"top_clearance", 250}, {"face_normal", {-1, 0, 0}}, {"fitting", {{"type", "window"}}}});
  // and it is a window of the room under the 勾配天井
  const json inputs = ok("room_opening_inputs");
  EXPECT_TRUE(inputs.at("unmatched_openings").empty()) << inputs.at("unmatched_openings").dump().substr(0, 900);
  ok("place_device", {{"kind", "heat_detector"}, {"position", {2 * M, 1.5 * M, fl2 + 200}}});
  std::string mark;
  const OpeningSchedule schedule = openingSchedule(m.document());
  for (const auto& r : schedule.rows) mark = r.mark;
  ASSERT_FALSE(mark.empty());
  std::vector<draw::ViewSpec> plans;
  for (const double floor : {fl, fl2}) {
    draw::ViewSpec spec = draw::planView(floor + 1100);
    spec.depth = 1500;
    spec.paperScale = 100;
    if (floor == fl2) spec.wallsBelow = fl2;
    plans.push_back(spec);
    const auto view = draw::makeView(m.document(), spec);
    ASSERT_TRUE(view) << view.error();
    int heat = 0, marks = 0;
    for (const draw::Item& i : view->items) heat += i.kind == draw::Item::Kind::Text && i.text == "熱";
    const std::string all = [&] {
      std::string t;
      for (const draw::Item& i : view->items) t += i.kind == draw::Item::Kind::Text ? i.text + "\n" : "";
      for (const auto& b : view->bracingMarks) t += b.text + "\n";
      return t;
    }();
    marks = has(all, mark + "\n");
    EXPECT_EQ(heat, floor == fl ? 1 : 0) << floor;
    EXPECT_EQ(marks, floor == fl ? 1 : 0) << floor << " " << all;
  }
  const auto storeys = openingsByStorey(m.document(), plans);
  EXPECT_EQ(storeys.at(0).size(), 1u);
  EXPECT_TRUE(storeys.at(1).empty());
}

// A window in a gable's triangle: the 間柱・束 there stand on its まぐさ, its uprights on the 桁; one the 桁 runs through is told.
TEST_F(Houses6, WindowsInAGable) {
  const double fl = 550, plate = 3500;
  levels({{"GL", 0}, {"1FL", fl}, {"桁天端", plate}});
  const json plan = {{0, 0}, {6 * M, 0}, {6 * M, 6 * M}, {0, 6 * M}};
  walls(plan, fl, plate - fl);
  const std::string roof = ok("create_roof", {{"outline", plan}, {"kind", "gable"}, {"gable_sides", {1, 3}}, {"height", plate}, {"pitch", 4}, {"eave", 600},
                                              {"gable_eave", 450}}).at("id");
  ok("fit_walls_to_roof", {{"roof", roof}});
  const auto window = [&](double x, double y, double z, double sill, double height) {
    ok("place_openings", {{"at", {x, y, z}}, {"width", 700}, {"height", height}, {"sill", sill}, {"top_under", "roof"}, {"top_clearance", 350},
                          {"face_normal", {x > 0 ? 1 : -1, 0, 0}}, {"fitting", {{"type", "window"}}}});
  };
  window(0, 2.5 * M, plate + 250, 3070, 500);
  json made = frame();
  auto wrong = fails({"COM-01", "COM-02"});
  EXPECT_TRUE(wrong.empty()) << (wrong.empty() ? "" : wrong.front().dump().substr(0, 600));
  EXPECT_TRUE(made.at("openings_crossed").empty());
  ASSERT_TRUE(m.undo());
  window(6 * M, 3.5 * M, 2000, 900, 3000);
  made = frame();
  ASSERT_EQ(made.at("openings_crossed").size(), 1u) << made.at("openings_crossed").dump();
  EXPECT_TRUE(has(made.at("openings_crossed").dump(), "桁（天端 3,500"));
  EXPECT_TRUE(has(made.at("warnings").dump(), "が横切ります"));
}

// An L on 登り梁 with 腕木: the 転び止め on the arms count for a 登り梁 stopped at the 隅木; the sheets of a wall in the 入隅 are cut
// round the 谷木 over it; and what a preview refuses is refused when it is asked to be done (it was put in before).
TEST_F(Houses6, BearingWallsInTheInsideCorner) {
  const double fl = 550, plate = 3300;
  levels({{"GL", 0}, {"1FL", fl}, {"桁天端", plate}});
  const json plan = {{0, 0}, {4 * M, 0}, {4 * M, 4 * M}, {8 * M, 4 * M}, {8 * M, 8 * M}, {0, 8 * M}};
  walls(plan, fl, plate - fl);
  ok("create_roof", {{"outline", plan}, {"kind", "gable"}, {"gable_sides", {0, 3}}, {"height", plate + 97}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  frame({{"roof_framing", "noboribari"}, {"noboribari", {{"eave_joint", "arms"}}}, {"sections", {{"eave_arm", "TIMBER-90x90"}, {"sloped_beam", "TIMBER-120x180"}}}});
  const auto wrong = fails({"COM-01", "NOB-04"});
  EXPECT_TRUE(wrong.empty()) << (wrong.empty() ? "" : wrong.front().dump().substr(0, 600));
  ok("set_wall_calculation", {{"inputs", {{"height_m", 5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "TEST"},
      {"floors", {{{"id", "1"}, {"name", "1"}, {"area_m2", 39.7}, {"wind_x_m2", 20}, {"wind_y_m2", 20}, {"walls_complete", true},
                   {"plan", {{"x", {0, 8 * M}}, {"y", {0, 8 * M}}}}}}}}}});
  // a cross: both walls' sheets run on through the corner's column
  const json cross = {bearing(4, 3, 4, 5, "positive"), bearing(3, 4, 5, 4, "negative")};
  const json seen = ok("add_bearing_walls", {{"walls", cross}, {"preview", true}});
  ASSERT_EQ(seen.at("status"), "refused");
  const auto before = m.history().revision();
  const json done = run("add_bearing_walls", {{"walls", cross}, {"preview", false}, {"expected_revision", seen.at("revision")}});
  EXPECT_FALSE(done.value("ok", true)) << done.dump().substr(0, 400);
  EXPECT_EQ(m.history().revision(), before);
  // the 入隅's two sides
  const json corner = {bearing(4, 3, 4, 4), bearing(4, 4, 5, 4)};
  const json fits = ok("add_bearing_walls", {{"walls", corner}, {"preview", true}});
  EXPECT_NE(fits.at("status"), "refused") << fits.dump().substr(0, 900);
  ok("add_bearing_walls", {{"walls", corner}, {"preview", false}, {"expected_revision", fits.at("revision")}});
  // 四分割法: the side parts' floor areas are of the L's floor (the narrow end is half the plan rectangle's quarter)
  const json quarters = ok("check_wall_quantity").at("quarter_balance");
  ASSERT_EQ(quarters.size(), 2u);
  for (const json& row : quarters) {
    ASSERT_EQ(row.at("strips").size(), 2u) << row.dump();
    EXPECT_NEAR(row.at("strips").at(0).at("area_m2").get<double>(), (row.at("direction") == "X" ? 4 : 8) * 2 * M * M / 1e6, 0.01) << row.dump();
    EXPECT_NEAR(row.at("strips").at(1).at("area_m2").get<double>(), (row.at("direction") == "X" ? 8 : 4) * 2 * M * M / 1e6, 0.01) << row.dump();
  }
  // the 耐力壁配置図: they are out of the wall quantity (未評価), so dashed (both faces), with no thin solid line of a wall under them
  draw::ViewSpec plan2 = draw::planView(fl + 1100);
  plan2.bracingFloor = "1";
  plan2.paperScale = 100;
  const auto view = draw::makeView(m.document(), plan2);
  ASSERT_TRUE(view) << view.error();
  int dashed = 0, solid = 0;
  for (const draw::Item& i : view->items) {
    if (i.kind != draw::Item::Kind::Line || i.points.size() != 2) continue;
    const auto &p = i.points[0], &q = i.points[1];
    if (std::abs(p.X() - 4 * M) > 100 || std::abs(q.X() - 4 * M) > 100) continue;  // on X5
    if (std::min(p.Y(), q.Y()) > 3.5 * M || std::max(p.Y(), q.Y()) < 3.5 * M) continue;
    if (i.pen == draw::Pen::Hidden) ++dashed;
    if (i.pen == draw::Pen::Visible || i.pen == draw::Pen::Cut) ++solid;
  }
  EXPECT_EQ(dashed, 2);  // its two faces: one on the grid line was not seen
  EXPECT_EQ(solid, 0);
  const auto left = fails({"COM-01"});
  EXPECT_TRUE(left.empty()) << (left.empty() ? "" : left.front().dump().substr(0, 600));
}

// A floor let down is the same floor area (法92条・令2条1項3号: by the walls' centre lines), not less by the walls' thickness.
TEST_F(Houses6, ALoweredFloorCountsToTheWallsCentres) {
  const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false},
                                       {"expected_revision", m.history().revision()}});
  double fl = 0;
  for (const auto& l : m.levels())
    if (l.id == f.at("levels").at("first_fl").get<std::string>()) fl = l.elevation;
  const json plan = {{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}};
  walls(plan, fl, 2700);
  ok("create_slab", {{"outline", plan}, {"top", fl}, {"thickness", 24}});
  ok("create_room", {{"at", {M, M}}, {"base", fl}, {"name", "LIVING"}});
  const std::string sunk = ok("divide_room", {{"points", {{4 * M, 0}, {4 * M, 4 * M}}}, {"base", fl}, {"name", "PIT"}, {"at", {5 * M, 2 * M}}}).at("room");
  ok("generate_foundation", {{"inputs", {{"type", "mat"}, {"frame", f.at("frame")}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  const auto area = [&] { return areaTable(m.document()).legalTotal / 1e6; };
  const double before = area();
  EXPECT_NEAR(before, 24 * M * M / 1e6, 0.01);
  ok("lower_floor", {{"room", sunk}, {"drop", 400}, {"dig", true}});
  EXPECT_NEAR(area(), before, 0.01);
}

// The two houses made again from their calls (tools/examples/houses6/): every call goes through (but the one that is to be refused)
// and nothing in the frame fails.
struct Houses6Made : Houses6 {
  json saved = json::object();
  json lookup(const std::string& path) const {
    std::stringstream in(path);
    std::string part;
    std::getline(in, part, '.');
    json v = saved.at(part);
    while (std::getline(in, part, '.')) v = v.is_array() ? json(v.at(std::stoul(part))) : json(v.at(part));
    return v;
  }
  json filled(const json& v) const {
    if (v.is_string() && !v.get<std::string>().empty() && v.get<std::string>()[0] == '$') return lookup(v.get<std::string>().substr(1));
    if (!v.is_structured()) return v;
    json out = v;
    for (auto& x : out) x = filled(x);
    return out;
  }
  // Up to the bearing walls put in; a call in which `moved` changes something is made with it.
  template <class F>
  void make(const std::string& name, F moved) {
    std::ifstream in(std::string(SBR_SOURCE_DIR) + "/tools/examples/houses6/house_" + name + "_calls.json", std::ios::binary);
    ASSERT_TRUE(in);
    for (auto c : json::parse(in)) {
      const std::string tool = c.at("tool"), save = c.value("save", std::string());
      moved(c);
      const json args = filled(c.value("args", json::object()));
      const json r = run(tool, args);
      if (save == "refused") {
        EXPECT_FALSE(r.value("ok", true)) << tool;
        continue;
      }
      ASSERT_TRUE(r.value("ok", false)) << tool << ": " << r.dump().substr(0, 900);
      if (!save.empty()) saved[save] = r.value("result", json::object());
      if (save == "bwA") break;
    }
    const auto wrong = fails({"COM-01", "COM-02", "NOB-01", "NOB-02", "NOB-03", "NOB-04", "PNL-01", "PNL-02"});
    EXPECT_TRUE(wrong.empty()) << wrong.size() << " " << (wrong.empty() ? "" : wrong.front().dump().substr(0, 600));
  }
};

TEST_F(Houses6Made, AnLOnEaveArms) {
  make("a", [](json&) {});
  if (HasFailure()) return;
  // a wall of the 入隅 is not counted on each storey both ways: said beside 「enough」 where the others are enough without it (the owner,
  // 2026-12-26); where they are not (1階 Y, a wall is put in for it later) neither enough nor short
  const json quantity = ok("check_wall_quantity");
  ASSERT_EQ(quantity.at("rows").size(), 4u);
  int enough = 0;
  for (const auto& r : quantity.at("rows")) {
    const bool over = r.at("known_existing_m").get<double>() >= r.at("required_m").get<double>();
    enough += over;
    EXPECT_EQ(r.at("status"), over ? "pass" : "not_evaluated") << r.dump().substr(0, 500);
    EXPECT_EQ(r.value("uncounted_walls", json::object()).value("ids", json::array()).size(), over ? 1u : 0u) << r.dump().substr(0, 500);
  }
  EXPECT_EQ(enough, 3);
  // the 四分割 the same, only where both its side parts are over 1 without it
  ASSERT_EQ(quantity.at("quarter_balance").size(), 4u);
  for (const auto& q : quantity.at("quarter_balance")) {
    ASSERT_EQ(q.at("strips").size(), 2u);
    const bool over = q.at("strips").at(0).at("ratio").get<double>() > 1 && q.at("strips").at(1).at("ratio").get<double>() > 1;
    EXPECT_EQ(q.at("status"), over ? "pass" : "not_evaluated") << q.dump().substr(0, 500);
    EXPECT_EQ(q.contains("uncounted_walls"), over) << q.dump().substr(0, 500);
  }
}

// 家 B with the washroom's door 91 mm off the middle of its bay, as it was at first: its post stands beside the corner's column, and
// the 人通口 the foundation makes of itself was under that post, each time it was made again.
TEST_F(Houses6Made, ASunkLivingRoomAndAPostNearTheEndOfAStem) {
  int doors = 0;
  make("b", [&](json& c) {
    if (c.at("tool") != "layout_storey") return;
    for (auto& r : c["args"]["rooms"])
      for (auto& o : r["openings"])
        if (o.value("name", std::string()) == "洗面 入口") o["at"] = o.at("at").get<double>() + 0.1 * M, ++doors;
  });
  EXPECT_EQ(doors, 1);
  if (HasFailure()) return;
  const auto of330 = ok("site_fit_fixes");
  for (const auto& r : of330.at("fits")) EXPECT_NE(r.at("kind"), "column_in_passage") << r.dump();
  const json quantity = ok("check_wall_quantity");
  // Lane houses6fix: the 2nd storey's sheets beside the 下屋 stand a bay in from the corners, whose 火打 went through them (a hole in
  // the sheet, of which the notice says nothing: not evaluated).
  for (const auto& r : quantity.at("rows")) EXPECT_EQ(r.at("status"), "pass") << r.dump().substr(0, 500);
  for (const auto& w : quantity.at("walls")) EXPECT_FALSE(has(w.dump(), "火打が当たって")) << w.dump().substr(0, 800);
}
