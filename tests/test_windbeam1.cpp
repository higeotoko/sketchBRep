// Lane windbeam1 (docs/lanes/structurecalc.md): the 耐風梁 bent both ways, the outer columns under the wind, the axial force in the 横架材,
// 並列材 only when the person says so, and what 根太・垂木・渡りあご・bolts take away. The houses are made up here, every number is worked
// out by hand beside it; the inputs a person must give are made-up numbers, not anyone's table.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <gp.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <map>
#include <nlohmann/json.hpp>
#include <string>

#include "LinkHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/BeamDetailCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralChain.h"
#include "sbr/doc/StructuralReport.h"
#include "sbr/doc/WindBeamCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr const char* kSource = "計算テストの仮の値";
constexpr double kFb = 22.2, kFs = 1.8, kE = 7000, kShort = 2.0 / 3;  // 無等級材 すぎ
struct WindBeam1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  void refused(const std::string& command, json args, const std::string& word) {
    const std::string before = m.document().settings().projectOutline;
    const json r = run(command, args);
    EXPECT_FALSE(r.value("ok", true)) << args.dump();
    EXPECT_NE(r.dump().find(word), std::string::npos) << r.dump();
    EXPECT_EQ(before, m.document().settings().projectOutline);
  }
  static json src(json v) {
    v["source"] = kSource;
    return v;
  }
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width, double depth) {
    Modeler::MemberSpec s;
    s.start = a, s.end = b, s.section.width = width, s.section.depth = depth, s.role = role, s.materialClass = "timber";
    if (std::abs(a.Z() - b.Z()) < 1e-6) s.up = gp::DZ(), s.anchor.up = 1;
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  // 5460 x 3640, two storeys: the floor over the ground floor is there up to x 3640, the rest is a 吹抜け. The east beam has a post under its
  // middle: a 管柱, or a 通し柱 it is cut at.
  ObjectId east, eastTwo, south, across, middle;
  void house(bool through = false, bool floor = true) {
    ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3324}}}}});
    south = member("rim_beam", {0, 0, 3300}, {5460, 0, 3300}, 120, 240);
    member("rim_beam", {0, 3640, 3300}, {5460, 3640, 3300}, 120, 240);
    member("rim_beam", {0, 60, 3300}, {0, 3580, 3300}, 120, 240);
    if (through) {
      east = member("rim_beam", {5460, 60, 3300}, {5460, 1760, 3300}, 120, 240);
      eastTwo = member("rim_beam", {5460, 1880, 3300}, {5460, 3580, 3300}, 120, 240);
    } else {
      east = member("rim_beam", {5460, 60, 3300}, {5460, 3580, 3300}, 120, 240);
    }
    for (const double x : {1820.0, 3640.0}) {
      const auto id = member("floor_beam", {x, 60, 3300}, {x, 3580, 3300}, 120, 240);
      if (x == 3640) across = id;
    }
    for (const double x : {0.0, 1820.0, 3640.0, 5460.0})
      for (const double y : {0.0, 3640.0})
        if (x != 1820 || y > 0) member("column", {x, y, 540}, {x, y, 3060}, 105, 105);
    member("column", {0, 1820, 540}, {0, 1820, 3060}, 105, 105);
    middle = through ? member("through_column", {5460, 1820, 540}, {5460, 1820, 6000}, 120, 120) : member("column", {5460, 1820, 540}, {5460, 1820, 3060}, 105, 105);
    if (floor) member("floor_sheathing", {0, 1820, 3324}, {3640, 1820, 3324}, 3640, 24);
    for (const double base : {600.0, 3324.0})
      ok("create_wall", {{"points", json::array({{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}, {0, 0}})}, {"type", "exterior_lath_mortar"}, {"height", 2000}, {"base", base}});
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor_upper", {{"row", "floor_tatami"}}}, {"wall_in:exterior_lath_mortar", src({{"n_m2", 100}})}}}});
    const std::string s = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {12000, -3000, 0}, {12000, 10000, 0}, {-3000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", s}, {"source", "確認用"}});
    ok("set_project_outline", {{"items", {{"address", "横浜市青葉区架空町8番1"}}}});
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}, {"e", kE}, {"e_source", kSource}}}}}});
    ok("set_eave_check", {{"wind", {{"roughness", "III"}, {"source", kSource}, {"height_m", 6}, {"eave_height_m", 5}}}});
    ok("set_column_post_check", {{"snow", {{"region", "general"}, {"depth_cm", 30}, {"source", kSource}}}, {"column_timber", {{"row", "ungraded/sugi"}}}});
    ok("set_wind_beam", {{"sag", {{"beam", src({{"value", 120}})}, {"column", src({{"value", 120}})}}}, {"strength", {{"column_e", src({{"value", kE}})}}}});
  }
  // the cuts' sizes, so that every place of a beam has its section
  void cuts() {
    const json none = src({{"diameter_mm", 0}}), side = src({{"across_mm", 15}, {"down_mm", 180}}), top = src({{"across_mm", 30}, {"down_mm", 90}});
    ok("set_beam_detail", {{"notches", {{"beam_side", side}, {"post_top", top}, {"bolt", none}}}});
  }
  static double q() {  // H = 5.5, Ⅲ, V0 34 (tests/test_eave1.cpp works it out the same way)
    const double er = 1.7 * std::pow(5.5 / 450, 0.2);
    return 0.6 * er * er * 2.5 * 34 * 34;
  }
  static double load() { return q() * ((5000 - 3324) + (3324 - 600)) / 2000.0; }  // N/m: half of each storey's wall
  json chapter(const std::string& id) { return json::parse(chainAnswer(m.document(), id)); }
  json wind() { return chapter("wind_beams"); }
  static json of(const json& list, const std::string& id) {
    for (const auto& r : list)
      if (std::find(r.at("ids").begin(), r.at("ids").end(), json(id)) != r.at("ids").end()) return r;
    ADD_FAILURE() << id << " " << list.dump().substr(0, 900);
    return json::object();
  }
  static json check(const json& row, const std::string& what, const std::string& where = "") {
    for (const auto& c : row.at("checks"))
      if (c.at("what") == what && c.at("where").get<std::string>().find(where) != std::string::npos) return c;
    ADD_FAILURE() << what << " " << where << " not in " << row.dump().substr(0, 2500);
    return {{"ratio", -1}, {"status", ""}, {"text", ""}};
  }
  static bool says(const json& list, const std::string& text) { return list.dump().find(text) != std::string::npos; }
  static void keep(const char* name, const json& j) {  // for the other calculation (Python), when asked
    if (const char* folder = std::getenv("SBR_WINDBEAM1_OUT")) std::ofstream(std::string(folder) + "/" + name + ".json") << j.dump(1);
  }
};
}  // namespace

