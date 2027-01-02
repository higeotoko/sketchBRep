// Lane readfix (docs/lanes/readfix.md): the permit set's sheets a person could not read or follow (例題H の紙の見直し): a wide
// table's rows whole on one sheet, the sheets pointed at in the set, no words of the program, the 1階床伏図 to its outer
// sills, the 横架材の検討表 by its missing inputs, places by the grid's names.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <regex>
#include <set>
#include <sstream>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SubmissionSet.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
json lookup(const json& saved, const std::string& path) {
  std::stringstream in(path);
  std::string part;
  std::getline(in, part, '.');
  json v = saved.at(part);
  while (std::getline(in, part, '.')) v = v.is_array() ? json(v.at(std::stoul(part))) : json(v.at(part));
  return v;
}
json substitute(const json& v, const json& saved) {
  if (v.is_string() && !v.get<std::string>().empty() && v.get<std::string>()[0] == '$') return lookup(saved, v.get<std::string>().substr(1));
  if (v.is_array()) {
    json out = json::array();
    for (const auto& x : v) out.push_back(substitute(x, saved));
    return out;
  }
  if (v.is_object()) {
    json out = json::object();
    for (const auto& [k, x] : v.items()) out[k] = substitute(x, saved);
    return out;
  }
  return v;
}
// An example house as its script makes it (as test_persona5.cpp).
void example(doc::Modeler& m, const std::string& name) {
  static const std::set<std::string> skippedNames = {"save", "save_copy", "open", "select", "set_view", "preview", "permit_checks",
                                                     "check_drawing_set", "check_frame", "check_structure", "check_foundation",
                                                     "check_wall_quantity", "column_n_values", "take_off", "area_table"};
  std::ifstream file(std::filesystem::path(SBR_SOURCE_DIR) / "tools" / "examples" / ("example_" + name + "_calls.json"), std::ios::binary);
  ASSERT_TRUE(file);
  const json calls = json::parse(file);
  api::CommandApi api(m);
  json saved = json::object();
  for (const auto& c : calls) {
    const std::string tool = c.at("tool");
    bool skip = skippedNames.count(tool) > 0;
    for (const char* p : {"ui_", "export_", "capture_", "render_", "send_"}) skip = skip || tool.rfind(p, 0) == 0;
    if (skip) continue;
    json args;
    try {
      args = substitute(c.value("args", json::object()), saved);
    } catch (const std::exception&) {
      continue;
    }
    const json r = json::parse(api.execute(json{{"command", tool}, {"args", args}}.dump()));
    if (r.value("ok", false) && c.contains("save")) saved[c.at("save").get<std::string>()] = r.value("result", json());
  }
}

bool has(const std::string& text, const std::string& w) { return text.find(w) != std::string::npos; }

// The words of a sheet, those on several lines as one (as the reader reads a cell).
std::vector<draw::Item> words(const draw::Sheet& sheet) {
  std::vector<draw::Item> out;
  for (const draw::Item& i : sheet.items) {
    if (i.kind != draw::Item::Kind::Text || i.points.empty()) continue;
    if (i.labelLine > 0 && !out.empty()) out.back().text += i.text;
    else out.push_back(i);
  }
  return out;
}

draw::Table wide(int rows) {
  draw::Table t;
  t.title = "試しの表";
  t.headers = {"区分", "符号", "内容", "理由", "詳しくは"};
  for (int r = 0; r < rows; ++r)
    t.rows.push_back({"横架材", "B" + std::to_string(r + 1),
                      "梁 120×240 を柱と柱の間に架け渡し、両端を羽子板ボルトで留める。受け材は同じ高さで突き付け、継手は柱の芯から 150 mm の所。",
                      "屋根の重さ：屋根ふき材に当たる令第84条の行が決まっていないので、まだ計算していない。決まれば同じ式で計算し直す。",
                      "構造詳細図（仕様）・使用構造材料一覧表"});
  return t;
}
}  // namespace

