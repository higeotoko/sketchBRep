// Audit StructAudit1 (chain): what stands between the chapters and the book. An answer that is over, open or broken in its chapter must
// never read as 以内 in the book (reportAnswerOf / structuralReport) or in the list (structuralChecks). Every number here is made up.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "LinkHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralChain.h"
#include "sbr/doc/StructuralReport.h"
#include "sbr/doc/StructuralRoute.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
ReportAnswer read(const std::string& id, const json& j) {
  for (const auto& s : reportSlots())
    if (s.id == id) return reportAnswerOf(s, j.dump());
  ADD_FAILURE() << "no slot " << id;
  return {};
}
int states(const ReportAnswer& a, const std::string& state) {
  return static_cast<int>(std::count_if(a.ratios.begin(), a.ratios.end(), [&](const auto& r) { return r.state == state; }));
}
bool shows(const ReportAnswer& a, const std::string& text) {
  for (const auto& t : a.tables) {
    for (const auto& r : t.rows)
      if (std::find(r.begin(), r.end(), text) != r.end()) return true;
    for (const auto& n : t.notes)
      if (n.find(text) != std::string::npos) return true;
  }
  return false;
}
json walls(json direction, const char* status) {
  return {{"status", status}, {"storeys", {{{"name", "1階"}, {"directions", json::array({std::move(direction)})}}}}, {"missing", json::array()}};
}
json stress(double r) { return {{"stress", r * 10}, {"allowable", 10.0}, {"ratio", r}}; }

class StructAudit1Chain : public ::testing::Test {
 protected:
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& tool, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", tool}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << tool << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  void house() {
    const test::LinkCall call = [this](const std::string& tool, json args) { return ok(tool, args); };
    test::linkHouse(m, call);
    test::linkLoads(call);
  }
  json chapter(const std::string& id) { return json::parse(chainAnswer(m.document(), id)); }
  void change(const std::function<void(json&)>& how) {
    json in = json::parse(m.document().settings().wallCalculation);
    how(in);
    ok("set_wall_calculation", {{"inputs", in}});
  }
};
}  // namespace

// A 検定比 just over 1 is over in words, and never reads as 1.00.
TEST(StructAudit1ChainRead, OverIsNeverShownAsOne) {
  EXPECT_EQ(reportRatioText(0.996), "1.00");
  EXPECT_EQ(reportRatioText(1.0), "1.00");
  EXPECT_EQ(reportRatioText(1.004), "1.004");
  EXPECT_EQ(reportRatioText(1.0004), "1.0004");
  EXPECT_EQ(reportRatioText(1.00001), "1.00 超");
  EXPECT_EQ(reportRatioText(1.0, true), "1.00 超");  // the lane rounded it
  EXPECT_EQ(reportRatioText(1.24), "1.24");
  const auto a = read("wall_lines", walls({{"direction", "X"}, {"status", "over"}, {"eccentricity", 0.1}, {"eccentricity_status", "within"},
                                           {"lines", {{{"name", "い通"}, {"earthquake_ratio", 1.004}, {"wind_ratio", 1.0}, {"status", "over"}}}}}, "over"));
  EXPECT_EQ(states(a, "超える"), 1);
  EXPECT_EQ(states(a, "以内"), 1);  // just 1.0 is within (以下)
  EXPECT_TRUE(shows(a, "1.004"));
  EXPECT_TRUE(shows(a, "1.00"));
}

