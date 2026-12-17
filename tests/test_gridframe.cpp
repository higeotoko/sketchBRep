// Lane gridframe (docs/lanes/gridframe.md): what the example H (熊本県の作成例を横浜に) found short in the grid, the frame
// and the wall quantity (docs/lanes/exampleh.md §7 の 4・5・6・9, smallfix6 の問い):
// - half-module grid lines (455 at 1/100): the bubbles step out row by row, the short spans' values are written smaller;
// - a brace over two grid bays or more is one bay: no column between its ends (studs), the N value finds the brace;
// - secondary grid lines carry no column of their own;
// - the floor board chosen (PLYWOOD-24) sets the floor levels and the take-off;
// - the storey's Lw given as it is (lw_cm_m2, with its source);
// - before a frame is made, the opening tool / place_openings foretell the columns from the grid.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/OpeningFrame.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct GridFrame : testing::Test {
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
  json frame(json inputs) {
    const json r = run("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    EXPECT_TRUE(r.value("ok", false)) << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  std::string refused(json inputs) {
    const json r = run("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    EXPECT_FALSE(r.value("ok", true)) << r.dump().substr(0, 400);
    return r.value("error", std::string());
  }
  std::map<std::string, std::string> kinds() const {  // frame key -> kind
    std::map<std::string, std::string> out;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("frame_key") && o.attributes.count("kind")) out[o.attributes.at("frame_key")] = o.attributes.at("kind");
    return out;
  }
  double level(const std::string& name) {
    for (const auto& l : m.levels())
      if (l.name.size() >= name.size() && l.name.compare(l.name.size() - name.size(), name.size(), name) == 0) return l.elevation;
    ADD_FAILURE() << "no level " << name;
    return 0;
  }
};

// The bubbles' centres (sheet units) by name, and the words' heights by text.
struct Bubbles {
  std::map<std::string, gp_Pnt2d> centre;
  std::map<std::string, double> height;
};
Bubbles bubblesOf(const draw::Sheet& sheet) {
  Bubbles out;
  for (const draw::Item& i : sheet.items)
    if (i.kind == draw::Item::Kind::Text && i.pen == draw::Pen::GridLabel && !i.points.empty()) {
      out.centre[i.text] = i.points.front();
      out.height[i.text] = i.height;
    }
  return out;
}
}  // namespace

// 例題H の抜け 4: X1 X2 X3 X4(半間) X5 ... at 910, 910, 455, 455, 910: the half line's bubble steps out to the second row,
// nothing lies on anything, and a grid of 910 only is drawn as it was.
TEST_F(GridFrame, HalfModuleGridLinesAreDrawnApart) {
  const std::string grid = ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {910, 910, 455, 455, 910}}, {"y_spacings", {910, 455, 455, 910}}})["grid"];
  ok("create_box", {{"origin", {0, 0, 0}}, {"width", 3640}, {"depth", 2730}, {"height", 2700}});
  draw::ViewSpec spec = draw::planView(1200);
  spec.title = "1階平面図";
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  ASSERT_EQ(view->grids.size(), 11u);
  draw::SheetSpec sheetSpec;
  sheetSpec.scale = 100;
  const auto sheet = draw::layoutSheet(*view, sheetSpec);
  ASSERT_TRUE(sheet) << sheet.error();
  for (const auto& f : draw::checkSheet(*sheet)) ADD_FAILURE() << f.kind << " " << f.text << " / " << f.other;
  const Bubbles b = bubblesOf(*sheet);
  ASSERT_EQ(b.centre.size(), 11u);
  // X: X1..X3 and X5, X6 in the first row; X4 (455 from X3 and X5) one row (6.5 mm) further down.
  EXPECT_NEAR(b.centre.at("X3").Y(), b.centre.at("X1").Y(), 1e-6);
  EXPECT_NEAR(b.centre.at("X5").Y(), b.centre.at("X1").Y(), 1e-6);
  EXPECT_NEAR(b.centre.at("X4").Y(), b.centre.at("X1").Y() - 650, 1e-6);
  // Y: Y3 (the half line between Y2 and Y4) one row further left.
  EXPECT_NEAR(b.centre.at("Y4").X(), b.centre.at("Y1").X(), 1e-6);
  EXPECT_NEAR(b.centre.at("Y3").X(), b.centre.at("Y1").X() - 650, 1e-6);
  // The short spans' values: lane drawcheck §11 (small_text), at the readable height as the 910s' (beside their span, or over
  // and under their line by turns; the sheet check above finds nothing on anything); they were written smaller to fit
  // between their ticks.
  int small = 0, full = 0;
  for (const draw::Item& i : sheet->items)
    if (i.kind == draw::Item::Kind::Text && i.pen == draw::Pen::Dimension) {
      if (i.text == "455") { ++small; EXPECT_NEAR(i.height, 2.5, 1e-9); }
      if (i.text == "910") { ++full; EXPECT_NEAR(i.height, 2.5, 1e-9); }
    }
  // Lane draftfix (A-3): a floor plan's spans on the four sides (under and over, left and right).
  EXPECT_EQ(small, 8);
  EXPECT_EQ(full, 10);

  // A long name (X3.5: wider than the bubble at 2.5 mm) is written to fit in its circle.
  ok("set_grid", {{"grid", grid}, {"x", json::array({{{"name", "X1"}, {"position", 0}}, {{"name", "X2"}, {"position", 910}}, {{"name", "X3"}, {"position", 1820}},
                                                    {{"name", "X3.5"}, {"position", 2275}}, {{"name", "X4"}, {"position", 2730}}, {{"name", "X5"}, {"position", 3640}}})}});
  const auto renamed = draw::makeView(m.document(), spec);
  ASSERT_TRUE(renamed) << renamed.error();
  const auto sheet2 = draw::layoutSheet(*renamed, sheetSpec);
  ASSERT_TRUE(sheet2) << sheet2.error();
  for (const auto& f : draw::checkSheet(*sheet2)) ADD_FAILURE() << f.kind << " " << f.text << " / " << f.other;
  const Bubbles b2 = bubblesOf(*sheet2);
  ASSERT_TRUE(b2.height.count("X3.5"));
  EXPECT_NEAR(b2.height.at("X3.5"), 2.25, 1e-6);  // (6 - 0.6) / (4 x 0.6)
  EXPECT_NEAR(b2.height.at("X3"), 2.5, 1e-9);
}

