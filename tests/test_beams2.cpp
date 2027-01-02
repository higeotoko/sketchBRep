// Lane beams2 (docs/lanes/beams2.md): every 横架材 is checked, not only the beams under an upper storey's column:
// the floor beams and the 桁・母屋・棟木 of a roof, each with its supports, its loads, and an end (OK / NG with a way out /
// 未評価 naming what is missing). Checked by hand on small frames placed by hand.
#include <gtest/gtest.h>

#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Beams2 : testing::Test {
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
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width = 120, double depth = 0) {
    Modeler::MemberSpec s;
    s.start = a;
    s.end = b;
    s.section.width = width;
    s.section.depth = depth > 0 ? depth : width;
    s.role = role;
    s.materialClass = "timber";
    if (std::abs(a.Z() - b.Z()) < 1e-6) {
      s.up = gp::DZ();
      s.anchor.up = 1;
    }
    auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  json all() { return json::parse(allBeamChecks(m.document())); }
  json of(const json& result, const std::string& id) {
    for (const auto& b : result.at("beams"))
      for (const auto& piece : b.at("beams"))
        if (piece == id) return b;
    return json();
  }
  // A room 6000 x 4000: ground columns at the corners and the middle of the long sides, the floor beams (top 3000) on them,
  // a cross floor beam at the middle (not under any upper column).
  ObjectId rim[2], cross;
  void floorFrame(double depth = 240) {
    for (int line = 0; line < 2; ++line) {
      const double y = line * 4000.0;
      for (double x : {0.0, 3000.0, 6000.0}) member("column", {x, y, 540}, {x, y, 3000 - depth}, 105);
      rim[line] = member("floor_beam", {0, y, 3000}, {6000, y, 3000}, 120, depth);
    }
    cross = member("floor_beam", {3000, 0, 3000}, {3000, 4000, 3000}, 120, depth);
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}, {"e", 7000}, {"e_source", "試験の例"}}}}}});
  }
};
}  // namespace

// A beam that is not under any upper column was not looked at before: now it is worked out, by hand.
TEST_F(Beams2, AFloorBeamNotUnderAnUpperColumnIsWorkedOutByHand) {
  floorFrame();
  // before this lane the beam check had nothing to say about them: no column stands on a beam
  EXPECT_TRUE(json::parse(upperColumnBeamChecks(m.document())).at("beams").empty());
  const json result = all();
  const json b = of(result, cross);
  ASSERT_TRUE(b.is_object()) << result.dump().substr(0, 800);
  EXPECT_EQ(b.at("kind"), "floor_beam");
  // (lane beamgap1: no floor, wall or beam is found on it; a load of 0 was told as within, now it is not evaluated)
  EXPECT_EQ(b.at("status"), "not_evaluated");
  EXPECT_NE(b.at("reason").get<std::string>().find("1 つも読めません"), std::string::npos) << b.at("reason");
  // the cross beam: 4000 long, held by the two long beams (it butts into them at the same level): one span of 4000,
  // the floor half way to the next beams on both sides: 1500 each side of x = 3000 -> 3000 wide? the nearest same-way beams are
  // none (the others run the other way), so no floor is put on it
  ASSERT_EQ(b.at("spans").size(), 1u);
  EXPECT_EQ(b.at("spans")[0].at("span_mm"), 4000);
  // a long beam (6000) is held at 0, 3000, 6000 by the columns, but the cross beam also lies... it butts: spans of 3000
  const json r = of(result, rim[0]);
  ASSERT_TRUE(r.is_object());
  EXPECT_EQ(r.at("spans").size(), 2u) << r.dump().substr(0, 500);
  for (const auto& s : r.at("spans")) EXPECT_EQ(s.at("span_mm"), 3000);
  // 4000 apart: the floor between the two long beams: 2000 each; (畳敷 340 + 床ばり 100 + 積載 1800) x 2.0 m = N/m; a 3000 span by hand
  const double w = (340 + 100 + 1800) * 2.0 / 1000;  // N/mm
  const double M = w * 3000.0 * 3000 / 8 + 0;         // the cross beam's reaction lands at a support, not in the span
  const double Z = 120.0 * 240 * 240 / 6;
  const double sigma = r.at("worst_span").at("bending").at("stress");
  EXPECT_GT(sigma, 0.8 * M / Z) << r.dump().substr(0, 800);
  EXPECT_LT(sigma, 2.0 * M / Z + 5) << r.dump().substr(0, 800);
  EXPECT_EQ(result.at("counts").at("not_evaluated").get<int>() + result.at("counts").at("within").get<int>() + result.at("counts").at("over").get<int>(), 3);
  EXPECT_TRUE(result.at("by_kind").contains("floor_beam"));
}

