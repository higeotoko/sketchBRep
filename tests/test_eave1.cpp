// Lane eave1 (docs/lanes/structurecalc.md): the wind that lifts the roof (sbr/doc/EaveCheck.h), each number against one worked out by
// hand on a small house made up here: 5460 x 3640 on the plates at 3000, a 切妻 of 4/10, 軒の出 600, けらばの出 450.
#include <gtest/gtest.h>

#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/EaveCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/WindLoad.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Eave1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  std::string refused(json args) {
    const std::string before = m.document().settings().projectOutline;
    const json r = run("set_eave_check", args);
    EXPECT_FALSE(r.value("ok", true)) << args.dump();
    EXPECT_EQ(before, m.document().settings().projectOutline);
    return r.dump();
  }
  static json src(json v) {
    v["source"] = "手計算の例";
    return v;
  }
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width, double depth) {
    Modeler::MemberSpec s;
    s.start = a;
    s.end = b;
    s.section.width = width;
    s.section.depth = depth;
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
  void site() {  // V0 34
    const std::string s = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {12000, -3000, 0}, {12000, 10000, 0}, {-3000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", s}, {"source", "確認用"}});
    ok("set_project_outline", {{"items", {{"address", "横浜市青葉区架空町8番1"}}}});
  }
  std::string roof;
  // `pitch`: rise per 10. The 母屋 half way up, posts every 1820, rafters every 455 at x 105 + 455 k.
  void gable(double pitch = 4, bool rafters = true, double plate = 450) {  // `plate`: how far the 軒桁 goes past the gable
    const double up = pitch / 10;
    for (const double y : {0.0, 3640.0}) member("eave_beam", {-plate, y, 3000}, {5460 + plate, y, 3000}, 120, 180);
    for (const double y : {910.0, 2730.0}) member("purlin", {-450, y, 3000 + 910 * up}, {5910, y, 3000 + 910 * up}, 90, 90);
    member("ridge", {-450, 1820, 3000 + 1820 * up}, {5910, 1820, 3000 + 1820 * up}, 105, 105);
    for (int i = 0; i < 4; ++i) {
      const double x = 1820.0 * i;
      for (const double y : {0.0, 3640.0}) member("column", {x, y, 540}, {x, y, 2820}, 105, 105);
      member("roof_beam", {x, 60, 3000}, {x, 3580, 3000}, 120, 180);
      for (const double y : {910.0, 2730.0}) member("roof_post", {x, y, 3000}, {x, y, 3000 + 910 * up - 90}, 90, 90);
      member("roof_post", {x, 1820, 3000}, {x, 1820, 3000 + 1820 * up - 105}, 90, 90);
    }
    if (rafters)
      for (int k = -1; k <= 12; ++k) {
        const double x = 105 + 455.0 * k;
        member("rafter", {x, -600, 3000 - 600 * up + 40}, {x, 1820, 3000 + 1820 * up + 40}, 45, 60);
        member("rafter", {x, 4240, 3000 - 600 * up + 40}, {x, 1820, 3000 + 1820 * up + 40}, 45, 60);
      }
    roof = ok("create_roof", {{"outline", json::array({{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}})}, {"kind", "gable"}, {"height", 3000}, {"pitch", pitch}, {"eave", 600}, {"gable_eave", 450}}).at("id");
  }
  void inputs() {
    site();
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}}}}}});
    ok("set_eave_check", {{"wind", {{"roughness", "III"}, {"source", "手計算の例"}, {"height_m", 6}, {"eave_height_m", 5}}}, {"rafter_timber", {{"row", "ungraded/sugi"}}}, {"roof_dead", src({{"n_m2", 200}})},
                          {"joints", {{"all", src({{"n", 1000}, {"name", "試験の金物"}})}}}, {"roofing", {{"all", src({{"n_m2", 3000}})}}}});
  }
  json all() { return json::parse(eaveChecks(m.document())); }
  static json of(const json& list, const std::string& key, const std::string& value) {
    for (const auto& r : list)
      if (r.at(key) == value) return r;
    ADD_FAILURE() << key << " " << value << " " << list.dump().substr(0, 900);
    return json::object();
  }
  static double at(const json& row, const std::string& id, const char* key) {
    for (const auto& c : row.at("cases"))
      if (c.at("case") == id) return c.at(key).get<double>();
    ADD_FAILURE() << id << " " << row.dump().substr(0, 900);
    return -1;
  }
};
// H = (6 + 5) / 2 = 5.5, Ⅲ: over Zb 5, so 0.8 kz with kz = (5/5.5)^0.4.
struct Hand {
  double er = 1.7 * std::pow(5.5 / 450, 0.2), q = 0.6 * er * er * 2.5 * 34 * 34, soffit = 0.8 * std::pow(5.0 / 5.5, 0.4);
  double cosine = 1 / std::sqrt(1.16), theta = std::atan(0.4) * 180 / 3.14159265358979323846, cpe = 1.0 - 0.7 * (theta - 10) / 20, down = 200 * cosine;
  double eave = q * (cpe + soffit) - down, inside = q * cpe - down, verge = q * (1 + soffit) - down, edge = q - down;
  double out = 0.6 / cosine, in = 0.91 / cosine;
};
constexpr double kFb = 22.2;  // 無等級材 すぎ
}  // namespace