TEST_F(GridFrame, AGridOf910OnlyIsDrawnAsBefore) {
  ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {910, 910, 910}}, {"y_spacings", {910, 910}}});
  ok("create_box", {{"origin", {0, 0, 0}}, {"width", 2730}, {"depth", 1820}, {"height", 2700}});
  const draw::ViewSpec spec = draw::planView(1200);
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  for (const double scale : {50.0, 100.0, 150.0}) {
    draw::SheetSpec sheetSpec;
    sheetSpec.scale = scale;
    const auto sheet = draw::layoutSheet(*view, sheetSpec);
    ASSERT_TRUE(sheet) << sheet.error();
    const Bubbles b = bubblesOf(*sheet);
    for (const auto& [name, at] : b.centre) {
      if (name[0] == 'X') EXPECT_NEAR(at.Y(), b.centre.at("X1").Y(), 1e-6) << name << " 1:" << scale;
      else EXPECT_NEAR(at.X(), b.centre.at("Y1").X(), 1e-6) << name << " 1:" << scale;
      EXPECT_NEAR(b.height.at(name), 2.5, 1e-9);
    }
    for (const draw::Item& i : sheet->items)
      if (i.kind == draw::Item::Kind::Text && i.pen == draw::Pen::Dimension && i.text == "910") EXPECT_NEAR(i.height, 2.5, 1e-9);
  }
}