// A beam too slender for its load is NG, with the way out; the same beam deeper is OK.
TEST_F(Beams2, ASlenderBeamIsOverWithAWayOutAndADeeperOneIsNot) {
  floorFrame(120);
  const json slender = of(all(), rim[0]);
  ASSERT_EQ(slender.at("status"), "over") << slender.dump().substr(0, 900);
  ASSERT_TRUE(slender.contains("fix"));
  EXPECT_NE(slender.at("fix").get<std::string>().find("せいを"), std::string::npos);
}

// A beam with no support found, a missing timber, and a missing load are named, never guessed.
TEST_F(Beams2, WhatCannotBeWorkedOutIsNamed) {
  member("floor_beam", {0, 0, 3000}, {4000, 0, 3000}, 120, 240);  // nothing under it
  json result = all();
  ASSERT_EQ(result.at("beams").size(), 1u);
  EXPECT_EQ(result.at("beams")[0].at("status"), "not_evaluated");
  EXPECT_NE(result.at("beams")[0].at("reason").get<std::string>().find("支え"), std::string::npos) << result.at("beams")[0].at("reason");
  // supported but no timber chosen
  for (double x : {0.0, 4000.0}) member("column", {x, 0, 540}, {x, 0, 2760}, 105);
  result = all();
  EXPECT_EQ(result.at("beams")[0].at("status"), "not_evaluated");
  EXPECT_NE(result.at("beams")[0].at("reason").get<std::string>().find("梁の材"), std::string::npos);
}

// 令第84条's 床ばり rows stop at 8 m: a longer span is 未評価 naming it, not read as the 8 m row (docs/406 その 13).
TEST_F(Beams2, AFloorBeamOverEightMetresHasNoRowAndStaysUnevaluated) {
  ObjectId beam[2];
  for (int line = 0; line < 2; ++line) {
    const double y = line * 2000.0;
    for (double x : {0.0, 8190.0}) member("column", {x, y, 540}, {x, y, 2550}, 105);
    beam[line] = member("floor_beam", {0, y, 3000}, {8190, y, 3000}, 120, 450);
  }
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}, {"e", 7000}, {"e_source", "試験の例"}}}}}});
  const json result = all();
  const json b = of(result, beam[0]);
  ASSERT_TRUE(b.is_object()) << result.dump().substr(0, 800);
  EXPECT_EQ(b.at("status"), "not_evaluated") << b.dump().substr(0, 800);
  EXPECT_NE(b.at("reason").get<std::string>().find("8,190 mm"), std::string::npos) << b.at("reason");
  for (const auto& a : result.at("assumptions")) EXPECT_EQ(a.get<std::string>().find("読み替え"), std::string::npos) << a;
}

