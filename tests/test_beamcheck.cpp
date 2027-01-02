// Lane beamcheck (docs/lanes/beamcheck.md): the reference check of the beams that carry an upper storey's column:
// the table of 告示第1452号, the beams' timber as an input, the column's load from the roof over it, the loads on the
// beam (column, wall, floor, the beams it carries) and the comparison (曲げ・せん断 against 令第89条's 1.1F/3, たわみ as
// 告示第1459号), checked against hand calculations on small frames placed by hand.
#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionRoofFit.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct BeamCheck : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  std::string refused(const std::string& command, json args) {
    const json r = run(command, args);
    EXPECT_FALSE(r.value("ok", true)) << command;
    return r.value("error", std::string());
  }
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width = 120, double depth = 0) {
    Modeler::MemberSpec s;
    s.start = a;
    s.end = b;
    s.section.width = width;
    s.section.depth = depth > 0 ? depth : width;
    s.role = role;
    s.materialClass = "timber";
    if (std::abs(a.Z() - b.Z()) < 1e-6) {  // a lying member: its line is its top
      s.up = gp::DZ();
      s.anchor.up = 1;
    }
    auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  // Two lines 3 m apart (y 0 and 3000): on each a sill on its foundation, ground columns at x 1000 and 5000 and a 胴差
  // 120 x `depth` (top 3000) from x 0 to 6000; a 床梁 across at x 3000. A 片流れ roof (金属板: 薄鉄板ぶき 200 N/㎡)
  // bearing at 5600 over the whole plan, and the ceiling 合板張 150 N/㎡.
  ObjectId rim[2], cross, roof;
  void frame(double depth = 240, bool pieces = false) {
    for (int line = 0; line < 2; ++line) {
      const double y = line * 3000.0;
      const auto sill = member("sill", {0, y, 540}, {6000, y, 540});
      auto f = m.generateFoundation(json{{"inputs", {{"sources", {sill}}}}}.dump());
      ASSERT_TRUE(f) << f.error();
      member("column", {1000, y, 540}, {1000, y, 3000 - depth}, 105);
      member("column", {5000, y, 540}, {5000, y, 3000 - depth}, 105);
      if (pieces && line == 1) {  // the far line cut into 910 pieces, as a frame's 小梁 are
        for (double x = 0; x < 5999; x += 1000) rim[line] = member("rim_beam", {x, y, 3000}, {x + 1000, y, 3000}, 120, depth);
        continue;
      }
      rim[line] = member("rim_beam", {0, y, 3000}, {6000, y, 3000}, 120, depth);
    }
    cross = member("floor_beam", {3000, 0, 3000}, {3000, 3000, 3000}, 120, 240);
    roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 3000}, {0, 3000}})}, {"kind", "shed"}, {"height", 5600},
                              {"pitch", 3}, {"eave", 600}, {"gable_eave", 400}, {"fall", {0, 1}}}).at("id");
    ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}}}});
  }
  // The whole roof's weight with its ceiling (N): what one column alone under it takes.
  double roofWeight() {
    double n = 0;
    for (const auto& r : construction::roofsToFit(m.document(), gp_Trsf())) {
      for (const auto& p : r.planes) n += p.planArea() / 1e6 * std::sqrt(1 + p.slope() * p.slope()) * 200;
      n += 6.0 * 3.0 * 150;
    }
    return n;
  }
  json beams() {
    const json all = json::parse(upperColumnBeamChecks(m.document()));
    return all;
  }
  json beamOf(const json& all, const std::string& id) {
    for (const auto& b : all.at("beams"))
      for (const auto& piece : b.at("beams"))
        if (piece == id) return b;
    return json();
  }
};
}  // namespace