// 例題H の抜け 5: a brace over two bays (1,820) is one bay between two columns: the column between its ends is not made
// in that storey (a stud stands there), the other storey's column stays, and the N value finds the brace at both ends.
TEST_F(GridFrame, ALongBracedBayHasNoColumnInIt) {
  const json braces = json::array({{{"storey", 1}, {"from", {0, 0}}, {"to", {2, 0}}},     // 1,820 on Y1, first storey
                                   {{"storey", 2}, {"from", {2, 3}}, {"to", {0, 3}}},     // 1,820 on Y4, second storey
                                   {{"storey", 1}, {"from", {4, 0}}, {"to", {4, 1}}}});   // one bay: as before
  const json made = frame({{"x_bays", 4}, {"y_bays", 3}, {"braces", braces}, {"through_columns", "perimeter"}});  // lane posts (D-15): the through columns as before (the default is key now)
  const auto k = kinds();
  // First storey, Y1: no column at X2 (index 1), a stud there; its second-storey part stays, a 管柱 on the 胴差.
  EXPECT_FALSE(k.count("column/1/0/1"));
  EXPECT_FALSE(k.count("column/1/0/foot"));
  EXPECT_TRUE(k.count("stud/1/p/1/0/0")) << made.dump().substr(0, 600);
  ASSERT_TRUE(k.count("column/1/0/2"));
  EXPECT_EQ(k.at("column/1/0/2"), "column");
  // The ends are through columns as before (the default: the second floor's outline).
  EXPECT_EQ(k.at("column/0/0/1"), "through_column");
  EXPECT_EQ(k.at("column/2/0/1"), "through_column");
  // Second storey, Y4: the first-storey part stays (a 管柱 up to the second floor), the second-storey part is a stud.
  ASSERT_TRUE(k.count("column/1/3/1"));
  EXPECT_EQ(k.at("column/1/3/1"), "column");
  EXPECT_FALSE(k.count("column/1/3/2"));
  EXPECT_TRUE(k.count("stud/2/p/1/3/0"));
  // The one-bay brace: its columns as they were.
  EXPECT_EQ(k.at("column/4/0/1"), "through_column");
  EXPECT_EQ(k.at("column/4/1/1"), "through_column");
  // Told.
  ASSERT_EQ(made["column_free_bays"].size(), 2u) << made["column_free_bays"].dump();
  EXPECT_EQ(made["column_free_bays"][0]["length_mm"], 1820);
  EXPECT_EQ(made["column_free_bays"][0]["columns_left_out"], json::array({"X2Y1"}));
  EXPECT_EQ(made["column_free_bays"][1]["columns_left_out"], json::array({"X2Y4"}));
  bool told = false;
  for (const auto& w : made["warnings"]) told = told || w.get<std::string>().find("間柱にしました") != std::string::npos;
  EXPECT_TRUE(told);

  // The N value: the wall is the whole bay (1,820), the brace's foot at X1 and its head at X3: both found.
  const auto floor = [](std::string id, double weight) {
    return json{{"id", id}, {"name", id + "階"}, {"area_m2", 9.94}, {"weight_kn", weight}, {"wind_x_m2", 10},
                {"wind_y_m2", 10}, {"walls_complete", true}, {"plan", {{"x", {0, 3640}}, {"y", {0, 2730}}}}};
  };
  const json in{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                {"input_basis", "計算テストの仮想入力（実建物ではない）"},
                {"floors", {floor("1", 60), floor("2", 30)}},
                {"walls", {{{"id", "w"}, {"floor", "1"}, {"direction", "X"}, {"spec", "brace_45x90"}, {"start", {0, 0}},
                            {"end", {1820, 0}}, {"height_mm", 2700}, {"verified", true}}}}};
  ASSERT_TRUE(m.setWallCalculation(in.dump()));
  const auto n = construction::columnNValues(m.document());
  ASSERT_TRUE(n) << n.error();
  const json r = json::parse(*n);
  int onWall = 0;
  for (const auto& c : r["columns"]) {
    if (c["floor"] != "1階" || std::abs(c["at"][1].get<double>()) > 1 || c["at"][0].get<double>() > 1821) continue;
    ++onWall;
    EXPECT_EQ(c["status"], "evaluated") << c.dump();
    EXPECT_TRUE(std::abs(c["at"][0].get<double>()) < 1 || std::abs(c["at"][0].get<double>() - 1820) < 1) << c.dump();
  }
  EXPECT_EQ(onWall, 2) << r.dump().substr(0, 1500);
  // A first-storey column under the middle of the second storey's long bay (X2Y4: no second-storey column over it):
  // A2 = 0, said; it is evaluated (it was "the frame's brace is not found" from the wall over it).
  json more = in;
  more["walls"].push_back({{"id", "u"}, {"floor", "2"}, {"direction", "X"}, {"spec", "brace_45x90"}, {"start", {0, 2730}},
                           {"end", {1820, 2730}}, {"height_mm", 2700}, {"verified", true}});
  ASSERT_TRUE(m.setWallCalculation(more.dump()));
  const json r2 = json::parse(*construction::columnNValues(m.document()));
  bool under = false;
  for (const auto& c : r2["columns"]) {
    EXPECT_NE(c["status"], "not_evaluated") << c.dump();
    if (c["floor"] == "1階" && std::abs(c["at"][0].get<double>() - 910) < 1 && std::abs(c["at"][1].get<double>() - 2730) < 1) {
      under = true;
      EXPECT_TRUE(c.contains("upper_bay_note")) << c.dump();
    } else {
      EXPECT_FALSE(c.contains("upper_bay_note")) << c.dump();
    }
  }
  (void)under;  // with no first-storey wall at it the column has no row of its own (as any column without walls)

  // A column asked for between a brace's ends, or a through column given there: the inputs say opposite things.
  EXPECT_NE(refused({{"x_bays", 4}, {"y_bays", 3}, {"storeys", 1}, {"braces", json::array({{{"storey", 1}, {"from", {0, 1}}, {"to", {2, 1}}}})},
                     {"columns", json::array({{1, 1}})}})
                .find("筋かいの区画の途中"),
            std::string::npos);
  EXPECT_NE(refused({{"x_bays", 4}, {"y_bays", 3}, {"braces", braces}, {"through_columns", json::array({{0, 0}, {1, 0}, {4, 0}, {4, 3}, {0, 3}})}})
                .find("筋かいの区画の途中"),
            std::string::npos);
}

