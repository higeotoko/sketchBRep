// Lane drawreview7b (docs/lanes/drawreview7b.md): see OpenAir.h.
#include "sbr/doc/OpenAir.h"

#include <algorithm>
#include <cmath>

#include <Bnd_Box.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <gp_Lin.hxx>
#include <gp_Vec.hxx>

#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {
namespace {
constexpr double kOff = 500.0;       // how far off the wall's line its side is looked at
constexpr double kHead = 1500.0;     // what is over a place is higher than this over its walls' foot (not its own floor)
constexpr double kOpenPart = 0.1;    // a court keeps some sky between the eaves round it
constexpr int kSamples = 12;

bool contains(const std::vector<gp_Pnt>& outline, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const gp_Pnt &a = outline[i], &b = outline[j];
    if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
  }
  return in;
}
double areaOf(const std::vector<gp_Pnt>& outline) {
  double twice = 0;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) twice += outline[j].X() * outline[i].Y() - outline[i].X() * outline[j].Y();
  return std::abs(twice) / 2;
}
}  // namespace

struct OpenAir::Cover {
  Bnd_Box box;
  IntCurvesFace_ShapeIntersector rays;
};

OpenAir::OpenAir(const Document& document) : document_(document) {}
OpenAir::~OpenAir() = default;

OpenAir::Region* OpenAir::regionAt(double x, double y, double foot) {
  const long key = std::lround(foot);
  auto it = regions_.find(key);
  if (it == regions_.end()) {
    std::vector<Region> made;
    for (auto& outline : Modeler::enclosedOutlines(document_, foot)) {
      Region r;
      r.area = areaOf(outline);
      r.outline = std::move(outline);
      made.push_back(std::move(r));
    }
    it = regions_.emplace(key, std::move(made)).first;
  }
  // The smallest round the point: a court lies within the outline of a room that goes round it.
  Region* found = nullptr;
  for (Region& r : it->second)
    if (contains(r.outline, x, y) && (!found || r.area < found->area)) found = &r;
  return found;
}

bool OpenAir::behindParapets(double x, double y, double foot) {
  const long key = std::lround(foot);
  auto it = parapets_.find(key);
  if (it == parapets_.end()) it = parapets_.emplace(key, Modeler::parapetOutlines(document_, foot)).first;
  return std::any_of(it->second.begin(), it->second.end(), [&](const auto& outline) { return contains(outline, x, y); });
}

bool OpenAir::covered(double x, double y, double foot) {
  if (!coversRead_) {
    coversRead_ = true;
    for (const Object& o : document_.objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || o.shape.IsNull()) continue;
      if (kind->second != "roof" && kind->second != "slab" && kind->second != "floor" && kind->second != "ceiling") continue;
      auto c = std::make_unique<Cover>();
      c->box = document_.worldBounds(o);
      if (c->box.IsVoid()) continue;
      c->rays.Load(document_.worldShape(o), 1e-4);
      covers_.push_back(std::move(c));
    }
  }
  for (const auto& c : covers_) {
    const gp_Pnt lo = c->box.CornerMin(), hi = c->box.CornerMax();
    if (x < lo.X() || x > hi.X() || y < lo.Y() || y > hi.Y() || hi.Z() < foot + kHead) continue;
    c->rays.Perform(gp_Lin(gp_Pnt(x, y, foot + kHead), gp::DZ()), 0.0, hi.Z() - foot - kHead + 1.0);
    if (c->rays.IsDone() && c->rays.NbPnt() > 0) return true;
  }
  return false;
}

double OpenAir::openPart(Region& region, double foot) {
  if (region.open >= 0) return region.open;
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  for (const gp_Pnt& p : region.outline) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
  int all = 0, open = 0;
  for (int i = 0; i < kSamples; ++i)
    for (int j = 0; j < kSamples; ++j) {
      const double x = x0 + (x1 - x0) * (i + 0.5) / kSamples, y = y0 + (y1 - y0) * (j + 0.5) / kSamples;
      if (!contains(region.outline, x, y)) continue;
      const Region* smallest = regionAt(x, y, foot);
      if (smallest != &region) continue;  // the court in the middle of it
      ++all;
      open += !covered(x, y, foot);
    }
  return region.open = all ? static_cast<double>(open) / all : 0.0;
}

bool OpenAir::apartFrom(const RoomInfo& room, const gp_Pnt& p) {
  const Region* own = regionAt(room.at.X(), room.at.Y(), room.at.Z());
  const Region* there = regionAt(p.X(), p.Y(), room.at.Z());
  return own && there && own != there && there->area < own->area;
}

Beside OpenAir::beside(const gp_Pnt& at, const gp_Dir& out, double foot) {
  const gp_Pnt there = at.Translated(gp_Vec(out) * kOff), here = at.Translated(gp_Vec(out) * -kOff);
  Region* region = regionAt(there.X(), there.Y(), foot);
  if (!region || behindParapets(there.X(), there.Y(), foot)) return Beside::Outside;
  if (region->room < 0) {
    region->room = 0;
    for (const RoomInfo& r : Modeler::roomsIn(document_))
      if (r.at.Z() > foot - 1000.0 && r.at.Z() < foot + kHead && regionAt(r.at.X(), r.at.Y(), foot) == region) region->room = 1;
  }
  if (region->room > 0) return Beside::Inside;
  if (openPart(*region, foot) < kOpenPart) return Beside::Inside;
  // Open to the sky: a court where the house on this side of the wall has its roof.
  Region* own = regionAt(here.X(), here.Y(), foot);
  const bool roofed = own ? openPart(*own, foot) < 0.5 : covered(here.X(), here.Y(), foot);
  return roofed ? Beside::Outside : Beside::Undecided;
}
}  // namespace sbr::doc
