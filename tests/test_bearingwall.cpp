// Lane bearingwall (M-5, docs/lanes/bearingwall.md): add_bearing_wall puts one bearing wall in - the braces, the end
// columns, a 土台 under a first storey's wall inside the plan, the end columns' joints by the N value and the wall
// calculation's wall - as one undo step, and refuses what does not stand as one (G-1〜G-7) with the reason and the fix.
// After it, check_wall_quantity, check_structure and check_frame show no new fail. On a small house, not the examples.
#include <gtest/gtest.h>

#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include <gp.hxx>

#include "sbr/doc/IfcExport.h"
#include "sbr/BearingWall.h"
#include "sbr/ConstructionCheck.h"
#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct BearingWall : testing::Test {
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

// On the interior wall (X4) of the first storey: the brace, the columns at both ends (none stood there), a sill under
// it, the wall calculation's wall and the end columns' joints, as one undo step; no new fail.
TEST_F(BearingWall, PutsTheBraceColumnsSillAndWallInAsOneStep) {
  house();
  const double sill = level("土台天端"), fl2 = level("2FL");
  EXPECT_EQ(columnsAt(3 * M, M, sill + 10, fl2 - 300), 0);
  const auto before = fails();
  const json y1 = row("1", "Y");
  const auto steps = m.history().undoCount();
  const json preview = add({{"wall", interior}, {"from", "X4/Y2"}, {"to", "X4/Y3"}, {"kind", "brace_45x90"}, {"verified", true}}, false);
  ASSERT_EQ(preview.at("status"), "ok") << preview.dump().substr(0, 1500);
  if (std::getenv("SBR_BW_DEBUG")) std::ofstream(std::getenv("SBR_BW_DEBUG"), std::ios::app) << preview.at("effect").at("timing").dump() << "\n";
  EXPECT_EQ(m.history().undoCount(), steps);  // the preview changes nothing
  EXPECT_EQ(preview.at("storey"), 1);
  EXPECT_EQ(preview.at("braces").size(), 1u);
  EXPECT_EQ(preview.at("columns_added").size(), 2u);
  EXPECT_EQ(preview.at("effect").at("hardware").size(), 2u);
  EXPECT_EQ(preview.at("effect").at("foundations_remade").size(), 1u);  // the 布基礎 made again with the new 土台
  const json done = add({{"wall", interior}, {"from", "X4/Y2"}, {"to", "X4/Y3"}, {"kind", "brace_45x90"}, {"verified", true}});
  EXPECT_EQ(done.at("preview"), false);
  EXPECT_EQ(m.history().undoCount(), steps + 1);  // one undo step
  EXPECT_EQ(done.at("id"), "bw1");
  // Lane exchange1: the wall says so in IFC (its kind and where), the other walls say nothing.
  {
    sbr::doc::IfcSummary summary;
    const auto ifc = sbr::doc::ifcText(m, "bearing.ifc", &summary);
    ASSERT_TRUE(ifc) << ifc.error();
    EXPECT_EQ(summary.bearingWalls, 1);
    EXPECT_NE(ifc->find("'SketchBRep_BearingWall'"), std::string::npos);
    EXPECT_NE(ifc->find("IFCPROPERTYSINGLEVALUE('Between',$,IFCLABEL('X4/Y2 - X4/Y3')"), std::string::npos);
  }
  // the brace (45 x 90) and the columns at its ends, in the first storey
  const auto made = braces("bw1");
  ASSERT_EQ(made.size(), 1u);
  EXPECT_EQ(columnsAt(3 * M, M, sill + 10, fl2 - 300), 1);
  EXPECT_EQ(columnsAt(3 * M, 2 * M, sill + 10, fl2 - 300), 1);
  // a sill under it (the brace's foot on a 横架材)
  const json listed = ok("bearing_walls");
  ASSERT_EQ(listed.at("count"), 1);
  const json w = listed.at("walls")[0];
  EXPECT_EQ(w.at("kind"), "brace_45x90");
  EXPECT_EQ(w.at("pattern"), "single");
  ASSERT_EQ(w.at("frame_braces").size(), 1u);
  EXPECT_FALSE(w.at("frame_braces")[0].at("low_horizontals").empty());
  EXPECT_FALSE(w.at("frame_braces")[0].at("high_horizontals").empty());
  EXPECT_FALSE(w.at("frame_braces")[0].at("low_columns").empty());
  EXPECT_FALSE(w.at("frame_braces")[0].at("high_columns").empty());
  EXPECT_EQ(w.at("wall_quantity").at("counted"), true) << w.dump();
  EXPECT_EQ(w.at("hardware").size(), 2u);
  EXPECT_GT(w.at("height_mm").get<double>(), 2000);
  // the wall quantity counts it: 1F Y grows by 2.0 x 0.91 m
  const json y2 = row("1", "Y");
  EXPECT_NEAR(y2.at("existing_m").get<double>() - y1.at("existing_m").get<double>(), 2.0 * 0.91, 1e-6);
  // no new fail in check_structure (check_frame's rows, the wall quantity, the supports)
  for (const auto& [rule, n] : fails()) EXPECT_LE(n, before.count(rule) ? before.at(rule) : 0) << rule;
  // check_frame BRC-01 / BRC-02 of the new brace pass
  const json frameCheck = ok("check_frame", {{"rules", {"BRC-01", "BRC-02"}}});
  for (const auto& r : frameCheck.at("results"))
    for (const auto& t : r.value("targets", json::array()))
      if (t == made.front()->id) EXPECT_EQ(r.at("status"), "pass") << r.dump();
  // undo takes all of it away
  ok("undo");
  EXPECT_EQ(ok("bearing_walls").at("count"), 0);
  EXPECT_TRUE(braces("bw1").empty());
  EXPECT_EQ(columnsAt(3 * M, M, sill + 10, fl2 - 300), 0);
}