TEST(Eave1Factors, AreTheNotices) {
  EXPECT_DOUBLE_EQ(roofingPeakCpe("general", 25), -2.5);
  EXPECT_DOUBLE_EQ(roofingPeakCpe("edge", 15), -3.2);
  EXPECT_DOUBLE_EQ(roofingPeakCpe("corner", 15), -3.75);
  EXPECT_DOUBLE_EQ(roofingPeakCpe("ridge_end", 25), -4.3);
  EXPECT_DOUBLE_EQ(roofingPeakCpe("ridge_end", 40), -3.2);
}
TEST(Eave1Factors, TheLeverIsStatics) {
  const EaveForces f = eaveForces(700, 300, 0.6, 0.9);
  EXPECT_DOUBLE_EQ(f.outMoment, 126);
  EXPECT_DOUBLE_EQ(f.inMoment, 30.375);
  // moments about the inner support: 700 x 0.6 x (0.9 + 0.3) + 300 x 0.9 x 0.45, over 0.9
  EXPECT_NEAR(f.pull, (700 * 0.6 * 1.2 + 300 * 0.9 * 0.45) / 0.9, 1e-9);
}

TEST_F(Eave1, TheRafterOfAGable) {
  gable();
  inputs();
  const Hand h;
  const json r = all();
  EXPECT_NEAR(r.at("wind").at("q_n_m2").get<double>(), h.q, 0.06);
  EXPECT_NEAR(r.at("wind").at("soffit_cpe").get<double>(), h.soffit, 6e-4);
  const json t = of(r.at("members"), "kind", "rafter");
  EXPECT_NEAR(t.at("pitch_mm").get<double>(), 455, 0.5);
  EXPECT_NEAR(t.at("out_mm").get<double>(), 600, 0.5);
  EXPECT_NEAR(t.at("span_mm").get<double>(), 910, 0.5);
  EXPECT_EQ(t.at("count"), 14);
  EXPECT_NEAR(at(t, "eave", "m_out_nm"), h.eave * 0.455 * h.out * h.out / 2, 0.02);
  EXPECT_NEAR(at(t, "eave", "m_in_nm"), h.inside * 0.455 * h.in * h.in / 8, 0.02);
  EXPECT_NEAR(at(t, "edge", "m_nm"), h.edge * 0.455 * h.out * h.out / 2, 0.02);
  EXPECT_NEAR(at(t, "verge", "m_in_nm"), h.verge * 0.455 * h.in * h.in / 8, 0.02);
  EXPECT_NEAR(at(t, "corner", "m_out_nm"), h.verge * 0.455 * h.out * h.out / 2, 0.02);
  EXPECT_NEAR(at(t, "eave", "ratio"), h.eave * 0.455 * h.out * h.out / 2 * 1000 / (45 * 60 * 60 / 6.0) / (kFb * 2 / 3), 6e-4);  // lane windbeam1: 並列材 only when the person says so
  EXPECT_EQ(t.at("status"), "not_evaluated") << t;  // lane struct1: what the notches leave is not given
  EXPECT_NE(t.at("missing").dump().find("欠き込み"), std::string::npos) << t.at("missing");
  ok("set_eave_check", {{"sections", {{"rafter", src({{"factor", 1}})}}}});
  // Lane structaudit2: the last rafter (X 5565) holds the roof up to its edge (X 5910): half of its 455 and 345 mm, 1.26 of the width it is
  // worked out with, and its pull at the 軒桁 is then over the 1000 N of the joint, by hand as well. With one more rafter out there nothing is missing.
  const json last = of(all().at("members"), "kind", "rafter");
  EXPECT_GT(h.verge * (0.455 / 2 + 0.345) * (h.out * (1 + h.out / (2 * h.in)) + h.in / 2), 1000);
  EXPECT_LT(h.verge * 0.455 * (h.out * (1 + h.out / (2 * h.in)) + h.in / 2), 1000);
  EXPECT_EQ(last.at("status"), "not_evaluated");
  EXPECT_EQ(last.at("missing").size(), 1u) << last.at("missing");
  EXPECT_NE(last.at("missing").dump().find("端の垂木が受ける幅"), std::string::npos) << last.at("missing");
  const double up = 0.4;
  member("rafter", {5865, -600, 3000 - 600 * up + 40}, {5865, 1820, 3000 + 1820 * up + 40}, 45, 60);
  member("rafter", {5865, 4240, 3000 - 600 * up + 40}, {5865, 1820, 3000 + 1820 * up + 40}, 45, 60);
  EXPECT_EQ(of(all().at("members"), "kind", "rafter").at("status"), "within") << of(all().at("members"), "kind", "rafter").at("missing");
  ok("set_eave_check", {{"rafter_timber", {{"row", "ungraded/sugi"}, {"parallel", "other"}}}});
  EXPECT_NEAR(at(of(all().at("members"), "kind", "rafter"), "eave", "ratio"), h.eave * 0.455 * h.out * h.out / 2 * 1000 / (45 * 60 * 60 / 6.0) / (kFb * 1.15 * 2 / 3), 6e-4);
  // a panel on them, a notch
  ok("set_eave_check", {{"rafter_timber", {{"row", "ungraded/sugi"}, {"parallel", "panel"}}}, {"sections", {{"rafter", src({{"factor", 0.5}})}}}});
  EXPECT_NEAR(at(of(all().at("members"), "kind", "rafter"), "eave", "ratio"), 2 * h.eave * 0.455 * h.out * h.out / 2 * 1000 / (45 * 60 * 60 / 6.0) / (kFb * 1.25 * 2 / 3), 6e-4);
}

