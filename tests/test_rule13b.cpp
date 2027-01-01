// Lane rule13b (docs/lanes/rule13b.md): the rest of 建築基準法施行規則 第1条の3 (e-Gov 325M50004000040, read 2026-12-21):
// - 表一（い）配置図「下水管、下水溝又はためますその他これらに類する施設の位置及び排出経路又は処理経路」: the rain's way
//   too (竪樋・雨水ます・雨水管・放流先), each missing one named 未入力;
// - 第1項第一号「正本に添える図書にあつては、当該図書の設計者の氏名が記載されたものに限る」: the designer on every sheet,
//   a sheet or a table written alone too;
// - 表二（一）構造詳細図「屋根ふき材…の取付け部分の構造方法」(令第39条第2項・告示109号): said, or 未入力 with its input;
// - check_drawing_set names each one missing.
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/RoofTypes.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteDrainage.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Rule13b : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  // A house 6,000 x 4,000 with a roof, on a site.
  void house() {
    ok("create_wall", {{"points", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}})}, {"thickness", 120}, {"height", 2700}});
    ok("create_roof", {{"outline", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}}}, {"kind", "gable"}, {"height", 2700}});
    const std::string site = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {9000, -3000, 0}, {9000, 7000, 0}, {-3000, 7000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
  }
  static const PermitCheck* row(const std::vector<PermitCheck>& rows, const std::string& item) {
    for (const PermitCheck& c : rows)
      if (c.item == item) return &c;
    return nullptr;
  }
  static bool noted(const draw::View& v, const std::string& part) {
    return std::any_of(v.calculationNotes.begin(), v.calculationNotes.end(), [&](const std::string& n) { return n.find(part) != std::string::npos; });
  }
  static std::string notesWith(const draw::View& v, const std::string& part) {
    for (const std::string& n : v.calculationNotes)
      if (n.find(part) != std::string::npos) return n;
    return {};
  }
  // A sheet of words (paper mm), the last ones in its title block.
  static draw::Sheet sheetOf(const std::vector<std::string>& words, const std::vector<std::string>& titleBlock = {}) {
    draw::Sheet s;
    s.scale = 1.0;
    double y = 250;
    for (const auto& [list, pen] : {std::pair{words, draw::Pen::Text}, std::pair{titleBlock, draw::Pen::TitleBlock}})
      for (const std::string& w : list) {
        draw::Item i;
        i.kind = draw::Item::Kind::Text;
        i.pen = pen;
        i.text = w;
        i.height = 3.0;
        i.points = {gp_Pnt2d(30, y)};
        y -= 6;
        s.items.push_back(i);
      }
    return s;
  }
  static void put(DrawingSet& set, const std::string& name, draw::Sheet sheet) {
    set.numbers.push_back("A-" + std::to_string(set.sheets.size()));
    set.names.push_back(name);
    set.sheets.push_back(std::move(sheet));
  }
  std::vector<DrawingSetFinding> findings(const DrawingSet& set, const std::string& about) {
    std::vector<DrawingSetFinding> out;
    for (const auto& f : checkDrawingSetContents(m.document(), set))
      if (f.kind == "statement_missing" && (f.other.find(about) != std::string::npos || f.text.find(about) != std::string::npos))
        out.push_back(f);
    return out;
  }
};
}  // namespace

