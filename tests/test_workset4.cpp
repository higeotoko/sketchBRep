// Lane workset4 (docs/lanes/workset4.md): a framing plan's notes, key plan and north mark in one column so that the plan is not cut into
// more parts than it needs; the partial details and the interior elevations of the examples F, G, K and N read as a carpenter would.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "sbr/doc/InteriorDetailSheets.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/PartialDetails.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using draw::Item;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
Item boxOf(double x0, double y0, double x1, double y1) {
  Item i;
  i.kind = Item::Kind::Polyline;
  i.pen = draw::Pen::Visible;
  i.closed = true;
  i.points = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
  return i;
}
struct Workset4 : testing::Test {
  Modeler m;
  void open(const std::string& name) {
    const Status s = loadDocument(m.document(), std::string(SBR_SOURCE_DIR) + "/examples/example_" + name + ".sbr");
    ASSERT_TRUE(s) << s.message();
  }
  std::vector<PartialDetail> all;  // (slow to make: once)
  std::vector<PartialDetail> details(const std::string& part) {
    if (all.empty()) all = partialDetails(m.document());
    std::vector<PartialDetail> out;
    for (auto& d : all)
      if (has(d.name, part)) out.push_back(d);
    return out;
  }
  // Every word of a drawing: its texts and its members' names.
  static bool says(const PartialDetail& d, const std::string& part) {
    return std::any_of(d.view.items.begin(), d.view.items.end(), [&](const Item& i) { return i.kind == Item::Kind::Text && has(i.text, part); }) ||
           std::any_of(d.view.members.begin(), d.view.members.end(), [&](const auto& k) { return has(k.text, part); });
  }
};
}  // namespace

// 例題H の基礎・土台伏図: 17 lines of notes, and the key plan had a width of its own beside their column.
TEST_F(Workset4, APlansKeyPlanGoesUnderTheNotesBesideIt) {
  draw::View view;
  view.spec = draw::planView(1000.0);
  view.spec.paperScale = 50.0;
  view.items.push_back(boxOf(0, 0, 12500, 10500));
  view.minU = 0, view.minV = 0, view.maxU = 12500, view.maxV = 10500;
  for (int k = 0; k < 16; ++k) view.calculationNotes.push_back("基礎の伏図の注の長さの行で、配筋と金物と位置の決まりを書いている物の例 " + std::to_string(k));
  view.keyPlan.push_back(boxOf(-44, -30, 0, 0));
  draw::SheetSpec spec;
  spec.scale = 50.0, spec.paper = "A3";
  const auto sheet = draw::layoutSheet(view, spec);
  ASSERT_TRUE(sheet) << sheet.error();
  EXPECT_FALSE(sheet->overflows);
  // The plan, the key plan and the words clear of one another, all on the paper.
  double planRight = -1e300, keyLeft = 1e300, lowestNote = 1e300, keyTop = -1e300;
  for (const Item& i : sheet->items) {
    if (i.kind == Item::Kind::Text && has(i.text, "基礎の伏図の注")) lowestNote = std::min(lowestNote, i.points[0].Y() / 50);
    if (i.kind != Item::Kind::Polyline || i.points.size() != 4) continue;
    const double w = std::abs(i.points[1].X() - i.points[0].X()) / 50, x = i.points[0].X() / 50, y = i.points[2].Y() / 50;
    if (std::abs(w - 250) < 0.5) planRight = x + w;
    if (std::abs(w - 44) < 0.5) keyLeft = x, keyTop = y;
  }
  EXPECT_GT(planRight, 0);
  EXPECT_GT(keyLeft, planRight);
  EXPECT_LT(keyLeft + 44, 420);
  EXPECT_LT(keyTop, lowestNote);
}

// 例題F の洗面・浴室: one door on a, a2 and a3.
TEST_F(Workset4, AWallOfAnLShapedRoomIsDrawnOnOneLook) {
  const std::vector<gp_Pnt> shape{{0, 0, 0}, {6000, 0, 0}, {6000, 2000, 0}, {2500, 2000, 0}, {2500, 5000, 0}, {0, 5000, 0}};
  for (const gp_Pnt marker : {gp_Pnt(4500, 1000, 0), gp_Pnt(1000, 4000, 0), gp_Pnt(1200, 900, 0)}) {
    const auto looks = interiorLooks(shape, marker);
    const double way[4][2] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};
    for (std::size_t i = 0; i < shape.size(); ++i) {
      const gp_Pnt &a = shape[i], &b = shape[(i + 1) % shape.size()];
      const gp_Vec along(a, b), out(along.Y() / along.Magnitude(), -along.X() / along.Magnitude(), 0);
      double seen = 0;
      for (const auto& l : looks) {
        const double lx = way[l.side][0], ly = way[l.side][1];
        if (out.X() * lx + out.Y() * ly < 0.9) continue;
        const auto u = [&](const gp_Pnt& p) { return (p.X() - marker.X()) * ly - (p.Y() - marker.Y()) * lx; };
        const double d = (a.X() - marker.X()) * lx + (a.Y() - marker.Y()) * ly;
        if (d < l.depth || d > l.far + 1) continue;
        seen += std::max(0.0, std::min(l.u1, std::max(u(a), u(b))) - std::max(l.u0, std::min(u(a), u(b))));
      }
      EXPECT_LE(seen, along.Magnitude() + 30) << i;   // once
      EXPECT_GE(seen, along.Magnitude() - 301) << i;  // and all of it
    }
  }
}