TEST_F(Eave1, ThePullAtTheRaftersFastenings) {
  gable();
  inputs();
  const Hand h;
  const json r = all().at("joints");
  const double p = 0.455;
  EXPECT_NEAR(at(of(r, "kind", "eave"), "eave", "t_n"), h.eave * p * h.out * (1 + h.out / (2 * h.in)) + h.inside * p * h.in / 2, 0.1);
  EXPECT_NEAR(at(of(r, "kind", "eave"), "edge", "t_n"), h.edge * p * h.out * (1 + h.out / (2 * h.in)) + h.edge * p * h.in / 2, 0.1);
  EXPECT_NEAR(at(of(r, "kind", "purlin"), "eave", "t_n"), h.inside * p * h.in, 0.1);
  EXPECT_NEAR(at(of(r, "kind", "purlin"), "verge", "t_n"), h.verge * p * h.in, 0.1);
  EXPECT_NEAR(at(of(r, "kind", "eave"), "verge", "t_n"), h.verge * p * h.in / 2, 0.1);
  EXPECT_NEAR(at(of(r, "kind", "eave"), "corner", "t_n"), h.verge * p * (h.out * (1 + h.out / (2 * h.in)) + h.in / 2), 0.1);
  EXPECT_NEAR(at(of(r, "kind", "ridge"), "verge", "t_n"), h.verge * p * h.in / 2, 0.1);
  // one kind's own strength before the common one
  ok("set_eave_check", {{"joints", {{"eave", src({{"n", 100}})}}}});
  const json now = all().at("joints");
  EXPECT_EQ(of(now, "kind", "eave").at("status"), "over");
  EXPECT_EQ(of(now, "kind", "purlin").at("allowable_n"), 1000);
}

