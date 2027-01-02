// Lane sill1 (docs/lanes/structurecalc.md): the 土台's bending and shear, the anchor bolts' tension and shear and the washers, each number against one
// worked out by hand here. The house and its numbers are this test's own (「手計算の例」 stands for the person's source).
#include <gtest/gtest.h>

#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/SillCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double kPi = 3.14159265358979323846, M = 910;
const char* kSource = "手計算の例";

struct Sill1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json::object());
  }
  void refused(const json& args, const std::string& why) {
    const std::string before = m.document().settings().sillCheck;
    const json r = run("set_sill_check", args);
    EXPECT_FALSE(r.value("ok", true)) << args.dump();
    EXPECT_NE(r.dump().find(why), std::string::npos) << why << " | " << r.dump();
    EXPECT_EQ(m.document().settings().sillCheck, before);
  }
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width = 120) {
    Modeler::MemberSpec s;
    s.start = a;
    s.end = b;
    s.section.width = s.section.depth = width;
    s.role = role;
    s.materialClass = "timber";
    if (std::abs(a.Z() - b.Z()) < 1e-6) s.up = gp::DZ(), s.anchor.up = 1;
    auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  ObjectId bolt(double x, double y = 0, double size = 12) {
    const std::string id = ok("create_box", {{"origin", {x - size / 2, y - size / 2, 200}}, {"width", size}, {"depth", size}, {"height", 380}}).at("id");
    ok("set_attribute", {{"ids", {id}}, {"key", "kind"}, {"value", "anchor_bolt"}});
    return id;
  }
  // One line of 土台 120 x 120 (top 540), two pieces joined at x 3000, on a stem 150 wide; the columns at 1000 (bolts at 600 and
  // 2000: 400 and 1000 away) and at 3500 (its only bolt on its own piece at 5700; the one at 2700 is beyond the joint).
  ObjectId closeBy, away, b600, b2000, b2700, b5700;
  void line() {
    const auto a = member("sill", {0, 0, 540}, {3000, 0, 540}), b = member("sill", {3000, 0, 540}, {6000, 0, 540});
    const auto f = m.generateFoundation(json{{"inputs", {{"sources", {a, b}}, {"stem_width", 150}}}}.dump());
    ASSERT_TRUE(f) << f.error();
    closeBy = member("column", {1000, 0, 540}, {1000, 0, 2880}, 105);
    away = member("column", {3500, 0, 540}, {3500, 0, 2880}, 105);
    b600 = bolt(600), b2000 = bolt(2000), b2700 = bolt(2700), b5700 = bolt(5700);
  }
  static json boltInput(double shear) {
    return {{"steel", "ss400"}, {"embed_mm", 250}, {"hook", true}, {"shear_kn", shear}, {"shear_source", kSource}, {"washer", {{"shape", "square"}, {"size_mm", 60}}}};
  }
  void inputs() {
    ok("set_sill_check", {{"sill", {{"timber", {{"row", "ungraded/sugi"}}}, {"counterbore", 1}, {"hole_mm", {{"M12", 15}, {"M16", 20}}}}},
                          {"concrete", {{"fc", 21}, {"source", kSource}}},
                          {"cone", {{"per_root_fc", 0.1}, {"source", kSource}}},
                          {"bolts", {{"M12", boltInput(8)}, {"M16", boltInput(14)}}}});
  }
  json all(const SillForces& given = {}) { return json::parse(sillChecks(m.document(), given)); }
  static json find(const json& rows, const char* key, const std::string& value) {
    for (const auto& r : rows)
      if (r.at(key) == value) return r;
    ADD_FAILURE() << key << " " << value << " not in " << rows.dump().substr(0, 600);
    return json();
  }
  static bool lacks(const json& row, const std::string& what) { return row.at("reason").get<std::string>().find(what) != std::string::npos; }
};
double at(const json& j, const char* path) { return j.at(json::json_pointer(path)).get<double>(); }
}  // namespace

