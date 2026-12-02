#include "StatusBarStyle.h"

#include <algorithm>
#include <cmath>

namespace sbr::app {

ChipColors statusChipColors(StatusChip chip) {
  // The backgrounds stay the ones the owner knows (light yellow / orange / blue); the text is a
  // dark shade of the same hue, so it reads whatever the theme's own text colour is.
  switch (chip) {
    case StatusChip::GroupEdit: return {QColor(0xff, 0xf3, 0xc4), QColor(0x3d, 0x2e, 0x00)};
    case StatusChip::ComponentEdit: return {QColor(0xff, 0xd9, 0xb3), QColor(0x4a, 0x24, 0x00)};
    case StatusChip::Ai: return {QColor(0xdb, 0xea, 0xfe), QColor(0x0b, 0x2f, 0x6b)};
    case StatusChip::Constraint: return {QColor(0xe8, 0xf0, 0xfb), QColor(0x0b, 0x3d, 0x91)};
  }
  return {QColor(Qt::white), QColor(Qt::black)};
}

QString statusChipStyle(StatusChip chip) {
  const ChipColors c = statusChipColors(chip);
  return QStringLiteral("QLabel { background: %1; color: %2; padding: 0 6px; border-radius: 3px; }")
      .arg(c.background.name(), c.text.name());
}

namespace {
double luminance(const QColor& c) {
  const auto channel = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
  return 0.2126 * channel(c.redF()) + 0.7152 * channel(c.greenF()) + 0.0722 * channel(c.blueF());
}
}  // namespace

double contrastRatio(const QColor& a, const QColor& b) {
  const double la = luminance(a);
  const double lb = luminance(b);
  return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

}  // namespace sbr::app
