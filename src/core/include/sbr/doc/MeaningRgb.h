#pragma once
// Lane uifix3 (docs/lanes/uifix3.md): the one place the colours of a result are written. One colour, one meaning, on every window:
//   bad 足りない・当たる・受け取れない＝赤、attention 未入力・要確認＝橙、unrated 未評価＝灰（合格ではない）、good 足りている・入っている＝緑、
//   guide 選択・案内＝青、aside 対象外・参考＝灰（気にしなくてよい）。
// `fill` paints (3D, a cell), `text` writes on a white or light grey ground, `textOnDark` on a dark theme's. The texts read (4.5:1
// or more: tests/test_uifix3_gui.cpp). A mark or a word always goes with them (app::meaningMark): never the colour alone.
// Not here: the axes' red, green and blue, the status bar's chips (黄＝グループ・橙＝コンポーネント, docs/lanes/ux4.md), the colours that
// only tell kinds apart (3 m と 5 m の帯 …) and everything drawn on paper.
#include <array>

namespace sbr::doc {
using Rgb = std::array<int, 3>;
struct MeaningRgb {
  Rgb fill, text, textOnDark;
};
inline constexpr MeaningRgb kMeaningBad{{198, 40, 40}, {179, 38, 30}, {255, 138, 128}};
inline constexpr MeaningRgb kMeaningAttention{{242, 163, 58}, {163, 79, 0}, {255, 183, 77}};
inline constexpr MeaningRgb kMeaningUnrated{{125, 130, 138}, {95, 99, 104}, {182, 187, 194}};
inline constexpr MeaningRgb kMeaningGood{{143, 209, 158}, {25, 115, 54}, {129, 201, 149}};
inline constexpr MeaningRgb kMeaningGuide{{47, 139, 204}, {26, 95, 180}, {138, 180, 248}};
}  // namespace sbr::doc