// ---- the arithmetic

TEST(WindBeam1Mechanics, ByHand) {
  EXPECT_NEAR(evenLoadMomentKnm(1000, 0, 4000, 2000), 1000 * 4.0 * 4 / 8 / 1000, 1e-12);
  EXPECT_NEAR(evenLoadMomentKnm(1000, 0, 4000, 1000), 1000 * 1.0 * 3 / 2 / 1000, 1e-12);
  EXPECT_EQ(evenLoadMomentKnm(1000, 0, 4000, 4000), 0);
  // 1 N/mm on 4 m, E 7000, 240 x 120^3 / 12
  EXPECT_NEAR(evenLoadSagMm(1000, 4000, 7000, 34560000), 5.0 * 256e12 / (384 * 7000 * 34560000.0), 1e-9);
  // 12 kN over 6 m into one wall 0..2 m: at its inner end 4 of the 12 have come in and all 12 gone: -8; nothing at the ends.
  const std::vector<LineWall> one = {{0, 2000, 12}};
  EXPECT_NEAR(lineAxialKn({0, 6000}, one, {}, 2000), -8, 1e-12);
  EXPECT_NEAR(lineAxialKn({0, 6000}, one, {}, 0), 0, 1e-12);
  EXPECT_NEAR(lineAxialKn({0, 6000}, one, {}, 6000), 0, 1e-12);
  // a wall over a wall hands its own on: nothing in the beam
  EXPECT_NEAR(lineAxialKn({0, 6000}, one, one, 1300), 0, 1e-12);
  // 6 kN of the upper wall at the far end carried to the lower one: 6 + (12 - 6) of the floor by then half in
  EXPECT_NEAR(lineAxialKn({0, 6000}, one, {{5000, 6000, 6}}, 3000), -12 + 3, 1e-12);
  // 告示第1452号ただし書
  EXPECT_EQ(parallelFactor("目視等級区分", false), 1.15);
  EXPECT_EQ(parallelFactor("無等級材", true), 1.25);
  EXPECT_EQ(parallelFactor("機械等級区分", false), 1);
  EXPECT_EQ(parallelFactor("機械等級区分", true), 1.15);
}

