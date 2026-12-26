// Lane slopewin1 (docs/lanes/slopewin1.md): a window whose top edge is not level (勾配天井・屋根なりの台形、片側が 0 の三角).
// An opening stays its rectangle (width x height: the outer size, the height the highest) with how much lower the top edge
// is at its left and right ends (as seen from the side it was cut from). Both 0: the rectangle, as every opening before.
#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace sbr::doc {
struct OpeningShape {
  double width = 0.0, height = 0.0;
  double dropLeft = 0.0, dropRight = 0.0;

  bool raked() const { return dropLeft > 1e-6 || dropRight > 1e-6; }
  double leftHeight() const { return height - dropLeft; }
  double rightHeight() const { return height - dropRight; }
  // The height of the top edge over the sill at `s` from the left end.
  double topAt(double s) const {
    const double t = width > 0 ? std::clamp(s / width, 0.0, 1.0) : 0.0;
    return leftHeight() + (rightHeight() - leftHeight()) * t;
  }
  double area() const { return width * (leftHeight() + rightHeight()) / 2; }
  // The part of the area between two heights over the sill.
  double areaBetween(double from, double to) const { return std::max(0.0, below(to) - below(from)); }
  // The stretch of the width that is open at a height over the sill (from the left end); nullopt: none.
  std::optional<std::pair<double, double>> openAt(double z) const {
    const double l = leftHeight(), r = rightHeight();
    if (z <= 0 || z >= std::max(l, r)) return std::nullopt;
    if (z < std::min(l, r)) return std::make_pair(0.0, width);
    const double at = width * (z - l) / (r - l);
    return r > l ? std::make_pair(at, width) : std::make_pair(0.0, at);
  }
  // The height of the middle of its area over the sill (図心). A rectangle: half its height.
  double centroid() const {
    const double l = leftHeight(), r = rightHeight();
    return l + r > 0 ? (l * l + l * r + r * r) / (3 * (l + r)) : 0.0;
  }
  // Its outline from the lower left corner round (s from the left end, z over the sill), `in` inside the jambs and the
  // top edge and `up` over the sill; empty when nothing is left.
  std::vector<std::pair<double, double>> outline(double in = 0.0, double up = 0.0) const {
    const double m = width > 0 ? (rightHeight() - leftHeight()) / width : 0.0, down = in * std::sqrt(1 + m * m);
    double s0 = in, s1 = width - in;
    const auto top = [&](double s) { return leftHeight() + m * s - down; };
    if (std::abs(m) > 1e-9) {  // where the top edge meets the lower one
      const double meet = (up - leftHeight() + down) / m;
      if (m > 0) s0 = std::max(s0, meet);
      else s1 = std::min(s1, meet);
    }
    if (s1 - s0 < 1.0 || std::max(top(s0), top(s1)) - up < 1.0) return {};
    std::vector<std::pair<double, double>> out{{s0, up}, {s1, up}};
    if (top(s1) - up > 0.01) out.push_back({s1, top(s1)});
    if (top(s0) - up > 0.01) out.push_back({s0, top(s0)});
    return out;
  }
  // The height for a table: 「2000」, or 「左 1500・右 2000」.
  std::string heightWords() const {
    const auto mm = [](double v) { return std::to_string(static_cast<long>(std::lround(v))); };
    return raked() ? "左 " + mm(leftHeight()) + "・右 " + mm(rightHeight()) : mm(height);
  }

 private:
  double below(double z) const {
    z = std::max(z, 0.0);
    const double lo = std::min(leftHeight(), rightHeight()), hi = std::max(leftHeight(), rightHeight());
    if (z >= hi) return area();
    if (z <= lo) return width * z;
    const double t = (z - lo) / (hi - lo);
    return width * (t * (lo + z) / 2 + (1 - t) * z);
  }
};
}  // namespace sbr::doc
