// Lane plainset1 (docs/lanes/plainset1.md): the set put together as an ordinary set of drawings.
#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <string>

#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/PermitIntake.h"
#include "sbr/doc/PlainSet.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SubmissionControl.h"

namespace {
using namespace sbr;
using namespace sbr::doc;

bool has(const std::string& s, const std::string& w) { return s.find(w) != std::string::npos; }

// 例題H's sets, each made once.
const DrawingSet& setOf(const std::string& purpose) {
  static Modeler m;
  static std::map<std::string, DrawingSet> made;
  if (made.empty()) {
    const auto loaded = loadDocument(m.document(), std::string(SBR_SOURCE_DIR) + "/examples/example_h.sbr");
    EXPECT_TRUE(loaded) << loaded.message();
  }
  if (!made.count(purpose)) {
    DrawingSetSpec spec;
    spec.purpose = purpose;
    spec.paper = "A3";
    const auto set = drawingSet(m.document(), spec);
    EXPECT_TRUE(set) << set.error();
    made[purpose] = set ? *set : DrawingSet{};
  }
  return made.at(purpose);
}
int holding(const DrawingSet& set, const std::string& part) {
  for (std::size_t i = 0; i < set.names.size(); ++i)
    for (const std::string& p : set.partsOf(i))
      if (p.rfind(part, 0) == 0) return static_cast<int>(i);
  return -1;
}
std::string wordsOf(const draw::Sheet& s) {
  std::string out;
  for (const auto& i : s.items)
    if (i.kind == draw::Item::Kind::Text) out += i.text + "\n";
  return out;
}

TEST(PlainSet, NamesAsTheSheetsWriteThem) {
  EXPECT_EQ(shownSheetWords("1FL 平面図"), "1階平面図");
  EXPECT_EQ(shownSheetWords("2FL 床面積求積図"), "2階床面積求積図");
  EXPECT_EQ(shownSheetWords("断熱範囲図（1FL）"), "断熱範囲図（1階）");
  EXPECT_EQ(shownSheetWords("面積の表"), "面積表");
  EXPECT_EQ(shownSheetWords("屋根の種類の表"), "屋根の種類の表");
  EXPECT_EQ(shownSheetWords("地盤面算出表（図）"), "地盤面算定図");
  EXPECT_EQ(shownSheetWords("使用金物一覧表"), "使用金物一覧表");
  EXPECT_EQ(shownSheetWords("「仕上げ表」のとおり"), "「内部仕上表」のとおり");
  EXPECT_EQ(shownSheetWords("室内仕上げ表"), "室内仕上げ表");  // the rules' word
  EXPECT_EQ(shownSheetWords("1FL+2,400"), "1FL+2,400");  // a height
  EXPECT_EQ(sharedSheetTitle({"南立面図", "東立面図", "北立面図", "西立面図"}), "立面図（南・東・北・西）");
  EXPECT_EQ(sharedSheetTitle({"A-A 断面図", "B-B 断面図"}), "断面図（A-A・B-B）");
  EXPECT_EQ(sharedSheetTitle({"断熱範囲図（1FL）", "断熱範囲図（2FL）"}), "断熱範囲図（1階・2階）");
  EXPECT_EQ(sharedSheetTitle({"1FL 床面積求積図", "2FL 床面積求積図", "建築面積求積図"}), "床面積求積図（1階・2階）・建築面積求積図");
}

TEST(PlainSet, NumbersByDiscipline) {
  const std::vector<std::string> names = {"確認申請書（第一面）", "計画概要", "配置図", "1FL 給排水衛生・電気設備図", "構造詳細図（仕様）", "壁量計算表"};
  EXPECT_EQ(plainNumbers(names, "A-"), (std::vector<std::string>{"申-01", "A-02", "A-03", "M-01", "S-01", "S-02"}));
}

TEST(PlainSet, UndecidedInOneWord) {
  EXPECT_EQ(undecidedWords("未入力（屋根の構成）"), "未定");
  EXPECT_EQ(undecidedWords("厚 120・未入力"), "厚 120・未定");
  EXPECT_EQ(undecidedWords("杉"), "杉");
}

TEST(PlainSet, NotesOfTheProgramAreNotTheDrawings) {
  std::vector<std::string> notes = {"寸法は mm。施行令 第2条（e-Gov で 2026-12-01 に確認）。", "基準点のモデルの高さが未入力のため、照合はしていません"};
  std::vector<std::string> left;
  plainNotes(notes, left);
  EXPECT_EQ(notes, (std::vector<std::string>{"寸法は mm。施行令 第2条。"}));
  ASSERT_EQ(left.size(), 1u);  // still open: on the office's paper
}

TEST(PlainSet, TheApplicationSetOfExampleH) {
  const DrawingSet& set = setOf("submit");
  ASSERT_FALSE(set.sheets.empty());
  EXPECT_LE(set.sheets.size(), 75u);  // 115 before
  ASSERT_EQ(set.titles.size(), set.sheets.size());
  ASSERT_EQ(set.parts.size(), set.sheets.size());
  // the four elevations on one or two sheets, both sections on one
  EXPECT_LE(holding(set, "西立面図") - holding(set, "南立面図"), 1);
  EXPECT_EQ(holding(set, "A-A 断面図"), holding(set, "B-B 断面図"));
  // 意匠, 設備, 構造; the forms before them
  const auto order = [&](const std::string& a, const std::string& b) {
    EXPECT_GE(holding(set, a), 0) << a;
    EXPECT_GE(holding(set, b), 0) << b;
    EXPECT_LT(holding(set, a), holding(set, b)) << a << " / " << b;
  };
  order("確認申請書", "計画概要");
  order("計画概要", "付近見取図");
  order("付近見取図", "配置図");
  order("配置図", "敷地面積求積図");
  order("敷地面積求積図", "仕上げ表");
  order("仕上げ表", "1FL 平面図");
  order("1FL 平面図", "南立面図");
  order("南立面図", "A-A 断面図");
  order("A-A 断面図", "矩計図");
  order("矩計図", "建具表");
  order("建具表", "断熱範囲図（1FL）");
  order("断熱範囲図（1FL）", "1FL 給排水衛生・電気設備図");
  order("1FL 給排水衛生・電気設備図", "仕様表");
  order("仕様表", "耐力壁配置図（1FL）");
  order("耐力壁配置図（1FL）", "壁量計算表");
  for (std::size_t i = 2; i < set.sheets.size(); ++i) {
    const char d = plainSheet(set.names[i]).discipline;
    EXPECT_EQ(set.numbers[i].substr(0, d == 'F' ? 3 : 1), d == 'F' ? std::string("申") : std::string(1, d)) << set.names[i];
    EXPECT_TRUE(has(wordsOf(set.sheets[i]), set.numbers[i])) << set.numbers[i];
    EXPECT_EQ(set.sheets[i].title, set.titles[i]);
  }
  // no words of the program's on its tables and its front sheets
  for (std::size_t i = 0; i < set.sheets.size(); ++i)
    for (const char* w : {"e-Gov", "http", "1FL 平面図", "面積の表", "種類の表"}) EXPECT_FALSE(has(wordsOf(set.sheets[i]), w)) << set.numbers[i] << " " << w;
  int unfinished = 0;
  for (const auto& s : set.sheets) unfinished += has(wordsOf(s), "未完") ? 1 : 0;
  EXPECT_EQ(unfinished, set.unfinished > 0 ? 1 : 0);
}

// Nothing 施行規則 第1条の3 asks for by name is gone, by the region's intake form.
TEST(PlainSet, WhatTheRulesAskForIsThere) {
  const DrawingSet& set = setOf("submit");
  for (const char* part : {"付近見取図", "配置図", "1FL 平面図", "2FL 平面図", "敷地面積求積図", "1FL 床面積求積図", "建築面積求積図", "南立面図", "A-A 断面図",
                           "地盤面算出表", "仕様表", "基礎・地盤説明書", "使用構造材料", "使用建築材料表", "壁量計算表", "四分割", "柱頭柱脚金物算定表"})
    EXPECT_GE(holding(set, part), 0) << part;
  Modeler m;
  ASSERT_TRUE(loadDocument(m.document(), std::string(SBR_SOURCE_DIR) + "/examples/example_h.sbr"));
  for (const auto& row : intakeReview(m.document(), &set, "", false).rows) EXPECT_NE(row.state, "図面一式にない") << row.kind;
  // What is not said twice is told, with the rule.
  EXPECT_TRUE(std::any_of(set.leftOutSheets.begin(), set.leftOutSheets.end(), [](const auto& l) { return l.name == "種類の表" && has(l.basis, "第6項"); }));
}

TEST(PlainSet, TheGroundLevelDrawingIsItsOwn) {
  const DrawingSet& set = setOf("submit");
  const int at = holding(set, "地盤面算出表");
  ASSERT_GE(at, 0);
  const std::string words = wordsOf(set.sheets[static_cast<std::size_t>(at)]);
  EXPECT_TRUE(has(words, "P1"));
  for (const char* w : {"延焼", "道路", "塀", "雨水", "モデル"}) EXPECT_FALSE(has(words, w)) << w;
  // a 求積図 is not filled
  for (const char* name : {"敷地面積求積図", "1FL 床面積求積図", "建築面積求積図"})
    for (const auto& i : set.sheets[static_cast<std::size_t>(holding(set, name))].items) EXPECT_NE(i.kind, draw::Item::Kind::Fill) << name;
}

TEST(PlainSet, WhatIsLeftToCheckIsBesideTheSet) {
  Modeler m;
  ASSERT_TRUE(loadDocument(m.document(), std::string(SBR_SOURCE_DIR) + "/examples/example_h.sbr"));
  for (const char* purpose : {"construction", "submit"}) {
    const DrawingSet& set = setOf(purpose);
    for (const std::string& n : set.names) EXPECT_FALSE(has(n, "確かめる事")) << n;
    ASSERT_TRUE(hasControlPaper(set));
    DrawingSetSpec spec;
    spec.purpose = purpose;
    spec.paper = "A3";
    const auto control = submissionControl(m.document(), set, spec);
    ASSERT_TRUE(control) << control.error();
    EXPECT_TRUE(std::any_of(control->names.begin(), control->names.end(), [](const std::string& n) { return has(n, "確かめる事"); })) << purpose;
    EXPECT_FALSE(control->rows.empty());
  }
}

}  // namespace