// たすき掛け: two braces of the kind's section; 30 x 90 makes 30 x 90.
TEST_F(BearingWall, TheKindChoosesTheBracesSectionAndPattern) {
  house();
  const json cross = add({{"wall", interior}, {"from", "X4/Y1"}, {"to", "X4/Y2"}, {"kind", "brace_cross_45x90"}, {"verified", true}});
  EXPECT_EQ(cross.at("braces").size(), 2u);
  EXPECT_EQ(braces(cross.at("id")).size(), 2u);
  const json thin = add({{"wall", interior}, {"from", "X4/Y4"}, {"to", "X4/Y5"}, {"kind", "brace_30x90"}, {"verified", true}});
  ASSERT_EQ(thin.value("status", std::string()), "ok") << thin.dump().substr(0, 1500);
  const auto made = braces(thin.at("id"));
  ASSERT_EQ(made.size(), 1u);
  const auto info = ok("member_info", {{"id", made.front()->id}});
  EXPECT_NE(info.dump().find("30x90"), std::string::npos) << info.dump().substr(0, 800);
}

// G-1〜G-3・G-5: an opening in the interval is refused, nothing changed, with the reason and the fix.
TEST_F(BearingWall, AnOpeningInTheIntervalIsRefused) {
  house();
  const auto steps = m.history().undoCount();
  const json r = add({{"wall", south}, {"from", "X4/Y1"}, {"to", "X5/Y1"}, {"kind", "brace_45x90"}, {"verified", true}}, false);
  EXPECT_EQ(r.at("status"), "refused");
  EXPECT_TRUE(has(r.at("refused"), "G-1")) << r.dump();
  EXPECT_FALSE(r.at("refused")[0].at("fix").get<std::string>().empty());
  // applied without a preview: refused too, nothing changed
  const json applied = run("add_bearing_wall", {{"wall", south}, {"from", "X4/Y1"}, {"to", "X5/Y1"}, {"kind", "brace_45x90"},
                                                {"preview", false}, {"expected_revision", m.history().revision()}});
  EXPECT_FALSE(applied.value("ok", true));
  EXPECT_NE(applied.dump().find("直し方"), std::string::npos);
  EXPECT_EQ(m.history().undoCount(), steps);
  // the bay beside it has no opening
  EXPECT_EQ(add({{"wall", south}, {"from", "X2/Y1"}, {"to", "X3/Y1"}, {"kind", "brace_45x90"}, {"verified", true}}).at("preview"), false);
}

