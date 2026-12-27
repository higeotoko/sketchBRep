// Lane lowerfix2 (docs/lanes/lowerfix2.md): what a figure or a check reads. Hiding is for looking: the frame's and the foundation's own
// members are part of the house whether they are shown or not (as the take-off and check_frame have it), so a table, a height or a
// 「要確認」 does not change when their tag is put off. Anything else hidden (a wall, a roof, a thing drawn by hand) is left out, as before.
// Not for what is drawn or exported: that follows Document::isVisible.
#pragma once

#include "sbr/doc/Document.h"

namespace sbr::doc {
inline bool counted(const Document& document, const Object& o) {
  if (document.isVisible(o.id)) return true;
  if (const auto key = o.attributes.find("frame_key"); key != o.attributes.end() && !key->second.empty()) return true;
  if (o.attributes.count("foundation_plan")) return true;
  const auto kind = o.attributes.find("kind");
  return kind != o.attributes.end() && kind->second.rfind("foundation_", 0) == 0;
}
}  // namespace sbr::doc