TEST_F(Eave1, TheVergeOfThePurlinRidgeAndEaveBeam) {
  gable();
  inputs();
  const Hand h;
  const json r = all().at("members");
  for (const auto& [kind, width, z] : {std::tuple<const char*, double, double>{"purlin", h.in, 90 * 90 * 90 / 6.0}, {"ridge", h.in, 105 * 105 * 105 / 6.0}}) {
    const json row = of(r, "kind", kind);
    EXPECT_NEAR(row.at("width_mm").get<double>(), width * 1000, 1) << kind;
    EXPECT_NEAR(row.at("out_mm").get<double>(), 450, 1);
    EXPECT_NEAR(row.at("span_mm").get<double>(), 1820, 1);
    const double out = h.verge * width * 0.45 * 0.45 / 2, in = h.edge * width * 1.82 * 1.82 / 8;
    EXPECT_NEAR(at(row, "verge", "m_out_nm"), out, 0.2);
    EXPECT_NEAR(at(row, "verge", "m_in_nm"), in, 0.2);
    EXPECT_NEAR(row.at("ratio").get<double>(), std::max(out, in) * 1000 / z / (kFb * 2 / 3), 1e-3);
  }
  const json beam = of(r, "kind", "eave_beam");
  const double pull = h.eave * h.out * (1 + h.out / (2 * h.in)) + h.inside * h.in / 2;
  EXPECT_NEAR(at(beam, "eave", "m_nm"), pull * 1.82 * 1.82 / 8, 0.3);
  const double width = h.out * (1 + h.out / (2 * h.in)) + h.in / 2;
  EXPECT_NEAR(at(beam, "verge", "m_out_nm"), h.verge * width * 0.45 * 0.45 / 2, 0.2);
}

// A 軒桁 that stops at the wall: the rafters outside it hang from the lowest 母屋, and the 桁 itself has no end out.
TEST_F(Eave1, APlateThatStopsAtTheWallLeavesALongOverhang) {
  gable(4, true, 0);
  inputs();
  const Hand h;
  const json r = all();
  const double out = 1.51 / h.cosine;
  EXPECT_NEAR(at(of(r.at("members"), "kind", "rafter"), "corner", "m_out_nm"), h.verge * 0.455 * out * out / 2, 0.1);
  EXPECT_NEAR(at(of(r.at("joints"), "kind", "purlin"), "corner", "t_n"), h.verge * 0.455 * (out * (1 + out / (2 * h.in)) + h.in / 2), 0.2);
  EXPECT_EQ(of(r.at("members"), "kind", "eave_beam").at("out_mm"), 0);
  EXPECT_NE(of(r.at("members"), "kind", "rafter").at("cases").dump().find("下に軒桁が無く、母屋から 1510 mm"), std::string::npos);
}

TEST_F(Eave1, TheRoofingByPart) {
  gable();
  inputs();
  const Hand h;
  const json r = all();
  const double qp = h.q / 2.5;
  EXPECT_NEAR(r.at("wind").at("qp_n_m2").get<double>(), qp, 0.06);
  const double t = (h.theta - 20) / 10;
  EXPECT_NEAR(of(r.at("roofing"), "kind", "general").at("w_n_m2").get<double>(), -2.5 * qp, 0.1);
  EXPECT_NEAR(of(r.at("roofing"), "kind", "ridge_end").at("w_n_m2").get<double>(), -(5.4 - 2.2 * t) * qp, 0.2);
  EXPECT_NEAR(of(r.at("roofing"), "kind", "general").at("a_m").get<double>(), 3.64, 1e-6);
  EXPECT_NEAR(of(r.at("roofing"), "kind", "edge").at("ratio").get<double>(), 3.2 * qp / 3000, 1e-3);
  // the roof's own row, and a part's own value
  ok("set_eave_check", {{"roofing", {{roof, src({{"n_m2", 4000}, {"parts", {{"edge", 100}}}})}}}});
  const json now = all().at("roofing");
  EXPECT_EQ(of(now, "kind", "edge").at("status"), "over");
  EXPECT_EQ(of(now, "kind", "general").at("allowable_n_m2"), 4000);
}

