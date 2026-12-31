// Lane mcpgap1 (docs/lanes/mcpgap1.md): 高さ制限の合成 › 根拠図・計算表 › 図面一式に入れる, from the height study kept with the model
// (the window's draft was the only way in).
#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"

#include <algorithm>
#include <cmath>

namespace sbr::doc {

namespace {
std::vector<ObjectId> heightParts(const Document& document, bool visible) {
  static const char* kinds[] = {"wall", "roof", "balcony", "canopy", "baywindow"};  // as road_zones
  std::vector<ObjectId> parts;
  for (const Object& o : document.objects()) {
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end() || o.shape.IsNull() || document.isVisible(o.id) != visible) continue;
    if (std::any_of(std::begin(kinds), std::end(kinds), [&](const char* w) { return k->second == w; })) parts.push_back(o.id);
  }
  return parts;
}
}  // namespace

std::vector<ObjectId> combinedHeightParts(const Document& document) { return heightParts(document, true); }

std::vector<ObjectId> hiddenHeightParts(const Document& document, const std::vector<ObjectId>& compared) {
  std::vector<ObjectId> parts = heightParts(document, false);
  parts.erase(std::remove_if(parts.begin(), parts.end(),
                             [&](const ObjectId& id) { return std::find(compared.begin(), compared.end(), id) != compared.end(); }),
              parts.end());
  return parts;
}

std::string hiddenHeightNote(const Document& document, const std::vector<ObjectId>& compared) {
  const std::vector<ObjectId> hidden = hiddenHeightParts(document, compared);
  if (hidden.empty()) return {};
  std::string names;
  for (std::size_t i = 0; i < hidden.size() && i < 4; ++i)
    if (const Object* o = document.find(hidden[i])) names += (names.empty() ? "" : "、") + o->name;
  if (hidden.size() > 4) names += " ほか";
  return "要確認：隠している部分 " + std::to_string(hidden.size()) + "（" + names + "）は比べていません。表示して確かめます。";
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
  if (parts.empty()) {
    const std::string hidden = hiddenHeightNote(document);
    return R::failure(hidden.empty() ? "照合する部材がありません。壁・屋根などを作ってから呼びます" : "照合する部材がありません。" + hidden);
  }
  const auto compared = compareCombinedHeight(document, *study, parts);
  if (!compared) return R::failure(compared.error());
  if (compared->rows.empty()) return R::failure("照合できる部材がありません");
  // The worst of them (the screen's first row): the most over, then what is still to be looked at, then the least left.
  const auto rank = [](const CombinedHeightPartRow& r) { return r.excessMm && *r.excessMm > 0.01 ? 3 : r.needsReview ? 2 : r.excessMm ? 1 : 0; };
  const auto worst = std::max_element(compared->rows.begin(), compared->rows.end(), [&](const auto& p, const auto& q) {
    if (rank(p) != rank(q)) return rank(p) < rank(q);
    return p.excessMm.value_or(-1e300) < q.excessMm.value_or(-1e300);
  });
  return heightLimitEvidence(document, *study, *compared, worst->id, useActiveSection, roadSurfaceZ);
}

}  // namespace sbr::doc
