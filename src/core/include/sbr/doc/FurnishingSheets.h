// Lane furniture1 (docs/lanes/furniture1.md): the construction set's 造作の図: each 造作 the model has (Furnishing.h), once
// for the same ones, from above, from the front and cut from the side, with its sizes; and the 造作表 with the materials, the
// finish, the hardware and the 下地 as given (else 「未入力」). A stair's own handrail has its row in the table.
#pragma once
#include <string>
#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

struct FurnishingSheet {
  std::string name;  // 「造作の図」, 「造作の図 2」
  draw::View view;   // made for `scale`
  double scale = 20.0;
  std::vector<std::string> marks;  // on it
};
inline constexpr const char* kFurnishingSheetTitle = "造作の図";
inline constexpr const char* kFurnishingTableTitle = "造作表";
std::vector<FurnishingSheet> furnishingSheets(const Document& document, const std::string& paper = "A3",
                                              std::vector<std::string>* notDrawn = nullptr);  // `notDrawn`: 「造3（why）」
// No rows: the model has neither.
draw::Table furnishingTable(const Document& document);
}  // namespace sbr::doc