// Lane structfig1: 告示1454号 第三 表五. 風上開放: 0.6 more under the roof inside the walls (けたの向きの風: -1.0 - 0.6 = -1.6), the overhang keeps its 軒下;
// 風下開放: 0.4 less. The roofing of an open building: 告示1458号 表六 was not read.
TEST_F(Eave1, AnOpenBuildingHasItsInsidePressure) {
  gable();
  inputs();
  const Hand h;
  const auto edge = [&](const json& r) { return of(r.at("members"), "kind", "rafter").at("cases").dump(); };
  const json closed = all();
  EXPECT_EQ(closed.at("cladding").at("status"), "not_applicable") << closed.at("cladding");
  ok("set_wind_load", {{"openness", "windward"}});
  const json windward = all();
  EXPECT_NE(edge(windward).find("＋0.6)"), std::string::npos) << edge(windward);
  EXPECT_EQ(at(of(closed.at("members"), "kind", "rafter"), "corner", "m_out_nm"), at(of(windward.at("members"), "kind", "rafter"), "corner", "m_out_nm"));
  const double before = at(of(closed.at("members"), "kind", "rafter"), "eave", "m_in_nm"), after = at(of(windward.at("members"), "kind", "rafter"), "eave", "m_in_nm");
  EXPECT_NEAR(after - before, h.q * 0.6 * 0.455 * h.in * h.in / 8, 0.2);
  for (const auto& row : windward.at("roofing")) {
    EXPECT_EQ(row.at("status"), "not_evaluated") << row;
    EXPECT_TRUE(row.at("cf").is_null());
  }
  ok("set_wind_load", {{"openness", "leeward"}});
  EXPECT_LT(at(of(all().at("members"), "kind", "rafter"), "eave", "m_in_nm"), before);
  EXPECT_FALSE(run("set_wind_load", {{"openness", "wide"}}).value("ok", true));
  EXPECT_DOUBLE_EQ(windWallCf(""), 1.0);
  EXPECT_DOUBLE_EQ(windWallCf("windward"), 1.3);
  EXPECT_DOUBLE_EQ(windWallCf("leeward"), 1.2);
  EXPECT_DOUBLE_EQ(windWallCf("both"), 1.3);
}

// 告示1458号 第1項: 高さ 13 m を超える建築物の帳壁に限る.
TEST(Eave1Factors, TheCurtainWallsScopeIsOver13m) {
  EXPECT_EQ(claddingScope(8.5).status, "not_applicable");
  EXPECT_EQ(claddingScope(13).status, "not_applicable");
  EXPECT_EQ(claddingScope(13.01).status, "applies");
  EXPECT_EQ(claddingScope(0).status, "not_evaluated");
}

// A 片流れ: the plate at its high side holds the overhang there too.
TEST_F(Eave1, TheHighSideOfAShed) {
  member("eave_beam", {0, 1820, 3000}, {3640, 1820, 3000}, 120, 180);
  const ObjectId high = member("eave_beam", {0, 0, 3546}, {3640, 0, 3546}, 120, 180);
  for (const double x : {0.0, 1820.0, 3640.0}) member("column", {x, 1820, 540}, {x, 1820, 2820}, 105, 105), member("column", {x, 0, 540}, {x, 0, 3366}, 105, 105);
  for (int k = 0; k < 8; ++k) member("rafter", {105 + 455.0 * k, -600, 3766}, {105 + 455.0 * k, 2420, 2860}, 45, 90);
  roof = ok("create_roof", {{"outline", json::array({{0, 0}, {3640, 0}, {3640, 1820}, {0, 1820}})}, {"kind", "shed"}, {"height", 3000}, {"pitch", 3}, {"eave", 600}, {"fall", {0, 1}}}).at("id");
  inputs();
  const Hand h;
  const double c = 1 / std::sqrt(1.09), out = 0.6 / c, in = 1.82 / c, down = 200 * c;
  const double wo = h.q * (0.5 + h.soffit) - down, wi = h.q * 0.5 - down, pull = wo * out * (1 + out / (2 * in)) + wi * in / 2;
  const json r = all();
  EXPECT_NEAR(at(of(r.at("members"), "kind", "rafter"), "high", "m_out_nm"), wo * 0.455 * out * out / 2, 0.05);
  EXPECT_NEAR(at(of(r.at("members"), "id", high), "high", "m_nm"), pull * 1.82 * 1.82 / 8, 0.3);
  for (const auto& row : r.at("roofing")) EXPECT_NE(row.at("kind"), "ridge_end");
}