// ---- 1) 耐風梁

TEST_F(WindBeam1, TheTubeColumnDoesNotHoldItSideways) {
  house();
  cuts();
  const json r = wind();
  keep("tube", {{"wind_beams", r}, {"beam_details", chapter("beam_details")}});
  const json row = of(r.at("beams"), east);
  const double length = row.at("span_mm"), w = load();
  EXPECT_NEAR(length, 3640, 130);  // not the 1820 between the posts
  EXPECT_EQ(row.at("held")[0].at("kind"), "beam");
  EXPECT_EQ(row.at("held")[1].at("kind"), "beam");
  EXPECT_NEAR(row.at("load_n_m").get<double>(), w, 0.1);
  // both ways at the place that says: the vertical moment and the net sections are beam_details' own
  const json details = of(chapter("beam_details").at("beams"), east);
  const double mw = w * length * length / 8 / 1e9;
  double most = 0;
  for (const auto& s : details.at("spans"))
    for (const auto& p : s.at("level_time").at("places")) {
      const double a = p.at("from_mm"), z = p.at("to_mm");  // the wind's moment is the largest where the place is nearest to the middle
      const double from = row.at("held")[0].at("at_mm"), at = std::clamp(from + length / 2, std::max(a, from), std::min(z, from + length));
      const double here = w * (at - from) * (from + length - at) / 2 / 1e9;
      const double zx = 120.0 * 240 * 240 / 6 * p.at("factor").get<double>(), zy = 240.0 * 120 * 120 / 6 * p.at("weak_factor").get<double>();
      most = std::max(most, p.at("moment_knm").get<double>() * 1e6 / zx / (kShort * kFb) + here * 1e6 / zy / (kShort * kFb));
    }
  EXPECT_GT(most, mw * 1e6 / (240.0 * 120 * 120 / 6) / (kShort * kFb));  // more than the wind by itself
  double told = 0;
  for (const auto& c : row.at("checks"))
    if (c.at("what") == "bending") told = std::max(told, c.at("ratio").get<double>());
  EXPECT_NEAR(told, most, 2e-3) << row.dump(1);
  // the sideways たわみ and its limit
  const json sag = check(row, "deflection");
  EXPECT_NEAR(sag.at("ratio").get<double>() * length / 120, row.at("deflection_mm").get<double>(), 0.03);
  EXPECT_GE(row.at("deflection_mm").get<double>(), 5 * w / 1000 * std::pow(length, 4) / (384 * kE * 240 * std::pow(120, 3) / 12) - 1e-3);
  // the south beam: only the part beside the 吹抜け, from the beam across
  const json s = of(r.at("beams"), south);
  EXPECT_NEAR(s.at("held")[0].at("at_mm").get<double>(), 3640, 1);
  EXPECT_EQ(s.at("held")[0].at("kind"), "beam");
  EXPECT_NEAR(s.at("span_mm").get<double>(), 1820, 70);
}

