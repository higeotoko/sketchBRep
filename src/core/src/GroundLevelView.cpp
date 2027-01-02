// Lane plainset1: GroundLevelView.h.
#include "GroundLevelView.h"

#include <cmath>
#include <cstdio>

namespace sbr::doc::detail {

std::vector<draw::GridMark> planGrids(const Document& document) {
  std::vector<draw::GridMark> out;
  for (const Object& o : document.objects()) {
    const auto* node = std::get_if<GroupNode>(&o.recipe.base);
    if (!node || !node->grid || !document.isVisible(o.id)) continue;
    const gp_Trsf w = document.worldTransform(o);
    for (int family = 0; family < 2; ++family) {
      const gp_Dir along = (family == 0 ? gp::DY() : gp::DX()).Transformed(w);
      if (std::abs(along.Z()) > 1e-6) continue;
      for (const GridAxis& a : family == 0 ? node->grid->x : node->grid->y) {
        const gp_Pnt on = (family == 0 ? gp_Pnt(a.offset, 0, 0) : gp_Pnt(0, a.offset, 0)).Transformed(w);
        draw::GridMark m;
        m.name = a.name;
        m.family = family;
        m.point = gp_Pnt2d(on.X(), on.Y());
        m.direction = gp_Dir2d(along.X(), along.Y());
        m.inPlan = true;
        out.push_back(std::move(m));
      }
    }
  }
  return out;
}

draw::View groundLevelView(const Document& document, const GroundLevelStudy& study, double scale) {
  draw::View view;
  view.spec = draw::planView(0);
  view.spec.title = "地盤面算出表";
  if (const auto& north = document.settings().siteNorth) {
    const double angle = north->angle * std::acos(-1.0) / 180;
    view.trueNorth = gp_Dir2d(std::sin(angle), std::cos(angle));
  }
  if (!study.report || study.report->vertices.size() < 3) return view;
  const SiteGroundReport& r = *study.report;
  const std::size_t n = r.vertices.size();
  const auto at = [&](std::size_t i) { return gp_Pnt2d(r.vertices[i % n].X(), r.vertices[i % n].Y()); };
  double area2 = 0;  // its sign: the way the outline goes round
  for (std::size_t i = 0; i < n; ++i) area2 += at(i).X() * at(i + 1).Y() - at(i + 1).X() * at(i).Y();
  const auto outOf = [&](std::size_t i) {
    gp_Vec2d along(at(i), at(i + 1));
    if (along.Magnitude() < 1e-6) return gp_Vec2d(0, 0);
    along.Normalize();
    return area2 > 0 ? gp_Vec2d(along.Y(), -along.X()) : gp_Vec2d(-along.Y(), along.X());
  };
  draw::Item outline;
  outline.kind = draw::Item::Kind::Polyline;
  outline.pen = draw::Pen::Cut;
  outline.closed = true;
  for (std::size_t i = 0; i < n; ++i) outline.points.push_back(at(i));
  view.items.push_back(std::move(outline));
  for (std::size_t i = 0; i < n; ++i) {
    draw::Item ring;
    ring.kind = draw::Item::Kind::Arc;
    ring.pen = draw::Pen::Visible;
    ring.centre = at(i);
    ring.radius = 0.8 * scale;
    ring.sweep = 2 * std::acos(-1.0);
    view.items.push_back(std::move(ring));
    const long long h = std::llround(r.heightsMm[i]);
    char height[48];
    std::snprintf(height, sizeof height, "P%zu %s%.3f", i + 1, h > 0 ? "+" : h < 0 ? "-" : "±", std::llabs(h) / 1000.0);
    view.members.push_back({at(i), height});
    const gp_Vec2d out = outOf(i);
    if (r.lengthsMm[i] < 1.0 || out.Magnitude() < 0.5) continue;
    std::string length = std::to_string(std::llround(r.lengthsMm[i]));
    for (int k = static_cast<int>(length.size()) - 3; k > 0; k -= 3) length.insert(static_cast<std::size_t>(k), ",");
    view.dimensions.push_back({at(i), at(i + 1), out * (8.0 * scale), length});
  }
  view.grids = planGrids(document);
  view.calculationNotes = {"P1〜P" + std::to_string(n) + "：建物が周囲の地面と接する位置。高さは基準点（" + study.datum + "）から m"};
  return view;
}

}  // namespace sbr::doc::detail
