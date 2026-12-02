#pragma once
#include <string>
#include <vector>

#include "sbr/doc/Object.h"

namespace sbr::doc {
class Document;

// docs/lanes/owner-small.md: 屋根ふき材の種別 (令第39条) on the drawings' tables, from the two places it can be given:
// the structure's specifications (構造の仕様, set_structural_specs roofing: free words) and the build-up chosen for a
// roof (屋根の構成, set_roof_type: its roofing). One given: that one, saying where it is from. Both given: the
// specifications' words, saying the build-up agrees, or 要確認 when they disagree (a different kind of roofing: metal /
// slate / tile, or 立平 against 横葺) or cannot be compared (the specifications' words name no kind it knows). None: 未入力.
struct RoofingText {
  std::string text;   // the table's words
  std::string state;  // 入力済み / 要確認 / 未入力
  std::string note;   // why 要確認 (empty otherwise)
};
// For these roofs (the build-ups of those that have one); none: every roof of the document.
RoofingText roofingText(const Document& document, const std::vector<const Object*>& roofs);
// The kind of a roofing's words: "金属板" / "化粧スレート" / "瓦" / "" (not known); and its way ("立平" / "横葺" / "").
std::string roofingKind(const std::string& words);
std::string roofingWay(const std::string& words);
}  // namespace sbr::doc
