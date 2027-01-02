// Lane structcalc1 (docs/lanes/structurecalc.md): the strip foundation's ground pressure per 区画 and its overturning on the shape of its 底盤,
// the push handed to its foundation beams, beams standing on beams on beams under the walls, and the columns', walls' and foundation's results
// in one shape. All dimensions and values here are made up; what is expected is worked out by hand beside it.
#include <gtest/gtest.h>

#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/MemberResults.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralChain.h"
#include "sbr/doc/WallLineCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const char* kTest = "計算テストの仮の値";

struct StructCalc1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  static json value(const char* key, double v) { return {{key, v}, {"source", kTest}}; }
  // 7.28 x 5.46 m, two storeys, sills inside at X = 3.64 (all along Y) and at Y = 2.73 (the west half): three 区画 on a strip foundation whose
  // 底盤 is 450 wide and 150 thick.
  void house() {
    const json inputs = {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2},
                         {"interior_sills", json::array({{{"from", {4, 0}}, {"to", {4, 6}}}, {{"from", {0, 3}}, {"to", {4, 3}}}})}};
    const json first = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    const auto level = [&](const char* key) {
      for (const auto& l : m.levels())
        if (l.id == first.at("levels").at(key).get<std::string>()) return l.elevation;
      return 0.0;
    };
    const double fl1 = level("first_fl"), fl2 = level("second_fl"), eave = level("eave_top");
    const json outline = json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}});
    const std::string roof = ok("create_roof", {{"outline", outline}, {"kind", "gable"}, {"height", eave}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}}).at("id");
    ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
    const json ring = json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}});
    ok("create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", fl2 - fl1}, {"base", fl1}});
    ok("create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", eave - fl2}, {"base", fl2}});
    const json made = ok("generate_frame", {{"replace", first.at("frame")}, {"preview", false}, {"expected_revision", m.history().revision()}});
    ok("generate_foundation", {{"inputs", {{"frame", made.at("frame")}, {"type", "strip"}, {"footing_width", 450}, {"footing_thickness", 150}, {"stem_width", 150}}},
                               {"preview", false}, {"expected_revision", m.history().revision()}});
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor", {{"row", "floor_board"}}}, {"floor_upper", {{"row", "floor_board"}}},
                                      {"wall_in:exterior_lath_mortar", {{"n_m2", 100}, {"source", kTest}}}}}});
    ok("set_seismic_inputs", {{"others", {{"roof_frame", {{"value", 0}, {"source", kTest}}}}}, {"heavy_snow", {{"is", false}, {"source", kTest}}}});
  }
  void inputs(double soil, const char* floorTo) {
    ok("set_foundation_ground", {{"allowable_kn_m2", 60}, {"source", kTest}});
    ok("set_ground_stress", {{"loads", {{"soil_kn", soil}, {"source", kTest}}}});
    ok("set_foundation_pressure", {{"concrete_unit", value("kn_m3", 23)}, {"first_floor", {{"to", floorTo}, {"source", kTest}}}});
  }
};
// The base by hand (m): the 底盤 about the outline, the one at X = 3.64 between them, the one at Y = 2.73 in the west half.
constexpr double kLx = 7.28, kLy = 5.46, kB = 0.45;
constexpr double kRing = (kLx + kB) * (kLy + kB) - (kLx - kB) * (kLy - kB), kInnerY = kB * (kLy - kB), kInnerX = kB * (kLx / 2 - kB), kBase = kRing + kInnerY + kInnerX;
double kn(const json& weights, const std::string& part) {
  double sum = 0;
  for (const auto& w : weights)
    if (w.at("part") == part) sum += w.at("long_kn").get<double>();
  return sum;
}
}  // namespace

