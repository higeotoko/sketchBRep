// Lane plainelev1 (docs/lanes/plainelev1.md): the elevations, the sections, the 矩計図 and the eave's section as a practitioner draws them.
// Read on the example house E (opened, never saved).
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "../src/core/src/PlainNotes.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/OpeningFront.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& all, const std::string& part) { return all.find(part) != std::string::npos; }

struct PlainElev1 : testing::Test {
  struct Made {
    Modeler m;
    api::CommandApi api{m};
    DrawingSet set;
  };
  static Made*& made() {
    static Made* kept = nullptr;
    return kept;
  }
  static void SetUpTestSuite() {
    made() = new Made;
    const json opened = json::parse(made()->api.execute(json{{"command", "open"}, {"args", {{"path", std::string(SBR_SOURCE_DIR) + "/examples/example_e.sbr"}}}}.dump()));
    ASSERT_TRUE(opened.value("ok", false)) << opened.dump().substr(0, 500);
    DrawingSetSpec spec;
    spec.purpose = "submit";
    auto set = drawingSet(made()->m.document(), spec);
    ASSERT_TRUE(set) << set.error();
    made()->set = std::move(*set);
  }
  static void TearDownTestSuite() { delete made(), made() = nullptr; }
  static const draw::Sheet& sheet(const std::string& name) {
    const auto& names = made()->set.names;
    for (std::size_t i = 0; i < names.size(); ++i)
      if (has(names[i], name)) return made()->set.sheets[i];
    ADD_FAILURE() << "no sheet " << name;
    static const draw::Sheet none;
    return none;
  }
  static std::string words(const draw::Sheet& s) {
    std::string out;
    for (const draw::Item& i : s.items)
      if (i.kind == draw::Item::Kind::Text) out += i.text + "\n";
    return out;
  }
};
const char* const kDrawings[] = {"A-A 断面図", "B-B 断面図", "南立面図", "東立面図", "北立面図", "西立面図", "矩計図", "外壁・軒先の断面"};
}  // namespace

// 7: no word of the program, nothing of what is still to be looked at, eight notes at most; and nothing of it lost.
TEST_F(PlainElev1, TheNotesAreShortAndNothingIsLost) {
  std::size_t aside = 0;
  for (const char* name : kDrawings) {
    const draw::Sheet& s = sheet(name);
    const std::string all = words(s);
    for (const char* not_ : {"未入力", "要確認", "未評価", "モデル", "e-Gov", "http", "描いていない"}) EXPECT_FALSE(has(all, not_)) << name << ": " << not_;
    int notes = 0;
    for (const draw::Item& i : s.items)
      if (i.kind == draw::Item::Kind::Text && i.text.rfind("注", 0) == 0 && i.text.size() > 3 && std::isdigit(static_cast<unsigned char>(i.text[3]))) ++notes;
    EXPECT_LE(notes, 8) << name;
    aside += s.asideNotes.size();
  }
  EXPECT_GT(aside, 0u);
  const json checked = json::parse(made()->api.execute(json{{"command", "check_drawing_set"}, {"args", {{"purpose", "submit"}}}}.dump()));
  ASSERT_TRUE(checked.value("ok", false));
  std::size_t told = 0;
  for (const auto& s : checked.at("result").at("sheets")) told += s.contains("left_off_sheet") ? s.at("left_off_sheet").size() : 0;
  EXPECT_GE(told, aside);
  EXPECT_EQ(checked.at("result").at("errors"), 0);
}

TEST(PlainNotes, OneNote) {
  std::vector<std::string> aside;
  EXPECT_EQ(doc::detail::plainNote("高さの基準は壁芯。", aside), "高さの基準は壁芯");
  EXPECT_TRUE(aside.empty());  // (nothing of it is gone)
  EXPECT_EQ(doc::detail::plainNote("軒裏の構造は防火構造。要確認：品番はモデルに無い。", aside), "軒裏の構造は防火構造");
  ASSERT_EQ(aside.size(), 1u);
  EXPECT_TRUE(has(aside[0], "品番"));
  EXPECT_EQ(doc::detail::plainNote("軒樋の径は未入力", aside), "軒樋の径は未定");  // what is not given: a word at its place
  EXPECT_EQ(aside.size(), 2u);
  EXPECT_EQ(doc::detail::plainNote("要確認：屋根の高さ", aside), "");
  EXPECT_EQ(aside.size(), 3u);
}

// 1: the elevation stops at the ground, its line thick; 3: the daylight's distances are still told, in one line.
TEST_F(PlainElev1, TheElevationStopsAtTheGround) {
  const draw::Sheet& s = sheet("南立面図");
  double thick = 0;  // (the four faces are on one sheet: each line by itself)
  for (const draw::Item& i : s.items)
    if (i.pen == draw::Pen::Ground && i.points.size() >= 2 && i.width > 0.6 && i.points.front().Distance(i.points.back()) > 1000)
    {
      thick = i.width;
      EXPECT_LT(std::abs(i.points.front().Y() - i.points.back().Y()), 400.0);
    }
  ASSERT_GT(thick, 0.6);
  const std::string all = words(s);
  EXPECT_TRUE(has(all, "採光の垂直距離"));
  EXPECT_FALSE(has(all, "★"));
  EXPECT_TRUE(has(all, "延焼のおそれ（1階 3 m）"));
  EXPECT_TRUE(has(all, "延焼のおそれ（2階以上 5 m）"));
}

// 2: one function for a window's front: what slides has its two arrows and its middle; seen from the other side it is turned over.
TEST_F(PlainElev1, AWindowHasOneFront) {
  const Document& d = made()->m.document();
  int sliding = 0;
  for (const OpeningRow& row : openingSchedule(d).rows) {
    const auto a = draw::openingFront(d, row, 100.0, true), b = draw::openingFront(d, row, 100.0, false);
    ASSERT_GE(a.size(), 2u);
    EXPECT_EQ(a.size(), b.size());
    for (const draw::Item& i : a)
      for (const auto& p : i.points) {
        EXPECT_TRUE(p.X() > -1.0 && p.X() < row.width + 1.0) << p.X();
        EXPECT_TRUE(p.Y() > -1.0 && p.Y() < row.height + 1.0) << p.Y();
      }
    ++sliding;
  }
  EXPECT_GT(sliding, 4);
}

// 5: the section across the ridge runs through it; its heights' limits are read on it. 6: the 矩計図 has the eave's parts, every layer
// of the wall from the outside in and what is under the foundation.
TEST_F(PlainElev1, TheSectionAndTheDetail) {
  const std::string section = words(sheet("B-B 断面図"));
  EXPECT_TRUE(has(section, "立上り 5.0 m・勾配 0.6"));
  const std::string detail = words(sheet("矩計図"));
  for (const char* part : {"軒樋", "鼻隠し", "軒天", "捨てコンクリート", "防湿シート", "砕石", "床（2FL）", "床（1FL）"}) EXPECT_TRUE(has(detail, part)) << part;
  const std::size_t siding = detail.find("窯業系サイディング"), battens = detail.find("通気胴縁", siding), board = detail.find("石膏ボード", siding);
  ASSERT_NE(siding, std::string::npos);
  EXPECT_LT(siding, battens);
  EXPECT_LT(battens, board);
  const std::string eave = words(sheet("外壁・軒先の断面"));
  for (const char* part : {"軒樋", "鼻隠し", "軒天", "広小舞", "標準の納まり"}) EXPECT_TRUE(has(eave, part)) << part;
}
