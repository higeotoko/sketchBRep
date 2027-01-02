// Lane drawsmall2 (docs/lanes/drawsmall2.md): the words that could not stop the marks under them.
// - MK-4: a member's mark with no place by MK-1 / MK-2 (lane drawmarks) is still never written over a mark that cannot
//   stop at it (the ● of a bolt or a column): looked for further out before it goes anywhere clear of the labels only.
// - OM-1: an opening's mark with no clear place within four steps is looked for as far as the other marks before it is
//   written on its opening over the lines there.
// On drawings made up here (not the examples).
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;

namespace {
constexpr double kScale = 50;  // 1 mm on paper = 50 mm in the view

// A small filled square (a ● of a bolt: within 5 mm on paper, so the sheet's check reads it as a mark).
draw::Item dot(double x, double y) {
  draw::Item i;
  i.kind = draw::Item::Kind::Fill;
  i.pen = draw::Pen::Visible;
  const double h = 1.0 * kScale;  // 2 mm across on paper
  i.points = {{x - h, y - h}, {x + h, y - h}, {x + h, y + h}, {x - h, y + h}};
  return i;
}
// The ● every 4 mm (paper) over ±16 mm round the origin: no 2.5 mm word fits between them.
void dots(draw::View& view) {
  for (int i = -4; i <= 4; ++i)
    for (int j = -4; j <= 4; ++j) view.items.push_back(dot(i * 4 * kScale, j * 4 * kScale));
}
draw::View madeUp(const std::string& title) {
  draw::View view;
  view.spec.kind = draw::ViewKind::Section;
  view.spec.title = title;
  view.spec.grid = view.spec.levels = false;
  view.minU = view.minV = -80 * kScale;
  view.maxU = view.maxV = 80 * kScale;
  return view;
}
// The findings of the sheet's check that name these words.
std::vector<draw::SheetFinding> about(const draw::Sheet& sheet, const std::string& words) {
  std::vector<draw::SheetFinding> out;
  for (const auto& f : draw::checkSheet(sheet, 500))
    if (f.text == words || f.other == words) out.push_back(f);
  return out;
}
}  // namespace

// MK-4: a member (a short one, under a ●) among members' lines every 3 mm (every leader crosses one: MK-1 cannot be
// kept) and ● all round it out to 16 mm. Before, its words went to the first place clear of the other labels only: on
// a ● (例題G A-62 「B27」). Now further out, clear of the ●, the lines under them stopped.
TEST(DrawSmall2, MemberWordsKeepOffTheMarksWhenCrowded) {
  draw::View view = madeUp("試しの伏図");
  dots(view);
  for (int k = -20; k < 20; ++k) {
    draw::Item line;
    line.kind = draw::Item::Kind::Line;
    line.pen = draw::Pen::Visible;
    const double x = (1.5 + 3.0 * k) * kScale;
    line.points = {{x, -60 * kScale}, {x, 60 * kScale}};
    view.items.push_back(line);
  }
  const double h = 0.5 * kScale;
  view.members.push_back({gp_Pnt2d(0, 0), "B27", {{-h, -h}, {h, -h}, {h, h}, {-h, h}}});
  draw::SheetSpec spec;
  spec.scale = kScale;
  const auto sheet = draw::layoutSheet(view, spec);
  ASSERT_TRUE(sheet) << sheet.error();
  // Still told as crowded (MK-1 not kept): the drawing set writes the symbols short with their table.
  EXPECT_TRUE(std::any_of(sheet->notes.begin(), sheet->notes.end(),
                          [](const std::string& n) { return n.find("部材符号が混み合っています") == 0; }));
  const auto found = about(*sheet, "B27");
  for (const auto& f : found) ADD_FAILURE() << f.kind << " " << f.text << " | " << f.other << " at " << f.at.X() << "," << f.at.Y();
  int words = 0;
  for (const auto& i : sheet->items) words += i.kind == draw::Item::Kind::Text && i.text == "B27";
  EXPECT_EQ(words, 1);
}

// OM-1: an opening's mark with ● all round its opening out to 16 mm (more than four steps of 3.5 mm): before, written
// on its opening over the ● (例題H A-08 「WD2」 over a line); now further out, with a leader back to it.
TEST(DrawSmall2, AnOpeningsMarkLooksFurtherBeforeItsOpening) {
  draw::View view = madeUp("試しの平面図");
  dots(view);
  draw::View::BracingMark mark;
  mark.at = gp_Pnt2d(0, 0);
  mark.text = "WD9";
  mark.height = 2.5;
  mark.opening = true;
  view.bracingMarks.push_back(mark);
  draw::Item leaf;  // the opening itself (lane drawpolish1: a leader's tip on nothing is told)
  leaf.kind = draw::Item::Kind::Line;
  leaf.pen = draw::Pen::Visible;
  leaf.points = {{-kScale, 0}, {kScale, 0}};
  view.items.push_back(leaf);
  draw::SheetSpec spec;
  spec.scale = kScale;
  const auto sheet = draw::layoutSheet(view, spec);
  ASSERT_TRUE(sheet) << sheet.error();
  const auto found = about(*sheet, "WD9");
  for (const auto& f : found) ADD_FAILURE() << f.kind << " " << f.text << " | " << f.other << " at " << f.at.X() << "," << f.at.Y();
  // Moved off its opening, a leader (the text pen) back to it.
  bool leader = false;
  for (const auto& i : sheet->items) leader |= i.kind == draw::Item::Kind::Line && i.pen == draw::Pen::Text;
  EXPECT_TRUE(leader);
}
