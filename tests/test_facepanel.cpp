// Lane facepanel (M-7, docs/lanes/facepanel.md): the 面材 of a bearing wall as frame parts. add_bearing_wall with a
// 面材 row of 告示1100号 別表第二 makes the sheets (wall_panel: material, thickness, nail and spacing), a stud under each
// vertical joint with nothing under it, 受け材 under a horizontal joint off the 横架材 (告示1100号 第一第二号), and the
// wall quantity's wall carrying the spec. A spec that does not meet the row is put in but not counted (未評価 with the
// reasons); check_frame PNL-01 / PNL-02 fail when a joint has nothing under it. On a small house, not the examples.
#include <gtest/gtest.h>

#include <Bnd_Box.hxx>
#include <cmath>

#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/BearingWall.h"
#include "sbr/ConstructionCheck.h"
#include "sbr/PanelWalls.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/WallLineCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct FacePanel : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  ObjectId interior, frame;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2000);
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
  static json wall(std::string id, std::string floor, std::string direction, json start, json end) {
    return {{"id", id}, {"floor", floor}, {"direction", direction}, {"spec", "brace_45x90"}, {"start", start},
            {"end", end}, {"height_mm", 2700}, {"verified", true}};
  }
  // A 6 x 4 bays two-storey frame (braces at the corners), its 布基礎, the outline walls drawn as 外壁 (the wall type's
  // 構造用合板 9 mm layer) on both storeys, an interior wall on X4 and the wall calculation.
  void house(double weight1 = 40, double weight2 = 20) {
    const auto br = [](int storey, int i, int j, int u, int v) {
      return json{{"storey", storey}, {"from", {i, j}}, {"to", {u, v}}};
    };
    json inputs = {{"x_bays", 6}, {"y_bays", 4},
                   {"braces", json::array({br(1, 0, 0, 1, 0), br(1, 5, 4, 6, 4), br(1, 0, 0, 0, 1), br(1, 6, 3, 6, 4),
                                           br(2, 0, 0, 1, 0), br(2, 5, 4, 6, 4), br(2, 0, 0, 0, 1), br(2, 6, 3, 6, 4)})}};
    const json made = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    frame = made.value("frame", std::string());
    ok("generate_foundation", {{"inputs", {{"frame", frame}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    const double fl1 = level("1FL"), fl2 = level("2FL");
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                       {"type", "exterior_siding"}, {"height", fl2 - fl1}, {"base", fl1}});
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                       {"type", "exterior_siding"}, {"height", 2600}, {"base", fl2}});
    interior = ok("create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"},
                                  {"height", fl2 - fl1}, {"base", fl1}}).at("ids")[0];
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
    if (!apply || preview.value("status", std::string()) != "ok") return preview;
    args["preview"] = false;
    args["expected_revision"] = preview.at("revision");
    return ok("add_bearing_wall", args);
  }
  std::vector<const Object*> parts(const std::string& wallId, const std::string& kind) {
    std::vector<const Object*> out;
    for (const auto& o : m.document().objects()) {
      const auto w = o.attributes.find("bearing_wall"), k = o.attributes.find("kind");
      if (w != o.attributes.end() && w->second == wallId && k != o.attributes.end() && k->second == kind) out.push_back(&o);
    }
    return out;
  }
  std::string a(const Object* o, const std::string& key) {
    const auto it = o->attributes.find(key);
    return it == o->attributes.end() ? "" : it->second;
  }
  json frameRows(const std::string& rule) {
    json out = json::array();
    const json c = ok("check_frame", {{"rules", {rule}}});
    for (const auto& r : c.at("results"))
      if (r.at("rule") == rule) out.push_back(r);
    return out;
  }
  std::map<std::string, int> fails() {
    std::map<std::string, int> out;
    const json c = ok("check_structure");
    for (const auto& r : c.at("checks"))
      if (r.at("status") == "fail") ++out[r.at("rule").get<std::string>()];
    return out;
  }
  json quantityWall(const std::string& id) {
    const json q = ok("check_wall_quantity");
    for (const auto& w : q.at("walls"))
      if (w.at("id") == id) return w;
    return json();
  }
  json row(const std::string& floor, const std::string& direction) {
    const json q = ok("check_wall_quantity");
    for (const auto& r : q.at("rows"))
      if (r.at("floor") == floor && r.at("direction") == direction) return r;
    return json();
  }
};
}  // namespace