// The lanes put their ratios in the answer rounded; their status is of the ratio before that.
TEST(StructAudit1ChainRead, ARoundedRatioStaysOver) {
  const json beam = {{"group", "beam"}, {"name", "床梁"}, {"storey", "2FL"}, {"place", "い通"}, {"status", "over"}, {"missing", json::array()},
                     {"cases", {{{"label", "長期・常時"}, {"bending", stress(1.0)}, {"shear", stress(0.4)}, {"status", "over"}, {"missing", json::array()}}}}};
  const auto b = read("beams", {{"members", json::array({beam})}, {"missing", json::array()}});
  EXPECT_EQ(states(b, "超える"), 1);
  EXPECT_EQ(states(b, "以内"), 1);
  EXPECT_TRUE(shows(b, "10.00/10.00＝1.00 超"));
  const auto post = [](const char* first, const char* second) {
    return json{{"columns", {{{"storey", 1}, {"place", "い1"}, {"status", "over"}, {"missing", json::array()},
                              {"cases", {{{"label", "長期・常時"}, {"ratio", 1.0}, {"status", first}}, {{"label", "短期・地震時"}, {"ratio", 1.0}, {"status", second}}}}}}},
                {"bearings", json::array()}, {"missing", json::array()}};
  };
  for (const auto& p : {post("over", "within"), post("within", "over")}) EXPECT_EQ(states(read("posts", p), "超える"), 1);
}

// 偏心率 over 0.3 is over though every line holds.
TEST(StructAudit1ChainRead, AnEccentricityOverIsTold) {
  json d = {{"direction", "X"}, {"status", "over"}, {"eccentricity", 0.302}, {"eccentricity_status", "over"},
            {"lines", {{{"name", "い通"}, {"earthquake_ratio", 0.5}, {"wind_ratio", 0.4}, {"status", "within"}}}}};
  const auto a = read("wall_lines", walls(d, "over"));
  EXPECT_EQ(states(a, "超える"), 1);
  EXPECT_TRUE(shows(a, "0.3020"));
  d["status"] = "within", d["eccentricity"] = 0.2, d["eccentricity_status"] = "within_with_torsion";
  const auto w = read("wall_lines", walls(d, "within"));
  EXPECT_EQ(states(w, "超える"), 0);
  EXPECT_EQ(w.state, kReportCalculated);
  EXPECT_FALSE(shows(w, "within_with_torsion"));
}

// One load of a line worked out and the other not: the other is open.
TEST(StructAudit1ChainRead, ALineWithOneLoadOnlyIsNotDone) {
  const auto a = read("wall_lines", walls({{"direction", "X"}, {"status", "not_evaluated"}, {"eccentricity", 0.1}, {"eccentricity_status", "within"},
                                           {"lines", {{{"name", "い通"}, {"earthquake_ratio", 0.5}, {"wind_ratio", nullptr}, {"status", "not_evaluated"}}}}}, "not_evaluated"));
  EXPECT_EQ(states(a, "未評価"), 1);
  EXPECT_NE(a.state, kReportCalculated);
}

// NaN and inf are null in JSON; with a negative one, none of them is a pass. Nor is a chapter with nothing compared, nor one that says itself open.
TEST(StructAudit1ChainRead, WhatIsNoRatioIsNoPass) {
  const auto beams = [](const json& ratio, const char* status, const char* whole) {
    return json{{"status", whole}, {"rows", json::array()}, {"beams", {{{"name", "い通"}, {"checks", {{{"name", "長期のせん断"}, {"ratio", ratio}, {"status", status}}}}}}}, {"missing", json::array()}};
  };
  for (const json& bad : {json(std::numeric_limits<double>::quiet_NaN()), json(std::numeric_limits<double>::infinity()), json(nullptr), json(-0.5)}) {
    const auto a = read("foundation_beams", beams(bad, "within", "within"));
    EXPECT_EQ(states(a, "以内"), 0) << bad.dump();
    EXPECT_NE(a.state, kReportCalculated) << bad.dump();
  }
  EXPECT_EQ(states(read("foundation_beams", beams(1.2, "within", "within")), "超える"), 1);
  EXPECT_EQ(states(read("foundation_beams", beams(1.0, "within", "within")), "以内"), 1);
  EXPECT_EQ(states(read("foundation_beams", beams(0.5, "within", "over")), "超える"), 1);  // over by what no row of it tells
  const auto open = read("foundation_beams", beams(0.5, "within", "not_evaluated"));
  EXPECT_EQ(open.state, kReportPartial);
  EXPECT_FALSE(open.missing.empty());
  const auto none = read("foundation_beams", {{"status", "within"}, {"beams", json::array()}, {"missing", json::array()}});
  EXPECT_EQ(none.state, kReportNotCalculated);
  EXPECT_FALSE(none.missing.empty());
}