// The laws' numbers and the formulas on their own.
TEST_F(Sill1, TheFormulasByHand) {
  EXPECT_NEAR(threadStressArea("M12"), 84.27, 0.01);
  EXPECT_NEAR(threadStressArea("M16"), 156.67, 0.01);
  EXPECT_EQ(threadStressArea("M20"), 0);
  EXPECT_DOUBLE_EQ(shortTermBond(21, false), 1.4);             // 令91条
  EXPECT_DOUBLE_EQ(shortTermBond(21, true), 4.2);              // 告示1450号: Fc/10, x 2
  EXPECT_DOUBLE_EQ(shortTermBond(24, true), 2 * (1.35 + 24.0 / 25));  // over 22.5
  const auto fcv = [](const char* id, const char* lamina = "") { return bearingStrengthFcv(*timberStrengthRow(id), lamina); };
  EXPECT_EQ(fcv("ungraded/sugi"), 6.0);
  for (const auto& r : timberStrengthRows())
    if (r.kind == "集成材") {
      EXPECT_FALSE(bearingStrengthFcv(r).has_value()) << r.id;  // the laminae decide it
      EXPECT_EQ(bearingStrengthFcv(r, "hinoki"), 7.8) << r.id;
      EXPECT_EQ(bearingStrengthFcv(r, "sugi"), 6.0) << r.id;
    }
  // the 45 degree cone in a stem 150 wide: the rectangle inside: half length √(250² − 75²); an end 60 away cuts one side
  const double half = std::sqrt(250.0 * 250 - 75 * 75);
  EXPECT_NEAR(coneAreaInStem(250, 150, 5000, 5000), 150 * 2 * half, 1e-6);
  EXPECT_NEAR(coneAreaInStem(250, 150, 60, 5000), 150 * (60 + half), 1e-6);
  EXPECT_NEAR(coneAreaInStem(250, 150, 5000, 5000, 20), 150 * 2 * std::sqrt(250.0 * 250 - 95 * 95), 1e-6);
  // a stem wider than the cone: the square inside the circle, never more than the circle
  EXPECT_NEAR(coneAreaInStem(100, 1000, 5000, 5000), 2 * 100.0 * 100, 1e-6);
  for (double w : {50.0, 100.0, 150.0, 200.0, 400.0, 900.0})
    for (double off : {0.0, 30.0}) EXPECT_LE(coneAreaInStem(200, w, 5000, 5000, off), std::min(kPi * 200 * 200, w * 400)) << w;
  EXPECT_EQ(coneAreaInStem(0, 150, 1, 1), 0);
}

// Nothing given: nothing is taken as 0, and every row names what is missing.
TEST_F(Sill1, WithoutInputsEveryRowIsNotEvaluatedAndSaysWhy) {
  line();
  const json r = all();
  ASSERT_EQ(r.at("columns").size(), 2u);
  ASSERT_EQ(r.at("anchors").size(), 2u);
  ASSERT_EQ(r.at("lines").size(), 1u);
  for (const char* t : {"columns", "anchors", "lines"})
    for (const auto& row : r.at(t)) EXPECT_EQ(row.at("status"), "not_evaluated") << row.dump();
  for (const char* what : {"引抜き力", "座彫り", "穴の幅", "Fb", "Fs"}) EXPECT_TRUE(lacks(r.at("columns")[0], what)) << what;
  for (const char* what : {"柱脚接合部", "鋼材", "定着長さ", "先端", "Fc", "コーン", "座金", "Fcv"}) EXPECT_TRUE(lacks(r.at("anchors")[0], what)) << what;
  for (const char* what : {"短期許容せん断耐力が未入力", "M12"}) EXPECT_TRUE(lacks(r.at("lines")[0], what)) << what;
  EXPECT_EQ(r.at("bolts").at("M12").at("in_model"), 4);
  EXPECT_NE(r.at("notice").get<std::string>().find("参考値"), std::string::npos);
}

