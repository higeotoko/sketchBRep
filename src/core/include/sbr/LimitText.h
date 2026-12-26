#pragma once
// Lane wallsafe1 (docs/lanes/wallsafe1.md): numbers written beside their limit. A value a little beyond it rounds to the limit
// (1.004 to 「1.00」, 100.3 % to 「100%」) and reads as within, beside a verdict that says it is not.
#include <cmath>
#include <cstdio>
#include <string>

namespace sbr {
// `value` with `decimals`; when it is beyond the limit (as judged, from the numbers as they are) and would be written as the limit
// itself, with as many more (4 at most) as tell the two apart. The limit written with (limit, value, ...) gets the same digits.
inline std::string besideLimit(double value, double limit, int decimals, bool beyond) {
  const auto text = [](double v, int d) {
    char t[64];
    std::snprintf(t, sizeof t, "%.*f", d, v);
    return std::string(t);
  };
  int d = decimals;
  while (beyond && d < decimals + 4 && text(value, d) == text(limit, d)) ++d;
  return text(value, d);
}
// A ratio to its limit rounded to `decimals`: one over 1 is never 1.
inline double ratioRounded(double ratio, int decimals) {
  const double k = std::pow(10.0, decimals), r = std::round(ratio * k) / k;
  return ratio > 1 + 1e-9 && r <= 1 ? 1 + 1 / k : r;
}
}  // namespace sbr
