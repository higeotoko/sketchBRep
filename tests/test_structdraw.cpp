// Lane structdraw (docs/lanes/structdraw.md): the structure's drawings drawn as framing plans and 矩計図 are drawn by hand
// (製図の慣行), on a small house of these tests' own (not an example's), so the rules hold for any house:
// - A-1 the 基礎・土台伏図 draws the columns on the sills (and the hold-down anchors, or says why there are none);
// - A-2 the 2階床伏図 draws the columns of the storey below; A-3 its sheathing does not hide the beams, its layout not
//   drawn, its specification said once (kind, thickness, nails and spacing);
// - A-4 the 上階柱・受け梁 by their symbols, not words floating in the bays; the joints on their members;
// - A-5 the 小屋束 a small open ring, the through column the □ in a large ring (S3 の凡例); nothing filled;
// - A-6 the 矩計図's insulation filled in a wall a zigzag, not the timber's cross.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/doc/SheetParts.h"
#include "sbr/doc/SheetScales.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
constexpr double FL1 = 600, FL2 = 3500, PLATE = 6200;

struct StructDraw : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2500);
    return r.value("result", json::object());
  }
  json frame(json args = {{"from_walls", true}}) {
    const json preview = ok("generate_frame", args);
    args["preview"] = false;
    args["expected_revision"] = preview.value("revision", -1);
    return ok("generate_frame", args);
  }
  std::vector<std::string> outerWalls;
  // A 2-storey house of 6 × 4 bays, a gable roof, its 布基礎 from the frame.
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", FL1}}, {{"name", "2FL"}, {"elevation", FL2}}}}});
    const json w1 = ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                       {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                       {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
    ok("create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"}, {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                       {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
    for (const auto& id : w1.value("ids", json::array())) outerWalls.push_back(id.get<std::string>());
    const json made = frame();
    ok("generate_foundation", {{"inputs", {{"frame", made.value("frame", std::string())}}}, {"preview", false},
                               {"expected_revision", m.history().revision()}});
  }
  draw::View plan(const std::string& preset) {
    const auto spec = draw::framingView(m.document(), preset, "", false, {});
    EXPECT_TRUE(spec.ok()) << (spec.ok() ? "" : spec.error());
    auto spec2 = *spec;
    spec2.paperScale = 50;
    const auto view = draw::makeView(m.document(), spec2);
    EXPECT_TRUE(view.ok()) << (view.ok() ? "" : view.error());
    return view.ok() ? *view : draw::View{};
  }
  static bool says(const draw::View& v, const std::string& words) {
    return std::any_of(v.calculationNotes.begin(), v.calculationNotes.end(), [&](const std::string& n) { return n.find(words) != std::string::npos; });
  }
};
}  // namespace

// A-1: the 基礎・土台伏図 draws the columns standing on the sills (管柱 crossed, 通し柱 ringed), and the hold-down anchors
// where the N values give an 引き寄せ金物, else says there are none / no N values.
TEST_F(StructDraw, FoundationPlanDrawsTheColumnsAndTheHoldDowns) {
  house();
  const draw::View v = plan("foundation");
  EXPECT_TRUE(v.symbols.count("frame_column")) << "the 管柱 on the sills (□)";
  EXPECT_TRUE(v.symbols.count("frame_through")) << "the 通し柱 at the corners (□ in a large ○)";
  for (const auto& i : v.items) EXPECT_NE(i.kind, draw::Item::Kind::Fill) << "nothing filled (官庁営繕 作成基準 p.5)";
  // (lane plainframe1 (10): 「N値計算の結果が無い」 in the check's list, 「要る柱はありません」 on the paper)
  const auto& left = v.leftOutWords;
  EXPECT_TRUE(v.symbols.count("hold_down_anchor") || says(v, "ホールダウン用アンカーボルト") ||
              std::any_of(left.begin(), left.end(), [](const std::string& n) { return n.find("ホールダウン用アンカーボルト") != std::string::npos; }))
      << "the hold-downs, or why none";
  int rings = 0;
  for (const auto& i : v.items) rings += i.kind == draw::Item::Kind::Arc;
  EXPECT_GE(rings, 4) << "the four corners' through columns";
}

// A-2・A-3・A-4: the 2階床伏図 draws the columns under its beams; the sheathing's layout is dashed and the beams are not
// hidden under it; the 上階柱 and 受け梁 carry no words floating in the bays.
TEST_F(StructDraw, SecondFloorPlanDrawsTheColumnsBelowAndTheBeamsOverTheSheathing) {
  house();
  const draw::View v = plan("second_floor");
  std::string boxes;
  for (const auto& o : m.document().objects()) {
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end() || (k->second != "column" && k->second != "through_column")) continue;
    double a, b, c, d, e, f;
    m.document().worldBounds(o).Get(a, b, c, d, e, f);
    boxes += k->second + " " + std::to_string(c) + ".." + std::to_string(f) + (m.document().isVisible(o.id) ? "" : " hidden") + "; ";
  }
  for (const auto& l : m.document().settings().levels) boxes += l.name + "=" + std::to_string(l.elevation) + " ";
  EXPECT_TRUE(v.symbols.count("lower_column") || v.symbols.count("column_both")) << "the columns below: " << boxes.substr(0, 1500);
  EXPECT_TRUE(v.symbols.count("upper_column_box") || v.symbols.count("column_both")) << "the columns above";
  EXPECT_TRUE(v.symbols.count("frame_through"));
  // the owner's answer: no layout drawn; its specification once (kind, thickness, nails and spacing), 未入力 when not given
  EXPECT_FALSE(v.symbols.count("sheathing_layout"));
  EXPECT_TRUE(says(v, "床下地合板：")) << "its note";
  EXPECT_FALSE(says(v, "未入力")) << "lane plainframe1 (10): not on the paper";
  EXPECT_TRUE(std::any_of(v.leftOutWords.begin(), v.leftOutWords.end(), [](const std::string& n) { return n.find("くぎ・間隔は 未入力") != std::string::npos; }));
  ok("set_structural_materials", {{"items", json::array({{{"role", "floor_sheathing"}, {"material", "構造用合板"}, {"grade", "特類 2級"},
                                                          {"source", "test"}}})}});
  ok("set_structural_specs", {{"floor_nailing", "N75 @150"}, {"source", "test"}});
  const draw::View given = plan("second_floor");
  EXPECT_TRUE(says(given, "構造用合板 特類 2級")) << "the kind";
  EXPECT_TRUE(says(given, "N75 @150")) << "the nails";
  EXPECT_TRUE(says(given, "厚 ")) << "the thickness";
  int visible = 0, hidden = 0;
  for (const auto& i : v.items)
    if (i.kind == draw::Item::Kind::Line) {
      visible += i.pen == draw::Pen::Visible;
      hidden += i.pen == draw::Pen::Hidden;
    }
  EXPECT_GT(visible, hidden) << "the beams drawn as seen, not hidden under the sheathing";
  for (const auto& b : v.bracingMarks) {
    EXPECT_NE(b.text, "上階柱");
    EXPECT_NE(b.text, "受け梁");
  }
  // the members marked: no sheathing (P) mark on each panel
  int sheathingMarks = 0;
  for (const auto& mk : v.parts) sheathingMarks += mk.role == "floor_sheathing";
  EXPECT_EQ(sheathingMarks, 0);
}

