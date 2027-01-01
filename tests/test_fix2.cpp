// Lane fix2 (docs/lanes/fix2.md): the proposals counted from the wall calculation's rows (no frame made again: fast),
// several bearing walls in one step with the frame made again once (add_bearing_walls), and the N value's 金物 put at the
// column ends (set_column_joints) against the method needed: lower is a fail with a proposal to raise it, none given
// stays not evaluated with the input named. Before the lane: no add_bearing_walls / set_column_joints ("unknown
// command"), the proposals took about 20 s on this house, and the N value had one not-evaluated row only.
#include <gtest/gtest.h>

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include <gp.hxx>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct Fix2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  ObjectId interior, south, north2, frame;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  double level(const std::string& suffix) {
    for (const auto& l : m.document().settings().levels)
      if (l.name.size() >= suffix.size() && l.name.compare(l.name.size() - suffix.size(), suffix.size(), suffix) == 0)
        return l.elevation;
    ADD_FAILURE() << "no level " << suffix;
    return 0;
  }
  static json floor(std::string id, double area, double weight) {
    return json{{"id", id}, {"name", id + "階"}, {"area_m2", area}, {"weight_kn", weight}, {"wind_x_m2", 12},
                {"wind_y_m2", 12}, {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
  }
  static json wall(std::string id, std::string floor, std::string direction, json start, json end, double h = 2700) {
    return {{"id", id}, {"floor", floor}, {"direction", direction}, {"spec", "brace_45x90"}, {"start", start},
            {"end", end}, {"height_mm", h}, {"verified", true}};
  }
  // Lane oneanswer1: the 見付面積 the model's own (one left behind is 要確認), and the walls there so strong (a table of the test's
  // own) that the 1st storey's Y is 2.5 m short of it, the rest enough.
  void modelWind() {
    json in = json::parse(m.document().settings().wallCalculation);
    const json own = ok("structure_assist").at("suggested_wall_floors");
    for (std::size_t i = 0; i < 2; ++i)
      for (const char* key : {"wind_x_m2", "wind_y_m2"}) in["floors"][i][key] = own.at(i).at(key);
    const double need = own.at(0).at("wind_y_m2").get<double>() * 0.5;
    json t = json::parse(construction::wallTables());
    t["version"] = "oneanswer1-test-v1", t["normative"] = "user", t["source"]["name"] = "計算テストの独自表（実の資料ではない）";
    t["entries"]["strong"] = {{"name", "壁（計算テスト）"}, {"ratio", 7.0}, {"brace", false}, {"conditions", "計算テスト"}};
    t["entries"]["short"] = {{"name", "壁（計算テスト）"}, {"ratio", (need - 2.5) / 1.82}, {"brace", false}, {"conditions", "計算テスト"}};
    for (json& w : in["walls"]) w["spec"] = w.at("id") == "c" || w.at("id") == "d" ? "short" : "strong";
    in["table_snapshot"] = t;
    ok("set_wall_calculation", {{"inputs", in}});
  }
  // A 6 x 4 bays two-storey frame with braces at the four outer corners of each storey and walls drawn: the outline
  // of the first storey (a window in the south wall between X3 and X4), an interior wall on X4 (x = 3M), and the
  // second storey's north wall. The wall calculation has the braces' walls; `weight` sets how much is needed.
  void house(double weight1 = 40, double weight2 = 20, bool foundation = true) {
    const auto br = [](int storey, int i, int j, int u, int v) {
      return json{{"storey", storey}, {"from", {i, j}}, {"to", {u, v}}};
    };
    json inputs = {{"x_bays", 6}, {"y_bays", 4},
                   {"braces", json::array({br(1, 0, 0, 1, 0), br(1, 5, 4, 6, 4), br(1, 0, 0, 0, 1), br(1, 6, 3, 6, 4),
                                           br(2, 0, 0, 1, 0), br(2, 5, 4, 6, 4), br(2, 0, 0, 0, 1), br(2, 6, 3, 6, 4)})}};
    const json made = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    frame = made.value("frame", std::string());
    // the 布基礎 made from the frame (a 土台 added under a bearing wall has it made again with it)
    if (foundation)
      ok("generate_foundation", {{"inputs", {{"frame", frame}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    const double fl1 = level("1FL"), fl2 = level("2FL");
    const json outer = ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                          {"type", "exterior_siding"}, {"height", fl2 - fl1}, {"base", fl1}});
    south = outer.at("ids")[3];
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {3.5 * M, 0, fl1 + 800 + 550}},
                          {"width", 600}, {"height", 1100}, {"sill", 800}});
    interior = ok("create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"},
                                  {"height", fl2 - fl1}, {"base", fl1}}).at("ids")[0];
    north2 = ok("create_wall", {{"points", json::array({{6 * M, 4 * M}, {0, 4 * M}})}, {"type", "exterior_siding"},
                                {"height", 2600}, {"base", fl2}}).at("ids")[0];
    json given{{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
               {"input_basis", "計算テストの仮想入力（実建物ではない）"},
               {"floors", {floor("1", 19.87, weight1), floor("2", 19.87, weight2)}},
               {"walls", {wall("a", "1", "X", {0, 0}, {M, 0}), wall("b", "1", "X", {5 * M, 4 * M}, {6 * M, 4 * M}),
                          wall("c", "1", "Y", {0, 0}, {0, M}), wall("d", "1", "Y", {6 * M, 3 * M}, {6 * M, 4 * M}),
                          wall("e", "2", "X", {0, 0}, {M, 0}), wall("f", "2", "X", {5 * M, 4 * M}, {6 * M, 4 * M}),
                          wall("g", "2", "Y", {0, 0}, {0, M}), wall("h", "2", "Y", {6 * M, 3 * M}, {6 * M, 4 * M})}}};
    ok("set_wall_calculation", {{"inputs", given}});
  }
  json add(json args, bool apply = true) {
    const json preview = ok("add_bearing_wall", args);
    if (preview.value("status", std::string()) == "refused" && std::getenv("SBR_BW_DEBUG"))
      std::ofstream(std::getenv("SBR_BW_DEBUG"), std::ios::app) << preview.dump() << "\n";
    if (!apply || preview.value("status", std::string()) != "ok") return preview;
    args["preview"] = false;
    args["expected_revision"] = preview.at("revision");
    return ok("add_bearing_wall", args);
  }
  // check_structure's fails, by rule.
  std::map<std::string, int> fails() {
    std::map<std::string, int> out;
    const json s = ok("check_structure");
    for (const auto& r : s.at("checks"))
      if (r.at("status") == "fail") ++out[r.at("rule").get<std::string>()];
    return out;
  }
  json row(const std::string& floor, const std::string& direction) {
    const json q = ok("check_wall_quantity");
    for (const auto& r : q.at("rows"))
      if (r.at("floor") == floor && r.at("direction") == direction) return r;
    return json();
  }
  int columnsAt(double x, double y, double z0, double z1) {
    int n = 0;
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind");
      if (k == o.attributes.end() || (k->second != "column" && k->second != "through_column")) continue;
      double a, b, c, d, e, f;
      m.document().worldBounds(o).Get(a, b, c, d, e, f);
      if (x >= a - 1 && x <= d + 1 && y >= b - 1 && y <= e + 1 && std::min(f, z1) - std::max(c, z0) > (z1 - z0) / 2) ++n;
    }
    return n;
  }
  std::vector<const Object*> braces(const std::string& wallId) {
    std::vector<const Object*> out;
    for (const auto& o : m.document().objects()) {
      const auto w = o.attributes.find("bearing_wall");
      if (w != o.attributes.end() && w->second == wallId) out.push_back(&o);
    }
    return out;
  }
};
bool has(const json& rows, const std::string& rule) {
  for (const auto& r : rows)
    if (r.value("rule", std::string()).find(rule) != std::string::npos) return true;
  return false;
}
}  // namespace