// Lane structfig1: the beams across at its two ends take w l / 2 each along themselves, until the floor does.
TEST_F(WindBeam1, TheBeamAcrossTakesItsEndForce) {
  // A house with every input: one rim beam is said to be a 耐風梁. Each beam that holds it: the sum of w l / 2 of the spans that end there.
  test::LinkCall call = [this](const std::string& c, json a) { return ok(c, std::move(a)); };
  test::linkHouse(m, call, true);
  test::linkLoads(call);
  test::linkEverything(call);
  const json before = wind();
  EXPECT_FALSE(says(before.at("axial"), "耐風梁の横の支え・暴風時"));
  const json details = chapter("beam_details");
  for (const auto& b : details.at("beams"))
    if (b.at("kind") == "rim_beam") {
      json chosen = json::object();
      chosen[b.at("id").get<std::string>()] = true;
      ok("set_eave_check", {{"wind_beams", chosen}});
      break;
    }
  const json r = wind();
  ASSERT_FALSE(r.at("beams").empty()) << r.dump().substr(0, 900);
  std::map<std::string, double> ends;
  for (const auto& row : r.at("beams")) {
    ASSERT_TRUE(row.at("load_n_m").is_number()) << row.dump(1);
    for (const auto& held : row.at("held"))
      if (held.contains("beams")) {
        EXPECT_EQ(held.at("floor"), true) << held.dump();
        ends[held.at("beams")[0].get<std::string>()] += row.at("load_n_m").get<double>() * row.at("span_mm").get<double>() / 2 / 1e6;
      }
  }
  ASSERT_FALSE(ends.empty()) << r.at("beams").dump(1).substr(0, 3000);
  int told = 0;
  for (const auto& [id, kn] : ends) {
    const json row = of(r.at("axial"), id);
    char text[96];
    std::snprintf(text, sizeof text, "＝%.2f kN（床へ渡すまで減らさない）", kn);
    for (const auto& c : row.at("checks"))
      if (c.at("label").get<std::string>().find("耐風梁の横の支え・暴風時") != std::string::npos) {
        ++told;
        EXPECT_NE(c.at("text").get<std::string>().find(text), std::string::npos) << text << c.dump(1);
        EXPECT_GT(c.at("ratio").get<double>(), 0);
      }
    EXPECT_GE(row.at("n_kn").get<double>(), kn - 2e-3);
  }
  EXPECT_EQ(told, static_cast<int>(ends.size()));
}
TEST_F(WindBeam1, WithNoFloorTheEndForceHasNowhereToGo) {
  house(false, false);
  cuts();
  ok("set_eave_check", {{"wind_beams", {{east, true}}}});
  const json r = wind();
  if (r.at("beams").empty()) GTEST_SKIP();
  const json s = of(r.at("axial"), south);
  EXPECT_EQ(s.at("status"), "not_evaluated");
  EXPECT_TRUE(says(s, "渡す先が読めません")) << s.dump(1);
}

TEST_F(WindBeam1, TheThroughColumnHoldsItAndTakesTheWind) {
  house(true);
  cuts();
  const json r = wind();
  keep("through", {{"wind_beams", r}, {"beam_details", chapter("beam_details")}, {"posts", chapter("posts")}});
  const json one = of(r.at("beams"), east), two = of(r.at("beams"), eastTwo);
  EXPECT_NEAR(one.at("span_mm").get<double>(), 1820, 70);
  EXPECT_EQ(one.at("held")[1].at("kind"), "through_column");
  EXPECT_EQ(two.at("held")[0].at("kind"), "through_column");
  const double wide = (one.at("span_mm").get<double>() + two.at("span_mm").get<double>()) / 2;
  // the column has half of each sideways span
  const json column = of(r.at("columns"), middle);
  json post;
  const json posts = chapter("posts");
  for (const auto& c : posts.at("columns"))
    if (c.at("key") == column.at("key")) post = c;
  ASSERT_TRUE(post.is_object());
  ASSERT_FALSE(post.at("face").empty()) << post.dump().substr(0, 900);
  const json face = post.at("face")[0];
  EXPECT_EQ(face.at("wind"), "X");
  EXPECT_NEAR(face.at("width_mm").get<double>(), wide, 70);
  const double l = face.at("length_mm").get<double>() / 1000, b = face.at("width_mm").get<double>() / 1000, wl = q() * b;
  EXPECT_NEAR(check(column, "shear").at("ratio").get<double>(), 1.5 * wl * l / 2 / (120.0 * 120 * post.at("section_factor").get<double>()) / (kShort * kFs), 2e-3);
  EXPECT_NEAR(column.at("deflection_mm").get<double>(), 5 * wl / 1000 * std::pow(l * 1000, 4) / (384 * kE * std::pow(120, 4) / 12 * post.at("section_factor").get<double>()), 0.05) << column.dump(1);
  // the same bending with N as the columns' own chapter, told and not counted again
  EXPECT_TRUE(check(column, "bending").at("reference").get<bool>());
  EXPECT_FALSE(says(r.at("report").at("ratios"), "軸力＋面外の風の曲げ"));
}

