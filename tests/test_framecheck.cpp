// Lane framecheck (docs/lanes/framecheck.md, docs/lanes/framerules.md §5.2・§5.3・§5.5.3): the checks of the brace's
// ends (BRC-01・BRC-02), the window sill's and lintel's ends (COM-02・TMB-02), the wall quantity compared with the
// frame (W-1・W-2・W-3) and check_structure's one-call "does it stand" (checks, verdict). Small frames made here, not
// the examples.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionCheck.h"
#include "sbr/ConstructionDiagnostics.h"
#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct FrameCheck : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  std::string frameId;
  bool edited = false;
  json frame(json inputs) {
    if (edited) {  // a frame with members taken out by hand would ask on_modified: start a new one instead
      ok("delete", {{"ids", json::array({frameId})}});
      frameId.clear();
      edited = false;
    }
    json args = {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}};
    if (!frameId.empty()) args["replace"] = frameId;
    const json r = ok("generate_frame", args);
    frameId = r.value("frame", frameId);
    return r;
  }
  std::string idOf(const std::string& key) const {
    for (const auto& o : m.document().objects())
      if (o.attributes.count("frame_key") && o.attributes.at("frame_key") == key) return o.id;
    return {};
  }
  // Since lane framegen the generator stands a column at every brace end and a jack beside every opening, so a
  // check's fail is made here by taking those members out again (as a person might).
  void remove(std::initializer_list<const char*> keys) {
    json ids = json::array();
    for (const char* key : keys) {
      const std::string id = idOf(key);
      EXPECT_FALSE(id.empty()) << key;
      if (!id.empty()) ids.push_back(id);
    }
    ok("delete", {{"ids", ids}});
    edited = true;
  }
  json rows(const std::string& rule) {
    const auto r = construction::checkFrame(m.document(), json{{"rules", {rule}}}.dump());
    EXPECT_TRUE(r) << r.error();
    return json::parse(*r)["results"];
  }
  // The row of `rule` whose targets start with the member of `key`.
  json rowOf(const json& results, const std::string& key) {
    const std::string id = idOf(key);
    for (const auto& r : results)
      if (!r["targets"].empty() && r["targets"][0] == id) return r;
    return json();
  }
  static json floor(const std::string& id) {
    return {{"id", id}, {"name", id + "階"}, {"area_m2", 9.94}, {"weight_kn", 30}, {"wind_x_m2", 5},
            {"wind_y_m2", 5}, {"walls_complete", true}, {"plan", {{"x", {0, 3640}}, {"y", {0, 2730}}}}};
  }
  static json wall(const std::string& id, json a, json b) {
    return {{"id", id}, {"floor", "1"}, {"direction", "X"}, {"spec", "brace_45x90"}, {"start", a},
            {"end", b}, {"height_mm", 2700}, {"verified", true}};
  }
  json quantity(json walls) {
    const json in{{"height_m", 3.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                  {"input_basis", "計算テストの仮想入力（実建物ではない）"}, {"floors", {floor("1")}}, {"walls", walls}};
    EXPECT_TRUE(m.setWallCalculation(in.dump()));
    const auto r = construction::checkWallQuantity(m.document());
    EXPECT_TRUE(r) << r.error();
    return json::parse(*r);
  }
  static json wallOf(const json& report, const std::string& id) {
    for (const auto& w : report["walls"])
      if (w["id"] == id) return w;
    return json();
  }
  static bool reasonHas(const json& w, const std::string& words) {
    for (const auto& r : w["reasons"])
      if (r.get<std::string>().find(words) != std::string::npos) return true;
    return false;
  }
};
const json kOuter = {{"storey", 1}, {"from", {0, 0}}, {"to", {1, 0}}};  // Y1 X1-X2: both ends on the outline
const json kInner = {{"storey", 1}, {"from", {1, 1}}, {"to", {2, 1}}};  // Y2 X2-X3: an interior line