TEST_F(StructCalc1, AStripFoundationsPressurePerRegionByHand) {
  house();
  json r = ok("foundation_pressure");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  for (const char* word : {"first_floor", "soil_kn", "単位の重さ"}) EXPECT_NE(r.at("missing").dump().find(word), std::string::npos) << word;  // each in one line, with where it goes
  inputs(12, "strip");
  r = ok("foundation_pressure");
  ASSERT_EQ(r.at("regions").size(), 3u) << r.dump().substr(0, 1500);
  // The east 区画, 3.64 x 5.46: its 底盤 is half the width along its four sides, and outside the outline half of all that is there (its part of
  // the outline: 3.64 + 5.46 + 3.64 of 25.48).
  const double big = kLx / 2 * kLy, within = big - (kLx / 2 - kB) * (kLy - kB), outside = (kLx + kB) * (kLy + kB) - kLx * kLy;
  const json& east = r.at("regions")[1];
  EXPECT_NEAR(east.at("area_m2").get<double>(), big, 1e-6);
  EXPECT_NEAR(east.at("base_m2").get<double>(), within + outside / 2, 1e-6);
  double base = 0, building = 0, long_ = 0, rest = 0;
  for (const auto& one : r.at("regions")) base += one.at("base_m2").get<double>(), building += one.at("building_kn").get<double>();
  for (const auto& w : r.at("weights")) {
    long_ += w.at("long_kn").get<double>();
    const std::string part = w.at("part");
    if (part == "屋根" || part == "もや" || part == "壁") rest += w.at("long_kn").get<double>();
  }
  EXPECT_NEAR(base, kBase, 1e-6);  // every m2 once
  EXPECT_NEAR(building, long_, 1e-6);
  // Over a m2 of the plan: 150 + 1300 + 150 and 150 + 170 + 1300 + 150 N.
  EXPECT_NEAR(east.at("building_kn").get<double>(), 3.37 * big + rest / 2, 0.02);
  const double stem = east.at("stem_kn"), sigma = (east.at("building_kn").get<double>() + stem) / (within + outside / 2), left = 60 - 23 * 0.15 - 12 / kBase;
  EXPECT_GT(stem, 0);
  EXPECT_NEAR(east.at("pressure_kn_m2").get<double>(), sigma, 1e-9);
  EXPECT_NEAR(east.at("effective_kn_m2").get<double>(), left, 1e-6);
  EXPECT_NEAR(east.at("ratio").get<double>(), sigma / left, 1e-6);
  EXPECT_EQ(east.at("status"), sigma <= left ? "within" : "over");
  EXPECT_EQ(r.at("status"), "not_evaluated");  // no storey's shear force yet
  // 「地盤と材料」 has the weights from here, the short term's too: with the live load of 令第85条 (ろ), the greater of the two
  // (lane structverify1, the owner's choice; it was (は), 600 for 1300 on both floors).
  const json ground = json::parse(chainAnswer(m.document(), "ground")).at("contact");
  const double soiled = 12 + 23 * r.at("whole").at("concrete_m3").get<double>();
  ASSERT_TRUE(ground.at("long").is_object() && ground.at("short").is_object()) << ground.dump();
  EXPECT_NEAR(ground.at("long").at("total_kn").get<double>(), long_ + soiled, 0.01);
  EXPECT_NEAR(ground.at("short").at("total_kn").get<double>(), long_ + soiled, 0.01);
  EXPECT_NEAR(r.at("whole").at("total_kn").get<double>(), long_ + soiled - 2 * 0.7 * kLx * kLy, 0.01);  // the earthquake's own stays
  // The 1st floor over 床束 to the ground: that much less floor and live load on the strips, the ceiling as before.
  double posts = 0;
  const json floorPosts = ok("floor_post_loads");
  for (const auto& p : floorPosts.at("posts")) posts += p.at("area_m2").get<double>();
  ASSERT_GT(posts, 1);
  const json before = r.at("weights");
  inputs(12, "ground");
  r = ok("foundation_pressure");
  EXPECT_NEAR(kn(before, "床") - kn(r.at("weights"), "床"), 0.150 * posts, 0.05);
  EXPECT_NEAR(kn(before, "積載") - kn(r.at("weights"), "積載"), 1.300 * posts, 0.3);
  EXPECT_NEAR(kn(before, "天井"), kn(r.at("weights"), "天井"), 1e-9);
  // Weak ground is over, never hidden.
  ok("set_foundation_ground", {{"allowable_kn_m2", 10}, {"source", kTest}});
  EXPECT_EQ(ok("foundation_pressure").at("status"), "over");
}