// Over by a rule that is no stress (有効細長比); a row over whose own word came from a rounded ratio; a column with nothing compared.
TEST(StructAudit1ChainRead, WhatNoRatioTellsIsTold) {
  const json column = {{"group", "column"}, {"name", "柱"}, {"storey", "1FL"}, {"place", "い1"}, {"status", "over"}, {"reason", "有効細長比が 150 を超える"}, {"missing", json::array()},
                       {"cases", {{{"label", "長期・常時"}, {"compression", stress(0.3)}, {"status", "within"}, {"missing", json::array()}}}}};
  EXPECT_EQ(states(read("columns", {{"members", json::array({column})}, {"missing", json::array()}}), "超える"), 1);
  const json rafter = {{"name", "垂木"}, {"place", "南"}, {"ratio", 1.0}, {"status", "within"}, {"missing", json::array()},
                       {"cases", {{{"label", "軒先"}, {"ratio", 1.0}, {"status", "over"}, {"text", "x"}}}}};
  const auto e = read("eaves", {{"members", json::array({rafter})}, {"roofing", json::array()}, {"missing", json::array()}});
  EXPECT_EQ(states(e, "超える"), 1);
  EXPECT_TRUE(shows(e, "超える"));
  const json bare = {{"storey", 1}, {"place", "い1"}, {"status", "not_evaluated"}, {"missing", json::array()}, {"cases", json::array()}};
  const auto p = read("posts", {{"columns", json::array({bare})}, {"bearings", json::array()}, {"missing", json::array()}});
  EXPECT_EQ(states(p, "未評価"), 1);
  EXPECT_NE(p.state, kReportCalculated);
}

// The parts of the foundation the person gave are checks too.
TEST(StructAudit1ChainRead, APartsContactPressureIsRead) {
  const auto a = read("ground", {{"rows", json::array()}, {"missing", json::array()},
                                 {"contact", {{"long", {{"ratio", 0.5}, {"state", "参考値以内"}}}, {"short", {{"ratio", 0.4}, {"state", "参考値以内"}}},
                                              {"parts", {{{"name", "玄関"}, {"long", {{"ratio", 1.3}, {"state", "参考値を超える"}}}, {"short", {{"ratio", 0.9}, {"state", "参考値以内"}}}}}}}}});
  EXPECT_EQ(states(a, "超える"), 1);
}

// A size that asks for more than 令第82条's calculation: the first chapter is not done.
TEST(StructAudit1ChainRead, ASizeThatAsksForMoreStaysOpen) {
  const auto route = [](const char* method, double storeys, double height) {
    return json{{"scope", "対象外"}, {"clause", "第三号"}, {"method", method}, {"method_label", "計算の名前"}, {"reason", "わけ"}, {"steps", json::array()}, {"rules", json::array()},
                {"missing", json::array()}, {"facts", {{"storeys", storeys}, {"height_m", height}, {"method", "timber_frame"}}}};
  };
  EXPECT_FALSE(read("route", route("lateral_capacity", 4, 20)).missing.empty());
  EXPECT_FALSE(read("route", route("allowable_stress_plus", 4, 12)).missing.empty());
  EXPECT_FALSE(read("route", route("allowable_stress", 3, 13.01)).missing.empty());
  EXPECT_TRUE(read("route", route("allowable_stress", 3, 13.0)).missing.empty());
}