// C-1: a brace on an interior line with no column at its ends fails BRC-01, by 令45条3項; the outline's brace
// passes. The generator stands both (framegen G-4); with both taken out it fails, with one, the 1460号 row.
TEST_F(FrameCheck, BraceEndsNeedColumns) {
  frame({{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"braces", json::array({kOuter, kInner})}});
  EXPECT_EQ(rowOf(rows("BRC-01"), "brace/1")["status"], "pass");
  remove({"column/1/1/1", "column/2/1/1"});
  json r = rows("BRC-01");
  const json outer = rowOf(r, "brace/0"), inner = rowOf(r, "brace/1");
  ASSERT_FALSE(outer.is_null()) << r.dump().substr(0, 900);
  EXPECT_EQ(outer["status"], "pass") << outer.dump();
  ASSERT_FALSE(inner.is_null());
  EXPECT_EQ(inner["status"], "fail") << inner.dump();
  EXPECT_EQ(inner["reason_code"], "brace_without_columns");
  EXPECT_NE(inner["message"].get<std::string>().find("令45条3項"), std::string::npos);
  EXPECT_NE(inner["message"].get<std::string>().find("直し方"), std::string::npos);
  EXPECT_EQ(inner["measured"]["ends"].size(), 2u);
  EXPECT_EQ(inner["required"]["law"].get<std::string>().find("第45条第3項") != std::string::npos, true);

  // One end's column back: the other end's row names 告示1460号.
  frame({{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"braces", json::array({kOuter, kInner})}});
  remove({"column/2/1/1"});
  r = rows("BRC-01");
  const json half = rowOf(r, "brace/1");
  EXPECT_EQ(half["status"], "fail") << half.dump();
  EXPECT_EQ(half["reason_code"], "brace_end_without_column");
  EXPECT_NE(half["message"].get<std::string>().find("1460号"), std::string::npos);

  // Both given: it passes, and its ends lie on the columns (BRC-02).
  frame({{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"braces", json::array({kOuter, kInner})},
         {"columns", json::array({{1, 1}, {2, 1}})}});
  EXPECT_EQ(rowOf(rows("BRC-01"), "brace/1")["status"], "pass");
  const json heights = rowOf(rows("BRC-02"), "brace/1");
  EXPECT_EQ(heights["status"], "pass") << heights.dump();
}

// C-3: a brace whose upper end is higher than the column's top (into the beam over it) fails BRC-02.
TEST_F(FrameCheck, BraceEndPastTheColumnsTopFails) {
  frame({{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"braces", json::array({kOuter})}});
  // Shorten the column at X2Y1 (the brace's upper end is at one of its two ends) by 200 mm.
  const json first = rowOf(rows("BRC-02"), "brace/0");
  ASSERT_EQ(first["status"], "pass") << first.dump();
  // The brace's upper end: which of its two ends is up.
  json upper;
  for (const auto& e : first["measured"]["ends"])
    if (e["end"] == "upper") upper = e;
  ASSERT_FALSE(upper.is_null());
  const std::string column = std::abs(upper["at"][0].get<double>()) < 1 ? idOf("column/0/0/1") : idOf("column/1/0/1");
  ASSERT_FALSE(column.empty());
  const json info = ok("member_info", {{"id", column}});
  double length = 0;
  for (const auto& f : info["fields"])
    if (f["key"] == "length") length = f["value"];
  ASSERT_GT(length, 1000);
  ok("change_member", {{"id", column}, {"length", length - 200}});
  const json shorter = rowOf(rows("BRC-02"), "brace/0");
  // An edited column is still a column at the end: its top is now 200 under the brace's upper end.
  EXPECT_EQ(shorter["status"], "fail") << shorter.dump();
  EXPECT_EQ(shorter["reason_code"], "brace_end_past_column");
}

