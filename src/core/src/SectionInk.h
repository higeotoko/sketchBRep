#pragma once
// Lane rebardraw1 (docs/lanes/rebardraw1.md): a section drawn large (1:10), as pieces laid one behind another: what is drawn
// first is in front, and hides the lines drawn after it. The lines themselves are cut (not covered with white), so the
// DXF and the JWW show the same as the PDF. The marks of the materials read in black and white. Sizes on paper are asked
// for in paper mm and drawn for the scale given.

#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "MaterialMark.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/RebarShapes.h"

namespace sbr::draw {

using Loop = std::vector<gp_Pnt2d>;

double inkTextWidth(const std::string& text, double height);  // mm on paper, as the sheet counts it
std::vector<std::string> inkWrap(const std::string& text, double width, double height);

class SectionInk {
 public:
  explicit SectionInk(double scale) : s_(scale) {}
  double paper(double mm) const { return mm * s_; }
  double scale() const { return s_; }

  // Lines, hidden behind what is drawn already. `width` on paper (0: the pen's); `dash` as Item::dash.
  void line(Pen pen, const gp_Pnt2d& a, const gp_Pnt2d& b, double width = 0, int dash = 0);
  void path(Pen pen, const Loop& points, bool closed, double width = 0, int dash = 0);
  // From here on, nothing drawn shows inside the loop.
  void hide(const Loop& loop);
  // Lane partshape1: from here on nothing is drawn out of the box (the words and the overlay are).
  void frame(double x0, double y0, double x1, double y1) { frame_ = maskOf({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}); }
  // A filled area (behind the fills before it).
  void fill(const Loop& loop, int rgb);
  // A body: its outline (not on the edges `open`, where it goes on), its fill; then it hides what comes after. The marks of a
  // material are drawn inside it by the functions below before it hides (`marks`).
  using Material = MarkOf;  // lane marks1: the marks are those of every other drawing (MaterialMark.h)
  void body(const Loop& loop, Material material, const std::vector<std::size_t>& open = {}, double width = 0.5);
  void bar(const BarShape& bar);
  // A part's own lines (a bolt, a nut: HardwareShapes.h) and the outlines nothing behind it shows in.
  void part(const std::vector<Item>& items, const std::vector<Loop>& outlines);
  // A layer laid under the line `top` (left to right; it may step or slope): its mark goes on round the corners.
  void layers(const Loop& top, double thickness, Material material, double width);
  // The ground's mark under a line (from left to right, the earth under it).
  void groundMark(const gp_Pnt2d& a, const gp_Pnt2d& b);
  void groundMark(const Loop& surface);
  // Where a part goes on: a thin line with a break in its middle, a little past both ends.
  void breakLine(const gp_Pnt2d& a, const gp_Pnt2d& b);

  // The names of the parts, in a column at `x`, their leaders out of the points named: in an order in which no two leaders
  // cross. `right`: the words to the right of x. Between `top` and `bottom` as far as they can be.
  struct Name {
    gp_Pnt2d at;
    std::string text;
  };
  void names(std::vector<Name> all, double x, double width, double top, double bottom, bool left = false);  // `left`: the words to its left
  void words(const gp_Pnt2d& at, const std::string& text, int hAlign = 0, int vAlign = 1, double height = 2.5, double angle = 0);
  void leader(const gp_Pnt2d& at, const gp_Pnt2d& knee, const gp_Pnt2d& end, const std::string& text);

  // Lines in front of everything (a dimension inside a part).
  void overlay(std::vector<Item> items) { front_.insert(front_.end(), std::make_move_iterator(items.begin()), std::make_move_iterator(items.end())); }
  // What was drawn, the fills in the order they are painted.
  std::vector<Item> take();
  // The materials whose marks were drawn, for the legend (View::hatchPatterns).
  const std::set<int>& patterns() const { return patterns_; }
  // The leaders drawn by names(), for the tests (each: the point named, the knee, the words' end).
  const std::vector<Loop>& leaders() const { return leaders_; }

 private:
  struct Mask {
    Loop loop;
    double x0, y0, x1, y1;
  };
  static Mask maskOf(const Loop& loop);
  static bool holds(const Mask& m, const gp_Pnt2d& p);
  // The pieces of a-b out of every mask, and inside `within` when given.
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> shown(const gp_Pnt2d& a, const gp_Pnt2d& b, const Mask* within = nullptr) const;
  void marks(const Loop& loop, Material material);
  void marks(const MarkLines& lines, Material material, double width = 0);

  double s_;
  bool bars_ = false;  // bars are drawn: the concrete's marks thinner
  std::vector<Mask> masks_;
  std::optional<Mask> frame_;
  std::vector<Item> lines_, fills_, front_;
  std::vector<Loop> leaders_;
  std::set<int> patterns_;
};

}  // namespace sbr::draw
