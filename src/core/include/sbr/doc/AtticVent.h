// Lane housefix2 (docs/lanes/housefix2.md): the 小屋裏換気 of a roof space over an insulated ceiling (天井断熱・桁上断熱). Its way and
// area are the design's (StructuralSpecs::atticVent, else the 換気棟 on the roofs); not given, the sheets say so. No rule's
// value is compared: none is held here.
#pragma once

#include <optional>
#include <string>

namespace sbr::doc {
class Document;

struct AtticVent {
  std::string words;   // what the sheets say, 「未入力…」 when nothing is given
  bool given = false;  // the specification says it (the 換気棟 alone says no intake: not given)
};
// None when no ceiling is insulated: the roof itself is, or nothing is known.
std::optional<AtticVent> atticVentOf(const Document& document);
}  // namespace sbr::doc
