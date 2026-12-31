#include "sbr/doc/RoughOpening.h"

#include <algorithm>
#include <cmath>

#include <Bnd_Box.hxx>
#include <gp_Vec.hxx>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionFrame.h"
#include "sbr/WallTypes.h"
#include "sbr/doc/BayWindow.h"
#include "sbr/doc/Counted.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/SashCatalog.h"

namespace sbr::doc {
namespace {
std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
// What is kept for the opening in one of its wall's attributes: null without any.
nlohmann::json kept(const Object& wall, const char* key, const Modeler::OpeningInfo& o) {
  const std::string text = attr(wall, key);
  if (text.empty()) return nullptr;
  const auto all = nlohmann::json::parse(text, nullptr, false);
  const std::string id = o.id.empty() ? std::to_string(o.index) : o.id;
  return all.is_object() && all.contains(id) ? all.at(id) : nlohmann::json(nullptr);
}
std::string figure(double v) {
  std::string s = std::to_string(std::llround(v));
  for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<std::size_t>(i), ",");
  return s;
}
}  // namespace

RoughOpening roughOpening(const Document& document, const Object& wall, const Modeler::OpeningInfo& o) {
  RoughOpening r;
  if (std::abs(o.normal.Z()) > 1e-6) return r;
  const auto type = construction::wallType(attr(wall, "wall_type"));
  const bool outside = type && type->exterior, toFloor = o.sill < 1.0;
  const std::string id = o.id.empty() ? std::to_string(o.index) : o.id;
  if (attr(wall, "opening_sash").find(id) != std::string::npos)
    for (const OpeningSash& s : openingSashes(document, wall.id)) {
      if (s.index != o.index || s.stale) continue;
      const SashProduct* q = sashProduct(s.choice.product);
      if (!q) continue;
      if (q->interior()) break;  // by its fitting, below
      r.sash = true, r.gapSide = r.gapHead = kFrameGapMm;
      if (s.choice.size == "outer") return r;
      r.side = std::max(0.0, (q->W - q->w) / 2), r.head = std::clamp(q->H - q->h, 0.0, kSashHeadMm);
      r.foot = toFloor ? 0.0 : std::max(0.0, q->H - q->h - r.head);
      return r;
    }
  if (!type || kept(wall, "opening_no_fitting", o) == true) return r;
  const auto fitting = kept(wall, "opening_fittings", o);
  const std::string way = fitting.is_object() ? fitting.value("type", std::string()) : std::string();
  if (!outside) {
    if (toFloor && way.rfind("swing", 0) == 0) r.gapSide = r.gapHead = kFrameGapMm;
    return r;
  }
  if (way.empty() && !bayWindowOutlineAt(document, wall.id, o.id).empty()) return r;
  r = {kSashSideMm, kSashHeadMm, toFloor ? 0.0 : kSashFootMm, kFrameGapMm, kFrameGapMm, true};
  return r;
}

double standardSashWidth(double most) {
  double best = 0;
  for (const double w : {160.0, 210.0, 235.0, 260.0, 365.0, 600.0, 690.0, 740.0, 1145.0, 1195.0, 1500.0, 1600.0, 1650.0, 2510.0, 2560.0, 3470.0})
    if (w <= most + 0.5) best = w;
  return best;
}

std::string widthThatFits(double between, const RoughOpening& rough) {
  const double most = std::floor(between - 2 * rough.aside() + 1e-6), usual = rough.sash ? standardSashWidth(most) : 0;
  if (most < 100) return "柱の間 " + figure(between) + " には、枠の付く窓・戸が入りません";
  return "柱の間 " + figure(between) + " に入る内のりの幅は " + figure(most) + " まで" + (usual > 0 ? "（規格の幅なら " + figure(usual) + "）" : "");
}