// The table is the notice's: a few rows of each 号, and how many there are.
TEST(BeamCheckTable, TheRowsAreTheNotices) {
  const auto fb = [](const char* id) {
    const auto* r = timberStrengthRow(id);
    return r ? r->fb : -1.0;
  };
  const auto fs = [](const char* id) {
    const auto* r = timberStrengthRow(id);
    return r ? r->fs : -1.0;
  };
  EXPECT_EQ(timberStrengthRows().size(), 54u + 49u + 6u + 37u + 33u + 66u + 22u);  // lanes wood1・wood2: + 集成材 37 + 33 (同一等級 by laminae), LVL 66; structfig1: B種 LVL 22
  EXPECT_EQ(fb("visual/akamatsu/ko1"), 33.6);
  EXPECT_EQ(fb("visual/beimatsu/ko2"), 22.8);
  EXPECT_EQ(fb("visual/hinoki/otsu3"), 23.4);
  EXPECT_EQ(fb("visual/ezomatsu_todomatsu/otsu3"), 9.0);
  EXPECT_EQ(fb("visual/sugi/ko3"), 22.2);
  EXPECT_EQ(fs("visual/beimatsu/ko1"), 2.4);
  EXPECT_EQ(fs("visual/hinoki/ko1"), 2.1);
  EXPECT_EQ(fs("visual/sugi/ko1"), 1.8);
  EXPECT_EQ(fb("machine/beimatsu/E110"), 30.6);
  EXPECT_EQ(fb("machine/beimatsu/E50"), -1.0);  // the first group starts at E70
  EXPECT_EQ(fb("machine/hinoki/E90"), 30.6);
  EXPECT_EQ(fb("machine/karamatsu/E50"), 13.8);
  EXPECT_EQ(fb("machine/sugi/E70"), 29.4);
  EXPECT_EQ(fb("machine/sugi/E150"), 51.6);
  EXPECT_EQ(fs("machine/sugi/E70"), 1.8);       // "樹種に応じ、前号の表の基準強度による"
  EXPECT_EQ(fs("machine/dahurica_karamatsu/E90"), 2.1);
  EXPECT_EQ(fb("ungraded/matsu"), 28.2);
  EXPECT_EQ(fb("ungraded/sugi"), 22.2);
  EXPECT_EQ(fs("ungraded/hinoki"), 2.1);
  EXPECT_EQ(fb("ungraded/kashi"), 38.4);
  EXPECT_NE(timberStrengthBasis().find("第1452号"), std::string::npos);
}

// The beams' timber: a row or the person's own values with their source; the Young's modulus needs its source; what
// is wrong is said and nothing changes; read back, undone, and kept in the file.
TEST_F(BeamCheck, TheTimberIsAnInputReadBackAndSaved) {
  const auto roleOf = [&](const std::string& role) {
    const json all = ok("beam_timber");
    for (const auto& r : all.at("roles"))
      if (r.at("role") == role) return r;
    return json();
  };
  EXPECT_EQ(roleOf("default").at("from"), "none");
  EXPECT_EQ(ok("beam_timber").at("table").size(), 109u + 37u + 33u + 66u + 22u);  // lanes wood1・wood2・structfig1: 集成材・LVL
  const auto before = serializeDocument(m.document());
  EXPECT_NE(refused("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E60"}}}}}}).find("告示第1452号の行"), std::string::npos);
  EXPECT_NE(refused("set_beam_timber", {{"roles", {{"default", {{"fb", 30.0}, {"fs", 3.0}}}}}}).find("出典"), std::string::npos);
  EXPECT_NE(refused("set_beam_timber", {{"roles", {{"default", {{"fb", 30.0}}}}}}).find("両方"), std::string::npos);
  EXPECT_NE(refused("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}, {"e", 7000}}}}}}).find("ヤング係数の出典"), std::string::npos);
  EXPECT_NE(refused("set_beam_timber", {{"roles", {{"post", {{"row", "ungraded/sugi"}}}}}}).find("梁の役"), std::string::npos);
  EXPECT_EQ(serializeDocument(m.document()), before);
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}, {"e", 6900}, {"e_source", "材の規格（試験の例）"}}},
                                   {"rim_beam", {{"fb", 30.0}, {"fs", 3.0}, {"source", "集成材の告示（試験の例）"}}}}}});
  EXPECT_EQ(roleOf("default").at("fb"), 29.4);
  EXPECT_EQ(roleOf("default").at("e"), 6900);
  EXPECT_EQ(roleOf("floor_beam").at("from"), "default");
  EXPECT_EQ(roleOf("floor_beam").at("fs"), 1.8);
  EXPECT_EQ(roleOf("rim_beam").at("from"), "given");
  EXPECT_EQ(roleOf("rim_beam").at("fb"), 30.0);
  EXPECT_TRUE(roleOf("rim_beam").at("e").is_null());  // its own choice has none: not taken from the default
  // Saved and loaded.
  const auto path = std::filesystem::temp_directory_path() / "sbr_beamcheck_roundtrip.sbr";
  ASSERT_TRUE(m.saveCopy(path.string()));
  Modeler other;
  ASSERT_TRUE(other.load(path.string()));
  EXPECT_EQ(other.document().settings().beamTimber, m.document().settings().beamTimber);
  std::filesystem::remove(path);
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(roleOf("default").at("from"), "none");
}