// Ⅳ: the roofing by Ⅲ's Er (告示第1458号), the members by Ⅳ's.
TEST_F(Eave1, TheCityTakesTheSuburbsErForTheRoofing) {
  gable();
  inputs();
  ok("set_eave_check", {{"wind", {{"roughness", "IV"}, {"height_m", 6}, {"eave_height_m", 5}}}});
  const json w = all().at("wind");
  const double er3 = 1.7 * std::pow(5.5 / 450, 0.2), er4 = 1.7 * std::pow(10.0 / 550, 0.27);
  EXPECT_NEAR(w.at("qp_n_m2").get<double>(), 0.6 * er3 * er3 * 34 * 34, 0.06);
  EXPECT_NEAR(w.at("q_n_m2").get<double>(), 0.6 * er4 * er4 * 3.1 * 34 * 34, 0.06);
}

TEST_F(Eave1, WhatIsNotGivenIsNamedAndNothingPasses) {
  gable();
  json r = all();
  for (const char* list : {"members", "joints", "roofing"}) {
    EXPECT_FALSE(r.at(list).empty()) << list;
    for (const auto& row : r.at(list)) {
      EXPECT_EQ(row.at("status"), "not_evaluated") << row;
      EXPECT_FALSE(row.at("missing").empty());
    }
  }
  const std::string missing = r.at("missing").dump();
  for (const char* word : {"粗度区分", "V0", "垂木の材", "母屋", "接合の短期許容引張耐力", "引上げ荷重", "の重さ"}) EXPECT_NE(missing.find(word), std::string::npos) << word << missing;
}

TEST_F(Eave1, ARoofWithNoRaftersSaysSo) {
  gable(4, false);
  inputs();
  const json row = of(all().at("members"), "kind", "rafter");
  EXPECT_EQ(row.at("status"), "not_evaluated");
  EXPECT_NE(row.at("missing").dump().find("垂木（この面の下にありません"), std::string::npos) << row;
}

// A heavy roof under a wind it outweighs: nothing lifts, the ratio is 0 and the text says why.
TEST_F(Eave1, AHeavyRoofIsNotLifted) {
  gable();
  inputs();
  ok("set_eave_check", {{"roof_dead", src({{"n_m2", 4000}})}});
  const json row = of(all().at("members"), "kind", "rafter");
  EXPECT_EQ(row.at("ratio"), 0);
  EXPECT_NE(row.at("cases").dump().find("屋根の重さより小さい"), std::string::npos);
}

// Two storeys, 3640 x 2730, the floor over x 0..1820 only: the 胴差 at x 3640 and the halves past x 1820 stand beside a void.
struct Eave1Void : Eave1 {
  ObjectId east, south;
  void house(bool floor = true) {
    ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3324}}}}});
    south = member("rim_beam", {0, 0, 3300}, {3640, 0, 3300}, 120, 240);
    member("rim_beam", {0, 2730, 3300}, {3640, 2730, 3300}, 120, 240);
    member("rim_beam", {0, 60, 3300}, {0, 2670, 3300}, 120, 240);
    east = member("rim_beam", {3640, 60, 3300}, {3640, 2670, 3300}, 120, 240);
    member("floor_beam", {1820, 60, 3300}, {1820, 2670, 3300}, 120, 240);
    for (const double x : {0.0, 1820.0, 3640.0})
      for (const double y : {0.0, 2730.0}) member("column", {x, y, 540}, {x, y, 3060}, 105, 105);
    if (floor) member("floor_sheathing", {0, 1365, 3324}, {1820, 1365, 3324}, 2730, 24);
    for (const double base : {600.0, 3324.0})
      ok("create_wall", {{"points", json::array({{0, 0}, {3640, 0}, {3640, 2730}, {0, 2730}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2000}, {"base", base}});
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor_upper", {{"row", "floor_tatami"}}}}}});
    inputs();
  }
};
TEST_F(Eave1Void, TheBeamsBesideAVoidBendSideways) {
  house();
  const json r = all().at("wind_beams");
  EXPECT_EQ(r.size(), 3u) << r;
  const json row = of(r, "id", east);
  const Hand h;
  const double height = ((5000 - 3324) + (3324 - 600)) / 2000.0, L = 2.73, m = h.q * height * L * L / 8, ratio = m * 1000 / (240 * 120 * 120 / 6.0) / (kFb * 2 / 3);
  EXPECT_NEAR(row.at("span_mm").get<double>(), 2730, 70);
  const double span = row.at("span_mm").get<double>() / 2730;
  EXPECT_NEAR(at(row, "wind", "m_nm"), m * span * span, 0.5);
  EXPECT_NEAR(at(row, "wind", "ratio"), ratio * span * span, 1e-3);
  EXPECT_NEAR(of(r, "id", south).at("span_mm").get<double>(), 1820, 1);
  // the person takes one off, and puts one on that has the floor beside it
  ok("set_eave_check", {{"wind_beams", {{east, false}}}});
  EXPECT_EQ(all().at("wind_beams").size(), 2u);
  EXPECT_NE(refused({{"wind_beams", {{"nobody", true}}}}).find("nobody"), std::string::npos);
}
TEST_F(Eave1Void, WithNoFloorInTheModelItAsks) {
  house(false);
  json r = all();
  EXPECT_TRUE(r.at("wind_beams").empty());
  EXPECT_NE(r.at("notes").dump().find("耐風梁"), std::string::npos) << r.at("notes");
  ok("set_eave_check", {{"wind_beams", {{east, true}}}});
  r = all();
  ASSERT_EQ(r.at("wind_beams").size(), 1u);
  EXPECT_TRUE(r.at("wind_beams")[0].at("chosen").get<bool>());
}

