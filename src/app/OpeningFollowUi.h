#pragma once
// Lane guide2 (docs/lanes/guide2.md, 3 回目): what of the frame goes along with an opening, seen while it is dragged.

#include <functional>
#include <optional>
#include <vector>

#include <QString>

#include "sbr/doc/OpeningFollow.h"

namespace sbr::app {
class Viewport;

// One drag of one opening: the frame of its wall is read once, then planned for each place the cursor asks.
class OpeningGhost {
 public:
  // The opening as it would be (`change` gets it as it is now); the parts that go along are drawn in blue where they would
  // stand, those that must not move and would be in the opening in red. What to say, "" when nothing goes along.
  QString show(Viewport& viewport, doc::Modeler& modeler, const doc::ObjectId& host, std::size_t index, bool added,
               const std::function<void(doc::Modeler::OpeningInfo&)>& change);
  void clear(Viewport& viewport);

 private:
  doc::ObjectId host_;
  long long revision_ = -1;
  std::vector<doc::Modeler::OpeningInfo> before_;
  std::optional<doc::OpeningFollow> frame_;
};

}  // namespace sbr::app
