// Lane frame238 (docs/lanes/frame238.md): the member clashes (COM-01) that the examples E・F・G・N still failed after the
// frame rules of docs/452, sorted into what the check read wrong and what the frame generator made wrong, and fixed as
// rules that hold on any model (small ones here, not the examples):
// - check: a brace's end in the column at its end is the 仕口 令45条3項 asks for, read from the real shared solid (the
//   far-point test of the boxes counted a steep brace's end as a clash); a 間柱 crossing a brace is cut there (令45条4項:
//   the brace is not notched); two braces crossing in one wall (たすき掛け) are "not evaluated" (令45条4項 ただし書:
//   the notch needs the necessary reinforcement, which has no input) — never a pass, never hidden;
// - generator: a first-floor 大引 ends at an interior 土台 crossing its line (it ran through it), and stops at the end
//   face of a 土台 on its own line; a lean-to's outermost rafter along the upper storey's wall stands against the wall's
//   face (it stood in the wall).
// A real clash stays a clash: a brace through a column, a column crossing a brace, a まぐさ受け crossing a brace.
#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <map>
#include <set>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/ConstructionCheck.h"
#include "sbr/ConstructionGuide.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct Frame238 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json check(json options = {{"rules", {"COM-01"}}}) {
    const auto result = construction::checkFrame(m.document(), options.dump());
    EXPECT_TRUE(result) << result.error();
    return result ? json::parse(*result) : json::object();
  }
  ObjectId member(gp_Pnt a, gp_Pnt b, const std::string& role, double width, double depth, gp_Dir up) {
    Modeler::MemberSpec spec;
    spec.start = a;
    spec.end = b;
    spec.section.width = width;
    spec.section.depth = depth;
    spec.up = up;
    spec.role = role;
    spec.materialClass = "timber";
    const auto result = m.createMember(spec);
    EXPECT_TRUE(result) << result.error();
    return result ? *result : "";
  }
  // A wall in the XZ plane: columns 120 at x = 0 and 910, 0..2700; a brace 45 x 90 (45 across the wall).
  ObjectId column(double x) { return member({x, 0, 0}, {x, 0, 2700}, "column", 120, 120, gp_Dir(0, 1, 0)); }
  ObjectId brace(gp_Pnt a, gp_Pnt b) { return member(a, b, "brace", 90, 45, gp_Dir(0, 1, 0)); }
  // A stud 30 x 105 (105 across the wall).
  ObjectId stud(double x) { return member({x, 0, 0}, {x, 0, 2700}, "stud", 30, 105, gp_Dir(0, 1, 0)); }
  static std::vector<json> rows(const json& report, const std::string& status, const std::string& reason = "") {
    std::vector<json> out;
    for (const auto& r : report.at("results"))
      if (r.at("rule") == "COM-01" && r.at("status") == status && (reason.empty() || r.at("reason_code") == reason))
        out.push_back(r);
    return out;
  }
  static json summary(const json& report) {
    for (const auto& r : report.at("results"))
      if (r.at("rule") == "COM-01" && r.at("targets").empty()) return r;
    ADD_FAILURE() << "no COM-01 summary";
    return json::object();
  }
  json frame(json args) {
    args["preview"] = false;
    args["expected_revision"] = m.history().revision();
    const auto r = json::parse(api.execute(json{{"command", "generate_frame"}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << r.dump().substr(0, 800);
    return r.value("result", json::object());
  }
  json call(const std::string& command, json args) {
    const auto r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json::object());
  }
  std::vector<std::pair<std::string, std::array<double, 6>>> parts(const std::string& role) const {
    std::vector<std::pair<std::string, std::array<double, 6>>> out;
    for (const auto& o : m.document().objects()) {
      if (!o.attributes.count("kind") || o.attributes.at("kind") != role || o.attributes.count("display_only")) continue;
      std::array<double, 6> b{};
      m.document().worldBounds(o).Get(b[0], b[1], b[2], b[3], b[4], b[5]);
      out.push_back({o.attributes.count("frame_key") ? o.attributes.at("frame_key") : o.id, b});
    }
    return out;
  }
};
}  // namespace

