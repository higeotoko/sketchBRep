#include "sbr/doc/RoofLayers.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include <Bnd_Box.hxx>
#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/geom/Measure.h"

namespace sbr::doc {
namespace {
std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

struct PlanBox {
  double x0, y0, z0, x1, y1, z1;
};
std::optional<PlanBox> exactBox(const Document& document, const Object& o) {
  if (o.shape.IsNull()) return std::nullopt;
  const Bnd_Box b = geom::exactBounds(document.worldShape(o));
  if (b.IsVoid()) return std::nullopt;
  PlanBox out{};
  b.Get(out.x0, out.y0, out.z0, out.x1, out.y1, out.z1);
  return out;
}

// A roof made by the roof tool: its outline (world, at its bearing height) and that height.
struct Bearing {
  std::vector<gp_Pnt> outline;
  double z = 0.0;
};
std::optional<Bearing> bearingOf(const Document& document, const Object& roof) {
  const nlohmann::json spec = nlohmann::json::parse(attr(roof, "roof_spec"), nullptr, false);
  if (!spec.is_object() || !spec.contains("outline") || !spec.at("outline").is_array()) return std::nullopt;
  const gp_Trsf world = document.worldTransform(roof);
  Bearing out;
  const double h = spec.value("height", 0.0);
  for (const auto& p : spec.at("outline")) {
    if (!p.is_array() || p.size() < 2) return std::nullopt;
    out.outline.push_back(gp_Pnt(p.at(0).get<double>(), p.at(1).get<double>(), h).Transformed(world));
  }
  if (out.outline.size() < 3) return std::nullopt;
  out.z = gp_Pnt(0, 0, h).Transformed(world).Z();
  return out;
}

bool inside(const std::vector<gp_Pnt>& polygon, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = polygon.size() - 1; i < polygon.size(); j = i++) {
    const gp_Pnt &a = polygon[i], &b = polygon[j];
    if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
  }
  return in;
}
}  // namespace

const construction::RoofType* roofTypeOf(const Object& roof) {
  const construction::RoofType* t = construction::roofType(attr(roof, "roof_type"));
  return t && attr(roof, "type_name") == t->name ? t : nullptr;
}

std::string ceilingInsulationPosition(const Object& ceiling) {
  const nlohmann::json j = nlohmann::json::parse(attr(ceiling, "insulation"), nullptr, false);
  if (!j.is_object() || j.value("material", std::string()).empty()) return {};
  const std::string position = j.value("position", std::string());
  return position == "beam_top" ? position : "ceiling";
}

std::optional<CeilingInsulationLayer> ceilingInsulationLayer(const Document& document, const Object& ceiling) {
  if (attr(ceiling, "kind") != "ceiling") return std::nullopt;
  const std::string position = ceilingInsulationPosition(ceiling);
  if (position.empty()) return std::nullopt;
  const nlohmann::json j = nlohmann::json::parse(attr(ceiling, "insulation"), nullptr, false);
  const auto box = exactBox(document, ceiling);
  if (!box) return std::nullopt;
  CeilingInsulationLayer out;
  out.position = position;
  out.ceilingTop = box->z1;
  out.thickness = j.value("thickness_mm", 0.0);
  out.bottom = box->z1;
  if (out.thickness <= 0) return std::nullopt;
  if (position == "ceiling") return out;
  // 桁上断熱: the top of the 桁 over the ceiling.
  const double cx = (box->x0 + box->x1) / 2, cy = (box->y0 + box->y1) / 2;
  double best = std::numeric_limits<double>::infinity();
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "roof" || !document.isVisible(o.id)) continue;
    const auto b = bearingOf(document, o);
    if (!b || b->z < out.ceilingTop - 1.0 || !inside(b->outline, cx, cy)) continue;
    best = std::min(best, b->z);
  }
  if (std::isfinite(best)) {
    out.bottom = best;
    out.from = "roof";
    return out;
  }
  for (const FloorLevel& l : document.settings().levels)
    if (l.elevation > out.ceilingTop + 1.0) best = std::min(best, l.elevation);
  if (!std::isfinite(best)) return std::nullopt;
  out.bottom = best;
  out.from = "level";
  return out;
}

std::vector<ObjectId> insulatedCeilingsUnder(const Document& document, const Object& roof) {
  std::vector<ObjectId> out;
  const auto roofBox = exactBox(document, roof);
  if (!roofBox) return out;
  const auto bearing = bearingOf(document, roof);
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "ceiling" || !document.isVisible(o.id) || ceilingInsulationPosition(o).empty()) continue;
    const auto b = exactBox(document, o);
    if (!b || b->z1 > roofBox->z1) continue;
    const double cx = (b->x0 + b->x1) / 2, cy = (b->y0 + b->y1) / 2;
    const bool over = bearing ? inside(bearing->outline, cx, cy)
                              : cx >= roofBox->x0 && cx <= roofBox->x1 && cy >= roofBox->y0 && cy <= roofBox->y1;
    if (over) out.push_back(o.id);
  }
  return out;
}
}  // namespace sbr::doc