// Both sides, and one side beyond a joint of the 土台.
TEST_F(Sill1, TheSillsBendingAndShearByHand) {
  line();
  inputs();
  ok("set_sill_check", {{"columns", {{closeBy, {{"pull_kn", 10}, {"source", kSource}}}, {away, {{"pull_kn", 2}, {"source", kSource}}}}}});
  json r = find(all().at("columns"), "id", closeBy);
  EXPECT_EQ(r.at("status"), "within") << r.dump();
  EXPECT_NEAR(at(r, "/bolt1/distance_mm"), 400, 0.1);
  EXPECT_NEAR(at(r, "/bolt2/distance_mm"), 1000, 0.1);
  EXPECT_NEAR(at(r, "/bending/m_knm"), 10 * 0.4 * 1.0 / 1.4, 1e-4);                    // 2.857
  EXPECT_NEAR(at(r, "/bending/z_mm3"), (120 - 15) * 120.0 * 120 / 6, 0.5);              // 252000
  EXPECT_NEAR(at(r, "/bending/stress"), 4.0e6 / 1.4 / 252000, 1e-3);                    // 11.34
  EXPECT_NEAR(at(r, "/bending/allowable"), 22.2 * 2 / 3, 1e-3);                         // 14.8
  EXPECT_NEAR(at(r, "/bending/ratio"), 11.3379 / 14.8, 1e-4);
  EXPECT_NEAR(at(r, "/shear/q_kn"), 10 * 1000 / 1400.0, 1e-3);
  EXPECT_NEAR(at(r, "/shear/capacity_kn"), 1.8 * 2 / 3 * 14400 / 1.5 / 1000, 1e-3);     // 11.52
  EXPECT_NEAR(at(r, "/shear/ratio"), 7.142857 / 11.52, 1e-4);
  // 3500: the bolt at 2700 is on the other piece, so the 土台 hangs over from 5700: M = T L, Q = T
  r = find(all().at("columns"), "id", away);
  EXPECT_TRUE(r.at("bolt1").is_null());
  EXPECT_NEAR(at(r, "/bending/m_knm"), 2 * 2.2, 1e-3);
  EXPECT_NEAR(at(r, "/shear/q_kn"), 2, 1e-9);
  EXPECT_EQ(r.at("status"), "over") << r.dump();  // 17.46 over 14.8
  // 座彫り and always wet: Z and the shear area x 0.8, the allowable x 0.7
  ok("set_sill_check", {{"sill", {{"timber", {{"row", "ungraded/sugi"}}}, {"counterbore", 0.8}, {"counterbore_source", kSource}, {"hole_mm", {{"M12", 15}}}, {"wet", true}}}});
  r = find(all().at("columns"), "id", closeBy);
  EXPECT_NEAR(at(r, "/bending/ratio"), 11.3379 / 14.8 / 0.8 / 0.7, 2e-4);
  EXPECT_NEAR(at(r, "/shear/ratio"), 7.142857 / 11.52 / 0.8 / 0.7, 2e-4);
  EXPECT_EQ(r.at("status"), "over");
  // bolts of two sizes beside it: the larger's hole, not given now
  ok("set_sill_check", {{"bolt_types", {{b2000, "M16"}}}});
  r = find(all().at("columns"), "id", closeBy);
  EXPECT_TRUE(lacks(r, "M16 の穴の幅")) << r.dump();
  // nothing pulls it up: not needed, and no bolt is looked at for it
  ok("set_sill_check", {{"columns", {{closeBy, {{"pull_kn", 0}, {"source", kSource}}}}}});
  EXPECT_EQ(find(all().at("columns"), "id", closeBy).at("status"), "not_needed");
  const json again = all();
  for (const auto& a : again.at("anchors")) EXPECT_NE(a.at("column"), closeBy);
}