// While all of the base presses: σ = W/A + M c / I on the frame of 底盤, not on the rectangle about it.
TEST_F(StructCalc1, AStripFoundationsOverturningOnItsShapeByHand) {
  house();
  inputs(12, "strip");
  json storeys = json::object();
  const json before = ok("foundation_pressure");
  ASSERT_EQ(before.at("storeys").size(), 2u);
  for (std::size_t i = 0; i < 2; ++i) storeys[before.at("storeys")[i].at("name").get<std::string>()] = {{"q_earthquake_kn", i ? 6 : 10}, {"q_wind_x_kn", i ? 5 : 9}, {"q_wind_y_kn", i ? 5 : 9}, {"source", kTest}};
  ok("set_foundation_pressure", {{"storeys", storeys}, {"qa_short", value("kn_m2", 110)}});
  const json r = ok("foundation_pressure");
  const double weight = r.at("whole").at("total_full_live_kn"), a = kBase;  // 令第85条 (ろ): the greater
  EXPECT_NEAR(r.at("whole").at("area_m2").get<double>(), a, 1e-6);
  // about X (a push along X): the middle of the base, west of 3.64 by the 底盤 at Y = 2.73 in the west half; I of each rectangle by its width^3 and place.
  const double at = -(kInnerX * (kLx / 4)) / a;  // from X = 3.64
  const auto rect = [](double w, double h, double off) { return h * w * w * w / 12 + w * h * off * off; };
  const double inertia = rect(kLx + kB, kLy + kB, at) - rect(kLx - kB, kLy - kB, at) + rect(kB, kLy - kB, at) + rect(kLx / 2 - kB, kB, -kLx / 4 - at);
  const double off = r.at("whole").at("offset_full_live_x_m"), high = (kLx + kB) / 2 - at, low = (kLx + kB) / 2 + at;
  for (const auto& o : r.at("overturning")) {
    if (o.at("direction") != "X" || o.at("cause") != "earthquake") continue;
    const double moment = o.at("moment_knm");
    EXPECT_NEAR(moment, 10 * r.at("storeys")[0].at("arm_m").get<double>() + 6 * r.at("storeys")[1].at("arm_m").get<double>(), 1e-9);
    const double most = weight / a + std::max((moment + weight * off) * high, (moment - weight * off) * low) / inertia;
    const double least = weight / a - std::max((moment + weight * off) * low, (moment - weight * off) * high) / inertia;
    ASSERT_GT(least, 0) << "the test's push must leave all of the base pressed";
    EXPECT_NEAR(o.at("pressure_kn_m2").get<double>(), most, most * 0.005);  // 200 strips
    EXPECT_NEAR(o.at("ratio").get<double>(), o.at("pressure_kn_m2").get<double>() / 110, 1e-9);
    EXPECT_EQ(o.at("status"), "within");
    EXPECT_FALSE(o.at("turns").get<bool>());
  }
  // A push the weights cannot hold: over in words, no pressure.
  for (auto& [name, s] : storeys.items()) s["q_earthquake_kn"] = 400;
  ok("set_foundation_pressure", {{"storeys", storeys}});
  const json turned = ok("foundation_pressure");
  EXPECT_EQ(turned.at("status"), "over");
  for (const auto& o : turned.at("overturning"))
    if (o.at("cause") == "earthquake") EXPECT_TRUE(o.at("turns").get<bool>());
}

