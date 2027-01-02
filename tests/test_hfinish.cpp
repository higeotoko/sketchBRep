// Lane hfinish (docs/406 その 11, docs/438): the drawing set's scale per sheet (the site plan 1:200), the cover, the member
// marks' table, the road side's length on the site plan, the 柱の小径's Wd given as it is, the rooms on the air's way in
// the whole house's ventilation table.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/SheetParts.h"
#include "sbr/doc/SheetScales.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {

struct House : testing::Test {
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
  json walls;
  void build() {
    ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 3000}}}}});
    walls = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}})["ids"];
    ok("create_room", {{"at", {2000, 3000}}, {"name", "居間"}});
    const std::string site = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {14000, -2000, 0}, {14000, 10000, 0}, {-2000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "確認用"}});
    ok("set_project_outline", {{"items", {{"project_name", "縮尺の家"}, {"client", "確認 花子"}, {"address", "横浜市青葉区架空町1番"}}}});
  }
  std::size_t index(const DrawingSet& set, const std::string& part) {
    for (std::size_t i = 0; i < set.names.size(); ++i)
      if (set.names[i].find(part) != std::string::npos) return i;
    return set.names.size();
  }
};

bool hasText(const draw::Sheet& sheet, const std::string& part) {
  return std::any_of(sheet.items.begin(), sheet.items.end(),
                     [&](const draw::Item& i) { return i.kind == draw::Item::Kind::Text && i.text.find(part) != std::string::npos; });
}

}  // namespace

TEST_F(House, SitePlanAtTwoHundredAndScalesChosenPerSheet) {
  build();
  auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  const std::size_t site = index(*set, "配置図");
  ASSERT_LT(site, set->names.size());
  EXPECT_EQ(set->sheets[site].scale, 100.0);  // lane draftfix2 (A-8): the largest that fits (it was 1:200, docs/406 その 11 の 1)
  const std::size_t plan = index(*set, "1FL 平面図");
  ASSERT_LT(plan, set->names.size());
  EXPECT_EQ(set->sheets[plan].scale, 100.0);
  // The list writes each sheet's scale.
  const std::size_t list = index(*set, "図面リスト");
  ASSERT_LT(list, set->names.size());
  EXPECT_TRUE(hasText(set->sheets[list], "1:100"));

  // Chosen by kind and by a sheet's name (one undo step each), read back.
  json now = ok("set_sheet_scales", {{"scales", {{"site", 300}, {"elevation", 50}, {"1FL 平面図", 50}}}});
  const auto kind = [&](const std::string& key) {
    for (const auto& k : now.at("kinds"))
      if (k.at("key") == key) return k;
    return json();
  };
  EXPECT_EQ(kind("site").at("scale"), 300);
  EXPECT_TRUE(kind("elevation").at("given").get<bool>());
  EXPECT_FALSE(kind("plan").at("given").get<bool>());
  EXPECT_EQ(now.at("sheets").at("1FL 平面図"), 50);
  set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set);
  EXPECT_EQ(set->sheets[index(*set, "配置図")].scale, 300.0);
  EXPECT_EQ(set->sheets[index(*set, "1FL 平面図")].scale, 50.0);  // the sheet's own choice
  EXPECT_EQ(set->sheets[index(*set, "南立面図")].scale, 50.0);     // its kind's
  EXPECT_EQ(set->sheets[index(*set, "A-A 断面図")].scale, 100.0);  // not chosen: the set's
  // Not a scale on offer, not an object: refused, nothing changes.
  EXPECT_FALSE(call("set_sheet_scales", {{"scales", {{"site", 175}}}}).value("ok", true));
  EXPECT_FALSE(call("set_sheet_scales", {{"scales", 200}}).value("ok", true));
  EXPECT_EQ(ok("sheet_scales", json::object()).at("sheets").at("1FL 平面図"), 50);
  // null: back to the default; default: all back.
  ok("set_sheet_scales", {{"scales", {{"site", nullptr}}}});
  EXPECT_EQ(sheetScaleFor(sheetScalesOf(m.document()), "site", "", 100.0), 100.0);
  ok("set_sheet_scales", {{"default", true}});
  EXPECT_TRUE(sheetScalesOf(m.document()).empty());
  // Undo brings the choices back.
  ASSERT_TRUE(m.undo());
  EXPECT_FALSE(sheetScalesOf(m.document()).empty());
}

TEST_F(House, SheetScalesAreSavedWithTheProject) {
  build();
  ok("set_sheet_scales", {{"scales", {{"elevation", 50}}}});
  const std::string text = serializeDocument(m.document());
  Document read;
  const Status loaded = deserializeDocument(text, read);
  ASSERT_TRUE(loaded.ok()) << loaded.message();
  EXPECT_EQ(sheetScaleFor(sheetScalesOf(read), "elevation", "", 100.0), 50.0);
}

TEST_F(House, TooSmallAScaleIsPutAtTheNextAndTheSheetSaysSo) {
  build();
  ok("set_sheet_scales", {{"scales", {{"site", 20}}}});
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set);
  const auto& sheet = set->sheets[index(*set, "配置図")];
  EXPECT_GT(sheet.scale, 20.0);
  EXPECT_TRUE(std::any_of(sheet.notes.begin(), sheet.notes.end(), [](const std::string& n) {
    return n.find("1:20 では") != std::string::npos && n.find("図面一式の縮尺") != std::string::npos;
  }));
}

