// docs/lanes/struct2: A1-3 (柱頭・柱脚の表一・表二の道), A1-9 (側端部分の床面積の根拠), A7-2 (基礎伏図の床下の換気孔), in a
// file of their own (the other lanes add theirs elsewhere).
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct Struct2 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  void frame(json inputs) {
    const auto made = m.generateFrame(json{{"inputs", inputs}}.dump());
    ASSERT_TRUE(made) << made.error();
  }
  static json floor(std::string id, double weight) {
    return json{{"id", id}, {"name", id + "階"}, {"area_m2", 13.25}, {"weight_kn", weight}, {"wind_x_m2", 10},
                {"wind_y_m2", 10}, {"walls_complete", true}, {"plan", {{"x", {0, 3640}}, {"y", {0, 1820}}}}};
  }
  static json column(const json& r, const std::string& floorName, double x, double y) {
    for (const auto& c : r["columns"])
      if (c["floor"] == floorName && std::abs(c["at"][0].get<double>() - x) < 1 && std::abs(c["at"][1].get<double>() - y) < 1)
        return c;
    ADD_FAILURE() << floorName << " " << x << "," << y << " " << r.dump();
    return json();
  }
};
}  // namespace

// A1-3: 表一・表二 of 告示1460号 as read from the page pictures (2017 全文 pp.2-3): some cells, the split by the brace's
// lower end in 表一, the column 表二 has not (当該階が出隅で上階が出隅でない).
TEST_F(Struct2, JointTablesReadAsPrinted) {
  using F = construction::JointTableFrame;
  std::string why;
  const auto mark = [&](F f, bool table1, bool corner, bool upper) {
    why.clear();
    const auto i = construction::jointTableIndex(f, table1, corner, upper, why);
    return i ? std::string(construction::jointTableMark(*i)) : "none:" + why;
  };
  // 表一.
  EXPECT_EQ(mark({F::Lath}, true, true, false), "(い)");
  EXPECT_EQ(mark({F::Brace, 0}, true, true, false), "(ろ)");
  EXPECT_EQ(mark({F::Brace, 1, true}, true, true, false), "(ろ)");   // 30×90, 下部が取り付く柱, 出隅
  EXPECT_EQ(mark({F::Brace, 1, false}, true, true, false), "(に)");  // その他の柱
  EXPECT_EQ(mark({F::Brace, 2, true}, true, true, false), "(は)");
  EXPECT_EQ(mark({F::Brace, 2, false}, true, true, false), "(ほ)");
  EXPECT_EQ(mark({F::Brace, 2, false}, true, false, false), "(ろ)");
  EXPECT_EQ(mark({F::Brace, 3, false}, true, true, false), "(ほ)");  // 90×90 in the 45×90 以上 row
  EXPECT_EQ(mark({F::Board}, true, true, false), "(ほ)");
  EXPECT_EQ(mark({F::Cross, 1}, true, false, false), "(は)");
  EXPECT_EQ(mark({F::Cross, 2}, true, true, false), "(と)");
  EXPECT_EQ(mark({F::Cross, 2}, true, false, false), "(に)");
  // 表二: both 出隅 / the upper one only / neither.
  EXPECT_EQ(mark({F::Board}, false, true, true), "(ち)");
  EXPECT_EQ(mark({F::Board}, false, false, true), "(へ)");
  EXPECT_EQ(mark({F::Board}, false, false, false), "(は)");
  EXPECT_EQ(mark({F::Cross, 2}, false, true, true), "(ぬ)");
  EXPECT_EQ(mark({F::Cross, 1}, false, false, true), "(と)");
  EXPECT_EQ(mark({F::Brace, 0}, false, false, false), "(い)");
  EXPECT_EQ(mark({F::Cross, 0}, false, true, true), "(と)");
  EXPECT_EQ(mark({F::Brace, 1}, false, false, true), "(ろ)");
  EXPECT_NE(mark({F::Board}, false, true, false).find("表二の列にありません"), std::string::npos);
  // The kind of a non-brace specification.
  // (docs/lanes/rules-struct: with the entry's ratio and 別表第二 item; more in tests/test_rules_struct.cpp.)
  EXPECT_EQ(construction::jointTableSpec("構造用合板・N50/NZ50・150mm以下", "", 2.5, "").kind, F::Board);
  EXPECT_EQ(construction::jointTableSpec("木ずり片面", "", 0.5, "").kind, F::Lath);
  EXPECT_FALSE(construction::jointTableSpec("せっこうボード", "", 0.9, "").kind);
  EXPECT_EQ(construction::jointTableSpec("せっこうボード", "none", 0.9, "").kind, F::Other);
  EXPECT_EQ(construction::jointTableSpec("自社の面材", "board", 2.5, "").kind, F::Board);
}