// 表一（い）配置図: the rain's way from the roofs, as the sewage's: 竪樋, 雨水ます, 雨水管 and where it goes. What is not
// given is named 未入力 on the site plan and in stage 1's row.
TEST_F(Rule13b, TheSitePlanGivesTheRainsWayOrNamesWhatIsMissing) {
  house();
  EXPECT_EQ(drainagePointName("downspout"), "竪樋");
  EXPECT_TRUE(normalizeSiteDrainage(R"({"points": [{"kind": "downspout", "at": [0, 0]}], "rain_outlet": "道路側溝", "source": "x"})"));
  ok("set_site_drainage", {{"points", {{{"kind", "sewage_basin"}, {"at", {7000, 2000}}}, {{"kind", "public_basin"}, {"at", {7000, -2500}}}}},
                           {"routes", {{{"kind", "sewage"}, {"points", {{7000, 2000}, {7000, -2500}}}}}},
                           {"no_retaining_wall", true}, {"source", "架空の下水道台帳"}});
  const auto before = permitChecks(m.document(), 1);
  ASSERT_TRUE(row(before, "配置図の排水・擁壁"));
  EXPECT_EQ(row(before, "配置図の排水・擁壁")->state, "入力不足");
  for (const char* part : {"竪樋", "雨水ます", "雨水管", "雨水の放流先"})
    EXPECT_NE(row(before, "配置図の排水・擁壁")->details.find(part), std::string::npos) << part;
  {
    const auto plan = draw::makeView(m.document(), draw::sitePlanView());
    ASSERT_TRUE(plan);
    const std::string note = notesWith(*plan, "雨水の排出経路");
    EXPECT_NE(note.find("未入力"), std::string::npos) << note;
    EXPECT_NE(note.find("竪樋"), std::string::npos) << note;
  }
  ok("set_site_drainage", {{"points", {{{"kind", "sewage_basin"}, {"at", {7000, 2000}}}, {{"kind", "public_basin"}, {"at", {7000, -2500}}},
                                       {{"kind", "downspout"}, {"at", {6100, -100}}}, {{"kind", "rain_basin"}, {"at", {6500, -500}}}}},
                           {"routes", {{{"kind", "sewage"}, {"points", {{7000, 2000}, {7000, -2500}}}},
                                       {{"kind", "rain"}, {"points", {{6500, -500}, {6500, -2900}}}, {"pipe", "VUφ100"}}}},
                           {"rain_outlet", "道路側溝"}, {"no_retaining_wall", true}, {"source", "架空の下水道台帳"}});
  const auto after = permitChecks(m.document(), 1);
  EXPECT_EQ(row(after, "配置図の排水・擁壁")->state, "入力済み") << row(after, "配置図の排水・擁壁")->details;
  const auto plan = draw::makeView(m.document(), draw::sitePlanView());
  ASSERT_TRUE(plan);
  const std::string note = notesWith(*plan, "雨水の排出経路");
  EXPECT_EQ(note.find("未入力"), std::string::npos) << note;
  EXPECT_NE(note.find("道路側溝"), std::string::npos) << note;
  EXPECT_TRUE(std::any_of(plan->bracingMarks.begin(), plan->bracingMarks.end(), [](const auto& mk) { return mk.text.rfind("竪", 0) == 0; }));
}

