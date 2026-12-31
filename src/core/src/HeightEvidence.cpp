// Lane mcpgap1 (docs/lanes/mcpgap1.md): 高さ制限の合成 › 根拠図・計算表 › 図面一式に入れる, from the height study kept with the model
// (the window's draft was the only way in).
#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"

#include <algorithm>
#include <cmath>

namespace sbr::doc {

std::vector<ObjectId> combinedHeightParts(const Document& document) {
  static const char* kinds[] = {"wall", "roof", "balcony", "canopy", "baywindow"};  // as road_zones
  std::vector<ObjectId> parts;
  for (const Object& o : document.objects()) {
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end() || o.shape.IsNull() || !document.isVisible(o.id)) continue;
    if (std::any_of(std::begin(kinds), std::end(kinds), [&](const char* w) { return k->second == w; })) parts.push_back(o.id);
  }
  return parts;
}

Result<HeightLimitEvidence> savedHeightEvidence(const Document& document, const ObjectId& part, bool useActiveSection,
                                                std::optional<double> roadSurfaceZ) {
  using R = Result<HeightLimitEvidence>;
  const auto study = savedHeightStudy(document);
  if (!study) {
    const auto status = heightStudyStatus(document);
    return R::failure(status.stale() ? status.issue : "高さの検討がまだありません。set_height_study で敷地に掛かる斜線・高度地区を入れてから、根拠図を付けます");
  }
  const auto& sections = document.settings().sections;
  if (useActiveSection && std::none_of(sections.begin(), sections.end(), [](const SectionPlane& plane) {
        return plane.active && std::hypot(plane.normal[0], plane.normal[1]) > 1e-8 && std::abs(plane.normal[2]) <= 1e-8;
      }))
    return R::failure("有効な鉛直の断面がありません（set_section で作るか、断面を指定しないと、部材の一番きびしい所で切ります）");
  if (!part.empty() && !document.find(part)) return R::failure("Object not found: " + part);
  const std::vector<ObjectId> parts = part.empty() ? combinedHeightParts(document) : std::vector<ObjectId>{part};
  if (parts.empty()) return R::failure("照合する部材がありません。壁・屋根などを作ってから呼びます");
  const auto compared = compareCombinedHeight(document, *study, parts);
  if (!compared) return R::failure(compared.error());
  if (compared->rows.empty()) return R::failure("照合できる部材がありません");
  // The worst of them (the screen's first row): the most over, or the least left.
  const auto worst = std::max_element(compared->rows.begin(), compared->rows.end(), [](const auto& p, const auto& q) {
    return p.excessMm.value_or(-1e300) < q.excessMm.value_or(-1e300);
  });
  return heightLimitEvidence(document, *study, *compared, worst->id, useActiveSection, roadSurfaceZ);
}

}  // namespace sbr::doc