// Lane symscale: the framing plans of the drawing set at their sheet's scale (the default 1:50, nothing chosen): each mark
// drawn the size of its legend sample on the paper (1:1): the 小屋束 ○, the 床束 ○, the M12 ○, the M16 △, the 通し柱's
// ring. Before, the marks were drawn for 1:100 on the 1:50 sheet, twice their samples.
TEST_F(StructDraw, FramingMarksAreTheirLegendSamplesSize) {
  house();
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set.ok()) << (set.ok() ? "" : set.error());
  // a mark's kind and its size on paper (mm, its largest extent)
  using Kind = std::string;
  const auto kindOf = [](const draw::Item& i) -> Kind {
    if (i.pen != draw::Pen::Visible) return "";
    if (i.kind == draw::Item::Kind::Arc && std::abs(i.sweep - 2 * M_PI) < 1e-6) return "arc ring";
    if (i.kind != draw::Item::Kind::Polyline || !i.closed) return "";
    if (i.points.size() == 24) return "ring 24";
    if (i.points.size() == 16) return "ring 16";
    return "";
  };
  const auto sizeOf = [](const draw::Item& i, double scale) {
    if (i.kind == draw::Item::Kind::Arc) return 2 * i.radius / scale;
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const auto& p : i.points) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
    return std::max(x1 - x0, y1 - y0) / scale;
  };
  int sheets = 0, compared = 0;
  for (std::size_t k = 0; k < set->sheets.size(); ++k) {
    const std::string& name = set->names[k];
    const bool framing = name.find("伏図") != std::string::npos && name.find("耐力壁") == std::string::npos;
    if (!framing) continue;
    const draw::Sheet& sheet = set->sheets[k];
    const double scale = sheet.scale > 0 ? sheet.scale : 1.0;
    std::size_t legend = sheet.items.size();
    for (std::size_t i = 0; i < sheet.items.size(); ++i)
      if (sheet.items[i].kind == draw::Item::Kind::Text && sheet.items[i].text == "凡例") legend = std::min(legend, i);
    if (legend == sheet.items.size()) continue;
    ++sheets;
    EXPECT_NEAR(scale, 50, 1e-9) << name << ": at the framing plans' default scale";
    std::map<Kind, std::set<long>> drawn, samples;  // sizes in 0.05 mm
    for (std::size_t i = 0; i < sheet.items.size(); ++i) {
      const Kind kind = kindOf(sheet.items[i]);
      if (kind.empty()) continue;
      (i < legend ? drawn : samples)[kind].insert(std::lround(sizeOf(sheet.items[i], scale) / 0.05));
    }
    for (const auto& [kind, sizes] : drawn)
      for (long size : sizes) {
        ++compared;
        EXPECT_TRUE(samples[kind].count(size) || samples[kind].count(size - 1) || samples[kind].count(size + 1))
            << name << ": a " << kind << " drawn " << size * 0.05 << " mm; its samples: " << json(samples[kind]).dump();
      }
  }
  EXPECT_GE(sheets, 3);
  EXPECT_GT(compared, 0);
}