TEST_F(House, CoverFirstWithThePurposeAndLegend) {
  build();
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set);
  EXPECT_EQ(set->numbers.front(), "A-00");
  EXPECT_EQ(set->names.front(), "表紙");
  EXPECT_EQ(set->names[1], "図面リスト");
  const draw::Sheet& cover = set->sheets.front();
  EXPECT_TRUE(hasText(cover, "縮尺の家"));
  EXPECT_TRUE(hasText(cover, "確認 花子"));
  EXPECT_TRUE(hasText(cover, "横浜市青葉区架空町1番"));
  EXPECT_TRUE(hasText(cover, "目的："));
  EXPECT_TRUE(hasText(cover, "凡例"));
  EXPECT_TRUE(hasText(cover, "全 " + std::to_string(set->sheets.size()) + " 枚"));
  // The list names the cover and no longer carries the purpose.
  EXPECT_TRUE(hasText(set->sheets[1], "表紙"));
  EXPECT_FALSE(hasText(set->sheets[1], "目的："));
  // Nothing on the cover runs off its paper or onto other words.
  for (const auto& f : draw::checkSheet(cover, 50)) ADD_FAILURE() << f.kind << " " << f.text;
}

TEST_F(House, RoadSideLengthDrawnInsideTheSite) {
  build();
  ok("set_site_road", {{"start", {-2000, -2000, 0}}, {"end", {14000, -2000, 0}}, {"source", "道路台帳"}, {"width_m", 6}});
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set);
  const auto& sheet = set->sheets[index(*set, "配置図")];
  EXPECT_TRUE(hasText(sheet, "16,000"));
  for (const auto& f : draw::checkSheet(sheet, 50))
    if (f.text.find("16,000") != std::string::npos || f.other.find("16,000") != std::string::npos) ADD_FAILURE() << f.kind << " " << f.text << " / " << f.other;
}

TEST_F(House, WdGivenAsItIs) {
  json inputs = {{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "確認用"},
                 {"floors", {{{"id", "1F"}, {"name", "1階"}, {"area_m2", 50}, {"lw_cm_m2", 33}, {"lw_source", "早見表"},
                              {"wd_n_m2", 1800}, {"wd_source", "荷重の計算書"}}}},
                 {"walls", json::array()}};
  // Wd without where it is from: refused.
  json without = inputs;
  without["floors"][0].erase("wd_source");
  EXPECT_FALSE(call("set_wall_calculation", {{"inputs", without}}).value("ok", true));
  ok("set_wall_calculation", {{"inputs", inputs}});
  // A column 105 × 105, 2,700 between its beams, on the first storey.
  ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
  Modeler::MemberSpec column;
  column.start = {0, 0, 0};
  column.end = {0, 0, 2700};
  column.section.width = column.section.depth = 105;
  column.up = gp::DX();
  column.role = "column";
  column.materialClass = "timber";
  ASSERT_TRUE(m.createMember(column));
  const auto rows = columnRows(m.document());
  ASSERT_FALSE(rows.empty());
  ASSERT_TRUE(rows.front().wdNm2);
  EXPECT_DOUBLE_EQ(*rows.front().wdNm2, 1800.0);
  EXPECT_EQ(rows.front().wdSource, "荷重の計算書");
  ASSERT_TRUE(rows.front().requiredMm);
  EXPECT_NEAR(*rows.front().requiredMm, 0.027 * 2700 + 22.5 * 1800 / 2700, 1e-6);
  const draw::Table table = columnTable(rows);
  EXPECT_NE(table.rows.front()[8].find("（入力）"), std::string::npos);
  EXPECT_TRUE(std::any_of(table.notes.begin(), table.notes.end(), [](const std::string& n) { return n.find("荷重の計算書") != std::string::npos; }));
}

TEST(MemberMarks, SymbolsAndTheirTable) {
  draw::View view;
  view.spec.title = "小屋伏図";
  view.members = {{gp_Pnt2d(0, 0), "B01 120×240"}, {gp_Pnt2d(10, 0), "B02 120×180"}, {gp_Pnt2d(20, 0), "R05 ほか 45×60 @448"},
                  {gp_Pnt2d(30, 0), "J01 45×60 @455"}, {gp_Pnt2d(40, 0), "B10 105×105"}};
  const draw::Table t = memberMarkTable(view);
  EXPECT_EQ(t.title, "部材符号表（小屋伏図）");
  ASSERT_EQ(t.rows.size(), 5u);
  EXPECT_EQ(t.rows[0][0], "B01");
  EXPECT_EQ(t.rows[1][0], "B02");
  EXPECT_EQ(t.rows[2][0], "B10");  // by number, not as text
  EXPECT_EQ(t.rows[3][0], "J01");
  // lane drawlabels (D-19): 符号・名称・断面・樹種等・間隔 (the pitch in a column of its own)
  EXPECT_EQ(t.rows[3][2], "45×60");
  EXPECT_EQ(t.rows[3][7], "@455");  // lane structdraw (C-2): 符号・名称・断面・長さ・本数・樹種等・等級・間隔
  EXPECT_EQ(t.rows[4][0], "R05ほか");
  EXPECT_EQ(view.members[0].text, "B01");
  EXPECT_EQ(view.members[2].text, "R05ほか");
}