// A brace or a wall-quantity wall already there; not one line; not on the wall; a kind not in the table.
TEST_F(BearingWall, WhatIsNotOneBearingWallIsRefused) {
  house();
  const auto refusedBy = [&](json args, const std::string& rule) {
    const json r = add(args, false);
    EXPECT_EQ(r.value("status", std::string()), "refused") << args.dump();
    EXPECT_TRUE(has(r.value("refused", json::array()), rule)) << rule << " " << r.dump().substr(0, 800);
  };
  refusedBy({{"from", "X1/Y1"}, {"to", "X2/Y1"}, {"storey", 1}, {"kind", "brace_45x90"}}, "EXISTS");  // the frame's brace
  refusedBy({{"from", "X1/Y1"}, {"to", "X2/Y2"}, {"kind", "brace_45x90"}}, "G-0");
  refusedBy({{"wall", interior}, {"from", "X2/Y2"}, {"to", "X2/Y3"}, {"kind", "brace_45x90"}}, "INPUT");
  refusedBy({{"wall", interior}, {"from", "X4/Y2"}, {"to", "X4/Y3"}, {"kind", "no_such_row"}}, "KIND");
  // a wall of the wall calculation on the interval, but no brace in the frame (the person's row): not counted twice
  json in = json::parse(m.document().settings().wallCalculation);
  in["walls"].push_back(wall("z", "1", "Y", {3 * M, 0}, {3 * M, M}));
  ok("set_wall_calculation", {{"inputs", in}});
  refusedBy({{"wall", interior}, {"from", "X4/Y1"}, {"to", "X4/Y2"}, {"kind", "brace_45x90"}}, "EXISTS");
}