TEST_F(Eave1, WhatHasNoSourceIsRefusedAndNothingChanges) {
  gable();
  EXPECT_NE(refused({{"increase", {{"value", 1.5}}}}).find("出典"), std::string::npos);
  EXPECT_NE(refused({{"roof_dead", {{"n_m2", 200}}}}).find("出典"), std::string::npos);
  EXPECT_NE(refused({{"joints", {{"eave", {{"n", 900}}}}}}).find("出典"), std::string::npos);
  EXPECT_NE(refused({{"roofing", {{"all", {{"n_m2", 900}}}}}}).find("出典"), std::string::npos);
  EXPECT_NE(refused({{"roofing", {{"nobody", src({{"n_m2", 900}})}}}}).find("nobody"), std::string::npos);
  EXPECT_NE(refused({{"sections", {{"rafter", src({{"factor", 1.2}})}}}}).find("0.05"), std::string::npos);
  EXPECT_NE(refused({{"rafter_timber", {{"row", "nothing"}}}}).find("行ではありません"), std::string::npos);
  EXPECT_NE(refused({{"rafter_timber", src({{"fb", 20}, {"parallel", "panel"}})}}).find("告示の行"), std::string::npos);
  EXPECT_NE(refused({{"wind", {{"roughness", "V"}}}}).find("粗度区分"), std::string::npos);
  EXPECT_NE(refused({{"wind", {{"height_m", 4}, {"eave_height_m", 5}}}}).find("超えて"), std::string::npos);
}

// Two places are kept (the wind is lane wind1's), one undo step takes both back; what else wind1 keeps there stays.
TEST_F(Eave1, TheWindIsKeptOnceAndUndoneOnce) {
  gable();
  const std::string wind = json{{"roughness", "II"}, {"split", "level"}}.dump();
  ASSERT_TRUE(m.setProjectOutlineData("wind_load", wind, "", "", "風"));
  ok("set_eave_check", {{"wind", {{"roughness", "III"}}}, {"increase", src({{"value", 1.5}})}});
  json kept = json::parse(m.document().settings().projectOutline);
  EXPECT_EQ(kept.at("wind_load"), json({{"roughness", "III"}, {"split", "level"}}));
  EXPECT_EQ(all().at("input").at("increase").at("value"), 1.5);
  ASSERT_TRUE(m.undo());
  kept = json::parse(m.document().settings().projectOutline);
  EXPECT_EQ(kept.at("wind_load").at("roughness"), "II");
  EXPECT_FALSE(kept.contains("eave_check"));
  ASSERT_TRUE(m.redo());
  ok("set_eave_check", {{"increase", nullptr}});
  EXPECT_FALSE(json::parse(m.document().settings().projectOutline).contains("eave_check"));
}

// By the command, on a whole frame fitted to its roof: every plane is read, the filters work.
TEST_F(Eave1, AWholeFrame) {
  const auto made = m.generateFrame(json{{"inputs", {{"x_bays", 6}, {"y_bays", 4}}}}.dump());
  ASSERT_TRUE(made) << made.error();
  const json r = ok("eave_checks");
  for (const auto& row : r.at("members")) EXPECT_EQ(row.at("status"), "not_evaluated");
  EXPECT_TRUE(ok("eave_checks", {{"status", "within"}}).at("members").empty());
  EXPECT_TRUE(ok("eave_checks", {{"group", "roofing"}}).at("members").empty());
}