// W-1・W-2・W-3: the wall quantity counts a brace wall only as the frame has it.
TEST_F(FrameCheck, WallQuantityFollowsTheFrame) {
  // No frame: the person's word stands (as before).
  json report = quantity(json::array({wall("A", {0, 0}, {910, 0})}));
  EXPECT_EQ(wallOf(report, "A")["status"], "evaluated") << wallOf(report, "A").dump();

  frame({{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"braces", json::array({kOuter, kInner})}});
  remove({"column/1/1/1", "column/2/1/1"});  // the interior brace's end columns (framegen G-4) taken out
  report = quantity(json::array({wall("A", {0, 0}, {910, 0}), wall("B", {910, 910}, {1820, 910}), wall("C", {2730, 0}, {3640, 0})}));
  const json a = wallOf(report, "A"), b = wallOf(report, "B"), c = wallOf(report, "C");
  EXPECT_EQ(a["status"], "evaluated") << a.dump();
  EXPECT_EQ(a["frame_braces"].size(), 1u);
  // W-1: the interior brace has no columns at its ends.
  EXPECT_EQ(b["status"], "not_evaluated") << b.dump();
  EXPECT_TRUE(reasonHas(b, "筋かいの端に柱がありません")) << b.dump();
  EXPECT_TRUE(b["effective_m"].is_null());
  // W-2: no brace in the frame there.
  EXPECT_EQ(c["status"], "not_evaluated") << c.dump();
  EXPECT_TRUE(reasonHas(c, "筋かいがありません")) << c.dump();
  // W-3: the storey's X row is not a pass.
  for (const auto& row : report["rows"])
    if (row["direction"] == "X") EXPECT_EQ(row["status"], "not_evaluated") << row.dump();

  // With the columns and only the walls the frame has: counted.
  frame({{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"braces", json::array({kOuter, kInner})},
         {"columns", json::array({{1, 1}, {2, 1}})}});
  report = quantity(json::array({wall("A", {0, 0}, {910, 0}), wall("B", {910, 910}, {1820, 910})}));
  EXPECT_EQ(wallOf(report, "B")["status"], "evaluated") << wallOf(report, "B").dump();
  for (const auto& row : report["rows"])
    if (row["direction"] == "X") EXPECT_NE(row["status"], "not_evaluated") << row.dump();
  // A wall of two bays filled by two braces.
  frame({{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1},
         {"braces", json::array({kOuter, {{"storey", 1}, {"from", {2, 0}}, {"to", {1, 0}}}})}});
  report = quantity(json::array({wall("D", {0, 0}, {1820, 0})}));
  EXPECT_EQ(wallOf(report, "D")["status"], "evaluated") << wallOf(report, "D").dump();
  EXPECT_EQ(wallOf(report, "D")["frame_braces"].size(), 2u);
}

// C-2: a window sill's ends are checked as a lintel's (COM-02); a stud beside the opening carries both.
TEST_F(FrameCheck, LintelAndWindowSillNeedSomethingUnderTheirEnds) {
  const std::string host = ok("create_wall", {{"points", {{0, 0}, {3640, 0}}}, {"type", "exterior_siding"}, {"base", 600}, {"height", 2900}})["ids"][0];
  ok("place_openings", {{"host", host}, {"face_normal", {0, -1, 0}}, {"at", {1365, 0, 1450}}, {"sill", 900}, {"width", 780},
                        {"height", 1100}, {"fitting", {{"type", "sliding_double"}}}});
  frame({{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"opening_hosts", {host}}});
  const std::string lintel = idOf("opening/0/head"), sill = idOf("opening/0/sill");
  ASSERT_FALSE(lintel.empty());
  ASSERT_FALSE(sill.empty());
  const auto statusOf = [&](const std::string& id) {
    std::string out;
    for (const auto& r : rows("COM-02"))
      if (!r["targets"].empty() && r["targets"][0] == id) out += r["status"].get<std::string>() + ",";
    return out;
  };
  // The generator runs them to the centres of the columns beside the opening (framegen G-1): both ends bear.
  EXPECT_EQ(statusOf(lintel), "pass,pass,");
  EXPECT_EQ(statusOf(sill), "pass,pass,");
  // Those columns taken out: floating, both ends of both fail.
  remove({"column/1/0/1", "column/2/0/1"});
  EXPECT_EQ(statusOf(lintel), "fail,fail,");
  EXPECT_EQ(statusOf(sill), "fail,fail,");
  // Studs beside the opening (まぐさ受け・窓台受け), touching the ends.
  const Object* l = m.document().find(lintel);
  ASSERT_TRUE(l);
  const auto box = m.document().worldBounds(*l);
  double x0, y0, z0, x1, y1, z1;
  box.Get(x0, y0, z0, x1, y1, z1);
  for (const double x : {x0 - 15, x1 + 15})
    ok("create_member", {{"section", {{"kind", "rectangle"}, {"width", 30}, {"depth", 105}}},
                         {"start", {x, (y0 + y1) / 2, 0}},
                         {"end", {x, (y0 + y1) / 2, 4000}},
                         {"role", "stud"},
                         {"material_class", "timber"}});
  EXPECT_EQ(statusOf(lintel), "pass,pass,");
  EXPECT_EQ(statusOf(sill), "pass,pass,");
}

