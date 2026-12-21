// Lane colsize (docs/406 その 19, docs/lanes/colsize.md): the 柱の小径 (令第43条第1項) by 平成12年建設省告示第1349号
// 第一第2項 (柱が負担する荷重の実況に応じた計算), 国住指第147号's buckling formula with the person's Ae and Fc; Fc from a
// row of 告示1452号, an own value with its source, or the 構造材料 they gave.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {

bool anyHas(const std::vector<std::string>& lines, const std::string& part) {
  return std::any_of(lines.begin(), lines.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; });
}

// The 熊本県 作成例 添付2 表計算ツール (ver1.3) 2-1: すぎ 無等級 Fc 17.7, Ae 5 m², 外周柱の Wd.
TEST(ColumnBuckling, AgreesWithTheKumamotoSheet) {
  int range = 0;
  // 1 階：l 2,936、Wd 4,628 → 104.5 (the sheet rounds it up to 105). The middle formula.
  EXPECT_NEAR(bucklingDiameterMm(2936, 4628, 5, 17.7, &range), 104.5, 0.05);
  EXPECT_EQ(range, 2);
  // 2 階：l 2,745、Wd 1,627 → 78.4 (79). The long-column formula (de/l < 1/28.87).
  EXPECT_NEAR(bucklingDiameterMm(2745, 1627, 5, 17.7, &range), 78.4, 0.05);
  EXPECT_EQ(range, 3);
  // A short, heavily loaded column: de = u = √(Wd·Ae / (1.1/3·Fc)).
  const double u = std::sqrt(20000.0 * 10 / (1.1 / 3 * 17.7));
  EXPECT_NEAR(bucklingDiameterMm(500, 20000, 10, 17.7, &range), u, 1e-9);
  EXPECT_EQ(range, 1);
}

TEST(ColumnBuckling, TheThreeFormulasMeetAtTheirBoundaries) {
  // Where u = l/8.66 and u = l/52.70 the formulas on the two sides give (nearly) the same de.
  const double l = 3000, fc = 17.7, ae = 1;
  const auto wdFor = [&](double u) { return u * u * (1.1 / 3 * fc) / ae; };
  for (const double u : {l / 8.66, l / 52.70}) {
    const double below = bucklingDiameterMm(l, wdFor(u * 0.9999), ae, fc), above = bucklingDiameterMm(l, wdFor(u * 1.0001), ae, fc);
    EXPECT_NEAR(below, above, 0.01 * above) << u;
  }
  // de grows with the load.
  double last = 0;
  for (double wd = 200; wd < 40000; wd *= 1.3) {
    const double de = bucklingDiameterMm(l, wd, 3, fc);
    EXPECT_GT(de, last);
    last = de;
  }
}

TEST(ColumnBuckling, FcOfTheNotice1452Rows) {
  ASSERT_TRUE(timberStrengthRow("ungraded/sugi"));
  EXPECT_DOUBLE_EQ(timberStrengthRow("ungraded/sugi")->fc, 17.7);
  EXPECT_DOUBLE_EQ(timberStrengthRow("ungraded/hinoki")->fc, 20.7);
  EXPECT_DOUBLE_EQ(timberStrengthRow("ungraded/matsu")->fc, 22.2);
  EXPECT_DOUBLE_EQ(timberStrengthRow("visual/sugi/ko1")->fc, 21.6);
  EXPECT_DOUBLE_EQ(timberStrengthRow("visual/hinoki/otsu3")->fc, 23.4);
  EXPECT_DOUBLE_EQ(timberStrengthRow("machine/sugi/E70")->fc, 23.4);
  EXPECT_DOUBLE_EQ(timberStrengthRow("machine/hinoki/E150")->fc, 44.4);
  for (const auto& r : timberStrengthRows())
    if (r.kind != "集成材") EXPECT_GT(r.fc, 0.0) << r.id;  // lane wood1: 集成材 rows carry E only (告示1024号 not read)
}

TEST(ColumnBuckling, RowFromTheStructuralMaterials) {
  EXPECT_EQ(timberRowFromMaterial("すぎ", "無等級"), "ungraded/sugi");
  EXPECT_EQ(timberRowFromMaterial("べいすぎ", "無等級材"), "ungraded/sugi");
  EXPECT_EQ(timberRowFromMaterial("ひのき", "甲種構造材 一級"), "visual/hinoki/ko1");
  EXPECT_EQ(timberRowFromMaterial("ひのき", "甲種一級"), "visual/hinoki/ko1");
  EXPECT_EQ(timberRowFromMaterial("すぎ", "E70"), "machine/sugi/E70");
  EXPECT_EQ(timberRowFromMaterial("とどまつ", "乙種構造材 二級"), "visual/ezomatsu_todomatsu/otsu2");
  // Nothing guessed: a name the notice does not use, a grade not given, a product name.
  EXPECT_EQ(timberRowFromMaterial("杉", "無等級"), "");
  EXPECT_EQ(timberRowFromMaterial("すぎ", ""), "");
  EXPECT_EQ(timberRowFromMaterial("構造用集成材", "E105-F300"), "");
}