// A-5: the 小屋束 a small open ring (S3 p.4), the through column the large one; nothing filled.
TEST_F(StructDraw, RoofPostsAreSmallOpenRings) {
  house();
  const draw::View v = plan("roof");
  if (!v.symbols.count("roof_post")) GTEST_SKIP() << "no 小屋束 in this frame";
  // a small open ring (S3 p.4 凡例「小屋束」), nothing filled
  int rings = 0;
  for (const auto& i : v.items) {
    rings += i.kind == draw::Item::Kind::Polyline && i.closed && i.points.size() == 24;
    EXPECT_NE(i.kind, draw::Item::Kind::Fill);
  }
  EXPECT_GT(rings, 0);
}

// A-6: a wall whose insulation is filled (充填) has its core cut drawn as insulation (a zigzag, pattern 3) in the 矩計図,
// told in the legend; without insulation the core stays the timber's cross.
TEST_F(StructDraw, KanabakariDrawsFilledInsulationNotTimber) {
  house();
  ok("set_insulation", {{"ids", outerWalls}, {"material", "グラスウール 16K"}, {"thickness_mm", 105}, {"placement", "fill"}, {"source", "test catalogue"}});
  const auto drawings = doc::kanabakariDrawings(m.document());
  ASSERT_FALSE(drawings.empty());
  EXPECT_TRUE(drawings.front().view.hatchPatterns.count(3)) << "the insulation's pattern";
}

// C-4: the 小屋伏図 says the roof it carries (each plane's fall and pitch, the eaves and ridge) and draws the columns under
// its beams.
TEST_F(StructDraw, RoofPlanSaysTheFallAndTheColumnsUnderIt) {
  house();
  const draw::View v = plan("roof");
  EXPECT_TRUE(v.symbols.count("roof_fall")) << "the falls and pitches";
  EXPECT_TRUE(v.symbols.count("lower_column") || v.symbols.count("frame_through_below")) << "the columns under the beams";
  // Lane drawfix 2026-12-20 (S3 p.4 凡例「× 下階柱」「○ 通し柱」): nothing stands over the 桁: no column's □ on the 小屋伏図
  EXPECT_FALSE(v.symbols.count("frame_through") || v.symbols.count("column_both") || v.symbols.count("frame_column"));
  bool pitch = false;
  for (const auto& b : v.bracingMarks) pitch |= b.text == "4/10";
  EXPECT_TRUE(pitch);
  // Lane persona3a (K-13): the arrows go down the slope (凡例「矢印は下り」): the gable's two arrows point away from its
  // ridge, so each head's tip is further from the two arrows' middle than the head's back.
  std::vector<std::array<gp_Pnt2d, 3>> heads;
  for (const auto& i : v.items)
    if (i.kind == draw::Item::Kind::Polyline && i.closed && i.points.size() == 3 && i.pen == draw::Pen::Visible &&
        std::abs(i.points[0].Distance(gp_Pnt2d((i.points[1].XY() + i.points[2].XY()) / 2)) - 1.2 * 50) < 1.0)
      heads.push_back({i.points[0], i.points[1], i.points[2]});
  ASSERT_EQ(heads.size(), 2u) << "one arrow on each plane of the gable";
  gp_XY middle(0, 0);
  for (const auto& h : heads) middle += h[0].XY() / 2;
  for (const auto& h : heads)
    EXPECT_GT(h[0].Distance(gp_Pnt2d(middle)), gp_Pnt2d((h[1].XY() + h[2].XY()) / 2).Distance(gp_Pnt2d(middle))) << "down the slope";
}

