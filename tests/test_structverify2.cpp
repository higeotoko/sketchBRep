// Lane structverify2 (docs/lanes/structurecalc.md): what an independent calculation (tools/structverify2) found and the chapters did not do.
// Lane structfig1 put the fixes in (docs/lanes/structurecalc.md 12), and the tests under the third.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <gp.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>
#include <string>

#include "LinkHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PostCheck.h"
#include "sbr/doc/WallLineCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr const char* kMade = sbr::test::kLinkSource;

struct House {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  void link() {
    const auto call = [this](const std::string& c, json a) { return ok(c, std::move(a)); };
    sbr::test::linkHouse(m, call, true);
    sbr::test::linkLoads(call);
  }
  // The wall calculation's heights, by the storey.
  void heights(double first, double second) {
    json all = json::parse(m.document().settings().wallCalculation);
    for (json& w : all.at("walls")) w["height_mm"] = w.at("floor") == "1" ? first : second;
    ok("set_wall_calculation", {{"inputs", all}});
  }
  // All the fixed load the columns' chapter lets down: the columns' feet and the walls straight on the sills, kN.
  double fixedLoad() {
    const json b = ok("column_post_checks").at("balance");
    return b.at("arrived_g_kn").get<double>() + b.at("straight_kn").get<double>();
  }
};
}  // namespace

// 1. The pull at a column's foot goes with the height between the tops of the 横架材 (what the inputs call it), not with the columns' own length.
// The house's upper walls are given 2700, the columns' length; the model's beams are 2740 apart, top to top. Either the larger one is used, or
// the chapter says that the height given is less than the model's.
TEST(StructVerify2, AHeightLessThanBetweenTheBeamsTopsIsNotTakenInSilence) {
  House h;
  h.link();
  h.heights(2800, 2700);
  const double length = 1.82, strength = 2.5 * 1.96 * length, top = 2.740;
  const json joints = h.ok("column_joint_checks");
  const std::string said = h.ok("check_wall_lines").dump() + joints.dump();
  bool seen = false;
  for (const json& c : joints.at("columns")) {
    if (c.at("storey") != 2 || std::abs(c.at("at")[0].get<double>() - 1820) > 5 || std::abs(c.at("at")[1].get<double>()) > 5) continue;
    double pull = 0;
    for (const json& one : c.at("cases"))
      if (one.at("direction") == "X" && !one.at("storm").get<bool>()) pull = std::max(pull, one.at("foot_kn").get<double>() + one.at("nw_kn").get<double>());
    seen = true;
    // By hand: the wall's end away from the corner, B 0.5: (Pa / L) x H x B.
    EXPECT_TRUE(pull > strength / length * top * 0.5 - 0.01 || said.find("2740mm") != std::string::npos) << pull;
  }
  EXPECT_TRUE(seen);
}

// 2. A 寄棟 of 7 x 8 bays (8 x 8 is read already): the purlins, the ridge and the eaves' ends rest on the 隅木, and through them on the posts and the corners. Now their ends "cannot be
// read" and go whole to the nearest column: some columns get too little (less than their part in compression), others too much (a pull made small).
TEST(StructVerify2, PurlinsOfAHipRoofRestOnTheHipRafters) {
  House h;
  const double bay = 910;
  const auto revision = [&] { return h.m.history().revision(); };
  const json inputs = {{"x_bays", 7}, {"y_bays", 8}, {"storeys", 2}, {"interior_sills", json::array({{{"from", {4, 0}}, {"to", {4, 8}}}, {{"from", {0, 4}}, {"to", {7, 4}}}})}};
  const json first = h.ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", revision()}});
  double eave = 0;
  for (const auto& l : h.m.levels())
    if (l.id == first.at("levels").at("eave_top").get<std::string>()) eave = l.elevation;
  const json outline = json::array({{0, 0}, {7 * bay, 0}, {7 * bay, 8 * bay}, {0, 8 * bay}});
  const std::string roof = h.ok("create_roof", {{"outline", outline}, {"kind", "hip"}, {"height", eave}, {"pitch", 4}, {"eave", 600}}).at("id");
  h.ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  h.ok("generate_frame", {{"replace", first.at("frame")}, {"preview", false}, {"expected_revision", revision()}});
  h.ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor_upper", {{"row", "floor_board"}}}, {"purlin", {{"row", "purlin_2m"}}}}}});
  const std::string checks = h.ok("column_post_checks").dump();
  EXPECT_NE(checks.find("arrived_g_kn"), std::string::npos);
  EXPECT_EQ(checks.find("支えの下の柱が読めない所は"), std::string::npos);
}