// A house unlike 例題H: 7,280 × 5,460, 120 角 columns, the second storey 3,100 up and its columns 2,800 long.
struct ColsizeHouse : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json call(const std::string& command, const json& args) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  void column(double x, double y, double z0, double z1, double side) {
    Modeler::MemberSpec c;
    c.start = {x, y, z0};
    c.end = {x, y, z1};
    c.section.width = c.section.depth = side;
    c.up = gp::DX();
    c.role = "column";
    c.materialClass = "timber";
    ASSERT_TRUE(m.createMember(c));
  }
  json inputs() const {
    return {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "確認用"},
            {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 39.7}, {"lw_cm_m2", 29}, {"lw_source", "早見表"},
                         {"wd_n_m2", 6200}, {"wd_source", "荷重の計算書（テスト）"}},
                        {{"id", "2"}, {"name", "2階"}, {"area_m2", 39.7}, {"lw_cm_m2", 15}, {"lw_source", "早見表"},
                         {"wd_n_m2", 2100}, {"wd_source", "荷重の計算書（テスト）"}}}},
            {"walls", json::array()}};
  }
  void build() {
    ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 3100}}}}});
    for (const double x : {0.0, 7280.0})
      for (const double y : {0.0, 5460.0}) {
        column(x, y, 0, 3000, 120);
        column(x, y, 3100, 5900, 120);
      }
  }
};

TEST_F(ColsizeHouse, FirstWayStaysTheDefault) {
  build();
  ok("set_wall_calculation", {{"inputs", inputs()}});
  const auto rows = columnRows(m.document());
  ASSERT_FALSE(rows.empty());
  for (const auto& r : rows) {
    EXPECT_EQ(r.route, "notice");
    ASSERT_TRUE(r.requiredMm);
    EXPECT_NEAR(*r.requiredMm, 0.027 * r.distanceMm + 22.5 * *r.wdNm2 / r.distanceMm, 1e-9);
  }
  const auto table = columnTable(rows, columnSizeRouteOf(m.document()));
  EXPECT_EQ(table.headers[9], "必要な小径 (mm)");
  EXPECT_FALSE(anyHas(table.notes, "第2項"));
}

TEST_F(ColsizeHouse, SecondWayWithAeAndAFcRow) {
  build();
  json in = inputs();
  in["column_size"] = {{"route", "actual_load"}, {"ae_m2", 3.3}, {"ae_source", "2階床伏図の負担範囲（テスト）"}, {"fc_row", "visual/hinoki/ko2"}};
  ok("set_wall_calculation", {{"inputs", in}});
  const auto route = columnSizeRouteOf(m.document());
  EXPECT_EQ(route.route, "actual_load");
  ASSERT_TRUE(route.aeM2 && route.fcNmm2);
  EXPECT_DOUBLE_EQ(*route.fcNmm2, 27.0);
  EXPECT_FALSE(route.fcFromMaterials);
  const auto rows = columnRows(m.document());
  ASSERT_FALSE(rows.empty());
  for (const auto& r : rows) {
    ASSERT_TRUE(r.requiredMm) << r.storey;
    EXPECT_NEAR(*r.requiredMm, bucklingDiameterMm(r.distanceMm, *r.wdNm2, 3.3, 27.0), 1e-9);
    EXPECT_GT(r.bucklingRange, 0);
  }
  const auto table = columnTable(rows, route);
  EXPECT_EQ(table.headers[9], "必要な小径 (mm)（第2項 座屈式）");
  EXPECT_TRUE(anyHas(table.notes, "第一第2項"));
  EXPECT_TRUE(anyHas(table.notes, "2階床伏図の負担範囲（テスト）"));
  EXPECT_TRUE(anyHas(table.notes, "ひのき 甲種構造材 二級（Fc 27.0）"));
  EXPECT_TRUE(anyHas(table.notes, "判断は入力した人"));
  EXPECT_TRUE(anyHas(table.notes, "国住指第147号"));
  // Stage 7 says the way, Ae and Fc.
  bool found = false;
  for (const auto& c : permitBraceChecks(m.document()))
    if (c.item == "柱の小径（令第43条第1項）") {
      found = true;
      EXPECT_NE(c.details.find("第2項"), std::string::npos) << c.details;
      EXPECT_NE(c.details.find("Ae 3.3 m²"), std::string::npos) << c.details;
      EXPECT_NE(c.details.find("Fc 27.0 N/mm²"), std::string::npos) << c.details;
    }
  EXPECT_TRUE(found);
  // The AI reads it back.
  const json back = ok("column_table", json::object());
  EXPECT_EQ(back["column_size"]["route"], "actual_load");
  EXPECT_DOUBLE_EQ(back["column_size"]["ae_m2"].get<double>(), 3.3);
  EXPECT_EQ(back["column_size"]["fc_row"], "visual/hinoki/ko2");
}