// C-1・C-2・C-3: a 伏図 carries no wall-quantity notes; the 部材符号表 says the marks' lengths, counts and grade; the
// foundation's sections are marked F1 on the 基礎・土台伏図.
TEST_F(StructDraw, FramingPlansSayWhatTheyDrawAndTheMarkTableTellsTheMarksApart) {
  house();
  draw::View v = plan("foundation");
  EXPECT_FALSE(says(v, "壁量")) << "the wall quantity's notes are the bracing plans'";
  EXPECT_TRUE(v.symbols.count("foundation_section_mark"));
  bool f1 = false;
  for (const auto& b : v.bracingMarks) f1 |= b.text == "F1";
  EXPECT_TRUE(f1);
  draw::View floor = plan("second_floor");
  const draw::Table t = doc::memberMarkTable(floor);
  ASSERT_FALSE(t.rows.empty());
  EXPECT_EQ(t.headers, (std::vector<std::string>{"符号", "名称", "断面 (mm)", "長さ (mm)", "本数", "樹種等", "等級", "間隔"}));
  for (const auto& r : t.rows) {
    EXPECT_FALSE(r[3].empty()) << r[0] << ": its length";
    EXPECT_FALSE(r[4].empty()) << r[0] << ": its count";
  }
  // A-8: the 柱頭柱脚金物算定平面図 has its own scale kind (the set's scale by default, chosen apart from the 耐力壁配置図)
  EXPECT_DOUBLE_EQ(doc::sheetScaleDefault("column_joints", 100.0), 100.0);
}

// C-5: the 矩計図 names the foundation with its sizes.
TEST_F(StructDraw, KanabakariNamesTheFoundationWithItsSizes) {
  house();
  const auto drawings = doc::kanabakariDrawings(m.document());
  ASSERT_FALSE(drawings.empty());
  // Lane plainelev1: in the list beside the drawing, over what is laid under it.
  bool named = false, stem = false, slab = false;
  for (const auto& i : drawings.front().view.items) named |= i.text == "布基礎", stem |= i.text.rfind("立上り 幅 ", 0) == 0, slab |= i.text.rfind("底盤 幅 ", 0) == 0;
  EXPECT_TRUE(named && stem && slab);
}

// Lane plainframe1 (2) (the owner; before: the joists dashed, S3 の凡例「根太」): the 1階床伏図 draws the joists thin and solid, as
// what is seen from above, the 大引 under them dashed; the 部材符号表 and the take-off have them as before.
TEST_F(StructDraw, FloorPlanDrawsTheJoistsThinAndSolid) {
  house();
  const draw::View v = plan("first_floor");
  if (!v.symbols.count("joist_thin")) GTEST_SKIP() << "no 根太 in this frame (a 根太レス floor)";
  EXPECT_TRUE(v.symbols.count("girder_under"));
  EXPECT_FALSE(v.symbols.count("joist_dashed"));
  bool marked = false;
  for (const auto& mk : v.parts) marked |= mk.role == "joist";
  EXPECT_TRUE(marked) << "the joists keep their marks";
}

// Lane shapes3 (E-2): a plan drawn in parts is cut at a line; a mark standing on the cut (an anchor bolt's ○, a column's □) was
// halved by it, a shape no legend has (the set's check stopped on it). A mark is whole on the part its middle is in.
TEST_F(StructDraw, NoMarkIsHalvedAtTheLineAPlanIsPartedAt) {
  house();
  auto spec = *draw::framingView(m.document(), "foundation", "", false, {});
  spec.paperScale = 50;
  using Box = std::array<double, 4>;
  const auto marks = [&](const draw::View& v) {  // the closed outlines no larger than 250
    std::vector<Box> out;
    for (const auto& i : v.items) {
      if ((i.kind != draw::Item::Kind::Polyline || !i.closed) && i.kind != draw::Item::Kind::Fill) continue;
      Box b{1e300, 1e300, -1e300, -1e300};
      for (const auto& p : i.points) b = {std::min(b[0], p.X()), std::min(b[1], p.Y()), std::max(b[2], p.X()), std::max(b[3], p.Y())};
      if (b[2] - b[0] < 250 && b[3] - b[1] < 250) out.push_back(b);
    }
    return out;
  };
  const auto whole = draw::makeView(m.document(), spec);
  ASSERT_TRUE(whole);
  const auto all = marks(*whole);
  ASSERT_GT(all.size(), 10u);
  int cutThrough = 0;
  for (const double line : {M, 2 * M, 2 * M + 20, 3 * M - 200}) {
    for (const Box& b : all) cutThrough += b[1] < line - 5 && b[3] > line + 5;
    spec.window = std::array<double, 4>{-3000, line, 9000, 9000};
    const auto part = draw::makeView(m.document(), spec);
    ASSERT_TRUE(part);
    for (const Box& b : marks(*part))
      EXPECT_TRUE(std::any_of(all.begin(), all.end(), [&](const Box& a) {
        double off = 0;
        for (int k = 0; k < 4; ++k) off = std::max(off, std::abs(a[k] - b[k]));
        return off < 1;
      })) << "line " << line << ": " << b[0] << "," << b[1] << " - " << b[2] << "," << b[3];
  }
  EXPECT_GT(cutThrough, 0);
}