// 3. The person's own weight of the walls' insulation is in the earthquake's weight and the ground's pressure, and so in the columns' N too.
TEST(StructVerify2, TheInsulationsWeightGoesDownTheColumnsToo) {
  House h;
  h.link();
  json walls = json::array();
  const json all = h.ok("list_objects");
  for (const auto& o : all.at("objects"))
    if (o.at("name").get<std::string>().rfind("壁", 0) == 0) walls.push_back(o.at("id"));
  ASSERT_FALSE(walls.empty());
  h.ok("set_insulation", {{"ids", walls}, {"material", "グラスウール"}, {"thickness_mm", 105}, {"conductivity", 0.038}, {"placement", "fill"}, {"source", kMade}});
  const auto weigh = [&](double nPerM2) {
    h.ok("set_seismic_inputs", {{"others", {{"roof_frame", {{"value", 5000}, {"source", kMade}}}, {"insulation_wall", {{"value", nPerM2}, {"source", kMade}}}}}});
    double seismic = 0;
    const json load = h.ok("seismic_load");
    for (const auto& s : load.at("storeys")) seismic += s.at("w_kn").get<double>();
    return std::pair{seismic, h.fixedLoad()};
  };
  const auto [w0, n0] = weigh(20);
  const auto [w1, n1] = weigh(220);
  ASSERT_GT(w1 - w0, 1.0);  // it is in the earthquake's weight
  EXPECT_GT(n1 - n0, (w1 - w0) * 0.99);
}

// 1. The command puts the model's heights in: only where there is none or less, after a preview, in one undo step.
TEST(StructVerify2, TheModelsHeightsArePutIn) {
  House h;
  h.link();
  EXPECT_EQ(h.ok("fit_wall_heights").at("items").size(), 0u);  // the house's own are the model's
  h.heights(2800, 2745);
  json lines = h.ok("check_wall_lines");
  for (const json& w : lines.at("walls")) EXPECT_EQ(w.at("status"), w.at("floor") == "1" ? "not_evaluated" : "evaluated") << w.dump();
  const json seen = h.ok("fit_wall_heights");
  EXPECT_EQ(seen.at("preview"), true);
  EXPECT_EQ(seen.at("items").size(), 8u) << seen.dump();
  EXPECT_TRUE(seen.at("unread").empty());
  for (const json& i : seen.at("items")) EXPECT_TRUE(i.at("floor") == "1" && i.at("given_mm") == 2800 && i.at("model_mm") == 2944) << i.dump();
  h.ok("fit_wall_heights", seen.at("apply"));
  lines = h.ok("check_wall_lines");
  for (const json& w : lines.at("walls")) EXPECT_TRUE(w.at("status") == "evaluated" && w.at("height_mm") == (w.at("floor") == "1" ? 2944 : 2745)) << w.dump();
  h.ok("undo");
  EXPECT_EQ(h.ok("check_wall_lines").at("walls")[0].at("height_mm"), 2800);
}

// 1. The heights of inputs not in the model yet (the window's, and a wall being added) are read the same way.
TEST(StructVerify2, TheHeightsOfInputsNotSavedYetAreRead) {
  House h;
  h.link();
  json in = json::parse(h.m.document().settings().wallCalculation);
  for (json& w : in.at("walls")) w["height_mm"] = 2500;
  const auto read = doc::wallHeightsOf(h.m.document(), in.dump());
  ASSERT_EQ(read.size(), 16u);
  for (const auto& w : read) EXPECT_TRUE(w.isShort() && *w.given == 2500 && w.model == (w.floor == "1" ? 2944 : 2740)) << w.id << " " << w.model;
}