// M-4: check_structure returns the rows in one shape, the fails first with where and how to fix, and a verdict.
TEST_F(FrameCheck, StructureCheckPutsTheFailsFirst) {
  frame({{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"braces", json::array({kOuter, kInner})}});
  remove({"column/1/1/1", "column/2/1/1"});  // the interior brace's end columns (framegen G-4) taken out
  auto made = construction::structuralDiagnostics(m.document());
  ASSERT_TRUE(made) << made.error();
  json r = json::parse(*made);
  ASSERT_TRUE(r["checks"].is_array());
  ASSERT_FALSE(r["checks"].empty());
  EXPECT_EQ(r["checks"][0]["status"], "fail") << r["checks"][0].dump();
  EXPECT_EQ(r["checks"][0]["rule"], "BRC-01") << r["checks"][0].dump();
  EXPECT_FALSE(r["checks"][0]["fix"].get<std::string>().empty());
  EXPECT_EQ(r["checks"][0]["at"].size(), 2u);
  // fails, then not evaluated, then passes; every row of one shape.
  int stage = 0;
  for (const auto& row : r["checks"]) {
    const std::string s = row["status"];
    const int now = s == "fail" ? 0 : s == "not_evaluated" ? 1 : 2;
    EXPECT_GE(now, stage) << row.dump();
    stage = now;
    for (const char* key : {"item", "rule", "status", "message", "targets", "at", "count"}) EXPECT_TRUE(row.contains(key)) << key;
  }
  EXPECT_EQ(r["verdict"]["status"], "fail");
  EXPECT_GE(r["verdict"]["fail_items"]["筋かいの端の柱と横架材"].get<int>(), 1);
  // The N value is never a pass.
  for (const auto& row : r["checks"])
    if (row["rule"] == "N-VALUE") EXPECT_EQ(row["status"], "not_evaluated");

  // With the columns: no BRC-01 fail; include_pass lists each pass.
  frame({{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"braces", json::array({kOuter, kInner})},
         {"columns", json::array({{1, 1}, {2, 1}})}});
  made = construction::structuralDiagnostics(m.document(), R"({"include_pass": true})");
  ASSERT_TRUE(made) << made.error();
  r = json::parse(*made);
  int braceFails = 0, bracePasses = 0;
  for (const auto& row : r["checks"]) {
    braceFails += row["rule"] == "BRC-01" && row["status"] == "fail";
    bracePasses += row["rule"] == "BRC-01" && row["status"] == "pass";
  }
  EXPECT_EQ(braceFails, 0);
  EXPECT_EQ(bracePasses, 2);
  // Through the command too.
  const json viaApi = ok("check_structure", {{"frame_rules", {"BRC-01"}}});
  EXPECT_TRUE(viaApi.contains("verdict"));
}
}  // namespace