// The notice's rows: what meets them and what does not (告示1100号 別表第二 (一)〜(五)).
TEST(PanelSpec, TheRowsOfTheNotice) {
  using construction::panelProblems;
  EXPECT_TRUE(panelProblems("4", {{"material", "structural_plywood"}, {"thickness_mm", 9}, {"nail", "N50"},
                                  {"edge_spacing_mm", 150}, {"field_spacing_mm", 150}}).empty());
  // (四) outdoors: 7.5 mm and 特類
  EXPECT_EQ(panelProblems("4", {{"material", "structural_plywood"}, {"thickness_mm", 7}, {"exterior", true}, {"grade", "特類"},
                                {"nail", "N50"}, {"edge_spacing_mm", 150}, {"field_spacing_mm", 150}}).size(), 1u);
  EXPECT_EQ(panelProblems("4", {{"material", "structural_plywood"}, {"thickness_mm", 9}, {"exterior", true}, {"grade", "1類"},
                                {"nail", "N50"}, {"edge_spacing_mm", 150}, {"field_spacing_mm", 150}}).size(), 1u);
  // (二) 3.7: CN50 and 75 mm on the edges, 9 mm
  EXPECT_TRUE(panelProblems("2", {{"material", "structural_plywood"}, {"thickness_mm", 9}, {"nail", "CN50"},
                                  {"edge_spacing_mm", 75}, {"field_spacing_mm", 150}}).empty());
  const auto two = panelProblems("2", {{"material", "structural_plywood"}, {"thickness_mm", 7.5}, {"nail", "N50"},
                                       {"edge_spacing_mm", 100}, {"field_spacing_mm", 150}});
  EXPECT_EQ(two.size(), 3u);  // thickness, nail, edge spacing
  // (一) a material the row does not take
  EXPECT_EQ(panelProblems("1", {{"material", "structural_plywood"}, {"thickness_mm", 9}, {"nail", "N50"}, {"edge_spacing_mm", 75}, {"field_spacing_mm", 150}}).size(), 1u);
  // a spec filled in from the wall type's layer meets its row
  const json filled = construction::completePanel("4", json::object(), json::array({{{"name", "構造用合板"}, {"thickness", 9.0}, {"role", "other"}}}), true);
  EXPECT_EQ(filled.at("material"), "structural_plywood");
  EXPECT_EQ(filled.at("thickness_mm"), 9.0);
  EXPECT_EQ(filled.at("grade"), "特類");
  EXPECT_TRUE(panelProblems("4", filled).empty());
}