// A frame with no long brace and no secondary line is the frame as before (the same members).
TEST_F(GridFrame, AFrameWithoutLongBracesIsAsBefore) {
  const json made = frame({{"x_bays", 4}, {"y_bays", 3}, {"braces", json::array({{{"storey", 1}, {"from", {0, 0}}, {"to", {1, 0}}}})},
                           {"through_columns", "perimeter"}});  // lane posts (D-15): the through columns as before (the default is key now)
  EXPECT_TRUE(made["column_free_bays"].empty());
  EXPECT_TRUE(made["secondary_axis_points"].empty());
  const auto k = kinds();
  int columns = 0, studs = 0;
  for (const auto& [key, kind] : k) {
    columns += (kind == "column" || kind == "through_column");
    studs += kind == "stud" && key.find("/p/") != std::string::npos;
  }
  EXPECT_EQ(columns, 14);  // the outline's 14 points, each a through column
  EXPECT_EQ(studs, 0);
}

// A 半間 line drawn for one wall (X4 between X3 and X5) carries no column of its own where it crosses the outline; a
// brace ending on it, a column asked for there, and a corner get theirs.
TEST_F(GridFrame, SecondaryGridLinesCarryNoColumnOfTheirOwn) {
  const std::string grid = ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {910, 910, 455, 455, 910}}, {"y_spacings", {910, 910, 910}}})["grid"];
  json inputs = {{"grid", grid}, {"storeys", 1}, {"secondary_axes", {{"x", json::array({"X4"})}}}};
  json made = frame(inputs);
  auto k = kinds();
  EXPECT_FALSE(k.count("column/3/0/1"));
  EXPECT_FALSE(k.count("column/3/3/1"));
  EXPECT_TRUE(k.count("column/2/0/1"));
  EXPECT_TRUE(k.count("column/4/0/1"));
  EXPECT_EQ(made["secondary_axis_points"], json::array({"X4Y1", "X4Y4"}));
  // Nor a floor post or a roof beam (小屋梁) of its own on that line; the lines beside it have theirs.
  for (const auto& [key, kind] : k) {
    if (kind == "roof_beam") EXPECT_EQ(key.find("/tie/3"), std::string::npos) << key;
    if (key.rfind("floor/post/", 0) == 0) EXPECT_NE(key.substr(key.rfind('/') + 1), "3") << key;
  }
  int ties = 0;
  for (const auto& [key, kind] : k) ties += kind == "roof_beam" && key.find("/tie/") != std::string::npos;
  EXPECT_EQ(ties, 3);  // X2, X3, X5 (X1 and X6 are the eaves' ring)
  const std::string id = made["frame"];
  // A brace ending on the line (X4 to X6, 1,365: X5 between them is left out), and a column asked for at X4Y4.
  inputs["braces"] = json::array({{{"storey", 1}, {"from", {3, 0}}, {"to", {5, 0}}}});
  inputs["columns"] = json::array({{3, 3}});
  const json again = run("generate_frame", {{"replace", id}, {"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
  ASSERT_TRUE(again.value("ok", false)) << again.dump().substr(0, 900);
  k = kinds();
  EXPECT_TRUE(k.count("column/3/0/1"));   // the brace's end
  EXPECT_FALSE(k.count("column/4/0/1"));  // between the brace's ends
  EXPECT_TRUE(k.count("stud/1/p/4/0/0"));
  EXPECT_TRUE(k.count("column/3/3/1"));   // asked for
  EXPECT_EQ(again["result"]["column_free_bays"][0]["length_mm"], 1365);
  EXPECT_TRUE(again["result"]["secondary_axis_points"].empty());
  // Two storeys with the default through columns (the second floor's outline): no column on the line either, in
  // either storey.
  ASSERT_TRUE(m.undo());
  ASSERT_TRUE(m.undo());
  frame({{"grid", grid}, {"secondary_axes", {{"x", json::array({"X4"})}}}, {"through_columns", "perimeter"}});  // lane posts (D-15): the through columns as before (the default is key now)
  k = kinds();
  EXPECT_FALSE(k.count("column/3/0/1"));
  EXPECT_FALSE(k.count("column/3/0/2"));
  EXPECT_EQ(k.at("column/2/0/1"), "through_column");
  // An unknown line is refused.
  EXPECT_NE(refused({{"grid", grid}, {"storeys", 1}, {"secondary_axes", {{"x", json::array({"X9"})}}}}).find("secondary_axes"), std::string::npos);
}

// 例題H の抜け 9: the floor board chosen for the joistless floors (24) sets the floor levels (1FL was 4 mm high with the
// role's default 28) and the sheets' thickness in the take-off.
TEST_F(GridFrame, TheFloorBoardChosenSetsTheFloorLevels) {
  const json base = {{"x_bays", 2}, {"y_bays", 2}, {"first_floor_system", "joistless"}, {"second_floor_system", "joistless"}, {"finish_thickness", 15}};
  frame(base);
  const double fl28 = level("1FL"), sill = level("土台天端");
  EXPECT_NEAR(fl28 - sill, 28 + 15, 1e-6);
  ASSERT_TRUE(m.undo());
  json thin = base;
  thin["sections"] = {{"floor_sheathing", "PLYWOOD-24"}};
  frame(thin);
  EXPECT_NEAR(level("1FL") - level("土台天端"), 24 + 15, 1e-6);
  // The sheets are 24 thick, on the beams 24 + the finish under 2FL.
  double top = -1e300, bottom = 1e300;
  int sheets = 0;
  for (const auto& o : m.document().objects()) {
    if (!o.attributes.count("kind") || o.attributes.at("kind") != "floor_sheathing" || o.layer != "2階床組") continue;
    const Bnd_Box b = m.document().worldBounds(o);
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    top = std::max(top, z1);
    bottom = std::min(bottom, z0);
    ++sheets;
  }
  ASSERT_GT(sheets, 0);
  EXPECT_NEAR(top - bottom, 24, 1e-3);
  EXPECT_NEAR(level("2FL") - top, 15, 1e-3);
  const json take = ok("take_off");
  bool row24 = false;
  for (const auto& row : take["rows"])
    if (row.value("role", std::string()) == "floor_sheathing") {
      row24 = row24 || row.value("section", std::string()).find("24") != std::string::npos;
      EXPECT_EQ(row.value("section", std::string()).find("28"), std::string::npos) << row.dump();
    }
  EXPECT_TRUE(row24) << take["rows"].dump().substr(0, 600);
  EXPECT_NE(refused({{"x_bays", 2}, {"y_bays", 2}, {"first_floor_system", "joistless"}, {"sections", {{"floor_sheathing", "TIMBER-105x105"}}}}).find("floor_sheathing"),
            std::string::npos);
}

// 例題H の抜け 6: the storey's 「階の床面積に乗ずる数値」 given as it is (35, 23: 熊本 0-10 表2), with its source, instead of
// working it out from the weight.
TEST_F(GridFrame, LwGivenAsItIsWithItsSource) {
  const auto floor = [](std::string id, double area, double lw) {
    return json{{"id", id}, {"name", id + "階"}, {"area_m2", area}, {"lw_cm_m2", lw}, {"lw_source", "表計算ツール ver1.3 の出力（テスト）"},
                {"wind_x_m2", 10}, {"wind_y_m2", 10}, {"walls_complete", true}};
  };
  json in{{"height_m", 8.005}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
          {"input_basis", "計算テストの仮想入力（実建物ではない）"},
          {"floors", {floor("1", 69.14, 35), floor("2", 52.99, 23)}},
          {"walls", json::array()}};
  ASSERT_TRUE(m.setWallCalculation(in.dump()));
  const auto checked = construction::checkWallQuantity(m.document());
  ASSERT_TRUE(checked) << checked.error();
  const json r = json::parse(*checked);
  for (const auto& row : r["rows"]) {
    const bool first = row["floor"] == "1";
    EXPECT_NEAR(row["earthquake_cm_m2"].get<double>(), first ? 35 : 23, 1e-9);
    EXPECT_NEAR(row["earthquake_m"].get<double>(), first ? 24.199 : 12.1877, 1e-6);  // 熊本: 2,419.90 cm, 1,218.77 cm
    EXPECT_EQ(row["lw_given"], true);
    EXPECT_FALSE(row.contains("ai"));
    EXPECT_NE(row["lw_basis"].get<std::string>().find("入力した人の値"), std::string::npos);
    EXPECT_NE(row["lw_basis"].get<std::string>().find("表計算ツール"), std::string::npos);
    EXPECT_EQ(row["status"], "fail") << row.dump();  // no walls: 0 < required, evaluated
  }
  // The table for the drawings says whose value it is (once per storey).
  int said = 0;
  for (const auto& note : scheduleTable(m.document(), 7).notes) said += note.find("入力した人の値") != std::string::npos;
  EXPECT_EQ(said, 2);
  // Without its source: refused. A source without the value: refused.
  json bare = in;
  bare["floors"][0].erase("lw_source");
  const auto none = m.setWallCalculation(bare.dump());
  ASSERT_FALSE(none);
  EXPECT_NE(none.message().find("出典"), std::string::npos) << none.message();
  json lone = in;
  lone["floors"][0].erase("lw_cm_m2");
  EXPECT_FALSE(m.setWallCalculation(lone.dump()));
  // With the weights too, the given value wins for this storey; the other storey is worked out from its weight.
  json both = in;
  both["floors"][0]["weight_kn"] = 237.2;
  both["floors"][1]["weight_kn"] = 88.2;
  both["floors"][1].erase("lw_cm_m2");
  both["floors"][1].erase("lw_source");
  ASSERT_TRUE(m.setWallCalculation(both.dump()));
  const json r2 = json::parse(*construction::checkWallQuantity(m.document()));
  for (const auto& row : r2["rows"]) {
    if (row["floor"] == "1") EXPECT_NEAR(row["earthquake_cm_m2"].get<double>(), 35, 1e-9);
    else {
      EXPECT_TRUE(row.contains("ai"));
      EXPECT_NEAR(row["earthquake_cm_m2"].get<double>(), 23, 0.1);  // the back-calculated weights give about the same
    }
  }
}

// smallfix6 の問いへの答え: before any frame is made, a wall on a grid line is told where the other lines cross it (a
// column will stand there), and the bay between them it would fit in; with a frame in the model, the members are read.
TEST_F(GridFrame, ColumnsAreForetoldFromTheGridBeforeAFrameIsMade) {
  ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {910, 910, 910, 910}}, {"y_spacings", {3640}}});
  const std::string wall = ok("create_wall", {{"points", {{0, 0}, {3640, 0}}}, {"thickness", 120}, {"height", 2800}, {"mitre", false}})["ids"][0];
  // Over X3 (1820): told, with the move into the bay X3 - X4 beside it; placed anyway.
  json r = ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"at", {2000, -60, 900}}, {"width", 700},
                                 {"height", 1200}, {"sill", 900}});
  ASSERT_TRUE(r.contains("members_in_opening")) << r.dump();
  const json row = r["members_in_opening"][0];
  EXPECT_EQ(row["foretold_from_grid"], true);
  ASSERT_EQ(row["members_in_opening"].size(), 1u) << row.dump();
  EXPECT_EQ(row["members_in_opening"][0]["kind"], "grid_column");
  EXPECT_EQ(row["members_in_opening"][0]["key"], "X3");
  EXPECT_NE(row["text"].get<std::string>().find("通り芯 X3"), std::string::npos) << row["text"];
  EXPECT_NE(row["text"].get<std::string>().find("柱が立ちます"), std::string::npos);
  // The bay X3 - X4 clear of the columns-to-be (105 wide): 1872.5 to 2677.5, 805 wide; the centre from 2000 to 2222.5.
  EXPECT_NEAR(row["clear_bay"]["shift_mm"].get<double>(), 222.5, 1.0);
  EXPECT_NEAR(row["clear_bay"]["width_mm"].get<double>(), 805, 1.0);
  EXPECT_EQ(m.openings(wall)->size(), 1u);
  ok("undo");
  // Between two lines: nothing said.
  r = ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"at", {2275, -60, 900}}, {"width", 700},
                            {"height", 1200}, {"sill", 900}});
  EXPECT_FALSE(r.contains("members_in_opening")) << r.dump();
  ok("undo");
  // The probe as the opening tool uses it.
  {
    const OpeningFrameProbe probe(m.document(), wall, gp_Dir(0, -1, 0), 900, 2100);
    EXPECT_TRUE(probe.foretold());
    EXPECT_EQ(probe.members().size(), 5u);  // X1..X5
  }
  // A wall off the grid lines: nothing foretold.
  const std::string off = ok("create_wall", {{"points", {{0, 1500}, {3640, 1500}}}, {"thickness", 120}, {"height", 2800}, {"mitre", false}})["ids"][0];
  EXPECT_FALSE(OpeningFrameProbe(m.document(), off, gp_Dir(0, -1, 0), 900, 2100).anyMembers());
  // With a frame member anywhere in the model, the members are read and nothing is foretold.
  const std::string column = ok("create_member", {{"start", {0, 3640, 0}}, {"end", {0, 3640, 2700}},
                                                  {"section", {{"kind", "rectangle"}, {"width", 105}, {"depth", 105}}}})["id"];
  ok("set_attribute", {{"ids", {column}}, {"key", "kind"}, {"value", "column"}});
  const OpeningFrameProbe after(m.document(), wall, gp_Dir(0, -1, 0), 900, 2100);
  EXPECT_FALSE(after.foretold());
  EXPECT_FALSE(after.anyMembers());
}