// Without a frame, or without the wall calculation's floors: refused with how to put it right.
TEST_F(BearingWall, NeedsTheFrameAndTheWallCalculation) {
  json r = add({{"from", "X1/Y1"}, {"to", "X2/Y1"}, {"kind", "brace_45x90"}}, false);
  EXPECT_TRUE(has(r.at("refused"), "FRAME"));
  EXPECT_NE(r.dump().find("generate_frame"), std::string::npos);
  ok("generate_frame", {{"inputs", {{"x_bays", 4}, {"y_bays", 2}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  r = add({{"from", "X2/Y1"}, {"to", "X3/Y1"}, {"storey", 1}, {"kind", "brace_45x90"}}, false);
  EXPECT_TRUE(has(r.at("refused"), "WALLS")) << r.dump();
  EXPECT_NE(r.dump().find("set_wall_calculation"), std::string::npos);
}

// A 面材 kind: no member yet (M-7), the columns asked for at the ends, the sill under it, the wall registered; the two
// columns as the interval; remove_bearing_wall takes all of it out again.
TEST_F(BearingWall, APanelWallAndItsRemoval) {
  house();
  const double sill = level("土台天端"), fl2 = level("2FL");
  const json r = add({{"wall", interior}, {"from", "X4/Y3"}, {"to", "X4/Y4"}, {"kind", "plywood_n50_150"}, {"verified", true}});
  ASSERT_EQ(r.at("preview"), false) << r.dump().substr(0, 1500);
  EXPECT_EQ(r.at("pattern"), "panel");
  // lane facepanel (M-7): no brace; the 面材 is made as frame parts (the sheets, the studs in its field)
  bool brace = false, sheet = false;
  for (const auto* o : braces(r.at("id"))) {
    brace |= o->attributes.at("kind") == "brace";
    sheet |= o->attributes.at("kind") == "wall_panel";
  }
  EXPECT_FALSE(brace);
  EXPECT_TRUE(sheet);
  EXPECT_EQ(columnsAt(3 * M, 2 * M, sill + 10, fl2 - 300), 1);
  EXPECT_EQ(columnsAt(3 * M, 3 * M, sill + 10, fl2 - 300), 1);
  const json listed = ok("bearing_walls");
  ASSERT_EQ(listed.at("count"), 1);
  // lane facepanel (M-7): inside over the first floor the sheets stand on the floor (床勝ち: another 構造方法 of 告示1100号
  // 第一, not judged): not counted, with the reason (docs/lanes/facepanel.md §9 問い 2). Before M-7 it was counted.
  // lane wallrates2: the 床勝ち 面材 on the frame's 受け材 (告示1100号 第一第六号・別表第四) is counted again.
  EXPECT_EQ(listed.at("walls")[0].at("wall_quantity").at("counted"), true) << listed.dump().substr(0, 1500);
  // two columns name the interval
  std::vector<std::string> ends;
  for (const auto& o : m.document().objects()) {
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end() || k->second != "column") continue;
    double a, b, c, d, e, f;
    m.document().worldBounds(o).Get(a, b, c, d, e, f);
    const double x = (a + d) / 2, y = (b + e) / 2;
    if (std::abs(x - 3 * M) < 1 && (std::abs(y - 2 * M) < 1 || std::abs(y - 3 * M) < 1) && c < fl2 - 300) ends.push_back(o.id);
  }
  ASSERT_EQ(ends.size(), 2u);
  const json choices = construction::bearingWallChoices(m, {ends[0], ends[1]});
  ASSERT_EQ(choices.at("intervals").size(), 1u) << choices.dump();
  EXPECT_EQ(choices.at("intervals")[0].at("storey"), 1);
  // remove
  const json preview = ok("remove_bearing_wall", {{"id", r.at("id")}});
  ok("remove_bearing_wall", {{"id", r.at("id")}, {"preview", false}, {"expected_revision", preview.at("revision")}});
  EXPECT_EQ(ok("bearing_walls").at("count"), 0);
  EXPECT_EQ(columnsAt(3 * M, 2 * M, sill + 10, fl2 - 300), 0);
}

// Short of the wall quantity, then bearing walls put in where it is short: the storey and direction passes; nothing
// new fails anywhere.
TEST_F(BearingWall, PutInWhereShortTheWallQuantityIsMet) {
  house(80, 30);
  const auto before = fails();
  ASSERT_EQ(row("1", "Y").at("status"), "fail") << row("1", "Y").dump();
  for (const auto& [from, to] : {std::pair{"X4/Y1", "X4/Y2"}, {"X4/Y2", "X4/Y3"}, {"X4/Y3", "X4/Y4"}, {"X4/Y4", "X4/Y5"}}) {
    const json r = add({{"wall", interior}, {"from", from}, {"to", to}, {"kind", "brace_cross_45x90"}, {"verified", true}});
    ASSERT_EQ(r.value("preview", true), false) << r.dump().substr(0, 2000);
    if (row("1", "Y").at("status") == "pass") break;
  }
  EXPECT_EQ(row("1", "Y").at("status"), "pass") << row("1", "Y").dump();
  for (const auto& [rule, n] : fails())
    if (rule != "LAT-01") EXPECT_LE(n, before.count(rule) ? before.at(rule) : 0) << rule;
  EXPECT_LT(fails()["LAT-01"], before.count("LAT-01") ? before.at("LAT-01") : 99);
}

// Lane trialguide1: complete_when_enough ticks 「壁入力完了」 of the storey the wall went in, in the same undo step, when its
// wall quantity and 四分割 pass in both directions; short of either, or not asked for, it stays as the person left it.
TEST_F(BearingWall, TheStoreyIsMarkedCompleteWhenItsWallsAreEnough) {
  house(20, 10);
  json given = json::parse(m.document().settings().wallCalculation);
  // Lane oneanswer1: the 見付面積 the model's own (one left behind is 要確認, and nothing is marked by it), and walls so strong
  // (a table of the test's own) that the first storey's Y is 3 m short with the west wall alone.
  const json own = ok("structure_assist").at("suggested_wall_floors");
  const double windX = own.at(0).at("wind_x_m2"), windOwn = own.at(0).at("wind_y_m2");
  json t = json::parse(construction::wallTables());
  t["version"] = "oneanswer1-test-v1", t["normative"] = "user", t["source"]["name"] = "計算テストの独自表（実の資料ではない）";
  t["entries"]["strong"] = {{"name", "壁（計算テスト）"}, {"ratio", 7.0}, {"brace", false}, {"conditions", "計算テスト"}};
  t["entries"]["side"] = {{"name", "壁（計算テスト）"}, {"ratio", (windOwn * 0.5 - 3) / (2 * M / 1000)}, {"brace", false}, {"conditions", "計算テスト"}};
  given["table_snapshot"] = t;
  for (json& w : given["walls"]) {
    const bool side = w.at("id") == "c" || w.at("id") == "d";
    w["spec"] = side ? "side" : "strong";
    if (w.at("id") == "c") w["end"] = {0, 2 * M};
    if (w.at("id") == "d") w["start"] = {6 * M, 2 * M};
  }
  // both storeys still being put in; the first storey's Y needs wind_y x 0.5 m
  const auto inputs = [&](double windY, bool eastWall) {
    json in = given;
    for (auto& f : in.at("floors")) {
      f["walls_complete"] = false;
      f["wind_x_m2"] = windX;
      f["wind_y_m2"] = windY;
    }
    if (!eastWall) {
      json kept = json::array();
      for (const auto& w : in.at("walls"))
        if (w.at("id") != "d") kept.push_back(w);
      in["walls"] = kept;
    }
    ok("set_wall_calculation", {{"inputs", in}});
  };
  const auto complete = [&](const std::string& floor) {
    const json in = json::parse(m.document().settings().wallCalculation);
    for (const auto& f : in.at("floors"))
      if (f.at("id") == floor) return f.value("walls_complete", false);
    ADD_FAILURE() << "no floor " << floor;
    return false;
  };
  json args = {{"wall", interior}, {"from", "X4/Y1"}, {"to", "X4/Y2"}, {"kind", "brace_cross_45x90"}, {"verified", true}};

  inputs(windOwn, true);
  json r = add(args);  // not asked for: as before
  ASSERT_EQ(r.value("preview", true), false) << r.dump().substr(0, 2000);
  EXPECT_FALSE(r.contains("walls_complete"));
  EXPECT_FALSE(complete("1"));
  ok("undo");

  args["complete_when_enough"] = true;
  r = add(args);
  ASSERT_EQ(r.value("preview", true), false) << r.dump().substr(0, 2000);
  EXPECT_EQ(r.at("walls_complete").at("marked"), json::array({"1階"})) << row("1", "Y").dump() << row("1", "X").dump();
  EXPECT_TRUE(complete("1"));
  EXPECT_FALSE(complete("2"));  // not the storey the wall went in
  EXPECT_EQ(row("1", "Y").at("status"), "pass");
  EXPECT_TRUE(r.at("walls_complete").at("not_evaluated").empty());
  ok("undo");  // one undo step with the wall
  EXPECT_FALSE(complete("1"));
  EXPECT_TRUE(braces("bw1").empty());

  // the same for several at once
  json one = args;
  one.erase("complete_when_enough");
  r = ok("add_bearing_walls", {{"walls", json::array({one})}, {"complete_when_enough", true}, {"preview", false},
                               {"expected_revision", m.history().revision()}});
  EXPECT_EQ(r.at("walls_complete").at("marked"), json::array({"1階"})) << r.dump().substr(0, 2000);
  EXPECT_TRUE(complete("1"));
  ok("undo");
  EXPECT_FALSE(complete("1"));

  inputs(windOwn * 2.5, true);  // still short
  r = add(args);
  ASSERT_EQ(r.value("preview", true), false) << r.dump().substr(0, 2000);
  EXPECT_TRUE(r.at("walls_complete").at("marked").empty());
  EXPECT_TRUE(r.at("walls_complete").at("balance").empty());
  EXPECT_FALSE(complete("1"));
  ok("undo");

  // Lane trialwalk1: with no 入力根拠 nothing is worked out: told what is lacking, not left without a word.
  inputs(windOwn, true);
  json unfounded = json::parse(m.document().settings().wallCalculation);
  unfounded["input_basis"] = "";
  ok("set_wall_calculation", {{"inputs", unfounded}});
  r = add(args);
  ASSERT_EQ(r.value("preview", true), false) << r.dump().substr(0, 2000);
  EXPECT_TRUE(r.at("walls_complete").at("marked").empty());
  const json lacking = r.at("walls_complete").at("not_evaluated");
  ASSERT_EQ(lacking.size(), 1u) << lacking.dump();
  EXPECT_EQ(lacking[0].at("name"), "1階");
  EXPECT_NE(lacking[0].at("reasons").dump().find("入力根拠"), std::string::npos) << lacking.dump();
  EXPECT_FALSE(complete("1"));
  ok("undo");

  inputs(windOwn, false);  // long enough, but nothing on the east side
  r = add(args);
  ASSERT_EQ(r.value("preview", true), false) << r.dump().substr(0, 2000);
  EXPECT_TRUE(r.at("walls_complete").at("marked").empty());
  EXPECT_EQ(r.at("walls_complete").at("balance"), json::array({"1階"}));
  EXPECT_FALSE(complete("1"));
}

// The second storey: a wall's storey comes from the wall drawn; the properties panel's choices list its bays.
TEST_F(BearingWall, TheSecondStoreyAndTheChoicesOfAWall) {
  house();
  const json choices = construction::bearingWallChoices(m, {north2});
  ASSERT_EQ(choices.at("intervals").size(), 6u) << choices.dump();
  EXPECT_EQ(choices.at("intervals")[0].at("storey"), 2);
  EXPECT_FALSE(choices.at("kinds").empty());
  int blocked = 0;
  for (const auto& i : choices.at("intervals")) blocked += i.contains("blocked");
  EXPECT_EQ(blocked, 1);  // X6〜X7 has the frame's brace already
  // the interior wall meets the outer walls at their faces: its ends are still read as the grid crossings
  EXPECT_EQ(construction::bearingWallChoices(m, {interior}).at("intervals").size(), 4u);
  const json r = add({{"wall", north2}, {"from", "X3/Y5"}, {"to", "X4/Y5"}, {"kind", "brace_45x90"}, {"verified", true}});
  ASSERT_EQ(r.value("preview", true), false) << r.dump().substr(0, 2000);
  EXPECT_EQ(r.at("storey"), 2);
  EXPECT_EQ(r.at("floor"), "2");
}

// No foundation yet: the 土台 under the wall waits for it like every other 土台 - told (foundation_needed), not refused.
TEST_F(BearingWall, WithoutAFoundationYetTheSillWaitsForIt) {
  house(40, 20, false);
  const json r = add({{"wall", interior}, {"from", "X4/Y2"}, {"to", "X4/Y3"}, {"kind", "brace_45x90"}, {"verified", true}}, false);
  ASSERT_EQ(r.at("status"), "ok") << r.dump().substr(0, 1500);
  EXPECT_FALSE(r.at("effect").at("foundation_needed").empty());
  EXPECT_TRUE(r.at("effect").at("foundations_remade").empty());
}

// Lane bearingwall (owner 2026-12-14, a 施工の慣行 added to docs/452's G-2/G-6): one upright each side of a window. A stud
// nearer to the まぐさ受け・窓台受け than half the studs' spacing (455 / 2 on a 910 grid: one stud in the middle of each
// bay) is taken into it from the base up to the lintel (under the window too: the 窓台受け stands from the base); its
// part over the lintel stays. A stud farther than that stays whole. A column at the edge is still the upright (unchanged).
TEST(WindowSideUprights, OneUprightEachSideOfTheWindow) {
  Modeler m;
  api::CommandApi api{m};
  const auto call = [&](const std::string& c, json a) {
    const json r = json::parse(api.execute(json{{"command", c}, {"args", a}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << c << ": " << r.dump().substr(0, 800);
    return r.value("result", json::object());
  };
  json made = call("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 4}}}, {"preview", false}, {"expected_revision", 0}});
  double fl = 0;
  for (const auto& l : m.document().settings().levels)
    if (l.id == made.at("levels").at("first_fl")) fl = l.elevation;
  const auto walls = m.createWalls({{0, 0, fl}, {7280, 0, fl}}, 120, 2400);
  ASSERT_TRUE(walls) << walls.error();
  // W1 500-1,300: the studs at 455 (30 from its upright at 485) and 1,365 (50 from 1,315) are near. W2 2,540-3,100: the
  // stud at 2,275 is 250 from its upright at 2,525 (kept), the one at 3,185 70 from 3,115 (near).
  for (const auto& [centre, width] : {std::pair{900.0, 800.0}, {2820.0, 560.0}})
    ASSERT_TRUE(m.placeOpeningAt(walls->front(), gp::DY().Reversed(), gp_Pnt(centre, 0, fl + 900 + 550), width, 1100, 900));
  const json r = call("generate_frame", {{"replace", made.at("frame")}, {"preview", false}, {"expected_revision", m.history().revision()},
                                         {"inputs", {{"opening_hosts", {walls->front()}}, {"omit_columns_in_openings", true}}}});
  EXPECT_EQ(r.at("merged_studs").size(), 3u) << r.at("merged_studs").dump();
  struct Up { std::string key; double x, z0, z1; };
  std::vector<Up> ups;
  for (const auto& o : m.document().objects()) {
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end() || (k->second != "stud" && k->second != "column" && k->second != "through_column")) continue;
    double a, b, c, d, e, f;
    m.document().worldBounds(o).Get(a, b, c, d, e, f);
    if (std::abs((b + e) / 2) > 1) continue;  // on the south wall (y = 0)
    ups.push_back({o.attributes.at("frame_key"), (a + d) / 2, c, f});
  }
  // the uprights within 455/2 of an edge, through the window's height, and under the window (at mid height of the 腰壁)
  const auto within = [&](double edge) {
    int n = 0;
    for (const auto& u : ups)
      if (std::abs(u.x - edge) < 227.5 && u.z0 < fl + 900 + 10 && u.z1 > fl + 2000 - 10) ++n;
    return n;
  };
  const auto under = [&](double edge) {
    int n = 0;
    for (const auto& u : ups)
      if (std::abs(u.x - edge) < 227.5 && u.z0 < fl + 400 && u.z1 > fl + 500) ++n;
    return n;
  };
  for (const double edge : {500.0, 1300.0, 3100.0, 2540.0}) EXPECT_EQ(under(edge), 1) << edge;
  EXPECT_EQ(within(500), 1);
  EXPECT_EQ(within(1300), 1);
  EXPECT_EQ(within(3100), 1);
  EXPECT_EQ(within(2540), 1);
  // the stud at 2,275 (250 from the upright at 2,525) is not near: it stays whole
  bool whole = false;
  for (const auto& u : ups) whole = whole || (std::abs(u.x - 2275) < 1 && u.z0 < fl + 100 && u.z1 > fl + 2100);
  EXPECT_TRUE(whole);
  // the stud at 455: nothing of it under the window stays (the 窓台受け is the upright there); its part over the lintel stays
  bool low = false, over = false;
  for (const auto& u : ups) {
    if (std::abs(u.x - 455) > 1 || u.key.rfind("stud/", 0) != 0) continue;
    low = low || u.z0 < fl + 900;
    over = over || u.z0 > fl + 2000;
  }
  EXPECT_FALSE(low);
  EXPECT_TRUE(over);
  // every lintel / sill end still bears; nothing new fails COM-02 on them
  const auto checked = construction::checkFrame(m.document(), json{{"rules", {"COM-02"}}}.dump());
  ASSERT_TRUE(checked);
  for (const auto& row : json(json::parse(*checked).at("results")))
    if (row.at("status") == "fail") ADD_FAILURE() << row.dump();
}