// A roof's 母屋 and 棟木 take the roof surface; a 桁 takes its eave: every one ends with a result.
TEST_F(Beams2, TheMembersOfARoofTakeTheRoofSurface) {
  // a 6000 x 4000 shed roof on two 桁 lines (y 0 and 4000) held by columns; purlins between held by 束
  const auto roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}})}, {"kind", "shed"}, {"height", 3000},
                                       {"pitch", 3}, {"eave", 400}, {"gable_eave", 300}, {"fall", {0, 1}}}).at("id");
  ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  for (int line = 0; line < 2; ++line) {
    const double y = line * 4000.0;
    for (double x : {0.0, 3000.0, 6000.0}) member("column", {x, y, 540}, {x, y, 2760}, 105);
    member("eave_beam", {0, y, 3000}, {6000, y, 3000}, 120, 240);
  }
  const auto purlin = member("purlin", {0, 2000, 3500}, {6000, 2000, 3500}, 105, 105);
  for (double x : {0.0, 3000.0, 6000.0}) member("roof_post", {x, 2000, 3000}, {x, 2000, 3500 - 105}, 105);
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}}}}}});
  const json result = all();
  const json p = of(result, purlin);
  ASSERT_TRUE(p.is_object()) << result.dump().substr(0, 800);
  EXPECT_EQ(p.at("kind"), "purlin");
  // the purlin is held at 0, 3000, 6000 by the 束 (which stand on nothing here: the ground): two spans of 3000; the roof between
  // the 桁 and the purlin (2000 of plan each side, on the slope) is the purlin's: its load is more than the 桁's share
  ASSERT_EQ(p.at("spans").size(), 2u) << p.dump().substr(0, 600);
  EXPECT_NE(p.at("status"), "not_evaluated") << p.at("reason");
  EXPECT_GT(p.at("spans")[0].at("load_kn").get<double>(), 1.0);
  EXPECT_TRUE(result.at("by_kind").contains("purlin"));
  EXPECT_TRUE(result.at("by_kind").contains("eave_beam"));
  EXPECT_TRUE(result.at("by_storey").is_object());
}

// base500 (docs/lanes/compare3.md 4): a long beam of a roof read 「以内」 with nothing said of its sag. Its size is told, no verdict made.
TEST_F(Beams2, ALongRoofBeamTellsItsSagWithoutAVerdict) {
  const auto roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}})}, {"kind", "shed"}, {"height", 3000},
                                       {"pitch", 3}, {"eave", 400}, {"gable_eave", 300}, {"fall", {0, 1}}}).at("id");
  ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  const auto purlin = member("purlin", {0, 2000, 3500}, {6000, 2000, 3500}, 105, 105);
  for (double x : {0.0, 6000.0}) member("roof_post", {x, 2000, 3000}, {x, 2000, 3500 - 105}, 105);
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}}}}}});
  ok("set_load_inputs", {{"parts", {{"purlin", {{"n_m2", 100}, {"source", "試験の例"}}}}}});  // 6 m apart: no row of 令第84条 (lane wronganswer1: a 母屋 put by hand is read)
  const json without = of(all(), purlin);
  EXPECT_FALSE(without.contains("roof_sag")) << without.dump().substr(0, 600);
  EXPECT_NE(without.at("text").get<std::string>().find("ヤング係数を入れると"), std::string::npos) << without.at("text");
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}, {"e", 7000}, {"e_source", "試験の例"}}}}}});
  const json result = all(), p = of(result, purlin);
  ASSERT_TRUE(p.contains("roof_sag")) << p.dump().substr(0, 800);
  // an even load: 5wL^4/384EI = 10 sigma L^2 / (48 E h), twice for the creep; the roof's cells make it not quite even
  const double sigma = p.at("worst_span").at("bending").at("stress").get<double>(), L = p.at("worst_span").at("span_mm").get<double>();
  const double byHand = 2 * 10 * sigma * L * L / (48 * 7000 * 105), told = p.at("roof_sag").at("mm").get<double>();
  EXPECT_NEAR(told, byHand, byHand * 0.03);
  ASSERT_GT(told, L / 250);
  EXPECT_EQ(p.at("status"), without.at("status")) << "the size makes no verdict";
  EXPECT_NE(result.at("assumptions").dump().find("たわみの大きい屋根の梁 1 本（要確認）"), std::string::npos) << result.at("assumptions").dump();
}

