#include "sbr/FrameLine.h"

#include <cstdio>

namespace sbr::construction {
gp_Trsf toLine(const doc::Document& document, const doc::Object& object) {
  gp_Trsf back;
  const auto side = object.attributes.find("member_anchor_side");
  double across = 0, up = 0;
  if (side != object.attributes.end() && std::sscanf(side->second.c_str(), "%lf,%lf", &across, &up) == 2)
    back.SetTranslation(gp_Vec(-across, -up, 0).Transformed(document.worldTransform(object)));
  return back;
}
Bnd_Box lineBounds(const doc::Document& document, const doc::Object& object) {
  const Bnd_Box box = document.worldBounds(object);
  return box.IsVoid() || !object.attributes.count("member_anchor_side") ? box : box.Transformed(toLine(document, object));
}
}  // namespace sbr::construction