// 準耐力壁（まとめ役の答え：例題H に入れる）: a braced bay with せっこうボード on its inner face is one 耐力壁 and one 準耐力壁等
// on the same interval (熊本 0-10 の「A」と「a」): both are counted (they were refused as one interval given twice), the
// 耐力壁 alone still gives half the required quantity, and the side parts leave the 準耐力壁等 out.
TEST_F(GridFrame, ABracedBayWithABoardOnItCountsBoth) {
  const json semi = {{"clear_height_mm", 2786}, {"layers", json::array({{{"material", "board"}, {"table2_item", "12"}, {"base_ratio", 0.9},
                                                                         {"base_source", "告示1100号 別表第二(十二)"}, {"faces", 1}, {"heights_mm", {2400}}}})}};
  const auto wall = [&](std::string id, json start, json end, bool board) {
    json w{{"id", id}, {"floor", "1"}, {"direction", "X"}, {"spec", "brace_45x90"}, {"start", start}, {"end", end}, {"height_mm", 2786}, {"verified", true}};
    if (board) w["semi"] = semi;
    return w;
  };
  json in{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力（実建物ではない）"},
          {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 20.0}, {"lw_cm_m2", 35}, {"lw_source", "テスト"}, {"wind_x_m2", 1}, {"wind_y_m2", 1},
                       {"walls_complete", true}}}},
          {"walls", {wall("A1", {0, 0}, {1820, 0}, false), wall("a1", {0, 0}, {1820, 0}, true), wall("A2", {3640, 0}, {5460, 0}, false)}}};
  ASSERT_TRUE(m.setWallCalculation(in.dump()));
  json r = json::parse(*construction::checkWallQuantity(m.document()));
  for (const auto& w : r["walls"]) EXPECT_EQ(w["status"], "evaluated") << w.dump();
  const double a = 0.46;  // 0.6 × 0.9 × 2400 / 2786 = 0.465, cut to the tables' 0.46 (熊本 表1; lane sectab)
  for (const auto& row : r["rows"]) {
    if (row["direction"] != "X") continue;
    EXPECT_NEAR(row["bearing_m"].get<double>(), 2 * 1.82 * 2.0, 1e-9);
    EXPECT_NEAR(row["semi_m"].get<double>(), 1.82 * a, 1e-9);
    EXPECT_NEAR(row["existing_m"].get<double>(), 2 * 1.82 * 2.0 + 1.82 * a, 1e-9);
    EXPECT_EQ(row["status"], "pass");  // 7.0 m required
    EXPECT_EQ(row["semi_rule"], "耐力壁だけで必要壁量の1/2以上");
  }
  // Two 耐力壁, or two 準耐力壁等, on one interval still cannot earn twice.
  json twice = in;
  twice["walls"].push_back(wall("A3", {0, 0}, {910, 0}, false));
  ASSERT_TRUE(m.setWallCalculation(twice.dump()));
  r = json::parse(*construction::checkWallQuantity(m.document()));
  int refused = 0;
  for (const auto& w : r["walls"]) refused += w["status"] != "evaluated";
  EXPECT_EQ(refused, 2);  // A1 and A3; a1 stays with A1
  twice = in;
  twice["walls"].push_back(wall("a2", {0, 0}, {910, 0}, true));
  ASSERT_TRUE(m.setWallCalculation(twice.dump()));
  r = json::parse(*construction::checkWallQuantity(m.document()));
  refused = 0;
  for (const auto& w : r["walls"]) refused += w["status"] != "evaluated";
  EXPECT_EQ(refused, 2);  // a1 and a2
}