// On the west wall of the first storey (X1, Y2〜Y4): the sheets on the outside with their spec from the wall type, a
// stud under the joint that has no column, the wall counted; PNL-01/02 pass and nothing new fails. Taking the joint's
// stud away fails PNL-01.
TEST_F(FacePanel, SheetsJointStudAndCount) {
  house();
  const auto before = fails();
  const double needBefore = row("1", "Y").at("existing_m").get<double>();
  const json r = add({{"from", "X1/Y2"}, {"to", "X1/Y4"}, {"storey", 1}, {"kind", "plywood_n50_150"}, {"verified", true},
                      {"panel", {{"sheet_width_mm", 1200}}}});
  ASSERT_EQ(r.value("preview", true), false) << r.dump().substr(0, 3000);
  EXPECT_EQ(r.at("pattern"), "panel");
  EXPECT_TRUE(r.at("panel_problems").empty()) << r.at("panel_problems").dump();
  EXPECT_EQ(r.at("panel").at("material"), "structural_plywood");
  EXPECT_EQ(r.at("panel").at("thickness_mm"), 9.0);  // the wall type's 構造用合板 9 mm
  EXPECT_EQ(r.at("panel").at("exterior"), true);
  const std::string id = r.at("id");
  const auto sheets = parts(id, "wall_panel");
  ASSERT_EQ(sheets.size(), 2u);
  for (const auto* s : sheets) {
    EXPECT_EQ(a(s, "panel_nail"), "N50");
    EXPECT_EQ(a(s, "panel_edge_spacing_mm"), "150");
    EXPECT_EQ(a(s, "panel_thickness_mm"), "9");
    EXPECT_EQ(a(s, "panel_material"), "structural_plywood");
    EXPECT_EQ(a(s, "panel_grade"), "特類");
    double x0, y0, z0, x1, y1, z1;
    m.document().worldBounds(*s).Get(x0, y0, z0, x1, y1, z1);
    EXPECT_LT(x1, 0.5) << "the sheet is on the outside face (x < 0)";
    EXPECT_NEAR(x1 - x0, 9, 0.5);
  }
  // the joint at Y2 + 1200 has a stud of 45 under it
  const auto studs = parts(id, "stud");
  ASSERT_EQ(studs.size(), 1u);
  EXPECT_EQ(a(studs[0], "panel_support"), "joint");
  double x0, y0, z0, x1, y1, z1;
  m.document().worldBounds(*studs[0]).Get(x0, y0, z0, x1, y1, z1);
  EXPECT_NEAR((y0 + y1) / 2, M + 1200, 1);
  EXPECT_NEAR(y1 - y0, 45, 0.5);
  // counted: 2.5 x 1.82 m more
  const json w = quantityWall(id);
  EXPECT_TRUE(w.at("reasons").empty()) << w.dump();
  EXPECT_NEAR(row("1", "Y").at("existing_m").get<double>() - needBefore, 2.5 * 2 * M / 1000, 0.01);
  for (const char* rule : {"PNL-01", "PNL-02"}) {
    const json rows = frameRows(rule);
    ASSERT_EQ(rows.size(), 1u) << rule;
    EXPECT_EQ(rows[0].at("status"), "pass") << rows[0].dump();
  }
  for (const auto& [rule, n] : fails()) EXPECT_LE(n, before.count(rule) ? before.at(rule) : 0) << rule;
  // the readback carries the spec and the parts
  const json listed = ok("bearing_walls");
  ASSERT_EQ(listed.at("count"), 1);
  const json& b = listed.at("walls")[0];
  EXPECT_EQ(b.at("panel").at("nail"), "N50");
  EXPECT_EQ(b.at("panel_sheets").size(), 2u);
  EXPECT_EQ(b.at("panel_studs").size(), 1u);
  EXPECT_EQ(b.at("panel_sheets")[0].at("nail"), "N50");
  // the joint's stud taken away: PNL-01 fails (check_structure too)
  ok("delete", {{"ids", {studs[0]->id}}});
  const json broken = frameRows("PNL-01");
  ASSERT_EQ(broken.size(), 1u);
  EXPECT_EQ(broken[0].at("status"), "fail") << broken[0].dump();
  EXPECT_EQ(fails()["PNL-01"], 1);
}

// A horizontal joint (sheets 1820 tall) gets 受け材 between the uprights; without them PNL-02 fails.
TEST_F(FacePanel, HorizontalJointBlocking) {
  house();
  const json r = add({{"from", "X2/Y5"}, {"to", "X3/Y5"}, {"storey", 1}, {"kind", "plywood_n50_150"}, {"verified", true},
                      {"panel", {{"sheet_height_mm", 1820}}}});
  ASSERT_EQ(r.value("preview", true), false) << r.dump().substr(0, 3000);
  const std::string id = r.at("id");
  EXPECT_EQ(parts(id, "wall_panel").size(), 2u);  // one column, two rows
  // lane structfig1: no height given: not less than the model's, between the tops of the 横架材 over and under it
  int read = 0;
  for (const auto& w : doc::wallHeightsOf(m.document()))
    if (w.id == id) {
      ++read;
      EXPECT_FALSE(w.isShort()) << w.given.value_or(-1) << " " << w.model;
    }
  EXPECT_EQ(read, 1);
  const auto blocks = parts(id, "panel_blocking");
  ASSERT_GE(blocks.size(), 2u);  // column - stud - column: two pieces
  const json rows = frameRows("PNL-02");
  ASSERT_EQ(rows.size(), 1u);
  EXPECT_EQ(rows[0].at("status"), "pass") << rows[0].dump();
  ok("delete", {{"ids", {blocks[0]->id}}});
  const json broken = frameRows("PNL-02");
  ASSERT_EQ(broken.size(), 1u);
  EXPECT_EQ(broken[0].at("status"), "fail") << broken[0].dump();
}

