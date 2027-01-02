#pragma once
// Lane wallsafe1 (docs/lanes/wallsafe1.md): numbers written beside their limit. A value a little beyond it rounds to the limit
// (1.004 to 「1.00」, 100.3 % to 「100%」) and reads as within, beside a verdict that says it is not.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace sbr {
// Lane ruleedge1 (docs/lanes/ruleedge1.md): the room a length read from the shapes is given against a limit of the law (the
// noise of the reading, as the height comparison's); never the half of a millimetre a writing in mm would round away.
inline constexpr double kLimitAgreementMm = 0.01;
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
// The same for a length in mm, thousands grouped (「1,000」; just short of 1,000: 「999.6」).
inline std::string besideLimitMm(double mm, double limitMm, bool beyond) {
  const bool apart = !beyond || std::round(mm) != std::round(limitMm);  // written as it always was (a half up)
  std::string d = besideLimit(apart ? std::round(mm) : mm, limitMm, 0, beyond);
  const std::size_t whole = std::min(d.find('.'), d.size());
  const std::size_t first = !d.empty() && d[0] == '-' ? 1 : 0;
  for (std::size_t i = whole; i > first + 3; i -= 3) d.insert(i - 3, ",");
  return d;
}
// A ratio to its limit rounded to `decimals`: one over 1 is never 1.
inline double ratioRounded(double ratio, int decimals) {
  const double k = std::pow(10.0, decimals), r = std::round(ratio * k) / k;
  return ratio > 1 + 1e-9 && r <= 1 ? 1 + 1 / k : r;
}
}  // namespace sbr
