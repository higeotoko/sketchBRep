// Lane fix1 (docs/lanes/fix1.md): proposals for the structural fails (NG), previewed with their effect, applied only by
// ids as one undo step: propose_structure_fixes / apply_structure_fixes, and add_frame_column (one column of the frame).
// Before the lane there were no such commands: every test here failed with "unknown command". On the small house of
// tests/test_bearingwall.cpp (copied), not the examples.
#include <gtest/gtest.h>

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

struct Fix1 : testing::Test {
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

// Short of the wall quantity: proposals tried on a copy, each with the row before / after, the fails it fixes and the end
// columns' joints; nothing changes, and only walls and columns are proposed (never a bigger section).
TEST_F(Fix1, AShortStoreyGetsBearingWallProposalsWithTheirEffectAndNothingChanges) {
  house(80, 30);
  ASSERT_EQ(row("1", "Y").at("status"), "fail");
  const long long revision = m.history().revision();
  const auto objects = m.document().objects().size();
  const json p = ok("propose_structure_fixes");
  EXPECT_EQ(m.history().revision(), revision);
  EXPECT_EQ(m.document().objects().size(), objects);
  EXPECT_GT(p.at("fails_before").get<int>(), 0);
  std::string ng;
  for (const auto& n : p.at("ngs"))
    if (n.at("rule") == "LAT-01" && n.at("floor") == "1" && n.at("direction") == "Y") ng = n.at("id");
  ASSERT_FALSE(ng.empty()) << p.at("ngs").dump();
  int forIt = 0;
  for (const auto& q : p.at("proposals")) {
    // a set (組) is walls one after another; every command is a wall or a column, none changes a section
    const json commands = q.contains("commands") ? q.at("commands") : json::array({q.at("command")});
    for (const auto& c : commands) {
      const std::string command = c.at("command");
      EXPECT_TRUE(command == "add_bearing_wall" || command == "add_frame_column") << command;
      EXPECT_FALSE(c.at("args").contains("section"));
    }
    if (q.at("kind") == "set") continue;
    bool mine = false;
    for (const auto& n : q.at("ngs")) mine = mine || n == ng;
    if (!mine) continue;
    ++forIt;
    const json& e = q.at("effect");
    EXPECT_GT(e.at("row").at("existing_after_m").get<double>(), e.at("row").at("existing_before_m").get<double>()) << q.dump();
    EXPECT_LE(e.at("ng_after").get<int>(), e.at("ng_before").get<int>());
    EXPECT_TRUE(e.contains("counted")) << q.dump();  // lane fix2: counted from the rows; the joints come at apply
    EXPECT_EQ(q.at("spec").at("kind"), "brace_45x90");  // the kind the project's walls use
    EXPECT_FALSE(q.value("title", std::string()).empty());
  }
  EXPECT_GE(forIt, 1);
  EXPECT_LE(forIt, 3);
  EXPECT_EQ(api.effectOf(json{{"command", "propose_structure_fixes"}, {"args", json::object()}}.dump()),
            api::CommandApi::Effect::Read);
}

// Applying chosen proposals: one undo step, fewer fails (the short row passes with two walls: 1階 Y 3.64 m, the wind's
// 6.00 m needed, 1.82 m a wall); undo takes all of it back.
TEST_F(Fix1, ChosenProposalsGoInAsOneUndoStepAndLowerTheFails) {
  house(45, 15);
  modelWind();
  ASSERT_EQ(row("1", "Y").at("status"), "fail") << row("1", "Y").dump();
  const json p = ok("propose_structure_fixes", {{"max_per_ng", 2}, {"max_trials", 4}});
  const int before = p.at("fails_before");
  std::string ng;
  for (const auto& n : p.at("ngs"))
    if (n.at("rule") == "LAT-01" && n.at("floor") == "1" && n.at("direction") == "Y") ng = n.at("id");
  json ids = json::array();
  for (const auto& q : p.at("proposals"))
    if (q.at("kind") != "set")
      for (const auto& n : q.at("ngs"))
        if (n == ng) ids.push_back(q.at("id"));
  ASSERT_EQ(ids.size(), 2u) << p.dump().substr(0, 3000);
  // preview: on a copy only
  const long long revision = m.history().revision();
  const json tried = ok("apply_structure_fixes", {{"ids", ids}, {"preview", true}});
  EXPECT_EQ(m.history().revision(), revision);
  EXPECT_EQ(row("1", "Y").at("status"), "fail");
  EXPECT_LT(tried.at("fails_after").get<int>(), before) << tried.dump();
  const json done = ok("apply_structure_fixes", {{"ids", ids}});
  EXPECT_EQ(m.history().revision(), revision + 1);
  EXPECT_EQ(done.at("fails_after"), tried.at("fails_after"));
  EXPECT_EQ(row("1", "Y").at("status"), "pass");
  ok("undo");
  EXPECT_EQ(ok("check_structure").at("verdict").at("fail").get<int>(), before);
  EXPECT_EQ(row("1", "Y").at("status"), "fail");
}

// Nothing is applied from proposals made before the model changed, nor unknown ids.
TEST_F(Fix1, ProposalsAreNotAppliedAfterTheModelChanged) {
  house(45, 15);
  const json p = ok("propose_structure_fixes", {{"max_per_ng", 1}, {"max_trials", 2}});
  ASSERT_FALSE(p.at("proposals").empty());
  const json unknown = run("apply_structure_fixes", {{"ids", {"f999"}}});
  EXPECT_FALSE(unknown.value("ok", true));
  ok("create_text", {{"text", "メモ"}, {"position", {0, -2000, 0}}});
  const long long revision = m.history().revision();
  const json refused = run("apply_structure_fixes", {{"ids", {p.at("proposals")[0].at("id")}}});
  EXPECT_FALSE(refused.value("ok", true));
  EXPECT_NE(refused.value("error", std::string()).find("もう一度"), std::string::npos) << refused.dump();
  EXPECT_EQ(m.history().revision(), revision);
}

// One column of the frame at a grid crossing: previewed, applied as one step; refused (nothing changed) where a column
// stands, and where it would stand on nothing (a first-storey column inside the plan with no 土台・基礎 under it).
TEST_F(Fix1, AColumnOfTheFrameIsPreviewedThenPutIn) {
  house();
  const double fl2 = level("2FL"), eave = level("桁天端");
  const json under = ok("add_frame_column", {{"at", "X4/Y3"}, {"storey", 1}, {"on_modified", "preserve"}});
  EXPECT_EQ(under.value("status", std::string()), "refused");
  EXPECT_NE(under.at("refused").dump().find("SUPPORT"), std::string::npos) << under.dump().substr(0, 1500);
  ASSERT_EQ(columnsAt(3 * M, 2 * M, fl2 + 300, eave - 300), 0);
  const json preview = ok("add_frame_column", {{"at", "X4/Y3"}, {"storey", 2}, {"on_modified", "preserve"}});
  ASSERT_EQ(preview.value("status", std::string()), "ok") << preview.dump().substr(0, 1500);
  EXPECT_EQ(columnsAt(3 * M, 2 * M, fl2 + 300, eave - 300), 0);
  const long long revision = m.history().revision();
  ok("add_frame_column", {{"at", "X4/Y3"}, {"storey", 2}, {"on_modified", "preserve"}, {"preview", false},
                          {"expected_revision", preview.at("revision")}});
  EXPECT_EQ(m.history().revision(), revision + 1);
  EXPECT_EQ(columnsAt(3 * M, 2 * M, fl2 + 300, eave - 300), 1);
  const json again = ok("add_frame_column", {{"at", "X4/Y3"}, {"storey", 2}});
  EXPECT_EQ(again.value("status", std::string()), "refused");
  const json corner = ok("add_frame_column", {{"at", "X1/Y1"}, {"storey", 1}});
  EXPECT_EQ(corner.value("status", std::string()), "refused");
}

// A row no one wall meets (1階 Y: 3.64 m of the wind's 6.00 m): a set of the walls tried, checked together on a copy,
// whose NG count is the copy's; applied alone it puts the row right.
TEST_F(Fix1, ARowNoOneWallMeetsGetsASetTriedTogether) {
  house(45, 15);
  modelWind();
  const json p = ok("propose_structure_fixes", {{"max_per_ng", 1}, {"max_trials", 4}});
  std::string ng;
  for (const auto& n : p.at("ngs"))
    if (n.at("rule") == "LAT-01" && n.at("floor") == "1" && n.at("direction") == "Y") ng = n.at("id");
  json set;
  for (const auto& q : p.at("proposals"))
    if (q.at("kind") == "set" && q.at("ngs")[0] == ng) set = q;
  ASSERT_FALSE(set.is_null()) << p.dump().substr(0, 3000);
  EXPECT_EQ(set.at("commands").size(), 2u);
  EXPECT_EQ(set.at("effect").at("row").at("status_after"), "pass") << set.dump();
  EXPECT_LT(set.at("effect").at("ng_after").get<int>(), set.at("effect").at("ng_before").get<int>());
  const long long revision = m.history().revision();
  ok("apply_structure_fixes", {{"ids", {set.at("id")}}});
  EXPECT_EQ(m.history().revision(), revision + 1);
  EXPECT_EQ(row("1", "Y").at("status"), "pass");
}
