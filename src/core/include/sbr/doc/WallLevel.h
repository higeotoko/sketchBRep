#pragma once

#include <string>

namespace sbr::doc {
class Document;
struct Object;

// Lane wallsfirst3: the level a wall stands on (its id, or ""): the one it is tied to, or, for a wall drawn before the levels
// were set (a person draws the walls first), the one at the height of its foot.
std::string wallLevel(const Document& document, const Object& wall);
}  // namespace sbr::doc