// One column on a 胴差 between two ground columns, the roof over it alone: the column's load is the roof's (surface x
// 200 + ceiling x 150), the beam's moment P a b / L, shear the larger reaction, and the たわみ the textbook's.
TEST_F(BeamCheck, AColumnOnABeamIsWorkedOutByHand) {
  frame(300);
  const auto upper = member("column", {2000, 0, 3000}, {2000, 0, 5600}, 105);
  // Without the timber: not evaluated, and what to enter is said.
  json all = beams();
  ASSERT_EQ(all.at("beams").size(), 1u) << all.dump().substr(0, 800);
  json b = all.at("beams")[0];
  EXPECT_EQ(b.at("status"), "not_evaluated");
  EXPECT_NE(b.at("reason").get<std::string>().find("梁の材（樹種・等級）が入っていません"), std::string::npos) << b.dump();
  EXPECT_EQ(all.at("counts").at("not_evaluated"), 1);
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}}}}}});
  all = beams();
  b = beamOf(all, rim[0]);
  ASSERT_TRUE(b.is_object()) << all.dump().substr(0, 800);
  const double P = roofWeight();
  ASSERT_GT(P, 3000);
  ASSERT_EQ(b.at("columns").size(), 1u);
  EXPECT_EQ(b.at("columns")[0].at("id"), upper);
  EXPECT_NEAR(b.at("columns")[0].at("load_kn").get<double>(), P / 1000, P / 1000 * 0.02) << b.dump();
  EXPECT_EQ(b.at("span_mm"), 4000);
  EXPECT_EQ(b.at("section").at("width_mm"), 120);
  EXPECT_EQ(b.at("section").at("depth_mm"), 300);
  // The floor: the other 胴差 is 3000 away on one side: 1500 wide; (340 畳敷 + 150 天井 + 100 床ばり) and 1,800 積載.
  EXPECT_EQ(b.at("loads").at("floor_width_mm"), 1500);
  EXPECT_NEAR(b.at("loads").at("floor_dead_kn").get<double>(), 590 * 1.5 * 4 / 1000, 0.01);
  EXPECT_NEAR(b.at("loads").at("live_kn").get<double>(), 1800 * 1.5 * 4 / 1000, 0.01);
  EXPECT_EQ(b.at("loads").at("walls_kn"), 0);
  // By hand: the column 1000 from the left support of a 4000 span, and w = (590 + 1800) x 1.5 N/m over it.
  const double p = b.at("columns")[0].at("load_kn").get<double>() * 1000, w = 2390 * 1.5 / 1000, L = 4000;
  const double left = p * 3000 / L + w * L / 2;
  // The moment is largest where the shear changes sign: under the column, or past it where left - p - w x = 0.
  const double x = (left - p) / w > 1000 ? (left - p) / w : 1000;
  const double moment = left * x - w * x * x / 2 - (x > 1000 ? p * (x - 1000) : 0);
  const double Z = 120.0 * 300 * 300 / 6, A = 120.0 * 300;
  EXPECT_NEAR(b.at("bending").at("stress").get<double>(), moment / Z, moment / Z * 0.01 + 0.01) << b.dump();
  EXPECT_NEAR(b.at("bending").at("allowable").get<double>(), 1.1 * 22.2 / 3, 0.01);
  // Lane beamgap3: the beam goes on 1000 past its supports with the floor: that load, at 500 out, takes the other support up and this one more.
  EXPECT_NEAR(b.at("shear").at("stress").get<double>(), 1.5 * (left + w * 1000 * 500 / L) / A, 0.01);
  EXPECT_NEAR(b.at("shear").at("allowable").get<double>(), 1.1 * 1.8 / 3, 0.01);
  // たわみ: D/l = 300/4000 <= 1/12: needed; no Young's modulus: said, the rest is worked out.
  EXPECT_EQ(b.at("deflection").at("status"), "not_evaluated");
  EXPECT_EQ(b.at("status"), "not_evaluated");
  EXPECT_NE(b.at("reason").get<std::string>().find("ヤング係数"), std::string::npos);
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}, {"e", 7000}, {"e_source", "試験の例"}}}}}});
  b = beamOf(beams(), rim[0]);
  // The live load for the たわみ: 600 (令第85条 (は)); the column's part a (L2 - a2)^1.5 / (9 sqrt3 E I L), the
  // uniform part 5 w L4 / 384 E I: their largest are not at the same place, so the sum is an upper bound.
  const double I = 120.0 * 300 * 300 * 300 / 12, E = 7000, wSag = (590 + 600) * 1.5 / 1000;
  const double point = p * 1000 * std::pow(L * L - 1000.0 * 1000, 1.5) / (9 * std::sqrt(3.0) * E * I * L);
  const double spread = 5 * wSag * L * L * L * L / (384 * E * I);
  const double delta = b.at("deflection").at("delta_mm").get<double>();
  EXPECT_LE(delta, point + spread + 0.01);
  EXPECT_GE(delta, (point + spread) * 0.95);
  const bool within = delta * 2 / L <= 1.0 / 250;
  EXPECT_EQ(b.at("deflection").at("status"), within ? "within" : "over");
  EXPECT_NE(b.at("text").get<std::string>().find("変形増大係数 2"), std::string::npos) << b.at("text");
  EXPECT_NE(all.at("notice").get<std::string>().find("構造計算書ではありません"), std::string::npos);
}