json nRow(const json& rows, const std::string& reason) {
  for (const auto& r : rows)
    if (r.value("rule", std::string()) == "N-VALUE" && r.value("reason_code", std::string()) == reason) return r;
  return json();
}

// The proposals in a few seconds: counted from the wall calculation's rows, the frame not made again (the model's
// revision and objects untouched), each with the row before / after.
TEST_F(Fix2, ProposalsAreCountedFromTheRowsInAFewSeconds) {
  house(45, 15);
  const auto objects = m.document().objects().size();
  const auto t0 = std::chrono::steady_clock::now();
  const json p = ok("propose_structure_fixes");
  const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  EXPECT_LT(seconds, 5.0) << seconds;
  EXPECT_EQ(m.document().objects().size(), objects);
  ASSERT_FALSE(p.at("proposals").empty());
  bool set = false;
  for (const auto& q : p.at("proposals")) {
    const json& e = q.at("effect");
    if (q.at("kind") == "set") set = true;
    if (q.at("kind") == "bearing_wall" || q.at("kind") == "set") {
      EXPECT_TRUE(e.contains("counted"));
      EXPECT_NEAR(e.at("row").at("existing_after_m").get<double>() - e.at("row").at("existing_before_m").get<double>(),
                  e.at("effective_m").get<double>(), 1e-9);
    }
  }
  EXPECT_TRUE(set);  // 1階 Y needs two walls
}