TEST_F(WindBeam1, WhatIsNotThereIsNotAPass) {
  house();
  json r = wind();  // nothing said of the cuts
  json row = of(r.at("beams"), east);
  EXPECT_NE(row.at("status"), "within");
  EXPECT_NE(r.at("status"), "within");
  EXPECT_FALSE(says(r.at("missing"), "多雪区域")) << r.at("missing");  // told once, with the columns' inputs
  cuts();
  ok("set_wind_beam", {{"sag", nullptr}});
  row = of(wind().at("beams"), east);
  EXPECT_EQ(check(row, "deflection").at("status"), "not_evaluated");
  EXPECT_TRUE(row.at("deflection_mm").is_number());
  EXPECT_TRUE(says(row.at("missing"), "横のたわみの限度"));
  // no roughness: no wind
  ok("set_eave_check", {{"wind", nullptr}});
  row = of(wind().at("beams"), east);
  EXPECT_EQ(row.at("status"), "not_evaluated");
  EXPECT_FALSE(row.at("missing").empty());
}

TEST_F(WindBeam1, NoFloorInTheModelIsAsked) {
  house(false, false);
  const json r = wind();
  EXPECT_TRUE(r.at("beams").empty());
  EXPECT_TRUE(says(r.at("missing"), "拾えません")) << r.at("missing");
  EXPECT_EQ(r.at("status"), "not_evaluated");
}

TEST_F(WindBeam1, ThePersonsHoldAndJointAndEnd) {
  house();
  cuts();
  const std::string key = of(wind().at("beams"), east).at("key");
  ok("set_wind_beam", {{"held", {{key, json::array({src({{"value", 1820}})})}}}, {"end", {{"all", src({{"value", 5}})}}}});
  const json r = wind();
  int spans = 0;
  for (const auto& b : r.at("beams"))
    if (b.at("key") == key) {
      ++spans;
      EXPECT_NEAR(b.at("span_mm").get<double>(), 1820, 70);
      EXPECT_NEAR(check(b, "end").at("ratio").get<double>(), load() * b.at("span_mm").get<double>() / 1000 / 2 / 1000 / 5, 1e-3);
    }
  EXPECT_EQ(spans, 2);
  ASSERT_TRUE(m.undo());  // both in one step
  EXPECT_NEAR(of(wind().at("beams"), east).at("span_mm").get<double>(), 3640, 130);
}

TEST_F(WindBeam1, AJointInTheSidewaysSpan) {
  // the east beam of two pieces joined 300 past the post
  house(false);
  ASSERT_TRUE(m.remove({east}));
  east = member("rim_beam", {5460, 60, 3300}, {5460, 2120, 3300}, 120, 240);
  eastTwo = member("rim_beam", {5460, 2120, 3300}, {5460, 3580, 3300}, 120, 240);
  json row = of(wind().at("beams"), east);
  EXPECT_NEAR(row.at("span_mm").get<double>(), 3640, 130);
  EXPECT_EQ(check(row, "splice").at("status"), "not_evaluated");
  EXPECT_TRUE(says(row.at("missing"), "継手"));
  ok("set_wind_beam", {{"splice", {{"all", src({{"value", 4}})}}}});
  row = of(wind().at("beams"), east);
  const double a = row.at("held")[0].at("at_mm"), b = row.at("held")[1].at("at_mm");
  EXPECT_NEAR(check(row, "splice").at("ratio").get<double>(), load() * (2120 - a) * (b - 2120) / 2 / 1e9 / 4, 2e-3);
}

// ---- 2) the axial force: tests/LinkHouse.h's house, 8 x 6 bays, a wall of 2 bays at each end of its four sides