// A deeper beam (D/l > 1/12): the たわみ needs no check (告示第1459号 第一), so no Young's modulus is asked for; a wall
// standing on the beam is counted; a slender one is over.
TEST_F(BeamCheck, DeepBeamsNeedNoDeflectionCheckAndWallsAreCounted) {
  frame(360, true);
  member("column", {2000, 0, 3000}, {2000, 0, 5600}, 105);
  ok("set_beam_timber", {{"roles", {{"rim_beam", {{"row", "machine/beimatsu/E110"}}}}}});
  json b = beamOf(beams(), rim[0]);
  ASSERT_TRUE(b.is_object());
  EXPECT_EQ(b.at("deflection").at("status"), "not_needed") << b.dump();
  EXPECT_EQ(b.at("loads").at("floor_width_mm"), 1500);  // the line beside it is in pieces: still the floor's other side
  EXPECT_EQ(b.at("status"), "within") << b.dump();
  EXPECT_NEAR(b.at("bending").at("allowable").get<double>(), 1.1 * 30.6 / 3, 0.01);
  const double before = b.at("bending").at("stress").get<double>();
  // A wall on the beam's line from x 0 to 6000, 2600 high: ラスモルタル 640 outside; its inside has no row: said.
  ok("create_wall", {{"points", json::array({{0, 0}, {6000, 0}})}, {"type", "exterior_lath_mortar"}, {"height", 2600}, {"base", 3000}});
  b = beamOf(beams(), rim[0]);
  EXPECT_EQ(b.at("status"), "not_evaluated");
  EXPECT_NE(b.at("reason").get<std::string>().find("梁の上の壁の重さ"), std::string::npos) << b.dump();
  const json parts = ok("load_inputs").at("parts");
  json given = {{"ceiling", {{"row", "ceiling_board"}}}};
  for (const auto& p : parts)
    if (p.at("key").get<std::string>().rfind("wall_in:", 0) == 0) given[p.at("key").get<std::string>()] = {{"row", "wall_board"}};
  ok("set_load_inputs", {{"parts", given}});
  b = beamOf(beams(), rim[0]);
  EXPECT_EQ(b.at("status"), "within") << b.dump();
  // (lane beamgap3: an outer wall on the high side of the 片流れ goes on up to the roof, 3000 x 0.3)
  EXPECT_NEAR(b.at("loads").at("walls_kn").get<double>(), (150 + 640 + 100) * (2.6 + 0.9) * 4 / 1000, 0.05) << b.dump();
  EXPECT_GT(b.at("bending").at("stress").get<double>(), before);
}