// A line with no beam along the wall: up to the top of the beam across it on its end columns (the higher reading), not to the columns' heads.
TEST(StructVerify2, AWallWithNoBeamAlongItIsReadToTheTopOfTheOneAcross) {
  FramePosts f;
  for (const double y : {0.0, 1820.0}) {
    f.posts.push_back({3640, y, 3500, 6106});
    f.beams.push_back({true, y, 0, 7280, 3260, 3500});  // the floor's
    f.beams.push_back({true, y, 0, 7280, 6106, 6346});  // the 小屋梁
  }
  EXPECT_EQ(wallBeamHeight(f, 3500, std::nullopt, false, 3640, 0, 1820), 2846);
  EXPECT_EQ(wallPostLength(f, 3500, std::nullopt, false, 3640, 0, 1820), 2606);  // the columns' length stays theirs
  // one along the wall says before those across
  f.beams.push_back({false, 3640, 0, 1820, 6106, 6286});
  EXPECT_EQ(wallBeamHeight(f, 3500, std::nullopt, false, 3640, 0, 1820), 2786);
  // none over one of the ends: not read
  f.beams = {{true, 0, 0, 7280, 3260, 3500}, {true, 1820, 0, 7280, 3260, 3500}, {true, 0, 0, 7280, 6106, 6346}};
  EXPECT_FALSE(wallBeamHeight(f, 3500, std::nullopt, false, 3640, 0, 1820));
}

// 3. Insulation in the model and no weight for it: the columns are not judged as if it weighed nothing.
TEST(StructVerify2, InsulationWithNoWeightIsAskedFor) {
  House h;
  h.link();
  json walls = json::array();
  const json all = h.ok("list_objects");
  for (const auto& o : all.at("objects"))
    if (o.at("name").get<std::string>().rfind("壁", 0) == 0) walls.push_back(o.at("id"));
  h.ok("set_insulation", {{"ids", walls}, {"material", "グラスウール"}, {"thickness_mm", 105}, {"conductivity", 0.038}, {"placement", "fill"}, {"source", kMade}});
  const json posts = h.ok("column_post_checks");
  int asked = 0;
  for (const json& c : posts.at("columns")) asked += c.at("axial").at("missing").dump().find("断熱") != std::string::npos;
  EXPECT_GT(asked, 0);
}

// 5. The walls go on to their outer faces at a corner; that part comes down the corner's column. All of the walls: what the columns' feet and the
// 土台 have is the same as a fixed load by hand, and the four corners have their part of it.
TEST(StructVerify2, AWallsEndPastTheCornerIsOnTheCornersColumn) {
  House h;
  h.link();
  const json posts = h.ok("column_post_checks");
  int corners = 0;
  for (const json& c : posts.at("columns")) {
    const double x = c.at("at")[0], y = c.at("at")[1];
    if (c.at("storey") != 1 || std::min(std::abs(x), std::abs(x - 7280)) > 5 || std::min(std::abs(y), std::abs(y - 5460)) > 5) continue;
    ++corners;
    EXPECT_GT(c.at("axial").at("g_kn").get<double>(), 4.9) << x << " " << y;  // it was 4.59; tools/structverify2 has 5.05 for the same house
  }
  EXPECT_EQ(corners, 4);
}