// The joist past the cut under an inner door, the 際根太 under a window down to the floor, the porch's finish as on the 玄関まわり's sheet.
TEST_F(Workset4, WhatIsUnderADoorAndAWindowIsDrawn) {
  open("f");
  const auto inner = details("室内の戸まわり"), sash = details("引違いの掃き出し窓"), entrance = details("窓まわり：玄関ドア");
  ASSERT_EQ(inner.size(), 1u);
  ASSERT_EQ(sash.size(), 1u);
  ASSERT_EQ(entrance.size(), 1u);
  EXPECT_TRUE(says(inner[0], "（切り口の向こう）"));
  EXPECT_TRUE(says(sash[0], "際根太"));
  EXPECT_TRUE(says(inner[0], "床の断熱"));
  EXPECT_TRUE(says(sash[0], "床の断熱"));  // (hatched, with no name)
  EXPECT_TRUE(says(entrance[0], "ポーチの仕上げ"));
  // The stair's first flight has one tread there: it was not drawn, and its name pointed at nothing.
  const auto stair = details("（階段）");
  ASSERT_EQ(stair.size(), 1u);
  int treads = 0;
  for (const Item& t : stair[0].view.items) {
    if (t.kind != Item::Kind::Text || t.text.rfind("踏板", 0) != 0) continue;
    double best = 1e300;  // its leader, which ends at the words
    gp_Pnt2d at;
    for (const Item& c : stair[0].view.items)
      if (c.kind == Item::Kind::Polyline && c.pen == draw::Pen::Text && c.points.size() == 3 && c.points[2].Distance(t.points[0]) < best)
        best = c.points[2].Distance(t.points[0]), at = c.points[0];
    ASSERT_LT(best, 30);
    ++treads;
    double line = 1e300;
    for (const Item& i : stair[0].view.items) {
      if (i.pen == draw::Pen::Text || (i.kind != Item::Kind::Polyline && i.kind != Item::Kind::Line)) continue;
      for (std::size_t k = 0; k + 1 < i.points.size() + (i.closed ? 1 : 0); ++k) {
        const gp_Pnt2d &a = i.points[k], &b = i.points[(k + 1) % i.points.size()];
        const gp_Vec2d d(a, b);
        const double l = d.SquareMagnitude(), s = l > 0 ? std::clamp(gp_Vec2d(a, at).Dot(d) / l, 0.0, 1.0) : 0.0;
        line = std::min(line, at.Distance(a.Translated(d * s)));
      }
    }
    EXPECT_LT(line, 30) << t.text;  // in the board: within its thickness of a line of it
  }
  EXPECT_GE(treads, 1);
  // 浴室まわり: the names at the right of the whole ran into those at the left of the part.
  ASSERT_EQ(details("浴室まわり").size(), 1u);
  for (const auto& d : details("浴室まわり")) {
    struct Word {
      double x0, x1, y;
      std::string text;
    };
    std::vector<Word> words;
    for (const Item& i : d.view.items) {
      if (i.kind != Item::Kind::Text || i.angle != 0) continue;
      double w = 0;
      for (std::size_t k = 0; k < i.text.size(); ++k)
        if ((static_cast<unsigned char>(i.text[k]) & 0xC0) != 0x80) w += static_cast<unsigned char>(i.text[k]) < 0x80 ? 0.55 : 1.0;
      w *= i.height * 1.05 * d.scale;
      const double x = i.points[0].X() - (i.hAlign == 2 ? w : i.hAlign == 1 ? w / 2 : 0);
      words.push_back({x, x + w, i.points[0].Y(), i.text});
    }
    for (std::size_t a = 0; a < words.size(); ++a)
      for (std::size_t b = a + 1; b < words.size(); ++b)
        if (std::abs(words[a].y - words[b].y) < 2.0 * d.scale)
          EXPECT_FALSE(words[a].x0 < words[b].x1 && words[b].x0 < words[a].x1) << words[a].text << " / " << words[b].text;
  }
}

// 例題G 室内の戸まわり: the floor's insulation had its name at the middle of the whole floor, past the detail's window.
TEST_F(Workset4, InsulationIsNamedInTheWindowOfADetail) {
  open("g");
  double floor = -1e9;
  for (const auto& l : m.document().settings().levels)
    if (l.name == "1FL") floor = l.elevation;
  auto spec = draw::sectionView(gp_Pnt(1500, 2300, floor), gp_Dir(0, -1, 0));
  spec.insulation = true;
  spec.withoutSite = true;
  spec.paperScale = 20;
  const auto whole = draw::makeView(m.document(), spec);
  ASSERT_TRUE(whole) << whole.error();
  const auto named = [](const draw::View& v) -> const draw::View::BracingMark* {
    for (const auto& k : v.bracingMarks)
      if (k.text.rfind("床の断熱", 0) == 0) return &k;
    return nullptr;
  };
  const auto* there = named(*whole);
  ASSERT_TRUE(there);
  const double u = there->at.X(), v = there->at.Y();
  spec.window = std::array<double, 4>{u - 900, v - 300, u - 200, v + 300};
  const auto part = draw::makeView(m.document(), spec);
  ASSERT_TRUE(part) << part.error();
  const auto* mark = named(*part);
  ASSERT_TRUE(mark);
  EXPECT_LT(mark->at.X(), u - 200);
  EXPECT_NEAR(mark->at.Y(), v, 1);
}