TEST_F(ColsizeHouse, FcFromTheStructuralMaterialsAndMissingAe) {
  build();
  ok("set_structural_materials", {{"items", {{{"role", "default"}, {"material", "すぎ"}, {"grade", "無等級"}, {"source", "仕様書"}}}}});
  json in = inputs();
  in["column_size"] = {{"route", "actual_load"}};
  ok("set_wall_calculation", {{"inputs", in}});
  const auto route = columnSizeRouteOf(m.document());
  ASSERT_TRUE(route.fcNmm2);
  EXPECT_DOUBLE_EQ(*route.fcNmm2, 17.7);
  EXPECT_TRUE(route.fcFromMaterials);
  EXPECT_NE(route.fcSource.find("構造材料の入力（全般：すぎ 無等級）"), std::string::npos) << route.fcSource;
  // No Ae: nothing is guessed, the rows are 未入力 and the notes say what to give.
  const auto rows = columnRows(m.document());
  for (const auto& r : rows) EXPECT_FALSE(r.requiredMm);
  const auto table = columnTable(rows, route);
  for (const auto& row : table.rows) EXPECT_EQ(row.back(), "未入力");
  EXPECT_TRUE(anyHas(table.notes, "Ae が要ります"));
  for (const auto& c : permitBraceChecks(m.document()))
    if (c.item == "柱の小径（令第43条第1項）") {
      EXPECT_EQ(c.state, "未入力");
      EXPECT_NE(c.details.find("荷重負担面積 Ae"), std::string::npos) << c.details;
    }
  // An own Fc wins over the materials.
  in["column_size"] = {{"route", "actual_load"}, {"ae_m2", 4}, {"ae_source", "負担範囲"}, {"fc_n_mm2", 25.2}, {"fc_source", "集成材の認定書（テスト）"}};
  ok("set_wall_calculation", {{"inputs", in}});
  EXPECT_DOUBLE_EQ(*columnSizeRouteOf(m.document()).fcNmm2, 25.2);
  EXPECT_FALSE(columnSizeRouteOf(m.document()).fcFromMaterials);
}

TEST_F(ColsizeHouse, InputsAreChecked) {
  json in = inputs();
  const auto refused = [&](const json& columnSize) {
    json bad = in;
    bad["column_size"] = columnSize;
    return !call("set_wall_calculation", {{"inputs", bad}}).value("ok", true);
  };
  EXPECT_TRUE(refused({{"route", "other"}}));
  EXPECT_TRUE(refused({{"route", "actual_load"}, {"ae_m2", 5}}));                          // Ae without its source
  EXPECT_TRUE(refused({{"route", "actual_load"}, {"fc_n_mm2", 17.7}}));                    // Fc without its source
  EXPECT_TRUE(refused({{"route", "actual_load"}, {"fc_row", "ungraded/cedar"}}));          // not a row of the notice
  EXPECT_TRUE(refused({{"route", "actual_load"}, {"ae_m2", -1}, {"ae_source", "x"}}));
  EXPECT_TRUE(refused({{"route", "actual_load"}, {"unknown", 1}}));
  EXPECT_TRUE(refused({{"route", "actual_load"}, {"fc_row", "ungraded/sugi"}, {"fc_n_mm2", 17.7}, {"fc_source", "x"}}));
  in["column_size"] = {{"route", "actual_load"}, {"ae_m2", 5}, {"ae_source", "前提"}, {"fc_row", "ungraded/sugi"}};
  ok("set_wall_calculation", {{"inputs", in}});
  // Kept as given (the wall calculation's inputs are saved with the model).
  const json saved = json::parse(m.document().settings().wallCalculation);
  EXPECT_EQ(saved["column_size"]["fc_row"], "ungraded/sugi");
}

}  // namespace