namespace {
// Beams on posts, by hand.
struct Beams : testing::Test {
  Modeler m;
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width, double depth) {
    Modeler::MemberSpec s;
    s.start = a, s.end = b, s.section.width = width, s.section.depth = depth, s.role = role, s.materialClass = "timber";
    if (std::hypot(a.X() - b.X(), a.Y() - b.Y()) > 1) s.up = gp::DZ(), s.anchor.up = 1;
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  void post(double x, double y) { member("column", {x, y, 540}, {x, y, 2760}, 120, 120); }
  ObjectId beam(gp_Pnt a, gp_Pnt b) { return member("floor_beam", a, b, 120, 240); }
  // The places of a beam's supports along it, and the beams they are on ("" for a post).
  std::vector<std::pair<double, std::string>> supports(const ObjectId& id) {
    const json all = json::parse(allBeamChecks(m.document()));
    std::vector<std::pair<double, std::string>> out;
    for (const auto& b : all.at("beams"))
      if (std::find(b.at("beams").begin(), b.at("beams").end(), json(id)) != b.at("beams").end())
        for (const auto& s : b.at("supports")) out.emplace_back(s.at("at_mm").get<double>(), s.contains("on") && s.at("on").is_string() ? s.at("on").get<std::string>() : std::string());
    return out;
  }
};
}  // namespace

// 2. A balcony's front beam, with no post of its own, is on the tips of the beams that reach out to it, and they are not held by it.
TEST_F(Beams, AFrontBeamIsOnTheTipsOfTheBeamsThatReachOut) {
  std::vector<ObjectId> arms;
  for (const double x : {0.0, 1820.0, 3640.0}) {
    post(x, 0), post(x, 2730);
    arms.push_back(beam({x, -850, 3000}, {x, 2730, 3000}));
  }
  const auto front = beam({-60, -910, 3000}, {3700, -910, 3000});
  const auto held = supports(front);
  ASSERT_EQ(held.size(), 3u);
  for (const auto& [at, on] : held) EXPECT_NE(std::find(arms.begin(), arms.end(), on), arms.end()) << at;
  for (const auto& id : arms) EXPECT_EQ(supports(id).size(), 2u);
}

// 4. A porch's corner: the long beam goes out 2,275 past its last post, and another one, on its own posts, comes to that end from 600 away: the long one's end is on it.
TEST_F(Beams, AnEndFarOutIsOnTheTipThatComesToIt) {
  for (const double x : {2275.0, 4550.0, 7280.0}) post(x, 0);
  for (const double y : {-3640.0, -600.0}) post(0, y);
  const auto along = beam({0, 0, 3000}, {7280, 0, 3000}), side = beam({0, -3640, 3000}, {0, -60, 3000});
  const auto held = supports(along);
  ASSERT_EQ(held.size(), 4u);
  EXPECT_EQ(std::count_if(held.begin(), held.end(), [&](const auto& s) { return s.second == side; }), 1);
  EXPECT_EQ(supports(side).size(), 2u);
}

// Ck. A wall from the middle of one span to the middle of the next, over a post: each end's own bending, P l^3 / 48 EI, up at one and down at the other.
TEST(StructVerify2, AWallOverTwoSpansLeansByItsTwoEnds) {
  const double l = 2000, ei = 7000.0 * 120 * 240 * 240 * 240 / 12, k = 500, height = 2800;
  const std::vector<WallOnBeam> wall = {{l / 2, l * 3 / 2, k, height}};
  const auto first = beamEndSinks({0, l, ei, {}, {}}, wall), second = beamEndSinks({l, 2 * l, ei, {}, {}}, wall);
  const double bend = k * height / l * l * l * l / (48 * ei);
  ASSERT_TRUE(first[0].from && !first[0].to && !second[0].from && second[0].to);
  EXPECT_NEAR(*first[0].from, -bend, bend * 1e-9);
  EXPECT_NEAR(*second[0].to, bend, bend * 1e-9);
  // within one span the lean is what it was, on beams that give at an end too
  const BeamEndHold second_beam{true, false, 1000, 1700, ei};
  const BeamUnderWalls beam{0, 3000, ei, second_beam, {}};
  const std::vector<WallOnBeam> two = {{0, 1000, 700, height}, {1500, 2500, 300, height}};
  const auto more = beamIncreases(beam, two);
  const auto ends = beamEndSinks(beam, two);
  for (std::size_t i = 0; i < two.size(); ++i) EXPECT_NEAR(std::max(0.0, (*ends[i].to - *ends[i].from) / 1000 * height), more[i], 1e-9);
}

