// Lane fix3 (docs/lanes/fix3.md): the 金物 put at each column end, on the screen and on the sheets. The 柱頭柱脚金物算定表
// says, once some 金物 is entered, what is put against what is needed (付けた金物, 照合 NG); the 柱頭柱脚金物算定平面図
// writes 「付」 beside each column and marks an end lower than needed (NG, a thick triangle); the 直し案's N値 rows name
// their column (so the window selects it and shows it). Before the lane the table and the plan had none of it and the
// proposals named no column.

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include <gp.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct Fix3 : testing::Test {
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

namespace {
// A column whose head needs more than (い), set to (い) at its head (the others not entered).
json shortHead(Fix3& t, std::string& need) {
  const json n = t.ok("column_n_values");
  json column;
  for (const auto& c : n.at("columns"))
    if (c.value("status", std::string()) == "evaluated" && c.contains("head_key") && c.value("head", std::string()) != "(い)" &&
        c.value("head", std::string()).rfind("(", 0) == 0)
      column = c;
  if (column.is_null()) return column;
  need = column.at("head");
  t.ok("set_column_joints", {{"items", {{{"key", column.at("head_key")}, {"mark", "(い)"}}}}});
  return column;
}
}  // namespace

// The table: no 金物 entered, as it was; once entered, 付けた金物 and 照合 with NG at the lower end.
TEST_F(Fix3, TheTableSaysWhatIsPutAgainstWhatIsNeeded) {
  house();
  const draw::Table before = doc::scheduleTable(m.document(), 15);
  ASSERT_FALSE(before.rows.empty());
  EXPECT_EQ(std::find(before.headers.begin(), before.headers.end(), "照合"), before.headers.end());
  std::string need;
  const json column = shortHead(*this, need);
  ASSERT_FALSE(column.is_null());
  const draw::Table after = doc::scheduleTable(m.document(), 15);
  const auto at = std::find(after.headers.begin(), after.headers.end(), "照合");
  ASSERT_NE(at, after.headers.end());
  const std::size_t verdict = at - after.headers.begin();
  EXPECT_EQ(after.headers.size(), before.headers.size() + 2);
  EXPECT_EQ(after.headers.back(), before.headers.back());
  bool ng = false, missing = false;
  for (const auto& r : after.rows) {
    ASSERT_EQ(r.size(), after.headers.size());
    if (r[verdict].rfind("NG", 0) == 0) {
      ng = true;
      EXPECT_NE(r[verdict].find("柱頭"), std::string::npos) << r[verdict];
      EXPECT_EQ(r[verdict - 1].rfind("(い)／", 0), 0u) << r[verdict - 1];
    }
    missing = missing || r[verdict].rfind("未評価", 0) == 0;
  }
  EXPECT_TRUE(ng);
  EXPECT_TRUE(missing);  // the other ends: not entered
  bool noted = false;
  for (const auto& n : after.notes) noted = noted || n.find("付けた金物：") == 0;
  EXPECT_TRUE(noted);
}

// The plan: 「付」 beside the column, NG at the lower end with a thick triangle, and the note.
TEST_F(Fix3, ThePlanMarksTheEndLowerThanNeeded) {
  house();
  std::string need;
  const json column = shortHead(*this, need);
  ASSERT_FALSE(column.is_null());
  draw::ViewSpec spec = draw::planView(1000);
  spec.bracingFloor = column.at("floor_id").get<std::string>();
  spec.columnJoints = true;
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  int put = 0, ng = 0;
  for (const auto& mark : view->bracingMarks) {
    put += mark.text.find("［付") != std::string::npos;
    ng += mark.text.find(" NG") != std::string::npos;
  }
  // Lane plainframe1 (4): what is put is in the 柱頭柱脚金物算定表 (before: 「［付（い）］」 beside the column); the NG stays on the plan.
  EXPECT_EQ(put, 0);
  EXPECT_EQ(ng, 1);
  bool noted = false;
  for (const auto& n : view->calculationNotes) noted = noted || n.find("太い△と NG") != std::string::npos;
  EXPECT_TRUE(noted);
  // none entered: the plan as before
  ok("set_column_joints", {{"items", {{{"key", column.at("head_key")}, {"mark", ""}}}}});
  const auto plain = draw::makeView(m.document(), spec);
  ASSERT_TRUE(plain);
  for (const auto& mark : plain->bracingMarks) EXPECT_EQ(mark.text.find("［付"), std::string::npos) << mark.text;
}

// The proposals: the N値 NG and its proposal name the column (an object of the frame) and the end's key.
TEST_F(Fix3, TheNValueRowsNameTheirColumn) {
  house();
  std::string need;
  const json column = shortHead(*this, need);
  ASSERT_FALSE(column.is_null());
  const json p = ok("propose_structure_fixes");
  json ng, raise;
  for (const auto& n : p.at("ngs"))
    if (n.at("rule") == "N-VALUE") ng = n;
  for (const auto& q : p.at("proposals"))
    if (q.at("kind") == "joint") raise = q;
  ASSERT_FALSE(ng.is_null()) << p.at("ngs").dump();
  ASSERT_FALSE(raise.is_null());
  ASSERT_TRUE(ng.contains("column")) << ng.dump();
  EXPECT_EQ(ng.at("key"), column.at("head_key"));
  EXPECT_EQ(raise.at("column"), ng.at("column"));
  const Object* post = m.document().find(ng.at("column").get<std::string>());
  ASSERT_NE(post, nullptr);
  const std::string kind = post->attributes.at("kind");
  EXPECT_TRUE(kind == "column" || kind == "through_column") << kind;
  const std::string name = column.at("column");
  EXPECT_EQ(post->attributes.at("frame_key"), name.substr(0, name.find("（")));
}
