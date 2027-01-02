// Lane sheets3 (docs/lanes/sheets3.md): the third drafting review's tables, figures and words (製図レビュー3), as rules of
// the papers for any house:
// - one figure on every paper: the 建蔽率 by one rule (N-3), the 軒の出 from the 通り芯 (N-4);
// - 「―」 where nothing applies (a unit bath's 下地・巾木, a row the 告示 has no figure for), 「未入力」 only where a value is
//   due (N-11, N-12);
// - the 延焼 note names the zone's article (S-8) and each fire option its own 屋内 side;
// - the application set without the app's asides (S-6) and without the types not used (N-13);
// - a diagram with no scale says so (N-8).
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/EnvelopeDetails.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/FireSpread.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SubmissionSet.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Sheets3 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static bool hasText(const draw::Sheet& sheet, const std::string& part) {
    return std::any_of(sheet.items.begin(), sheet.items.end(), [&](const draw::Item& i) {
      return i.kind == draw::Item::Kind::Text && i.text.find(part) != std::string::npos;
    });
  }
  static std::vector<std::string> rowOf(const draw::Table& t, const std::string& label) {
    for (const auto& r : t.rows)
      if (!r.empty() && r[0] == label) return r;
    return {};
  }
  static std::string column(const draw::Table& t, const std::vector<std::string>& row, const std::string& header) {
    const auto at = std::find(t.headers.begin(), t.headers.end(), header);
    if (at == t.headers.end() || row.size() != t.headers.size()) return "(no column " + header + ")";
    return row[static_cast<std::size_t>(at - t.headers.begin())];
  }
};
}  // namespace

// N-3: 71.21 ÷ 163.35 = 43.593…: the papers wrote 43.60 (the unrounded areas, rounded) and 43.59 (the written ones, cut).
// One rule: the written areas divided, rounded up to two decimals (never under the real ratio).
TEST_F(Sheets3, TheCoverageRatioIsOneFigureOnEveryPaper) {
  EXPECT_DOUBLE_EQ(permitRatioPercent(m.document(), 71.21e6, 163.35e6), 43.60);
  EXPECT_DOUBLE_EQ(permitRatioPercent(m.document(), 50.0e6, 100.0e6), 50.00);  // exact stays
  EXPECT_EQ(permitRatioText(43.6), "43.60 %");
  // A house on a site: the 計画概要 (and the cover, which copies its row) and the 面積の表 say the same figure.
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}}));
  ok("create_wall", {{"points", json::array({{0, 0}, {5465, 0}, {5465, 3645}, {0, 3645}, {0, 0}})}, {"thickness", 120}, {"height", 2700}});
  ok("create_slab", {{"outline", {{0, 0}, {5465, 0}, {5465, 3645}, {0, 3645}}}, {"top", 0}, {"thickness", 150}});
  ok("create_room", {{"at", {2700, 1800}}, {"name", "居間"}});
  const std::string site = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {13335, -3000, 0}, {13335, 7000, 0}, {-3000, 7000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
  ok("set_project_outline", {{"items", {{"designated_coverage", "50"}, {"designated_far", "100"}}}});
  const draw::Table areas = scheduleTable(m.document(), 2);
  const auto coverage = rowOf(areas, "建蔽率");
  ASSERT_FALSE(coverage.empty());
  const std::string inAreas = coverage.back().substr(0, coverage.back().find(" %") + 2);
  const draw::Table outline = scheduleTable(m.document(), 10);
  const auto ratios = rowOf(outline, "建蔽率／容積率（計画と指定）");
  ASSERT_GE(ratios.size(), 2u);
  EXPECT_EQ(ratios[1].substr(0, inAreas.size()), inAreas) << ratios[1] << " / " << coverage.back();
}

// N-4: the eave detail measures the 軒の出 from the line the roof bears on (the walls' 通り芯), as the elevations and the
// 種類の表 give the roof's own value; the outer face's figure beside it.
TEST_F(Sheets3, TheEaveDetailGivesTheOverhangFromTheWallLine) {
  ok("create_wall", {{"points", {{0, -3000}, {6000, -3000}, {6000, 1000}, {0, 1000}, {0, -3000}}}, {"type", "exterior_siding"}, {"height", 2700}});
  ok("create_roof", {{"outline", {{0, -3000}, {6000, -3000}, {6000, 1000}, {0, 1000}}}, {"kind", "gable"}, {"height", 2700}, {"eave", 750}});
  const auto detail = eaveDetail(m.document());
  ASSERT_TRUE(detail);
  const auto row = rowOf(detail->table, "軒の出");
  ASSERT_GE(row.size(), 2u);
  EXPECT_EQ(row[1].rfind("750（外壁の通り芯から", 0), 0u) << row[1];
  EXPECT_NE(row[1].find("外壁の外面から"), std::string::npos) << row[1];
  bool dimension = false;
  for (const auto& d : detail->view.dimensions) dimension = dimension || d.text == "軒の出 750";
  EXPECT_TRUE(dimension);
}

