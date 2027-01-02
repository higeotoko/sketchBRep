// Lane basestd1 (docs/lanes/basestd1.md, docs/406 その 42): what is laid under the foundation is one thing on every sheet: the usual one where
// nothing is given (and said to be so once), the person's where given; the bars, the cover and the ground's strength stay 未入力 until chosen.
// A lone frame's name is left off the sheets' names and the levels' marks, but where two levels have the same label.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "../src/core/src/GroundWork.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SpecSheet.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct BaseStd1 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
  void house() {
    ok("create_wall", {{"points", {{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
    ok("create_room", {{"at", {1800, 1500}}, {"name", "居間"}});
    json args = {{"from_walls", true}};
    args["expected_revision"] = ok("generate_frame", args).value("revision", -1);
    args["preview"] = false;
    const json made = ok("generate_frame", args);
    ok("generate_foundation", {{"inputs", {{"frame", made.value("frame", std::string())}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  doc::DrawingSet set(const std::string& purpose) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    const auto made = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return made ? *made : doc::DrawingSet{};
  }
  // Every word of the set that has the part: "sheet: words".
  static std::vector<std::string> saying(const doc::DrawingSet& s, const std::string& part) {
    std::vector<std::string> out;
    for (std::size_t k = 0; k < s.sheets.size(); ++k)
      for (const draw::Item& i : s.sheets[k].items)
        if (i.kind == draw::Item::Kind::Text && has(i.text, part)) out.push_back(s.names[k] + ": " + i.text);
    return out;
  }
  static bool on(const std::vector<std::string>& found, const std::string& sheet) {
    return std::any_of(found.begin(), found.end(), [&](const std::string& f) { return f.compare(0, f.find(": "), sheet) == 0 || has(f.substr(0, f.find(": ")), sheet); });
  }
};
}  // namespace

TEST_F(BaseStd1, WithNothingGivenTheUsualOneIsOnEverySheetAndNowhereOpen) {
  house();
  const auto layers = doc::laidLayers(m.document());
  ASSERT_EQ(layers.size(), 3u);
  EXPECT_EQ(layers[0].text(), "捨てコンクリート 厚 50（標準）");
  EXPECT_EQ(layers[1].text(), "防湿シート（標準）");
  EXPECT_EQ(layers[2].text(), "砕石 厚 60（標準）");
  EXPECT_FALSE(doc::laidLayersSource().empty());
  const doc::DrawingSet works = set("construction");
  for (const char* sheet : {"の断面）", "部分詳細図", "特記仕様書"}) EXPECT_TRUE(on(saying(works, "（標準）"), sheet)) << sheet;
  for (const char* thing : {"砕石", "捨てコン", "防湿シート"})
    for (const std::string& words : saying(works, thing)) EXPECT_FALSE(has(words, "未入力")) << words;
  // The source is on the 特記仕様書, the plan's note leads to it.
  EXPECT_TRUE(on(saying(works, "は、入力が無いので"), "特記仕様書"));
  // (lane plainframe1 (10): the plan's line of where the source is, is in the check's list)
  EXPECT_TRUE(std::any_of(works.sheets.begin(), works.sheets.end(), [](const auto& s) {
    return std::any_of(s.leftOutWords.begin(), s.leftOutWords.end(), [](const std::string& w) { return w.find("標準の出所は特記仕様書の注") != std::string::npos; });
  }));
  // The bars, the cover and the ground's strength: 未入力 as before, on both sets.
  for (const char* purpose : {"construction", "submit"}) {
    const doc::DrawingSet s = set(purpose);
    EXPECT_FALSE(saying(s, "未入力").empty()) << purpose;
    for (const char* thing : {"かぶり", "許容応力度"})
      for (const std::string& words : saying(s, thing)) EXPECT_FALSE(has(words, "（標準）")) << words;
  }
  bool ground = false;
  for (const auto& r : doc::specSheetTable(m.document(), {}).rows)
    for (const auto& cell : r) ground = ground || (has(cell, "地盤の長期許容応力度") && has(r.back() + r[r.size() - 2], "未入力"));
  EXPECT_TRUE(ground);
}

TEST_F(BaseStd1, TheApplicationsSheetsAgree) {
  house();
  const doc::DrawingSet s = set("submit");
  for (const char* thing : {"砕石", "捨てコン", "防湿シート"})
    for (const std::string& words : saying(s, thing)) EXPECT_FALSE(has(words, "未入力")) << words;
}

TEST_F(BaseStd1, GivenItIsThePersonsEverywhere) {
  house();
  ok("set_spec_inputs", {{"items", {{"ground_base", "砕石 厚 120"}, {"ground_blinding", "厚 45"}, {"ground_damp", "なし"}}}});
  const auto layers = doc::laidLayers(m.document());
  EXPECT_EQ(layers[0].thickness, 45.0);
  EXPECT_TRUE(layers[1].none);
  EXPECT_EQ(layers[2].thickness, 120.0);
  for (const auto& l : layers) EXPECT_FALSE(l.standard || l.usualThickness) << l.name;
  const doc::DrawingSet works = set("construction");
  EXPECT_TRUE(on(saying(works, "捨てコンクリート 厚 45"), "の断面）"));
  EXPECT_TRUE(on(saying(works, "地業 砕石 厚 120"), "の断面）"));
  for (const char* words : {"捨てコンクリート（標準）", "砕石（標準）", "防湿シート（標準）", "厚 60（標準）", "厚 50（標準）"}) EXPECT_TRUE(saying(works, words).empty()) << saying(works, words).front();
}

TEST_F(BaseStd1, WordsWithNoThicknessKeepTheirWordsAndTakeTheUsualOne) {
  house();
  ok("set_spec_inputs", {{"items", {{"ground_base", "再生砕石を敷いて転圧"}}}});
  const auto base = doc::laidLayers(m.document())[2];
  EXPECT_FALSE(base.standard);
  EXPECT_TRUE(base.usualThickness);
  EXPECT_EQ(base.thickness, 60.0);
  EXPECT_EQ(base.label(), "地業 再生砕石を敷いて転圧（厚さは標準の 60）");
}

TEST_F(BaseStd1, ALoneFramesNameIsLeftOff) {
  house();
  std::string prefix;
  for (const auto& l : m.levels())
    if (const auto at = l.name.find(" 1FL"); at != std::string::npos) prefix = l.name.substr(0, at + 1);
  ASSERT_FALSE(prefix.empty());
  const doc::FrameNameOff off = doc::frameNameOff(m.document());
  EXPECT_EQ(off(prefix + "1FL 展開図 1"), "1FL 展開図 1");
  const doc::DrawingSet s = set("construction");
  for (const std::string& name : s.names) EXPECT_FALSE(has(name, prefix)) << name;
  EXPECT_TRUE(saying(s, prefix).empty()) << saying(s, prefix).front();
}

TEST_F(BaseStd1, TwoLevelsOfOneLabelKeepTheFramesName) {
  house();
  json levels = json::array();
  std::string named;
  for (const auto& l : m.levels()) {
    levels.push_back({{"id", l.id}, {"name", l.name}, {"elevation", l.elevation}});
    if (has(l.name, " 1FL")) named = l.name;
  }
  ASSERT_FALSE(named.empty());
  levels.push_back({{"name", "1FL"}, {"elevation", 150}});
  ok("set_levels", {{"levels", levels}});
  EXPECT_EQ(doc::levelLabel(m.document(), named), named);
  const doc::FrameNameOff off = doc::frameNameOff(m.document());
  EXPECT_EQ(off(named + " 展開図 1"), named + " 展開図 1");
  EXPECT_EQ(off(off.prefix + "桁天端"), "桁天端");
}