// base505: what the 仕口 take off is told beside the verdict: 10 % for a beam on one side, 20 % for both; the end's area by its width.
TEST_F(Beams2, TheCutsOfTheJointsAreToldBesideTheVerdict) {
  floorFrame();
  // the middle cross beam carries one small beam on one side, then on both
  const auto one = member("floor_beam", {3000, 2000, 3000}, {6000, 2000, 3000}, 105, 240);
  for (double x : {0.0, 6000.0}) member("column", {x, 2000, 540}, {x, 2000, 2760}, 105);
  json b = of(all(), cross);
  ASSERT_TRUE(b.contains("joint_loss")) << b.dump().substr(0, 900);
  EXPECT_NEAR(b.at("joint_loss").at("cut").at("loss").get<double>(), 0.1, 1e-9);
  const json small = of(all(), one);
  ASSERT_TRUE(small.contains("joint_loss")) << small.dump().substr(0, 900);
  const json end = small.at("joint_loss").at("end");
  EXPECT_NEAR(end.at("area_share").get<double>(), 0.4, 1e-9) << "105 mm wide";
  const double fs = small.at("worst_span").at("shear").at("allowable").get<double>();
  EXPECT_NEAR(end.at("ratio").get<double>(), 1.5 * end.at("force_kn").get<double>() * 1000 / (0.4 * 105 * 240) / fs, 0.011);
  member("floor_beam", {0, 2000, 3000}, {3000, 2000, 3000}, 105, 240);
  b = of(all(), cross);
  const json cut = b.at("joint_loss").at("cut");
  EXPECT_NEAR(cut.at("loss").get<double>(), 0.2, 1e-9);
  EXPECT_NE(all().at("assumptions").dump().find("仕口の欠きを入れると許容を超える梁 2 本"), std::string::npos) << "the ends of the two 105 mm wide beams";
  m.newDocument();
  floorFrame(390);
  member("floor_beam", {3000, 2000, 3000}, {6000, 2000, 3000}, 120, 390);
  member("column", {6000, 2000, 540}, {6000, 2000, 2610}, 105);
  EXPECT_NE(all().at("assumptions").dump().find("仕口の欠きを入れても、判定で超えていない梁のうち計算できた"), std::string::npos) << all().at("assumptions").dump();
  EXPECT_NEAR(cut.at("bending_ratio").get<double>(), b.at("worst_span").at("bending").at("ratio").get<double>() / 0.8, 0.015);
}
// It never changes the verdict; only a beam the cuts put over is named, with where the shares are from.
TEST_F(Beams2, ABeamOnlyTheCutsPutOverIsNamedAndKeepsItsVerdict) {
  bool seen = false;
  for (double depth = 120; depth <= 300 && !seen; depth += 5) {
    m.newDocument();
    floorFrame(depth);
    member("floor_beam", {0, 2000, 3000}, {3000, 2000, 3000}, 105, depth);
    member("floor_beam", {3000, 2000, 3000}, {6000, 2000, 3000}, 105, depth);
    for (double x : {0.0, 6000.0}) member("column", {x, 2000, 540}, {x, 2000, 3000 - depth}, 105);
    const json result = all(), b = of(result, cross);
    if (b.at("status") != "within" || !b.contains("joint_loss") || !b.at("joint_loss").contains("text")) continue;
    seen = true;
    EXPECT_TRUE(b.at("joint_loss").at("over").get<bool>());
    const std::string told = result.at("assumptions").dump();
    EXPECT_NE(told.find("仕口の欠きを入れると許容を超える梁"), std::string::npos) << told;
    EXPECT_NE(told.find("群馬県産横架材スパン表"), std::string::npos);
  }
  EXPECT_TRUE(seen);
}

// The stage 8 row and the drawing check name the NG beams; check_beams is a tool.
TEST_F(Beams2, TheStageTheDrawingCheckAndTheToolNameTheBeams) {
  floorFrame(120);
  const json tool = ok("check_beams");
  EXPECT_GE(tool.at("counts").at("over").get<int>(), 1);
  bool row = false;
  const json rows8 = ok("permit_checks", {{"stage", 8}});
  for (const auto& r : rows8.at("rows")) row = row || r.at("item").get<std::string>().find("横架材の検討") != std::string::npos;
  EXPECT_TRUE(row);
  bool finding = false;
  const json set = ok("check_drawing_set", {{"content", false}});
  for (const auto& f : set.at("model")) finding = finding || f.value("kind", std::string()) == "beam_over";
  EXPECT_TRUE(finding);
}