// check_drawing_set: each statement missing named (the rain's way, the designer on a sheet, the roofing's fixing); written
// 未入力 it is a warning (the input still to come), not written at all an error.
TEST_F(Rule13b, TheCheckNamesEachMissingStatement) {
  house();
  ok("set_project_outline", {{"items", {{"form_designer_name", "Designer Taro"}}}});
  DrawingSet bare;
  put(bare, "配置図", sheetOf({"敷地境界線"}, {"設計者", "Designer Taro"}));
  put(bare, "構造詳細図（外壁・軒先の断面）", sheetOf({"外壁・屋根の構成"}, {"設計者"}));
  const auto rain = findings(bare, "雨水の排出経路");
  ASSERT_EQ(rain.size(), 1u);
  EXPECT_EQ(rain.front().severity, "error");
  const auto fixing = findings(bare, "屋根ふき材の取付け");
  ASSERT_EQ(fixing.size(), 1u);
  EXPECT_EQ(fixing.front().severity, "error");
  const auto designer = findings(bare, "設計者の氏名");
  ASSERT_EQ(designer.size(), 1u) << "the sheet without the name only";
  EXPECT_EQ(designer.front().sheet, 1u);
  EXPECT_EQ(designer.front().severity, "error");

  DrawingSet pending;
  put(pending, "配置図", sheetOf({"雨水の排出経路：雨水ます 1 → 雨水管 1（未入力：竪樋・雨水の放流先）"}, {"設計者", "Designer Taro"}));
  put(pending, "構造詳細図（外壁・軒先の断面）",
      sheetOf({"屋根ふき材の取付け", "未入力（屋根のプロパティの「屋根の構成」で選ぶと、告示109号 第1 の取付けを書きます）"}, {"Designer Taro"}));
  ASSERT_EQ(findings(pending, "雨水の排出経路").size(), 1u);
  EXPECT_EQ(findings(pending, "雨水の排出経路").front().severity, "warning");
  EXPECT_NE(findings(pending, "雨水の排出経路").front().text.find("竪樋"), std::string::npos);
  ASSERT_EQ(findings(pending, "屋根ふき材の取付け").size(), 1u);
  EXPECT_EQ(findings(pending, "屋根ふき材の取付け").front().severity, "warning");
  EXPECT_TRUE(findings(pending, "設計者の氏名").empty());

  // The site plan's note wrapped (the margin's column): the names on the next line are read too.
  DrawingSet wrapped;
  put(wrapped, "配置図", sheetOf({"注8　雨水の排出経路：雨水ます 1 → 雨水管 1（未入力：竪樋・", "　 　雨水の放流先）"}, {"Designer Taro"}));
  ASSERT_EQ(findings(wrapped, "雨水の排出経路").size(), 1u);
  EXPECT_NE(findings(wrapped, "雨水の排出経路").front().text.find("竪樋・雨水の放流先"), std::string::npos)
      << findings(wrapped, "雨水の排出経路").front().text;

  DrawingSet done;
  put(done, "配置図", sheetOf({"雨水の排出経路：竪樋 2 → 雨水ます 1 → 雨水管 1 → 放流先 道路側溝"}, {"Designer Taro"}));
  put(done, "構造詳細図（外壁・軒先の断面）", sheetOf({"屋根ふき材の取付け", "垂木・梁・桁・野地板などの構造部材に取り付ける"}, {"Designer Taro"}));
  EXPECT_TRUE(findings(done, "雨水の排出経路").empty());
  EXPECT_TRUE(findings(done, "屋根ふき材の取付け").empty());
  EXPECT_TRUE(findings(done, "設計者の氏名").empty());

  // No designer given: the input named once for the set (a warning).
  ok("set_project_outline", {{"items", {{"form_designer_name", ""}}}});
  const auto none = findings(done, "設計者の氏名");
  ASSERT_EQ(none.size(), 1u);
  EXPECT_EQ(none.front().sheet, DrawingSetFinding::kWholeSet);
  EXPECT_EQ(none.front().severity, "warning");
}

// 第1項第一号: a table written alone (export_schedule) names the designer as the set's sheets do, when no author is given.
TEST_F(Rule13b, ASheetWrittenAloneNamesTheDesigner) {
  house();
  ok("create_room", {{"at", {3000, 2000}}, {"name", "居間"}});
  ok("set_project_outline", {{"items", {{"form_designer_name", "Designer Taro"}}}});
  const std::string path = (std::filesystem::path(::testing::TempDir()) / "rule13b-rooms.dxf").string();
  ok("export_schedule", {{"replace", true}, {"table", "rooms"}, {"path", path}});
  std::ifstream in(path, std::ios::binary);
  const std::string dxf((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  EXPECT_NE(dxf.find("Designer Taro"), std::string::npos);
}

// 令第39条第2項・告示109号 第1 第3号 is of tiles only: a metal or slate roofing's notes say so with the advice that tells it
// (国住指第3120号 第1 の 2).
TEST_F(Rule13b, AMetalOrSlateRoofingCitesTheAdvice) {
  bool slate = false;
  for (const auto& t : construction::roofTypes())
    if (t.id == "slate") {
      slate = true;
      std::string all;
      for (const auto& n : t.notes) all += n;
      EXPECT_NE(all.find("国住指第3120号"), std::string::npos) << all;
    }
  EXPECT_TRUE(slate);
}