// Several bearing walls in one step, the frame made again once: preview on a copy, apply as one undo step.
TEST_F(Fix2, SeveralBearingWallsGoInTogether) {
  house(45, 15);
  modelWind();
  const json walls = {{{"wall", interior}, {"from", "X4/Y1"}, {"to", "X4/Y2"}, {"kind", "brace_45x90"}, {"verified", true}},
                      {{"wall", interior}, {"from", "X4/Y4"}, {"to", "X4/Y5"}, {"kind", "brace_45x90"}, {"verified", true}}};
  const json preview = ok("add_bearing_walls", {{"walls", walls}, {"on_modified", "preserve"}});
  ASSERT_EQ(preview.value("status", std::string()), "ok") << preview.dump().substr(0, 2000);
  EXPECT_EQ(row("1", "Y").at("status"), "fail");
  EXPECT_EQ(preview.at("effect").at("hardware").size(), 2u);
  const long long revision = m.history().revision();
  ok("add_bearing_walls", {{"walls", walls}, {"on_modified", "preserve"}, {"preview", false}, {"expected_revision", preview.at("revision")}});
  EXPECT_EQ(m.history().revision(), revision + 1);
  EXPECT_EQ(row("1", "Y").at("status"), "pass");
  EXPECT_EQ(braces("bw1").size(), 1u);
  EXPECT_EQ(braces("bw2").size(), 1u);
  ok("undo");
  EXPECT_EQ(row("1", "Y").at("status"), "fail");
}

// Apply of a set: the walls together, the NG count after from the model.
TEST_F(Fix2, ASetIsAppliedWithTheFrameMadeAgainOnce) {
  house(45, 15);
  modelWind();
  const json p = ok("propose_structure_fixes");
  std::string ng;
  for (const auto& n : p.at("ngs"))
    if (n.at("rule") == "LAT-01" && n.at("floor") == "1" && n.at("direction") == "Y") ng = n.at("id");
  json set;
  for (const auto& q : p.at("proposals"))
    if (q.at("kind") == "set" && q.at("ngs")[0] == ng) set = q;
  ASSERT_FALSE(set.is_null()) << p.dump().substr(0, 3000);
  const json tried = ok("apply_structure_fixes", {{"ids", {set.at("id")}}, {"preview", true}});
  EXPECT_LT(tried.at("fails_after").get<int>(), tried.at("fails_before").get<int>()) << tried.dump().substr(0, 2000);
  EXPECT_FALSE(tried.at("hardware").empty());
  const long long revision = m.history().revision();
  ok("apply_structure_fixes", {{"ids", {set.at("id")}}});
  EXPECT_EQ(m.history().revision(), revision + 1);
  EXPECT_EQ(row("1", "Y").at("status"), "pass");
}

// Lane blankwalk6: no free bay left in the direction and the storey still short: the 片筋かい there made たすき掛け in their own bays, the
// fewest that do; applied, the walls stand where they stood and the row passes; one undo.
TEST_F(Fix2, WithNoFreeBayLeftTheBracesAreMadeCross) {
  house(45, 15);
  const auto setNeed = [&](double weight) {
    json in = json::parse(m.document().settings().wallCalculation);
    in["floors"][0]["weight_kn"] = weight;
    ok("set_wall_calculation", {{"inputs", in}});
  };
  setNeed(4000);
  std::set<std::string> refused;
  for (int i = 0; i < 20; ++i) {  // every free bay of 1階 Y taken
    json first;
    const json p = ok("propose_structure_fixes", {{"kinds", {"brace_45x90"}}, {"max_per_ng", 30}});
    for (const auto& q : p.at("proposals"))
      if (first.is_null() && q.at("kind") == "bearing_wall" && q.value("storey", 0) == 1 && q.value("direction", std::string()) == "Y" &&
          !refused.count(q.at("command").at("args").dump()))
        first = q.at("command").at("args");
    if (first.is_null()) break;
    const std::string key = first.dump();
    first["on_modified"] = "preserve";
    if (add(first).value("preview", true)) refused.insert(key);
  }
  modelWind();
  {  // (modelWind gave every wall the test's own kind: these are braces)
    json in = json::parse(m.document().settings().wallCalculation);
    for (json& w : in["walls"])
      if (w.contains("bearing_wall")) w["spec"] = "brace_45x90";
    ok("set_wall_calculation", {{"inputs", in}});
  }
  const double have = row("1", "Y").at("existing_m");
  const auto walls = [&] {
    const json in = json::parse(m.document().settings().wallCalculation);
    std::pair<int, int> n;  // all of 1階 Y, those crossed
    for (const auto& w : in.at("walls"))
      if (w.at("floor") == "1" && w.at("direction") == "Y") ++n.first, n.second += w.at("spec") == "brace_cross_45x90";
    return n;
  };
  const auto was = walls();
  // the need over what stands and what the bays told as free (but refused when tried) could bring
  setNeed(4000);
  setNeed(4000 * (have + 1.82 * static_cast<double>(refused.size()) + 1.0) / row("1", "Y").at("required_m").get<double>());
  ASSERT_EQ(row("1", "Y").at("status"), "fail") << row("1", "Y").dump();
  const json p = ok("propose_structure_fixes", {{"kinds", {"brace_45x90"}}});
  json stronger;
  for (const auto& q : p.at("proposals"))
    if (q.at("kind") == "stronger" && q.at("direction") == "Y") stronger = q;
  ASSERT_FALSE(stronger.is_null()) << p.dump().substr(0, 3000);
  EXPECT_EQ(stronger.at("effect").at("row").at("status_after"), "pass");
  const auto revision = m.history().revision();
  const json done = ok("apply_structure_fixes", {{"ids", {stronger.at("id")}}});
  EXPECT_EQ(m.history().revision(), revision + 1);
  EXPECT_EQ(row("1", "Y").at("status"), "pass") << done.dump().substr(0, 1500);
  EXPECT_EQ(walls().first, was.first);
  EXPECT_GT(walls().second, was.second);
  ok("undo");
  EXPECT_EQ(walls(), was);
}