// The bolt's tension: 鋼材, コーン, 付着 and the washer.
TEST_F(Sill1, TheAnchorsTensionAndWasherByHand) {
  line();
  inputs();
  ok("set_sill_check", {{"columns", {{closeBy, {{"pull_kn", 10}, {"joint_kn", 12}, {"source", kSource}}}}}});
  json r = find(all().at("anchors"), "id", b600);  // the nearest takes it all
  EXPECT_EQ(r.at("column"), closeBy);
  EXPECT_DOUBLE_EQ(at(r, "/share"), 1);
  EXPECT_DOUBLE_EQ(at(r, "/demand_kn"), 12);  // against the joint's capacity
  EXPECT_NEAR(at(r, "/steel_kn"), 84.27 * 235 / 1000, 2e-3);
  const double cone = 0.1 * 150 * 2 * std::sqrt(250.0 * 250 - 75 * 75) * std::sqrt(21.0) / 1000;  // 32.79
  EXPECT_NEAR(at(r, "/cone_kn"), cone, 1e-3);
  EXPECT_TRUE(r.at("bond_kn").is_null());
  EXPECT_EQ(r.at("governs"), "鋼材");
  EXPECT_EQ(r.at("position"), "中間部");
  EXPECT_NEAR(at(r, "/ratio"), 12 / 19.803, 1e-3);
  const double ncv = (3600 - kPi / 4 * 225) * 4.0 / 1000;  // 13.69: 2 x 6.0 / 3
  EXPECT_NEAR(at(r, "/washer/capacity_kn"), ncv, 1e-3);
  EXPECT_NEAR(at(r, "/washer/ratio"), 12 / ncv, 1e-3);
  EXPECT_EQ(r.at("status"), "within") << r.dump();
  // by the 引抜き力 instead
  ok("set_sill_check", {{"demand", "pull"}});
  EXPECT_DOUBLE_EQ(at(find(all().at("anchors"), "id", b600), "/demand_kn"), 10);
  ok("set_sill_check", {{"demand", nullptr}});
  // straight, no hook: the 付着 governs and it is over
  json straight = boltInput(8);
  straight["hook"] = false;
  ok("set_sill_check", {{"bolts", {{"M12", straight}}}});
  r = find(all().at("anchors"), "id", b600);
  EXPECT_NEAR(at(r, "/bond_kn"), kPi * std::sqrt(4 * 84.27 / kPi) * 250 * 1.4 / 1000, 2e-3);  // 11.39
  EXPECT_EQ(r.at("governs"), "付着");
  EXPECT_EQ(r.at("status"), "over");
  // a joint stronger than what was given is not known to hold: only the 引抜き力 given, it stays 未評価 when that is within
  ok("set_sill_check", {{"columns", {{closeBy, {{"pull_kn", 10}, {"source", kSource}}}}}});
  r = find(all().at("anchors"), "id", b600);
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_TRUE(lacks(r, "柱脚接合部"));
}

// 300 from the end of the building the cone is cut; equal distances share the pull.
TEST_F(Sill1, AnEndCutsTheConeAndEqualDistancesShare) {
  const auto a = member("sill", {0, 0, 540}, {3000, 0, 540});
  ASSERT_TRUE(m.generateFoundation(json{{"inputs", {{"sources", {a}}, {"stem_width", 150}}}}.dump()));
  const auto c = member("column", {500, 0, 540}, {500, 0, 2880}, 105);
  const auto left = bolt(100), right = bolt(900);
  inputs();
  ok("set_sill_check", {{"columns", {{c, {{"joint_kn", 9}, {"pull_kn", 9}, {"source", kSource}}}}}});
  const json rows = all().at("anchors");
  ASSERT_EQ(rows.size(), 2u);
  const double half = std::sqrt(250.0 * 250 - 75 * 75);
  const json l = find(rows, "id", left), r = find(rows, "id", right);
  EXPECT_DOUBLE_EQ(at(l, "/demand_kn"), 4.5);
  EXPECT_DOUBLE_EQ(at(r, "/demand_kn"), 4.5);
  EXPECT_EQ(l.at("position"), "端部");
  EXPECT_EQ(r.at("position"), "中間部");
  EXPECT_NEAR(at(l, "/cone_area_mm2"), 150 * (100 + half), 1);
  EXPECT_NEAR(at(r, "/cone_area_mm2"), 150 * 2 * half, 1);
}

