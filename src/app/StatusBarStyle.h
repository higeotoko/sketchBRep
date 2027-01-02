#pragma once
// The status bar's coloured chips (docs/lanes/ux4.md, C9-1 段1). A chip with its own background
// must also carry its own text colour: a light background left with the theme's text colour
// showed white on yellow in the dark theme. Every chip here names both, and the pair reads
// (contrast 4.5:1 or more, WCAG AA) in the light and the dark theme alike.
#include <QColor>
#include <QString>

namespace sbr::app {

enum class StatusChip {
  GroupEdit,      // グループ編集中（黄）
  ComponentEdit,  // コンポーネント編集中（橙）
  Ai,             // AI 連携 ON（青）
  Constraint,     // 今かかっている固定（薄い青）
};

struct ChipColors {
  QColor background;
  QColor text;
};

ChipColors statusChipColors(StatusChip chip);
// A QLabel style sheet with both colours.
QString statusChipStyle(StatusChip chip);
// WCAG 2 contrast ratio of two colours (1 to 21).
double contrastRatio(const QColor& a, const QColor& b);

}  // namespace sbr::app