// Each side's 区画 presses on its half of the 底盤; an outer 立上り has the inner one on all its width.
TEST_F(StructCalc1, TheRegionsPressureIsHandedToTheFoundationBeams) {
  house();
  json r = ok("foundation_beam_checks");
  EXPECT_NE(r.at("missing").dump().find("布基礎の接地圧"), std::string::npos);
  ASSERT_EQ(r.at("regions").size(), 3u);
  json given = json::object();
  std::map<std::string, double> push;
  for (std::size_t i = 0; i < 3; ++i) {
    push[r.at("regions")[i].at("name")] = 20 + 8.0 * static_cast<double>(i);
    given[r.at("regions")[i].at("key").get<std::string>()] = value("kn_m2", 20 + 8.0 * static_cast<double>(i));
  }
  ok("set_foundation_beams", {{"pressure", given}});
  r = ok("foundation_beam_checks");
  int inner = 0, outer = 0;
  std::map<std::string, double> most;
  for (const auto& b : r.at("beams")) {
    double sum = 0, top = 0;
    for (const auto& name : b.at("regions")) sum += push.at(name), top = std::max(top, push.at(name));
    const std::size_t sides = b.at("regions").size();
    ASSERT_TRUE(sides == 1 || sides == 2) << b.dump();
    ++(sides == 1 ? outer : inner);
    EXPECT_NEAR(b.at("load_kn").get<double>(), sum / static_cast<double>(sides) * 0.45 * b.at("length_m").get<double>(), 1e-6) << b.at("name");
    most[b.at("key")] = top;
  }
  EXPECT_EQ(inner, 3);
  EXPECT_GE(outer, 6);
  for (const auto& f : r.at("footings"))
    for (const auto& c : f.at("checks"))
      if (c.at("id") == "shear" && c.at("value").is_number()) EXPECT_NEAR(c.at("value").get<double>(), most.at(f.at("key")) * 0.15, 1e-9);  // stands out 150: the heavier side
  // The person's own for one 立上り stands before both.
  const std::string key = r.at("beams")[0].at("key");
  ok("set_foundation_beams", {{"pressure", {{key, value("kn_m2", 50)}}}});
  const json again = ok("foundation_beam_checks");
  EXPECT_NEAR(again.at("beams")[0].at("load_kn").get<double>(), 50 * 0.45 * again.at("beams")[0].at("length_m").get<double>(), 1e-6);
}

// The first beam's end stands on a second, whose ends stand on thirds: 1 N there is b/(a+b) and a/(a+b) N on the thirds, and the place goes by the
// same shares of their sinking.
TEST(StructCalc1Beam, ABeamOnABeamOnABeamByHand) {
  const double e1 = 6e11, e2 = 9e11, e3 = 15e11, l = 2700, k = 480, h = 2650;
  const BeamEndHold thirdNear{true, false, 800, 2200, e3}, thirdFar{true, true, 500, 1500, e3};
  const double sinkNear = 800.0 * 800 * 2200 * 2200 / (3 * e3 * 3000), sinkFar = 500.0 * 500 * 2000 / (3 * e3);
  EXPECT_NEAR(endGive(thirdNear), sinkNear, sinkNear * 1e-12);
  EXPECT_NEAR(endGive(thirdFar), sinkFar, sinkFar * 1e-12);
  BeamEndHold second{true, false, 900, 2700, e2};
  second.rest = restOf(second, endGive(thirdNear), endGive(thirdFar));
  EXPECT_NEAR(second.rest, 0.75 * 0.75 * sinkNear + 0.25 * 0.25 * sinkFar, 1e-15);
  const double sink = 900.0 * 900 * 2700 * 2700 / (3 * e2 * 3600) + second.rest;
  EXPECT_NEAR(endGive(second), sink, sink * 1e-12);
  // A wall over the whole beam: the beam under it does not bend, only its end goes: K H / L down there, over L, by the wall's height.
  EXPECT_NEAR(beamIncreases({0, l, e1, {}, second}, {{0, l, k, h}})[0], k * h / l * sink / l * h, 1e-9);
  // The second beam's tip 600 past its own support, 1800 behind it: 4/3 on the one, 1/3 up on the other.
  BeamEndHold tip{true, true, 600, 1800, e2};
  EXPECT_NEAR(restOf(tip, 3e-5, 9e-5), 16.0 / 9 * 3e-5 + 1.0 / 9 * 9e-5, 1e-15);
  // Right over the second's own support: that support's sinking and nothing else.
  BeamEndHold over{true, false, 0, 0, 0};
  over.rest = 4e-5;
  EXPECT_NEAR(endGive(over), 4e-5, 1e-18);
  // More beams under it never make the wall stiffer.
  BeamEndHold plain = second;
  plain.rest = 0;
  EXPECT_GT(beamIncreases({0, l, e1, {}, second}, {{0, l / 3, k, h}})[0], beamIncreases({0, l, e1, {}, plain}, {{0, l / 3, k, h}})[0]);
}