// A 引き寄せ金物 ties the column to the foundation: the 土台 and its washer have nothing to carry, its M16 is looked at.
TEST_F(Sill1, AHoldDownLeavesTheSillOutAndLooksAtItsM16) {
  line();
  inputs();
  ok("set_sill_check", {{"columns", {{closeBy, {{"pull_kn", 14}, {"joint_kn", 15}, {"hold_down", true}, {"source", kSource}}}}}});
  EXPECT_EQ(find(all().at("columns"), "id", closeBy).at("status"), "not_needed");
  const json r = find(all().at("anchors"), "column", closeBy);
  EXPECT_EQ(r.at("size"), "M16");
  EXPECT_TRUE(r.at("id").is_null());
  EXPECT_TRUE(r.at("washer").is_null());
  EXPECT_NEAR(at(r, "/steel_kn"), 156.67 * 235 / 1000, 2e-3);
  EXPECT_EQ(r.at("governs"), "コーン状破壊");
  EXPECT_EQ(r.at("status"), "within") << r.dump();
}

// The shear along the line: four M12, then one of them M16 and two hold-downs' M16 added.
TEST_F(Sill1, TheLinesShearCountsTheBolts) {
  line();
  inputs();
  ok("set_sill_check", {{"lines", {{"X@0", {{"q_kn", 30}, {"source", kSource}}}}}});
  json r = find(all().at("lines"), "key", "X@0");
  EXPECT_EQ(r.at("m12"), 4);
  EXPECT_DOUBLE_EQ(at(r, "/capacity_kn"), 32);
  EXPECT_NEAR(at(r, "/ratio"), 30.0 / 32, 1e-4);
  EXPECT_EQ(r.at("status"), "within");
  ok("set_sill_check", {{"bolt_types", {{b600, "M16"}}}, {"lines", {{"X@0", {{"q_kn", 70}, {"extra_m16", 2}, {"source", kSource}}}}}});
  r = find(all().at("lines"), "key", "X@0");
  EXPECT_EQ(r.at("m12"), 3);
  EXPECT_EQ(r.at("m16"), 3);
  EXPECT_DOUBLE_EQ(at(r, "/capacity_kn"), 3 * 8 + 3 * 14);
  EXPECT_EQ(r.at("status"), "over");
}

// Another calculation's values come in by SillForces; the person's own win over them.
TEST_F(Sill1, AnotherCalculationsValuesComeInAndThePersonsWin) {
  line();
  inputs();
  SillForces given;
  given.columns[closeBy] = {5.0, 6.0, "別の計算"};
  given.lines["X@0"] = {20.0, "別の計算"};
  json r = all(given);
  EXPECT_DOUBLE_EQ(at(find(r.at("columns"), "id", closeBy), "/pull_kn"), 5);
  EXPECT_EQ(find(r.at("columns"), "id", closeBy).at("pull_source"), "別の計算");
  EXPECT_DOUBLE_EQ(at(find(r.at("anchors"), "id", b600), "/demand_kn"), 6);
  EXPECT_DOUBLE_EQ(at(r.at("lines")[0], "/q_kn"), 20);
  ok("set_sill_check", {{"columns", {{closeBy, {{"pull_kn", 7}, {"source", kSource}}}}}, {"lines", {{"X@0", {{"q_kn", 25}, {"source", kSource}}}}}});
  r = all(given);
  EXPECT_DOUBLE_EQ(at(find(r.at("columns"), "id", closeBy), "/pull_kn"), 7);
  EXPECT_DOUBLE_EQ(at(find(r.at("columns"), "id", closeBy), "/joint_kn"), 6);  // what the person did not give stays the calculation's
  EXPECT_DOUBLE_EQ(at(r.at("lines")[0], "/q_kn"), 25);
}