// A column asked for in one storey only (a second-storey brace's end over a first-storey room).
TEST_F(GridFrame, AColumnInOneStoreyOnly) {
  frame({{"x_bays", 4}, {"y_bays", 4}, {"columns", json::array({{{"at", {2, 2}}, {"storey", 2}}, {{"at", {1, 1}}, {"storey", 1}}, {3, 3}})}});
  const auto k = kinds();
  EXPECT_FALSE(k.count("column/2/2/1"));
  EXPECT_TRUE(k.count("column/2/2/2"));
  EXPECT_TRUE(k.count("column/1/1/1"));
  EXPECT_FALSE(k.count("column/1/1/2"));
  EXPECT_TRUE(k.count("column/3/3/1"));
  EXPECT_TRUE(k.count("column/3/3/2"));
  EXPECT_NE(refused({{"x_bays", 4}, {"y_bays", 4}, {"storeys", 1}, {"columns", json::array({{{"at", {2, 2}}, {"storey", 2}}})}}).size(), 0u);
}

// Lane submitset (drawcheck §9-1, 例題H の 1FL 平面図が 1:150): a section cut goes past the grid bubbles in its way only.
// A cut on X2 (its bubble in the first row) stops past that row, not past the second row the half line X4's bubble is in
// (例題H's B-B went on past X3.5's and X7.5's row and the plan no longer fitted its A3 at 1:100); a cut on X4 still goes past
// X4's bubble.
TEST_F(GridFrame, ASectionCutGoesPastTheBubblesInItsWayOnly) {
  ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {910, 910, 455, 455, 910}}, {"y_spacings", {910, 910, 910}}});
  ok("create_box", {{"origin", {0, 0, 0}}, {"width", 3640}, {"depth", 2730}, {"height", 2700}});
  const auto lowestLabel = [&](double x, const std::string& label) {
    draw::ViewSpec spec = draw::planView(1200);
    spec.title = "1階平面図";
    spec.cutMarks.push_back({gp_Pnt(x, 1365, 0), gp_Dir(1, 0, 0), label, "A-05"});  // seen from the east: the cut runs along Y
    const auto view = draw::makeView(m.document(), spec);
    EXPECT_TRUE(view) << view.error();
    draw::SheetSpec sheetSpec;
    sheetSpec.scale = 100;
    const auto sheet = draw::layoutSheet(*view, sheetSpec);
    EXPECT_TRUE(sheet) << sheet.error();
    double low = 1e300;
    for (const draw::Item& i : sheet->items)
      if (i.kind == draw::Item::Kind::Text && i.text == label && !i.points.empty()) low = std::min(low, i.points.front().Y());
    return std::make_pair(low, bubblesOf(*sheet));
  };
  const auto [onX2, b] = lowestLabel(910, "B");
  ASSERT_TRUE(b.centre.count("X4") && b.centre.count("X2"));
  // Under the first row (X2's bubble), above the second row's bottom (X4's bubble 6.5 mm lower, 3 mm round).
  EXPECT_LT(onX2, b.centre.at("X2").Y() - 300);
  EXPECT_GT(onX2, b.centre.at("X4").Y() - 300 - 300);
  const auto [onX4, b4] = lowestLabel(2275, "C");
  EXPECT_LT(onX4, b4.centre.at("X4").Y() - 300);  // past the half line's bubble on it
  EXPECT_LT(onX4, onX2);
}
