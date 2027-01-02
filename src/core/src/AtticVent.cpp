#include "sbr/doc/AtticVent.h"

#include <cstdio>

#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/RoofParts.h"

namespace sbr::doc {
std::optional<AtticVent> atticVentOf(const Document& document) {
  bool ceiling = false;
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind"), insulation = o.attributes.find("insulation");
    ceiling = ceiling || (kind != o.attributes.end() && kind->second == "ceiling" && insulation != o.attributes.end() &&
                          !insulation->second.empty() && document.isVisible(o.id));
  }
  if (!ceiling) return std::nullopt;
  AtticVent out;
  double ridge = 0;
  for (const PlacedRoofPart& p : roofParts(document))
    if (p.spec.kind == "ridge_vent" && p.lost.empty()) ridge += p.length;
  std::string model;
  if (ridge > 0) {
    char text[64];
    std::snprintf(text, sizeof text, "モデルの換気棟 延べ %.1f m", ridge / 1000.0);
    model = text;
  }
  const std::string given = structuralSpecsOf(document).atticVent;
  out.given = !given.empty();
  if (out.given) out.words = given + (model.empty() ? "" : "（" + model + "）");
  else out.words = "未入力。天井断熱なので小屋裏の換気の方式・給気と排気の有効面積が要る（構造の仕様の「小屋裏換気」で入れる）" + (model.empty() ? "" : "。" + model);
  return out;
}
}  // namespace sbr::doc