// The N value against the 金物 put: none given anywhere is one not-evaluated row naming the input; a lower one fails and
// gets a proposal to raise it to the method needed; applied, the fail is gone. Kept in the file.
TEST_F(Fix2, TheMetalPutAtAColumnEndIsCheckedAgainstTheNValue) {
  house();
  const json none = ok("check_structure");
  const json missing = nRow(none.at("checks"), "installed_joint_missing");
  ASSERT_FALSE(missing.is_null()) << none.at("checks").dump().substr(0, 2000);
  EXPECT_NE(missing.at("message").get<std::string>().find("set_column_joints"), std::string::npos);
  // a column whose head needs more than (い)
  const json n = ok("column_n_values");
  json column;
  for (const auto& c : n.at("columns"))
    if (c.value("status", std::string()) == "evaluated" && c.contains("head_key") && c.value("head", std::string()) != "(い)" &&
        c.value("head", std::string()).rfind("(", 0) == 0)
      column = c;
  ASSERT_FALSE(column.is_null()) << n.dump().substr(0, 2000);
  const std::string key = column.at("head_key"), need = column.at("head");
  ok("set_column_joints", {{"items", {{{"key", key}, {"mark", "(い)"}}}}});
  EXPECT_EQ(ok("column_n_values").at("columns").dump().find("\"short\"") != std::string::npos, true);
  const json after = ok("check_structure");
  const json short_ = nRow(after.at("checks"), "installed_joint_short");
  ASSERT_FALSE(short_.is_null());
  EXPECT_EQ(short_.at("status"), "fail");
  EXPECT_NE(short_.at("message").get<std::string>().find(need), std::string::npos);
  // the other ends: not given, not evaluated (not a pass)
  EXPECT_FALSE(nRow(after.at("checks"), "installed_joint_missing").is_null());
  const json p = ok("propose_structure_fixes");
  json raise;
  for (const auto& q : p.at("proposals"))
    if (q.at("kind") == "joint") raise = q;
  ASSERT_FALSE(raise.is_null()) << p.dump().substr(0, 2000);
  EXPECT_EQ(raise.at("to_mark"), need);
  EXPECT_EQ(raise.at("from_mark"), "(い)");
  const int before = p.at("fails_before");
  ok("apply_structure_fixes", {{"ids", {raise.at("id")}}});
  EXPECT_EQ(ok("check_structure").at("verdict").at("fail").get<int>(), before - 1);
  EXPECT_TRUE(nRow(ok("check_structure").at("checks"), "installed_joint_short").is_null());
  // kept in the file
  const std::string file = testing::TempDir() + "fix2_column_joints.sbr";
  ASSERT_TRUE(m.save(file));
  Modeler reopened;
  ASSERT_TRUE(reopened.load(file));
  EXPECT_EQ(Modeler::columnJointsOf(reopened.document()).at(key), need);
  // not a mark of the table, not a column-joint key: refused
  EXPECT_FALSE(run("set_column_joints", {{"items", {{{"key", key}, {"mark", "(を)"}}}}}).value("ok", true));
  EXPECT_FALSE(run("set_column_joints", {{"items", {{{"key", "beam/1"}, {"mark", "(い)"}}}}}).value("ok", true));
}