// A brace from the foot of one column to the head of the next (one bay, ~71°): both ends are in the columns, the 仕口 of
// 令45条3項. Not a clash; an end connection whose fastening is not evaluated.
TEST_F(Frame238, BraceEndsInTheirColumnsAreEndConnections) {
  column(0);
  column(M);
  brace({0, 0, 0}, {M, 0, 2700});
  const auto report = check();
  EXPECT_TRUE(rows(report, "fail").empty()) << report.dump();
  const auto s = summary(report);
  EXPECT_EQ(s.at("status"), "not_evaluated");
  EXPECT_EQ(s.at("reason_code"), "end_connection_specification_missing");
  EXPECT_GE(s.at("measured").at("excluded_end_connections").get<int>(), 2);
}

// A brace that runs through a column (its end beyond it) and a column standing in a brace's middle are real clashes.
TEST_F(Frame238, ABraceThroughAColumnIsStillAClash) {
  const auto through = column(0);
  brace({-M / 2, 0, 0}, {M / 2, 0, 2700});
  const auto report = check();
  ASSERT_EQ(rows(report, "fail", "solid_intersection").size(), 1u) << report.dump();
  const auto targets = rows(report, "fail", "solid_intersection")[0].at("targets");
  EXPECT_NE(std::find(targets.begin(), targets.end(), through), targets.end());
}

// A 間柱 crossing a brace is cut there (the brace is not notched, 令45条4項): counted, not failed. A まぐさ受け (it carries
// a lintel) is not cut: that crossing stays a clash.
TEST_F(Frame238, AStudCrossingABraceIsCutButAJackIsNot) {
  column(0);
  column(M);
  brace({0, 0, 0}, {M, 0, 2700});
  stud(M / 2);
  auto report = check();
  EXPECT_TRUE(rows(report, "fail").empty()) << report.dump();
  EXPECT_EQ(summary(report).at("measured").at("allowances").value("stud_cut_at_brace", 0), 1);
  EXPECT_NE(summary(report).at("message").get<std::string>().find("第45条第4項"), std::string::npos);

  const auto jack = stud(M / 4);
  ASSERT_TRUE(m.setAttribute({jack}, "opening_jack", "まぐさ受け"));
  report = check();
  ASSERT_EQ(rows(report, "fail", "solid_intersection").size(), 1u) << report.dump();
  EXPECT_EQ(summary(report).at("measured").at("allowances").value("stud_cut_at_brace", 0), 1);
}

// A stud thinner across the wall than the brace would be cut through: a clash, not a notch.
TEST_F(Frame238, AStudCutThroughIsAClash) {
  column(0);
  column(M);
  brace({0, 0, 0}, {M, 0, 2700});
  member({M / 2, 0, 0}, {M / 2, 0, 2700}, "stud", 105, 30, gp_Dir(0, 1, 0));  // 30 across the wall
  EXPECT_EQ(rows(check(), "fail", "solid_intersection").size(), 1u);
}

// Two braces crossing in one wall (たすき掛け): not a pass and not hidden; one "not evaluated" row naming 令45条4項.
// Braces of two walls meeting in a corner column are end connections, not crossings.
TEST_F(Frame238, CrossBracesAreNotEvaluatedUnder45_4) {
  column(0);
  column(M);
  const auto a = brace({0, 0, 0}, {M, 0, 2700});
  const auto b = brace({M, 0, 0}, {0, 0, 2700});
  member({0, M, 0}, {0, M, 2700}, "column", 120, 120, gp_Dir(1, 0, 0));
  member({0, 0, 0}, {0, M, 2700}, "brace", 90, 45, gp_Dir(1, 0, 0));  // the Y wall's, from the same corner column
  const auto report = check();
  EXPECT_TRUE(rows(report, "fail").empty()) << report.dump();
  const auto crossing = rows(report, "not_evaluated", "cross_brace_reinforcement_missing");
  ASSERT_EQ(crossing.size(), 1u) << report.dump();
  EXPECT_EQ(crossing[0].at("targets"), json::array({a, b}));
  EXPECT_NE(crossing[0].at("required").at("law").get<std::string>().find("第45条第4項"), std::string::npos);
  EXPECT_EQ(summary(report).at("measured").at("allowances").value("cross_brace", 0), 1);
  EXPECT_EQ(summary(report).at("status"), "not_evaluated");
}