// A spec that does not meet the row is put in but not counted (未評価), with the reasons; the readback says so.
TEST_F(FacePanel, ASpecOffTheRowIsNotCounted) {
  house();
  const double before = row("1", "X").at("existing_m").get<double>();
  const json r = add({{"from", "X3/Y5"}, {"to", "X4/Y5"}, {"storey", 1}, {"kind", "plywood_cn50_75_9"}, {"verified", true},
                      {"panel", {{"nail", "N50"}, {"edge_spacing_mm", 100}}}});
  ASSERT_EQ(r.value("preview", true), false) << r.dump().substr(0, 3000);
  EXPECT_EQ(r.at("panel_problems").size(), 2u) << r.at("panel_problems").dump();
  const json w = quantityWall(r.at("id"));
  bool nail = false, spacing = false;
  for (const auto& why : w.at("reasons")) {
    nail |= why.get<std::string>().find("CN50") != std::string::npos;
    spacing |= why.get<std::string>().find("外周") != std::string::npos;
  }
  EXPECT_TRUE(nail && spacing) << w.dump();
  // a wall not counted leaves its storey and direction 未評価 (as an unverified wall does)
  EXPECT_EQ(row("1", "X").at("status"), "not_evaluated");
  const json listed = ok("bearing_walls");
  EXPECT_EQ(listed.at("walls")[0].at("wall_quantity").at("counted"), false);
  EXPECT_EQ(listed.at("walls")[0].at("panel_problems").size(), 2u);
  const json out = ok("remove_bearing_wall", {{"id", r.at("id")}});
  ok("remove_bearing_wall", {{"id", r.at("id")}, {"preview", false}, {"expected_revision", out.at("revision")}});
  EXPECT_TRUE(parts(r.at("id"), "wall_panel").empty());
  EXPECT_NEAR(row("1", "X").at("existing_m").get<double>(), before, 1e-6);
  // the same row with its own spec (CN50 @75/150) counts 3.7
  const json good = add({{"from", "X4/Y5"}, {"to", "X5/Y5"}, {"storey", 1}, {"kind", "plywood_cn50_75_9"}, {"verified", true}});
  ASSERT_EQ(good.value("preview", true), false) << good.dump().substr(0, 3000);
  EXPECT_EQ(good.at("panel").at("nail"), "CN50");
  EXPECT_EQ(good.at("panel").at("edge_spacing_mm"), 75);
  EXPECT_NEAR(row("1", "X").at("existing_m").get<double>() - before, 3.7 * M / 1000, 0.01);
}

// 筋かいと面材の併用: the sum, 7 at most (告示1100号 第二第十三号; the 2025 text, 5 before).
TEST_F(FacePanel, WithABraceTheSumUpToSeven) {
  house();
  const json r = add({{"from", "X2/Y5"}, {"to", "X3/Y5"}, {"storey", 1}, {"kind", "brace_45x90"}, {"kind2", "plywood_cn50_75_9"},
                      {"verified", true}});
  ASSERT_EQ(r.value("preview", true), false) << r.dump().substr(0, 3000);
  EXPECT_EQ(parts(r.at("id"), "wall_panel").size(), 1u);
  EXPECT_EQ(parts(r.at("id"), "brace").size(), 1u);
  EXPECT_NEAR(quantityWall(r.at("id")).at("ratio").get<double>(), 5.7, 1e-6);
  const json cross = add({{"from", "X5/Y5"}, {"to", "X6/Y5"}, {"storey", 2}, {"kind", "brace_cross_45x90"}, {"kind2", "pb_mdf_n50_75"},
                          {"verified", true}});
  ASSERT_EQ(cross.value("preview", true), false) << cross.dump().substr(0, 3000);
  EXPECT_NEAR(quantityWall(cross.at("id")).at("ratio").get<double>(), 7.0, 1e-6);  // 4 + 4.3 = 8.3 -> 7
  for (const auto& r : frameRows("PNL-01")) EXPECT_EQ(r.at("status"), "pass") << r.dump();
}

