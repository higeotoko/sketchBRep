// Lane wallsfirst3 (docs/lanes/wallsfirst3.md): how many of the upper storey's columns have a column of the storey below
// straight under them (柱の直下率). A figure designers look at before the beams are sized; no law sets a value for it, so
// it is told as a figure and never as a pass.
#include "sbr/ConstructionDiagnostics.h"
#include "sbr/ConstructionFrame.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

namespace sbr::construction {
using nlohmann::json;

std::string columnStacking(const doc::Document& document) {
  std::optional<double> lower, upper;
  for (const doc::FloorLevel& l : document.settings().levels) {
    const int storey = doc::floorLevelStorey(l.name);
    if (storey == 1) lower = l.elevation;
    if (storey == 2) upper = l.elevation;
  }
  json out = {{"basis", "2 階の柱のうち、真下（芯のずれ 60 mm 以内）に 1 階の柱が続く物の割合です。通し柱は続く柱に数えます。"
                        "法令に値の決まりは無く、参考の値です（合格・不合格は言いません）。続かない柱は梁が受けるので、check_upper_column_beams で梁を見ます。"}};
  if (!lower || !upper) {
    out["status"] = "not_evaluated";
    out["reason"] = "1FL と 2FL の 2 つの階がありません（set_levels）。平屋には要りません";
    return out.dump();
  }
  struct Post {
    const doc::Object* object;
    double x, y;
  };
  std::vector<Post> below, above;
  for (const doc::Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || (kind->second != "column" && kind->second != "through_column")) continue;
    const auto expanded = frameMemberObject(document, o);  // a frame's column is a placed copy of a shared one
    const doc::Object& own = expanded ? *expanded : o;
    const auto* member = std::get_if<doc::LinearMember>(&own.recipe.base);
    if (!member) continue;
    const gp_Trsf world = document.parentTransform(o) * own.transform;
    const gp_Pnt a = member->start.Transformed(world), b = member->end.Transformed(world);
    if (std::hypot(a.X() - b.X(), a.Y() - b.Y()) > 1.0) continue;
    const double low = std::min(a.Z(), b.Z()), high = std::max(a.Z(), b.Z());
    if (low < *lower + 1000.0 && high > *lower + 1000.0) below.push_back({&o, a.X(), a.Y()});
    if (low < *upper + 1000.0 && high > *upper + 1000.0) above.push_back({&o, a.X(), a.Y()});
  }
  if (above.empty() || below.empty()) {
    out["status"] = "not_evaluated";
    out["reason"] = "1 階と 2 階の柱がまだありません（generate_frame）";
    return out.dump();
  }
  json without = json::array();
  int stacked = 0;
  for (const Post& p : above) {
    if (std::any_of(below.begin(), below.end(), [&](const Post& q) { return std::hypot(p.x - q.x, p.y - q.y) <= 60.0; })) {
      ++stacked;
      continue;
    }
    without.push_back({{"id", p.object->id}, {"name", doc::shownName(p.object->name)}, {"at", {std::round(p.x), std::round(p.y)}}});
  }
  out["status"] = "reference";
  out["upper_columns"] = above.size();
  out["stacked"] = stacked;
  out["rate"] = std::round(100.0 * stacked / static_cast<double>(above.size())) / 100.0;
  out["not_stacked"] = without;
  return out.dump();
}
}  // namespace sbr::construction
