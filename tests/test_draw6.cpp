// Lane draw6 (docs/lanes/draw6.md): the 見付面積算定図 (A-29・A-30 of 例題 H; 区切りの点検 C-1・C-2, 共有ノート cutcheck.md):
// - C-1: the sheet gives one 見付面積 per storey, the one the wall calculation uses (its input); the model's rough
//   estimate is not on paper. When the sum of the parts drawn differs from it, check_drawing_set says so (見付面積の入力と
//   図の区画が違う), on that sheet; when they agree, the sheet writes the sum of the parts as the value used.
// - C-2: the orange dashed lines of the sheet (each storey's FL+1,350) are named so in the legend, not 高さ制限（未確認）.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
constexpr double FL1 = 600, FL2 = 3500, PLATE = 6200;

std::string twoPlaces(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.2f", v);
  return b;
}

struct Draw6 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2500);
    return r.value("result", json::object());
  }
  // A 2-storey house of 6 × 4 bays with a gable roof (as lane draw4's).
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", FL1}}, {{"name", "2FL"}, {"elevation", FL2}}}}});
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"type", "exterior_siding"},
                       {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"type", "exterior_siding"},
                       {"base", FL2}, {"height", PLATE - FL2}});
    ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                       {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
  }
  // The wall calculation's inputs: per storey its 見付面積 X and Y (m²).
  void inputs(double x1, double y1, double x2, double y2) {
    const auto floor = [](const char* id, const char* name, double x, double y) {
      return json{{"id", id}, {"name", name}, {"area_m2", 21.5}, {"lw_cm_m2", 33}, {"lw_source", "テスト"}, {"wind_x_m2", x}, {"wind_y_m2", y}};
    };
    ASSERT_TRUE(m.setWallCalculation(json{{"height_m", 7}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                                          {"input_basis", "計算テストの仮想入力"},
                                          {"floors", {floor("1", "1階", x1, y1), floor("2", "2階", x2, y2)}}, {"walls", json::array()}}
                                         .dump()));
  }
  static std::vector<std::string> storeyNotes(const draw::View& v) {
    std::vector<std::string> out;
    for (const auto& n : v.calculationNotes)
      if (n.find("階の見付面積") != std::string::npos) out.push_back(n);
    return out;
  }
  // The drawing set's 見付面積 findings, by the sheet's name.
  std::vector<std::pair<std::string, std::string>> differs() {
    const auto set = drawingSet(m.document(), DrawingSetSpec{});
    EXPECT_TRUE(static_cast<bool>(set));
    std::vector<std::pair<std::string, std::string>> out;
    if (!set) return out;
    for (const auto& f : checkDrawingSetContents(m.document(), *set))
      if (f.kind == "wind_area_differs") {
        EXPECT_EQ(f.severity, "warning");
        out.push_back({f.sheet < set->names.size() ? set->names[f.sheet] : std::string(), f.text});
      }
    return out;
  }
};
}  // namespace

// C-1: inputs other than the parts' sums: each storey's 見付面積 on the sheet is the input, once; no 概算, no second sum.
TEST_F(Draw6, TheWindAreaSheetGivesOnlyTheValueTheCalculationUses) {
  house();
  inputs(20.0, 30.0, 9.0, 13.0);
  const auto drawings = windAreaDrawings(m.document());
  ASSERT_EQ(drawings.size(), 2u);
  for (const auto& d : drawings) {
    const bool x = d.name.find("X 方向") != std::string::npos;
    ASSERT_EQ(d.storeys.size(), 2u) << d.name;
    for (const auto& n : d.view.calculationNotes) {
      EXPECT_EQ(n.find("概算"), std::string::npos) << n;
      EXPECT_EQ(n.find("モデルの形から"), std::string::npos) << n;
    }
    const auto notes = storeyNotes(d.view);
    ASSERT_EQ(notes.size(), 2u) << d.name;
    for (const auto& s : d.storeys) {
      const double used = s.name == "1階" ? (x ? 20.0 : 30.0) : (x ? 9.0 : 13.0);
      ASSERT_TRUE(s.usedM2.has_value());
      EXPECT_DOUBLE_EQ(*s.usedM2, used);
      EXPECT_GT(s.partsM2, 0.0);
      const auto it = std::find_if(notes.begin(), notes.end(), [&](const std::string& n) { return n.rfind(s.name, 0) == 0; });
      ASSERT_NE(it, notes.end()) << s.name;
      EXPECT_NE(it->find(twoPlaces(used) + " m²"), std::string::npos) << *it;
      EXPECT_NE(it->find("壁量計算に使った値"), std::string::npos) << *it;
      EXPECT_EQ(it->find(twoPlaces(s.partsM2)), std::string::npos) << *it;  // the parts' other sum is not a second value
    }
  }
}