// N-12: a unit bath has no 下地・巾木・廻り縁 (「―」, said in the notes); 「なし」 entered reads 「―」; a room with nothing
// entered still reads 「未入力」.
TEST_F(Sheets3, AUnitBathHasNoSkirtingAndNoneReadsADash) {
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}}));
  ok("create_wall", {{"points", json::array({{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}, {0, 0}})}, {"thickness", 120}, {"height", 2700}});
  ok("create_wall", {{"points", json::array({{1820, 0}, {1820, 3640}})}, {"thickness", 120}, {"height", 2700}});
  ok("create_wall", {{"points", json::array({{3640, 0}, {3640, 3640}})}, {"thickness", 120}, {"height", 2700}});
  const std::string bath = ok("create_room", {{"at", {900, 1800}}, {"name", "浴室"}})["id"];
  const std::string toilet = ok("create_room", {{"at", {2700, 1800}}, {"name", "トイレ"}})["id"];
  const std::string hall = ok("create_room", {{"at", {4500, 1800}}, {"name", "ホール"}})["id"];
  ok("set_room_finish", {{"id", bath}, {"floor", "システムバス"}, {"wall", "システムバス"}, {"ceiling", "システムバス"}});
  ok("set_room_finish", {{"id", toilet}, {"floor", "塩ビ床材"}, {"wall", "ビニルクロス"}, {"ceiling", "ビニルクロス"}});
  ok("set_room_finish", {{"id", hall}, {"floor", "フローリング"}, {"wall", "ビニルクロス"}, {"ceiling", "ビニルクロス"}, {"skirting", "なし"}});
  const draw::Table t = scheduleTable(m.document(), 3);
  const auto bathRow = rowOf(t, "浴室");
  for (const char* c : {"床の下地", "巾木", "壁の下地", "天井の下地", "廻り縁"}) EXPECT_EQ(column(t, bathRow, c), "―") << c;
  EXPECT_EQ(column(t, rowOf(t, "トイレ"), "巾木"), "未入力");
  EXPECT_EQ(column(t, rowOf(t, "ホール"), "巾木"), "―");
  bool said = false;
  for (const std::string& n : t.notes) said = said || n.find("ユニットバス") != std::string::npos;
  EXPECT_TRUE(said);
}

// N-11: a row the 告示 has no figure for reads 「―」 in the rule and the 照合 (the second page was rows of nothing).
TEST_F(Sheets3, AFoundationRowWithNoRuleReadsADash) {
  FoundationGroundStudy study;
  study.rows.push_back({"地盤", "調査の方法", "スクリューウエイト貫入試験", "", ""});
  study.rows.push_back({"べた基礎計画", "立上りの厚さ", "150 mm", "第3項三号：120 mm 以上", "規定内"});
  const draw::Table t = foundationGroundTable(study);
  ASSERT_EQ(t.rows.size(), 2u);
  EXPECT_EQ(t.rows[0][3], "―");
  EXPECT_EQ(t.rows[0][4], "―");
  EXPECT_EQ(t.rows[1][4], "規定内");
}

// S-8: 第2条第6号 for the 延焼のおそれのある部分; 第61条 only in a 防火地域・準防火地域; 法第23条 in a 法22条区域. Each fire
// option says its own 屋内 side (not 「同上」).
TEST_F(Sheets3, TheFireSpreadNoteNamesTheZonesArticle) {
  const auto noteFor = [&](const std::string& zone) {
    ok("set_project_outline", {{"items", {{"fire_zone", zone}}}});
    const draw::Table t = fireSpreadSheetTable(m.document(), FireSpreadStudy{});
    std::string all;
    for (const auto& n : t.notes) all += n + "\n";
    return all;
  };
  const std::string law22 = noteFor("article22");
  EXPECT_NE(law22.find("第2条第6号"), std::string::npos) << law22;
  EXPECT_NE(law22.find("第23条"), std::string::npos) << law22;
  EXPECT_EQ(law22.find("第61条"), std::string::npos) << law22;
  const std::string quasi = noteFor("quasi_fire");
  EXPECT_NE(quasi.find("第61条"), std::string::npos) << quasi;
  for (const char* code : {"w_ho_board", "w_ho_cement", "w_ho_siding", "w_ho_earth"}) {
    const FireSpecOption* o = fireSpecOption(code);
    ASSERT_TRUE(o) << code;
    EXPECT_EQ(o->label.find("同上"), std::string::npos) << o->label;
  }
}

// S-6: the application set's words without the app's asides; 「接道は未評価」 stays (the owner's choice, docs/406 その 9).
TEST_F(Sheets3, TheApplicationSetHasNoAsides) {
  EXPECT_EQ(asSubmittedCalculation("壁で閉じた範囲のある階を数えた（法の階数の数え方ではありません）"), "壁で閉じた範囲のある階を数えた");
  EXPECT_EQ(asSubmittedCalculation("面積 ÷ 敷地面積（参考。緩和は見ていない）"), "面積 ÷ 敷地面積");
  EXPECT_EQ(asSubmittedCalculation("参考値内"), "範囲内");
  EXPECT_EQ(asSubmittedCalculation("採光 参考値内・換気 参考値内"), "採光 範囲内・換気 範囲内");
  EXPECT_EQ(asSubmittedCalculation("判定は工程 1・10 の行と同じ。比べただけで、適合の判断ではありません。"), "判定は工程 1・10 の行と同じ。");
  EXPECT_EQ(asSubmittedCalculation("法令上の道路・接道は未評価（地盤面は地盤面算出表）"), "法令上の道路・接道は未評価（地盤面は地盤面算出表）");
}

// N-8: a 系統図 has no scale: its caption 「縮尺なし」, its title block 「—」, not S=1:100.
TEST_F(Sheets3, ADiagramWithNoScaleSaysSo) {
  const draw::View view = plumbingSystemView(m.document(), 100);
  EXPECT_TRUE(view.notToScale);
  draw::SheetSpec spec;
  spec.scale = 100;
  const auto sheet = draw::layoutSheet(view, spec);
  ASSERT_TRUE(sheet) << sheet.error();
  EXPECT_TRUE(sheet->notToScale);
  EXPECT_TRUE(hasText(*sheet, "縮尺なし"));
  EXPECT_FALSE(hasText(*sheet, "S=1:"));
  EXPECT_FALSE(hasText(*sheet, "1:100"));
}