// Two level beams crossing at their middles stay a clash (the end rule reads ends only).
TEST_F(Frame238, MidSpanCrossingOfBeamsStaysAClash) {
  member({0, 500, 0}, {1000, 500, 0}, "beam", 100, 100, gp_Dir(0, 0, 1));
  member({500, 0, 0}, {500, 1000, 0}, "beam", 100, 100, gp_Dir(0, 0, 1));
  EXPECT_EQ(rows(check(), "fail", "solid_intersection").size(), 1u);
}

// The generator: interior sills across the first floor's girder lines (the girders on Y1 and Y3 of a 4 x 4) and one on
// a girder's own line meeting a crossing one in a T (the run reaches past the grid point): no girder runs through a sill
// or into its end, and the frame has no clash.
TEST_F(Frame238, GirdersStopAtInteriorSills) {
  frame({{"inputs", {{"x_bays", 4}, {"y_bays", 4}, {"storeys", 1},
                     {"interior_sills", {{{"from", {2, 0}}, {"to", {2, 4}}}, {{"from", {3, 3}}, {"to", {4, 3}}}}}}}});
  const auto sills = parts("sill");
  const auto girders = parts("floor_girder");
  ASSERT_FALSE(girders.empty());
  for (const auto& [gk, g] : girders)
    for (const auto& [sk, s] : sills) {
      const double x = std::min(g[3], s[3]) - std::max(g[0], s[0]), y = std::min(g[4], s[4]) - std::max(g[1], s[1]),
                   z = std::min(g[5], s[5]) - std::max(g[2], s[2]);
      const double depthIntoSill = std::min(x, y);
      // a girder's end may frame into the side of a crossing sill (an end connection), never pass it or lie along it
      if (x > 1 && y > 1 && z > 1) EXPECT_LE(depthIntoSill, 67.5 + 1)  /* lane outerdefault1: to the grid line, of an outer sill 7.5 in */ << gk << " / " << sk;
      if (x > 1 && y > 1 && z > 1) EXPECT_FALSE(g[0] < s[0] - 1 && g[3] > s[3] + 1) << gk << " runs through " << sk;
    }
  const auto report = check();
  EXPECT_TRUE(rows(report, "fail").empty()) << report.dump().substr(0, 2000);
  // Each girder's ends still bear: on a sill, or framed into a sill's side (not "no support").
  const auto bearing = check({{"rules", {"COM-02", "TMB-02"}}});
  for (const auto& r : bearing.at("results"))
    if (r.at("status") == "fail") ADD_FAILURE() << r.dump();
}