// A1-3: beside the N value, the table way of the frame's columns: a second-storey single brace 45×90 (top storey: 表一):
// the corner column with its lower end (は), the next one with its upper end (ろ); the first-storey column under it has no
// wall of its own (—). Over 3.2 m between the 横架材 the table way cannot be used.
TEST_F(Struct2, TableWayStandsBesideTheNValue) {
  frame({{"x_bays", 4}, {"y_bays", 2}, {"braces", json::array({{{"storey", 2}, {"from", {0, 0}}, {"to", {1, 0}}}})}});
  json in{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
          {"input_basis", "計算テストの仮想入力（実建物ではない）"},
          {"floors", {floor("1", 60), floor("2", 30)}},
          {"walls", {{{"id", "w"}, {"floor", "2"}, {"direction", "X"}, {"spec", "brace_45x90"}, {"start", {0, 0}},
                      {"end", {910, 0}}, {"height_mm", 2700}, {"verified", true}}}}};
  ASSERT_TRUE(m.setWallCalculation(in.dump()));
  json r = json::parse(*construction::columnNValues(m.document()));
  const json corner = column(r, "2階", 0, 0);
  EXPECT_EQ(corner["joint"], "(は)");  // the N value as before
  EXPECT_EQ(corner["table_way"]["status"], "evaluated") << corner.dump();
  EXPECT_EQ(corner["table_way"]["table"], "表一");
  EXPECT_EQ(corner["table_way"]["mark"], "(は)");
  const json next = column(r, "2階", 910, 0);
  EXPECT_EQ(next["table_way"]["mark"], "(ろ)") << next.dump();
  EXPECT_EQ(column(r, "1階", 0, 0)["table_way"]["status"], "no_wall");
  EXPECT_EQ(r["table_joints"]["(は)"], 1);
  EXPECT_EQ(r["table_joints"]["(ろ)"], 1);
  EXPECT_NE(r["table_basis"].get<std::string>().find("3.2 m"), std::string::npos);
  // The schedule (柱頭柱脚金物算定表) has the column, and stage 7 says it.
  const auto table = doc::scheduleTable(m.document(), 15);
  ASSERT_FALSE(table.headers.empty());
  EXPECT_EQ(table.headers.back(), "告示の表による仕口（参考）");  // lane drawlabels (D-28): the column named for a reader
  bool cell = false;
  for (const auto& row : table.rows) cell = cell || row.back() == "表一(は)";
  EXPECT_TRUE(cell);
  bool stage = false;
  for (const auto& c : doc::permitBraceChecks(m.document()))
    if (c.item == "柱頭・柱脚の接合（N値計算）") stage = c.details.find("表一・表二の道") != std::string::npos;
  EXPECT_TRUE(stage);
  // Over 3.2 m: the table way is not for it (the N value still is).
  in["walls"][0]["height_mm"] = 3300;
  in["walls"][0]["bay_mm"] = 910;  // αh needs the bay over 3.2 m
  ASSERT_TRUE(m.setWallCalculation(in.dump()));
  r = json::parse(*construction::columnNValues(m.document()));
  const json high = column(r, "2階", 0, 0);
  EXPECT_EQ(high["table_way"]["status"], "not_applicable") << high.dump();
  EXPECT_EQ(high["status"], "evaluated");
  EXPECT_EQ(r["table_not_applicable"], 2);
  EXPECT_EQ(construction::jointTableCell(high.dump()), "使えない（3.2 m 超）");
}

