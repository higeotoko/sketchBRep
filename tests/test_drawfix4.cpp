// Lane drawfix4 (docs/lanes/drawfix4.md): what the last look at base516's drawings left. Drawings of its own, no example's.
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/WorkSetWords.h"
#include "sbr/draw/Drawing.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;
using nlohmann::json;

namespace {
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
}  // namespace

// 「…（未入力のため標準の例）」 over two lines of a label is no row of its own, cut in the middle; what else the drawing leaves open is.
TEST(DrawFix4, AnExampleDrawnForWantOfAnInputIsNoRow) {
  draw::Sheet s;
  s.scale = 10;
  double y = 200;
  for (const char* line : {"六角ナット M12・角座金 W4.5×40（未入力のた", "め標準の例）", "", "框の留め方 未入力"}) {
    y -= 3.6;
    if (!*line) continue;
    draw::Item i;
    i.kind = draw::Item::Kind::Text, i.text = line, i.height = 2.5, i.points = {gp_Pnt2d(100, y * 10)};
    s.items.push_back(i);
  }
  const draw::Table t = doc::beforeWorkTable({{"S-43", "構造詳細図（べた基礎の断面）", {}, &s}}, {});
  std::string all;
  for (const auto& r : t.rows) all += r[1] + "\n";
  EXPECT_EQ(t.rows.size(), 1u) << all;
  EXPECT_FALSE(has(all, "六角ナット")) << all;
  EXPECT_TRUE(has(all, "框の留め方")) << all;
}

// A wall's section and a paving's are not the building's 断面図: each at its own scale.
TEST(DrawFix4, TheOutdoorSectionsHaveTheirOwnScale) {
  const auto told = [](const std::vector<std::pair<std::string, double>>& sheets) {
    doc::DrawingSet set;
    for (const auto& [name, scale] : sheets) {
      draw::Sheet s;
      s.scale = scale, s.paper = "A3", s.title = name;
      set.numbers.push_back("A-" + std::to_string(set.sheets.size()));
      set.names.push_back(name);
      set.sheets.push_back(std::move(s));
    }
    doc::Modeler m;
    int n = 0;
    for (const auto& f : doc::checkDrawingSetContents(m.document(), set)) n += f.kind == "scale_mismatch" ? 1 : 0;
    return n;
  };
  EXPECT_EQ(told({{"塀・門の断面図", 20}, {"舗装の断面図", 10}, {"A-A 断面図", 100}, {"B-B 断面図", 100}}), 0);
  EXPECT_EQ(told({{"塀・門の断面図", 20}, {"A-A 断面図", 100}, {"B-B 断面図", 50}}), 1);
}

// One dimension's line stops at another's words, in every set (not only the construction set).
TEST(DrawFix4, ADimensionsLineStopsAtWords) {
  draw::View v;
  v.spec.paperScale = 10;
  draw::Item box;
  box.kind = draw::Item::Kind::Polyline, box.pen = draw::Pen::Visible, box.closed = true;
  box.points = {gp_Pnt2d(0, 0), gp_Pnt2d(900, 0), gp_Pnt2d(900, 900), gp_Pnt2d(0, 900)};
  v.items.push_back(box);
  v.dimensions.push_back({gp_Pnt2d(0, 0), gp_Pnt2d(900, 0), gp_Vec2d(0, 400), "内々 未入力"});
  v.dimensions.push_back({gp_Pnt2d(450, 0), gp_Pnt2d(450, 900), gp_Vec2d(0, 0), "高さ 900"});
  draw::SheetSpec spec;
  spec.scale = 10;
  const auto sheet = draw::layoutSheet(v, spec);
  ASSERT_TRUE(sheet) << sheet.error();
  int words = 0;
  for (const auto& i : sheet->items) words += i.kind == draw::Item::Kind::Text && i.text == "内々 未入力" ? 1 : 0;
  EXPECT_EQ(words, 1);
  for (const auto& f : draw::checkSheet(*sheet, 100)) EXPECT_FALSE(f.kind == "line_through_text") << f.text << " / " << f.other;
}

// The section's figure is named as the plan and the note name it, on the application's sheet too.
TEST(DrawFix4, TheFoundationSectionIsNamedF1OnBothSets) {
  doc::Modeler m;
  api::CommandApi api{m};
  const auto ok = [&](const std::string& command, const json& args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json::object());
  };
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
  const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  ok("generate_foundation", {{"inputs", {{"type", "strip"}, {"frame", f.at("frame")}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  for (const bool works : {true, false}) {
    const auto view = doc::foundationDetailView(m.document(), works);
    ASSERT_TRUE(view);
    bool named = false;
    for (const auto& i : view->items) named = named || (i.kind == draw::Item::Kind::Text && has(i.text, "外周の立上り（断面記号 F1）"));
    EXPECT_TRUE(named) << works;
  }
}
