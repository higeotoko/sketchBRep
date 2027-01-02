#pragma once

// Lane mcpgap1 (docs/lanes/mcpgap1.md): a wall's build-up changed with its posts' width as it was. Modeler::setWallType takes
// one width for all: the command gave 105 and the screen the wall tool's, and a wall on 120 posts became one on 105.
#include <optional>
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {

// The thickness of a typed wall's core layer (柱・間柱); nothing for a wall of a plain thickness.
std::optional<double> wallCore(const Document& document, const ObjectId& id);

// setWallType, each wall with `core` when given, else its own, else `plain`. One undo step, all or nothing.
Result<std::vector<ObjectId>> setWallTypeOnPosts(Modeler& modeler, const std::vector<ObjectId>& ids, const std::string& type,
                                                 std::optional<double> core, double plain, const std::string& outside = "auto");

}  // namespace sbr::doc