// A column on a 床梁 carried by the two 胴差: the 床梁 is checked, and each 胴差 gets half the column's load where the
// 床梁 lands on it.
TEST_F(BeamCheck, WhatABeamCarriesIsHandedDownToTheBeamsUnderIt) {
  frame(300);
  member("column", {3000, 1500, 3000}, {3000, 1500, 5600}, 105);
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/matsu"}, {"e", 9000}, {"e_source", "試験の例"}}}}}});
  const json all = beams();
  ASSERT_EQ(all.at("beams").size(), 3u) << all.dump().substr(0, 1200);
  const json c = beamOf(all, cross), r0 = beamOf(all, rim[0]), r1 = beamOf(all, rim[1]);
  const double P = c.at("columns")[0].at("load_kn").get<double>();
  EXPECT_NEAR(P, roofWeight() / 1000, roofWeight() / 1000 * 0.02);
  EXPECT_EQ(c.at("span_mm"), 3000);
  EXPECT_EQ(c.at("loads").at("floor_width_mm"), 0);  // no 床梁 beside it running the same way
  EXPECT_NEAR(c.at("bending").at("m_knm").get<double>(), P * 3.0 / 4, 0.02);
  for (const auto& r : {r0, r1}) {
    EXPECT_TRUE(r.at("columns").empty());
    EXPECT_NEAR(r.at("loads").at("from_beams_kn").get<double>(), P / 2, 0.01) << r.dump();
    EXPECT_EQ(r.at("span_mm"), 4000);
    EXPECT_EQ(r.at("loads").at("floor_width_mm"), 1500);
  }
  // The 床梁 slender (30 x 105): over, and counted so.
  ASSERT_TRUE(m.remove({cross}));
  cross = member("floor_beam", {3000, 0, 3000}, {3000, 3000, 3000}, 30, 105);
  const json slender = beams();
  EXPECT_EQ(beamOf(slender, cross).at("status"), "over") << beamOf(slender, cross).dump();
  EXPECT_EQ(slender.at("counts").at("over"), 1);
}

