// Lane tablefix (docs/lanes/tablefix.md 5): a layer's thickness (mm) as every sheet writes it: whole when it is whole, else
// to one decimal (石膏ボード 12.5, not 12 or 13).
#pragma once

#include <cmath>
#include <cstdio>
#include <string>

namespace sbr::doc {
inline std::string thicknessText(double mm) {
  const double tenth = std::round(mm * 10.0) / 10.0;
  char text[48];
  std::snprintf(text, sizeof text, "%.*f", std::abs(tenth - std::round(tenth)) < 1e-9 ? 0 : 1, tenth == 0.0 ? 0.0 : tenth);
  return text;
}
}  // namespace sbr::doc