// Example G's plan: the lean-to's 寄棟 ends at the upper storey's west wall (X6). Its outermost rafters along that wall
// stand against the wall's face, none in the wall, and the frame has no clash there.
TEST_F(Frame238, LeanToEdgeRafterStandsAgainstTheUpperWall) {
  const json in = {{"x_bays", 13}, {"y_bays", 10}, {"storeys", 2}, {"roof", "gable"}, {"ridge_axis", "x"},
                   {"first_floor", {{"outline", json::array({{0, 0}, {13, 0}, {13, 6}, {5, 6}, {5, 10}, {0, 10}})}}},
                   {"second_floor", {{"x", {6, 13}}, {"y", {0, 6}}}}};
  const json first = frame({{"inputs", in}});
  const std::string id = first.at("frame");
  double fl2 = 0;
  for (const auto& l : m.levels())
    if (l.id == first.at("levels").at("second_fl").get<std::string>()) fl2 = l.elevation;
  call("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 6 * M}, {5 * M, 6 * M}, {5 * M, 10 * M}, {0, 10 * M}})},
                       {"kind", "hip"}, {"height", fl2}, {"pitch", 4}, {"eave", 600}, {"wall_sides", json::array({1})}});
  frame({{"replace", id}});
  int near = 0;
  for (const auto& [key, b] : parts("rafter")) {
    if (key.rfind("roof/fit/", 0) != 0) continue;
    // in the wall: across X6 within its half-thickness (52.5: lane outerdefault1), along the wall (Y 0..5460)
    const bool inWall = b[3] > 6 * M - 52.5 + 1 && b[0] < 6 * M + 52.5 - 1 && b[4] > 1 && b[1] < 6 * M - 1;
    EXPECT_FALSE(inWall) << key;
    near += std::abs(b[3] - (6 * M - 52.5)) < 1;
  }
  EXPECT_GT(near, 0);  // the outermost one at the wall's face
  const auto report = check({{"rules", {"COM-01"}}, {"pair_budget", 20000}});
  for (const auto& r : rows(report, "fail", "solid_intersection")) ADD_FAILURE() << r.dump();
  EXPECT_TRUE(report.value("complete", false));
}

// COM-03 tells how the frame's joint marks cut a member longer than the stock (its longest piece), so a reader sees
// whether the marks already keep every piece within the stock; the status is as before (a mark is not the joint's
// specification: docs/lanes/frame238.md §4 asks the owner how to treat it).
TEST_F(Frame238, StockCheckTellsTheJointMarksPieces) {
  frame({{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2}, {"stock_length", 3000}}}});
  const auto report = check({{"rules", {"COM-03"}}});
  int covered = 0;
  for (const auto& r : report.at("results")) {
    if (r.at("rule") != "COM-03") continue;
    const std::string reason = r.at("reason_code");
    if (reason != "joint_required" && reason != "joint_specification_missing") continue;
    const auto& measured = r.at("measured");
    ASSERT_TRUE(measured.contains("joint_marks")) << r.dump();
    ASSERT_TRUE(measured.contains("longest_piece")) << r.dump();
    EXPECT_LE(measured.at("longest_piece").get<double>(), measured.at("length").get<double>() + 1e-6);
    const bool split = measured.at("joint_marks").get<int>() > 0 && measured.at("longest_piece").get<double>() <= 3000 + 1;
    // A (owner, 2026-12-12): marks that cut every piece within the stock: not evaluated (the joint's form and
    // fastening, 令47条1項, not given), never a pass from the marks alone; otherwise a fail as before.
    if (split) {
      ++covered;
      EXPECT_EQ(r.at("status"), "not_evaluated") << r.dump();
      EXPECT_EQ(reason, "joint_specification_missing") << r.dump();
      EXPECT_NE(r.at("message").get<std::string>().find("定尺以内に割れています"), std::string::npos) << r.dump();
      EXPECT_NE(r.at("message").get<std::string>().find("目印だけでは満たした扱いにしません"), std::string::npos) << r.dump();
    } else {
      EXPECT_EQ(r.at("status"), "fail") << r.dump();
      EXPECT_EQ(reason, "joint_required") << r.dump();
    }
  }
  EXPECT_GT(covered, 0);
}