// 1. A table wider than the paper: its rows whole on one sheet, the long cells in lines; every word there, once.
TEST(Readfix, WideTableKeepsItsRowsWhole) {
  draw::SheetSpec spec;
  spec.paper = "A3";
  const draw::Table t = wide(30);
  const auto pages = draw::fitTable(t, spec);
  ASSERT_GT(pages.size(), 1u);
  std::size_t rows = 0;
  for (const draw::Table& p : pages) {
    EXPECT_EQ(p.headers, t.headers);
    for (const auto& row : p.rows) {
      ASSERT_LT(rows, t.rows.size());
      for (std::size_t c = 0; c < row.size(); ++c) {
        std::string whole = row[c];
        whole.erase(std::remove(whole.begin(), whole.end(), '\n'), whole.end());
        EXPECT_EQ(whole, t.rows[rows][c]);
      }
      ++rows;
    }
    const auto sheet = draw::tableSheet(p, spec);
    ASSERT_TRUE(sheet);
    EXPECT_FALSE(sheet->overflows) << p.title;
    // each row's rules stand clear of its words: no line of a cell over the row's rule
    std::vector<double> rules;
    for (const auto& i : sheet->items)
      if (i.kind == draw::Item::Kind::Line && i.points.size() == 2 && std::abs(i.points[0].Y() - i.points[1].Y()) < 1e-9) rules.push_back(i.points[0].Y());
    for (const auto& i : sheet->items)
      if (i.kind == draw::Item::Kind::Text && i.height == 3.0)
        for (double y : rules) EXPECT_GT(std::abs(i.points[0].Y() - y), 1.5 * sheet->scale) << i.text;
  }
  EXPECT_EQ(rows, t.rows.size());
}

// A table that fits is as it was; one of many narrow columns is still split by them, its key columns on every page.
TEST(Readfix, TableThatFitsIsNotTouchedAndManyColumnsRepeatTheirKeys) {
  draw::SheetSpec spec;
  spec.paper = "A3";
  draw::Table small;
  small.title = "小さい表";
  small.headers = {"符号", "幅"};
  small.rows = {{"AW1", "1650"}};
  const auto same = draw::fitTable(small, spec);
  ASSERT_EQ(same.size(), 1u);
  EXPECT_EQ(same[0].rows, small.rows);
  draw::Table many;
  many.title = "列の多い表";
  many.keyColumns = 2;
  many.headers = {"階", "符号"};
  many.rows = {{"1階", "B1"}};
  for (int c = 0; c < 24; ++c) {
    many.headers.push_back("項目" + std::to_string(c));
    many.rows[0].push_back("1234567890");
  }
  const auto pages = draw::fitTable(many, spec);
  ASSERT_GT(pages.size(), 1u);
  for (const auto& p : pages) {
    EXPECT_EQ(p.headers[0], "階");
    EXPECT_EQ(p.headers[1], "符号");
    EXPECT_EQ(p.rows[0][1], "B1");
  }
}

// What stays to decide counts a cell of several lines once, and a statement broken over lines is read whole.
TEST(Readfix, WordsOnSeveralLinesAreReadWhole) {
  draw::Table t = wide(3);
  t.rows[1][3] = "未入力（屋根ふき材の種類と、そのふき方・下地の材料が決まっていないので、重さの行を選べない）";
  t.rows[1][3] += "（根拠：令第84条の表の屋根の欄にある行のどれに当たるか、設計者が選ぶ）";
  draw::SheetSpec spec;
  spec.paper = "A3";
  const auto pages = draw::fitTable(t, spec);
  ASSERT_EQ(pages.size(), 1u);
  const auto sheet = draw::tableSheet(pages[0], spec);
  ASSERT_TRUE(sheet);
  bool whole = false;
  for (const auto& w : draw::wholeWords(*sheet)) whole = whole || w.text == t.rows[1][3];
  EXPECT_TRUE(whole);
  EXPECT_EQ(doc::unfinishedWords(*sheet), (std::pair<int, int>{1, 0}));
}