std::vector<OpeningShort> shortOpenings(const Document& document, const std::set<ObjectId>* only) {
  struct Part {
    const Object* o;
    std::string kind;
    double lo[3], hi[3];
  };
  std::vector<Part> parts;
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    if (kind != "column" && kind != "through_column" && kind != "lintel" && kind != "window_sill") continue;
    if (o.shape.IsNull() || !counted(document, o) || attr(o, "display_only") == "true" || (only && !only->count(o.id))) continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    Part p{&o, kind, {}, {}};
    for (int k = 0; k < 3; ++k) p.lo[k] = b.CornerMin().Coord(k + 1), p.hi[k] = b.CornerMax().Coord(k + 1);
    parts.push_back(p);
  }
  std::vector<OpeningShort> out;
  if (parts.empty()) return out;
  constexpr double kNear = 100.0, kTold = 0.6;
  for (const Object& wall : document.objects()) {
    if (attr(wall, "kind") != "wall" || wall.shape.IsNull() || !counted(document, wall)) continue;
    const auto list = Modeler::openingsIn(document, wall.id);
    if (!list || list->empty()) continue;
    const auto line = construction::wallReferenceLine(wall, document);
    for (const auto& o : *list) {
      const RoughOpening r = roughOpening(document, wall, o);
      const bool alongX = std::abs(o.normal.Y()) > 0.999;
      if (!r.any() || o.shape().raked() || (!alongX && std::abs(o.normal.X()) < 0.999)) continue;
      const int w = alongX ? 0 : 1, across = 1 - w;
      const double s = o.center.Coord(w + 1), c = line ? line->Location().Coord(across + 1) : o.center.Coord(across + 1);
      const double lo = s - o.along / 2, hi = s + o.along / 2, top = o.bottom + o.height, z = o.bottom + o.height / 2;
      OpeningShort f;
      f.host = wall.id, f.opening = o.id, f.index = o.index, f.rough = r, f.at = gp_Pnt(o.center.X(), o.center.Y(), o.bottom);
      const Part *left = nullptr, *right = nullptr;
      for (const Part& p : parts) {
        if (c < p.lo[across] - 1 || c > p.hi[across] + 1) continue;
        if (p.kind == "lintel" || p.kind == "window_sill") {
          if (p.lo[w] > s || p.hi[w] < s || p.hi[w] - p.lo[w] < o.along / 2) continue;
          const bool head = p.kind == "lintel";
          const double off = head ? p.lo[2] - top : o.bottom - p.hi[2], lacks = (head ? r.above() : r.below()) - off;
          if (off < -kNear || lacks < kTold) continue;
          (head ? f.head : f.foot) = lacks, f.ids.push_back(p.o->id);
        } else if (p.lo[2] < z && p.hi[2] > z) {
          const double m = (p.lo[w] + p.hi[w]) / 2;
          if (m <= lo + 1 && p.hi[w] > lo - 455 && (!left || p.hi[w] > left->hi[w])) left = &p;
          if (m >= hi - 1 && p.lo[w] < hi + 455 && (!right || p.lo[w] < right->lo[w])) right = &p;
        }
      }
      const double a = left ? r.aside() - (lo - left->hi[w]) : -1e9, b = right ? r.aside() - (right->lo[w] - hi) : -1e9;
      if (left && right) f.between = right->lo[w] - left->hi[w];
      if (a > kTold) f.ids.push_back(left->o->id);
      if (b > kTold) f.ids.push_back(right->o->id);
      if (a > kTold || b > kTold) {
        const double free = -std::min(a, b);  // what the other side can give
        const double need = std::max(a, b);
        if (free >= need - kTold) {
          const gp_Vec along(gp_Vec(0, 0, 1).Crossed(gp_Vec(o.normal)));
          f.shift = (a > b ? 1 : -1) * std::ceil(need - 1e-6) * (along.Coord(w + 1) > 0 ? 1 : -1);
        } else {
          f.sides = a + b;
        }
      }
      if (f.head > 0 || f.foot > 0 || f.sides > 0 || f.shift != 0) out.push_back(f);
    }
  }
  return out;
}
}  // namespace sbr::doc