// Ck. A line whose wall is on a beam has no less of the storey's force than with the stiffnesses that are not reduced.
TEST(StructVerify2, AReducedWallsLineKeepsItsShareOfTheForce) {
  House h;
  h.link();
  const json before = h.ok("check_wall_lines");
  json inputs = sbr::test::linkWallInputs();
  inputs.erase("upper_on_posts");
  inputs["beam_section"] = {{"factor", 0.8}, {"source", kMade}};
  inputs["beams"] = json::array();
  const auto over = [&](const char* direction, double line, double from, double to) {
    inputs["beams"].push_back({{"floor", "2"}, {"direction", direction}, {"line_mm", line}, {"from_mm", from}, {"to_mm", to}, {"width_mm", 120}, {"depth_mm", 240}, {"e_n_mm2", 7000}, {"source", kMade}});
  };
  over("X", 0, 0, 7280);  // the south line's two walls on one long beam; the others on a post at each end
  for (const double from : {0.0, 5460.0}) over("X", 5460, from, from + 1820);
  for (const double line : {0.0, 7280.0})
    for (const double from : {0.0, 3640.0}) over("Y", line, from, from + 1820);
  h.ok("set_wall_line_inputs", {{"inputs", inputs}});
  const json after = h.ok("check_wall_lines");
  const auto south = [](const json& all) {
    for (const auto& s : all.at("storeys"))
      if (s.at("floor") == "2")
        for (const auto& d : s.at("directions"))
          if (d.at("direction") == "X") return d.at("lines")[0];
    return json::object();
  };
  double ck = 1;
  for (const auto& w : after.at("walls"))
    if (w.at("id") == "S2") ck = w.at("ck").get<double>();
  ASSERT_LT(ck, 0.9) << after.dump().substr(0, 3000);
  ASSERT_TRUE(south(after).at("qe_kn").is_number()) << after.at("missing").dump();
  EXPECT_GE(south(after).at("qe_kn").get<double>(), south(before).at("qe_kn").get<double>() * (1 - 1e-6));
  EXPECT_GE(south(after).at("qw_kn").get<double>(), south(before).at("qw_kn").get<double>() * (1 - 1e-6));
}

// Lane structfig1 (docs/lanes/structurecalc.md 13), 軒先のてこ: a rafter goes on past the 桁, so the 桁 has more than all of the eaves and the first 母屋 less:
// the beams' check and the columns' axial force have the same. By hand, for 1000 N/m2 more on the roof's surface.
TEST_F(Beams, TheEavesOfARoofLeanOnThePlateAndLiftTheNextPurlin) {
  api::CommandApi api{m};
  const auto ok = [&](const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 400);
    return r.value("result", json::object());
  };
  const auto roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}})}, {"kind", "shed"}, {"height", 3000}, {"pitch", 3}, {"eave", 800}, {"gable_eave", 0}, {"fall", {0, 1}}}).at("id");
  ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/beimatsu/E110"}}}}}});
  std::vector<ObjectId> bars;
  const double lines[] = {0, 1000, 2000, 3000, 4000};
  for (const double y : lines) {
    const bool plate = y < 1 || y > 3999;
    const double depth = plate ? 240 : 105, top = 3000 + 0.3 * (4000 - y);  // it falls toward +Y
    bars.push_back(member(plate ? "eave_beam" : "purlin", {0, y, top}, {6000, y, top}, 120, depth));
    for (const double x : {0.0, 3000.0, 6000.0}) member("column", {x, y, 540}, {x, y, top - depth}, 120, 120);
  }
  const auto weigh = [&](double nPerM2) {
    ok("set_load_inputs", {{"parts", {{"purlin", {{"n_m2", nPerM2}, {"source", kMade}}}, {"ceiling", {{"n_m2", 0}, {"source", kMade}}}}}});
    std::vector<double> beams, columns(5);
    const json all = json::parse(allBeamChecks(m.document()));
    for (const auto& id : bars)
      for (const auto& b : all.at("beams"))
        if (std::find(b.at("beams").begin(), b.at("beams").end(), json(id)) != b.at("beams").end()) {
          EXPECT_TRUE(b.contains("worst_span")) << b.dump();
          beams.push_back(b.contains("worst_span") ? b.at("worst_span").at("load_kn").get<double>() : 0);
        }
    for (const auto& c : columnAxials(m.document()).columns) columns[static_cast<std::size_t>(std::lround(c.y / 1000))] += c.sum.g / 1000;
    return std::pair{beams, columns};
  };
  const auto [beams0, columns0] = weigh(100);
  const auto [beams1, columns1] = weigh(1100);
  ASSERT_EQ(beams0.size(), 5u);
  const double lift = 800.0 * 800 / 2 / 1000, slope = std::sqrt(1 + 0.3 * 0.3);
  const double wide[] = {500 + 800 + lift, 1000 - lift, 1000, 1000 - lift, 500 + 800 + lift};
  for (std::size_t i = 0; i < 5; ++i) {
    EXPECT_NEAR(beams1[i] - beams0[i], wide[i] * 3000 / 1e6 * slope, 0.03) << lines[i];    // one span
    EXPECT_NEAR(columns1[i] - columns0[i], wide[i] * 6000 / 1e6 * slope, 0.05) << lines[i];  // all of the line
  }
}