// The upper storey's wind is the greater of both ways of it, not only of the way that is the greater at the foot.
TEST_F(StructAudit1Chain, TheUpperStoreysWindIsOfBothWays) {
  house();
  // One shed roof high over the house and a wider one beside it, low, leaning the other way: the ways of the wind part company.
  const auto shed = [&](double x0, double y0, double x1, double y1, double height, int fall) {
    ok("create_roof", {{"outline", json::array({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}})}, {"kind", "shed"}, {"height", height}, {"pitch", 5}, {"eave", 0}, {"gable_eave", 0}, {"fall", json::array({0, fall})}});
  };
  shed(0, 0, 7280, 5460, 7500, -1);
  shed(20000, 0, 50000, 4000, 1000, 1);
  const json wind = chapter("wind"), lines = chapter("wall_lines");
  bool parted = false;  // the greater wind of the two storeys is of different ways: neither storey may take the other's
  for (int axis : {0, 1}) {
    std::string way[2];
    for (int i : {0, 1}) {
      const std::string floor = i ? "2F" : "1F", direction = axis ? "Y" : "X";
      double most = 0;
      for (const auto& side : wind.at("sides"))
        for (const auto& r : side.at("storeys")) {
          if (r.at("floor") != floor || r.at("direction") != direction) continue;
          const double q = r.at("shear_kn").get<double>();
          if (q > most + 0.1) most = q, way[i] = side.at("wind").get<std::string>();
        }
      EXPECT_GT(most, 0);
      for (const auto& r : wind.at("rows"))
        if (r.at("floor") == floor && r.at("direction") == direction) EXPECT_NEAR(r.at("shear_kn").get<double>(), most, 0.11);
      EXPECT_NEAR(lines.at("storeys")[i].at("directions")[axis].at("qw_kn").get<double>(), most, 0.11);
    }
    parted = parted || way[0] != way[1];
  }
  EXPECT_TRUE(parted) << wind.at("sides").dump().substr(0, 3000);
}

// A storey of the model that the wall calculation leaves out has not been checked by anyone.
TEST_F(StructAudit1Chain, AStoreyLeftOutIsTold) {
  house();
  change([](json& in) {
    in["floors"].erase(1);
    json kept = json::array();
    for (const auto& w : in["walls"])
      if (w.at("floor") == "1") kept.push_back(w);
    in["walls"] = kept;
  });
  const json lines = chapter("wall_lines");
  EXPECT_NE(lines.at("status"), "within");
  EXPECT_NE(lines.at("missing").dump().find("残りの階"), std::string::npos) << lines.at("missing").dump();
}

// The walls not said to be all in: neither the sill's shear nor the joints are worked out from the part that is.
TEST_F(StructAudit1Chain, WallsNotAllInGiveNoSum) {
  house();
  const json before = chapter("sill");
  ASSERT_TRUE(before.at("lines")[0].at("q_kn").is_number());
  change([](json& in) { in["floors"][0]["walls_complete"] = false; });
  const json sill = chapter("sill"), joints = chapter("joints");
  for (const auto& l : sill.at("lines")) EXPECT_FALSE(l.contains("q_kn") && l.at("q_kn").is_number()) << l.dump().substr(0, 400);
  for (const auto& c : joints.at("columns"))
    if (c.at("storey") == 1) EXPECT_NE(c.at("ends").at("foot").at("status"), "within");
}

// The list and the book say the same of every chapter, and the list is within only with nothing over or open.
TEST_F(StructAudit1Chain, TheListAndTheBookAgree) {
  house();
  const json all = json::parse(structuralChecks(m.document()));
  int over = 0, open = 0;
  for (const auto& r : all.at("rows")) {
    const std::string own = chapter(r.at("id")).value("status", std::string());
    if (own == "over") EXPECT_GT(r.at("over").get<int>(), 0) << r.dump().substr(0, 300);
    over += r.at("over").get<int>(), open += r.at("open").get<int>();
  }
  EXPECT_EQ(all.at("counts").at("超える"), over);
  EXPECT_EQ(all.at("counts").at("未評価"), open);
  if (over) EXPECT_EQ(all.at("status"), "over");
  else if (open) EXPECT_EQ(all.at("status"), "not_evaluated");
}