// A beam with a 受け梁 right under the column's foot: the way goes down through it (not along the upper beam between
// far supports), and it is the 受け梁 between its two columns that is checked. A beam that stops at the side of one
// running on is carried by it, never its support.
TEST_F(BeamCheck, ABeamRightUnderTakesTheColumnAndBeamsThatEndThereAreNotSupports) {
  const auto sill = member("sill", {0, 0, 540}, {6000, 0, 540});
  ASSERT_TRUE(m.generateFoundation(json{{"inputs", {{"sources", {sill}}}}}.dump()));
  member("column", {2000, 0, 540}, {2000, 0, 2520}, 105);
  member("column", {4000, 0, 540}, {4000, 0, 2520}, 105);
  const auto under = member("floor_beam", {2000, 0, 2760}, {4000, 0, 2760}, 120, 240);
  const auto upperBeam = member("floor_beam", {3000, -1500, 3000}, {3000, 1500, 3000}, 120, 240);
  // Two short beams that stop at the upper beam's sides (carried by it): not its supports.
  member("floor_beam", {2000, 1000, 3000}, {3000, 1000, 3000}, 120, 240);
  member("floor_beam", {3000, -1000, 3000}, {4000, -1000, 3000}, 120, 240);
  const auto upper = member("column", {3000, 0, 3000}, {3000, 0, 5600}, 105);
  auto report = construction::foundationSupports(m.document(), json{{"ids", {upper}}}.dump());
  ASSERT_TRUE(report);
  const json row = json::parse(*report).at("rows")[0];
  EXPECT_EQ(row.at("status"), "on_beam") << row.dump();
  EXPECT_NE(row.at("path").get<std::string>().find("真下の床梁（支えの間 2000 mm の上）"), std::string::npos) << row.at("path");
  ASSERT_EQ(row.at("carried_by").size(), 1u);
  EXPECT_EQ(row.at("carried_by")[0], under);
  const json all = beams();
  ASSERT_EQ(all.at("beams").size(), 1u) << all.dump().substr(0, 900);
  EXPECT_EQ(all.at("beams")[0].at("id"), under);
  EXPECT_EQ(all.at("beams")[0].at("span_mm"), 2000);
  EXPECT_EQ(all.at("beams")[0].at("columns").size(), 1u);
  (void)upperBeam;
  // Without the 受け梁: the upper beam has only beams that stop at it: nothing holds it, and it is said.
  ASSERT_TRUE(m.remove({under}));
  report = construction::foundationSupports(m.document(), json{{"ids", {upper}}}.dump());
  ASSERT_TRUE(report);
  EXPECT_EQ(json::parse(*report).at("rows")[0].at("status"), "missing") << *report;
}

// Stage 8: the row tells what is missing with the beams to look at, then the result; the other rows stay.
TEST_F(BeamCheck, TheFoundationStageHasTheReferenceRow) {
  frame(300);
  const auto find = [&](const char* item) {
    for (const auto& c : permitFoundationChecks(m.document()))
      if (c.item == item) return c;
    return PermitCheck{};
  };
  EXPECT_TRUE(find("上の階の柱を受ける梁（参考）").item.empty());  // no column on a beam: no row
  member("column", {2000, 0, 3000}, {2000, 0, 5600}, 105);
  const auto before = serializeDocument(m.document());
  PermitCheck c = find("上の階の柱を受ける梁（参考）");
  EXPECT_EQ(serializeDocument(m.document()), before);
  EXPECT_EQ(c.state, "未評価") << c.details;
  EXPECT_TRUE(c.attention);
  ASSERT_EQ(c.targets.size(), 1u);
  EXPECT_EQ(c.targets[0], rim[0]);
  EXPECT_NE(c.details.find("梁の材（樹種・等級）が入っていません"), std::string::npos) << c.details;
  EXPECT_NE(c.details.find("構造計算書ではありません"), std::string::npos) << c.details;
  EXPECT_EQ(find("土台・柱の支え").state, "形の上で支えあり");
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/beimatsu/E110"}, {"e", 11000}, {"e_source", "試験の例"}}}}}});
  c = find("上の階の柱を受ける梁（参考）");
  EXPECT_EQ(c.state, "参考値内") << c.details;
  EXPECT_FALSE(c.attention);
  EXPECT_TRUE(c.targets.empty());
  EXPECT_NE(c.details.find("曲げ"), std::string::npos);
  EXPECT_NE(c.details.find("1/250"), std::string::npos) << c.details;
  EXPECT_NE(find("まだ確かめていない事").details.find("参考の照合だけ"), std::string::npos);
}