// The overlaps read as a 納まり come only from the table (checks.json clash_allowances): the same steep member ending in
// a column, given a role pair the table does not name (a 転び止め: lane frame238b, a "beam" framed into a column is the
// table's row horizontal_end_in_member now), is a clash; every entry says its kind, the range its shape allows and its
// basis (law, or practice to be confirmed).
TEST_F(Frame238, OnlyTheTablesRolePairsAreExcused) {
  column(0);
  column(M);
  member({0, 0, 0}, {M, 0, 2700}, "blocking", 90, 45, gp_Dir(0, 1, 0));
  EXPECT_FALSE(rows(check(), "fail", "solid_intersection").empty());

  const json guide = json::parse(construction::guideData("timber", "{}"));
  const auto& entries = guide.at("checks").at("clash_allowances").at("entries");
  ASSERT_EQ(entries.size(), 15u);  // frame238's 4, the 7 rows lane frame238b moved in, facepanel's panel_notch, houses3's 小屋貫, refbuild2's panel_notch_opening, houses6a's panel_notch_roof
  for (const auto& e : entries) {
    EXPECT_FALSE(e.at("range").get<std::string>().empty()) << e.dump();
    EXPECT_FALSE(e.at("basis").at("text").get<std::string>().empty()) << e.dump();
    const std::string type = e.at("basis").at("type");
    EXPECT_TRUE(type == "law" || type == "law_and_practice" || type == "practice") << e.dump();
  }
}

// ---- Lane frame238 (B): the joints' form and fastening (令47条1項) and the たすき掛け reinforcement (令45条4項ただし書),
// chosen from the table checks.json joint_specs (each row with its basis), by member (frame_key) or by role.
namespace {
std::vector<json> com03(const json& report, const std::string& status, const std::string& reason) {
  std::vector<json> out;
  for (const auto& r : report.at("results"))
    if (r.at("rule") == "COM-03" && r.at("status") == status && r.at("reason_code") == reason) out.push_back(r);
  return out;
}
}  // namespace

// Every row of the table names its use, roles, status and a basis read from e-Gov (law text, or practice to confirm).
TEST_F(Frame238, TheJointTableHasABasisForEveryRow) {
  const json guide = json::parse(construction::guideData("timber", "{}"));
  const auto& rows = guide.at("checks").at("joint_specs").at("entries");
  ASSERT_GE(rows.size(), 5u);
  for (const auto& e : rows) {
    EXPECT_TRUE(e.at("use") == "splice" || e.at("use") == "cross_brace" || e.at("use") == "beam_seat") << e.dump();
    EXPECT_NE(e.at("basis").at("url").get<std::string>().find("laws.e-gov.go.jp"), std::string::npos) << e.dump();
    const std::string text = e.at("basis").at("text");
    EXPECT_TRUE(text.find("第47条第1項") != std::string::npos || text.find("第45条第4項") != std::string::npos) << e.dump();
    if (e.at("basis").at("type") == "law_and_practice") EXPECT_NE(text.find("慣行・要確認"), std::string::npos) << e.dump();
    // §13: a 継手 row reads 平12建告1460号 第三号 from MLIT's PDF (not on e-Gov), with where and when.
    if (e.at("use") == "splice") {
      EXPECT_NE(text.find("1460号 第三号"), std::string::npos) << e.dump();
      EXPECT_NE(e.at("basis").at("notice_url").get<std::string>().find("www.mlit.go.jp/notice"), std::string::npos) << e.dump();
      EXPECT_EQ(e.at("basis").at("notice_read"), "2026-12-12") << e.dump();
    }
  }
  // The hardware row passes like NOB-05's 金物; the nailed 根太・垂木 row stays not evaluated (the notice sets nothing).
  for (const auto& e : rows) {
    if (e.at("id") == "hardware_product") EXPECT_EQ(e.at("status"), "pass");
    if (e.at("id") == "butt_nailed_on_support") EXPECT_EQ(e.at("status"), "not_evaluated");
  }
  EXPECT_NE(construction::guideMarkdown("timber").find("joint_specs"), std::string::npos);
}