TEST_F(WindBeam1, TheAxialForceOfTheLinesAndTheEdges) {
  test::LinkCall call = [this](const std::string& c, json a) { return ok(c, std::move(a)); };
  test::linkHouse(m, call);
  test::linkLoads(call);
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}, {"e", kE}, {"e_source", kSource}}}}}});
  cuts();
  const json r = wind(), walls = chapter("wall_lines"), floors = chapter("diaphragm");
  keep("link", {{"wind_beams", r}, {"wall_lines", walls}, {"diaphragm", floors}, {"beam_details", chapter("beam_details")}});
  ASSERT_FALSE(r.at("axial").empty()) << r.dump().substr(0, 900);
  const auto line = [&](int storey) {
    for (const auto& l : walls.at("storeys")[storey].at("directions")[0].at("lines"))
      if (std::abs(l.at("at_mm").get<double>()) < 1) return l.at("qe_kn").get<double>();
    return -1.0;
  };
  // The south line: walls 0-2 and 6-8 of 8 bays, the same up and down, each with half: at 2 bays |2/8 - 1/2| of what the floor puts in.
  const double p = line(0), up = line(1);
  ASSERT_GT(p, up);
  int seen = 0;
  for (const auto& row : r.at("axial")) {
    if (row.at("place").get<std::string>().rfind("Y 0（", 0) != 0) continue;
    for (const auto& c : row.at("checks")) {
      if (c.at("label").get<std::string>().find("耐力壁の通り・地震時") == std::string::npos) continue;
      const bool top = row.at("kind") != "rim_beam" && row.at("kind") != "floor_beam";
      char text[64];
      std::snprintf(text, sizeof text, "|N|＝%.2f kN", (top ? up : p - up) / 4);
      if (c.at("text").get<std::string>().find(text) != std::string::npos) ++seen;
    }
  }
  EXPECT_GE(seen, 1) << r.at("axial").dump(1).substr(0, 6000);
  // the edges: the diaphragm's own forces, no other number
  for (const auto& row : r.at("axial"))
    for (const auto& c : row.at("checks"))
      if (c.at("status") == "within") EXPECT_TRUE(c.at("missing").empty());
}

TEST_F(WindBeam1, ThePersonsAxialForceByHand) {
  house();
  cuts();
  const std::string key = [&] {
    const json details = chapter("beam_details");
    for (const auto& b : details.at("beams"))
      if (std::find(b.at("ids").begin(), b.at("ids").end(), json(across)) != b.at("ids").end()) return b.at("key").get<std::string>();
    return std::string();
  }();
  // the model has no wall calculation: not evaluated; with the person's own force it is
  json row = of(wind().at("axial"), across);
  EXPECT_EQ(row.at("status"), "not_evaluated");
  ok("set_wind_beam", {{"axial", {{key, src({{"value", 12}})}}}});
  row = of(wind().at("axial"), across);
  keep("axial", {{"wind_beams", wind()}, {"beam_details", chapter("beam_details")}});
  const json span = of(chapter("beam_details").at("beams"), across).at("spans")[0], level = span.at("level_time");
  const double l = span.at("to_mm").get<double>() - span.at("from_mm").get<double>(), lambda = l / (120 / std::sqrt(12.0)), eta = lambda <= 30 ? 1 : lambda <= 100 ? 1.3 - 0.01 * lambda : 3000 / (lambda * lambda);
  double most = 0;
  for (const auto& p : level.at("places")) {
    const double a = 120.0 * 240 * p.at("area_factor").get<double>();
    const double sigma = 12000 / a, pull = sigma / (kShort * 13.5), push = sigma / (eta * kShort * 17.7);  // 告示第1452号 すぎ: Ft 13.5, Fc 17.7
    most = std::max(most, p.at("moment_knm").get<double>() * 1e6 / (120.0 * 240 * 240 / 6 * p.at("factor").get<double>()) / (kShort * kFb) + std::max(pull, push));
  }
  EXPECT_NEAR(check(row, "axial").at("ratio").get<double>(), most, 2e-3) << row.dump(1) << level.dump(1);
}

// ---- 3) 並列材: only when the person says so

TEST_F(WindBeam1, ParallelOnlyWhenThePersonSaysSo) {
  house();
  cuts();
  const auto beam = [&] { return of(chapter("beam_details").at("beams"), across); };
  const json before = beam();
  EXPECT_NEAR(before.at("spans")[0].at("level_time").at("parallel").get<double>(), 1, 1e-12);
  const std::string key = before.at("key");
  refused("set_beam_detail", {{"parallel", {{key, {{"panel", true}}}}}}, "出典");
  ok("set_beam_detail", {{"parallel", {{key, src({{"panel", true}})}}}});
  const json after = beam();
  EXPECT_NEAR(after.at("spans")[0].at("level_time").at("parallel").get<double>(), 1.25, 1e-12);
  const auto most = [](const json& b) {
    double r = 0;
    for (const auto& c : b.at("spans")[0].at("checks"))
      if (c.at("what") == "bending" && c.at("ratio").is_number()) r = std::max(r, c.at("ratio").get<double>());
    return r;
  };
  ASSERT_GT(most(before), 0);
  EXPECT_NEAR(most(before) / most(after), 1.25, 2e-2);
  ok("set_beam_detail", {{"parallel", {{key, nullptr}}}});
  EXPECT_NEAR(most(beam()), most(before), 1e-9);
}