// What the person weighed (断熱材, 出窓, 庇) bends the beams too: as much on the beams as down the columns.
TEST(StructVerify2, TheInsulationAndTheBayWindowsAreOnTheBeamsToo) {
  House h;
  h.link();
  json upper = json::array(), roofs = json::array();
  std::string south;
  double sill = 0;
  for (const auto& o : h.m.document().objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end()) continue;
    if (kind->second == "roof") roofs.push_back(o.id);
    if (kind->second != "wall") continue;
    const json b = h.ok("get_object", {{"id", o.id}}).at("bounds");
    if (b.at("min")[2].get<double>() < 2500) continue;
    upper.push_back(o.id);
    if (b.at("max")[1].get<double>() < 500) south = o.id, sill = b.at("min")[2].get<double>() + 800;
  }
  ASSERT_EQ(upper.size(), 4u);
  ASSERT_FALSE(south.empty());
  for (const auto& ids : {upper, roofs}) h.ok("set_insulation", {{"ids", ids}, {"material", "グラスウール"}, {"thickness_mm", 105}, {"conductivity", 0.038}, {"placement", "fill"}, {"source", kMade}});
  h.ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {3640, 0, sill + 550}}, {"width", 1650}, {"height", 1100}, {"sill", 800}});
  h.ok("make_bay_window", {{"host", south}, {"opening", 1}, {"room_ceiling", 2400}});
  const auto weigh = [&](const std::string& part, double n) {
    json others = {{"roof_frame", {{"value", 5000}, {"source", kMade}}}};
    for (const char* one : {"insulation_wall", "insulation_roof", "bay_window"}) others[one] = {{"value", one == part ? n : std::string(one) == "bay_window" ? 500 : 10}, {"source", kMade}};
    h.ok("set_seismic_inputs", {{"others", others}});
    const json straight = json::parse(allBeamChecks(h.m.document())).at("straight_kn");
    double all = 0;
    for (const auto& [key, kn] : straight.items()) all += kn.get<double>();
    return std::pair{all, h.fixedLoad()};
  };
  for (const auto& [part, n] : {std::pair<std::string, double>{"insulation_wall", 400}, {"insulation_roof", 400}, {"bay_window", 4000}}) {
    const auto [beams0, columns0] = weigh(part, n / 4);
    const auto [beams1, columns1] = weigh(part, n);
    ASSERT_GT(columns1 - columns0, 1.9) << part;
    EXPECT_NEAR(beams1 - beams0, columns1 - columns0, 0.02 * (columns1 - columns0)) << part;
  }
}