// ---- One shape for the columns, the walls and the foundation (member_results)
namespace {
MemberResults read(const std::string& group, const std::map<std::string, json>& answers) {
  return memberResultsFrom(group, [answers](const std::string& id) { return answers.count(id) ? answers.at(id).dump() : std::string("{}"); });
}
}  // namespace
TEST(StructCalc1Results, AColumnIsWithinOnlyWhenEveryChapterThatHasItIs) {
  const json row = {{"id", "c1"}, {"key", "member:column/0/1/1@1"}, {"kind", "column"}, {"name", "柱"}, {"storey", 1}, {"place", "1 階 柱"}, {"section", "105×105"}, {"status", "within"},
                    {"missing", json::array()}, {"cases", json::array({{{"label", "長期・常時"}, {"ratio", 0.4}, {"status", "within"}, {"missing", json::array()}}})}};
  json foot = row;
  const json section = {{"members", json::array({{{"id", "c1"}, {"group", "column"}, {"kind", "column"}, {"status", "within"}, {"cases", json::array({{{"label", "長期・常時"}, {"status", "within"}, {"compression", {{"ratio", 0.3}}}}})}}})}};
  foot["on_name"] = "土台", foot["cases"][0]["ratio"] = 0.7;
  const auto end = [](const json& ratio, const char* status, json missing) { return json{{"case", "X＋"}, {"ratio", ratio}, {"status", status}, {"missing", missing}, {"needed_mark", "(は)"}}; };
  json joints = {{"columns_without_wall", json::array()}, {"columns", json::array({{{"column", "column/0/1/1"}, {"storey", 1}, {"blocked", json::array()}, {"ends", {{"head", end(0.5, "within", json::array())}, {"foot", end(0.8, "within", json::array())}}}}})}};
  std::map<std::string, json> of = {{"posts", {{"columns", json::array({row})}, {"bearings", json::array({foot})}}}, {"members", section}, {"joints", joints}, {"wind_beams", {{"columns", json::array()}}}};
  MemberResults r = read("column", of);
  ASSERT_EQ(r.members.size(), 1u);
  EXPECT_EQ(r.within, 1) << memberResultsJson(r);
  EXPECT_NEAR(*r.members[0].ratio, 0.8, 1e-12);
  EXPECT_EQ(r.members[0].storey, "1階");
  // The anchor that holds its foot down: open, then within, then over. One of a column that is not pulled says nothing.
  of["sill"] = {{"columns", json::array({{{"key", "column/0/1/1"}, {"status", "not_needed"}, {"missing", json::array()}}})},
                {"anchors", json::array({{{"column", "column/0/1/1"}, {"size", "M16"}, {"ratio", nullptr}, {"status", "not_evaluated"}, {"missing", json::array({"定着長さ"})}}})}};
  r = read("column", of);
  EXPECT_EQ(r.within, 0);
  EXPECT_EQ(r.open, 1) << memberResultsJson(r);
  ASSERT_EQ(r.needs.size(), 1u);
  EXPECT_NE(r.needs[0].text.find("定着長さ"), std::string::npos);
  of["sill"]["anchors"][0]["ratio"] = 0.9, of["sill"]["anchors"][0]["status"] = "within", of["sill"]["anchors"][0]["missing"] = json::array();
  r = read("column", of);
  EXPECT_EQ(r.within, 1);
  EXPECT_NEAR(*r.members[0].ratio, 0.9, 1e-12);
  of["sill"]["anchors"][0]["ratio"] = 1.3, of["sill"]["anchors"][0]["status"] = "over";
  EXPECT_EQ(read("column", of).over, 1);
  of.erase("sill");
  of["joints"]["columns"][0]["ends"]["foot"] = end(nullptr, "not_evaluated", json::array({"付けた金物の接合方法（表三の記号）"}));
  r = read("column", of);
  EXPECT_EQ(r.open, 1);
  ASSERT_EQ(r.needs.size(), 1u);  // one line: what to give, and what the calculation asks of it
  EXPECT_NE(r.needs[0].text.find("(は)"), std::string::npos);
  of["posts"]["bearings"][0]["cases"][0]["ratio"] = 1.2, of["posts"]["bearings"][0]["cases"][0]["status"] = "over";
  r = read("column", of);
  EXPECT_EQ(r.over, 1);
  EXPECT_NE(r.members[0].says.find("めり込み"), std::string::npos) << r.members[0].says;
}
TEST(StructCalc1Results, AWallIsAsItsLineAndTheStoreysEccentricity) {
  const auto answers = [](double ratio, const char* line, double e, const char* eStatus) {
    const json wall = {{"id", "w1"}, {"floor", "1"}, {"direction", "X"}, {"line_mm", 0}, {"from_mm", 0}, {"to_mm", 910}, {"status", "evaluated"}};
    const json none = {{"status", "none"}}, held = {{"ratio", 0.2}, {"status", "within"}}, ends = {{"head", none}, {"foot", held}};
    const json model = {{"levels", json::array()}, {"plans", json::array()}, {"parts", json::array({{{"id", "b1"}, {"kind", "brace"}, {"wall", "w1"}}})}};
    const json joints = {{"storeys", json::array({{{"id", "1"}, {"index", 1}}})}, {"braces", json::array()}, {"columns_without_wall", json::array()},
                         {"columns", json::array({{{"column", "a"}, {"storey", 1}, {"at", {0, 0}}, {"ends", ends}}, {{"column", "b"}, {"storey", 1}, {"at", {910, 0}}, {"ends", ends}}})}};
    const json way = {{"direction", "X"}, {"eccentricity", e}, {"eccentricity_status", eStatus},
                      {"lines", json::array({{{"name", "Y1"}, {"walls", {"w1"}}, {"status", line}, {"earthquake_ratio", ratio}, {"wind_ratio", 0.5}}})}};
    return std::map<std::string, json>{{"model", model}, {"wall_lines", {{"walls", json::array({wall})}, {"storeys", json::array({{{"floor", "1"}, {"directions", json::array({way})}}})}, {"missing", json::array()}}},
                                       {"joints", joints}};
  };
  EXPECT_EQ(read("wall", answers(0.9, "within", 0.1, "within")).within, 1);
  MemberResults r = read("wall", answers(1.1, "over", 0.1, "within"));
  EXPECT_EQ(r.over, 1);
  int overs = 0;
  for (const auto& f : r.members[0].findings) overs += f.status == "over";
  EXPECT_EQ(overs, 1);  // the earthquake's; the wind's 0.5 is not told as over
  r = read("wall", answers(0.6, "within", 0.36, "over"));
  EXPECT_EQ(r.over, 1);
  EXPECT_NE(r.members[0].says.find("偏心率"), std::string::npos) << r.members[0].says;
  EXPECT_NEAR(*r.members[0].ratio, 1.2, 1e-12);
  EXPECT_EQ(read("wall", answers(0.6, "within", 0.2, "within_with_torsion")).within, 1);  // the twist is in the lines' forces already
}
TEST_F(StructCalc1, TheModelsColumnsWallsAndFoundationSayWhatToGive) {
  json r = ok("member_results", {{"group", "foundation"}});
  EXPECT_TRUE(r.at("members").empty());
  EXPECT_FALSE(r.value("missing", json::array()).empty());  // no foundation: said, not an empty answer
  house();
  for (const char* group : {"column", "wall", "foundation"}) {
    r = ok("member_results", {{"group", group}});
    if (std::string(group) != "wall") EXPECT_FALSE(r.at("members").empty()) << group;
    for (const auto& one : r.at("members")) {
      if (one.at("status") == "within") EXPECT_TRUE(one.at("missing").empty()) << one.dump();
      if (one.at("status") == "not_evaluated") EXPECT_FALSE(one.at("missing").empty()) << one.dump().substr(0, 900);  // never open without a reason
      for (const auto& t : one.at("missing")) EXPECT_EQ(t.get<std::string>().find("前の章「"), std::string::npos) << t;  // what to type, not which chapter waits
    }
  }
  EXPECT_FALSE(run("member_results", {{"group", "roof"}}).value("ok", true));
}