// A value no law gives needs its source; what is not there is refused, nothing changed. One undo step, kept in the file.
TEST_F(Sill1, TheInputIsCheckedUndoneAndKept) {
  line();
  refused({{"cone", {{"per_root_fc", 0.1}}}}, "出典");
  refused({{"bolts", {{"M12", {{"shear_kn", 8}}}}}}, "出典");
  refused({{"sill", {{"counterbore", 0.8}}}}, "出典");
  refused({{"sill", {{"timber", {{"fb", 20}, {"source", kSource}}}}}}, "3 つとも");
  refused({{"sill", {{"timber", {{"row", "no/such"}}}}}}, "no/such");
  refused({{"bolts", {{"M20", {{"embed_mm", 250}}}}}}, "M12 か M16");
  refused({{"bolts", {{"M12", {{"steel", "gold"}}}}}}, "gold");
  refused({{"columns", {{"nobody", {{"pull_kn", 1}, {"source", kSource}}}}}}, "nobody");
  refused({{"columns", {{closeBy, {{"pull_kn", "10"}, {"source", kSource}}}}}}, "数です");
  refused({{"lines", {{"Y@5", {{"q_kn", 1}, {"source", kSource}}}}}}, "Y@5");
  refused({{"joints", {{"(ん)", {{"kn", 1}, {"source", kSource}}}}}}, "(ん)");
  refused({{"demand", "both"}}, "demand");
  refused({{"colour", 1}}, "colour");
  const auto steps = m.history().undoCount();
  inputs();
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  const std::string kept = m.document().settings().sillCheck;
  Document again;
  ASSERT_TRUE(deserializeDocument(serializeDocument(m.document()), again));
  EXPECT_EQ(again.settings().sillCheck, kept);
  ok("undo");
  EXPECT_EQ(m.document().settings().sillCheck, "{}");
  ok("redo");
  EXPECT_EQ(m.document().settings().sillCheck, kept);
  ok("set_sill_check", {{"bolts", {{"M12", nullptr}}}, {"cone", nullptr}});
  const json left = json::parse(m.document().settings().sillCheck);
  EXPECT_FALSE(left.contains("cone"));
  EXPECT_FALSE(left.at("bolts").contains("M12"));
  EXPECT_TRUE(left.at("bolts").contains("M16"));
  // the read command keeps one table and one status
  const json one = ok("sill_checks", {{"table", "lines"}, {"status", "within"}});
  EXPECT_FALSE(one.contains("columns"));
  EXPECT_TRUE(one.at("lines").empty());
}