// 3. Where in the program a value is put in is not of the application's papers.
TEST(Readfix, SubmittedWordsLeaveOutTheProgramsPlaces) {
  EXPECT_EQ(doc::asSubmittedCalculation("未入力：値をまだ入れていない（室のプロパティで入れる）。"), "未入力：値をまだ入れていない。");
  EXPECT_EQ(doc::asSubmittedCalculation("区分が未入力の行が 3 行あります（申請 › 構造・材料の入力... の「内装材の区分」で入れます）。"), "区分が未入力の行が 3 行あります。");
  EXPECT_EQ(doc::asSubmittedCalculation("柱（120×120）は通し柱"), "柱（120×120）は通し柱");
  // lane reviewfix1 (review10 §2 の 10・14): the menus written with 「▸」 too
  EXPECT_EQ(doc::asSubmittedCalculation("水道メーターが未入力です（設備 ▸ 水道メーター）"), "水道メーターが未入力です");
}

// The whole of 例題H, its two sets.
class ReadfixExampleH : public testing::TestWithParam<const char*> {};
TEST_P(ReadfixExampleH, SheetsReadAndPointAtSheetsThatAreThere) {
  doc::Modeler m;
  example(m, "h");
  if (HasFatalFailure()) return;
  {
    const char* purpose = GetParam();
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    const auto set = doc::drawingSet(m.document(), spec);
    ASSERT_TRUE(set) << set.error();
    const bool submit = std::string(purpose) == "submit";
    // (the counts before the lane: the sheets must not grow)
    EXPECT_LE(set->sheets.size(), submit ? 121u : 158u);
    static const std::regex program(R"(工程 ?[0-9]|プロパティ|（段 ?[0-9]|は段 ?[0-9]|アプリは|アプリでは|同じ種類の…| › )");
    std::map<std::string, std::string> numberOf;
    for (std::size_t i = 0; i < set->names.size(); ++i) numberOf.emplace(doc::sheetBaseName(set->names[i]), set->numbers[i]);
    int marks = 0, beams = 0, grounds = 0;
    for (std::size_t i = 0; i < set->sheets.size(); ++i) {
      const std::string where = set->numbers[i] + " " + set->names[i];
      std::string all;
      for (const auto& w : words(set->sheets[i])) {
        all += w.text + "\n";
        if (submit) {
          EXPECT_FALSE(std::regex_search(w.text, program)) << where << ": " << w.text;
        }
        EXPECT_FALSE(has(w.text, "図番000")) << where << ": " << w.text;
        if (!has(w.text, "作成例"))  // (a sheet of the source named)
          EXPECT_FALSE(has(w.text, "基礎断面詳細図")) << where << ": " << w.text;
        if (const std::string at = "「部材符号表"; has(w.text, at)) {  // 2: by its name and number
          ++marks;
          EXPECT_TRUE(has(w.text, "「部材符号表（" + numberOf["部材符号表"] + "〜）」")) << where << ": " << w.text;
        }
        // 8: a factor whose product comes out as written
        std::smatch f;
        if (static const std::regex vnkq(R"(N·K·Q = ([0-9]+) × ([0-9.]+) = ([0-9.]+))"); std::regex_search(w.text, f, vnkq))
          EXPECT_NEAR(std::stod(f[1]) * std::stod(f[2]), std::stod(f[3]), 0.0501) << w.text;
      }
      // 1. the sheets of a table all have its row names (base498: notes too many for a sheet are a table of their own, headed 注)
      const bool notesOnly = has(all, "\n注\n") && !has(all, "\n判定\n");
      if (set->names[i].rfind("横架材の検討表（", 0) == 0 && !has(set->names[i], "足りない入力") && !notesOnly) {
        EXPECT_TRUE(has(all, "\n位置\n")) << where;
        EXPECT_TRUE(has(all, "\n理由・直し方\n")) << where;
        EXPECT_FALSE(has(all, "-0〜")) << where;  // 7
        EXPECT_TRUE(std::regex_search(all, std::regex("[XY][0-9.]+(（|・)"))) << where;
      }
      if (set->names[i].rfind("横架材の検討表", 0) == 0) ++beams;
      if (set->names[i].rfind("開口部仕様表", 0) == 0) {
        EXPECT_TRUE(has(all, "\n符号\n")) << where;
      }
      // 4. the 1階床伏図 to the outer grid lines
      if (has(set->names[i], "1階床伏図") && has(set->names[i], "1/2")) EXPECT_TRUE(has(all, "\nY1\n")) << where;
      if (has(set->names[i], "1階床伏図") && has(set->names[i], "2/2")) EXPECT_TRUE(has(all, "\nY13\n")) << where;
      // 8. one drawing under one title; no north arrow on a diagram of no scale; no 間柱 on the 下屋伏図
      if (has(all, "\n地盤面算出表\n") && !has(set->names[i], "図面リスト")) ++grounds;
      if (set->sheets[i].notToScale) {
        EXPECT_FALSE(has(all, "\nN\n")) << where;
      }
      if (set->names[i] == "下屋伏図") {
        EXPECT_FALSE(has(all, "\nS04\n")) << where;
        EXPECT_FALSE(has(all, "\nS06\n")) << where;
      }
    }
    EXPECT_EQ(grounds, 1) << purpose;
    if (!submit) {
      EXPECT_EQ(marks, 0);  // lane plainframe1 (3): the framing drawings have no marks, so none of them points at the 部材符号表 (before: > 10)
      EXPECT_LE(beams, 8);  // 13 before
      // 5. the missing inputs first
      const auto first = std::find_if(set->names.begin(), set->names.end(), [](const std::string& n) { return n.rfind("横架材の検討表", 0) == 0; });
      ASSERT_NE(first, set->names.end());
      EXPECT_TRUE(has(*first, "足りない入力"));
    }
    for (const auto& f : doc::checkDrawingSetContents(m.document(), *set)) {
      EXPECT_NE(f.kind, "sheet_reference_missing") << (f.sheet < set->names.size() ? set->names[f.sheet] : "") << ": " << f.text;
      EXPECT_NE(f.severity, "error") << f.text;
    }
  }
}
INSTANTIATE_TEST_SUITE_P(Sets, ReadfixExampleH, testing::Values("submit", "keep"), [](const auto& i) { return std::string(i.param); });

