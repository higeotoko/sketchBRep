// Lane housefix2 (docs/lanes/housefix2.md): words the papers say in more than one place, from the house as it is.
#pragma once

#include <string>

#include "sbr/doc/Document.h"

namespace sbr::doc {
// Whether a roof has けらば at all: a 寄棟's slopes all end at 軒先 (its spec's gable_eave is not used).
bool roofHasVerge(const Object& roof);
// The compass word (北・北東・…) of a way in plan, by the site's true north; "" when it is not given.
std::string compassWord(const Document& document, double x, double y);
// The end strip of the 四分割 by its place, not by the coordinates: 「南側」; without a true north, as the plan is seen
// (「図の下側」). `direction`: of the walls (X / Y); `side`: low / high, across it.
std::string stripSideWord(const Document& document, const std::string& direction, const std::string& side);
}  // namespace sbr::doc