// Short of the wall quantity, 面材 walls put in where it is short make it pass; nothing else new fails.
TEST_F(FacePanel, PanelsMakeTheQuantity) {
  house(70, 30);
  ASSERT_EQ(row("1", "X").at("status"), "fail") << row("1", "X").dump();
  const auto before = fails();
  for (const auto& [from, to] : std::vector<std::pair<std::string, std::string>>{
           {"X2/Y1", "X3/Y1"}, {"X5/Y1", "X6/Y1"}, {"X1/Y5", "X2/Y5"}, {"X2/Y5", "X3/Y5"}, {"X3/Y5", "X4/Y5"}}) {
    if (row("1", "X").at("status") == "pass") break;
    const json r = add({{"from", from}, {"to", to}, {"storey", 1}, {"kind", "plywood_cn50_75_9"}, {"verified", true}});
    if (r.value("status", std::string()) == "refused") continue;  // (a window in the interval, ...)
    EXPECT_EQ(r.value("preview", true), false) << r.dump().substr(0, 2000);
  }
  EXPECT_EQ(row("1", "X").at("status"), "pass") << row("1", "X").dump();
  auto after = fails();
  after.erase("LAT-01");
  after.erase("LAT-02");
  auto was = before;
  was.erase("LAT-01");
  was.erase("LAT-02");
  EXPECT_EQ(after, was);
}

// On the interior wall over the first floor: the sheets stand on the floor (床勝ち): not counted, PNL-02 未評価.
TEST_F(FacePanel, OnTheFloorInsideIsNotEvaluated) {
  house();
  const json r = add({{"wall", interior}, {"from", "X4/Y3"}, {"to", "X4/Y4"}, {"kind", "plywood_n50_150"}, {"verified", true}});
  ASSERT_EQ(r.value("preview", true), false) << r.dump().substr(0, 3000);
  // lane wallrates2: the 床勝ち 面材 of 告示1100号 第一第六号: the frame makes its 受け材 (there is the interior sill under
  // the line), the wall is counted at 別表第四 (四) 2.5 and PNL-02 judges its foot on them.
  const json w = quantityWall(r.at("id"));
  EXPECT_TRUE(w.at("reasons").empty()) << w.dump();
  EXPECT_NEAR(w.value("ratio", 0.0), 2.5, 1e-9);
  const json rows = frameRows("PNL-02");
  ASSERT_EQ(rows.size(), 1u);
  EXPECT_EQ(rows[0].at("status"), "pass") << rows[0].dump();
}

// The properties panel's choices carry the 面材 rows with their materials and nails.
TEST_F(FacePanel, ChoicesCarryTheMaterialsAndNails) {
  house();
  const json c = construction::bearingWallChoices(m, {interior});
  int panels = 0;
  for (const auto& k : c.at("kinds"))
    if (k.contains("panel")) {
      ++panels;
      EXPECT_FALSE(k.at("panel").at("materials").empty());
      EXPECT_FALSE(k.at("panel").at("nails").empty());
    }
  EXPECT_EQ(panels, 14) << c.dump().substr(0, 2000);  // lane wallrates: 別表第二 (一)〜(十四)
}