// 2. The checker tells a reference to a sheet that is not there.
TEST(Readfix, CheckerTellsAReferenceToASheetThatIsNotThere) {
  doc::Modeler m;
  doc::DrawingSet set;
  draw::Table t;
  t.title = "仕様表";
  t.headers = {"事項", "詳しくは"};
  t.rows = {{"基礎", "基礎・地盤説明書・基礎断面詳細図"}, {"部材", "使用構造材料一覧表（A-03）"}, {"筋かい", "軸組図"}};
  t.notes = {"符号の断面は「部材符号表（小屋伏図）」に書きました。", "条文の「仕様表」に当たる表です。"};
  draw::SheetSpec spec;
  spec.paper = "A3";
  for (const auto& [name, table] : {std::pair<std::string, draw::Table>{"仕様表", t}, {"基礎・地盤説明書", {"基礎・地盤説明書", {"項目"}, {{"地盤"}}, {}}},
                                    {"使用構造材料一覧表", {"使用構造材料一覧表", {"項目"}, {{"柱"}}, {}}},
                                    {"X1通り軸組図", {"X1通り軸組図", {"項目"}, {{"柱"}}, {}}}}) {  // 「軸組図」 is this one (lane houses2)
    const auto sheet = draw::tableSheet(table, spec);
    ASSERT_TRUE(sheet);
    set.sheets.push_back(*sheet);
    set.names.push_back(name);
    set.numbers.push_back("A-0" + std::to_string(set.names.size()));
  }
  std::set<std::string> told;
  for (const auto& f : doc::checkDrawingSetContents(m.document(), set))
    if (f.kind == "sheet_reference_missing") told.insert(f.other);
  EXPECT_EQ(told, (std::set<std::string>{"基礎断面詳細図", "部材符号表（小屋伏図）"}));
}
