#pragma once

// Lane exterior1 (docs/lanes/exterior1.md): the construction set's 部分詳細図 (1:5 and 1:10): 軒先, 窓まわり, 土台まわり and
// 浴室まわり, each cut from the model where the 矩計図 is cut (the wall chosen for it, else the one the program picks).
//
// What other sheets draw is not drawn again: the 矩計図 (1:30) is the whole height, the 構造詳細図 of the foundation the
// bars, the 平面詳細図 (1:50) the storeys' plans. Here a part of the section is drawn large enough to tell the layers one by
// one: each is pointed at with its name and thickness, and the frame's members with their names and sections. What the model
// does not have (a sash's own section, the sheets' laps, the sealing, what is under a unit bath) is not drawn and is told so.

#include <optional>
#include <string>
#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

struct PartialDetail {
  std::string name;    // 「部分詳細図（軒先）」
  draw::View view;     // made for `scale`
  draw::Table table;   // what is chosen there, a few rows
  double scale = 10.0;
};
inline constexpr const char* kPartialDetailTitle = "部分詳細図";
// Those the model has the parts for: an eave over an outer wall, a window, a foundation under an outer wall, a bath room.
std::vector<PartialDetail> partialDetails(const Document& document);
// Lane plainelev1: 軒先 alone (the application's 外壁・軒先の断面 is drawn as it is); none without an eave over an outer wall.
std::optional<PartialDetail> eavePartialDetail(const Document& document);
// 「部分詳細図の仕様」: their tables as one (a sheet of a few rows after each drawing would be four sheets).
draw::Table partialDetailTable(const std::vector<PartialDetail>& details);
}  // namespace sbr::doc