// B: a pass row chosen for the roles makes the split members pass; a row whose fastening the law text does not name
// (釘打ち on the 根太・垂木) stays not evaluated with its own reason. Undo takes the choice away in one step.
TEST_F(Frame238, JointsChosenByRolePassTheSplitMembers) {
  frame({{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2}, {"stock_length", 3000}}}});
  const auto before = check({{"rules", {"COM-03"}}});
  const auto missing = com03(before, "not_evaluated", "joint_specification_missing");
  ASSERT_FALSE(missing.empty());
  std::set<std::string> roles;
  for (const auto& r : missing) roles.insert(m.document().find(r.at("targets")[0])->attributes.at("kind"));
  json input = {{"roles", json::object()}, {"members", json::object()}};
  for (const auto& role : roles)
    input["roles"][role] = {{"spec", role == "joist" || role == "rafter" ? "butt_nailed_on_support" : "koshikake_kama_bolt"}};
  const auto revision = m.history().revision();
  call("set_frame_joints", {{"input", input}});
  EXPECT_EQ(m.history().revision(), revision + 1);
  const auto after = check({{"rules", {"COM-03"}}});
  EXPECT_TRUE(com03(after, "not_evaluated", "joint_specification_missing").empty()) << after.dump().substr(0, 2000);
  const auto passed = com03(after, "pass", "joint_specified");
  const auto nailed = com03(after, "not_evaluated", "joint_fastening_unverified");
  EXPECT_EQ(passed.size() + nailed.size(), missing.size());
  ASSERT_FALSE(passed.empty());
  EXPECT_EQ(passed[0].at("measured").at("joint_spec"), "koshikake_kama_bolt");
  EXPECT_EQ(passed[0].at("measured").at("joint_spec_from"), "role");
  EXPECT_NE(passed[0].at("required").at("joint_basis").at("text").get<std::string>().find("第47条第1項"), std::string::npos);
  for (const auto& r : nailed)
    EXPECT_TRUE(m.document().find(r.at("targets")[0])->attributes.at("kind") == "joist" ||
                m.document().find(r.at("targets")[0])->attributes.at("kind") == "rafter");
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(com03(check({{"rules", {"COM-03"}}}), "not_evaluated", "joint_specification_missing").size(), missing.size());
}

// B: a member's own choice, given through one of its joint marks (what the person clicks), comes before its role's,
// is kept by frame_key when the frame is made again, and is saved with the file.
TEST_F(Frame238, AJointMarkChoosesItsMembersJoint) {
  const auto made = frame({{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2}, {"stock_length", 3000}}}});
  const auto missing = com03(check({{"rules", {"COM-03"}}}), "not_evaluated", "joint_specification_missing");
  ASSERT_FALSE(missing.empty());
  std::string target, mark, key;
  for (const auto& r : missing) {
    const auto* o = m.document().find(r.at("targets")[0]);
    const std::string k = o->attributes.at("frame_key");
    if (o->attributes.at("kind") == "joist" || o->attributes.at("kind") == "rafter") continue;
    for (const auto& j : m.document().objects())
      if (j.attributes.count("kind") && j.attributes.at("kind") == "joint" && j.attributes.count("frame_key") &&
          j.attributes.at("frame_key").rfind(k + "/joint/", 0) == 0) {
        target = o->id, mark = j.id, key = k;
        break;
      }
    if (!mark.empty()) break;
  }
  ASSERT_FALSE(mark.empty());
  const auto shown = call("frame_joints", {{"ids", {mark}}});
  ASSERT_EQ(shown.at("selected").size(), 1u);
  EXPECT_EQ(shown.at("selected")[0].at("member"), target);
  EXPECT_EQ(shown.at("selected")[0].at("use"), "splice");
  call("set_frame_joints", {{"ids", {mark}}, {"spec", "koshikake_kama_kasugai"}});
  const auto statusOf = [&](const json& report, const std::string& key) {
    for (const auto& r : report.at("results"))
      if (r.at("rule") == "COM-03" && m.document().find(r.at("targets")[0]) &&
          m.document().find(r.at("targets")[0])->attributes.at("frame_key") == key)
        return r;
    return json::object();
  };
  auto row = statusOf(check({{"rules", {"COM-03"}}}), key);
  EXPECT_EQ(row.value("status", ""), "pass") << row.dump();
  EXPECT_EQ(row.at("measured").at("joint_spec_from"), "member");
  // Made again: the same frame_key keeps the choice.
  frame({{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 2}, {"stock_length", 3000}}}, {"replace", made.at("frame")}});
  row = statusOf(check({{"rules", {"COM-03"}}}), key);
  EXPECT_EQ(row.value("status", ""), "pass") << row.dump();
  // Saved and opened again.
  Document copy;
  ASSERT_TRUE(deserializeDocument(serializeDocument(m.document()), copy));
  EXPECT_EQ(copy.settings().frameJoints, m.document().settings().frameJoints);
  EXPECT_NE(copy.settings().frameJoints.find("koshikake_kama_kasugai"), std::string::npos);
}