// ---- 4) what is cut out

TEST_F(WindBeam1, JoistsAndCrossingBeamsAreReadFromTheModel) {
  house();
  cuts();
  const auto beam = [&] { return of(chapter("beam_details").at("beams"), across); };
  // 45 x 60 joists along X let 15 into the beam at x 3640 (top 3300): read as they are, nothing to type
  for (const double y : {900.0, 1355.0, 1810.0, 2265.0}) member("joist", {1820, y, 3345}, {3640, y, 3345}, 45, 60);
  json b = beam();
  bool own = false;
  // (b is kept: a range-for over a temporary's part would not be)
  for (const auto& p : b.at("spans")[0].at("level_time").at("places"))
    if (p.at("where").get<std::string>().find("根太") != std::string::npos) {
      own = true;
      EXPECT_LT(p.at("factor").get<double>(), 1);
      EXPECT_TRUE(p.at("missing").empty()) << p;
    }
  EXPECT_TRUE(own) << b.dump(1).substr(0, 4000);
}

TEST_F(WindBeam1, JoistsThatOnlyTouchAreAsked) {
  house();
  cuts();
  for (const double y : {900.0, 1355.0}) member("joist", {1820, y, 3360}, {3640, y, 3360}, 45, 60);
  const auto beam = [&] { return of(chapter("beam_details").at("beams"), across); };
  EXPECT_TRUE(says(beam().at("missing"), "根太")) << beam().at("missing");
  EXPECT_NE(beam().at("status"), "within");
  ok("set_beam_detail", {{"notches", {{"joist", src({{"down_mm", 0}})}}}});  // they only rest on it
  EXPECT_FALSE(says(beam().at("missing"), "根太")) << beam().at("missing");
  // 30 down over the whole width: a beam of 210
  ok("set_beam_detail", {{"notches", {{"joist", src({{"down_mm", 30}})}}}});
  double least = 1;
  const json cut = beam();
  for (const auto& p : cut.at("spans")[0].at("level_time").at("places"))
    if (p.at("where").get<std::string>().find("根太") != std::string::npos) least = std::min(least, p.at("factor").get<double>());
  EXPECT_NEAR(least, std::pow(210.0 / 240, 2), 1e-4) << cut.at("spans")[0].at("level_time");
}

TEST_F(WindBeam1, TheBoltsHoles) {
  house();
  cuts();
  ok("set_beam_detail", {{"notches", {{"bolt", nullptr}}}});
  const auto beam = [&] { return of(chapter("beam_details").at("beams"), south); };
  EXPECT_TRUE(says(beam().at("missing"), "ボルト")) << beam().at("missing");
  ok("set_beam_detail", {{"notches", {{"bolt", src({{"diameter_mm", 13}, {"from_top_mm", 120}})}}}});
  EXPECT_FALSE(says(beam().at("missing"), "ボルト")) << beam().at("missing");
}

// ---- the inputs, the command, the 計算書

TEST_F(WindBeam1, WhatHasNoSourceIsRefused) {
  house();
  refused("set_wind_beam", {{"splice", {{"all", {{"value", 4}}}}}}, "出典");
  refused("set_wind_beam", {{"sag", {{"roof", src({{"value", 120}})}}}}, "beam・column");
  refused("set_wind_beam", {{"axial", {{"member:nobody", src({{"value", 3}})}}}}, "member:nobody");
  refused("set_wind_beam", {{"strength", {{"beam_ft", src({{"value", -3}})}}}}, "数です");
}

TEST_F(WindBeam1, TheSameInTheCommandAndTheReport) {
  house();
  cuts();
  const json r = wind(), told = ok("wind_beam_checks");
  EXPECT_EQ(told.at("beams"), r.at("beams"));
  EXPECT_EQ(told.at("counts"), r.at("counts"));
  EXPECT_TRUE(ok("wind_beam_checks", {{"group", "columns"}}).at("beams").empty());
  EXPECT_EQ(ok("wind_beam_checks", {{"group", "beams"}, {"key", east}}).at("beams").size(), 1u);
  const std::string report = structuralReportJson(m.document());
  EXPECT_NE(report.find("耐風梁（鉛直の荷重と面外の風）"), std::string::npos);
  EXPECT_NE(report.find("外周の柱（面外の風）"), std::string::npos);
}