// A whole house: the frame's own 土台 and anchor bolts and the foundation made from it. The walls stand at two corners, so six columns and
// four lines are looked at; the joint's 耐力 comes by the mark of its 金物, and what the bolts of the model sum to is counted here again.
TEST_F(Sill1, AWholeHouseIsReadFromItsModel) {
  const auto br = [](int storey, int i, int j, int u, int v) { return json{{"storey", storey}, {"from", {i, j}}, {"to", {u, v}}}; };
  json braces = json::array();
  for (int s : {1, 2})
    for (const auto& b : {br(s, 0, 0, 1, 0), br(s, 5, 4, 6, 4), br(s, 0, 0, 0, 1), br(s, 6, 3, 6, 4)}) braces.push_back(b);
  const json made = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"braces", braces}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  ok("generate_foundation", {{"inputs", {{"frame", made.at("frame")}, {"stem_width", 150}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  const auto floor = [](const char* id, double weight) {
    return json{{"id", id}, {"name", std::string(id) + "階"}, {"area_m2", 19.87}, {"weight_kn", weight}, {"wind_x_m2", 12}, {"wind_y_m2", 12}, {"walls_complete", true},
                {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
  };
  json walls = json::array();
  int n = 0;
  for (const char* f : {"1", "2"})
    for (const auto& [d, a, b] : {std::tuple<const char*, json, json>{"X", {0, 0}, {M, 0}}, {"X", {5 * M, 4 * M}, {6 * M, 4 * M}}, {"Y", {0, 0}, {0, M}}, {"Y", {6 * M, 3 * M}, {6 * M, 4 * M}}})
      walls.push_back({{"id", "w" + std::to_string(++n)}, {"floor", f}, {"direction", d}, {"spec", "brace_45x90"}, {"start", a}, {"end", b}, {"height_mm", 2700}, {"verified", true}});
  // before the wall calculation: every column on a 土台 is shown
  const std::size_t every = all().at("columns").size();
  ok("set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力（実建物ではない）"},
                                          {"floors", {floor("1", 40), floor("2", 20)}}, {"walls", walls}}}});
  json r = all();
  EXPECT_EQ(r.at("columns").size(), 6u);
  EXPECT_EQ(r.at("columns").size() + r.at("skipped").at("columns_without_wall").get<std::size_t>(), every);
  std::vector<std::string> keys;
  for (const auto& l : r.at("lines")) keys.push_back(l.at("key"));
  EXPECT_EQ(keys, (std::vector<std::string>{"X@0", "X@3640", "Y@0", "Y@5460"}));
  int bolts = 0, bolt12 = 0;
  for (const auto& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "anchor_bolt") {
      ++bolts;
      double x0, y0, z0, x1, y1, z1;
      m.document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
      bolt12 += std::abs((y0 + y1) / 2) < 5;
    }
  EXPECT_GT(bolts, 0);
  EXPECT_EQ(r.at("bolts").at("M12").at("in_model"), bolts);
  EXPECT_EQ(find(r.at("lines"), "key", "X@0").at("m12"), bolt12);

  // the inputs: the same 引抜き力 for the six, the joints by their marks (what is put in the model, or what the N value needs)
  inputs();
  json columns = json::object(), joints = json::object(), lines = json::object();
  for (const auto& c : r.at("columns")) {
    columns[c.at("key").get<std::string>()] = {{"pull_kn", 3}, {"source", kSource}};
    ASSERT_TRUE(c.at("mark").is_string()) << c.dump();
    joints[c.at("mark").get<std::string>()] = {{"kn", 9}, {"source", kSource}};
  }
  for (const auto& key : keys) lines[key] = {{"q_kn", 12}, {"source", kSource}};
  ok("set_sill_check", {{"columns", columns}, {"joints", joints}, {"lines", lines}});
  r = ok("sill_checks");
  for (const char* t : {"columns", "anchors", "lines"})
    for (const auto& row : r.at(t)) EXPECT_NE(row.at("status"), "not_evaluated") << row.dump();
  EXPECT_GE(r.at("anchors").size(), 6u);
  for (const auto& a : r.at("anchors")) {
    EXPECT_NEAR(at(a, "/demand_kn"), 9 * at(a, "/share"), 1e-6);
    EXPECT_DOUBLE_EQ(at(a, "/stem_mm"), 150);
    EXPECT_NE(a.at("text").get<std::string>().find("検定比"), std::string::npos);
  }
  // a mark put on a column's foot is the one looked at
  const std::string foot = r.at("columns")[0].at("key");
  const std::string key = foot.substr(0, foot.rfind('/')) + "/foot";
  ok("set_column_joints", {{"items", {{{"key", key}, {"mark", "(と)"}}}}});
  const json c = find(all().at("columns"), "key", foot);
  EXPECT_EQ(c.at("mark"), "(と)");
  EXPECT_EQ(c.at("status"), "not_needed");  // a 引き寄せ金物
}