// After the merge of lane frame238b (COM-01 reads only the table checks.json clash_allowances): a floor beam framing
// into the beam a 面材 is nailed to, from the sheet's side, passes through the sheet's thickness. The sheet is cut
// around it there (the row panel_notch): counted, not failed. A member lying along the sheet's face is still a clash.
namespace {
struct SheetNotch : testing::Test {
  Modeler m;
  void member(gp_Pnt a, gp_Pnt b, const std::string& role, double width, double depth, gp_Dir up) {
    Modeler::MemberSpec spec;
    spec.start = a;
    spec.end = b;
    spec.section.width = width;
    spec.section.depth = depth;
    spec.up = up;
    spec.role = role;
    spec.materialClass = "timber";
    ASSERT_TRUE(m.createMember(spec));
  }
  json check() {
    const auto r = construction::checkFrame(m.document(), json{{"rules", {"COM-01"}}}.dump());
    EXPECT_TRUE(r) << r.error();
    return r ? json::parse(*r) : json::object();
  }
  static int fails(const json& report) {
    int n = 0;
    for (const auto& r : report.at("results"))
      n += r.at("rule") == "COM-01" && r.at("status") == "fail" && r.value("reason_code", std::string()) == "solid_intersection";
    return n;
  }
  static int notches(const json& report) {
    for (const auto& r : report.at("results"))
      if (r.at("rule") == "COM-01" && r.at("targets").empty())
        return r.at("measured").at("allowances").value("panel_notch", 0);
    return -1;
  }
};
}  // namespace

TEST_F(SheetNotch, AFloorBeamThroughTheSheetIsANotch) {
  // a sheet 910 wide, 9 thick (across Y), on the face y = -60 .. -51 of a wall along X
  member({455, -55.5, 0}, {455, -55.5, 2700}, "wall_panel", 910, 9, gp_Dir(0, 1, 0));
  member({455, -800, 2600}, {455, 0, 2600}, "floor_beam", 105, 150, gp_Dir(0, 0, 1));
  const json report = check();
  EXPECT_EQ(fails(report), 0) << report.dump().substr(0, 1500);
  EXPECT_EQ(notches(report), 1);
}

TEST_F(SheetNotch, AMemberAlongTheSheetFaceIsStillAClash) {
  member({455, -55.5, 0}, {455, -55.5, 2700}, "wall_panel", 910, 9, gp_Dir(0, 1, 0));
  // a beam along the wall, sunk into the sheet's face
  member({0, -100, 2600}, {910, -100, 2600}, "floor_beam", 105, 150, gp_Dir(0, 0, 1));
  const json report = check();
  EXPECT_EQ(fails(report), 1) << report.dump().substr(0, 1500);
  EXPECT_EQ(notches(report), 0);
}

// Lane blankwalk1: walls 3,000 high (as drawn with no level over them) stood 10 mm higher than a sheet of 3,030 with its foot at the
// middle of the 胴差: a strip of 10 mm of a second sheet on the 桁, with no post at its sides (PNL-01: every wall was refused). The sheet
// that reaches the beam is the last one.
TEST_F(FacePanel, NoStripOfASheetIsLeftOnTheBeamOverIt) {
  const auto made = [&](double tall) {
    json panel = {{"storey", 2}, {"from", {1, 0}}, {"to", {2, 0}}, {"wall", "strip"}, {"thickness_mm", 9}, {"sheet_height_mm", tall}};
    json args = {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"panels", json::array({panel})}}}, {"preview", false},
                 {"expected_revision", m.history().revision()}};
    if (!frame.empty()) args["replace"] = frame;
    frame = ok("generate_frame", args).value("frame", frame);
    double high = 0;
    for (const auto* p : parts("strip", "wall_panel")) {
      const Bnd_Box b = m.document().worldBounds(*p);
      high = std::max(high, b.CornerMax().Z() - b.CornerMin().Z());
    }
    return high;
  };
  const double whole = made(4000);
  ASSERT_EQ(parts("strip", "wall_panel").size(), 1u);
  EXPECT_NEAR(made(std::round(whole) - 10), std::round(whole) - 10, 0.5);
  EXPECT_EQ(parts("strip", "wall_panel").size(), 1u);
  for (const char* rule : {"PNL-01", "PNL-02"})
    for (const auto& r : frameRows(rule)) EXPECT_EQ(r.at("status"), "pass") << r.dump();
  // Short of the beam it is two, with the 受け材 at their joint, as before.
  made(std::round(whole) - 400);
  EXPECT_EQ(parts("strip", "wall_panel").size(), 2u);
  EXPECT_FALSE(parts("strip", "panel_blocking").empty());
}