// B: what the table asks is checked when chosen: a hardware row needs the product and its source; a 筋かい row is not
// a joint for a beam, nor a joint row a 筋かい's reinforcement; a row not in the table is refused. Nothing changes.
TEST_F(Frame238, AChoiceTheTableDoesNotAllowIsRefused) {
  const auto beam = member({0, 0, 3000}, {5000, 0, 3000}, "floor_beam", 120, 240, gp_Dir(0, 0, 1));
  const auto b = brace({0, 0, 0}, {M, 0, 2700});
  const auto revision = m.history().revision();
  const auto refused = [&](json args) {
    const auto r = json::parse(api.execute(json{{"command", "set_frame_joints"}, {"args", args}}.dump()));
    EXPECT_FALSE(r.value("ok", true)) << args.dump();
  };
  refused({{"ids", {beam}}, {"spec", "hardware_product"}});
  refused({{"ids", {beam}}, {"spec", "hardware_product"}, {"product", "x"}});
  refused({{"ids", {beam}}, {"spec", "cross_brace_hardware"}, {"product", "x"}, {"source", "y"}});
  refused({{"ids", {b}}, {"spec", "koshikake_kama_bolt"}});
  refused({{"ids", {beam}}, {"spec", "no_such_row"}});
  refused({{"input", {{"roles", {{"stud", {{"spec", "koshikake_kama_bolt"}}}}}}}});
  EXPECT_EQ(m.history().revision(), revision);
  call("set_frame_joints", {{"ids", {beam}}, {"spec", "hardware_product"}, {"product", "短冊金物 S"}, {"source", "カタログ"}});
  EXPECT_EQ(m.history().revision(), revision + 1);
  const auto shown = call("frame_joints", {{"ids", {beam}}});
  EXPECT_EQ(shown.at("selected")[0].at("spec"), "hardware_product");
  EXPECT_FALSE(shown.at("selected")[0].contains("problem"));
}

// 3 (a): the たすき掛け reinforcement chosen on either brace takes the crossing out of "not evaluated" (a pass row of the
// table, the strength not computed); the summary counts it by the row.
TEST_F(Frame238, CrossBraceReinforcementResolvesTheCrossing) {
  column(0);
  column(M);
  const auto a = brace({0, 0, 0}, {M, 0, 2700});
  brace({M, 0, 0}, {0, 0, 2700});
  ASSERT_EQ(rows(check(), "not_evaluated", "cross_brace_reinforcement_missing").size(), 1u);
  call("set_frame_joints", {{"ids", {a}}, {"spec", "cross_brace_hardware"}, {"product", "筋かい交差金物 X"}, {"source", "カタログ"}});
  const auto report = check();
  EXPECT_TRUE(rows(report, "not_evaluated", "cross_brace_reinforcement_missing").empty()) << report.dump();
  EXPECT_TRUE(rows(report, "fail").empty()) << report.dump();
  EXPECT_EQ(summary(report).at("measured").at("reinforced").value("cross_brace_hardware", 0), 1);
  EXPECT_NE(summary(report).at("message").get<std::string>().find("補強「"), std::string::npos);
}