// C-1: the parts' sums differing from the inputs are told by check_drawing_set on the 見付面積算定図; given the sums as the
// inputs, nothing is told and the sheet writes the sum as the value used.
TEST_F(Draw6, ASumOfThePartsOtherThanTheInputIsToldByTheDrawingSetCheck) {
  house();
  inputs(20.0, 30.0, 9.0, 13.0);
  const auto told = differs();
  ASSERT_FALSE(told.empty());
  for (const auto& [sheet, text] : told) {
    EXPECT_NE(sheet.find("見付面積算定図"), std::string::npos) << sheet;
    EXPECT_NE(text.find("見付面積の入力と図の区画が違う"), std::string::npos) << text;
  }
  EXPECT_TRUE(std::any_of(told.begin(), told.end(), [](const auto& t) { return t.second.find("20.00") != std::string::npos; }));
  // the AI's check_drawing_set says it too, the second time as well (the set's plan then kept from the first)
  for (int time = 0; time < 2; ++time) {
    const json r = ok("check_drawing_set");
    bool seen = false;
    for (const auto& s : r.value("sheets", json::array()))
      for (const auto& f : s.value("findings", json::array())) seen = seen || f.value("kind", std::string()) == "wind_area_differs";
    EXPECT_TRUE(seen) << "time " << time;
  }

  double x[2] = {}, y[2] = {};
  for (const auto& d : windAreaDrawings(m.document()))
    for (std::size_t k = 0; k < d.storeys.size() && k < 2; ++k)
      (d.name.find("X 方向") != std::string::npos ? x : y)[k] = std::round(d.storeys[k].partsM2 * 100) / 100;
  ASSERT_GT(x[0], 0.0);
  ASSERT_GT(y[0], 0.0);
  inputs(x[0], y[0], x[1], y[1]);
  EXPECT_TRUE(differs().empty());
  for (const auto& d : windAreaDrawings(m.document())) {
    const auto notes = storeyNotes(d.view);
    ASSERT_FALSE(notes.empty());
    EXPECT_TRUE(std::any_of(notes.begin(), notes.end(), [](const std::string& n) {
      return n.rfind("1階の見付面積 ＝ 1- の合計 ＋ 2- の合計 ＝ ", 0) == 0 && n.find("壁量計算に使った値") != std::string::npos;
    })) << d.name;
  }
}

// C-2: the legend of the 見付面積算定図 names its dashed lines as the storeys' FL+1,350, not a height limit.
TEST_F(Draw6, TheLegendNamesTheFloorLinesOfTheWindArea) {
  house();
  inputs(20.0, 30.0, 9.0, 13.0);
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(static_cast<bool>(set));
  int seen = 0;
  for (std::size_t i = 0; i < set->sheets.size(); ++i) {
    if (set->names[i].find("見付面積算定図") == std::string::npos) continue;
    ++seen;
    bool limit = false, floorLine = false;
    for (const auto& item : set->sheets[i].items) {
      if (item.kind != draw::Item::Kind::Text) continue;
      limit = limit || item.text.find("高さ制限") != std::string::npos;
      floorLine = floorLine || item.text == kWindAreaLineLegend;
    }
    EXPECT_FALSE(limit) << set->names[i];
    EXPECT_TRUE(floorLine) << set->names[i];
  }
  EXPECT_EQ(seen, 2);
}