// 法第20条第1項・第6条第1項 at each limit and just over it.
TEST(StructAudit1ChainRead, TheSizesOfTheLaw) {
  const auto of = [](double storeys, double height, double area) {
    RouteFacts f;
    f.storeys = storeys, f.heightM = height, f.areaM2 = area, f.areaAtLeastM2 = area, f.method = "timber_frame", f.use = "detached", f.hazard = "none";
    return judgeStructuralRoute(f);
  };
  EXPECT_EQ(of(2, 16.0, 300.0).clause, "第四号");
  EXPECT_EQ(of(2, 16.0, 300.01).clause, "第三号");
  EXPECT_EQ(of(2, 16.01, 100).clause, "第二号");
  EXPECT_EQ(of(3, 9, 90).clause, "第三号");
  EXPECT_EQ(of(4, 9, 90).clause, "第二号");
  EXPECT_EQ(of(4, 60.0, 90).clause, "第二号");
  EXPECT_EQ(of(4, 60.01, 90).clause, "第一号");
}

// 国住指第147号 第4 2(2): a wall of 4.3 + 5.0 = 9.3 counts as 7 for its strength, but its joints and the beam under it take the 9.3.
TEST_F(StructAudit1Chain, TheJointsTakeTheWallsActualStrengthNotSeven) {
  house();
  // The frame's own crossed braces under the wall: without them the wall quantity leaves the wall open.
  double foot = 0, head = 0;
  for (const auto& l : m.levels()) {
    if (l.name.find("1FL") != std::string::npos) foot = l.elevation;
    if (l.name.find("2FL") != std::string::npos) head = l.elevation;
  }
  ASSERT_GT(head, foot + 2000);
  for (const double x : {0.0, 910.0})
    for (const bool up : {true, false}) {
      Modeler::MemberSpec s;
      s.start = gp_Pnt(up ? x : x + 910, 0, foot), s.end = gp_Pnt(up ? x + 910 : x, 0, head - 200);
      s.section.width = s.section.depth = 90, s.up = gp::DY(), s.role = "brace", s.materialClass = "timber";
      ASSERT_TRUE(m.createMember(s));
    }
  change([](json& in) {
    for (auto& w : in["walls"])
      if (w["id"] == "S1") w["spec"] = "pb_mdf_n50_75", w["spec2"] = "brace_cross_90x90";
  });
  json in = test::linkWallInputs();
  in["braces"]["brace_90x90"] = {{"compression", 1}, {"tension", 1}, {"source", "仮"}};
  in["brace_length"] = {{"standard_mm", 9000}, {"compression_exponent", 2}, {"tension_exponent", 1}, {"source", "仮"}};
  ok("set_wall_line_inputs", {{"inputs", in}});
  const auto pullsOf = [&] {
    double most = 0;
    const json joints = chapter("joints");
    for (const auto& c : joints.at("columns"))
      if (c.at("storey") == 1 && std::hypot(c.at("at")[0].get<double>(), c.at("at")[1].get<double>()) < 1)
        for (const auto& k : c.at("cases"))
          if (k.at("direction") == "X" && k.at("foot_kn").is_number()) most = (std::max)(most, k.at("foot_kn").get<double>() + c.at("nw_kn").get<double>());
    return most;
  };
  json wall;
  const json lines = chapter("wall_lines");
  for (const auto& w : lines.at("walls"))
    if (w.at("id") == "S1") wall = w;
  ASSERT_TRUE(wall.at("pa_full_kn").is_array()) << wall;
  EXPECT_NEAR(wall.at("pa_kn")[0].get<double>(), 7 * 1.96 * 1.82, 1e-9);
  EXPECT_NEAR(wall.at("pa_full_kn")[0].get<double>(), 9.3 * 1.96 * 1.82, 1e-9);
  // the ground floor's wall alone: 9.3 x 1.96 x 2.944 x 0.8 at a corner; the storey above adds to it
  EXPECT_GT(pullsOf(), 9.3 * 1.96 * 2.944 * 0.8);
}
