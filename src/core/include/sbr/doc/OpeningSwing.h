// Lane housefix2 (docs/lanes/housefix2.md): 内開き・外開き as people say it: seen from the room the door is for. A fitting keeps
// "swing" by the face its opening was cut from ("out": towards that face), and that face is any side of an inner wall, so the
// 建具表 said 「内開き」 of doors the plan draws opening out of their rooms.
//
// The room a door is for: of an outer wall, the inside (a 玄関ドア swinging to the porch is 外開き). Between two rooms, the one
// further in: a bath, a toilet or a store before a washroom, a washroom before a 居室, a 居室 before a hall or an entrance; of two
// alike, the smaller. With no room known at either side, the face's other side stays the inside, as before.
#pragma once

#include <memory>
#include <string>

#include "sbr/doc/Modeler.h"

namespace sbr::doc {
class OpeningSwing {
 public:
  explicit OpeningSwing(const Document& document);
  ~OpeningSwing();
  // Whether the room it is for is on the side of the face it was cut from (then "out" is 内開き). `wall`: its host.
  bool roomAtFace(const Object& wall, const Modeler::OpeningInfo& opening) const;
  // The same by ids; false when there is no such opening.
  bool roomAtFace(const ObjectId& wall, const std::string& openingId) const;

 private:
  struct Rooms;
  const Document& document_;
  mutable std::unique_ptr<Rooms> rooms_;  // read when first asked
};
// 内開き and 外開き exchanged when `exchange` (the labels of OpeningSymbols.h say them by the face).
std::string swingWords(std::string label, bool exchange);
// The name people know a fitting by, its way seen from its room: 「片開き 左吊元・外開き」. `roomAtFace`: OpeningSwing.
std::string swingFittingName(const std::string& fittingJson, bool roomAtFace);
}  // namespace sbr::doc
