#pragma once
// Lane detailrest1 (docs/lanes/detailrest1.md): two tables of the construction set, read on site beside the drawings.
//
// 高さの一覧: every height the sheets are set out by, from each of the marks a person may measure from (the site plan's ±0,
// the GL, the lowest FL): the sections write a level from the ±0 and the details from the FL, so each was worked out by hand.
// 床の見切りの表: where two rooms' floors meet with another finish or height: what has to be ordered and fitted there.
// Both are the model's values alone; a finish or a trim not given is 「未入力」.

#include <string>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;
inline constexpr const char* kHeightTableTitle = "高さの一覧";
inline constexpr const char* kFloorChangeTableTitle = "床の見切りの表";
draw::Table heightTable(const Document& document);       // no rows without a GL and a floor level
draw::Table floorChangeTable(const Document& document);  // no rows where every floor goes on as it is
// 「基礎の下の地盤：長期許容応力度 …、地盤改良 …」 for the sections; empty without a foundation.
std::string groundUnderNote(const Document& document);
}  // namespace sbr::doc