// A1-9: each side part's floor area with its ground (the strip of the plan and the formula), on the side-part plan.
TEST_F(Struct2, SidePartsShowTheirFloorAreaGround) {
  const json in = {{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                   {"input_basis", "計算テストの仮想入力"},
                   {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 40}, {"weight_kn", 98}, {"wind_x_m2", 30},
                                {"wind_y_m2", 6}, {"walls_complete", true}, {"plan", {{"x", {0, 10000}}, {"y", {0, 4000}}}}}}},
                   {"walls", {{{"id", "a"}, {"floor", "1"}, {"direction", "X"}, {"spec", "brace_45x90"}, {"start", {0, 0}},
                               {"end", {2000, 0}}, {"height_mm", 2700}, {"verified", true}}}}};
  ok("set_wall_calculation", {{"inputs", in}});
  const json report = json::parse(*construction::checkWallQuantity(m.document()));
  std::string basis, need;
  for (const auto& row : report["quarter_balance"])
    if (row["direction"] == "X")
      for (const auto& s : row["strips"])
        if (s["side"] == "low") basis = s.value("area_basis", ""), need = s.value("required_basis", "");
  EXPECT_NE(basis.find("10.000m×1.000m=10.00m²"), std::string::npos) << basis;
  EXPECT_NE(basis.find("Y 0〜1000"), std::string::npos) << basis;
  EXPECT_NE(need.find("10.00m²×"), std::string::npos) << need;
  draw::ViewSpec spec = draw::planView(1100.0);
  spec.bracingFloor = "1";
  spec.quarterParts = true;  // lane plainframe1 (4): the 四分割図
  spec.paperScale = 100;
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  int notes = 0;
  for (const auto& n : view->calculationNotes) notes += n.find("四分割 X 図の下側の側端部分：床面積 10.000m×1.000m=10.00m²") != std::string::npos;
  EXPECT_EQ(notes, 1);
}

// A7-2: on the 基礎・土台伏図 the underfloor vents of the specifications, along the outer sills no farther apart than the
// spacing and clear of the columns, with their legend row;
// with 基礎パッキン, a note and no vents.
TEST_F(Struct2, FoundationPlanMarksTheUnderfloorVents) {
  frame({{"x_bays", 4}, {"y_bays", 2}});
  const auto centres = [&](const draw::View& v) {
    const double paper = v.spec.paperScale > 0 ? v.spec.paperScale : 100.0;
    std::vector<gp_Pnt2d> out;
    for (const auto& i : v.items)
      if (i.kind == draw::Item::Kind::Polyline && i.closed && i.points.size() == 4) {
        const double a = i.points[0].Distance(i.points[1]), b = i.points[1].Distance(i.points[2]);
        if (std::abs(a - 3.0 * paper) < 1e-6 && std::abs(b - 1.2 * paper) < 1e-6)
          out.push_back(gp_Pnt2d((i.points[0].X() + i.points[2].X()) / 2, (i.points[0].Y() + i.points[2].Y()) / 2));
      }
    return out;
  };
  const auto boxes = [&](const draw::View& v) { return static_cast<int>(centres(v).size()); };
  const auto plan = [&] {
    const auto spec = draw::framingView(m.document(), "foundation");
    EXPECT_TRUE(spec);
    const auto view = draw::makeView(m.document(), *spec);
    EXPECT_TRUE(view) << view.error();
    return *view;
  };
  EXPECT_EQ(boxes(plan()), 0);  // no input, no vents
  ok("set_structural_specs", {{"underfloor_vent", "vents"}, {"vent_spacing_mm", 2000}, {"vent_area_cm2", 300},
                              {"rodent_guard", true}, {"source", "架空の仕様書"}});
  const draw::View withVents = plan();
  // Along the south sill (y = 0, the columns every 910): no two vents more than 2000 apart, none on a column.
  std::vector<double> south;
  for (const auto& c : centres(withVents))
    if (std::abs(c.Y()) < 8.0) south.push_back(c.X());
  std::sort(south.begin(), south.end());
  ASSERT_GE(south.size(), 2u) << boxes(withVents);
  EXPECT_LE(south.front() + 52.5, 2000.0);
  EXPECT_LE(3640 + 52.5 - south.back(), 2000.0);
  for (std::size_t k = 0; k + 1 < south.size(); ++k) EXPECT_LE(south[k + 1] - south[k], 2000.0 + 1e-6);
  for (const double x : south) {
    const double column = std::round(x / 910.0) * 910.0;
    EXPECT_GE(std::abs(x - column), 150.0) << x;
  }
  EXPECT_GE(boxes(withVents), 6);
  const auto sheet = draw::layoutSheet(withVents, {});
  ASSERT_TRUE(sheet);
  bool legend = false;
  for (const auto& i : sheet->items) legend = legend || i.text.rfind("床下の換気孔　換気孔 2000 mm ごと", 0) == 0;
  EXPECT_TRUE(legend);
  ok("set_structural_specs", {{"underfloor_vent", "packing"}, {"packing_cm2_per_m", 75}, {"rodent_guard", true},
                              {"source", "架空の仕様書"}});
  const draw::View packed = plan();
  EXPECT_EQ(boxes(packed), 0);
  bool note = false;
  for (const auto& n : packed.calculationNotes) note = note || n.find("基礎パッキン") != std::string::npos;
  EXPECT_TRUE(note);
}
